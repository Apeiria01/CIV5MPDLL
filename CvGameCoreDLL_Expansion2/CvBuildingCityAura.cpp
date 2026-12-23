#include "CvGameCoreDLLPCH.h"
#include "CvBuildingCityAura.h"
#include "CvPlayer.h"
#include "CvPlayerAI.h"
#include "CvGlobals.h"
#include "CvInfos.h"
#include "CvMinorCivAI.h"
#include "CvCity.h"
#include "CvUnit.h"
#include "CvGameCoreUtils.h"
#include "CvTreasury.h"
#include "CvTechClasses.h"
#include "CvTeam.h"
#include "CvBuildingClasses.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
	const char* kTargetCityState = "CITY_STATE";
	const char* kTargetPuppet = "PUPPET";
	const char* kKindUpkeep = "UPKEEP";
	const char* kKindDefense = "DEFENSE";

	struct SourceRow
	{
		int iBuilding;
		bool bExcludePuppet;
		bool bDisallowCapital;
		bool bDisallowPuppet;
		bool bRequireCityStateCapitalInRange;
		bool bRemoveOnCapture;
		int iCivType;
	};

	struct ClaimRule
	{
		std::string sTargetKind;
		std::string sRequiredRelationTier;
		std::string sRelationTierSet;
		int iMaxClaimsPerSource;
	};

	struct ClaimCap
	{
		std::string sTargetKind;
		int iMinPop;
		int iMaxPop;
		int iMaxClaims;
	};

	struct YieldRule
	{
		std::string sTargetKind;
		YieldTypes eYield;
		std::string sApplyTo;
		int iBaseAmount;
		std::string sScaleType;
		bool bUseLog;
		bool bEraScale;
	};

	struct ModifierRule
	{
		std::string sKind;
		std::string sTargetKind;
		int iBaseAmount;
		int iPerClaim;
		int iPerClaimRank;
		int iPerEra;
		int iPerClaimEra;
		int iGarrisonBase;
		int iGarrisonPerEra;
		int iDefensePerLevel;
	};

	struct TooltipLine
	{
		std::string sKind;
		std::string sTextKey;
		int iSortOrder;
	};

	struct AuraRow
	{
		std::string sType;
		int iBaseRange;
		std::vector<SourceRow> vSources;
		std::vector<int> vPolicyTypes;
		std::vector<int> vPolicyChanges;
		std::vector<ClaimRule> vClaimRules;
		std::vector<ClaimCap> vClaimCaps;
		std::vector<YieldRule> vYields;
		std::vector<ModifierRule> vSourceModifiers;
		std::vector<ModifierRule> vTargetModifiers;
		std::vector<TooltipLine> vTooltipLines;
	};

	struct RelationRow
	{
		std::string sTier;
		int iMinInfluence;
		int iMaxInfluence;
		int iPriority;
	};

	struct Cache
	{
		bool bLoaded;
		std::vector<AuraRow> vAuras;
		std::map<std::string, int> mAuraByType;
		std::map<std::string, std::vector<RelationRow>> mTiers;

		Cache() : bLoaded(false) {}
	};

	Cache g_cache;
	std::map<std::pair<int, std::string>, std::set<long long>> g_lastDefenseTargets;

	static std::string GetTextOrEmpty(Database::Results& kResults, const char* szColumn)
	{
		const char* szText = kResults.GetText(szColumn);
		return szText ? std::string(szText) : std::string();
	}

	static std::string ToLowerCopy(const std::string& sValue)
	{
		std::string sOut(sValue);
		for (size_t i = 0; i < sOut.size(); ++i)
		{
			sOut[i] = (char)std::tolower((unsigned char)sOut[i]);
		}
		return sOut;
	}

	static bool EqualsIgnoreCase(const std::string& sLeft, const std::string& sRight)
	{
		return ToLowerCopy(sLeft) == ToLowerCopy(sRight);
	}

	static bool IsMajorProvider(const CvPlayer& kPlayer)
	{
		return kPlayer.isAlive() && !kPlayer.isMinorCiv() && !kPlayer.isBarbarian()
			&& (int)kPlayer.GetID() < MAX_MAJOR_CIVS;
	}

	static int FindAuraIndex(const std::string& sType)
	{
		std::map<std::string, int>::const_iterator it = g_cache.mAuraByType.find(sType);
		return it == g_cache.mAuraByType.end() ? -1 : it->second;
	}

	static void LoadCacheInternal()
	{
		g_cache = Cache();
		Database::Connection* pDB = GC.GetGameDatabase();
		if (!pDB)
		{
			return;
		}

		Database::Results kAuras;
		if (pDB->SelectAll(kAuras, "Building_CityAuras"))
		{
			while (kAuras.Step())
			{
				AuraRow kRow;
				kRow.iBaseRange = 0;
				kRow.sType = GetTextOrEmpty(kAuras, "Type");
				kRow.iBaseRange = kAuras.GetInt("BaseRange");
				if (!kRow.sType.empty())
				{
					g_cache.mAuraByType[kRow.sType] = (int)g_cache.vAuras.size();
					g_cache.vAuras.push_back(kRow);
				}
			}
		}

		Database::Results kSources;
		if (pDB->SelectAll(kSources, "Building_CityAuraSource"))
		{
			while (kSources.Step())
			{
				const std::string sAura = GetTextOrEmpty(kSources, "AuraType");
				const std::string sBuilding = GetTextOrEmpty(kSources, "BuildingType");
				const int iAura = FindAuraIndex(sAura);
				const int iBuilding = GC.getInfoTypeForString(sBuilding.c_str(), true);
				if (iAura < 0 || iBuilding < 0)
				{
					continue;
				}
				SourceRow kRow;
				kRow.iBuilding = iBuilding;
				kRow.bExcludePuppet = kSources.GetInt("ExcludePuppetSource") != 0;
				kRow.bDisallowCapital = kSources.GetInt("DisallowCapital") != 0;
				kRow.bDisallowPuppet = kSources.GetInt("DisallowPuppet") != 0;
				kRow.bRequireCityStateCapitalInRange = kSources.GetInt("RequireCityStateCapitalInRange") != 0;
				kRow.bRemoveOnCapture = kSources.GetInt("RemoveOnCapture") != 0;
				const std::string sCiv = GetTextOrEmpty(kSources, "CivType");
				kRow.iCivType = sCiv.empty() ? -1 : GC.getInfoTypeForString(sCiv.c_str(), true);
				g_cache.vAuras[iAura].vSources.push_back(kRow);
			}
		}

		Database::Results kPolicyRows;
		if (pDB->SelectAll(kPolicyRows, "Policy_BuildingCityAuraRange"))
		{
			while (kPolicyRows.Step())
			{
				const std::string sAura = GetTextOrEmpty(kPolicyRows, "AuraType");
				const int iAura = FindAuraIndex(sAura);
				const std::string sPolicy = GetTextOrEmpty(kPolicyRows, "PolicyType");
				const int iPolicy = GC.getInfoTypeForString(sPolicy.c_str(), true);
				if (iAura < 0 || iPolicy < 0)
				{
					continue;
				}
				g_cache.vAuras[iAura].vPolicyTypes.push_back(iPolicy);
				g_cache.vAuras[iAura].vPolicyChanges.push_back(kPolicyRows.GetInt("RangeChange"));
			}
		}

		Database::Results kClaimRules;
		if (pDB->SelectAll(kClaimRules, "BuildingCityAura_ClaimRules"))
		{
			while (kClaimRules.Step())
			{
				const int iAura = FindAuraIndex(GetTextOrEmpty(kClaimRules, "AuraType"));
				if (iAura < 0)
				{
					continue;
				}
				ClaimRule kRow;
				kRow.sTargetKind = GetTextOrEmpty(kClaimRules, "TargetKind");
				kRow.sRequiredRelationTier = GetTextOrEmpty(kClaimRules, "RequiredRelationTier");
				kRow.sRelationTierSet = GetTextOrEmpty(kClaimRules, "RelationTierSet");
				kRow.iMaxClaimsPerSource = kClaimRules.GetInt("MaxClaimsPerSource");
				if (!kRow.sTargetKind.empty())
				{
					g_cache.vAuras[iAura].vClaimRules.push_back(kRow);
				}
			}
		}

		Database::Results kClaimCaps;
		if (pDB->SelectAll(kClaimCaps, "BuildingCityAura_ClaimCaps"))
		{
			while (kClaimCaps.Step())
			{
				const int iAura = FindAuraIndex(GetTextOrEmpty(kClaimCaps, "AuraType"));
				if (iAura < 0)
				{
					continue;
				}
				ClaimCap kRow;
				kRow.sTargetKind = GetTextOrEmpty(kClaimCaps, "TargetKind");
				kRow.iMinPop = kClaimCaps.GetInt("MinPop");
				kRow.iMaxPop = kClaimCaps.GetInt("MaxPop");
				kRow.iMaxClaims = kClaimCaps.GetInt("MaxClaims");
				if (!kRow.sTargetKind.empty())
				{
					g_cache.vAuras[iAura].vClaimCaps.push_back(kRow);
				}
			}
		}

		Database::Results kYields;
		if (pDB->SelectAll(kYields, "BuildingCityAura_Yields"))
		{
			while (kYields.Step())
			{
				const int iAura = FindAuraIndex(GetTextOrEmpty(kYields, "AuraType"));
				if (iAura < 0)
				{
					continue;
				}
				const std::string sYield = GetTextOrEmpty(kYields, "YieldType");
				const int iYield = GC.getInfoTypeForString(sYield.c_str(), true);
				if (iYield < 0)
				{
					continue;
				}
				YieldRule kRow;
				kRow.sTargetKind = GetTextOrEmpty(kYields, "TargetKind");
				kRow.eYield = (YieldTypes)iYield;
				kRow.sApplyTo = GetTextOrEmpty(kYields, "ApplyTo");
				kRow.iBaseAmount = kYields.GetInt("BaseAmount");
				kRow.sScaleType = GetTextOrEmpty(kYields, "ScaleType");
				kRow.bUseLog = kYields.GetInt("UseLog") != 0;
				kRow.bEraScale = kYields.GetInt("EraScale") != 0;
				if (!kRow.sTargetKind.empty())
				{
					g_cache.vAuras[iAura].vYields.push_back(kRow);
				}
			}
		}

		Database::Results kSourceModifiers;
		if (pDB->SelectAll(kSourceModifiers, "BuildingCityAura_SourceModifiers"))
		{
			while (kSourceModifiers.Step())
			{
				const int iAura = FindAuraIndex(GetTextOrEmpty(kSourceModifiers, "AuraType"));
				if (iAura < 0)
				{
					continue;
				}
				ModifierRule kRow;
				kRow.sKind = GetTextOrEmpty(kSourceModifiers, "Kind");
				kRow.sTargetKind = GetTextOrEmpty(kSourceModifiers, "TargetKind");
				kRow.iBaseAmount = kSourceModifiers.GetInt("BaseAmount");
				kRow.iPerClaim = kSourceModifiers.GetInt("PerClaim");
				kRow.iPerClaimRank = kSourceModifiers.GetInt("PerClaimRank");
				kRow.iPerEra = kSourceModifiers.GetInt("PerEra");
				kRow.iPerClaimEra = kSourceModifiers.GetInt("PerClaimEra");
				kRow.iGarrisonBase = 0;
				kRow.iGarrisonPerEra = 0;
				kRow.iDefensePerLevel = 0;
				if (!kRow.sKind.empty())
				{
					g_cache.vAuras[iAura].vSourceModifiers.push_back(kRow);
				}
			}
		}

		Database::Results kTargetModifiers;
		if (pDB->SelectAll(kTargetModifiers, "BuildingCityAura_TargetModifiers"))
		{
			while (kTargetModifiers.Step())
			{
				const int iAura = FindAuraIndex(GetTextOrEmpty(kTargetModifiers, "AuraType"));
				if (iAura < 0)
				{
					continue;
				}
				ModifierRule kRow;
				kRow.sKind = GetTextOrEmpty(kTargetModifiers, "Kind");
				kRow.sTargetKind = GetTextOrEmpty(kTargetModifiers, "TargetKind");
				kRow.iBaseAmount = kTargetModifiers.GetInt("BaseAmount");
				kRow.iPerClaim = kTargetModifiers.GetInt("PerClaim");
				kRow.iPerClaimRank = 0;
				kRow.iPerEra = kTargetModifiers.GetInt("PerEra");
				kRow.iPerClaimEra = 0;
				kRow.iGarrisonBase = kTargetModifiers.GetInt("GarrisonBase");
				kRow.iGarrisonPerEra = kTargetModifiers.GetInt("GarrisonPerEra");
				kRow.iDefensePerLevel = kTargetModifiers.GetInt("DefensePerLevel");
				if (!kRow.sKind.empty())
				{
					g_cache.vAuras[iAura].vTargetModifiers.push_back(kRow);
				}
			}
		}

		Database::Results kTooltipLines;
		if (pDB->SelectAll(kTooltipLines, "BuildingCityAura_TooltipLines"))
		{
			while (kTooltipLines.Step())
			{
				const int iAura = FindAuraIndex(GetTextOrEmpty(kTooltipLines, "AuraType"));
				if (iAura < 0)
				{
					continue;
				}
				TooltipLine kRow;
				kRow.sKind = GetTextOrEmpty(kTooltipLines, "Kind");
				kRow.sTextKey = GetTextOrEmpty(kTooltipLines, "TextKey");
				kRow.iSortOrder = kTooltipLines.GetInt("SortOrder");
				if (!kRow.sKind.empty() && !kRow.sTextKey.empty())
				{
					g_cache.vAuras[iAura].vTooltipLines.push_back(kRow);
				}
			}
		}
		for (size_t i = 0; i < g_cache.vAuras.size(); ++i)
		{
			std::vector<TooltipLine>& vLines = g_cache.vAuras[i].vTooltipLines;
			std::sort(vLines.begin(), vLines.end(), [](const TooltipLine& a, const TooltipLine& b)
			{
				return a.iSortOrder < b.iSortOrder;
			});
		}

		Database::Results kTiers;
		if (pDB->SelectAll(kTiers, "CityStateRelationTiers"))
		{
			while (kTiers.Step())
			{
				RelationRow kRow;
				kRow.sTier = GetTextOrEmpty(kTiers, "Tier");
				kRow.iMinInfluence = kTiers.GetInt("MinInfluence");
				kRow.iMaxInfluence = kTiers.GetInt("MaxInfluence");
				kRow.iPriority = kTiers.GetInt("Priority");
				if (!kRow.sTier.empty())
				{
					g_cache.mTiers[GetTextOrEmpty(kTiers, "TierSet")].push_back(kRow);
				}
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

	static const AuraRow* FindAura(const char* szType)
	{
		if (!szType)
		{
			return nullptr;
		}
		EnsureCache();
		const int iIndex = FindAuraIndex(szType);
		return iIndex < 0 ? nullptr : &g_cache.vAuras[iIndex];
	}

	static const ClaimRule* FindClaimRule(const AuraRow& kAura, const char* szTargetKind)
	{
		for (size_t i = 0; i < kAura.vClaimRules.size(); ++i)
		{
			if (EqualsIgnoreCase(kAura.vClaimRules[i].sTargetKind, szTargetKind))
			{
				return &kAura.vClaimRules[i];
			}
		}
		return nullptr;
	}

	static int GetClaimCapForPop(const AuraRow& kAura, const char* szTargetKind, int iPop)
	{
		for (size_t i = 0; i < kAura.vClaimCaps.size(); ++i)
		{
			const ClaimCap& kRow = kAura.vClaimCaps[i];
			if (EqualsIgnoreCase(kRow.sTargetKind, szTargetKind) && iPop >= kRow.iMinPop && iPop <= kRow.iMaxPop)
			{
				return kRow.iMaxClaims;
			}
		}
		return 1;
	}

	static int ComputeRange(const CvPlayer& kPlayer, const AuraRow& kAura)
	{
		int iRange = kAura.iBaseRange;
		for (size_t i = 0; i < kAura.vPolicyTypes.size(); ++i)
		{
			if (kPlayer.HasPolicy((PolicyTypes)kAura.vPolicyTypes[i]))
			{
				iRange += kAura.vPolicyChanges[i];
			}
		}
		return iRange;
	}

	struct SourceCity
	{
		int iCityID;
		int iX;
		int iY;
	};

	static std::vector<SourceCity> GetSourceCities(const CvPlayer& kPlayer, const AuraRow& kAura)
	{
		std::vector<SourceCity> vOut;
		std::map<int, bool> kSeen;
		int iLoop = 0;
		for (const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if (!pCity)
			{
				continue;
			}
			bool bSource = false;
			for (size_t i = 0; i < kAura.vSources.size(); ++i)
			{
				const SourceRow& kSource = kAura.vSources[i];
				if (kSource.bExcludePuppet && pCity->IsPuppet())
				{
					continue;
				}
				if (pCity->HasBuilding((BuildingTypes)kSource.iBuilding))
				{
					bSource = true;
					break;
				}
			}
			if (!bSource)
			{
				continue;
			}
			const int iCityID = pCity->GetID();
			if (kSeen.find(iCityID) != kSeen.end())
			{
				continue;
			}
			kSeen[iCityID] = true;
			SourceCity kCity;
			kCity.iCityID = iCityID;
			kCity.iX = pCity->getX();
			kCity.iY = pCity->getY();
			vOut.push_back(kCity);
		}
		return vOut;
	}

	struct Candidate
	{
		SourceCity kSource;
		int iDist;
	};

	static void AppendTargetClaims(const AuraRow& kAura, const ClaimRule& kRule,
		const std::vector<SourceCity>& vSources, int iRange, const char* szTargetKind,
		int iTargetPlayer, int iTargetCity, int iTargetX, int iTargetY, int iPop, int iUnits,
		std::map<int, int>& kSourceUse, BuildingCityAura::ClaimSet& kOut)
	{
		std::vector<Candidate> vCandidates;
		for (size_t i = 0; i < vSources.size(); ++i)
		{
			const int iDist = plotDistance(vSources[i].iX, vSources[i].iY, iTargetX, iTargetY);
			if (iDist <= iRange)
			{
				Candidate kCandidate;
				kCandidate.kSource = vSources[i];
				kCandidate.iDist = iDist;
				vCandidates.push_back(kCandidate);
			}
		}

		std::sort(vCandidates.begin(), vCandidates.end(), [](const Candidate& a, const Candidate& b)
		{
			if (a.iDist != b.iDist)
			{
				return a.iDist < b.iDist;
			}
			return a.kSource.iCityID < b.kSource.iCityID;
		});

		int iCap = GetClaimCapForPop(kAura, szTargetKind, iPop);
		if (iCap < 1)
		{
			iCap = 1;
		}
		if (vCandidates.empty())
		{
			return;
		}

		std::vector<BuildingCityAura::Claim> vLocal;
		for (int i = 0; i < (int)vCandidates.size() && (int)vLocal.size() < iCap; ++i)
		{
			const Candidate& kCandidate = vCandidates[i];
			const int iSourceCity = kCandidate.kSource.iCityID;
			if (kRule.iMaxClaimsPerSource > 0 && kSourceUse[iSourceCity] >= kRule.iMaxClaimsPerSource)
			{
				continue;
			}
			kSourceUse[iSourceCity] += 1;

			BuildingCityAura::Claim kClaim;
			kClaim.sTargetKind = szTargetKind;
			kClaim.iSourceCity = iSourceCity;
			kClaim.iSourceX = kCandidate.kSource.iX;
			kClaim.iSourceY = kCandidate.kSource.iY;
			kClaim.iTargetPlayer = iTargetPlayer;
			kClaim.iTargetCity = iTargetCity;
			kClaim.iMinor = EqualsIgnoreCase(szTargetKind, kTargetCityState) ? iTargetPlayer : -1;
			kClaim.iDist = kCandidate.iDist;
			kClaim.iRank = (int)vLocal.size() + 1;
			kClaim.iCount = 0;
			kClaim.iCap = iCap;
			kClaim.iPop = iPop;
			kClaim.iUnits = iUnits;
			vLocal.push_back(kClaim);
		}

		const int iActualCount = (int)vLocal.size();
		std::vector<int> vCandidateSources;
		for (int i = 0; i < iActualCount; ++i)
		{
			vCandidateSources.push_back(vLocal[i].iSourceCity);
		}
		for (size_t i = 0; i < vLocal.size(); ++i)
		{
			vLocal[i].iCount = iActualCount;
			vLocal[i].vCandidateSources = vCandidateSources;
			kOut.vClaims.push_back(vLocal[i]);
		}
	}

	static BuildingCityAura::ClaimSet ComputeClaims(const CvPlayer& kPlayer, const AuraRow& kAura)
	{
		BuildingCityAura::ClaimSet kOut;
		if (!IsMajorProvider(kPlayer))
		{
			return kOut;
		}
		const std::vector<SourceCity> vSources = GetSourceCities(kPlayer, kAura);
		if (vSources.empty())
		{
			return kOut;
		}
		const int iRange = ComputeRange(kPlayer, kAura);
		if (iRange <= 0)
		{
			return kOut;
		}

		const ClaimRule* pCityStateRule = FindClaimRule(kAura, kTargetCityState);
		if (pCityStateRule)
		{
			std::map<int, int> kSourceUse;
			const std::string sTierSet = pCityStateRule->sRelationTierSet.empty()
				? kAura.sType : pCityStateRule->sRelationTierSet;
			for (int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_PLAYERS - 1; ++iMinor)
			{
				CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
				if (!kMinor.isAlive() || !kMinor.isMinorCiv())
				{
					continue;
				}
				if (!pCityStateRule->sRequiredRelationTier.empty())
				{
					const char* szTier = BuildingCityAura::GetRelationTier(kPlayer, (PlayerTypes)iMinor, sTierSet.c_str());
					if (!szTier || !EqualsIgnoreCase(szTier, pCityStateRule->sRequiredRelationTier))
					{
						continue;
					}
				}
				CvCity* pCap = kMinor.getCapitalCity();
				if (!pCap)
				{
					continue;
				}
				AppendTargetClaims(kAura, *pCityStateRule, vSources, iRange, kTargetCityState,
					iMinor, pCap->GetID(), pCap->getX(), pCap->getY(), pCap->getPopulation(),
					kMinor.getNumUnits(), kSourceUse, kOut);
			}
		}

		const ClaimRule* pPuppetRule = FindClaimRule(kAura, kTargetPuppet);
		if (pPuppetRule)
		{
			std::map<int, int> kSourceUse;
			const int iPlayerID = (int)kPlayer.GetID();
			const int iUnits = kPlayer.getNumUnits();
			int iLoop = 0;
			for (const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
			{
				if (!pCity || !pCity->IsPuppet() || pCity->isCapital())
				{
					continue;
				}
				AppendTargetClaims(kAura, *pPuppetRule, vSources, iRange, kTargetPuppet,
					iPlayerID, pCity->GetID(), pCity->getX(), pCity->getY(), pCity->getPopulation(),
					iUnits, kSourceUse, kOut);
			}
		}

		return kOut;
	}

	static double ApplyScale(double fValue, const YieldRule& kRule)
	{
		if (kRule.bUseLog)
		{
			return ceil(log(fValue + 1.0));
		}
		return fValue;
	}

	static int CountClaimsForTarget(const BuildingCityAura::ClaimSet& kClaims, const char* szTargetKind,
		int iTargetPlayer, int iTargetCity)
	{
		int iCount = 0;
		for (size_t i = 0; i < kClaims.vClaims.size(); ++i)
		{
			const BuildingCityAura::Claim& kClaim = kClaims.vClaims[i];
			if (kClaim.iTargetPlayer == iTargetPlayer && kClaim.iTargetCity == iTargetCity
				&& EqualsIgnoreCase(kClaim.sTargetKind, szTargetKind))
			{
				++iCount;
			}
		}
		return iCount;
	}

	static bool HasUnitNearCity(const CvPlayer& kPlayer, int iX, int iY)
	{
		int iLoop = 0;
		for (const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			if (pUnit && plotDistance(iX, iY, pUnit->getX(), pUnit->getY()) <= 1)
			{
				return true;
			}
		}
		return false;
	}

	static void AddGuardForProvider(const CvPlayer& kProvider, const AuraRow& kAura,
		const CvCity& kTargetCity, int& iTotal, int& iBase, int& iExtra)
	{
		const BuildingCityAura::ClaimSet kClaims = ComputeClaims(kProvider, kAura);
		if (kClaims.vClaims.empty())
		{
			return;
		}

		const int iEra = (int)kProvider.GetCurrentEra();
		const int iTargetPlayer = (int)kTargetCity.getOwner();
		const int iTargetCityID = kTargetCity.GetID();

		for (size_t i = 0; i < kAura.vTargetModifiers.size(); ++i)
		{
			const ModifierRule& kRule = kAura.vTargetModifiers[i];
			if (!EqualsIgnoreCase(kRule.sKind, kKindDefense))
			{
				continue;
			}
			const int iCount = CountClaimsForTarget(kClaims, kRule.sTargetKind.c_str(), iTargetPlayer, iTargetCityID);
			if (iCount <= 0)
			{
				continue;
			}

			const int iBaseLevel = kRule.iBaseAmount + kRule.iPerClaim * iCount + kRule.iPerEra * iEra;
			int iAddBase = iBaseLevel * kRule.iDefensePerLevel;
			int iAddExtra = 0;
			if ((kRule.iGarrisonBase != 0 || kRule.iGarrisonPerEra != 0)
				&& HasUnitNearCity(kProvider, kTargetCity.getX(), kTargetCity.getY()))
			{
				iAddExtra = (kRule.iGarrisonBase + kRule.iGarrisonPerEra * iEra) * kRule.iDefensePerLevel;
			}

			iBase += iAddBase;
			iExtra += iAddExtra;
			iTotal += iAddBase + iAddExtra;
		}
	}

	static void AddGuardForAura(const CvPlayer& kProvider, const AuraRow& kAura,
		const CvCity& kTargetCity, int& iTotal, int& iBase, int& iExtra)
	{
		AddGuardForProvider(kProvider, kAura, kTargetCity, iTotal, iBase, iExtra);
	}
}

void BuildingCityAura::ResetCache()
{
	g_cache = Cache();
	g_lastDefenseTargets.clear();
}

int BuildingCityAura::GetRange(const CvPlayer& kPlayer, const char* szType)
{
	const AuraRow* pAura = FindAura(szType);
	if (!pAura)
	{
		return 0;
	}
	return ComputeRange(kPlayer, *pAura);
}

const char* BuildingCityAura::GetRelationTier(const CvPlayer& kMajor, PlayerTypes eMinor, const char* szTierSet)
{
	if (!szTierSet || !IsMajorProvider(kMajor) || eMinor < 0 || eMinor >= MAX_PLAYERS)
	{
		return "neutral";
	}
	CvPlayer& kMinor = GET_PLAYER(eMinor);
	if (!kMinor.isAlive() || !kMinor.isMinorCiv())
	{
		return "neutral";
	}
	CvMinorCivAI* pMinorAI = kMinor.GetMinorCivAI();
	if (!pMinorAI)
	{
		return "neutral";
	}
	if (pMinorAI->GetAlly() == kMajor.GetID())
	{
		return "ally";
	}

	EnsureCache();
	std::map<std::string, std::vector<RelationRow>>::const_iterator it = g_cache.mTiers.find(szTierSet);
	if (it == g_cache.mTiers.end())
	{
		return "neutral";
	}
	const int iScore = pMinorAI->GetEffectiveFriendshipWithMajor(kMajor.GetID());
	const RelationRow* pBest = nullptr;
	for (size_t i = 0; i < it->second.size(); ++i)
	{
		const RelationRow& kRow = it->second[i];
		if (iScore >= kRow.iMinInfluence && iScore <= kRow.iMaxInfluence
			&& (pBest == nullptr || kRow.iPriority > pBest->iPriority))
		{
			pBest = &kRow;
		}
	}
	return pBest ? pBest->sTier.c_str() : "neutral";
}

BuildingCityAura::ClaimSet BuildingCityAura::GetClaims(const CvPlayer& kPlayer, const char* szType)
{
	const AuraRow* pAura = FindAura(szType);
	if (!pAura)
	{
		return ClaimSet();
	}
	return ComputeClaims(kPlayer, *pAura);
}

BuildingCityAura::Yields BuildingCityAura::GetYields(const CvPlayer& kPlayer, const char* szType, int iCityID)
{
	Yields kOut;
	const AuraRow* pAura = FindAura(szType);
	if (!pAura)
	{
		return kOut;
	}
	const ClaimSet kClaims = ComputeClaims(kPlayer, *pAura);
	const int iEra = (int)kPlayer.GetCurrentEra();

	for (size_t i = 0; i < kClaims.vClaims.size(); ++i)
	{
		const Claim& kClaim = kClaims.vClaims[i];
		if (kClaim.iSourceCity != iCityID)
		{
			continue;
		}
		if (EqualsIgnoreCase(kClaim.sTargetKind, kTargetCityState))
		{
			++kOut.iCityStateClaims;
		}
		else if (EqualsIgnoreCase(kClaim.sTargetKind, kTargetPuppet))
		{
			++kOut.iPuppetClaims;
			kOut.iPuppetPop += kClaim.iPop;
		}
	}

	for (size_t i = 0; i < pAura->vYields.size(); ++i)
	{
		const YieldRule& kRule = pAura->vYields[i];
		std::vector<const Claim*> vMatch;
		for (size_t j = 0; j < kClaims.vClaims.size(); ++j)
		{
			const Claim& kClaim = kClaims.vClaims[j];
			if (kClaim.iSourceCity == iCityID && EqualsIgnoreCase(kClaim.sTargetKind, kRule.sTargetKind))
			{
				vMatch.push_back(&kClaim);
			}
		}
		if (vMatch.empty())
		{
			continue;
		}

		int iTotal = 0;
		if (EqualsIgnoreCase(kRule.sScaleType, "CLAIMED_POP"))
		{
			double fSum = 0.0;
			for (size_t j = 0; j < vMatch.size(); ++j)
			{
				fSum += vMatch[j]->iPop;
			}
			fSum = ApplyScale(fSum, kRule);
			iTotal = (int)floor((double)kRule.iBaseAmount * fSum + 0.5);
		}
		else
		{
			for (size_t j = 0; j < vMatch.size(); ++j)
			{
				double fValue = 1.0;
				if (EqualsIgnoreCase(kRule.sScaleType, "TARGET_POP"))
				{
					fValue = vMatch[j]->iPop;
				}
				else if (EqualsIgnoreCase(kRule.sScaleType, "TARGET_UNITS"))
				{
					fValue = vMatch[j]->iUnits;
				}
				fValue = ApplyScale(fValue, kRule);
				iTotal += (int)floor((double)kRule.iBaseAmount * fValue + 0.5);
			}
		}
		if (kRule.bEraScale)
		{
			iTotal *= (1 + iEra);
		}

		switch (kRule.eYield)
		{
		case YIELD_CULTURE:
			kOut.iCulture += iTotal;
			break;
		case YIELD_FOOD:
			kOut.iFood += iTotal;
			break;
		case YIELD_PRODUCTION:
			kOut.iProduction += iTotal;
			break;
		case YIELD_SCIENCE:
			kOut.iScience += iTotal;
			break;
		case YIELD_GOLD:
			kOut.iGold += iTotal;
			break;
		default:
			break;
		}
	}

	return kOut;
}

int BuildingCityAura::GetUpkeep(const CvPlayer& kPlayer, const char* szType)
{
	EnsureCache();
	int iTotal = 0;
	const int iEra = (int)kPlayer.GetCurrentEra();
	for (size_t iAura = 0; iAura < g_cache.vAuras.size(); ++iAura)
	{
		const AuraRow& kAura = g_cache.vAuras[iAura];
		if (szType && !EqualsIgnoreCase(kAura.sType, szType))
		{
			continue;
		}
		bool bHasUpkeepRule = false;
		for (size_t i = 0; i < kAura.vSourceModifiers.size(); ++i)
		{
			if (EqualsIgnoreCase(kAura.vSourceModifiers[i].sKind, kKindUpkeep))
			{
				bHasUpkeepRule = true;
				break;
			}
		}
		if (!bHasUpkeepRule)
		{
			continue;
		}
		const ClaimSet kClaims = ComputeClaims(kPlayer, kAura);
		if (kClaims.vClaims.empty())
		{
			continue;
		}
		for (size_t i = 0; i < kAura.vSourceModifiers.size(); ++i)
		{
			const ModifierRule& kRule = kAura.vSourceModifiers[i];
			if (!EqualsIgnoreCase(kRule.sKind, kKindUpkeep))
			{
				continue;
			}
			for (size_t j = 0; j < kClaims.vClaims.size(); ++j)
			{
				const Claim& kClaim = kClaims.vClaims[j];
				if (!EqualsIgnoreCase(kClaim.sTargetKind, kRule.sTargetKind))
				{
					continue;
				}
				iTotal += kRule.iBaseAmount + kRule.iPerClaim + kRule.iPerClaimRank * kClaim.iRank
					+ kRule.iPerEra * iEra + kRule.iPerClaimEra * iEra;
			}
		}
	}
	return iTotal;
}

int BuildingCityAura::GetCityUpkeep(const CvPlayer& kPlayer, const char* szType, int iCityID)
{
	EnsureCache();
	int iTotal = 0;
	const int iEra = (int)kPlayer.GetCurrentEra();
	for (size_t iAura = 0; iAura < g_cache.vAuras.size(); ++iAura)
	{
		const AuraRow& kAura = g_cache.vAuras[iAura];
		if (szType && !EqualsIgnoreCase(kAura.sType, szType))
		{
			continue;
		}
		bool bHasUpkeepRule = false;
		for (size_t i = 0; i < kAura.vSourceModifiers.size(); ++i)
		{
			if (EqualsIgnoreCase(kAura.vSourceModifiers[i].sKind, kKindUpkeep))
			{
				bHasUpkeepRule = true;
				break;
			}
		}
		if (!bHasUpkeepRule)
		{
			continue;
		}
		const ClaimSet kClaims = ComputeClaims(kPlayer, kAura);
		if (kClaims.vClaims.empty())
		{
			continue;
		}
		for (size_t i = 0; i < kAura.vSourceModifiers.size(); ++i)
		{
			const ModifierRule& kRule = kAura.vSourceModifiers[i];
			if (!EqualsIgnoreCase(kRule.sKind, kKindUpkeep))
			{
				continue;
			}
			for (size_t j = 0; j < kClaims.vClaims.size(); ++j)
			{
				const Claim& kClaim = kClaims.vClaims[j];
				if (kClaim.iSourceCity != iCityID || !EqualsIgnoreCase(kClaim.sTargetKind, kRule.sTargetKind))
				{
					continue;
				}
				iTotal += kRule.iBaseAmount + kRule.iPerClaim + kRule.iPerClaimRank * kClaim.iRank
					+ kRule.iPerEra * iEra + kRule.iPerClaimEra * iEra;
			}
		}
	}
	return iTotal;
}

std::vector<std::pair<std::string, int>> BuildingCityAura::GetBuildingExtraHelp(const CvPlayer& kPlayer, const char* szBuildingType, int iCityID)
{
	std::vector<std::pair<std::string, int>> vOut;
	if (!szBuildingType || !szBuildingType[0])
	{
		return vOut;
	}
	EnsureCache();
	const int iBuilding = GC.getInfoTypeForString(szBuildingType, true);
	if (iBuilding < 0)
	{
		return vOut;
	}
	for (size_t i = 0; i < g_cache.vAuras.size(); ++i)
	{
		const AuraRow& kAura = g_cache.vAuras[i];
		bool bSourced = false;
		for (size_t s = 0; s < kAura.vSources.size(); ++s)
		{
			if (kAura.vSources[s].iBuilding == iBuilding)
			{
				bSourced = true;
				break;
			}
		}
		if (!bSourced)
		{
			continue;
		}
		for (size_t t = 0; t < kAura.vTooltipLines.size(); ++t)
		{
			const TooltipLine& kLine = kAura.vTooltipLines[t];
			int iValue = 0;
			if (EqualsIgnoreCase(kLine.sKind, "UPKEEP"))
			{
				iValue = iCityID >= 0 ? GetCityUpkeep(kPlayer, kAura.sType.c_str(), iCityID)
					: GetUpkeep(kPlayer, kAura.sType.c_str());
			}
			else if (EqualsIgnoreCase(kLine.sKind, "CLAIMS"))
			{
				if (iCityID >= 0)
				{
					const ClaimSet kClaims = ComputeClaims(kPlayer, kAura);
					for (size_t c = 0; c < kClaims.vClaims.size(); ++c)
					{
						if (kClaims.vClaims[c].iSourceCity == iCityID)
						{
							++iValue;
						}
					}
				}
			}
			else
			{
				continue;
			}
			vOut.push_back(std::make_pair(kLine.sTextKey, iValue));
		}
	}
	return vOut;
}

int BuildingCityAura::GetDefenseForCity(const CvCity& kCity)
{
	EnsureCache();
	int iTotal = 0;
	for (size_t iAura = 0; iAura < g_cache.vAuras.size(); ++iAura)
	{
		const AuraRow& kAura = g_cache.vAuras[iAura];
		bool bHasDefenseRule = false;
		for (size_t i = 0; i < kAura.vTargetModifiers.size(); ++i)
		{
			if (EqualsIgnoreCase(kAura.vTargetModifiers[i].sKind, kKindDefense))
			{
				bHasDefenseRule = true;
				break;
			}
		}
		if (!bHasDefenseRule)
		{
			continue;
		}
		for (int iPlayer = 0; iPlayer < MAX_MAJOR_CIVS; ++iPlayer)
		{
			CvPlayer& kProvider = GET_PLAYER((PlayerTypes)iPlayer);
			if (!IsMajorProvider(kProvider))
			{
				continue;
			}
			int iBase = 0;
			int iExtra = 0;
			AddGuardForAura(kProvider, kAura, kCity, iTotal, iBase, iExtra);
		}
	}
	return iTotal;
}

int BuildingCityAura::GetGuardTotal(const CvPlayer& kPlayer, const char* szType, int iTargetOwner,
	int iTargetCityID, int* piBase, int* piExtra)
{
	if (piBase) *piBase = 0;
	if (piExtra) *piExtra = 0;
	const AuraRow* pAura = FindAura(szType);
	if (!pAura || iTargetOwner < 0 || iTargetOwner >= MAX_PLAYERS)
	{
		return 0;
	}
	CvPlayer& kOwner = GET_PLAYER((PlayerTypes)iTargetOwner);
	CvCity* pCity = kOwner.getCity(iTargetCityID);
	if (!pCity)
	{
		return 0;
	}
	int iTotal = 0;
	int iBase = 0;
	int iExtra = 0;
	AddGuardForProvider(kPlayer, *pAura, *pCity, iTotal, iBase, iExtra);
	if (piBase) *piBase = iBase / 100;
	if (piExtra) *piExtra = iExtra / 100;
	return iTotal / 100;
}

void BuildingCityAura::RefreshDefense(CvPlayer& kProvider, const char* szType)
{
	const AuraRow* pAura = FindAura(szType);
	if (!pAura)
	{
		return;
	}
	bool bHasDefenseRule = false;
	for (size_t i = 0; i < pAura->vTargetModifiers.size(); ++i)
	{
		if (EqualsIgnoreCase(pAura->vTargetModifiers[i].sKind, kKindDefense))
		{
			bHasDefenseRule = true;
			break;
		}
	}
	if (!bHasDefenseRule)
	{
		return;
	}
	const std::pair<int, std::string> kKey((int)kProvider.GetID(), pAura->sType);
	std::set<long long> sCurrent;
	const ClaimSet kClaims = ComputeClaims(kProvider, *pAura);
	for (size_t i = 0; i < kClaims.vClaims.size(); ++i)
	{
		const Claim& kClaim = kClaims.vClaims[i];
		const long long iKey = ((long long)kClaim.iTargetPlayer << 32)
			| (long long)(unsigned int)kClaim.iTargetCity;
		sCurrent.insert(iKey);
	}
	std::set<long long> sToUpdate = sCurrent;
	std::map<std::pair<int, std::string>, std::set<long long>>::const_iterator itOld = g_lastDefenseTargets.find(kKey);
	if (itOld != g_lastDefenseTargets.end())
	{
		sToUpdate.insert(itOld->second.begin(), itOld->second.end());
	}
	g_lastDefenseTargets[kKey] = sCurrent;

	for (std::set<long long>::const_iterator it = sToUpdate.begin(); it != sToUpdate.end(); ++it)
	{
		const int iOwner = (int)((*it) >> 32);
		const int iCityID = (int)((unsigned int)((*it) & 0xffffffffLL));
		if (iOwner < 0 || iOwner >= MAX_PLAYERS)
		{
			continue;
		}
		CvPlayer& kOwner = GET_PLAYER((PlayerTypes)iOwner);
		CvCity* pCity = kOwner.getCity(iCityID);
		if (pCity)
		{
			pCity->updateStrengthValue();
		}
	}
}

bool BuildingCityAura::GrantCityYields(CvPlayer& kPlayer, const char* szType, int iCityID)
{
	CvCity* pCity = kPlayer.getCity(iCityID);
	if (!pCity)
	{
		return false;
	}
	const Yields kYields = GetYields(kPlayer, szType, iCityID);
	if (kYields.iCulture == 0 && kYields.iFood == 0 && kYields.iProduction == 0
		&& kYields.iScience == 0 && kYields.iGold == 0)
	{
		return false;
	}

	if (kYields.iCulture != 0)
	{
		kPlayer.changeJONSCulture(kYields.iCulture);
	}
	if (kYields.iFood != 0)
	{
		pCity->changeFood(kYields.iFood);
	}
	if (kYields.iProduction != 0)
	{
		pCity->changeOverflowProduction(kYields.iProduction);
	}
	if (kYields.iGold != 0)
	{
		kPlayer.GetTreasury()->ChangeGold(kYields.iGold);
	}
	if (kYields.iScience > 0)
	{
		TechTypes eTech = kPlayer.GetPlayerTechs()->GetCurrentResearch();
		if (eTech != NO_TECH)
		{
			GET_TEAM(kPlayer.getTeam()).GetTeamTechs()->ChangeResearchProgress(eTech, kYields.iScience, kPlayer.GetID());
		}
	}

	GAMEEVENTINVOKE_HOOK(GAMEEVENT_BuildingCityAuraYieldsGranted,
		(int)kPlayer.GetID(), iCityID, kYields.iCulture, kYields.iFood, kYields.iProduction,
		kYields.iScience, kYields.iGold, kYields.iCityStateClaims, kYields.iPuppetClaims);
	return true;
}

bool BuildingCityAura::CanConstruct(const CvCity& kCity, BuildingTypes eBuilding)
{
	EnsureCache();
	const PlayerTypes eOwner = kCity.getOwner();
	CvPlayer& kOwner = GET_PLAYER(eOwner);

	for (size_t iAura = 0; iAura < g_cache.vAuras.size(); ++iAura)
	{
		const AuraRow& kAura = g_cache.vAuras[iAura];
		for (size_t iSource = 0; iSource < kAura.vSources.size(); ++iSource)
		{
			const SourceRow& kSource = kAura.vSources[iSource];
			if (kSource.iBuilding != (int)eBuilding)
			{
				continue;
			}
			if (kSource.bDisallowCapital && kCity.isCapital())
			{
				return false;
			}
			if (kSource.bDisallowPuppet && kCity.IsPuppet())
			{
				return false;
			}
			if (kSource.bRequireCityStateCapitalInRange)
			{
				bool bInRange = false;
				const int iRange = GetRange(kOwner, kAura.sType.c_str());
				for (int iMinor = MAX_MAJOR_CIVS; iMinor < MAX_PLAYERS; ++iMinor)
				{
					const CvPlayer& kMinor = GET_PLAYER((PlayerTypes)iMinor);
					if (!kMinor.isAlive() || !kMinor.isMinorCiv())
					{
						continue;
					}
					const CvCity* pCapital = kMinor.getCapitalCity();
					if (pCapital && plotDistance(kCity.getX(), kCity.getY(), pCapital->getX(), pCapital->getY()) <= iRange)
					{
						bInRange = true;
						break;
					}
				}
				if (!bInRange)
				{
					return false;
				}
			}
		}
	}
	return true;
}

static void RemoveAuraSourceBuildings(CvCity& kCity, bool bDisallowPuppet, bool bRemoveOnCapture)
{
	EnsureCache();
	for (size_t iAura = 0; iAura < g_cache.vAuras.size(); ++iAura)
	{
		const AuraRow& kAura = g_cache.vAuras[iAura];
		for (size_t iSource = 0; iSource < kAura.vSources.size(); ++iSource)
		{
			const SourceRow& kSource = kAura.vSources[iSource];
			if ((!bDisallowPuppet || !kSource.bDisallowPuppet)
				&& (!bRemoveOnCapture || !kSource.bRemoveOnCapture))
			{
				continue;
			}
			const BuildingTypes eBuilding = (BuildingTypes)kSource.iBuilding;
			if (kCity.GetCityBuildings()->GetNumRealBuilding(eBuilding) > 0)
			{
				kCity.GetCityBuildings()->SetNumRealBuilding(eBuilding, 0);
			}
		}
	}
}

void BuildingCityAura::OnCityAcquired(CvCity& kCity, PlayerTypes eOldOwner)
{
	if (eOldOwner == kCity.getOwner())
	{
		return;
	}
	RemoveAuraSourceBuildings(kCity, false, true);
	RefreshAllDefense(GET_PLAYER(kCity.getOwner()));
	if (eOldOwner != NO_PLAYER)
	{
		RefreshAllDefense(GET_PLAYER(eOldOwner));
	}
}

void BuildingCityAura::OnCityPuppetChanged(CvCity& kCity)
{
	if (kCity.IsPuppet())
	{
		RemoveAuraSourceBuildings(kCity, true, false);
		RefreshAllDefense(GET_PLAYER(kCity.getOwner()));
	}
}

void BuildingCityAura::OnCityCompletion(CvPlayer& kPlayer, int iCityID)
{
	EnsureCache();
	for (size_t iAura = 0; iAura < g_cache.vAuras.size(); ++iAura)
	{
		if (g_cache.vAuras[iAura].vYields.empty())
		{
			continue;
		}
		GrantCityYields(kPlayer, g_cache.vAuras[iAura].sType.c_str(), iCityID);
	}
	RefreshAllDefense(kPlayer);
}

void BuildingCityAura::RefreshAllDefense(CvPlayer& kProvider)
{
	if (!IsMajorProvider(kProvider))
	{
		return;
	}
	EnsureCache();
	for (size_t i = 0; i < g_cache.vAuras.size(); ++i)
	{
		RefreshDefense(kProvider, g_cache.vAuras[i].sType.c_str());
	}
}

void BuildingCityAura::OnPlayerTurn(CvPlayer& kPlayer)
{
	if (!kPlayer.isAlive())
	{
		return;
	}
	EnsureCache();
	const int iCiv = (int)kPlayer.getCivilizationType();
	for (size_t i = 0; i < g_cache.vAuras.size(); ++i)
	{
		const AuraRow& kAura = g_cache.vAuras[i];
		for (size_t s = 0; s < kAura.vSources.size(); ++s)
		{
			const SourceRow& kSource = kAura.vSources[s];
			const bool bCivMismatch = (kSource.iCivType >= 0 && iCiv != kSource.iCivType);
			if (!kSource.bDisallowPuppet && !bCivMismatch)
			{
				continue;
			}
			const BuildingTypes eBuilding = (BuildingTypes)kSource.iBuilding;
			int iLoop;
			for (CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
			{
				if (kSource.bDisallowPuppet && !pCity->IsPuppet() && !bCivMismatch)
				{
					continue;
				}
				CvCityBuildings* pBuildings = pCity->GetCityBuildings();
				if (pBuildings && pBuildings->GetNumBuilding(eBuilding) > 0)
				{
					pBuildings->SetNumRealBuilding(eBuilding, 0);
					pCity->updateStrengthValue();
				}
			}
		}
	}
	RefreshAllDefense(kPlayer);
}
