#include "CvGameCoreDLLPCH.h"
#include "CvPlayerFief.h"
#include "CvPlayer.h"
#include "CvGlobals.h"
#include "CvMap.h"
#include "CvPlot.h"
#include "CvUnit.h"
#include "CvGame.h"
#include "CvPromotionRank.h"
#include "CvPlayerChronicle.h"
#include "CvCity.h"
#include "CvBuildingClasses.h"
#include "CvGameCoreUtils.h"
#include "CvTreasury.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	struct LegacyKey
	{
		std::string sKind;
		std::string sPrefix;
	};

	struct SlotRuleDef
	{
		int iSlot;
		int iUnlockNormalHouCount;
		int iRequiredUnitType;
		int iForbiddenUnitType;
		int iRequiredMILRank;
		int iRequiredWURank;
		bool bRequireAnyRank;

		SlotRuleDef()
			: iSlot(0)
			, iUnlockNormalHouCount(0)
			, iRequiredUnitType(-1)
			, iForbiddenUnitType(-1)
			, iRequiredMILRank(0)
			, iRequiredWURank(0)
			, bRequireAnyRank(false)
		{
		}
	};

	struct CountyDef
	{
		std::string sJunKey;
		std::string sSeatKey;
		std::string sCountyKey;
		bool bIsSeat;
		int iSortOrder;

		CountyDef() : bIsSeat(false), iSortOrder(0) {}
	};

	struct SlotTitleDef
	{
		int iSlot;
		int iTitleIndex;
		std::string sCountyKey;
		std::string sTitleKey;

		SlotTitleDef() : iSlot(0), iTitleIndex(0) {}
	};

	struct FiefDef
	{
		std::string sType;
		std::string sCivType;
		int iMaxSlots;
		int iValidateImprovement;
		std::string sRankLadder;
		int iMaintainRank;
		std::string sChronicle;
		std::string sSecondaryRankLadder;
		int iEnfeoffRing;
		int iEnfeoffMaxGroups;
		int iEnfeoffMaxPerGroup;
		bool bEnfeoffNoAdjacent;
		int iRepairCost;
		std::string sRepairState;
		std::string sStripState;
		bool bAIEnfeoff;
		bool bAIRepair;
		bool bAIStrip;
		std::vector<SlotRuleDef> vSlotRules;
		std::vector<CountyDef> vCounties;
		std::vector<SlotTitleDef> vSlotTitles;
		std::vector<LegacyKey> vLegacy;

		FiefDef()
			: iMaxSlots(0)
			, iValidateImprovement(-1)
			, iMaintainRank(0)
			, iEnfeoffRing(3)
			, iEnfeoffMaxGroups(2)
			, iEnfeoffMaxPerGroup(3)
			, bEnfeoffNoAdjacent(true)
			, iRepairCost(0)
			, sRepairState("PILLAGED")
			, sStripState("LOST")
			, bAIEnfeoff(false)
			, bAIRepair(false)
			, bAIStrip(false)
		{
		}
	};

	struct Cache
	{
		bool bLoaded;
		std::vector<FiefDef> vFiefs;
		std::map<std::string, int> mFiefByType;

		Cache() : bLoaded(false) {}
	};

	struct State
	{
		std::map<int, PlayerFief::SlotInfo> mSlots;
	};

	Cache g_cache;

	static std::string GetTextOrEmpty(Database::Results& kResults, const char* szColumn)
	{
		const char* szText = kResults.GetText(szColumn);
		return szText ? std::string(szText) : std::string();
	}

	static std::string TrimLine(const std::string& sValue)
	{
		std::string sOut(sValue);
		while (!sOut.empty() && (sOut[sOut.size() - 1] == '\r' || sOut[sOut.size() - 1] == '\n'))
		{
			sOut.erase(sOut.size() - 1);
		}
		return sOut;
	}

	static std::vector<std::string> Split(const std::string& sValue, char cDelimiter)
	{
		std::vector<std::string> vOut;
		size_t iStart = 0;
		while (true)
		{
			const size_t iPos = sValue.find(cDelimiter, iStart);
			if (iPos == std::string::npos)
			{
				vOut.push_back(sValue.substr(iStart));
				break;
			}
			vOut.push_back(sValue.substr(iStart, iPos - iStart));
			iStart = iPos + 1;
		}
		return vOut;
	}

	static std::string SanitizeValue(const char* szValue)
	{
		std::string sOut = szValue ? szValue : "";
		for (size_t i = 0; i < sOut.size(); ++i)
		{
			const char c = sOut[i];
			if (c == '\r' || c == '\n' || c == '=' || c == '[' || c == ']')
			{
				sOut[i] = ' ';
			}
		}
		if (sOut.size() > 128)
		{
			sOut.resize(128);
		}
		return sOut;
	}

	static int FindFiefIndex(const std::string& sType)
	{
		std::map<std::string, int>::const_iterator it = g_cache.mFiefByType.find(sType);
		return it == g_cache.mFiefByType.end() ? -1 : it->second;
	}

	static void EnsureCache()
	{
		if (g_cache.bLoaded)
		{
			return;
		}
		g_cache = Cache();
		Database::Connection* pDB = GC.GetGameDatabase();
		if (!pDB)
		{
			return;
		}
		Database::Results kFiefs;
		if (pDB->SelectAll(kFiefs, "PlayerFiefs"))
		{
			while (kFiefs.Step())
			{
				FiefDef kDef;
				kDef.sType = GetTextOrEmpty(kFiefs, "Type");
				kDef.sCivType = GetTextOrEmpty(kFiefs, "CivType");
				kDef.iMaxSlots = kFiefs.GetInt("MaxSlots");
				if (kDef.iMaxSlots < 0)
				{
					kDef.iMaxSlots = 0;
				}
				kDef.iValidateImprovement = -1;
				const std::string sImprovement = GetTextOrEmpty(kFiefs, "ValidateImprovementType");
				if (!sImprovement.empty())
				{
					kDef.iValidateImprovement = GC.getInfoTypeForString(sImprovement.c_str(), true);
					if (kDef.iValidateImprovement < 0)
					{
						// A configured but unresolved improvement invalidates the fief
						// instead of silently disabling the validation.
						kDef.iValidateImprovement = -2;
					}
				}
				kDef.sRankLadder = GetTextOrEmpty(kFiefs, "RankLadder");
				kDef.iMaintainRank = kFiefs.GetInt("MaintainRank");
				kDef.sChronicle = GetTextOrEmpty(kFiefs, "ChronicleType");
				kDef.sSecondaryRankLadder = GetTextOrEmpty(kFiefs, "SecondaryRankLadder");
				kDef.iEnfeoffRing = kFiefs.GetInt("EnfeoffRing");
				kDef.iEnfeoffMaxGroups = kFiefs.GetInt("EnfeoffMaxGroups");
				kDef.iEnfeoffMaxPerGroup = kFiefs.GetInt("EnfeoffMaxPerGroup");
				kDef.bEnfeoffNoAdjacent = kFiefs.GetInt("EnfeoffNoAdjacent") != 0;
				kDef.iRepairCost = kFiefs.GetInt("RepairCost");
				kDef.sRepairState = GetTextOrEmpty(kFiefs, "RepairState");
				if (kDef.sRepairState.empty())
				{
					kDef.sRepairState = "PILLAGED";
				}
				kDef.sStripState = GetTextOrEmpty(kFiefs, "StripState");
				if (kDef.sStripState.empty())
				{
					kDef.sStripState = "LOST";
				}
				kDef.bAIEnfeoff = kFiefs.GetInt("AIEnfeoff") != 0;
				kDef.bAIRepair = kFiefs.GetInt("AIRepair") != 0;
				kDef.bAIStrip = kFiefs.GetInt("AIStrip") != 0;
				if (!kDef.sType.empty())
				{
					g_cache.mFiefByType[kDef.sType] = (int)g_cache.vFiefs.size();
					g_cache.vFiefs.push_back(kDef);
				}
			}
		}
		Database::Results kLegacy;
		if (pDB->SelectAll(kLegacy, "PlayerFief_LegacyKeys"))
		{
			while (kLegacy.Step())
			{
				const int iFief = FindFiefIndex(GetTextOrEmpty(kLegacy, "FiefType"));
				if (iFief < 0)
				{
					continue;
				}
				LegacyKey kKey;
				kKey.sKind = GetTextOrEmpty(kLegacy, "Kind");
				kKey.sPrefix = GetTextOrEmpty(kLegacy, "ScriptPrefix");
				if (!kKey.sPrefix.empty())
				{
					g_cache.vFiefs[iFief].vLegacy.push_back(kKey);
				}
			}
		}
		Database::Results kSlots;
		if (pDB->SelectAll(kSlots, "PlayerFief_Slots"))
		{
			while (kSlots.Step())
			{
				const int iFief = FindFiefIndex(GetTextOrEmpty(kSlots, "FiefType"));
				if (iFief < 0)
				{
					continue;
				}
				SlotRuleDef kRule;
				kRule.iSlot = kSlots.GetInt("Slot");
				kRule.iUnlockNormalHouCount = kSlots.GetInt("UnlockNormalHouCount");
				const std::string sRequiredUnit = GetTextOrEmpty(kSlots, "RequiredUnitType");
				kRule.iRequiredUnitType = sRequiredUnit.empty() ? -1 : GC.getInfoTypeForString(sRequiredUnit.c_str(), true);
				const std::string sForbiddenUnit = GetTextOrEmpty(kSlots, "ForbiddenUnitType");
				kRule.iForbiddenUnitType = sForbiddenUnit.empty() ? -1 : GC.getInfoTypeForString(sForbiddenUnit.c_str(), true);
				kRule.iRequiredMILRank = kSlots.GetInt("RequiredMILRank");
				kRule.iRequiredWURank = kSlots.GetInt("RequiredWURank");
				kRule.bRequireAnyRank = kSlots.GetInt("RequireAnyRank") != 0;
				if (kRule.iSlot > 0)
				{
					g_cache.vFiefs[iFief].vSlotRules.push_back(kRule);
				}
			}
		}
		Database::Results kCounties;
		if (pDB->SelectAll(kCounties, "PlayerFief_Counties"))
		{
			while (kCounties.Step())
			{
				const int iFief = FindFiefIndex(GetTextOrEmpty(kCounties, "FiefType"));
				if (iFief < 0)
				{
					continue;
				}
				CountyDef kCounty;
				kCounty.sJunKey = GetTextOrEmpty(kCounties, "JunKey");
				kCounty.sSeatKey = GetTextOrEmpty(kCounties, "SeatKey");
				kCounty.sCountyKey = GetTextOrEmpty(kCounties, "CountyKey");
				kCounty.bIsSeat = kCounties.GetInt("IsSeat") != 0;
				kCounty.iSortOrder = kCounties.GetInt("SortOrder");
				if (!kCounty.sCountyKey.empty())
				{
					g_cache.vFiefs[iFief].vCounties.push_back(kCounty);
				}
			}
		}
		Database::Results kTitles;
		if (pDB->SelectAll(kTitles, "PlayerFief_SlotTitles"))
		{
			while (kTitles.Step())
			{
				const int iFief = FindFiefIndex(GetTextOrEmpty(kTitles, "FiefType"));
				if (iFief < 0)
				{
					continue;
				}
				SlotTitleDef kTitle;
				kTitle.iSlot = kTitles.GetInt("Slot");
				kTitle.iTitleIndex = kTitles.GetInt("TitleIndex");
				kTitle.sCountyKey = GetTextOrEmpty(kTitles, "CountyKey");
				kTitle.sTitleKey = GetTextOrEmpty(kTitles, "TitleKey");
				if (kTitle.iSlot > 0 && !kTitle.sCountyKey.empty())
				{
					g_cache.vFiefs[iFief].vSlotTitles.push_back(kTitle);
				}
			}
		}
		for (size_t i = 0; i < g_cache.vFiefs.size(); ++i)
		{
			FiefDef& kDef = g_cache.vFiefs[i];
			std::sort(kDef.vSlotRules.begin(), kDef.vSlotRules.end(),
				[](const SlotRuleDef& a, const SlotRuleDef& b) { return a.iSlot < b.iSlot; });
			std::sort(kDef.vCounties.begin(), kDef.vCounties.end(),
				[](const CountyDef& a, const CountyDef& b)
				{
					if (a.iSortOrder != b.iSortOrder) return a.iSortOrder < b.iSortOrder;
					return a.sCountyKey < b.sCountyKey;
				});
			std::sort(kDef.vSlotTitles.begin(), kDef.vSlotTitles.end(),
				[](const SlotTitleDef& a, const SlotTitleDef& b)
				{
					if (a.iSlot != b.iSlot) return a.iSlot < b.iSlot;
					return a.iTitleIndex < b.iTitleIndex;
				});
		}
		g_cache.bLoaded = true;
	}

	static const FiefDef* FindFiefForPlayer(CvPlayer& kPlayer, const char* szType)
	{
		if (!szType)
		{
			return nullptr;
		}
		EnsureCache();
		const int iIndex = FindFiefIndex(szType);
		if (iIndex < 0)
		{
			return nullptr;
		}
		const FiefDef& kDef = g_cache.vFiefs[iIndex];
		if (!kDef.sCivType.empty())
		{
			const int iCiv = GC.getInfoTypeForString(kDef.sCivType.c_str(), true);
			if (iCiv < 0 || (int)kPlayer.getCivilizationType() != iCiv)
			{
				return nullptr;
			}
		}
		return &kDef;
	}

	static bool FindScriptSegment(const std::string& sData, const std::string& sPrefix, std::string& sBody)
	{
		if (sPrefix.empty())
		{
			return false;
		}
		size_t iSearch = 0;
		while (true)
		{
			const size_t iPos = sData.find(sPrefix, iSearch);
			if (iPos == std::string::npos)
			{
				return false;
			}
			if (iPos == 0 || sData[iPos - 1] == ';')
			{
				const size_t iStart = iPos + sPrefix.size();
				const size_t iEnd = sData.find(';', iStart);
				sBody = sData.substr(iStart, iEnd == std::string::npos ? std::string::npos : iEnd - iStart);
				return true;
			}
			iSearch = iPos + sPrefix.size();
		}
	}

	static void MigrateLegacy(CvPlayer& kPlayer, const FiefDef& kDef, State& kState)
	{
		const std::string sData = kPlayer.getScriptData();
		if (sData.empty())
		{
			return;
		}
		for (size_t k = 0; k < kDef.vLegacy.size(); ++k)
		{
			std::string sBody;
			if (!FindScriptSegment(sData, kDef.vLegacy[k].sPrefix, sBody))
			{
				continue;
			}
			const std::vector<std::string> vParts = Split(sBody, '|');
			for (size_t p = 0; p < vParts.size(); ++p)
			{
				if (vParts[p].empty())
				{
					continue;
				}
				const std::vector<std::string> vFields = Split(vParts[p], ',');
				if (vFields.size() < 9)
				{
					continue;
				}
				const int iSlot = atoi(vFields[0].c_str());
				if (iSlot < 1 || iSlot > kDef.iMaxSlots)
				{
					continue;
				}
				PlayerFief::SlotInfo kSlot;
				kSlot.iSlot = iSlot;
				kSlot.sCountyKey = SanitizeValue(vFields[1].c_str());
				kSlot.sJunKey = SanitizeValue(vFields[2].c_str());
				kSlot.iPlotX = atoi(vFields[3].c_str());
				kSlot.iPlotY = atoi(vFields[4].c_str());
				kSlot.iFounder = atoi(vFields[5].c_str());
				kSlot.iFounderType = atoi(vFields[6].c_str());
				kSlot.sState = SanitizeValue(vFields[7].c_str());
				if (kSlot.sState.empty())
				{
					kSlot.sState = "NORMAL";
				}
				kSlot.iLostTurn = atoi(vFields[8].c_str());
				kState.mSlots[iSlot] = kSlot;
			}
		}
	}

	static std::map<std::string, State> ParseStates(const std::string& sData)
	{
		std::map<std::string, State> kStates;
		if (sData.empty())
		{
			return kStates;
		}
		std::istringstream kStream(sData);
		std::string sLine;
		std::string sFief;
		int iSlot = -1;
		bool bVersionOk = false;
		bool bInFief = false;
		bool bInSlot = false;
		while (std::getline(kStream, sLine))
		{
			sLine = TrimLine(sLine);
			if (!bVersionOk)
			{
				if (sLine == "v1")
				{
					bVersionOk = true;
				}
				continue;
			}
			if (sLine.size() >= 3 && sLine[0] == '[' && sLine[sLine.size() - 1] == ']')
			{
				const std::string sHeader = sLine.substr(1, sLine.size() - 2);
				if (sHeader == "end")
				{
					if (bInSlot)
					{
						bInSlot = false;
						iSlot = -1;
					}
					else if (bInFief)
					{
						bInFief = false;
						sFief.clear();
					}
				}
				else if (sHeader.compare(0, 5, "FIEF:") == 0)
				{
					sFief = sHeader.substr(5);
					bInFief = true;
					bInSlot = false;
					iSlot = -1;
					kStates[sFief];
				}
				else if (sHeader.compare(0, 5, "SLOT:") == 0 && bInFief)
				{
					iSlot = atoi(sHeader.substr(5).c_str());
					if (iSlot >= 1)
					{
						PlayerFief::SlotInfo kSlot;
						kSlot.iSlot = iSlot;
						kStates[sFief].mSlots[iSlot] = kSlot;
						bInSlot = true;
					}
				}
				continue;
			}
			if (!bInSlot || iSlot < 1)
			{
				continue;
			}
			const size_t iEq = sLine.find('=');
			if (iEq == std::string::npos)
			{
				continue;
			}
			const std::string sKey = sLine.substr(0, iEq);
			const std::string sValue = sLine.substr(iEq + 1);
			PlayerFief::SlotInfo& kSlot = kStates[sFief].mSlots[iSlot];
			if (sKey == "county")
			{
				kSlot.sCountyKey = SanitizeValue(sValue.c_str());
			}
			else if (sKey == "jun")
			{
				kSlot.sJunKey = SanitizeValue(sValue.c_str());
			}
			else if (sKey == "x")
			{
				kSlot.iPlotX = atoi(sValue.c_str());
			}
			else if (sKey == "y")
			{
				kSlot.iPlotY = atoi(sValue.c_str());
			}
			else if (sKey == "founder")
			{
				kSlot.iFounder = atoi(sValue.c_str());
			}
			else if (sKey == "founderType")
			{
				kSlot.iFounderType = atoi(sValue.c_str());
			}
			else if (sKey == "state")
			{
				kSlot.sState = SanitizeValue(sValue.c_str());
				if (kSlot.sState.empty())
				{
					kSlot.sState = "NORMAL";
				}
			}
			else if (sKey == "lost")
			{
				kSlot.iLostTurn = atoi(sValue.c_str());
			}
		}
		return kStates;
	}

	static std::string SerializeStates(const std::map<std::string, State>& kStates)
	{
		std::ostringstream kOut;
		kOut << "v1\n";
		for (std::map<std::string, State>::const_iterator it = kStates.begin(); it != kStates.end(); ++it)
		{
			kOut << "[FIEF:" << it->first << "]\n";
			for (std::map<int, PlayerFief::SlotInfo>::const_iterator itSlot = it->second.mSlots.begin(); itSlot != it->second.mSlots.end(); ++itSlot)
			{
				const PlayerFief::SlotInfo& kSlot = itSlot->second;
				kOut << "[SLOT:" << itSlot->first << "]\n";
				kOut << "county=" << kSlot.sCountyKey << "\n";
				kOut << "jun=" << kSlot.sJunKey << "\n";
				kOut << "x=" << kSlot.iPlotX << "\n";
				kOut << "y=" << kSlot.iPlotY << "\n";
				kOut << "founder=" << kSlot.iFounder << "\n";
				kOut << "founderType=" << kSlot.iFounderType << "\n";
				kOut << "state=" << kSlot.sState << "\n";
				kOut << "lost=" << kSlot.iLostTurn << "\n";
				kOut << "[end]\n";
			}
			kOut << "[end]\n";
		}
		return kOut.str();
	}

	static State* EnsureState(CvPlayer& kPlayer, const FiefDef& kDef, std::map<std::string, State>& kStates, bool& bCreated)
	{
		std::map<std::string, State>::iterator it = kStates.find(kDef.sType);
		if (it != kStates.end())
		{
			bCreated = false;
			return &it->second;
		}
		State kState;
		MigrateLegacy(kPlayer, kDef, kState);
		kStates[kDef.sType] = kState;
		bCreated = true;
		return &kStates[kDef.sType];
	}

	static void SaveStates(CvPlayer& kPlayer, const std::map<std::string, State>& kStates)
	{
		kPlayer.setPlayerFiefState(SerializeStates(kStates));
	}

	static void SanitizeSlot(const FiefDef& kDef, PlayerFief::SlotInfo& kSlot)
	{
		kSlot.sCountyKey = SanitizeValue(kSlot.sCountyKey.c_str());
		kSlot.sJunKey = SanitizeValue(kSlot.sJunKey.c_str());
		kSlot.sState = SanitizeValue(kSlot.sState.c_str());
		if (kSlot.sState.empty())
		{
			kSlot.sState = "NORMAL";
		}
		if (kSlot.iLostTurn < 0)
		{
			kSlot.iLostTurn = 0;
		}
		if (kSlot.iSlot < 1 || kSlot.iSlot > kDef.iMaxSlots)
		{
			kSlot.iSlot = -1;
		}
	}

	static bool IsValidSlot(const FiefDef& kDef, int iSlot)
	{
		return iSlot >= 1 && iSlot <= kDef.iMaxSlots;
	}

	static const SlotRuleDef* FindSlotRule(const FiefDef& kDef, int iSlot)
	{
		for (size_t i = 0; i < kDef.vSlotRules.size(); ++i)
		{
			if (kDef.vSlotRules[i].iSlot == iSlot)
			{
				return &kDef.vSlotRules[i];
			}
		}
		return nullptr;
	}

	static const CountyDef* FindCounty(const FiefDef& kDef, const std::string& sCountyKey)
	{
		for (size_t i = 0; i < kDef.vCounties.size(); ++i)
		{
			if (kDef.vCounties[i].sCountyKey == sCountyKey)
			{
				return &kDef.vCounties[i];
			}
		}
		return nullptr;
	}

	static const SlotTitleDef* FindSlotTitle(const FiefDef& kDef, int iSlot, const std::string& sCountyKey)
	{
		for (size_t i = 0; i < kDef.vSlotTitles.size(); ++i)
		{
			const SlotTitleDef& kTitle = kDef.vSlotTitles[i];
			if (kTitle.iSlot == iSlot && (sCountyKey.empty() || kTitle.sCountyKey == sCountyKey))
			{
				return &kTitle;
			}
		}
		return nullptr;
	}

	static bool HasSlotTitles(const FiefDef& kDef, int iSlot)
	{
		for (size_t i = 0; i < kDef.vSlotTitles.size(); ++i)
		{
			if (kDef.vSlotTitles[i].iSlot == iSlot)
			{
				return true;
			}
		}
		return false;
	}

	static bool FindSeatCity(CvPlayer& kPlayer, const FiefDef& kDef, const std::string& sJunKey, CvCity*& pOut)
	{
		pOut = nullptr;
		if (sJunKey.empty())
		{
			return false;
		}
		for (size_t i = 0; i < kDef.vCounties.size(); ++i)
		{
			const CountyDef& kCounty = kDef.vCounties[i];
			if (!kCounty.bIsSeat || kCounty.sJunKey != sJunKey)
			{
				continue;
			}
			const std::string sSeatName = GetLocalizedText(kCounty.sSeatKey.c_str()).c_str();
			int iLoop;
			for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
			{
				if (std::string(pCity->getName().c_str()) == sSeatName)
				{
					pOut = pCity;
					return true;
				}
			}
		}
		return false;
	}

	static bool IsCountyUsed(const State& kState, const std::string& sCountyKey)
	{
		for (std::map<int, PlayerFief::SlotInfo>::const_iterator it = kState.mSlots.begin();
			it != kState.mSlots.end(); ++it)
		{
			if (it->second.sCountyKey == sCountyKey)
			{
				return true;
			}
		}
		return false;
	}

	static bool IsPlotUsed(const State& kState, int iX, int iY)
	{
		for (std::map<int, PlayerFief::SlotInfo>::const_iterator it = kState.mSlots.begin();
			it != kState.mSlots.end(); ++it)
		{
			if (it->second.iPlotX == iX && it->second.iPlotY == iY)
			{
				return true;
			}
		}
		return false;
	}

	static bool IsAdjacentToFief(const State& kState, int iX, int iY)
	{
		for (std::map<int, PlayerFief::SlotInfo>::const_iterator it = kState.mSlots.begin();
			it != kState.mSlots.end(); ++it)
		{
			if (it->second.iPlotX < 0 || it->second.iPlotY < 0)
			{
				continue;
			}
			if (plotDistance(iX, iY, it->second.iPlotX, it->second.iPlotY) <= 1)
			{
				return true;
			}
		}
		return false;
	}
}

