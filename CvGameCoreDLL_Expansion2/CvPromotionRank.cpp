#include "CvGameCoreDLLPCH.h"
#include "CvPromotionRank.h"
#include "CvUnit.h"
#include "CvPlayer.h"
#include "CvPlayerAI.h"
#include "CvGlobals.h"
#include "CvInfos.h"
#include "CvPromotionClasses.h"
#include "CvMap.h"
#include "CvPlot.h"
#include "CvCity.h"
#include "CvStructs.h"
#include "CvTreasury.h"
#include "CustomMods.h"
#include "CvPlayerChronicle.h"

#include <map>
#include <vector>
#include <string>
#include <algorithm>

namespace
{
	struct RankCap
	{
		int iGatePointsMin;
		int iMaxCount;
	};

	struct RankRow
	{
		int iRankOrder;
		PromotionTypes ePromotion;
		int iPointsRequired;
		int iPurchaseCost;
		int iGatePointsRequired;
		std::vector<RankCap> vCaps;
	};

	struct LadderDef
	{
		int iID;
		std::string sType;
		std::string sCivType;
		std::string sExclusiveGroup;
		std::string sGatePointsType;
		std::string sLegacyPointsKey;
		std::string sLegacyRankKey;
		bool bBlockPointsUntilRanked;
		bool bBlockPurchaseIfOtherRank;
		bool bCombatOnly;
		std::vector<RankRow> vRanks;
	};

	struct ConversionDef
	{
		int iSourceLadder;
		int iSourceRank;
		int iTargetLadder;
		int iTargetRank;
	};

	struct BirthDef
	{
		UnitTypes eUnit;
		int iLadder;
		int iRank;
	};

	struct RuleDef
	{
		std::string sType;
		int iLadder;
		std::string sCivType;
		std::string sEventType;
		std::string sRole;
		std::string sTarget;
		std::string sCounterType;
		int iBasePoints;
		int iDivisor;
		int iInputCap;
		int iCapPerEvent;
		LuaFormulaTypes eFormula;
		bool bEnabled;
	};

	struct Cache
	{
		bool bLoaded;
		std::vector<LadderDef> vLadders;
		std::vector<ConversionDef> vConversions;
		std::vector<BirthDef> vBirths;
		std::vector<RuleDef> vRules;
		std::map<std::string, int> mLadderByType;

		Cache() : bLoaded(false) {}
	};

	Cache g_cache;

	static std::string GetTextOrEmpty(Database::Results& kResults, const char* szColumn)
	{
		const char* szText = kResults.GetText(szColumn);
		return szText ? std::string(szText) : std::string();
	}

	static void EnsureCache();
	static int GetRankRaw(const CvUnit& kUnit, const LadderDef& kLadder);
	static void GrantPromotionsToRank(CvUnit& kUnit, const LadderDef& kLadder, int iRank, int iReason, bool bFireEvent);
	static void EnsureUnitMigrated(CvUnit& kUnit);
	static void LoadUnitState(CvUnit& kUnit, std::map<std::string, int>& kPoints);
	static void SetUnitState(CvUnit& kUnit, const std::map<std::string, int>& kPoints);

	static const LadderDef* FindLadder(const char* szLadder)
	{
		if (!szLadder)
		{
			return nullptr;
		}
		std::map<std::string, int>::const_iterator it = g_cache.mLadderByType.find(szLadder);
		if (it == g_cache.mLadderByType.end())
		{
			return nullptr;
		}
		return &g_cache.vLadders[it->second];
	}

	static const RankRow* FindRank(const LadderDef& kLadder, int iRank)
	{
		for (size_t i = 0; i < kLadder.vRanks.size(); ++i)
		{
			if (kLadder.vRanks[i].iRankOrder == iRank)
			{
				return &kLadder.vRanks[i];
			}
		}
		return nullptr;
	}

	static const BirthDef* FindBirth(UnitTypes eUnit, const LadderDef& kLadder)
	{
		int iLadder = -1;
		std::map<std::string, int>::const_iterator it = g_cache.mLadderByType.find(kLadder.sType);
		if (it != g_cache.mLadderByType.end())
		{
			iLadder = it->second;
		}
		for (size_t i = 0; i < g_cache.vBirths.size(); ++i)
		{
			if (g_cache.vBirths[i].eUnit == eUnit && g_cache.vBirths[i].iLadder == iLadder)
			{
				return &g_cache.vBirths[i];
			}
		}
		return nullptr;
	}

	static bool LadderMatchesPlayer(const LadderDef& kLadder, const CvPlayer& kPlayer)
	{
		if (kLadder.sCivType.empty())
		{
			return true;
		}
		const char* szCiv = kPlayer.getCivilizationInfo().GetType();
		return szCiv != nullptr && kLadder.sCivType == szCiv;
	}

	static bool UnitAllowed(const CvUnit& kUnit, const LadderDef& kLadder)
	{
		if (kLadder.bCombatOnly && !kUnit.IsCombatUnit())
		{
			return false;
		}
		const CvPlayer& kPlayer = GET_PLAYER(kUnit.getOwner());
		return LadderMatchesPlayer(kLadder, kPlayer);
	}

	static bool RuleMatchesCiv(const RuleDef& kRule, const LadderDef* pLadder, PlayerTypes ePlayer)
	{
		std::string sCiv = kRule.sCivType;
		if (sCiv.empty() && pLadder)
		{
			sCiv = pLadder->sCivType;
		}
		if (sCiv.empty())
		{
			return true;
		}
		const CvPlayer& kPlayer = GET_PLAYER(ePlayer);
		const char* szCiv = kPlayer.getCivilizationInfo().GetType();
		return szCiv != nullptr && sCiv == szCiv;
	}

	static int GetRankRaw(const CvUnit& kUnit, const LadderDef& kLadder)
	{
		int iRank = 0;
		for (size_t i = 0; i < kLadder.vRanks.size(); ++i)
		{
			const RankRow& kRow = kLadder.vRanks[i];
			if (kRow.ePromotion != NO_PROMOTION && kRow.iRankOrder > iRank && kUnit.isHasPromotion(kRow.ePromotion))
			{
				iRank = kRow.iRankOrder;
			}
		}
		return iRank;
	}

	static bool HasOtherLadderRank(const CvUnit& kUnit, const LadderDef& kLadder)
	{
		if (kLadder.sExclusiveGroup.empty())
		{
			return false;
		}
		for (size_t i = 0; i < g_cache.vLadders.size(); ++i)
		{
			const LadderDef& kOther = g_cache.vLadders[i];
			if (&kOther == &kLadder || kOther.sExclusiveGroup != kLadder.sExclusiveGroup)
			{
				continue;
			}
			if (GetRankRaw(kUnit, kOther) > 0)
			{
				return true;
			}
		}
		return false;
	}

