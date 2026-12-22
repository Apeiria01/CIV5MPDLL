#include "CvGameCoreDLLPCH.h"
#include "CvPlayerRelic.h"
#include "CvPlayer.h"
#include "CvCity.h"
#include "CvBuildingClasses.h"
#include "CvCultureClasses.h"
#include "CvGame.h"
#include "CvGlobals.h"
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
	struct ItemDef
	{
		std::string sItem;
		int iSortOrder;
		std::string sTheme;
		int iBuilding;
		int iBuildingClass;
		int iSlot;
		int iGreatWork;
		std::string sCreatorKey;

		ItemDef()
			: iSortOrder(0)
			, iBuilding(-1)
			, iBuildingClass(-1)
			, iSlot(0)
			, iGreatWork(-1)
		{
		}
	};

	struct ThemeDef
	{
		std::string sTheme;
		int iSortOrder;
		std::string sNameKey;
		std::string sDescriptionKey;
		int iCulture;
		bool bEngineTheming;

		ThemeDef()
			: iSortOrder(0)
			, iCulture(0)
			, bEngineTheming(false)
		{
		}
	};

	struct EffectDef
	{
		std::string sScope;
		int iExtraHappiness;
		int iGreatPeopleRateModifier;
		int iBuildingClassTourismModifier;

		EffectDef()
			: iExtraHappiness(0)
			, iGreatPeopleRateModifier(0)
			, iBuildingClassTourismModifier(0)
		{
		}
	};

	struct YieldDef
	{
		std::string sScope;
		std::string sApplyTo;
		int iYieldType;
		int iValue;

		YieldDef()
			: iYieldType(-1)
			, iValue(0)
		{
		}
	};

	struct RelicDef
	{
		std::string sType;
		std::string sCivType;
		std::string sChronicle;
		std::string sCounter;
		std::string sLegacyPrefix;
		std::vector<ItemDef> vItems;
		std::vector<ThemeDef> vThemes;
		std::vector<EffectDef> vEffects;
		std::vector<YieldDef> vYields;
	};

	struct Cache
	{
		bool bLoaded;
		std::vector<RelicDef> vRelics;
		std::map<std::string, int> mRelicByType;
		std::map<int, int> mGreatWorkToBuildingClass;
		std::map<int, int> mGreatWorkToRelic;
		std::set<int> sRelicBuildingClasses;
		std::map<int, std::set<int>> mAllowedGreatWorksByBuildingClass;

		Cache() : bLoaded(false) {}
	};

	struct State
	{
		std::set<std::string> sItems;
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

	static int FindRelicIndex(const std::string& sType)
	{
		std::map<std::string, int>::const_iterator it = g_cache.mRelicByType.find(sType);
		return it == g_cache.mRelicByType.end() ? -1 : it->second;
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

		Database::Results kRelics;
		if (pDB->SelectAll(kRelics, "PlayerRelics"))
		{
			while (kRelics.Step())
			{
				RelicDef kDef;
				kDef.sType = GetTextOrEmpty(kRelics, "Type");
				kDef.sCivType = GetTextOrEmpty(kRelics, "CivType");
				kDef.sChronicle = GetTextOrEmpty(kRelics, "ChronicleType");
				kDef.sCounter = GetTextOrEmpty(kRelics, "CounterType");
				kDef.sLegacyPrefix = GetTextOrEmpty(kRelics, "LegacyMaskPrefix");
				if (!kDef.sType.empty())
				{
					g_cache.mRelicByType[kDef.sType] = (int)g_cache.vRelics.size();
					g_cache.vRelics.push_back(kDef);
				}
			}
		}

		Database::Results kItems;
		if (pDB->SelectAll(kItems, "PlayerRelic_Items"))
		{
			while (kItems.Step())
			{
				const int iRelic = FindRelicIndex(GetTextOrEmpty(kItems, "RelicType"));
				if (iRelic < 0)
				{
					continue;
				}
				ItemDef kItem;
				kItem.sItem = SanitizeValue(GetTextOrEmpty(kItems, "ItemType").c_str());
				kItem.iSortOrder = kItems.GetInt("SortOrder");
				kItem.sTheme = GetTextOrEmpty(kItems, "ThemeType");
				const std::string sBuilding = GetTextOrEmpty(kItems, "BuildingType");
				kItem.iBuilding = sBuilding.empty() ? -1 : GC.getInfoTypeForString(sBuilding.c_str(), true);
				kItem.iSlot = kItems.GetInt("SlotIndex");
				const std::string sGreatWork = GetTextOrEmpty(kItems, "GreatWorkType");
				kItem.iGreatWork = sGreatWork.empty() ? -1 : GC.getInfoTypeForString(sGreatWork.c_str(), true);
				kItem.sCreatorKey = GetTextOrEmpty(kItems, "CreatorKey");
				if (kItem.iBuilding >= 0)
				{
					CvBuildingEntry* pBuilding = GC.getBuildingInfo((BuildingTypes)kItem.iBuilding);
					if (pBuilding)
					{
						kItem.iBuildingClass = pBuilding->GetBuildingClassType();
					}
				}
				if (!kItem.sItem.empty())
				{
					g_cache.vRelics[iRelic].vItems.push_back(kItem);
				}
			}
		}

		Database::Results kThemes;
		if (pDB->SelectAll(kThemes, "PlayerRelic_Themes"))
		{
			while (kThemes.Step())
			{
				const int iRelic = FindRelicIndex(GetTextOrEmpty(kThemes, "RelicType"));
				if (iRelic < 0)
				{
					continue;
				}
				ThemeDef kTheme;
				kTheme.sTheme = GetTextOrEmpty(kThemes, "ThemeType");
				kTheme.iSortOrder = kThemes.GetInt("SortOrder");
				kTheme.sNameKey = GetTextOrEmpty(kThemes, "NameKey");
				kTheme.sDescriptionKey = GetTextOrEmpty(kThemes, "DescriptionKey");
				kTheme.iCulture = kThemes.GetInt("Culture");
				kTheme.bEngineTheming = kThemes.GetInt("EngineTheming") != 0;
				if (!kTheme.sTheme.empty())
				{
					g_cache.vRelics[iRelic].vThemes.push_back(kTheme);
				}
			}
		}

		Database::Results kEffects;
		if (pDB->SelectAll(kEffects, "PlayerRelic_Effects"))
		{
			while (kEffects.Step())
			{
				const int iRelic = FindRelicIndex(GetTextOrEmpty(kEffects, "RelicType"));
				if (iRelic < 0)
				{
					continue;
				}
				EffectDef kEffect;
				kEffect.sScope = GetTextOrEmpty(kEffects, "Scope");
				kEffect.iExtraHappiness = kEffects.GetInt("ExtraHappiness");
				kEffect.iGreatPeopleRateModifier = kEffects.GetInt("GreatPeopleRateModifier");
				kEffect.iBuildingClassTourismModifier = kEffects.GetInt("BuildingClassTourismModifier");
				if (!kEffect.sScope.empty())
				{
					g_cache.vRelics[iRelic].vEffects.push_back(kEffect);
				}
			}
		}

		Database::Results kYields;
		if (pDB->SelectAll(kYields, "PlayerRelic_Yields"))
		{
			while (kYields.Step())
			{
				const int iRelic = FindRelicIndex(GetTextOrEmpty(kYields, "RelicType"));
				if (iRelic < 0)
				{
					continue;
				}
				YieldDef kYield;
				kYield.sScope = GetTextOrEmpty(kYields, "Scope");
				kYield.sApplyTo = GetTextOrEmpty(kYields, "ApplyTo");
				const std::string sYield = GetTextOrEmpty(kYields, "YieldType");
				kYield.iYieldType = sYield.empty() ? -1 : GC.getInfoTypeForString(sYield.c_str(), true);
				kYield.iValue = kYields.GetInt("Value");
				if (!kYield.sScope.empty() && kYield.iYieldType >= 0)
				{
					g_cache.vRelics[iRelic].vYields.push_back(kYield);
				}
			}
		}

		for (size_t iRelic = 0; iRelic < g_cache.vRelics.size(); ++iRelic)
		{
			RelicDef& kDef = g_cache.vRelics[iRelic];
			std::sort(kDef.vItems.begin(), kDef.vItems.end(), [](const ItemDef& a, const ItemDef& b)
			{
				return a.iSortOrder < b.iSortOrder;
			});
			std::sort(kDef.vThemes.begin(), kDef.vThemes.end(), [](const ThemeDef& a, const ThemeDef& b)
			{
				return a.iSortOrder < b.iSortOrder;
			});
			for (size_t iItem = 0; iItem < kDef.vItems.size(); ++iItem)
			{
				const ItemDef& kItem = kDef.vItems[iItem];
				if (kItem.iGreatWork >= 0 && kItem.iBuildingClass >= 0)
				{
					g_cache.mGreatWorkToBuildingClass[kItem.iGreatWork] = kItem.iBuildingClass;
					g_cache.mGreatWorkToRelic[kItem.iGreatWork] = (int)iRelic;
					g_cache.sRelicBuildingClasses.insert(kItem.iBuildingClass);
					g_cache.mAllowedGreatWorksByBuildingClass[kItem.iBuildingClass].insert(kItem.iGreatWork);
				}
			}
		}

		g_cache.bLoaded = true;
	}

	static const RelicDef* FindRelicForPlayer(const CvPlayer& kPlayer, const char* szType)
	{
		if (!szType)
		{
			return nullptr;
		}
		EnsureCache();
		const int iIndex = FindRelicIndex(szType);
		if (iIndex < 0)
		{
			return nullptr;
		}
		const RelicDef& kDef = g_cache.vRelics[iIndex];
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

	static const ItemDef* FindItem(const RelicDef& kDef, const char* szItem)
	{
		if (!szItem)
		{
			return nullptr;
		}
		for (size_t i = 0; i < kDef.vItems.size(); ++i)
		{
			if (kDef.vItems[i].sItem == szItem)
			{
				return &kDef.vItems[i];
			}
		}
		return nullptr;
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
		std::string sRelic;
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
					sRelic.clear();
				}
				else if (sHeader.compare(0, 6, "RELIC:") == 0)
				{
					sRelic = sHeader.substr(6);
					kStates[sRelic];
				}
				continue;
			}
			if (!sRelic.empty() && !sLine.empty())
			{
				kStates[sRelic].sItems.insert(SanitizeValue(sLine.c_str()));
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
			kOut << "[RELIC:" << it->first << "]\n";
			for (std::set<std::string>::const_iterator itItem = it->second.sItems.begin();
				itItem != it->second.sItems.end(); ++itItem)
			{
				kOut << *itItem << "\n";
			}
			kOut << "[end]\n";
		}
		return kOut.str();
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

	static void MigrateLegacy(CvPlayer& kPlayer, const RelicDef& kDef, State& kState)
	{
		if (kDef.sLegacyPrefix.empty())
		{
			return;
		}
		const std::string sData = kPlayer.getScriptData();
		if (sData.empty())
		{
			return;
		}
		std::string sBody;
		if (!FindScriptSegment(sData, kDef.sLegacyPrefix, sBody))
		{
			return;
		}
		const int iMask = atoi(sBody.c_str());
		for (size_t i = 0; i < kDef.vItems.size(); ++i)
		{
			const ItemDef& kItem = kDef.vItems[i];
			if (kItem.iSortOrder >= 0 && kItem.iSortOrder < 31 && (iMask & (1 << kItem.iSortOrder)) != 0)
			{
				kState.sItems.insert(kItem.sItem);
			}
		}
	}

	static State* EnsureState(CvPlayer& kPlayer, const RelicDef& kDef,
		std::map<std::string, State>& kStates, bool& bCreated)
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

	struct ParsedStateCache
	{
		std::string sRaw;
		std::map<std::string, State> kStates;
	};

	static std::map<int, ParsedStateCache> g_parsedStateCache;

	static const std::map<std::string, State>& GetParsedStatesCached(const CvPlayer& kPlayer)
	{
		const int iPlayer = (int)kPlayer.GetID();
		const std::string sRaw = kPlayer.getPlayerRelicState();
		std::map<int, ParsedStateCache>::iterator it = g_parsedStateCache.find(iPlayer);
		if (it == g_parsedStateCache.end() || it->second.sRaw != sRaw)
		{
			ParsedStateCache kEntry;
			kEntry.sRaw = sRaw;
			kEntry.kStates = ParseStates(sRaw);
			g_parsedStateCache[iPlayer] = kEntry;
			it = g_parsedStateCache.find(iPlayer);
		}
		return it->second.kStates;
	}

	static void SaveStates(CvPlayer& kPlayer, const std::map<std::string, State>& kStates)
	{
		kPlayer.setPlayerRelicState(SerializeStates(kStates));
	}

	static int CountItems(const RelicDef& kDef, const State& kState)
	{
		int iCount = 0;
		for (size_t i = 0; i < kDef.vItems.size(); ++i)
		{
			if (kState.sItems.find(kDef.vItems[i].sItem) != kState.sItems.end())
			{
				++iCount;
			}
		}
		return iCount;
	}

	static void SyncCounter(CvPlayer& kPlayer, const RelicDef& kDef, const State& kState)
	{
		if (kDef.sChronicle.empty() || kDef.sCounter.empty())
		{
			return;
		}
		const int iCount = CountItems(kDef, kState);
		if (PlayerChronicle::GetCounter(kPlayer, kDef.sChronicle.c_str(), kDef.sCounter.c_str()) != iCount)
		{
			PlayerChronicle::SetCounter(kPlayer, kDef.sChronicle.c_str(), kDef.sCounter.c_str(), iCount);
		}
	}

	static bool IsScopeActive(const RelicDef& kDef, const State& kState, const std::string& sScope)
	{
		if (sScope == "COMPLETE")
		{
			return !kDef.vItems.empty() && CountItems(kDef, kState) == (int)kDef.vItems.size();
		}
		bool bAny = false;
		for (size_t i = 0; i < kDef.vItems.size(); ++i)
		{
			const ItemDef& kItem = kDef.vItems[i];
			if (kItem.sTheme != sScope)
			{
				continue;
			}
			bAny = true;
			if (kState.sItems.find(kItem.sItem) == kState.sItems.end())
			{
				return false;
			}
		}
		return bAny;
	}

	static void SyncDerived(CvPlayer& kPlayer)
	{
		kPlayer.DoUpdateHappiness();
		kPlayer.recomputeGreatPeopleModifiers();
		int iLoop;
		for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			pCity->UpdateAllNonPlotYields();
		}
	}

	static void ApplyTurnEffects(CvPlayer& kPlayer, const RelicDef& kDef, const State& kState)
	{
		for (size_t i = 0; i < kDef.vYields.size(); ++i)
		{
			const YieldDef& kYield = kDef.vYields[i];
			if (kYield.sApplyTo != "PLAYER")
			{
				continue;
			}
			if (!IsScopeActive(kDef, kState, kYield.sScope))
			{
				continue;
			}
			if (kYield.iYieldType == YIELD_CULTURE)
			{
				kPlayer.changeJONSCulture(kYield.iValue);
			}
			else if (kYield.iYieldType == YIELD_FAITH)
			{
				kPlayer.ChangeFaith(kYield.iValue);
			}
			else if (kYield.iYieldType == YIELD_GOLD)
			{
				kPlayer.GetTreasury()->ChangeGold(kYield.iValue);
			}
			else if (kYield.iYieldType == YIELD_GOLDEN_AGE_POINTS)
			{
				kPlayer.ChangeGoldenAgeProgressMeter(kYield.iValue);
			}
			else if (kYield.iYieldType == YIELD_SCIENCE)
			{
				TechTypes eTech = kPlayer.GetPlayerTechs()->GetCurrentResearch();
				if (eTech != NO_TECH)
				{
					GET_TEAM(kPlayer.getTeam()).GetTeamTechs()->ChangeResearchProgress(eTech, kYield.iValue, kPlayer.GetID());
				}
			}
		}
	}

	static int GetPlayerEffectSum(const CvPlayer& kPlayer, int EffectDef::*pField)
	{
		if (kPlayer.getPlayerRelicState().empty())
		{
			return 0;
		}
		EnsureCache();
		const std::map<std::string, State>& kStates = GetParsedStatesCached(kPlayer);
		int iTotal = 0;
		for (size_t i = 0; i < g_cache.vRelics.size(); ++i)
		{
			const RelicDef& kDef = g_cache.vRelics[i];
			if (kDef.vEffects.empty() || !FindRelicForPlayer(kPlayer, kDef.sType.c_str()))
			{
				continue;
			}
			std::map<std::string, State>::const_iterator it = kStates.find(kDef.sType);
			if (it == kStates.end())
			{
				continue;
			}
			for (size_t e = 0; e < kDef.vEffects.size(); ++e)
			{
				const EffectDef& kEffect = kDef.vEffects[e];
				if (IsScopeActive(kDef, it->second, kEffect.sScope))
				{
					iTotal += kEffect.*pField;
				}
			}
		}
		return iTotal;
	}

	static void NotifyChanged(CvPlayer& kPlayer, const RelicDef& kDef)
	{
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerRelicChanged, (int)kPlayer.GetID(), kDef.sType.c_str());
	}

	static int FindRelicCity(CvPlayer& kPlayer, const ItemDef& kItem)
	{
		if (kItem.iBuilding < 0)
		{
			return -1;
		}
		const BuildingTypes eBuilding = (BuildingTypes)kItem.iBuilding;
		int iLoop;
		for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if (pCity->GetCityBuildings() && pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
			{
				return pCity->GetID();
			}
		}
		return -1;
	}

	static void RemoveEmptyRelicBuildings(CvPlayer& kPlayer, const RelicDef& kDef, const State& kState)
	{
		std::set<int> sNeededBuildings;
		for (size_t i = 0; i < kDef.vItems.size(); ++i)
		{
			const ItemDef& kItem = kDef.vItems[i];
			if (kItem.iBuilding >= 0 && kState.sItems.find(kItem.sItem) != kState.sItems.end())
			{
				sNeededBuildings.insert(kItem.iBuilding);
			}
		}
		std::set<int> sAllBuildings;
		for (size_t i = 0; i < kDef.vItems.size(); ++i)
		{
			if (kDef.vItems[i].iBuilding >= 0)
			{
				sAllBuildings.insert(kDef.vItems[i].iBuilding);
			}
		}
		for (std::set<int>::const_iterator it = sAllBuildings.begin(); it != sAllBuildings.end(); ++it)
		{
			if (sNeededBuildings.find(*it) != sNeededBuildings.end())
			{
				continue;
			}
			const BuildingTypes eBuilding = (BuildingTypes)*it;
			CvBuildingEntry* pBuilding = GC.getBuildingInfo(eBuilding);
			if (!pBuilding)
			{
				continue;
			}
			// Only unbuildable relic carriers are cleaned up automatically; never
			// delete a normally buildable/shared building from a city.
			if (pBuilding->GetProductionCost() >= 0)
			{
				continue;
			}
			const BuildingClassTypes eClass = (BuildingClassTypes)pBuilding->GetBuildingClassType();
			int iLoop;
			for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
			{
				CvCityBuildings* pBuildings = pCity->GetCityBuildings();
				if (!pBuildings || pBuildings->GetNumBuilding(eBuilding) <= 0)
				{
					continue;
				}
				bool bHasGreatWork = false;
				const int iSlots = pBuilding->GetGreatWorkCount();
				for (int iSlot = 0; iSlot < iSlots; ++iSlot)
				{
					if (pBuildings->GetBuildingGreatWork(eClass, iSlot) >= 0)
					{
						bHasGreatWork = true;
						break;
					}
				}
				if (!bHasGreatWork)
				{
					pBuildings->SetNumRealBuilding(eBuilding, 0);
				}
			}
		}
	}

	static std::map<int, int> BuildGreatWorkClassSlots()
	{
		std::map<int, int> mClassSlots;
		for (int iBuilding = 0; iBuilding < GC.getNumBuildingInfos(); ++iBuilding)
		{
			CvBuildingEntry* pBuilding = GC.getBuildingInfo((BuildingTypes)iBuilding);
			if (!pBuilding || pBuilding->GetGreatWorkCount() <= 0)
			{
				continue;
			}
			const int iBuildingClass = pBuilding->GetBuildingClassType();
			std::map<int, int>::iterator it = mClassSlots.find(iBuildingClass);
			if (it == mClassSlots.end() || it->second < pBuilding->GetGreatWorkCount())
			{
				mClassSlots[iBuildingClass] = pBuilding->GetGreatWorkCount();
			}
		}
		return mClassSlots;
	}

	static bool FindGreatWorkInPlayer(CvPlayer& kPlayer, GreatWorkType eGreatWork,
		int& iCityID, int& iClass, int& iSlot)
	{
		const std::map<int, int> mClassSlots = BuildGreatWorkClassSlots();
		int iLoop;
		for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			CvCityBuildings* pBuildings = pCity->GetCityBuildings();
			if (!pBuildings)
			{
				continue;
			}
			for (std::map<int, int>::const_iterator itClass = mClassSlots.begin(); itClass != mClassSlots.end(); ++itClass)
			{
				const int iBuildingClass = itClass->first;
				for (int iSlotLoop = 0; iSlotLoop < itClass->second; ++iSlotLoop)
				{
					const int iGW = pBuildings->GetBuildingGreatWork((BuildingClassTypes)iBuildingClass, iSlotLoop);
					if (iGW >= 0 && GC.getGame().GetGameCulture()->GetGreatWorkType(iGW) == eGreatWork)
					{
						iCityID = pCity->GetID();
						iClass = iBuildingClass;
						iSlot = iSlotLoop;
						return true;
					}
				}
			}
		}
		return false;
	}

	static bool PlaceRelicGreatWork(CvPlayer& kPlayer, const ItemDef& kItem)
	{
		if (kItem.iGreatWork < 0)
		{
			return true;
		}
		if (kItem.iBuilding < 0 || kItem.iBuildingClass < 0)
		{
			return false;
		}
		const int iCityID = FindRelicCity(kPlayer, kItem);
		if (iCityID < 0)
		{
			return false;
		}
		CvCity* pCity = kPlayer.getCity(iCityID);
		if (!pCity || !pCity->GetCityBuildings())
		{
			return false;
		}
		CvCityBuildings* pBuildings = pCity->GetCityBuildings();
		const BuildingClassTypes eClass = (BuildingClassTypes)kItem.iBuildingClass;
		const GreatWorkType eGreatWork = (GreatWorkType)kItem.iGreatWork;
		CvBuildingEntry* pBuilding = GC.getBuildingInfo((BuildingTypes)kItem.iBuilding);
		if (!pBuilding)
		{
			return false;
		}
		const int iSlots = pBuilding->GetGreatWorkCount();
		if (iSlots <= 0)
		{
			return false;
		}
		for (int iSlot = 0; iSlot < iSlots; ++iSlot)
		{
			const int iGW = pBuildings->GetBuildingGreatWork(eClass, iSlot);
			if (iGW >= 0 && GC.getGame().GetGameCulture()->GetGreatWorkType(iGW) == eGreatWork)
			{
				return true;
			}
		}

		int iOldCity = -1;
		int iOldClass = -1;
		int iOldSlot = -1;
		const bool bExists = FindGreatWorkInPlayer(kPlayer, eGreatWork, iOldCity, iOldClass, iOldSlot);

		int iTargetSlot = -1;
		if (kItem.iSlot >= 0 && kItem.iSlot < iSlots
			&& pBuildings->GetBuildingGreatWork(eClass, kItem.iSlot) < 0)
		{
			iTargetSlot = kItem.iSlot;
		}
		else
		{
			for (int iSlot = 0; iSlot < iSlots; ++iSlot)
			{
				if (pBuildings->GetBuildingGreatWork(eClass, iSlot) < 0)
				{
					iTargetSlot = iSlot;
					break;
				}
			}
		}
		if (iTargetSlot < 0)
		{
			return bExists;
		}

		int iGreatWork = -1;
		if (bExists)
		{
			CvCity* pOldCity = kPlayer.getCity(iOldCity);
			if (!pOldCity || !pOldCity->GetCityBuildings())
			{
				return false;
			}
			iGreatWork = pOldCity->GetCityBuildings()->GetBuildingGreatWork((BuildingClassTypes)iOldClass, iOldSlot);
			if (iGreatWork < 0)
			{
				return false;
			}
			if (iOldCity != iCityID || iOldClass != (int)eClass || iOldSlot != iTargetSlot)
			{
				pOldCity->GetCityBuildings()->SetBuildingGreatWork((BuildingClassTypes)iOldClass, iOldSlot, -1);
			}
		}
		else
		{
			CvString szCreator;
			if (!kItem.sCreatorKey.empty())
			{
				szCreator = Localization::Lookup(kItem.sCreatorKey.c_str()).toUTF8();
			}
			else
			{
				szCreator = kPlayer.getCivilizationShortDescription();
			}
			iGreatWork = GC.getGame().GetGameCulture()->CreateGreatWork(eGreatWork,
				CultureHelpers::GetGreatWorkClass(eGreatWork), kPlayer.GetID(),
				kPlayer.GetCurrentEra(), szCreator);
			if (iGreatWork < 0)
			{
				return false;
			}
		}
		if (!pBuildings->SetBuildingGreatWork(eClass, iTargetSlot, iGreatWork))
		{
			return bExists;
		}
		return true;
	}
}

