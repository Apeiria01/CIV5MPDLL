#include "CvGameCoreDLLPCH.h"
#include "CvModEvents.h"
#include "CvPlayer.h"
#include "CvCity.h"
#include "CvGlobals.h"
#include "CvGame.h"
#include "CvTeam.h"
#include "CvTechClasses.h"
#include "CvGrandStrategyAI.h"
#include "CvMinorCivAI.h"
#include "CvTradeClasses.h"
#include "CvUnit.h"
#include "CvPlot.h"
#include "CvPlayerChronicle.h"
#include "CvPlayerRelic.h"
#include "CvReligionClasses.h"
#include "CvInfos.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
	struct YieldDef
	{
		int iYield;
		std::string sApplyTo;
		std::string sScaleType;
		int iValue;

		YieldDef()
			: iYield(-1)
			, iValue(0)
		{
		}
	};

	struct ChoiceDef
	{
		int iIndex;
		bool bOneShot;
		int iChance;
		int iDuration;
		bool bDurationScaling;
		bool bExpires;
		int iAIWeight;

		std::string sTreasureItem;
		int iPolicy;
		int iBuilding;
		int iUnit;
		int iSpecialist;
		std::string sGreatPeopleScaleType;
		int iGreatPeopleValue;

		int iGoldenAgeTurns;
		int iInfluence;
		int iPopGrowthPercent;
		int iCombatExperience;
		int iWarPoints;
		int iFreePolicies;
		int iPlots;
		int iMoves;

		std::vector<YieldDef> vYields;
		std::vector<std::pair<int, int>> vCosts;
		std::map<int, int> mFlavors;

		ChoiceDef()
			: iIndex(0)
			, bOneShot(false)
			, iChance(0)
			, iDuration(0)
			, bDurationScaling(false)
			, bExpires(false)
			, iAIWeight(100)
			, iPolicy(-1)
			, iBuilding(-1)
			, iUnit(-1)
			, iSpecialist(-1)
			, iGreatPeopleValue(0)
			, iGoldenAgeTurns(0)
			, iInfluence(0)
			, iPopGrowthPercent(0)
			, iCombatExperience(0)
			, iWarPoints(0)
			, iFreePolicies(0)
			, iPlots(0)
			, iMoves(0)
		{
		}
	};

	struct EventDef
	{
		std::string sType;
		std::string sCivType;
		std::string sChronicle;
		std::string sScope;
		int iChronicleTier;
		bool bRequireHuman;

		int iRandomChance;
		int iRandomChanceDelta;
		int iCooldown;
		bool bIgnoresGlobalCooldown;
		bool bOneShot;
		int iWeight;

		int iMinimumCities;
		int iMinimumCapitalPop;
		int iMinimumPolicies;
		int iMinimumTechs;
		int iMinimumGreatPeople;
		int iMinimumGold;
		int iMinimumAllies;
		int iMinimumWorldWonders;
		int iMinimumChronicleTier;
		int iMinimumBuildingClassCount;
		int iMinimumKills;
		int iMinimumLost;
		int iMinimumPeaces;
		int iMinimumFounded;
		int iMinimumCaptured;
		bool bRequiresAtWar;
		bool bRequiresFlagMonument;
		bool bRequiresFlagTemple;
		bool bRequiresFlagGarden;
		bool bRequiresFlagGranary;
		bool bRequiresFlagWonder;
		bool bRequiresFlagTradeRoute;
		bool bRequiresFlagMounted;

		int iMinimumCityPop;
		int iMaximumCityPop;
		bool bCityCapitalOnly;
		bool bCityCoastalOnly;
		bool bCityRiverOnly;
		bool bCityRequiresGarrison;
		bool bCityRequiresOccupied;
		bool bCityRequiresResistance;
		bool bCityRequiresWLTKD;
		bool bCityHasTradeConnection;
		bool bCityHasAnyReligion;

		int iRequiredEra;
		int iObsoleteEra;
		std::set<int> sBuildingClasses;
		std::map<int, int> mRequiredResources;
		std::vector<ChoiceDef> vChoices;

		EventDef()
			: iChronicleTier(0)
			, bRequireHuman(false)
			, iRandomChance(0)
			, iRandomChanceDelta(0)
			, iCooldown(0)
			, bIgnoresGlobalCooldown(false)
			, bOneShot(false)
			, iWeight(100)
			, iMinimumCities(0)
			, iMinimumCapitalPop(0)
			, iMinimumPolicies(0)
			, iMinimumTechs(0)
			, iMinimumGreatPeople(0)
			, iMinimumGold(0)
			, iMinimumAllies(0)
			, iMinimumWorldWonders(0)
			, iMinimumChronicleTier(0)
			, iMinimumBuildingClassCount(0)
			, iMinimumKills(0)
			, iMinimumLost(0)
			, iMinimumPeaces(0)
			, iMinimumFounded(0)
			, iMinimumCaptured(0)
			, bRequiresAtWar(false)
			, bRequiresFlagMonument(false)
			, bRequiresFlagTemple(false)
			, bRequiresFlagGarden(false)
			, bRequiresFlagGranary(false)
			, bRequiresFlagWonder(false)
			, bRequiresFlagTradeRoute(false)
			, bRequiresFlagMounted(false)
			, iMinimumCityPop(0)
			, iMaximumCityPop(0)
			, bCityCapitalOnly(false)
			, bCityCoastalOnly(false)
			, bCityRiverOnly(false)
			, bCityRequiresGarrison(false)
			, bCityRequiresOccupied(false)
			, bCityRequiresResistance(false)
			, bCityRequiresWLTKD(false)
			, bCityHasTradeConnection(false)
			, bCityHasAnyReligion(false)
			, iRequiredEra(-1)
			, iObsoleteEra(-1)
		{
		}
	};

	struct LegacyKey
	{
		std::string sKind;
		std::string sPrefix;
	};

	struct Cache
	{
		bool bLoaded;
		std::vector<EventDef> vEvents;
		std::map<std::string, int> mEventByType;
		std::map<std::string, std::vector<LegacyKey>> mLegacyByCiv;

		Cache() : bLoaded(false) {}
	};

	struct DoneInfo
	{
		int iChoice;
		int iTurn;
		bool bSuccess;

		DoneInfo()
			: iChoice(0)
			, iTurn(0)
			, bSuccess(false)
		{
		}
	};

	struct DurationInfo
	{
		int iChoice;
		int iExpiresTurn;

		DurationInfo()
			: iChoice(0)
			, iExpiresTurn(0)
		{
		}
	};

	struct ScopeState
	{
		std::map<std::string, DoneInfo> mDone;
		std::vector<std::string> vQueue;
		std::set<std::string> sLocked;
		std::set<std::string> sFired;
		std::map<std::string, int> mIncrement;
		std::map<std::string, int> mCooldown;
		std::map<std::string, DurationInfo> mDurations;
		std::set<std::string> sChoiceFired;
	};

	struct State
	{
		ScopeState kPlayer;
		std::map<int, ScopeState> mCities;
		int iPlayerCooldown;
		int iCityCooldown;
		std::map<std::string, int> mCounters;
		std::map<std::string, bool> mFlags;
		std::set<int> sWarWith;

		State()
			: iPlayerCooldown(0)
			, iCityCooldown(0)
		{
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

	static std::string ToUpper(const std::string& sValue)
	{
		std::string sOut(sValue);
		for (size_t i = 0; i < sOut.size(); ++i)
		{
			if (sOut[i] >= 'a' && sOut[i] <= 'z')
			{
				sOut[i] = (char)(sOut[i] - 'a' + 'A');
			}
		}
		return sOut;
	}

	static std::string IntToString(int iValue)
	{
		std::ostringstream kOut;
		kOut << iValue;
		return kOut.str();
	}

	// Deterministic per-player/turn/event roll; stable across save/load and
	// across clients (no dependency on the shared game RNG sequence).
	static int DeterministicRoll(int iPlayer, int iTurn, const std::string& sEvent,
		int iExtra, int iSalt, int iRange)
	{
		if (iRange <= 1)
		{
			return 0;
		}
		unsigned int iHash = 2166136261u;
		const unsigned int aParts[4] = {
			(unsigned int)iPlayer, (unsigned int)iTurn,
			(unsigned int)iExtra, (unsigned int)iSalt
		};
		for (int i = 0; i < 4; ++i)
		{
			iHash ^= aParts[i];
			iHash *= 16777619u;
		}
		for (size_t i = 0; i < sEvent.size(); ++i)
		{
			iHash ^= (unsigned char)sEvent[i];
			iHash *= 16777619u;
		}
		iHash ^= iHash >> 13;
		iHash *= 0x5bd1e995u;
		iHash ^= iHash >> 15;
		iHash *= 0x27d4eb2du;
		iHash ^= iHash >> 16;
		return (int)(iHash % (unsigned int)iRange);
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

	static int FindEventIndex(const std::string& sType)
	{
		std::map<std::string, int>::const_iterator it = g_cache.mEventByType.find(sType);
		return it == g_cache.mEventByType.end() ? -1 : it->second;
	}

	static ChoiceDef* FindChoice(EventDef& kDef, int iChoice)
	{
		for (size_t i = 0; i < kDef.vChoices.size(); ++i)
		{
			if (kDef.vChoices[i].iIndex == iChoice)
			{
				return &kDef.vChoices[i];
			}
		}
		return nullptr;
	}

	static const ChoiceDef* FindChoice(const EventDef& kDef, int iChoice)
	{
		for (size_t i = 0; i < kDef.vChoices.size(); ++i)
		{
			if (kDef.vChoices[i].iIndex == iChoice)
			{
				return &kDef.vChoices[i];
			}
		}
		return nullptr;
	}

	static int ToInfoType(const std::string& sValue)
	{
		return sValue.empty() ? -1 : GC.getInfoTypeForString(sValue.c_str(), true);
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
			g_cache.bLoaded = true;
			return;
		}

		Database::Results kEvents;
		if (pDB->SelectAll(kEvents, "ModEvents"))
		{
			while (kEvents.Step())
			{
				EventDef kDef;
				kDef.sType = GetTextOrEmpty(kEvents, "Type");
				kDef.sCivType = GetTextOrEmpty(kEvents, "CivType");
				kDef.sChronicle = GetTextOrEmpty(kEvents, "ChronicleType");
				kDef.sScope = GetTextOrEmpty(kEvents, "Scope");
				if (kDef.sScope.empty())
				{
					kDef.sScope = "PLAYER";
				}
				kDef.iChronicleTier = kEvents.GetInt("ChronicleTier");
				kDef.bRequireHuman = kEvents.GetInt("RequireHuman") != 0;
				kDef.iRandomChance = kEvents.GetInt("RandomChance");
				kDef.iRandomChanceDelta = kEvents.GetInt("RandomChanceDelta");
				kDef.iCooldown = kEvents.GetInt("EventCooldown");
				kDef.bIgnoresGlobalCooldown = kEvents.GetInt("IgnoresGlobalCooldown") != 0;
				kDef.bOneShot = kEvents.GetInt("IsOneShot") != 0;
				kDef.iWeight = kEvents.GetInt("Weight");
				kDef.iMinimumCities = kEvents.GetInt("MinimumCities");
				kDef.iMinimumCapitalPop = kEvents.GetInt("MinimumCapitalPopulation");
				kDef.iMinimumPolicies = kEvents.GetInt("MinimumPolicies");
				kDef.iMinimumTechs = kEvents.GetInt("MinimumTechs");
				kDef.iMinimumGreatPeople = kEvents.GetInt("MinimumGreatPeople");
				kDef.iMinimumGold = kEvents.GetInt("MinimumGold");
				kDef.iMinimumAllies = kEvents.GetInt("MinimumAllies");
				kDef.iMinimumWorldWonders = kEvents.GetInt("MinimumWorldWonders");
				kDef.iMinimumChronicleTier = kEvents.GetInt("MinimumChronicleTier");
				kDef.iMinimumBuildingClassCount = kEvents.GetInt("MinimumBuildingClassCount");
				kDef.iMinimumKills = kEvents.GetInt("MinimumKills");
				kDef.iMinimumLost = kEvents.GetInt("MinimumLost");
				kDef.iMinimumPeaces = kEvents.GetInt("MinimumPeaces");
				kDef.iMinimumFounded = kEvents.GetInt("MinimumFounded");
				kDef.iMinimumCaptured = kEvents.GetInt("MinimumCaptured");
				kDef.bRequiresAtWar = kEvents.GetInt("RequiresAtWar") != 0;
				kDef.bRequiresFlagMonument = kEvents.GetInt("RequiresFlagMonument") != 0;
				kDef.bRequiresFlagTemple = kEvents.GetInt("RequiresFlagTemple") != 0;
				kDef.bRequiresFlagGarden = kEvents.GetInt("RequiresFlagGarden") != 0;
				kDef.bRequiresFlagGranary = kEvents.GetInt("RequiresFlagGranary") != 0;
				kDef.bRequiresFlagWonder = kEvents.GetInt("RequiresFlagWonder") != 0;
				kDef.bRequiresFlagTradeRoute = kEvents.GetInt("RequiresFlagTradeRoute") != 0;
				kDef.bRequiresFlagMounted = kEvents.GetInt("RequiresFlagMounted") != 0;
				kDef.iMinimumCityPop = kEvents.GetInt("MinimumCityPopulation");
				kDef.iMaximumCityPop = kEvents.GetInt("MaximumCityPopulation");
				kDef.bCityCapitalOnly = kEvents.GetInt("CityCapitalOnly") != 0;
				kDef.bCityCoastalOnly = kEvents.GetInt("CityCoastalOnly") != 0;
				kDef.bCityRiverOnly = kEvents.GetInt("CityRiverOnly") != 0;
				kDef.bCityRequiresGarrison = kEvents.GetInt("CityRequiresGarrison") != 0;
				kDef.bCityRequiresOccupied = kEvents.GetInt("CityRequiresOccupied") != 0;
				kDef.bCityRequiresResistance = kEvents.GetInt("CityRequiresResistance") != 0;
				kDef.bCityRequiresWLTKD = kEvents.GetInt("CityRequiresWLTKD") != 0;
				kDef.bCityHasTradeConnection = kEvents.GetInt("CityHasTradeConnection") != 0;
				kDef.bCityHasAnyReligion = kEvents.GetInt("CityHasAnyReligion") != 0;
				kDef.iRequiredEra = ToInfoType(GetTextOrEmpty(kEvents, "RequiredEra"));
				kDef.iObsoleteEra = ToInfoType(GetTextOrEmpty(kEvents, "ObsoleteEra"));
				if (!kDef.sType.empty())
				{
					g_cache.mEventByType[kDef.sType] = (int)g_cache.vEvents.size();
					g_cache.vEvents.push_back(kDef);
				}
			}
		}

		Database::Results kChoices;
		if (pDB->SelectAll(kChoices, "ModEvent_Choices"))
		{
			while (kChoices.Step())
			{
				const int iEvent = FindEventIndex(GetTextOrEmpty(kChoices, "EventType"));
				if (iEvent < 0)
				{
					continue;
				}
				ChoiceDef kChoice;
				kChoice.iIndex = kChoices.GetInt("ChoiceIndex");
				kChoice.bOneShot = kChoices.GetInt("IsOneShot") != 0;
				kChoice.iChance = kChoices.GetInt("EventChance");
				kChoice.iDuration = kChoices.GetInt("EventDuration");
				kChoice.bDurationScaling = kChoices.GetInt("EventDurationScaling") != 0;
				kChoice.bExpires = kChoices.GetInt("Expires") != 0;
				kChoice.iAIWeight = kChoices.GetInt("AIWeight");
				kChoice.sTreasureItem = GetTextOrEmpty(kChoices, "TreasureItemType");
				kChoice.iPolicy = ToInfoType(GetTextOrEmpty(kChoices, "PolicyType"));
				kChoice.iBuilding = ToInfoType(GetTextOrEmpty(kChoices, "BuildingType"));
				kChoice.iUnit = ToInfoType(GetTextOrEmpty(kChoices, "UnitType"));
				kChoice.iSpecialist = ToInfoType(GetTextOrEmpty(kChoices, "SpecialistType"));
				kChoice.sGreatPeopleScaleType = GetTextOrEmpty(kChoices, "GreatPeopleScaleType");
				kChoice.iGreatPeopleValue = kChoices.GetInt("GreatPeopleValue");
				kChoice.iGoldenAgeTurns = kChoices.GetInt("GoldenAgeTurns");
				kChoice.iInfluence = kChoices.GetInt("CityStateInfluence");
				kChoice.iPopGrowthPercent = kChoices.GetInt("PopGrowthPercent");
				kChoice.iCombatExperience = kChoices.GetInt("CombatExperience");
				kChoice.iWarPoints = kChoices.GetInt("WarPoints");
				kChoice.iFreePolicies = kChoices.GetInt("FreePolicies");
				kChoice.iPlots = kChoices.GetInt("Plots");
				kChoice.iMoves = kChoices.GetInt("Moves");
				g_cache.vEvents[iEvent].vChoices.push_back(kChoice);
			}
		}

		Database::Results kYields;
		if (pDB->SelectAll(kYields, "ModEventChoice_Yields"))
		{
			while (kYields.Step())
			{
				const int iEvent = FindEventIndex(GetTextOrEmpty(kYields, "EventType"));
				if (iEvent < 0)
				{
					continue;
				}
				ChoiceDef* pChoice = FindChoice(g_cache.vEvents[iEvent], kYields.GetInt("ChoiceIndex"));
				if (!pChoice)
				{
					continue;
				}
				YieldDef kYield;
				kYield.sApplyTo = GetTextOrEmpty(kYields, "ApplyTo");
				kYield.sScaleType = GetTextOrEmpty(kYields, "ScaleType");
				kYield.iYield = ToInfoType(GetTextOrEmpty(kYields, "YieldType"));
				kYield.iValue = kYields.GetInt("Value");
				if (!kYield.sApplyTo.empty() && kYield.iYield >= 0)
				{
					pChoice->vYields.push_back(kYield);
				}
			}
		}

		Database::Results kCosts;
		if (pDB->SelectAll(kCosts, "ModEventChoice_CostYields"))
		{
			while (kCosts.Step())
			{
				const int iEvent = FindEventIndex(GetTextOrEmpty(kCosts, "EventType"));
				if (iEvent < 0)
				{
					continue;
				}
				ChoiceDef* pChoice = FindChoice(g_cache.vEvents[iEvent], kCosts.GetInt("ChoiceIndex"));
				if (!pChoice)
				{
					continue;
				}
				const int iYield = ToInfoType(GetTextOrEmpty(kCosts, "YieldType"));
				if (iYield >= 0)
				{
					pChoice->vCosts.push_back(std::make_pair(iYield, kCosts.GetInt("Value")));
				}
			}
		}

		Database::Results kFlavors;
		if (pDB->SelectAll(kFlavors, "ModEventChoice_Flavors"))
		{
			while (kFlavors.Step())
			{
				const int iEvent = FindEventIndex(GetTextOrEmpty(kFlavors, "EventType"));
				if (iEvent < 0)
				{
					continue;
				}
				ChoiceDef* pChoice = FindChoice(g_cache.vEvents[iEvent], kFlavors.GetInt("ChoiceIndex"));
				if (!pChoice)
				{
					continue;
				}
				const int iFlavor = ToInfoType(GetTextOrEmpty(kFlavors, "FlavorType"));
				if (iFlavor >= 0)
				{
					pChoice->mFlavors[iFlavor] = kFlavors.GetInt("Flavor");
				}
			}
		}

		Database::Results kBuildingClasses;
		if (pDB->SelectAll(kBuildingClasses, "ModEvent_BuildingClasses"))
		{
			while (kBuildingClasses.Step())
			{
				const int iEvent = FindEventIndex(GetTextOrEmpty(kBuildingClasses, "EventType"));
				if (iEvent < 0)
				{
					continue;
				}
				const int iClass = ToInfoType(GetTextOrEmpty(kBuildingClasses, "BuildingClassType"));
				if (iClass >= 0)
				{
					g_cache.vEvents[iEvent].sBuildingClasses.insert(iClass);
				}
			}
		}

		Database::Results kResources;
		if (pDB->SelectAll(kResources, "ModEvent_RequiredResources"))
		{
			while (kResources.Step())
			{
				const int iEvent = FindEventIndex(GetTextOrEmpty(kResources, "EventType"));
				if (iEvent < 0)
				{
					continue;
				}
				const int iResource = ToInfoType(GetTextOrEmpty(kResources, "ResourceType"));
				if (iResource >= 0)
				{
					g_cache.vEvents[iEvent].mRequiredResources[iResource] = kResources.GetInt("Quantity");
				}
			}
		}

		Database::Results kLegacy;
		if (pDB->SelectAll(kLegacy, "ModEvent_LegacyKeys"))
		{
			while (kLegacy.Step())
			{
				const std::string sCiv = GetTextOrEmpty(kLegacy, "CivType");
				LegacyKey kKey;
				kKey.sKind = GetTextOrEmpty(kLegacy, "Kind");
				kKey.sPrefix = GetTextOrEmpty(kLegacy, "ScriptPrefix");
				if (!sCiv.empty() && !kKey.sPrefix.empty())
				{
					g_cache.mLegacyByCiv[sCiv].push_back(kKey);
				}
			}
		}

		for (size_t i = 0; i < g_cache.vEvents.size(); ++i)
		{
			EventDef& kDef = g_cache.vEvents[i];
			std::sort(kDef.vChoices.begin(), kDef.vChoices.end(), [](const ChoiceDef& a, const ChoiceDef& b)
			{
				return a.iIndex < b.iIndex;
			});
		}

		g_cache.bLoaded = true;
	}

	static bool IsCivMatch(const CvPlayer& kPlayer, const EventDef& kDef)
	{
		if (kDef.sCivType.empty())
		{
			return true;
		}
		const int iCiv = ToInfoType(kDef.sCivType);
		return iCiv >= 0 && (int)kPlayer.getCivilizationType() == iCiv;
	}

	static bool HasEventsForPlayer(const CvPlayer& kPlayer)
	{
		EnsureCache();
		for (size_t i = 0; i < g_cache.vEvents.size(); ++i)
		{
			if (IsCivMatch(kPlayer, g_cache.vEvents[i]))
			{
				return true;
			}
		}
		return false;
	}

	static const EventDef* FindEventForPlayer(CvPlayer& kPlayer, const char* szType)
	{
		if (!szType)
		{
			return nullptr;
		}
		EnsureCache();
		const int iEvent = FindEventIndex(szType);
		if (iEvent < 0)
		{
			return nullptr;
		}
		if (!IsCivMatch(kPlayer, g_cache.vEvents[iEvent]))
		{
			return nullptr;
		}
		return &g_cache.vEvents[iEvent];
	}

	static bool FindScriptSegment(const std::string& sData, const std::string& sPrefix, std::string& sBody)
	{
		if (sPrefix.empty())
		{
			return false;
		}
		const size_t iPos = sData.find(sPrefix);
		if (iPos == std::string::npos)
		{
			return false;
		}
		const size_t iStart = iPos + sPrefix.size();
		const size_t iEndMark = sData.find('#', iStart);
		size_t iEnd = iEndMark;
		if (iEnd == std::string::npos)
		{
			iEnd = sData.size();
			const char* aPrefixes[] = { "HANEVT=", "HANEVTQ=", "HANVAR=" };
			for (size_t i = 0; i < 3; ++i)
			{
				const size_t iNext = sData.find(aPrefixes[i], iStart);
				if (iNext != std::string::npos && iNext < iEnd)
				{
					iEnd = iNext;
				}
			}
		}
		sBody = sData.substr(iStart, iEnd - iStart);
		while (!sBody.empty() && sBody[sBody.size() - 1] == ';')
		{
			sBody.erase(sBody.size() - 1);
		}
		return true;
	}

	static bool MigrateLegacy(CvPlayer& kPlayer, State& kState)
	{
		EnsureCache();
		const CvCivilizationInfo* pCiv = GC.getCivilizationInfo(kPlayer.getCivilizationType());
		const std::string sCiv = pCiv ? std::string(pCiv->GetType()) : std::string();
		std::map<std::string, std::vector<LegacyKey>>::const_iterator itKeys = g_cache.mLegacyByCiv.find(sCiv);
		if (itKeys == g_cache.mLegacyByCiv.end())
		{
			return false;
		}
		const std::string sData = kPlayer.getScriptData();
		if (sData.empty())
		{
			return false;
		}
		bool bAny = false;
		for (size_t i = 0; i < itKeys->second.size(); ++i)
		{
			const LegacyKey& kKey = itKeys->second[i];
			std::string sBody;
			if (!FindScriptSegment(sData, kKey.sPrefix, sBody))
			{
				continue;
			}
			bAny = true;
			if (kKey.sKind == "DONE")
			{
				const std::vector<std::string> vParts = Split(sBody, ';');
				for (size_t p = 0; p < vParts.size(); ++p)
				{
					if (vParts[p].empty())
					{
						continue;
					}
					const std::vector<std::string> vFields = Split(vParts[p], ':');
					if (vFields.size() >= 3)
					{
						DoneInfo kDone;
						kDone.iChoice = atoi(vFields[1].c_str());
						kDone.iTurn = atoi(vFields[2].c_str());
						kDone.bSuccess = true;
						kState.kPlayer.mDone[vFields[0]] = kDone;
					}
				}
			}
			else if (kKey.sKind == "QUEUE")
			{
				const std::vector<std::string> vParts = Split(sBody, ';');
				for (size_t p = 0; p < vParts.size(); ++p)
				{
					if (!vParts[p].empty())
					{
						kState.kPlayer.vQueue.push_back(vParts[p]);
					}
				}
			}
			else if (kKey.sKind == "VARS")
			{
				const std::vector<std::string> vParts = Split(sBody, ',');
				for (size_t p = 0; p < vParts.size(); ++p)
				{
					const size_t iEq = vParts[p].find('=');
					if (iEq == std::string::npos)
					{
						continue;
					}
					const std::string sKey = vParts[p].substr(0, iEq);
					const int iValue = atoi(vParts[p].substr(iEq + 1).c_str());
					if (sKey.compare(0, 2, "c_") == 0)
					{
						kState.mCounters[ToUpper(sKey.substr(2))] = iValue;
					}
					else if (sKey.compare(0, 2, "f_") == 0)
					{
						kState.mFlags[ToUpper(sKey.substr(2))] = (iValue != 0);
					}
					else if (sKey.compare(0, 3, "lk_") == 0 && iValue == 1)
					{
						kState.kPlayer.sLocked.insert(sKey.substr(3));
					}
				}
			}
		}
		return bAny;
	}

	static void ApplyScopeLine(ScopeState& kScope, const std::vector<std::string>& vParts)
	{
		if (vParts.size() < 2)
		{
			return;
		}
		const std::string& sKind = vParts[0];
		if (sKind == "DONE" && vParts.size() >= 5)
		{
			DoneInfo kDone;
			kDone.iChoice = atoi(vParts[2].c_str());
			kDone.iTurn = atoi(vParts[3].c_str());
			kDone.bSuccess = atoi(vParts[4].c_str()) != 0;
			kScope.mDone[vParts[1]] = kDone;
		}
		else if (sKind == "QUEUE")
		{
			kScope.vQueue.push_back(vParts[1]);
		}
		else if (sKind == "LOCKED")
		{
			kScope.sLocked.insert(vParts[1]);
		}
		else if (sKind == "FIRED")
		{
			kScope.sFired.insert(vParts[1]);
		}
		else if (sKind == "INC" && vParts.size() >= 3)
		{
			kScope.mIncrement[vParts[1]] = atoi(vParts[2].c_str());
		}
		else if (sKind == "CD" && vParts.size() >= 3)
		{
			kScope.mCooldown[vParts[1]] = atoi(vParts[2].c_str());
		}
		else if (sKind == "DUR" && vParts.size() >= 4)
		{
			DurationInfo kDur;
			kDur.iChoice = atoi(vParts[2].c_str());
			kDur.iExpiresTurn = atoi(vParts[3].c_str());
			kScope.mDurations[vParts[1] + "|" + vParts[2]] = kDur;
		}
		else if (sKind == "CHOICE" && vParts.size() >= 3)
		{
			kScope.sChoiceFired.insert(vParts[1] + "|" + vParts[2]);
		}
	}

	static void ParseState(const std::string& sData, State& kState)
	{
		kState = State();
		if (sData.empty())
		{
			return;
		}
		std::istringstream kStream(sData);
		std::string sLine;
		int iCity = -1;
		while (std::getline(kStream, sLine))
		{
			sLine = TrimLine(sLine);
			if (sLine.empty() || sLine == "v1")
			{
				continue;
			}
			const std::vector<std::string> vParts = Split(sLine, '|');
			if (vParts.empty())
			{
				continue;
			}
			const std::string& sKind = vParts[0];
			if (sKind == "CITY" && vParts.size() >= 2)
			{
				iCity = atoi(vParts[1].c_str());
				continue;
			}
			if (sKind == "PCOOLDOWN" && vParts.size() >= 2)
			{
				kState.iPlayerCooldown = atoi(vParts[1].c_str());
				continue;
			}
			if (sKind == "CITYCOOLDOWN" && vParts.size() >= 2)
			{
				kState.iCityCooldown = atoi(vParts[1].c_str());
				continue;
			}
			if (sKind == "COUNTER" && vParts.size() >= 3)
			{
				kState.mCounters[vParts[1]] = atoi(vParts[2].c_str());
				continue;
			}
			if (sKind == "FLAG" && vParts.size() >= 3)
			{
				kState.mFlags[vParts[1]] = atoi(vParts[2].c_str()) != 0;
				continue;
			}
			if (sKind == "WAR" && vParts.size() >= 2)
			{
				kState.sWarWith.insert(atoi(vParts[1].c_str()));
				continue;
			}
			if (!sKind.empty() && sKind[0] == 'P')
			{
				std::vector<std::string> vSub = vParts;
				vSub[0] = sKind.substr(1);
				ApplyScopeLine(kState.kPlayer, vSub);
			}
			else if (!sKind.empty() && sKind[0] == 'C' && iCity >= 0)
			{
				std::vector<std::string> vSub = vParts;
				vSub[0] = sKind.substr(1);
				ApplyScopeLine(kState.mCities[iCity], vSub);
			}
		}
	}

	static std::string SerializeScope(const ScopeState& kScope, char cPrefix)
	{
		std::ostringstream kOut;
		const std::string sPrefix(1, cPrefix);
		for (std::map<std::string, DoneInfo>::const_iterator it = kScope.mDone.begin(); it != kScope.mDone.end(); ++it)
		{
			kOut << sPrefix << "DONE|" << it->first << "|" << it->second.iChoice << "|"
				<< it->second.iTurn << "|" << (it->second.bSuccess ? 1 : 0) << "\n";
		}
		for (size_t i = 0; i < kScope.vQueue.size(); ++i)
		{
			kOut << sPrefix << "QUEUE|" << kScope.vQueue[i] << "\n";
		}
		for (std::set<std::string>::const_iterator it = kScope.sLocked.begin(); it != kScope.sLocked.end(); ++it)
		{
			kOut << sPrefix << "LOCKED|" << *it << "\n";
		}
		for (std::set<std::string>::const_iterator it = kScope.sFired.begin(); it != kScope.sFired.end(); ++it)
		{
			kOut << sPrefix << "FIRED|" << *it << "\n";
		}
		for (std::map<std::string, int>::const_iterator it = kScope.mIncrement.begin(); it != kScope.mIncrement.end(); ++it)
		{
			kOut << sPrefix << "INC|" << it->first << "|" << it->second << "\n";
		}
		for (std::map<std::string, int>::const_iterator it = kScope.mCooldown.begin(); it != kScope.mCooldown.end(); ++it)
		{
			kOut << sPrefix << "CD|" << it->first << "|" << it->second << "\n";
		}
		for (std::map<std::string, DurationInfo>::const_iterator it = kScope.mDurations.begin(); it != kScope.mDurations.end(); ++it)
		{
			const size_t iBar = it->first.find('|');
			const std::string sEvent = iBar == std::string::npos ? it->first : it->first.substr(0, iBar);
			kOut << sPrefix << "DUR|" << sEvent << "|" << it->second.iChoice << "|" << it->second.iExpiresTurn << "\n";
		}
		for (std::set<std::string>::const_iterator it = kScope.sChoiceFired.begin(); it != kScope.sChoiceFired.end(); ++it)
		{
			const size_t iBar = it->find('|');
			const std::string sEvent = iBar == std::string::npos ? *it : it->substr(0, iBar);
			const std::string sChoice = iBar == std::string::npos ? std::string() : it->substr(iBar + 1);
			kOut << sPrefix << "CHOICE|" << sEvent << "|" << sChoice << "\n";
		}
		return kOut.str();
	}

	static std::string SerializeState(const State& kState)
	{
		std::ostringstream kOut;
		kOut << "v1\n";
		kOut << "PCOOLDOWN|" << kState.iPlayerCooldown << "\n";
		kOut << "CITYCOOLDOWN|" << kState.iCityCooldown << "\n";
		for (std::map<std::string, int>::const_iterator it = kState.mCounters.begin(); it != kState.mCounters.end(); ++it)
		{
			kOut << "COUNTER|" << it->first << "|" << it->second << "\n";
		}
		for (std::map<std::string, bool>::const_iterator it = kState.mFlags.begin(); it != kState.mFlags.end(); ++it)
		{
			kOut << "FLAG|" << it->first << "|" << (it->second ? 1 : 0) << "\n";
		}
		for (std::set<int>::const_iterator it = kState.sWarWith.begin(); it != kState.sWarWith.end(); ++it)
		{
			kOut << "WAR|" << *it << "\n";
		}
		kOut << SerializeScope(kState.kPlayer, 'P');
		for (std::map<int, ScopeState>::const_iterator it = kState.mCities.begin(); it != kState.mCities.end(); ++it)
		{
			kOut << "CITY|" << it->first << "\n";
			kOut << SerializeScope(it->second, 'C');
		}
		return kOut.str();
	}

	static bool EnsureState(CvPlayer& kPlayer, State& kState)
	{
		const std::string sRaw = kPlayer.getPlayerEventState();
		ParseState(sRaw, kState);
		if (sRaw.empty())
		{
			if (MigrateLegacy(kPlayer, kState))
			{
				kPlayer.setPlayerEventState(SerializeState(kState));
				return true;
			}
		}
		return false;
	}

	static void SaveState(CvPlayer& kPlayer, const State& kState)
	{
		kPlayer.setPlayerEventState(SerializeState(kState));
	}

	static int GetCounterValue(const State& kState, const char* szKey)
	{
		if (!szKey)
		{
			return 0;
		}
		std::map<std::string, int>::const_iterator it = kState.mCounters.find(szKey);
		return it == kState.mCounters.end() ? 0 : it->second;
	}

	static bool GetFlagValue(const State& kState, const char* szKey)
	{
		if (!szKey)
		{
			return false;
		}
		std::map<std::string, bool>::const_iterator it = kState.mFlags.find(szKey);
		return it != kState.mFlags.end() && it->second;
	}

	static void SetFlagValue(State& kState, const char* szKey)
	{
		if (szKey)
		{
			kState.mFlags[szKey] = true;
		}
	}

	static int CountBuildingClass(CvPlayer& kPlayer, const std::set<int>& sClasses)
	{
		int iCount = 0;
		int iLoop;
		for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			for (std::set<int>::const_iterator it = sClasses.begin(); it != sClasses.end(); ++it)
			{
				iCount += pCity->GetNumBuildingClass((BuildingClassTypes)*it);
			}
		}
		return iCount;
	}

	static int CountCityBuildingClass(CvCity& kCity, const std::set<int>& sClasses)
	{
		int iCount = 0;
		for (std::set<int>::const_iterator it = sClasses.begin(); it != sClasses.end(); ++it)
		{
			iCount += kCity.GetNumBuildingClass((BuildingClassTypes)*it);
		}
		return iCount;
	}

	static bool HasBuildingClass(CvPlayer& kPlayer, const char* szClass)
	{
		const int iClass = ToInfoType(szClass);
		if (iClass < 0)
		{
			return false;
		}
		int iLoop;
		for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if (pCity->GetNumBuildingClass((BuildingClassTypes)iClass) > 0)
			{
				return true;
			}
		}
		return false;
	}

	static bool HasMountedUnit(CvPlayer& kPlayer)
	{
		const int iMounted = ToInfoType("UNITCOMBAT_MOUNTED");
		const int iArmor = ToInfoType("UNITCOMBAT_ARMOR");
		int iLoop;
		for (CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			const int iCombat = (int)pUnit->getUnitCombatType();
			if (iCombat == iMounted || iCombat == iArmor)
			{
				return true;
			}
		}
		return false;
	}

	static void UpdateFlags(CvPlayer& kPlayer, State& kState)
	{
		if (HasBuildingClass(kPlayer, "BUILDINGCLASS_MONUMENT"))
		{
			SetFlagValue(kState, "MONUMENT");
		}
		if (HasBuildingClass(kPlayer, "BUILDINGCLASS_SHRINE") || HasBuildingClass(kPlayer, "BUILDINGCLASS_TEMPLE"))
		{
			SetFlagValue(kState, "TEMPLE");
		}
		if (HasBuildingClass(kPlayer, "BUILDINGCLASS_GARDEN"))
		{
			SetFlagValue(kState, "GARDEN");
		}
		if (HasBuildingClass(kPlayer, "BUILDINGCLASS_GRANARY"))
		{
			SetFlagValue(kState, "GRANARY");
		}
		if (kPlayer.GetNumWorldWonders() > 0)
		{
			SetFlagValue(kState, "WONDER");
		}
		if (kPlayer.GetTrade() && kPlayer.GetTrade()->GetNumTradeRoutesUsed(false) > 0)
		{
			SetFlagValue(kState, "TRADE_ROUTE");
		}
		if (HasMountedUnit(kPlayer))
		{
			SetFlagValue(kState, "MOUNTED");
		}
	}

	static int CountAllies(CvPlayer& kPlayer)
	{
		int iCount = 0;
		for (int i = MAX_MAJOR_CIVS; i < MAX_PLAYERS - 1; ++i)
		{
			CvPlayer& kMinor = GET_PLAYER((PlayerTypes)i);
			if (kMinor.isAlive() && kMinor.isMinorCiv()
				&& GET_TEAM(kPlayer.getTeam()).isHasMet(kMinor.getTeam())
				&& kMinor.GetMinorCivAI()->GetAlly() == kPlayer.GetID())
			{
				++iCount;
			}
		}
		return iCount;
	}

	static bool IsAtWarWithAny(CvPlayer& kPlayer)
	{
		const TeamTypes eMyTeam = kPlayer.getTeam();
		for (int i = 0; i < MAX_TEAMS; ++i)
		{
			if (i == (int)eMyTeam)
			{
				continue;
			}
			const CvTeam& kTeam = GET_TEAM((TeamTypes)i);
			if (kTeam.isAlive() && !kTeam.isBarbarian() && GET_TEAM(eMyTeam).isAtWar((TeamTypes)i))
			{
				return true;
			}
		}
		return false;
	}

	static bool CheckPlayerConditions(CvPlayer& kPlayer, const EventDef& kDef, const State& kState)
	{
		if (kDef.bRequireHuman && !kPlayer.isHuman())
		{
			return false;
		}
		if (kDef.iRequiredEra >= 0 && (int)kPlayer.GetCurrentEra() < kDef.iRequiredEra)
		{
			return false;
		}
		if (kDef.iObsoleteEra >= 0 && (int)kPlayer.GetCurrentEra() >= kDef.iObsoleteEra)
		{
			return false;
		}
		if (kDef.iMinimumCities > 0 && kPlayer.getNumCities() < kDef.iMinimumCities)
		{
			return false;
		}
		if (kDef.iMinimumCapitalPop > 0)
		{
			const CvCity* pCapital = kPlayer.getCapitalCity();
			if (!pCapital || pCapital->getPopulation() < kDef.iMinimumCapitalPop)
			{
				return false;
			}
		}
		if (kDef.iMinimumPolicies > 0 && kPlayer.GetNumPolicies() < kDef.iMinimumPolicies)
		{
			return false;
		}
		if (kDef.iMinimumTechs > 0
			&& GET_TEAM(kPlayer.getTeam()).GetTeamTechs()->GetNumTechsKnown() < kDef.iMinimumTechs)
		{
			return false;
		}
		if (kDef.iMinimumGreatPeople > 0 && kPlayer.getGreatPeopleCreated() < kDef.iMinimumGreatPeople)
		{
			return false;
		}
		if (kDef.iMinimumGold > 0 && kPlayer.GetTreasury()->GetGold() < kDef.iMinimumGold)
		{
			return false;
		}
		if (kDef.iMinimumAllies > 0 && CountAllies(kPlayer) < kDef.iMinimumAllies)
		{
			return false;
		}
		if (kDef.iMinimumWorldWonders > 0 && kPlayer.GetNumWorldWonders() < kDef.iMinimumWorldWonders)
		{
			return false;
		}
		if (kDef.iMinimumChronicleTier > 0 && !kDef.sChronicle.empty()
			&& PlayerChronicle::GetTier(kPlayer, kDef.sChronicle.c_str()) < kDef.iMinimumChronicleTier)
		{
			return false;
		}
		if (kDef.iMinimumBuildingClassCount > 0
			&& CountBuildingClass(kPlayer, kDef.sBuildingClasses) < kDef.iMinimumBuildingClassCount)
		{
			return false;
		}
		if (kDef.iMinimumKills > 0 && GetCounterValue(kState, "KILLS") < kDef.iMinimumKills)
		{
			return false;
		}
		if (kDef.iMinimumLost > 0 && GetCounterValue(kState, "LOST") < kDef.iMinimumLost)
		{
			return false;
		}
		if (kDef.iMinimumPeaces > 0 && GetCounterValue(kState, "PEACES") < kDef.iMinimumPeaces)
		{
			return false;
		}
		if (kDef.iMinimumFounded > 0 && GetCounterValue(kState, "FOUNDED") < kDef.iMinimumFounded)
		{
			return false;
		}
		if (kDef.iMinimumCaptured > 0 && GetCounterValue(kState, "CAPTURED") < kDef.iMinimumCaptured)
		{
			return false;
		}
		if (kDef.bRequiresAtWar && !IsAtWarWithAny(kPlayer))
		{
			return false;
		}
		if (kDef.bRequiresFlagMonument && !GetFlagValue(kState, "MONUMENT"))
		{
			return false;
		}
		if (kDef.bRequiresFlagTemple && !GetFlagValue(kState, "TEMPLE"))
		{
			return false;
		}
		if (kDef.bRequiresFlagGarden && !GetFlagValue(kState, "GARDEN"))
		{
			return false;
		}
		if (kDef.bRequiresFlagGranary && !GetFlagValue(kState, "GRANARY"))
		{
			return false;
		}
		if (kDef.bRequiresFlagWonder && !GetFlagValue(kState, "WONDER"))
		{
			return false;
		}
		if (kDef.bRequiresFlagTradeRoute && !GetFlagValue(kState, "TRADE_ROUTE"))
		{
			return false;
		}
		if (kDef.bRequiresFlagMounted && !GetFlagValue(kState, "MOUNTED"))
		{
			return false;
		}
		for (std::map<int, int>::const_iterator it = kDef.mRequiredResources.begin();
			it != kDef.mRequiredResources.end(); ++it)
		{
			if (kPlayer.getNumResourceTotal((ResourceTypes)it->first, false) < it->second)
			{
				return false;
			}
		}
		return true;
	}

	static bool CheckCityConditions(CvCity& kCity, const EventDef& kDef)
	{
		if (kDef.iMinimumCityPop > 0 && kCity.getPopulation() < kDef.iMinimumCityPop)
		{
			return false;
		}
		if (kDef.iMaximumCityPop > 0 && kCity.getPopulation() > kDef.iMaximumCityPop)
		{
			return false;
		}
		if (kDef.bCityCapitalOnly && !kCity.isCapital())
		{
			return false;
		}
		if (kDef.bCityCoastalOnly && !kCity.isCoastal())
		{
			return false;
		}
		if (kDef.bCityRiverOnly && (!kCity.plot() || !kCity.plot()->isRiver()))
		{
			return false;
		}
		if (kDef.bCityRequiresGarrison && !kCity.GetGarrisonedUnit())
		{
			return false;
		}
		if (kDef.bCityRequiresOccupied && !kCity.IsOccupied())
		{
			return false;
		}
		if (kDef.bCityRequiresResistance && !kCity.IsResistance())
		{
			return false;
		}
		if (kDef.bCityRequiresWLTKD && kCity.GetWeLoveTheKingDayCounter() <= 0)
		{
			return false;
		}
		if (kDef.bCityHasTradeConnection && !kCity.IsRouteToCapitalConnected())
		{
			return false;
		}
		if (kDef.bCityHasAnyReligion && (!kCity.GetCityReligions() || kCity.GetCityReligions()->GetNumReligionsWithFollowers() <= 0))
		{
			return false;
		}
		if (kDef.iMinimumBuildingClassCount > 0
			&& CountCityBuildingClass(kCity, kDef.sBuildingClasses) < kDef.iMinimumBuildingClassCount)
		{
			return false;
		}
		return true;
	}

	static int GetEra(CvPlayer& kPlayer)
	{
		return (int)kPlayer.GetCurrentEra();
	}

	static int SpeedPct(int iValue)
	{
		return iValue > 0 ? iValue : 100;
	}

	static int ResolveYieldAmount(CvPlayer& kPlayer, const ChoiceDef& kChoice, const YieldDef& kYield, int iEra)
	{
		const int iValue = kYield.iValue;
		if (kYield.sScaleType == "MERCHANT_PCT")
		{
			const double dFull = (1000.0 + 500.0 * iEra)
				* SpeedPct(GC.getGame().getGameSpeedInfo().getUnitTradePercent()) / 100.0;
			return (int)(dFull * iValue / 100.0 + 0.5);
		}
		if (kYield.sScaleType == "HURRY_PCT")
		{
			const CvCity* pCapital = kPlayer.getCapitalCity();
			const int iPop = pCapital ? pCapital->getPopulation() : 1;
			const double dFull = (3000.0 + 100.0 * iPop)
				* SpeedPct(GC.getGame().getGameSpeedInfo().getUnitHurryPercent()) / 100.0;
			return (int)(dFull * iValue / 100.0 + 0.5);
		}
		if (kYield.sScaleType == "POLICY_COST_PCT")
		{
			return (int)((double)kPlayer.getNextPolicyCost() * iValue / 100.0 + 0.5);
		}
		if (kYield.sScaleType == "TECH_COST_PCT")
		{
			int iCost = 0;
			const TechTypes eTech = kPlayer.GetPlayerTechs()->GetCurrentResearch();
			if (eTech != NO_TECH)
			{
				iCost = (int)kPlayer.GetPlayerTechs()->GetResearchCost(eTech);
			}
			if (iCost <= 0)
			{
				int iTurns = 2;
				const CvUnitEntry* pScientist = GC.getUnitInfo((UnitTypes)ToInfoType("UNIT_SCIENTIST"));
				if (pScientist && pScientist->GetBaseBeakersTurnsToCount() > 0)
				{
					iTurns = pScientist->GetBaseBeakersTurnsToCount();
				}
				iCost = kPlayer.GetScience() * iTurns;
			}
			if (iCost <= 0)
			{
				iCost = 300 + 150 * iEra;
			}
			return (int)((double)iCost * iValue / 100.0 + 0.5);
		}
		const double dEra = 1.0 + iEra * 0.5;
		double dAmount = iValue * dEra;
		if (kYield.sScaleType == "FLAT_PER_CITY")
		{
			dAmount *= std::max(1, kPlayer.getNumCities());
		}
		return (int)(dAmount + 0.5);
	}

	static int ResolveGreatPeopleAmount(CvPlayer& kPlayer, const ChoiceDef& kChoice, int iEra)
	{
		const double dEra = 1.0 + iEra * 0.5;
		double dAmount = kChoice.iGreatPeopleValue * dEra;
		const int iCities = std::max(1, kPlayer.getNumCities());
		if (kChoice.sGreatPeopleScaleType == "FLAT_PER_CITY")
		{
			dAmount *= iCities;
		}
		int iRate = 0;
		int iLoop;
		for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			iRate += pCity->getGreatPeopleRate();
		}
		if (iRate > 0)
		{
			dAmount = std::max(dAmount, (double)(iRate * 4));
		}
		return (int)(dAmount + 0.5);
	}

	static void ApplyYieldToCity(CvCity* pCity, int iYield, int iAmount)
	{
		if (!pCity)
		{
			return;
		}
		if (iYield == YIELD_PRODUCTION)
		{
			pCity->changeProduction(iAmount);
		}
		else if (iYield == YIELD_FOOD)
		{
			pCity->changeFood(iAmount);
		}
	}

	static void ApplyYields(CvPlayer& kPlayer, const EventDef& kDef, const ChoiceDef& kChoice, CvCity* pCity)
	{
		const int iEra = GetEra(kPlayer);
		for (size_t i = 0; i < kChoice.vYields.size(); ++i)
		{
			const YieldDef& kYield = kChoice.vYields[i];
			int iAmount = ResolveYieldAmount(kPlayer, kChoice, kYield, iEra);
			if (iAmount < 1 && (kYield.sScaleType == "POLICY_COST_PCT"
				|| kYield.sScaleType == "TECH_COST_PCT" || kYield.sScaleType == "MERCHANT_PCT"))
			{
				iAmount = 1;
			}
			if (iAmount == 0)
			{
				continue;
			}
			if (kYield.sApplyTo == "CAPITAL")
			{
				CvCity* pCapital = kPlayer.getCapitalCity();
				ApplyYieldToCity(pCapital, kYield.iYield, iAmount);
				if (pCapital && kYield.iYield == YIELD_CULTURE)
				{
					kPlayer.changeJONSCulture(iAmount);
				}
				else if (pCapital && kYield.iYield == YIELD_FAITH)
				{
					kPlayer.ChangeFaith(iAmount);
				}
				else if (pCapital && kYield.iYield == YIELD_GOLD)
				{
					kPlayer.GetTreasury()->ChangeGold(iAmount);
				}
				else if (pCapital && kYield.iYield == YIELD_SCIENCE)
				{
					kPlayer.changeOverflowResearch(iAmount);
				}
				else if (pCapital && kYield.iYield == YIELD_GOLDEN_AGE_POINTS)
				{
					kPlayer.ChangeGoldenAgeProgressMeter(iAmount);
				}
				continue;
			}
			if (kYield.sApplyTo == "CITY")
			{
				ApplyYieldToCity(pCity, kYield.iYield, iAmount);
				continue;
			}
			if (kYield.sApplyTo == "ALL_CITIES")
			{
				int iLoop;
				for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
				{
					ApplyYieldToCity(pLoopCity, kYield.iYield, iAmount);
				}
				continue;
			}
			if (kYield.iYield == YIELD_CULTURE)
			{
				kPlayer.changeJONSCulture(iAmount);
			}
			else if (kYield.iYield == YIELD_FAITH)
			{
				kPlayer.ChangeFaith(iAmount);
			}
			else if (kYield.iYield == YIELD_GOLD)
			{
				kPlayer.GetTreasury()->ChangeGold(iAmount);
			}
			else if (kYield.iYield == YIELD_SCIENCE)
			{
				kPlayer.changeOverflowResearch(iAmount);
			}
			else if (kYield.iYield == YIELD_GOLDEN_AGE_POINTS)
			{
				kPlayer.ChangeGoldenAgeProgressMeter(iAmount);
			}
			else if (kYield.iYield == YIELD_PRODUCTION || kYield.iYield == YIELD_FOOD)
			{
				int iLoop;
				for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
				{
					ApplyYieldToCity(pLoopCity, kYield.iYield, iAmount);
				}
			}
		}
	}

	static void ApplyGreatPeople(CvPlayer& kPlayer, const ChoiceDef& kChoice)
	{
		if (kChoice.iGreatPeopleValue <= 0)
		{
			return;
		}
		const int iEra = GetEra(kPlayer);
		const int iTotal = ResolveGreatPeopleAmount(kPlayer, kChoice, iEra);
		const int iCities = std::max(1, kPlayer.getNumCities());
		const int iPerCity = std::max(1, (int)(iTotal / iCities + 0.5));
		int iSpec = kChoice.iSpecialist;
		if (iSpec < 0)
		{
			iSpec = ToInfoType("SPECIALIST_SCIENTIST");
		}
		if (iSpec < 0)
		{
			return;
		}
		int iLoop;
		for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if (pCity->GetCityCitizens())
			{
				pCity->GetCityCitizens()->ChangeSpecialistGreatPersonProgressTimes100((SpecialistTypes)iSpec, iPerCity * 100);
			}
		}
	}

	static void ApplyInfluence(CvPlayer& kPlayer, const ChoiceDef& kChoice)
	{
		if (kChoice.iInfluence <= 0)
		{
			return;
		}
		const int iAmount = kChoice.iInfluence + 5 * GetEra(kPlayer);
		const PlayerTypes eMe = kPlayer.GetID();
		for (int i = 0; i < MAX_PLAYERS; ++i)
		{
			CvPlayer& kMinor = GET_PLAYER((PlayerTypes)i);
			if (kMinor.isAlive() && kMinor.isMinorCiv()
				&& GET_TEAM(kPlayer.getTeam()).isHasMet(kMinor.getTeam())
				&& kMinor.GetMinorCivAI())
			{
				kMinor.GetMinorCivAI()->ChangeFriendshipWithMajor(eMe, iAmount);
			}
		}
	}

	static void ApplyPopGrowth(CvPlayer& kPlayer, const ChoiceDef& kChoice, CvCity* pCity)
	{
		if (kChoice.iPopGrowthPercent <= 0)
		{
			return;
		}
		CvCity* pTarget = pCity ? pCity : kPlayer.getCapitalCity();
		if (!pTarget)
		{
			return;
		}
		const int iPop = pTarget->getPopulation();
		const int iAdd = std::max(1, (int)(iPop * kChoice.iPopGrowthPercent / 100.0 + 0.5));
		pTarget->changePopulation(iAdd, true);
	}

	static void ApplyChoiceObjects(CvPlayer& kPlayer, const EventDef& kDef, const ChoiceDef& kChoice, CvCity* pCity)
	{
		if (!kChoice.sTreasureItem.empty())
		{
			PlayerRelic::GrantItem(kPlayer, kChoice.sTreasureItem.c_str());
		}
		if (kChoice.iPolicy >= 0)
		{
			if (!kPlayer.HasPolicy((PolicyTypes)kChoice.iPolicy))
			{
				kPlayer.setHasPolicy((PolicyTypes)kChoice.iPolicy, true, true);
			}
		}
		if (kChoice.iBuilding >= 0)
		{
			CvCity* pTarget = pCity ? pCity : kPlayer.getCapitalCity();
			bool bGiven = false;
			if (pTarget && pTarget->GetCityBuildings())
			{
				if (pTarget->GetCityBuildings()->GetNumRealBuilding((BuildingTypes)kChoice.iBuilding) == 0)
				{
					pTarget->GetCityBuildings()->SetNumRealBuilding((BuildingTypes)kChoice.iBuilding, 1);
					bGiven = true;
				}
			}
			if (!bGiven)
			{
				kPlayer.GetTreasury()->ChangeGold(300 + 100 * GetEra(kPlayer));
			}
		}
		if (kChoice.iUnit >= 0)
		{
			CvCity* pTarget = pCity ? pCity : kPlayer.getCapitalCity();
			CvUnit* pUnit = NULL;
			if (pTarget)
			{
				pUnit = kPlayer.initUnit((UnitTypes)kChoice.iUnit, pTarget->getX(), pTarget->getY(), NO_UNITAI);
			}
			if (!pUnit)
			{
				kPlayer.GetTreasury()->ChangeGold(300 + 100 * GetEra(kPlayer));
			}
		}
		if (kChoice.iGoldenAgeTurns > 0)
		{
			const double dTurns = (double)kChoice.iGoldenAgeTurns
				* GC.getGame().getGameSpeedInfo().getGoldenAgePercent() / 100.0;
			kPlayer.changeGoldenAgeTurns(std::max(1, (int)(dTurns + 0.5)));
		}
		if (kChoice.iCombatExperience > 0)
		{
#if defined(MOD_UNITS_XP_TIMES_100)
			kPlayer.changeCombatExperienceTimes100(kChoice.iCombatExperience * 100);
#else
			kPlayer.changeCombatExperience(kChoice.iCombatExperience);
#endif
		}
		if (kChoice.iFreePolicies > 0)
		{
			kPlayer.ChangeNumFreePolicies(kChoice.iFreePolicies);
		}
		if (kChoice.iPlots > 0)
		{
			kPlayer.ChangeNumPlotsBought(kChoice.iPlots);
		}
		if (kChoice.iMoves > 0)
		{
			int iLoop;
			for (CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
			{
				if (!pUnit->IsDead())
				{
					pUnit->changeMoves(kChoice.iMoves);
				}
			}
		}
		if (kChoice.iWarPoints > 0 && !kDef.sChronicle.empty())
		{
			PlayerChronicle::AddCounter(kPlayer, kDef.sChronicle.c_str(), "WAR_LEVEL", kChoice.iWarPoints);
		}
	}

	static bool CanPayCosts(CvPlayer& kPlayer, const ChoiceDef& kChoice)
	{
		for (size_t i = 0; i < kChoice.vCosts.size(); ++i)
		{
			const int iYield = kChoice.vCosts[i].first;
			const int iValue = kChoice.vCosts[i].second;
			if (iValue <= 0)
			{
				continue;
			}
			if (iYield == YIELD_GOLD)
			{
				if (kPlayer.GetTreasury()->GetGold() < iValue)
				{
					return false;
				}
			}
			else if (iYield == YIELD_CULTURE)
			{
				if (kPlayer.getJONSCulture() < iValue)
				{
					return false;
				}
			}
			else if (iYield == YIELD_FAITH)
			{
				if (kPlayer.GetFaith() < iValue)
				{
					return false;
				}
			}
		}
		return true;
	}

	static void PayCosts(CvPlayer& kPlayer, const ChoiceDef& kChoice)
	{
		for (size_t i = 0; i < kChoice.vCosts.size(); ++i)
		{
			const int iYield = kChoice.vCosts[i].first;
			const int iValue = kChoice.vCosts[i].second;
			if (iValue <= 0)
			{
				continue;
			}
			if (iYield == YIELD_GOLD)
			{
				kPlayer.GetTreasury()->ChangeGold(-iValue);
			}
			else if (iYield == YIELD_CULTURE)
			{
				kPlayer.changeJONSCulture(-iValue);
			}
			else if (iYield == YIELD_FAITH)
			{
				kPlayer.ChangeFaith(-iValue);
			}
		}
	}

	static void AddChronicleEvent(CvPlayer& kPlayer, const EventDef& kDef, bool bSuccess)
	{
		if (kDef.sChronicle.empty())
		{
			return;
		}
		int iPoints = 0;
		if (bSuccess)
		{
			PlayerChronicle::AddCounter(kPlayer, kDef.sChronicle.c_str(), "SVC_EVENT", 1);
			iPoints += 1;
			if (PlayerChronicle::GetTier(kPlayer, kDef.sChronicle.c_str()) < kDef.iChronicleTier)
			{
				PlayerChronicle::AddCounter(kPlayer, kDef.sChronicle.c_str(), "SVC_EVENT", 1);
				iPoints += 1;
			}
		}
		char szPoints[32];
		sprintf(szPoints, "%d", iPoints);
		PlayerChronicle::AddLog(kPlayer, kDef.sChronicle.c_str(), "E", kDef.sType.c_str(), szPoints);
	}

	static bool ResolveChoice(CvPlayer& kPlayer, const EventDef& kDef, int iChoice, State& kState,
		ScopeState& kScope, CvCity* pCity, bool& bSuccess)
	{
		const ChoiceDef* pChoice = FindChoice(kDef, iChoice);
		if (!pChoice)
		{
			return false;
		}
		const std::string sChoiceKey = kDef.sType + "|" + IntToString(iChoice);
		if (pChoice->bOneShot && kScope.sChoiceFired.find(sChoiceKey) != kScope.sChoiceFired.end())
		{
			return false;
		}
		if (!CanPayCosts(kPlayer, *pChoice))
		{
			return false;
		}
		PayCosts(kPlayer, *pChoice);
		bSuccess = true;
		if (pChoice->iChance > 0)
		{
			const int iRoll = DeterministicRoll((int)kPlayer.GetID(), GC.getGame().getGameTurn(),
				kDef.sType, pCity ? pCity->GetID() : 0, 4, 100) + 1;
			bSuccess = iRoll <= pChoice->iChance;
		}
		if (bSuccess)
		{
			ApplyChoiceObjects(kPlayer, kDef, *pChoice, pCity);
			ApplyYields(kPlayer, kDef, *pChoice, pCity);
			ApplyGreatPeople(kPlayer, *pChoice);
			ApplyInfluence(kPlayer, *pChoice);
			ApplyPopGrowth(kPlayer, *pChoice, pCity);
		}
		if (pChoice->bOneShot)
		{
			kScope.sChoiceFired.insert(sChoiceKey);
		}
		DoneInfo kDone;
		kDone.iChoice = iChoice;
		kDone.iTurn = GC.getGame().getGameTurn();
		kDone.bSuccess = bSuccess;
		kScope.mDone[kDef.sType] = kDone;
		for (size_t i = 0; i < kScope.vQueue.size(); ++i)
		{
			if (kScope.vQueue[i] == kDef.sType)
			{
				kScope.vQueue.erase(kScope.vQueue.begin() + i);
				break;
			}
		}
		if (pChoice->bExpires && pChoice->iDuration > 0)
		{
			int iDuration = pChoice->iDuration;
			if (pChoice->bDurationScaling)
			{
				iDuration = iDuration * GC.getGame().getGameSpeedInfo().getTrainPercent() / 100;
			}
			DurationInfo kDur;
			kDur.iChoice = iChoice;
			kDur.iExpiresTurn = GC.getGame().getGameTurn() + std::max(1, iDuration);
			kScope.mDurations[sChoiceKey] = kDur;
		}
		AddChronicleEvent(kPlayer, kDef, bSuccess);
		return true;
	}

	static int PreviewChoiceInternal(CvPlayer& kPlayer, const EventDef& kDef, const ChoiceDef& kChoice)
	{
		const int iEra = GetEra(kPlayer);
		if (!kChoice.vYields.empty())
		{
			const YieldDef& kYield = kChoice.vYields[0];
			int iValue = ResolveYieldAmount(kPlayer, kChoice, kYield, iEra);
			if (iValue < 1 && (kYield.sScaleType == "POLICY_COST_PCT"
				|| kYield.sScaleType == "TECH_COST_PCT" || kYield.sScaleType == "MERCHANT_PCT"))
			{
				iValue = 1;
			}
			return iValue;
		}
		if (kChoice.iGreatPeopleValue > 0)
		{
			return ResolveGreatPeopleAmount(kPlayer, kChoice, iEra);
		}
		if (kChoice.iInfluence > 0)
		{
			return kChoice.iInfluence + 5 * iEra;
		}
		if (kChoice.iPopGrowthPercent > 0)
		{
			const CvCity* pCity = kPlayer.getCapitalCity();
			const int iPop = pCity ? pCity->getPopulation() : 1;
			return std::max(1, (int)(iPop * kChoice.iPopGrowthPercent / 100.0 + 0.5));
		}
		return 0;
	}

	static int ChooseAIChoice(CvPlayer& kPlayer, const EventDef& kDef, const State& kState, CvCity* pCity)
	{
		const int iTurn = GC.getGame().getGameTurn();
		const int iPlayer = (int)kPlayer.GetID();
		const int iCityID = pCity ? pCity->GetID() : 0;
		const ScopeState& kScope = pCity
			? kState.mCities.find(iCityID)->second : kState.kPlayer;
		std::vector<const ChoiceDef*> vValid;
		std::vector<const ChoiceDef*> vBest;
		bool bHasFlavor = false;
		int iBestScore = -1;
		int iTotalAIWeight = 0;
		for (size_t i = 0; i < kDef.vChoices.size(); ++i)
		{
			const ChoiceDef& kChoice = kDef.vChoices[i];
			if (kChoice.bOneShot)
			{
				const std::string sKey = kDef.sType + "|" + IntToString(kChoice.iIndex);
				if (kScope.sChoiceFired.find(sKey) != kScope.sChoiceFired.end())
				{
					continue;
				}
			}
			if (!CanPayCosts(kPlayer, kChoice))
			{
				continue;
			}
			vValid.push_back(&kChoice);
			iTotalAIWeight += std::max(1, kChoice.iAIWeight);
			if (!kChoice.mFlavors.empty())
			{
				bHasFlavor = true;
			}
			int iScore = kChoice.iAIWeight;
			for (std::map<int, int>::const_iterator it = kChoice.mFlavors.begin(); it != kChoice.mFlavors.end(); ++it)
			{
				iScore += kPlayer.GetGrandStrategyAI()->GetPersonalityAndGrandStrategy((FlavorTypes)it->first) * it->second;
			}
			if (iScore > iBestScore)
			{
				iBestScore = iScore;
				vBest.clear();
				vBest.push_back(&kChoice);
			}
			else if (iScore == iBestScore)
			{
				vBest.push_back(&kChoice);
			}
		}
		if (vValid.empty())
		{
			return -1;
		}
		if (!bHasFlavor)
		{
			// No flavor data: weighted random by AIWeight (default equal).
			int iRoll = DeterministicRoll(iPlayer, iTurn, kDef.sType, iCityID, 6, iTotalAIWeight);
			for (size_t i = 0; i < vValid.size(); ++i)
			{
				iRoll -= std::max(1, vValid[i]->iAIWeight);
				if (iRoll < 0)
				{
					return vValid[i]->iIndex;
				}
			}
			return vValid[0]->iIndex;
		}
		if (vBest.size() == 1)
		{
			return vBest[0]->iIndex;
		}
		// Tie: deterministic random among the best-scoring choices.
		return vBest[DeterministicRoll(iPlayer, iTurn, kDef.sType, iCityID, 3, (int)vBest.size())]->iIndex;
	}

	static bool IsChoiceValidInternal(CvPlayer& kPlayer, const EventDef& kDef, int iChoice, const ScopeState& kScope)
	{
		const ChoiceDef* pChoice = FindChoice(kDef, iChoice);
		if (!pChoice)
		{
			return false;
		}
		if (pChoice->bOneShot)
		{
			const std::string sKey = kDef.sType + "|" + IntToString(iChoice);
			if (kScope.sChoiceFired.find(sKey) != kScope.sChoiceFired.end())
			{
				return false;
			}
		}
		return CanPayCosts(kPlayer, *pChoice);
	}

	static void FireQueuedEvent(CvPlayer& kPlayer, const EventDef& kDef)
	{
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerModEventQueued, (int)kPlayer.GetID(), kDef.sType.c_str());
	}

	static void FireCityQueuedEvent(CvCity& kCity, const EventDef& kDef)
	{
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_CityModEventQueued, (int)kCity.GetID(), kDef.sType.c_str());
	}

	static void FireChangedEvent(CvPlayer& kPlayer, const EventDef& kDef)
	{
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerModEventChanged, (int)kPlayer.GetID(), kDef.sType.c_str());
	}

	static void FireCityChangedEvent(CvCity& kCity, const EventDef& kDef)
	{
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_CityModEventChanged, (int)kCity.GetID(), kDef.sType.c_str());
	}

	static bool ContainsQueue(const ScopeState& kScope, const std::string& sType)
	{
		for (size_t i = 0; i < kScope.vQueue.size(); ++i)
		{
			if (kScope.vQueue[i] == sType)
			{
				return true;
			}
		}
		return false;
	}

	static bool IsEventDone(const ScopeState& kScope, const EventDef& kDef)
	{
		return kScope.mDone.find(kDef.sType) != kScope.mDone.end();
	}

	static bool IsEventFired(const ScopeState& kScope, const EventDef& kDef)
	{
		return kScope.sFired.find(kDef.sType) != kScope.sFired.end();
	}

	static void ApplyCooldown(CvPlayer& kPlayer, const EventDef& kDef, ScopeState& kScope, bool bCity)
	{
		if (kDef.iCooldown > 0)
		{
			kScope.mCooldown[kDef.sType] = kDef.iCooldown;
		}
		if (!kDef.bIgnoresGlobalCooldown)
		{
			if (bCity)
			{
				kScope.mCooldown[kDef.sType] = std::max(kScope.mCooldown[kDef.sType], kDef.iCooldown);
			}
			else
			{
				// Global cooldown is stored on the player state by caller.
			}
		}
	}

	static bool TryTriggerPlayerEvent(CvPlayer& kPlayer, State& kState, bool bAdvance)
	{
		const int iTurn = GC.getGame().getGameTurn();
		if (bAdvance)
		{
			if (kState.iPlayerCooldown > 0)
			{
				--kState.iPlayerCooldown;
			}
			for (std::map<std::string, int>::iterator it = kState.kPlayer.mCooldown.begin();
				it != kState.kPlayer.mCooldown.end(); ++it)
			{
				if (it->second > 0)
				{
					--it->second;
				}
			}
			for (std::map<std::string, DurationInfo>::iterator it = kState.kPlayer.mDurations.begin();
				it != kState.kPlayer.mDurations.end(); )
			{
				if (iTurn >= it->second.iExpiresTurn)
				{
					const size_t iBar = it->first.find('|');
					const std::string sEvent = iBar == std::string::npos ? it->first : it->first.substr(0, iBar);
					const EventDef* pDef = FindEventForPlayer(kPlayer, sEvent.c_str());
					if (pDef)
					{
						const ChoiceDef* pChoice = FindChoice(*pDef, it->second.iChoice);
						if (pChoice && pChoice->bExpires)
						{
							if (pChoice->iPolicy >= 0)
							{
								kPlayer.setHasPolicy((PolicyTypes)pChoice->iPolicy, false, true);
							}
							if (pChoice->iBuilding >= 0)
							{
								int iLoop;
								for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
								{
									if (pCity->GetCityBuildings())
									{
										pCity->GetCityBuildings()->SetNumRealBuilding((BuildingTypes)pChoice->iBuilding, 0);
									}
								}
							}
						}
					}
					it = kState.kPlayer.mDurations.erase(it);
				}
				else
				{
					++it;
				}
			}
		}

		UpdateFlags(kPlayer, kState);
		const int iGlobalChance = GC.getDefineINTValue("MOD_EVENT_PROBABILITY_EACH_TURN", false);
		if (iGlobalChance > 0 && iGlobalChance < 100)
		{
			if (DeterministicRoll((int)kPlayer.GetID(), iTurn, "GLOBAL", 0, 5, 100) >= iGlobalChance)
			{
				return false;
			}
		}

		struct Candidate { const EventDef* pDef; int iWeight; };
		std::vector<Candidate> vDet;
		std::vector<Candidate> vRand;
		for (size_t i = 0; i < g_cache.vEvents.size(); ++i)
		{
			const EventDef& kDef = g_cache.vEvents[i];
			if (kDef.sScope != "PLAYER" || !IsCivMatch(kPlayer, kDef))
			{
				continue;
			}
			if (GAMEEVENTINVOKE_TESTALL(GAMEEVENT_PlayerModEventCanActivate,
				(int)kPlayer.GetID(), kDef.sType.c_str()) == GAMEEVENTRETURN_FALSE)
			{
				continue;
			}
			if (kDef.bRequireHuman && !kPlayer.isHuman())
			{
				continue;
			}
			if (kDef.bOneShot && (IsEventDone(kState.kPlayer, kDef) || IsEventFired(kState.kPlayer, kDef)))
			{
				continue;
			}
			if (ContainsQueue(kState.kPlayer, kDef.sType))
			{
				continue;
			}
			std::map<std::string, int>::const_iterator itCooldown = kState.kPlayer.mCooldown.find(kDef.sType);
			if (itCooldown != kState.kPlayer.mCooldown.end() && itCooldown->second > 0)
			{
				continue;
			}
			if (kState.kPlayer.sLocked.find(kDef.sType) == kState.kPlayer.sLocked.end())
			{
				if (!CheckPlayerConditions(kPlayer, kDef, kState))
				{
					continue;
				}
				kState.kPlayer.sLocked.insert(kDef.sType);
			}
			if (kDef.iRandomChance == -1)
			{
				continue;
			}
			if (kState.iPlayerCooldown > 0 && !kDef.bIgnoresGlobalCooldown)
			{
				if (kDef.iRandomChanceDelta > 0)
				{
					kState.kPlayer.mIncrement[kDef.sType] += kDef.iRandomChanceDelta;
				}
				continue;
			}
			bool bPass = true;
			if (kDef.iRandomChance > 0)
			{
				const int iChance = kDef.iRandomChance + kState.kPlayer.mIncrement[kDef.sType];
				const int iRoll = DeterministicRoll((int)kPlayer.GetID(), iTurn,
					kDef.sType, 0, 1, 100) + 1;
				bPass = iRoll <= iChance;
				if (!bPass && kDef.iRandomChanceDelta > 0)
				{
					kState.kPlayer.mIncrement[kDef.sType] += kDef.iRandomChanceDelta;
				}
			}
			if (!bPass)
			{
				continue;
			}
			Candidate kCandidate;
			kCandidate.pDef = &kDef;
			kCandidate.iWeight = std::max(1, kDef.iWeight);
			if (kDef.iRandomChance == 0)
			{
				vDet.push_back(kCandidate);
			}
			else
			{
				vRand.push_back(kCandidate);
			}
		}

		const EventDef* pChosen = nullptr;
		if (!vDet.empty())
		{
			std::sort(vDet.begin(), vDet.end(), [](const Candidate& a, const Candidate& b)
			{
				if (a.pDef->iChronicleTier != b.pDef->iChronicleTier)
				{
					return a.pDef->iChronicleTier < b.pDef->iChronicleTier;
				}
				return a.pDef->sType < b.pDef->sType;
			});
			pChosen = vDet[0].pDef;
		}
		else if (!vRand.empty())
		{
			int iTotalWeight = 0;
			for (size_t i = 0; i < vRand.size(); ++i)
			{
				iTotalWeight += vRand[i].iWeight;
			}
			int iRoll = DeterministicRoll((int)kPlayer.GetID(), iTurn,
				"SELECT", 0, 2, std::max(1, iTotalWeight));
			for (size_t i = 0; i < vRand.size(); ++i)
			{
				iRoll -= vRand[i].iWeight;
				if (iRoll < 0)
				{
					pChosen = vRand[i].pDef;
					break;
				}
			}
			if (!pChosen)
			{
				pChosen = vRand[0].pDef;
			}
		}
		if (!pChosen)
		{
			return false;
		}
		if (GAMEEVENTINVOKE_TESTALL(GAMEEVENT_PlayerModEventCanTake,
			(int)kPlayer.GetID(), pChosen->sType.c_str()) == GAMEEVENTRETURN_FALSE)
		{
			return false;
		}

		kState.kPlayer.sFired.insert(pChosen->sType);
		kState.kPlayer.mIncrement[pChosen->sType] = 0;
		if (pChosen->iCooldown > 0)
		{
			kState.kPlayer.mCooldown[pChosen->sType] = pChosen->iCooldown;
		}
		if (!pChosen->bIgnoresGlobalCooldown)
		{
			const int iGlobalCooldown = GC.getDefineINTValue("MOD_EVENT_MIN_DURATION_BETWEEN", false);
			kState.iPlayerCooldown = std::max(1, iGlobalCooldown);
		}
		if (kPlayer.isHuman())
		{
			kState.kPlayer.vQueue.push_back(pChosen->sType);
			SaveState(kPlayer, kState);
			FireQueuedEvent(kPlayer, *pChosen);
			GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerModEventActivated, (int)kPlayer.GetID(), pChosen->sType.c_str());
			return true;
		}
		if (GAMEEVENTINVOKE_TESTANY(GAMEEVENT_PlayerModEventOverrideAIChoice,
			(int)kPlayer.GetID(), pChosen->sType.c_str()) == GAMEEVENTRETURN_TRUE)
		{
			SaveState(kPlayer, kState);
			FireChangedEvent(kPlayer, *pChosen);
			GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerModEventActivated, (int)kPlayer.GetID(), pChosen->sType.c_str());
			return true;
		}
		const int iAIChoice = ChooseAIChoice(kPlayer, *pChosen, kState, nullptr);
		if (iAIChoice >= 0)
		{
			bool bSuccess = false;
			ResolveChoice(kPlayer, *pChosen, iAIChoice, kState, kState.kPlayer, nullptr, bSuccess);
		}
		SaveState(kPlayer, kState);
		FireChangedEvent(kPlayer, *pChosen);
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerModEventActivated, (int)kPlayer.GetID(), pChosen->sType.c_str());
		return true;
	}

	static bool TryTriggerCityEvent(CvCity& kCity, CvPlayer& kPlayer, State& kState, bool bAdvance)
	{
		const int iTurn = GC.getGame().getGameTurn();
		ScopeState& kCityScope = kState.mCities[kCity.GetID()];
		if (bAdvance)
		{
			if (kState.iCityCooldown > 0)
			{
				--kState.iCityCooldown;
			}
			for (std::map<std::string, int>::iterator it = kCityScope.mCooldown.begin();
				it != kCityScope.mCooldown.end(); ++it)
			{
				if (it->second > 0)
				{
					--it->second;
				}
			}
			for (std::map<std::string, DurationInfo>::iterator it = kCityScope.mDurations.begin();
				it != kCityScope.mDurations.end(); )
			{
				if (iTurn >= it->second.iExpiresTurn)
				{
					const size_t iBar = it->first.find('|');
					const std::string sEvent = iBar == std::string::npos ? it->first : it->first.substr(0, iBar);
					const EventDef* pDef = FindEventForPlayer(kPlayer, sEvent.c_str());
					if (pDef)
					{
						const ChoiceDef* pChoice = FindChoice(*pDef, it->second.iChoice);
						if (pChoice && pChoice->bExpires)
						{
							if (pChoice->iPolicy >= 0)
							{
								kPlayer.setHasPolicy((PolicyTypes)pChoice->iPolicy, false, true);
							}
							if (pChoice->iBuilding >= 0 && kCity.GetCityBuildings())
							{
								kCity.GetCityBuildings()->SetNumRealBuilding((BuildingTypes)pChoice->iBuilding, 0);
							}
						}
					}
					it = kCityScope.mDurations.erase(it);
				}
				else
				{
					++it;
				}
			}
		}

		const int iGlobalChance = GC.getDefineINTValue("MOD_CITY_EVENT_PROBABILITY_EACH_TURN", false);
		if (iGlobalChance > 0 && iGlobalChance < 100)
		{
			if (DeterministicRoll((int)kPlayer.GetID(), iTurn, "CITYGLOBAL",
				kCity.GetID(), 5, 100) >= iGlobalChance)
			{
				return false;
			}
		}

		struct Candidate { const EventDef* pDef; int iWeight; };
		std::vector<Candidate> vDet;
		std::vector<Candidate> vRand;
		for (size_t i = 0; i < g_cache.vEvents.size(); ++i)
		{
			const EventDef& kDef = g_cache.vEvents[i];
			if (kDef.sScope != "CITY" || !IsCivMatch(kPlayer, kDef))
			{
				continue;
			}
			if (GAMEEVENTINVOKE_TESTALL(GAMEEVENT_PlayerModEventCanActivate,
				(int)kPlayer.GetID(), kDef.sType.c_str()) == GAMEEVENTRETURN_FALSE)
			{
				continue;
			}
			if (kDef.bRequireHuman && !kPlayer.isHuman())
			{
				continue;
			}
			if (kDef.bOneShot && (IsEventDone(kCityScope, kDef) || IsEventFired(kCityScope, kDef)))
			{
				continue;
			}
			if (ContainsQueue(kCityScope, kDef.sType))
			{
				continue;
			}
			std::map<std::string, int>::const_iterator itCooldown = kCityScope.mCooldown.find(kDef.sType);
			if (itCooldown != kCityScope.mCooldown.end() && itCooldown->second > 0)
			{
				continue;
			}
			if (kCityScope.sLocked.find(kDef.sType) == kCityScope.sLocked.end())
			{
				if (!CheckPlayerConditions(kPlayer, kDef, kState) || !CheckCityConditions(kCity, kDef))
				{
					continue;
				}
				kCityScope.sLocked.insert(kDef.sType);
			}
			if (kDef.iRandomChance == -1)
			{
				continue;
			}
			if (kState.iCityCooldown > 0 && !kDef.bIgnoresGlobalCooldown)
			{
				if (kDef.iRandomChanceDelta > 0)
				{
					kCityScope.mIncrement[kDef.sType] += kDef.iRandomChanceDelta;
				}
				continue;
			}
			bool bPass = true;
			if (kDef.iRandomChance > 0)
			{
				const int iChance = kDef.iRandomChance + kCityScope.mIncrement[kDef.sType];
				const int iRoll = DeterministicRoll((int)kPlayer.GetID(), iTurn,
					kDef.sType, kCity.GetID(), 1, 100) + 1;
				bPass = iRoll <= iChance;
				if (!bPass && kDef.iRandomChanceDelta > 0)
				{
					kCityScope.mIncrement[kDef.sType] += kDef.iRandomChanceDelta;
				}
			}
			if (!bPass)
			{
				continue;
			}
			Candidate kCandidate;
			kCandidate.pDef = &kDef;
			kCandidate.iWeight = std::max(1, kDef.iWeight);
			if (kDef.iRandomChance == 0)
			{
				vDet.push_back(kCandidate);
			}
			else
			{
				vRand.push_back(kCandidate);
			}
		}

		const EventDef* pChosen = nullptr;
		if (!vDet.empty())
		{
			std::sort(vDet.begin(), vDet.end(), [](const Candidate& a, const Candidate& b)
			{
				if (a.pDef->iChronicleTier != b.pDef->iChronicleTier)
				{
					return a.pDef->iChronicleTier < b.pDef->iChronicleTier;
				}
				return a.pDef->sType < b.pDef->sType;
			});
			pChosen = vDet[0].pDef;
		}
		else if (!vRand.empty())
		{
			int iTotalWeight = 0;
			for (size_t i = 0; i < vRand.size(); ++i)
			{
				iTotalWeight += vRand[i].iWeight;
			}
			int iRoll = DeterministicRoll((int)kPlayer.GetID(), iTurn,
				"SELECT", kCity.GetID(), 2, std::max(1, iTotalWeight));
			for (size_t i = 0; i < vRand.size(); ++i)
			{
				iRoll -= vRand[i].iWeight;
				if (iRoll < 0)
				{
					pChosen = vRand[i].pDef;
					break;
				}
			}
			if (!pChosen)
			{
				pChosen = vRand[0].pDef;
			}
		}
		if (!pChosen)
		{
			return false;
		}
		if (GAMEEVENTINVOKE_TESTALL(GAMEEVENT_PlayerModEventCanTake,
			(int)kPlayer.GetID(), pChosen->sType.c_str()) == GAMEEVENTRETURN_FALSE)
		{
			return false;
		}

		kCityScope.sFired.insert(pChosen->sType);
		kCityScope.mIncrement[pChosen->sType] = 0;
		if (pChosen->iCooldown > 0)
		{
			kCityScope.mCooldown[pChosen->sType] = pChosen->iCooldown;
		}
		if (!pChosen->bIgnoresGlobalCooldown)
		{
			const int iGlobalCooldown = GC.getDefineINTValue("MOD_CITY_EVENT_MIN_DURATION_BETWEEN", false);
			kState.iCityCooldown = std::max(1, iGlobalCooldown);
		}
		if (kPlayer.isHuman())
		{
			kCityScope.vQueue.push_back(pChosen->sType);
			SaveState(kPlayer, kState);
			FireCityQueuedEvent(kCity, *pChosen);
			GAMEEVENTINVOKE_HOOK(GAMEEVENT_CityModEventActivated, (int)kCity.GetID(), pChosen->sType.c_str());
			return true;
		}
		if (GAMEEVENTINVOKE_TESTANY(GAMEEVENT_CityModEventOverrideAIChoice,
			(int)kCity.GetID(), pChosen->sType.c_str()) == GAMEEVENTRETURN_TRUE)
		{
			SaveState(kPlayer, kState);
			FireCityChangedEvent(kCity, *pChosen);
			GAMEEVENTINVOKE_HOOK(GAMEEVENT_CityModEventActivated, (int)kCity.GetID(), pChosen->sType.c_str());
			return true;
		}
		const int iAIChoice = ChooseAIChoice(kPlayer, *pChosen, kState, &kCity);
		if (iAIChoice >= 0)
		{
			bool bSuccess = false;
			ResolveChoice(kPlayer, *pChosen, iAIChoice, kState, kCityScope, &kCity, bSuccess);
		}
		SaveState(kPlayer, kState);
		FireCityChangedEvent(kCity, *pChosen);
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_CityModEventActivated, (int)kCity.GetID(), pChosen->sType.c_str());
		return true;
	}
}