	static void ParseState(const std::string& sState, std::map<std::string, int>& kValues, bool& bValid)
	{
		kValues.clear();
		bValid = (sState.size() >= 2 && sState[0] == 'v' && sState[1] == '1'
			&& (sState.size() == 2 || sState[2] == ';'));
		if (!bValid)
		{
			return;
		}
		size_t pos = 2;
		while (pos < sState.size())
		{
			if (sState[pos] == ';')
			{
				++pos;
			}
			if (pos >= sState.size())
			{
				break;
			}
			size_t eq = sState.find('=', pos);
			if (eq == std::string::npos)
			{
				break;
			}
			size_t semi = sState.find(';', eq);
			std::string sKey = sState.substr(pos, eq - pos);
			std::string sVal = sState.substr(eq + 1, (semi == std::string::npos ? sState.size() : semi) - eq - 1);
			if (!sKey.empty())
			{
				int iVal = atoi(sVal.c_str());
				if (iVal != 0)
				{
					kValues[sKey] = iVal;
				}
			}
			if (semi == std::string::npos)
			{
				break;
			}
			pos = semi + 1;
		}
	}

	static std::string FormatState(const std::map<std::string, int>& kValues)
	{
		std::string sState = "v1";
		for (std::map<std::string, int>::const_iterator it = kValues.begin(); it != kValues.end(); ++it)
		{
			if (it->second == 0)
			{
				continue;
			}
			sState += ";";
			sState += it->first;
			sState += "=";
			char szBuf[32];
			sprintf_s(szBuf, "%d", it->second);
			sState += szBuf;
		}
		return sState;
	}

	static void ParseLegacyScriptData(const std::string& sData, std::map<std::string, int>& kValues)
	{
		kValues.clear();
		size_t pos = 0;
		while (pos < sData.size())
		{
			size_t semi = sData.find(';', pos);
			std::string sToken = sData.substr(pos, semi == std::string::npos ? std::string::npos : semi - pos);
			size_t eq = sToken.find('=');
			if (eq != std::string::npos)
			{
				std::string sKey = sToken.substr(0, eq);
				std::string sVal = sToken.substr(eq + 1);
				bool bNumeric = !sVal.empty();
				for (size_t i = 0; i < sVal.size(); ++i)
				{
					char c = sVal[i];
					if (!((c >= '0' && c <= '9') || (i == 0 && c == '-')))
					{
						bNumeric = false;
						break;
					}
				}
				if (bNumeric && !sKey.empty())
				{
					kValues[sKey] = atoi(sVal.c_str());
				}
			}
			if (semi == std::string::npos)
			{
				break;
			}
			pos = semi + 1;
		}
	}

	static void GrantPromotionsToRank(CvUnit& kUnit, const LadderDef& kLadder, int iRank, int iReason, bool bFireEvent)
	{
		const int iOldRank = GetRankRaw(kUnit, kLadder);
		const int iTargetRank = std::max(iOldRank, iRank);
		PromotionTypes eTopPromotion = NO_PROMOTION;

		for (size_t i = 0; i < kLadder.vRanks.size(); ++i)
		{
			const RankRow& kRow = kLadder.vRanks[i];
			if (kRow.iRankOrder <= iTargetRank)
			{
				if (kRow.ePromotion != NO_PROMOTION && !kUnit.isHasPromotion(kRow.ePromotion))
				{
					kUnit.setHasPromotion(kRow.ePromotion, true);
				}
				if (kRow.iRankOrder == iTargetRank)
				{
					eTopPromotion = kRow.ePromotion;
				}
			}
		}

		const int iNewRank = GetRankRaw(kUnit, kLadder);
		if (bFireEvent && iNewRank > iOldRank)
		{
			PlayerChronicle::OnPromotionRankChanged(GET_PLAYER(kUnit.getOwner()), kUnit,
				kLadder.sType.c_str(), iOldRank, iNewRank);
			GAMEEVENTINVOKE_HOOK(GAMEEVENT_PromotionRankChanged,
				(int)kUnit.getOwner(), kUnit.GetID(), kLadder.iID, iOldRank, iNewRank, (int)eTopPromotion, iReason);
		}
	}

	static void SetUnitState(CvUnit& kUnit, const std::map<std::string, int>& kPoints)
	{
		kUnit.setPromotionRankState(FormatState(kPoints));
	}

	static void EnsureUnitMigrated(CvUnit& kUnit)
	{
		const std::string sState = kUnit.getPromotionRankState();
		if (sState.size() >= 2 && sState[0] == 'v' && sState[1] == '1')
		{
			return;
		}

		EnsureCache();
		std::map<std::string, int> kLegacy;
		ParseLegacyScriptData(kUnit.getScriptData(), kLegacy);
		std::map<std::string, int> kPoints;
		bool bAnyRank = false;

		for (size_t i = 0; i < g_cache.vLadders.size(); ++i)
		{
			const LadderDef& kLadder = g_cache.vLadders[i];
			if (!LadderMatchesPlayer(kLadder, GET_PLAYER(kUnit.getOwner())))
			{
				continue;
			}

			if (!kLadder.sLegacyPointsKey.empty())
			{
				std::map<std::string, int>::const_iterator it = kLegacy.find(kLadder.sLegacyPointsKey);
				if (it != kLegacy.end() && it->second > 0)
				{
					kPoints[kLadder.sType] = it->second;
				}
			}

			if (!kLadder.sLegacyRankKey.empty())
			{
				std::map<std::string, int>::const_iterator it = kLegacy.find(kLadder.sLegacyRankKey);
				if (it != kLegacy.end() && it->second > 0)
				{
					GrantPromotionsToRank(kUnit, kLadder, it->second, PromotionRank::REASON_MIGRATION, false);
				}
			}

			const int iRank = GetRankRaw(kUnit, kLadder);
			if (iRank > 0)
			{
				bAnyRank = true;
				const RankRow* pRow = FindRank(kLadder, iRank);
				if (pRow && pRow->iPointsRequired > 0)
				{
					int& iPoints = kPoints[kLadder.sType];
					if (iPoints < pRow->iPointsRequired)
					{
						iPoints = pRow->iPointsRequired;
					}
				}
			}
		}

		// Old elite units with no recorded merit data: apply the birth rank once.
		if (!bAnyRank)
		{
			for (size_t i = 0; i < g_cache.vLadders.size(); ++i)
			{
				const LadderDef& kLadder = g_cache.vLadders[i];
				if (!UnitAllowed(kUnit, kLadder))
				{
					continue;
				}
				const BirthDef* pBirth = FindBirth(kUnit.getUnitType(), kLadder);
				if (pBirth)
				{
					GrantPromotionsToRank(kUnit, kLadder, pBirth->iRank, PromotionRank::REASON_BIRTH, false);
					const int iRank = GetRankRaw(kUnit, kLadder);
					const RankRow* pRow = FindRank(kLadder, iRank);
					if (pRow && pRow->iPointsRequired > 0)
					{
						int& iPoints = kPoints[kLadder.sType];
						if (iPoints < pRow->iPointsRequired)
						{
							iPoints = pRow->iPointsRequired;
						}
					}
				}
			}
		}

		SetUnitState(kUnit, kPoints);
	}

