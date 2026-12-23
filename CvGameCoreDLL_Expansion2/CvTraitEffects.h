#pragma once

#ifndef CIV5_TRAIT_EFFECTS_H
#define CIV5_TRAIT_EFFECTS_H

#include "CvEnums.h"

class CvPlayer;

namespace TraitEffects
{
	void OnTeamMeet(TeamTypes eTeamA, TeamTypes eTeamB);
	void OnMinorQuestCompleted(PlayerTypes eMajor, PlayerTypes eMinor);
	int GetGoldenAgeMinorPerTurnInfluencePerEra(const CvPlayer& kPlayer);
}

#endif