void PlayerFief::ResetCache()
{
	g_cache = Cache();
}

int PlayerFief::GetMaxSlots(CvPlayer& kPlayer, const char* szType)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	return pDef ? pDef->iMaxSlots : 0;
}

int PlayerFief::GetUnlockedMax(CvPlayer& kPlayer, const char* szType)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	if (pDef->sChronicle.empty())
	{
		return pDef->iMaxSlots;
	}
	const int iCap = PlayerChronicle::GetTierValue(kPlayer, pDef->sChronicle.c_str(), "HOU_CAP");
	if (iCap <= 0)
	{
		return std::min(1, pDef->iMaxSlots);
	}
	return std::min(pDef->iMaxSlots, iCap);
}

bool PlayerFief::IsSlotUnlocked(CvPlayer& kPlayer, const char* szType, int iSlot)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef || !IsValidSlot(*pDef, iSlot))
	{
		return false;
	}
	if (iSlot == 1)
	{
		return true;
	}
	const SlotRuleDef* pRule = FindSlotRule(*pDef, iSlot);
	if (!pRule)
	{
		return true;
	}
	const int iNormalHou = std::max(0, GetUnlockedMax(kPlayer, szType) - 1);
	return iNormalHou >= pRule->iUnlockNormalHouCount;
}

