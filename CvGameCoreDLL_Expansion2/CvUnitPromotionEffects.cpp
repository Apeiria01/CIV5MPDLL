#include "CvGameCoreDLLPCH.h"
#include "CvUnitPromotionEffects.h"
#include "CvUnit.h"
#include "CvPlayer.h"
#include "CvCity.h"
#include "CvPlot.h"
#include "CvTeam.h"
#include "CvTreasury.h"
#include "CvGlobals.h"
#include "CvGame.h"
#include "CvStructs.h"
#include "CvLuaFormula.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace
{
	struct PromotionDef
	{
		bool bRangeAttackNonEnemyTargets;
		bool bRangeAttackNonLethal;
		int iRangeAttackExperiencePerHit;
		int iRangeAttackYieldType;
		int iRangeAttackYieldFormula;
		std::string sRangeAttackYieldScale;
		bool bCanRebaseAnyOwnedCity;
		bool bRestoreMovesOnRebase;
		std::string sUnitNameKey;
		int iUnitNameExcludeUnitType;
		int iUnitNamePriority;
		int iUnitCreatedTargetPromotion;
		int iUnitCreatedRequireUnitClass;
		int iUnitCreatedCombatStrengthChange;
		int iUnitCreatedRangedCombatStrengthChange;
		int iTeamMeetRequireUnitClass;
		int iTeamMeetCombatStrengthChange;
		int iTeamMeetRangedCombatStrengthChange;

		PromotionDef()
			: bRangeAttackNonEnemyTargets(false)
			, bRangeAttackNonLethal(false)
			, iRangeAttackExperiencePerHit(0)
			, iRangeAttackYieldType(-1)
			, iRangeAttackYieldFormula(-1)
			, bCanRebaseAnyOwnedCity(false)
			, bRestoreMovesOnRebase(false)
			, iUnitNameExcludeUnitType(-1)
			, iUnitNamePriority(0)
			, iUnitCreatedTargetPromotion(-1)
			, iUnitCreatedRequireUnitClass(-1)
			, iUnitCreatedCombatStrengthChange(0)
			, iUnitCreatedRangedCombatStrengthChange(0)
			, iTeamMeetRequireUnitClass(-1)
			, iTeamMeetCombatStrengthChange(0)
			, iTeamMeetRangedCombatStrengthChange(0)
		{
		}
	};

	struct ImprovementTurnEffectDef
	{
		int iPromotion;
		int iImprovement;
		std::string sEffectType;
		int iYieldType;
		std::string sBaseStat;
		int iDivisor;
		int iValue;
		int iFormula;

		ImprovementTurnEffectDef()
			: iPromotion(-1)
			, iImprovement(-1)
			, iYieldType(-1)
			, sBaseStat("FIXED")
			, iDivisor(1)
			, iValue(0)
			, iFormula(-1)
		{
		}
	};

	struct BattleEffectDef
	{
		int iPromotion;
		std::string sTrigger;
		int iBattleType;
		bool bBattleTypeSpecified;
		bool bRequireNotCity;
		int iSetOpponentMoves;
		int iHealSelf;
		int iAddMoves;
		std::string sOverflowResearchScale;
		int iOverflowResearchFormula;

		BattleEffectDef()
			: iPromotion(-1)
			, iBattleType(-1)
			, bBattleTypeSpecified(false)
			, bRequireNotCity(false)
			, iSetOpponentMoves(-1)
			, iHealSelf(-1)
			, iAddMoves(-1)
			, iOverflowResearchFormula(-1)
		{
		}
	};

	struct Cache
	{
		bool bLoaded;
		std::map<int, PromotionDef> mPromotions;
		std::vector<ImprovementTurnEffectDef> vTurnEffects;
		std::vector<BattleEffectDef> vBattleEffects;
		std::vector<int> vNamePromotions;
		std::vector<int> vUnitCreatedPromotions;
		std::vector<int> vTeamMeetPromotions;

		Cache() : bLoaded(false) {}
	};

	Cache g_cache;

	enum PopupEffectType
	{
		POPUP_RESEARCH = 1,
		POPUP_MOVES = 2
	};

	static std::string GetTextOrEmpty(Database::Results& kResults, const char* szColumn)
	{
		const char* szText = kResults.GetText(szColumn);
		return szText ? std::string(szText) : std::string();
	}

	static int ResolveText(Database::Results& kResults, const char* szColumn)
	{
		const char* szText = kResults.GetText(szColumn);
		if (!szText || !*szText)
		{
			return -1;
		}
		return GC.getInfoTypeForString(szText, true);
	}

	static const PromotionDef* GetPromotionDef(int iPromotion)
	{
		std::map<int, PromotionDef>::const_iterator it = g_cache.mPromotions.find(iPromotion);
		return it == g_cache.mPromotions.end() ? nullptr : &it->second;
	}

	static int EvaluateFormula(int iFormula, int iArg1, int iArg2)
	{
		if (iFormula < 0)
		{
			return 0;
		}
		lua::EvaluatorManager* pManager = GC.GetLuaEvaluatorManager();
		if (!pManager)
		{
			return 0;
		}
		auto* pEvaluator = pManager->GetEvaluator((LuaFormulaTypes)iFormula);
		if (!pEvaluator)
		{
			return 0;
		}
		auto result = pEvaluator->Evaluate<int>(iArg1, iArg2);
		return result.ok ? std::max(0, result.value) : 0;
	}

	static int ResolveBattleTypeEnum(int iBattleType)
	{
		const char* szType = nullptr;
		switch (iBattleType)
		{
		case BATTLE_TYPE_MELEE: szType = "BATTLETYPE_MELEE"; break;
		case BATTLE_TYPE_RANGED: szType = "BATTLETYPE_RANGED"; break;
		case BATTLE_TYPE_AIR: szType = "BATTLETYPE_AIR"; break;
		case BATTLE_TYPE_SWEEP: szType = "BATTLETYPE_SWEEP"; break;
		case BATTLE_TYPE_PARADROP: szType = "BATTLETYPE_PARADROP"; break;
		case BATTLE_TYPE_NUKE: szType = "BATTLETYPE_NUKE"; break;
		default: return -1;
		}
		return GC.getInfoTypeForString(szType, true);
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

		Database::Results kPromotions;
		if (pDB->SelectAll(kPromotions, "UnitPromotions"))
		{
			while (kPromotions.Step())
			{
				const int iPromotion = ResolveText(kPromotions, "Type");
				if (iPromotion < 0)
				{
					continue;
				}
				PromotionDef kDef;
				kDef.bRangeAttackNonEnemyTargets = kPromotions.GetInt("RangeAttackNonEnemyTargets") != 0;
				kDef.bRangeAttackNonLethal = kPromotions.GetInt("RangeAttackNonLethal") != 0;
				kDef.iRangeAttackExperiencePerHit = kPromotions.GetInt("RangeAttackExperiencePerHit");
				kDef.iRangeAttackYieldType = ResolveText(kPromotions, "RangeAttackYieldType");
				kDef.iRangeAttackYieldFormula = ResolveText(kPromotions, "RangeAttackYieldFormula");
				kDef.sRangeAttackYieldScale = GetTextOrEmpty(kPromotions, "RangeAttackYieldScale");
				kDef.bCanRebaseAnyOwnedCity = kPromotions.GetInt("CanRebaseAnyOwnedCity") != 0;
				kDef.bRestoreMovesOnRebase = kPromotions.GetInt("RestoreMovesOnRebase") != 0;
				kDef.sUnitNameKey = GetTextOrEmpty(kPromotions, "UnitNameKey");
				kDef.iUnitNameExcludeUnitType = ResolveText(kPromotions, "UnitNameExcludeUnitType");
				kDef.iUnitNamePriority = kPromotions.GetInt("UnitNamePriority");
				kDef.iUnitCreatedTargetPromotion = ResolveText(kPromotions, "UnitCreatedTargetPromotion");
				kDef.iUnitCreatedRequireUnitClass = ResolveText(kPromotions, "UnitCreatedRequireUnitClass");
				kDef.iUnitCreatedCombatStrengthChange = kPromotions.GetInt("UnitCreatedCombatStrengthChange");
				kDef.iUnitCreatedRangedCombatStrengthChange = kPromotions.GetInt("UnitCreatedRangedCombatStrengthChange");
				kDef.iTeamMeetRequireUnitClass = ResolveText(kPromotions, "TeamMeetRequireUnitClass");
				kDef.iTeamMeetCombatStrengthChange = kPromotions.GetInt("TeamMeetCombatStrengthChange");
				kDef.iTeamMeetRangedCombatStrengthChange = kPromotions.GetInt("TeamMeetRangedCombatStrengthChange");
				g_cache.mPromotions[iPromotion] = kDef;
			}
		}

		Database::Results kTurnRows;
		if (pDB->SelectAll(kTurnRows, "UnitPromotions_ImprovementTurnEffects"))
		{
			while (kTurnRows.Step())
			{
				ImprovementTurnEffectDef kRow;
				kRow.iPromotion = ResolveText(kTurnRows, "PromotionType");
				kRow.iImprovement = ResolveText(kTurnRows, "ImprovementType");
				if (kRow.iPromotion < 0 || kRow.iImprovement < 0)
				{
					continue;
				}
				kRow.sEffectType = GetTextOrEmpty(kTurnRows, "EffectType");
				kRow.iYieldType = ResolveText(kTurnRows, "YieldType");
				kRow.sBaseStat = GetTextOrEmpty(kTurnRows, "BaseStat");
				if (kRow.sBaseStat.empty())
				{
					kRow.sBaseStat = "FIXED";
				}
				kRow.iDivisor = kTurnRows.GetInt("Divisor");
				if (kRow.iDivisor <= 0)
				{
					kRow.iDivisor = 1;
				}
				kRow.iValue = kTurnRows.GetInt("Value");
				kRow.iFormula = ResolveText(kTurnRows, "Formula");
				g_cache.vTurnEffects.push_back(kRow);
			}
		}

		Database::Results kBattleRows;
		if (pDB->SelectAll(kBattleRows, "UnitPromotions_BattleEffects"))
		{
			while (kBattleRows.Step())
			{
				BattleEffectDef kRow;
				kRow.iPromotion = ResolveText(kBattleRows, "PromotionType");
				if (kRow.iPromotion < 0)
				{
					continue;
				}
				kRow.sTrigger = GetTextOrEmpty(kBattleRows, "Trigger");
				const std::string sBattleType = GetTextOrEmpty(kBattleRows, "BattleType");
				kRow.bBattleTypeSpecified = !sBattleType.empty();
				kRow.iBattleType = sBattleType.empty() ? -1 : GC.getInfoTypeForString(sBattleType.c_str(), true);
				if (kRow.bBattleTypeSpecified && kRow.iBattleType < 0)
				{
					// Invalid BattleType must not degrade into "match every battle".
					continue;
				}
				kRow.bRequireNotCity = kBattleRows.GetInt("RequireNotCity") != 0;
				kRow.iSetOpponentMoves = kBattleRows.GetInt("SetOpponentMoves");
				kRow.iHealSelf = kBattleRows.GetInt("HealSelf");
				kRow.iAddMoves = kBattleRows.GetInt("AddMoves");
				kRow.iOverflowResearchFormula = ResolveText(kBattleRows, "OverflowResearchFormula");
				kRow.sOverflowResearchScale = GetTextOrEmpty(kBattleRows, "OverflowResearchScale");
				g_cache.vBattleEffects.push_back(kRow);
			}
		}

		for (std::map<int, PromotionDef>::const_iterator it = g_cache.mPromotions.begin(); it != g_cache.mPromotions.end(); ++it)
		{
			const PromotionDef& kDef = it->second;
			if (!kDef.sUnitNameKey.empty())
			{
				g_cache.vNamePromotions.push_back(it->first);
			}
			if (kDef.iUnitCreatedTargetPromotion >= 0)
			{
				g_cache.vUnitCreatedPromotions.push_back(it->first);
			}
			if (kDef.iTeamMeetCombatStrengthChange != 0
				|| kDef.iTeamMeetRangedCombatStrengthChange != 0
				|| kDef.iTeamMeetRequireUnitClass >= 0)
			{
				g_cache.vTeamMeetPromotions.push_back(it->first);
			}
		}
		g_cache.bLoaded = true;
	}

	static void ApplyYield(CvPlayer& kPlayer, CvUnit& kUnit, int iYieldType, int iAmount)
	{
		if (iAmount <= 0)
		{
			return;
		}
		if (iYieldType == (int)YIELD_GOLD)
		{
			kPlayer.GetTreasury()->ChangeGold(iAmount);
		}
		else if (iYieldType == (int)YIELD_CULTURE)
		{
			kPlayer.changeJONSCulture(iAmount);
		}
		else if (iYieldType == (int)YIELD_FAITH)
		{
			kPlayer.ChangeFaith(iAmount);
		}
		else
		{
			return;
		}
		if (kPlayer.isHuman())
		{
			GAMEEVENTINVOKE_HOOK(GAMEEVENT_UnitPromotionTurnYield,
				kPlayer.GetID(), kUnit.GetID(), iYieldType, iAmount, kUnit.getX(), kUnit.getY());
		}
	}
}