	static void LoadUnitState(CvUnit& kUnit, std::map<std::string, int>& kPoints)
	{
		EnsureUnitMigrated(kUnit);
		bool bValid = false;
		ParseState(kUnit.getPromotionRankState(), kPoints, bValid);
	}

	static int EvaluateBattleFormula(LuaFormulaTypes eFormula, int iAttPlayer, int iAttUnit, int iDefPlayer, int iDefUnit, int iDefUnitType, int iAttDamage, int iDefDamage)
	{
		if (eFormula == NO_LUA_FORMULA)
		{
			return 0;
		}
		lua::EvaluatorManager* pManager = GC.GetLuaEvaluatorManager();
		if (!pManager)
		{
			return 0;
		}
		auto* pEvaluator = pManager->GetEvaluator(eFormula);
		if (!pEvaluator)
		{
			return 0;
		}
		auto result = pEvaluator->Evaluate<int>(iAttPlayer, iAttUnit, iDefPlayer, iDefUnit, iDefUnitType, iAttDamage, iDefDamage);
		return result.ok ? std::max(0, result.value) : 0;
	}

	static int EvaluateCityFormula(LuaFormulaTypes eFormula, int iPlayer, int iUnit, int iCity, int iOldOwner, int iPopulation)
	{
		if (eFormula == NO_LUA_FORMULA)
		{
			return 0;
		}
		lua::EvaluatorManager* pManager = GC.GetLuaEvaluatorManager();
		if (!pManager)
		{
			return 0;
		}
		auto* pEvaluator = pManager->GetEvaluator(eFormula);
		if (!pEvaluator)
		{
			return 0;
		}
		auto result = pEvaluator->Evaluate<int>(iPlayer, iUnit, iCity, iOldOwner, iPopulation);
		return result.ok ? std::max(0, result.value) : 0;
	}

	static int ComputeBattlePoints(const RuleDef& kRule, int iAttPlayer, int iAttUnit, int iDefPlayer, int iDefUnit, int iDefUnitType, int iAttDamage, int iDefDamage, bool bKill)
	{
		if (kRule.eFormula != NO_LUA_FORMULA)
		{
			return EvaluateBattleFormula(kRule.eFormula, iAttPlayer, iAttUnit, iDefPlayer, iDefUnit, iDefUnitType, iAttDamage, iDefDamage);
		}

		int iPoints = kRule.iBasePoints;
		if (!bKill)
		{
			int iInput = iAttDamage + iDefDamage;
			if (iInput < 0)
			{
				iInput = 0;
			}
			if (kRule.iInputCap > 0 && iInput > kRule.iInputCap)
			{
				iInput = kRule.iInputCap;
			}
			if (kRule.iDivisor > 0)
			{
				iPoints += iInput / kRule.iDivisor;
			}
		}
		if (kRule.iCapPerEvent > 0 && iPoints > kRule.iCapPerEvent)
		{
			iPoints = kRule.iCapPerEvent;
		}
		return std::max(0, iPoints);
	}

	static int ComputeCityPoints(const RuleDef& kRule, CvUnit& kUnit, CvCity* pCity, int iPopulation)
	{
		if (kRule.eFormula != NO_LUA_FORMULA)
		{
			return EvaluateCityFormula(kRule.eFormula, kUnit.getOwner(), kUnit.GetID(), pCity ? pCity->GetID() : -1, -1, iPopulation);
		}
		int iPoints = kRule.iBasePoints;
		if (kRule.iDivisor > 0)
		{
			iPoints += iPopulation / kRule.iDivisor;
		}
		if (kRule.iCapPerEvent > 0 && iPoints > kRule.iCapPerEvent)
		{
			iPoints = kRule.iCapPerEvent;
		}
		return std::max(0, iPoints);
	}