std::vector<PlayerFief::SlotTitle> PlayerFief::GetSlotTitles(CvPlayer& kPlayer, const char* szType, int iSlot)
{
	std::vector<SlotTitle> vOut;
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return vOut;
	}
	for (size_t i = 0; i < pDef->vSlotTitles.size(); ++i)
	{
		const SlotTitleDef& kDef = pDef->vSlotTitles[i];
		if (kDef.iSlot == iSlot)
		{
			SlotTitle kTitle;
			kTitle.iSlot = kDef.iSlot;
			kTitle.iTitleIndex = kDef.iTitleIndex;
			kTitle.sCountyKey = kDef.sCountyKey;
			kTitle.sTitleKey = kDef.sTitleKey;
			vOut.push_back(kTitle);
		}
	}
	return vOut;
}

std::vector<PlayerFief::Candidate> PlayerFief::GetCandidates(CvPlayer& kPlayer, const char* szType, int iSlot,
	int iMaxGroups, int iMaxPerGroup)
{
	std::vector<Candidate> vOut;
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef || !IsValidSlot(*pDef, iSlot) || !IsSlotUnlocked(kPlayer, szType, iSlot))
	{
		return vOut;
	}
	const int iGroupsLimit = iMaxGroups > 0 ? iMaxGroups : std::max(1, pDef->iEnfeoffMaxGroups);
	const int iPerGroupLimit = iMaxPerGroup > 0 ? iMaxPerGroup : std::max(1, pDef->iEnfeoffMaxPerGroup);
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (!pState)
	{
		return vOut;
	}

	std::set<long long> sUsedPlots;
	std::set<std::string> sUsedCounties;
	for (std::map<int, SlotInfo>::const_iterator it = pState->mSlots.begin(); it != pState->mSlots.end(); ++it)
	{
		if (!it->second.sCountyKey.empty())
		{
			sUsedCounties.insert(it->second.sCountyKey);
		}
		if (it->second.iPlotX >= 0 && it->second.iPlotY >= 0)
		{
			sUsedPlots.insert((long long)it->second.iPlotX * 10000 + it->second.iPlotY);
		}
	}

	std::vector<CvPlot*> vFreePlots;
	for (int i = 0; i < GC.getMap().numPlots(); ++i)
	{
		CvPlot* pPlot = GC.getMap().plotByIndex(i);
		if (!pPlot || (int)pPlot->getOwner() != kPlayer.GetID())
		{
			continue;
		}
		if (pPlot->isCity() || pPlot->isWater() || pPlot->isMountain())
		{
			continue;
		}
		if ((int)pPlot->getImprovementType() != (int)NO_IMPROVEMENT)
		{
			continue;
		}
		if (sUsedPlots.find((long long)pPlot->getX() * 10000 + pPlot->getY()) != sUsedPlots.end())
		{
			continue;
		}
		if (pDef->bEnfeoffNoAdjacent && IsAdjacentToFief(*pState, pPlot->getX(), pPlot->getY()))
		{
			continue;
		}
		vFreePlots.push_back(pPlot);
	}
	if (vFreePlots.empty())
	{
		return vOut;
	}

	std::map<std::string, std::pair<std::string, std::string>> mSeatByName;
	for (size_t i = 0; i < pDef->vCounties.size(); ++i)
	{
		const CountyDef& kCounty = pDef->vCounties[i];
		if (!kCounty.bIsSeat)
		{
			continue;
		}
		const std::string sName = GetLocalizedText(kCounty.sSeatKey.c_str()).c_str();
		if (mSeatByName.find(sName) == mSeatByName.end())
		{
			mSeatByName[sName] = std::make_pair(kCounty.sJunKey, kCounty.sSeatKey);
		}
	}
	struct SeatInfo
	{
		std::string sJunKey;
		std::string sSeatKey;
		int iX;
		int iY;
	};
	std::vector<SeatInfo> vSeats;
	std::set<std::string> sSeenJuns;
	int iCityLoop;
	for (CvCity* pCity = kPlayer.firstCity(&iCityLoop); pCity != NULL; pCity = kPlayer.nextCity(&iCityLoop))
	{
		const std::string sName = pCity->getName().c_str();
		std::map<std::string, std::pair<std::string, std::string>>::const_iterator it = mSeatByName.find(sName);
		if (it == mSeatByName.end() || sSeenJuns.find(it->second.first) != sSeenJuns.end())
		{
			continue;
		}
		sSeenJuns.insert(it->second.first);
		SeatInfo kSeat;
		kSeat.sJunKey = it->second.first;
		kSeat.sSeatKey = it->second.second;
		kSeat.iX = pCity->getX();
		kSeat.iY = pCity->getY();
		vSeats.push_back(kSeat);
	}
	std::sort(vSeats.begin(), vSeats.end(), [](const SeatInfo& a, const SeatInfo& b)
	{
		return a.sJunKey < b.sJunKey;
	});

	std::set<long long> sClaimed;
	int iGroups = 0;
	const bool bTitleSlot = HasSlotTitles(*pDef, iSlot);
	for (size_t iSeat = 0; iSeat < vSeats.size() && iGroups < iGroupsLimit; ++iSeat)
	{
		const SeatInfo& kSeat = vSeats[iSeat];
		std::vector<std::string> vPool;
		if (bTitleSlot)
		{
			for (size_t iTitle = 0; iTitle < pDef->vSlotTitles.size(); ++iTitle)
			{
				if (pDef->vSlotTitles[iTitle].iSlot == iSlot)
				{
					vPool.push_back(pDef->vSlotTitles[iTitle].sCountyKey);
					break;
				}
			}
		}
		else
		{
			for (size_t iCounty = 0; iCounty < pDef->vCounties.size(); ++iCounty)
			{
				const CountyDef& kCounty = pDef->vCounties[iCounty];
				if (kCounty.bIsSeat || kCounty.sJunKey != kSeat.sJunKey)
				{
					continue;
				}
				if (sUsedCounties.find(kCounty.sCountyKey) == sUsedCounties.end())
				{
					vPool.push_back(kCounty.sCountyKey);
				}
			}
		}
		if (vPool.empty())
		{
			continue;
		}
		struct Hit
		{
			CvPlot* pPlot;
			int iDist;
		};
		std::vector<Hit> vHits;
		for (size_t iPlot = 0; iPlot < vFreePlots.size(); ++iPlot)
		{
			CvPlot* pPlot = vFreePlots[iPlot];
			const long long iKey = (long long)pPlot->getX() * 10000 + pPlot->getY();
			if (sClaimed.find(iKey) != sClaimed.end())
			{
				continue;
			}
			const int iDist = plotDistance(kSeat.iX, kSeat.iY, pPlot->getX(), pPlot->getY());
			if (iDist <= pDef->iEnfeoffRing)
			{
				Hit kHit;
				kHit.pPlot = pPlot;
				kHit.iDist = iDist;
				vHits.push_back(kHit);
			}
		}
		std::sort(vHits.begin(), vHits.end(), [](const Hit& a, const Hit& b)
		{
			if (a.iDist != b.iDist) return a.iDist < b.iDist;
			if (a.pPlot->getX() != b.pPlot->getX()) return a.pPlot->getX() < b.pPlot->getX();
			return a.pPlot->getY() < b.pPlot->getY();
		});
		int iItems = 0;
		for (size_t iHit = 0; iHit < vHits.size() && iItems < iPerGroupLimit; ++iHit)
		{
			const Hit& kHit = vHits[iHit];
			std::string sCountyKey;
			if (bTitleSlot)
			{
				sCountyKey = vPool[0];
			}
			else
			{
				if (iHit >= vPool.size())
				{
					break;
				}
				sCountyKey = vPool[iHit];
			}
			const long long iKey = (long long)kHit.pPlot->getX() * 10000 + kHit.pPlot->getY();
			sClaimed.insert(iKey);
			Candidate kCandidate;
			kCandidate.iX = kHit.pPlot->getX();
			kCandidate.iY = kHit.pPlot->getY();
			kCandidate.iDist = kHit.iDist;
			kCandidate.sJunKey = kSeat.sJunKey;
			kCandidate.sSeatKey = kSeat.sSeatKey;
			kCandidate.sCountyKey = sCountyKey;
			vOut.push_back(kCandidate);
			++iItems;
		}
		if (iItems > 0)
		{
			++iGroups;
		}
	}
	return vOut;
}