void UnitPromotionEffects::ResetCache()
{
	g_cache = Cache();
}

void UnitPromotionEffects::OnUnitTurn(CvUnit& kUnit)
{
	EnsureCache();
	if (kUnit.IsDead() || kUnit.isDelayedDeath())
	{
		return;
	}
	CvPlot* pPlot = kUnit.plot();
	if (!pPlot)
	{
		return;
	}
	const int iImprovement = (int)pPlot->getImprovementType();
	if (iImprovement < 0)
	{
		return;
	}
	CvPlayer& kPlayer = GET_PLAYER(kUnit.getOwner());
	for (size_t i = 0; i < g_cache.vTurnEffects.size(); ++i)
	{
		const ImprovementTurnEffectDef& kEffect = g_cache.vTurnEffects[i];
		if (kEffect.iImprovement != iImprovement)
		{
			continue;
		}
		if (!kUnit.isHasPromotion((PromotionTypes)kEffect.iPromotion))
		{
			continue;
		}
		if (kEffect.sEffectType == "YIELD")
		{
			int iRaw = kEffect.iValue;
			if (kEffect.sBaseStat == "MAX_RANGED")
			{
				iRaw = kUnit.GetMaxRangedCombatStrength(NULL, NULL, false, false);
			}
			else if (kEffect.sBaseStat == "BASE_RANGED")
			{
				iRaw = kUnit.GetBaseRangedCombatStrength();
			}
			int iAmount = 0;
			if (kEffect.iFormula >= 0)
			{
				iAmount = EvaluateFormula(kEffect.iFormula, iRaw, kEffect.iDivisor);
			}
			else
			{
				iAmount = iRaw / std::max(1, kEffect.iDivisor);
			}
			ApplyYield(kPlayer, kUnit, kEffect.iYieldType, iAmount);
		}
		else if (kEffect.sEffectType == "HEAL")
		{
			if (kEffect.iValue > 0)
			{
				kUnit.changeDamage(-kEffect.iValue);
			}
		}
		else if (kEffect.sEffectType == "MOVES")
		{
			if (kEffect.iValue > 0)
			{
				kUnit.changeMoves(kEffect.iValue * GC.getMOVE_DENOMINATOR());
			}
		}
	}
}