void ModEvents::ResetCache()
{
	g_cache = Cache();
}

void ModEvents::OnPlayerTurn(CvPlayer& kPlayer)
{
	if (!kPlayer.isAlive() || kPlayer.isMinorCiv() || kPlayer.isBarbarian())
	{
		return;
	}
	if (!HasEventsForPlayer(kPlayer))
	{
		return;
	}
	State kState;
	EnsureState(kPlayer, kState);
	TryTriggerPlayerEvent(kPlayer, kState, true);
	SaveState(kPlayer, kState);
}

void ModEvents::OnCityTurn(CvCity& kCity)
{
	CvPlayer& kPlayer = GET_PLAYER(kCity.getOwner());
	if (!kPlayer.isAlive() || !HasEventsForPlayer(kPlayer))
	{
		return;
	}
	State kState;
	EnsureState(kPlayer, kState);
	TryTriggerCityEvent(kCity, kPlayer, kState, true);
	SaveState(kPlayer, kState);
}

void ModEvents::OnUnitKilled(PlayerTypes eKiller, PlayerTypes eKilled)
{
	if (eKiller != NO_PLAYER)
	{
		CvPlayer& kKiller = GET_PLAYER(eKiller);
		if (kKiller.isAlive() && HasEventsForPlayer(kKiller))
		{
			State kState;
			EnsureState(kKiller, kState);
			kState.mCounters["KILLS"] = GetCounterValue(kState, "KILLS") + 1;
			SaveState(kKiller, kState);
		}
	}
	if (eKilled != NO_PLAYER)
	{
		CvPlayer& kKilled = GET_PLAYER(eKilled);
		if (kKilled.isAlive() && HasEventsForPlayer(kKilled))
		{
			State kState;
			EnsureState(kKilled, kState);
			kState.mCounters["LOST"] = GetCounterValue(kState, "LOST") + 1;
			SaveState(kKilled, kState);
		}
	}
}