void PlayerRelic::ResetCache()
{
	g_cache = Cache();
	g_parsedStateCache.clear();
}

int PlayerRelic::GetMask(CvPlayer& kPlayer, const char* szType)
{
	const RelicDef* pDef = FindRelicForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerRelicState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	int iMask = 0;
	for (size_t i = 0; i < pDef->vItems.size(); ++i)
	{
		const ItemDef& kItem = pDef->vItems[i];
		if (kItem.iSortOrder >= 0 && kItem.iSortOrder < 31
			&& pState->sItems.find(kItem.sItem) != pState->sItems.end())
		{
			iMask |= (1 << kItem.iSortOrder);
		}
	}
	return iMask;
}

bool PlayerRelic::SetMask(CvPlayer& kPlayer, const char* szType, int iMask)
{
	const RelicDef* pDef = FindRelicForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerRelicState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	pState->sItems.clear();
	for (size_t i = 0; i < pDef->vItems.size(); ++i)
	{
		const ItemDef& kItem = pDef->vItems[i];
		if (kItem.iSortOrder >= 0 && kItem.iSortOrder < 31 && (iMask & (1 << kItem.iSortOrder)) != 0)
		{
			pState->sItems.insert(kItem.sItem);
		}
	}
	SaveStates(kPlayer, kStates);
	SyncCounter(kPlayer, *pDef, *pState);
	NotifyChanged(kPlayer, *pDef);
	SyncDerived(kPlayer);
	return true;
}

