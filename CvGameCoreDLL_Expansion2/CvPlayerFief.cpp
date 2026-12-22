#include "CvGameCoreDLLPCH.h"
#include "CvPlayerFief.h"
#include "CvPlayer.h"
#include "CvGlobals.h"
#include "CvMap.h"
#include "CvPlot.h"
#include "CvUnit.h"
#include "CvGame.h"
#include "CvPromotionRank.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	struct LegacyKey
	{
		std::string sKind;
		std::string sPrefix;
	};

	struct FiefDef
	{
		std::string sType;
		std::string sCivType;
		int iMaxSlots;
		int iValidateImprovement;
		std::string sRankLadder;
		int iMaintainRank;
		std::vector<LegacyKey> vLegacy;
	};

	struct Cache
	{
		bool bLoaded;
		std::vector<FiefDef> vFiefs;
		std::map<std::string, int> mFiefByType;

		Cache() : bLoaded(false) {}
	};

	struct State
	{
		std::map<int, PlayerFief::SlotInfo> mSlots;
	};

	Cache g_cache;

	static std::string GetTextOrEmpty(Database::Results& kResults, const char* szColumn)
	{
		const char* szText = kResults.GetText(szColumn);
		return szText ? std::string(szText) : std::string();
	}

	static std::string TrimLine(const std::string& sValue)
	{
		std::string sOut(sValue);
		while (!sOut.empty() && (sOut[sOut.size() - 1] == '\r' || sOut[sOut.size() - 1] == '\n'))
		{
			sOut.erase(sOut.size() - 1);
		}
		return sOut;
	}

	static std::vector<std::string> Split(const std::string& sValue, char cDelimiter)
	{
		std::vector<std::string> vOut;
		size_t iStart = 0;
		while (true)
		{
			const size_t iPos = sValue.find(cDelimiter, iStart);
			if (iPos == std::string::npos)
			{
				vOut.push_back(sValue.substr(iStart));
				break;
			}
			vOut.push_back(sValue.substr(iStart, iPos - iStart));
			iStart = iPos + 1;
		}
		return vOut;
	}

	static std::string SanitizeValue(const char* szValue)
	{
		std::string sOut = szValue ? szValue : "";
		for (size_t i = 0; i < sOut.size(); ++i)
		{
			const char c = sOut[i];
			if (c == '\r' || c == '\n' || c == '=' || c == '[' || c == ']')
			{
				sOut[i] = ' ';
			}
		}
		if (sOut.size() > 128)
		{
			sOut.resize(128);
		}
		return sOut;
	}

	static int FindFiefIndex(const std::string& sType)
	{
		std::map<std::string, int>::const_iterator it = g_cache.mFiefByType.find(sType);
		return it == g_cache.mFiefByType.end() ? -1 : it->second;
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
		Database::Results kFiefs;
		if (pDB->SelectAll(kFiefs, "PlayerFiefs"))
		{
			while (kFiefs.Step())
			{
				FiefDef kDef;
				kDef.sType = GetTextOrEmpty(kFiefs, "Type");
				kDef.sCivType = GetTextOrEmpty(kFiefs, "CivType");
				kDef.iMaxSlots = kFiefs.GetInt("MaxSlots");
				if (kDef.iMaxSlots < 0)
				{
					kDef.iMaxSlots = 0;
				}
				kDef.iValidateImprovement = -1;
				const std::string sImprovement = GetTextOrEmpty(kFiefs, "ValidateImprovementType");
				if (!sImprovement.empty())
				{
					kDef.iValidateImprovement = GC.getInfoTypeForString(sImprovement.c_str(), true);
					if (kDef.iValidateImprovement < 0)
					{
						// A configured but unresolved improvement invalidates the fief
						// instead of silently disabling the validation.
						kDef.iValidateImprovement = -2;
					}
				}
				kDef.sRankLadder = GetTextOrEmpty(kFiefs, "RankLadder");
				kDef.iMaintainRank = kFiefs.GetInt("MaintainRank");
				if (!kDef.sType.empty())
				{
					g_cache.mFiefByType[kDef.sType] = (int)g_cache.vFiefs.size();
					g_cache.vFiefs.push_back(kDef);
				}
			}
		}
		Database::Results kLegacy;
		if (pDB->SelectAll(kLegacy, "PlayerFief_LegacyKeys"))
		{
			while (kLegacy.Step())
			{
				const int iFief = FindFiefIndex(GetTextOrEmpty(kLegacy, "FiefType"));
				if (iFief < 0)
				{
					continue;
				}
				LegacyKey kKey;
				kKey.sKind = GetTextOrEmpty(kLegacy, "Kind");
				kKey.sPrefix = GetTextOrEmpty(kLegacy, "ScriptPrefix");
				if (!kKey.sPrefix.empty())
				{
					g_cache.vFiefs[iFief].vLegacy.push_back(kKey);
				}
			}
		}
		g_cache.bLoaded = true;
	}

	static const FiefDef* FindFiefForPlayer(CvPlayer& kPlayer, const char* szType)
	{
		if (!szType)
		{
			return nullptr;
		}
		EnsureCache();
		const int iIndex = FindFiefIndex(szType);
		if (iIndex < 0)
		{
			return nullptr;
		}
		const FiefDef& kDef = g_cache.vFiefs[iIndex];
		if (!kDef.sCivType.empty())
		{
			const int iCiv = GC.getInfoTypeForString(kDef.sCivType.c_str(), true);
			if (iCiv < 0 || (int)kPlayer.getCivilizationType() != iCiv)
			{
				return nullptr;
			}
		}
		return &kDef;
	}

	static bool FindScriptSegment(const std::string& sData, const std::string& sPrefix, std::string& sBody)
	{
		if (sPrefix.empty())
		{
			return false;
		}
		size_t iSearch = 0;
		while (true)
		{
			const size_t iPos = sData.find(sPrefix, iSearch);
			if (iPos == std::string::npos)
			{
				return false;
			}
			if (iPos == 0 || sData[iPos - 1] == ';')
			{
				const size_t iStart = iPos + sPrefix.size();
				const size_t iEnd = sData.find(';', iStart);
				sBody = sData.substr(iStart, iEnd == std::string::npos ? std::string::npos : iEnd - iStart);
				return true;
			}
			iSearch = iPos + sPrefix.size();
		}
	}

	static void MigrateLegacy(CvPlayer& kPlayer, const FiefDef& kDef, State& kState)
	{
		const std::string sData = kPlayer.getScriptData();
		if (sData.empty())
		{
			return;
		}
		for (size_t k = 0; k < kDef.vLegacy.size(); ++k)
		{
			std::string sBody;
			if (!FindScriptSegment(sData, kDef.vLegacy[k].sPrefix, sBody))
			{
				continue;
			}
			const std::vector<std::string> vParts = Split(sBody, '|');
			for (size_t p = 0; p < vParts.size(); ++p)
			{
				if (vParts[p].empty())
				{
					continue;
				}
				const std::vector<std::string> vFields = Split(vParts[p], ',');
				if (vFields.size() < 9)
				{
					continue;
				}
				const int iSlot = atoi(vFields[0].c_str());
				if (iSlot < 1 || iSlot > kDef.iMaxSlots)
				{
					continue;
				}
				PlayerFief::SlotInfo kSlot;
				kSlot.iSlot = iSlot;
				kSlot.sCountyKey = SanitizeValue(vFields[1].c_str());
				kSlot.sJunKey = SanitizeValue(vFields[2].c_str());
				kSlot.iPlotX = atoi(vFields[3].c_str());
				kSlot.iPlotY = atoi(vFields[4].c_str());
				kSlot.iFounder = atoi(vFields[5].c_str());
				kSlot.iFounderType = atoi(vFields[6].c_str());
				kSlot.sState = SanitizeValue(vFields[7].c_str());
				if (kSlot.sState.empty())
				{
					kSlot.sState = "NORMAL";
				}
				kSlot.iLostTurn = atoi(vFields[8].c_str());
				kState.mSlots[iSlot] = kSlot;
			}
		}
	}

	static std::map<std::string, State> ParseStates(const std::string& sData)
	{
		std::map<std::string, State> kStates;
		if (sData.empty())
		{
			return kStates;
		}
		std::istringstream kStream(sData);
		std::string sLine;
		std::string sFief;
		int iSlot = -1;
		bool bVersionOk = false;
		bool bInFief = false;
		bool bInSlot = false;
		while (std::getline(kStream, sLine))
		{
			sLine = TrimLine(sLine);
			if (!bVersionOk)
			{
				if (sLine == "v1")
				{
					bVersionOk = true;
				}
				continue;
			}
			if (sLine.size() >= 3 && sLine[0] == '[' && sLine[sLine.size() - 1] == ']')
			{
				const std::string sHeader = sLine.substr(1, sLine.size() - 2);
				if (sHeader == "end")
				{
					if (bInSlot)
					{
						bInSlot = false;
						iSlot = -1;
					}
					else if (bInFief)
					{
						bInFief = false;
						sFief.clear();
					}
				}
				else if (sHeader.compare(0, 5, "FIEF:") == 0)
				{
					sFief = sHeader.substr(5);
					bInFief = true;
					bInSlot = false;
					iSlot = -1;
					kStates[sFief];
				}
				else if (sHeader.compare(0, 5, "SLOT:") == 0 && bInFief)
				{
					iSlot = atoi(sHeader.substr(5).c_str());
					if (iSlot >= 1)
					{
						PlayerFief::SlotInfo kSlot;
						kSlot.iSlot = iSlot;
						kStates[sFief].mSlots[iSlot] = kSlot;
						bInSlot = true;
					}
				}
				continue;
			}
			if (!bInSlot || iSlot < 1)
			{
				continue;
			}
			const size_t iEq = sLine.find('=');
			if (iEq == std::string::npos)
			{
				continue;
			}
			const std::string sKey = sLine.substr(0, iEq);
			const std::string sValue = sLine.substr(iEq + 1);
			PlayerFief::SlotInfo& kSlot = kStates[sFief].mSlots[iSlot];
			if (sKey == "county")
			{
				kSlot.sCountyKey = SanitizeValue(sValue.c_str());
			}
			else if (sKey == "jun")
			{
				kSlot.sJunKey = SanitizeValue(sValue.c_str());
			}
			else if (sKey == "x")
			{
				kSlot.iPlotX = atoi(sValue.c_str());
			}
			else if (sKey == "y")
			{
				kSlot.iPlotY = atoi(sValue.c_str());
			}
			else if (sKey == "founder")
			{
				kSlot.iFounder = atoi(sValue.c_str());
			}
			else if (sKey == "founderType")
			{
				kSlot.iFounderType = atoi(sValue.c_str());
			}
			else if (sKey == "state")
			{
				kSlot.sState = SanitizeValue(sValue.c_str());
				if (kSlot.sState.empty())
				{
					kSlot.sState = "NORMAL";
				}
			}
			else if (sKey == "lost")
			{
				kSlot.iLostTurn = atoi(sValue.c_str());
			}
		}
		return kStates;
	}

	static std::string SerializeStates(const std::map<std::string, State>& kStates)
	{
		std::ostringstream kOut;
		kOut << "v1\n";
		for (std::map<std::string, State>::const_iterator it = kStates.begin(); it != kStates.end(); ++it)
		{
			kOut << "[FIEF:" << it->first << "]\n";
			for (std::map<int, PlayerFief::SlotInfo>::const_iterator itSlot = it->second.mSlots.begin(); itSlot != it->second.mSlots.end(); ++itSlot)
			{
				const PlayerFief::SlotInfo& kSlot = itSlot->second;
				kOut << "[SLOT:" << itSlot->first << "]\n";
				kOut << "county=" << kSlot.sCountyKey << "\n";
				kOut << "jun=" << kSlot.sJunKey << "\n";
				kOut << "x=" << kSlot.iPlotX << "\n";
				kOut << "y=" << kSlot.iPlotY << "\n";
				kOut << "founder=" << kSlot.iFounder << "\n";
				kOut << "founderType=" << kSlot.iFounderType << "\n";
				kOut << "state=" << kSlot.sState << "\n";
				kOut << "lost=" << kSlot.iLostTurn << "\n";
				kOut << "[end]\n";
			}
			kOut << "[end]\n";
		}
		return kOut.str();
	}

	static State* EnsureState(CvPlayer& kPlayer, const FiefDef& kDef, std::map<std::string, State>& kStates, bool& bCreated)
	{
		std::map<std::string, State>::iterator it = kStates.find(kDef.sType);
		if (it != kStates.end())
		{
			bCreated = false;
			return &it->second;
		}
		State kState;
		MigrateLegacy(kPlayer, kDef, kState);
		kStates[kDef.sType] = kState;
		bCreated = true;
		return &kStates[kDef.sType];
	}

	static void SaveStates(CvPlayer& kPlayer, const std::map<std::string, State>& kStates)
	{
		kPlayer.setPlayerFiefState(SerializeStates(kStates));
	}

	static void SanitizeSlot(const FiefDef& kDef, PlayerFief::SlotInfo& kSlot)
	{
		kSlot.sCountyKey = SanitizeValue(kSlot.sCountyKey.c_str());
		kSlot.sJunKey = SanitizeValue(kSlot.sJunKey.c_str());
		kSlot.sState = SanitizeValue(kSlot.sState.c_str());
		if (kSlot.sState.empty())
		{
			kSlot.sState = "NORMAL";
		}
		if (kSlot.iLostTurn < 0)
		{
			kSlot.iLostTurn = 0;
		}
		if (kSlot.iSlot < 1 || kSlot.iSlot > kDef.iMaxSlots)
		{
			kSlot.iSlot = -1;
		}
	}

	static bool IsValidSlot(const FiefDef& kDef, int iSlot)
	{
		return iSlot >= 1 && iSlot <= kDef.iMaxSlots;
	}
}

