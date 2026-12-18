-- Super Power v11, --spec germany.json --steps 0 --check naval_fort.lua
local player, id = Players[0], GameInfoTypes
local team = Teams[player:GetTeam()]
local option = "GAMEOPTION_SP_NAVAL_FORT"
local dock, ship = id.BUILDING_WOOD_DOCK, id.UNIT_TRIREME
local city = player:InitCity(31, 9)
local coast = player:InitCity(18, 9)
local near, far, outside = Map.GetPlot(32, 10), Map.GetPlot(30, 8), Map.GetPlot(33, 12)
assert(not city:IsCoastal() and coast:IsCoastal(19), "expected the germany.json map")
for distance, plot in ipairs({near, far, outside}) do
    assert(Map.PlotDistance(city:GetX(), city:GetY(), plot:GetX(), plot:GetY()) == distance)
    assert(plot:IsCoastalLand(19) and plot:GetNumUnits() == 0, "need empty coastal fort sites")
end
team:SetHasTech(id.TECH_FISHERY, true, 0, false, false)
team:SetHasTech(id.TECH_SAILING, true, 0, false, false)
player:ChangeNumResourceTotal(id.RESOURCE_MANPOWER, 30)
player:ChangeGold(10000)

-- Complete a real production order through the DLL, without autoplay.
local function finish(c, order, item)
    c:PushOrder(order, item, -1, 0, true, false)
    assert(c:GetOrderQueueLength() == 1, "production order rejected")
    c:PopOrder(0, 1, 0)
end

assert(not Game.IsOption(option), "naval forts should be opt-in")
Game.SetOption(option, true)
assert(not city:CanConstruct(dock), "inland city without a fort")
outside:SetOwner(0, city:GetID(), true, true)
outside:SetImprovementType(id.IMPROVEMENT_FORT)
assert(not city:CanConstruct(dock), "third-ring fort counted")
near:SetImprovementType(id.IMPROVEMENT_FORT)
Game.SetOption(option, false)
assert(not city:CanConstruct(dock) and not city:CanTrain(id.UNIT_NAVAL_MILITIA), "option disabled")
Game.SetOption(option, true)
assert(city:CanConstruct(dock) and not city:CanTrain(ship), "dock prerequisite")
assert(not city:IsCoastal() and not city:CanTrain(id.UNIT_CARGO_SHIP, 0, 1), "unrelated coastal benefits")
finish(city, OrderTypes.ORDER_CONSTRUCT, dock)
assert(city:CanTrain(ship), "first-ring fort")
near:SetImprovementPillaged(true)
assert(not city:CanTrain(ship), "pillaged fort counted")

-- Coastal cities still launch in the city even with a fort next door.
Map.GetPlot(18, 8):SetImprovementType(id.IMPROVEMENT_FORT)
finish(coast, OrderTypes.ORDER_CONSTRUCT, dock)
finish(coast, OrderTypes.ORDER_TRAIN, ship)
assert(coast:Plot():GetNumUnits() == 1 and coast:Plot():GetUnit(0):GetUnitType() == ship, "coastal ship moved")

far:SetImprovementType(id.IMPROVEMENT_FORT)
assert(not city:CanTrain(ship), "unowned fort counted")
far:SetOwner(0, city:GetID(), true, true)
assert(city:CanTrain(ship), "second-ring fort")
local gold = YieldTypes.YIELD_GOLD
local balance = player:GetGold()
city:PushOrder(OrderTypes.ORDER_TRAIN, ship, -1, 0, true, false)
assert(city:GetOrderQueueLength() == 1)
far:SetImprovementPillaged(true)
city:Purchase(ship, -1, -1, gold)
assert(player:GetGold() == balance, "charged for a ship without a port")
if city:GetOrderQueueLength() > 0 then
    city:PopOrder(0, 1, 0)
end
assert(city:Plot():GetNumUnits() == 0 and far:GetNumUnits() == 0, "lost port during production")
far:SetImprovementPillaged(false)
finish(city, OrderTypes.ORDER_TRAIN, ship)
assert(far:GetNumUnits() == 1 and far:GetUnit(0):GetUnitType() == ship, "second-ring launch failed")
assert(far:GetUnit(0):CanMoveThrough(Map.GetPlot(29, 7)), "new ship cannot sail out of port")
near:SetImprovementPillaged(false)
finish(city, OrderTypes.ORDER_TRAIN, ship)
assert(near:GetNumUnits() == 1 and near:GetUnit(0):GetUnitType() == ship, "nearer fort should take priority")

for _, port in ipairs({near, far}) do
    for n = port:GetNumUnits() + 1, port:GetUnitLimit() do
        city:Purchase(ship, -1, -1, gold)
        assert(port:GetNumUnits() == n, "purchase did not use nearest available fort")
    end
end
assert(not city:IsCanPurchase(true, true, ship, -1, -1, gold), "all forts full")
assert(not city:CanTrain(ship) and city:CanTrain(ship, 1), "full forts should preserve queued orders")
assert(city:Plot():GetNumUnits() == 0 and outside:GetNumUnits() == 0, "invalid launch location")
team:SetHasTech(id.TECH_STEAM_POWER, true, 0, false, false)
player:ChangeNumResourceTotal(id.RESOURCE_COAL, 2)
assert(city:CanConstruct(id.BUILDING_SHIPYARD), "shipyard prerequisite")
Game.SetOption(option, false)
assert(not city:CanConstruct(id.BUILDING_SHIPYARD) and not city:CanTrain(ship, 1), "option disabled after construction")
print("CHECK naval forts: range, ownership, pillage, shipyards, production, purchases and capacity")
