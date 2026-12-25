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

	struct Candidate
	{
		int iX;
		int iY;
		int iDist;
		std::string sJunKey;
		std::string sSeatKey;
		std::string sCountyKey;

		Candidate() : iX(-1), iY(-1), iDist(0) {}
	};

	struct SlotTitle
	{
		int iSlot;
		int iTitleIndex;
		std::string sCountyKey;
		std::string sTitleKey;

		SlotTitle() : iSlot(0), iTitleIndex(0) {}
	};

	void ResetCache();

	int GetMaxSlots(CvPlayer& kPlayer, const char* szType);
	int GetUnlockedMax(CvPlayer& kPlayer, const char* szType);
	bool IsSlotUnlocked(CvPlayer& kPlayer, const char* szType, int iSlot);
	int GetCount(CvPlayer& kPlayer, const char* szType);
	std::vector<SlotInfo> GetSlots(CvPlayer& kPlayer, const char* szType);
	bool GetSlot(CvPlayer& kPlayer, const char* szType, int iSlot, SlotInfo& kOut);
	bool SetSlot(CvPlayer& kPlayer, const char* szType, const SlotInfo& kSlot);
	bool ClearSlot(CvPlayer& kPlayer, const char* szType, int iSlot);
	int FindSlotByFounder(CvPlayer& kPlayer, const char* szType, int iUnit);

	std::vector<Candidate> GetCandidates(CvPlayer& kPlayer, const char* szType, int iSlot,
		int iMaxGroups = 0, int iMaxPerGroup = 0);
	std::vector<SlotTitle> GetSlotTitles(CvPlayer& kPlayer, const char* szType, int iSlot);

	bool CanEnfeoff(CvPlayer& kPlayer, const char* szType, int iUnitID, int iSlot, std::string& sWhy);
	bool Enfeoff(CvPlayer& kPlayer, const char* szType, int iUnitID, int iSlot,
		int iX, int iY, const char* szCountyKey, const char* szJunKey, std::string& sWhy);
	bool Repair(CvPlayer& kPlayer, const char* szType, int iSlot, std::string& sWhy);
	bool Strip(CvPlayer& kPlayer, const char* szType, int iSlot, std::string& sWhy);
	bool CanStrip(CvPlayer& kPlayer, const char* szType, int iSlot);
	void AI_DoTurn(CvPlayer& kPlayer);

	void ValidateAll(CvPlayer& kPlayer);
	bool Validate(CvPlayer& kPlayer, const char* szType);
}

#endif
