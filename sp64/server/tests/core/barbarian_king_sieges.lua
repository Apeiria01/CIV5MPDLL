-- Computer players plan sieges of the cities that barbarian kings hold (BARBARIAN_SIEGES=1), on a flat map that this script makes of a new
-- game before its first turn. It needs the same database and spec as barbarian_king_tribes.lua, but one game for each scene
-- (the numbers for BARBARIAN_SIEGE_ are those of the mod):
--   --spec barbarian_king_tribes.json --setup scene.lua --setup barbarian_king_sieges.lua --check barbarian_king_sieges.lua --steps 30
-- where scene.lua sets SIEGE_SCENE = "take". The scenes are at the end of the file. Every turn is reported.
-- "sea" expects a landing if BARBARIAN_SIEGE_BY_SEA is 1, and that nobody goes if it is 0.
local id, SET, BARB = GameInfoTypes, GameDefines, GameDefines.BARBARIAN_PLAYER
if SiegeTest then
    for _, line in ipairs(SiegeTest.lines) do print("CHECK " .. line) end
    SiegeTest.verdict()
    assert(not SiegeTest.failed, SiegeTest.failed)
    return
end
SiegeTest = {lines = {}, most = 0}
local S = SiegeTest
local function say(...) S.lines[#S.lines + 1] = string.format(...); print("CHECK " .. S.lines[#S.lines]) end
local BYSTANDER, HERO, ENEMY = 0, 1, 2      -- HERO is the civilization that may plan a siege
local hero, barb = Players[HERO], Players[BARB]

-- ---------------------------------------------------------------- the map: grass in the north, sea in the south
local W, H = Map.GetGridSize()
local X, Y = math.floor(W / 2), math.floor(H / 2)
local function at(dx, dy) return (assert(Map.GetPlot((X + dx) % W, Y + dy), "the map is too small")) end
local function far(a, b) return Map.PlotDistance(a:GetX(), a:GetY(), b:GetX(), b:GetY()) end
local function ring(center, distance)
    local found = {}
    for i = 0, Map.GetNumPlots() - 1 do local p = Map.GetPlotByIndex(i); if far(center, p) == distance and not p:IsWater() then found[#found + 1] = p end end
    return found
end
local function bare(p, water)
    p:SetImprovementType(-1); p:SetFeatureType(-1); p:SetResourceType(-1, 0)
    for _, river in ipairs({"SetWOfRiver", "SetNWOfRiver", "SetNEOfRiver"}) do p[river](p, false, FlowDirectionTypes.NO_FLOWDIRECTION) end
    p:SetPlotType(water and PlotTypes.PLOT_OCEAN or PlotTypes.PLOT_LAND, false, false)
    p:SetTerrainType(water and id.TERRAIN_COAST or id.TERRAIN_GRASS, false, false)
end
local KING, CAPITAL, SECOND, HELD = at(0, 4), at(10, 4), at(10, 9), at(1, 9)    -- his city, the two of the civilization, and one that he holds
for i = 0, Map.GetNumPlots() - 1 do local p = Map.GetPlotByIndex(i); if p:GetY() >= Y then bare(p) end end
hero:InitCity(CAPITAL:GetX(), CAPITAL:GetY())
Players[BYSTANDER]:InitCity(at(-18, 9):GetX(), at(-18, 9):GetY())
Players[ENEMY]:InitCity(at(-14, 4):GetX(), at(-14, 4):GetY())
for slot = SET.MAX_MAJOR_CIVS, SET.MAX_CIV_PLAYERS - 1 do if Players[slot]:IsAlive() then Players[slot]:InitCity(at(-18, 3):GetX(), at(-18, 3):GetY()) end end
local mine = {}
local function tidy()
    for _, k in ipairs(Game.GetBarbarianKings()) do mine[BARB .. ":" .. k.UnitID] = true end
    for slot = 0, BARB do
        local extra = {}
        for unit in Players[slot]:Units() do if not mine[slot .. ":" .. unit:GetID()] and (slot ~= HERO or Game.GetGameTurn() == Game.GetStartTurn()) then extra[#extra + 1] = unit end end
        for _, unit in ipairs(extra) do unit:Kill() end
    end
end
tidy()
for i = 0, Map.GetNumPlots() - 1 do local p = Map.GetPlotByIndex(i); if p:GetY() < Y then bare(p, true) end end
Map.RecalculateAreas()
KING:SetImprovementType(id.IMPROVEMENT_BARBARIAN_CAMP)

-- ---------------------------------------------------------------- helpers
local function put(owner, kind, p, tribe)
    local unit = Players[owner]:InitUnit(assert(id["UNIT_" .. kind], kind), p:GetX(), p:GetY())
    mine[owner .. ":" .. unit:GetID()] = true
    if tribe then unit:SetBarbarianTribe(tribe) end
    return unit
end
-- So many of each kind, as close to this place as there is room
local function troops(owner, center, list, tribe)
    local places, units = {}, {}
    for distance = 1, 5 do for _, p in ipairs(ring(center, distance)) do if p:GetNumUnits() == 0 and not p:IsCity() then places[#places + 1] = p end end end
    for _, entry in ipairs(list) do for _ = 1, entry[2] do units[#units + 1] = put(owner, entry[1], table.remove(places, 1), tribe) end end
    return units
end
local function see(center, distance, stay)
    for i = 0, Map.GetNumPlots() - 1 do local p = Map.GetPlotByIndex(i); if far(center, p) <= distance then
        p:ChangeVisibilityCount(hero:GetTeam(), 1, -1, true, true)
        if not stay then p:ChangeVisibilityCount(hero:GetTeam(), -1, -1, true, true) end
    end end
end
local function theKing() return Game.GetBarbarianKings()[1] end
local function owner(p) return p:IsCity() and p:GetPlotCity():GetOwner() or -1 end
local ARMY = {{"LONGSWORDSMAN", 7}, {"TREBUCHET", 4}, {"PIKEMAN", 3}}
local function garrisons() put(HERO, "ARCHER", CAPITAL); if SECOND:IsCity() then put(HERO, "ARCHER", SECOND) end end
local function war(kind, count)
    Teams[hero:GetTeam()]:Meet(Players[ENEMY]:GetTeam(), true)
    Teams[Players[ENEMY]:GetTeam()]:DeclareWar(hero:GetTeam())
    return troops(ENEMY, CAPITAL, {{kind, count}})
end

-- ---------------------------------------------------------------- the scenes. Each begins when the king has his city
local scene = {}
function scene.take() garrisons(); troops(HERO, CAPITAL, ARMY); see(KING, 3) end
function scene.unknown() garrisons(); troops(HERO, CAPITAL, ARMY) end
-- The land is known, and the city came later
function scene.old() garrisons(); troops(HERO, CAPITAL, ARMY) end
function scene.strong() garrisons(); troops(HERO, CAPITAL, ARMY); troops(BARB, KING, {{"LONGSWORDSMAN", 12}}, theKing().Tribe); see(KING, 6, true) end
-- Too few to go: with their guards at home nobody is left for a siege
function scene.few() garrisons(); troops(HERO, CAPITAL, {{"LONGSWORDSMAN", 2}, {"TREBUCHET", 1}}); see(KING, 3) end
function scene.small() garrisons(); troops(HERO, CAPITAL, {{"LONGSWORDSMAN", 5}, {"TREBUCHET", 3}}); see(KING, 3) end
-- A war that he is losing comes first, and one that begins on the way calls the army back
function scene.war() garrisons(); troops(HERO, CAPITAL, ARMY); see(KING, 3); war("LONGSWORDSMAN", 14) end
function scene.called() garrisons(); troops(HERO, CAPITAL, ARMY); see(KING, 3); S.later = {[2] = function() war("LONGSWORDSMAN", 14) end} end
-- Raging Barbarians: his tribe took a city of theirs and holds it. The victor of his own city gets both
function scene.raging()
    Game.SetOption(GameOptionTypes.GAMEOPTION_RAGING_BARBARIANS, true)
    garrisons()
    local city = hero:InitCity(HELD:GetX(), HELD:GetY())
    city:SetPopulation(4, true)
    put(BARB, "BARBARIAN_WARRIOR", ring(HELD, 1)[1], theKing().Tribe):SetXY(HELD:GetX(), HELD:GetY())
    assert(owner(HELD) == BARB, "his tribe did not take the city")
    troops(HERO, CAPITAL, ARMY); see(KING, 3); see(HELD, 2)
end
-- The city burns or falls to somebody else while they march
function scene.gone() garrisons(); troops(HERO, CAPITAL, ARMY); see(KING, 3); S.later = {[3] = function() Players[BYSTANDER]:AcquireCity(KING:GetPlotCity(), true, false) end} end
-- Only a landing could reach him: there is also water in the east, because the map goes around
function scene.sea(weak)
    garrisons()
    Teams[hero:GetTeam()]:SetHasTech(id.TECH_OPTICS, true)
    for dx = 1, 17 do for dy = 0, H - 1 - Y do if dx <= 9 or dx >= 16 then bare(at(dx, dy), true) end end end
    Map.RecalculateAreas()
    troops(HERO, CAPITAL, weak and ARMY or {{"RIFLEMAN", 7}, {"CANNON", 4}, {"PIKEMAN", 3}}); see(KING, 3)
    local count = 0
    for dx = 8, 9 do for dy = 0, 8 do if count < 9 and at(dx, dy):GetNumUnits() == 0 then count = count + 1; put(HERO, count % 2 == 0 and "FRIGATE" or "TRIREME", at(dx, dy)) end end end
end

function scene.shore() scene.sea(true) end
-- They can embark, and the direct way crosses water, but there is a way over land. In "bay" it is more than twice as long: around three
-- arms of the sea, in the north, the south and the north again
local function dig(wet)
    garrisons()
    Teams[hero:GetTeam()]:SetHasTech(id.TECH_OPTICS, true)
    for dx = 1, 9 do for dy = 0, H - 1 - Y do if wet(dx, dy) then bare(at(dx, dy), true) end end end
    Map.RecalculateAreas()
    troops(HERO, CAPITAL, ARMY); see(KING, 3)
end
function scene.cove() dig(function(dx, dy) return dx >= 3 and dx <= 7 and dy <= 6 end) end
function scene.bay() dig(function(dx, dy) return dx == 5 and dy <= 9 or (dx == 2 or dx == 8) and dy >= 2 end) end

-- Before the city was there
if SIEGE_SCENE == "old" then for i = 0, Map.GetNumPlots() - 1 do Map.GetPlotByIndex(i):SetRevealed(hero:GetTeam(), true) end end

local begun, turn0
local function report()
    local spread, guards, near, afloat = {}, {0, 0}, {0, 0}, 0
    for unit in hero:Units() do
        if unit:IsCombatUnit() then
            local d = far(unit:GetPlot(), KING)
            spread[#spread + 1] = d
            if unit:GetDomainType() == DomainTypes.DOMAIN_LAND and unit:GetPlot():IsWater() then afloat = afloat + 1 end
            for i, p in ipairs({CAPITAL, SECOND}) do
                local away = far(unit:GetPlot(), p)
                if away == 0 then guards[i] = guards[i] + 1 end
                if away <= 3 then near[i] = near[i] + 1 end
            end
        end
    end
    table.sort(spread)
    local close = 0
    for _, d in ipairs(spread) do if d <= 3 then close = close + 1 end end
    S.most = math.max(S.most, close)
    if S.most == 0 then S.afloat = math.max(S.afloat or 0, afloat) end
    local foes = 0
    for unit in barb:Units() do if unit:IsCombatUnit() then foes = foes + 1 end end
    local city = KING:GetPlotCity()
    say("turn %d: king's city of %d (strength %s, damage %s), held city of %d, tiles from it %s, guards %d+%d of %d+%d near, barbarians %d, cities %d, at sea %d", Game.GetGameTurn() - turn0, owner(KING), city and math.floor(city:GetStrengthValue() / 100) or "-", city and city:GetDamage() or "-", owner(HELD), table.concat(spread, " "), guards[1], guards[2], near[1], near[2], foes, hero:GetNumCities(), afloat)
    if SIEGE_SCENE == "raging" and theKing() then S.held = math.max(S.held or 0, #theKing().Held) end
    if SIEGE_SCENE == "raging" and not S.both and owner(KING) == HERO then S.both = owner(HELD); say("the king's city fell, and the held city belongs to %d", S.both) end
end
-- What has to be true in the end. S.most is the largest number of their units that were within 3 tiles of the king's city on one turn,
-- S.afloat of those at sea before the first one was there. From then on every unit finds its own way, and may cross a creek
local BY_SEA = SET.BARBARIAN_SIEGE_BY_SEA == 1
local GO, STAY = {take = 1, raging = 1, called = 1, cove = 1, bay = 1}, {unknown = 1, old = 1, few = 1, small = 1, shore = 1, war = 1, sea = not BY_SEA}
function S.verdict()
    assert(begun, "no king")
    if GO[SIEGE_SCENE] then assert(owner(KING) == HERO, "they did not take the king's city") end
    if SIEGE_SCENE == "raging" then assert(S.held == 1 and S.both == HERO, "they did not get the held city with his") end
    if STAY[SIEGE_SCENE] then assert(S.most <= 2 and owner(KING) == BARB, "they went, " .. S.most .. " units") end
    if SIEGE_SCENE == "strong" then assert(owner(KING) == BARB, "the king's city fell") end
    if SIEGE_SCENE == "gone" then assert(S.most <= 2 and owner(KING) == BYSTANDER, "they went on, " .. S.most .. " units") end
    if not BY_SEA then assert((S.afloat or 0) == 0, "they went over water, " .. (S.afloat or 0) .. " units") end
    if SIEGE_SCENE == "sea" and BY_SEA then assert(S.most >= 4, "they did not land, " .. S.most .. " units") end
end
GameEvents.PlayerDoTurn.Add(function(who)
    for city in Players[who]:Cities() do city:SetProduction(0); city:SetFood(0) end
    if who < SET.MAX_MAJOR_CIVS then Players[who]:SetGold(300) end   -- they would dismiss their troops without any
    tidy()
    if who ~= BARB then return end
    if not begun and KING:IsCity() then
        begun, turn0 = true, Game.GetGameTurn()
        hero:InitCity(SECOND:GetX(), SECOND:GetY())
        local ok, what = pcall(scene[SIEGE_SCENE])
        if not ok then S.failed = tostring(what); say("FAILED %s", S.failed) end
    end
    if begun then
        local event = S.later and S.later[Game.GetGameTurn() - turn0]
        if event then event(); say("event") end
        report()
    end
end)