void PlayerFief::ResetCache()
{
	g_cache = Cache();
}

int PlayerFief::GetMaxSlots(CvPlayer& kPlayer, const char* szType)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	return pDef ? pDef->iMaxSlots : 0;
}

int PlayerFief::GetCount(CvPlayer& kPlayer, const char* szType)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (bCreated)
	{
		SaveStates(kPlayer, kStates);
	}
	int iCount = 0;
	for (std::map<int, SlotInfo>::const_iterator it = pState->mSlots.begin(); it != pState->mSlots.end(); ++it)
	{
		if (IsValidSlot(*pDef, it->first))
		{
			++iCount;
		}
	}
	return iCount;
}

std::vector<PlayerFief::SlotInfo> PlayerFief::GetSlots(CvPlayer& kPlayer, const char* szType)
{
	std::vector<SlotInfo> vOut;
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return vOut;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (bCreated)
	{
		SaveStates(kPlayer, kStates);
	}
	for (std::map<int, SlotInfo>::const_iterator it = pState->mSlots.begin(); it != pState->mSlots.end(); ++it)
	{
		if (IsValidSlot(*pDef, it->first))
		{
			vOut.push_back(it->second);
		}
	}
	return vOut;
}

bool PlayerFief::GetSlot(CvPlayer& kPlayer, const char* szType, int iSlot, SlotInfo& kOut)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef || !IsValidSlot(*pDef, iSlot))
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (bCreated)
	{
		SaveStates(kPlayer, kStates);
	}
	std::map<int, SlotInfo>::const_iterator it = pState->mSlots.find(iSlot);
	if (it == pState->mSlots.end())
	{
		return false;
	}
	kOut = it->second;
	return true;
}

