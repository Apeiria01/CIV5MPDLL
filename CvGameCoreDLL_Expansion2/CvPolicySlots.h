#pragma once

#ifndef CIV5_POLICY_SLOTS_H
#define CIV5_POLICY_SLOTS_H

#include <string>
#include <vector>

class CvPlayer;
class CvUnit;

namespace PolicySlots
{
	struct OptionInfo
	{
		int iOptionIndex;
		std::string sPolicyType;
		int iUnlockTier;
		int iSortOrder;
		bool bPassive;
	};

	void ResetCache();

	std::vector<OptionInfo> GetOptions(CvPlayer& kPlayer, const char* szSetType);
	int GetCapacity(CvPlayer& kPlayer, const char* szSetType);
	int GetOptionType(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex);
	bool IsOptionUnlocked(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex);
	bool IsOptionPassive(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex);

	void GetSlots(CvPlayer& kPlayer, const char* szSetType, int aiSlots[4]);
	int GetSlotOfOption(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex);
	bool IsOptionActive(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex);

	bool EnsureBaseline(CvPlayer& kPlayer, const char* szSetType);
	void Reconcile(CvPlayer& kPlayer, const char* szSetType);
	void ReconcileAll(CvPlayer& kPlayer);
	bool ToggleOption(CvPlayer& kPlayer, const char* szSetType, int iOptionIndex, int iSelectedSlot);
	bool ClearSlot(CvPlayer& kPlayer, const char* szSetType, int iSlot);
	void ResetSet(CvPlayer& kPlayer, const char* szSetType);

	void SyncPromotions(CvPlayer& kPlayer, const char* szSetType);
	void OnUnitCreated(CvUnit& kUnit);
	void ApplyTurnEffects(CvPlayer& kPlayer);
}

#endif
