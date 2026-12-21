#pragma once

#ifndef CIV5_PROMOTION_RANK_H
#define CIV5_PROMOTION_RANK_H

class CvUnit;
class CvPlayer;
class CvCombatInfo;

namespace PromotionRank
{
	enum Reason
	{
		REASON_POINTS = 0,
		REASON_PURCHASE = 1,
		REASON_CONVERSION = 2,
		REASON_GRANT = 3,
		REASON_BIRTH = 4,
		REASON_MIGRATION = 5,
		REASON_UPGRADE = 6,
		REASON_REVOKE = 7
	};

	void ResetCache();

	int GetPoints(CvUnit& kUnit, const char* szLadder);
	int GetRank(CvUnit& kUnit, const char* szLadder);
	int GetNextPoints(CvUnit& kUnit, const char* szLadder);
	int GetPurchaseCost(CvUnit& kUnit, const char* szLadder, int iRank);
	int GetGateRequired(CvUnit& kUnit, const char* szLadder, int iRank);
	bool CanBuyRank(CvUnit& kUnit, const char* szLadder, int iRank);
	bool BuyRank(CvUnit& kUnit, const char* szLadder, int iRank);
	bool CanConvertRank(CvUnit& kUnit, const char* szLadderFrom, const char* szLadderTo);
	bool ConvertRank(CvUnit& kUnit, const char* szLadderFrom, const char* szLadderTo);
	bool GrantRank(CvUnit& kUnit, const char* szLadder, int iRank, int iReason = REASON_GRANT);
	bool RevokeRank(CvUnit& kUnit, const char* szLadder, int iRank, int iReason = REASON_REVOKE);
	void AddPoints(CvUnit& kUnit, const char* szLadder, int iPoints, int iReason);

	int GetCounter(CvPlayer& kPlayer, const char* szCounter);
	void SetCounter(CvPlayer& kPlayer, const char* szCounter, int iValue);
	void ChangeCounter(CvPlayer& kPlayer, const char* szCounter, int iDelta);
	int GetGatePoints(CvPlayer& kPlayer, const char* szLadder);
	int GetMaxCount(CvPlayer& kPlayer, const char* szLadder, int iRank);
	int CountUnitsAtRank(CvPlayer& kPlayer, const char* szLadder, int iRank);

	void OnUnitCreated(CvUnit& kUnit);
	void OnUnitUpgraded(CvUnit& kOldUnit, CvUnit& kNewUnit);
	void RefreshRankPromotions(CvUnit& kUnit);
	void OnBattleResolved(const CvCombatInfo& kInfo, bool bAttackerDead, bool bDefenderDead);
	void OnCityCaptured(CvUnit& kUnit, int iX, int iY);

	const char* GetLadderTypeByID(int iLadderID);
}

#endif