bool PlayerFief::SetSlot(CvPlayer& kPlayer, const char* szType, const SlotInfo& kSlot)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef || !IsValidSlot(*pDef, kSlot.iSlot))
	{
		return false;
	}
	SlotInfo kCopy = kSlot;
	SanitizeSlot(*pDef, kCopy);
	if (kCopy.iSlot < 1)
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	pState->mSlots[kCopy.iSlot] = kCopy;
	SaveStates(kPlayer, kStates);
	return true;
}

bool PlayerFief::ClearSlot(CvPlayer& kPlayer, const char* szType, int iSlot)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef || !IsValidSlot(*pDef, iSlot))
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	const bool bExisted = pState->mSlots.erase(iSlot) > 0;
	if (bCreated || bExisted)
	{
		SaveStates(kPlayer, kStates);
	}
	return bExisted;
}

int PlayerFief::FindSlotByFounder(CvPlayer& kPlayer, const char* szType, int iUnit)
{
	if (iUnit < 0)
	{
		return 0;
	}
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return 0;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	if (bCreated)
	{
		SaveStates(kPlayer, kStates);
	}
	for (std::map<int, SlotInfo>::const_iterator it = pState->mSlots.begin(); it != pState->mSlots.end(); ++it)
	{
		if (IsValidSlot(*pDef, it->first) && it->second.iFounder == iUnit)
		{
			return it->first;
		}
	}
	return 0;
}

