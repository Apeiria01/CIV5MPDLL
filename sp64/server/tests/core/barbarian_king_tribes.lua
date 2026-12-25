-- The tribes of the barbarian kings at war, measured on a flat map that this script makes of a new game before its first turn.
-- Needs a database with the Barbarian King mod whose only kings are THEODORIC, VERCINGETORIX and ARMINIUS (or only ROLLO, for the tests
-- with ships). There are no barbarians but those of this script if these Defines are changed: BARBARIAN_CITY_START_TURN=0,
-- BARBARIAN_CITY_CHANCE_PERCENT=100, BARBARIAN_CITY_UNIT_PRODUCTION_MODIFIER=0, BARBARIAN_CAMP_ODDS_OF_NEW_CAMP_SPAWNING=0. The capitals
-- of the civilizations are out of reach with BARBARIAN_INVASION_RANGE=12 and BARBARIAN_INVASION_FAR_RANGE=0. Pass this file twice:
--   --spec barbarian_king_tribes.json --setup barbarian_king_tribes.lua --check barbarian_king_tribes.lua --steps 700
-- An earlier --setup file can set KING_TEST = {"invade", "burn"} to run only these tests. Some need other settings:
-- "capital", "relocate" or "cross" BARBARIAN_INVASION_FAR_RANGE=20, and "closer" BARBARIAN_INVASION_TRIBES_PER_CITY=1.
-- "discount" is of most interest on HANDICAP_DEITY.
-- The tests from "keep" to "burnt" and those of turncoats change who owns the cities on the map, so run each of them alone. Their kings keep their cities, which
-- needs BARBARIAN_TRIBE_RAGING_KEEPS_CITIES=1. "crowd" needs BARBARIAN_TRIBE_TURNCOAT_WITHIN_LIMIT=0, and "room" 1. The human gets the empire with --player opening.
-- The tests from "spoils" to "growth" are about plunder, which needs BARBARIAN_TRIBE_RAGING_PLUNDER=1. Run them alone, too.
local id, SET, BARB = GameInfoTypes, GameDefines, GameDefines.BARBARIAN_PLAYER
local HERO, RIVAL, OTHER, TOWN = 0, 1, 2, nil   -- three civilizations and a city-state
for slot = SET.MAX_CIV_PLAYERS - 1, SET.MAX_MAJOR_CIVS, -1 do if Players[slot]:IsAlive() then TOWN = slot end end
local barb = Players[BARB]
local GATHER, RAID, INVADE = 0, 1, 2   -- CvBarbarianTribes::Strategy
local MARCH, ATTACK = 0, 1             -- CvBarbarianTribes::Phase

