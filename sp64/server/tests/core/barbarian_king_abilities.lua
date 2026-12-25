-- What each barbarian king can do, measured on a flat piece of land (or a coast) that this script prepares in a running game.
-- Requires Super Power and an updated Barbarian King database with class rewards,
-- feature attacks, pillage bonuses and siege settings. Pass this file twice:
--   --setup barbarian_king_abilities.lua --check barbarian_king_abilities.lua --steps 30
-- The kings belong to player 0 here, as after their capture. An earlier --setup file can set KING_ABILITY to run one test only:
-- vercingetorix, fritigern, theodoric, arminius, rollo, alfred, genseric, modu, upgrades, gunpowder, keep or names. KING_ABILITY = "units" only creates the kings.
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
    local function reward(class)
        local row = assert(GameInfo.UnitPromotions_KillRewards{PromotionType = "PROMOTION_KING_THEODORIC",
            KilledUnitClassType = "UNITCLASS_" .. class}(), "missing reward for " .. class)
        return assert(id[row.GrantedPromotionType])
    end
    local cavalry, sword, spear = reward("HORSEMAN"), reward("SWORDSMAN"), reward("SPEARMAN")
    assert(sword ~= spear, "classes sharing one combat type must remain distinct")
    equal(reward("KNIGHT"), cavalry, "same award for two heavy cavalry classes")
    local function victim(p, owner)
        local foe = put(owner or BARB, "HORSEMAN", p)
        foe:SetHasPromotion(id.PROMOTION_MARCH, true)
        hurt(foe, 1)
        return foe
    end
    local before = t:MaxMoves()
    victim(at(c, 0))
    go(t, at(c, 0))
    assert(t:IsHasPromotion(cavalry) and not t:IsHasPromotion(spear), "wrong class reward")
    assert(not has(t, "MARCH"), "the victim's own promotions must never be copied")
    equal(t:MaxMoves(), before + MOVE, "cavalry movement")
    t:SetMoves(t:MaxMoves()); t:SetMadeAttack(false)
    local second = at(t:GetPlot(), 0)
    victim(second)
    go(t, second)
    equal(t:MaxMoves(), before + MOVE, "repeated kills do not stack the same promotion")
    local upgraded = assert(t:UpgradeTo(id.UNIT_LONGSWORDSMAN, true), "cannot upgrade after learning")
    assert(upgraded:IsHasPromotion(cavalry), "learned promotion lost during upgrade")
    local d = put(BARB, "BARBARIAN_KING_THEODORIC", at(c, 3, 2))
    go(victim(at(c, 3, 3), HERO), at(c, 3, 2))
    assert(d:IsHasPromotion(cavalry) and not has(d, "MARCH"), "class award for winning on defense")
    local s = put(HERO, "SWORDSMAN", at(c, 5, 2))
    victim(at(c, 5, 3))
    go(s, at(c, 5, 3))
    assert(not s:IsHasPromotion(cavalry), "an unpromoted unit learned a tactic")
    say("theodoric: class reward once, retained on upgrade, earned on attack and defense")
end

function test.arminius()
    local c = meadow()
    local forest, jungle = at(c, 0), at(c, 0, 2)
    forest:SetFeatureType(id.FEATURE_FOREST)
    jungle:SetPlotType(PlotTypes.PLOT_HILLS, false, false)
    jungle:SetFeatureType(id.FEATURE_JUNGLE)
    local a = king("ARMINIUS", c)
    local function step(p, expected)
        a:SetMoves(a:MaxMoves())
        go(a, p)
        equal(a:GetPlot():GetPlotIndex(), p:GetPlotIndex(), "step destination")
        equal(a:MaxMoves() - a:MovesLeft(), expected, "movement cost")
    end
    step(forest, MOVE)
    step(jungle, MOVE * (1 + GameDefines.HILLS_EXTRA_MOVEMENT))
    step(forest, MOVE)
    step(c, MOVE)
    local q = at(c, 1)
    local enemy = put(BARB, "INFANTRY", q)
    local plain = a:GetDamageFixValueToUnit(enemy, true)
    a:SetXY(jungle:GetX(), jungle:GetY())
    equal(a:GetDamageFixValueToUnit(enemy, true), plain + 25, "jungle ambush")
    a:SetXY(forest:GetX(), forest:GetY())
    equal(a:GetDamageFixValueToUnit(enemy, true), plain + 25, "forest ambush after moving")
    a:SetMoves(a:MaxMoves())
    go(a, q)
    assert(enemy:GetDamage() >= 25 and a:GetDamage() > 0, "ambush hits and still receives retaliation")
    a:SetMadeAttack(false)
    equal(a:GetDamageFixValueToUnit(enemy, true), plain, "refunding an attack must not restore the ambush")
    enemy:Kill()
    rest(a)
    wait()
    a:SetXY(forest:GetX(), forest:GetY())   -- he advances out of the woods if his attack clears the tile
    local other = put(BARB, "INFANTRY", q)
    equal(a:GetDamageFixValueToUnit(other, true), plain + 25, "ambush resets next turn")
    a:SetXY(c:GetX(), c:GetY())
    equal(a:GetDamageFixValueToUnit(other, true), plain, "no ambush after leaving woods")
    say("arminius: terrain, hills and attack origin respected, ambush once per turn")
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

