#include "CvGameCoreDLLPCH.h"
#include "CvPlayerChronicle.h"
#include "CvPlayer.h"
#include "CvGlobals.h"
#include "CvGame.h"
#include "CvPromotionRank.h"
#include "CvCity.h"
#include "CvUnit.h"
#include "CvBuildingClasses.h"
#include "CvProjectClasses.h"
#include "CvInfos.h"
#include "CvPlayerFief.h"
#include "CvMinorCivAI.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	struct CounterDef
	{
		std::string sType;
		int iPointsTimes100;
		int iCap;
		int iOverflowPointsTimes100;
		int iSortOrder;
		bool bScoring;
	};

	struct TierDef
	{
		int iTierOrder;
		int iPointsRequired;
		std::string sNameKey;
		std::string sHistoryKey;
		std::string sPolicyType;
	};

	struct LegacyKey
	{
		std::string sKind;
		std::string sPrefix;
	};

	struct EventRule
	{
		std::string sEventType;
		std::string sCounterType;
		int iPoints;
		std::string sFilterType;
		std::string sFilterValue;
		std::string sContextType;
		bool bRequireHuman;
		bool bRequireActivePlayer;
		bool bLogEntry;

		EventRule()
			: iPoints(1)
			, bRequireHuman(true)
			, bRequireActivePlayer(true)
			, bLogEntry(true)
		{
		}
	};

	struct SyncRuleDef
	{
		std::string sPhase;
		std::string sRuleType;
		std::string sCounterType;
		std::string sFiefType;
		std::string sRankLadder;
		int iRankCap;
		bool bSetMask;
		bool bSetList;
		bool bAddToCounter;
		bool bLogEntry;
		std::string sGuardFlag;
		int iSortOrder;

		SyncRuleDef()
			: iRankCap(0)
			, bSetMask(false)
			, bSetList(false)
			, bAddToCounter(false)
			, bLogEntry(false)
			, iSortOrder(0)
		{
		}
	};

	struct ChronicleDef
	{
		std::string sType;
		std::string sCivType;
		std::string sLinkedPromotionRankCounter;
		std::vector<CounterDef> vCounters;
		std::vector<TierDef> vTiers;
		std::map<int, std::map<std::string, int>> mTierValues;
		std::vector<LegacyKey> vLegacyKeys;
		std::vector<EventRule> vEventRules;
		std::vector<SyncRuleDef> vSyncRules;
	};

	struct Cache
	{
		bool bLoaded;
		std::vector<ChronicleDef> vChronicles;
		std::map<std::string, int> mChronicleByType;

		Cache() : bLoaded(false) {}
	};

	struct State
	{
		std::map<std::string, int> mCounters;
		int iLastTier;
		std::set<int> sAllies;
		int iHouMask;
		std::set<std::string> sFlags;
		std::string sLog;

		State() : iLastTier(-1), iHouMask(0) {}
	};

	Cache g_cache;

	static std::string GetTextOrEmpty(Database::Results& kResults, const char* szColumn)
	{
		const char* szText = kResults.GetText(szColumn);
		return szText ? std::string(szText) : std::string();
	}

	static std::string IntToString(int iValue)
	{
		std::ostringstream kOut;
		kOut << iValue;
		return kOut.str();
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

	static std::string SanitizeLogField(const char* szValue)
	{
		std::string sOut = szValue ? szValue : "";
		for (size_t i = 0; i < sOut.size(); ++i)
		{
			const char c = sOut[i];
			if (c == '|' || c == ':' || c == ';' || c == '#' || c == '=' || c == '\r' || c == '\n')
			{
				sOut[i] = ' ';
			}
		}
		return sOut;
	}

	static int FindChronicleIndex(const std::string& sType)
	{
		std::map<std::string, int>::const_iterator it = g_cache.mChronicleByType.find(sType);
		return it == g_cache.mChronicleByType.end() ? -1 : it->second;
	}

	static const CounterDef* FindCounterDef(const ChronicleDef& kDef, const char* szCounterType)
	{
		if (!szCounterType)
		{
			return nullptr;
		}
		for (size_t i = 0; i < kDef.vCounters.size(); ++i)
		{
			if (kDef.vCounters[i].sType == szCounterType)
			{
				return &kDef.vCounters[i];
			}
		}
		return nullptr;
	}

	static const TierDef* FindTierDef(const ChronicleDef& kDef, int iTierOrder)
	{
		for (size_t i = 0; i < kDef.vTiers.size(); ++i)
		{
			if (kDef.vTiers[i].iTierOrder == iTierOrder)
			{
				return &kDef.vTiers[i];
			}
		}
		return nullptr;
	}

	static void LoadCacheInternal()
	{
		g_cache = Cache();
		Database::Connection* pDB = GC.GetGameDatabase();
		if (!pDB)
		{
			return;
		}

		Database::Results kChronicles;
		if (pDB->SelectAll(kChronicles, "PlayerChronicles"))
		{
			while (kChronicles.Step())
			{
				ChronicleDef kRow;
				kRow.sType = GetTextOrEmpty(kChronicles, "Type");
				kRow.sCivType = GetTextOrEmpty(kChronicles, "CivType");
				kRow.sLinkedPromotionRankCounter = GetTextOrEmpty(kChronicles, "LinkedPromotionRankCounter");
				if (!kRow.sType.empty())
				{
					g_cache.mChronicleByType[kRow.sType] = (int)g_cache.vChronicles.size();
					g_cache.vChronicles.push_back(kRow);
				}
			}
		}

		Database::Results kCounters;
		if (pDB->SelectAll(kCounters, "PlayerChronicle_Counters"))
		{
			while (kCounters.Step())
			{
				const int iChronicle = FindChronicleIndex(GetTextOrEmpty(kCounters, "ChronicleType"));
				if (iChronicle < 0)
				{
					continue;
				}
				CounterDef kRow;
				kRow.sType = GetTextOrEmpty(kCounters, "CounterType");
				kRow.iPointsTimes100 = kCounters.GetInt("PointsTimes100");
				kRow.iCap = kCounters.GetInt("Cap");
				kRow.iOverflowPointsTimes100 = kCounters.GetInt("OverflowPointsTimes100");
				kRow.iSortOrder = kCounters.GetInt("SortOrder");
				kRow.bScoring = kCounters.GetInt("Scoring") != 0;
				if (!kRow.sType.empty())
				{
					g_cache.vChronicles[iChronicle].vCounters.push_back(kRow);
				}
			}
		}

		Database::Results kTiers;
		if (pDB->SelectAll(kTiers, "PlayerChronicle_Tiers"))
		{
			while (kTiers.Step())
			{
				const int iChronicle = FindChronicleIndex(GetTextOrEmpty(kTiers, "ChronicleType"));
				if (iChronicle < 0)
				{
					continue;
				}
				TierDef kRow;
				kRow.iTierOrder = kTiers.GetInt("TierOrder");
				kRow.iPointsRequired = kTiers.GetInt("PointsRequired");
				kRow.sNameKey = GetTextOrEmpty(kTiers, "NameKey");
				kRow.sHistoryKey = GetTextOrEmpty(kTiers, "HistoryKey");
				g_cache.vChronicles[iChronicle].vTiers.push_back(kRow);
			}
		}

		Database::Results kTierValues;
		if (pDB->SelectAll(kTierValues, "PlayerChronicle_TierValues"))
		{
			while (kTierValues.Step())
			{
				const int iChronicle = FindChronicleIndex(GetTextOrEmpty(kTierValues, "ChronicleType"));
				if (iChronicle < 0)
				{
					continue;
				}
				const std::string sKey = GetTextOrEmpty(kTierValues, "Key");
				if (!sKey.empty())
				{
					g_cache.vChronicles[iChronicle].mTierValues[kTierValues.GetInt("TierOrder")][sKey] = kTierValues.GetInt("Value");
				}
			}
		}

		Database::Results kTierPolicies;
		if (pDB->SelectAll(kTierPolicies, "PlayerChronicle_TierPolicies"))
		{
			while (kTierPolicies.Step())
			{
				const int iChronicle = FindChronicleIndex(GetTextOrEmpty(kTierPolicies, "ChronicleType"));
				if (iChronicle < 0)
				{
					continue;
				}
				const int iTierOrder = kTierPolicies.GetInt("TierOrder");
				for (size_t i = 0; i < g_cache.vChronicles[iChronicle].vTiers.size(); ++i)
				{
					if (g_cache.vChronicles[iChronicle].vTiers[i].iTierOrder == iTierOrder)
					{
						g_cache.vChronicles[iChronicle].vTiers[i].sPolicyType = GetTextOrEmpty(kTierPolicies, "PolicyType");
						break;
					}
				}
			}
		}

		Database::Results kLegacy;
		if (pDB->SelectAll(kLegacy, "PlayerChronicle_LegacyKeys"))
		{
			while (kLegacy.Step())
			{
				const int iChronicle = FindChronicleIndex(GetTextOrEmpty(kLegacy, "ChronicleType"));
				if (iChronicle < 0)
				{
					continue;
				}
				LegacyKey kRow;
				kRow.sKind = GetTextOrEmpty(kLegacy, "Kind");
				kRow.sPrefix = GetTextOrEmpty(kLegacy, "ScriptPrefix");
				if (!kRow.sKind.empty() && !kRow.sPrefix.empty())
				{
					g_cache.vChronicles[iChronicle].vLegacyKeys.push_back(kRow);
				}
			}
		}

		Database::Results kEventRules;
		if (pDB->SelectAll(kEventRules, "PlayerChronicle_EventRules"))
		{
			while (kEventRules.Step())
			{
				const int iChronicle = FindChronicleIndex(GetTextOrEmpty(kEventRules, "ChronicleType"));
				if (iChronicle < 0)
				{
					continue;
				}
				EventRule kRow;
				kRow.sEventType = GetTextOrEmpty(kEventRules, "EventType");
				kRow.sCounterType = GetTextOrEmpty(kEventRules, "CounterType");
				kRow.iPoints = kEventRules.GetInt("Points");
				kRow.sFilterType = GetTextOrEmpty(kEventRules, "FilterType");
				kRow.sFilterValue = GetTextOrEmpty(kEventRules, "FilterValue");
				kRow.sContextType = GetTextOrEmpty(kEventRules, "ContextType");
				kRow.bRequireHuman = kEventRules.GetInt("RequireHuman") != 0;
				kRow.bRequireActivePlayer = kEventRules.GetInt("RequireActivePlayer") != 0;
				kRow.bLogEntry = kEventRules.GetInt("LogEntry") != 0;
				if (!kRow.sEventType.empty() && !kRow.sCounterType.empty())
				{
					g_cache.vChronicles[iChronicle].vEventRules.push_back(kRow);
				}
			}
		}

		Database::Results kSyncRules;
		if (pDB->SelectAll(kSyncRules, "PlayerChronicle_SyncRules"))
		{
			while (kSyncRules.Step())
			{
				const int iChronicle = FindChronicleIndex(GetTextOrEmpty(kSyncRules, "ChronicleType"));
				if (iChronicle < 0)
				{
					continue;
				}
				SyncRuleDef kRow;
				kRow.sPhase = GetTextOrEmpty(kSyncRules, "Phase");
				kRow.sRuleType = GetTextOrEmpty(kSyncRules, "RuleType");
				kRow.sCounterType = GetTextOrEmpty(kSyncRules, "CounterType");
				kRow.sFiefType = GetTextOrEmpty(kSyncRules, "FiefType");
				kRow.sRankLadder = GetTextOrEmpty(kSyncRules, "RankLadder");
				kRow.iRankCap = kSyncRules.GetInt("RankCap");
				kRow.bSetMask = kSyncRules.GetInt("SetMask") != 0;
				kRow.bSetList = kSyncRules.GetInt("SetList") != 0;
				kRow.bAddToCounter = kSyncRules.GetInt("AddToCounter") != 0;
				kRow.bLogEntry = kSyncRules.GetInt("LogEntry") != 0;
				kRow.sGuardFlag = GetTextOrEmpty(kSyncRules, "GuardFlag");
				kRow.iSortOrder = kSyncRules.GetInt("SortOrder");
				if (!kRow.sPhase.empty() && !kRow.sRuleType.empty())
				{
					g_cache.vChronicles[iChronicle].vSyncRules.push_back(kRow);
				}
			}
		}

		for (size_t i = 0; i < g_cache.vChronicles.size(); ++i)
		{
			ChronicleDef& kDef = g_cache.vChronicles[i];
			std::sort(kDef.vCounters.begin(), kDef.vCounters.end(), [](const CounterDef& a, const CounterDef& b)
			{
				if (a.iSortOrder != b.iSortOrder)
				{
					return a.iSortOrder < b.iSortOrder;
				}
				return a.sType < b.sType;
			});
			std::sort(kDef.vTiers.begin(), kDef.vTiers.end(), [](const TierDef& a, const TierDef& b)
			{
				return a.iTierOrder < b.iTierOrder;
			});
			std::sort(kDef.vSyncRules.begin(), kDef.vSyncRules.end(), [](const SyncRuleDef& a, const SyncRuleDef& b)
			{
				if (a.iSortOrder != b.iSortOrder)
				{
					return a.iSortOrder < b.iSortOrder;
				}
				if (a.sPhase != b.sPhase)
				{
					return a.sPhase < b.sPhase;
				}
				return a.sRuleType < b.sRuleType;
			});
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

	static const ChronicleDef* FindChronicleForPlayer(CvPlayer& kPlayer, const char* szType)
	{
		if (!szType)
		{
			return nullptr;
		}
		EnsureCache();
		const int iIndex = FindChronicleIndex(szType);
		if (iIndex < 0)
		{
			return nullptr;
		}
		const ChronicleDef& kDef = g_cache.vChronicles[iIndex];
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

	static void ParseStates(const std::string& sData, std::map<std::string, State>& kStates)
	{
		kStates.clear();
		if (sData.empty())
		{
			return;
		}
		std::istringstream kStream(sData);
		std::string sLine;
		std::string sCurrent;
		bool bVersionOk = false;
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
					sCurrent.clear();
				}
				else
				{
					sCurrent = sHeader;
					if (sCurrent.compare(0, 10, "CHRONICLE:") == 0)
					{
						sCurrent = sCurrent.substr(10);
					}
					kStates[sCurrent] = State();
				}
				continue;
			}
			if (sCurrent.empty())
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
			State& kState = kStates[sCurrent];
			if (sKey == "tier")
			{
				kState.iLastTier = atoi(sValue.c_str());
			}
			else if (sKey == "houmask")
			{
				kState.iHouMask = atoi(sValue.c_str());
			}
			else if (sKey == "allies")
			{
				const std::vector<std::string> vItems = Split(sValue, ',');
				for (size_t i = 0; i < vItems.size(); ++i)
				{
					if (!vItems[i].empty())
					{
						kState.sAllies.insert(atoi(vItems[i].c_str()));
					}
				}
			}
			else if (sKey == "flag")
			{
				if (!sValue.empty())
				{
					kState.sFlags.insert(sValue);
				}
			}
			else if (sKey == "log")
			{
				kState.sLog = sValue;
			}
			else if (sKey == "counter")
			{
				const size_t iColon = sValue.rfind(':');
				if (iColon != std::string::npos)
				{
					const std::string sCounter = sValue.substr(0, iColon);
					kState.mCounters[sCounter] = std::max(0, atoi(sValue.substr(iColon + 1).c_str()));
				}
			}
		}
	}

	static std::string SerializeStates(const std::map<std::string, State>& kStates)
	{
		std::ostringstream kOut;
		kOut << "v1\n";
		for (std::map<std::string, State>::const_iterator it = kStates.begin(); it != kStates.end(); ++it)
		{
			kOut << "[CHRONICLE:" << it->first << "]\n";
			kOut << "tier=" << it->second.iLastTier << "\n";
			kOut << "houmask=" << it->second.iHouMask << "\n";
			kOut << "allies=";
			bool bFirst = true;
			for (std::set<int>::const_iterator itAllies = it->second.sAllies.begin(); itAllies != it->second.sAllies.end(); ++itAllies)
			{
				if (!bFirst)
				{
					kOut << ",";
				}
				kOut << *itAllies;
				bFirst = false;
			}
			kOut << "\n";
			for (std::set<std::string>::const_iterator itFlags = it->second.sFlags.begin(); itFlags != it->second.sFlags.end(); ++itFlags)
			{
				kOut << "flag=" << *itFlags << "\n";
			}
			if (!it->second.sLog.empty())
			{
				kOut << "log=" << it->second.sLog << "\n";
			}
			for (std::map<std::string, int>::const_iterator itCounters = it->second.mCounters.begin(); itCounters != it->second.mCounters.end(); ++itCounters)
			{
				if (itCounters->second != 0)
				{
					kOut << "counter=" << itCounters->first << ":" << itCounters->second << "\n";
				}
			}
			kOut << "[end]\n";
		}
		return kOut.str();
	}

	static void SaveStates(CvPlayer& kPlayer, const std::map<std::string, State>& kStates)
	{
		kPlayer.setPlayerChronicleState(SerializeStates(kStates));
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

	static void MigrateFromScriptData(CvPlayer& kPlayer, const ChronicleDef& kDef, State& kState)
	{
		const std::string sData = kPlayer.getScriptData();
		if (sData.empty())
		{
			return;
		}
		for (size_t i = 0; i < kDef.vLegacyKeys.size(); ++i)
		{
			const LegacyKey& kLegacy = kDef.vLegacyKeys[i];
			std::string sBody;
			if (!FindScriptSegment(sData, kLegacy.sPrefix, sBody))
			{
				continue;
			}
			if (kLegacy.sKind == "COUNTERS")
			{
				const std::vector<std::string> vItems = Split(sBody, ',');
				for (size_t j = 0; j < vItems.size(); ++j)
				{
					const size_t iEq = vItems[j].find('=');
					if (iEq == std::string::npos)
					{
						continue;
					}
					const std::string sCounter = vItems[j].substr(0, iEq);
					if (FindCounterDef(kDef, sCounter.c_str()))
					{
						kState.mCounters[sCounter] = std::max(0, atoi(vItems[j].substr(iEq + 1).c_str()));
					}
				}
			}
			else if (kLegacy.sKind == "TIER")
			{
				kState.iLastTier = atoi(sBody.c_str());
			}
			else if (kLegacy.sKind == "ALLIES")
			{
				const std::vector<std::string> vItems = Split(sBody, ',');
				for (size_t j = 0; j < vItems.size(); ++j)
				{
					if (!vItems[j].empty())
					{
						kState.sAllies.insert(atoi(vItems[j].c_str()));
					}
				}
			}
			else if (kLegacy.sKind == "HOUMASK")
			{
				kState.iHouMask = atoi(sBody.c_str());
			}
			else if (kLegacy.sKind == "LOG")
			{
				kState.sLog = sBody;
			}
			else if (kLegacy.sKind == "MIGRATED" || kLegacy.sKind == "MIGRATED2")
			{
				if (atoi(sBody.c_str()) != 0)
				{
					kState.sFlags.insert(kLegacy.sKind);
				}
			}
		}
	}

	static State* EnsureState(std::map<std::string, State>& kStates, CvPlayer& kPlayer, const ChronicleDef& kDef,
		const std::string& sType, bool& bCreated)
	{
		std::map<std::string, State>::iterator it = kStates.find(sType);
		if (it != kStates.end())
		{
			bCreated = false;
			return &it->second;
		}
		State kState;
		MigrateFromScriptData(kPlayer, kDef, kState);
		kStates[sType] = kState;
		bCreated = true;
		return &kStates[sType];
	}

	static int GetPointsTimes100(const ChronicleDef& kDef, const State& kState)
	{
		long long llPoints = 0;
		for (size_t i = 0; i < kDef.vCounters.size(); ++i)
		{
			const CounterDef& kCounter = kDef.vCounters[i];
			if (!kCounter.bScoring)
			{
				continue;
			}
			int iCount = 0;
			std::map<std::string, int>::const_iterator it = kState.mCounters.find(kCounter.sType);
			if (it != kState.mCounters.end())
			{
				iCount = it->second;
			}
			const int iCapped = std::min(iCount, kCounter.iCap);
			llPoints += (long long)iCapped * kCounter.iPointsTimes100;
			if (iCount > kCounter.iCap)
			{
				llPoints += (long long)(iCount - kCounter.iCap) * kCounter.iOverflowPointsTimes100;
			}
		}
		if (llPoints < 0)
		{
			llPoints = 0;
		}
		return (int)llPoints;
	}

	static int GetTierForPoints(const ChronicleDef& kDef, int iPointsTimes100)
	{
		int iTier = 0;
		for (size_t i = 0; i < kDef.vTiers.size(); ++i)
		{
			if (iPointsTimes100 >= kDef.vTiers[i].iPointsRequired * 100)
			{
				iTier = kDef.vTiers[i].iTierOrder;
			}
			else
			{
				break;
			}
		}
		return iTier;
	}

	static void SyncLinkedInternal(CvPlayer& kPlayer, const ChronicleDef& kDef, const State& kState)
	{
		if (kDef.sLinkedPromotionRankCounter.empty())
		{
			return;
		}
		const int iPoints = GetPointsTimes100(kDef, kState) / 100;
		if (PromotionRank::GetCounter(kPlayer, kDef.sLinkedPromotionRankCounter.c_str()) != iPoints)
		{
			PromotionRank::SetCounter(kPlayer, kDef.sLinkedPromotionRankCounter.c_str(), iPoints);
		}
	}

	static bool ParseLogEntry(const std::string& sRaw, PlayerChronicle::LogEntry& kOut)
	{
		const std::vector<std::string> vParts = Split(sRaw, ':');
		if (vParts.size() < 5)
		{
			return false;
		}
		kOut.sKind = vParts[0];
		kOut.iTurn = atoi(vParts[1].c_str());
		kOut.iTier = atoi(vParts[2].c_str());
		kOut.sA = vParts[3];
		kOut.sB = vParts[4];
		for (size_t i = 5; i < vParts.size(); ++i)
		{
			kOut.sB += ":" + vParts[i];
		}
		return true;
	}
}

void PlayerChronicle::ResetCache()
{
	g_cache = Cache();
}

std::vector<PlayerChronicle::TierInfo> PlayerChronicle::GetTiers(CvPlayer& kPlayer, const char* szType)
{
	std::vector<TierInfo> vOut;
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return vOut;
	}
	for (size_t i = 0; i < pDef->vTiers.size(); ++i)
	{
		const TierDef& kTier = pDef->vTiers[i];
		TierInfo kInfo;
		kInfo.iTierOrder = kTier.iTierOrder;
		kInfo.iPointsRequired = kTier.iPointsRequired;
		kInfo.sNameKey = kTier.sNameKey;
		kInfo.sHistoryKey = kTier.sHistoryKey;
		kInfo.iWeiMax = 0;
		kInfo.iHouCap = 0;
		std::map<int, std::map<std::string, int>>::const_iterator it = pDef->mTierValues.find(kTier.iTierOrder);
		if (it != pDef->mTierValues.end())
		{
			std::map<std::string, int>::const_iterator itWei = it->second.find("WEI_MAX");
			if (itWei != it->second.end()) kInfo.iWeiMax = itWei->second;
			std::map<std::string, int>::const_iterator itHou = it->second.find("HOU_CAP");
			if (itHou != it->second.end()) kInfo.iHouCap = itHou->second;
		}
		kInfo.sPolicyType = kTier.sPolicyType;
		vOut.push_back(kInfo);
	}
	return vOut;
}

