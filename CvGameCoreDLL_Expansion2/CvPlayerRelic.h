#pragma once

#ifndef CIV5_PLAYER_RELIC_H
#define CIV5_PLAYER_RELIC_H

#include "CvEnums.h"

#include <string>
#include <vector>

class CvPlayer;
class CvCity;

namespace PlayerRelic
{
	void ResetCache();

	int GetMask(CvPlayer& kPlayer, const char* szType);
	bool SetMask(CvPlayer& kPlayer, const char* szType, int iMask);
	bool Grant(CvPlayer& kPlayer, const char* szType, const char* szItem);
	bool GrantItem(CvPlayer& kPlayer, const char* szItem);
	int Tidy(CvPlayer& kPlayer, const char* szType);
	bool Has(CvPlayer& kPlayer, const char* szType, const char* szItem);
	bool Clear(CvPlayer& kPlayer, const char* szType, const char* szItem);
	int GetCount(CvPlayer& kPlayer, const char* szType);
	int GetThemeCulture(CvPlayer& kPlayer, const char* szType);

	int EnsureBuilding(CvPlayer& kPlayer, const char* szType, const char* szItem);
	void EnsureBuildings(CvPlayer& kPlayer, const char* szType);
	void OnPlayerTurn(CvPlayer& kPlayer);

	bool CanStore(const CvCity& kCity, BuildingClassTypes eBuildingClass, int iGreatWorkIndex);
	bool CanStoreType(const CvCity& kCity, BuildingClassTypes eBuildingClass, GreatWorkType eGreatWork);
	bool IsRelicBuildingClass(BuildingClassTypes eBuildingClass);

	// Derived effects computed from relic state (no policy carriers).
	int GetHappiness(const CvPlayer& kPlayer);
	int GetGreatPeopleRateModifier(const CvPlayer& kPlayer);
	int GetBuildingClassTourismModifier(const CvPlayer& kPlayer, BuildingClassTypes eBuildingClass);
	int GetCityBuildingYield(const CvCity& kCity, YieldTypes eYield);
}

#endif
