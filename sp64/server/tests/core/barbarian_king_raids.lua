-- Raids of the barbarian kings, measured on a flat map that this script makes of a new game before its first turn.
-- Needs a database with the Barbarian King mod whose only kings are THEODORIC and VERCINGETORIX (or only ROLLO, for the tests
-- with ships), and BARBARIAN_CITY_START_TURN=0, BARBARIAN_CITY_CHANCE_PERCENT=100, BARBARIAN_CITY_MAX_UNITS_NEARBY=0 and
-- BARBARIAN_CAMP_ODDS_OF_NEW_CAMP_SPAWNING=0, so that there are no barbarians but those of this script. Pass this file twice:
--   --spec barbarian_king_raids.json --setup barbarian_king_raids.lua --check barbarian_king_raids.lua --steps 700
-- An earlier --setup file can set KING_RAID = {"assault", "ransom"} to run only these tests.
local id, SET, BARB = GameInfoTypes, GameDefines, GameDefines.BARBARIAN_PLAYER
local HERO, RIVAL, OTHER, TOWN = 0, 1, 2, nil   -- three civilizations and a city-state
for slot = SET.MAX_CIV_PLAYERS - 1, SET.MAX_MAJOR_CIVS, -1 do if Players[slot]:IsAlive() then TOWN = slot end end
local barb = Players[BARB]
local GATHER, MARCH, ATTACK, RETURN = 0, 1, 2, 3   -- KingRaid::ePhase