std::vector<PlayerChronicle::CounterInfo> PlayerChronicle::GetCounterInfos(CvPlayer& kPlayer, const char* szType)
{
	std::vector<CounterInfo> vOut;
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return vOut;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	for (size_t i = 0; i < pDef->vCounters.size(); ++i)
	{
		const CounterDef& kCounter = pDef->vCounters[i];
		if (!kCounter.bScoring)
		{
			continue;
		}
		CounterInfo kInfo;
		kInfo.sCounterType = kCounter.sType;
		kInfo.iPointsTimes100 = kCounter.iPointsTimes100;
		kInfo.iCap = kCounter.iCap;
		kInfo.iOverflowPointsTimes100 = kCounter.iOverflowPointsTimes100;
		kInfo.iSortOrder = kCounter.iSortOrder;
		kInfo.iValue = 0;
		std::map<std::string, int>::const_iterator it = pState->mCounters.find(kCounter.sType);
		if (it != pState->mCounters.end())
		{
			kInfo.iValue = it->second;
		}
		vOut.push_back(kInfo);
	}
	return vOut;
}

double PlayerChronicle::GetPoints(CvPlayer& kPlayer, const char* szType)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0.0;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	return GetPointsTimes100(*pDef, *pState) / 100.0;
}

int PlayerChronicle::GetTier(CvPlayer& kPlayer, const char* szType)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	return GetTierForPoints(*pDef, GetPointsTimes100(*pDef, *pState));
}