bool PlayerFief::CanEnfeoff(CvPlayer& kPlayer, const char* szType, int iUnitID, int iSlot, std::string& sWhy)
{
	sWhy = "OK";
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		sWhy = "NOFIEF";
		return false;
	}
	if (!IsValidSlot(*pDef, iSlot))
	{
		sWhy = "BADSLOT";
		return false;
	}
	CvUnit* pUnit = kPlayer.getUnit(iUnitID);
	if (!pUnit || pUnit->IsDead())
	{
		sWhy = "NOUNIT";
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (!pState)
	{
		sWhy = "NOFIEF";
		return false;
	}
	if (pState->mSlots.find(iSlot) != pState->mSlots.end())
	{
		sWhy = "OCCUPIED";
		return false;
	}
	for (std::map<int, SlotInfo>::const_iterator it = pState->mSlots.begin(); it != pState->mSlots.end(); ++it)
	{
		if (it->second.iFounder == iUnitID)
		{
			sWhy = "ALREADY";
			return false;
		}
	}
	if (!IsSlotUnlocked(kPlayer, szType, iSlot))
	{
		sWhy = "CHRONICLE";
		return false;
	}
	if (GetCount(kPlayer, szType) >= GetUnlockedMax(kPlayer, szType))
	{
		sWhy = "FULL";
		return false;
	}
	const SlotRuleDef* pRule = FindSlotRule(*pDef, iSlot);
	if (!pRule)
	{
		return true;
	}
	if (pRule->iRequiredUnitType >= 0 && (int)pUnit->getUnitType() != pRule->iRequiredUnitType)
	{
		sWhy = "NOTJINJUN";
		return false;
	}
	if (pRule->iForbiddenUnitType >= 0 && (int)pUnit->getUnitType() == pRule->iForbiddenUnitType)
	{
		sWhy = "JINJUNONLY";
		return false;
	}
	int iMIL = 0;
	if (!pDef->sRankLadder.empty())
	{
		iMIL = PromotionRank::GetRank(*pUnit, pDef->sRankLadder.c_str());
	}
	int iWU = 0;
	if (!pDef->sSecondaryRankLadder.empty())
	{
		iWU = PromotionRank::GetRank(*pUnit, pDef->sSecondaryRankLadder.c_str());
	}
	const int iReqMIL = pRule->iRequiredMILRank;
	const int iReqWU = pRule->iRequiredWURank;
	if (pRule->bRequireAnyRank)
	{
		if (iReqMIL > 0 && iReqWU > 0)
		{
			if (iMIL < iReqMIL && iWU < iReqWU)
			{
				sWhy = "LOWRANK";
				return false;
			}
		}
		else if (iReqMIL > 0 && iMIL < iReqMIL)
		{
			sWhy = "LOWRANK";
			return false;
		}
		else if (iReqWU > 0 && iWU < iReqWU)
		{
			sWhy = "LOWRANK";
			return false;
		}
	}
	else
	{
		if ((iReqMIL > 0 && iMIL < iReqMIL) || (iReqWU > 0 && iWU < iReqWU))
		{
			sWhy = "LOWRANK";
			return false;
		}
	}
	return true;
}