namespace
{
	static void EnsureFiefRank(CvPlayer& kPlayer, const FiefDef& kDef, PlayerFief::SlotInfo& kSlot, bool& bChanged)
	{
		if (kDef.iMaintainRank <= 0 || kDef.sRankLadder.empty() || kSlot.iFounder < 0)
		{
			return;
		}
		CvUnit* pUnit = kPlayer.getUnit(kSlot.iFounder);
		if (!pUnit)
		{
			return;
		}
		if (kSlot.iFounderType > 0 && (int)pUnit->getUnitType() != kSlot.iFounderType)
		{
			return;
		}
		const int iRank = PromotionRank::GetRank(*pUnit, kDef.sRankLadder.c_str());
		if (iRank < kDef.iMaintainRank)
		{
			if (PromotionRank::GrantRank(*pUnit, kDef.sRankLadder.c_str(), kDef.iMaintainRank, PromotionRank::REASON_GRANT))
			{
				bChanged = true;
			}
		}
	}

	static void RevokeFiefRank(CvPlayer& kPlayer, const FiefDef& kDef, PlayerFief::SlotInfo& kSlot, bool& bChanged)
	{
		if (kDef.iMaintainRank <= 0 || kDef.sRankLadder.empty() || kSlot.iFounder < 0)
		{
			return;
		}
		CvUnit* pUnit = kPlayer.getUnit(kSlot.iFounder);
		if (!pUnit)
		{
			return;
		}
		if (kSlot.iFounderType > 0 && (int)pUnit->getUnitType() != kSlot.iFounderType)
		{
			return;
		}
		const int iRank = PromotionRank::GetRank(*pUnit, kDef.sRankLadder.c_str());
		if (iRank >= kDef.iMaintainRank)
		{
			if (PromotionRank::RevokeRank(*pUnit, kDef.sRankLadder.c_str(), kDef.iMaintainRank, PromotionRank::REASON_REVOKE))
			{
				bChanged = true;
			}
		}
	}
}

