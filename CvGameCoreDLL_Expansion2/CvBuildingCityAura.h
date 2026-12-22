#pragma once

#ifndef CIV5_BUILDING_CITY_AURA_H
#define CIV5_BUILDING_CITY_AURA_H

#include "CvEnums.h"

#include <string>
#include <utility>
#include <vector>

class CvCity;
class CvPlayer;

namespace BuildingCityAura
{
	struct Claim
	{
		std::string sTargetKind;
		int iSourceCity;
		int iSourceX;
		int iSourceY;
		int iTargetPlayer;
		int iTargetCity;
		int iMinor;
		int iDist;
		int iRank;
		int iCount;
		int iCap;
		int iPop;
		int iUnits;
		std::vector<int> vCandidateSources;
	};

	struct ClaimSet
	{
		std::vector<Claim> vClaims;
	};

	struct Yields
	{
		int iCulture;
		int iFood;
		int iProduction;
		int iScience;
		int iGold;
		int iCityStateClaims;
		int iPuppetClaims;
		int iPuppetPop;

		Yields()
			: iCulture(0), iFood(0), iProduction(0), iScience(0), iGold(0)
			, iCityStateClaims(0), iPuppetClaims(0), iPuppetPop(0)
		{
		}
	};

	void ResetCache();

	int GetRange(const CvPlayer& kPlayer, const char* szType);
	const char* GetRelationTier(const CvPlayer& kMajor, PlayerTypes eMinor, const char* szTierSet);

	ClaimSet GetClaims(const CvPlayer& kPlayer, const char* szType);
	Yields GetYields(const CvPlayer& kPlayer, const char* szType, int iCityID);

	int GetUpkeep(const CvPlayer& kPlayer, const char* szType);
	int GetCityUpkeep(const CvPlayer& kPlayer, const char* szType, int iCityID);
	std::vector<std::pair<std::string, int>> GetBuildingExtraHelp(const CvPlayer& kPlayer, const char* szBuildingType, int iCityID);
	int GetDefenseForCity(const CvCity& kCity);
	// Lua-facing display value: internal city-defense points / 100.
	int GetGuardTotal(const CvPlayer& kPlayer, const char* szType, int iTargetOwner, int iTargetCityID,
		int* piBase = nullptr, int* piExtra = nullptr);

	void RefreshDefense(CvPlayer& kProvider, const char* szType);
	void RefreshAllDefense(CvPlayer& kProvider);
	bool GrantCityYields(CvPlayer& kPlayer, const char* szType, int iCityID);

	bool CanConstruct(const CvCity& kCity, BuildingTypes eBuilding);
	void OnCityAcquired(CvCity& kCity, PlayerTypes eOldOwner);
	void OnCityPuppetChanged(CvCity& kCity);
	void OnCityCompletion(CvPlayer& kPlayer, int iCityID);
	void OnPlayerTurn(CvPlayer& kPlayer);
}

#endif