bool PlayerFief::Enfeoff(CvPlayer& kPlayer, const char* szType, int iUnitID, int iSlot,
	int iX, int iY, const char* szCountyKey, const char* szJunKey, std::string& sWhy)
{
	if (!CanEnfeoff(kPlayer, szType, iUnitID, iSlot, sWhy))
	{
		return false;
	}
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	CvPlot* pPlot = GC.getMap().plot(iX, iY);
	if (!pPlot)
	{
		sWhy = "NOPLOT";
		return false;
	}
	if ((int)pPlot->getOwner() != kPlayer.GetID())
	{
		sWhy = "NOTMINE";
		return false;
	}
	if (pPlot->isCity())
	{
		sWhy = "CITY";
		return false;
	}
	if (pPlot->isWater() || pPlot->isMountain())
	{
		sWhy = "BADPLOT";
		return false;
	}
	if ((int)pPlot->getImprovementType() != (int)NO_IMPROVEMENT)
	{
		sWhy = "IMPROVED";
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (!pState)
	{
		sWhy = "NOFIEF";
		return false;
	}
	if (IsPlotUsed(*pState, iX, iY))
	{
		sWhy = "USEDPLOT";
		return false;
	}
	if (pDef->bEnfeoffNoAdjacent && IsAdjacentToFief(*pState, iX, iY))
	{
		sWhy = "ADJACENT";
		return false;
	}
	std::string sCounty = szCountyKey ? szCountyKey : "";
	std::string sJun = szJunKey ? szJunKey : "";
	const bool bTitleSlot = HasSlotTitles(*pDef, iSlot);
	if (bTitleSlot)
	{
		const SlotTitleDef* pTitle = FindSlotTitle(*pDef, iSlot, sCounty);
		if (!pTitle)
		{
			sWhy = "BADCOUNTY";
			return false;
		}
		if (sCounty.empty())
		{
			sCounty = pTitle->sCountyKey;
		}
		if (sJun.empty())
		{
			sWhy = "BADJUN";
			return false;
		}
		if (IsCountyUsed(*pState, sCounty))
		{
			sWhy = "USEDCOUNTY";
			return false;
		}
	}
	else
	{
		const CountyDef* pCounty = FindCounty(*pDef, sCounty);
		if (!pCounty || pCounty->bIsSeat)
		{
			sWhy = "BADCOUNTY";
			return false;
		}
		if (!sJun.empty() && pCounty->sJunKey != sJun)
		{
			sWhy = "BADJUN";
			return false;
		}
		if (sJun.empty())
		{
			sJun = pCounty->sJunKey;
		}
		if (IsCountyUsed(*pState, sCounty))
		{
			sWhy = "USEDCOUNTY";
			return false;
		}
	}
	CvCity* pSeat = nullptr;
	if (!FindSeatCity(kPlayer, *pDef, sJun, pSeat) || !pSeat)
	{
		sWhy = "BADJUN";
		return false;
	}
	if (plotDistance(iX, iY, pSeat->getX(), pSeat->getY()) > pDef->iEnfeoffRing)
	{
		sWhy = "OUTOFRANGE";
		return false;
	}
	CvUnit* pUnit = kPlayer.getUnit(iUnitID);
	if (!pUnit)
	{
		sWhy = "NOUNIT";
		return false;
	}
	SlotInfo kSlot;
	kSlot.iSlot = iSlot;
	kSlot.sCountyKey = sCounty;
	kSlot.sJunKey = sJun;
	kSlot.iPlotX = iX;
	kSlot.iPlotY = iY;
	kSlot.iFounder = iUnitID;
	kSlot.iFounderType = (int)pUnit->getUnitType();
	kSlot.sState = "NORMAL";
	kSlot.iLostTurn = 0;
	SanitizeSlot(*pDef, kSlot);
	pState->mSlots[iSlot] = kSlot;
	SaveStates(kPlayer, kStates);
	if (pDef->iValidateImprovement >= 0)
	{
		pPlot->setImprovementType((ImprovementTypes)pDef->iValidateImprovement);
	}
	if (!pDef->sChronicle.empty())
	{
		if (PlayerChronicle::RecordEnfeoffment(kPlayer, pDef->sChronicle.c_str(), iSlot))
		{
			PlayerChronicle::AddCounter(kPlayer, pDef->sChronicle.c_str(), "WAR_HOU", 1);
			CvString sContext = GetLocalizedText(sCounty.c_str());
			PlayerChronicle::AddLog(kPlayer, pDef->sChronicle.c_str(), "W", "WAR_HOU", sContext.c_str());
		}
	}
	const bool bChanged = Validate(kPlayer, szType);
	if (!bChanged)
	{
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerFiefChanged, (int)kPlayer.GetID(), pDef->sType.c_str());
	}
	return true;
}