void UnitPromotionEffects::OnUnitCreated(CvUnit& kUnit)
{
	EnsureCache();
	if (kUnit.IsDead() || kUnit.isDelayedDeath())
	{
		return;
	}
	if (kUnit.getNameNoDesc().IsEmpty())
	{
		int iBestPromotion = -1;
		int iBestPriority = 0;
		for (size_t i = 0; i < g_cache.vNamePromotions.size(); ++i)
		{
			const int iPromotion = g_cache.vNamePromotions[i];
			if (!kUnit.isHasPromotion((PromotionTypes)iPromotion))
			{
				continue;
			}
			const PromotionDef* pDef = GetPromotionDef(iPromotion);
			if (!pDef || pDef->sUnitNameKey.empty() || pDef->iUnitNamePriority <= iBestPriority)
			{
				continue;
			}
			if (pDef->iUnitNameExcludeUnitType >= 0 && (int)kUnit.getUnitType() == pDef->iUnitNameExcludeUnitType)
			{
				continue;
			}
			iBestPromotion = iPromotion;
			iBestPriority = pDef->iUnitNamePriority;
		}
		if (iBestPromotion >= 0)
		{
			const PromotionDef* pDef = GetPromotionDef(iBestPromotion);
			if (pDef)
			{
				kUnit.setName(CvString(pDef->sUnitNameKey.c_str()));
			}
		}
	}

	CvPlayer& kPlayer = GET_PLAYER(kUnit.getOwner());
	for (size_t i = 0; i < g_cache.vUnitCreatedPromotions.size(); ++i)
	{
		const int iPromotion = g_cache.vUnitCreatedPromotions[i];
		if (!kUnit.isHasPromotion((PromotionTypes)iPromotion))
		{
			continue;
		}
		const PromotionDef* pDef = GetPromotionDef(iPromotion);
		if (!pDef)
		{
			continue;
		}
		if (pDef->iUnitCreatedRequireUnitClass >= 0
			&& kPlayer.getUnitClassCount((UnitClassTypes)pDef->iUnitCreatedRequireUnitClass) <= 0)
		{
			continue;
		}
		int iLoop = 0;
		for (CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			if (!pUnit || pUnit->IsDead())
			{
				continue;
			}
			if (!pUnit->isHasPromotion((PromotionTypes)pDef->iUnitCreatedTargetPromotion))
			{
				continue;
			}
			if (pDef->iUnitCreatedCombatStrengthChange != 0)
			{
				pUnit->ChangeCombatStrengthChangeFromKilledUnits(pDef->iUnitCreatedCombatStrengthChange);
			}
			if (pDef->iUnitCreatedRangedCombatStrengthChange != 0)
			{
				pUnit->ChangeRangedCombatStrengthChangeFromKilledUnits(pDef->iUnitCreatedRangedCombatStrengthChange);
			}
		}
	}
}

