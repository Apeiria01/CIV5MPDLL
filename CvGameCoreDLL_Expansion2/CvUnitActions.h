#pragma once

#ifndef CIV5_UNIT_ACTIONS_H
#define CIV5_UNIT_ACTIONS_H

#include "CvEnums.h"

#include <string>
#include <utility>
#include <vector>

class CvUnit;
class CvPlayer;

namespace UnitActions
{
	void ResetCache();

	bool IsAvailable(CvUnit& kUnit, const char* szType);
	bool CanDo(CvUnit& kUnit, const char* szType);
	bool IsTargetValid(CvUnit& kUnit, const char* szType, int iX, int iY);
	std::vector<std::pair<int, int>> GetTargets(CvUnit& kUnit, const char* szType);
	bool Do(CvUnit& kUnit, const char* szType, int iX, int iY);

	void OnPlayerTurn(CvPlayer& kPlayer);
}

#endif