	static void LoadCacheInternal()
	{
		g_cache = Cache();
		Database::Connection* pDB = GC.GetGameDatabase();
		if (!pDB)
		{
			return;
		}

		Database::Results kLadders;
		if (pDB->SelectAll(kLadders, "PromotionRankLadders"))
		{
			while (kLadders.Step())
			{
				LadderDef kLadder;
				kLadder.iID = kLadders.GetInt("ID");
				kLadder.sType = GetTextOrEmpty(kLadders, "Type");
				kLadder.sCivType = GetTextOrEmpty(kLadders, "CivType");
				kLadder.sExclusiveGroup = GetTextOrEmpty(kLadders, "ExclusiveGroup");
				kLadder.sGatePointsType = GetTextOrEmpty(kLadders, "GatePointsType");
				kLadder.sLegacyPointsKey = GetTextOrEmpty(kLadders, "LegacyPointsKey");
				kLadder.sLegacyRankKey = GetTextOrEmpty(kLadders, "LegacyRankKey");
				kLadder.bBlockPointsUntilRanked = kLadders.GetInt("BlockPointsUntilRanked") != 0;
				kLadder.bBlockPurchaseIfOtherRank = kLadders.GetInt("BlockPurchaseIfOtherRank") != 0;
				kLadder.bCombatOnly = kLadders.GetInt("CombatOnly") != 0;
				if (kLadder.sType.empty())
				{
					continue;
				}
				g_cache.mLadderByType[kLadder.sType] = (int)g_cache.vLadders.size();
				g_cache.vLadders.push_back(kLadder);
			}
		}

		Database::Results kRanks;
		if (pDB->SelectAll(kRanks, "UnitPromotions_Rank"))
		{
			while (kRanks.Step())
			{
				std::map<std::string, int>::const_iterator it = g_cache.mLadderByType.find(GetTextOrEmpty(kRanks, "RankType"));
				if (it == g_cache.mLadderByType.end())
				{
					continue;
				}
				const int iPromotion = GC.getInfoTypeForString(GetTextOrEmpty(kRanks, "PromotionType").c_str(), true);
				if (iPromotion < 0)
				{
					continue;
				}
				RankRow kRow;
				kRow.iRankOrder = kRanks.GetInt("RankOrder");
				kRow.ePromotion = (PromotionTypes)iPromotion;
				kRow.iPointsRequired = kRanks.GetInt("PointsRequired");
				kRow.iPurchaseCost = kRanks.GetInt("PurchaseCost");
				kRow.iGatePointsRequired = kRanks.GetInt("GatePointsRequired");
				g_cache.vLadders[it->second].vRanks.push_back(kRow);
			}
		}

		for (size_t i = 0; i < g_cache.vLadders.size(); ++i)
		{
			std::sort(g_cache.vLadders[i].vRanks.begin(), g_cache.vLadders[i].vRanks.end(),
				[](const RankRow& a, const RankRow& b) { return a.iRankOrder < b.iRankOrder; });
		}

		Database::Results kCaps;
		if (pDB->SelectAll(kCaps, "PromotionRankCaps"))
		{
			while (kCaps.Step())
			{
				std::map<std::string, int>::const_iterator it = g_cache.mLadderByType.find(GetTextOrEmpty(kCaps, "LadderType"));
				if (it == g_cache.mLadderByType.end())
				{
					continue;
				}
				RankRow* pRow = nullptr;
				const int iRank = kCaps.GetInt("RankOrder");
				std::vector<RankRow>& vRanks = g_cache.vLadders[it->second].vRanks;
				for (size_t i = 0; i < vRanks.size(); ++i)
				{
					if (vRanks[i].iRankOrder == iRank)
					{
						pRow = &vRanks[i];
						break;
					}
				}
				if (pRow)
				{
					RankCap kCap;
					kCap.iGatePointsMin = kCaps.GetInt("GatePointsMin");
					kCap.iMaxCount = kCaps.GetInt("MaxCount");
					pRow->vCaps.push_back(kCap);
				}
			}
		}

		for (size_t i = 0; i < g_cache.vLadders.size(); ++i)
		{
			for (size_t j = 0; j < g_cache.vLadders[i].vRanks.size(); ++j)
			{
				std::vector<RankCap>& vCaps = g_cache.vLadders[i].vRanks[j].vCaps;
				std::sort(vCaps.begin(), vCaps.end(), [](const RankCap& a, const RankCap& b) { return a.iGatePointsMin < b.iGatePointsMin; });
			}
		}

		Database::Results kConversions;
		if (pDB->SelectAll(kConversions, "PromotionRankConversions"))
		{
			while (kConversions.Step())
			{
				std::map<std::string, int>::const_iterator sIt = g_cache.mLadderByType.find(GetTextOrEmpty(kConversions, "SourceLadderType"));
				std::map<std::string, int>::const_iterator tIt = g_cache.mLadderByType.find(GetTextOrEmpty(kConversions, "TargetLadderType"));
				if (sIt == g_cache.mLadderByType.end() || tIt == g_cache.mLadderByType.end())
				{
					continue;
				}
				ConversionDef kConv;
				kConv.iSourceLadder = sIt->second;
				kConv.iSourceRank = kConversions.GetInt("SourceRankOrder");
				kConv.iTargetLadder = tIt->second;
				kConv.iTargetRank = kConversions.GetInt("TargetRankOrder");
				g_cache.vConversions.push_back(kConv);
			}
		}

		Database::Results kBirths;
		if (pDB->SelectAll(kBirths, "PromotionRankBirths"))
		{
			while (kBirths.Step())
			{
				std::map<std::string, int>::const_iterator it = g_cache.mLadderByType.find(GetTextOrEmpty(kBirths, "LadderType"));
				if (it == g_cache.mLadderByType.end())
				{
					continue;
				}
				const int iUnit = GC.getInfoTypeForString(GetTextOrEmpty(kBirths, "UnitType").c_str(), true);
				if (iUnit < 0)
				{
					continue;
				}
				BirthDef kBirth;
				kBirth.eUnit = (UnitTypes)iUnit;
				kBirth.iLadder = it->second;
				kBirth.iRank = kBirths.GetInt("RankOrder");
				g_cache.vBirths.push_back(kBirth);
			}
		}

		Database::Results kRules;
		if (pDB->SelectAll(kRules, "PromotionRankRules"))
		{
			while (kRules.Step())
			{
				RuleDef kRule;
				kRule.sType = GetTextOrEmpty(kRules, "Type");
				kRule.iLadder = -1;
				const std::string sLadder = GetTextOrEmpty(kRules, "LadderType");
				if (!sLadder.empty())
				{
					std::map<std::string, int>::const_iterator it = g_cache.mLadderByType.find(sLadder);
					if (it != g_cache.mLadderByType.end())
					{
						kRule.iLadder = it->second;
					}
				}
				kRule.sCivType = GetTextOrEmpty(kRules, "CivType");
				kRule.sEventType = GetTextOrEmpty(kRules, "EventType");
				kRule.sRole = GetTextOrEmpty(kRules, "Role");
				kRule.sTarget = GetTextOrEmpty(kRules, "Target");
				kRule.sCounterType = GetTextOrEmpty(kRules, "CounterType");
				kRule.iBasePoints = kRules.GetInt("BasePoints");
				kRule.iDivisor = kRules.GetInt("Divisor");
				kRule.iInputCap = kRules.GetInt("InputCap");
				kRule.iCapPerEvent = kRules.GetInt("CapPerEvent");
				kRule.eFormula = NO_LUA_FORMULA;
				const std::string sFormula = GetTextOrEmpty(kRules, "Formula");
				if (!sFormula.empty())
				{
					const int iFormula = GC.getInfoTypeForString(sFormula.c_str(), true);
					if (iFormula >= 0)
					{
						kRule.eFormula = (LuaFormulaTypes)iFormula;
					}
				}
				kRule.bEnabled = kRules.GetInt("Enabled") != 0;
				g_cache.vRules.push_back(kRule);
			}
		}
	}

	static void EnsureCache()
	{
		if (g_cache.bLoaded)
		{
			return;
		}
		LoadCacheInternal();
		if (GC.GetGameDatabase() != nullptr)
		{
			g_cache.bLoaded = true;
		}
	}
}

void PromotionRank::ResetCache()
{
	g_cache = Cache();
}

const char* PromotionRank::GetLadderTypeByID(int iLadderID)
{
	EnsureCache();
	for (size_t i = 0; i < g_cache.vLadders.size(); ++i)
	{
		if (g_cache.vLadders[i].iID == iLadderID)
		{
			return g_cache.vLadders[i].sType.c_str();
		}
	}
	return "";
}