void ModEvents::OnCityFounded(CvPlayer& kPlayer, CvCity& kCity)
{
	if (!HasEventsForPlayer(kPlayer))
	{
		return;
	}
	State kState;
	EnsureState(kPlayer, kState);
	kState.mCounters["FOUNDED"] = GetCounterValue(kState, "FOUNDED") + 1;
	SaveState(kPlayer, kState);
}

void ModEvents::OnCityCaptured(CvPlayer& kPlayer, CvCity& kCity, PlayerTypes eOldOwner)
{
	if (eOldOwner != NO_PLAYER)
	{
		CvPlayer& kOld = GET_PLAYER(eOldOwner);
		if (kOld.isAlive() && HasEventsForPlayer(kOld))
		{
			State kOldState;
			EnsureState(kOld, kOldState);
			if (kOldState.mCities.erase(kCity.GetID()) > 0)
			{
				SaveState(kOld, kOldState);
			}
		}
	}
	if (HasEventsForPlayer(kPlayer))
	{
		State kState;
		EnsureState(kPlayer, kState);
		kState.mCounters["CAPTURED"] = GetCounterValue(kState, "CAPTURED") + 1;
		kState.mCities.erase(kCity.GetID());
		SaveState(kPlayer, kState);
	}
}

void ModEvents::OnCityDestroyed(CvPlayer& kPlayer, int iCityID)
{
	if (!kPlayer.isAlive() || !HasEventsForPlayer(kPlayer))
	{
		return;
	}
	State kState;
	EnsureState(kPlayer, kState);
	if (kState.mCities.erase(iCityID) > 0)
	{
		SaveState(kPlayer, kState);
	}
}

