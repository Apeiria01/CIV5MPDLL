-- Run only in an isolated direct-mode game. Exercise the DLL's treasury and its Lua binding.
local player = assert(Players[0], "expected player 0")
local before = player:GetGold()
player:ChangeGold(17)
assert(player:GetGold() == before + 17, "ChangeGold failed to credit 17 gold")
player:ChangeGold(-17)
assert(player:GetGold() == before, "treasury did not return to the starting balance")
print(string.format("CHECK turn %d, treasury %d -> %d -> %d", Game.GetGameTurn(), before, before + 17, before))
