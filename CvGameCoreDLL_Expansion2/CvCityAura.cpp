#include "CvGameCoreDLLPCH.h"
#include "CvCityAura.h"
#include "CvPlayer.h"
#include "CvPlayerAI.h"
#include "CvGlobals.h"
#include "CvInfos.h"
#include "CvMinorCivAI.h"

#include <map>
#include <vector>
#include <string>

namespace
{
	struct AuraRow
	{
		std::string sType;
		int iBaseRange;
		std::vector<std::pair<PolicyTypes, int>> vPolicyChanges;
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

	static std::string GetTextOrEmpty(Database::Results& kResults, const char* szColumn)
	{
		const char* szText = kResults.GetText(szColumn);
		return szText ? std::string(szText) : std::string();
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
		if (pDB->SelectAll(kAuras, "CityAuraRanges"))
		{
			while (kAuras.Step())
			{
				AuraRow kRow;
				kRow.sType = GetTextOrEmpty(kAuras, "Type");
				kRow.iBaseRange = kAuras.GetInt("BaseRange");
				if (!kRow.sType.empty())
				{
					g_cache.mAuraByType[kRow.sType] = (int)g_cache.vAuras.size();
					g_cache.vAuras.push_back(kRow);
				}
			}
		}

		Database::Results kPolicyRows;
		if (pDB->SelectAll(kPolicyRows, "Policy_CityAuraRange"))
		{
			while (kPolicyRows.Step())
			{
				std::map<std::string, int>::const_iterator it = g_cache.mAuraByType.find(GetTextOrEmpty(kPolicyRows, "AuraType"));
				if (it == g_cache.mAuraByType.end())
				{
					continue;
				}
				const int iPolicy = GC.getInfoTypeForString(GetTextOrEmpty(kPolicyRows, "PolicyType").c_str(), true);
				if (iPolicy < 0)
				{
					continue;
				}
				g_cache.vAuras[it->second].vPolicyChanges.push_back(
					std::make_pair((PolicyTypes)iPolicy, kPolicyRows.GetInt("RangeChange")));
			}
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
		g_cache.bLoaded = true;
	}
}

void CityAura::ResetCache()
{
	g_cache = Cache();
}

int CityAura::GetRange(const CvPlayer& kPlayer, const char* szType)
{
	if (!szType)
	{
		return 0;
	}
	EnsureCache();
	std::map<std::string, int>::const_iterator it = g_cache.mAuraByType.find(szType);
	if (it == g_cache.mAuraByType.end())
	{
		return 0;
	}
	const AuraRow& kRow = g_cache.vAuras[it->second];
	int iRange = kRow.iBaseRange;
	for (size_t i = 0; i < kRow.vPolicyChanges.size(); ++i)
	{
		if (kPlayer.HasPolicy(kRow.vPolicyChanges[i].first))
		{
			iRange += kRow.vPolicyChanges[i].second;
		}
	}
	return iRange;
}

const char* CityAura::GetRelationTier(const CvPlayer& kMajor, PlayerTypes eMinor, const char* szTierSet)
{
	if (!szTierSet || eMinor < 0 || eMinor >= MAX_PLAYERS)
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
