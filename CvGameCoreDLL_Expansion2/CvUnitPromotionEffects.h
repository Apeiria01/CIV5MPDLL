#pragma once

#ifndef CIV5_UNIT_PROMOTION_EFFECTS_H
#define CIV5_UNIT_PROMOTION_EFFECTS_H

#include "CvEnums.h"

class CvUnit;
class CvCity;
class CvCombatInfo;

namespace UnitPromotionEffects
{
	void ResetCache();

	void OnUnitTurn(CvUnit& kUnit);
	void OnUnitCreated(CvUnit& kUnit);
	void OnTeamMeet(TeamTypes eTeamMet, TeamTypes eTeamMoving);
	void OnBattleResolved(const CvCombatInfo& kInfo, int iBattleType);

	bool CanRangeAttackAt(const CvUnit& kUnit, int iX, int iY);
	bool OnRangeAttackAt(CvUnit& kUnit, int iX, int iY);
	bool CanRebaseInCity(const CvUnit& kUnit, const CvCity& kCity);
	void OnRebaseTo(CvUnit& kUnit);
}

#endif
