#include "CvGameCoreDLLPCH.h"
#include "CvTraitEffects.h"
#include "CvPlayer.h"
#include "CvPlayerAI.h"
#include "CvTeam.h"
#include "CvMinorCivAI.h"
#include "CvTraitClasses.h"
#include "CvGlobals.h"
#include "CvCity.h"
#include "CvUnit.h"

namespace
{
	static bool HasOtherMajorMetTeam(TeamTypes eMinorTeam, TeamTypes eExcludedTeam)
	{
		for (int i = 0; i < MAX_MAJOR_CIVS; ++i)
		{
			const CvPlayer& kOther = GET_PLAYER((PlayerTypes)i);
			if (!kOther.isAlive() || kOther.isMinorCiv() || kOther.getTeam() == eExcludedTeam)
			{
				continue;
			}
			if (GET_TEAM(eMinorTeam).isHasMet(kOther.getTeam()))
			{
				return true;
			}
		}
		return false;
	}
}

void TraitEffects::OnTeamMeet(TeamTypes eTeamA, TeamTypes eTeamB)
{
	if (eTeamA == eTeamB)
	{
		return;
	}

	TeamTypes eMinorTeam = NO_TEAM;
	TeamTypes eMajorTeam = NO_TEAM;
	if (GET_TEAM(eTeamA).isMinorCiv() && !GET_TEAM(eTeamB).isMinorCiv())
	{
		eMinorTeam = eTeamA;
		eMajorTeam = eTeamB;
	}
	else if (GET_TEAM(eTeamB).isMinorCiv() && !GET_TEAM(eTeamA).isMinorCiv())
	{
		eMinorTeam = eTeamB;
		eMajorTeam = eTeamA;
	}
	else
	{
		return;
	}

	PlayerTypes eMinor = NO_PLAYER;
	for (int i = 0; i < MAX_PLAYERS; ++i)
	{
		const CvPlayer& kMinor = GET_PLAYER((PlayerTypes)i);
		if (kMinor.isAlive() && kMinor.isMinorCiv() && kMinor.getTeam() == eMinorTeam)
		{
			eMinor = (PlayerTypes)i;
			break;
		}
	}
	if (eMinor == NO_PLAYER)
	{
		return;
	}

	CvMinorCivAI* pMinorAI = GET_PLAYER(eMinor).GetMinorCivAI();
	if (!pMinorAI)
	{
		return;
	}

	for (int i = 0; i < MAX_MAJOR_CIVS; ++i)
	{
		const PlayerTypes eMajor = (PlayerTypes)i;
		CvPlayer& kMajor = GET_PLAYER(eMajor);
		if (!kMajor.isAlive() || kMajor.isMinorCiv() || kMajor.getTeam() != eMajorTeam)
		{
			continue;
		}
		CvPlayerTraits* pTraits = kMajor.GetPlayerTraits();
		if (!pTraits)
		{
			continue;
		}

		const int iEra = (int)kMajor.GetCurrentEra();
		for (int iTrait = 0; iTrait < GC.getNumTraitInfos(); ++iTrait)
		{
			if (!pTraits->HasTrait((TraitTypes)iTrait))
			{
				continue;
			}
			CvTraitEntry* pTrait = GC.getTraitInfo((TraitTypes)iTrait);
			if (!pTrait)
			{
				continue;
			}
			const int iBase = pTrait->GetMinorFirstMeetInfluence();
			const int iPerEra = pTrait->GetMinorFirstMeetInfluencePerEra();
			const int iInfluence = iBase + iPerEra * iEra;
			if (iInfluence <= 0)
			{
				continue;
			}
			if (pTrait->IsMinorFirstMeetRequireUnmetMajor()
				&& HasOtherMajorMetTeam(eMinorTeam, kMajor.getTeam()))
			{
				continue;
			}

			pMinorAI->ChangeFriendshipWithMajor(eMajor, iInfluence, false);
			GAMEEVENTINVOKE_HOOK(GAMEEVENT_TraitMinorFirstMeet, (int)eMajor, (int)eMinor);
		}
	}
}

void TraitEffects::OnMinorQuestCompleted(PlayerTypes eMajor, PlayerTypes eMinor)
{
	if (eMajor < 0 || eMajor >= MAX_MAJOR_CIVS || eMinor < 0 || eMinor >= MAX_PLAYERS)
	{
		return;
	}
	CvPlayer& kMajor = GET_PLAYER(eMajor);
	const CvPlayer& kMinor = GET_PLAYER(eMinor);
	if (!kMajor.isAlive() || kMajor.isMinorCiv() || !kMinor.isAlive() || !kMinor.isMinorCiv())
	{
		return;
	}

	CvCity* pCapital = kMajor.getCapitalCity();
	if (!pCapital)
	{
		return;
	}
	CvPlayerTraits* pTraits = kMajor.GetPlayerTraits();
	if (!pTraits)
	{
		return;
	}

	for (int iTrait = 0; iTrait < GC.getNumTraitInfos(); ++iTrait)
	{
		if (!pTraits->HasTrait((TraitTypes)iTrait))
		{
			continue;
		}
		CvTraitEntry* pTrait = GC.getTraitInfo((TraitTypes)iTrait);
		if (!pTrait)
		{
			continue;
		}
		const UnitTypes eUnit = pTrait->GetMinorQuestRewardUnit();
		const int iCount = pTrait->GetMinorQuestRewardUnitCount();
		if (eUnit == NO_UNIT || iCount <= 0)
		{
			continue;
		}
		UnitAITypes eUnitAI = pTrait->GetMinorQuestRewardUnitAI();
		if (eUnitAI == NO_UNITAI)
		{
			const CvUnitEntry* pUnitInfo = GC.getUnitInfo(eUnit);
			eUnitAI = pUnitInfo ? (UnitAITypes)pUnitInfo->GetDefaultUnitAIType() : NO_UNITAI;
			if (eUnitAI == NO_UNITAI)
			{
				eUnitAI = UNITAI_ATTACK;
			}
		}

		for (int i = 0; i < iCount; ++i)
		{
			CvUnit* pUnit = kMajor.initUnit(eUnit, pCapital->getX(), pCapital->getY(), eUnitAI);
			if (!pUnit)
			{
				continue;
			}
			if (pTrait->IsMinorQuestRewardJumpToNearest())
			{
				pUnit->jumpToNearestValidPlot();
			}
			if (pTrait->IsMinorQuestRewardCapitalExperience())
			{
				const int iXP = pCapital->getFreeExperience()
					+ pCapital->getDomainFreeExperience(pUnit->getDomainType());
				if (iXP > 0)
				{
#if defined(MOD_UNITS_XP_TIMES_100)
					pUnit->changeExperienceTimes100(iXP * 100);
#else
					pUnit->changeExperience(iXP);
#endif
				}
			}
		}
	}
}

int TraitEffects::GetGoldenAgeMinorPerTurnInfluencePerEra(const CvPlayer& kPlayer)
{
	CvPlayerTraits* pTraits = kPlayer.GetPlayerTraits();
	if (!pTraits)
	{
		return 0;
	}
	int iTotal = 0;
	for (int iTrait = 0; iTrait < GC.getNumTraitInfos(); ++iTrait)
	{
		if (!pTraits->HasTrait((TraitTypes)iTrait))
		{
			continue;
		}
		CvTraitEntry* pTrait = GC.getTraitInfo((TraitTypes)iTrait);
		if (pTrait)
		{
			iTotal += pTrait->GetGoldenAgeMinorPerTurnInfluencePerEra();
		}
	}
	return iTotal;
}