if RaidTest then
    local T = RaidTest
    for _, line in ipairs(T.lines) do print("CHECK " .. line) end
    for _, name in ipairs(T.order) do assert(T.result[name] == "ok", name .. ": " .. tostring(T.result[name] or "did not finish")) end
    assert(#T.order > 0, "no test ran")
    return
end
RaidTest = {lines = {}, order = {}, result = {}}
local T = RaidTest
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
local HOME, SECOND, TARGET = at(0, 0), at(2, 6), at(8, 0)   -- cities of two kings, and the place of the city that they raid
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
for i, slot in ipairs({HERO, RIVAL, OTHER, TOWN}) do
    local p = ({at(-18, 2), at(-18, 6), at(-18, 10), at(-8, 2)})[i]
    assert(Players[slot]:IsAlive(), "no player " .. slot)
    Players[slot]:InitCity(p:GetX(), p:GetY())
end

-- Every unit that this script places. All others leave the map
local mine = {}
local function name(unit) return unit:GetOwner() .. ":" .. unit:GetID() end
local function tidy()
    for _, k in ipairs(Game.GetBarbarianKings()) do mine[BARB .. ":" .. k.UnitID] = true end
    for slot = 0, BARB do
        local extra = {}
        for unit in Players[slot]:Units() do if not mine[name(unit)] then extra[#extra + 1] = unit end end
        for _, unit in ipairs(extra) do unit:Kill() end
    end
end
tidy()
for i = 0, Map.GetNumPlots() - 1 do local p = Map.GetPlotByIndex(i); if p:GetY() < Y then bare(p, true) end end
Map.RecalculateAreas()
HOME:SetImprovementType(id.IMPROVEMENT_BARBARIAN_CAMP)

-- ------------------------------------------------------------------ helpers. Tests run when the barbarians' turn begins
local upkeep                       -- done at the beginning of every turn of the barbarians
local strikes = {}                 -- who attacked a city this turn, in order
local function now() return Game.GetGameTurn() end
local function raid(home)
    for _, k in ipairs(Game.GetBarbarianKings()) do
        local city = barb:GetCityByID(k.CityID)
        if city and city:GetX() == (home or HOME):GetX() and city:GetY() == (home or HOME):GetY() then return k end
    end
    error("no king at " .. (home or HOME):GetX() .. "," .. (home or HOME):GetY(), 2)
end
local function king(home) return barb:GetUnitByID(raid(home).UnitID) end
-- One turn of the barbarians. Returns what the king is doing after it
local function turn(home)
    if upkeep then upkeep() end
    strikes = {}
    coroutine.yield("dusk")
    T.gold = Players[RIVAL]:GetGold()   -- before the rival's own turn changes it
    local k = raid(home)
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
-- Barbarians in front of the king's city, one on each tile
local function troops(strengths, home, kind)
    local places, pieces = {}, {}
    for distance = 2, 3 do for _, p in ipairs(ring(home or HOME, distance)) do if p:GetNumUnits() == 0 then places[#places + 1] = p end end end
    for i, strength in ipairs(strengths) do pieces[i] = put(BARB, kind or "BARBARIAN_WARRIOR", assert(places[i], "no room"), strength) end
    return pieces
end
local function found(owner, p)
    local city = Players[owner]:InitCity(p:GetX(), p:GetY())
    assert(city and p:IsCity(), "cannot found a city")
    return city
end
-- The city that the kings raid. It is a fortress, so that nobody can beat it in one turn
local function target()
    local city = TARGET:GetPlotCity() or found(RIVAL, TARGET)
    for _, building in ipairs({"CASTLE", "WALLS", "ARSENAL", "MILITARY_BASE"}) do city:SetNumRealBuilding(id["BUILDING_" .. building], 1) end
    return city
end
local function farm(p, owner)
    if p:GetOwner() ~= owner then p:SetOwner(owner, Players[owner]:GetCapitalCity():GetID(), true, true) end
    p:SetImprovementType(id.IMPROVEMENT_FARM)
    return p
end
local function strength(unit) return math.floor(math.max(unit:GetBaseCombatStrength(), unit:GetBaseRangedCombatStrength()) * 100 * health(unit) / unit:GetMaxHitPoints()) end
local function defence(city)
    local sum = city:GetStrengthValue()
    for unit in Players[city:GetOwner()]:Units() do if unit:IsCombatUnit() and far(unit:GetPlot(), city:Plot()) <= SET.BARBARIAN_RAID_DEFENSE_RANGE then sum = sum + strength(unit) end end
    return sum
end
-- Make the strength of these units, in whole points, exactly so many percent of the city's defence
local function aim(pieces, percent, city)
    local against, total = defence(city), nil
    for s = 3, 9999 do if math.floor(s * 10000 / against) == percent then total = s break end end
    assert(total, "cannot aim at " .. percent .. "% of " .. against)
    for i, piece in ipairs(pieces) do
        local share = math.floor(total / (#pieces - i + 1))
        heal(live(piece))
        power(live(piece), share)
        total = total - share
    end
end
-- The raiders go to the meeting place, and attack when all are there or when they have waited long enough for the rest
local function march(home)
    local half
    for _ = 1, 2 * SET.BARBARIAN_RAID_RANGE do
        local k, here, turns = raid(home), 0, now()
        for _, raider in ipairs(k.Raiders) do
            local unit = barb:GetUnitByID(raider)
            local place = Map.GetPlotByIndex(unit:GetDomainType() == DomainTypes.DOMAIN_SEA and k.SeaMeeting or k.LandMeeting)
            if far(unit:GetPlot(), place) <= 2 then here = here + 1 end
        end
        if not half and here * 2 >= #k.Raiders then half = turns end
        local ready = here == #k.Raiders or half and turns >= half + scaled(SET.BARBARIAN_RAID_MEETING_TURNS)
        k = turn(home)
        equal(k.Phase, ready and ATTACK or MARCH, here .. " of " .. #k.Raiders .. " raiders have come, the first half on turn " .. tostring(half) .. ", phase")
        if ready then
            equal(k.PhaseTurn, turns, "first turn of the attack")
            return k, turns - half
        end
    end
    error("the raiders did not arrive")
end
local function same(raiders, pieces)
    local want = {}
    for _, piece in ipairs(pieces) do want[piece.id] = true end
    for _, raider in ipairs(raiders) do if not want[raider] then return false end end
    return #raiders == #pieces
end
-- A bay between the king's city and the one that he raids. The way on land is twice as long, and units that can swim must take it too
local flooded = false
local function bay(water)
    for dx = 3, 4 do for dy = 0, 8 do bare(at(dx, dy), water) end end
    Map.RecalculateAreas()
    flooded = water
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
-- An empty stage, and a king who has forgotten his last raid and stands in his city with all his hit points
local function clean()
    upkeep = nil
    if flooded then bay(false) end
    king():SetHasPromotion(id.PROMOTION_EMBARKATION, false)
    local function leave() for key in pairs(mine) do mine[key] = nil end tidy() end
    leave()
    for i = 0, Map.GetNumPlots() - 1 do
        local p = Map.GetPlotByIndex(i)
        local city = p:GetPlotCity()
        if p:GetImprovementType() ~= -1 then p:SetImprovementType(-1) end
        if city and city:GetOwner() < TOWN and not city:IsCapital() and far(p, TARGET) > 0 then city:Kill() end
    end
    target():SetDamage(0)
    for _ = 1, 199 do
        local k = raid()
        if k.Phase == GATHER and k.ReadyTurn < 0 and now() >= k.NextTurn then
            heal(king())
            if far(king():GetPlot(), HOME) == 0 then return end
        elseif k.Phase == GATHER and k.ReadyTurn >= 0 and now() >= k.NextTurn then
            troops({999, 999, 999, 999, 999})   -- a new raid, and nobody comes back from it
            turn()
            leave()
        end
        turn()
    end
    error("the king did not come to rest")
end

-- ------------------------------------------------------------------ the tests
local test = {}

-- Barbarians cannot enter the land of others at first, so there is no raid before they can
function test.release()
    local border = farm(ring(TARGET, 3)[1], RIVAL)
    local t = troops({1, 1, 300, 300, 300})
    local closed = 0
    while not live(t[3]):CanMoveThrough(border) do
        equal(turn().Phase, GATHER, "phase while the borders are closed")
        closed = closed + 1
        assert(closed <= 99, "the borders never open")
    end
    local k = turn()
    equal(k.Phase, MARCH, "phase once the borders are open")
    say("release: no raid for %d turns, the first one on turn %d", closed, k.PhaseTurn)
end

-- Five units within five tiles make a raid possible. They come to the city and stay there
function test.gather()
    local places, t = ring(HOME, SET.BARBARIAN_KING_MUSTER_RANGE), {}
    for i = 1, SET.BARBARIAN_RAID_GUARDS + SET.BARBARIAN_RAID_MIN_UNITS - 1 do t[i] = put(BARB, "BARBARIAN_WARRIOR", places[2 * i], 20) end
    local stranger = put(BARB, "BARBARIAN_WARRIOR", ring(HOME, SET.BARBARIAN_KING_MUSTER_RANGE + 1)[1], 20)
    equal(turn().ReadyTurn, -1, "ready with one unit too few")
    remove(stranger)
    turn()
    for i, piece in ipairs(t) do local away = far(live(piece):GetPlot(), HOME); assert(away >= 2 and away <= 3, "unit " .. i .. " waits " .. away .. " tiles from the city") end
    put(BARB, "BARBARIAN_WARRIOR", places[1], 20)
    local turns = now()
    equal(turn().ReadyTurn, turns, "ready with enough units")
end

-- They storm a city at 150% of its defence. The weakest stay at home, and the king does too
function test.assault()
    local city, t = target(), troops({3, 50, 50, 50, 4})
    local raiders = {t[2], t[3], t[4]}
    aim(raiders, SET.BARBARIAN_RAID_ASSAULT_PERCENT - 1, city)
    equal(turn().Phase, GATHER, "phase just below the threshold")
    -- A unit three tiles from the city belongs to its defence, and a unit four tiles away does not
    aim(raiders, SET.BARBARIAN_RAID_ASSAULT_PERCENT, city)
    local extra = put(RIVAL, "WARRIOR", at(8 + SET.BARBARIAN_RAID_DEFENSE_RANGE, 0), 20)
    equal(turn().Phase, GATHER, "phase with another defender")
    remove(extra)
    put(RIVAL, "WARRIOR", at(9 + SET.BARBARIAN_RAID_DEFENSE_RANGE, 0), 20)
    aim(raiders, SET.BARBARIAN_RAID_ASSAULT_PERCENT, city)
    local sum, turns, notes = 0, now(), Players[RIVAL]:GetNumNotifications()
    for _, piece in ipairs(raiders) do sum = sum + strength(live(piece)) end
    local k = turn()
    equal(k.Phase, MARCH, "phase at the threshold")
    equal(k.PhaseTurn, turns, "start")
    equal(k.Assault, true, "assault")
    equal(k.KingJoined, false, "the king comes along")
    equal(k.TargetPlayer, RIVAL, "target")
    equal(k.TargetCityID, city:GetID(), "target city")
    equal(k.Strength, sum, "strength")
    assert(same(k.Raiders, raiders), "the weakest two must stay at home")
    equal(far(Map.GetPlotByIndex(k.LandMeeting), TARGET), SET.BARBARIAN_RAID_MEETING_DISTANCE, "from the meeting place to the city")
    equal(far(Map.GetPlotByIndex(k.LandMeeting), HOME), 8 - SET.BARBARIAN_RAID_MEETING_DISTANCE, "from the king's city to the meeting place")
    say("assault: %d raiders against %d, %d new messages for the target (human: %s)", #k.Raiders, defence(city), Players[RIVAL]:GetNumNotifications() - notes, tostring(Players[RIVAL]:IsHuman()))
end

-- Those who are not strong enough wait ten turns, and then pillage if there is anything to pillage within three tiles
function test.wait()
    local t = troops({10, 10, 10, 1, 1})
    local start = now()
    for _ = 1, scaled(SET.BARBARIAN_RAID_WAIT_TURNS) do equal(turn().Phase, GATHER, "phase while they wait") end
    equal(turn().Phase, GATHER, "phase without anything to pillage")
    farm(ring(TARGET, SET.BARBARIAN_RAID_DEFENSE_RANGE + 1)[1], RIVAL)
    equal(turn().Phase, GATHER, "phase with a farm four tiles away")
    farm(ring(TARGET, SET.BARBARIAN_RAID_DEFENSE_RANGE)[1], RIVAL)
    local k = turn()
    equal(k.Phase, MARCH, "phase with a farm three tiles away")
    equal(k.Assault, false, "assault")
    equal(k.ReadyTurn, start, "first turn with enough units")
    assert(same(k.Raiders, {t[1], t[2], t[3]}), "the weakest two must stay at home")
end

-- The whole pillage raid: it starts after exactly ten turns, catches a worker, pillages both farms, leaves the city alone and ends
function test.pillage()
    local city = target()
    local farms = {farm(ring(TARGET, 2)[1], RIVAL), farm(ring(TARGET, 3)[3], RIVAL)}
    local t = troops({12, 12, 12, 1, 1})
    local worker = put(RIVAL, "WORKER", ring(TARGET, 2)[3])
    upkeep = function() healall(t) end
    local start, k, hurt = now(), nil, 0
    repeat k = turn() until k.Phase ~= GATHER
    equal(k.PhaseTurn, start + scaled(SET.BARBARIAN_RAID_WAIT_TURNS), "start of the raid")
    equal(k.Assault, false, "assault")
    k = march()
    local attack = k.PhaseTurn
    while k.Phase == ATTACK do k = turn(); hurt = math.max(hurt, city:GetDamage()) end
    for i, f in ipairs(farms) do assert(f:IsImprovementPillaged(), "farm " .. i .. " is left") end
    assert(not live(worker), "the worker is left")
    equal(hurt, 0, "damage of the city")
    equal(k.Phase, RETURN, "phase when nothing is left")
    equal(k.NextTurn, k.PhaseTurn + scaled(SET.BARBARIAN_RAID_PAUSE_TURNS), "next raid")
    say("pillage: %d turns on the way, two farms and a worker in %d turns", attack - start - scaled(SET.BARBARIAN_RAID_WAIT_TURNS), k.PhaseTurn - attack)
end

-- One raider cannot leave. The others wait three turns for him
function test.meeting()
    local t = troops({100, 100, 1, 1})
    t[5] = put(BARB, "BARBARIAN_WARRIOR", at(-3, 0), 100)
    aim({t[1], t[2], t[5]}, 300, target())
    upkeep = function() healall(t); heal(king(), 80); live(t[5]):SetMoves(0) end
    equal(turn().Phase, MARCH, "phase")
    local _, waited = march()
    equal(waited, scaled(SET.BARBARIAN_RAID_MEETING_TURNS), "turns of waiting")
end

-- In an assault archers shoot first. After ten turns without success they go home, and the next raid has to wait
function test.storm()
    local city, t = target(), troops({90, 90, 1, 1})
    t[5] = put(BARB, "BARBARIAN_ARCHER", ring(HOME, 3)[1], 90)
    t[6] = put(BARB, "BARBARIAN_ARCHER", ring(HOME, 3)[2], 90)
    aim({t[1], t[2], t[5], t[6]}, 400, city)
    upkeep = function() healall(t); heal(king(), 80); city:SetDamage(0) end
    equal(turn().Phase, MARCH, "phase")
    local k, waited = march()
    local start, shots, storms = k.PhaseTurn, 0, 0
    while k.Phase == ATTACK do
        k = turn()
        local melee = false
        for _, s in ipairs(strikes) do
            if s == t[5].id or s == t[6].id then
                assert(not melee, "an archer shot after the others had attacked")
                shots = shots + 1
            else melee, storms = true, storms + 1 end
        end
    end
    assert(shots > 0 and storms > 0, shots .. " shots and " .. storms .. " attacks on the city")
    equal(k.Phase, RETURN, "phase after the last turn")
    equal(k.PhaseTurn, start + scaled(SET.BARBARIAN_RAID_TURNS), "end of the raid")
    equal(k.NextTurn, k.PhaseTurn + scaled(SET.BARBARIAN_RAID_PAUSE_TURNS), "next raid")
    -- They are strong enough for another assault at once, and must wait nevertheless
    local next = k.NextTurn
    while now() < next do assert(turn().Phase ~= MARCH, "a raid during the pause") end
    k = turn()
    equal(k.Phase, MARCH, "phase after the pause")
    equal(k.PhaseTurn, next, "start of the second raid")
    say("storm: waited %d turns, %d shots and %d attacks in %d turns", waited, shots, storms, scaled(SET.BARBARIAN_RAID_TURNS))
end

-- A beaten city pays, stays with its owner, and is left alone
function test.ransom()
    local city, t = target(), troops({90, 90, 90, 1, 1})
    aim({t[1], t[2], t[3]}, 300, city)
    upkeep = function() healall(t); heal(king(), 80); city:SetDamage(city:GetMaxHitPoints() - 1); Players[RIVAL]:SetGold(500) end
    equal(turn().Phase, MARCH, "phase")
    local k = march()
    for _ = 1, 9 do if k.Phase == ATTACK then k = turn() end end
    equal(k.Phase, RETURN, "phase after the ransom")
    equal(T.gold, 500 - SET.BARBARIAN_CITY_GOLD_RANSOM, "gold after the ransom")
    equal(TARGET:GetPlotCity():GetOwner(), RIVAL, "owner of the city")
    equal(k.NextTurn, k.PhaseTurn + scaled(SET.BARBARIAN_RAID_PAUSE_TURNS), "next raid")
    local left = {}
    for i = 1, 3 do if live(t[i]) then left[#left + 1] = t[i] end end
    equal(#left, 2, "raiders left, without the one who took the gold")
    while k.Phase == RETURN do k = turn() end
    for _, piece in ipairs(left) do assert(far(live(piece):GetPlot(), HOME) <= SET.BARBARIAN_KING_MUSTER_RANGE, "a raider has not come home") end
end

-- The raid is over when half of the strength is lost, by death or by wounds
function test.losses()
    local t, hp = troops({150, 150, 150, 1, 1}), 100
    upkeep = function() for i = 1, 3 do heal(live(t[i]), hp) end; heal(king(), 80) end
    equal(turn().Phase, MARCH, "phase")
    remove(t[3])
    equal(turn().Phase, MARCH, "phase with two thirds of the strength")
    hp = 76
    assert(turn().Phase ~= RETURN, "the raid is over with 51% of the strength")
    hp = 75
    equal(turn().Phase, RETURN, "phase with half of the strength")
end

-- Super Power's scripts replace outdated barbarians by new units, which take over from the old ones. Nobody takes over from the dead
function test.upgrade()
    local t = troops({1, 1, 300, 300, 300})
    upkeep = function() heal(king(), 80) end
    equal(turn().Phase, MARCH, "phase")
    local function replace(which)
        local p = live(t[which]):GetPlot()
        remove(t[which])
        t[which] = put(BARB, "SPEARMAN", p, 350)
    end
    for i = 3, 5 do replace(i) end
    local k = turn()
    equal(k.Phase, MARCH, "phase after all raiders were replaced")
    assert(same(k.Raiders, {t[3], t[4], t[5]}), "the new units are no raiders")
    replace(4)
    k = turn()
    assert(same(k.Raiders, {t[3], t[4], t[5]}), "the new unit is no raider")
    local grave = live(t[3]):GetPlot()
    remove(t[3])
    for _, p in ipairs(ring(grave, 1)) do if p:GetNumUnits() == 0 then put(BARB, "SPEARMAN", p, 350) break end end
    assert(same(turn().Raiders, {t[4], t[5]}), "raiders after one has died")
end

-- Troops heal in and next to the king's city, so the wounded go there. They heal nowhere else
function test.heal()
    local near, hurt, stuck = put(BARB, "BARBARIAN_WARRIOR", ring(HOME, 1)[1], 20, 40), put(BARB, "BARBARIAN_WARRIOR", ring(HOME, 3)[1], 20, 40), put(BARB, "BARBARIAN_WARRIOR", ring(HOME, 2)[4], 20, 40)
    upkeep = function() live(stuck):SetMoves(0) end
    heal(king(), 50)
    turn()
    equal(health(live(near)), 40 + SET.BARBARIAN_KING_CITY_HEAL, "hit points next to the city")
    equal(health(king()), 50 + SET.BARBARIAN_KING_CITY_HEAL, "hit points of the king")
    equal(health(live(stuck)), 40, "hit points two tiles away")
    turn()
    equal(far(live(hurt):GetPlot(), HOME), 1, "distance of a wounded unit")
    assert(health(live(hurt)) > 40, "a wounded unit that went to the city does not heal")
    equal(health(live(stuck)), 40, "hit points two tiles away")
end

-- The king comes along at twice the defence and with 75% of his health, stays behind, and goes home at half his health
function test.king()
    local max, need = king():GetMaxHitPoints(), SET.BARBARIAN_RAID_KING_PERCENT > 0
    local enough = math.ceil(max * SET.BARBARIAN_RAID_KING_HEALTH_PERCENT / 100)
    local function try(percent, hp)
        put(RIVAL, "WARRIOR", at(9, 0), 75)   -- the city is no stronger than the raiders then
        local t = troops({1, 1, 50, 50, 50})
        aim({t[3], t[4], t[5]}, percent, target())
        heal(king(), hp)
        local k = turn()
        equal(k.Phase, MARCH, "phase")
        return k.KingJoined, t
    end
    equal(try(199, max), false, "the king comes along at 199%")
    equal(far(king():GetPlot(), HOME), 0, "distance of the king from home")
    clean()
    equal(try(200, enough - 1), false, "the king comes along with too little health")
    clean()
    local joined, t = try(200, enough)
    equal(joined, need, "the king comes along at 200%")
    if not need then
        clean()
        equal(try(2000, max), false, "the king comes along at 2000%")
        return say("king: he never leaves, as set")
    end
    local hp, city = enough, target()
    upkeep = function() healall(t); heal(king(), hp); city:SetDamage(0) end
    local k, closest, farthest = raid(), 99, 0
    local function look() closest, farthest = math.min(closest, far(king():GetPlot(), TARGET)), math.max(farthest, far(king():GetPlot(), HOME)) end
    while k.Phase == MARCH do k = turn(); look() end
    for _ = 1, math.min(4, scaled(SET.BARBARIAN_RAID_TURNS) - 3) do k = turn(); look(); equal(k.Phase, ATTACK, "phase") end
    assert(closest >= SET.BARBARIAN_RAID_MEETING_DISTANCE, "the king came as close as " .. closest)
    local meeting = Map.GetPlotByIndex(k.LandMeeting)
    assert(far(king():GetPlot(), meeting) <= 2, "the king is " .. far(king():GetPlot(), meeting) .. " tiles from the meeting place")
    hp = math.floor(max * SET.BARBARIAN_RAID_KING_RETREAT_PERCENT / 100) + 1
    equal(turn().KingJoined, true, "the king stays with a little more than half of his health")
    hp = hp - 1
    k = turn()
    equal(k.KingJoined, false, "the king stays with half of his health")
    equal(k.Phase, ATTACK, "phase without him")
    for _ = 1, 4 do turn() end
    equal(far(king():GetPlot(), HOME), 0, "distance of the king who went home")
    say("king: up to %d tiles from home, never closer than %d to the city", farthest, closest)
end

-- When the raid ends, the king goes home with the others
function test.kinghome()
    if SET.BARBARIAN_RAID_KING_PERCENT <= 0 then return end
    local t = troops({1, 1, 300, 300, 300})
    equal(turn().KingJoined, true, "the king comes along")
    while raid().Phase == MARCH do turn() end
    assert(far(king():GetPlot(), HOME) > 1, "the king is still at home")
    for i = 3, 5 do remove(t[i]) end
    local k = turn()
    equal(k.Phase, RETURN, "phase without raiders")
    equal(k.KingJoined, false, "the king is still on a raid")
    for _ = 1, 4 do turn() end
    equal(far(king():GetPlot(), HOME), 0, "distance of the king after the raid")
end

-- The king walks home around the bay, too: at sea he is easy prey
function test.kingdry()
    bay(true)
    swim(king())
    king():SetXY(at(6, 2):GetX(), at(6, 2):GetY())
    local start, wet = now(), 0
    while far(king():GetPlot(), HOME) > 0 and now() < start + 15 do
        turn()
        if king():GetPlot():IsWater() then wet = wet + 1 end
    end
    equal(wet, 0, "turns of the king at sea")
    equal(far(king():GetPlot(), HOME), 0, "distance of the king from home")
    say("kingdry: home after %d turns", now() - start)
end

-- A whole raid around the bay
function test.bay()
    bay(true)
    local t, wet, hp = troops({1, 1, 300, 300, 300}), 0, 100
    for _, piece in ipairs(t) do swim(live(piece)) end
    swim(king())
    upkeep = function()
        for i = 3, 5 do heal(live(t[i]), hp) end
        for unit in barb:Units() do if unit:GetPlot():IsWater() then wet = wet + 1 end end
    end
    local start, k = now(), turn()
    equal(k.Phase, MARCH, "phase")
    assert(same(k.Raiders, {t[3], t[4], t[5]}), "raiders")
    k = march()
    local there = now()
    equal(wet, 0, "units at sea on the way there")
    hp = 50
    k = turn()
    equal(k.Phase, RETURN, "phase with half of the strength")
    for i = 3, 5 do power(live(t[i]), 1) end   -- too weak for another raid
    -- Across the water this one is within his king's reach already, but the rest of his way leads out of it again
    live(t[3]):SetXY(at(5, 0):GetX(), at(5, 0):GetY())
    while k.Phase == RETURN do k = turn() end
    for i = 3, 5 do assert(far(live(t[i]):GetPlot(), HOME) <= 3, "raider " .. i .. " has not come home") end
    for _ = 1, 4 do turn() end
    equal(far(king():GetPlot(), HOME), 0, "distance of the king from home")
    equal(wet, 0, "units at sea on the way back")
    say("bay: %d turns there, %d turns back", there - start, now() - 4 - there)
end

-- Only cities of civilizations within twelve tiles count
function test.range()
    TARGET:GetPlotCity():Kill()
    troops({1, 1, 300, 300, 300})
    for _ = 1, scaled(SET.BARBARIAN_RAID_WAIT_TURNS) + 2 do equal(turn().Phase, GATHER, "phase with only a city-state in reach") end
    local city = found(OTHER, at(SET.BARBARIAN_RAID_RANGE + 1, 0))
    equal(turn().Phase, GATHER, "phase with a city 13 tiles away")
    city:Kill()
    found(OTHER, at(SET.BARBARIAN_RAID_RANGE, 0))
    local k = turn()
    equal(k.Phase, MARCH, "phase with a city 12 tiles away")
    equal(k.TargetPlayer, OTHER, "target")
    for _ = 1, 12 do if k.Phase == MARCH then k = turn() end end
    equal(k.Phase, ATTACK, "phase after the long way")
end

-- The city that they outmatch most comes first, and then the closest
function test.choice()
    local near, distant = target(), found(OTHER, at(8, 5))
    assert(far(distant:Plot(), HOME) > 8, "the second city is not farther away")
    troops({1, 1, 900, 900, 900})
    assert(defence(distant) < defence(near), "the second city is not weaker")
    equal(turn().TargetPlayer, OTHER, "target when the distant city is weaker")
    clean()
    near, distant = target(), found(OTHER, at(8, 5))
    troops({1, 1, 900, 900, 900})
    local missing = defence(near) - defence(distant)
    put(OTHER, "WARRIOR", at(9, 5), math.floor(missing / 100))
    if missing % 100 > 0 then put(OTHER, "WARRIOR", at(8, 6), 1, missing % 100) end
    equal(defence(distant), defence(near), "defence of the second city")
    equal(turn().TargetPlayer, RIVAL, "target with the same advantage over both")
end

-- Troops at home strike weak enemies within five tiles and catch workers, and leave strong ones alone
function test.home()
    local t, places = troops({20, 20, 20}), ring(HOME, 4)
    local weak, strong, worker = put(HERO, "WARRIOR", places[2], 8, 20), put(HERO, "WARRIOR", places[6], 300), put(HERO, "WORKER", places[4])
    for _ = 1, 2 do turn() end
    assert(not live(weak), "a weak enemy is left")
    assert(not live(worker), "a worker is left")
    equal(health(live(strong)), 100, "hit points of a strong enemy")
    for _, piece in ipairs(t) do assert(live(piece), "a unit died") end
end

-- Two kings: each has the units closest to him, the guard of a camp has no king, and only one of them raids a civilization
function test.kings()
    another()
    equal(#Game.GetBarbarianKings(), 2, "kings")
    local both
    for _, p in ipairs(ring(HOME, 4)) do if far(p, SECOND) == 3 then both = p end end
    local first, second = troops({1, 1, 300}), troops({1, 1, 300, 300}, SECOND)
    local between = put(BARB, "BARBARIAN_WARRIOR", assert(both, "no place between the cities"), 300)
    local camp = ring(HOME, 5)[1]
    camp:SetImprovementType(id.IMPROVEMENT_BARBARIAN_CAMP)
    local guard = put(BARB, "BARBARIAN_WARRIOR", camp, 300)
    put(BARB, "BARBARIAN_WARRIOR", ring(HOME, 3)[1], 300)
    local k = turn(SECOND)
    equal(k.Phase, MARCH, "phase of the second king, who has five units")
    assert(same(k.Raiders, {second[3], second[4], between}), "raiders of the second king")
    equal(raid().Phase, GATHER, "phase of the first king, who has four units and a camp")
    equal(raid().ReadyTurn, -1, "the first king counts the guard of a camp")
    equal(far(live(guard):GetPlot(), camp), 0, "distance of the guard from his camp")
    put(BARB, "BARBARIAN_WARRIOR", ring(HOME, 3)[3], 300)
    k = turn()
    equal(k.Phase, GATHER, "phase of the first king while the second raids the same civilization")
    assert(k.ReadyTurn >= 0, "the first king is not ready")
    found(OTHER, at(8, 5))
    k = turn()
    equal(k.Phase, MARCH, "phase of the first king with another civilization in reach")
    equal(k.TargetPlayer, OTHER, "target of the first king")
    equal(raid(SECOND).TargetPlayer, RIVAL, "target of the second king")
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
    say("orphans: %d of %d moved in the turn when their king died", moved, #t)
end

-- A human whom they go for gets a warning. Run this one with --player opening as well: otherwise the AI plays for player 0
function test.warning()
    local city, player = found(HERO, at(8, 5)), Players[HERO]
    local before = player:GetNumNotifications()
    troops({1, 1, 900, 900, 900})
    equal(turn().TargetPlayer, HERO, "target")
    if not player:IsHuman() then return say("warning: nobody to warn, the AI plays for player %d", HERO) end
    local want, warnings = Locale.ConvertTextKey("TXT_KEY_NOTIFICATION_BARBARIAN_RAID", GameInfo.Units[king():GetUnitType()].Description, city:GetNameKey()), 0
    for i = before, player:GetNumNotifications() - 1 do
        local text, summary = player:GetNotificationStr(i), player:GetNotificationSummaryStr(i)
        if text == want then warnings = warnings + 1; say("warning: %s | %s", summary, text) end
    end
    equal(warnings, 1, "warnings")
end

-- ------------------------------------------------------------------ with ships, for a king of the sea
local fleet = {}

-- Ships take part in an assault, and the king follows them
function fleet.assault()
    local city, t, water = target(), troops({1, 1, 90, 90}), ring(HOME, 2, true)
    t[5], t[6] = put(BARB, "TRIREME", water[1], 90), put(BARB, "TRIREME", water[2], 90)
    aim({t[3], t[4], t[5], t[6]}, 350, city)
    upkeep = function() healall(t); heal(king()); city:SetDamage(0) end
    local k = turn()
    equal(k.Phase, MARCH, "phase")
    equal(k.Assault, true, "assault")
    equal(k.KingJoined, true, "the king comes along")
    assert(same(k.Raiders, {t[3], t[4], t[5], t[6]}), "raiders")
    local meeting = Map.GetPlotByIndex(k.SeaMeeting)
    assert(meeting:IsWater() and not Map.GetPlotByIndex(k.LandMeeting):IsWater(), "meeting places")
    equal(far(meeting, TARGET), SET.BARBARIAN_RAID_MEETING_DISTANCE, "from the ships' meeting place to the city")
    k = march()
    local hits, closest, farthest = 0, 99, 0
    while k.Phase == ATTACK do
        k = turn()
        for _, s in ipairs(strikes) do if s == t[5].id or s == t[6].id then hits = hits + 1 end end
        closest, farthest = math.min(closest, far(king():GetPlot(), TARGET)), math.max(farthest, far(king():GetPlot(), HOME))
    end
    assert(hits > 0, "no ship attacked the city")
    assert(closest >= SET.BARBARIAN_RAID_MEETING_DISTANCE and farthest > 0, "the king came as close as " .. closest)
    say("fleet: %d attacks by ships, the king up to %d tiles from home and never closer than %d to the city", hits, farthest, closest)
end

-- Ships cannot pillage. They stay behind and are the first guards
function fleet.pillage()
    farm(ring(TARGET, 3)[1], RIVAL)
    local t, water = troops({10, 10, 10}), ring(HOME, 2, true)
    put(BARB, "TRIREME", water[1], 10)
    put(BARB, "TRIREME", water[2], 10)
    local k
    for _ = 0, scaled(SET.BARBARIAN_RAID_WAIT_TURNS) do equal(raid().Phase, GATHER, "phase"); k = turn() end
    equal(k.Phase, MARCH, "phase")
    equal(k.Assault, false, "assault")
    equal(k.KingJoined, false, "the king comes along")
    assert(same(k.Raiders, t), "raiders")
end

-- ------------------------------------------------------------------ run them one after the other
local ORDER = {"release", "gather", "assault", "wait", "pillage", "meeting", "storm", "ransom", "losses", "upgrade", "heal", "king", "kinghome", "kingdry", "bay", "range", "choice", "home", "kings", "warning", "orphans"}
if GameInfo.BarbarianKings({Type = "BARBARIAN_KING_ROLLO"})() then test, ORDER = fleet, {"assault", "pillage"} end
for _, which in ipairs(KING_RAID or ORDER) do T.order[#T.order + 1] = which end

-- The civilizations do nothing but watch
local function freeze(who)
    local player = Players[who]
    for unit in player:Units() do unit:SetMoves(0) end
    for city in player:Cities() do city:SetProduction(0); city:SetFood(0) end
    if who < TOWN then player:SetGold(0) end
end
target()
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
GameEvents.PlayerDoTurn.Add(function(who)
    if who ~= BARB then freeze(who) end
    if who ~= BARB and who ~= HERO then return end
    tidy()
    if not co or not HOME:IsCity() or moment ~= (who == BARB and "dawn" or "dusk") then return end
    local ok, what = coroutine.resume(co)
    if not ok then T.result[T.order[next]] = tostring(what); say("%s: FAILED %s", T.order[next], tostring(what):gsub("^.-lua:", "line ")) end
    if ok and coroutine.status(co) ~= "dead" then moment = what else begin() end
end)
