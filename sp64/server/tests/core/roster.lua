-- Observe the initialized players, including the minor types missing from the text summary.
local majors, minors, leaders, teams = {}, {}, {}, {}
local seenMajor, seenMinor = {}, {}
for slot = 0, GameDefines.MAX_CIV_PLAYERS - 1 do
    local player = Players[slot]
    if player and player:IsAlive() then
        assert(player:GetStartingPlot(), "unplaced player " .. slot)
        if player:IsMinorCiv() then
            local id = player:GetMinorCivType()
            assert(GameInfo.MinorCivilizations[id] and not seenMinor[id], "missing or duplicate city-state " .. id)
            seenMinor[id] = true
            minors[#minors + 1] = id
        else
            local civ = assert(GameInfo.Civilizations[player:GetCivilizationType()])
            local leader = assert(GameInfo.Leaders[player:GetLeaderType()], "missing leader for " .. civ.Type)
            assert(player:GetPersonalityType() == leader.ID, "wrong personality for " .. civ.Type)
            local matches = false
            for row in GameInfo.Civilization_Leaders({CivilizationType = civ.Type}) do
                if row.LeaderheadType == leader.Type then matches = true end
            end
            assert(matches, "wrong leader for " .. civ.Type)
            assert(not seenMajor[civ.ID], "duplicate civilization " .. civ.Type)
            seenMajor[civ.ID] = true
            majors[slot + 1] = civ.Type
            leaders[slot + 1] = leader.Type
            teams[slot + 1] = player:GetTeam()
        end
    end
end
print("CHECK majors=" .. table.concat(majors, ","))
print("CHECK leaders=" .. table.concat(leaders, ","))
print("CHECK teams=" .. table.concat(teams, ","))
print("CHECK minors=" .. table.concat(minors, ","))
