-- Barbarian kings (start option GAMEOPTION_SP_BARBARIAN_KING), with the game's own AI playing every side.
-- Needs a Super Power database with UNIT_BARBARIAN_KING_FRITIGERN in BarbarianKings, and these two Defines changed
-- so that the first camp converts at once: BARBARIAN_CITY_START_TURN = 0, BARBARIAN_CITY_CHANCE_PERCENT = 100.
-- Pass this file twice: --setup barbarian_king.lua --check barbarian_king.lua --steps 24
-- An earlier --setup file can set KING_SCENARIO:
--   "guard"     (default) the king stays by his city and strikes what comes close, the city trains troops only
--   "battle"    a civilization beats him in the field, and gets him and his city
--   "siege"     a civilization storms the city while he is inside, and gets both
--   "bystander" a city-state kills him: he is gone, and the city stays barbarian
--   "script"    a script removes him without naming a killer: the same, nobody gets him
--   "hazard"    a script hurts him to death without naming a culprit: the same
--   "off"       the option is off: nothing happens
-- All but "off" also work on a save that already has the king and his city (--load).
local id, BARB, OPTION = GameInfoTypes, GameDefines.BARBARIAN_PLAYER, "GAMEOPTION_SP_BARBARIAN_KING"
local KING, barb, hero = id.UNIT_BARBARIAN_KING_FRITIGERN, Players[BARB], Players[0]