int PlayerChronicle::GetTierValue(CvPlayer& kPlayer, const char* szType, const char* szKey)
{
	if (!szKey || !*szKey)
	{
		return 0;
	}
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	const int iTier = GetTierForPoints(*pDef, GetPointsTimes100(*pDef, *pState));
	std::map<int, std::map<std::string, int>>::const_iterator it = pDef->mTierValues.find(iTier);
	if (it == pDef->mTierValues.end())
	{
		return 0;
	}
	std::map<std::string, int>::const_iterator itValue = it->second.find(szKey);
	return itValue == it->second.end() ? 0 : itValue->second;
}

std::vector<PlayerChronicle::BreakdownEntry> PlayerChronicle::GetBreakdown(CvPlayer& kPlayer, const char* szType, const char* szPrefix)
{
	std::vector<BreakdownEntry> vOut;
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return vOut;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	const std::string sPrefix = szPrefix ? szPrefix : "";
	for (size_t i = 0; i < pDef->vCounters.size(); ++i)
	{
		const CounterDef& kCounter = pDef->vCounters[i];
		if (!kCounter.bScoring)
		{
			continue;
		}
		if (sPrefix.empty() || kCounter.sType.compare(0, sPrefix.size(), sPrefix) == 0)
		{
			BreakdownEntry kEntry;
			kEntry.sKey = kCounter.sType;
			kEntry.iCount = 0;
			std::map<std::string, int>::const_iterator it = pState->mCounters.find(kCounter.sType);
			if (it != pState->mCounters.end())
			{
				kEntry.iCount = it->second;
			}
			const int iCapped = std::min(kEntry.iCount, kCounter.iCap);
			kEntry.iPointsTimes100 = iCapped * kCounter.iPointsTimes100;
			if (kEntry.iCount > kCounter.iCap)
			{
				kEntry.iPointsTimes100 += (kEntry.iCount - kCounter.iCap) * kCounter.iOverflowPointsTimes100;
			}
			vOut.push_back(kEntry);
		}
	}
	return vOut;
}