int PromotionRank::GetPoints(CvUnit& kUnit, const char* szLadder)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder)
	{
		return 0;
	}
	std::map<std::string, int> kPoints;
	LoadUnitState(kUnit, kPoints);
	std::map<std::string, int>::const_iterator it = kPoints.find(pLadder->sType);
	return it == kPoints.end() ? 0 : it->second;
}

int PromotionRank::GetRank(CvUnit& kUnit, const char* szLadder)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder)
	{
		return 0;
	}
	EnsureUnitMigrated(kUnit);
	return GetRankRaw(kUnit, *pLadder);
}

int PromotionRank::GetNextPoints(CvUnit& kUnit, const char* szLadder)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder)
	{
		return 0;
	}
	EnsureUnitMigrated(kUnit);
	const int iRank = GetRankRaw(kUnit, *pLadder);
	for (size_t i = 0; i < pLadder->vRanks.size(); ++i)
	{
		const RankRow& kRow = pLadder->vRanks[i];
		if (kRow.iRankOrder > iRank && kRow.iPointsRequired > 0)
		{
			return kRow.iPointsRequired;
		}
	}
	return 0;
}

int PromotionRank::GetPurchaseCost(CvUnit& kUnit, const char* szLadder, int iRank)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder)
	{
		return 0;
	}
	const RankRow* pRow = FindRank(*pLadder, iRank);
	return pRow ? pRow->iPurchaseCost : 0;
}

int PromotionRank::GetGateRequired(CvUnit& kUnit, const char* szLadder, int iRank)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder)
	{
		return 0;
	}
	const RankRow* pRow = FindRank(*pLadder, iRank);
	return pRow ? pRow->iGatePointsRequired : 0;
}

int PromotionRank::GetCounter(CvPlayer& kPlayer, const char* szCounter)
{
	if (!szCounter)
	{
		return 0;
	}
	bool bValid = false;
	std::map<std::string, int> kValues;
	ParseState(kPlayer.getPromotionRankState(), kValues, bValid);
	std::map<std::string, int>::const_iterator it = kValues.find(szCounter);
	return it == kValues.end() ? 0 : it->second;
}

void PromotionRank::SetCounter(CvPlayer& kPlayer, const char* szCounter, int iValue)
{
	if (!szCounter)
	{
		return;
	}
	bool bValid = false;
	std::map<std::string, int> kValues;
	ParseState(kPlayer.getPromotionRankState(), kValues, bValid);
	if (iValue == 0)
	{
		kValues.erase(szCounter);
	}
	else
	{
		kValues[szCounter] = iValue;
	}
	kPlayer.setPromotionRankState(FormatState(kValues));
}

void PromotionRank::ChangeCounter(CvPlayer& kPlayer, const char* szCounter, int iDelta)
{
	if (!szCounter || iDelta == 0)
	{
		return;
	}
	const int iValue = GetCounter(kPlayer, szCounter) + iDelta;
	SetCounter(kPlayer, szCounter, iValue);
}

int PromotionRank::GetGatePoints(CvPlayer& kPlayer, const char* szLadder)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder || pLadder->sGatePointsType.empty())
	{
		return 0;
	}
	return GetCounter(kPlayer, pLadder->sGatePointsType.c_str());
}

int PromotionRank::GetMaxCount(CvPlayer& kPlayer, const char* szLadder, int iRank)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder)
	{
		return 0;
	}
	const RankRow* pRow = FindRank(*pLadder, iRank);
	if (!pRow || pRow->vCaps.empty())
	{
		return 0;
	}
	const int iGatePoints = GetGatePoints(kPlayer, szLadder);
	int iResult = 0;
	for (size_t i = 0; i < pRow->vCaps.size(); ++i)
	{
		if (pRow->vCaps[i].iGatePointsMin <= iGatePoints && pRow->vCaps[i].iMaxCount > iResult)
		{
			iResult = pRow->vCaps[i].iMaxCount;
		}
	}
	return iResult;
}

int PromotionRank::CountUnitsAtRank(CvPlayer& kPlayer, const char* szLadder, int iRank)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder)
	{
		return 0;
	}
	const RankRow* pRow = FindRank(*pLadder, iRank);
	if (!pRow || pRow->ePromotion == NO_PROMOTION)
	{
		return 0;
	}
	std::vector<const CvUnit*> vUnits;
	kPlayer.getUnitsListFromHasPromotion(pRow->ePromotion, vUnits);
	int iCount = 0;
	for (size_t i = 0; i < vUnits.size(); ++i)
	{
		if (vUnits[i] != nullptr && !vUnits[i]->IsDead() && GetRankRaw(*vUnits[i], *pLadder) >= iRank)
		{
			++iCount;
		}
	}
	return iCount;
}

bool PromotionRank::CanBuyRank(CvUnit& kUnit, const char* szLadder, int iRank)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder || !UnitAllowed(kUnit, *pLadder))
	{
		return false;
	}
	EnsureUnitMigrated(kUnit);
	const RankRow* pRow = FindRank(*pLadder, iRank);
	if (!pRow || pRow->iPurchaseCost <= 0)
	{
		return false;
	}
	if (iRank != GetRankRaw(kUnit, *pLadder) + 1)
	{
		return false;
	}
	if (pLadder->bBlockPurchaseIfOtherRank && HasOtherLadderRank(kUnit, *pLadder))
	{
		return false;
	}
	CvPlayer& kPlayer = GET_PLAYER(kUnit.getOwner());
	if (pRow->iGatePointsRequired > 0 && GetGatePoints(kPlayer, szLadder) < pRow->iGatePointsRequired)
	{
		return false;
	}
	const int iMaxCount = GetMaxCount(kPlayer, szLadder, iRank);
	if (iMaxCount > 0 && CountUnitsAtRank(kPlayer, szLadder, iRank) >= iMaxCount)
	{
		return false;
	}
	return kPlayer.GetTreasury() != nullptr && kPlayer.GetTreasury()->GetGold() >= pRow->iPurchaseCost;
}

bool PromotionRank::BuyRank(CvUnit& kUnit, const char* szLadder, int iRank)
{
	if (!CanBuyRank(kUnit, szLadder, iRank))
	{
		return false;
	}
	const LadderDef* pLadder = FindLadder(szLadder);
	const RankRow* pRow = FindRank(*pLadder, iRank);
	CvPlayer& kPlayer = GET_PLAYER(kUnit.getOwner());
	kPlayer.GetTreasury()->ChangeGold(-pRow->iPurchaseCost);
	GrantPromotionsToRank(kUnit, *pLadder, iRank, REASON_PURCHASE, true);
	return true;
}

