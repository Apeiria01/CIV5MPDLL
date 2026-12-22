#include "CvGameCoreDLLPCH.h"
#include "CvUnitActions.h"
#include "CvUnit.h"
#include "CvPlayer.h"
#include "CvCity.h"
#include "CvPlot.h"
#include "CvMap.h"
#include "CvGlobals.h"
#include "CvGame.h"
#include "CvTeam.h"
#include "CvGameCoreUtils.h"

#include <climits>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{
	struct ActionDef
	{
		std::string sType;
		std::string sActionType;
		std::string sNameKey;
		std::string sTitleKey;
		std::string sToolTipKey;
		std::string sIconAtlas;
		int iPortraitIndex;
		int iRequiredPromotion;
		int iRequiredPolicy;
		int iRange;
		bool bRequireCityPlot;
		bool bRequireFriendlyTerritory;
		bool bRequireFullMoves;
		bool bSetMovesZero;
		bool bAIUse;
		int iAIWeight;
		bool bAIRequiresWar;

		ActionDef()
			: iPortraitIndex(0)
			, iRequiredPromotion(-1)
			, iRequiredPolicy(-1)
			, iRange(0)
			, bRequireCityPlot(false)
			, bRequireFriendlyTerritory(false)
			, bRequireFullMoves(false)
			, bSetMovesZero(false)
			, bAIUse(false)
			, iAIWeight(0)
			, bAIRequiresWar(false)
		{
		}
	};

	struct Cache
	{
		bool bLoaded;
		std::vector<ActionDef> vActions;
		std::map<std::string, int> mActionByType;

		Cache() : bLoaded(false) {}
	};

	Cache g_cache;

	static std::string GetTextOrEmpty(Database::Results& kResults, const char* szColumn)
	{
		const char* szText = kResults.GetText(szColumn);
		return szText ? std::string(szText) : std::string();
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
		Database::Results kActions;
		if (pDB->SelectAll(kActions, "UnitActions"))
		{
			while (kActions.Step())
			{
				ActionDef kDef;
				kDef.sType = GetTextOrEmpty(kActions, "Type");
				kDef.sActionType = GetTextOrEmpty(kActions, "ActionType");
				kDef.sNameKey = GetTextOrEmpty(kActions, "NameKey");
				kDef.sTitleKey = GetTextOrEmpty(kActions, "TitleKey");
				kDef.sToolTipKey = GetTextOrEmpty(kActions, "ToolTipKey");
				kDef.sIconAtlas = GetTextOrEmpty(kActions, "IconAtlas");
				kDef.iPortraitIndex = kActions.GetInt("PortraitIndex");
				kDef.iRequiredPromotion = ToInfoType(GetTextOrEmpty(kActions, "RequiredPromotionType"));
				kDef.iRequiredPolicy = ToInfoType(GetTextOrEmpty(kActions, "RequiredPolicyType"));
				kDef.iRange = kActions.GetInt("Range");
				kDef.bRequireCityPlot = kActions.GetInt("RequireCityPlot") != 0;
				kDef.bRequireFriendlyTerritory = kActions.GetInt("RequireFriendlyTerritory") != 0;
				kDef.bRequireFullMoves = kActions.GetInt("RequireFullMoves") != 0;
				kDef.bSetMovesZero = kActions.GetInt("SetMovesZero") != 0;
				kDef.bAIUse = kActions.GetInt("AIUse") != 0;
				kDef.iAIWeight = kActions.GetInt("AIWeight");
				kDef.bAIRequiresWar = kActions.GetInt("AIRequiresWar") != 0;
				if (!kDef.sType.empty())
				{
					g_cache.mActionByType[kDef.sType] = (int)g_cache.vActions.size();
					g_cache.vActions.push_back(kDef);
				}
			}
		}
		g_cache.bLoaded = true;
	}

	static const ActionDef* FindAction(const char* szType)
	{
		if (!szType)
		{
			return nullptr;
		}
		EnsureCache();
		std::map<std::string, int>::const_iterator it = g_cache.mActionByType.find(szType);
		return it == g_cache.mActionByType.end() ? nullptr : &g_cache.vActions[it->second];
	}

	static bool FindNearestEnemyCity(CvPlayer& kPlayer, int iFromX, int iFromY, CvPlot*& pTarget, int& iDistance)
	{
		pTarget = nullptr;
		iDistance = INT_MAX;
		for (int i = 0; i < MAX_PLAYERS; ++i)
		{
			if (i == (int)kPlayer.GetID())
			{
				continue;
			}
			CvPlayer& kOther = GET_PLAYER((PlayerTypes)i);
			if (!kOther.isAlive() || !kPlayer.IsAtWarWith((PlayerTypes)i))
			{
				continue;
			}
			int iLoop;
			for (CvCity* pCity = kOther.firstCity(&iLoop); pCity != NULL; pCity = kOther.nextCity(&iLoop))
			{
				const int iDist = plotDistance(iFromX, iFromY, pCity->getX(), pCity->getY());
				if (iDist < iDistance)
				{
					iDistance = iDist;
					pTarget = pCity->plot();
				}
			}
		}
		return pTarget != nullptr;
	}
}

void UnitActions::ResetCache()
{
	g_cache = Cache();
}

