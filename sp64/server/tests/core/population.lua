-- Check that growth in the capital updates the owning player's total in the same turn.
local player = assert(Players[0], "expected player 0")
local city = assert(player:GetCapitalCity(), "player 0 needs a capital")
local population = city:GetPopulation()
local total = player:GetTotalPopulation()

city:ChangePopulation(1, true)
assert(city:GetPopulation() == population + 1, "capital did not grow")
assert(player:GetTotalPopulation() == total + 1, "player total did not reflect growth")

city:ChangePopulation(-1, true)
assert(city:GetPopulation() == population, "capital population was not restored")
assert(player:GetTotalPopulation() == total, "player total was not restored")
print(string.format("CHECK capital population %d -> %d -> %d, player total restored", population, population + 1, population))