bool PlayerRelic::Has(CvPlayer& kPlayer, const char* szType, const char* szItem)
{
	const RelicDef* pDef = FindRelicForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	const ItemDef* pItem = FindItem(*pDef, szItem);
	if (!pItem)
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerRelicState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	return pState->sItems.find(pItem->sItem) != pState->sItems.end();
}

bool PlayerRelic::Grant(CvPlayer& kPlayer, const char* szType, const char* szItem)
{
	const RelicDef* pDef = FindRelicForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	const ItemDef* pItem = FindItem(*pDef, szItem);
	if (!pItem)
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerRelicState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (pState->sItems.find(pItem->sItem) != pState->sItems.end())
	{
		EnsureBuilding(kPlayer, szType, szItem);
		PlaceRelicGreatWork(kPlayer, *pItem);
		return true;
	}
	if (EnsureBuilding(kPlayer, szType, szItem) < 0)
	{
		return false;
	}
	if (!PlaceRelicGreatWork(kPlayer, *pItem))
	{
		return false;
	}
	pState->sItems.insert(pItem->sItem);
	SaveStates(kPlayer, kStates);
	SyncCounter(kPlayer, *pDef, *pState);
	NotifyChanged(kPlayer, *pDef);
	SyncDerived(kPlayer);
	return true;
}