void ModEvents::OnWarStateChanged(TeamTypes eTeamA, TeamTypes eTeamB, bool bWar)
{
	for (int i = 0; i < MAX_PLAYERS; ++i)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)i);
		if (!kPlayer.isAlive() || !HasEventsForPlayer(kPlayer))
		{
			continue;
		}
		TeamTypes eOther = NO_TEAM;
		if (kPlayer.getTeam() == eTeamA)
		{
			eOther = eTeamB;
		}
		else if (kPlayer.getTeam() == eTeamB)
		{
			eOther = eTeamA;
		}
		if (eOther == NO_TEAM)
		{
			continue;
		}
		State kState;
		EnsureState(kPlayer, kState);
		if (bWar)
		{
			kState.sWarWith.insert((int)eOther);
		}
		else
		{
			if (kState.sWarWith.erase((int)eOther) > 0)
			{
				kState.mCounters["PEACES"] = GetCounterValue(kState, "PEACES") + 1;
			}
		}
		SaveState(kPlayer, kState);
	}
}

bool ModEvents::CheckPlayer(CvPlayer& kPlayer)
{
	if (!kPlayer.isAlive() || !HasEventsForPlayer(kPlayer))
	{
		return false;
	}
	State kState;
	EnsureState(kPlayer, kState);
	const bool bFired = TryTriggerPlayerEvent(kPlayer, kState, false);
	SaveState(kPlayer, kState);
	return bFired;
}

