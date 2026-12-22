#pragma once

#ifndef CIV5_PLAYER_CHRONICLE_H
#define CIV5_PLAYER_CHRONICLE_H

#include "CvEnums.h"

#include <string>
#include <vector>
#include <map>

class CvPlayer;
class CvCity;
class CvUnit;

namespace PlayerChronicle
{
	struct TierInfo
	{
		int iTierOrder;
		int iPointsRequired;
		std::string sNameKey;
		std::string sHistoryKey;
		int iWeiMax;
		int iHouCap;
		std::string sPolicyType;
		std::map<std::string, int> mValues;
	};

	struct CounterInfo
	{
		std::string sCounterType;
		int iPointsTimes100;
		int iCap;
		int iOverflowPointsTimes100;
		int iSortOrder;
		int iValue;
		std::string sNameKey;
		std::string sUnitKey;
		std::string sArtKey;
		std::string sGlyphKey;
	};

	struct LogEntry
	{
		std::string sKind;
		int iTurn;
		int iTier;
		std::string sA;
		std::string sB;
	};

	struct BreakdownEntry
	{
		std::string sKey;
		int iCount;
		int iPointsTimes100;
	};

	void ResetCache();

	std::vector<TierInfo> GetTiers(CvPlayer& kPlayer, const char* szType);
	std::vector<CounterInfo> GetCounterInfos(CvPlayer& kPlayer, const char* szType);
	bool IsAvailable(CvPlayer& kPlayer, const char* szType);

	double GetPoints(CvPlayer& kPlayer, const char* szType);
	int GetTier(CvPlayer& kPlayer, const char* szType);
	int GetTierValue(CvPlayer& kPlayer, const char* szType, const char* szKey);
	std::vector<BreakdownEntry> GetBreakdown(CvPlayer& kPlayer, const char* szType, const char* szPrefix);

	int GetCounter(CvPlayer& kPlayer, const char* szType, const char* szCounterType);
	int AddCounter(CvPlayer& kPlayer, const char* szType, const char* szCounterType, int iDelta);
	int SetCounter(CvPlayer& kPlayer, const char* szType, const char* szCounterType, int iValue);
	void ResetCounters(CvPlayer& kPlayer, const char* szType);

	bool CheckTierChange(CvPlayer& kPlayer, const char* szType, int& iNewTier);
	void ResetTierNotice(CvPlayer& kPlayer, const char* szType);

	bool RecordAlliance(CvPlayer& kPlayer, const char* szType, int iMinor);
	bool RecordEnfeoffment(CvPlayer& kPlayer, const char* szType, int iSlot);

	std::vector<int> GetAllies(CvPlayer& kPlayer, const char* szType);
	void SetAllies(CvPlayer& kPlayer, const char* szType, const std::vector<int>& vAllies);
	int GetHouMask(CvPlayer& kPlayer, const char* szType);
	void SetHouMask(CvPlayer& kPlayer, const char* szType, int iMask);

	bool GetFlag(CvPlayer& kPlayer, const char* szType, const char* szFlag);
	void SetFlag(CvPlayer& kPlayer, const char* szType, const char* szFlag, bool bValue);

	bool AddLog(CvPlayer& kPlayer, const char* szType, const char* szKind, const char* szA, const char* szB);
	std::vector<LogEntry> GetLog(CvPlayer& kPlayer, const char* szType);

	void SyncLinkedPromotionRankCounter(CvPlayer& kPlayer, const char* szType);

	void OnCityCaptured(CvPlayer& kPlayer, CvCity& kCity, bool bConquest, PlayerTypes eOldOwner);
	void OnBuildingConstructed(CvPlayer& kPlayer, CvCity& kCity, BuildingTypes eBuilding);
	void OnCityFounded(CvPlayer& kPlayer, CvCity& kCity);
	void OnAllianceChanged(CvPlayer& kPlayer, PlayerTypes eMinor, PlayerTypes eOldAlly, PlayerTypes eNewAlly);
	void OnUnitCreated(CvPlayer& kPlayer, CvUnit& kUnit);
	void OnPromotionRankChanged(CvPlayer& kPlayer, CvUnit& kUnit, const char* szLadder, int iOldRank, int iNewRank,
	int iReason, const char* szChronicleType, const char* szChronicleLogKind);
	void OnProjectCompleted(CvPlayer& kPlayer, CvCity& kCity, ProjectTypes eProject);

	bool RunSyncPhase(CvPlayer& kPlayer, const char* szType, const char* szPhase);
	void RunAutoSync(CvPlayer& kPlayer);
}

#endif