int PlayerChronicle::GetCounter(CvPlayer& kPlayer, const char* szType, const char* szCounterType)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	const CounterDef* pCounter = pDef ? FindCounterDef(*pDef, szCounterType) : nullptr;
	if (!pDef || !pCounter)
	{
		return -1;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	std::map<std::string, int>::const_iterator it = pState->mCounters.find(szCounterType);
	return it == pState->mCounters.end() ? 0 : it->second;
}

int PlayerChronicle::AddCounter(CvPlayer& kPlayer, const char* szType, const char* szCounterType, int iDelta)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	const CounterDef* pCounter = pDef ? FindCounterDef(*pDef, szCounterType) : nullptr;
	if (!pDef || !pCounter)
	{
		return -1;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	const int iNewValue = std::max(0, (pState->mCounters.count(szCounterType) ? pState->mCounters[szCounterType] : 0) + iDelta);
	pState->mCounters[szCounterType] = iNewValue;
	SaveStates(kPlayer, kStates);
	SyncLinkedInternal(kPlayer, *pDef, *pState);
	return iNewValue;
}

int PlayerChronicle::SetCounter(CvPlayer& kPlayer, const char* szType, const char* szCounterType, int iValue)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	const CounterDef* pCounter = pDef ? FindCounterDef(*pDef, szCounterType) : nullptr;
	if (!pDef || !pCounter)
	{
		return -1;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	pState->mCounters[szCounterType] = std::max(0, iValue);
	SaveStates(kPlayer, kStates);
	SyncLinkedInternal(kPlayer, *pDef, *pState);
	return pState->mCounters[szCounterType];
}

void PlayerChronicle::ResetCounters(CvPlayer& kPlayer, const char* szType)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	for (size_t i = 0; i < pDef->vCounters.size(); ++i)
	{
		if (pDef->vCounters[i].bScoring)
		{
			pState->mCounters.erase(pDef->vCounters[i].sType);
		}
	}
	SaveStates(kPlayer, kStates);
	SyncLinkedInternal(kPlayer, *pDef, *pState);
}