bool PlayerFief::Repair(CvPlayer& kPlayer, const char* szType, int iSlot, std::string& sWhy)
{
	sWhy = "OK";
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		sWhy = "NOFIEF";
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (!pState)
	{
		sWhy = "NOFIEF";
		return false;
	}
	std::map<int, SlotInfo>::iterator it = pState->mSlots.find(iSlot);
	if (it == pState->mSlots.end())
	{
		sWhy = "EMPTY";
		return false;
	}
	if (it->second.sState != pDef->sRepairState)
	{
		sWhy = "STATE";
		return false;
	}
	CvPlot* pPlot = GC.getMap().plot(it->second.iPlotX, it->second.iPlotY);
	if (!pPlot || (int)pPlot->getOwner() != kPlayer.GetID())
	{
		sWhy = "PLOT";
		return false;
	}
	if (kPlayer.GetTreasury()->GetGold() < pDef->iRepairCost)
	{
		sWhy = "GOLD";
		return false;
	}
	it->second.sState = "NORMAL";
	it->second.iLostTurn = 0;
	SaveStates(kPlayer, kStates);
	pPlot->SetImprovementPillaged(false);
	const bool bChanged = Validate(kPlayer, szType);
	kPlayer.GetTreasury()->ChangeGold(-pDef->iRepairCost);
	if (!bChanged)
	{
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerFiefChanged, (int)kPlayer.GetID(), pDef->sType.c_str());
	}
	return true;
}