if TribeTest then
    local T = TribeTest
    for _, line in ipairs(T.lines) do print("CHECK " .. line) end
    for _, name in ipairs(T.order) do assert(T.result[name] == "ok", name .. ": " .. tostring(T.result[name] or "did not finish")) end
    assert(#T.order > 0, "no test ran")
    return
end
TribeTest = {lines = {}, order = {}, result = {}}
local T = TribeTest
local function say(...) T.lines[#T.lines + 1] = string.format(...) end
local function equal(got, want, what) if got ~= want then error(what .. ": expected " .. tostring(want) .. ", got " .. tostring(got) .. " on turn " .. Game.GetGameTurn(), 2) end end
local function scaled(turns) return math.floor((turns * GameInfo.GameSpeeds[Game.GetGameSpeedType()].ConstructPercent + 50) / 100) end

-- ------------------------------------------------------------------ the map: grass in the north, sea in the south
local W, H = Map.GetGridSize()
local X, Y = math.floor(W / 2), math.floor(H / 2)
local function at(dx, dy) return (assert(Map.GetPlot((X + dx) % W, Y + dy), "the map is too small")) end
local function far(a, b) return Map.PlotDistance(a:GetX(), a:GetY(), b:GetX(), b:GetY()) end
local function ring(center, distance, water)
    local found = {}
    for i = 0, Map.GetNumPlots() - 1 do
        local p = Map.GetPlotByIndex(i)
        if far(center, p) == distance and p:IsWater() == (water or false) then found[#found + 1] = p end
    end
    return found
end
local HOME, SECOND, TARGET, NEXT = at(0, 0), at(2, 6), at(8, 0), at(8, 5)   -- the cities of two kings, and places for cities that they attack
local TOWNPLOT = at(-8, 0)                                                     -- the capital of the city-state, as far away as the target
local function bare(p, water)
    p:SetImprovementType(-1)
    p:SetFeatureType(-1)
    p:SetResourceType(-1, 0)
    for _, river in ipairs({"SetWOfRiver", "SetNWOfRiver", "SetNEOfRiver"}) do p[river](p, false, FlowDirectionTypes.NO_FLOWDIRECTION) end
    p:SetPlotType(water and PlotTypes.PLOT_OCEAN or PlotTypes.PLOT_LAND, false, false)
    p:SetTerrainType(water and id.TERRAIN_COAST or id.TERRAIN_GRASS, false, false)
end
for i = 0, Map.GetNumPlots() - 1 do local p = Map.GetPlotByIndex(i); if p:GetY() >= Y then bare(p) end end
assert(TOWN, "no city-state")
for i, slot in ipairs({OTHER, RIVAL, HERO, TOWN}) do
    local p = ({at(-15, 2), at(-18, 6), at(-18, 10), TOWNPLOT})[i]
    assert(Players[slot]:IsAlive(), "no player " .. slot)
    Players[slot]:InitCity(p:GetX(), p:GetY())
end

-- Every unit that this script places. All others leave the map, and those of the barbarians are written down: the free ones and those
-- that their cities trained
local mine, arrivals = {}, {}
local function name(unit) return unit:GetOwner() .. ":" .. unit:GetID() end
local spared                       -- the units of this player stay
local function tidy()
    for _, k in ipairs(Game.GetBarbarianKings()) do mine[BARB .. ":" .. k.UnitID] = true end
    for slot = 0, BARB do
        local extra = {}
        for unit in Players[slot]:Units() do if not mine[name(unit)] and slot ~= spared then extra[#extra + 1] = unit end end
        for _, unit in ipairs(extra) do
            if slot == BARB then arrivals[#arrivals + 1] = {turn = Game.GetGameTurn(), kind = unit:GetUnitType(), tribe = unit:GetBarbarianTribe(), sea = unit:GetDomainType() == DomainTypes.DOMAIN_SEA, plot = unit:GetPlot()} end
            unit:Kill()
        end
    end
end
tidy()
for i = 0, Map.GetNumPlots() - 1 do local p = Map.GetPlotByIndex(i); if p:GetY() < Y then bare(p, true) end end
Map.RecalculateAreas()
-- Mountains around the city-state keep the tribes away from it, except in its own test. Without them it is as easy to reach as the target
local walled = false
local function wall(up)
    for direction = 0, DirectionTypes.NUM_DIRECTION_TYPES - 1 do
        local p = Map.PlotDirection(TOWNPLOT:GetX(), TOWNPLOT:GetY(), direction)
        bare(p, not up and p:GetY() < Y)
        if up then p:SetPlotType(PlotTypes.PLOT_MOUNTAIN, false, false) end
    end
    Map.RecalculateAreas()
    walled = up
end
wall(true)
HOME:SetImprovementType(id.IMPROVEMENT_BARBARIAN_CAMP)

-- ------------------------------------------------------------------ helpers. Tests run when the barbarians' turn begins
local upkeep                       -- done at the beginning of every turn of the barbarians
local strikes = {}                 -- who attacked a city this turn, in order
local function now() return Game.GetGameTurn() end
local function tribe(home)
    for _, k in ipairs(Game.GetBarbarianKings()) do
        local city = barb:GetCityByID(k.CityID)
        if city and city:GetX() == (home or HOME):GetX() and city:GetY() == (home or HOME):GetY() then return k end
    end
    error("no king at " .. (home or HOME):GetX() .. "," .. (home or HOME):GetY(), 2)
end
local function king(home) return barb:GetUnitByID(tribe(home).UnitID) end
-- One turn of the barbarians. Returns what the tribe is doing after it
local function turn(home)
    if upkeep then upkeep() end
    strikes = {}
    coroutine.yield("dusk")
    T.gold = Players[RIVAL]:GetGold()   -- before the rival's own turn changes it
    local k = tribe(home)
    coroutine.yield("dawn")
    return k
end

-- Units die during these tests, so the script keeps their IDs
local function live(piece) return Players[piece.owner]:GetUnitByID(piece.id) end
local function health(unit) return unit:GetMaxHitPoints() - unit:GetDamage() end
local function heal(unit, hp) if unit then unit:SetDamage(unit:GetMaxHitPoints() - (hp or unit:GetMaxHitPoints())) end end
local function healall(pieces) for _, piece in ipairs(pieces) do heal(live(piece)) end end
local function power(unit, strength) if unit:IsCanAttackRanged() then unit:SetBaseRangedCombatStrength(strength) else unit:SetBaseCombatStrength(strength) end end
local function put(owner, kind, p, strength, hp)
    local unit = Players[owner]:InitUnit(assert(id["UNIT_" .. kind], kind), p:GetX(), p:GetY())
    assert(unit and unit:GetX() == p:GetX() and unit:GetY() == p:GetY(), "cannot place " .. kind)
    mine[name(unit)] = true
    if strength then power(unit, strength) end
    if hp then heal(unit, hp) end
    return {owner = owner, id = unit:GetID()}
end
local function remove(piece) mine[piece.owner .. ":" .. piece.id] = nil; if live(piece) then live(piece):Kill() end end
-- One of the king's tribe, and as many of them around his city as there are numbers, as close as there is room from two tiles on
local function member(kind, p, strength, hp, home)
    local piece = put(BARB, kind or "BARBARIAN_WARRIOR", p, strength)
    live(piece):SetBarbarianTribe(tribe(home).Tribe)
    heal(live(piece), hp)
    return piece
end
local function troops(strengths, home, kind, water)
    local places, pieces = {}, {}
    for distance = 2, 6 do for _, p in ipairs(ring(home or HOME, distance, water)) do if p:GetNumUnits() == 0 and not p:IsCity() then places[#places + 1] = p end end end
    for i, strength in ipairs(strengths) do pieces[i] = member(kind, assert(places[i], "no room"), strength, nil, home) end
    return pieces
end
local function many(count, strength) local list = {}; for i = 1, count do list[i] = strength end return list end
local LEVEL = GameInfo.HandicapInfos[Game.GetHandicapType()]
local LIMIT = SET.BARBARIAN_TRIBE_MAX_UNITS + LEVEL.BarbarianTribeMaxUnitsChange   -- the units of a tribe
local AGAINST_CITIES = SET.BARBARIAN_TRIBE_CITY_ATTACK_MODIFIER + LEVEL.BarbarianTribeCityAttackChange
local ARMY = SET.BARBARIAN_INVASION_MIN_UNITS + SET.BARBARIAN_TRIBE_GUARDS   -- enough for an invasion, and for a raid
local BAND = SET.BARBARIAN_RAID_MIN_UNITS + SET.BARBARIAN_TRIBE_GUARDS
local function found(owner, p)
    local city = Players[owner]:InitCity(p:GetX(), p:GetY())
    assert(city and p:IsCity(), "cannot found a city")
    return city
end
-- The city that the tribes attack. It is a fortress if nobody should beat it in one turn
local function target(fortress)
    local city = TARGET:GetPlotCity() or found(RIVAL, TARGET)
    for _, building in ipairs({"CASTLE", "WALLS", "ARSENAL", "MILITARY_BASE"}) do city:SetNumRealBuilding(id["BUILDING_" .. building], fortress and 1 or 0) end
    return city
end
-- The hit points that a city loses when this unit attacks it
local function blow(unit, city) return unit:GetCombatDamage(unit:GetMaxAttackStrength(unit:GetPlot(), city:Plot(), nil), city:GetStrengthValue(), unit:GetDamage(), false, false, true) end
-- Make these units so strong that the king and as many of them as find a place beside the city take 70 % of its hit points in a turn.
-- They go for it, but do not get it if it heals completely in between
local function siege(pieces, city)
    local strength = 1
    while true do
        for _, piece in ipairs(pieces) do power(live(piece), strength + 1) end
        if (blow(king(), city) + 7 * blow(live(pieces[1]), city)) * 100 > city:GetMaxHitPoints() * 70 then break end
        strength = strength + 1
        assert(strength < 999, "the city is too strong")
    end
    for _, piece in ipairs(pieces) do power(live(piece), strength) end
    return strength
end
-- A king keeps away from a fortress if its answer costs him more than his blow costs the city. This makes him strong enough for a turn
local function bold(city)
    local unit, strength = king(), king():GetBaseCombatStrength()
    local function answer() return unit:GetCombatDamage(city:GetStrengthValue(), unit:GetMaxAttackStrength(unit:GetPlot(), city:Plot(), nil), city:GetDamage(), false, true, false) end
    while blow(unit, city) < answer() do strength = strength + 1; unit:SetBaseCombatStrength(strength) end
end
local function farm(p, owner, kind)
    if p:GetOwner() ~= owner then p:SetOwner(owner, Players[owner]:GetCapitalCity():GetID(), true, true) end
    p:SetImprovementType(id["IMPROVEMENT_" .. (kind or "FARM")])
    return p
end
local function has(list, piece) for _, unit in ipairs(list) do if unit == piece.id then return true end end return false end
local function same(units, pieces)
    for _, piece in ipairs(pieces) do if not has(units, piece) then return false end end
    return #units == #pieces
end
local function count(pieces, check) local n = 0; for _, piece in ipairs(pieces) do if live(piece) and check(live(piece)) then n = n + 1 end end return n end
-- Go on until this is true
local function wait(limit, check, what)
    for _ = 1, limit do local k = turn(); if check(k) then return k end end
    error(what .. " did not happen within " .. limit .. " turns, strategy " .. tribe().Strategy .. " phase " .. tribe().Phase, 2)
end
-- A bay between the king's city and the one that he attacks. The way on land is twice as long, and units that can swim must take it too
local flooded = false
local function bay(water)
    for dx = 3, 4 do for dy = 0, 8 do bare(at(dx, dy), water) end end
    Map.RecalculateAreas()
    flooded = water
end
-- The king's city and the target on two islands, with a narrow sea between them
local islands = false
local function strait(water)
    for i = 0, Map.GetNumPlots() - 1 do
        local p = Map.GetPlotByIndex(i)
        if p:GetY() >= Y and (far(p, HOME) == 5 or far(p, TARGET) == 3) then bare(p, water) end
    end
    Map.RecalculateAreas()
    islands = water
end
local function swim(unit) unit:SetHasPromotion(id.PROMOTION_EMBARKATION, true) end
-- The city of the second king. At slow speeds a camp needs some luck to become one
local function another()
    for _ = 1, 30 do
        if SECOND:IsCity() then return end
        SECOND:SetImprovementType(id.IMPROVEMENT_BARBARIAN_CAMP)
        turn()
    end
    error("no second king")
end
-- An empty stage, and a king who stands in his city with all his hit points and is ready for a campaign
local function clean()
    upkeep, T.train, T.purge = nil, nil, nil
    if flooded then bay(false) end
    if islands then strait(false) end
    if not walled then wall(true) end
    king():SetHasPromotion(id.PROMOTION_EMBARKATION, false)
    for key in pairs(mine) do mine[key] = nil end
    tidy()
    for i = 0, Map.GetNumPlots() - 1 do
        local p = Map.GetPlotByIndex(i)
        local city = p:GetPlotCity()
        if p:GetImprovementType() ~= -1 then p:SetImprovementType(-1) end
        if city and city:GetOwner() < TOWN and not city:IsCapital() and far(p, TARGET) > 0 then city:Kill() end
    end
    target(true):SetDamage(0)
    for _ = 1, 99 do
        heal(king())
        local k = tribe()
        if k.Strategy == GATHER and now() >= k.NextTurn and far(king():GetPlot(), HOME) == 0 then arrivals = {}; return end
        turn()
    end
    error("the king did not come to rest")
end

-- ------------------------------------------------------------------ the tests
local test = {}

-- Barbarians cannot enter the land of others at first, so there is no campaign before they can
function test.release()
    local border = farm(ring(TARGET, 3)[1], RIVAL)
    local t = troops(many(ARMY, 300))
    local closed = 0
    while not live(t[3]):CanMoveThrough(border) do
        equal(turn().Strategy, GATHER, "strategy while the borders are closed")
        closed = closed + 1
        assert(closed <= 99, "the borders never open")
    end
    local k = turn()
    equal(k.Strategy, INVADE, "strategy once the borders are open")
    say("release: no campaign for %d turns, the first one on turn %d", closed, k.PhaseTurn)
end

-- Units that the king's city trains belong to his tribe, and others do not. It stops at the limit, wherever they are
function test.birth()
    local stranger = put(BARB, "BARBARIAN_WARRIOR", ring(HOME, 2)[1], 20)
    T.train = true
    for _ = 1, 4 do turn() end
    assert(#arrivals >= 2, "the city trained " .. #arrivals .. " units in 4 turns")
    for _, a in ipairs(arrivals) do equal(a.tribe, tribe().Tribe, "tribe of a unit that the city trained") end
    equal(live(stranger):GetBarbarianTribe(), -1, "tribe of another barbarian")
    local trained = #arrivals
    local places = {}
    for distance = 5, 7 do for _, p in ipairs(ring(HOME, distance)) do if p:GetNumUnits() == 0 and not p:IsCity() then places[#places + 1] = p end end end
    for i = 1, LIMIT do member(nil, assert(places[i], "no room"), 1) end
    turn()   -- the one that the city has begun
    turn()
    arrivals = {}
    for _ = 1, 3 do turn() end
    equal(#arrivals, 0, "units trained at the limit")
    say("birth: %d units trained in 4 turns", trained)
end

-- Troops who march side by side do not slow each other down, as ordinary barbarians do
function test.ranks()
    local from, to = at(-3, 9), at(-2, 9)
    for _, p in ipairs(ring(from, 1)) do if far(p, to) == 1 then member(nil, p) end end
    local function step(follows)
        local piece = member(nil, from)
        local unit = live(piece)
        if not follows then unit:SetBarbarianTribe(-1) end
        local before = unit:MovesLeft()
        unit:PushMission(MissionTypes.MISSION_MOVE_TO, to:GetX(), to:GetY())
        equal(far(unit:GetPlot(), to), 0, "tiles left to go")
        local left = unit:MovesLeft()
        remove(piece)
        return before - left, left
    end
    equal(step(true), SET.MOVE_DENOMINATOR, "the cost of a step between his own")
    equal(select(2, step(false)), 0, "moves left after the same step for one who follows no king")
end

-- With one unit too few they stay around the city. With another one they go and pillage, and the guards stay
function test.gather()
    farm(ring(TARGET, 2)[1], RIVAL)
    local t = troops(many(BAND - 1, 30))
    put(BARB, "BARBARIAN_WARRIOR", ring(HOME, 3)[1], 30)   -- a barbarian of no tribe does not count
    equal(turn().Strategy, GATHER, "strategy with one unit too few")
    turn()
    for i, piece in ipairs(t) do local away = far(live(piece):GetPlot(), HOME); assert(away >= 2 and away <= 3, "unit " .. i .. " waits " .. away .. " tiles from the city") end
    t[#t + 1] = member(nil, ring(HOME, 3)[2], 30)
    local k = turn()
    equal(k.Strategy, RAID, "strategy with enough units")
    equal(#k.Units, SET.BARBARIAN_RAID_MIN_UNITS, "raiders")
    equal(k.TargetPlayer, RIVAL, "target")
end

-- Enough of them go for a city that they can take, led by the king. Those furthest from it stay as guards
function test.invade()
    local city = target(true)
    local t = troops(many(ARMY - 1, 300))
    equal(turn().Strategy, GATHER, "strategy with one unit too few")
    t[#t + 1] = member(nil, ring(HOME, 3)[1], 300)
    siege(t, city)
    local ways, turns = {}, now()
    for i, piece in ipairs(t) do ways[i] = far(live(piece):GetPlot(), TARGET) end
    local k = turn()
    equal(k.Strategy, INVADE, "strategy")
    equal(k.Phase, MARCH, "phase")
    equal(k.PhaseTurn, turns, "start")
    equal(k.CommitUntil, turns + scaled(SET.BARBARIAN_INVASION_COMMIT_TURNS), "they keep it up until")
    equal(k.TargetPlayer, RIVAL, "target")
    equal(k.TargetCityID, city:GetID(), "target city")
    equal(#k.Units, SET.BARBARIAN_INVASION_MIN_UNITS, "troops")
    local nearest, farthest = 99, 0
    for i, piece in ipairs(t) do if has(k.Units, piece) then farthest = math.max(farthest, ways[i]) else nearest = math.min(nearest, ways[i]) end end
    assert(nearest >= farthest - 1, "a guard stands " .. nearest .. " tiles from the target and one of the troops " .. farthest)
    equal(far(Map.GetPlotByIndex(k.LandMeeting), TARGET), SET.BARBARIAN_TRIBE_MEETING_DISTANCE, "from the meeting place to the city")
    k = wait(12, function(k) return k.Phase == ATTACK end, "the attack")
    assert(far(king():GetPlot(), TARGET) <= SET.BARBARIAN_TRIBE_MEETING_DISTANCE + 1, "the king stays behind")
    say("invade: they march for %d turns", now() - turns)
end

-- Nobody goes for a city that they cannot take, if there is nothing to pillage around it either
function test.weak()
    troops(many(ARMY, 2))
    for _ = 1, 3 do equal(turn().Strategy, GATHER, "strategy") end
end

-- A raid takes what is there, leaves the city alone and ends. Pillaging brings a free unit, but only one per turn
function test.raid()
    local city = target(true)
    local farms = {farm(ring(TARGET, 2)[1], RIVAL), farm(ring(TARGET, 2)[2], RIVAL), farm(ring(TARGET, 3)[3], RIVAL), farm(ring(TARGET, 3)[4], RIVAL)}
    local t = troops(many(BAND, 40))
    local worker = put(RIVAL, "WORKER", ring(TARGET, 2)[3])
    upkeep = function() healall(t); heal(king()) end
    local hurt, left, days = 0, #farms, 0
    local function watch(k)
        hurt = math.max(hurt, city:GetDamage())
        local still = 0
        for _, f in ipairs(farms) do if not f:IsImprovementPillaged() then still = still + 1 end end
        if still < left then days = days + 1 end
        left = still
        return k
    end
    equal(watch(turn()).Strategy, RAID, "strategy")
    local k = wait(12, function(k) return watch(k).Phase == ATTACK end, "the attack")
    local attack = k.PhaseTurn
    while k.Strategy == RAID do k = watch(turn()) end
    assert((left == 0 and not live(worker)) or now() - 1 - attack >= scaled(SET.BARBARIAN_RAID_TURNS), "the raid ended too early, " .. left .. " farms are left")
    equal(hurt, 0, "damage of the city")
    equal(k.NextTurn, now() - 1 + scaled(SET.BARBARIAN_TRIBE_PAUSE_TURNS), "next campaign")
    equal(#arrivals, days * SET.BARBARIAN_TRIBE_PILLAGE_UNITS, "free units for " .. days .. " turns with pillaging")
    for _, a in ipairs(arrivals) do equal(a.tribe, k.Tribe, "tribe of a free unit") end
    say("raid: %d farms in %d turns, %d free units", #farms - left, now() - attack, #arrivals)
end

-- What a unit of the tribe is worth, compared to the same one without a tribe: against this unit of somebody, or against a city
local function bonus(unit, against)
    local city = against.GetPopulation ~= nil
    local there = city and against:Plot() or against:GetPlot()
    local function worth() return unit:GetMaxAttackStrength(unit:GetPlot(), there, not city and against or nil) end
    local with, whose = worth(), unit:GetBarbarianTribe()
    unit:SetBarbarianTribe(-1)
    local without = worth()
    unit:SetBarbarianTribe(whose)
    return math.floor((with - without) / unit:GetBaseCombatStrength() + 0.5)
end

-- They burn the city and go on with the next one of the same civilization. Each makes all of them stronger for good, and brings a unit
function test.burn(full)
    target(false)
    local near = found(RIVAL, NEXT)
    found(OTHER, at(0, 10))   -- as close, but another civilization
    local t = troops(many(full and LIMIT or ARMY, full and 180 or 120))
    local bystander = put(HERO, "WARRIOR", at(-10, 8), 20)
    local before, level = tribe().Burned, function() return math.min(tribe().Burned, SET.BARBARIAN_TRIBE_BURN_MAX_LEVEL) end
    local base, kingly = live(t[1]):GetMaxHitPoints() - level() * SET.BARBARIAN_TRIBE_BURN_HIT_POINTS, king():GetMaxHitPoints() - level() * SET.BARBARIAN_TRIBE_BURN_HIT_POINTS
    equal(bonus(live(t[1]), near), AGAINST_CITIES + level() * SET.BARBARIAN_TRIBE_BURN_STRENGTH, "bonus against a city")
    upkeep = function() healall(t); heal(king()); barb:GetCityByID(tribe().CityID):SetDamage(0) end
    local start = now()
    equal(turn().TargetPlayer, RIVAL, "target")
    local k = wait(25, function(k) return k.Burned > before end, "the fall of the first city")
    local first = now() - 1
    equal(k.Burned, before + 1, "cities burned")
    assert(not TARGET:IsCity() or not NEXT:IsCity(), "both cities are left")
    equal(#arrivals, SET.BARBARIAN_TRIBE_CITY_UNITS, "free units for the city")
    equal(arrivals[1] and arrivals[1].tribe, k.Tribe, "tribe of a free unit")
    if full then
        local survivors = count(t, function() return true end)
        equal(survivors, LIMIT, "survivors at the production limit")
        assert(survivors + #arrivals > LIMIT, "city reward capped")
        say("overflow: survivors=%d, recruits=%d", survivors, #arrivals)
        return
    end
    equal(k.Strategy, INVADE, "strategy after the first city")
    equal(k.TargetPlayer, RIVAL, "target after the first city")
    equal(k.CommitUntil, first + scaled(SET.BARBARIAN_INVASION_COMMIT_TURNS), "they keep it up until")
    local recruit = member(nil, ring(HOME, 2)[1], 120)
    for _, piece in ipairs({t[1], recruit}) do
        if live(piece) then
            equal(live(piece):GetMaxHitPoints(), base + level() * SET.BARBARIAN_TRIBE_BURN_HIT_POINTS, "hit points of a unit")
            equal(bonus(live(piece), live(bystander)), level() * SET.BARBARIAN_TRIBE_BURN_STRENGTH, "bonus against a unit")
        end
    end
    equal(king():GetMaxHitPoints(), kingly + level() * SET.BARBARIAN_TRIBE_BURN_HIT_POINTS, "hit points of the king")
    k = wait(25, function(k) return k.Burned > before + 1 end, "the fall of the second city")
    equal(king():GetMaxHitPoints(), kingly + level() * SET.BARBARIAN_TRIBE_BURN_HIT_POINTS, "hit points of the king after the second city")
    assert(not TARGET:IsCity() and not NEXT:IsCity(), "a city is left")
    say("burn: the first city after %d turns, the second after %d, level %d", first - start, now() - 1 - start, level())
end

-- Reaching the training limit must not cancel a reward for taking a city.
function test.overflow() test.burn(true) end

-- The last blows cost some of them their lives, the king takes the city, and the rest turn to the next one in the same turn
function test.toll()
    local city, t = target(true), troops(many(ARMY, 300))
    bold(city)
    siege(t, city)
    local function beside(unit) return far(unit:GetPlot(), TARGET) == 1 end
    local function all() return true end
    upkeep = function() healall(t); heal(king()); city:SetDamage(0); bold(city) end
    wait(25, function(k) return k.Phase == ATTACK and count(t, beside) >= 4 and far(king():GetPlot(), TARGET) <= 2 end, "the siege")
    upkeep = nil
    found(RIVAL, NEXT)
    local before, alive, own = tribe().Burned, count(t, all), king():GetBaseCombatStrength()
    local function arm(unit, hp)
        local strength = 0
        repeat strength = strength + 1; power(unit, strength) until blow(unit, city) >= hp
    end
    for _, piece in ipairs(t) do
        local unit = live(piece)
        if unit then
            heal(unit, math.ceil(unit:GetMaxHitPoints() * (SET.BARBARIAN_TRIBE_RETREAT_PERCENT + (beside(unit) and 2 or -5)) / 100))
            arm(unit, 12)
        end
    end
    heal(king())
    arm(king(), 30)
    city:SetDamage(city:GetMaxHitPoints() - blow(king(), city) - 1)   -- too much for him alone, but not after one of them, whatever the dice say
    local k = turn()
    king():SetBaseCombatStrength(own)
    equal(k.Burned, before + 1, "cities burned")
    local dead = alive - count(t, all)
    assert(dead > 0, "nobody has fallen")
    equal(k.Strategy, INVADE, "strategy")
    equal(k.TargetCityID, NEXT:GetPlotCity():GetID(), "the next city")
    for _, unit in ipairs(k.Units) do assert(barb:GetUnitByID(unit), "a dead one is on the list") end
    say("toll: the city cost %d of them", dead)
end

-- Neither heavy losses nor an attack on their home end an invasion. With too few of them left it is over, and the next one has to wait
function test.losses()
    local city, t = target(true), troops(many(ARMY, 300))
    siege(t, city)
    upkeep = function() healall(t); heal(king()); city:SetDamage(0) end
    local k = turn()
    equal(k.Strategy, INVADE, "strategy")
    local army = {}
    for _, piece in ipairs(t) do if has(k.Units, piece) then army[#army + 1] = piece end end
    for i = SET.BARBARIAN_INVASION_RETREAT_UNITS + 1, #army do remove(army[i]) end
    for _, p in ipairs(ring(HOME, 2)) do if p:GetNumUnits() == 0 then put(HERO, "WARRIOR", p, 900) break end end
    for _ = 1, 3 do
        k = turn()
        equal(k.Strategy, INVADE, "strategy with few units and enemies at home")
        equal(#k.Units, SET.BARBARIAN_INVASION_RETREAT_UNITS, "troops")
        assert(far(king():GetPlot(), HOME) > 0, "the king has gone home")
    end
    remove(army[1])
    local turns = now()
    k = turn()
    equal(k.Strategy, GATHER, "strategy with too few units")
    equal(k.NextTurn, turns + scaled(SET.BARBARIAN_TRIBE_PAUSE_TURNS), "next campaign")
end

-- If they cannot take the city any more and there is no other one, they stay in front of it for as long as they said
function test.hopeless()
    local city, t = target(true), troops(many(ARMY, 300))
    local until_turn = turn().CommitUntil
    equal(tribe().Strategy, INVADE, "strategy")
    for _, piece in ipairs(t) do power(live(piece), 1) end
    upkeep = function() healall(t); heal(king(), math.floor(king():GetMaxHitPoints() * 0.55)); king():SetBaseCombatStrength(1); city:SetDamage(0) end
    while now() < until_turn do
        local k = turn()
        equal(k.Strategy, INVADE, "strategy before the time is up")
    end
    equal(turn().Strategy, GATHER, "strategy when the time is up")
end

-- The king fights in the front line. Badly wounded he withdraws to his army, but not home, and heals there like those beside him
function test.king()
    local city, t = target(true), troops(many(ARMY, 300))
    bold(city)
    siege(t, city)
    local hp = king():GetMaxHitPoints()
    upkeep = function() healall(t); heal(king(), hp); city:SetDamage(0); bold(city) end
    equal(turn().Strategy, INVADE, "strategy")
    local struck = false
    wait(20, function() for _, s in ipairs(strikes) do struck = struck or s == king():GetID() end return struck end, "an attack of the king")
    hp = math.ceil(king():GetMaxHitPoints() * SET.BARBARIAN_KING_RETREAT_PERCENT / 100) - 1
    turn()
    for _ = 1, 3 do
        local k = turn()
        equal(k.Strategy, INVADE, "strategy without the king")
        for _, s in ipairs(strikes) do assert(s ~= king():GetID(), "the wounded king attacks the city") end
        assert(far(king():GetPlot(), TARGET) > 1, "the wounded king stands beside the city")
        assert(far(king():GetPlot(), HOME) > SET.BARBARIAN_KING_LEASH, "the wounded king has gone home")
    end
    upkeep = function() city:SetDamage(0) end
    heal(king(), 60)
    local beside, here
    for _, piece in ipairs(t) do if has(tribe().Units, piece) then beside = piece end end
    here = king():GetPlot()
    live(beside):SetXY(here:GetX(), here:GetY())
    heal(live(beside), 20)
    turn()
    equal(health(king()), 60 + SET.BARBARIAN_KING_TROOP_HEAL, "hit points of the king")
    equal(health(live(beside)), 20 + SET.BARBARIAN_KING_TROOP_HEAL, "hit points of a unit beside him")
    say("king: he healed %d tiles from home", far(here, HOME))
end

-- He does not go where his enemies could kill him in their next turn, however much the siege needs him
function test.careful()
    local city, t = target(true), troops(many(ARMY, 300))
    -- Two defenders in the city who could kill him together, above all after his own blow. He is well enough to fight
    local hp = math.ceil(king():GetMaxHitPoints() * 4 / 5)
    local guards, strength, near = {put(RIVAL, "WARRIOR", TARGET), put(RIVAL, "WARRIOR", TARGET)}, 1, ring(TARGET, 1)[1]
    local guard = live(guards[1])
    repeat
        strength = strength + 1
        power(guard, strength)
    until 2 * guard:GetCombatDamage(guard:GetMaxAttackStrength(TARGET, near, king()), king():GetMaxDefenseStrength(near, guard), 0, false, false, false) > hp * 1.2
    power(live(guards[2]), strength)
    siege(t, city)
    upkeep = function() healall(t); healall(guards); heal(king(), hp); city:SetDamage(0) end
    equal(turn().Strategy, INVADE, "strategy")
    wait(20, function(k) return k.Phase == ATTACK end, "the attack")
    local fights = 0
    -- It takes them some turns to surround the city
    for turns = 1, 10 do
        equal(turn().Strategy, INVADE, "strategy")
        local place, damage = king():GetPlot(), 0
        for _, piece in ipairs(guards) do
            local enemy = live(piece)
            if enemy and far(place, enemy:GetPlot()) * SET.MOVE_DENOMINATOR <= enemy:MaxMoves() then
                damage = damage + enemy:GetCombatDamage(enemy:GetMaxAttackStrength(enemy:GetPlot(), place, king()), king():GetMaxDefenseStrength(place, enemy), enemy:GetDamage(), false, false, false)
            end
        end
        assert(damage < health(king()), "enemies could take " .. damage .. " of the " .. health(king()) .. " hit points of the king " .. far(place, TARGET) .. " tiles from the city")
        assert(far(king():GetPlot(), HOME) > SET.BARBARIAN_KING_LEASH, "the king has gone home")
        fights = fights + #strikes
        if fights > 0 and turns >= 5 then break end
    end
    assert(fights > 0, "his troops do not fight without him")
    say("careful: %d blows without the king of %d, enemies of strength %d", fights, king():GetBaseCombatStrength(), strength)
end

-- Those who have a place beside the city take it before anyone pillages the land around it
function test.places()
    local city, t = target(true), troops(many(ARMY + 2, 300))
    siege(t, city)
    for _, distance in ipairs({2, 3}) do for _, p in ipairs(ring(TARGET, distance)) do farm(p, RIVAL) end end
    upkeep = function() healall(t); heal(king()); city:SetDamage(0) end
    equal(turn().Strategy, INVADE, "strategy")
    wait(20, function(k) return k.Phase == ATTACK end, "the attack")
    -- Two turns later most of those who find room beside the city are there
    turn()
    turn()
    local beside = count(t, function(unit) return far(unit:GetPlot(), TARGET) == 1 end)
    assert(beside >= 5, "after two turns of the attack only " .. beside .. " stand beside the city")
    say("places: %d beside the city after two turns", beside)
end

-- With no city left on their island they cross the sea, as soon as barbarians know how. Then they come home
function test.cross()
    assert(SET.BARBARIAN_INVASION_FAR_RANGE >= 20, "BARBARIAN_INVASION_FAR_RANGE is too low for this test")
    local team, city = Teams[barb:GetTeam()], target(true)
    team:SetHasTech(id.TECH_OPTICS, false)
    strait(true)
    local t = troops(many(ARMY, 300))
    siege(t, city)
    upkeep = function() healall(t); heal(king()) end
    for _ = 1, 2 do equal(turn().Strategy, GATHER, "strategy without ships") end
    team:SetHasTech(id.TECH_OPTICS, true)
    assert(team:CanEmbark(), "barbarians cannot embark")
    local start, before, wet = now(), tribe().Burned, 0
    local k = turn()
    equal(k.Strategy, INVADE, "strategy")
    equal(k.TargetCityID, city:GetID(), "target city")
    local meeting = Map.GetPlotByIndex(k.LandMeeting)
    assert(not meeting:IsWater() and meeting:GetArea() == TARGET:GetArea(), "they do not meet on the other island")
    k = wait(40, function(k)
        if king():GetPlot():IsWater() then wet = wet + 1 end
        return k.Burned > before
    end, "the fall of the city")
    assert(wet > 0, "the king did not cross the sea")
    -- Alone he does not go for the next city
    local fell = now()
    for _, piece in ipairs(t) do remove(piece) end
    wait(40, function() return far(king():GetPlot(), HOME) == 0 end, "the return of the king")
    equal(tribe().Strategy, GATHER, "strategy at home")
    say("cross: the city fell after %d turns, the king was home %d turns later", fell - start, now() - fell)
    team:SetHasTech(id.TECH_OPTICS, false)
end

-- The king's city trains with the discount of computer players on this level, and faster in every era
function test.discount()
    local city, team, kind = HOME:GetPlotCity(), Teams[barb:GetTeam()], id.UNIT_WARRIOR
    local era = barb:GetCurrentEra()
    local start, speed = GameInfo.Eras[Game.GetStartEra()], GameInfo.GameSpeeds[Game.GetGameSpeedType()]
    local need = GameInfo.Units[kind].Cost
    for _, percent in ipairs({SET.UNIT_PRODUCTION_PERCENT, speed.TrainPercent, start.TrainPercent, LEVEL.AITrainPercent, math.max(0, 100 + LEVEL.AIPerEraModifier * era)}) do need = math.floor(need * percent / 100) end
    equal(city:GetUnitProductionNeeded(kind), math.max(1, need), "production for a warrior on " .. LEVEL.Type)
    local bonus = city:GetUnitProductionModifier(kind)
    team:SetCurrentEra(era + 2)
    equal(city:GetUnitProductionModifier(kind) - bonus, 2 * SET.BARBARIAN_CITY_UNIT_PRODUCTION_MODIFIER_PER_ERA, "percent for two eras")
    team:SetCurrentEra(era)
    say("discount: %d production for a warrior, +%d%%", need, bonus)
end

-- New troops follow the army in groups
function test.reinforce()
    local city, t = target(true), troops(many(ARMY, 300))
    local strength = siege(t, city)
    upkeep = function() healall(t); heal(king()); city:SetDamage(0) end
    local k = turn()
    equal(#k.Units, SET.BARBARIAN_INVASION_MIN_UNITS, "troops")
    turn()
    local recruits = {}
    for i = 1, SET.BARBARIAN_INVASION_REINFORCEMENTS - 1 do recruits[i] = member(nil, HOME, strength) end
    equal(#turn().Units, SET.BARBARIAN_INVASION_MIN_UNITS, "troops with one recruit too few")
    recruits[#recruits + 1] = member(nil, HOME, strength)
    equal(#turn().Units, SET.BARBARIAN_INVASION_MIN_UNITS + SET.BARBARIAN_INVASION_REINFORCEMENTS, "troops with enough recruits")
end

-- Super Power's scripts replace outdated barbarians by new units, which take over from the old ones. Nobody takes over from the dead
function test.upgrade()
    local t = troops(many(ARMY, 300), nil, "SWORDSMAN")
    local strength = siege(t, target(true))
    local k = turn()
    equal(k.Strategy, INVADE, "strategy")
    local army = {}
    for _, piece in ipairs(t) do if has(k.Units, piece) then army[#army + 1] = piece end end
    local function replace(which)
        local p = live(army[which]):GetPlot()
        remove(army[which])
        if which == 1 then
            local stranger = put(BARB, "SCOUT", p)
            equal(live(stranger):GetBarbarianTribe(), -1, "unrelated spawn on the same tile")
            remove(stranger)
        elseif which == 2 then
            for _, q in ipairs(ring(p, 1)) do
                if q:GetNumUnits() == 0 and not q:IsCity() then
                    local other = put(BARB, "LONGSWORDSMAN", q)
                    equal(live(other):GetBarbarianTribe(), -1, "intervening spawn elsewhere")
                    remove(other)
                    break
                end
            end
        end
        army[which] = put(BARB, "LONGSWORDSMAN", p, strength)
        equal(live(army[which]):GetBarbarianTribe(), k.Tribe, "tribe of a new unit")
    end
    for i = 1, 4 do replace(i) end
    k = turn()
    assert(same(k.Units, army), "the new units do not take part")
    local grave = live(army[1]):GetPlot()
    remove(army[1])
    for _, p in ipairs(ring(grave, 1)) do
        if p:GetNumUnits() == 0 then equal(live(put(BARB, "SPEARMAN", p, strength)):GetBarbarianTribe(), -1, "tribe of a unit that appears elsewhere") break end
    end
end

-- Troops heal in and next to the king's city, so the wounded go there. They heal nowhere else
function test.heal()
    local near, hurt, stuck = member(nil, ring(HOME, 1)[1], 20, 40), member(nil, ring(HOME, 3)[1], 20, 40), member(nil, ring(HOME, 2)[4], 20, 40)
    local stranger = put(BARB, "BARBARIAN_WARRIOR", ring(HOME, 1)[2], 20, 40)
    upkeep = function() live(stuck):SetMoves(0); live(stranger):SetMoves(0) end
    heal(king(), 50)
    turn()
    equal(health(live(near)), 40 + SET.BARBARIAN_KING_CITY_HEAL, "hit points next to the city")
    equal(health(king()), 50 + SET.BARBARIAN_KING_CITY_HEAL, "hit points of the king")
    equal(health(live(stuck)), 40, "hit points two tiles away")
    equal(health(live(stranger)), 40, "hit points of a barbarian of no tribe")
    turn()
    equal(far(live(hurt):GetPlot(), HOME), 1, "distance of a wounded unit")
    assert(health(live(hurt)) > 40, "a wounded unit that went to the city does not heal")
end

-- A whole invasion around the bay. Nobody goes to sea, where they would be easy prey, not even the king on his way home
function test.bay()
    bay(true)
    local city, t, wet = target(true), troops(many(ARMY, 300)), 0
    siege(t, city)
    for _, piece in ipairs(t) do swim(live(piece)) end
    swim(king())
    upkeep = function()
        healall(t)
        heal(king())
        city:SetDamage(0)
        for unit in barb:Units() do if unit:GetPlot():IsWater() then wet = wet + 1 end end
    end
    local start = now()
    equal(turn().Strategy, INVADE, "strategy")
    wait(30, function(k) return k.Phase == ATTACK end, "the attack")
    local there = now()
    for _, piece in ipairs(t) do if live(piece) and far(live(piece):GetPlot(), HOME) > 5 then remove(piece) end end
    wait(30, function() return far(king():GetPlot(), HOME) == 0 end, "the return of the king")
    equal(wet, 0, "units at sea")
    say("bay: %d turns there, the king needs %d back", there - start, now() - there)
end

-- Only cities within reach count: no further away than the range, and on a way that the troops can go
function test.range()
    TARGET:GetPlotCity():Kill()
    local t = troops(many(ARMY, 300))
    for _ = 1, 3 do equal(turn().Strategy, GATHER, "strategy with only a city-state behind mountains") end
    local city = found(OTHER, at(SET.BARBARIAN_INVASION_RANGE + 1, 0))
    equal(turn().Strategy, GATHER, "strategy with a city that is one tile too far away")
    city:Kill()
    found(OTHER, at(SET.BARBARIAN_INVASION_RANGE, 0))
    local k = turn()
    equal(k.Strategy, INVADE, "strategy with a city in reach")
    equal(k.TargetPlayer, OTHER, "target")
    equal(count(t, function(unit) return unit:GetBarbarianTribe() == k.Tribe end), ARMY, "units of the tribe")
end

-- Troops at home strike weak enemies and catch workers, and leave strong ones alone. They do not follow them far
function test.home()
    local t, places = troops({20, 20, 20}), ring(HOME, 4)
    local weak, strong, worker = put(HERO, "WARRIOR", places[2], 8, 20), put(HERO, "WARRIOR", places[6], 300), put(HERO, "WORKER", places[4])
    for _ = 1, 2 do turn() end
    assert(not live(weak), "a weak enemy is left")
    assert(not live(worker), "a worker is left")
    equal(health(live(strong)), 100, "hit points of a strong enemy")
    for _, piece in ipairs(t) do assert(live(piece), "a unit died") end
end

-- Two kings command their own troops, go for different cities, and rather for different civilizations
function test.kings()
    another()
    equal(#Game.GetBarbarianKings(), 2, "kings")
    target(false)
    found(RIVAL, at(12, 3))
    found(OTHER, NEXT)
    local first, second = troops(many(ARMY, 300)), troops(many(ARMY, 300), SECOND)
    turn()
    local a, b = tribe(), tribe(SECOND)
    equal(a.Strategy, INVADE, "strategy of the first king")
    equal(b.Strategy, INVADE, "strategy of the second king")
    assert(a.TargetPlayer ~= b.TargetPlayer, "both go for the same civilization")
    for _, id in ipairs(a.Units) do assert(has({id}, {id = id}) and barb:GetUnitByID(id):GetBarbarianTribe() == a.Tribe, "one of the others' troops") end
    for _, piece in ipairs(second) do assert(not has(a.Units, piece), "a unit of the second king follows the first") end
    for _, piece in ipairs(first) do assert(not has(b.Units, piece), "a unit of the first king follows the second") end
end

-- If there is only one city, the second king helps the first one instead of staying at home
function test.together()
    another()
    local city = target(true)
    troops(many(ARMY, 300), SECOND)
    turn()
    equal(tribe(SECOND).TargetCityID, city:GetID(), "target of the second king")
    troops(many(ARMY, 300))
    local k = turn()
    equal(k.Strategy, INVADE, "strategy of the first king")
    equal(k.TargetCityID, city:GetID(), "target of the first king")
end

-- If only one tribe may go for a city, it is the one whose king is closer. Nobody stays at home because of one who is far away
function test.closer()
    equal(SET.BARBARIAN_INVASION_TRIBES_PER_CITY, 1, "BARBARIAN_INVASION_TRIBES_PER_CITY")
    another()
    TARGET:GetPlotCity():Kill()
    local city = found(RIVAL, NEXT)
    assert(far(SECOND, NEXT) < far(HOME, NEXT), "the second king is not closer")
    local others = troops(many(ARMY, 300), SECOND)
    upkeep = function() for _, piece in ipairs(others) do live(piece):SetMoves(0) end end   -- the city has to stand for a while
    turn()
    equal(tribe(SECOND).TargetCityID, city:GetID(), "target of the closer king")
    troops(many(ARMY, 300))
    for _ = 1, 2 do equal(turn().Strategy, GATHER, "strategy while a closer king is after the only city") end
    local away = at(-10, 9)
    king(SECOND):SetXY(away:GetX(), away:GetY())
    local k = turn()
    equal(k.Strategy, INVADE, "strategy when the other king is further away")
    equal(k.TargetCityID, city:GetID(), "target")
    equal(tribe(SECOND).TargetCityID, city:GetID(), "target of the other king")
end

-- A barbarian of no tribe takes only a ransom from a city that he beats, and the city stays with its owner
function test.ransom()
    local city = target(false)
    city:SetDamage(city:GetMaxHitPoints() - 1)
    Players[RIVAL]:SetGold(500)
    local robber = put(BARB, "BARBARIAN_WARRIOR", ring(TARGET, 1)[1], 900)
    live(robber):PushMission(MissionTypes.MISSION_MOVE_TO, TARGET:GetX(), TARGET:GetY())
    turn()
    equal(TARGET:GetPlotCity():GetOwner(), RIVAL, "owner of the city")
    equal(T.gold, 500 - SET.BARBARIAN_CITY_GOLD_RANSOM, "gold after the ransom")
    equal(#arrivals, 0, "free units")
end

-- When an AI loses a city, Super Power's scripts delete all its units. Neither barbarians nor their victims disappear like that
function test.purge()
    another()
    T.purge = true
    target(false)
    local away = put(RIVAL, "WARRIOR", at(-14, 8), 20)
    local t = troops(many(ARMY, 120))
    local before = tribe().Burned
    upkeep = function() healall(t); heal(king()) end
    wait(25, function(k) return k.Burned > before end, "the fall of the city")
    assert(live(away), "the script has deleted the army of the victim")
    local guards = count(t, function() return true end)
    upkeep = nil
    Players[RIVAL]:AcquireCity(SECOND:GetPlotCity(), true, false)
    equal(SECOND:GetPlotCity():GetOwner(), RIVAL, "owner of the second king's city")
    equal(#Game.GetBarbarianKings(), 1, "kings")
    assert(king(), "the script has deleted the first king")
    equal(count(t, function() return true end), guards, "units of the first king")
end

-- A human whom they go for gets a warning. Run this one with --player opening as well: otherwise the AI plays for player 0
function test.warning()
    TARGET:GetPlotCity():Kill()
    local city, player = found(HERO, TARGET), Players[HERO]
    local before = player:GetNumNotifications()
    troops(many(ARMY, 300))
    equal(turn().TargetPlayer, HERO, "target")
    if not player:IsHuman() then return say("warning: nobody to warn, the AI plays for player %d", HERO) end
    local want, warnings = Locale.ConvertTextKey("TXT_KEY_NOTIFICATION_BARBARIAN_INVASION", GameInfo.Units[king():GetUnitType()].Description, city:GetNameKey()), 0
    for i = before, player:GetNumNotifications() - 1 do
        local text, summary = player:GetNotificationStr(i), player:GetNotificationSummaryStr(i)
        if text == want then warnings = warnings + 1; say("warning: %s | %s", summary, text) end
    end
    equal(warnings, 1, "warnings")
end

-- When a king dies without an enemy's doing, for example of attrition, his troops do not stand still. They roam like others at once
function test.orphans()
    another()
    local t, places, moved = troops({20, 20, 20}, SECOND), {}, 0
    turn()
    for i, piece in ipairs(t) do places[i] = live(piece):GetPlot() end
    turn()
    for i, piece in ipairs(t) do equal(far(live(piece):GetPlot(), places[i]), 0, "way of a unit that waits near the city") end
    king(SECOND):Kill()
    turn()
    for i, piece in ipairs(t) do if not live(piece) or far(live(piece):GetPlot(), places[i]) > 0 then moved = moved + 1 end end
    assert(moved > 0, "nobody has moved")
    equal(count(t, function(unit) return unit:GetBarbarianTribe() >= 0 end), 0, "units that still belong to a tribe")
    say("orphans: %d of %d moved in the turn when their king died", moved, #t)
end

-- Without a civilization nearby they go further. They hold the capital that they find, train troops there, have a bonus against the one
-- who founded it, and do not rest after the campaign. All that is over when they lose it
function test.capital(relocate)
    assert(SET.BARBARIAN_INVASION_FAR_RANGE >= 20, "BARBARIAN_INVASION_FAR_RANGE is too low for this test")
    TARGET:GetPlotCity():Kill()
    local prize = Players[OTHER]:GetCapitalCity()
    local place = prize:Plot()
    found(OTHER, at(18, 6))   -- the civilization lives on. This city is too far from the king, but not from the capital
    local t = troops(many(ARMY, 150))
    upkeep = function() healall(t); heal(king()) end
    local k = turn()
    equal(k.Strategy, INVADE, "strategy without a city nearby")
    equal(k.TargetPlayer, OTHER, "target")
    equal(k.TargetCityID, prize:GetID(), "target city")
    local start, burned = now(), k.Burned
    k = wait(60, function(k) return #k.Held > 0 end, "the fall of the capital")
    equal(k.Burned, burned, "cities burned")
    equal(place:GetPlotCity():GetOwner(), BARB, "owner of the capital")
    equal(place:GetPlotCity():GetID(), k.Held[1], "city that they hold")
    equal(k.Strategy, INVADE, "strategy after the capital")
    equal(k.TargetPlayer, OTHER, "target after the capital")
    say("capital: held after %d turns", now() - start)
    local victim, stranger = put(OTHER, "WARRIOR", at(-12, 1), 20), put(HERO, "WARRIOR", at(-11, 1), 20)
    local one = member(nil, at(-10, 1), 20)
    equal(bonus(live(one), live(victim)) - bonus(live(one), live(stranger)), SET.BARBARIAN_TRIBE_CAPITAL_MODIFIER, "more strength against the one who founded it")
    arrivals, T.train = {}, true
    for _ = 1, 4 do turn() end
    T.train = nil
    local there = 0
    for _, a in ipairs(arrivals) do equal(a.tribe, k.Tribe, "tribe of a unit"); if far(a.plot, place) <= 3 then there = there + 1 end end
    assert(there > 0, "nobody was trained in the capital")
    for key in pairs(mine) do mine[key] = nil end
    tidy()
    local turns = now()
    k = turn()
    equal(k.Strategy, GATHER, "strategy without troops")
    equal(k.NextTurn, turns, "next campaign")
    if relocate then
        local survivor = king()
        HOME:GetPlotCity():Kill()
        local moved = tribe(place)
        equal(moved.UnitID, survivor:GetID(), "king after relocation")
        equal(moved.Tribe, k.Tribe, "tribe after relocation")
        equal(moved.CityID, place:GetPlotCity():GetID(), "new home")
        equal(#moved.Held, 1, "occupied capital after relocation")
        return
    end
    Players[OTHER]:AcquireCity(place:GetPlotCity(), true, false)
    victim, one = put(OTHER, "WARRIOR", at(-12, 1), 20), member(nil, at(-10, 1), 20)
    equal(#tribe().Held, 0, "cities that they hold after they have lost it")
    equal(bonus(live(one), live(victim)), math.min(tribe().Burned, SET.BARBARIAN_TRIBE_BURN_MAX_LEVEL) * SET.BARBARIAN_TRIBE_BURN_STRENGTH, "strength against the one who has it back")
end

-- Run separately with the capital setup, as this removes HOME from the map.
function test.relocate() test.capital(true) end

-- City-states are worth more to a tribe than civilizations: of two cities that it would take as soon, it goes for the city-state's, and
-- warns its ally. It holds the capital of a city-state, which falls with it, and whoever takes the city from the tribe can give it back
function test.minor()
    wall(false)
    target(false)
    local town, hero = Players[TOWN], Players[HERO]
    Teams[hero:GetTeam()]:Meet(town:GetTeam(), true)
    town:ChangeMinorCivFriendshipWithMajor(HERO, 200)
    equal(town:GetAlly(), HERO, "ally of the city-state")
    local name, before = TOWNPLOT:GetPlotCity():GetNameKey(), hero:GetNumNotifications()
    troops(many(ARMY, 300))
    local k = turn()
    equal(k.Strategy, INVADE, "strategy")
    equal(k.TargetPlayer, TOWN, "target of two cities that they would take as soon")
    if hero:IsHuman() then
        local want, warnings = Locale.ConvertTextKey("TXT_KEY_NOTIFICATION_BARBARIAN_INVASION_ALLY", GameInfo.Units[king():GetUnitType()].Description, name), 0
        for i = before, hero:GetNumNotifications() - 1 do if hero:GetNotificationStr(i) == want then warnings = warnings + 1 end end
        equal(warnings, 1, "warnings for the ally")
    end
    wait(30, function() local city = TOWNPLOT:GetPlotCity(); return city ~= nil and city:GetOwner() == BARB end, "the fall of the city-state")
    turn()   -- what becomes of a city that they take is decided when their next turn begins
    local city = TOWNPLOT:GetPlotCity()
    assert(city and city:GetOwner() == BARB, "the capital of the city-state is gone")
    assert(has(tribe().Held, {id = city:GetID()}), "the tribe does not hold the capital of the city-state")
    assert(not town:IsAlive(), "the city-state lives on without its capital")
    -- Whoever takes it from them can give it back. The AI does so at once for a city-state that it is friends with. A human would be
    -- asked in a popup, which this server cannot show
    if hero:IsHuman() then return say("minor: the city-state's capital fell after %d turns", now() - k.PhaseTurn) end
    hero:AcquireCity(city, true, false)
    city = TOWNPLOT:GetPlotCity()
    assert(city and city:GetOwner() ~= BARB, "the city stays with the barbarians")
    equal(city:GetOriginalOwner(), TOWN, "founder of the city")
    equal(#tribe().Held, 0, "cities that the tribe holds")
    equal(city:GetOwner(), TOWN, "owner of the city after the AI took it")
    assert(town:IsAlive(), "the city-state is not back")
    say("minor: the city-state's capital fell after %d turns, and is now free again", now() - k.PhaseTurn)
end

-- ---------------------------------- with Raging Barbarians, if the mod wants it: kings keep the cities that they take
local RAGING = GameOptionTypes.GAMEOPTION_RAGING_BARBARIANS
local MORE = {at(8, 0), at(8, 5), at(13, 1), at(13, 6), at(4, 9), at(9, 10)}   -- places for cities of the rival
local function level() return math.min(#tribe().Held + tribe().Burned, SET.BARBARIAN_TRIBE_BURN_MAX_LEVEL) end
local function rage(on)
    assert(SET.BARBARIAN_TRIBE_RAGING_KEEPS_CITIES == 1, "the kings of this database do not keep their cities")
    Game.SetOption(RAGING, on)
end
-- One of the tribe walks into a city that has no defenders any more. What becomes of it is decided in the next turn of the barbarians
local function seize(p, owner, kind)
    local city = p:GetPlotCity() or found(owner or RIVAL, p)
    city:SetPopulation(12, true)
    local piece = member(nil, ring(p, 1)[1], 100)
    live(piece):SetXY(p:GetX(), p:GetY())
    equal(p:GetPlotCity():GetOwner(), BARB, "owner of a city that they take")
    return piece
end
local function empire(count)
    local pieces = {}
    for i = 1, count do pieces[i] = seize(MORE[i]) end
    turn()
    equal(#tribe().Held, count, "cities that they hold")
    return pieces
end
local function owned(player, places) local n = 0; for _, p in ipairs(places) do if p:IsCity() and p:GetPlotCity():GetOwner() == player then n = n + 1 end end return n end
-- The king stands in the open with few hit points left, and a strong unit of this player attacks him
local function defeat(player)
    local spot = ring(HOME, 3)[1]
    assert(spot:GetNumUnits() == 0, "no room for the king")
    local lord = king()
    lord:SetXY(spot:GetX(), spot:GetY())
    heal(lord, 5)
    local from
    for _, p in ipairs(ring(spot, 1)) do if p:GetNumUnits() == 0 and not p:IsCity() then from = p end end
    local piece = put(player, "INFANTRY", from, 500)
    live(piece):SetMoves(5 * SET.MOVE_DENOMINATOR)
    live(piece):PushMission(MissionTypes.MISSION_MOVE_TO, spot:GetX(), spot:GetY())
    return lord:GetUnitType()
end
local function kingsOf(player, kind) local n = 0; for unit in Players[player]:Units() do if unit:GetUnitType() == kind and not unit:IsDelayedDeath() then n = n + 1 end end return n end
local function state(player)
    local p, cities = Players[player], {}
    for city in p:Cities() do
        cities[#cities + 1] = string.format("%s pop %d resistance %d%s%s%s%s", city:GetName(), city:GetPopulation(), city:GetResistanceTurns(), city:IsOccupied() and " occupied" or "", city:IsPuppet() and " puppet" or "", city:IsRazing() and " razing" or "", city:IsCapital() and " capital" or "")
    end
    say("player %d%s: happiness %d, gold %d (%+d), units %d, cities: %s", player, p:IsHuman() and " (human)" or "", p:GetExcessHappiness(), p:GetGold(), p:CalculateGoldRate(), p:GetNumUnits(), table.concat(cities, "; "))
end
local function heard(player, from, pattern)
    local n = 0
    for i = from, Players[player]:GetNumNotifications() - 1 do
        local text = Players[player]:GetNotificationStr(i)
        if text:upper():find(pattern) then n = n + 1; say("player %d reads: %s", player, text) end
    end
    return n
end

-- They take one city after the other and keep them. Each brings a unit and makes all of them stronger, and trains troops. When they lose one,
-- the bonus shrinks, and nobody dies of it
function test.keep()
    rage(true)
    target(false)
    found(RIVAL, NEXT)
    local t = troops(many(ARMY + 2, 120))
    local bystander = put(HERO, "WARRIOR", at(-10, 8), 20)
    equal(tribe().Burned, 0, "cities burned before")
    local hp, lord = live(t[1]):GetMaxHitPoints(), king():GetMaxHitPoints()
    upkeep = function() healall(t); heal(king()); barb:GetCityByID(tribe().CityID):SetDamage(0) end
    local days = {}
    spared = BARB   -- the free unit of a city is its guard
    local function free() local n = 0; for unit in barb:Units() do if not mine[name(unit)] then n = n + 1 end end return n end
    for n = 1, 2 do
        local k = wait(25, function(k) return #k.Held >= n end, "the fall of city " .. n)
        days[n] = now() - 1
        equal(#k.Held, n, "cities that they hold")
        equal(k.Burned, 0, "cities burned")
        equal(free(), n * SET.BARBARIAN_TRIBE_CITY_UNITS, "free units for the cities")
        equal(owned(BARB, {TARGET, NEXT}), n, "cities of the barbarians")
        equal(king():GetMaxHitPoints(), lord + n * SET.BARBARIAN_TRIBE_BURN_HIT_POINTS, "hit points of the king")
        for _, piece in ipairs(t) do
            if live(piece) then
                equal(live(piece):GetMaxHitPoints(), hp + n * SET.BARBARIAN_TRIBE_BURN_HIT_POINTS, "hit points of a unit")
                equal(bonus(live(piece), live(bystander)), n * SET.BARBARIAN_TRIBE_BURN_STRENGTH, "bonus against a unit")
            end
        end
        for _, held in ipairs(k.Held) do equal(barb:GetCityByID(held):GetResistanceTurns(), 0, "turns of resistance") end
        if n == 1 then
            equal(k.Strategy, INVADE, "strategy after the first city")
            local place = TARGET:IsCity() and TARGET:GetPlotCity():GetOwner() == BARB and TARGET or NEXT
            k = turn()   -- the king may have been there before the others. One of them stays when they arrive
            local guards = 0
            for unit in barb:Units() do
                if unit:GetBarbarianTribe() == k.Tribe and unit:GetID() ~= k.UnitID and not has(k.Units, {id = unit:GetID()}) and far(unit:GetPlot(), place) <= SET.BARBARIAN_RAID_DEFENSE_RANGE then guards = guards + 1 end
            end
            equal(guards, SET.BARBARIAN_TRIBE_HELD_GUARDS, "guards of the first city")
        end
    end
    say("keep: the cities fell on turns %d and %d", days[1], days[2])
    spared = nil
    tidy()
    arrivals, T.train = {}, true
    for _ = 1, 4 do turn() end
    T.train = nil
    for _, p in ipairs({HOME, TARGET, NEXT}) do
        local there = 0
        for _, a in ipairs(arrivals) do equal(a.tribe, tribe().Tribe, "tribe of a trained unit"); if far(a.plot, p) <= 2 then there = there + 1 end end
        assert(there > 0, "nobody was trained in the city at " .. p:GetX() .. "," .. p:GetY())
        say("keep: %d units trained in 4 turns at %d,%d, population %d", there, p:GetX(), p:GetY(), p:GetPlotCity():GetPopulation())
    end
    upkeep = nil
    local weak = member(nil, at(-3, 6), 20, 5)
    equal(live(weak):GetMaxHitPoints(), 100 + 2 * SET.BARBARIAN_TRIBE_BURN_HIT_POINTS, "hit points before the loss")
    Players[HERO]:AcquireCity(NEXT:GetPlotCity(), true, false)
    equal(#tribe().Held, 1, "cities that they hold after they lost one")
    equal(owned(HERO, {NEXT}), 1, "cities of the one who took it")
    equal(owned(BARB, {HOME, TARGET}), 2, "cities that they still have")
    assert(live(weak) and not live(weak):IsDead(), "a wounded unit died with the bonus")
    equal(live(weak):GetMaxHitPoints(), 100 + SET.BARBARIAN_TRIBE_BURN_HIT_POINTS, "hit points after the loss")
    local sound = live(member(nil, at(-3, 7), 20))
    equal(bonus(sound, live(bystander)), SET.BARBARIAN_TRIBE_BURN_STRENGTH, "bonus after the loss")
    say("keep: the wounded unit has %d hit points left", health(live(weak)))
end

-- More than five cities do not make them stronger, and all of them together respect the limit of the tribe
function test.limit()
    rage(true)
    empire(#MORE)
    equal(#tribe().Held, 6, "cities that they hold")
    equal(live(member(nil, at(-3, 6), 20)):GetMaxHitPoints(), 100 + SET.BARBARIAN_TRIBE_BURN_MAX_LEVEL * SET.BARBARIAN_TRIBE_BURN_HIT_POINTS, "hit points with 6 cities")
    local places, n, most = {}, 0, 0
    for distance = 4, 8 do for _, p in ipairs(ring(at(-4, 7), distance)) do if p:GetNumUnits() == 0 and not p:IsCity() then places[#places + 1] = p end end end
    local function size() local all = 0; for unit in barb:Units() do if unit:GetBarbarianTribe() == tribe().Tribe and unit:IsCombatUnit() then all = all + 1 end end return all - 1 end
    local function training() local all = 0; for city in barb:Cities() do if city:GetProductionUnit() >= 0 then all = all + 1 end end return all end
    while size() + training() < LIMIT - 2 do n = n + 1; member(nil, assert(places[n], "no room"), 1) end
    spared, T.train = BARB, true
    for _ = 1, 6 do turn(); most = math.max(most, size()) end
    equal(most, LIMIT, "troops of 7 cities that train")
    say("limit: %d troops, limit %d", most, LIMIT)
end

-- The military units that a tribe kills join it with half of their hit points. Needs BARBARIAN_TRIBE_RAGING_TURNCOAT_CHANCE=100. Run each of
-- these tests alone, too: "turncoat", "bastion", "fleetcoat", "crowd", "loyal", "garrison" and "rout"
local function defect(on)
    assert(SET.BARBARIAN_TRIBE_RAGING_TURNCOAT_CHANCE == 100, "nobody changes sides with this database")
    Game.SetOption(RAGING, on ~= false)
    spared = BARB
end
-- Barbarians that this script has not placed
local function joined()
    local list = {}
    for unit in barb:Units() do if not mine[name(unit)] and unit:GetID() ~= tribe().UnitID and not unit:IsDelayedDeath() then list[#list + 1] = unit end end
    return list
end
local function kind(unit) return GameInfo.Units[unit:GetUnitType()].Type end
local function hit(piece, p, shoot)
    local unit = live(piece)
    unit:SetMoves(3 * SET.MOVE_DENOMINATOR)
    if shoot then p:ChangeVisibilityCount(barb:GetTeam(), 1, -1, true, true) end   -- they do not see every target yet
    unit:PushMission(shoot and MissionTypes.MISSION_RANGE_ATTACK or MissionTypes.MISSION_MOVE_TO, p:GetX(), p:GetY())
    if live(piece) then live(piece):SetMoves(0) end
end
local function gone(piece) return live(piece) == nil or live(piece):IsDelayedDeath() end
local function half(unit, what)
    equal(unit:GetBarbarianTribe(), tribe().Tribe, "tribe of " .. what)
    equal(health(unit), math.floor(unit:GetMaxHitPoints() * SET.BARBARIAN_TRIBE_TURNCOAT_HEALTH_PERCENT / 100), "hit points of " .. what)
end
local function promotions(unit)
    local list = {}
    local function yes(value) return value == true or value == 1 end
    for row in GameInfo.UnitPromotions() do
        if unit:IsHasPromotion(row.ID) and not (yes(row.AllowsEmbarkation) or yes(row.EmbarkedAllWater) or yes(row.EmbarkedDeepWater)) then list[#list + 1] = row.Type end
    end
    return table.concat(list, " ")
end

-- A blow, a shot and a lost attack. What the unit was is still there, and it obeys from the next turn on
function test.turncoat()
    defect()
    local a, b, c = at(-4, 5), at(0, 9), at(6, 9)
    local legion = put(HERO, "ROMAN_LEGION", a, 1, 1)
    local u = live(legion)
    for _, p in ipairs({"COVER_1", "SHOCK_1", "MEDIC"}) do u:SetHasPromotion(id["PROMOTION_" .. p], true) end
    local lost
    for row in GameInfo.Unit_FreePromotions({UnitType = "UNIT_ROMAN_LEGION"}) do lost = lost or row.PromotionType end
    if lost then u:SetHasPromotion(id[lost], false) end
    u:SetLevel(4); u:SetExperience(35); u:SetName("Old Guard")
    local archer = put(HERO, "ARCHER", b, nil, 1)
    local axe, bow = member(nil, ring(a, 1)[1], 100), member("ARCHER", ring(b, 2)[1], 100)
    live(axe):SetHasPromotion(id.PROMOTION_BOARDING_PARTY_3, true); live(axe):SetHasPromotion(id.PROMOTION_SP_FORCE_3, true)   -- they capture units as well
    local before = promotions(u)
    assert(before:find("COVER_1") and before:find("SHOCK_1") and before:find("MEDIC"), "promotions of the victim: " .. before)
    local news, units = Players[HERO]:GetNumNotifications(), Players[HERO]:GetNumUnits()
    hit(axe, a); hit(bow, b, true)
    assert(gone(legion) and gone(archer), "the victims live")
    local fallen = u:GetExperience()   -- its last fight counts as well
    coroutine.yield("dusk")
    local list = joined()
    equal(#list, 2, "turncoats")
    equal(Players[HERO]:GetNumUnits(), units - 2, "units of the old owner")
    for _, unit in ipairs(list) do
        half(unit, kind(unit))
        say("turncoat: %s with %d of %d hp at distance %d from where it fell, moves %d, strength %d/%d", kind(unit), health(unit), unit:GetMaxHitPoints(), far(unit:GetPlot(), kind(unit) == "UNIT_ARCHER" and b or a), unit:MovesLeft(), unit:GetBaseCombatStrength(), unit:GetBaseRangedCombatStrength())
        if kind(unit) == "UNIT_ARCHER" then equal(far(unit:GetPlot(), b), 0, "distance of the archer from its place") else
            equal(far(unit:GetPlot(), a), 0, "distance of the legion from its place")
            equal(promotions(unit), before, "promotions")
            equal(unit:GetLevel(), 4, "level"); equal(unit:GetExperience(), fallen, "experience"); equal(unit:GetNameNoDesc(), "Old Guard", "name")
        end
    end
    say("turncoat: promotions %s, lost before %s", before, tostring(lost))
    if Players[HERO]:IsHuman() then equal(heard(HERO, news, "BARBARIAN_TURNCOAT"), 1, "messages for two turncoats"); heard(HERO, news, "NOW FIGHTS") end
    -- The other way round: a unit dies in its attack on one of the tribe
    local rock, fool = member(nil, c, 200), put(HERO, "WARRIOR", ring(c, 1)[1], 1, 1)
    hit(fool, c)
    assert(gone(fool) and live(rock), "the attack did not end as planned")
    -- They fight for the tribe now
    local bait = put(HERO, "WARRIOR", ring(a, 2)[1], 1, 5)
    coroutine.yield("dawn")
    equal(#joined(), 3, "turncoats after the lost attack")
    for _, unit in ipairs(joined()) do assert(unit:MovesLeft() > 0, kind(unit) .. " cannot move in the turn after it fell") end
    local where, ids = {}, {}
    for _, unit in ipairs(joined()) do ids[unit:GetID()] = true; where[unit:GetID()] = unit:GetPlot() end
    local acted = 0
    for _ = 1, 3 do
        coroutine.yield("dusk")
        for i, p in pairs(where) do local unit = barb:GetUnitByID(i); if unit and unit:GetPlot() ~= p then acted = acted + 1; where[i] = nil end end
        coroutine.yield("dawn")
    end
    assert(acted > 0, "no turncoat has done anything in 3 turns")
    say("turncoat: %d of 3 have moved within 3 turns, the bait is %s", acted, live(bait) and "alive" or "dead")
    -- Without the king they are ordinary barbarians
    local mark = tribe().Tribe
    coroutine.yield("dusk")
    king():ChangeDamage(1000, TOWN)
    coroutine.yield("dawn")
    local left = 0
    for unit in barb:Units() do if ids[unit:GetID()] then left = left + 1; equal(unit:GetBarbarianTribe(), -1, "tribe without a king") end end
    assert(left > 0, "all turncoats are gone")
    say("turncoat: %d left without the king, tribe was %d", left, mark)
end

-- The king himself, the shot of his city and its defence against an attack
function test.bastion()
    defect()
    local p, q = ring(HOME, 2)[1], ring(HOME, 1)[1]
    local victim = put(HERO, "WARRIOR", p, 1, 1)
    HOME:GetPlotCity():DoTask(TaskTypes.TASK_RANGED_ATTACK, p:GetX(), p:GetY(), 0)
    assert(gone(victim), "the city did not kill")
    coroutine.yield("dusk")
    equal(#joined(), 1, "turncoats of the city"); half(joined()[1], "the first"); equal(joined()[1]:GetPlot(), p, "place")
    local fool = put(HERO, "SWORDSMAN", q, 1, 1)
    hit(fool, HOME)
    assert(gone(fool), "the attacker of the city lives")
    coroutine.yield("dawn")
    equal(#joined(), 2, "turncoats after the attack on the city")
    local spot
    for _, r in ipairs(ring(HOME, 1)) do if r:GetNumUnits() == 0 then spot = r end end
    local last = put(HERO, "SPEARMAN", spot, 1, 1)
    king():SetMoves(3 * SET.MOVE_DENOMINATOR)
    king():PushMission(MissionTypes.MISSION_MOVE_TO, spot:GetX(), spot:GetY())
    assert(gone(last), "the king did not kill")
    coroutine.yield("dusk")
    equal(#joined(), 3, "turncoats after the king's blow")
end

-- Ships, in the tribe of a king on land
function test.fleetcoat()
    defect()
    local p = at(0, -4)
    local victim, killer = put(HERO, "TRIREME", p, 1, 1), member("TRIREME", ring(p, 1, true)[1], 100)
    hit(killer, p)
    assert(gone(victim), "the ship lives")
    coroutine.yield("dusk")
    equal(#joined(), 1, "ships that changed sides"); half(joined()[1], "the ship")
    assert(joined()[1]:GetPlot():IsWater(), "a ship on land")
    -- Siege units and archers too, and then some turns of peace and war for all of them
    coroutine.yield("dawn")
    local q = at(-4, 6)
    local slinger = member("ARCHER", ring(q, 2)[1], 100)
    for _, what in ipairs({"CATAPULT", "HORSEMAN", "SCOUT"}) do
        local one = put(HERO, what, q, 1, 1)
        hit(slinger, q, true)
        assert(gone(one), what .. " lives")
        coroutine.yield("dusk"); coroutine.yield("dawn")
    end
    equal(#joined(), 4, "turncoats of four kinds")
    target(false)
    troops(many(ARMY + 2, 100))
    local where = {}
    for _ = 1, 12 do turn(); for _, unit in ipairs(joined()) do where[kind(unit)] = (where[kind(unit)] or "") .. string.format(" %d,%d", unit:GetX() - X, unit:GetY() - Y) end end
    for what, way in pairs(where) do say("fleetcoat: %s went%s", what, way) end
    say("fleetcoat: strategy %d, held %d", tribe().Strategy, #tribe().Held)
end

-- At the limit of the tribe, beside a second defender, and without any room
function test.crowd()
    defect()
    local p = at(-6, 8)
    local places = {}
    for distance = 1, 6 do for _, r in ipairs(ring(at(6, 9), distance)) do if r:GetNumUnits() == 0 and not r:IsCity() then places[#places + 1] = r end end end
    for k = 1, LIMIT - 1 do member(nil, assert(places[k], "no room"), 1) end
    local bow = member("ARCHER", ring(p, 2)[1], 100)
    local function size() local all = 0; for unit in barb:Units() do if unit:GetBarbarianTribe() == tribe().Tribe and unit:IsCombatUnit() and unit:GetID() ~= tribe().UnitID then all = all + 1 end end return all end
    equal(size(), LIMIT, "troops before")
    local first, second = put(HERO, "WARRIOR", p, 1, 1), put(HERO, "WARRIOR", p, 1, 1)
    hit(bow, p, true)
    assert(gone(first) ~= gone(second), "one of two should die")
    T.train = true
    coroutine.yield("dusk")
    equal(#joined(), 1, "turncoats beside a second defender"); half(joined()[1], "the first")
    equal(far(joined()[1]:GetPlot(), p), 1, "distance from the place with a second defender")
    equal(far(joined()[1]:GetPlot(), live(bow):GetPlot()), 1, "distance from the killer")
    equal(size(), LIMIT + 1, "troops above the limit")
    local survivor = gone(first) and second or first
    live(survivor):SetXY(at(-14, 9):GetX(), at(-14, 9):GetY())   -- nobody else falls
    for _ = 1, 2 do coroutine.yield("dawn") end
    local full = size()   -- the city finishes whoever it was training before
    assert(full <= LIMIT + 2, "the city went on training above the limit")
    for _ = 1, 3 do coroutine.yield("dawn") end
    equal(size(), full, "troops three turns later: nobody is trained above the limit")
    say("crowd: %d troops with the turncoat, then %d", LIMIT + 1, full)
    T.train = nil
    -- Enemies on all sides
    local old = joined()[1]; if old then old:Kill() end
    local left = survivor
    live(left):SetXY(p:GetX(), p:GetY()); heal(live(left), 1); local buddy = put(HERO, "WARRIOR", p, 1, 1)
    for _, r in ipairs(ring(p, 1)) do for unit in barb:Units() do if unit:GetPlot() == r then unit:Kill() end end; put(HERO, "WARRIOR", r, 100) end
    if not live(bow) then bow = member("ARCHER", ring(p, 2)[1], 100) else live(bow):SetXY(ring(p, 2)[1]:GetX(), ring(p, 2)[1]:GetY()) end
    local before = #joined()
    hit(bow, p, true)
    assert(gone(left) ~= gone(buddy), "one of two should die again")
    coroutine.yield("dusk")
    equal(#joined(), before, "turncoats without any room")
    say("crowd: %d troops, limit %d", size(), LIMIT)
end

-- They only join while the tribe is below its limit, also when several of them fall in one turn
function test.room()
    defect()
    equal(SET.BARBARIAN_TRIBE_TURNCOAT_WITHIN_LIMIT, 1, "BARBARIAN_TRIBE_TURNCOAT_WITHIN_LIMIT")
    local places, fillers = {}, {}
    for distance = 1, 6 do for _, r in ipairs(ring(at(6, 9), distance)) do if r:GetNumUnits() == 0 and not r:IsCity() then places[#places + 1] = r end end end
    local function size() local all = 0; for unit in barb:Units() do if unit:GetBarbarianTribe() == tribe().Tribe and unit:IsCombatUnit() and not unit:IsDelayedDeath() and unit:GetID() ~= tribe().UnitID then all = all + 1 end end return all end
    -- Archers kill so many warriors before the turn goes on
    local spots = {at(-8, 8), at(-4, 8), at(0, 9)}
    local function strike(count)
        local bows, victims = {}, {}
        for i = 1, count do
            for _, unit in ipairs(joined()) do if unit:GetPlot() == spots[i] then unit:SetXY(ring(at(-14, 9), i)[1]:GetX(), ring(at(-14, 9), i)[1]:GetY()) end end
            bows[i], victims[i] = member("ARCHER", ring(spots[i], 2)[1], 100), put(HERO, "WARRIOR", spots[i], 1, 1)
        end
        for i = 1, count do hit(bows[i], spots[i], true); assert(gone(victims[i]), "victim " .. i .. " lives") end
        return bows
    end
    -- Weak troops until there are so many
    local function fill(troops)
        local n = 0
        while size() < troops do n = n + 1; local r = assert(places[n], "no room"); if r:GetNumUnits() == 0 then fillers[#fillers + 1] = member(nil, r, 1) end end
        while size() > troops do remove(assert(table.remove(fillers), "nobody is left to remove")) end
    end
    fill(LIMIT - 4)
    local bows = strike(3)
    equal(size(), LIMIT - 1, "troops before anybody joins")
    coroutine.yield("dusk")
    equal(#joined(), 1, "turncoats of three who fell with room for one"); half(joined()[1], "the turncoat")
    equal(size(), LIMIT, "troops after three fell")
    coroutine.yield("dawn")
    for _, piece in ipairs(bows) do remove(piece) end
    fill(LIMIT - 1)
    strike(1)
    equal(size(), LIMIT, "troops at the limit")
    coroutine.yield("dusk")
    equal(#joined(), 1, "turncoats at the limit")
    coroutine.yield("dawn")
    fill(LIMIT - 5)
    strike(2)
    coroutine.yield("dusk")
    equal(#joined(), 3, "turncoats below the limit")
    equal(size(), LIMIT - 1, "troops below the limit")
    say("room: %d of %d troops, 3 of 6 joined", size(), LIMIT)
end

-- Who does not change sides
function test.loyal()
    defect()
    for _, case in ipairs({{"BAZOOKA"}, {"CITADEL_EARLY"}, {"BARBARIAN_KING_BURH"}, {"BARBARIAN_KING_VERCINGETORIX"}, {"SWORDSMAN", "crowned"}, {"WORKER"}, {"WARRIOR", "embarked"}, {"WARRIOR", "camp"}, {"WARRIOR", "off"}, {"WARRIOR", "control"}}) do
        local what, how = case[1], case[2]
        for _, unit in ipairs(joined()) do unit:Kill() end
        local p = how == "embarked" and at(-6, -1) or at(-6, 8)
        local bow = how == "camp" and put(BARB, "ARCHER", ring(p, 2)[1], 100) or member("ARCHER", ring(p, 2)[1], 100)
        live(bow):SetHasPromotion(id.PROMOTION_INDIRECT_FIRE, true)
        local victim
        if how == "embarked" then
            local shore = at(-6, 0)
            victim = put(HERO, what, shore, 1); live(victim):SetHasPromotion(id.PROMOTION_EMBARKATION, true)
            live(victim):Embark(p); live(victim):SetXY(p:GetX(), p:GetY()); live(victim):SetEmbarked(true); heal(live(victim), 1)
            assert(live(victim) and live(victim):IsEmbarked(), "not embarked")
        else victim = put(HERO, what, p, nil, 1) end
        if how == "crowned" then live(victim):SetHasPromotion(id.PROMOTION_KING_ARMINIUS, true) end
        Game.SetOption(RAGING, how ~= "off")
        hit(bow, p, true)
        local dead = gone(victim)
        coroutine.yield("dusk")
        local n = #joined()
        say("loyal: %s %s dead %s, joined %d", what, how or "", tostring(dead), n)
        assert(dead, what .. " " .. (how or "") .. " did not die")
        equal(n, how == "control" and 1 or 0, "turncoats of " .. what .. " " .. (how or ""))
        coroutine.yield("dawn")
        remove(bow)
    end
end

-- A city falls with two defenders in it. They leave it on the other side, and the city has one owner
function test.garrison()
    defect()
    found(RIVAL, TARGET)
    local one, two = put(RIVAL, "WARRIOR", TARGET, 1), put(RIVAL, "SPEARMAN", TARGET, 1)
    local killer = member(nil, ring(TARGET, 1)[1], 100)
    live(killer):SetXY(TARGET:GetX(), TARGET:GetY())
    equal(TARGET:GetPlotCity():GetOwner(), BARB, "owner of the city")
    assert(gone(one) and gone(two), "the garrison lives")
    local list = joined()
    equal(#list, 2, "turncoats of the garrison")
    for _, unit in ipairs(list) do half(unit, "a defender"); equal(far(unit:GetPlot(), TARGET), 1, "distance from the city") end
    coroutine.yield("dusk"); coroutine.yield("dawn")
    equal(#tribe().Held, 1, "cities that they hold")
end

-- A battle that is lost: a dozen defenders, two for each place, against the usual troops of the tribe
function test.rout()
    defect()
    local size = function() local all, hp = 0, 0; for unit in barb:Units() do if unit:GetBarbarianTribe() == tribe().Tribe and unit:GetID() ~= tribe().UnitID then all = all + 1; hp = hp + health(unit) end end return all, hp end
    target(false)
    local army = {}
    for _, p in ipairs(ring(TARGET, 1)) do for _ = 1, 2 do army[#army + 1] = put(RIVAL, "WARRIOR", p) end end
    troops(many(ARMY + 2, 20))
    local start = size()
    local lines, most = {}, 0
    for i = 1, 25 do
        local k = turn()
        local n, hp = size()
        most = math.max(most, n)
        lines[#lines + 1] = string.format("%d/%d", n, count(army, function() return true end))
        if #k.Held > 0 and count(army, function() return true end) == 0 then break end
    end
    say("rout: tribe %d at the start, at most %d; tribe/defenders by turn: %s; turncoats alive %d, held %d", start, most, table.concat(lines, " "), #joined(), #tribe().Held)
    assert(most > start, "the tribe did not grow")
end

-- Whoever beats the king in battle gets him, his city and all others that he holds, in the same turn
function test.empire()
    rage(true)
    spared = HERO
    empire(3)
    coroutine.yield("dusk")
    state(HERO)
    local before, places = Players[HERO]:GetNumNotifications(), {HOME, MORE[1], MORE[2], MORE[3]}
    local kind = defeat(HERO)
    coroutine.yield("dawn")
    equal(#Game.GetBarbarianKings(), 0, "kings")
    equal(owned(HERO, places), 4, "cities of the victor")
    equal(kingsOf(HERO, kind), 1, "kings of the victor")
    equal(barb:GetNumCities(), 0, "cities of the barbarians")
    state(HERO)
    if Players[HERO]:IsHuman() then
        equal(heard(HERO, before, "BARBARIAN_EMPIRE"), 1, "messages about the empire")
        -- What the player would choose in the popups: annex the first city and make puppets of the others
        for i, p in ipairs(places) do p:GetPlotCity():DoTask(i == 1 and TaskTypes.TASK_ANNEX_PUPPET or TaskTypes.TASK_CREATE_PUPPET, -1, -1, 0) end
        state(HERO)
    end
    for _ = 1, 5 do coroutine.yield("dawn") end
    state(HERO)
end

-- Taking his own first city counts as well
function test.throne()
    rage(true)
    spared = HERO
    empire(3)
    coroutine.yield("dusk")
    local before, kind = Players[HERO]:GetNumNotifications(), king():GetUnitType()
    king():SetXY(at(0, 3):GetX(), at(0, 3):GetY())
    local piece = put(HERO, "INFANTRY", ring(HOME, 1)[1], 500)
    live(piece):SetXY(HOME:GetX(), HOME:GetY())
    coroutine.yield("dawn")
    equal(#Game.GetBarbarianKings(), 0, "kings")
    equal(owned(HERO, {HOME, MORE[1], MORE[2], MORE[3]}), 4, "cities of the victor")
    equal(kingsOf(HERO, kind), 1, "kings of the victor")
    equal(kingsOf(BARB, kind), 0, "kings of the barbarians")
    state(HERO)
    if Players[HERO]:IsHuman() then equal(heard(HERO, before, "BARBARIAN_EMPIRE"), 1, "messages about the empire") end
end

-- A city-state cannot hold a king. He is gone, and his cities stay barbarian. It keeps only the city that it took itself
function test.bystander(take)
    rage(true)
    empire(3)
    coroutine.yield("dusk")
    local kind = king():GetUnitType()
    if take then
        king():SetXY(at(0, 3):GetX(), at(0, 3):GetY())
        live(put(TOWN, "INFANTRY", ring(HOME, 1)[1], 500)):SetXY(HOME:GetX(), HOME:GetY())
    else
        king():ChangeDamage(1000, TOWN)
    end
    coroutine.yield("dawn")
    equal(#Game.GetBarbarianKings(), 0, "kings")
    equal(kingsOf(BARB, kind) + kingsOf(TOWN, kind) + kingsOf(HERO, kind), 0, "units of the king")
    equal(owned(BARB, {MORE[1], MORE[2], MORE[3]}), 3, "captured cities that stay barbarian")
    equal(HOME:GetPlotCity():GetOwner(), take and TOWN or BARB, "owner of his own city")
    arrivals, T.train = {}, true
    for _ = 1, 3 do coroutine.yield("dawn") end
    for _, a in ipairs(arrivals) do equal(a.tribe, -1, "tribe of a unit without a king") end
    say("bystander: the cities without a king trained %d units in 3 turns", #arrivals)
end
function test.usurper() test.bystander(true) end

-- The king has taken the last city of a civilization and the capital of a city-state. Both are out of the game until the victor decides
function test.fallen()
    rage(true)
    spared = HERO
    wall(false)
    for city in Players[RIVAL]:Cities() do if city:Plot() ~= TARGET and not city:IsCapital() then error("another city of the rival") end end
    local seat = Players[RIVAL]:GetCapitalCity():Plot()
    seize(TARGET); seize(seat); seize(TOWNPLOT, TOWN)
    turn()
    equal(#tribe().Held, 3, "cities that they hold")
    assert(not Players[RIVAL]:IsAlive() and not Players[TOWN]:IsAlive(), "somebody lives on without a city")
    coroutine.yield("dusk")
    defeat(HERO)
    coroutine.yield("dawn")
    equal(barb:GetNumCities(), 0, "cities of the barbarians")
    for _, p in ipairs({HOME, TARGET, seat, TOWNPLOT}) do say("fallen: the city at %d,%d belongs to player %d, founder %d", p:GetX(), p:GetY(), p:GetPlotCity():GetOwner(), p:GetPlotCity():GetOriginalOwner()) end
    say("fallen: civilization alive %s, city-state alive %s", tostring(Players[RIVAL]:IsAlive()), tostring(Players[TOWN]:IsAlive()))
    state(HERO)
end

-- Without the option they burn what they can, hold a capital, and the victor gets the king and his own city only
function test.burnt()
    Game.SetOption(RAGING, false)
    spared = HERO
    seize(TARGET); seize(NEXT)
    local seat = Players[OTHER]:GetCapitalCity():Plot()
    found(OTHER, at(18, 6))
    seize(seat)
    turn()
    equal(tribe().Burned, 2, "cities burned")
    equal(#tribe().Held, 1, "cities that they hold")
    assert(not TARGET:IsCity() and not NEXT:IsCity(), "a city was not burned")
    equal(live(member(nil, at(-3, 6), 20)):GetMaxHitPoints(), 100 + 2 * SET.BARBARIAN_TRIBE_BURN_HIT_POINTS, "hit points")
    coroutine.yield("dusk")
    local before = Players[HERO]:GetNumNotifications()
    local kind = defeat(HERO)
    coroutine.yield("dawn")
    equal(owned(HERO, {HOME}), 1, "the king's city")
    equal(kingsOf(HERO, kind), 1, "kings of the victor")
    equal(seat:GetPlotCity():GetOwner(), BARB, "owner of the capital that he held")
    if Players[HERO]:IsHuman() then equal(heard(HERO, before, "BARBARIAN_KING_SURRENDERED"), 1, "messages about the king") end
end

-- ---------------------------------- with Raging Barbarians, if the mod wants it: plunder heals them and builds up the king's cities
local function learn(...) for _, tech in ipairs({...}) do Teams[barb:GetTeam()]:SetHasTech(id["TECH_" .. tech], true) end end
-- One of the tribe, or this unit, pillages an improvement of the rival, far from the cities of the tribe
local function loot(kind, unit, hp, p)
    for i = 0, Map.GetNumPlots() - 1 do
        local q = Map.GetPlotByIndex(i)
        if not p and q:GetY() > Y + 1 and far(q, HOME) >= 5 and far(q, TOWNPLOT) >= 4 and q:GetOwner() ~= BARB and not q:IsCity() and q:GetNumUnits() == 0 and q:GetImprovementType() == -1 then p = q end
    end
    farm(p, RIVAL, kind)
    if unit then unit:SetXY(p:GetX(), p:GetY()) else unit = live(member(nil, p, 40, hp)) end
    unit:SetMoves(2 * SET.MOVE_DENOMINATOR)
    unit:PushMission(MissionTypes.MISSION_PILLAGE)
    assert(p:IsImprovementPillaged() or p:GetImprovementType() == -1, "nobody pillaged the " .. (kind or "FARM"))
    return unit, p
end
-- What a city has: its improvements by plot, the land without any, the buildings that plunder can bring, and the cheapest one that it could build now
local function wealth(place)
    local w, city = {land = {}, count = 0, broken = 0, free = 0, buildings = {}}, place:GetPlotCity()
    for i = 0, Map.GetNumPlots() - 1 do
        local p = Map.GetPlotByIndex(i)
        local worker = p:GetWorkingCity()
        if p:GetOwner() == BARB and p ~= place and not p:IsCity() and worker and worker:GetID() == city:GetID() then
            local kind = p:GetImprovementType()
            if kind == -1 then if not p:IsWater() then w.free = w.free + 1 end elseif p:IsImprovementPillaged() then w.broken = w.broken + 1 else w.count = w.count + 1; w.land[i] = GameInfo.Improvements[kind].Type:sub(13) end
        end
    end
    local lowest
    for row in GameInfo.BarbarianCity_PlunderBuildings() do
        local b = GameInfo.Buildings[row.BuildingType]
        if city:GetNumBuilding(b.ID) > 0 then w.buildings[#w.buildings + 1] = b.Type:sub(10)
        elseif city:CanConstruct(b.ID) and (not lowest or b.Cost < lowest or (b.Cost == lowest and b.ID < w.next)) then lowest, w.next = b.Cost, b.ID end
    end
    return w
end
local function news(before, after)
    local what
    for i, kind in pairs(after.land) do if not before.land[i] then what = kind end end
    return what
end
local function plunders() rage(true); assert(SET.BARBARIAN_TRIBE_RAGING_PLUNDER == 1, "plunder does nothing in this database") end
local WHOLE, PART, REACH = SET.BARBARIAN_TRIBE_PLUNDER_HEAL, SET.BARBARIAN_TRIBE_PLUNDER_TROOP_HEAL, SET.BARBARIAN_TRIBE_PLUNDER_HEAL_RANGE

-- Who plunders and those of his tribe near him heal, and nobody else does. Every plunder counts
function test.spoils()
    plunders()
    another()
    local p = at(-3, 6)
    local function beside(distance, home) for _, q in ipairs(ring(p, distance)) do if q:GetNumUnits() == 0 and not q:IsCity() then return q end end end
    local near, edge, beyond = member(nil, beside(1), 40, 20), member(nil, beside(REACH), 40, 20), member(nil, beside(REACH + 1), 40, 20)
    local foreign = member(nil, beside(1), 40, 20, SECOND)
    local wild = put(BARB, "BARBARIAN_WARRIOR", beside(1), 40, 20)
    local sound = member(nil, beside(2), 40)
    local seat = beside(2)
    king():SetXY(seat:GetX(), seat:GetY())
    heal(king(), 20)
    local raider = loot("FARM", nil, 20, p)
    equal(health(raider), 20 + WHOLE, "hit points of the one who plunders")
    equal(health(live(near)), 20 + PART, "hit points one tile away")
    equal(health(live(edge)), 20 + PART, "hit points at the edge")
    equal(health(king()), 20 + PART, "hit points of the king near them")
    equal(health(live(beyond)), 20, "hit points further away")
    equal(health(live(foreign)), 20, "hit points in another tribe")
    equal(health(live(wild)), 20, "hit points without a tribe")
    equal(live(sound):GetDamage(), 0, "damage of one who was not hurt")
    -- The second plunder of the turn, by the one beside him
    loot("MINE", live(near), nil, live(near):GetPlot())
    equal(health(live(near)), 20 + PART + WHOLE, "hit points after the second plunder")
    equal(health(raider), math.min(raider:GetMaxHitPoints(), 20 + WHOLE + PART), "hit points of the first one after it")
    equal(health(king()), 20 + (far(king():GetPlot(), live(near):GetPlot()) <= REACH and 2 or 1) * PART, "hit points of the king after it")
    -- What an ability heals comes on top
    local able = GameInfo.UnitPromotions.PROMOTION_KING_FRITIGERN
    local piece = member(nil, at(4, 11), 40)
    live(piece):SetHasPromotion(able.ID, true)
    heal(live(piece), 10)
    loot("FARM", live(piece), nil, live(piece):GetPlot())
    equal(health(live(piece)), 10 + WHOLE + able.ImprovementPillageHeal, "hit points with Fritigern's ability")
    -- A road brings nothing
    local walker, road = member(nil, at(8, 9), 40, 20), at(8, 9)
    road:SetOwner(RIVAL, Players[RIVAL]:GetCapitalCity():GetID(), true, true)
    road:SetRouteType(id.ROUTE_ROAD)
    live(walker):SetMoves(2 * SET.MOVE_DENOMINATOR)
    live(walker):PushMission(MissionTypes.MISSION_PILLAGE)
    assert(road:IsRoutePillaged(), "nobody pillaged the road")
    equal(health(live(walker)), 20, "hit points after pillaging a road")
end

-- One improvement and one building per turn, of the pillaged kind if it fits, and a pillaged tile first
function test.gift()
    plunders()
    learn("AGRICULTURE", "MASONRY", "ANIMAL_HUSBANDRY", "THE_WHEEL", "CONSTRUCTION")
    local own = {}
    for _, p in ipairs(ring(HOME, 1)) do if p:GetOwner() == BARB and p:GetY() >= Y then own[#own + 1] = p end end
    assert(#own >= 4, "too little land")
    own[1]:SetPlotType(PlotTypes.PLOT_HILLS, false, false)
    local function day(kind, want)
        local before = wealth(HOME)
        loot(kind)
        local after = wealth(HOME)
        local new = news(before, after)
        equal(after.count, before.count + 1, "improvements after " .. kind)
        equal(#after.buildings, #before.buildings + 1, "buildings after " .. kind)
        assert(before.next and HOME:GetPlotCity():GetNumBuilding(before.next) == 1, "not the cheapest building")
        if want then equal(new, want, "improvement for " .. kind) end
        loot("FARM")   -- the same turn
        local again = wealth(HOME)
        equal(again.count, after.count, "improvements after the second plunder")
        equal(#again.buildings, #after.buildings, "buildings after the second plunder")
        say("gift: %s brings %s and %s", kind, new, GameInfo.Buildings[before.next].Type)
        arrivals = {}
        turn()
        equal(#arrivals, SET.BARBARIAN_TRIBE_PILLAGE_UNITS, "free units")
        for key in pairs(mine) do mine[key] = nil end
        tidy()
        return new
    end
    day("MINE", "MINE")
    equal(own[1]:GetImprovementType(), id.IMPROVEMENT_MINE, "improvement on the hill")
    day("FARM", "FARM")
    own[1]:SetImprovementPillaged(true)
    local before = wealth(HOME)
    day("FARM", "MINE")
    assert(not own[1]:IsImprovementPillaged(), "the mine is not repaired")
    equal(wealth(HOME).free, before.free, "free tiles after a repair")
    local random = day("MANUFACTORY")
    assert(random ~= "MANUFACTORY", "the work of a great person")
    for i in pairs(wealth(HOME).land) do
        local unit = live(member(nil, Map.GetPlotByIndex(i), 40))
        unit:SetMoves(2 * SET.MOVE_DENOMINATOR)
        assert(not unit:CanPillage(unit:GetPlot()), "they can pillage their own land")
        break
    end
end

-- The king's own city is filled first, and then the next one. Barbarians do not touch the land of others
function test.spill()
    plunders()
    learn("AGRICULTURE", "MASONRY")
    empire(1)
    local place, first = MORE[1], {}
    local others = {}
    for i = 0, Map.GetNumPlots() - 1 do local p = Map.GetPlotByIndex(i); if p:GetOwner() ~= BARB then others[i] = p:GetImprovementType() end end
    local a, b, days = wealth(HOME), wealth(place), 0
    for d = 1, 40 do
        local _, spot = loot("FARM")
        others[spot:GetPlotIndex()] = nil
        local x, y = wealth(HOME), wealth(place)
        if y.count > b.count or y.broken < b.broken then equal(x.count, a.count, "improvements at home on the day of the first abroad"); first.land = first.land or d end
        if #y.buildings > #b.buildings then assert(not a.next, "the home city could have had the building"); first.building = first.building or d end
        assert(x.count + x.broken + y.count + y.broken >= a.count + a.broken + b.count + b.broken, "an improvement was lost")
        assert(x.count - a.count + y.count - b.count <= 1 and #x.buildings - #a.buildings + #y.buildings - #b.buildings <= 1, "too much in one turn")
        if x.count == a.count and y.count == b.count and #x.buildings == #a.buildings and #y.buildings == #b.buildings then break end
        a, b, days = x, y, d
        turn()
        for key in pairs(mine) do mine[key] = nil end
        tidy()
    end
    assert(first.land and first.building, "nothing for the second city")
    for i, kind in pairs(others) do local p = Map.GetPlotByIndex(i); if p:GetOwner() ~= BARB then equal(p:GetImprovementType(), kind, "improvement in the land of others") end end
    say("spill: home %d improvements, %s. Second city from day %d and %d: %d improvements, %s. Nothing left after %d days", a.count, table.concat(a.buildings, " "), first.land, first.building, b.count, table.concat(b.buildings, " "), days)
end

-- A tribe that has all its units gets the rest all the same
function test.brim()
    plunders()
    learn("AGRICULTURE")
    local places = {}
    for distance = 5, 9 do for _, p in ipairs(ring(HOME, distance)) do if p:GetNumUnits() == 0 and not p:IsCity() and far(p, TOWNPLOT) > 1 then places[#places + 1] = p end end end
    for i = 1, LIMIT - 1 do member(nil, assert(places[i], "no room"), 1) end
    local before = wealth(HOME)
    loot("FARM")   -- the last place
    local after = wealth(HOME)
    equal(after.count, before.count + 1, "improvements at the limit")
    equal(#after.buildings, #before.buildings + 1, "buildings at the limit")
    arrivals = {}
    turn()
    equal(#arrivals, 0, "free units at the limit")
end

-- A trade route heals them and brings a random improvement
function test.trade()
    plunders()
    learn("AGRICULTURE")
    for tech in GameInfo.Technologies() do if tech.Era == "ERA_ANCIENT" or tech.Era == "ERA_CLASSICAL" then Teams[Players[RIVAL]:GetTeam()]:SetHasTech(tech.ID, true) end end
    found(OTHER, NEXT)
    spared = RIVAL   -- the caravan is a new unit
    Teams[Players[RIVAL]:GetTeam()]:Meet(Players[OTHER]:GetTeam(), true)
    Teams[Players[RIVAL]:GetTeam()]:MakePeace(Players[OTHER]:GetTeam())
    for i = 0, Map.GetNumPlots() - 1 do Map.GetPlotByIndex(i):SetRevealed(Players[RIVAL]:GetTeam(), true) end
    local van = live(put(RIVAL, "CARAVAN", TARGET))
    van:SetMoves(2 * SET.MOVE_DENOMINATOR)
    assert(van:CanMakeTradeRouteAt(TARGET, NEXT:GetX(), NEXT:GetY(), TradeConnectionTypes.TRADE_CONNECTION_INTERNATIONAL), "no trade route")
    -- It takes an order only in its owner's own turn
    T.rival = function()
        van:SetMoves(2 * SET.MOVE_DENOMINATOR)
        van:PushMission(MissionTypes.MISSION_ESTABLISH_TRADE_ROUTE, NEXT:GetPlotIndex(), TradeConnectionTypes.TRADE_CONNECTION_INTERNATIONAL)
        T.rival = nil
    end
    local thief, near
    for _ = 1, 12 do
        turn()
        for key in pairs(mine) do mine[key] = nil end
        tidy()
        for unit in Players[RIVAL]:Units() do
            local p = unit:GetPlot()
            if not thief and unit:IsTrade() and not p:IsCity() then
                thief = live(member(nil, p, 40, 20))
                thief:SetMoves(2 * SET.MOVE_DENOMINATOR)
                assert(thief:CanPlunderTradeRoute(p), "the caravan cannot be plundered")
            end
        end
        if thief then break end
    end
    assert(thief, "nobody found the caravan")
    for _, q in ipairs(ring(thief:GetPlot(), 1)) do if not near and q:GetNumUnits() == 0 and not q:IsCity() then near = member(nil, q, 40, 20) end end
    local before = wealth(HOME)
    thief:PushMission(MissionTypes.MISSION_PLUNDER_TRADE_ROUTE)
    local after = wealth(HOME)
    equal(health(thief), 20 + WHOLE, "hit points of the one who plunders")
    equal(health(live(near)), 20 + PART, "hit points beside him")
    equal(after.count, before.count + 1, "improvements")
    equal(#after.buildings, #before.buildings + 1, "buildings")
    say("trade: a caravan brings %s", news(before, after))
end

-- The buildings that plunder can bring, one of each in this city. Which of them does it still have? Some civilizations have their own instead
local function stock(place)
    for row in GameInfo.BarbarianCity_PlunderBuildings() do place:GetPlotCity():SetNumRealBuilding(id[row.BuildingType], 1) end
end
local function stocked(place)
    local city, there, gone = place:GetPlotCity(), {}, {}
    for row in GameInfo.BarbarianCity_PlunderBuildings() do
        local b = GameInfo.Buildings[row.BuildingType]
        local own = GameInfo.Civilization_BuildingClassOverrides({CivilizationType = GameInfo.Civilizations[Players[city:GetOwner()]:GetCivilizationType()].Type, BuildingClassType = b.BuildingClass})()
        local list = city:GetNumRealBuilding(id[own and own.BuildingType or b.Type]) > 0 and there or gone
        list[#list + 1] = b.Type:sub(10)
    end
    return there, gone
end
local function all(place, what) local _, gone = stocked(place); equal(table.concat(gone, " "), "", "buildings lost in " .. what) end
-- Some of them are never captured, so all of them are there only if the king is defeated
local function some(place, what)
    local there, gone = stocked(place)
    for _, b in ipairs(gone) do assert(GameInfo.Buildings["BUILDING_" .. b].ConquestProb < 100 or GameInfo.Buildings["BUILDING_" .. b].NeverCapture, b .. " is lost in " .. what) end
    for _, b in ipairs(there) do assert(not GameInfo.Buildings["BUILDING_" .. b].NeverCapture, b .. " stays in " .. what) end
    assert(#gone > 0, "nothing is lost in " .. what)
    say("%s: %d buildings stay, %d are lost", what, #there, #gone)
end

-- One held city falls while the king lives: the usual rules. Then his first city is stormed, and all that is left goes to the victor whole
function test.prize()
    plunders()
    learn("AGRICULTURE", "MASONRY")
    spared = HERO
    empire(3)
    for _ = 1, 3 do loot("FARM"); turn(); for key in pairs(mine) do mine[key] = nil end; tidy() end
    local before = wealth(HOME)
    assert(before.count >= 3, "too little to lose")
    for _, p in ipairs({HOME, MORE[1], MORE[2], MORE[3]}) do stock(p) end
    Players[HERO]:AcquireCity(MORE[3]:GetPlotCity(), true, false)
    some(MORE[3], "a held city")
    coroutine.yield("dusk")
    king():SetXY(at(0, 3):GetX(), at(0, 3):GetY())
    live(put(HERO, "INFANTRY", ring(HOME, 1)[1], 500)):SetXY(HOME:GetX(), HOME:GetY())
    equal(HOME:GetPlotCity():GetOwner(), HERO, "owner of the first city")
    all(HOME, "the first city")
    coroutine.yield("dawn")
    equal(owned(HERO, {HOME, MORE[1], MORE[2], MORE[3]}), 4, "cities of the victor")
    all(MORE[1], "the second city")
    all(MORE[2], "the third city")
    local kept = 0
    for i in pairs(before.land) do if Map.GetPlotByIndex(i):GetImprovementType() ~= -1 then kept = kept + 1 end end
    equal(kept, before.count, "improvements after the conquest")
end

-- The same if the king is beaten in battle. With a city-state as the victor his cities stay barbarian, and fall by the usual rules later
function test.heir()
    plunders()
    spared = HERO
    empire(2)
    for _, p in ipairs({HOME, MORE[1], MORE[2]}) do stock(p) end
    coroutine.yield("dusk")
    defeat(HERO)
    coroutine.yield("dawn")
    equal(owned(HERO, {HOME, MORE[1], MORE[2]}), 3, "cities of the victor")
    for i, p in ipairs({HOME, MORE[1], MORE[2]}) do all(p, "city " .. i) end
end
function test.orphan()
    plunders()
    empire(1)
    stock(HOME); stock(MORE[1])
    coroutine.yield("dusk")
    king():ChangeDamage(1000, TOWN)
    coroutine.yield("dawn")
    equal(#Game.GetBarbarianKings(), 0, "kings")
    Players[HERO]:AcquireCity(HOME:GetPlotCity(), true, false)
    some(HOME, "a city without a king")
end
-- Without the option the usual rules are all there is
function test.plain()
    Game.SetOption(RAGING, false)
    spared = HERO
    stock(HOME)
    coroutine.yield("dusk")
    defeat(HERO)
    coroutine.yield("dawn")
    equal(owned(HERO, {HOME}), 1, "cities of the victor")
    some(HOME, "his city without the option")
end

-- When nothing is left to improve, the first city claims one tile per turn that nobody owns or uses, and the next plunder improves it
function test.claim()
    plunders()
    learn("AGRICULTURE")
    local function mineOnly(p) return p:GetOwner() == BARB end
    local city = HOME:GetPlotCity()
    for _, p in ipairs(ring(HOME, 1)) do if mineOnly(p) then p:SetImprovementType(id.IMPROVEMENT_FARM) end end
    -- What the second ring has: a camp, ruins, a fort that somebody pays for, somebody's unit, somebody's land, a mountain and a cow. Snow is further away
    local second, taboo = ring(HOME, 2), {}
    assert(#second >= 7, "too little land")
    second[1]:SetImprovementType(id.IMPROVEMENT_BARBARIAN_CAMP)
    second[2]:SetImprovementType(id.IMPROVEMENT_GOODY_HUT)
    second[3]:SetImprovementType(id.IMPROVEMENT_FORT); second[3]:SetPlayerResponsibleForImprovement(HERO)
    put(HERO, "WARRIOR", second[4])
    second[5]:SetOwner(OTHER, Players[OTHER]:GetCapitalCity():GetID(), true, true)
    second[6]:SetPlotType(PlotTypes.PLOT_MOUNTAIN, false, false)
    for i = 1, 6 do taboo[second[i]:GetPlotIndex()] = {i, second[i]:GetOwner(), second[i]:GetImprovementType()} end
    local cold = ring(HOME, 3)[1]
    cold:SetTerrainType(id.TERRAIN_SNOW, false, false)
    second[7]:SetResourceType(id.RESOURCE_COW, 1)
    local hero = Players[HERO]:GetTeam()
    second[7]:ChangeVisibilityCount(hero, 1, -1, true, true)
    local owner = {}
    local function look() local new = {}; for i = 0, Map.GetNumPlots() - 1 do local p = Map.GetPlotByIndex(i); if p:GetOwner() == BARB and owner[i] ~= BARB then new[#new + 1] = p; assert(owner[i] == nil or owner[i] == -1, "land of player " .. tostring(owner[i])) end; owner[i] = p:GetOwner() end return new end
    look()
    local claimed, all = 0, {}
    for day = 1, 40 do
        spared = HERO
        for _, p in ipairs(look()) do taboo[p:GetPlotIndex()] = nil end   -- the border can also grow by itself
        local before = wealth(HOME)
        loot("FARM")
        local new = look()
        local after = wealth(HOME)
        assert(#new <= 1, "more than one tile")
        if after.count > before.count then equal(#new, 0, "tiles on a day with an improvement") end
        local p = new[1]
        if p then
            claimed = claimed + 1
            all[#all + 1] = p
            assert(not taboo[p:GetPlotIndex()], "tile " .. tostring((taboo[p:GetPlotIndex()] or {})[1]) .. " is not free")
            if second[7]:GetOwner() ~= BARB then equal(before.free, 0, "free tiles before the claim") end   -- they may not know yet how to improve that one
            assert(p:GetWorkingCity() and p:GetWorkingCity():GetID() == city:GetID(), "another city works it")
            local beside = false
            for d = 0, DirectionTypes.NUM_DIRECTION_TYPES - 1 do local q = Map.PlotDirection(p:GetX(), p:GetY(), d); if q and q:GetOwner() == BARB then beside = true end end
            assert(beside, "a tile apart from the others")
            if p == second[7] then equal(p:GetRevealedOwner(hero, false), BARB, "border that a civilization sees") end
            assert(p ~= cold, "a tile that nobody can work")
            loot("FARM")
            equal(#look(), 0, "tiles after the second plunder of the turn")
        elseif after.count == before.count then
            break
        end
        turn()
        for key in pairs(mine) do mine[key] = nil end
        tidy()
        put(HERO, "WARRIOR", second[4])
    end
    assert(claimed >= 5, "only " .. claimed .. " tiles")
    equal(second[7]:GetOwner(), BARB, "owner of the tile with the cow")
    for i, t in pairs(taboo) do local p = Map.GetPlotByIndex(i); equal(p:GetOwner(), t[2], "owner of tile " .. t[1]); equal(p:GetImprovementType(), t[3], "improvement of tile " .. t[1]) end
    say("claim: %d tiles, the last at distance %d, %d improvements", claimed, far(HOME, all[#all]), wealth(HOME).count)
    -- The land goes with the city
    Players[HERO]:AcquireCity(city, true, false)
    for _, p in ipairs(all) do equal(p:GetOwner(), HERO, "owner of a claimed tile after the conquest") end
end

-- A random improvement gives Food or Production, also if they know others
function test.useful()
    plunders()
    for tech in GameInfo.Technologies() do if tech.Era == "ERA_ANCIENT" or tech.Era == "ERA_CLASSICAL" or tech.Era == "ERA_MEDIEVAL" then learn(tech.Type:sub(6)) end end
    local own, seen = {}, {}
    for _, p in ipairs(ring(HOME, 1)) do if p:GetOwner() == BARB then own[#own + 1] = p end end
    own[1]:SetResourceType(id.RESOURCE_DEER, 1); own[1]:SetFeatureType(id.FEATURE_FOREST)
    own[2]:SetResourceType(id.RESOURCE_SILK, 1)
    own[3]:SetFeatureType(id.FEATURE_JUNGLE)
    for _ = 1, 14 do
        local before = wealth(HOME)
        loot("MANUFACTORY")
        for i, kind in pairs(wealth(HOME).land) do
            if not before.land[i] then
                local p, what = Map.GetPlotByIndex(i), id["IMPROVEMENT_" .. kind]
                local food, production = p:CalculateImprovementYieldChange(what, YieldTypes.YIELD_FOOD, BARB), p:CalculateImprovementYieldChange(what, YieldTypes.YIELD_PRODUCTION, BARB)
                assert(food + production > 0, kind .. " gives nothing")
                seen[#seen + 1] = string.format("%s %d/%d%s", kind, food, production, p:GetResourceType(BARB) >= 0 and " " .. GameInfo.Resources[p:GetResourceType(BARB)].Type:sub(10) or "")
            end
        end
        turn()
        for key in pairs(mine) do mine[key] = nil end
        tidy()
    end
    assert(#seen >= 5, "only " .. #seen .. " improvements")
    say("useful: %s", table.concat(seen, ", "))
end

-- Without the option plunder heals only the one who does it, and brings only a unit, if there is room for it
function test.tame()
    Game.SetOption(RAGING, false)
    learn("AGRICULTURE")
    local p = at(-3, 6)
    local near = member(nil, ring(p, 1)[1], 40, 20)
    local before = {HOME:GetPlotCity():GetNumBuildings()}
    for _, q in ipairs(ring(HOME, 1)) do before[#before + 1] = q:GetImprovementType() end
    equal(health((loot("FARM", nil, 20, p))), 20 + SET.PILLAGE_HEAL_AMOUNT, "hit points of the one who plunders")
    equal(health(live(near)), 20, "hit points beside him")
    local after = {HOME:GetPlotCity():GetNumBuildings()}
    for _, q in ipairs(ring(HOME, 1)) do after[#after + 1] = q:GetImprovementType() end
    for i = 1, #before do equal(after[i], before[i], "building or improvement " .. i) end
    arrivals = {}
    turn()
    equal(#arrivals, SET.BARBARIAN_TRIBE_PILLAGE_UNITS, "free units")
end

-- What it is worth: KING_GROW = {plunders, turns, inland}. The city grows and trains as in a real game, with hills, a forest and grass
-- around it, and a river instead of the sea if it is inland. Barbarians know more there, so that more buildings are left to get
function test.growth()
    plunders()
    learn("AGRICULTURE", "MASONRY", "ANIMAL_HUSBANDRY", "THE_WHEEL", "BRONZE_WORKING", "CONSTRUCTION")
    local days, last, inland = unpack(KING_GROW)
    if inland then
        for distance = 1, 4 do for _, p in ipairs(ring(HOME, distance, true)) do bare(p) end end
        Map.RecalculateAreas()
        HOME:SetWOfRiver(true, FlowDirectionTypes.FLOWDIRECTION_NORTH)
        learn("ENGINEERING", "MACHINERY")
    end
    local n = 0
    for distance = 1, 3 do for _, p in ipairs(ring(HOME, distance)) do
        n = n + 1
        if n % 3 == 0 then p:SetPlotType(PlotTypes.PLOT_HILLS, false, false) elseif n % 5 == 0 then p:SetFeatureType(id.FEATURE_FOREST) end
    end end
    local city = HOME:GetPlotCity()
    T.grow, arrivals = true, {}
    local function show(day)
        local w = wealth(HOME)
        say("growth %d: day %d population %d food %+.1f production %.1f per turn (troops %d) improvements %d free %d buildings %s | trained %d", days, day, city:GetPopulation(), city:FoodDifferenceTimes100() / 100, city:GetYieldRateTimes100(YieldTypes.YIELD_PRODUCTION) / 100, city:GetCurrentProductionDifferenceTimes100(false, false) / 100, w.count, w.free, table.concat(w.buildings, " "), #arrivals)
    end
    show(0)
    for day = 1, last do
        -- The unit that plunder brings is not trained, so it does not count here
        if day <= days then
            local trained = #arrivals
            loot(day % 2 == 0 and "MINE" or "FARM")
            for key in pairs(mine) do mine[key] = nil end
            tidy()
            while #arrivals > trained do table.remove(arrivals) end
        end
        turn()
        if day % 5 == 0 then show(day) end
    end
    T.grow = nil
end

-- A king's city trains units of his own kind more often. Their weights are the usual ones, a tenth of the square of their strength, times
-- the percentage in BarbarianKing_UnitClassWeights. The barbarians learn what the first of these units needs
function test.kind()
    local row, percent, first = nil, {}, nil
    for r in GameInfo.BarbarianKings() do if id[r.UnitType] == king():GetUnitType() then row = r end end
    for w in GameInfo.BarbarianKing_UnitClassWeights({KingType = row.Type}) do
        percent[w.UnitClassType] = w.Percent
        local unit = GameInfo.Units[GameInfo.UnitClasses[w.UnitClassType].DefaultUnit]
        local tech = unit.PrereqTech and GameInfo.Technologies[unit.PrereqTech]
        if tech and (not first or tech.GridX < first.GridX) then first = tech end
    end
    assert(next(percent), "no weights for " .. row.Type)
    if first then Teams[barb:GetTeam()]:SetHasTech(first.ID, true) end
    local mine, others = 0, 0
    for _, w in ipairs(Game.GetBarbarianUnitWeights(HOME:GetPlotCity():GetID())) do
        local unit = GameInfo.Units[w.Unit]
        local strength, share = math.max(unit.Combat, unit.RangedCombat), percent[unit.Class] or 100
        equal(w.Weight, math.max(1, math.floor(strength * strength * share / 1000)), "weight of " .. unit.Type)
        if share ~= 100 then mine = mine + 1 else others = others + 1 end
    end
    assert(mine > 0 and others > 0, "units of his kind " .. mine .. ", others " .. others)
    say("kind: %s, %d units of his own kind and %d others", row.Type, mine, others)
end

-- ------------------------------------------------------------------ with ships, for a king of the sea
local fleet = {}

-- Only the ships go, and the land units stay as guards. They take a city on the coast, and no other
function fleet.invade()
    TARGET:GetPlotCity():Kill()
    found(RIVAL, at(8, 4))
    local guards, t = troops(many(SET.BARBARIAN_TRIBE_GUARDS, 50)), troops(many(SET.BARBARIAN_INVASION_MIN_UNITS, 90), nil, "TRIREME", true)
    for _ = 1, 2 do equal(turn().Strategy, GATHER, "strategy with only a city inland") end
    target(false)
    upkeep = function() healall(t); healall(guards); heal(king()) end
    local before = tribe().Burned
    local k = turn()
    equal(k.Strategy, INVADE, "strategy")
    assert(same(k.Units, t), "not all the ships go, or not only they")
    equal(k.LandMeeting, -1, "meeting place on land")
    assert(Map.GetPlotByIndex(k.SeaMeeting):IsWater(), "the meeting place of the ships is on land")
    local start, farthest = now(), 0
    k = wait(25, function(k)
        for _, piece in ipairs(guards) do if live(piece) then farthest = math.max(farthest, far(live(piece):GetPlot(), HOME)) end end
        return k.Burned > before
    end, "the fall of the city")
    assert(farthest <= SET.BARBARIAN_TRIBE_GUARD_RANGE, "a guard went " .. farthest .. " tiles away")
    say("fleet: the city fell after %d turns", now() - start)
end

-- Test ordinary naval targeting. Rollo's extra pillages can reach farms and
-- are covered separately in barbarian_king_abilities.lua.
function fleet.raid()
    local trait = id.PROMOTION_KING_ROLLO
    assert(king():IsHasPromotion(trait), "missing Rollo's promotion")
    king():SetHasPromotion(trait, false)
    target(true)
    local field = farm(ring(TARGET, 2)[1], RIVAL)
    local boats = {farm(ring(TARGET, 2, true)[1], RIVAL, "FISHING_BOATS"), farm(ring(TARGET, 3, true)[2], RIVAL, "FISHING_BOATS")}
    troops(many(SET.BARBARIAN_TRIBE_GUARDS, 50))
    local t = troops(many(SET.BARBARIAN_RAID_MIN_UNITS, 40), nil, "BARBARIAN_GALLEY", true)
    upkeep = function() healall(t); heal(king()) end
    local k = turn()
    equal(k.Strategy, RAID, "strategy")
    assert(same(k.Units, t), "not all the ships go, or not only they")
    k = wait(25, function(k) return k.Phase == ATTACK end, "the attack")
    local attack = k.PhaseTurn
    wait(25, function(k) return k.Strategy == GATHER end, "the end of the raid")
    assert(now() - 1 - attack < scaled(SET.BARBARIAN_RAID_TURNS), "they do not go home when there is nothing left for them")
    king():SetHasPromotion(trait, true)
    assert(not field:IsImprovementPillaged(), "a ship has pillaged a farm")
    for i, b in ipairs(boats) do equal(b:GetImprovementType(), -1, "fishing boats " .. i) end   -- nothing is left of them
end

-- Ships plunder for the city as well. Rollo's ability heals him for the two other improvements as before
function fleet.spoils()
    plunders()
    learn("AGRICULTURE", "FISHERY", "SAILING", "OPTICS")
    local fish
    for _, p in ipairs(ring(HOME, 1, true)) do if not fish and p:GetOwner() == BARB then fish = p end end
    assert(fish, "no water of his own")
    fish:SetResourceType(id.RESOURCE_CRAB, 1)
    local function sail(p) for _, q in ipairs(ring(p, 1, true)) do if q:GetNumUnits() == 0 then return q end end end
    local spot = ring(TARGET, 3, true)[1]
    local mate = member("BARBARIAN_GALLEY", sail(spot), 40, 20)
    local ship = member("BARBARIAN_GALLEY", spot, 40, 20)
    local before = wealth(HOME)
    loot("FISHING_BOATS", live(ship), nil, spot)
    equal(health(live(ship)), 20 + WHOLE, "hit points of the ship")
    equal(health(live(mate)), 20 + PART, "hit points of the one beside it")
    local after = wealth(HOME)
    equal(after.count, before.count + 1, "improvements")
    equal(#after.buildings, #before.buildings + 1, "buildings")
    say("fleet: fishing boats bring %s and %s", news(before, after), GameInfo.Buildings[before.next].Type)
    -- Barbarians cannot work water tiles (CvGame::setInitialItems), so boats of their own would be of no use
    assert(not HOME:GetPlotCity():CanWork(fish), "their city can work water now")
    equal(fish:GetImprovementType(), -1, "improvement on the water")
    -- The king himself: two farms of the city that he plunders are close
    local city = target(true)
    local farms = {}
    for _, p in ipairs(ring(TARGET, 1)) do if #farms < 2 and p:GetWorkingCity() and p:GetWorkingCity():GetID() == city:GetID() then p:SetImprovementType(id.IMPROVEMENT_FARM); farms[#farms + 1] = p end end
    equal(#farms, 2, "farms of the city")
    local lord, water = king(), nil
    for _, p in ipairs(ring(TARGET, 1, true)) do if p:GetNumUnits() == 0 and p:GetOwner() == RIVAL then water = p end end
    assert(water, "no water beside the city")
    water:SetImprovementType(id.IMPROVEMENT_FISHING_BOATS)
    lord:SetXY(water:GetX(), water:GetY())
    heal(lord, 20)
    lord:SetMoves(3 * SET.MOVE_DENOMINATOR)
    lord:PushMission(MissionTypes.MISSION_PILLAGE)
    assert(farms[1]:IsImprovementPillaged() and farms[2]:IsImprovementPillaged(), "his ability did nothing")
    equal(health(lord), 20 + WHOLE + 2 * SET.PILLAGE_HEAL_AMOUNT, "hit points of Rollo")
end

-- The city trains land units only until there are enough of them
function fleet.train()
    troops(many(math.ceil(LIMIT * (100 - SET.BARBARIAN_TRIBE_SHIP_PERCENT_SEA) / 100), 1))
    T.train = true
    turn()   -- the one that the city has begun
    turn()
    arrivals = {}
    for _ = 1, 8 do turn() end
    assert(#arrivals >= 4, "the city trained " .. #arrivals .. " units in 8 turns")
    for _, a in ipairs(arrivals) do assert(a.sea, "the city trained a land unit: " .. GameInfo.Units[a.kind].Type) end
end

-- A wild king is as strong and as fast as the best unit of his line that barbarians know, and enters the ocean with the first ship that
-- can. His own promotions come on top. Barbarians keep the techs, so this is the last test
function test.grow()
    local team, row = Teams[barb:GetTeam()], nil
    for r in GameInfo.BarbarianKings() do if id[r.UnitType] == king():GetUnitType() then row = r end end
    local extra = king():MaxMoves() / SET.MOVE_DENOMINATOR - GameInfo.Units[row.UnitType].Moves
    local kind, steps = GameInfo.UnitClasses[row.LineUnitClassType].DefaultUnit, 0
    while kind do
        local unit = GameInfo.Units[kind]
        team:SetHasTech(id[unit.PrereqTech], true)
        turn()
        local k = king()
        equal(k:GetBaseCombatStrength(), unit.Combat, "strength with " .. kind)
        equal(k:MaxMoves(), (unit.Moves + extra) * SET.MOVE_DENOMINATOR, "Moves with " .. kind)
        if unit.Domain == "DOMAIN_SEA" then
            local ban = GameInfo.Unit_FreePromotions{UnitType = kind, PromotionType = "PROMOTION_OCEAN_IMPASSABLE"}() ~= nil
            equal(k:IsHasPromotion(id.PROMOTION_OCEAN_IMPASSABLE), ban, "ocean ban with " .. kind)
        end
        steps = steps + 1
        local next = GameInfo.Unit_ClassUpgrades{UnitType = kind}()
        kind = next and GameInfo.UnitClasses[next.UnitClassType].DefaultUnit
    end
    say("grow: %d steps", steps)
end
fleet.grow = test.grow

-- Ships and kings at sea get their own part of what the tribe is worth against cities, and land units all of it
function test.ships()
    local share = math.floor(AGAINST_CITIES * SET.BARBARIAN_TRIBE_CITY_ATTACK_SHIP_PERCENT / 100)
    local more = math.min(tribe().Burned, SET.BARBARIAN_TRIBE_BURN_MAX_LEVEL) * SET.BARBARIAN_TRIBE_BURN_STRENGTH
    local city = target(false)
    local shooter
    for row in GameInfo.Units({Domain = "DOMAIN_SEA"}) do if not shooter and row.RangedCombat > 0 then shooter = row.Type:gsub("^UNIT_", "") end end
    local galley, warrior, frigate = member("TRIREME", at(0, -4)), member(nil, at(0, 4)), member(assert(shooter, "no ship shoots"), at(3, -4))
    equal(bonus(live(warrior), city), AGAINST_CITIES + more, "bonus of a land unit against a city")
    equal(bonus(live(galley), city), share + more, "bonus of a ship against a city")
    local sea = king():GetDomainType() == DomainTypes.DOMAIN_SEA
    -- A king cannot leave his tribe, so compare his attack on the city with one on open ground
    local field = ring(HOME, 5, sea)[1]
    local function gain(unit) return math.floor((unit:GetMaxAttackStrength(unit:GetPlot(), city:Plot(), nil) - unit:GetMaxAttackStrength(unit:GetPlot(), field, nil)) / unit:GetBaseCombatStrength() + 0.5) - unit:CityAttackModifier() end
    equal(gain(live(warrior)), AGAINST_CITIES, "gain of a land unit against a city")
    equal(gain(king()), sea and share or AGAINST_CITIES, "gain of the king against a city")
    local function shot(unit) return unit:GetMaxRangedCombatStrength(nil, city, true, true) end
    local unit, whose = live(frigate), live(frigate):GetBarbarianTribe()
    local with = shot(unit); unit:SetBarbarianTribe(-1); local without = shot(unit); unit:SetBarbarianTribe(whose)
    equal(math.floor((with - without) / unit:GetBaseRangedCombatStrength() + 0.5), share + more, "bonus of a ship that shoots at a city")
    say("ships: %d for land units, %d for ships and for %s, own bonus of the king against cities %d", AGAINST_CITIES, share, sea and "this king at sea" or "nobody else", king():CityAttackModifier())
end
fleet.ships = test.ships

-- A tribe's city builds its ships although the barbarians have as many of that class as one player may have
function test.docks()
    local kind, city = id.UNIT_BARBARIAN_GALLEY, HOME:GetPlotCity()
    local class = GameInfo.UnitClasses[GameInfo.Units.UNIT_BARBARIAN_GALLEY.Class]
    assert(class.MaxPlayerInstances > 0, "this class has no limit")
    local water = {}
    for distance = 3, 9 do for _, p in ipairs(ring(HOME, distance, true)) do if p:GetNumUnits() == 0 then water[#water + 1] = p end end end
    for i = 1, class.MaxPlayerInstances + 2 do put(BARB, "BARBARIAN_GALLEY", water[i], 1) end
    assert(barb:IsUnitClassMaxedOut(class.ID, 0), "the class is not full")
    T.grow, arrivals = true, {}
    city:PopOrder()
    city:PushOrder(OrderTypes.ORDER_TRAIN, kind, -1, 0, false, false)
    equal(city:GetProductionUnit(), kind, "order")
    local list, last = {}, city:GetUnitProduction(kind)
    for _ = 1, 40 do
        turn()
        if #arrivals > 0 then break end
        local now = city:GetUnitProduction(kind)
        list[#list + 1] = now
        assert(now > last, "the order went from " .. last .. " to " .. now)
        last = now
    end
    T.grow = nil
    assert(#list >= 2, "it was finished too soon to tell")
    equal(arrivals[1] and arrivals[1].kind, kind, "the unit that was trained")
    say("docks: production %s of %d, then the ship", table.concat(list, " "), city:GetUnitProductionNeeded(kind))
end
fleet.docks = test.docks

-- ------------------------------------------------------------------ run them one after the other
local ORDER = {"release", "birth", "ranks", "gather", "invade", "weak", "raid", "burn", "toll", "losses", "hopeless", "king", "careful", "places", "discount", "reinforce", "upgrade", "heal", "bay", "range", "home", "ransom", "warning", "kings", "together", "purge", "orphans", "minor", "kind", "overflow", "grow"}
if GameInfo.BarbarianKings({Type = "BARBARIAN_KING_ROLLO"})() then test, ORDER = fleet, {"invade", "raid", "train", "grow"} end
for _, which in ipairs(KING_TEST or ORDER) do T.order[#T.order + 1] = which end

-- The civilizations do nothing but watch, and the barbarians' cities train nobody unless a test wants that
local function freeze(who)
    local player = Players[who]
    if who ~= BARB then for unit in player:Units() do unit:SetMoves(0) end end
    if who == BARB and T.grow then return end
    for city in player:Cities() do city:SetProduction(who == BARB and T.train and 9999 or 0); city:SetFood(0) end
    if who < TOWN then player:SetGold(0) end
end
target(true)
local next, co, moment = 0, nil, "dawn"
local function begin()
    next = next + 1
    local which = T.order[next]
    moment = which and "dawn" or nil
    co = which and coroutine.create(function()
        local start = now()
        if which ~= "release" then
            clean()
            while not live(put(BARB, "BARBARIAN_WARRIOR", ring(HOME, 3)[1])):CanMoveThrough(ring(TARGET, 1)[1]) do tidy(); coroutine.yield("dawn") end
            clean()
        end
        assert(test[which], "no test " .. which)()
        T.result[which] = "ok"
        say("%s: ok after %d turns", which, now() - start)
    end)
end
begin()
GameEvents.BattleJoined.Add(function(owner, unit, role, isCity)
    if owner == BARB and role == 0 and not isCity then T.attacker = unit end
    if isCity and role == 1 and T.attacker then strikes[#strikes + 1] = T.attacker end
end)
GameEvents.CityCaptureComplete.Add(function(old)
    local units = {}
    if T.purge then for unit in Players[old]:Units() do units[#units + 1] = unit end end
    for _, unit in ipairs(units) do unit:Kill() end
end)
GameEvents.PlayerDoTurn.Add(function(who)
    freeze(who)
    if who == RIVAL and T.rival then T.rival() end
    if who ~= BARB and who ~= HERO then return end
    tidy()
    if not co or not HOME:IsCity() or moment ~= (who == BARB and "dawn" or "dusk") then return end
    local ok, what = coroutine.resume(co)
    if not ok then T.result[T.order[next]] = tostring(what); say("%s: FAILED %s", T.order[next], tostring(what):gsub("^.-lua:", "line ")) end
    if ok and coroutine.status(co) ~= "dead" then moment = what else begin() end
end)
