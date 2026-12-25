-- Run after a short human opening on the fixed-seed Germany spec.
local p = Players[Game.GetActivePlayer()]
assert(Game.GetAIAutoPlay() == 0, "autoplay active")
if not p:IsAlive() then
    print("CHECK player eliminated on turn " .. Game.GetGameTurn())
    return
end
assert(p:IsHuman() and p:IsTurnActive(), "lost the human slot")
local city = assert(p:GetCapitalCity(), "no capital")
-- At the next human decision the previous order may already have completed.
local tech = GameInfo.Technologies[p:GetCurrentResearch()]
local known = Teams[p:GetTeam()]:GetTeamTechs():GetNumTechsKnown()
assert(tech or known > 0, "no research")
local production = city:IsProduction() and city:GetProductionNameKey() or "finished"
print("CHECK turn=" .. Game.GetGameTurn() .. " human=true autoplay=0 capital=" .. city:GetName()
    .. " pop=" .. city:GetPopulation() .. " known=" .. known .. " tech=" .. (tech and tech.Type or "finished") .. " production=" .. production
    .. " units=" .. p:GetNumUnits() .. " gold=" .. p:GetGold())
