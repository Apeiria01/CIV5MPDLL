-- Barbarian kings, with the game's own AI playing every side. A mod brings them along, so this needs a database with
-- Super Power and the Barbarian King mod, and these two Defines changed so that the first camp converts at once:
-- BARBARIAN_CITY_START_TURN = 0, BARBARIAN_CITY_CHANCE_PERCENT = 100. All scenarios but "all" also need a database with a
-- single row in BarbarianKings. It can be any of the kings.
-- Pass this file twice: --setup barbarian_king.lua --check barbarian_king.lua --steps 24
-- An earlier --setup file can set KING_SCENARIO:
--   "guard"     (default) with too few troops for a campaign the king stays by his city, and strikes what comes close. The city trains
--               troops only
--   "battle"    a civilization beats him in the field, and gets him and his city
--   "crowded"   the same for a civilization with more troops than Super Power allows (load Super Power's scripts as well)
--   "siege"     a civilization storms the city while he is inside, and gets both
--   "destroy"   removing his last city directly disbands his tribe without killing him
--   "bystander" a city-state kills him: he is gone, and the city stays barbarian
--   "script"    a script removes him without naming a killer: the same, nobody gets him
--   "hazard"    a script hurts him to death without naming a culprit: the same
--   "timing"    nothing but the first city, on the turn that BARBARIAN_CITY_START_TURN and the game speed allow
--   "all"       a database with all kings: each of them comes once, with a city of his own, and ships only by the sea. They have too few
--               troops for a campaign, because the game ends when they beat player 0
--   "without"   a database without the mod: nothing happens
-- All but the last three also work on a save that already has the king and his city (--load). Give "guard" 20 steps then:
-- if the barbarians know knights by now, the city needs up to 15 turns for one.
local id, BARB = GameInfoTypes, GameDefines.BARBARIAN_PLAYER
local barb, hero, ROWS = Players[BARB], Players[0], {}
for row in GameInfo.BarbarianKings() do ROWS[#ROWS + 1] = row end
local ROW = ROWS[1]
local KING, TRAIT, LINE, NEXT, SEA   -- his unit and promotion, the unit he is as strong as, the one after that, at sea?
if ROW then
    KING, TRAIT = id[ROW.UnitType], id["PROMOTION_KING_" .. ROW.Type:gsub("^BARBARIAN_KING_", "")]
    LINE = GameInfo.Units[GameInfo.UnitClasses[ROW.LineUnitClassType].DefaultUnit]
    NEXT = GameInfo.Units[GameInfo.UnitClasses[GameInfo.Unit_ClassUpgrades{UnitType = LINE.Type}().UnitClassType].DefaultUnit]
    SEA = GameInfo.Units[KING].Domain == "DOMAIN_SEA"
end
local speed = GameInfo.GameSpeeds[Game.GetGameSpeedType()]
local FIRST = math.max(1, math.ceil(GameDefines.BARBARIAN_CITY_START_TURN * speed.ConstructPercent / 100))
-- Movement: all units are faster on Quick, and some kings are faster than others. ENEMIES: enemies near him make him stronger
local MOVES = ROW and GameInfo.Units[KING].Moves + GameInfo.UnitPromotions[TRAIT].MovesChange + (speed.FreePromotion and GameInfo.UnitPromotions[speed.FreePromotion].MovesChange or 0)
local ENEMIES = ROW and GameInfo.UnitPromotions[TRAIT].NearbyEnemyStrengthPercent > 0
-- A king who shoots does not leave his city for that, and one with 2 moves cannot cross rough ground and strike
local CLOSE = ROW and (GameInfo.Units[KING].Moves <= 2 or GameInfo.Units[KING].RangedCombat > 0 or GameInfo.UnitPromotions[TRAIT].RangedStrengthFromCombatPercent > 0)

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
    if T.scenario == "all" then
        local kinds, names, cities = {}, {}, 0
        for _, k in ipairs(T.everyone) do
            print(string.format("CHECK all: turn %d %s in %s at %d,%d, %s", k.turn, k.kind, k.name, k.x, k.y, k.coast and "coast" or "inland"))
            assert(not kinds[k.kind] and not names[k.name], "the same king or city twice: " .. k.kind .. " " .. k.name)
            kinds[k.kind], names[k.name] = true, true
            assert(k.coast or not k.sea, "a king with a ship, but no sea: " .. k.kind)
            assert(k.home and k.name == k.wanted and k.crown and k.trait, "not the king of this city: " .. k.kind)
        end
        for city in barb:Cities() do if city:GetOriginalOwner() == BARB then cities = cities + 1 end end   -- not those that they hold
        assert(#T.everyone == #ROWS and #ROWS > 1, #T.everyone .. " of " .. #ROWS .. " kings came")
        assert(cities <= #ROWS, "more cities than kings")
        return
    end
    if T.scenario == "without" then
        assert(not s and barb:GetNumCities() == 0, "a barbarian city appeared although there are no kings")
        print("CHECK without: no barbarian city in " .. Game.GetGameTurn() .. " turns")
        return
    end
    assert(s, "no barbarian city appeared")
    local first = math.max(FIRST, T.started + 1)
    print(string.format("CHECK turn %d (allowed from %d): %s at %d,%d pop=%d free buildings=%d, king strength=%d moves=%d crown=%s trait=%s inside=%s others inside=%d camp left=%s, barbarians ride=%s",
        s.turn, first, s.name, s.x, s.y, s.pop, s.free, s.strength, s.moves, tostring(s.crown), tostring(s.trait), tostring(s.inside), s.others, tostring(s.camp), tostring(s.ride)))
    assert(s.name == ROW.CityName, "wrong city name")
    assert((T.resumed or s.pop == GameDefines.BARBARIAN_CITY_POPULATION) and s.free == 3, "wrong population or free buildings")
    assert(s.strength >= s.expected and (ENEMIES or s.strength == s.expected) and s.moves == MOVES, "wrong strength or movement")
    assert(s.crown and s.trait and not s.camp, "not the king of a barbarian city")
    assert(not s.upgrade, "a barbarian king should have nothing to upgrade to")
    -- A king with a ship waits until there is a camp from where ships reach a civilization
    assert(T.resumed or s.turn == first or (SEA and s.turn > first), "wrong first turn")
    if T.scenario == "timing" then return end
    assert(T.resumed or (s.inside and s.others == 0), "the king did not take over the camp")
    assert(T.mostCities == 1, "one king, but " .. T.mostCities .. " barbarian cities")

    if T.scenario == "guard" then
        print(string.format("CHECK guard: farthest from home=%d, at home in %d of %d turns, baits=%d struck=%d, king's attacks=%d, damage=%d, strength=%d, trained: %s, constructed: %s, production=%.1f per turn",
            T.farthest, T.home, T.turns, T.baits, T.struck, T.attacks, T.damage, T.strength, list(T.trained), list(T.constructed), T.output / math.max(1, T.turns)))
        for slot = 0, GameDefines.MAX_CIV_PLAYERS - 1 do
            if #kings(slot) > 0 then
                local now = Map.GetPlot(s.x, s.y):GetPlotCity()
                print("CHECK guard: player " .. slot .. " now has the king, and the city belongs to player " .. (now and now:GetOwner() or -1))
            end
        end
        assert(#kings(BARB) == 1 and barb:GetNumCities() == 1, "lost the king or the city")
        assert(not T.campaign, "a campaign with so few troops")
        assert(T.farthest <= GameDefines.BARBARIAN_KING_LEASH, "the king left his city")
        assert(T.met and T.met.attacked, "the king did not strike an enemy whom he could reach")
        assert(T.home * 2 > T.turns, "the king should be in his city most of the time, whatever it has trained")
        assert(T.strength >= NEXT.Combat and (ENEMIES or T.strength == NEXT.Combat), "the king did not keep up with " .. NEXT.Type)
        assert(next(T.trained) and not next(T.constructed), "the city should train troops and construct nothing")
        assert(T.counted and not T.mourned, "the city paid for the losses of barbarians elsewhere")
        assert(T.upkeep == 0, "barbarians should not pay for their units")
        return
    end

    local a = assert(T.after, "the scenario did not finish")
    print(string.format("CHECK %s: barbarian kings=%d cities=%d, captor kings=%d, city owner=%d, was a capital=%s can be razed=%s, strength=%s crown=%s trait=%s damage=%s, warmonger complaints=%d",
        T.scenario, a.barbKings, a.barbCities, a.heroKings, a.cityOwner, tostring(T.capital), tostring(a.razeable), tostring(a.strength), tostring(a.crown), tostring(a.trait), tostring(a.damage), a.complaints))
    if T.scenario == "destroy" then
        assert(a.barbKings == 1 and a.barbCities == 0 and a.heroKings == 0, "expected a surviving barbarian without a base")
        assert(T.released and #Game.GetBarbarianKings() == 0, "the orphaned tribe still exists")
        return
    end
    assert(a.barbKings == 0, "the barbarians still have the king")
    if T.scenario == "bystander" or T.scenario == "script" or T.scenario == "hazard" then
        assert(a.heroKings == 0 and a.barbCities == 1 and a.cityOwner == BARB, "nobody should get the king or the city")
    else
        assert(a.heroKings == 1 and a.barbCities == 0 and a.cityOwner == 0, "the victor should have one king and the city")
        assert((a.strength == s.strength or ENEMIES and a.strength >= LINE.Combat) and a.trait and a.crown, "the captured king should keep his strength and both of his promotions")
        assert(T.scenario ~= "crowded" or T.room < 0, "the captor should have had too many troops, but had room for " .. tostring(T.room))
        assert(a.complaints == 0, "taking a barbarian city should offend nobody")
        assert(a.razeable, "a captured barbarian city can be razed, whether or not it was their capital")
        local u = a.upgraded
        if u then
            print("CHECK upgraded: " .. u.kind .. " strength=" .. u.strength .. " crown=" .. tostring(u.crown) .. " trait=" .. tostring(u.trait))
            assert(u.kind == NEXT.Type and u.strength >= NEXT.Combat + 15 and (ENEMIES or u.strength == NEXT.Combat + 15) and u.crown and u.trait, "the upgraded king lost his strength or a promotion")
        end
    end
    return
end

-- ------------------------------------------------------------------ first pass: set the scene
KingTest = {scenario = KING_SCENARIO or "guard", trained = {}, constructed = {}, farthest = 0, mostCities = 0, baits = 0, struck = 0, attacks = 0, damage = 0, strength = 0, home = 0, turns = 0, output = 0}
local T = KingTest
assert(T.scenario == "all" and #ROWS > 1 or T.scenario == "without" and #ROWS == 0 or #ROWS == 1, "the wrong database for this scenario")
T.everyone = {}
T.resumed, T.started = barb:GetNumCities() > 0, Game.GetGameTurn()

local function free(p, sea)
    if p:IsMountain() or p:IsImpassable() or p:IsCity() or p:GetNumUnits() > 0 or p:GetImprovementType() ~= -1 then return false end
    return p:IsWater() == sea and not p:IsLake() and (not sea or p:GetFeatureType() == -1)
end
-- Free land (or sea) up to this distance (or at exactly this distance, with a free plot on the way to it), with as much of it
-- around as possible, so that others can get there
local function open(x, y, distance, exactly, sea)
    sea = sea or false
    local best, most = nil, 0
    for i = 0, Map.GetNumPlots() - 1 do
        local p = Map.GetPlotByIndex(i)
        local away = Map.PlotDistance(x, y, p:GetX(), p:GetY())
        if away <= distance and (away == distance or not exactly) and free(p, sea) then
            local room, way = 1, away == 1
            for direction = 0, DirectionTypes.NUM_DIRECTION_TYPES - 1 do
                local next = Map.PlotDirection(p:GetX(), p:GetY(), direction)
                if next and free(next, sea) then
                    room = room + 1
                    way = way or Map.PlotDistance(x, y, next:GetX(), next:GetY()) < away
                end
            end
            if room > most and (way or not exactly) then best, most = p, room end
        end
    end
    return best
end

-- Kings at sea have a crown of their own
local function crowned(king) return king:IsHasPromotion(id[king:GetDomainType() == DomainTypes.DOMAIN_SEA and "PROMOTION_BARBARIAN_SEA_KING" or "PROMOTION_BARBARIAN_KING"]) end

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
        strength = king:GetBaseCombatStrength(), expected = (Teams[barb:GetTeam()]:IsHasTech(id[NEXT.PrereqTech]) and NEXT or LINE).Combat,
        moves = king:MaxMoves() / GameDefines.MOVE_DENOMINATOR, others = others,
        crown = crowned(king), trait = king:IsHasPromotion(TRAIT),
        upgrade = king:GetUpgradeUnitType() >= 0, ride = Teams[barb:GetTeam()]:IsHasTech(id.TECH_HORSEBACK_RIDING),
        inside = king:GetX() == city:GetX() and king:GetY() == city:GetY(), camp = plot:GetImprovementType() == id.IMPROVEMENT_BARBARIAN_CAMP}
end

-- A strong unit of player 0 attacks the plot from next to it. If other barbarians stand all around it, they make room
local function attack(x, y, sea)
    if not open(x, y, 1, false, sea) then
        local others = {}
        for unit in barb:Units() do if unit:GetUnitType() ~= KING and Map.PlotDistance(x, y, unit:GetX(), unit:GetY()) == 1 then others[#others + 1] = unit end end
        for _, unit in ipairs(others) do unit:Kill() end
    end
    local from = assert(open(x, y, 1, false, sea), "no room next to " .. x .. "," .. y)
    local unit = hero:InitUnit(sea and id.UNIT_DESTROYER or id.UNIT_INFANTRY, from:GetX(), from:GetY())
    unit:PushMission(MissionTypes.MISSION_MOVE_TO, x, y)
end

local act = {
    battle = function(city, king)
        local spot = assert(open(city:GetX(), city:GetY(), GameDefines.BARBARIAN_KING_LEASH, false, SEA), "no open ground near the city")
        king:SetXY(spot:GetX(), spot:GetY())
        king:SetDamage(king:GetMaxHitPoints() - 20)
        attack(spot:GetX(), spot:GetY(), SEA)
    end,
    siege = function(city)
        city:SetDamage(city:GetMaxHitPoints() - 1)
        attack(city:GetX(), city:GetY())
    end,
    destroy = function(city, king)
        local spot = assert(open(city:GetX(), city:GetY(), 3, false, SEA))
        king:SetXY(spot:GetX(), spot:GetY())
        assert(king:GetBarbarianTribe() >= 0, "missing tribe before destruction")
        city:Kill()
        T.released = king:GetBarbarianTribe() == -1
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
-- Super Power's scripts remove new units of a civilization that has too many already. Here it has too many before the battle.
function act.crowded(city, king)
    local home = assert(hero:GetCapitalCity(), "no capital")
    for _ = 1, 200 do
        if hero:GetDomainTroopsActive() < 0 then break end
        local spot = open(home:GetX(), home:GetY(), 12)
        if spot then hero:InitUnit(id.UNIT_WARRIOR, spot:GetX(), spot:GetY()) end
    end
    act.battle(city, king)
    T.room = hero:GetDomainTroopsActive()
end

local function count(into, info, owner, item)
    if owner == BARB and item then into[info[item].Type] = (into[info[item].Type] or 0) + 1 end
end
GameEvents.CityTrained.Add(function(owner, _, unit)
    local made = Players[owner]:GetUnitByID(unit)
    count(T.trained, GameInfo.Units, owner, made and made:GetUnitType())
end)
GameEvents.CityConstructed.Add(function(owner, _, building) count(T.constructed, GameInfo.Buildings, owner, building) end)
GameEvents.BattleJoined.Add(function(owner, unit, role, isCity)
    local king = owner == BARB and role == 0 and not isCity and kings(BARB)[1]   -- 0: the attacker
    if king and king:GetID() == unit then T.attacks = T.attacks + 1 end
end)

if T.resumed and T.scenario ~= "all" then
    for city in barb:Cities() do T.spawn = observe(city) end
end

-- A tribe has always one unit too few for a campaign
local function disband()
    for _, k in ipairs(Game.GetBarbarianKings()) do
        local troops = {}
        for unit in barb:Units() do if unit:GetBarbarianTribe() == k.Tribe and unit:GetID() ~= k.UnitID then troops[#troops + 1] = unit end end
        for i = math.min(GameDefines.BARBARIAN_RAID_MIN_UNITS, GameDefines.BARBARIAN_INVASION_MIN_UNITS) + GameDefines.BARBARIAN_TRIBE_GUARDS, #troops do troops[i]:Kill() end
    end
end

-- Once, nobody is in the king's way. The barbarians' turn begins, so the enemy has no time to leave either.
-- Barbarians stay out of the land of others until turn 15 (20 on the easiest levels)
local function meet(s)
    local troops = {}
    for unit in barb:Units() do
        if unit:GetUnitType() ~= KING and Map.PlotDistance(s.x, s.y, unit:GetX(), unit:GetY()) <= GameDefines.BARBARIAN_KING_LEASH then troops[#troops + 1] = unit end
    end
    for _, unit in ipairs(troops) do unit:Kill() end
    local spot = assert(not CLOSE and open(s.x, s.y, 2, true, SEA) or open(s.x, s.y, 1, true, SEA), "no ground that the king can reach")
    hero:InitUnit(SEA and id.UNIT_NAVAL_MILITIA or id.UNIT_WARRIOR, spot:GetX(), spot:GetY())
    T.met = {before = T.attacks}
end

GameEvents.PlayerDoTurn.Add(function(who)
    local turn = Game.GetGameTurn()
    if who == BARB and (T.scenario == "guard" or T.scenario == "all") then disband() end
    if who == BARB and T.scenario == "guard" and T.spawn and turn == T.spawn.turn + 17 and not T.met then meet(T.spawn) end
    if who ~= 0 or T.last == turn then return end
    T.last = turn
    if T.scenario == "all" then
        for city in barb:Cities() do
            local seen = city:GetOriginalOwner() ~= BARB
            for _, k in ipairs(T.everyone) do seen = seen or (k.x == city:GetX() and k.y == city:GetY()) end
            for unit in barb:Units() do
                for _, row in ipairs(ROWS) do
                    if not seen and unit:GetUnitType() == id[row.UnitType] and unit:GetX() == city:GetX() and unit:GetY() == city:GetY() then
                        T.everyone[#T.everyone + 1] = {turn = turn, kind = row.Type, name = city:GetNameKey(), wanted = row.CityName, x = city:GetX(), y = city:GetY(), home = true,
                            coast = city:IsCoastal(GameDefines.MIN_WATER_SIZE_FOR_OCEAN), sea = GameInfo.Units[row.UnitType].Domain == "DOMAIN_SEA",
                            crown = crowned(unit), trait = unit:IsHasPromotion(id["PROMOTION_KING_" .. row.Type:gsub("^BARBARIAN_KING_", "")])}
                    end
                end
            end
        end
        return
    end
    if T.met and T.met.attacked == nil then T.met.attacked = T.attacks > T.met.before end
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
            razeable = now and now:GetOwner() == 0 and hero:CanRaze(now),
            strength = king and king:GetBaseCombatStrength(), damage = king and king:GetDamage(),
            crown = king and crowned(king), trait = king and king:IsHasPromotion(TRAIT)}
        if king and (T.scenario == "battle" or T.scenario == "siege") then
            assert(king:IsHasPromotion(id.PROMOTION_COVER_1), "surrender lost a learned promotion")
            if TRAIT == id.PROMOTION_KING_THEODORIC then
                assert(king:IsHasPromotion(id.PROMOTION_KING_THEODORIC_CAVALRY), "surrender lost a learned tactic")
                assert(king:MaxMoves() >= (s.moves + 1) * GameDefines.MOVE_DENOMINATOR, "surrender lost extra movement")
            end
        end
        if king and T.scenario == "battle" then
            -- A king captured late is stronger than the next unit of his line, and keeps that when he is upgraded.
            Teams[hero:GetTeam()]:SetHasTech(id[NEXT.PrereqTech], true, 0, false, false)
            king:SetBaseCombatStrength(NEXT.Combat + 15)
            local veteran = king:Upgrade(true)
            T.after.upgraded = {kind = GameInfo.Units[veteran:GetUnitType()].Type, strength = veteran:GetBaseCombatStrength(),
                crown = crowned(veteran), trait = veteran:IsHasPromotion(TRAIT)}
            if TRAIT == id.PROMOTION_KING_THEODORIC then
                local nextUnit = assert(veteran:UpgradeTo(id.UNIT_MUSKETMAN, true), "second upgrade failed")
                assert(nextUnit:GetBaseCombatStrength() == NEXT.Combat + 15, "second upgrade lost base strength")
                assert(nextUnit:IsHasPromotion(id.PROMOTION_KING_THEODORIC_CAVALRY), "second upgrade lost a learned tactic")
                print("CHECK captured king kept his tactic and strength through two upgrades")
            end
        end
    elseif act[T.scenario] and not T.acted and turn >= s.turn + 2 then
        local king = assert(kings(BARB)[1], "the king is gone")
        if T.scenario == "siege" and not (king:GetX() == s.x and king:GetY() == s.y) then return end   -- wait until he is back home
        T.acted = turn
        for slot = 1, GameDefines.MAX_MAJOR_CIVS - 1 do
            if Players[slot]:IsAlive() then Teams[Players[slot]:GetTeam()]:Meet(hero:GetTeam(), true) end
        end
        local city = Map.GetPlot(s.x, s.y):GetPlotCity()
        T.capital = city:IsCapital()   -- Super Power's scripts give it a palace, when they are loaded
        if T.scenario == "battle" or T.scenario == "siege" then
            -- A learned promotion is not among the new owner's free promotions.
            king:SetHasPromotion(id.PROMOTION_COVER_1, true)
            if TRAIT == id.PROMOTION_KING_THEODORIC then
                king:SetHasPromotion(id.PROMOTION_KING_THEODORIC_CAVALRY, true)
            end
        end
        act[T.scenario](city, king)
    elseif T.scenario == "guard" then
        local king = kings(BARB)[1]
        if king then
            local away = Map.PlotDistance(s.x, s.y, king:GetX(), king:GetY())
            T.damage, T.strength = math.max(T.damage, king:GetDamage()), king:GetBaseCombatStrength()
            T.campaign = T.campaign or Game.GetBarbarianKings()[1].Strategy > 0
            T.farthest, T.turns = math.max(T.farthest, away), T.turns + 1
            if away == 0 then T.home = T.home + 1 end
        end
        for city in barb:Cities() do T.output = T.output + city:GetCurrentProductionDifferenceTimes100(false, false) / 100 end
        -- More units than the city can hold: the game must remove one of the others, never the king
        if turn == s.turn + 2 then
            for _ = 1, 2 do barb:InitUnit(id.UNIT_BARBARIAN_WARRIOR, s.x, s.y) end
        end
        -- Their horsemen become knights under Super Power's rules. The king must stay himself and become as strong as they are.
        if turn == s.turn + 5 then
            for _, tech in ipairs({LINE.PrereqTech, NEXT.PrereqTech}) do Teams[barb:GetTeam()]:SetHasTech(id[tech], true, BARB, false, false) end
        end
        -- Super Power lets a city pay when its owner has lost many units. Barbarians lose them all over the world, and have no treasury either.
        if turn == s.turn + 8 then
            for city in barb:Cities() do
                local before = city:GetPopulation()
                barb:ChangeWarCasualtiesCounter(1000000)
                T.counted = barb:CheckAndUpdateWarCasualtiesCounter()
                T.mourned = city:GetPopulation() ~= before or city:IsResistance()
            end
            T.upkeep = barb:CalculateUnitCost()
        end
        if T.bait then
            local unit = hero:GetUnitByID(T.bait)
            if not unit or unit:GetDamage() > 0 then T.struck = T.struck + 1 end
            T.bait = nil
        end
        -- His own troops may leave him no way to one of them
        local spot = (turn - s.turn) % 4 == 3 and (open(s.x, s.y, T.baits % GameDefines.BARBARIAN_KING_LEASH + 1, true, SEA) or open(s.x, s.y, GameDefines.BARBARIAN_KING_LEASH, false, SEA))
        if spot then
            T.bait, T.baits = hero:InitUnit(SEA and id.UNIT_NAVAL_MILITIA or id.UNIT_WARRIOR, spot:GetX(), spot:GetY()):GetID(), T.baits + 1
        end
    end
end)