bool PlayerRelic::GrantItem(CvPlayer& kPlayer, const char* szItem)
{
	if (!szItem)
	{
		return false;
	}
	EnsureCache();
	for (size_t i = 0; i < g_cache.vRelics.size(); ++i)
	{
		const RelicDef& kDef = g_cache.vRelics[i];
		if (FindItem(kDef, szItem))
		{
			return Grant(kPlayer, kDef.sType.c_str(), szItem);
		}
	}
	return false;
}

int PlayerRelic::Tidy(CvPlayer& kPlayer, const char* szType)
{
	const RelicDef* pDef = FindRelicForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerRelicState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (!pState)
	{
		return 0;
	}
	for (size_t i = 0; i < pDef->vItems.size(); ++i)
	{
		const ItemDef& kItem = pDef->vItems[i];
		if (kItem.iBuilding >= 0 && pState->sItems.find(kItem.sItem) != pState->sItems.end())
		{
			EnsureBuilding(kPlayer, szType, kItem.sItem.c_str());
		}
	}

	std::map<int, int> mFound;
	const std::map<int, int> mClassSlots = BuildGreatWorkClassSlots();
	int iMoved = 0;
	int iLoop;
	for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		CvCityBuildings* pBuildings = pCity->GetCityBuildings();
		if (!pBuildings)
		{
			continue;
		}
		for (std::map<int, int>::const_iterator itClass = mClassSlots.begin(); itClass != mClassSlots.end(); ++itClass)
		{
			const int iClass = itClass->first;
			for (int iSlot = 0; iSlot < itClass->second; ++iSlot)
			{
				const int iGW = pBuildings->GetBuildingGreatWork((BuildingClassTypes)iClass, iSlot);
				if (iGW < 0)
				{
					continue;
				}
				const GreatWorkType eType = GC.getGame().GetGameCulture()->GetGreatWorkType(iGW);
				for (size_t iItem = 0; iItem < pDef->vItems.size(); ++iItem)
				{
					const ItemDef& kItem = pDef->vItems[iItem];
					if (kItem.iGreatWork < 0 || (GreatWorkType)kItem.iGreatWork != eType)
					{
						continue;
					}
					if (pState->sItems.find(kItem.sItem) == pState->sItems.end())
					{
						continue;
					}
					mFound[(int)iItem] = iGW;
					if (iClass != kItem.iBuildingClass)
					{
						pBuildings->SetBuildingGreatWork((BuildingClassTypes)iClass, iSlot, -1);
						++iMoved;
					}
					break;
				}
			}
		}
	}

	std::set<int> sRelicClasses;
	for (size_t i = 0; i < pDef->vItems.size(); ++i)
	{
		if (pDef->vItems[i].iBuildingClass >= 0)
		{
			sRelicClasses.insert(pDef->vItems[i].iBuildingClass);
		}
	}
	for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
	{
		CvCityBuildings* pBuildings = pCity->GetCityBuildings();
		if (!pBuildings)
		{
			continue;
		}
		for (std::set<int>::const_iterator it = sRelicClasses.begin(); it != sRelicClasses.end(); ++it)
		{
			const BuildingClassTypes eClass = (BuildingClassTypes)*it;
			std::map<int, int>::const_iterator itClass = mClassSlots.find((int)eClass);
			if (itClass == mClassSlots.end())
			{
				continue;
			}
			for (int iSlot = 0; iSlot < itClass->second; ++iSlot)
			{
				const int iGW = pBuildings->GetBuildingGreatWork(eClass, iSlot);
				if (iGW < 0)
				{
					continue;
				}
				const GreatWorkType eType = GC.getGame().GetGameCulture()->GetGreatWorkType(iGW);
				for (size_t iItem = 0; iItem < pDef->vItems.size(); ++iItem)
				{
					if (pDef->vItems[iItem].iGreatWork >= 0 && (GreatWorkType)pDef->vItems[iItem].iGreatWork == eType)
					{
						pBuildings->SetBuildingGreatWork(eClass, iSlot, -1);
						break;
					}
				}
			}
		}
	}

	for (size_t iItem = 0; iItem < pDef->vItems.size(); ++iItem)
	{
		const ItemDef& kItem = pDef->vItems[iItem];
		if (pState->sItems.find(kItem.sItem) == pState->sItems.end() || kItem.iGreatWork < 0)
		{
			continue;
		}
		const int iCityID = FindRelicCity(kPlayer, kItem);
		if (iCityID < 0)
		{
			continue;
		}
		CvCity* pCity = kPlayer.getCity(iCityID);
		CvCityBuildings* pBuildings = pCity ? pCity->GetCityBuildings() : nullptr;
		CvBuildingEntry* pBuilding = GC.getBuildingInfo((BuildingTypes)kItem.iBuilding);
		if (!pBuildings || !pBuilding || pBuilding->GetGreatWorkCount() <= 0)
		{
			continue;
		}
		const BuildingClassTypes eClass = (BuildingClassTypes)kItem.iBuildingClass;
		int iTargetSlot = -1;
		if (kItem.iSlot >= 0 && kItem.iSlot < pBuilding->GetGreatWorkCount()
			&& pBuildings->GetBuildingGreatWork(eClass, kItem.iSlot) < 0)
		{
			iTargetSlot = kItem.iSlot;
		}
		else
		{
			for (int iSlot = 0; iSlot < pBuilding->GetGreatWorkCount(); ++iSlot)
			{
				if (pBuildings->GetBuildingGreatWork(eClass, iSlot) < 0)
				{
					iTargetSlot = iSlot;
					break;
				}
			}
		}
		std::map<int, int>::const_iterator itFound = mFound.find((int)iItem);
		if (itFound != mFound.end() && iTargetSlot >= 0)
		{
			pBuildings->SetBuildingGreatWork(eClass, iTargetSlot, itFound->second);
		}
		else
		{
			PlaceRelicGreatWork(kPlayer, kItem);
		}
	}
	return iMoved;
}

