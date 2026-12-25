-- Optional direct-host setup. Run once before the player script, after game creation.
-- Load the gameplay portion of SPInit in a separate Lua 5.1 environment. The
-- engine's GameEvents dispatcher and game objects are shared with the host.
-- No UI, UI events, map-generation overrides or synthetic startup events.
assert(not SPHeadlessRulesLoaded, "SP rules already loaded")
local root = assert(os.getenv("USERPROFILE")) ..
    "/Documents/My Games/Sid Meier's Civilization 5/MODS/" ..
    "(2) Super Power - Pillars of Sovereignty (v 11)/Gameplay/Lua/"
local modules = {
    "Utility/UtilityFunctions",
    "AI/NewHandicap",
    "Combat/NewCombatRules", "Combat/NewUnitsRules",
    "Combat/NewBattleCustomDamage", "Combat/NewCombatEffects_SP10",
    "Economy/NewBuildingEffects", "Economy/NewCityRule", "Economy/NewPolicyEffects",
    "Economy/NewReligionRule", "Economy/NewTraitEffects", "Economy/NewBuildingRule",
    "Misc/TerrainTransform",
    "CSD/NewCityStateDiplomaticRule",
}
local env = setmetatable({}, { __index = _G })
env._G = env
-- Meritocracy displays a floating reward after granting science and culture.
-- Keep these display-only fallbacks inside the SP fixture.
env.Vector2 = Vector2 or function(x, y) return {x = x, y = y} end
env.ToHexFromGrid = ToHexFromGrid or function(v) return env.Vector2(v.x - math.floor(v.y / 2), v.y) end
env.HexToWorld = HexToWorld or function(hex) return hex end
local function noDisplay() end
env.Events = setmetatable({AddPopupTextEvent = noDisplay, GameplayFX = noDisplay}, {__index = Events or {}})
-- The DLL exposes CvPreGame::GetGameOption as Game.GetCustomOption.
env.PreGame = PreGame or { GetGameOption = Game.GetCustomOption }
local function loadRule(relative)
    local path = root .. relative .. ".lua"
    local f = assert(io.open(path, "rb"))
    local source = assert(f:read("*a"))
    f:close()
    local run = assert(loadstring(source:gsub("^\239\187\191", ""), "@" .. path))
    setfenv(run, env)()
    return {path}
end
local hostInclude = include
env.include = setfenv(function(name)
    local key = name:gsub("%.lua$", "")
    if key == "UtilityFunctions" or key == "PlotIterators" then
        return loadRule("Utility/" .. key)
    end
    local result = hostInclude(name)
    assert(result and result[1], "Cannot include " .. name)
    return result
end, env)

local function counts()
    local result = {}
    for name, event in pairs(GameEvents) do result[name] = event.Count() end
    return result
end
local initial = counts()
for _, name in ipairs(modules) do loadRule(name) end
local changes, total = {}, 0
for name, n in pairs(counts()) do
    local added = n - (initial[name] or 0)
    if added > 0 then
        changes[#changes + 1] = name .. "=" .. added
        total = total + added
    end
end
table.sort(changes)
assert(total > 0, "No SP GameEvents listeners registered")
SPHeadlessRulesLoaded = true
print("CHECK SP v11 modules=" .. #modules .. " callbacks=" .. total ..
      " events=" .. #changes .. " " .. table.concat(changes, " "))