void UnitPromotionEffects::OnTeamMeet(TeamTypes eTeamMet, TeamTypes eTeamMoving)
{
	EnsureCache();
	if (!GET_TEAM(eTeamMet).isMinorCiv() && !GET_TEAM(eTeamMoving).isMinorCiv())
	{
		return;
	}
	const TeamTypes aTeams[2] = { eTeamMet, eTeamMoving };
	for (int t = 0; t < 2; ++t)
	{
		const TeamTypes eTeam = aTeams[t];
		if (GET_TEAM(eTeam).isMinorCiv())
		{
			continue;
		}
		for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; ++iPlayer)
		{
			CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
			if (!kPlayer.isAlive() || kPlayer.getTeam() != eTeam)
			{
				continue;
			}
			for (size_t i = 0; i < g_cache.vTeamMeetPromotions.size(); ++i)
			{
				const int iPromotion = g_cache.vTeamMeetPromotions[i];
				const PromotionDef* pDef = GetPromotionDef(iPromotion);
				if (!pDef)
				{
					continue;
				}
				if (pDef->iTeamMeetCombatStrengthChange == 0 && pDef->iTeamMeetRangedCombatStrengthChange == 0)
				{
					continue;
				}
				if (pDef->iTeamMeetRequireUnitClass >= 0
					&& kPlayer.getUnitClassCount((UnitClassTypes)pDef->iTeamMeetRequireUnitClass) <= 0)
				{
					continue;
				}
				int iLoop = 0;
				for (CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
				{
					if (!pUnit || pUnit->IsDead() || !pUnit->isHasPromotion((PromotionTypes)iPromotion))
					{
						continue;
					}
					if (pDef->iTeamMeetCombatStrengthChange != 0)
					{
						pUnit->ChangeCombatStrengthChangeFromKilledUnits(pDef->iTeamMeetCombatStrengthChange);
					}
					if (pDef->iTeamMeetRangedCombatStrengthChange != 0)
					{
						pUnit->ChangeRangedCombatStrengthChangeFromKilledUnits(pDef->iTeamMeetRangedCombatStrengthChange);
					}
				}
			}
		}
	}
}

