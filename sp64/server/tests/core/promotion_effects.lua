-- Apply promotion_effects.sql to a test copy of the Super Power database without add-ons.
-- Use the default fixed-seed Tiny map, --setup promotion_effects.lua --check promotion_effects.lua --steps 1.
if GenericTest then
    assert(GenericTest.done, "generic test did not run during the first player turn")
    print("CHECK generic promotions passed")
    return
end
GenericTest = {}
local function runTests()
    local id, hero, rival = GameInfoTypes, Players[0], Players[1]
    local function equal(got, want, msg)
        assert(got == want, msg .. ": " .. tostring(got) .. " (expected " .. tostring(want) .. ")")
    end
    local function at(p, direction, n)
        for _ = 1, n or 1 do p = Map.PlotDirection(p:GetX(), p:GetY(), direction) end
        return p
    end
    local function land()
        for i = 0, Map.GetNumPlots()-1 do
            local p = Map.GetPlotByIndex(i)
            local x, y = p:GetX(), p:GetY()
            local w,h = Map.GetGridSize()
            if x > 5 and y > 2 and x < w-6 and y < h-3 and not p:IsWater() then
                local plots = {}
                for j = 0, Map.GetNumPlots()-1 do
                    local q = Map.GetPlotByIndex(j)
                    local dist = Map.PlotDistance(x, y, q:GetX(), q:GetY())
                    if dist < 5 and q:IsCity() then plots = nil break end
                    if dist <= 3 then
                        if q:IsWater() or q:GetOwner() ~= -1 or q:IsNaturalWonder() then
                            plots = nil
                            break
                        end
                        plots[#plots+1] = q
                    end
                end
                if plots then
                    for _, q in ipairs(plots) do
                        for j = q:GetNumUnits()-1, 0, -1 do q:GetUnit(j):Kill() end
                        q:SetImprovementType(-1)
                        q:SetFeatureType(-1)
                        q:SetResourceType(-1, 0)
                        q:SetPlotType(PlotTypes.PLOT_LAND, false, false)
                        q:SetTerrainType(id.TERRAIN_GRASS, false, false)
                        q:SetWOfRiver(false, FlowDirectionTypes.NO_FLOWDIRECTION)
                        q:SetNWOfRiver(false, FlowDirectionTypes.NO_FLOWDIRECTION)
                        q:SetNEOfRiver(false, FlowDirectionTypes.NO_FLOWDIRECTION)
                    end
                    return p
                end
            end
        end
        error("no suitable land")
    end
    local function put(owner, kind, p)
        local u = assert(owner:InitUnit(assert(id['UNIT_' .. kind]), p:GetX(), p:GetY()), kind)
        assert(u:GetX() == p:GetX() and u:GetY() == p:GetY(), 'failed to place ' .. kind)
        return u
    end
    local function go(u, p)
        u:PushMission(MissionTypes.MISSION_MOVE_TO, p:GetX(), p:GetY())
    end
    local function clear(p)
        for i = p:GetNumUnits()-1, 0, -1 do p:GetUnit(i):Kill() end
    end
    local us, them = Teams[hero:GetTeam()], rival:GetTeam()
    us:Meet(them, true)
    if not us:IsAtWar(them) then us:DeclareWar(them) end
    assert(us:IsAtWar(them), 'no war')
    local center = land()
    local north, south = at(center,0), at(center,3)
    local function kill(class, active, cover, sight)
        local attacker = put(hero, 'INFANTRY', center)
        attacker:SetHasPromotion(id.PROMOTION_SHOCK_1, active)
        local victim = put(rival, class, north)
        victim:SetDamage(victim:GetMaxHitPoints() - 1)
        victim:SetHasPromotion(id.PROMOTION_MARCH, true)
        local moves = attacker:MaxMoves()
        local targetID = victim:GetID()
        go(attacker, north)
        local rem = rival:GetUnitByID(targetID)
        assert(not rem or rem:IsDelayedDeath() or rem:GetDamage() >= rem:GetMaxHitPoints(), "victim survived " .. class)
        equal(attacker:IsHasPromotion(id.PROMOTION_COVER_1), cover, class .. ' cover')
        equal(attacker:IsHasPromotion(id.PROMOTION_MOBILITY), cover, class .. ' mobility')
        equal(attacker:MaxMoves() - moves, cover and GameDefines.MOVE_DENOMINATOR or 0, 'mobility bonus')
        equal(attacker:IsHasPromotion(id.PROMOTION_EXTRA_SIGHT_I), sight, class .. ' sight')
        assert(not attacker:IsHasPromotion(id.PROMOTION_MARCH), 'unrelated enemy promotion copied')
        clear(center); clear(north)
    end
    kill('ROMAN_LEGION', true, true, false)
    kill('SPEARMAN', true, false, true)
    kill('SWORDSMAN', false, false, false)
    print("CHECK standard units: unique replacement rewards, two simultaneous grants and no-grant control")

    local horse = put(hero, 'HORSEMAN', center)
    horse:SetHasPromotion(id.PROMOTION_BLITZ, true)
    north:SetFeatureType(id.FEATURE_FOREST)
    local before = horse:MovesLeft()
    go(horse, north)
    equal(before-horse:MovesLeft(), GameDefines.MOVE_DENOMINATOR, 'flat forest cost')
    horse:Kill()
    north:SetFeatureType(-1)
    center:SetFeatureType(id.FEATURE_FOREST)
    local attacker = put(hero, 'INFANTRY', center)
    attacker:SetHasPromotion(id.PROMOTION_BLITZ, true)
    local function fight(p)
        local defender = put(rival, 'INFANTRY', p)
        defender:SetBaseCombatStrength(170)
        attacker:SetDamage(0)
        attacker:SetMoves(attacker:MaxMoves())
        go(attacker, p)
        local damage = defender:GetDamage()
        defender:Kill()
        return damage
    end
    local first, second = fight(north), fight(south)
    assert(first >= 62 and second > 0 and second < 62, 'forest attacks ' .. first .. ', ' .. second)
    print('CHECK standard units: forest movement, first attack +62, damage ' .. first .. ' then ' .. second)
    attacker:Kill()
    center:SetFeatureType(-1)

    local city = assert(rival:InitCity(center:GetX(), center:GetY()), 'no city')
    clear(center)
    city:SetPopulation(6, true)
    local starter = put(hero, 'SWORDSMAN', north)
    starter:SetBaseCombatStrength(23)  -- survive retaliation without taking the city
    -- Compare the same farm and unit in a single turn to hold the gold roll fixed.
    north:SetImprovementType(id.IMPROVEMENT_FARM)
    local function raid()
        starter:SetMoves(starter:MaxMoves())
        starter:SetDamage(90)
        local gold = hero:GetGold()
        starter:PushMission(MissionTypes.MISSION_PILLAGE)
        assert(north:IsImprovementPillaged(), 'primary farm intact')
        return hero:GetGold()-gold, 90-starter:GetDamage()
    end
    local ordinary = raid()
    starter:SetHasPromotion(id.PROMOTION_MARCH, true)
    north:SetImprovementPillaged(false)
    local gold, healed = raid()
    assert(ordinary > 0, 'zero gold roll')
    equal(gold, 3*ordinary, 'custom gold modifier')
    equal(healed, GameDefines.PILLAGE_HEAL_AMOUNT+7, 'one farm with no secondary targets')
    north:SetImprovementPillaged(false)
    for i = 1, 5 do at(center,i):SetImprovementType(id.IMPROVEMENT_FARM) end
    local function pillaged()
        local count = 0
        for i = 0, 5 do
            if at(center,i):IsImprovementPillaged() then count = count+1 end
        end
        return count
    end
    gold, healed = raid()
    equal(pillaged(), 2, 'one additional farm without recursion')
    equal(healed, 2*(GameDefines.PILLAGE_HEAL_AMOUNT+7), 'healing from both farms')
    starter:SetDamage(0)
    starter:SetMoves(starter:MaxMoves())
    go(starter, center)
    city = assert(center:GetPlotCity())
    equal(city:GetOwner(), 1, 'defender after opening attack')
    equal(pillaged(), 5, 'three additional farms from one city attack')
    print('CHECK standard units: triple gold, +7 HP per farm, 1 extra on pillage, 3 on city attack')
    equal(city:GetResistanceTurns(), 3, 'custom siege duration')
    local hits = city:GetDamage()
    assert(hits > 0 and city:IsResistance(), 'no siege')
    city:SetDamage(hits - 1)
    equal(city:GetDamage(), hits, 'attempted healing during siege')
    local near = put(rival, 'WARRIOR', at(center, 1, 2))
    local far = put(rival, 'WARRIOR', at(center, 1, 3))
    local ally = put(hero, 'WARRIOR', at(center, 4, 2))
    city:SetDamage(city:GetMaxHitPoints()-1)
    local finisher = put(hero, 'INFANTRY', south)
    assert(not finisher:IsHasPromotion(id.PROMOTION_MARCH), 'finisher unexpectedly has March')
    go(finisher, center)
    equal(center:GetPlotCity():GetOwner(), 0, 'second attacker captures')
    equal(near:GetDamage(), 17, 'damage at radius two')
    equal(far:GetDamage(), 0, 'outside radius')
    equal(ally:GetDamage(), 0, 'friendly fire')
    print('CHECK standard units: 3-turn siege, healing blocked, separate capturer, 17 HP only at radius <= 2')

    local tile = at(center, 0, 2)
    local function upgrade(keep)
        local u = put(hero, 'SWORDSMAN', tile)
        u:SetHasPromotion(id.PROMOTION_BLITZ, keep)
        u:SetBaseCombatStrength(77)
        local a = assert(u:UpgradeTo(id.UNIT_LONGSWORDSMAN, true))
        equal(a:GetBaseCombatStrength(), keep and 77 or GameInfo.Units[id.UNIT_LONGSWORDSMAN].Combat, 'first upgrade')
        local b = assert(a:UpgradeTo(id.UNIT_MUSKETMAN, true))
        equal(b:GetBaseCombatStrength(), keep and 77 or GameInfo.Units[id.UNIT_MUSKETMAN].Combat, 'second upgrade')
        b:Kill()
    end
    upgrade(false)
    upgrade(true)
    print('CHECK standard units: two upgrades with and without strength retention')
end
GameEvents.PlayerDoTurn.Add(function(slot)
    if slot ~= 0 or GenericTest.begun then return end
    GenericTest.begun = true
    runTests()
    GenericTest.done = true
end)
