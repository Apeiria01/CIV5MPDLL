-- What each barbarian king can do, measured on a flat piece of land (or a coast) that this script prepares in a running game.
-- Needs a database with Super Power and the Barbarian King mod. Pass this file twice:
--   --setup barbarian_king_abilities.lua --check barbarian_king_abilities.lua --steps 30
-- The kings belong to player 0 here, as after their capture. An earlier --setup file can set KING_ABILITY to run one test only:
-- vercingetorix, theodoric, arminius, rollo, alfred, genseric, modu, upgrades or keep. KING_ABILITY = "units" only creates the kings.
-- Save that game, load it and set KING_SAVED = true: the tests then use the kings from the save.
local id, BARB = GameInfoTypes, GameDefines.BARBARIAN_PLAYER
local HERO, RIVAL = 0, 1
local hero, barb, rival = Players[HERO], Players[BARB], Players[RIVAL]
local MOVE = GameDefines.MOVE_DENOMINATOR

if AbilityTest then
    local T = AbilityTest
    for _, line in ipairs(T.lines) do print("CHECK " .. line) end
    for _, name in ipairs(T.order) do assert(T.result[name] == "ok", name .. ": " .. tostring(T.result[name] or "did not finish")) end
    assert(#T.order > 0, "no test ran")
    if KING_SAVED then
        print("CHECK kings from the save: " .. (T.saved or 0))
        assert(T.saved == 8 or #T.order == 1 and T.saved == 1, "the tests did not use the kings from the save")
    end
    return
end
AbilityTest = {lines = {}, order = {}, result = {}}
local T = AbilityTest
local function say(...) T.lines[#T.lines + 1] = string.format(...) end
local function equal(got, want, what) if got ~= want then error(what .. ": expected " .. tostring(want) .. ", got " .. tostring(got), 2) end end
local function name(unit) return (GameInfo.Units[unit:GetUnitType()].Type:gsub("^UNIT_", "")) end

-- ------------------------------------------------------------------ the test ground
local function at(center, direction, steps)
    local p = center
    for _ = 1, steps or 1 do p = Map.PlotDirection(p:GetX(), p:GetY(), direction) end
    return p
end
local function around(center, range)
    local found = {}
    for i = 0, Map.GetNumPlots() - 1 do
        local p = Map.GetPlotByIndex(i)
        if Map.PlotDistance(center:GetX(), center:GetY(), p:GetX(), p:GetY()) <= range then found[#found + 1] = p end
    end
    return found
end
local taken = {}
local function apart(p, range)
    for _, q in ipairs(taken) do if Map.PlotDistance(p:GetX(), p:GetY(), q:GetX(), q:GetY()) < range then return false end end
    for slot = 0, GameDefines.MAX_CIV_PLAYERS do
        for city in Players[slot]:Cities() do if Map.PlotDistance(p:GetX(), p:GetY(), city:GetX(), city:GetY()) < 5 then return false end end
    end
    return p:GetX() > 5 and p:GetX() < Map.GetGridSize() - 6
end
local used = {}   -- kings from a save that a test has taken
local function clear(plots)
    for _, p in ipairs(plots) do
        for i = p:GetNumUnits() - 1, 0, -1 do
            local u = p:GetUnit(i)
            local who = u and KING_SAVED and u:GetOwner() == HERO and GameInfo.Units[u:GetUnitType()].Type:match("^UNIT_BARBARIAN_KING_(%u+)$")
            if who and who ~= "BURH" and not used[who] then   -- a later test needs him: move him to the other end of the map
                local far, most = nil, 0
                for j = 0, Map.GetNumPlots() - 1 do
                    local q = Map.GetPlotByIndex(j)
                    local away = Map.PlotDistance(p:GetX(), p:GetY(), q:GetX(), q:GetY())
                    if away > most and q:GetNumUnits() == 0 and not (q:IsMountain() or q:IsImpassable() or q:IsLake() or q:IsCity()) and q:GetOwner() == -1 and q:IsWater() == (u:GetDomainType() == DomainTypes.DOMAIN_SEA) then far, most = q, away end
                end
                u:SetXY(far:GetX(), far:GetY())
            elseif u then u:Kill() end
        end
        p:SetImprovementType(-1)
        if not p:IsWater() and not p:IsCity() then
            if p:GetOwner() ~= -1 then p:SetOwner(-1, -1, true, true) end
            p:SetFeatureType(-1)
            p:SetResourceType(-1, 0)
            if p:GetPlotType() ~= PlotTypes.PLOT_LAND then p:SetPlotType(PlotTypes.PLOT_LAND, false, false) end
            p:SetTerrainType(id.TERRAIN_GRASS, false, false)
            p:SetWOfRiver(false, FlowDirectionTypes.NO_FLOWDIRECTION)
            p:SetNWOfRiver(false, FlowDirectionTypes.NO_FLOWDIRECTION)
            p:SetNEOfRiver(false, FlowDirectionTypes.NO_FLOWDIRECTION)
        end
    end
end
-- Flat grass without owners, 3 tiles in every direction. The tests run one after the other and use the same place.
local ground
local function meadow()
    for i = 0, Map.GetNumPlots() - 1 do
        local p = Map.GetPlotByIndex(i)
        if not ground and not p:IsWater() and apart(p, 9) then
            local room = true
            for _, q in ipairs(around(p, 3)) do room = room and not (q:IsWater() or q:IsCity() or q:IsNaturalWonder() or q:GetOwner() ~= -1) end
            if room then ground = p; taken[#taken + 1] = p end
        end
    end
    clear(around(assert(ground, "no meadow on this map"), 4))
    return ground
end
-- A city site of the rival with sea next to it and enough land around it. Returns the land and the water tile.
local function coast()
    for i = 0, Map.GetNumPlots() - 1 do
        local p = Map.GetPlotByIndex(i)
        if not p:IsWater() and not p:IsMountain() and not p:IsImpassable() and p:GetOwner() == -1 and apart(p, 7) then
            local land, sea = 0, nil
            for direction = 0, 5 do
                local q = at(p, direction)
                if q and q:IsWater() and not q:IsLake() and q:GetFeatureType() == -1 and q:Area():GetNumTiles() > 20 then sea = sea or q
                elseif q and not q:IsWater() and not q:IsMountain() and not q:IsImpassable() then land = land + 1 end
            end
            if sea and land >= 3 then
                taken[#taken + 1] = p
                clear(around(p, 2))
                return p, sea
            end
        end
    end
    error("no coast on this map")
end
local function put(owner, kind, p)
    local unit = Players[owner]:InitUnit(id["UNIT_" .. kind], p:GetX(), p:GetY())
    assert(unit and unit:GetX() == p:GetX() and unit:GetY() == p:GetY(), "cannot place " .. kind)
    return unit
end
local function king(who, p)
    for unit in hero:Units() do
        if KING_SAVED and not used[who] and unit:GetUnitType() == id["UNIT_BARBARIAN_KING_" .. who] then
            used[who], T.saved = true, (T.saved or 0) + 1
            unit:SetXY(p:GetX(), p:GetY()); unit:SetDamage(0); unit:SetMoves(unit:MaxMoves()); unit:SetMadeAttack(false)
            assert(unit:GetX() == p:GetX() and unit:GetY() == p:GetY(), "cannot move the saved " .. who)
            return unit
        end
    end
    return put(HERO, "BARBARIAN_KING_" .. who, p)
end
local function go(unit, p) unit:PushMission(MissionTypes.MISSION_MOVE_TO, p:GetX(), p:GetY()) end
local function has(unit, promotion) return unit:IsHasPromotion(assert(id["PROMOTION_" .. promotion], promotion)) end
local function hurt(unit, left) unit:SetDamage(unit:GetMaxHitPoints() - left) end
local function wait(turns) for _ = 1, turns or 1 do coroutine.yield() end end
local function rest(...) for _, unit in ipairs({...}) do unit:SetMoves(0) end end   -- keeps the computer player from moving it

-- ------------------------------------------------------------------ the tests
local test = {}

function test.vercingetorix()
    local c = meadow()
    local v = king("VERCINGETORIX", c)
    equal(v:GetBaseCombatStrength(), 20, "strength alone")
    put(BARB, "BARBARIAN_WARRIOR", at(c, 0))            -- 6
    equal(v:GetBaseCombatStrength(), 20, "strength next to a warrior (0.6)")
    put(BARB, "HORSEMAN", at(c, 2, 2))                  -- 26, two tiles away
    equal(v:GetBaseCombatStrength(), 23, "strength with 32 points of enemies within 2 tiles")
    put(BARB, "HORSEMAN", at(c, 4, 3))                  -- three tiles away
    put(HERO, "HORSEMAN", at(c, 1))                     -- his own
    equal(v:GetBaseCombatStrength(), 23, "strength with a friend and a distant enemy")
    put(BARB, "SWORDSMAN", at(c, 3))                    -- 20
    equal(v:GetBaseCombatStrength(), 25, "strength with 52 points of enemies")
    assert(has(v, "BARBARIAN_KING") and v:GetMaxHitPoints() == 150, "150 HP expected")
    say("vercingetorix: 20 alone, 23 against 32, 25 against 52 points of enemies")
end

function test.theodoric()
    local c = meadow()
    local t = king("THEODORIC", c)
    local gifts, rest_ = {"SHOCK_1", "EXTRA_SIGHT_I", "MARCH"}, {"KNIGHT_COMBAT", "MORAL_WEAKEN_1", "RANGE", "CORPS_1", "SIGHT_PENALTY", "ANTI_AIR"}
    local function victim(p, owner)
        local foe = put(owner or BARB, "HORSEMAN", p)
        for _, g in ipairs(gifts) do foe:SetHasPromotion(id["PROMOTION_" .. g], true) end
        for _, g in ipairs(rest_) do foe:SetHasPromotion(id["PROMOTION_" .. g], true) end
        hurt(foe, 1)
        return foe
    end
    local foe = victim(at(c, 0))
    go(t, at(c, 0))
    assert(foe:IsDead() or foe:IsDelayedDeath() or foe:GetDamage() >= foe:GetMaxHitPoints() or at(c, 0):GetNumUnits() <= 1, "the enemy should be dead")
    for _, g in ipairs(gifts) do assert(has(t, g), "should have taken " .. g) end
    for _, g in ipairs(rest_) do assert(not has(t, g), "should not have taken " .. g) end
    -- The same when he is wild, is attacked and wins
    local d = put(BARB, "BARBARIAN_KING_THEODORIC", at(c, 3, 2))
    go(victim(at(c, 3, 3), HERO), at(c, 3, 2))
    for _, g in ipairs(gifts) do assert(has(d, g), "should have taken " .. g .. " in defense") end
    for _, g in ipairs(rest_) do assert(not has(d, g), "should not have taken " .. g .. " in defense") end
    -- Nobody else does that
    local s, other = put(HERO, "SWORDSMAN", at(c, 5, 2)), victim(at(c, 5, 3))
    go(s, at(c, 5, 3))
    for _, g in ipairs(gifts) do assert(not has(s, g), "a swordsman took " .. g) end
    say("theodoric: took %s and left %s, as attacker and as defender", table.concat(gifts, ", "), table.concat(rest_, ", "))
end

function test.arminius()
    local c = meadow()
    at(c, 0):SetFeatureType(id.FEATURE_FOREST)
    at(c, 0, 2):SetFeatureType(id.FEATURE_JUNGLE)
    at(c, 0, 2):SetPlotType(PlotTypes.PLOT_HILLS, false, false)
    at(c, 0, 3):SetFeatureType(id.FEATURE_FOREST)
    local wood = math.floor(MOVE * 34 / 100)
    local a = king("ARMINIUS", c)
    local full = a:MovesLeft()
    for i, p in ipairs({at(c, 0), at(c, 0, 2), at(c, 0, 3)}) do
        local before = a:MovesLeft()
        go(a, p)
        equal(a:GetPlot():GetX() .. "," .. a:GetPlot():GetY(), p:GetX() .. "," .. p:GetY(), "he should have entered woods " .. i)
        equal(before - a:MovesLeft(), wood, "movement spent on woods " .. i)
    end
    local h = put(HERO, "HORSEMAN", c)
    go(h, at(c, 0))
    local usual = h:MaxMoves() - h:MovesLeft()
    assert(usual > MOVE, "a horseman should need more than 1 movement for a forest, not " .. usual)
    h:Kill()
    assert(not has(a, "KING_AMBUSH"), "no ambush on the turn he arrives")
    rest(a)
    wait()
    assert(has(a, "KING_AMBUSH"), "he started the turn in a forest")
    a:SetXY(at(c, 0, 2):GetX(), at(c, 0, 2):GetY())   -- jungle
    rest(a)
    wait()
    assert(not has(a, "KING_AMBUSH"), "he started the turn in a jungle")
    a:SetXY(at(c, 0):GetX(), at(c, 0):GetY())
    rest(a)
    wait()
    assert(has(a, "KING_AMBUSH"), "he started the turn in a forest again")
    a:SetXY(c:GetX(), c:GetY())
    rest(a)
    wait()
    assert(not has(a, "KING_AMBUSH"), "he did not use the ambush, and started the next turn on open ground")
    a:Kill()
    -- 20 more damage, once. Fights have a random part, so compare the averages of several.
    local sum = {[false] = 0, [true] = 0}
    local ROUNDS = 12
    for i = 1, 2 * ROUNDS do
        local ambush = i % 2 == 0
        local me, foe = king("ARMINIUS", c), put(BARB, "INFANTRY", at(c, 2))
        if ambush then me:SetHasPromotion(id.PROMOTION_KING_AMBUSH, true) end
        go(me, at(c, 2))
        sum[ambush] = sum[ambush] + foe:GetDamage()
        if not me:IsDead() and not me:IsDelayedDeath() then
            assert(not has(me, "KING_AMBUSH"), "the ambush is good for one attack")
            assert(has(me, "KING_ARMINIUS"), "the ability itself stays")
            me:Kill()
        end
        foe:Kill()
    end
    local extra = (sum[true] - sum[false]) / ROUNDS
    say("arminius: woods cost %d of %d (a horseman pays %d), damage with ambush +%.1f on average", wood, MOVE, usual, extra)
    assert(extra > 16 and extra < 24, "the ambush should add 20 damage")
end

local function rivalCity(population)
    local p, sea = coast()
    local city = rival:InitCity(p:GetX(), p:GetY())
    assert(city, "no city for the rival")
    for i = p:GetNumUnits() - 1, 0, -1 do p:GetUnit(i):Kill() end
    city:SetPopulation(population, true)
    return city, p, sea
end
local function improved(center)
    local whole, pillaged = 0, 0
    for _, p in ipairs(around(center, 3)) do
        if p:GetOwner() == RIVAL and p:GetImprovementType() ~= -1 then
            if p:IsImprovementPillaged() then pillaged = pillaged + 1 else whole = whole + 1 end
        end
    end
    return whole, pillaged
end

function test.rollo()
    local city, p, sea = rivalCity(5)
    for direction = 0, 5 do
        local q = at(p, direction)
        if not q:IsWater() then q:SetOwner(RIVAL, city:GetID(), true, true); q:SetImprovementType(id.IMPROVEMENT_FARM) end
    end
    local farms = improved(p)
    assert(farms >= 3, "not enough farms")
    local r = king("ROLLO", sea)
    equal(r:GetMaxHitPoints(), 250, "maximum HP")
    r:SetBaseCombatStrength(6)                          -- at full strength the first attack takes a new city
    local left, gone, rounds = farms, 0, 0
    while left > 0 and rounds < 4 do
        rounds = rounds + 1
        city:SetDamage(0)
        r:SetDamage(120); r:SetMoves(r:MaxMoves()); r:SetMadeAttack(false)
        local gold = hero:GetGold()
        go(r, p)
        equal(p:GetPlotCity():GetOwner(), RIVAL, "owner of the city after the attack")
        local now, pillaged = improved(p)
        equal(pillaged - gone, math.min(2, left), "farms pillaged in attack " .. rounds)
        assert(hero:GetGold() > gold, "pillaging should bring gold")
        say("rollo: attack %d pillaged %d of %d farms, %d gold, damage 120 -> %d, city lost %d HP", rounds, pillaged - gone, left, hero:GetGold() - gold, r:GetDamage(), city:GetDamage())
        left, gone = now, pillaged
    end
    equal(left, 0, "farms left in the end")
    -- Nothing is left to pillage: the attack itself still works
    city:SetDamage(0); r:SetDamage(0); r:SetMoves(r:MaxMoves()); r:SetMadeAttack(false)
    go(r, p)
    assert(city:GetDamage() > 0, "the last attack should hurt the city")
    r:Kill()
end

function test.genseric()
    local capital = assert(hero:GetCapitalCity(), "player 0 has no capital")
    local city, p, sea = rivalCity(7)
    local g = king("GENSERIC", sea)
    equal(g:GetMaxHitPoints(), 250, "maximum HP")
    g:SetBaseCombatStrength(6)                          -- at full strength the first attack takes a new city
    local gold = hero:GetGold()
    go(g, p)
    equal(p:GetPlotCity():GetOwner(), RIVAL, "owner of the city after the first attack")
    local damage, loot = city:GetDamage(), hero:GetGold() - gold
    say("genseric: %d damage to the city brought %d gold", damage, loot)
    assert(damage > 0 and math.abs(loot - 3 * damage) <= 3, "he should steal 300% of the damage in gold")
    local before = capital:GetPopulation()
    city:SetDamage(city:GetMaxHitPoints() - 1)
    g:SetDamage(0); g:SetMoves(g:MaxMoves()); g:SetMadeAttack(false)
    go(g, p)
    local now = p:GetPlotCity()
    equal(now and now:GetOwner(), HERO, "owner of the captured city")
    equal(now:GetPopulation(), 1, "population of the captured city")
    equal(capital:GetPopulation() - before, 3, "people who moved from a city of 7 to the capital")
    say("genseric: city of 7 captured, 1 stays, capital %d -> %d", before, capital:GetPopulation())
end

function test.alfred()
    local c = meadow()
    local a = king("ALFRED", c)
    -- Arrows
    assert(a:IsCanAttackRanged() and a:Range() == 1, "he should have a ranged attack at range 1")
    equal(a:GetBaseRangedCombatStrength(), 20, "ranged strength")
    local near, far = put(BARB, "INFANTRY", at(c, 0)), put(BARB, "INFANTRY", at(c, 2, 2))
    assert(a:CanRangeStrikeAt(near:GetX(), near:GetY()), "should reach the tile next to him")
    assert(not a:CanRangeStrikeAt(far:GetX(), far:GetY()), "should not reach two tiles")
    a:PushMission(MissionTypes.MISSION_RANGE_ATTACK, near:GetX(), near:GetY())
    local shot = near:GetDamage()
    assert(shot > 0 and a:GetDamage() == 0, "an arrow should hurt only the enemy")
    a:SetMoves(a:MaxMoves()); a:SetMadeAttack(false)
    go(a, at(c, 0))
    assert(near:GetDamage() > shot and a:GetDamage() > 0, "he should still be able to fight hand to hand")
    near:Kill(); far:Kill()
    a:Kill()

    -- A burh on land that nobody owns
    a = king("ALFRED", c)
    local BUILD, CITADEL = id.BUILD_KING_BURH, id.IMPROVEMENT_CITADEL
    local function burh(p) for i = 0, p:GetNumUnits() - 1 do if p:GetUnit(i):GetUnitType() == id.UNIT_BARBARIAN_KING_BURH then return p:GetUnit(i) end end end
    assert(a:CanBuild(c, BUILD), "he should be able to build here")
    assert(not put(HERO, "SWORDSMAN", at(c, 4, 2)):CanBuild(at(c, 4, 2), BUILD), "nobody else can build a burh")
    a:PushMission(MissionTypes.MISSION_BUILD, BUILD)
    equal(c:GetImprovementType(), CITADEL, "improvement after one order")
    local fort = assert(burh(c), "no garrison")
    equal(fort:GetOwner(), HERO, "owner of the garrison")
    equal(fort:GetBaseCombatStrength(), 30, "strength of the garrison")
    assert(has(a, "KING_BURH_COOLDOWN") and not a:CanBuild(at(c, 1, 3), BUILD) and not a:CanBuild(at(c, 1, 3), BUILD, 1), "he has to wait before the next one")
    local built, freed = Game.GetGameTurn(), nil
    rest(a, fort)
    fort:SetDamage(60)
    wait()
    equal(fort:GetDamage(), 60, "50 HP lost and 50 regained outside the borders")
    rest(a, fort)
    wait()
    equal(fort:GetDamage(), 60, "the same on the next turn")
    -- He leaves: the garrison is lost after two turns, and the burh with it
    a:SetXY(at(c, 4, 1):GetX(), at(c, 4, 1):GetY())
    fort:SetDamage(0)
    rest(a, fort)
    wait()
    equal(fort:GetDamage(), 50, "50 HP lost without him")
    rest(a, fort)
    for _ = 1, 4 do
        wait()
        if not has(a, "KING_BURH_COOLDOWN") then freed = Game.GetGameTurn() break end
        rest(a)
    end
    assert(not burh(c) and c:GetImprovementType() ~= CITADEL, "the burh should fall without its garrison")
    assert(freed, "the cooldown never ended")
    equal(freed - built, 5, "turns between two burhs")

    -- On the land of others: only when at war with them
    local d = at(c, 4, 3)
    a:SetXY(d:GetX(), d:GetY()); a:SetMoves(a:MaxMoves())
    local us, them = Teams[hero:GetTeam()], rival:GetTeam()
    if not us:IsAtWar(them) then us:DeclareWar(them) end        -- the computer players may have made peace, and then he has to leave
    d:SetOwner(RIVAL, -1, true, true)
    assert(us:IsAtWar(them), "no war with the rival any more")
    assert(d:GetOwner() == RIVAL and a:GetX() == d:GetX() and a:GetY() == d:GetY(), "he should stand on the rival's land")
    assert(a:CanBuild(d, BUILD), "he should be able to build on enemy land")
    for slot = 2, GameDefines.MAX_MAJOR_CIVS - 1 do
        if Players[slot]:IsAlive() and not us:IsAtWar(Players[slot]:GetTeam()) then
            local neutral = at(c, 1, 2)
            neutral:SetOwner(slot, -1, true, true)
            assert(not a:CanBuild(neutral, BUILD), "he should not be able to build on neutral land")
            break
        end
    end
    a:PushMission(MissionTypes.MISSION_BUILD, BUILD)
    assert(d:GetImprovementType() == CITADEL and burh(d), "no burh on enemy land")
    say("alfred: shot for %d damage, burh of strength 30 held its HP with him, lost 50 without him and fell, next one after %d turns, also on enemy land", shot, freed - built)
end

function test.modu()
    local c = meadow()
    local m = king("MODU", c)
    local foes = {}
    for _, p in ipairs({at(at(c, 0), 5), at(at(c, 0, 2), 5), at(at(c, 0, 2), 1), at(at(c, 0, 3), 1)}) do foes[#foes + 1] = put(BARB, "SWORDSMAN", p) end
    local steps, shots, sum, learned = 0, 0, 0, m:GetExperience()
    for step = 1, 3 do
        local p, before, hits = at(c, 0, step), {}, 0
        for i, f in ipairs(foes) do before[i] = f:GetDamage() end
        go(m, p)
        equal(m:GetX() .. "," .. m:GetY(), p:GetX() .. "," .. p:GetY(), "place after step " .. step)
        for i, f in ipairs(foes) do
            local lost = f:GetDamage() - before[i]
            if lost > 0 then
                hits, sum = hits + 1, sum + lost
                equal(Map.PlotDistance(f:GetX(), f:GetY(), p:GetX(), p:GetY()), 1, "distance of the enemy who was hit")
            end
        end
        equal(hits, 1, "enemies hit after step " .. step)
        steps, shots = steps + 1, shots + hits
    end
    assert(not m:IsOutOfAttacks() and m:GetNumAttacksMadeThisTurn() == 0, "a shot on the move is no attack")
    equal(m:GetExperience(), learned, "experience after the shots")
    equal(m:GetDamage(), 0, "nobody should shoot back")
    -- One third of what a real shot does
    local target, real = foes[4], 0
    local ROUNDS = 10
    for _ = 1, ROUNDS do
        target:SetDamage(0)
        m:SetMoves(m:MaxMoves()); m:SetMadeAttack(false)
        m:PushMission(MissionTypes.MISSION_RANGE_ATTACK, target:GetX(), target:GetY())
        real = real + target:GetDamage()
    end
    local share = (sum / shots) / (real / ROUNDS) * 100
    say("modu: %d steps, %d shots of %.1f damage on average, %.0f%% of a real shot (%.1f)", steps, shots, sum / shots, share, real / ROUNDS)
    assert(share > 20 and share < 45, "a shot on the move should do about a third of the damage")
    -- He can kill that way. With nobody around nothing happens, and others do not shoot
    for _, f in ipairs(foes) do f:Kill() end
    local weak = put(BARB, "INFANTRY", at(c, 3, 2))
    hurt(weak, 1)
    m:SetXY(c:GetX(), c:GetY()); m:SetMoves(m:MaxMoves())
    weak:SetDamage(weak:GetMaxHitPoints() - 1)
    go(m, at(c, 3))
    local target_ = at(c, 3, 2)                         -- the dead stay until the next update
    for i = 0, target_:GetNumUnits() - 1 do assert(target_:GetUnit(i):IsDead() or target_:GetUnit(i):IsDelayedDeath(), "the wounded enemy should be dead") end
    equal(m:GetX() .. "," .. m:GetY(), at(c, 3):GetX() .. "," .. at(c, 3):GetY(), "he should go on after the kill")
    local other, foe = put(HERO, "CHARIOT_ARCHER", at(c, 5, 2)), put(BARB, "INFANTRY", at(at(c, 5), 4))
    go(other, at(c, 5))
    equal(foe:GetDamage(), 0, "damage by a chariot archer who passes by")
    m:Kill()
end

function test.units()
    local c, _, sea = meadow(), coast()
    local land = around(c, 1)
    for row in GameInfo.BarbarianKings() do
        local ship = GameInfo.Units[row.UnitType].Domain == "DOMAIN_SEA"
        for direction = 0, 5 do local q = ship and at(sea, direction); if q and q:IsWater() and not q:IsLake() and q:GetNumUnits() == 0 and q:GetFeatureType() == -1 then sea = q break end end
        rest(put(HERO, row.UnitType:gsub("^UNIT_", ""), ship and sea or table.remove(land)))
    end
end

-- Every king keeps the shared promotion and his own when he is upgraded, and the ability still works
function test.upgrades()
    local c, kept = meadow(), {}
    local _, _, sea = rivalCity(3)
    for row in GameInfo.BarbarianKings() do
        local who = row.Type:gsub("BARBARIAN_KING_", "")
        local ship = GameInfo.Units[row.UnitType].Domain == "DOMAIN_SEA"
        local old = king(who, ship and sea or c)
        equal(old:GetDomainType() == DomainTypes.DOMAIN_SEA, ship, who .. " at sea")
        local next = GameInfo.Unit_ClassUpgrades{UnitType = row.UnitType}().UnitClassType
        local kind = GameInfo.UnitClasses[next].DefaultUnit
        local new = assert(old:UpgradeTo(id[kind], true), who .. " cannot be upgraded")
        equal(name(new), (kind:gsub("^UNIT_", "")), "new kind of " .. who)
        assert(has(new, "BARBARIAN_KING") and has(new, "KING_" .. who), who .. " lost a promotion")
        if who == "VERCINGETORIX" then
            local foe = put(BARB, "INFANTRY", at(c, 0))
            equal(new:GetBaseCombatStrength(), 30 + 9, "strength of the upgraded Vercingetorix against 90")
            foe:Kill()
        elseif who == "ALFRED" then
            assert(new:IsCanAttackRanged() and new:GetBaseRangedCombatStrength() == 30 and new:CanBuild(c, id.BUILD_KING_BURH), "the upgraded Alfred lost his abilities")
        end
        kept[#kept + 1] = who .. "=" .. name(new)
        new:Kill()
    end
    equal(#kept, 8, "kings")
    say("upgrades: %s", table.concat(kept, ", "))
end

-- Nobody but his owner gets rid of a king: not a script that removes new units while he is upgraded, and not an empty treasury
function test.keep()
    local c, removing = meadow(), false
    GameEvents.UnitCreated.Add(function(who, unit) if removing and who == HERO then hero:GetUnitByID(unit):Kill(true) end end)
    local function upgrade(unit)
        removing = true
        local new = assert(unit:UpgradeTo(id.UNIT_LONGSWORDSMAN, true), "no upgrade")
        removing = false
        return new
    end
    assert(upgrade(put(HERO, "SWORDSMAN", at(c, 0))):IsDelayedDeath(), "the script should have removed an ordinary unit")
    local new = upgrade(king("THEODORIC", c))
    assert(not new:IsDelayedDeath() and has(new, "BARBARIAN_KING"), "the script removed the upgraded king")

    -- The weakest unit is disbanded first, and that would be him
    c = meadow()
    for unit in hero:Units() do if unit:IsCombatUnit() and unit:GetDomainType() == DomainTypes.DOMAIN_LAND then unit:Kill() end end
    local t, guards = king("THEODORIC", c), {}
    for direction = 0, 5 do for steps = 1, 2 do guards[#guards + 1] = put(HERO, "INFANTRY", at(c, direction, steps)) end end
    assert(guards[1]:GetBaseCombatStrength() > t:GetBaseCombatStrength(), "the king should be the weakest")
    local who, men, turns = t:GetID(), #guards, 0
    while men == #guards and turns < 15 do
        hero:SetGold(-1000)
        rest(t, unpack(guards))
        wait()
        turns, men = turns + 1, 0
        local alive = false
        for unit in hero:Units() do
            if unit:IsDelayedDeath() then -- disbanded just now
            elseif unit:GetID() == who then alive = true
            elseif unit:GetUnitType() == id.UNIT_INFANTRY then men = men + 1 end
        end
        assert(alive, "the king was disbanded")
    end
    hero:SetGold(0)
    assert(men < #guards, "nobody was disbanded")
    say("keep: a script could not remove him during an upgrade, and after %d turns without gold an infantry was disbanded, not he", turns)
end

-- ------------------------------------------------------------------ run them one after the other, at the start of player 0's turns
local ORDER = {"vercingetorix", "theodoric", "arminius", "rollo", "genseric", "modu", "upgrades", "alfred", "keep"}
if KING_ABILITY then ORDER = {KING_ABILITY} end
local last, current, begun = nil, 0, false
local running
GameEvents.PlayerDoTurn.Add(function(who)
    local turn = Game.GetGameTurn()
    if who ~= HERO or last == turn or not hero:GetCapitalCity() then return end
    last = turn
    if not begun then
        begun = true
        local us, them = Teams[hero:GetTeam()], rival:GetTeam()
        us:Meet(them, true)
        us:DeclareWar(them)
        assert(us:IsAtWar(them), "no war with the rival")
        T.order = ORDER
    end
    while true do
        if not running then
            current = current + 1
            if not ORDER[current] then return end
            running = coroutine.create(test[ORDER[current]])
        end
        local ok, problem = coroutine.resume(running)
        if ok and coroutine.status(running) ~= "dead" then return end   -- goes on next turn
        T.result[ORDER[current]], running = ok and "ok" or tostring(problem), nil
    end
end)