bool UnitPromotionEffects::CanRangeAttackAt(const CvUnit& kUnit, int iX, int iY)
{
	EnsureCache();
	bool bRule = false;
	for (std::map<int, PromotionDef>::const_iterator it = g_cache.mPromotions.begin(); it != g_cache.mPromotions.end(); ++it)
	{
		if (it->second.bRangeAttackNonEnemyTargets && kUnit.isHasPromotion((PromotionTypes)it->first))
		{
			bRule = true;
			break;
		}
	}
	if (!bRule)
	{
		return false;
	}
	CvPlot* pPlot = GC.getMap().plot(iX, iY);
	if (!pPlot || pPlot == kUnit.plot())
	{
		return false;
	}
	const int iCount = pPlot->getNumUnits();
	for (int i = 0; i < iCount; ++i)
	{
		CvUnit* pTarget = pPlot->getUnitByIndex(i);
		if (!pTarget || pTarget->IsDead() || pTarget->isDelayedDeath() || pTarget->GetBaseCombatStrength() <= 0)
		{
			continue;
		}
		CvPlayer& kTargetOwner = GET_PLAYER(pTarget->getOwner());
		if (!GET_TEAM(kUnit.getTeam()).isAtWar(kTargetOwner.getTeam()))
		{
			return true;
		}
	}
	return false;
}

