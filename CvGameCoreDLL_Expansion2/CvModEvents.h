#pragma once

#ifndef CIV5_MOD_EVENTS_H
#define CIV5_MOD_EVENTS_H

#include "CvEnums.h"

#include <string>
#include <vector>

class CvPlayer;
class CvCity;

namespace ModEvents
{
	struct DoneEntry
	{
		std::string sType;
		int iChoice;
		int iTurn;
		bool bSuccess;

		DoneEntry()
			: iChoice(0)
			, iTurn(0)
			, bSuccess(false)
		{
		}
	};

	void ResetCache();

	void OnPlayerTurn(CvPlayer& kPlayer);
	void OnCityTurn(CvCity& kCity);
	void OnUnitKilled(PlayerTypes eKiller, PlayerTypes eKilled);
	void OnCityFounded(CvPlayer& kPlayer, CvCity& kCity);
	void OnCityCaptured(CvPlayer& kPlayer, CvCity& kCity, PlayerTypes eOldOwner);
	void OnCityDestroyed(CvPlayer& kPlayer, int iCityID);
	void OnWarStateChanged(TeamTypes eTeamA, TeamTypes eTeamB, bool bWar);

	bool CheckPlayer(CvPlayer& kPlayer);
	bool CheckCity(CvCity& kCity);

	std::vector<DoneEntry> GetDone(CvPlayer& kPlayer);
	std::vector<DoneEntry> GetCityDone(CvPlayer& kPlayer, int iCityID);
	bool IsDone(CvPlayer& kPlayer, const char* szType);
	bool IsCityDone(CvPlayer& kPlayer, int iCityID, const char* szType);

	std::vector<std::string> GetQueue(CvPlayer& kPlayer);
	std::vector<std::string> GetCityQueue(CvCity& kCity);

	bool IsChoiceValid(CvPlayer& kPlayer, const char* szType, int iChoice);
	bool IsCityChoiceValid(CvCity& kCity, const char* szType, int iChoice);

	int PreviewChoice(CvPlayer& kPlayer, const char* szType, int iChoice);
	int PreviewCityChoice(CvCity& kCity, const char* szType, int iChoice);

	bool ChooseChoice(CvPlayer& kPlayer, const char* szType, int iChoice);
	bool ChooseCityChoice(CvCity& kCity, const char* szType, int iChoice);

	void ResetState(CvPlayer& kPlayer);

	int GetCounter(CvPlayer& kPlayer, const char* szKey);
	bool GetFlag(CvPlayer& kPlayer, const char* szKey);
}

#endif