bool PlayerRelic::Clear(CvPlayer& kPlayer, const char* szType, const char* szItem)
{
	const RelicDef* pDef = FindRelicForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	const ItemDef* pItem = FindItem(*pDef, szItem);
	if (!pItem)
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerRelicState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	const bool bExisted = pState->sItems.erase(pItem->sItem) > 0;
	if (bCreated || bExisted)
	{
		SaveStates(kPlayer, kStates);
		SyncCounter(kPlayer, *pDef, *pState);
		NotifyChanged(kPlayer, *pDef);
		SyncDerived(kPlayer);
	}
	return bExisted;
}

int PlayerRelic::GetCount(CvPlayer& kPlayer, const char* szType)
{
	const RelicDef* pDef = FindRelicForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerRelicState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	SyncCounter(kPlayer, *pDef, *pState);
	return CountItems(*pDef, *pState);
}

int PlayerRelic::GetThemeCulture(CvPlayer& kPlayer, const char* szType)
{
	const RelicDef* pDef = FindRelicForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerRelicState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	int iTotal = 0;
	for (size_t iTheme = 0; iTheme < pDef->vThemes.size(); ++iTheme)
	{
		const ThemeDef& kTheme = pDef->vThemes[iTheme];
		if (kTheme.bEngineTheming || kTheme.sTheme.empty())
		{
			continue;
		}
		bool bAny = false;
		bool bAll = true;
		for (size_t iItem = 0; iItem < pDef->vItems.size(); ++iItem)
		{
			const ItemDef& kItem = pDef->vItems[iItem];
			if (kItem.sTheme != kTheme.sTheme)
			{
				continue;
			}
			bAny = true;
			if (pState->sItems.find(kItem.sItem) == pState->sItems.end())
			{
				bAll = false;
				break;
			}
		}
		if (bAny && bAll)
		{
			iTotal += kTheme.iCulture;
		}
	}
	return iTotal;
}