bool UnitPromotionEffects::OnRangeAttackAt(CvUnit& kUnit, int iX, int iY)
{
	EnsureCache();
	const PromotionDef* pRule = nullptr;
	for (std::map<int, PromotionDef>::const_iterator it = g_cache.mPromotions.begin(); it != g_cache.mPromotions.end(); ++it)
	{
		if (it->second.bRangeAttackNonEnemyTargets && kUnit.isHasPromotion((PromotionTypes)it->first))
		{
			pRule = &it->second;
			break;
		}
	}
	if (!pRule)
	{
		return false;
	}
	CvPlot* pPlot = GC.getMap().plot(iX, iY);
	if (!pPlot)
	{
		return false;
	}
	CvPlayer& kPlayer = GET_PLAYER(kUnit.getOwner());
	const int iEra = (int)kPlayer.GetCurrentEra();
	const int iCount = pPlot->getNumUnits();
	int iYieldAmount = 0;
	const int iYieldType = pRule->iRangeAttackYieldType >= 0 ? pRule->iRangeAttackYieldType : (int)YIELD_FAITH;
	for (int i = 0; i < iCount; ++i)
	{
		CvUnit* pTarget = pPlot->getUnitByIndex(i);
		if (!pTarget || pTarget->IsDead() || pTarget->isDelayedDeath() || pTarget->GetBaseCombatStrength() <= 0)
		{
			continue;
		}
		int iDamage = kUnit.GetRangeCombatDamage(pTarget, NULL, false);
		if (pRule->bRangeAttackNonLethal)
		{
			iDamage = std::min(pTarget->GetCurrHitPoints() - 1, iDamage);
		}
		if (iDamage <= 0)
		{
			continue;
		}
		pTarget->changeDamage(iDamage);
		if (pRule->iRangeAttackExperiencePerHit > 0)
		{
#if defined(MOD_UNITS_XP_TIMES_100)
			kUnit.changeExperienceTimes100(pRule->iRangeAttackExperiencePerHit * 100);
#else
			kUnit.changeExperience(pRule->iRangeAttackExperiencePerHit);
#endif
		}
		if (pRule->sRangeAttackYieldScale == "LOG_DAMAGE_ERA")
		{
			iYieldAmount += (int)std::ceil(std::log(2.0 * iDamage + 1.0)) * (1 + iEra);
		}
		else if (pRule->iRangeAttackYieldFormula >= 0)
		{
			iYieldAmount += EvaluateFormula(pRule->iRangeAttackYieldFormula, iDamage, iEra);
		}
	}
	if (iYieldAmount > 0)
	{
		if (iYieldType == (int)YIELD_FAITH)
		{
			kPlayer.ChangeFaith(iYieldAmount);
		}
		else if (iYieldType == (int)YIELD_GOLD)
		{
			kPlayer.GetTreasury()->ChangeGold(iYieldAmount);
		}
		else if (iYieldType == (int)YIELD_CULTURE)
		{
			kPlayer.changeJONSCulture(iYieldAmount);
		}
		if (kPlayer.isHuman())
		{
			GAMEEVENTINVOKE_HOOK(GAMEEVENT_UnitPromotionRangeAttackEffect,
				kPlayer.GetID(), kUnit.GetID(), iX, iY, iYieldAmount, iYieldType);
		}
	}
	return true;
}

bool UnitPromotionEffects::CanRebaseInCity(const CvUnit& kUnit, const CvCity& kCity)
{
	EnsureCache();
	for (std::map<int, PromotionDef>::const_iterator it = g_cache.mPromotions.begin(); it != g_cache.mPromotions.end(); ++it)
	{
		if (it->second.bCanRebaseAnyOwnedCity
			&& kUnit.isHasPromotion((PromotionTypes)it->first)
			&& kCity.getOwner() == kUnit.getOwner())
		{
			return true;
		}
	}
	return false;
}