bool PlayerChronicle::CheckTierChange(CvPlayer& kPlayer, const char* szType, int& iNewTier)
{
	iNewTier = 0;
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	const int iCurrentTier = GetTierForPoints(*pDef, GetPointsTimes100(*pDef, *pState));
	iNewTier = iCurrentTier;
	if (pState->iLastTier < 0)
	{
		pState->iLastTier = iCurrentTier;
		SaveStates(kPlayer, kStates);
		SyncLinkedInternal(kPlayer, *pDef, *pState);
		return false;
	}
	if (iCurrentTier > pState->iLastTier)
	{
		pState->iLastTier = iCurrentTier;
		SaveStates(kPlayer, kStates);
		SyncLinkedInternal(kPlayer, *pDef, *pState);
		return true;
	}
	SyncLinkedInternal(kPlayer, *pDef, *pState);
	return false;
}

void PlayerChronicle::ResetTierNotice(CvPlayer& kPlayer, const char* szType)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	pState->iLastTier = -1;
	SaveStates(kPlayer, kStates);
	SyncLinkedInternal(kPlayer, *pDef, *pState);
}

bool PlayerChronicle::RecordAlliance(CvPlayer& kPlayer, const char* szType, int iMinor)
{
	if (iMinor < 0 || iMinor >= MAX_PLAYERS)
	{
		return false;
	}
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	if (pState->sAllies.find(iMinor) != pState->sAllies.end())
	{
		return false;
	}
	pState->sAllies.insert(iMinor);
	SaveStates(kPlayer, kStates);
	SyncLinkedInternal(kPlayer, *pDef, *pState);
	return true;
}

bool PlayerChronicle::RecordEnfeoffment(CvPlayer& kPlayer, const char* szType, int iSlot)
{
	if (iSlot < 1 || iSlot > 30)
	{
		return false;
	}
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	const int iBit = 1 << iSlot;
	if ((pState->iHouMask & iBit) != 0)
	{
		return false;
	}
	pState->iHouMask |= iBit;
	SaveStates(kPlayer, kStates);
	SyncLinkedInternal(kPlayer, *pDef, *pState);
	return true;
}

std::vector<int> PlayerChronicle::GetAllies(CvPlayer& kPlayer, const char* szType)
{
	std::vector<int> vOut;
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return vOut;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	for (std::set<int>::const_iterator it = pState->sAllies.begin(); it != pState->sAllies.end(); ++it)
	{
		vOut.push_back(*it);
	}
	return vOut;
}

void PlayerChronicle::SetAllies(CvPlayer& kPlayer, const char* szType, const std::vector<int>& vAllies)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	pState->sAllies.clear();
	for (size_t i = 0; i < vAllies.size(); ++i)
	{
		if (vAllies[i] >= 0 && vAllies[i] < MAX_PLAYERS)
		{
			pState->sAllies.insert(vAllies[i]);
		}
	}
	SaveStates(kPlayer, kStates);
	SyncLinkedInternal(kPlayer, *pDef, *pState);
}

int PlayerChronicle::GetHouMask(CvPlayer& kPlayer, const char* szType)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	return pState->iHouMask;
}

void PlayerChronicle::SetHouMask(CvPlayer& kPlayer, const char* szType, int iMask)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	pState->iHouMask = iMask;
	SaveStates(kPlayer, kStates);
	SyncLinkedInternal(kPlayer, *pDef, *pState);
}

bool PlayerChronicle::GetFlag(CvPlayer& kPlayer, const char* szType, const char* szFlag)
{
	if (!szFlag || !*szFlag)
	{
		return false;
	}
	const std::string sFlag = SanitizeLogField(szFlag);
	if (sFlag.empty())
	{
		return false;
	}
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	return pState->sFlags.find(sFlag) != pState->sFlags.end();
}

void PlayerChronicle::SetFlag(CvPlayer& kPlayer, const char* szType, const char* szFlag, bool bValue)
{
	if (!szFlag || !*szFlag)
	{
		return;
	}
	const std::string sFlag = SanitizeLogField(szFlag);
	if (sFlag.empty())
	{
		return;
	}
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	if (bValue)
	{
		pState->sFlags.insert(sFlag);
	}
	else
	{
		pState->sFlags.erase(sFlag);
	}
	SaveStates(kPlayer, kStates);
	SyncLinkedInternal(kPlayer, *pDef, *pState);
}

bool PlayerChronicle::AddLog(CvPlayer& kPlayer, const char* szType, const char* szKind, const char* szA, const char* szB)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	const std::string sKind = SanitizeLogField(szKind);
	const std::string sA = SanitizeLogField(szA);
	const std::string sB = SanitizeLogField(szB);
	std::vector<std::string> vEntries;
	if (!pState->sLog.empty())
	{
		const std::vector<std::string> vRaw = Split(pState->sLog, '|');
		for (size_t i = 0; i < vRaw.size(); ++i)
		{
			if (!vRaw[i].empty())
			{
				vEntries.push_back(vRaw[i]);
			}
		}
	}
	if (sKind == "E")
	{
		for (size_t i = 0; i < vEntries.size(); ++i)
		{
			LogEntry kExisting;
			if (ParseLogEntry(vEntries[i], kExisting) && kExisting.sKind == "E" && kExisting.sA == sA)
			{
				return true;
			}
		}
	}
	std::ostringstream kEntry;
	kEntry << sKind << ":" << GC.getGame().getGameTurn() << ":"
		<< GetTierForPoints(*pDef, GetPointsTimes100(*pDef, *pState)) << ":" << sA << ":" << sB;
	vEntries.push_back(kEntry.str());
	while (vEntries.size() > 200)
	{
		vEntries.erase(vEntries.begin());
	}
	std::ostringstream kLog;
	for (size_t i = 0; i < vEntries.size(); ++i)
	{
		if (i > 0)
		{
			kLog << "|";
		}
		kLog << vEntries[i];
	}
	pState->sLog = kLog.str();
	SaveStates(kPlayer, kStates);
	SyncLinkedInternal(kPlayer, *pDef, *pState);
	return true;
}

namespace
{
	static std::string ResolveLogContext(CvPlayer& kPlayer, const std::string& sToken);
}

std::vector<PlayerChronicle::LogEntry> PlayerChronicle::GetLog(CvPlayer& kPlayer, const char* szType)
{
	std::vector<LogEntry> vOut;
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return vOut;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	if (pState->sLog.empty())
	{
		return vOut;
	}
	const std::vector<std::string> vRaw = Split(pState->sLog, '|');
	for (size_t i = 0; i < vRaw.size(); ++i)
	{
		LogEntry kEntry;
		if (ParseLogEntry(vRaw[i], kEntry))
		{
			kEntry.sB = ResolveLogContext(kPlayer, kEntry.sB);
			vOut.push_back(kEntry);
		}
	}
	return vOut;
}

void PlayerChronicle::SyncLinkedPromotionRankCounter(CvPlayer& kPlayer, const char* szType)
{
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return;
	}
	std::map<std::string, State> kStates;
	ParseStates(kPlayer.getPlayerChronicleState(), kStates);
	bool bCreated = false;
	State* pState = EnsureState(kStates, kPlayer, *pDef, szType, bCreated);
	if (bCreated)
	{
		SaveStates(kPlayer, kStates);
	}
	SyncLinkedInternal(kPlayer, *pDef, *pState);
}

namespace
{
	struct EventContext
	{
		std::string sCityToken;
		std::string sBuildingToken;
		std::string sUnitToken;
		std::string sProjectToken;
		std::string sMinorToken;
	};

	static std::string LocalizedDescription(const char* szKey)
	{
		if (!szKey || !*szKey)
		{
			return std::string();
		}
		return std::string(Localization::Lookup(szKey).toUTF8());
	}