bool ModEvents::CheckCity(CvCity& kCity)
{
	CvPlayer& kPlayer = GET_PLAYER(kCity.getOwner());
	if (!kPlayer.isAlive() || !HasEventsForPlayer(kPlayer))
	{
		return false;
	}
	State kState;
	EnsureState(kPlayer, kState);
	const bool bFired = TryTriggerCityEvent(kCity, kPlayer, kState, false);
	SaveState(kPlayer, kState);
	return bFired;
}

std::vector<ModEvents::DoneEntry> ModEvents::GetDone(CvPlayer& kPlayer)
{
	std::vector<DoneEntry> vOut;
	State kState;
	EnsureState(kPlayer, kState);
	for (std::map<std::string, DoneInfo>::const_iterator it = kState.kPlayer.mDone.begin();
		it != kState.kPlayer.mDone.end(); ++it)
	{
		DoneEntry kEntry;
		kEntry.sType = it->first;
		kEntry.iChoice = it->second.iChoice;
		kEntry.iTurn = it->second.iTurn;
		kEntry.bSuccess = it->second.bSuccess;
		vOut.push_back(kEntry);
	}
	return vOut;
}

std::vector<ModEvents::DoneEntry> ModEvents::GetCityDone(CvPlayer& kPlayer, int iCityID)
{
	std::vector<DoneEntry> vOut;
	State kState;
	EnsureState(kPlayer, kState);
	std::map<int, ScopeState>::const_iterator itCity = kState.mCities.find(iCityID);
	if (itCity == kState.mCities.end())
	{
		return vOut;
	}
	for (std::map<std::string, DoneInfo>::const_iterator it = itCity->second.mDone.begin();
		it != itCity->second.mDone.end(); ++it)
	{
		DoneEntry kEntry;
		kEntry.sType = it->first;
		kEntry.iChoice = it->second.iChoice;
		kEntry.iTurn = it->second.iTurn;
		kEntry.bSuccess = it->second.bSuccess;
		vOut.push_back(kEntry);
	}
	return vOut;
}

