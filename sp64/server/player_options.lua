return function()
    local id = Game.GetActivePlayer()
    local player = Players[id]
    local options = {}
    local state = {
        turn = Game.GetGameTurn(), player = id, autoplay = Game.GetAIAutoPlay(),
        human = player and player:IsHuman() or false, active = player and player:IsTurnActive() or false,
        alive = player and player:IsAlive() or false, cities = {}, units = {},
    }
    if not state.human or not state.alive or not state.active or state.autoplay ~= 0 then
        return state, options
    end

    local team = player:GetTeam()
    local tech = GameInfo.Technologies[player:GetCurrentResearch()]
    state.tech = tech and tech.Type or ""
    state.gold = player:GetGold()
    state.science = player:GetScience()
    state.culture = player:GetJONSCulture()
    state.nextPolicyCost = player:GetNextPolicyCost()
    state.freePolicies = player:GetNumFreePolicies()
    state.freeTechs = player:GetNumFreeTechs()
    state.faith = player:GetFaith()
    state.happiness = player:GetExcessHappiness()
    state.moveDenominator = GameDefines.MOVE_DENOMINATOR
    state.blocker = player:GetEndTurnBlockingType()

    local function describe(plot)
        local tile = {
            x = plot:GetX(), y = plot:GetY(),
            visible = plot:IsVisible(team), revealed = plot:IsRevealed(team),
        }
        if tile.revealed then
            tile.owner = plot:GetRevealedOwner(team)
            tile.terrain = GameInfo.Terrains[plot:GetTerrainType()].Type
            tile.hills = plot:IsHills()
            tile.mountain = plot:IsMountain()
            tile.river = plot:IsRiver()
        end
        -- Resources require both visibility and the team's discovery tech.
        if tile.visible then
            local feature = GameInfo.Features[plot:GetFeatureType()]
            local resource = GameInfo.Resources[plot:GetResourceType(team)]
            local improvement = GameInfo.Improvements[plot:GetImprovementType()]
            tile.improvement = improvement and improvement.Type
            tile.feature = feature and feature.Type
            tile.resource = resource and resource.Type
            tile.enemy = plot:IsVisibleEnemyUnit(id)
        end
        return tile
    end

    -- Keep existing improvements. Ask the unit for legality, including tech and cost.
    local function builds(unit, plot, tile)
        local list = {}
        if tile.visible and tile.owner == id and not tile.improvement and not plot:IsCity() then
            for _, key in ipairs({"BUILD_FARM", "BUILD_MINE", "BUILD_PLANTATION", "BUILD_CAMP",
                                   "BUILD_QUARRY", "BUILD_PASTURE"}) do
                local build = GameInfo.Builds[key]
                if build and unit:CanBuild(plot, build.ID, 0, 1) then list[#list + 1] = build end
            end
        end
        return list
    end

    local function unexplored(x, y)
        local count = 0
        for dir = 0, 5 do
            local plot = Map.PlotDirection(x, y, dir)
            if plot and not plot:IsRevealed(team) then count = count + 1 end
        end
        return count
    end

    local function targets(shooter, kind, radius)
        for dx = -radius, radius do
            for dy = -radius, radius do
                local p = Map.PlotXYWithRangeCheck(shooter:GetX(), shooter:GetY(), dx, dy, radius)
                if p and p:IsVisible(team) and p:IsVisibleEnemyUnit(id)
                    and shooter:CanRangeStrikeAt(p:GetX(), p:GetY()) then
                    options[#options + 1] = {kind = kind, id = shooter:GetID(), x = p:GetX(), y = p:GetY()}
                end
            end
        end
    end

    for unit in player:Units() do
        local plot = unit:GetPlot()
        if plot and not unit:IsDelayedDeath() and not unit:IsDead() then
            local u = {
                id = unit:GetID(), type = GameInfo.Units[unit:GetUnitType()].Type,
                x = plot:GetX(), y = plot:GetY(), moves = unit:GetMoves(), damage = unit:GetDamage(),
                ready = unit:IsReadyToMove(), busy = unit:IsBusy(), plot = describe(plot), neighbors = {},
                combat = unit:GetBaseCombatStrength(),
            }
            state.units[#state.units + 1] = u
            if unit:IsPromotionReady() then
                for promo in GameInfo.UnitPromotions() do
                    if unit:CanPromote(promo.ID, -1) then
                        options[#options + 1] = {kind = "promote", id = u.id, item = promo.ID, type = promo.Type}
                    end
                end
            end
            local work = GameInfo.Builds[unit:GetBuildType()]
            u.build = work and work.Type
            if u.ready and u.type == "UNIT_WORKER" then
                for _, build in ipairs(builds(unit, plot, u.plot)) do
                    if unit:CanStartMission(MissionTypes.MISSION_BUILD, build.ID, -1) then
                        options[#options + 1] = {kind = "build", id = u.id, item = build.ID,
                            x = u.x, y = u.y, type = build.Type, feature = u.plot.feature}
                    end
                end
            end
            if u.ready and unit:CanStartMission(MissionTypes.MISSION_FOUND, -1, -1) then
                options[#options + 1] = {kind = "found", id = u.id, x = u.x, y = u.y}
            end
            if u.ready and unit:CanRangeStrike() then targets(unit, "shoot", unit:Range()) end
            for dir = 0, 5 do
                local nextPlot = Map.PlotDirection(u.x, u.y, dir)
                if nextPlot then
                    local tile = describe(nextPlot)
                    u.neighbors[#u.neighbors + 1] = tile
                    -- Only attack a visible enemy, never declare war implicitly.
                    if u.ready and tile.enemy and unit:IsCanAttackWithMoveNow()
                        and unit:CanMoveOrAttackInto(nextPlot, 0, 1)
                        and unit:CanStartMission(MissionTypes.MISSION_MOVE_TO, tile.x, tile.y) then
                        options[#options + 1] = {kind = "attack", id = u.id, x = tile.x, y = tile.y}
                    end
                    if u.ready and tile.visible and not tile.enemy
                        and unit:CanMoveThrough(nextPlot) and unit:CanMoveOrAttackInto(nextPlot, 0, 1)
                        and unit:CanStartMission(MissionTypes.MISSION_MOVE_TO, tile.x, tile.y) then
                        options[#options + 1] = {
                            kind = "move", id = u.id, x = tile.x, y = tile.y, fog = unexplored(tile.x, tile.y),
                            canImprove = u.type == "UNIT_WORKER" and #builds(unit, nextPlot, tile) > 0 or nil,
                        }
                    end
                end
            end
            if u.ready and unit:CanStartMission(MissionTypes.MISSION_SKIP, -1, -1) then
                options[#options + 1] = {kind = "skip", id = u.id}
            end
        end
    end

    -- Offer new choices without overwriting existing production and research queues.
    for city in player:Cities() do
        local c = {
            id = city:GetID(), x = city:GetX(), y = city:GetY(), population = city:GetPopulation(),
            name = city:GetName(), production = "", puppet = city:IsPuppet(),
        }
        state.cities[#state.cities + 1] = c
        c.damage = city:GetDamage()
        if city:CanRangeStrikeNow() then
            targets(city, "bombard", city.GetBombardRange and city:GetBombardRange() or 2)
        end
        if city:IsProduction() then
            local item = GameInfo.Units[city:GetProductionUnit()] or GameInfo.Buildings[city:GetProductionBuilding()]
            c.production = item and item.Type or city:GetProductionNameKey()
            c.turns = city:GetProductionTurnsLeft()
        elseif not c.puppet and not city:IsProductionAutomated() then
            for unit in GameInfo.Units() do
                if city:CanTrain(unit.ID) then
                    options[#options + 1] = {kind = "train", id = c.id, item = unit.ID, type = unit.Type}
                end
            end
            for building in GameInfo.Buildings() do
                if city:CanConstruct(building.ID) then
                    options[#options + 1] = {kind = "construct", id = c.id, item = building.ID, type = building.Type}
                end
            end
        end
    end
    if state.freeTechs > 0 then
        for row in GameInfo.Technologies() do
            if player:CanResearchForFree(row.ID) then
                options[#options + 1] = {kind = "free_tech", id = row.ID, type = row.Type, item = state.freeTechs}
            end
        end
    elseif not tech and #state.cities > 0 then
        for row in GameInfo.Technologies() do
            if player:CanResearch(row.ID) then
                options[#options + 1] = {kind = "research", id = row.ID, type = row.Type}
            end
        end
    end
    if #state.cities > 0 and player:CanCreatePantheon(true) then
        for _, belief in ipairs(Game.GetAvailablePantheonBeliefs(id)) do
            options[#options + 1] = {kind = "pantheon", id = belief, type = GameInfo.Beliefs[belief].Type}
        end
    end
    for branch in GameInfo.PolicyBranchTypes() do
        if not player:IsPolicyBranchUnlocked(branch.ID) and player:CanUnlockPolicyBranch(branch.ID) then
            options[#options + 1] = {kind = "branch", id = branch.ID, type = branch.Type}
        end
    end
    for policy in GameInfo.Policies() do
        if player:CanAdoptPolicy(policy.ID) and not player:IsPolicyBlocked(policy.ID) then
            options[#options + 1] = {kind = "policy", id = policy.ID, type = policy.Type}
        end
    end
    return state, options
end