	static std::string ResolveLogContext(CvPlayer& kPlayer, const std::string& sToken)
	{
		if (sToken.empty())
		{
			return sToken;
		}
		if (sToken[0] != '@')
		{
			// Merit logs store "level~context"; resolve a trailing stable
			// context token while keeping the non-localized level prefix.
			const size_t iSep = sToken.find("~@");
			if (iSep != std::string::npos)
			{
				const std::string sPrefix = sToken.substr(0, iSep + 1);
				const std::string sTail = sToken.substr(iSep + 1);
				const std::string sResolved = ResolveLogContext(kPlayer, sTail);
				if (sResolved != sTail)
				{
					return sPrefix + sResolved;
				}
			}
			return sToken;
		}
		const std::vector<std::string> vParts = Split(sToken, '~');
		if (vParts.empty())
		{
			return sToken;
		}
		if (vParts[0] == "@CITY" && vParts.size() >= 2)
		{
			CvCity* pCity = kPlayer.getCity(atoi(vParts[1].c_str()));
			return pCity ? std::string(pCity->getName()) : std::string();
		}
		if (vParts[0] == "@BUILDING" && vParts.size() >= 2)
		{
			const int iBuilding = GC.getInfoTypeForString(vParts[1].c_str(), true);
			CvBuildingEntry* pBuilding = iBuilding >= 0 ? GC.getBuildingInfo((BuildingTypes)iBuilding) : nullptr;
			return pBuilding ? LocalizedDescription(pBuilding->GetDescription()) : std::string();
		}
		if (vParts[0] == "@PROJECT" && vParts.size() >= 2)
		{
			const int iProject = GC.getInfoTypeForString(vParts[1].c_str(), true);
			CvProjectEntry* pProject = iProject >= 0 ? GC.getProjectInfo((ProjectTypes)iProject) : nullptr;
			return pProject ? LocalizedDescription(pProject->GetDescription()) : std::string();
		}
		if (vParts[0] == "@PLAYER" && vParts.size() >= 2)
		{
			const int iPlayer = atoi(vParts[1].c_str());
			if (iPlayer >= 0 && iPlayer < MAX_PLAYERS)
			{
				return std::string(GET_PLAYER((PlayerTypes)iPlayer).getName());
			}
			return std::string();
		}
		if (vParts[0] == "@UNIT" && vParts.size() >= 2)
		{
			CvUnit* pUnit = kPlayer.getUnit(atoi(vParts[1].c_str()));
			if (pUnit)
			{
				return std::string(pUnit->getName().c_str());
			}
			if (vParts.size() >= 3)
			{
				const int iUnitType = GC.getInfoTypeForString(vParts[2].c_str(), true);
				CvUnitEntry* pUnitInfo = iUnitType >= 0 ? GC.getUnitInfo((UnitTypes)iUnitType) : nullptr;
				if (pUnitInfo)
				{
					return LocalizedDescription(pUnitInfo->GetDescription());
				}
			}
			return std::string();
		}
		return sToken;
	}

	static std::string ResolveEventContext(const EventRule& kRule, const EventContext& kContext)
	{
		if (kRule.sContextType == "CITY_NAME")
		{
			return kContext.sCityToken;
		}
		if (kRule.sContextType == "BUILDING_NAME")
		{
			return kContext.sBuildingToken;
		}
		if (kRule.sContextType == "UNIT_NAME")
		{
			return kContext.sUnitToken;
		}
		if (kRule.sContextType == "PROJECT_NAME")
		{
			return kContext.sProjectToken;
		}
		if (kRule.sContextType == "MINOR_NAME")
		{
			return kContext.sMinorToken;
		}
		return std::string();
	}

	static void ApplyEventRules(CvPlayer& kPlayer, const char* szEventType,
		const char* szFilterType, const char* szFilterValue,
		const EventContext& kContext, int iMinorForAlliance = -1,
		const char* szFilterType2 = nullptr, const char* szFilterValue2 = nullptr,
		int iPointMultiplier = 1)
	{
		EnsureCache();
		for (size_t i = 0; i < g_cache.vChronicles.size(); ++i)
		{
			const ChronicleDef& kDef = g_cache.vChronicles[i];
			if (!FindChronicleForPlayer(kPlayer, kDef.sType.c_str()))
			{
				continue;
			}
			bool bAllianceRecorded = false;
			for (size_t r = 0; r < kDef.vEventRules.size(); ++r)
			{
				const EventRule& kRule = kDef.vEventRules[r];
				if (kRule.sEventType != szEventType)
				{
					continue;
				}
				if (kRule.bRequireHuman && !kPlayer.isHuman())
				{
					continue;
				}
				if (kRule.bRequireActivePlayer && GC.getGame().getActivePlayer() != kPlayer.GetID())
				{
					continue;
				}
				if (!kRule.sFilterType.empty())
				{
					bool bFilterMatched = false;
					if (szFilterType && kRule.sFilterType == szFilterType
						&& kRule.sFilterValue == (szFilterValue ? szFilterValue : ""))
					{
						bFilterMatched = true;
					}
					if (!bFilterMatched && szFilterType2 && kRule.sFilterType == szFilterType2
						&& kRule.sFilterValue == (szFilterValue2 ? szFilterValue2 : ""))
					{
						bFilterMatched = true;
					}
					if (!bFilterMatched)
					{
						continue;
					}
				}
				if (iMinorForAlliance >= 0 && !bAllianceRecorded)
				{
					bAllianceRecorded = PlayerChronicle::RecordAlliance(kPlayer, kDef.sType.c_str(), iMinorForAlliance);
					if (!bAllianceRecorded)
					{
						continue;
					}
				}

				PlayerChronicle::AddCounter(kPlayer, kDef.sType.c_str(), kRule.sCounterType.c_str(),
					kRule.iPoints * iPointMultiplier);
				if (kRule.bLogEntry)
				{
					const char* szKind = (kRule.sCounterType.compare(0, 4, "SVC_") == 0) ? "S" : "W";
					const std::string sContext = ResolveEventContext(kRule, kContext);
					PlayerChronicle::AddLog(kPlayer, kDef.sType.c_str(), szKind, kRule.sCounterType.c_str(), sContext.c_str());
				}
				GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerChronicleChanged,
					(int)kPlayer.GetID(), kDef.sType.c_str());
			}
		}
	}
}

void PlayerChronicle::OnCityCaptured(CvPlayer& kPlayer, CvCity& kCity, bool bConquest, PlayerTypes eOldOwner)
{
	EventContext kContext;
	kContext.sCityToken = std::string("@CITY~") + IntToString((int)kCity.GetID());
	const char* szConquest = (bConquest && eOldOwner != kPlayer.GetID()) ? "1" : "0";
	ApplyEventRules(kPlayer, "CITY_CAPTURED", "CONQUEST", szConquest, kContext);
}