bool PromotionRank::CanConvertRank(CvUnit& kUnit, const char* szLadderFrom, const char* szLadderTo)
{
	EnsureCache();
	const LadderDef* pSource = FindLadder(szLadderFrom);
	const LadderDef* pTarget = FindLadder(szLadderTo);
	if (!pSource || !pTarget)
	{
		return false;
	}
	EnsureUnitMigrated(kUnit);
	const int iSourceRank = GetRankRaw(kUnit, *pSource);
	const int iTargetRank = GetRankRaw(kUnit, *pTarget);
	const int iSourceIndex = g_cache.mLadderByType.find(pSource->sType)->second;
	const int iTargetIndex = g_cache.mLadderByType.find(pTarget->sType)->second;
	for (size_t i = 0; i < g_cache.vConversions.size(); ++i)
	{
		const ConversionDef& kConv = g_cache.vConversions[i];
		if (kConv.iSourceLadder == iSourceIndex && kConv.iTargetLadder == iTargetIndex
			&& iSourceRank == kConv.iSourceRank && iTargetRank < kConv.iTargetRank)
		{
			return UnitAllowed(kUnit, *pTarget);
		}
	}
	return false;
}

bool PromotionRank::ConvertRank(CvUnit& kUnit, const char* szLadderFrom, const char* szLadderTo)
{
	if (!CanConvertRank(kUnit, szLadderFrom, szLadderTo))
	{
		return false;
	}
	const LadderDef* pSource = FindLadder(szLadderFrom);
	const LadderDef* pTarget = FindLadder(szLadderTo);
	const int iSourceRank = GetRankRaw(kUnit, *pSource);
	const int iTargetRank = GetRankRaw(kUnit, *pTarget);
	const int iSourceIndex = g_cache.mLadderByType.find(pSource->sType)->second;
	const int iTargetIndex = g_cache.mLadderByType.find(pTarget->sType)->second;
	for (size_t i = 0; i < g_cache.vConversions.size(); ++i)
	{
		const ConversionDef& kConv = g_cache.vConversions[i];
		if (kConv.iSourceLadder == iSourceIndex && kConv.iTargetLadder == iTargetIndex
			&& iSourceRank == kConv.iSourceRank && iTargetRank < kConv.iTargetRank)
		{
			const RankRow* pRow = FindRank(*pTarget, kConv.iTargetRank);
			if (!pRow)
			{
				return false;
			}
			std::map<std::string, int> kPoints;
			LoadUnitState(kUnit, kPoints);
			int& iPoints = kPoints[pTarget->sType];
			if (pRow->iPointsRequired > 0 && iPoints < pRow->iPointsRequired)
			{
				iPoints = pRow->iPointsRequired;
			}
			SetUnitState(kUnit, kPoints);
			GrantPromotionsToRank(kUnit, *pTarget, kConv.iTargetRank, REASON_CONVERSION, true);
			return true;
		}
	}
	return false;
}

bool PromotionRank::GrantRank(CvUnit& kUnit, const char* szLadder, int iRank, int iReason)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder || !UnitAllowed(kUnit, *pLadder))
	{
		return false;
	}
	EnsureUnitMigrated(kUnit);
	const RankRow* pRow = FindRank(*pLadder, iRank);
	if (!pRow)
	{
		return false;
	}
	std::map<std::string, int> kPoints;
	LoadUnitState(kUnit, kPoints);
	if (pRow->iPointsRequired > 0)
	{
		int& iPoints = kPoints[pLadder->sType];
		if (iPoints < pRow->iPointsRequired)
		{
			iPoints = pRow->iPointsRequired;
		}
	}
	SetUnitState(kUnit, kPoints);
	GrantPromotionsToRank(kUnit, *pLadder, iRank, iReason, true);
	return true;
}

bool PromotionRank::RevokeRank(CvUnit& kUnit, const char* szLadder, int iRank, int iReason)
{
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder || !UnitAllowed(kUnit, *pLadder))
	{
		return false;
	}
	const RankRow* pRevokedRank = FindRank(*pLadder, iRank);
	if (!pRevokedRank)
	{
		return false;
	}
	EnsureUnitMigrated(kUnit);
	const int iOldRank = GetRankRaw(kUnit, *pLadder);
	bool bRemoved = false;
	for (size_t i = 0; i < pLadder->vRanks.size(); ++i)
	{
		const RankRow& kRow = pLadder->vRanks[i];
		if (kRow.iRankOrder >= iRank && kRow.ePromotion != NO_PROMOTION && kUnit.isHasPromotion(kRow.ePromotion))
		{
			kUnit.setHasPromotion(kRow.ePromotion, false);
			bRemoved = true;
		}
	}
	if (pRevokedRank->iPointsRequired > 0)
	{
		// Keep the point total below the revoked rank so later point gains or
		// refreshes cannot silently restore the revoked promotion.
		int iRemainingPoints = 0;
		for (size_t i = 0; i < pLadder->vRanks.size(); ++i)
		{
			const RankRow& kRow = pLadder->vRanks[i];
			if (kRow.iRankOrder < iRank && kRow.iPointsRequired > iRemainingPoints)
			{
				iRemainingPoints = kRow.iPointsRequired;
			}
		}
		std::map<std::string, int> kPoints;
		LoadUnitState(kUnit, kPoints);
		int& iPoints = kPoints[pLadder->sType];
		if (iPoints > iRemainingPoints)
		{
			iPoints = iRemainingPoints;
			SetUnitState(kUnit, kPoints);
		}
	}
	const int iNewRank = GetRankRaw(kUnit, *pLadder);
	if (iNewRank != iOldRank)
	{
		PromotionTypes eTopPromotion = NO_PROMOTION;
		for (size_t i = 0; i < pLadder->vRanks.size(); ++i)
		{
			const RankRow& kRow = pLadder->vRanks[i];
			if (kRow.iRankOrder == iNewRank)
			{
				eTopPromotion = kRow.ePromotion;
				break;
			}
		}
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_PromotionRankChanged,
			(int)kUnit.getOwner(), kUnit.GetID(), pLadder->iID, iOldRank, iNewRank, (int)eTopPromotion, iReason);
	}
	return bRemoved || iNewRank < iOldRank;
}