int PlayerRelic::EnsureBuilding(CvPlayer& kPlayer, const char* szType, const char* szItem)
{
	const RelicDef* pDef = FindRelicForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return -1;
	}
	const ItemDef* pItem = FindItem(*pDef, szItem);
	if (!pItem)
	{
		return -1;
	}
	if (pItem->iBuilding < 0)
	{
		return -1;
	}
	const int iExisting = FindRelicCity(kPlayer, *pItem);
	if (iExisting >= 0)
	{
		return iExisting;
	}
	CvCity* pCapital = kPlayer.getCapitalCity();
	if (!pCapital || !pCapital->GetCityBuildings())
	{
		return -1;
	}
	pCapital->GetCityBuildings()->SetNumRealBuilding((BuildingTypes)pItem->iBuilding, 1);
	return pCapital->GetID();
}

void PlayerRelic::EnsureBuildings(CvPlayer& kPlayer, const char* szType)
{
	const RelicDef* pDef = FindRelicForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerRelicState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (bCreated)
	{
		SaveStates(kPlayer, kStates);
		SyncCounter(kPlayer, *pDef, *pState);
		SyncDerived(kPlayer);
	}
	for (size_t i = 0; i < pDef->vItems.size(); ++i)
	{
		const ItemDef& kItem = pDef->vItems[i];
		if (pState->sItems.find(kItem.sItem) != pState->sItems.end())
		{
			EnsureBuilding(kPlayer, szType, kItem.sItem.c_str());
		}
	}
	RemoveEmptyRelicBuildings(kPlayer, *pDef, *pState);
}