bool UnitActions::IsAvailable(CvUnit& kUnit, const char* szType)
{
	const ActionDef* pDef = FindAction(szType);
	if (!pDef || kUnit.IsDead())
	{
		return false;
	}
	if (pDef->iRequiredPromotion >= 0
		&& !kUnit.isHasPromotion((PromotionTypes)pDef->iRequiredPromotion))
	{
		return false;
	}
	CvPlayer& kPlayer = GET_PLAYER(kUnit.getOwner());
	if (pDef->iRequiredPolicy >= 0
		&& !kPlayer.HasPolicy((PolicyTypes)pDef->iRequiredPolicy))
	{
		return false;
	}
	if (!kUnit.canMove())
	{
		return false;
	}
	return true;
}

bool UnitActions::CanDo(CvUnit& kUnit, const char* szType)
{
	const ActionDef* pDef = FindAction(szType);
	if (!pDef || !IsAvailable(kUnit, szType))
	{
		return false;
	}
	CvPlot* pPlot = kUnit.plot();
	if (!pPlot)
	{
		return false;
	}
	if (pDef->bRequireCityPlot && !pPlot->isCity())
	{
		return false;
	}
	if (pDef->bRequireFriendlyTerritory && pPlot->getOwner() != kUnit.getOwner())
	{
		return false;
	}
	if (pDef->bRequireFullMoves && kUnit.getMoves() < kUnit.maxMoves())
	{
		return false;
	}
	return true;
}

bool UnitActions::IsTargetValid(CvUnit& kUnit, const char* szType, int iX, int iY)
{
	const ActionDef* pDef = FindAction(szType);
	if (!pDef || !CanDo(kUnit, szType))
	{
		return false;
	}
	if (pDef->sActionType != "TELEPORT")
	{
		return false;
	}
	CvPlot* pTarget = GC.getMap().plot(iX, iY);
	if (!pTarget)
	{
		return false;
	}
	if (pTarget->isCity() || pTarget->getNumUnits() > 0)
	{
		return false;
	}
	if (pTarget->isWater() || pTarget->isImpassable())
	{
		return false;
	}
	const int iDist = plotDistance(kUnit.getX(), kUnit.getY(), iX, iY);
	if (iDist <= 0 || iDist > pDef->iRange)
	{
		return false;
	}
	return true;
}

std::vector<std::pair<int, int>> UnitActions::GetTargets(CvUnit& kUnit, const char* szType)
{
	std::vector<std::pair<int, int>> vOut;
	const ActionDef* pDef = FindAction(szType);
	if (!pDef || !CanDo(kUnit, szType))
	{
		return vOut;
	}
	const int iRange = pDef->iRange;
	const int iX = kUnit.getX();
	const int iY = kUnit.getY();
	for (int iDX = -iRange; iDX <= iRange; ++iDX)
	{
		for (int iDY = -iRange; iDY <= iRange; ++iDY)
		{
			const int iTX = iX + iDX;
			const int iTY = iY + iDY;
			if (IsTargetValid(kUnit, szType, iTX, iTY))
			{
				CvPlot* pTarget = GC.getMap().plot(iTX, iTY);
				if (pTarget)
				{
					vOut.push_back(std::make_pair(pTarget->getX(), pTarget->getY()));
				}
			}
		}
	}
	return vOut;
}

bool UnitActions::Do(CvUnit& kUnit, const char* szType, int iX, int iY)
{
	const ActionDef* pDef = FindAction(szType);
	if (!pDef || !IsTargetValid(kUnit, szType, iX, iY))
	{
		return false;
	}
	if (pDef->sActionType == "TELEPORT")
	{
		kUnit.setXY(iX, iY);
		if (pDef->bSetMovesZero)
		{
			kUnit.setMoves(0);
		}
		return true;
	}
	return false;
}

void UnitActions::OnPlayerTurn(CvPlayer& kPlayer)
{
	if (!kPlayer.isAlive() || kPlayer.isHuman() || kPlayer.isMinorCiv() || kPlayer.isBarbarian())
	{
		return;
	}
	EnsureCache();
	if (g_cache.vActions.empty())
	{
		return;
	}
	int iUnitLoop;
	for (CvUnit* pUnit = kPlayer.firstUnit(&iUnitLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iUnitLoop))
	{
		if (pUnit->IsDead())
		{
			continue;
		}
		for (size_t i = 0; i < g_cache.vActions.size(); ++i)
		{
			const ActionDef& kDef = g_cache.vActions[i];
			if (!kDef.bAIUse || kDef.iAIWeight <= 0 || kDef.sActionType != "TELEPORT")
			{
				continue;
			}
			if (kDef.bAIRequiresWar && !kPlayer.IsAtWar())
			{
				continue;
			}
			if (!CanDo(*pUnit, kDef.sType.c_str()))
			{
				continue;
			}
			CvPlot* pEnemyCity = nullptr;
			int iCurrentDist = INT_MAX;
			if (!FindNearestEnemyCity(kPlayer, pUnit->getX(), pUnit->getY(), pEnemyCity, iCurrentDist)
				|| !pEnemyCity)
			{
				continue;
			}
			const std::vector<std::pair<int, int>> vTargets = GetTargets(*pUnit, kDef.sType.c_str());
			int iBestDist = iCurrentDist;
			int iBestX = -1;
			int iBestY = -1;
			for (size_t t = 0; t < vTargets.size(); ++t)
			{
				const int iDist = plotDistance(vTargets[t].first, vTargets[t].second,
					pEnemyCity->getX(), pEnemyCity->getY());
				if (iDist < iBestDist)
				{
					iBestDist = iDist;
					iBestX = vTargets[t].first;
					iBestY = vTargets[t].second;
				}
			}
			if (iBestX >= 0 && iBestY >= 0)
			{
				Do(*pUnit, kDef.sType.c_str(), iBestX, iBestY);
			}
		}
	}
}