bool ModEvents::IsDone(CvPlayer& kPlayer, const char* szType)
{
	if (!szType)
	{
		return false;
	}
	State kState;
	EnsureState(kPlayer, kState);
	return kState.kPlayer.mDone.find(szType) != kState.kPlayer.mDone.end();
}

bool ModEvents::IsCityDone(CvPlayer& kPlayer, int iCityID, const char* szType)
{
	if (!szType)
	{
		return false;
	}
	State kState;
	EnsureState(kPlayer, kState);
	std::map<int, ScopeState>::const_iterator itCity = kState.mCities.find(iCityID);
	if (itCity == kState.mCities.end())
	{
		return false;
	}
	return itCity->second.mDone.find(szType) != itCity->second.mDone.end();
}

std::vector<std::string> ModEvents::GetQueue(CvPlayer& kPlayer)
{
	State kState;
	EnsureState(kPlayer, kState);
	return kState.kPlayer.vQueue;
}

std::vector<std::string> ModEvents::GetCityQueue(CvCity& kCity)
{
	CvPlayer& kPlayer = GET_PLAYER(kCity.getOwner());
	State kState;
	EnsureState(kPlayer, kState);
	std::map<int, ScopeState>::const_iterator itCity = kState.mCities.find(kCity.GetID());
	if (itCity == kState.mCities.end())
	{
		return std::vector<std::string>();
	}
	return itCity->second.vQueue;
}