void PlayerFief::ValidateAll(CvPlayer& kPlayer)
{
	if (!kPlayer.isAlive() || kPlayer.isMinorCiv() || kPlayer.isBarbarian())
	{
		return;
	}
	EnsureCache();
	for (size_t i = 0; i < g_cache.vFiefs.size(); ++i)
	{
		const FiefDef& kDef = g_cache.vFiefs[i];
		if (kDef.iValidateImprovement == -1 && kDef.iMaintainRank <= 0)
		{
			continue;
		}
		if (!FindFiefForPlayer(kPlayer, kDef.sType.c_str()))
		{
			continue;
		}
		Validate(kPlayer, kDef.sType.c_str());
	}
}

bool PlayerFief::Validate(CvPlayer& kPlayer, const char* szType)
{
	const FiefDef* pDef = FindFiefForPlayer(kPlayer, szType);
	if (!pDef)
	{
		return false;
	}
	std::map<std::string, State> kStates = ParseStates(kPlayer.getPlayerFiefState());
	bool bCreated = false;
	State* pState = EnsureState(kPlayer, *pDef, kStates, bCreated);
	bool bChanged = false;
	const int iTurn = GC.getGame().getGameTurn();
	for (std::map<int, PlayerFief::SlotInfo>::iterator it = pState->mSlots.begin();
		it != pState->mSlots.end(); ++it)
	{
		if (!IsValidSlot(*pDef, it->first))
		{
			continue;
		}
		PlayerFief::SlotInfo& kSlot = it->second;
		std::string sNewState = "NORMAL";
		CvPlot* pPlot = GC.getMap().plot(kSlot.iPlotX, kSlot.iPlotY);
		if (!pPlot || (int)pPlot->getOwner() != kPlayer.GetID())
		{
			sNewState = "LOST";
		}
		else if (pDef->iValidateImprovement == -2
			|| (pDef->iValidateImprovement >= 0
				&& (int)pPlot->getImprovementType() != pDef->iValidateImprovement))
		{
			sNewState = "LOST";
		}
		else if (pPlot->IsImprovementPillaged())
		{
			sNewState = "PILLAGED";
		}
		if (sNewState != kSlot.sState)
		{
			kSlot.sState = sNewState;
			kSlot.iLostTurn = (sNewState == "LOST") ? iTurn : 0;
			bChanged = true;
		}
		if (kSlot.sState == "LOST")
		{
			RevokeFiefRank(kPlayer, *pDef, kSlot, bChanged);
		}
		else if (kSlot.sState == "NORMAL")
		{
			EnsureFiefRank(kPlayer, *pDef, kSlot, bChanged);
		}
	}
	if (bCreated || bChanged)
	{
		SaveStates(kPlayer, kStates);
	}
	if (bChanged)
	{
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_PlayerFiefChanged, (int)kPlayer.GetID(), pDef->sType.c_str());
	}
	return bChanged;
}
