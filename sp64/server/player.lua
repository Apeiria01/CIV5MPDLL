-- Runs in a private run directory. The outside controller can only select an
-- index in the current menu. Never evaluate commands or Lua from its replies.
local inspect = dofile("../player_options.lua")

local function json(value)
    local kind = type(value)
    if kind == "string" then
        return '"' .. value:gsub('[%z\1-\31\\"]', function(c)
            return string.format("\\u%04x", c:byte())
        end) .. '"'
    end
    if kind == "number" or kind == "boolean" then return tostring(value) end
    assert(kind == "table", "unsupported observation")
    local out = {}
    if #value > 0 or not next(value) then
        for i, v in ipairs(value) do out[i] = json(v) end
        return "[" .. table.concat(out, ",") .. "]"
    end
    for k, v in pairs(value) do out[#out + 1] = json(k) .. ":" .. json(v) end
    table.sort(out)
    return "{" .. table.concat(out, ",") .. "}"
end

local function write(path, text, mode)
    local f = assert(io.open(path, mode or "wb"))
    assert(f:write(text, "\n"))
    assert(f:close())
end

local function external(state, options, seq)
    local request = "request-" .. seq .. ".json"
    write(request .. ".tmp", json({seq = seq, state = state, options = options}))
    assert(os.rename(request .. ".tmp", request))
    local reply = "reply-" .. seq .. ".txt"
    while true do
        local f = io.open(reply, "rb")
        if f then
            local choice = f:read("*a")
            f:close()
            assert(choice:match("^%d+%s*$"), "expected a numeric choice")
            return tonumber(choice)
        end
        PlayerWait()
    end
end

local missions = {found = MissionTypes.MISSION_FOUND, move = MissionTypes.MISSION_MOVE_TO, build = MissionTypes.MISSION_BUILD,
                  attack = MissionTypes.MISSION_MOVE_TO, shoot = MissionTypes.MISSION_RANGE_ATTACK,
                  skip = MissionTypes.MISSION_SKIP}

local function verify(order, state)
    local p = Players[state.player]
    local kind = order.kind
    if kind == "found" then
        local city = Map.GetPlot(order.x, order.y):GetPlotCity()
        return city and city:GetOwner() == state.player
    elseif kind == "attack" or kind == "shoot" then
        local unit = p:GetUnitByID(order.id)
        -- A melee attacker can die or capture an undefended civilian.
        return not unit or unit:GetNumAttacksMadeThisTurn() > order.attacks
               or (unit:GetX() == order.x and unit:GetY() == order.y)
    elseif kind == "bombard" then
        local city = p:GetCityByID(order.id)
        return city and not city:CanRangeStrikeAt(order.x, order.y)
    elseif kind == "build" then
        local unit = p:GetUnitByID(order.id)
        local plot = Map.GetPlot(order.x, order.y)
        local improvement = GameInfo.Improvements[GameInfo.Builds[order.item].ImprovementType]
        -- Chopping a forest or draining a marsh can be queued ahead of the improvement.
        local work = unit and GameInfo.Builds[unit:GetBuildType()]
        if order.feature and work and work.Type:match("^BUILD_REMOVE_") then
            for row in GameInfo.BuildFeatures({BuildType = work.Type, FeatureType = order.feature}) do
                if row.Remove == true or row.Remove == 1 then return true end
            end
        end
        return (unit and unit:GetBuildType() == order.item) or
               (improvement and plot:GetImprovementType() == improvement.ID)
    elseif kind == "free_tech" then
        return Teams[p:GetTeam()]:IsHasTech(order.id) and p:GetNumFreeTechs() < order.item
    elseif kind == "promote" then
        local u = p:GetUnitByID(order.id)
        return u and (u:IsHasPromotion(order.item) or not u:IsPromotionReady())
    elseif kind == "pantheon" then
        return p:HasCreatedPantheon()
    elseif kind == "move" or kind == "skip" then
        local u = p:GetUnitByID(order.id)
        if kind == "skip" then return u and not u:IsReadyToMove() end
        if u and not u:IsDelayedDeath() then
            return u:GetX() == order.x and u:GetY() == order.y
        end
        -- A ruins upgrade can replace the moving unit. A pre-existing stack mate
        -- on the destination is not evidence that the move succeeded.
        for _, v in ipairs(state.units) do
            if v.x == order.x and v.y == order.y and not order.previousIDs[v.id] then return true end
        end
        return false
    elseif kind == "train" or kind == "construct" then
        local city = p:GetCityByID(order.id)
        return city and (kind == "train" and city:GetProductionUnit() or city:GetProductionBuilding()) == order.item
    elseif kind == "research" then
        return p:GetCurrentResearch() == order.id
    elseif kind == "policy" then
        return p:HasPolicy(order.id)
    elseif kind == "branch" then
        return p:IsPolicyBranchUnlocked(order.id)
    end
    return false
end

return function(mode)
    local choose = mode == "external" and external or dofile("../opening.lua")
    local seq, last = 0, nil
    function PlayerStep()
        local s, options = inspect()
        assert(s.human and s.alive and s.active and s.autoplay == 0, "expected an active human")
        if last then
            assert(verify(last, s), "order did not take effect: " .. json(last))
        end
        -- No forced end-turn through a mandatory UI choice.
        if #options == 0 then
            assert(s.blocker == -1 and s.freeTechs == 0 and s.freePolicies == 0,
                   "unsupported end-turn blocker: " .. tostring(s.blocker))
            for _, u in ipairs(s.units) do assert(not u.ready, "unit still needs orders") end
            options[1] = {kind = "end"}
        end
        seq = seq + 1
        local i = choose(s, options, seq)
        local order = assert(options[i], "invalid selection for decision " .. seq)
        local kind = order.kind
        if kind == "attack" or kind == "shoot" then
            order.attacks = Players[s.player]:GetUnitByID(order.id):GetNumAttacksMadeThisTurn()
        end
        write("orders.jsonl", json({seq = seq, turn = s.turn, player = s.player, human = s.human,
              autoplay = s.autoplay, choice = i, order = order}), "ab")
        if kind == "move" then
            order.previousIDs = {}
            for _, u in ipairs(s.units) do order.previousIDs[u.id] = true end
        end
        if missions[kind] then
            local move = kind == "move" or kind == "attack" or kind == "shoot"
            PlayerOrder("mission", order.id, missions[kind], move and order.x or order.item or -1, move and order.y or -1)
        elseif kind == "bombard" then
            PlayerOrder(kind, order.id, order.x, order.y, TaskTypes.TASK_RANGED_ATTACK)
        else
            PlayerOrder(kind, order.id, order.item)
        end
        last = nil
        if kind ~= "end" then last = order end
    end
end