void UnitPromotionEffects::OnRebaseTo(CvUnit& kUnit)
{
	EnsureCache();
	for (std::map<int, PromotionDef>::const_iterator it = g_cache.mPromotions.begin(); it != g_cache.mPromotions.end(); ++it)
	{
		if (it->second.bRestoreMovesOnRebase && kUnit.isHasPromotion((PromotionTypes)it->first))
		{
			kUnit.setMoves(kUnit.maxMoves());
			return;
		}
	}
}

void UnitPromotionEffects::OnBattleResolved(const CvCombatInfo& kInfo, int iBattleType)
{
	EnsureCache();
	CvUnit* pAttacker = kInfo.getUnit(BATTLE_UNIT_ATTACKER);
	CvUnit* pDefender = kInfo.getUnit(BATTLE_UNIT_DEFENDER);
	CvCity* pDefenderCity = kInfo.getCity(BATTLE_UNIT_DEFENDER);
	const int iDefDamage = kInfo.getDamageInflicted(BATTLE_UNIT_ATTACKER);
	const int iEra = pAttacker ? (int)GET_PLAYER(pAttacker->getOwner()).GetCurrentEra() : 0;
	const int iBattleTypeInfo = ResolveBattleTypeEnum(iBattleType);
	for (size_t i = 0; i < g_cache.vBattleEffects.size(); ++i)
	{
		const BattleEffectDef& kEffect = g_cache.vBattleEffects[i];
		if (kEffect.iBattleType >= 0 && kEffect.iBattleType != iBattleTypeInfo)
		{
			continue;
		}
		if (kEffect.bRequireNotCity && pDefenderCity != NULL)
		{
			continue;
		}
		CvUnit* pSelf = nullptr;
		CvUnit* pOpponent = nullptr;
		if (kEffect.sTrigger == "ATTACKER")
		{
			pSelf = pAttacker;
			pOpponent = pDefender;
		}
		else if (kEffect.sTrigger == "DEFENDER")
		{
			pSelf = pDefender;
			pOpponent = pAttacker;
		}
		if (!pSelf || !pSelf->isHasPromotion((PromotionTypes)kEffect.iPromotion))
		{
			continue;
		}
		if (kEffect.iSetOpponentMoves >= 0)
		{
			if (pOpponent && !pOpponent->IsDead())
			{
				pOpponent->setMoves(kEffect.iSetOpponentMoves);
			}
		}
		if (kEffect.iHealSelf > 0)
		{
			if (!pSelf->IsDead())
			{
				pSelf->changeDamage(-kEffect.iHealSelf);
			}
		}
		if (kEffect.iAddMoves > 0)
		{
			if (!pSelf->IsDead())
			{
				pSelf->changeMoves(kEffect.iAddMoves * GC.getMOVE_DENOMINATOR());
				CvPlayer& kOwner = GET_PLAYER(pSelf->getOwner());
				if (kOwner.isHuman() && pSelf->plot())
				{
					GAMEEVENTINVOKE_HOOK(GAMEEVENT_UnitPromotionBattleEffect,
						kOwner.GetID(), pSelf->GetID(), POPUP_MOVES, kEffect.iAddMoves,
						pSelf->getX(), pSelf->getY());
				}
			}
		}
		if (kEffect.sTrigger == "ATTACKER")
		{
			int iAmount = 0;
			if (kEffect.sOverflowResearchScale == "LOG_DAMAGE_ERA")
			{
				iAmount = (int)std::ceil(std::log(2.0 * iDefDamage + 1.0)) * (1 + iEra);
			}
			else if (kEffect.iOverflowResearchFormula >= 0)
			{
				iAmount = EvaluateFormula(kEffect.iOverflowResearchFormula, iDefDamage, iEra);
			}
			if (iAmount > 0 && pAttacker)
			{
				CvPlayer& kOwner = GET_PLAYER(pAttacker->getOwner());
				kOwner.changeOverflowResearch(iAmount);
				if (kOwner.isHuman())
				{
					CvPlot* pPlot = kInfo.getPlot();
					const int iX = pPlot ? pPlot->getX() : pAttacker->getX();
					const int iY = pPlot ? pPlot->getY() : pAttacker->getY();
					GAMEEVENTINVOKE_HOOK(GAMEEVENT_UnitPromotionBattleEffect,
						kOwner.GetID(), pAttacker->GetID(), POPUP_RESEARCH, iAmount, iX, iY);
				}
			}
		}
	}
}