local function kings(owner)
    local found = {}
    for unit in Players[owner]:Units() do
        if unit:GetUnitType() == KING and not unit:IsDelayedDeath() then found[#found + 1] = unit end
    end
    return found
end

local function list(counts)
    local out = {}
    for kind, n in pairs(counts) do out[#out + 1] = kind:gsub("^%u+_", "") .. "=" .. n end
    table.sort(out)
    return #out > 0 and table.concat(out, ",") or "none"
end

-- ------------------------------------------------------------------ second pass: judge the result
if KingTest then
    local T, s = KingTest, KingTest.spawn
    if T.scenario == "off" then
        assert(not s and barb:GetNumCities() == 0, "a barbarian city appeared although the option is off")
        print("CHECK off: no barbarian city in " .. Game.GetGameTurn() .. " turns")
        return
    end
    assert(s, "no barbarian city appeared")
    print(string.format("CHECK turn %d: %s at %d,%d pop=%d free buildings=%d, king strength=%d moves=%d wild=%s trait=%s inside=%s others inside=%d camp left=%s",
        s.turn, s.name, s.x, s.y, s.pop, s.free, s.strength, s.moves, tostring(s.wild), tostring(s.trait), tostring(s.inside), s.others, tostring(s.camp)))
    assert(s.name == "TXT_KEY_CITY_NAME_VISIGOTH", "wrong city name")
    assert(s.pop >= GameDefines.BARBARIAN_CITY_POPULATION and s.free == 3, "wrong population or free buildings")
    assert(s.strength == GameInfo.Units.UNIT_HORSEMAN.Combat and s.moves == 5, "wrong strength or movement")
    assert(s.wild and s.trait and not s.camp, "not the king of a barbarian city")
    assert(T.resumed or (s.inside and s.others == 0), "the king did not take over the camp")
    assert(T.mostCities == 1, "one king, but " .. T.mostCities .. " barbarian cities")

    if T.scenario == "guard" then
        print(string.format("CHECK guard: farthest from home=%d, at home in %d of %d turns, baits=%d struck=%d, king damage=%d, trained: %s, constructed: %s, production=%.1f per turn",
            T.farthest, T.home, T.turns, T.baits, T.struck, T.damage, list(T.trained), list(T.constructed), T.output / math.max(1, T.turns)))
        for slot = 0, GameDefines.MAX_CIV_PLAYERS - 1 do
            if #kings(slot) > 0 then
                local now = Map.GetPlot(s.x, s.y):GetPlotCity()
                print("CHECK guard: player " .. slot .. " now has the king, and the city belongs to player " .. (now and now:GetOwner() or -1))
            end
        end
        assert(#kings(BARB) == 1 and barb:GetNumCities() == 1, "lost the king or the city")
        assert(T.farthest <= GameDefines.BARBARIAN_KING_LEASH, "the king left his city")
        assert(T.damage > 0, "the king never fought")
        assert(next(T.trained) and not next(T.constructed), "the city should train troops and construct nothing")
        return
    end

    local a = assert(T.after, "the scenario did not finish")
    print(string.format("CHECK %s: barbarian kings=%d cities=%d, captor kings=%d, city owner=%d, strength=%s wild=%s trait=%s damage=%s, warmonger complaints=%d",
        T.scenario, a.barbKings, a.barbCities, a.heroKings, a.cityOwner, tostring(a.strength), tostring(a.wild), tostring(a.trait), tostring(a.damage), a.complaints))
    assert(a.barbKings == 0, "the barbarians still have the king")
    if T.scenario == "bystander" or T.scenario == "script" or T.scenario == "hazard" then
        assert(a.heroKings == 0 and a.barbCities == 1 and a.cityOwner == BARB, "nobody should get the king or the city")
    else
        assert(a.heroKings == 1 and a.barbCities == 0 and a.cityOwner == 0, "the victor should have one king and the city")
        assert(a.strength == s.strength and a.trait and not a.wild, "the captured king should keep his strength and trait, not the barbarian bonus")
        assert(a.complaints == 0, "taking a barbarian city should offend nobody")
        local u = a.upgraded
        if u then
            print("CHECK upgraded: " .. u.kind .. " strength=" .. u.strength .. " trait=" .. tostring(u.trait))
            assert(u.kind == "UNIT_KNIGHT" and u.strength == 55 and u.trait, "the upgraded king lost his strength or his trait")
        end
    end
    return
end

-- ------------------------------------------------------------------ first pass: set the scene
assert(KING and GameInfo.BarbarianKings, "needs a Super Power database with the Barbarian King data")
KingTest = {scenario = KING_SCENARIO or "guard", trained = {}, constructed = {}, farthest = 0, mostCities = 0, baits = 0, struck = 0, damage = 0, home = 0, turns = 0, output = 0}
local T = KingTest
T.resumed = barb:GetNumCities() > 0
assert(Game.GetGameTurn() > 0 or not Game.IsOption(OPTION), "barbarian kings should be opt-in")
assert(not T.resumed or Game.IsOption(OPTION), "the save lost the start option")
Game.SetOption(OPTION, T.scenario ~= "off")
Teams[barb:GetTeam()]:SetHasTech(id.TECH_HORSEBACK_RIDING, true, BARB, false, false)

local function open(x, y, distance)
    for i = 0, Map.GetNumPlots() - 1 do
        local p = Map.GetPlotByIndex(i)
        if Map.PlotDistance(x, y, p:GetX(), p:GetY()) == distance and not (p:IsWater() or p:IsMountain() or p:IsImpassable() or p:IsCity())
            and p:GetNumUnits() == 0 and p:GetImprovementType() == -1 then
            return p
        end
    end
end

local function observe(city)
    local king = kings(BARB)[1]
    assert(king, "a barbarian city without a king")
    local free, others = 0, 0
    for _, kind in ipairs({"BUILDING_WALLS", "BUILDING_BARRACKS", "BUILDING_ARMORY"}) do free = free + city:GetNumRealBuilding(id[kind]) end
    local plot = city:Plot()
    for i = 0, plot:GetNumUnits() - 1 do
        if plot:GetUnit(i):IsCombatUnit() and plot:GetUnit(i):GetUnitType() ~= KING then others = others + 1 end
    end
    return {turn = Game.GetGameTurn(), x = city:GetX(), y = city:GetY(), name = city:GetNameKey(), pop = city:GetPopulation(), free = free,
        strength = king:GetBaseCombatStrength(), moves = king:MaxMoves() / GameDefines.MOVE_DENOMINATOR, others = others,
        wild = king:IsHasPromotion(id.PROMOTION_BARBARIAN_KING), trait = king:IsHasPromotion(id.PROMOTION_KING_FRITIGERN),
        inside = king:GetX() == city:GetX() and king:GetY() == city:GetY(), camp = plot:GetImprovementType() == id.IMPROVEMENT_BARBARIAN_CAMP}
end

-- A strong unit of player 0 attacks the plot from next to it.
local function attack(x, y)
    local from = assert(open(x, y, 1), "no room next to " .. x .. "," .. y)
    local unit = hero:InitUnit(id.UNIT_INFANTRY, from:GetX(), from:GetY())
    unit:PushMission(MissionTypes.MISSION_MOVE_TO, x, y)
end

local act = {
    battle = function(city, king)
        local spot = assert(open(city:GetX(), city:GetY(), 2), "no open ground near the city")
        king:SetXY(spot:GetX(), spot:GetY())
        king:SetDamage(king:GetMaxHitPoints() - 20)
        attack(spot:GetX(), spot:GetY())
    end,
    siege = function(city, king)
        assert(king:GetX() == city:GetX() and king:GetY() == city:GetY(), "the king should be at home")
        city:SetDamage(city:GetMaxHitPoints() - 1)
        attack(city:GetX(), city:GetY())
    end,
    bystander = function(_, king)
        local slot = GameDefines.MAX_MAJOR_CIVS
        for other = slot, GameDefines.MAX_CIV_PLAYERS - 1 do
            if Players[other]:IsAlive() then slot = other break end
        end
        king:ChangeDamage(1000, slot)
    end,
    script = function(_, king) king:Kill() end,
    hazard = function(_, king) king:ChangeDamage(1000) end,
}

local function count(into, info, owner, item)
    if owner == BARB and item then into[info[item].Type] = (into[info[item].Type] or 0) + 1 end
end
GameEvents.CityTrained.Add(function(owner, _, unit)
    local made = Players[owner]:GetUnitByID(unit)
    count(T.trained, GameInfo.Units, owner, made and made:GetUnitType())
end)
GameEvents.CityConstructed.Add(function(owner, _, building) count(T.constructed, GameInfo.Buildings, owner, building) end)

if T.resumed then
    for city in barb:Cities() do T.spawn = observe(city) end
end

GameEvents.PlayerDoTurn.Add(function(who)
    local turn = Game.GetGameTurn()
    if who ~= 0 or T.last == turn then return end
    T.last = turn
    T.mostCities = math.max(T.mostCities, barb:GetNumCities())
    local s = T.spawn
    if not s then
        for city in barb:Cities() do T.spawn = observe(city) end
        return
    end

    if T.acted and not T.after then
        local now, king, complaints = Map.GetPlot(s.x, s.y):GetPlotCity(), kings(0)[1], 0
        for slot = 1, GameDefines.MAX_MAJOR_CIVS - 1 do
            for _, reason in ipairs(Players[slot]:IsAlive() and Players[slot]:GetOpinionTable(0) or {}) do
                if tostring(reason):find("WARMONGER") then complaints = complaints + 1 end
            end
        end
        T.after = {barbKings = #kings(BARB), barbCities = barb:GetNumCities(), heroKings = #kings(0), cityOwner = now and now:GetOwner() or -1, complaints = complaints,
            strength = king and king:GetBaseCombatStrength(), damage = king and king:GetDamage(),
            wild = king and king:IsHasPromotion(id.PROMOTION_BARBARIAN_KING), trait = king and king:IsHasPromotion(id.PROMOTION_KING_FRITIGERN)}
        if king and T.scenario == "battle" then
            -- A king captured late is stronger than the next unit of his line, and keeps that when he is upgraded.
            Teams[hero:GetTeam()]:SetHasTech(id.TECH_CHIVALRY, true, 0, false, false)
            king:SetBaseCombatStrength(55)
            local veteran = king:Upgrade(true)
            T.after.upgraded = {kind = GameInfo.Units[veteran:GetUnitType()].Type, strength = veteran:GetBaseCombatStrength(), trait = veteran:IsHasPromotion(id.PROMOTION_KING_FRITIGERN)}
        end
    elseif act[T.scenario] and not T.acted and turn >= s.turn + 2 then
        T.acted = turn
        for slot = 1, GameDefines.MAX_MAJOR_CIVS - 1 do
            if Players[slot]:IsAlive() then Teams[Players[slot]:GetTeam()]:Meet(hero:GetTeam(), true) end
        end
        act[T.scenario](Map.GetPlot(s.x, s.y):GetPlotCity(), assert(kings(BARB)[1], "the king is gone"))
    elseif T.scenario == "guard" then
        local king = kings(BARB)[1]
        if king then
            local away = Map.PlotDistance(s.x, s.y, king:GetX(), king:GetY())
            T.farthest, T.damage, T.turns = math.max(T.farthest, away), math.max(T.damage, king:GetDamage()), T.turns + 1
            if away == 0 then T.home = T.home + 1 end
        end
        for city in barb:Cities() do T.output = T.output + city:GetCurrentProductionDifferenceTimes100(false, false) / 100 end
        -- Their horsemen become knights under Super Power's rules. The king must stay himself.
        if turn == s.turn + 5 then Teams[barb:GetTeam()]:SetHasTech(id.TECH_CHIVALRY, true, BARB, false, false) end
        if T.bait then
            local unit = hero:GetUnitByID(T.bait)
            if not unit or unit:GetDamage() > 0 then T.struck = T.struck + 1 end
            T.bait = nil
        end
        local spot = (turn - s.turn) % 4 == 3 and open(s.x, s.y, 2)
        if spot then
            T.bait, T.baits = hero:InitUnit(id.UNIT_WARRIOR, spot:GetX(), spot:GetY()):GetID(), T.baits + 1
        end
    end
end)
