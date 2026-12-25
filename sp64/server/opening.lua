-- Example deterministic opening policy. Only reads the same observations and
-- candidate orders an external player would get. Prefer unexplored frontiers.
local visited = {}
local priorities = {
    TECH_AGRICULTURE = 80, TECH_ANIMAL_HUSBANDRY = 70, TECH_MASONRY = 60,
    POLICY_BRANCH_TRADITION = 50, BUILDING_MONUMENT = 50, BUILDING_GRANARY = 40,
    UNIT_SCOUT = 30, BUILDING_SHRINE = 20, BUILDING_LIBRARY = 25, BUILDING_BARRACKS = 12,
    BUILD_MINE = 5, BUILD_PLANTATION = 8, BUILD_QUARRY = 8, BUILD_PASTURE = 8, BUILD_CAMP = 8,
}
local base = {found = 1000, free_tech = 900, promote = 890, pantheon = 880, research = 800, branch = 600, policy = 700,
              bombard = 490, shoot = 480, attack = 400,
              construct = 500, train = 490, build = 300, move = 100, skip = 0, ["end"] = -1}

return function(s, options)
    local units, defenders = {}, 0
    for _, u in ipairs(s.units) do
        units[u.id] = u
        if u.combat > 0 and u.type ~= "UNIT_SCOUT" then defenders = defenders + 1 end
        visited[u.x .. "," .. u.y] = true
    end
    local best, score = nil, -math.huge
    for i, opt in ipairs(options) do
        local n = base[opt.kind] + (priorities[opt.type] or 0)
        if opt.kind == "attack" and units[opt.id].damage > 50 then
            n = -10
        elseif opt.kind == "move" then
            local u = units[opt.id]
            if u.damage > 30 or (u.type == "UNIT_WORKER" and not opt.canImprove) then n = -5 end
            if u.combat > 0 and u.type ~= "UNIT_SCOUT" and s.turn > 6 and #s.cities > 0 then
                local home = s.cities[1 + (u.id % #s.cities)]
                local function distance(x, y) return (home.x - x)^2 + (home.y - y)^2 end
                if distance(opt.x, opt.y) >= distance(u.x, u.y) then n = -5 end
            end
            if n > 0 then
                n = n + 10 * opt.fog
                if visited[opt.x .. "," .. opt.y] then n = n - 40 end
                if u.type == "UNIT_SETTLER" then
                    local nearest = math.huge
                    for _, c in ipairs(s.cities) do
                        nearest = math.min(nearest, (c.x - opt.x)^2 + (c.y - opt.y)^2)
                    end
                    n = n + math.min(nearest * 4, 80)
                end
            end
        elseif opt.kind == "train" and (opt.type == "UNIT_WARRIOR" or opt.type == "UNIT_ARCHER"
                or opt.type == "UNIT_SPEARMAN" or opt.type == "UNIT_SWORDSMAN") then
            if defenders < 2 * #s.cities then n = n + 26 end
        elseif opt.type == "UNIT_SCOUT" or opt.type == "UNIT_SETTLER" then
            if opt.type == "UNIT_SETTLER" and s.happiness > 4 and #s.cities < 3 then n = n + 22 end
            if opt.type == "UNIT_SETTLER" and #s.cities >= 3 then n = n - 80 end
            for _, u in ipairs(s.units) do
                if u.type == opt.type then n = n - 50 end
            end
        end
        if n > score then best, score = i, n end
    end
    return best
end
