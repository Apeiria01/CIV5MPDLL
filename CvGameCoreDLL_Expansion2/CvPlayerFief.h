#pragma once

#ifndef CIV5_PLAYER_FIEF_H
#define CIV5_PLAYER_FIEF_H

#include <string>
#include <vector>

class CvPlayer;

namespace PlayerFief
{
	struct SlotInfo
	{
		int iSlot;
		std::string sCountyKey;
		std::string sJunKey;
		int iPlotX;
		int iPlotY;
		int iFounder;
		int iFounderType;
		std::string sState;
		int iLostTurn;

		SlotInfo()
			: iSlot(-1)
			, iPlotX(-1)
			, iPlotY(-1)
			, iFounder(-1)
			, iFounderType(-1)
			, sState("NORMAL")
			, iLostTurn(0)
		{
		}
	};

	void ResetCache();

	int GetMaxSlots(CvPlayer& kPlayer, const char* szType);
	int GetCount(CvPlayer& kPlayer, const char* szType);
	std::vector<SlotInfo> GetSlots(CvPlayer& kPlayer, const char* szType);
	bool GetSlot(CvPlayer& kPlayer, const char* szType, int iSlot, SlotInfo& kOut);
	bool SetSlot(CvPlayer& kPlayer, const char* szType, const SlotInfo& kSlot);
	bool ClearSlot(CvPlayer& kPlayer, const char* szType, int iSlot);
	int FindSlotByFounder(CvPlayer& kPlayer, const char* szType, int iUnit);

	void ValidateAll(CvPlayer& kPlayer);
	bool Validate(CvPlayer& kPlayer, const char* szType);
}

#endif