function test.fritigern()
    local city, p = rivalCity(5)
    local farm
    for i = 0, 5 do if not at(p, i):IsWater() then farm = at(p, i); break end end
    farm:SetOwner(RIVAL, city:GetID(), true, true)
    farm:SetImprovementType(id.IMPROVEMENT_FARM)
    local f = king("FRITIGERN", farm)
    local moves, gold = f:MovesLeft(), hero:GetGold()
    f:SetDamage(90)
    f:PushMission(MissionTypes.MISSION_PILLAGE)
    assert(farm:IsImprovementPillaged(), "farm intact")
    equal(f:MovesLeft(), moves, "free pillage")
    equal(90 - f:GetDamage(), GameDefines.PILLAGE_HEAL_AMOUNT + 20, "improvement healing")
    local loot = hero:GetGold() - gold
    local healed = 90 - f:GetDamage()
    -- The roll uses the unit ID and plot seed. Repeat it in the same turn without the ability.
    farm:SetImprovementPillaged(false)
    f:SetHasPromotion(id.PROMOTION_KING_FRITIGERN, false)
    f:SetMoves(f:MaxMoves()); f:SetDamage(90)
    gold = hero:GetGold()
    f:PushMission(MissionTypes.MISSION_PILLAGE)
    assert(farm:IsImprovementPillaged(), "control pillage failed")
    equal(90 - f:GetDamage(), GameDefines.PILLAGE_HEAL_AMOUNT, "healing after removing the ability")
    equal(loot, 2 * (hero:GetGold() - gold), "doubled gold for the same improvement")
    say("fritigern: %d gold and %d HP without spending movement", loot, healed)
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
    equal(r:GetMaxHitPoints(), 200, "maximum HP"); equal(r:CityAttackModifier(), 0, "own bonus against cities"); equal(r:GetExtraCombatPercent(), 25, "Combat Strength of a king at sea")
    sea:SetOwner(RIVAL, city:GetID(), true, true)
    sea:SetImprovementType(id.IMPROVEMENT_FISHING_BOATS)
    r:SetDamage(120)
    local gold = hero:GetGold()
    r:PushMission(MissionTypes.MISSION_PILLAGE)
    local leftAfterRaid = improved(p)
    equal(leftAfterRaid, farms - 2, "one fishing boat and exactly two extra improvements")
    equal(120 - r:GetDamage(), 3 * GameDefines.PILLAGE_HEAL_AMOUNT, "healing per improvement")
    assert(hero:GetGold() > gold, "no gold for the raid")
    say("rollo: pillaged one fishing boat and two extra plots for %d HP", 120 - r:GetDamage())
    for _, q in ipairs(around(p, 3)) do
        if q:GetOwner() == RIVAL and q:IsImprovementPillaged() then q:SetImprovementPillaged(false) end
    end
    sea:SetImprovementType(-1)
    r:SetBaseCombatStrength(9)                          -- at full strength the first attack takes a new city, and with less he falls
    local left, gone, rounds = farms, 0, 0
    while left > 0 and rounds < 4 do
        rounds = rounds + 1
        city:SetDamage(0)
        r:SetDamage(120); r:SetMoves(r:MaxMoves()); r:SetMadeAttack(false)
        local gold = hero:GetGold()
        go(r, p)
        assert(not (r:IsDead() or r:IsDelayedDeath()), "he fell in attack " .. rounds)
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
    -- A killing blow still raids the old city's improvements before ownership changes.
    local restored = {}
    for _, q in ipairs(around(p, 3)) do
        if q:GetOwner() == RIVAL and q:IsImprovementPillaged() then
            q:SetImprovementPillaged(false)
            restored[#restored + 1] = q
        end
    end
    city:SetDamage(city:GetMaxHitPoints() - 1)
    r:SetBaseCombatStrength(100); r:SetDamage(0); r:SetMoves(r:MaxMoves()); r:SetMadeAttack(false)
    go(r, p)
    equal(p:GetPlotCity():GetOwner(), HERO, "capturing attack")
    local razed = 0
    for _, q in ipairs(restored) do if q:IsImprovementPillaged() then razed = razed + 1 end end
    equal(razed, 2, "extra pillage on capture")
    say("rollo: two additional plots on capturing blow")
    r:Kill()
end

function test.genseric()
    local city, p, sea = rivalCity(7)
    local g = king("GENSERIC", sea)
    equal(g:GetMaxHitPoints(), 200, "maximum HP"); equal(g:CityAttackModifier(), 0, "own bonus against cities"); equal(g:GetExtraCombatPercent(), 25, "Combat Strength of a king at sea")
    g:SetBaseCombatStrength(6)
    go(g, p)
    equal(p:GetPlotCity():GetOwner(), RIVAL, "owner after the first attack")
    local damage = city:GetDamage()
    assert(damage > 0 and city:IsResistance(), "no siege on hit")
    equal(city:GetResistanceTurns(), 2, "siege duration")
    city:SetDamage(0)
    equal(city:GetDamage(), damage, "no healing under siege")
    g:SetDamage(0); g:SetMoves(g:MaxMoves()); g:SetMadeAttack(false)
    go(g, p)
    equal(city:GetResistanceTurns(), 2, "refresh without stacking")
    local function place(owner, kind, distance)
        for _, q in ipairs(around(p, distance)) do
            if not q:IsWater() and not q:IsMountain() and not q:IsImpassable() and not q:IsCity()
                and q:GetNumUnits() == 0 and Map.PlotDistance(p:GetX(), p:GetY(), q:GetX(), q:GetY()) == distance
                and (q:GetOwner() == -1 or q:GetOwner() == owner or q:GetOwner() == RIVAL) then
                return put(owner, kind, q)
            end
        end
        error("no plot at range " .. distance)
    end
    local near, far = place(RIVAL, "SWORDSMAN", 5), place(RIVAL, "SWORDSMAN", 6)
    local friend, civilian = place(HERO, "SWORDSMAN", 4), place(RIVAL, "WORKER", 3)
    local weak = place(RIVAL, "SWORDSMAN", 4)
    hurt(weak, 29)
    local weakID = weak:GetID()
    -- A different unit captures the city for the same player.
    city:SetDamage(city:GetMaxHitPoints() - 1)
    local army = place(HERO, "SWORDSMAN", 1)
    army:SetBaseCombatStrength(100)
    go(army, p)
    local now = p:GetPlotCity()
    equal(now and now:GetOwner(), HERO, "owner of the captured city")
    equal(near:GetDamage(), 30, "old owner's military at the boundary")
    equal(far:GetDamage(), 0, "outside radius")
    equal(friend:GetDamage(), 0, "friendly unit")
    equal(civilian:GetDamage(), 0, "civilian")
    weak = rival:GetUnitByID(weakID)
    assert(not weak or weak:IsDead() or weak:IsDelayedDeath(), "lethal damage on capture")
    assert(now:GetPopulation() > 1, "the old population transfer still ran")
    say("genseric: two-turn resistance, no healing, capture by another unit, damage only within five")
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
    a = assert(a:UpgradeTo(id.UNIT_LONGSWORDSMAN, true), "upgrade during burh cooldown")
    assert(has(a, "KING_BURH_COOLDOWN"), "upgrade cleared the burh cooldown")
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
    -- Half of what a real shot does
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
    assert(share > 35 and share < 66, "a shot on the move should do about half the damage")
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
        -- He pays what the unit he fights as would pay, and keeps the Moves he had
        local same = put(HERO, GameInfo.UnitClasses[row.LineUnitClassType].DefaultUnit:gsub("^UNIT_", ""), ship and sea or c)
        local price, usual, moves = old:UpgradePrice(id[kind]), same:UpgradePrice(id[kind]), old:MaxMoves()
        same:Kill()
        equal(price, usual, "price of the first upgrade of " .. who)
        local new = assert(old:UpgradeTo(id[kind], true), who .. " cannot be upgraded")
        equal(new:MaxMoves(), math.max(moves, (GameInfo.Units[kind].Moves + (who == "FRITIGERN" and 1 or 0)) * MOVE), "Moves of the upgraded " .. who)
        equal(name(new), (kind:gsub("^UNIT_", "")), "new kind of " .. who)
        assert(has(new, ship and "BARBARIAN_SEA_KING" or "BARBARIAN_KING") and new:GetExtraCombatPercent() == (ship and 25 or who == "MODU" and 80 or 50) and has(new, "KING_" .. who), who .. " lost a promotion")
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

-- An upgraded king goes by his own name, as other units with a name of their own do: the name first, then what he fights as
function test.names()
    local c = meadow()
    local _, _, sea = rivalCity(3)
    local function named(unit, own, what)
        equal(unit:HasName(), own ~= "", what .. " has a name of his own")
        equal(unit:GetNameNoDesc(), own, "name of " .. what)
        equal(unit:GetNameKey(), GameInfo.Units[unit:GetUnitType()].Description, "what " .. what .. " fights as")
    end
    local count = 0
    for row in GameInfo.BarbarianKings() do
        local who = row.Type:gsub("BARBARIAN_KING_", "")
        local key = GameInfo.Units[row.UnitType].Description
        local unit = king(who, GameInfo.Units[row.UnitType].Domain == "DOMAIN_SEA" and sea or c)
        named(unit, "", who)
        for turn = 1, 2 do
            local next = GameInfo.Unit_ClassUpgrades{UnitType = GameInfo.Units[unit:GetUnitType()].Type}().UnitClassType
            unit = assert(unit:UpgradeTo(id[GameInfo.UnitClasses[next].DefaultUnit], true), who .. " cannot be upgraded")
            named(unit, key, who .. " after upgrade " .. turn)
            if who == "ALFRED" and turn == 1 then       -- the name that the player gives him wins, also after the next upgrade
                unit:SetName("Bob"); key = "Bob"
                named(unit, key, "the renamed Alfred")
            end
        end
        if who == "ALFRED" then
            unit:SetName("")
            named(unit, GameInfo.Units[row.UnitType].Description, "Alfred without the given name")
        end
        count = count + 1
        unit:Kill()
    end
    equal(count, 8, "kings")
    for promotion in GameInfo.UnitPromotions() do       -- his pupils stay what they are
        if promotion.Type:match("^PROMOTION_KING_THEODORIC_") then
            local unit = put(HERO, "LONGSWORDSMAN", c)
            unit:SetHasPromotion(promotion.ID, true)
            named(unit, "", "a unit with " .. promotion.Type)
            unit:Kill()
        end
    end
    say("names: eight kings keep theirs through two upgrades, a given name wins, and tactics name nobody")
end

-- From Musketman on their line has support fire, a free shot before a melee attack. The shots that Alfred, and Theodoric with Archery,
-- are ordered to fire are ordinary ranged attacks all the same: one per turn, at full strength, also at cities
function test.gunpowder()
    for r in GameInfo.Resources() do hero:ChangeNumResourceTotal(r.ID, 100) end     -- without iron and the like he would be weaker
    local city, p = rivalCity(5)
    local beside
    for i = 0, 5 do if not at(p, i):IsWater() then beside = at(p, i); break end end
    local c = meadow()
    local q                                             -- another tile for each fight, because the dead stay until the next update
    local function ready(unit) unit:SetDamage(0); unit:SetMoves(unit:MaxMoves()); unit:SetMadeAttack(false) end
    -- An enemy with 1 HP left dies from the free shot before he can strike back
    local function charge(unit, free, what)
        unit:SetXY(c:GetX(), c:GetY()); ready(unit)
        local foe = put(BARB, "INFANTRY", q)
        hurt(foe, 1)
        go(unit, q)
        assert(foe:IsDead() or foe:IsDelayedDeath(), what .. " did not kill the wounded enemy")
        equal(unit:GetDamage() == 0, free, "free shot before the melee attack of " .. what)
    end
    for _, who in ipairs({"ALFRED", "THEODORIC"}) do
        local a = king(who, c)
        if who == "THEODORIC" then a:SetHasPromotion(id.PROMOTION_KING_THEODORIC_ARCHERY, true) end
        for i, kind in ipairs({"LONGSWORDSMAN", "MUSKETMAN", "GREAT_WAR_INFANTRY", "INFANTRY", "MECHANIZED_INFANTRY"}) do
            local what = who .. " as " .. kind
            q = at(c, i)
            a = assert(a:UpgradeTo(id["UNIT_" .. kind], true), "no upgrade: " .. what)
            a:SetXY(c:GetX(), c:GetY()); ready(a)
            equal(a:IsRangedSupportFire(), kind ~= "LONGSWORDSMAN", "support fire of " .. what)
            local foe = put(BARB, "MECHANIZED_INFANTRY", q)
            equal(a:GetMaxRangedCombatStrength(nil, nil, true, true), a:GetBaseCombatStrength() * 150, "ranged strength of " .. what)
            a:PushMission(MissionTypes.MISSION_RANGE_ATTACK, q:GetX(), q:GetY())
            local shot = foe:GetDamage()
            assert(shot > 0 and a:GetDamage() == 0, "the shot of " .. what)
            assert(a:MovesLeft() == 0 and a:IsOutOfAttacks() and not a:CanRangeStrikeAt(q:GetX(), q:GetY()), "a second shot of " .. what)
            a:PushMission(MissionTypes.MISSION_RANGE_ATTACK, q:GetX(), q:GetY())
            equal(foe:GetDamage(), shot, "damage after a second order to " .. what)
            foe:Kill()
            clear({beside})
            a:SetXY(beside:GetX(), beside:GetY()); ready(a)
            city:SetDamage(0)
            assert(a:CanRangeStrikeAt(p:GetX(), p:GetY()), what .. " should reach the city")
            a:PushMission(MissionTypes.MISSION_RANGE_ATTACK, p:GetX(), p:GetY())
            assert(city:GetDamage() > 0, "no damage to the city by " .. what)
            assert(a:MovesLeft() == 0 and a:IsOutOfAttacks(), "a second shot at the city by " .. what)
            charge(a, kind ~= "LONGSWORDSMAN", what)
        end
        a:Kill()
        wait()
        clear(around(c, 2))
    end
    -- Everybody else with support fire has nothing but the free shot, at half strength
    local m = put(HERO, "MUSKETMAN", c)
    ready(m)
    assert(m:IsRangedSupportFire() and m:Range() == 0 and not m:CanRangeStrikeAt(q:GetX(), q:GetY()), "a Musketman cannot be ordered to shoot")
    equal(m:GetMaxRangedCombatStrength(nil, nil, true, true), 1700, "support fire of a Musketman")
    charge(m, true, "a Musketman")
    m:Kill()
    say("gunpowder: one full shot per turn, also at cities, and the free shot before a melee attack")
end

-- Nobody but his owner gets rid of a king: not a script that removes new units while he is upgraded, and not an empty treasury
function test.keep()
    local c, removing = meadow(), false
    local replacement, prekill = nil, 0
    GameEvents.UnitPrekill.Add(function(who, unit)
        if removing and who == HERO and unit == replacement then prekill = prekill + 1 end
    end)
    GameEvents.UnitCreated.Add(function(who, unit)
        if removing and who == HERO then
            replacement = unit
            hero:GetUnitByID(unit):Kill(true)
        end
    end)
    local function upgrade(unit)
        removing = true
        local new = assert(unit:UpgradeTo(id.UNIT_LONGSWORDSMAN, true), "no upgrade")
        removing = false
        return new
    end
    assert(upgrade(put(HERO, "SWORDSMAN", at(c, 0))):IsDelayedDeath(), "the script should have removed an ordinary unit")
    equal(prekill, 1, "ordinary replacement prekill callbacks")
    local new = upgrade(king("THEODORIC", c))
    equal(prekill, 1, "protected upgrades must not fire UnitPrekill on the replacement")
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
local ORDER = {"vercingetorix", "fritigern", "theodoric", "arminius", "rollo", "genseric", "modu", "upgrades", "gunpowder", "alfred", "keep", "names"}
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
