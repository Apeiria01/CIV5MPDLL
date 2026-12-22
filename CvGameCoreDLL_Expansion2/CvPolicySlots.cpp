#include "CvGameCoreDLLPCH.h"
#include "CvPolicySlots.h"
#include "CvPlayer.h"
#include "CvUnit.h"
#include "CvGlobals.h"
#include "CvGame.h"
#include "CvMinorCivAI.h"
#include "CvPlayerChronicle.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	struct OptionDef
	{
		int iOptionIndex;
		int iPolicyType;
		int iUnlockTier;
		int iSortOrder;
		bool bPassive;
	};

	struct UnlockDef
	{
		int iOrder;
		std::string sKind;
		std::string sKey;
		int iThreshold;
	};

	struct BaselineDef
	{
		int iSlot;
		int iOptionIndex;
		int iRequiredTier;
	};

	struct TurnEffectDef
	{
		int iPolicyType;
		std::string sEffectType;
		std::string sYieldType;
		int iValue;
	};

	struct PromotionSyncDef
	{
		int iPolicyType;
		int iPromotionType;
		int iUnitCombatType;
		bool bUnitCombatTypeSpecified;

		PromotionSyncDef() : iPolicyType(-1), iPromotionType(-1), iUnitCombatType(-1), bUnitCombatTypeSpecified(false) {}
	};

	struct LegacyKeyDef
	{
		std::string sKind;
		std::string sPrefix;
	};

	struct SetDef
	{
		std::string sType;
		std::string sChronicleType;
		int iBaseCapacity;
		int iMaxSlots;
		std::vector<OptionDef> vOptions;
		std::vector<UnlockDef> vUnlocks;
		std::vector<BaselineDef> vBaselines;
		std::vector<TurnEffectDef> vTurnEffects;
		std::vector<PromotionSyncDef> vPromotionSync;
		std::vector<LegacyKeyDef> vLegacyKeys;
	};

	struct Cache
	{
		bool bLoaded;
		std::vector<SetDef> vSets;
		std::map<std::string, int> mSetByType;
		Cache() : bLoaded(false) {}
	};

	struct State
	{
		int aiSlots[4];
		int iBaselineProgress;
		bool bInitialized;
		State() : iBaselineProgress(0), bInitialized(false)
		{
			for (int i = 0; i < 4; ++i) aiSlots[i] = -1;
		}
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

	static int FindSetIndex(const std::string& sType)
	{
		std::map<std::string, int>::const_iterator it = g_cache.mSetByType.find(sType);
		return it == g_cache.mSetByType.end() ? -1 : it->second;
	}

	static const SetDef* FindSet(const char* szType)
	{
		if (!szType)
		{
			return nullptr;
		}
		const int iIndex = FindSetIndex(szType);
		return iIndex < 0 ? nullptr : &g_cache.vSets[iIndex];
	}

	static void LoadCacheInternal()
	{
		g_cache = Cache();
		Database::Connection* pDB = GC.GetGameDatabase();
		if (!pDB)
		{
			return;
		}
		Database::Results kSets;
		if (pDB->SelectAll(kSets, "PolicySlotSets"))
		{
			while (kSets.Step())
			{
				SetDef kSet;
				kSet.sType = GetTextOrEmpty(kSets, "Type");
				kSet.sChronicleType = GetTextOrEmpty(kSets, "ChronicleType");
				kSet.iBaseCapacity = kSets.GetInt("BaseCapacity");
				kSet.iMaxSlots = kSets.GetInt("MaxSlots");
				if (!kSet.sType.empty())
				{
					g_cache.mSetByType[kSet.sType] = (int)g_cache.vSets.size();
					g_cache.vSets.push_back(kSet);
				}
			}
		}
		Database::Results kOptions;
		if (pDB->SelectAll(kOptions, "PolicySlotSet_Options"))
		{
			while (kOptions.Step())
			{
				const int iSet = FindSetIndex(GetTextOrEmpty(kOptions, "SetType"));
				if (iSet < 0) continue;
				OptionDef kRow;
				kRow.iOptionIndex = kOptions.GetInt("OptionIndex");
				kRow.iPolicyType = GC.getInfoTypeForString(GetTextOrEmpty(kOptions, "PolicyType").c_str(), true);
				kRow.iUnlockTier = kOptions.GetInt("UnlockTier");
				kRow.iSortOrder = kOptions.GetInt("SortOrder");
				kRow.bPassive = kOptions.GetInt("Passive") != 0;
				if (kRow.iPolicyType >= 0)
				{
					g_cache.vSets[iSet].vOptions.push_back(kRow);
				}
			}
		}
		Database::Results kUnlocks;
		if (pDB->SelectAll(kUnlocks, "PolicySlotSet_Unlocks"))
		{
			while (kUnlocks.Step())
			{
				const int iSet = FindSetIndex(GetTextOrEmpty(kUnlocks, "SetType"));
				if (iSet < 0) continue;
				UnlockDef kRow;
				kRow.iOrder = kUnlocks.GetInt("UnlockOrder");
				kRow.sKind = GetTextOrEmpty(kUnlocks, "Kind");
				kRow.sKey = GetTextOrEmpty(kUnlocks, "UnlockKey");
				kRow.iThreshold = kUnlocks.GetInt("Threshold");
				if (!kRow.sKind.empty())
				{
					g_cache.vSets[iSet].vUnlocks.push_back(kRow);
				}
			}
		}
		Database::Results kBaseline;
		if (pDB->SelectAll(kBaseline, "PolicySlotSet_Baseline"))
		{
			while (kBaseline.Step())
			{
				const int iSet = FindSetIndex(GetTextOrEmpty(kBaseline, "SetType"));
				if (iSet < 0) continue;
				BaselineDef kRow;
				kRow.iSlot = kBaseline.GetInt("SlotNumber");
				kRow.iOptionIndex = kBaseline.GetInt("OptionIndex");
				kRow.iRequiredTier = kBaseline.GetInt("RequiredTier");
				g_cache.vSets[iSet].vBaselines.push_back(kRow);
			}
		}
		Database::Results kEffects;
		if (pDB->SelectAll(kEffects, "PolicySlotSet_TurnEffects"))
		{
			while (kEffects.Step())
			{
				const int iSet = FindSetIndex(GetTextOrEmpty(kEffects, "SetType"));
				if (iSet < 0) continue;
				TurnEffectDef kRow;
				kRow.iPolicyType = GC.getInfoTypeForString(GetTextOrEmpty(kEffects, "PolicyType").c_str(), true);
				kRow.sEffectType = GetTextOrEmpty(kEffects, "EffectType");
				kRow.sYieldType = GetTextOrEmpty(kEffects, "YieldType");
				kRow.iValue = kEffects.GetInt("Value");
				if (kRow.iPolicyType >= 0 && !kRow.sEffectType.empty())
				{
					g_cache.vSets[iSet].vTurnEffects.push_back(kRow);
				}
			}
		}
		Database::Results kPromoSync;
		if (pDB->SelectAll(kPromoSync, "PolicySlotSet_PromotionSync"))
		{
			while (kPromoSync.Step())
			{
				const int iSet = FindSetIndex(GetTextOrEmpty(kPromoSync, "SetType"));
				if (iSet < 0) continue;
				PromotionSyncDef kRow;
				kRow.iPolicyType = GC.getInfoTypeForString(GetTextOrEmpty(kPromoSync, "PolicyType").c_str(), true);
				kRow.iPromotionType = GC.getInfoTypeForString(GetTextOrEmpty(kPromoSync, "PromotionType").c_str(), true);
				const std::string sCombat = GetTextOrEmpty(kPromoSync, "UnitCombatType");
				kRow.bUnitCombatTypeSpecified = !sCombat.empty();
				kRow.iUnitCombatType = sCombat.empty() ? -1 : GC.getInfoTypeForString(sCombat.c_str(), true);
				if (kRow.bUnitCombatTypeSpecified && kRow.iUnitCombatType < 0)
				{
					continue;
				}
				if (kRow.iPolicyType >= 0 && kRow.iPromotionType >= 0)
				{
					g_cache.vSets[iSet].vPromotionSync.push_back(kRow);
				}
			}
		}
		Database::Results kLegacy;
		if (pDB->SelectAll(kLegacy, "PolicySlotSet_LegacyKeys"))
		{
			while (kLegacy.Step())
			{
				const int iSet = FindSetIndex(GetTextOrEmpty(kLegacy, "SetType"));
				if (iSet < 0) continue;
				LegacyKeyDef kRow;
				kRow.sKind = GetTextOrEmpty(kLegacy, "Kind");
				kRow.sPrefix = GetTextOrEmpty(kLegacy, "ScriptPrefix");
				if (!kRow.sKind.empty() && !kRow.sPrefix.empty())
				{
					g_cache.vSets[iSet].vLegacyKeys.push_back(kRow);
				}
			}
		}
		for (size_t i = 0; i < g_cache.vSets.size(); ++i)
		{
			SetDef& kSet = g_cache.vSets[i];
			std::sort(kSet.vOptions.begin(), kSet.vOptions.end(), [](const OptionDef& a, const OptionDef& b)
			{
				if (a.iSortOrder != b.iSortOrder) return a.iSortOrder < b.iSortOrder;
				return a.iOptionIndex < b.iOptionIndex;
			});
			std::sort(kSet.vUnlocks.begin(), kSet.vUnlocks.end(), [](const UnlockDef& a, const UnlockDef& b)
			{
				return a.iOrder < b.iOrder;
			});
			std::sort(kSet.vBaselines.begin(), kSet.vBaselines.end(), [](const BaselineDef& a, const BaselineDef& b)
			{
				return a.iSlot < b.iSlot;
			});
		}
	}

	static void EnsureCache()
	{
		if (g_cache.bLoaded) return;
		LoadCacheInternal();
		if (GC.GetGameDatabase() != nullptr)
		{
			g_cache.bLoaded = true;
		}
	}

	static const OptionDef* FindOption(const SetDef& kSet, int iOptionIndex)
	{
		for (size_t i = 0; i < kSet.vOptions.size(); ++i)
		{
			if (kSet.vOptions[i].iOptionIndex == iOptionIndex) return &kSet.vOptions[i];
		}
		return nullptr;
	}

	static int GetChronicleTier(CvPlayer& kPlayer, const SetDef& kSet)
	{
		if (kSet.sChronicleType.empty()) return 0;
		return PlayerChronicle::GetTier(kPlayer, kSet.sChronicleType.c_str());
	}

	static bool FindScriptSegment(const std::string& sData, const std::string& sPrefix, std::string& sBody)
	{
		if (sPrefix.empty()) return false;
		size_t iSearch = 0;
		while (true)
		{
			const size_t iPos = sData.find(sPrefix, iSearch);
			if (iPos == std::string::npos) return false;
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

	static void MigrateState(CvPlayer& kPlayer, const SetDef& kSet, State& kState)
	{
		const std::string sData = kPlayer.getScriptData();
		if (sData.empty()) return;
		bool bSlotsFound = false;
		bool bInitFound = false;
		for (size_t i = 0; i < kSet.vLegacyKeys.size(); ++i)
		{
			const LegacyKeyDef& kLegacy = kSet.vLegacyKeys[i];
			std::string sBody;
			if (!FindScriptSegment(sData, kLegacy.sPrefix, sBody)) continue;
			if (kLegacy.sKind == "POLICY_SLOTS")
			{
				std::stringstream kSlots(sBody);
				std::string sPiece;
				int iSlot = 0;
				while (std::getline(kSlots, sPiece, ',') && iSlot < 4)
				{
					kState.aiSlots[iSlot++] = atoi(sPiece.c_str());
				}
				bSlotsFound = true;
			}
			else if (kLegacy.sKind == "POLICY_BASE")
			{
				kState.iBaselineProgress = atoi(sBody.c_str());
			}
			else if (kLegacy.sKind == "POLICY_INIT")
			{
				bInitFound = atoi(sBody.c_str()) != 0;
			}
		}
		if (bSlotsFound || bInitFound)
		{
			kState.bInitialized = true;
		}
		else
		{
			kState.bInitialized = true;
			for (int i = 0; i < 4; ++i) kState.aiSlots[i] = -1;
		}
	}

	struct StateMap
	{
		std::map<std::string, State> mStates;
	};

	static StateMap ParseAll(CvPlayer& kPlayer)
	{
		StateMap kMap;
		const std::string sData = kPlayer.getPolicySlotState();
		if (sData.empty()) return kMap;
		bool bInSet = false;
		std::string sCurrent;
		std::istringstream kIn(sData);
		std::string sLine;
		while (std::getline(kIn, sLine))
		{
			sLine = TrimLine(sLine);
			if (sLine.compare(0, 5, "[SET:") == 0 && sLine.size() > 6 && sLine[sLine.size() - 1] == ']')
			{
				sCurrent = sLine.substr(5, sLine.size() - 6);
				kMap.mStates[sCurrent] = State();
				bInSet = true;
				continue;
			}
			if (sLine == "[end]")
			{
				bInSet = false;
				continue;
			}
			if (!bInSet) continue;
			const size_t iEq = sLine.find('=');
			if (iEq == std::string::npos) continue;
			const std::string sKey = sLine.substr(0, iEq);
			const std::string sValue = sLine.substr(iEq + 1);
			State& kState = kMap.mStates[sCurrent];
			if (sKey == "slots")
			{
				std::stringstream kSlots(sValue);
				std::string sPiece;
				int iSlot = 0;
				while (std::getline(kSlots, sPiece, ',') && iSlot < 4)
				{
					kState.aiSlots[iSlot++] = atoi(sPiece.c_str());
				}
			}
			else if (sKey == "base")
			{
				kState.iBaselineProgress = atoi(sValue.c_str());
			}
			else if (sKey == "init")
			{
				kState.bInitialized = atoi(sValue.c_str()) != 0;
			}
		}
		return kMap;
	}

	static std::string SerializeAll(const StateMap& kMap)
	{
		std::ostringstream kOut;
		kOut << "v1\n";
		for (std::map<std::string, State>::const_iterator it = kMap.mStates.begin(); it != kMap.mStates.end(); ++it)
		{
			kOut << "[SET:" << it->first << "]\n";
			kOut << "slots=";
			for (int i = 0; i < 4; ++i)
			{
				if (i > 0) kOut << ",";
				kOut << it->second.aiSlots[i];
			}
			kOut << "\nbase=" << it->second.iBaselineProgress << "\n";
			kOut << "init=" << (it->second.bInitialized ? 1 : 0) << "\n[end]\n";
		}
		return kOut.str();
	}

	static State* EnsureSetState(CvPlayer& kPlayer, const SetDef& kSet, StateMap& kMap, bool& bChanged)
	{
		std::map<std::string, State>::iterator it = kMap.mStates.find(kSet.sType);
		if (it == kMap.mStates.end())
		{
			State kState;
			MigrateState(kPlayer, kSet, kState);
			kMap.mStates[kSet.sType] = kState;
			bChanged = true;
			return &kMap.mStates[kSet.sType];
		}
		return &it->second;
	}

	static void SaveMap(CvPlayer& kPlayer, const StateMap& kMap)
	{
		kPlayer.setPolicySlotState(SerializeAll(kMap));
	}

	static int CountUnlockedCapacity(CvPlayer& kPlayer, const SetDef& kSet)
	{
		int iCap = kSet.iBaseCapacity;
		for (size_t i = 0; i < kSet.vUnlocks.size(); ++i)
		{
			const UnlockDef& kUnlock = kSet.vUnlocks[i];
			bool bUnlocked = false;
			if (kUnlock.sKind == "CHRONICLE_TIER")
			{
				bUnlocked = GetChronicleTier(kPlayer, kSet) >= kUnlock.iThreshold;
			}
			else if (kUnlock.sKind == "CHRONICLE_COUNTER")
			{
				bUnlocked = kSet.sChronicleType.empty() ? false
					: PlayerChronicle::GetCounter(kPlayer, kSet.sChronicleType.c_str(), kUnlock.sKey.c_str()) >= kUnlock.iThreshold;
			}
			else if (kUnlock.sKind == "ALWAYS")
			{
				bUnlocked = true;
			}
			if (bUnlocked) ++iCap;
		}
		if (kSet.iMaxSlots > 0 && iCap > kSet.iMaxSlots) iCap = kSet.iMaxSlots;
		if (iCap > 4) iCap = 4;
		if (iCap < 0) iCap = 0;
		return iCap;
	}

	static int SanitizeSlotOption(CvPlayer& kPlayer, const SetDef& kSet, int iOption)
	{
		if (iOption < 0) return -1;
		const OptionDef* pOption = FindOption(kSet, iOption);
		if (!pOption || pOption->bPassive) return -1;
		if (GetChronicleTier(kPlayer, kSet) < pOption->iUnlockTier) return -1;
		return iOption;
	}

	static bool SanitizeSlots(CvPlayer& kPlayer, const SetDef& kSet, State& kState)
	{
		const int iCap = CountUnlockedCapacity(kPlayer, kSet);
		std::set<int> sSeen;
		bool bChanged = false;
		for (int i = 0; i < 4; ++i)
		{
			int iOption = SanitizeSlotOption(kPlayer, kSet, kState.aiSlots[i]);
			if (i >= iCap || (iOption >= 0 && sSeen.find(iOption) != sSeen.end()))
			{
				iOption = -1;
			}
			if (kState.aiSlots[i] != iOption)
			{
				bChanged = true;
			}
			kState.aiSlots[i] = iOption;
			if (iOption >= 0) sSeen.insert(iOption);
		}
		return bChanged;
	}

	static bool SetPolicyEnabled(CvPlayer& kPlayer, const SetDef& kSet, int iOption, bool bEnabled)
	{
		const OptionDef* pOption = FindOption(kSet, iOption);
		if (!pOption) return false;
		kPlayer.setHasPolicy((PolicyTypes)pOption->iPolicyType, bEnabled, true);
		return true;
	}

	static bool IsOptionActiveRaw(const SetDef& kSet, const State& kState, int iOption)
	{
		for (int i = 0; i < 4; ++i)
		{
			if (kState.aiSlots[i] == iOption) return true;
		}
		return false;
	}

	static bool IsPolicyActive(CvPlayer& kPlayer, const SetDef& kSet, const State& kState, int iPolicyType)
	{
		for (size_t i = 0; i < kSet.vOptions.size(); ++i)
		{
			const OptionDef& kOption = kSet.vOptions[i];
			if (kOption.iPolicyType == iPolicyType)
			{
				if (kOption.bPassive) return true;
				return IsOptionActiveRaw(kSet, kState, kOption.iOptionIndex);
			}
		}
		return false;
	}

	static void ApplyPromotionSync(CvPlayer& kPlayer, const SetDef& kSet, const State& kState)
	{
		if (kSet.vPromotionSync.empty()) return;
		for (size_t r = 0; r < kSet.vPromotionSync.size(); ++r)
		{
			const PromotionSyncDef& kRow = kSet.vPromotionSync[r];
			const bool bActive = IsPolicyActive(kPlayer, kSet, kState, kRow.iPolicyType);
			int iLoop = 0;
			for (CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
			{
				if (!pUnit) continue;
				if (kRow.iUnitCombatType >= 0 && (int)pUnit->getUnitCombatType() != kRow.iUnitCombatType)
				{
					continue;
				}
				pUnit->setHasPromotion((PromotionTypes)kRow.iPromotionType, bActive);
			}
		}
	}
}

void PolicySlots::ResetCache()
{
	g_cache = Cache();
}

std::vector<PolicySlots::OptionInfo> PolicySlots::GetOptions(CvPlayer& kPlayer, const char* szSetType)
{
	std::vector<OptionInfo> vOut;
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return vOut;
	for (size_t i = 0; i < pSet->vOptions.size(); ++i)
	{
		const OptionDef& kOption = pSet->vOptions[i];
		OptionInfo kInfo;
		kInfo.iOptionIndex = kOption.iOptionIndex;
		kInfo.sPolicyType = GC.getPolicyInfo((PolicyTypes)kOption.iPolicyType) ? GC.getPolicyInfo((PolicyTypes)kOption.iPolicyType)->GetType() : "";
		kInfo.iUnlockTier = kOption.iUnlockTier;
		kInfo.iSortOrder = kOption.iSortOrder;
		kInfo.bPassive = kOption.bPassive;
		vOut.push_back(kInfo);
	}
	return vOut;
}

int PolicySlots::GetCapacity(CvPlayer& kPlayer, const char* szSetType)
{
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return 0;
	return CountUnlockedCapacity(kPlayer, *pSet);
}

int PolicySlots::GetOptionType(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex)
{
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return -1;
	const OptionDef* pOption = FindOption(*pSet, iOptionIndex);
	return pOption ? pOption->iPolicyType : -1;
}

bool PolicySlots::IsOptionUnlocked(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex)
{
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return false;
	const OptionDef* pOption = FindOption(*pSet, iOptionIndex);
	if (!pOption) return false;
	return pOption->bPassive || GetChronicleTier(kPlayer, *pSet) >= pOption->iUnlockTier;
}

bool PolicySlots::IsOptionPassive(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex)
{
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return false;
	const OptionDef* pOption = FindOption(*pSet, iOptionIndex);
	return pOption ? pOption->bPassive : false;
}

void PolicySlots::GetSlots(CvPlayer& kPlayer, const char* szSetType, int aiSlots[4])
{
	for (int i = 0; i < 4; ++i) aiSlots[i] = -1;
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return;
	StateMap kMap = ParseAll(kPlayer);
	bool bChanged = false;
	State* pState = EnsureSetState(kPlayer, *pSet, kMap, bChanged);
	if (SanitizeSlots(kPlayer, *pSet, *pState)) bChanged = true;
	for (int i = 0; i < 4; ++i) aiSlots[i] = pState->aiSlots[i];
	if (bChanged) SaveMap(kPlayer, kMap);
}

int PolicySlots::GetSlotOfOption(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex)
{
	int aiSlots[4];
	GetSlots(kPlayer, szSetType, aiSlots);
	for (int i = 0; i < 4; ++i)
	{
		if (aiSlots[i] == iOptionIndex) return i + 1;
	}
	return 0;
}

bool PolicySlots::IsOptionActive(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex)
{
	return GetSlotOfOption(kPlayer, szSetType, iOptionIndex) > 0;
}

bool PolicySlots::EnsureBaseline(CvPlayer& kPlayer, const char* szSetType)
{
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return false;
	StateMap kMap = ParseAll(kPlayer);
	bool bChanged = false;
	State* pState = EnsureSetState(kPlayer, *pSet, kMap, bChanged);
	if (SanitizeSlots(kPlayer, *pSet, *pState)) bChanged = true;
	const int iTier = GetChronicleTier(kPlayer, *pSet);
	const int iCap = CountUnlockedCapacity(kPlayer, *pSet);

	// Passive option is always enabled.
	for (size_t i = 0; i < pSet->vOptions.size(); ++i)
	{
		if (pSet->vOptions[i].bPassive)
		{
			SetPolicyEnabled(kPlayer, *pSet, pSet->vOptions[i].iOptionIndex, true);
		}
	}

	for (size_t i = 0; i < pSet->vBaselines.size(); ++i)
	{
		const BaselineDef& kRow = pSet->vBaselines[i];
		if (kRow.iSlot <= pState->iBaselineProgress || kRow.iSlot > iCap || kRow.iRequiredTier > iTier)
		{
			continue;
		}
		if (kRow.iSlot >= 1 && kRow.iSlot <= 4)
		{
			const int iSlot = kRow.iSlot - 1;
			if (pState->aiSlots[iSlot] < 0)
			{
				if (!SetPolicyEnabled(kPlayer, *pSet, kRow.iOptionIndex, true))
				{
					break;
				}
				pState->aiSlots[iSlot] = kRow.iOptionIndex;
			}
			if (pState->aiSlots[iSlot] >= 0)
			{
				pState->iBaselineProgress = std::max(pState->iBaselineProgress, kRow.iSlot);
				bChanged = true;
			}
			else
			{
				break;
			}
		}
	}
	if (bChanged || !pState->bInitialized)
	{
		pState->bInitialized = true;
		SaveMap(kPlayer, kMap);
	}
	return true;
}

void PolicySlots::Reconcile(CvPlayer& kPlayer, const char* szSetType)
{
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return;
	EnsureBaseline(kPlayer, szSetType);
	StateMap kMap = ParseAll(kPlayer);
	bool bChanged = false;
	State* pState = EnsureSetState(kPlayer, *pSet, kMap, bChanged);
	if (SanitizeSlots(kPlayer, *pSet, *pState)) bChanged = true;
	const int iTier = GetChronicleTier(kPlayer, *pSet);
	for (size_t i = 0; i < pSet->vOptions.size(); ++i)
	{
		const OptionDef& kOption = pSet->vOptions[i];
		bool bShould = kOption.bPassive || IsOptionActiveRaw(*pSet, *pState, kOption.iOptionIndex);
		if (!kOption.bPassive && iTier < kOption.iUnlockTier)
		{
			bShould = false;
		}
		SetPolicyEnabled(kPlayer, *pSet, kOption.iOptionIndex, bShould);
	}
	if (bChanged) SaveMap(kPlayer, kMap);
	ApplyPromotionSync(kPlayer, *pSet, *pState);
}

bool PolicySlots::ToggleOption(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex, int iSelectedSlot)
{
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return false;
	const OptionDef* pOption = FindOption(*pSet, iOptionIndex);
	if (!pOption || pOption->bPassive || !IsOptionUnlocked(kPlayer, szSetType, iOptionIndex))
	{
		return false;
	}
	StateMap kMap = ParseAll(kPlayer);
	bool bChanged = false;
	State* pState = EnsureSetState(kPlayer, *pSet, kMap, bChanged);
	if (SanitizeSlots(kPlayer, *pSet, *pState)) bChanged = true;
	const int iCap = CountUnlockedCapacity(kPlayer, *pSet);

	int iExisting = 0;
	for (int i = 0; i < 4; ++i)
	{
		if (pState->aiSlots[i] == iOptionIndex)
		{
			iExisting = i + 1;
			break;
		}
	}
	if (iExisting > 0)
	{
		return ClearSlot(kPlayer, szSetType, iExisting);
	}

	if (iCap <= 0)
	{
		if (bChanged) SaveMap(kPlayer, kMap);
		return false;
	}
	int iTarget = -1;
	if (iSelectedSlot >= 1 && iSelectedSlot <= iCap)
	{
		iTarget = iSelectedSlot - 1;
	}
	if (iTarget < 0)
	{
		for (int i = 0; i < iCap && i < 4; ++i)
		{
			if (pState->aiSlots[i] < 0)
			{
				iTarget = i;
				break;
			}
		}
	}
	if (iTarget < 0)
	{
		iTarget = 0;
	}
	const int iReplaced = pState->aiSlots[iTarget];
	if (!SetPolicyEnabled(kPlayer, *pSet, iOptionIndex, true))
	{
		return false;
	}
	if (iReplaced >= 0 && iReplaced != iOptionIndex)
	{
		SetPolicyEnabled(kPlayer, *pSet, iReplaced, false);
	}
	pState->aiSlots[iTarget] = iOptionIndex;
	SaveMap(kPlayer, kMap);
	ApplyPromotionSync(kPlayer, *pSet, *pState);
	return true;
}

bool PolicySlots::ClearSlot(CvPlayer& kPlayer, const char* szSetType, int iSlot)
{
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet || iSlot < 1 || iSlot > 4) return false;
	StateMap kMap = ParseAll(kPlayer);
	bool bChanged = false;
	State* pState = EnsureSetState(kPlayer, *pSet, kMap, bChanged);
	if (SanitizeSlots(kPlayer, *pSet, *pState)) bChanged = true;
	const int iIndex = iSlot - 1;
	const int iOld = pState->aiSlots[iIndex];
	if (iOld < 0)
	{
		if (bChanged) SaveMap(kPlayer, kMap);
		return false;
	}
	SetPolicyEnabled(kPlayer, *pSet, iOld, false);
	pState->aiSlots[iIndex] = -1;
	SaveMap(kPlayer, kMap);
	ApplyPromotionSync(kPlayer, *pSet, *pState);
	return true;
}

void PolicySlots::ResetSet(CvPlayer& kPlayer, const char* szSetType)
{
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return;
	StateMap kMap = ParseAll(kPlayer);
	bool bChanged = false;
	State* pState = EnsureSetState(kPlayer, *pSet, kMap, bChanged);
	for (size_t i = 0; i < pSet->vOptions.size(); ++i)
	{
		const OptionDef& kOption = pSet->vOptions[i];
		SetPolicyEnabled(kPlayer, *pSet, kOption.iOptionIndex, kOption.bPassive);
	}
	for (int i = 0; i < 4; ++i) pState->aiSlots[i] = -1;
	pState->iBaselineProgress = 0;
	pState->bInitialized = true;
	SaveMap(kPlayer, kMap);
	ApplyPromotionSync(kPlayer, *pSet, *pState);
}

void PolicySlots::SyncPromotions(CvPlayer& kPlayer, const char* szSetType)
{
	EnsureCache();
	const SetDef* pSet = FindSet(szSetType);
	if (!pSet) return;
	StateMap kMap = ParseAll(kPlayer);
	bool bChanged = false;
	State* pState = EnsureSetState(kPlayer, *pSet, kMap, bChanged);
	if (SanitizeSlots(kPlayer, *pSet, *pState)) bChanged = true;
	if (bChanged) SaveMap(kPlayer, kMap);
	ApplyPromotionSync(kPlayer, *pSet, *pState);
}

void PolicySlots::OnUnitCreated(CvUnit& kUnit)
{
	EnsureCache();
	CvPlayer& kPlayer = GET_PLAYER(kUnit.getOwner());
	for (size_t i = 0; i < g_cache.vSets.size(); ++i)
	{
		const SetDef& kSet = g_cache.vSets[i];
		if (kSet.vPromotionSync.empty()) continue;
		StateMap kMap = ParseAll(kPlayer);
		std::map<std::string, State>::iterator itState = kMap.mStates.find(kSet.sType);
		if (itState == kMap.mStates.end())
		{
			// Do not create/migrate state from a runtime unit hook; UI / reconcile
			// owns first access so an old save's ScriptData is already loaded.
			continue;
		}
		State* pState = &itState->second;
		SanitizeSlots(kPlayer, kSet, *pState);
		for (size_t r = 0; r < kSet.vPromotionSync.size(); ++r)
		{
			const PromotionSyncDef& kRow = kSet.vPromotionSync[r];
			if (!IsPolicyActive(kPlayer, kSet, *pState, kRow.iPolicyType)) continue;
			if (kRow.iUnitCombatType >= 0 && (int)kUnit.getUnitCombatType() != kRow.iUnitCombatType) continue;
			kUnit.setHasPromotion((PromotionTypes)kRow.iPromotionType, true);
		}
	}
}

void PolicySlots::ApplyTurnEffects(CvPlayer& kPlayer)
{
	EnsureCache();
	for (size_t s = 0; s < g_cache.vSets.size(); ++s)
	{
		const SetDef& kSet = g_cache.vSets[s];
		if (kSet.vTurnEffects.empty()) continue;
		StateMap kMap = ParseAll(kPlayer);
		std::map<std::string, State>::iterator itState = kMap.mStates.find(kSet.sType);
		if (itState == kMap.mStates.end())
		{
			continue;
		}
		State* pState = &itState->second;
		SanitizeSlots(kPlayer, kSet, *pState);
		for (size_t e = 0; e < kSet.vTurnEffects.size(); ++e)
		{
			const TurnEffectDef& kEffect = kSet.vTurnEffects[e];
			if (!IsPolicyActive(kPlayer, kSet, *pState, kEffect.iPolicyType)) continue;
			if (kEffect.sEffectType == "FAITH")
			{
				kPlayer.ChangeFaith(kEffect.iValue);
			}
			else if (kEffect.sEffectType == "MINOR_ALLY_INFLUENCE")
			{
				const PlayerTypes ePlayer = kPlayer.GetID();
				for (int i = MAX_MAJOR_CIVS; i < MAX_PLAYERS - 1; ++i)
				{
					CvPlayer& kMinor = GET_PLAYER((PlayerTypes)i);
					if (kMinor.isAlive() && kMinor.isMinorCiv() && kMinor.GetMinorCivAI()
						&& kMinor.GetMinorCivAI()->GetAlly() == ePlayer)
					{
						kMinor.GetMinorCivAI()->ChangeFriendshipWithMajor(ePlayer, kEffect.iValue);
					}
				}
			}
		}
	}
}