bool PlayerFief::CanStrip(CvPlayer& kPlayer, const char* szType, int iSlot)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (!pState)
	{
		return false;
	}
	std::map<int, SlotInfo>::const_iterator it = pState->mSlots.find(iSlot);
	return it != pState->mSlots.end() && it->second.sState == pDef->sStripState;
}

bool PlayerFief::Strip(CvPlayer& kPlayer, const char* szType, int iSlot, std::string& sWhy)
{
	sWhy = "OK";
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		sWhy = "NOFIEF";
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (!pState)
	{
		sWhy = "NOFIEF";
		return false;
	}
	std::map<int, SlotInfo>::iterator it = pState->mSlots.find(iSlot);
	if (it == pState->mSlots.end())
	{
		sWhy = "EMPTY";
		return false;
	}
	if (it->second.sState != pDef->sStripState)
	{
		sWhy = "STATE";
		return false;
	}
	pState->mSlots.erase(it);
	SaveStates(kPlayer, kStates);
	GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerFiefChanged, (int)kPlayer.GetID(), pDef->sType.c_str());
	return true;
}

void PlayerFief::AI_DoTurn(CvPlayer& kPlayer)
{
	if (!kPlayer.isAlive() || kPlayer.isHuman() || kPlayer.isMinorCiv() || kPlayer.isBarbarian())
	{
		return;
	}
	EnsureCache();
	for (size_t i = 0; i < g_cache.vFiefs.size(); ++i)
	{
		const FiefDef& kDef = g_cache.vFiefs[i];
		if (!kDef.bAIEnfeoff && !kDef.bAIRepair && !kDef.bAIStrip)
		{
			continue;
		}
		if (!FindFiefForPlayer(kPlayer, kDef.sType.c_str()))
		{
			continue;
		}
		const std::vector<SlotInfo> vSlots = GetSlots(kPlayer, kDef.sType.c_str());
		if (kDef.bAIStrip)
		{
			for (size_t s = 0; s < vSlots.size(); ++s)
			{
				if (vSlots[s].sState == kDef.sStripState)
				{
					std::string sWhy;
					Strip(kPlayer, kDef.sType.c_str(), vSlots[s].iSlot, sWhy);
					break;
				}
			}
		}
		if (kDef.bAIRepair)
		{
			for (size_t s = 0; s < vSlots.size(); ++s)
			{
				if (vSlots[s].sState == kDef.sRepairState)
				{
					std::string sWhy;
					if (Repair(kPlayer, kDef.sType.c_str(), vSlots[s].iSlot, sWhy))
					{
						break;
					}
				}
			}
		}
		if (kDef.bAIEnfeoff && GetCount(kPlayer, kDef.sType.c_str()) < GetUnlockedMax(kPlayer, kDef.sType.c_str()))
		{
			for (int iSlot = 1; iSlot <= kDef.iMaxSlots; ++iSlot)
			{
				if (!IsSlotUnlocked(kPlayer, kDef.sType.c_str(), iSlot))
				{
					continue;
				}
				SlotInfo kExisting;
				if (GetSlot(kPlayer, kDef.sType.c_str(), iSlot, kExisting))
				{
					continue;
				}
				bool bDone = false;
				int iUnitLoop;
				for (CvUnit* pUnit = kPlayer.firstUnit(&iUnitLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iUnitLoop))
				{
					if (pUnit->IsDead())
					{
						continue;
					}
					std::string sWhy;
					if (!CanEnfeoff(kPlayer, kDef.sType.c_str(), pUnit->GetID(), iSlot, sWhy))
					{
						continue;
					}
					const std::vector<Candidate> vCandidates = GetCandidates(kPlayer, kDef.sType.c_str(), iSlot, 0, 0);
					if (vCandidates.empty())
					{
						break;
					}
					const Candidate& kCandidate = vCandidates[0];
					if (Enfeoff(kPlayer, kDef.sType.c_str(), pUnit->GetID(), iSlot,
						kCandidate.iX, kCandidate.iY, kCandidate.sCountyKey.c_str(), kCandidate.sJunKey.c_str(), sWhy))
					{
						bDone = true;
					}
					break;
				}
				if (bDone)
				{
					break;
				}
			}
		}
	}
}