void PromotionRank::AddPoints(CvUnit& kUnit, const char* szLadder, int iPoints, int iReason)
{
	if (iPoints <= 0)
	{
		return;
	}
	EnsureCache();
	const LadderDef* pLadder = FindLadder(szLadder);
	if (!pLadder || !UnitAllowed(kUnit, *pLadder))
	{
		return;
	}
	if (pLadder->bBlockPointsUntilRanked && GetRankRaw(kUnit, *pLadder) == 0 && HasOtherLadderRank(kUnit, *pLadder))
	{
		return;
	}
	std::map<std::string, int> kPoints;
	LoadUnitState(kUnit, kPoints);
	const int iOldRank = GetRankRaw(kUnit, *pLadder);
	const int iNewPoints = kPoints[pLadder->sType] + iPoints;
	kPoints[pLadder->sType] = iNewPoints;
	int iTargetRank = iOldRank;
	for (size_t i = 0; i < pLadder->vRanks.size(); ++i)
	{
		const RankRow& kRow = pLadder->vRanks[i];
		if (kRow.iPointsRequired > 0 && iNewPoints >= kRow.iPointsRequired && kRow.iRankOrder > iTargetRank)
		{
			iTargetRank = kRow.iRankOrder;
		}
	}
	SetUnitState(kUnit, kPoints);
	if (iTargetRank > iOldRank)
	{
		GrantPromotionsToRank(kUnit, *pLadder, iTargetRank, iReason, true);
	}
}

void PromotionRank::OnUnitCreated(CvUnit& kUnit)
{
	EnsureCache();
	if (kUnit.getPromotionRankState().empty())
	{
		// Mark the new unit as initialized before loading state so the legacy-save
		// migration and its silent birth fallback do not swallow the birth event.
		kUnit.setPromotionRankState("v1");
	}
	std::map<std::string, int> kPoints;
	LoadUnitState(kUnit, kPoints);
	const CvPlayer& kPlayer = GET_PLAYER(kUnit.getOwner());
	for (size_t i = 0; i < g_cache.vLadders.size(); ++i)
	{
		const LadderDef& kLadder = g_cache.vLadders[i];
		if (!LadderMatchesPlayer(kLadder, kPlayer))
		{
			continue;
		}
		if (kLadder.bCombatOnly && !kUnit.IsCombatUnit())
		{
			continue;
		}
		const BirthDef* pBirth = FindBirth(kUnit.getUnitType(), kLadder);
		if (pBirth)
		{
			GrantPromotionsToRank(kUnit, kLadder, pBirth->iRank, REASON_BIRTH, true);
		}
		const int iRank = GetRankRaw(kUnit, kLadder);
		if (iRank > 0)
		{
			const RankRow* pRow = FindRank(kLadder, iRank);
			if (pRow && pRow->iPointsRequired > 0)
			{
				int& iPoints = kPoints[kLadder.sType];
				if (iPoints < pRow->iPointsRequired)
				{
					iPoints = pRow->iPointsRequired;
				}
			}
		}
	}
	SetUnitState(kUnit, kPoints);
}

void PromotionRank::OnUnitUpgraded(CvUnit& kOldUnit, CvUnit& kNewUnit)
{
	EnsureCache();
	std::map<std::string, int> kOldPoints;
	std::map<std::string, int> kNewPoints;
	LoadUnitState(kOldUnit, kOldPoints);
	LoadUnitState(kNewUnit, kNewPoints);

	const size_t nLadders = g_cache.vLadders.size();
	std::vector<int> vOldRanks(nLadders, 0);
	std::vector<int> vNewRanks(nLadders, 0);
	std::vector<bool> vOldOtherRank(nLadders, false);

	for (size_t i = 0; i < nLadders; ++i)
	{
		vOldRanks[i] = GetRankRaw(kOldUnit, g_cache.vLadders[i]);
		vNewRanks[i] = GetRankRaw(kNewUnit, g_cache.vLadders[i]);
	}

	for (size_t i = 0; i < nLadders; ++i)
	{
		const LadderDef& kLadder = g_cache.vLadders[i];
		if (kLadder.sExclusiveGroup.empty())
		{
			continue;
		}
		for (size_t j = 0; j < nLadders; ++j)
		{
			if (i != j && g_cache.vLadders[j].sExclusiveGroup == kLadder.sExclusiveGroup && vOldRanks[j] > 0)
			{
				vOldOtherRank[i] = true;
				break;
			}
		}
	}

	for (size_t i = 0; i < nLadders; ++i)
	{
		const LadderDef& kLadder = g_cache.vLadders[i];
		if (vOldRanks[i] == 0 && vOldOtherRank[i])
		{
			for (size_t j = 0; j < kLadder.vRanks.size(); ++j)
			{
				if (kLadder.vRanks[j].ePromotion != NO_PROMOTION)
				{
					kNewUnit.setHasPromotion(kLadder.vRanks[j].ePromotion, false);
				}
			}
			kNewPoints.erase(kLadder.sType);
			vNewRanks[i] = 0;
		}
	}

	for (size_t i = 0; i < nLadders; ++i)
	{
		const LadderDef& kLadder = g_cache.vLadders[i];
		const int iResultRank = std::max(vOldRanks[i], vNewRanks[i]);
		int iResultPoints = std::max(kOldPoints[kLadder.sType], kNewPoints[kLadder.sType]);
		if (iResultRank > 0)
		{
			const RankRow* pRow = FindRank(kLadder, iResultRank);
			if (pRow && pRow->iPointsRequired > 0 && iResultPoints < pRow->iPointsRequired)
			{
				iResultPoints = pRow->iPointsRequired;
			}
			GrantPromotionsToRank(kNewUnit, kLadder, iResultRank, REASON_UPGRADE, false);
		}
		if (iResultPoints == 0)
		{
			kNewPoints.erase(kLadder.sType);
		}
		else
		{
			kNewPoints[kLadder.sType] = iResultPoints;
		}
	}
	SetUnitState(kNewUnit, kNewPoints);
}

void PromotionRank::RefreshRankPromotions(CvUnit& kUnit)
{
	EnsureCache();
	std::map<std::string, int> kPoints;
	LoadUnitState(kUnit, kPoints);
	for (size_t i = 0; i < g_cache.vLadders.size(); ++i)
	{
		const LadderDef& kLadder = g_cache.vLadders[i];
		if (!UnitAllowed(kUnit, kLadder))
		{
			continue;
		}
		std::map<std::string, int>::const_iterator it = kPoints.find(kLadder.sType);
		const int iPoints = (it == kPoints.end()) ? 0 : it->second;
		int iTargetRank = 0;
		for (size_t j = 0; j < kLadder.vRanks.size(); ++j)
		{
			const RankRow& kRow = kLadder.vRanks[j];
			if (kRow.iPointsRequired > 0 && iPoints >= kRow.iPointsRequired && kRow.iRankOrder > iTargetRank)
			{
				iTargetRank = kRow.iRankOrder;
			}
		}
		if (iTargetRank > 0)
		{
			GrantPromotionsToRank(kUnit, kLadder, iTargetRank, REASON_UPGRADE, false);
		}
	}
}