void PlayerRelic::OnPlayerTurn(CvPlayer& kPlayer)
{
	if (!kPlayer.isAlive() || kPlayer.isMinorCiv() || kPlayer.isBarbarian())
	{
		return;
	}
	EnsureCache();
	for (size_t i = 0; i < g_cache.vRelics.size(); ++i)
	{
		const RelicDef& kDef = g_cache.vRelics[i];
		if (!FindRelicForPlayer(kPlayer, kDef.sType.c_str()))
		{
			continue;
		}
		std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerRelicState());
		bool bCreated = false;
		State* pState = EnsureState(kPlayer, kDef, kStates, bCreated);
		if (bCreated)
		{
			SaveStates(kPlayer, kStates);
			SyncCounter(kPlayer, kDef, *pState);
			SyncDerived(kPlayer);
		}
		for (size_t iItem = 0; iItem < kDef.vItems.size(); ++iItem)
		{
			const ItemDef& kItem = kDef.vItems[iItem];
			if (pState->sItems.find(kItem.sItem) != pState->sItems.end())
			{
				EnsureBuilding(kPlayer, kDef.sType.c_str(), kItem.sItem.c_str());
			}
		}
		int iCulture = 0;
		for (size_t iTheme = 0; iTheme < kDef.vThemes.size(); ++iTheme)
		{
			const ThemeDef& kTheme = kDef.vThemes[iTheme];
			if (kTheme.bEngineTheming || kTheme.sTheme.empty())
			{
				continue;
			}
			bool bAny = false;
			bool bAll = true;
			for (size_t iItem = 0; iItem < kDef.vItems.size(); ++iItem)
			{
				const ItemDef& kItem = kDef.vItems[iItem];
				if (kItem.sTheme != kTheme.sTheme)
				{
					continue;
				}
				bAny = true;
				if (pState->sItems.find(kItem.sItem) == pState->sItems.end())
				{
					bAll = false;
					break;
				}
			}
			if (bAny && bAll)
			{
				iCulture += kTheme.iCulture;
			}
		}
		if (iCulture > 0)
		{
			kPlayer.changeJONSCulture(iCulture);
		}
		ApplyTurnEffects(kPlayer, kDef, *pState);
		RemoveEmptyRelicBuildings(kPlayer, kDef, *pState);
	}
}

bool PlayerRelic::CanStore(const CvCity& kCity, BuildingClassTypes eBuildingClass, int iGreatWorkIndex)
{
	if (iGreatWorkIndex < 0)
	{
		return true;
	}
	CvGameCulture* pCulture = GC.getGame().GetGameCulture();
	if (!pCulture)
	{
		return true;
	}
	if (iGreatWorkIndex >= pCulture->GetNumGreatWorks())
	{
		return false;
	}
	return CanStoreType(kCity, eBuildingClass, pCulture->GetGreatWorkType(iGreatWorkIndex));
}