int PlayerFief::GetCount(CvPlayer& kPlayer, const char* szType)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	int iCount = 0;
	for (std::map<int, SlotInfo>::const_iterator it = pState->mSlots.begin(); it != pState->mSlots.end(); ++it)
	{
		if (IsValidSlot(*pDef, it->first))
		{
			++iCount;
		}
	}
	return iCount;
}

std::vector<PlayerFief::SlotInfo> PlayerFief::GetSlots(CvPlayer& kPlayer, const char* szType)
{
	std::vector<SlotInfo> vOut;
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return vOut;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	for (std::map<int, SlotInfo>::const_iterator it = pState->mSlots.begin(); it != pState->mSlots.end(); ++it)
	{
		if (IsValidSlot(*pDef, it->first))
		{
			vOut.push_back(it->second);
		}
	}
	return vOut;
}

bool PlayerFief::GetSlot(CvPlayer& kPlayer, const char* szType, int iSlot, SlotInfo& kOut)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef || !IsValidSlot(*pDef, iSlot))
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	std::map<int, SlotInfo>::const_iterator it = pState->mSlots.find(iSlot);
	if (it == pState->mSlots.end())
	{
		return false;
	}
	kOut = it->second;
	return true;
}

bool PlayerFief::SetSlot(CvPlayer& kPlayer, const char* szType, const SlotInfo& kSlot)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef || !IsValidSlot(*pDef, kSlot.iSlot))
	{
		return false;
	}
	SlotInfo kCopy = kSlot;
	SanitizeSlot(*pDef, kCopy);
	if (kCopy.iSlot < 1)
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	pState->mSlots[kCopy.iSlot] = kCopy;
	SaveStates(kPlayer, kStates);
	return true;
}

bool PlayerFief::ClearSlot(CvPlayer& kPlayer, const char* szType, int iSlot)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef || !IsValidSlot(*pDef, iSlot))
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	const bool bExisted = pState->mSlots.erase(iSlot) > 0;
	if (bCreated || bExisted)
	{
		SaveStates(kPlayer, kStates);
	}
	return bExisted;
}

int PlayerFief::FindSlotByFounder(CvPlayer& kPlayer, const char* szType, int iUnit)
{
	if (iUnit < 0)
	{
		return 0;
	}
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	for (std::map<int, SlotInfo>::const_iterator it = pState->mSlots.begin(); it != pState->mSlots.end(); ++it)
	{
		if (IsValidSlot(*pDef, it->first) && it->second.iFounder == iUnit)
		{
			return it->first;
		}
	}
	return 0;
}

namespace
{
	static void EnsureFiefRank(CvPlayer& kPlayer, const FiefDef& kDef, PlayerFief::SlotInfo& kSlot, bool& bChanged)
	{
		if (kDef.iMaintainRank <= 0 || kDef.sRankLadder.empty() || kSlot.iFounder < 0)
		{
			return;
		}
		CvUnit* pUnit = kPlayer.getUnit(kSlot.iFounder);
		if (!pUnit)
		{
			return;
		}
		if (kSlot.iFounderType > 0 && (int)pUnit->getUnitType() != kSlot.iFounderType)
		{
			return;
		}
		const int iRank = PromotionRank::GetRank(*pUnit, kDef.sRankLadder.c_str());
		if (iRank < kDef.iMaintainRank)
		{
			if (PromotionRank::GrantRank(*pUnit, kDef.sRankLadder.c_str(), kDef.iMaintainRank, PromotionRank::REASON_GRANT))
			{
				bChanged = true;
			}
		}
	}

	static void RevokeFiefRank(CvPlayer& kPlayer, const FiefDef& kDef, PlayerFief::SlotInfo& kSlot, bool& bChanged)
	{
		if (kDef.iMaintainRank <= 0 || kDef.sRankLadder.empty() || kSlot.iFounder < 0)
		{
			return;
		}
		CvUnit* pUnit = kPlayer.getUnit(kSlot.iFounder);
		if (!pUnit)
		{
			return;
		}
		if (kSlot.iFounderType > 0 && (int)pUnit->getUnitType() != kSlot.iFounderType)
		{
			return;
		}
		const int iRank = PromotionRank::GetRank(*pUnit, kDef.sRankLadder.c_str());
		if (iRank >= kDef.iMaintainRank)
		{
			if (PromotionRank::RevokeRank(*pUnit, kDef.sRankLadder.c_str(), kDef.iMaintainRank, PromotionRank::REASON_REVOKE))
			{
				bChanged = true;
			}
		}
	}
}

void PlayerFief::ValidateAll(CvPlayer& kPlayer)
{
	if (!kPlayer.isAlive() || kPlayer.isMinorCiv() || kPlayer.isBarbarian())
	{
		return;
	}
	EnsureCache();
	for (size_t i = 0; i < g_cache.vFiefs.size(); ++i)
	{
		const FiefDef& kDef = g_cache.vFiefs[i];
		if (kDef.iValidateImprovement == -1 && kDef.iMaintainRank <= 0)
		{
			continue;
		}
		if (!FindFiefForPlayer(kPlayer, kDef.sType.c_str()))
		{
			continue;
		}
		Validate(kPlayer, kDef.sType.c_str());
	}
}

bool PlayerFief::Validate(CvPlayer& kPlayer, const char* szType)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	bool bChanged = false;
	const int iTurn = GC.getGame().getGameTurn();
	for (std::map<int, PlayerFief::SlotInfo>::iterator it = pState->mSlots.begin();
		it != pState->mSlots.end(); ++it)
	{
		if (!IsValidSlot(*pDef, it->first))
		{
			continue;
		}
		PlayerFief::SlotInfo& kSlot = it->second;
		std::string sNewState = "NORMAL";
		CvPlot* pPlot = GC.getMap().plot(kSlot.iPlotX, kSlot.iPlotY);
		if (!pPlot || (int)pPlot->getOwner() != kPlayer.GetID())
		{
			sNewState = "LOST";
		}
		else if (pDef->iValidateImprovement == -2
			|| (pDef->iValidateImprovement >= 0
				&& (int)pPlot->getImprovementType() != pDef->iValidateImprovement))
		{
			sNewState = "LOST";
		}
		else if (pPlot->IsImprovementPillaged())
		{
			sNewState = "PILLAGED";
		}
		if (sNewState != kSlot.sState)
		{
			kSlot.sState = sNewState;
			kSlot.iLostTurn = (sNewState == "LOST") ? iTurn : 0;
			bChanged = true;
		}
		if (kSlot.sState == "LOST")
		{
			RevokeFiefRank(kPlayer, *pDef, kSlot, bChanged);
		}
		else if (kSlot.sState == "NORMAL")
		{
			EnsureFiefRank(kPlayer, *pDef, kSlot, bChanged);
		}
	}
	if (bCreated || bChanged)
	{
		SaveStates(kPlayer, kStates);
	}
	if (bChanged)
	{
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerFiefChanged, (int)kPlayer.GetID(), pDef->sType.c_str());
	}
	return bChanged;
}