void PromotionRank::OnBattleResolved(const CvCombatInfo& kInfo, bool bAttackerDead, bool bDefenderDead)
{
	EnsureCache();
	CvUnit* pAttacker = kInfo.getUnit(BATTLE_UNIT_ATTACKER);
	if (!pAttacker)
	{
		return;
	}
	CvUnit* pDefender = kInfo.getUnit(BATTLE_UNIT_DEFENDER);
	if (pAttacker->IsDead())
	{
		bAttackerDead = true;
	}
	if (pDefender && pDefender->IsDead())
	{
		bDefenderDead = true;
	}
	CvCity* pDefCity = kInfo.getCity(BATTLE_UNIT_DEFENDER);
	if (!pDefCity)
	{
		CvPlot* pPlot = kInfo.getPlot();
		if (pPlot)
		{
			pDefCity = pPlot->getPlotCity();
		}
	}
	const bool bDefRemoved = bDefenderDead || kInfo.getDefenderCaptured();
	const int iAttPlayer = pAttacker->getOwner();
	const int iAttUnit = pAttacker->GetID();
	const int iDefPlayer = pDefender ? pDefender->getOwner() : (pDefCity ? pDefCity->getOwner() : -1);
	const int iDefUnit = pDefender ? pDefender->GetID() : (pDefCity ? pDefCity->GetID() : -1);
	const int iDefUnitType = pDefender ? (int)pDefender->getUnitType() : -1;
	const int iAttDamage = kInfo.getDamageInflicted(BATTLE_UNIT_ATTACKER);
	const int iDefDamage = kInfo.getDamageInflicted(BATTLE_UNIT_DEFENDER);

	for (size_t i = 0; i < g_cache.vRules.size(); ++i)
	{
		const RuleDef& kRule = g_cache.vRules[i];
		if (!kRule.bEnabled)
		{
			continue;
		}

		if (kRule.sTarget == "PLAYER")
		{
			if (kRule.sEventType != "BATTLE_KILL" || !pDefender || !bDefRemoved || bAttackerDead)
			{
				continue;
			}
			if (!RuleMatchesCiv(kRule, nullptr, (PlayerTypes)iAttPlayer))
			{
				continue;
			}
			const int iPoints = ComputeBattlePoints(kRule, iAttPlayer, iAttUnit, iDefPlayer, iDefUnit, iDefUnitType, iAttDamage, iDefDamage, true);
			if (iPoints > 0 && !kRule.sCounterType.empty())
			{
				ChangeCounter(GET_PLAYER((PlayerTypes)iAttPlayer), kRule.sCounterType.c_str(), iPoints);
			}
			continue;
		}

		if (kRule.sTarget != "UNIT" || kRule.iLadder < 0)
		{
			continue;
		}
		const LadderDef& kLadder = g_cache.vLadders[kRule.iLadder];

		if (kRule.sEventType == "BATTLE_DAMAGE")
		{
			const int iPoints = ComputeBattlePoints(kRule, iAttPlayer, iAttUnit, iDefPlayer, iDefUnit, iDefUnitType, iAttDamage, iDefDamage, false);
			if (iPoints <= 0)
			{
				continue;
			}
			if ((kRule.sRole == "BOTH" || kRule.sRole == "ATTACKER")
				&& !bAttackerDead && UnitAllowed(*pAttacker, kLadder) && RuleMatchesCiv(kRule, &kLadder, (PlayerTypes)iAttPlayer))
			{
				AddPoints(*pAttacker, kLadder.sType.c_str(), iPoints, REASON_POINTS);
			}
			if ((kRule.sRole == "BOTH" || kRule.sRole == "DEFENDER")
				&& pDefender && !bDefRemoved && UnitAllowed(*pDefender, kLadder) && RuleMatchesCiv(kRule, &kLadder, (PlayerTypes)iDefPlayer))
			{
				AddPoints(*pDefender, kLadder.sType.c_str(), iPoints, REASON_POINTS);
			}
		}
		else if (kRule.sEventType == "BATTLE_KILL")
		{
			if (!pDefender || !bDefRemoved || bAttackerDead)
			{
				continue;
			}
			if (!UnitAllowed(*pAttacker, kLadder) || !RuleMatchesCiv(kRule, &kLadder, (PlayerTypes)iAttPlayer))
			{
				continue;
			}
			const int iPoints = ComputeBattlePoints(kRule, iAttPlayer, iAttUnit, iDefPlayer, iDefUnit, iDefUnitType, iAttDamage, iDefDamage, true);
			if (iPoints > 0 && (kRule.sRole == "KILLER" || kRule.sRole == "BOTH"))
			{
				AddPoints(*pAttacker, kLadder.sType.c_str(), iPoints, REASON_POINTS);
			}
		}
	}
}

void PromotionRank::OnCityCaptured(CvUnit& kUnit, int iX, int iY)
{
	EnsureCache();
	CvPlot* pPlot = GC.getMap().plot(iX, iY);
	CvCity* pCity = pPlot ? pPlot->getPlotCity() : nullptr;
	if (!pCity)
	{
		return;
	}
	if (pCity->getOwner() != kUnit.getOwner())
	{
		return;
	}
	const int iPopulation = pCity->getPopulation();
	CvPlayer& kPlayer = GET_PLAYER(kUnit.getOwner());

	for (size_t i = 0; i < g_cache.vRules.size(); ++i)
	{
		const RuleDef& kRule = g_cache.vRules[i];
		if (!kRule.bEnabled || kRule.sEventType != "CITY_CAPTURE")
		{
			continue;
		}
		if (kRule.sTarget == "PLAYER")
		{
			if (!RuleMatchesCiv(kRule, nullptr, kUnit.getOwner()))
			{
				continue;
			}
			const int iPoints = ComputeCityPoints(kRule, kUnit, pCity, iPopulation);
			if (iPoints > 0 && !kRule.sCounterType.empty())
			{
				ChangeCounter(kPlayer, kRule.sCounterType.c_str(), iPoints);
			}
			continue;
		}
		if (kRule.sTarget != "UNIT" || kRule.iLadder < 0)
		{
			continue;
		}
		const LadderDef& kLadder = g_cache.vLadders[kRule.iLadder];
		if (!UnitAllowed(kUnit, kLadder) || !RuleMatchesCiv(kRule, &kLadder, kUnit.getOwner()))
		{
			continue;
		}
		if (kRule.sRole != "CAPTOR" && kRule.sRole != "BOTH")
		{
			continue;
		}
		const int iPoints = ComputeCityPoints(kRule, kUnit, pCity, iPopulation);
		if (iPoints > 0)
		{
			AddPoints(kUnit, kLadder.sType.c_str(), iPoints, REASON_POINTS);
		}
	}
}