bool ModEvents::IsChoiceValid(CvPlayer& kPlayer, const char* szType, int iChoice)
{
	const EventDef* pDef = FindEventForPlayer(kPlayer, szType);
	if (!pDef || pDef->sScope != "PLAYER")
	{
		return false;
	}
	State kState;
	EnsureState(kPlayer, kState);
	return IsChoiceValidInternal(kPlayer, *pDef, iChoice, kState.kPlayer);
}

bool ModEvents::IsCityChoiceValid(CvCity& kCity, const char* szType, int iChoice)
{
	CvPlayer& kPlayer = GET_PLAYER(kCity.getOwner());
	const EventDef* pDef = FindEventForPlayer(kPlayer, szType);
	if (!pDef || pDef->sScope != "CITY")
	{
		return false;
	}
	State kState;
	EnsureState(kPlayer, kState);
	std::map<int, ScopeState>::const_iterator itCity = kState.mCities.find(kCity.GetID());
	if (itCity == kState.mCities.end())
	{
		return IsChoiceValidInternal(kPlayer, *pDef, iChoice, ScopeState());
	}
	return IsChoiceValidInternal(kPlayer, *pDef, iChoice, itCity->second);
}

int ModEvents::PreviewChoice(CvPlayer& kPlayer, const char* szType, int iChoice)
{
	const EventDef* pDef = FindEventForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	const ChoiceDef* pChoice = FindChoice(*pDef, iChoice);
	if (!pChoice)
	{
		return 0;
	}
	return PreviewChoiceInternal(kPlayer, *pDef, *pChoice);
}