void PlayerChronicle::OnBuildingConstructed(CvPlayer& kPlayer, CvCity& kCity, BuildingTypes eBuilding)
{
	CvBuildingEntry* pBuilding = GC.getBuildingInfo(eBuilding);
	if (!pBuilding)
	{
		return;
	}
	const int iPalaceClass = GC.getInfoTypeForString("BUILDINGCLASS_PALACE", true);
	const int iClass = pBuilding->GetBuildingClassType();
	if (iPalaceClass >= 0 && iClass == iPalaceClass)
	{
		return;
	}

	std::string sKind;
	CvBuildingClassInfo* pClass = GC.getBuildingClassInfo((BuildingClassTypes)iClass);
	if (pClass)
	{
		if (pClass->getMaxGlobalInstances() == 1)
		{
			sKind = "WORLD_WONDER";
		}
		else if (pClass->getMaxPlayerInstances() == 1)
		{
			sKind = "NATIONAL_WONDER";
		}
	}

	EventContext kContext;
	kContext.sBuildingToken = std::string("@BUILDING~") + (pBuilding->GetType() ? pBuilding->GetType() : "");
	ApplyEventRules(kPlayer, "BUILDING_CONSTRUCTED", "BUILDING_CLASS_KIND", sKind.c_str(), kContext);
}

void PlayerChronicle::OnCityFounded(CvPlayer& kPlayer, CvCity& kCity)
{
	EventContext kContext;
	kContext.sCityToken = std::string("@CITY~") + IntToString((int)kCity.GetID());
	const bool bSelfFounded = kCity.getOwner() == kPlayer.GetID()
		&& !kCity.IsOriginalCapital()
		&& kCity.getOriginalOwner() == kPlayer.GetID();
	ApplyEventRules(kPlayer, "CITY_FOUNDED", "SELF_FOUNDED", bSelfFounded ? "1" : "0", kContext);
}

void PlayerChronicle::OnAllianceChanged(CvPlayer& kPlayer, PlayerTypes eMinor,
	PlayerTypes eOldAlly, PlayerTypes eNewAlly)
{
	if (eNewAlly != kPlayer.GetID() || eNewAlly == eOldAlly || eMinor < 0 || eMinor >= MAX_PLAYERS)
	{
		return;
	}
	EventContext kContext;
	kContext.sMinorToken = std::string("@PLAYER~") + IntToString((int)eMinor);
	ApplyEventRules(kPlayer, "ALLIANCE_CHANGED", "ALLY_CHANGED", "1", kContext, (int)eMinor);
}

void PlayerChronicle::OnUnitCreated(CvPlayer& kPlayer, CvUnit& kUnit)
{
	EventContext kContext;
	const CvUnitEntry* pUnitInfo = GC.getUnitInfo(kUnit.getUnitType());
	kContext.sUnitToken = std::string("@UNIT~") + IntToString((int)kUnit.GetID())
		+ "~" + (pUnitInfo && pUnitInfo->GetType() ? pUnitInfo->GetType() : "");
	ApplyEventRules(kPlayer, "UNIT_CREATED", "UNIT_IS_GREAT_PERSON",
		kUnit.IsGreatPerson() ? "1" : "0", kContext);
}

void PlayerChronicle::OnPromotionRankChanged(CvPlayer& kPlayer, CvUnit& kUnit,
	const char* szLadder, int iOldRank, int iNewRank)
{
	if (iNewRank <= iOldRank || !szLadder)
	{
		return;
	}
	EventContext kContext;
	const CvUnitEntry* pUnitInfo = GC.getUnitInfo(kUnit.getUnitType());
	kContext.sUnitToken = std::string("@UNIT~") + IntToString((int)kUnit.GetID())
		+ "~" + (pUnitInfo && pUnitInfo->GetType() ? pUnitInfo->GetType() : "");
	ApplyEventRules(kPlayer, "PROMOTION_RANK_CHANGED", "LADDER", szLadder, kContext,
		-1, nullptr, nullptr, iNewRank - iOldRank);
}

void PlayerChronicle::OnProjectCompleted(CvPlayer& kPlayer, CvCity& kCity, ProjectTypes eProject)
{
	CvProjectEntry* pProject = GC.getProjectInfo(eProject);
	if (!pProject)
	{
		return;
	}
	EventContext kContext;
	kContext.sProjectToken = std::string("@PROJECT~") + (pProject->GetType() ? pProject->GetType() : "");
	ApplyEventRules(kPlayer, "PROJECT_COMPLETED",
		"PROJECT_MAX_GLOBAL", pProject->GetMaxGlobalInstances() == 1 ? "1" : "0",
		kContext, -1, "PROJECT_TYPE", pProject->GetType());
}

namespace
{
	static bool StartsWith(const std::string& sValue, const char* szPrefix)
	{
		if (!szPrefix)
		{
			return false;
		}
		const size_t iLen = strlen(szPrefix);
		return sValue.size() >= iLen && sValue.compare(0, iLen, szPrefix) == 0;
	}

