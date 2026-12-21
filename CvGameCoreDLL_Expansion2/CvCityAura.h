#pragma once

#ifndef CIV5_CITY_AURA_H
#define CIV5_CITY_AURA_H

#include "CvEnums.h"

class CvPlayer;

namespace CityAura
{
	void ResetCache();
	int GetRange(const CvPlayer& kPlayer, const char* szType);
	const char* GetRelationTier(const CvPlayer& kMajor, PlayerTypes eMinor, const char* szTierSet);
}

#endif