int ModEvents::PreviewCityChoice(CvCity& kCity, const char* szType, int iChoice)
{
	CvPlayer& kPlayer = GET_PLAYER(kCity.getOwner());
	return PreviewChoice(kPlayer, szType, iChoice);
}

bool ModEvents::ChooseChoice(CvPlayer& kPlayer, const char* szType, int iChoice)
{
	const EventDef* pDef = FindEventForPlayer(kPlayer, szType);
	if (!pDef || pDef->sScope != "PLAYER")
	{
		return false;
	}
	State kState;
	EnsureState(kPlayer, kState);
	if (!ContainsQueue(kState.kPlayer, pDef->sType))
	{
		return false;
	}
	bool bSuccess = false;
	if (!ResolveChoice(kPlayer, *pDef, iChoice, kState, kState.kPlayer, nullptr, bSuccess))
	{
		return false;
	}
	SaveState(kPlayer, kState);
	FireChangedEvent(kPlayer, *pDef);
	GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerModEventChoiceActivated, (int)kPlayer.GetID(), pDef->sType.c_str(), iChoice);
	return true;
}

bool ModEvents::ChooseCityChoice(CvCity& kCity, const char* szType, int iChoice)
{
	CvPlayer& kPlayer = GET_PLAYER(kCity.getOwner());
	const EventDef* pDef = FindEventForPlayer(kPlayer, szType);
	if (!pDef || pDef->sScope != "CITY")
	{
		return false;
	}
	State kState;
	EnsureState(kPlayer, kState);
	ScopeState& kCityScope = kState.mCities[kCity.GetID()];
	if (!ContainsQueue(kCityScope, pDef->sType))
	{
		return false;
	}
	bool bSuccess = false;
	if (!ResolveChoice(kPlayer, *pDef, iChoice, kState, kCityScope, &kCity, bSuccess))
	{
		return false;
	}
		SaveState(kPlayer, kState);
		FireCityChangedEvent(kCity, *pDef);
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_CityModEventChoiceActivated, (int)kCity.GetID(), pDef->sType.c_str(), iChoice);
	return true;
}

void ModEvents::ResetState(CvPlayer& kPlayer)
{
	kPlayer.setPlayerEventState("v1\n");
}

int ModEvents::GetCounter(CvPlayer& kPlayer, const char* szKey)
{
	State kState;
	EnsureState(kPlayer, kState);
	return GetCounterValue(kState, szKey);
}

bool ModEvents::GetFlag(CvPlayer& kPlayer, const char* szKey)
{
	State kState;
	EnsureState(kPlayer, kState);
	return GetFlagValue(kState, szKey);
}