	static void CollectSelfFoundedCities(CvPlayer& kPlayer, std::vector<std::string>& vTokens)
	{
		int iLoop;
		for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if (!pCity->IsOriginalCapital() && pCity->getOriginalOwner() == kPlayer.GetID())
			{
				vTokens.push_back(std::string("@CITY~") + IntToString((int)pCity->GetID()));
			}
		}
	}

	static void CollectOwnedWonders(CvPlayer& kPlayer, bool bWorld, std::vector<std::string>& vTokens)
	{
		const int iPalaceClass = GC.getInfoTypeForString("BUILDINGCLASS_PALACE", true);
		int iLoop;
		for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			CvCityBuildings* pBuildings = pCity->GetCityBuildings();
			if (!pBuildings)
			{
				continue;
			}
			for (int iBuilding = 0; iBuilding < GC.getNumBuildingInfos(); ++iBuilding)
			{
				CvBuildingEntry* pBuilding = GC.getBuildingInfo((BuildingTypes)iBuilding);
				if (!pBuilding)
				{
					continue;
				}
				const int iClass = pBuilding->GetBuildingClassType();
				if (iPalaceClass >= 0 && iClass == iPalaceClass)
				{
					continue;
				}
				CvBuildingClassInfo* pClass = GC.getBuildingClassInfo((BuildingClassTypes)iClass);
				if (!pClass)
				{
					continue;
				}
				const bool bMatch = bWorld ? (pClass->getMaxGlobalInstances() == 1)
					: (pClass->getMaxPlayerInstances() == 1);
				if (!bMatch)
				{
					continue;
				}
				if (pBuildings->GetNumBuilding((BuildingTypes)iBuilding) <= 0)
				{
					continue;
				}
				if (pBuildings->GetBuildingOriginalOwner((BuildingTypes)iBuilding) != (int)kPlayer.GetID())
				{
					continue;
				}
				vTokens.push_back(std::string("@BUILDING~")
					+ (pBuilding->GetType() ? pBuilding->GetType() : ""));
			}
		}
	}

	static void LogSyncDelta(CvPlayer& kPlayer, const char* szType, const std::string& sCounter,
		const std::vector<std::string>& vTokens, int iOldCount, int iNewCount)
	{
		if (iNewCount <= iOldCount)
		{
			return;
		}
		const char* szKind = StartsWith(sCounter, "SVC_") ? "S" : "W";
		for (int i = iOldCount; i < iNewCount; ++i)
		{
			const std::string sToken = (i >= 0 && i < (int)vTokens.size()) ? vTokens[i] : std::string();
			PlayerChronicle::AddLog(kPlayer, szType, szKind, sCounter.c_str(), sToken.c_str());
		}
	}

	static void ApplySyncRule(CvPlayer& kPlayer, const char* szType, const SyncRuleDef& kRule)
	{
		if (kRule.sRuleType == "FIEF_SLOTS")
		{
			const std::vector<PlayerFief::SlotInfo> vSlots =
				PlayerFief::GetSlots(kPlayer, kRule.sFiefType.c_str());
			int iCount = 0;
			int iMask = 0;
			for (size_t i = 0; i < vSlots.size(); ++i)
			{
				const int iSlot = vSlots[i].iSlot;
				if (iSlot >= 1 && iSlot <= 7)
				{
					++iCount;
					iMask |= (1 << iSlot);
				}
			}
			if (kRule.bSetMask)
			{
				PlayerChronicle::SetHouMask(kPlayer, szType, iMask);
			}
			if (!kRule.sCounterType.empty())
			{
				if (kRule.bAddToCounter)
				{
					PlayerChronicle::AddCounter(kPlayer, szType, kRule.sCounterType.c_str(), iCount);
				}
				else
				{
					PlayerChronicle::SetCounter(kPlayer, szType, kRule.sCounterType.c_str(), iCount);
				}
			}
		}
		else if (kRule.sRuleType == "ALLIES")
		{
			std::vector<int> vAllies;
			for (int i = 0; i < MAX_CIV_PLAYERS; ++i)
			{
				CvPlayer& kMinor = GET_PLAYER((PlayerTypes)i);
				if (kMinor.isAlive() && kMinor.isMinorCiv() && kMinor.GetMinorCivAI()
					&& kMinor.GetMinorCivAI()->GetAlly() == kPlayer.GetID())
				{
					vAllies.push_back(i);
				}
			}
			if (kRule.bSetList)
			{
				PlayerChronicle::SetAllies(kPlayer, szType, vAllies);
			}
			if (!kRule.sCounterType.empty())
			{
				if (kRule.bAddToCounter)
				{
					PlayerChronicle::AddCounter(kPlayer, szType, kRule.sCounterType.c_str(), (int)vAllies.size());
				}
				else
				{
					PlayerChronicle::SetCounter(kPlayer, szType, kRule.sCounterType.c_str(), (int)vAllies.size());
				}
			}
		}
		else if (kRule.sRuleType == "UNIT_RANK")
		{
			int iSum = 0;
			int iUnitLoop;
			for (CvUnit* pUnit = kPlayer.firstUnit(&iUnitLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iUnitLoop))
			{
				if (pUnit->IsDead())
				{
					continue;
				}
				int iRank = PromotionRank::GetRank(*pUnit, kRule.sRankLadder.c_str());
				if (kRule.iRankCap > 0)
				{
					iRank = std::min(iRank, kRule.iRankCap);
				}
				if (iRank > 0)
				{
					iSum += iRank;
				}
			}
			if (!kRule.sCounterType.empty())
			{
				if (kRule.bAddToCounter)
				{
					PlayerChronicle::AddCounter(kPlayer, szType, kRule.sCounterType.c_str(), iSum);
				}
				else
				{
					PlayerChronicle::SetCounter(kPlayer, szType, kRule.sCounterType.c_str(), iSum);
				}
			}
		}
		else if (kRule.sRuleType == "SELF_FOUNDED_CITIES")
		{
			std::vector<std::string> vTokens;
			CollectSelfFoundedCities(kPlayer, vTokens);
			const int iNew = (int)vTokens.size();
			if (!kRule.sCounterType.empty())
			{
				const int iOld = PlayerChronicle::GetCounter(kPlayer, szType, kRule.sCounterType.c_str());
				if (kRule.bLogEntry)
				{
					if (iNew > iOld)
					{
						LogSyncDelta(kPlayer, szType, kRule.sCounterType, vTokens, iOld, iNew);
						PlayerChronicle::SetCounter(kPlayer, szType, kRule.sCounterType.c_str(), iNew);
					}
				}
				else if (kRule.bAddToCounter)
				{
					PlayerChronicle::AddCounter(kPlayer, szType, kRule.sCounterType.c_str(), iNew);
				}
				else
				{
					PlayerChronicle::SetCounter(kPlayer, szType, kRule.sCounterType.c_str(), iNew);
				}
			}
		}
		else if (kRule.sRuleType == "WORLD_WONDERS" || kRule.sRuleType == "NATIONAL_WONDERS")
		{
			std::vector<std::string> vTokens;
			CollectOwnedWonders(kPlayer, kRule.sRuleType == "WORLD_WONDERS", vTokens);
			const int iNew = (int)vTokens.size();
			if (!kRule.sCounterType.empty())
			{
				const int iOld = PlayerChronicle::GetCounter(kPlayer, szType, kRule.sCounterType.c_str());
				if (kRule.bLogEntry)
				{
					LogSyncDelta(kPlayer, szType, kRule.sCounterType, vTokens, iOld, iNew);
					if (iNew != iOld)
					{
						PlayerChronicle::SetCounter(kPlayer, szType, kRule.sCounterType.c_str(), iNew);
					}
				}
				else if (kRule.bAddToCounter)
				{
					PlayerChronicle::AddCounter(kPlayer, szType, kRule.sCounterType.c_str(), iNew);
				}
				else
				{
					PlayerChronicle::SetCounter(kPlayer, szType, kRule.sCounterType.c_str(), iNew);
				}
			}
		}
	}
}

bool PlayerChronicle::RunSyncPhase(CvPlayer& kPlayer, const char* szType, const char* szPhase)
{
	EnsureCache();
	if (!szType || !szPhase)
	{
		return false;
	}
	const ChronicleDef* pDef = FindChronicleForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	std::vector<const SyncRuleDef*> vRules;
	std::string sGuardFlag;
	for (size_t i = 0; i < pDef->vSyncRules.size(); ++i)
	{
		const SyncRuleDef& kRule = pDef->vSyncRules[i];
		if (kRule.sPhase != szPhase)
		{
			continue;
		}
		vRules.push_back(&kRule);
		if (!kRule.sGuardFlag.empty())
		{
			sGuardFlag = kRule.sGuardFlag;
		}
	}
	if (vRules.empty())
	{
		return false;
	}
	if (!sGuardFlag.empty() && GetFlag(kPlayer, szType, sGuardFlag.c_str()))
	{
		return false;
	}
	for (size_t i = 0; i < vRules.size(); ++i)
	{
		ApplySyncRule(kPlayer, szType, *vRules[i]);
	}
	if (!sGuardFlag.empty())
	{
		SetFlag(kPlayer, szType, sGuardFlag.c_str(), true);
	}
	return true;
}

void PlayerChronicle::RunAutoSync(CvPlayer& kPlayer)
{
	if (!kPlayer.isAlive() || !kPlayer.isHuman())
	{
		return;
	}
	EnsureCache();
	std::set<std::string> sSeenPhases;
	std::vector<std::string> vPhases;
	for (size_t i = 0; i < g_cache.vChronicles.size(); ++i)
	{
		const ChronicleDef& kDef = g_cache.vChronicles[i];
		if (!FindChronicleForPlayer(kPlayer, kDef.sType.c_str()))
		{
			continue;
		}
		for (size_t r = 0; r < kDef.vSyncRules.size(); ++r)
		{
			const std::string& sPhase = kDef.vSyncRules[r].sPhase;
			if (sSeenPhases.insert(sPhase).second)
			{
				vPhases.push_back(sPhase);
			}
		}
	}
	for (size_t p = 0; p < vPhases.size(); ++p)
	{
		for (size_t i = 0; i < g_cache.vChronicles.size(); ++i)
		{
			RunSyncPhase(kPlayer, g_cache.vChronicles[i].sType.c_str(), vPhases[p].c_str());
		}
	}
}