bool PlayerRelic::CanStoreType(const CvCity& kCity, BuildingClassTypes eBuildingClass, GreatWorkType eGreatWork)
{
	EnsureCache();
	if (eGreatWork == NO_GREAT_WORK)
	{
		return true;
	}
	std::map<int, int>::const_iterator it = g_cache.mGreatWorkToBuildingClass.find((int)eGreatWork);
	if (it != g_cache.mGreatWorkToBuildingClass.end())
	{
		if ((int)eBuildingClass != it->second)
		{
			return false;
		}
		std::map<int, int>::const_iterator itRelic = g_cache.mGreatWorkToRelic.find((int)eGreatWork);
		if (itRelic != g_cache.mGreatWorkToRelic.end())
		{
			const RelicDef& kDef = g_cache.vRelics[itRelic->second];
			if (!kDef.sCivType.empty())
			{
				const int iCiv = GC.getInfoTypeForString(kDef.sCivType.c_str(), true);
				CvPlayer& kOwner = GET_PLAYER(kCity.getOwner());
				if (iCiv < 0 || (int)kOwner.getCivilizationType() != iCiv)
				{
					return false;
				}
			}
		}
		const BuildingTypes eCivBuilding = (BuildingTypes)kCity.getCivilizationInfo().getCivilizationBuildings((int)eBuildingClass);
		if (eCivBuilding == NO_BUILDING || !kCity.GetCityBuildings()
			|| kCity.GetCityBuildings()->GetNumBuilding(eCivBuilding) <= 0)
		{
			return false;
		}
		return true;
	}
	if (g_cache.sRelicBuildingClasses.find((int)eBuildingClass) != g_cache.sRelicBuildingClasses.end())
	{
		return false;
	}
	return true;
}

bool PlayerRelic::IsRelicBuildingClass(BuildingClassTypes eBuildingClass)
{
	EnsureCache();
	return g_cache.sRelicBuildingClasses.find((int)eBuildingClass) != g_cache.sRelicBuildingClasses.end();
}

int PlayerRelic::GetHappiness(const CvPlayer& kPlayer)
{
	return GetPlayerEffectSum(kPlayer, &EffectDef::iExtraHappiness);
}

int PlayerRelic::GetGreatPeopleRateModifier(const CvPlayer& kPlayer)
{
	return GetPlayerEffectSum(kPlayer, &EffectDef::iGreatPeopleRateModifier);
}

int PlayerRelic::GetBuildingClassTourismModifier(const CvPlayer& kPlayer, BuildingClassTypes eBuildingClass)
{
	if (kPlayer.getPlayerRelicState().empty())
	{
		return 0;
	}
	EnsureCache();
	const std::map<std::string, State>& kStates = GetParsedStatesCached(kPlayer);
	int iTotal = 0;
	for (size_t i = 0; i < g_cache.vRelics.size(); ++i)
	{
		const RelicDef& kDef = g_cache.vRelics[i];
		if (kDef.vEffects.empty() || !FindRelicForPlayer(kPlayer, kDef.sType.c_str()))
		{
			continue;
		}
		std::map<std::string, State>::const_iterator it = kStates.find(kDef.sType);
		if (it == kStates.end())
		{
			continue;
		}
		for (size_t e = 0; e < kDef.vEffects.size(); ++e)
		{
			const EffectDef& kEffect = kDef.vEffects[e];
			if (kEffect.iBuildingClassTourismModifier == 0)
			{
				continue;
			}
			if (!IsScopeActive(kDef, it->second, kEffect.sScope))
			{
				continue;
			}
			bool bMatch = false;
			for (size_t j = 0; j < kDef.vItems.size(); ++j)
			{
				const ItemDef& kItem = kDef.vItems[j];
				if (kEffect.sScope != "COMPLETE" && kItem.sTheme != kEffect.sScope)
				{
					continue;
				}
				if (kItem.iBuildingClass == (int)eBuildingClass)
				{
					bMatch = true;
					break;
				}
			}
			if (bMatch)
			{
				iTotal += kEffect.iBuildingClassTourismModifier;
			}
		}
	}
	return iTotal;
}

int PlayerRelic::GetCityBuildingYield(const CvCity& kCity, YieldTypes eYield)
{
	const CvPlayer& kPlayer = GET_PLAYER(kCity.getOwner());
	if (kPlayer.getPlayerRelicState().empty())
	{
		return 0;
	}
	EnsureCache();
	const std::map<std::string, State>& kStates = GetParsedStatesCached(kPlayer);
	int iTotal = 0;
	for (size_t i = 0; i < g_cache.vRelics.size(); ++i)
	{
		const RelicDef& kDef = g_cache.vRelics[i];
		if (kDef.vYields.empty() || !FindRelicForPlayer(kPlayer, kDef.sType.c_str()))
		{
			continue;
		}
		std::map<std::string, State>::const_iterator it = kStates.find(kDef.sType);
		if (it == kStates.end())
		{
			continue;
		}
		for (size_t e = 0; e < kDef.vYields.size(); ++e)
		{
			const YieldDef& kYield = kDef.vYields[e];
			if (kYield.sApplyTo != "BUILDING" || kYield.iYieldType != (int)eYield)
			{
				continue;
			}
			if (!IsScopeActive(kDef, it->second, kYield.sScope))
			{
				continue;
			}
			std::set<int> sClasses;
			for (size_t j = 0; j < kDef.vItems.size(); ++j)
			{
				const ItemDef& kItem = kDef.vItems[j];
				if (kYield.sScope != "COMPLETE" && kItem.sTheme != kYield.sScope)
				{
					continue;
				}
				if (kItem.iBuildingClass >= 0)
				{
					sClasses.insert(kItem.iBuildingClass);
				}
			}
			for (std::set<int>::const_iterator itClass = sClasses.begin(); itClass != sClasses.end(); ++itClass)
			{
				if (kCity.GetNumBuildingClass((BuildingClassTypes)*itClass) > 0)
				{
					iTotal += kYield.iValue;
				}
			}
		}
	}
	return iTotal;
}
