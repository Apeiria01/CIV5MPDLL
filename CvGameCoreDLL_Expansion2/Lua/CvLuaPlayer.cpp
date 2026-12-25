/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */
//+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//!	 \file		CvLuaPlayer.cpp
//!  \brief     Private implementation to CvLuaPlayer.
//!
//!		This file includes the implementation for a Lua Player instance.
//!
//+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
#include <CvGameCoreDLLPCH.h>
#include "CvLuaSupport.h"
#include "CvLuaCity.h"
#include "CvLuaPlayer.h"
#include "../CvBarbarianTribes.h"
#include "../CvPromotionRank.h"
#include "../CvBuildingCityAura.h"
#include "../CvPlayerChronicle.h"
#include "../CvPolicySlots.h"
#include "../CvPlayerFief.h"
#include "../CvPlayerRelic.h"
#include "../CvModEvents.h"
#include "CvLuaMajorCivIndex.h"
#include "CvLuaPlot.h"
#include "CvLuaUnit.h"
#include "CvLuaDeal.h"
#include "../CvDiplomacyAI.h"
#if defined(MOD_API_LUA_EXTENSIONS)
#include "../CvEconomicAI.h"
#include "../CvMilitaryAI.h"
#endif
#include "../CvMinorCivAI.h"
#include "../CvDealClasses.h"
#include "../CvDealAI.h"
#include "../CvGameCoreUtils.h"
#include "../CvInternalGameCoreUtils.h"
#include "ICvDLLUserInterface.h"
#include "CvDllInterfaces.h"


#include "NetworkMessageUtil.h"

// include this last to turn warnings into errors for code analysis
#include "LintFree.h"
#include <ctime>
#include <FunctionsRef.h>

//Utility macro for registering methods
#define Method(Name)			\
	lua_pushcclosure(L, l##Name, 0);	\
	lua_setfield(L, t, #Name);

// CvLuaIsMajorCivIndex for the Player bindings (defined with it below)
static bool IsLuaMajorCivIndex(lua_State* L, PlayerTypes eMajor, const char* szFunction);
static bool IsLuaCivPlayerIndex(lua_State* L, PlayerTypes ePlayer, const char* szFunction);

bool CvLuaIsMajorCivIndex(lua_State* L, PlayerTypes eMajor, const char* szClass, const char* szFunction)
{
	if (eMajor >= 0 && eMajor < MAX_MAJOR_CIVS)
		return true;

	static int s_iNumLogged = 0;
	const int iMaxLogged = 20;
	if (s_iNumLogged < iMaxLogged)
	{
		s_iNumLogged++;
		// Level 2: the binding's C wrapper was called from the script that made the call.
		luaL_where(L, 2);
		const char* szWhere = lua_tostring(L, -1);
		CUSTOMLOG("%s.%s: %d is not a major civ index (0 to %d); call refused, called from %s%s", szClass, szFunction, (int)eMajor, MAX_MAJOR_CIVS - 1,
			(szWhere && *szWhere) ? szWhere : "(unknown)", (s_iNumLogged == iMaxLogged) ? " (later refusals are not logged)" : "");
		lua_pop(L, 1);
	}
	return false;
}

static bool IsLuaMajorCivIndex(lua_State* L, PlayerTypes eMajor, const char* szFunction)
{
	return CvLuaIsMajorCivIndex(L, eMajor, "Player", szFunction);
}
// The sibling of CvLuaIsMajorCivIndex for functions whose check is ePlayer < MAX_CIV_PLAYERS: city states pass, the
// barbarians (MAX_CIV_PLAYERS) and NO_PLAYER do not. Same refusal log, first 20 calls.
static bool IsLuaCivPlayerIndex(lua_State* L, PlayerTypes ePlayer, const char* szFunction)
{
	if (ePlayer >= 0 && ePlayer < MAX_CIV_PLAYERS)
		return true;

	static int s_iNumLogged = 0;
	if (s_iNumLogged < 20)
	{
		s_iNumLogged++;
		luaL_where(L, 2);
		const char* szWhere = lua_tostring(L, -1);
		CUSTOMLOG("Player.%s: %d is not a civ player index (0 to %d); call refused, called from %s", szFunction, (int)ePlayer,
			MAX_CIV_PLAYERS - 1, (szWhere && *szWhere) ? szWhere : "(unknown)");
		lua_pop(L, 1);
	}
	return false;
}

void CvLuaPlayer::RegistStaticFunctions() {
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAcquireCity);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAddCityName);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAddNotification);

	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeNumWorldWonders);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeBaseBuildingGoldMaintenance);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeNewCityExtraPopulation);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeGold);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeJONSCulturePerTurnForFree);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeJONSCulturePerTurnFromMinorCivs);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeJONSCulture);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeFaith);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeExtraHappinessPerCity);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeUnhappinessFromUnits);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeHappinessPerGarrisonedUnit);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeHappinessPerTradeRoute);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeBarbarianCombatBonus);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeGarrisonedCityRangeStrikeModifier);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeAlwaysSeeBarbCampsCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeAnarchyNumTurns);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeAdvancedStartPoints);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeGoldenAgeProgressMeter);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeNumGoldenAges);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeGoldenAgeTurns);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeNumUnitGoldenAges);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeGoldPerUnitTimes100);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeFreePromotionCount);

	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChooseFreeTechs);

	REGIST_STATIC_FUNCTION(CvLuaPlayer::lInitUnit);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lInitCity);

	REGIST_STATIC_FUNCTION(CvLuaPlayer::lKillCities);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lKillUnits);

	REGIST_STATIC_FUNCTION(CvLuaPlayer::lRaze);

	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNumWondersBeatenTo);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetFaithPurchaseType);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetFaithPurchaseIndex);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetBaseBuildingGoldMaintenance);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetGreatGeneralCombatBonus);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetStartingPlot);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetGold);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetJONSCulture);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetFaith);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetHappiness);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetHappinessPerGarrisonedUnit);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetHappinessPerTradeRoute);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetBarbarianCombatBonus);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetAlwaysSeeBarbCampsCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetPolicyBranchUnlocked);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetHasPolicy);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetAnarchyNumTurns);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetAdvancedStartPoints);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetGoldenAgeProgressMeter);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNumGoldenAges);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetConscriptCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetMinorCivUniqueUnit);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetEconomicAidAutoRenew);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lTryBuyFoodFromVenice);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetLastVeniceBuyFoodTurn);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeMinorCivFriendshipWithMajor);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetPersonalityType);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetOption);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetPlayable);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetResearchingTech);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetCombatExperience);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNavalCombatExperience);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetReplayDataValue);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetScriptData);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNumPlotsBought);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNumFreeTechs);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNumFreePolicies);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNumFreeTenets);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNumFreeGreatPeople);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNumMayaBoosts);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNumFaithGreatPeople);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetEmbarkedGraphicOverride);
	
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeUUFromExtra);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeUBFromExtra);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeUIFromExtra);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoVassalRankUp);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetVassalRankUpGold);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoVassalGift);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetVassalGiftOptionCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetVassalGiftOptionField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoVassalGiftOption);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoVassalProtect);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoVassalMediate);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lProposeVassalPeace);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAcceptVassalPeaceCounter);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetPendingVassalInvite);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lResolveVassalInvite);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lCanRequestSubmission);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lRequestVassalSubmission);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lCanSurrenderTo);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSurrenderTo);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetPendingWarOrder);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lResolveWarOrder);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSubmitVassalMemorial);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lIsSuzerainCiv);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetPendingDecreeCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetPendingDecreeField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lResolveDecree);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lIssueDecree);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lCanIssueDecree);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetVassalTitle);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetConcubineCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetConcubineField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetConcubineRank);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetEmpress);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetEmpress);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lFavorConcubine);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGiftConcubine);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetConcubineGiftGold);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetConcubineFavor);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lIsConcubineHostage);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDethroneEmpress);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetConcubineWish);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSatisfyConcubineWish);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lCanSatisfyConcubineWish);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lCanRestoreConcubineHomeland);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lRestoreConcubineHomeland);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetOfficialField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetOfficialCandidateCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetOfficialCandidateField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAppointOfficial);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDismissOfficial);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lRemoveOfficialCandidate);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetOfficialExamStart);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetOfficialExamCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lClearOfficialExam);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lCreateProvince);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetCityProvince);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetCityProvince);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceCityCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAppointProvinceOfficial);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDismissProvinceOfficial);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceTreasury);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceTreasuryCap);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceAutonomy);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetProvinceAutonomy);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lIsCapitalProvince);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetNationalStrategy);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetNationalStrategy);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceChronicleCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceChronicleField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceChronicleEventCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceChronicleEventField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceQueueCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceQueueField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAddProvinceQueueItem);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lRemoveProvinceQueueItem);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lClearProvinceQueue);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceGarrisonCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceGarrisonTarget);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceMissionField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceMissionFieldAt);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceMissionCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetProvinceMission);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lRemoveProvinceMissionAt);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lClearProvinceMission);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lLaunchGlobalRaidMissions);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lReinforceAllWarProvinces);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lLevyProvinceGarrison);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lReturnProvinceGarrison);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceLevyCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetOfficialAutonomy);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetOfficialAutonomy);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetMemorialBacklog);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetMemorialAdvice);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceWar);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceMobilization);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetProvinceMobilization);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceBorder);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetProvinceBorder);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lOrderLevyToProvince);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lOrderLevyRally);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDispatchSupportToProvince);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceReportCount);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetProvinceReportField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAutoFillProvinceProduction);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDepositProvinceTreasury);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSpendProvinceTreasury);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetOfficialAdvicePost);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetOfficialAdviceTurn);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lResolveOfficialAdvice);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetOfficialEffectPercent);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetConcubineTemplateField);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lTryReleaseVassal);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lForceReleaseVassal);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lKeepVassal);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAcceptVassalPeaceCounterEx);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGiftUnitToVassal);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSpawnUnitForVassal);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lOrderVassalJoinWar);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoEmbargoMonopoly);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDenounceTarget);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lOrderPermanentAllyCityStatesWar);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoTradeBlock);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lProposePeaceDemand);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lProposePeaceDemandWithCity);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAcceptPeaceCounter);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lPunishVassal);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoReturnCityToVassal);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoReturnCityToVassalByID);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lResolveVassalMemorial);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lGetMemorialDefault);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetMemorialDefault);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoVassalAid);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetVassalCourtPolicy);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoVassalPunish);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAddVassalWonderToPool);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lRemoveVassalWonderFromPool);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lRequestVassalWonder);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lApproveVassalWonderRequest);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetWonderRequestCondition);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoInviteVassal);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoSubjugate);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lHasVassalPunishRight);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoDaoGrace);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lAddDaoUC);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lHasDaoPerk);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lPurchaseDaoBelief);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSubmitPrayer);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lResolvePrayer);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChoosePrayerTech);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoEmbargoResource);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoFengshan);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoQifeng);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoRangzai);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoTianfa);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lDoMandateVictory);

	REGIST_STATIC_FUNCTION(CvLuaPlayer::lSetLostUC);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeFreeBuildingCount);

	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeNumCropsTotalTimes100);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeNumCropsUsed);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeNumArmeeTotalTimes100);
	REGIST_STATIC_FUNCTION(CvLuaPlayer::lChangeNumArmeeUsed);
}

//------------------------------------------------------------------------------
void CvLuaPlayer::Register(lua_State* L)
{
	FLua::Details::CCallWithErrorHandling(L, pRegister);
}
//------------------------------------------------------------------------------
void CvLuaPlayer::PushMethods(lua_State* L, int t)
{
	Method(SendAndExecuteLuaFunction);
	Method(SendAndExecuteLuaFunctionPostpone);

	Method(InitCity);
	Method(AcquireCity);
	Method(KillCities);

	Method(GetNewCityName);
#if defined(MOD_API_LUA_EXTENSIONS)
	Method(IsCityNameValid);
#endif

	Method(InitUnit);
	Method(InitUnitWithNameOffset);
	Method(DisbandUnit);
	Method(AddFreeUnit);

	Method(ChooseTech);

#if defined(MOD_API_LUA_EXTENSIONS)
	Method(GetSpecificUnitType);
	Method(GetSpecificBuildingType);
#endif

	Method(KillUnits);
	Method(IsHuman);
	Method(IsBarbarian);
	Method(GetName);
	Method(GetNameKey);
	Method(GetNickName);
	Method(GetCivilizationDescription);
	Method(GetCivilizationDescriptionKey);
	Method(GetCivilizationShortDescription);
	Method(GetCivilizationShortDescriptionKey);
	Method(GetCivilizationAdjective);
	Method(GetCivilizationAdjectiveKey);
	Method(IsWhiteFlag);
	Method(GetStateReligionName);
	Method(GetStateReligionKey);
	Method(GetWorstEnemyName);
	Method(GetArtStyleType);

	Method(CountCityFeatures);
	Method(CountNumBuildings);

	Method(GetNumWorldWonders);
	Method(ChangeNumWorldWonders);
	Method(GetNumWondersBeatenTo);
	Method(SetNumWondersBeatenTo);

	Method(IsCapitalConnectedToCity);
#if defined(MOD_API_LUA_EXTENSIONS)
	Method(IsPlotConnectedToPlot);
#endif

	Method(IsTurnActive);
	Method(IsSimultaneousTurns);

	Method(FindNewCapital);
	Method(CanRaze);
	Method(Raze);
	Method(Disband);

	Method(CanReceiveGoody);
	Method(ReceiveGoody);
	Method(DoGoody);
	Method(CanGetGoody);

	Method(CanFound);
	Method(Found);

	Method(CanTrain);
	Method(CanConstruct);
	Method(CanCreate);
	Method(CanPrepare);
	Method(CanMaintain);

	Method(IsCanPurchaseAnyCity);
	Method(GetFaithPurchaseType);
	Method(SetFaithPurchaseType);
	Method(GetFaithPurchaseIndex);
	Method(SetFaithPurchaseIndex);

	Method(IsProductionMaxedUnitClass);
	Method(IsProductionMaxedBuildingClass);
	Method(IsProductionMaxedProject);
	Method(GetUnitProductionNeeded);
	Method(GetBuildingProductionNeeded);
	Method(GetProjectProductionNeeded);

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_PROCESS_STOCKPILE)
	Method(GetMaxStockpile);
#endif

	Method(HasReadyUnit);
	Method(GetFirstReadyUnit);
	Method(GetFirstReadyUnitPlot);

	Method(HasBusyUnit);
	Method(HasBusyMovingUnit);

	Method(GetBuildingClassPrereqBuilding);

	Method(RemoveBuildingClass);

	Method(CanBuild);
	Method(IsBuildBlockedByFeature);
	Method(GetBestRoute);
	Method(GetImprovementUpgradeRate);

	Method(CalculateTotalYield);

	Method(CalculateUnitCost);
	Method(CalculateUnitSupply);

	Method(GetNumMaintenanceFreeUnits);

	Method(GetBuildingGoldMaintenance);
	Method(SetBaseBuildingGoldMaintenance);
	Method(ChangeBaseBuildingGoldMaintenance);

	Method(GetImprovementGoldMaintenance);
	Method(CalculateGoldRate);
	Method(CalculateGoldRateTimes100);
	Method(GetEconomicAidExpensePerTurn);
	Method(GetTradableGoldRate);
	Method(CalculateGrossGoldTimes100);
	Method(CalculateInflatedCosts);
	Method(CalculateResearchModifier);
	Method(IsResearch);
	Method(CanEverResearch);
	Method(CanResearch);
	Method(CanResearchForFree);
	Method(GetCurrentResearch);
	Method(IsCurrentResearchRepeat);
	Method(IsNoResearchAvailable);
	Method(GetResearchTurnsLeft);
	Method(GetResearchCost);
	Method(GetResearchProgress);
	Method(GetResearchProgressExceptOverflow);
	Method(GetResearchThresholdMod);

	Method(UnitsRequiredForGoldenAge);
	Method(UnitsGoldenAgeCapable);
	Method(UnitsGoldenAgeReady);
	Method(GreatGeneralThreshold);
	Method(GreatAdmiralThreshold);
	Method(SpecialistYield);
	Method(SetGreatGeneralCombatBonus);
	Method(GetGreatGeneralCombatBonus);

	Method(GetStartingPlot);
	Method(SetStartingPlot);
	Method(GetTotalPopulation);
	Method(GetAveragePopulation);
	Method(GetRealPopulation);

	Method(GetNewCityExtraPopulation);
	Method(ChangeNewCityExtraPopulation);

	Method(GetTotalLand);
	Method(GetTotalLandScored);

	Method(GetGold);
	Method(SetGold);
	Method(ChangeGold);
	Method(CalculateGrossGold);
	Method(GetLifetimeGrossGold);
	Method(GetGoldFromCitiesTimes100);
	Method(GetGoldFromCitiesMinusTradeRoutesTimes100);
	Method(GetGoldPerTurnFromDiplomacy);
	Method(GetCityConnectionRouteGoldTimes100);
	Method(GetCityConnectionGold);
	Method(GetCityConnectionGoldTimes100);
	Method(GetGoldPerTurnFromReligion);
	Method(GetGoldPerTurnFromTradeRoutes);
	Method(GetGoldPerTurnFromTradeRoutesTimes100);
	Method(GetGoldPerTurnFromTraits);

	// Culture

	Method(GetTotalJONSCulturePerTurn);

	Method(GetJONSCulturePerTurnFromCities);

	Method(GetJONSCulturePerTurnFromExcessHappiness);
	Method(GetJONSCulturePerTurnFromTraits);

	Method(GetCultureWonderMultiplier);

	Method(GetJONSCulturePerTurnForFree);
	Method(ChangeJONSCulturePerTurnForFree);

	Method(GetJONSCulturePerTurnFromMinorCivs);
	Method(ChangeJONSCulturePerTurnFromMinorCivs);
	Method(GetCulturePerTurnFromMinorCivs);
	Method(GetCulturePerTurnFromMinor);

	Method(GetCulturePerTurnFromReligion);
	Method(GetCulturePerTurnFromBonusTurns);
	Method(GetCultureCityModifier);

	Method(GetJONSCulture);
	Method(SetJONSCulture);
	Method(ChangeJONSCulture);

	Method(GetJONSCultureEverGenerated);

	Method(GetGoldenAgePointPerTurnFromReligion);
	Method(GetGoldenAgePointPerTurnFromTraits);
	Method(GetGoldenAgePointPerTurnFromCitys);

	Method(GetLastTurnLifetimeCulture);
	Method(GetInfluenceOn);
	Method(GetLastTurnInfluenceOn);
	Method(GetInfluencePerTurn);
	Method(GetInfluenceLevel);
	Method(GetInfluenceTrend);
	Method(GetTurnsToInfluential);
	Method(GetNumCivsInfluentialOn);
	Method(GetNumCivsToBeInfluentialOn);
	Method(GetInfluenceTradeRouteScienceBonus);
	Method(GetInfluenceCityStateSpyRankBonus);
	Method(GetInfluenceMajorCivSpyRankBonus);
	Method(GetInfluenceSpyRankTooltip);
	Method(GetTourism);
	Method(GetTourismModifierWith);
	Method(GetTourismModifierWithTooltip);
	Method(GetPublicOpinionType);
	Method(GetPublicOpinionPreferredIdeology);
	Method(GetPublicOpinionTooltip);
	Method(GetPublicOpinionUnhappiness);
	Method(GetPublicOpinionUnhappinessTooltip);
#if defined(MOD_API_LUA_EXTENSIONS)
	Method(ChangeInfluenceOnAllPlayers);
	Method(ChangeInfluenceOnPlayer);
#endif

#if defined(MOD_API_LUA_EXTENSIONS)
	Method(DoSwapGreatWorks);
#endif
	Method(HasAvailableGreatWorkSlot);
	Method(GetCityOfClosestGreatWorkSlot);
	Method(GetBuildingOfClosestGreatWorkSlot);
	Method(GetNextDigCompletePlot);
	Method(GetWrittenArtifactCulture);
	Method(GetNumGreatWorks);
	Method(GetNumGreatWorkSlots);

	// Faith

	Method(GetFaith);
	Method(SetFaith);
	Method(ChangeFaith);
	Method(GetTotalFaithPerTurn);
	Method(GetFaithPerTurnFromCities);
	Method(GetFaithPerTurnFromMinorCivs);
	Method(GetFaithPerTurnFromReligion);
	Method(HasCreatedPantheon);
	Method(GetBeliefInPantheon);
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_RELIGION)
	Method(GetBeliefsInPantheon);
#endif
	Method(HasCreatedReligion);
	Method(CanCreatePantheon);
	Method(GetReligionCreatedByPlayer);
	Method(GetFoundedReligionEnemyCityCombatMod);
	Method(GetFoundedReligionFriendlyCityCombatMod);
	Method(GetMinimumFaithNextGreatProphet);
	Method(HasReligionInMostCities);
	Method(DoesUnitPassFaithPurchaseCheck);

	// Happiness

	Method(GetHappiness);
	Method(SetHappiness);

	Method(GetExcessHappiness);
	Method(IsEmpireUnhappy);
	Method(IsEmpireVeryUnhappy);
	Method(IsEmpireSuperUnhappy);

	Method(GetHappinessFromPolicies);
	Method(GetHappinessFromCities);
	Method(GetHappinessFromBuildings);

	Method(GetExtraHappinessPerCity);
	Method(ChangeExtraHappinessPerCity);

	Method(GetHappinessFromResources);
	Method(GetHappinessFromResourceVariety);
	Method(GetCSLuxuryHappinessModifier);
	Method(GetCSLuxuryHappinessValue);
	Method(GetTotalLuxuryHappinessModifier);
	Method(GetTotalLuxuryHappinessValue);
	Method(GetCrossContinentRouteUnhappinessReduction);
	Method(GetCityStateSpecialistPointRate);
	Method(GetCSUAGreatPersonRateModifierFromGreatWorks);
	Method(GetCSUAFaithRefundPerDonationPercent);
	Method(HasCSUAGoldDonationGamble);
	Method(GetCSUACityAttackIgnoreBuildingDefensePercent);
	Method(GetCSUAWoundedFixedDamage);
	Method(GetCSUAImmigrationRateModifier);
	Method(GetCSUAEmigrationRateModifier);
	Method(GetCSUACultureVictoryProgressModifier);
	Method(RefreshCSAlliesFriends);
	Method(GetExtraHappinessPerLuxury);
	Method(GetHappinessFromReligion);
	Method(GetHappinessFromNaturalWonders);
	Method(GetHappinessFromLeagues);

	Method(GetUnhappiness);
	Method(GetUnhappinessForecast);

	Method(GetUnhappinessFromCityForUI);

	Method(GetUnhappinessFromCorruption);
	Method(GetUnhappinessFromCapturedCityCount);
	Method(GetUnhappinessFromCityPopulation);
	Method(GetUnhappinessFromCitySpecialists);
	Method(GetUnhappinessFromOccupiedCities);
	Method(GetUnhappinessFromCityCount);
	Method(GetUnhappinessFromCorruption);
	Method(GetUnhappinessFromPuppetCityPopulation);
	Method(GetUnhappinessFromPublicOpinion);
	Method(GetUnhappinessFromUnits);
	Method(ChangeUnhappinessFromUnits);

	Method(GetUnhappinessMod);
	Method(GetCityCountUnhappinessMod);
	Method(GetOccupiedPopulationUnhappinessMod);
	Method(GetCapitalUnhappinessMod);
	Method(GetTraitCityUnhappinessMod);
	Method(GetTraitPopUnhappinessMod);
	Method(IsHalfSpecialistUnhappiness);

	Method(GetHappinessPerGarrisonedUnit);
	Method(SetHappinessPerGarrisonedUnit);
	Method(ChangeHappinessPerGarrisonedUnit);

	Method(GetHappinessFromTradeRoutes);
	Method(GetHappinessPerTradeRoute);
	Method(SetHappinessPerTradeRoute);
	Method(ChangeHappinessPerTradeRoute);

	Method(GetCityConnectionTradeRouteGoldModifier);

	Method(GetHappinessFromMinorCivs);
	Method(GetHappinessFromMinor);



	// END Happiness

	Method(GetBarbarianCombatBonus);
	Method(SetBarbarianCombatBonus);
	Method(ChangeBarbarianCombatBonus);
	Method(GetCombatBonusVsHigherTech);
	Method(GetAwayFromCapitalCombatModifier);
	Method(GetAwayFromCapitalCombatModifierMax);
	Method(GetCombatBonusVsLargerCiv);

	Method(GetGarrisonedCityRangeStrikeModifier);
	Method(ChangeGarrisonedCityRangeStrikeModifier);

	Method(IsAlwaysSeeBarbCamps);
	Method(SetAlwaysSeeBarbCampsCount);
	Method(ChangeAlwaysSeeBarbCampsCount);

	Method(IsPolicyBlocked);
	Method(IsPolicyBranchBlocked);
	Method(IsPolicyBranchUnlocked);
	Method(SetPolicyBranchUnlocked);
	Method(GetNumPolicyBranchesUnlocked);
	Method(GetPolicyBranchChosen);
	Method(GetNumPolicyBranchesAllowed);
	Method(GetNumPolicies);
	Method(GetNumPoliciesInBranch);
	Method(HasPolicy);

	Method(SetHasPolicy);
	Method(GetNextPolicyCost);
	Method(GetPolicyCostModifierBreakdown);
	Method(CanAdoptPolicy);
	Method(DoAdoptPolicy);
	Method(CanUnlockPolicyBranch);
	Method(GetDominantPolicyBranchForTitle);
	Method(GetLateGamePolicyTree);
	Method(GetBranchPicked1);
	Method(GetBranchPicked2);
	Method(GetBranchPicked3);
#if defined(MOD_API_LUA_EXTENSIONS)
	Method(GrantPolicy);
	Method(RevokePolicy);
	Method(SwapPolicy);
	Method(CanAdoptIdeology);
	Method(CanAdoptTenet);
#endif

	Method(GetPolicyCatchSpiesModifier);

	Method(GetNumPolicyBranchesFinished);
	Method(IsPolicyBranchFinished);

	Method(GetAvailableTenets);
	Method(GetTenet);

	Method(IsAnarchy);
	Method(GetAnarchyNumTurns);
	Method(SetAnarchyNumTurns);
	Method(ChangeAnarchyNumTurns);

	Method(GetAdvancedStartPoints);
	Method(SetAdvancedStartPoints);
	Method(ChangeAdvancedStartPoints);
	Method(GetAdvancedStartUnitCost);
	Method(GetAdvancedStartCityCost);
	Method(GetAdvancedStartPopCost);
	Method(GetAdvancedStartBuildingCost);
	Method(GetAdvancedStartImprovementCost);
	Method(GetAdvancedStartRouteCost);
	Method(GetAdvancedStartTechCost);
	Method(GetAdvancedStartVisibilityCost);

	Method(GetAttackBonusTurns);
	Method(GetCultureBonusTurns);
	Method(GetTourismBonusTurns);
	Method(GetInternationalTourismTooltip);

	Method(GetGoldenAgeProgressThreshold);
	Method(GetGoldenAgeProgressMeter);
	Method(SetGoldenAgeProgressMeter);
	Method(ChangeGoldenAgeProgressMeter);
	Method(GetNumGoldenAges);
	Method(SetNumGoldenAges);
	Method(ChangeNumGoldenAges);
	Method(GetGoldenAgeTurns);
	Method(GetGoldenAgeLength);
	Method(IsGoldenAge);
	Method(ChangeGoldenAgeTurns);
	Method(GetNumUnitGoldenAges);
	Method(ChangeNumUnitGoldenAges);
	Method(GetStrikeTurns);
	Method(GetGoldenAgeModifier);
    Method(GetGoldenAgeTourismModifier);
    Method(GetGoldenAgeGreatWriterRateModifier);
    Method(GetGoldenAgeGreatArtistRateModifier);
    Method(GetGoldenAgeGreatMusicianRateModifier);

	Method(GetHurryModifier);

	Method(CreateGreatGeneral);
	Method(GetGreatPeopleCreated);
	Method(GetNumGreatPeopleBorn);
	Method(GetBornGreatPersonCount);
	Method(GetGreatGeneralsCreated);
	Method(GetGreatPeopleThresholdModifier);
	Method(GetGreatGeneralsThresholdModifier);
	Method(GetGreatAdmiralsThresholdModifier);
	Method(GetGreatPeopleRateModifier);
	Method(GetGreatGeneralRateModifier);
	Method(GetDomesticGreatGeneralRateModifier);
	Method(GetGreatWriterRateModifier);
	Method(GetGreatArtistRateModifier);
	Method(GetGreatMusicianRateModifier);
	Method(GetGreatScientistRateModifier);
	Method(GetGreatMerchantRateModifier);
	Method(GetGreatEngineerRateModifier);

	Method(GetPolicyGreatPeopleRateModifier);
	Method(GetPolicyGreatWriterRateModifier);
	Method(GetPolicyGreatArtistRateModifier);
	Method(GetPolicyGreatMusicianRateModifier);
	Method(GetPolicyGreatScientistRateModifier);
	Method(GetPolicyGreatMerchantRateModifier);
	Method(GetPolicyGreatEngineerRateModifier);

	Method(GetProductionModifier);
	Method(GetUnitProductionModifier);
	Method(GetBuildingProductionModifier);
	Method(GetProjectProductionModifier);
	Method(GetSpecialistProductionModifier);
	Method(GetMaxGlobalBuildingProductionModifier);
	Method(GetMaxTeamBuildingProductionModifier);
	Method(GetMaxPlayerBuildingProductionModifier);
	Method(GetFreeExperience);
	Method(GetUnitCombatFreeExperiences);
	Method(GetDomainFreeExperience);
	Method(GetFeatureProductionModifier);
	Method(GetWorkerSpeedModifier);
	Method(GetImprovementUpgradeRateModifier);
	Method(GetMilitaryProductionModifier);
	Method(GetSpaceProductionModifier);
	Method(GetSettlerProductionModifier);
	Method(GetCapitalSettlerProductionModifier);
	Method(GetWonderProductionModifier);
	Method(GetGoldDonationHappiness);

	Method(GetUnitProductionMaintenanceMod);
	Method(GetNumUnitsSupplied);
	Method(GetNumUnitsSuppliedByHandicap);
	Method(GetNumUnitsSuppliedByCities);
	Method(GetNumUnitsSuppliedByPopulation);
	Method(GetNumUnitsOutOfSupply);

	Method(GetCityDefenseModifier);
	Method(GetNumNukeUnits);
	Method(GetNumOutsideUnits);

	Method(GetGoldPerUnit);
	Method(ChangeGoldPerUnitTimes100);
	Method(GetGoldPerMilitaryUnit);
	Method(GetExtraUnitCost);
	Method(GetNumMilitaryUnits);
	Method(GetHappyPerMilitaryUnit);
	Method(IsMilitaryFoodProduction);
	Method(GetHighestUnitLevel);

	Method(GetConscriptCount);
	Method(SetConscriptCount);
	Method(ChangeConscriptCount);

	Method(GetMaxConscript);
	Method(GetOverflowResearch);
#if defined(MOD_API_LUA_EXTENSIONS)
	Method(SetOverflowResearch);
	Method(ChangeOverflowResearch);
#endif
	Method(GetExpInBorderModifier);

	Method(GetLevelExperienceModifier);

	Method(GetCultureBombTimer);
	Method(GetConversionTimer);

	Method(GetCapitalCity);
	Method(IsHasLostCapital);
	Method(GetCitiesLost);

	Method(GetPower);
	Method(GetMilitaryMight);
	Method(GetTotalTimePlayed);

	Method(GetScore);
	Method(GetScoreFromCities);
	Method(GetScoreFromPopulation);
	Method(GetScoreFromLand);
	Method(GetScoreFromWonders);
	Method(GetScoreFromTechs);
	Method(GetScoreFromFutureTech);
	Method(ChangeScoreFromFutureTech);
	Method(GetScoreFromPolicies);
	Method(GetScoreFromGreatWorks);
	Method(GetScoreFromReligion);
	Method(GetScoreFromScenario1);
	Method(ChangeScoreFromScenario1);
	Method(GetScoreFromScenario2);
	Method(ChangeScoreFromScenario2);
	Method(GetScoreFromScenario3);
	Method(ChangeScoreFromScenario3);
	Method(GetScoreFromScenario4);
	Method(ChangeScoreFromScenario4);

	Method(IsGoldenAgeCultureBonusDisabled);

#if defined(MOD_API_LUA_EXTENSIONS)
	Method(IsMajorCiv);
	Method(GetCivBuilding);
	Method(GetCivUnit);
	Method(GetCivBuildingWithDefault);
	Method(GetCivUnitWithDefault);
	Method(GetCivUnitNowTech);
	Method(IsBuildingObsolete);
	Method(IsUnitObsolete);
#endif
	Method(IsMinorCiv);
	Method(GetMinorCivType);
	Method(GetMinorCivTrait);
	Method(GetPersonality);
#if defined(MOD_API_LUA_EXTENSIONS)
	Method(SetPersonality);
#endif
	Method(IsMinorCivHasUniqueUnit);
	Method(GetMinorCivUniqueUnit);
	Method(SetMinorCivUniqueUnit);
	Method(GetAlly);
	Method(GetAlliedTurns);
	Method(IsFriends);
	Method(IsAllies);
	Method(GetMinorCivGoldGambleUsedThisTurn);
	Method(GetMinorCivGoldGambleLastMultiplier);
	Method(IsPlayerHasOpenBorders);
	Method(IsPlayerHasOpenBordersAutomatically);
	Method(GetFriendshipChangePerTurnTimes100);
	Method(GetMinorCivFriendshipWithMajor);
	Method(ChangeMinorCivFriendshipWithMajor);
	Method(GetMinorBullyInfluenceLoss);
	Method(GetMinorCivFriendshipAnchorWithMajor);
	Method(GetMinorCivFriendshipLevelWithMajor);
	Method(GetActiveQuestForPlayer);
	Method(IsMinorCivActiveQuestForPlayer);
	Method(GetMinorCivNumActiveQuestsForPlayer);
	Method(IsMinorCivDisplayedQuestForPlayer);
	Method(GetMinorCivNumDisplayedQuestsForPlayer);
	Method(GetQuestData1);
	Method(GetQuestData2);
	Method(GetQuestTurnsRemaining);
#if defined(MOD_EVENTS_QUESTS)
	Method(DoMinorCivStartQuestForPlayer);
	Method(GetQuestTurnsDuration);
#endif
	Method(IsMinorCivContestLeader);
	Method(GetMinorCivContestValueForLeader);
	Method(GetMinorCivContestValueForPlayer);
	Method(IsMinorCivUnitSpawningDisabled);
	Method(IsMinorCivRouteEstablishedWithMajor);
	Method(IsMinorWarQuestWithMajorActive);
	Method(GetMinorWarQuestWithMajorRemainingCount);
	Method(IsProxyWarActiveForMajor);
	Method(IsThreateningBarbariansEventActiveForPlayer);
	Method(GetTurnsSinceThreatenedByBarbarians);
	Method(GetTurnsSinceThreatenedAnnouncement);
	Method(GetFriendshipFromGoldGift);
	Method(GetFriendshipNeededForNextLevel);
	Method(GetMinorCivFavoriteMajor);
	Method(GetCSUAFaithInfluencePurchaseRemaining);
	Method(GetCSUAFaithInfluencePurchaseCostDivisor);
	Method(GetMinorCivScienceFriendshipBonus);
	Method(GetMinorCivCultureFriendshipBonus); // DEPRECATED
	Method(GetMinorCivCurrentCultureFlatBonus);
	Method(GetMinorCivCurrentCulturePerBuildingBonus);
	Method(GetCurrentCultureBonus); // DEPRECATED
	Method(GetMinorCivCurrentCultureBonus);
	Method(GetMinorCivHappinessFriendshipBonus); // DEPRECATED
	Method(GetMinorCivCurrentHappinessFlatBonus);
	Method(GetMinorCivCurrentHappinessPerLuxuryBonus);
	Method(GetMinorCivCurrentHappinessBonus);
	Method(GetMinorCivCurrentFaithBonus);
	Method(GetCurrentCapitalFoodBonus);
	Method(GetCurrentOtherCityFoodBonus);
	Method(GetCurrentSpawnEstimate);
	Method(GetCurrentScienceFriendshipBonusTimes100);
	Method(IsPeaceBlocked);
	Method(IsMinorPermanentWar);
	Method(GetNumMinorCivsMet);
	Method(DoMinorLiberationByMajor);
	Method(IsProtectedByMajor);
	Method(CanMajorProtect);
	Method(CanMajorStartProtection);
	Method(CanMajorWithdrawProtection);
	Method(IsEconomicAidFromMajor);
	Method(CanMajorStartEconomicAid);
	Method(CanMajorWithdrawEconomicAid);
	Method(IsEconomicAidOpenThisRound);
	Method(IsEconomicAidAutoRenew);
	Method(SetEconomicAidAutoRenew);
	Method(GetEconomicAidPoints);
	Method(ChangeEconomicAidPoints);
	Method(GetAidPointCostDenounce);
	Method(GetAidPointCostPermanentVote);
	Method(GetAidPointCost);
	Method(GetPendingGiftUnit);
	Method(GetNextGreatPersonChoice);
	Method(GetTurnLastPledgedProtectionByMajor);
	Method(GetTurnLastPledgeBrokenByMajor);
	Method(GetMinorCivBullyGoldAmount);
	Method(CanMajorBullyGold);
	Method(GetMajorBullyGoldDetails);
	Method(CanMajorBullyUnit);
	Method(GetMajorBullyUnitDetails);
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_EVENTS_QUESTS)
	Method(IsEverBulliedByMajor);
	Method(IsRecentlyBulliedByMajor);
#endif
	Method(CanMajorBuyout);
	Method(GetBuyoutCost);
	Method(CanMajorGiftTileImprovement);
	Method(CanMajorGiftTileImprovementAtPlot);
	Method(GetGiftTileImprovementCost);
	Method(AddMinorCivQuestIfAble);
	Method(GetFriendshipFromUnitGift);

	Method(IsAlive);
	Method(IsEverAlive);
	Method(IsExtendedGame);
	Method(IsFoundedFirstCity);

	Method(GetEndTurnBlockingType);
	Method(GetEndTurnBlockingNotificationIndex);
	Method(HasReceivedNetTurnComplete);
	Method(IsStrike);

	Method(GetID);
	Method(GetHandicapType);
	Method(GetCivilizationType);
	Method(GetLeaderType);
#if defined(MOD_API_EXTENSIONS) && defined(MOD_API_LUA_EXTENSIONS)
	Method(SetLeaderType);
#endif
	Method(GetPersonalityType);
	Method(SetPersonalityType);
	Method(GetCurrentEra);
	Method(GetMinorCivAlliesThreshold);
	Method(GetDiplomaticPrestige);
	Method(GetExtraDiplomaticPrestige);
	Method(GetNumCityStateAllies);
	Method(GetDiplomaticOverextensionCount);
	Method(GetDiplomaticOverextensionDecayPenalty);
	Method(GetDiplomaticOverextensionRisePenalty);
	Method(GetDiplomaticOverextensionUnhappinessPercent);

	Method(GetTeam);

	Method(GetPlayerColor);
	Method(GetPlayerColors);

	Method(GetSeaPlotYield);
	Method(GetYieldRateModifier);
	Method(GetCityLoveKingDayYieldMod);
	Method(GetCapitalYieldRateModifier);
	Method(GetExtraYieldThreshold);

	// Science

	Method(GetScience);
	Method(GetScienceTimes100);

	Method(GetScienceFromCitiesTimes100);
	Method(GetScienceFromOtherPlayersTimes100);
	Method(GetScienceFromHappinessTimes100);
	Method(GetScienceFromResearchAgreementsTimes100);
	Method(GetScienceFromBudgetDeficitTimes100);
	Method(GetScienceFromReligion);

	// END Science

	Method(GetAllTradeValueTimes100);

	Method(GetProximityToPlayer);
	Method(DoUpdateProximityToPlayer);

	Method(GetIncomingUnitType);
	Method(GetIncomingUnitCountdown);

	Method(IsOption);
	Method(SetOption);
	Method(IsPlayable);
	Method(SetPlayable);

	Method(GetNumResourceUsed);
	Method(GetNumResourceTotal);
	Method(ChangeNumResourceTotal);
	Method(GetNumResourceAvailable);

	Method(GetResourceExport);
	Method(GetResourceImport);
	Method(GetResourceFromMinors);

	Method(GetImprovementCount);

	Method(IsBuildingFree);
	Method(GetUnitClassCount);
	Method(GetUnitCountFromHasPromotion);
	Method(IsUnitClassMaxedOut);
	Method(GetUnitClassMaking);
	Method(GetUnitClassCountPlusMaking);

	Method(GetBuildingClassCount);
	Method(IsBuildingClassMaxedOut);
	Method(GetBuildingClassMaking);
	Method(GetBuildingClassCountPlusMaking);
	Method(GetHurryCount);
	Method(IsHasAccessToHurry);
	Method(IsCanHurry);
	Method(GetHurryGoldCost);

	//Method(IsSpecialistValid);
	Method(IsResearchingTech);
	Method(SetResearchingTech);

	Method(GetCombatExperience);
	Method(ChangeCombatExperience);
	Method(SetCombatExperience);
	Method(GetLifetimeCombatExperience);
	Method(GetNavalCombatExperience);
	Method(ChangeNavalCombatExperience);
	Method(SetNavalCombatExperience);

	Method(GetSpecialistExtraYield);

	Method(FindPathLength);

	Method(GetQueuePosition);
	Method(ClearResearchQueue);
	Method(PushResearch);
	Method(PopResearch);
	Method(GetLengthResearchQueue);
	Method(AddCityName);
	Method(GetNumCityNames);
	Method(GetCityName);

	Method(Cities);
	Method(GetNumCities);
	Method(GetCityByID);

	Method(GetMinorFriendCount);
	Method(GetMinorAllyCount);

#if defined(MOD_ROG_CORE)
	Method(GetNumOriginalCapital);
#endif

#if defined(MOD_API_LUA_EXTENSIONS)
	Method(GetNumPuppetCities);
#endif


	Method(Units);
	Method(GetUnitsListFromHasPromotion);
	Method(GetNumUnits);
	Method(GetUnitByID);

	Method(AI_updateFoundValues);
	Method(AI_foundValue);

	Method(GetScoreHistory);
	Method(GetEconomyHistory);
	Method(GetIndustryHistory);
	Method(GetAgricultureHistory);
	Method(GetPowerHistory);

	Method(GetReplayData);
	Method(SetReplayDataValue);

	Method(GetScriptData);
	Method(GetPromotionRankCounter);
	Method(SetPromotionRankCounter);
	Method(ChangePromotionRankCounter);
	Method(GetPromotionRankGatePoints);
	Method(GetPromotionRankMaxCount);
	Method(CountPromotionRankUnits);
	Method(GetBuildingCityAuraRange);
	Method(GetBuildingCityAuraClaims);
	Method(GetBuildingCityAuraPuppetClaims);
	Method(GetBuildingCityAuraYields);
	Method(GetBuildingCityAuraUpkeep);
	Method(GetBuildingExtraHelp);
	Method(GetBuildingCityAuraGuard);
	Method(RefreshBuildingCityAuraDefense);
	Method(GrantBuildingCityAuraYields);
	Method(GetCityStateRelationTier);
	Method(GetChronicleTiers);
	Method(GetChronicleCounterInfos);
	Method(GetChroniclePoints);
	Method(GetChronicleTier);
	Method(GetChronicleTierValue);
	Method(GetChronicleBreakdown);
	Method(GetChronicleCounter);
	Method(AddChronicleCounter);
	Method(SetChronicleCounter);
	Method(ResetChronicleCounters);
	Method(CheckChronicleTierChange);
	Method(ResetChronicleTierNotice);
	Method(RecordChronicleAlliance);
	Method(RecordChronicleEnfeoffment);
	Method(GetChronicleAllies);
	Method(SetChronicleAllies);
	Method(GetChronicleHouMask);
	Method(SetChronicleHouMask);
	Method(GetChronicleFlag);
	Method(SetChronicleFlag);
	Method(AddChronicleLog);
	Method(GetChronicleLog);
	Method(SyncChronicleLinkedCounter);
	Method(RunChronicleSyncPhase);
	Method(GetPolicySlotSetOptions);
	Method(GetPolicySlotSetCapacity);
	Method(GetPolicySlotSetSlots);
	Method(IsPolicySlotOptionUnlocked);
	Method(IsPolicySlotOptionPassive);
	Method(EnsurePolicySlotBaseline);
	Method(ReconcilePolicySlots);
	Method(TogglePolicySlotOption);
	Method(ClearPolicySlot);
	Method(ResetPolicySlotSet);
	Method(SyncPolicySlotPromotions);
	Method(ApplyPolicySlotTurnEffects);
	Method(GetFiefMaxSlots);
	Method(GetFiefCount);
	Method(GetFiefSlots);
	Method(GetFiefSlot);
	Method(SetFiefSlot);
	Method(ClearFiefSlot);
	Method(FindFiefSlotByFounder);
	Method(ValidateFiefs);
	Method(GetFiefUnlockedMax);
	Method(IsFiefSlotUnlocked);
	Method(GetFiefCandidates);
	Method(GetFiefSlotTitles);
	Method(CanEnfeoffFief);
	Method(EnfeoffFief);
	Method(RepairFief);
	Method(StripFief);
	Method(CanStripFief);
	Method(GetRelicMask);
	Method(SetRelicMask);
	Method(GrantRelic);
	Method(HasRelic);
	Method(ClearRelic);
	Method(GetRelicCount);
	Method(GetRelicThemeCulture);
	Method(EnsureRelicBuilding);
	Method(EnsureRelicBuildings);
	Method(TidyRelics);
	Method(GetModEventDone);
	Method(GetModEventQueue);
	Method(IsModEventDone);
	Method(IsModEventChoiceValid);
	Method(ChooseModEventChoice);
	Method(PreviewModEventChoice);
	Method(CheckModEvents);
	Method(ResetModEventState);
	Method(GetModEventCounter);
	Method(GetModEventFlag);
	Method(GetModEventState);
	Method(ClearModEventState);
	Method(SetScriptData);

	Method(GetNumPlots);

	Method(GetNumPlotsBought);
	Method(SetNumPlotsBought);
	Method(ChangeNumPlotsBought);

	Method(GetBuyPlotCost);
	Method(GetPlotDanger);

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_GLOBAL_CITY_WORKING)
	Method(GetBuyPlotDistance);
	Method(GetWorkPlotDistance);
#endif
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_TRAITS_CITY_WORKING) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_BUILDINGS_CITY_WORKING) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_POLICIES_CITY_WORKING) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_TECHS_CITY_WORKING)
	Method(GetCityWorkingChange);
	Method(ChangeCityWorkingChange);
#endif

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_TRAITS_CITY_AUTOMATON_WORKERS) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_BUILDINGS_CITY_AUTOMATON_WORKERS) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_POLICIES_CITY_AUTOMATON_WORKERS) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_TECHS_CITY_AUTOMATON_WORKERS)
	Method(GetCityAutomatonWorkersChange);
	Method(ChangeCityAutomatonWorkersChange);
#endif

	Method(DoBeginDiploWithHuman);
	Method(DoTradeScreenOpened);
	Method(DoTradeScreenClosed);
	Method(GetMajorCivApproach);
	Method(GetApproachTowardsUsGuess);
	Method(IsWillAcceptPeaceWithPlayer);
	Method(IsProtectingMinor);
	Method(IsDontSettleMessageTooSoon);
	Method(IsStopSpyingMessageTooSoon);
	Method(IsAskedToStopConverting);
	Method(IsAskedToStopDigging);
	Method(IsDoFMessageTooSoon);
	Method(IsDoF);
	Method(IsMarriageAccepted);
	Method(GetMarriageCounter);
	Method(GetDoFCounter);
	Method(IsPlayerDoFwithAnyFriend);
	Method(IsPlayerDoFwithAnyEnemy);
	Method(IsPlayerDenouncedFriend);
	Method(IsPlayerDenouncedEnemy);
	Method(IsUntrustworthyFriend);
	Method(GetNumFriendsDenouncedBy);
	Method(IsFriendDenouncedUs);
	Method(GetWeDenouncedFriendCount);
	Method(IsFriendDeclaredWarOnUs);
	Method(GetWeDeclaredWarOnFriendCount);
	//Method(IsWorkingAgainstPlayerAccepted);
	Method(GetCoopWarAcceptedState);
	Method(GetNumWarsFought);

	Method(GetLandDisputeLevel);
	Method(GetVictoryDisputeLevel);
	Method(GetWonderDisputeLevel);
	Method(GetMinorCivDisputeLevel);
	Method(GetWarmongerThreat);
	Method(IsPlayerNoSettleRequestEverAsked);
	Method(IsPlayerStopSpyingRequestEverAsked);
	Method(IsDemandEverMade);
	Method(GetNumCiviliansReturnedToMe);
	Method(GetNumLandmarksBuiltForMe);
	Method(GetNumTimesCultureBombed);
	Method(GetNegativeReligiousConversionPoints);
	Method(GetNegativeArchaeologyPoints);
	Method(HasOthersReligionInMostCities);
	Method(IsPlayerBrokenMilitaryPromise);
	Method(IsPlayerIgnoredMilitaryPromise);
	Method(IsPlayerBrokenExpansionPromise);
	Method(IsPlayerIgnoredExpansionPromise);
	Method(IsPlayerBrokenBorderPromise);
	Method(IsPlayerIgnoredBorderPromise);
	Method(IsPlayerBrokenAttackCityStatePromise);
	Method(IsPlayerIgnoredAttackCityStatePromise);
	Method(IsPlayerBrokenBullyCityStatePromise);
	Method(IsPlayerIgnoredBullyCityStatePromise);
	Method(IsPlayerBrokenSpyPromise);
	Method(IsPlayerIgnoredSpyPromise);
	Method(IsPlayerForgivenForSpying);
	Method(IsPlayerBrokenNoConvertPromise);
	Method(IsPlayerIgnoredNoConvertPromise);
	Method(IsPlayerBrokenNoDiggingPromise);
	Method(IsPlayerIgnoredNoDiggingPromise);
	Method(IsPlayerBrokenCoopWarPromise);
	Method(GetOtherPlayerNumProtectedMinorsKilled);
	Method(GetOtherPlayerNumProtectedMinorsAttacked);
	Method(GetTurnsSincePlayerBulliedProtectedMinor);
	Method(IsHasPlayerBulliedProtectedMinor);
	Method(IsDenouncedPlayer);
	Method(IsDenounceImmunity);
	Method(GetDenouncedPlayerCounter);
	Method(IsDenouncingPlayer);
	Method(IsPlayerRecklessExpander);
	Method(GetRecentTradeValue);
	Method(GetCommonFoeValue);
	Method(GetRecentAssistValue);
	Method(IsGaveAssistanceTo);
	Method(IsHasPaidTributeTo);
	Method(IsNukedBy);
	Method(IsCapitalCapturedBy);
	Method(IsAngryAboutProtectedMinorKilled);
	Method(IsAngryAboutProtectedMinorAttacked);
	Method(IsAngryAboutProtectedMinorBullied);
	Method(IsAngryAboutSidedWithTheirProtectedMinor);
	Method(GetNumTimesRobbedBy);
	Method(GetNumTimesIntrigueSharedBy);

	Method(DoForceDoF);
	Method(DoForceDenounce);

	Method(IsCanDiplomaticMarriage);
	Method(IsAbleToDualEmpire);

	Method(GetNumNotifications);
	Method(GetNotificationStr);
	Method(GetNotificationSummaryStr);
	Method(GetNotificationIndex);
	Method(GetNotificationTurn);
	Method(GetNotificationDismissed);
	Method(AddNotification);
#if defined(MOD_API_LUA_EXTENSIONS)
	Method(DismissNotification);
#endif
#if defined(MOD_EVENTS_QUESTS)
	Method(AddQuestNotification);
#endif
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_PLAYER_LOGS)
	Method(GetDiplomacyLog);
	Method(GetMilitaryLog);
#endif

	Method(GetRecommendedWorkerPlots);
	Method(GetRecommendedFoundCityPlots);
	Method(GetUnimprovedAvailableLuxuryResource);
	Method(IsAnyPlotImproved);
	Method(GetPlayerVisiblePlot);

	Method(GetEverPoppedGoody);
	Method(GetClosestGoodyPlot);
	Method(IsAnyGoodyPlotAccessible);
	Method(GetPlotHasOrder);
	Method(GetAnyUnitHasOrderToGoody);
	Method(GetEverTrainedBuilder);

	Method(GetNumFreeTechs);
	Method(SetNumFreeTechs);
	Method(ChooseFreeTechs);
	Method(GetNumFreePolicies);
	Method(SetNumFreePolicies);
	Method(ChangeNumFreePolicies);
	Method(GetNumFreeTenets);
	Method(SetNumFreeTenets);
	Method(ChangeNumFreeTenets);
	Method(GetNumFreeGreatPeople);
	Method(SetNumFreeGreatPeople);
	Method(ChangeNumFreeGreatPeople);
	Method(GetNumMayaBoosts);
	Method(SetNumMayaBoosts);
	Method(ChangeNumMayaBoosts);
	Method(GetNumFaithGreatPeople);
	Method(SetNumFaithGreatPeople);
	Method(ChangeNumFaithGreatPeople);
	Method(GetUnitBaktun);
	Method(IsFreeMayaGreatPersonChoice);

	Method(GetTraitGoldenAgeCombatModifier);
	Method(GetTraitCityStateCombatModifier);
	Method(GetTraitCityStateFriendshipModifier);
	Method(GetTraitGreatGeneralExtraBonus);
	Method(GetTraitGreatScientistRateModifier);
	Method(GetTraitUnitMaxHitPointChangePerRazedCityPopLimit);
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_TRAITS_ANY_BELIEF)
	Method(IsTraitAnyBelief);
#endif
	Method(IsTraitBonusReligiousBelief);
	Method(GetHappinessFromLuxury);
	Method(IsAbleToAnnexCityStates);
	Method(IsUsingMayaCalendar);
	Method(GetMayaCalendarString);
	Method(GetMayaCalendarLongString);

	Method(GetExtraBuildingHappinessFromPolicies);

	Method(GetNextCity);
	Method(GetPrevCity);

	Method(GetFreePromotionCount);
	Method(IsFreePromotion);
	Method(ChangeFreePromotionCount);

	Method(GetEmbarkedGraphicOverride);
	Method(SetEmbarkedGraphicOverride);

	Method(AddTemporaryDominanceZone);

	Method(GetNaturalWonderYieldModifier);
	Method(GetNaturalWonderYieldModifierPerEra);
	Method(GetImmigrationRegressandModifier);

	Method(GetPolicyBuildingClassYieldModifier);
	Method(GetPolicyBuildingClassYieldChange);
	Method(GetPolicyEspionageModifier);
	Method(GetPolicyEspionageCatchSpiesModifier);

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_RELIGION_CONVERSION_MODIFIERS)
	Method(GetPolicyConversionModifier);
#endif

	Method(GetPlayerBuildingClassYieldChange);
	Method(GetPlayerBuildingClassHappiness);

	Method(WasResurrectedBy);
	Method(WasResurrectedThisTurnBy);

	Method(GetOpinionTable);
	Method(GetDealValue);
	Method(GetDealMyValue);
	Method(GetDealTheyreValue);
	Method(GetDiplomatTradeAdvice);
	Method(GetLastVeniceBuyFoodTurn);
	Method(MayNotAnnex);

	Method(GetEspionageCityStatus);
	Method(GetNumSpies);
	Method(GetNumUnassignedSpies);
	Method(GetSpyPoints);
	Method(GetSpyPointsThreshold);
	Method(GetSpyPointsCreated);
	Method(GetSpyPointsPerTurn);
	Method(GetEspionageSpies);
	Method(GetEspionageGatheringIntelInfo);
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_ESPIONAGE)
	Method(EspionageCreateSpy);
	Method(EspionagePromoteSpy);
	Method(EspionageSetPassive);
	Method(EspionageSetOutcome);
#endif
	Method(HasSpyEstablishedSurveillance);
	Method(IsSpyDiplomat);
	Method(IsSpySchmoozing);
	Method(CanSpyStageCoup);
	Method(GetAvailableSpyRelocationCities);
	Method(GetNumTechsToSteal);
	Method(GetIntrigueMessages);
	Method(HasRecentIntrigueAbout);
	Method(GetRecentIntrigueInfo);
	Method(GetCoupChanceOfSuccess);
	Method(IsMyDiplomatVisitingThem);
	Method(IsOtherDiplomatVisitingMe);
	Method(GetSpyRankVisitingThem);
	Method(HasDiplomacyBargainBuff);
	Method(GetDiplomacyBargainCooldown);
	Method(GetDiplomacyBargainChance);
	Method(TryDiplomacyBargain);

	Method(GetTradeRouteRange);
	Method(GetInternationalTradeRoutePlotToolTip);
	Method(GetInternationalTradeRoutePlotMouseoverToolTip);
	Method(GetNumInternationalTradeRoutesUsed);
	Method(GetNumInternationalTradeRoutesAvailable);
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_TRADEROUTES)
	Method(GetPotentialInternationalTradeRouteDestinationsFrom);
#endif
	Method(GetPotentialInternationalTradeRouteDestinations);
	Method(GetInternationalTradeRouteBaseBonus);
	Method(GetInternationalTradeRouteGPTBonus);
	Method(GetInternationalTradeRouteResourceBonus);
	Method(GetInternationalTradeRouteResourceTraitModifier);
	Method(GetInternationalTradeRouteExclusiveBonus);
	Method(GetInternationalTradeRouteYourBuildingBonus);
	Method(GetInternationalTradeRouteTheirBuildingBonus);
	Method(GetInternationalTradeRoutePolicyBonus);
	Method(GetInternationalTradeRouteCityStateBonus);
	Method(GetInternationalTradeRouteOtherTraitBonus);
	Method(GetInternationalTradeRouteTraitBonus);
	Method(GetInternationalTradeRouteRiverModifier);
	Method(GetInternationalTradeRouteDomainModifier);
	Method(GetInternationalTradeRouteTotal);
	Method(GetInternationalTradeRouteScience);
	Method(GetInternationalTradeRouteBaseValueDetail);
#if defined(MOD_SP_UNIQUE_CITYSTATE)
	Method(GetCSUATradeRouteGoldModifier);
#endif
	Method(GetPotentialTradeUnitNewHomeCity);
	Method(GetPotentialAdmiralNewPort);
	Method(GetNumAvailableTradeUnits);
	Method(GetTradeUnitType);
	Method(GetTradeYourRoutesTTString);
	Method(GetTradeToYouRoutesTTString);
	Method(GetTradeRoutes);
	Method(GetTradeRoutesAvailable);
	Method(GetTradeRoutesToYou);
	Method(GetNumTechDifference);

	// Culture functions. Not sure where they should go
	Method(GetGreatWorks);
	Method(GetSwappableGreatWriting);
	Method(GetSwappableGreatArt);
	Method(GetSwappableGreatArtifact);
	Method(GetSwappableGreatMusic);
	Method(GetOthersGreatWorks);

	Method(CanCommitVote);
	Method(GetCommitVoteDetails);

	Method(IsConnected);
	Method(IsObserver);

	Method(HasTurnTimerExpired);

	Method(HasUnitOfClassType);

	Method(GetWarmongerPreviewString);
	Method(GetLiberationPreviewString);

#if defined(MOD_API_LUA_EXTENSIONS)
	Method(AddMessage);
#endif

#if defined(MOD_API_LUA_EXTENSIONS)
	Method(HasBelief);
	Method(HasBuilding);
	Method(HasBuildingClass);
	Method(HasAnyWonder);
	Method(HasWonder);
	Method(IsCivilization);
	Method(IsInEra);
	Method(HasReachedEra);
	Method(HasAnyNaturalWonder);
	Method(HasNaturalWonder);
	// Method(HasPolicy);
	Method(HasTenet);
	Method(HasPolicyBranch);
	Method(HasIdeology);
	Method(HasProject);
	Method(IsAtPeace);
	Method(IsAtPeaceAllMajors);
	Method(IsAtPeaceAllMinors);
	Method(IsAtPeaceWith);
	Method(IsAtWar);
	Method(IsAtWarAnyMajor);
	Method(IsAtWarAnyMinor);
	Method(IsAtWarWith);
	Method(IsAllowsOpenBordersToPlayer);
	Method(HasPantheon);
	Method(HasAnyReligion);
	Method(HasReligion);
	Method(HasEnhancedReligion);
	Method(IsConnectedTo);
	Method(HasSpecialistSlot);
	Method(HasSpecialist);
	Method(HasTech);
	Method(HasAnyDomesticTradeRoute);
	Method(HasAnyInternationalTradeRoute);
	Method(HasAnyTradeRoute);
	Method(HasAnyTradeRouteWith);
	Method(HasUnit);
	Method(HasUnitClass);

	Method(HasTrait);
	Method(HasAnyHolyCity);
	Method(HasHolyCity);
	Method(HasCapturedHolyCity);
	Method(HasEmbassyWith);
	Method(DoForceDefPact);

	Method(CountAllFeature);
	Method(CountAllWorkedFeature);
	Method(CountAllImprovement);
	Method(CountAllWorkedImprovement);
	Method(CountAllPlotType);
	Method(CountAllWorkedPlotType);
	Method(CountAllResource);
	Method(CountAllWorkedResource);
	Method(CountAllTerrain);
	Method(CountAllWorkedTerrain);
#endif

#if defined(MOD_API_LUA_EXTENSIONS)
	Method(GetActiveEconomicStrategies);
	Method(IsActiveEconomicStrategy);
	Method(ActivateEconomicStrategy);
	Method(DeactivateEconomicStrategy);

	Method(GetActiveMilitaryStrategies);
	Method(IsActiveMilitaryStrategy);
	Method(ActivateMilitaryStrategy);
	Method(DeactivateMilitaryStrategy);
#endif

#ifdef MOD_API_RELIGION_EXTENSIONS
	Method(IsSecondReligionPantheon);
#endif // MOD_API_RELIGION_EXTENSIONS

#ifdef MOD_GLOBAL_WAR_CASUALTIES
	Method(GetWarCasualtiesCounter);
	Method(ChangeWarCasualtiesCounter);
	Method(SetWarCasualtiesCounter);
	Method(CheckAndUpdateWarCasualtiesCounter);
#endif

#if defined(MOD_SPECIALIST_RESOURCES)
	Method(GetSpecialistResources);
#endif

	Method(GetHappinessFromFaith);

#ifdef MOD_RESOURCE_EXTRA_BUFF
	Method(GetUnHappinessModFromResourceByIndex);
	Method(GetCityConnectionTradeRouteGoldModifierFromResourceByIndex);
	Method(GetGoldHurryCostModifierFromResourceByIndex);
#endif

	Method(GetYieldModifierFromHappiness);
	Method(GetYieldModifierFromNumGreakWork);
	Method(GetYieldModifierFromNumArtifact);
	Method(GetYieldModifierFromHappinessPolicy);

	Method(GetGlobalYieldModifierFromResource);
	Method(GetPolicyYieldPerGlobalPop);

	Method(IsCorruptionLevelReduceByOne);
	Method(GetCorruptionScoreModifierFromPolicy);
	Method(GetCorruptionScoreGlobalChangeFromBuilding);
	

#if defined(MOD_TROOPS_AND_CROPS_FOR_SP)
	Method(GetDomainTroopsTotalTimes100);
	Method(ChangeDomainTroopsTotalTimes100);
	Method(SetDomainTroopsTotalTimes100);

	Method(GetDomainTroopsUsed);
	Method(ChangeDomainTroopsUsed);
	Method(SetDomainTroopsUsed);

	Method(GetTroopsRateTimes100);
	Method(GetDomainTroopsTotal);
	Method(IsLackingTroops);
	Method(GetDomainTroopsActive);

	Method(GetNumCropsTotalTimes100);
	Method(ChangeNumCropsTotalTimes100);
	Method(GetNumCropsUsed);
	Method(ChangeNumCropsUsed);
	Method(GetNumCropsTotal);
	Method(IsCanEstablishCrops);

	Method(GetNumArmeeTotalTimes100);
	Method(ChangeNumArmeeTotalTimes100);
	Method(GetNumArmeeUsed);
	Method(ChangeNumArmeeUsed);
	Method(GetNumArmeeTotal);
	Method(IsCanEstablishArmee);
#endif
#if defined(MOD_INTERNATIONAL_IMMIGRATION_FOR_SP)
	Method(GetImmigrationCounter);
	// MP: ChangeImmigrationCounter / SetImmigrationCounter / ChangeTotalImmigrants* are raw setters.
	// A direct Lua call mutates only the local copy and desyncs the other clients. The counters are
	// advanced authoritatively by CvPlayer::DoInternationalImmigration; mods must not call them.
	Method(ChangeImmigrationCounter);
	Method(SetImmigrationCounter);
	Method(GetImmigrationRate);
	Method(GetImmigrationInRateFromPolicy);
	Method(GetImmigrationOutRateFromPolicy);
	Method(GetTotalImmigrantsReceived);
	Method(ChangeTotalImmigrantsReceived);
	Method(GetTotalImmigrantsEmigrated);
	Method(ChangeTotalImmigrantsEmigrated);
#endif

	Method(GetScienceTimes100FromFriendsTable);
#if defined(MOD_GLOBAL_SUZERAIN)
	Method(GetScienceTimes100FromVassalsTable);
	Method(GetCultureFromVassalsTable);
	Method(GetFaithFromVassalsTable);
	Method(GetGoldFromVassalsTable);
#endif
	Method(GetBossLevel);
	Method(ChangeBossLevel);
	Method(SetBossLevel);

	Method(GetUUFromExtra);
	Method(GetUBFromExtra);
	Method(GetUIFromExtra);
	Method(ChangeUUFromExtra);
	Method(ChangeUBFromExtra);
	Method(ChangeUIFromExtra);

	Method(IsLostUC);
	Method(SetLostUC);
	
	Method(GetNumTechsKnown);
	Method(GetFreeBuildingCount);
	Method(ChangeFreeBuildingCount);

	Method(GetMilitaryPromiseTurnLeft);
	Method(GetExpansionPromiseTurnLeft);
	Method(GetBorderPromiseTurnLeft);
	Method(IsPermanentAlly);
#if defined(MOD_GLOBAL_SUZERAIN)

	Method(GetOverlord);
	Method(IsVassalOf);
	Method(IsOverlordOf);
	Method(HasAnyVassal);
	Method(GetVassalLoyalty);
	Method(GetVassalLoyaltyCap);
	Method(GetVassalRank);
	Method(CanRankUpVassal);
	Method(DoVassalRankUp);
	Method(GetVassalRankUpGold);
	Method(GetVassalGiftLoyalty);
	Method(DoVassalGift);
	Method(GetVassalGiftOptionCount);
	Method(GetVassalGiftOptionField);
	Method(DoVassalGiftOption);
	Method(GetCourtGiftCount);
	Method(GetCourtGiftVassal);
	Method(GetCourtGiftGold);
	Method(GetCourtGiftResource);
	Method(GetCourtGiftAmount);
	Method(GetVassalAggressor);
	Method(DoVassalProtect);
	Method(CanMediateVassals);
	Method(DoVassalMediate);
	Method(ProposeVassalPeace);
	Method(AcceptVassalPeaceCounter);
	Method(GetPendingVassalInvite);
	Method(ResolveVassalInvite);
	Method(CanRequestSubmission);
	Method(RequestVassalSubmission);
	Method(CanSurrenderTo);
	Method(SurrenderTo);
	Method(GetPendingWarOrder);
	Method(ResolveWarOrder);
	Method(SubmitVassalMemorial);
	Method(IsSuzerainCiv);
	Method(GetPendingDecreeCount);
	Method(GetPendingDecreeField);
	Method(ResolveDecree);
	Method(IssueDecree);
	Method(CanIssueDecree);
	Method(GetVassalTitle);
	Method(GetConcubineCount);
	Method(GetConcubineField);
	Method(GetConcubineRank);
	Method(GetEmpress);
	Method(SetEmpress);
	Method(FavorConcubine);
	Method(GiftConcubine);
	Method(GetConcubineGiftGold);
	Method(GetConcubineFavor);
	Method(IsConcubineHostage);
	Method(DethroneEmpress);
	Method(GetConcubineWish);
	Method(SatisfyConcubineWish);
	Method(CanSatisfyConcubineWish);
	Method(CanRestoreConcubineHomeland);
	Method(RestoreConcubineHomeland);
	Method(GetOfficialField);
	Method(GetOfficialCandidateCount);
	Method(GetOfficialCandidateField);
	Method(AppointOfficial);
	Method(DismissOfficial);
	Method(RemoveOfficialCandidate);
	Method(GetOfficialExamStart);
	Method(GetOfficialExamCount);
	Method(ClearOfficialExam);
	Method(GetProvinceCount);
	Method(GetProvinceField);
	Method(CreateProvince);
	Method(SetCityProvince);
	Method(GetCityProvince);
	Method(GetProvinceCityCount);
	Method(AppointProvinceOfficial);
	Method(DismissProvinceOfficial);
	Method(GetProvinceTreasury);
	Method(GetProvinceTreasuryCap);
	Method(GetProvinceAutonomy);
	Method(SetProvinceAutonomy);
	Method(IsCapitalProvince);
	Method(GetNationalStrategy);
	Method(SetNationalStrategy);
	Method(GetProvinceChronicleCount);
	Method(GetProvinceChronicleField);
	Method(GetProvinceChronicleEventCount);
	Method(GetProvinceChronicleEventField);
	Method(GetProvinceQueueCount);
	Method(GetProvinceQueueField);
	Method(AddProvinceQueueItem);
	Method(RemoveProvinceQueueItem);
	Method(ClearProvinceQueue);
	Method(GetProvinceGarrisonCount);
	Method(GetProvinceGarrisonTarget);
	Method(GetProvinceMissionField);
	Method(GetProvinceMissionFieldAt);
	Method(GetProvinceMissionCount);
	Method(SetProvinceMission);
	Method(RemoveProvinceMissionAt);
	Method(ClearProvinceMission);
	Method(LaunchGlobalRaidMissions);
	Method(ReinforceAllWarProvinces);
	Method(LevyProvinceGarrison);
	Method(ReturnProvinceGarrison);
	Method(GetProvinceLevyCount);
	Method(GetOfficialAutonomy);
	Method(SetOfficialAutonomy);
	Method(GetMemorialBacklog);
	Method(GetMemorialAdvice);
	Method(GetProvinceWar);
	Method(GetProvinceMobilization);
	Method(SetProvinceMobilization);
	Method(GetProvinceBorder);
	Method(SetProvinceBorder);
	Method(OrderLevyToProvince);
	Method(OrderLevyRally);
	Method(DispatchSupportToProvince);
	Method(GetProvinceReportCount);
	Method(GetProvinceReportField);
	Method(AutoFillProvinceProduction);
	Method(DepositProvinceTreasury);
	Method(SpendProvinceTreasury);
	Method(GetOfficialAdvicePost);
	Method(GetOfficialAdviceTurn);
	Method(ResolveOfficialAdvice);
	Method(GetOfficialEffectPercent);
	Method(GetConcubineTemplateField);
	Method(TryReleaseVassal);
	Method(ForceReleaseVassal);
	Method(KeepVassal);
	Method(GetVassalPeaceCounterField);
	Method(AcceptVassalPeaceCounterEx);
	Method(GetStrongestLandUnit);
	Method(GetStrongestLandUnitCost);
	Method(GiftUnitToVassal);
	Method(SpawnUnitForVassal);
	Method(OrderVassalJoinWar);
	Method(DoEmbargoMonopoly);
	Method(DenounceTarget);
	Method(OrderPermanentAllyCityStatesWar);
	Method(DoTradeBlock);
	Method(ProposePeaceDemand);
	Method(GetPeaceReturnCityCount);
	Method(GetPeaceReturnCityField);
	Method(GetPeaceCedeCityCount);
	Method(GetPeaceCedeCityField);
	Method(ProposePeaceDemandWithCity);
	Method(GetPeaceCounterField);
	Method(AcceptPeaceCounter);
	Method(PunishVassal);
	Method(CanReturnCityToVassal);
	Method(DoReturnCityToVassal);
	Method(DoReturnCityToVassalByID);
	Method(GetVassalExecutionTier);
	Method(GetVassalRevoltScore);
	Method(CanVassalRevolt);
	Method(GetVassalMemorialCount);
	Method(GetVassalMemorialField);
	Method(GetMemorialDefault);
	Method(SetMemorialDefault);
	Method(ResolveVassalMemorial);
	Method(GetVassalCourtInterval);
	Method(IsVassalCourtTurn);
	Method(IsVassalLosingWar);
	Method(IsVassalMismanaging);
	Method(DoVassalAid);
	Method(GetVassalCourtPolicy);
	Method(SetVassalCourtPolicy);
	Method(GetVassalBreachCount);
	Method(HasVassalPunishRight);
	Method(GetVassalPunishRightTurns);
	Method(IsVassalIncompetent);
	Method(CanPunishVassal);
	Method(DoVassalPunish);
	Method(GetMandate);
	Method(GetDaoPoints);
	Method(AddChronicle);
	Method(GetChronicleCount);
	Method(GetChronicleValue);
	Method(GetEmpireSnapshotCount);
	Method(GetEmpireSnapshotValue);
	Method(GetDaoGraceCost);
	Method(DoDaoGrace);
	Method(HasDaoPerk);
	Method(GetDaoUCPicks);
	Method(AddDaoUC);
	Method(GetDaoBeliefCost);
	Method(GetDaoBeliefOptionCount);
	Method(GetDaoBeliefOption);
	Method(PurchaseDaoBelief);
	Method(GetMandateMax);
	Method(IsMandateFull);
	Method(CanFengshan);
	Method(DoFengshan);
	Method(CanQifeng);
	Method(DoQifeng);
	Method(CanRangzai);
	Method(DoRangzai);
	Method(CanTianfa);
	Method(DoTianfa);
	Method(IsUnderMandatePunishment);
	Method(GetPunishBy);
	Method(GetVassalWonderPoolCapacity);
	Method(GetVassalWonderPoolCount);
	Method(GetVassalWonderPoolEntry);
	Method(CanAddVassalWonderToPool);
	Method(AddVassalWonderToPool);
	Method(RemoveVassalWonderFromPool);
	Method(RequestVassalWonder);
	Method(GetWonderRequest);
	Method(ApproveVassalWonderRequest);
	Method(SetWonderRequestCondition);
	Method(GetWonderConditionType);
	Method(GetWonderConditionValue);
	Method(GetWonderConditionTarget);
	Method(GetWonderConditionTurns);
	Method(CanVassalBuildWonder);
	Method(CanInviteVassal);
	Method(DoInviteVassal);
	Method(CanSubjugate);
	Method(DoSubjugate);
	Method(CanSubmitPrayer);
	Method(SubmitPrayer);
	Method(GetPrayerCount);
	Method(GetPrayerVassal);
	Method(GetPrayerScience);
	Method(GetPrayerCulture);
	Method(GetPrayerFaith);
	Method(GetPrayerGold);
	Method(GetPrayerWish);
	Method(GetPrayerChance);
	Method(GetPrayerChanceForInvestment);
	Method(GetPrayerFreeTechs);
	Method(GetPrayerTechOptionCount);
	Method(GetPrayerTechOption);
	Method(ChoosePrayerTech);
	Method(ResolvePrayer);
	Method(GetPrayerDenyStreak);
	Method(CanEmbargoResource);
	Method(DoEmbargoResource);
	Method(IsResourceEmbargoed);
	Method(CanMandateVictory);
	Method(DoMandateVictory);
	Method(GetScienceTimes100FromVassals);
	Method(GetCultureFromVassals);
	Method(GetFaithFromVassals);
	Method(GetGoldFromVassals);
	Method(GetScienceTimes100FromOneVassal);
	Method(GetCultureFromOneVassal);
	Method(GetFaithFromOneVassal);
	Method(GetGoldFromOneVassal);
	Method(GetScienceTimes100ToOverlord);
	Method(GetCultureToOverlord);
	Method(GetFaithToOverlord);
	Method(GetGoldToOverlord);
	Method(GetGoldFromVassalDeals);
	Method(GetGoldFromVassalDealsLumpSum);
#endif
}
//------------------------------------------------------------------------------
void CvLuaPlayer::HandleMissingInstance(lua_State* L)
{
	DefaultHandleMissingInstance(L);
}
//------------------------------------------------------------------------------
const char* CvLuaPlayer::GetTypeName()
{
	return "Player";
}
//------------------------------------------------------------------------------


//------------------------------------------------------------------------------
// Lua Methods
//------------------------------------------------------------------------------
int CvLuaPlayer::pRegister(lua_State* L)
{
	lua_getglobal(L, "Players");
	if(lua_isnil(L, -1))
	{
		lua_pop(L, 1);
		lua_newtable(L);
		lua_pushvalue(L, -1);
		lua_setglobal(L, "Players");
	}

	for(int i = 0; i < MAX_PLAYERS; ++i)
	{
		CvPlayerAI* pkPlayer = &(GET_PLAYER((PlayerTypes)i));
		CvLuaPlayer::Push(L, pkPlayer);
		lua_rawseti(L, -2, i);
	}

	return 0;
}
//------------------------------------------------------------------------------
//CvCity* initCity(int x, int y, bBumpUnits = true);
int CvLuaPlayer::lInitCity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int x = lua_tointeger(L, 2);
	const int y = lua_tointeger(L, 3);
	const bool bBumpUnits = luaL_optint(L, 4, 1);
	const bool bInitialFounding = luaL_optint(L, 5, 1);
	const ReligionTypes eInitialReligion = (ReligionTypes) luaL_optint(L, 6, NO_RELIGION);

	CvCity* pkCity = pkPlayer->initCity(x, y, bBumpUnits, bInitialFounding, eInitialReligion);
	pkPlayer->DoUpdateNextPolicyCost();
	CvLuaCity::Push(L, pkCity);
	return 1;
}
//------------------------------------------------------------------------------
//void acquireCity(CyCity* pCity, bool bConquest, bool bTrade);
int CvLuaPlayer::lAcquireCity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 2);
	const bool bConquest = lua_toboolean(L, 3);
	const bool bTrade = lua_toboolean(L, 4);

	pkPlayer->acquireCity(pkCity, bConquest, bTrade);
	return 0;
}
//------------------------------------------------------------------------------
//void killCities();
int CvLuaPlayer::lKillCities(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::killCities);
}

//------------------------------------------------------------------------------
//string getNewCityName();
int CvLuaPlayer::lGetNewCityName(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		CvString cityName = pkPlayer->getNewCityName();
		lua_pushstring(L, cityName.c_str());
		return 1;
	}
	return 0;
}
#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsCityNameValid(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	CvString strName = lua_tostring(L, 2);
	const bool bTestDestroyed = luaL_optint(L, 3, 0);
	
	const bool bResult = pkPlayer->isCityNameValid(strName, bTestDestroyed);
	lua_pushboolean(L, bResult);
	return 1;
}
#endif
//------------------------------------------------------------------------------
//CvUnit* initUnit(UnitTypes eUnit, int iX, int iY, UnitAITypes eUnitAI = NO_UNITAI, DirectionTypes eFacingDirection = NO_DIRECTION);
int CvLuaPlayer::lInitUnit(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const UnitTypes eUnit = (UnitTypes)lua_tointeger(L, 2);
	const int x = lua_tointeger(L, 3);
	const int y = lua_tointeger(L, 4);
	const UnitAITypes eUnitAI = (UnitAITypes)luaL_optint(L, 5, NO_UNITAI);
	const DirectionTypes eFacingDirection = (DirectionTypes)luaL_optint(L, 6, NO_DIRECTION);

	CvUnit* pkUnit = pkPlayer->initUnit(eUnit, x, y, eUnitAI, eFacingDirection);
	if(pkUnit && pkPlayer->isBarbarian())
		CvBarbarianTribes::DoUnitCreated(pkUnit);
	CvLuaUnit::Push(L, pkUnit);
	return 1;
}

//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
//CvUnit* initUnitWithNameOffset(UnitTypes eUnit, int iX, int iY, UnitAITypes eUnitAI = NO_UNITAI, DirectionTypes eFacingDirection = NO_DIRECTION);
int CvLuaPlayer::lInitUnitWithNameOffset(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const UnitTypes eUnit = (UnitTypes)lua_tointeger(L, 2);
	const int iNameOffset = lua_tointeger(L, 3);
	const int x = lua_tointeger(L, 4);
	const int y = lua_tointeger(L, 5);
	const UnitAITypes eUnitAI = (UnitAITypes)luaL_optint(L, 6, NO_UNITAI);
	const DirectionTypes eFacingDirection = (DirectionTypes)luaL_optint(L, 7, NO_DIRECTION);

	CvUnit* pkUnit = pkPlayer->initUnitWithNameOffset(eUnit, iNameOffset, x, y, eUnitAI, eFacingDirection);
	CvLuaUnit::Push(L, pkUnit);
	return 1;
}
//------------------------------------------------------------------------------
//void disbandUnit(bool bAnnounce);
int CvLuaPlayer::lDisbandUnit(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::disbandUnit);
}
//------------------------------------------------------------------------------
//CvPlot *addFreeUnit(UnitTypes eUnit, UnitAITypes eUnitAI = NO_UNITAI)
int CvLuaPlayer::lAddFreeUnit(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const UnitTypes eUnit = (UnitTypes)lua_tointeger(L, 2);
	const UnitAITypes eUnitAI = (UnitAITypes)luaL_optint(L, 3, NO_UNITAI);

	CvPlot* pkPlot = pkPlayer->addFreeUnit(eUnit, eUnitAI);
	CvLuaPlot::Push(L, pkPlot);
	return 1;
}
//------------------------------------------------------------------------------
//void killUnits();
int CvLuaPlayer::lKillUnits(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::killUnits);
}

#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSpecificUnitType(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvString strType = lua_tostring(L, 2);
	
	const UnitTypes eUnitType = pkPlayer->GetSpecificUnitType(strType, true);
	lua_pushinteger(L, eUnitType);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSpecificBuildingType(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvString strType = lua_tostring(L, 2);
	
	const BuildingTypes eBuildingType = pkPlayer->GetSpecificBuildingType(strType, true);
	lua_pushinteger(L, eBuildingType);
	return 1;
}
#endif

//------------------------------------------------------------------------------
//void CvPlayer::chooseTech(int iDiscover, const char* strText, TechTypes iTechJustDiscovered)
int CvLuaPlayer::lChooseTech(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iDiscover = lua_tointeger(L, 2);
	CvString strText = lua_tostring(L, 3);
	TechTypes iTechJustDiscovered = (TechTypes)lua_tointeger(L, 4);

	pkPlayer->chooseTech(iDiscover, strText, iTechJustDiscovered);
	return 1;
}
//------------------------------------------------------------------------------
//bool isHuman();
int CvLuaPlayer::lIsHuman(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isHuman);
}
//------------------------------------------------------------------------------
//bool isBarbarian();
int CvLuaPlayer::lIsBarbarian(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isBarbarian);
}
//------------------------------------------------------------------------------
//string getName([form]);
int CvLuaPlayer::lGetName(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szName = pkPlayer->getName();

	lua_pushstring(L, szName);

	return 1;
}
//------------------------------------------------------------------------------
//wstring getNameKey();
int CvLuaPlayer::lGetNameKey(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getNameKey());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNickName(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getNickName());
	return 1;
}

//------------------------------------------------------------------------------
// bool IsAllowsOpenBordersToPlayer(PlayerTypes ePlayer)
int CvLuaPlayer::lIsAllowsOpenBordersToPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOther = (PlayerTypes)lua_tointeger(L, 2);
	const bool bResult = pkPlayer->IsAllowsOpenBordersToPlayer(eOther);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//string getCivilizationDescription();
int CvLuaPlayer::lGetCivilizationDescription(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getCivilizationDescription());
	return 1;
}
//------------------------------------------------------------------------------
//string getCivilizationDescriptionKey();
int CvLuaPlayer::lGetCivilizationDescriptionKey(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getCivilizationDescriptionKey());
	return 1;
}
//------------------------------------------------------------------------------
//string getCivilizationShortDescription();
int CvLuaPlayer::lGetCivilizationShortDescription(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getCivilizationShortDescription());
	return 1;
}
//------------------------------------------------------------------------------
//string getCivilizationShortDescriptionKey();
int CvLuaPlayer::lGetCivilizationShortDescriptionKey(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getCivilizationShortDescriptionKey());
	return 1;
}
//------------------------------------------------------------------------------
//string getCivilizationAdjective(int iForm);
int CvLuaPlayer::lGetCivilizationAdjective(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getCivilizationAdjective());
	return 1;
}
//------------------------------------------------------------------------------
//string getCivilizationAdjectiveKey();
int CvLuaPlayer::lGetCivilizationAdjectiveKey(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getCivilizationAdjectiveKey());
	return 1;
}
//------------------------------------------------------------------------------
//bool isWhiteFlag();
int CvLuaPlayer::lIsWhiteFlag(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isWhiteFlag);
}
//------------------------------------------------------------------------------
//wstring GetStateReligionName();
int CvLuaPlayer::lGetStateReligionName(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->GetStateReligionName());
	return 1;
}
//------------------------------------------------------------------------------
//wstring GetStateReligionKey();
int CvLuaPlayer::lGetStateReligionKey(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->GetStateReligionKey());
	return 1;
}
//------------------------------------------------------------------------------
//wstring getWorstEnemyName();
int CvLuaPlayer::lGetWorstEnemyName(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getWorstEnemyName());
	return 1;
}
//------------------------------------------------------------------------------
//ArtStyleTypes  getArtStyleType();
int CvLuaPlayer::lGetArtStyleType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getArtStyleType);
}
//------------------------------------------------------------------------------
//int countCityFeatures(FeatureTypes  eFeature);
int CvLuaPlayer::lCountCityFeatures(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::countCityFeatures);
}
//------------------------------------------------------------------------------
//int countNumBuildings(BuildingTypes  eBuilding);
int CvLuaPlayer::lCountNumBuildings(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::countNumBuildings);
}
//------------------------------------------------------------------------------
//int GetNumWorldWonders();
int CvLuaPlayer::lGetNumWorldWonders(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	int iWonderCount = 0;

	int iBuildingLoop;
	BuildingTypes eBuilding;

	// Loop through all buildings, see if they're a world wonder
	for(iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
	{
		eBuilding = (BuildingTypes) iBuildingLoop;
		CvBuildingEntry* pkBuildingEntry = GC.getBuildingInfo(eBuilding);
		if(pkBuildingEntry)
		{
			if(::isWorldWonderClass(pkBuildingEntry->GetBuildingClassInfo()))
			{
				iWonderCount += pkPlayer->countNumBuildings(eBuilding);
			}
		}
	}

	lua_pushinteger(L, iWonderCount);
	return 1;
}
//------------------------------------------------------------------------------
//void ChangeNumWorldWonders(int iChange);
int CvLuaPlayer::lChangeNumWorldWonders(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iChange = lua_tointeger(L, 2);

	pkPlayer->ChangeNumWonders(iChange);
	return 1;
}
//------------------------------------------------------------------------------
//int GetNumWondersBeatenTo(int iOtherPlayer);
int CvLuaPlayer::lGetNumWondersBeatenTo(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetNumWondersBeatenTo"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}
	int iWondersBeatenTo = pkPlayer->GetDiplomacyAI()->GetNumWondersBeatenTo(eOtherPlayer);

	lua_pushinteger(L, iWondersBeatenTo);
	return 1;
}
//------------------------------------------------------------------------------
//void SetNumWondersBeatenTo(int iOtherPlayer, int iValue);
int CvLuaPlayer::lSetNumWondersBeatenTo(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "SetNumWondersBeatenTo"))
	{
		return 1;
	}
	const int iValue = lua_tointeger(L, 3);

	if(iValue > 0)
	{
		pkPlayer->GetDiplomacyAI()->SetNumWondersBeatenTo(eOtherPlayer, iValue);
	}

	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsCapitalConnectedToCity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 2);

	const bool bResult = pkPlayer->IsCapitalConnectedToCity(pkCity);
	lua_pushboolean(L, bResult);
	return 1;
}
#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlotConnectedToPlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pkFromPlot = CvLuaPlot::GetInstance(L, 2);
	CvPlot* pkToPlot = CvLuaPlot::GetInstance(L, 3);

	const bool bResult = pkPlayer->IsPlotConnectedToPlot(pkFromPlot, pkToPlot);
	lua_pushboolean(L, bResult);
	return 1;
}
#endif
//------------------------------------------------------------------------------
//bool isTurnActive( void );
int CvLuaPlayer::lIsTurnActive(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isTurnActive);
}

//------------------------------------------------------------------------------
//bool IsSimultaneousTurns( void );
int CvLuaPlayer::lIsSimultaneousTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isSimultaneousTurns);
}

//------------------------------------------------------------------------------
//void findNewCapital();
int CvLuaPlayer::lFindNewCapital(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::findNewCapital);
}
//------------------------------------------------------------------------------
//bool canRaze(CyCity* pCity);
int CvLuaPlayer::lCanRaze(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 2);
	bool bIgnoreCapitals = luaL_optbool(L, 3, false);

	const bool bResult = pkPlayer->canRaze(pkCity, bIgnoreCapitals);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//void raze(CyCity* pCity);
int CvLuaPlayer::lRaze(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 2);

	pkPlayer->raze(pkCity);
	return 0;
}
//------------------------------------------------------------------------------
//void disband(CyCity* pCity);
int CvLuaPlayer::lDisband(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 2);

	pkPlayer->disband(pkCity);
	return 0;
}
//------------------------------------------------------------------------------
//bool canReceiveGoody(CyPlot* pPlot, GoodyTypes  eGoody, CyUnit* pUnit);
int CvLuaPlayer::lCanReceiveGoody(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pPlot = CvLuaPlot::GetInstance(L, 2);
	GoodyTypes eGoody = (GoodyTypes)lua_tointeger(L, 3);
	CvUnit* pUnit = CvLuaUnit::GetInstance(L, 4);

	bool bResult = pkPlayer->canReceiveGoody(pPlot, eGoody, pUnit);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//void receiveGoody(CyPlot* pPlot, GoodyTypes  eGoody, CyUnit* pUnit);
int CvLuaPlayer::lReceiveGoody(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::receiveGoody);
}
//------------------------------------------------------------------------------
//void doGoody(CyPlot* pPlot, CyUnit* pUnit);
int CvLuaPlayer::lDoGoody(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::doGoody);
}
//------------------------------------------------------------------------------
// This function checks the handicap as well as CanReceiveGoody to test validity
int CvLuaPlayer::lCanGetGoody(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pPlot = CvLuaPlot::GetInstance(L, 2);
	GoodyTypes eGoody = (GoodyTypes)lua_tointeger(L, 3);
	CvUnit* pUnit = CvLuaUnit::GetInstance(L, 4);

	bool bResult = false;
	// Need to have Goodies in the Handicap file to pick from
	if(pkPlayer->getHandicapInfo().getNumGoodies() > 0)
	{
		for(int iGoodyLoop = 0; iGoodyLoop < pkPlayer->getHandicapInfo().getNumGoodies(); iGoodyLoop++)
		{
			GoodyTypes eThisGoody = (GoodyTypes) pkPlayer->getHandicapInfo().getGoodies(iGoodyLoop);
			if(eGoody == eThisGoody && pkPlayer->canReceiveGoody(pPlot, eThisGoody, pUnit))
			{
				bResult = true;
				break;
			}
		}
	}

	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool canFound(int iX, int iY);
int CvLuaPlayer::lCanFound(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::canFound);
}
//------------------------------------------------------------------------------
//void found(int iX, int iY);
int CvLuaPlayer::lFound(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::found);
}

//------------------------------------------------------------------------------
//bool canTrain(UnitTypes  eUnit, bool bContinue, bool bTestVisible);
int CvLuaPlayer::lCanTrain(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const UnitTypes eUnit = (UnitTypes) lua_tointeger(L, 2);
	const bool bContinue = lua_toboolean(L, 3);
	const bool bTestVisible = lua_toboolean(L, 4);
	const bool bIgnoreCost = lua_toboolean(L, 5);
	const bool bIgnoreUniqueUnitStatus = lua_toboolean(L, 6);

	const bool bResult = pkPlayer->canTrain(eUnit, bContinue, bTestVisible, bIgnoreCost, bIgnoreUniqueUnitStatus);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool canConstruct(BuildingTypes eBuilding, bool bContinue, bool bTestVisible, bool bIgnoreCost);
int CvLuaPlayer::lCanConstruct(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iBuilding = lua_tointeger(L, 2);
	const bool bContinue = luaL_optint(L, 3, 0);
	const bool bTestVisible = luaL_optint(L, 4, 0);
	const bool bIgnoreCost = luaL_optint(L, 5, 0);
	const bool bResult = pkPlayer->canConstruct((BuildingTypes)iBuilding, bContinue, bTestVisible, bIgnoreCost);

	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool canCreate(ProjectTypes  eProject, bool bContinue, bool bTestVisible);
int CvLuaPlayer::lCanCreate(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::canCreate);
}
//------------------------------------------------------------------------------
//bool canPrepare(SpecialistTypes  eSpecialist, bool bContinue);
int CvLuaPlayer::lCanPrepare(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::canPrepare);
}
//------------------------------------------------------------------------------
//bool canMaintain(ProcessTypes  eProcess, bool bContinue);
int CvLuaPlayer::lCanMaintain(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::canMaintain);
}
//------------------------------------------------------------------------------
//bool IsCanPurchaseAnyCity(bool bOnlyTestVisible, UnitTypes eUnitType, BuildingTypes eBuildingType, YieldTypes ePurchaseYield);
int CvLuaPlayer::lIsCanPurchaseAnyCity(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const bool bTestPurchaseCost = lua_toboolean(L, 2);
	const bool bTestTrainable = lua_toboolean(L, 3);
	const UnitTypes eUnitType = (UnitTypes) lua_tointeger(L, 4);
	const BuildingTypes eBuildingType = (BuildingTypes) lua_tointeger(L, 5);
	const YieldTypes ePurchaseYield = (YieldTypes) lua_tointeger(L, 6);

	const bool bResult = pkPlayer->IsCanPurchaseAnyCity(bTestPurchaseCost, bTestTrainable, eUnitType, eBuildingType, ePurchaseYield);

	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool GetFaithPurchaseType();
int CvLuaPlayer::lGetFaithPurchaseType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetFaithPurchaseType);
}
//------------------------------------------------------------------------------
//void SetFaithPurchaseType(FaithPurchaseTypes eType);
int CvLuaPlayer::lSetFaithPurchaseType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetFaithPurchaseType);
}
//------------------------------------------------------------------------------
//bool GetFaithPurchaseIndex();
int CvLuaPlayer::lGetFaithPurchaseIndex(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetFaithPurchaseIndex);
}
//------------------------------------------------------------------------------
//void SetFaithPurchaseIndex(int iIndex);
int CvLuaPlayer::lSetFaithPurchaseIndex(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetFaithPurchaseIndex);
}
//------------------------------------------------------------------------------
//bool isProductionMaxedUnitClass(UnitClassTypes  eUnitClass);
int CvLuaPlayer::lIsProductionMaxedUnitClass(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isProductionMaxedUnitClass);
}
//------------------------------------------------------------------------------
//bool isProductionMaxedBuildingClass(BuildingClassTypes  eBuildingClass, bool bAcquireCity);
int CvLuaPlayer::lIsProductionMaxedBuildingClass(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isProductionMaxedBuildingClass);
}
//------------------------------------------------------------------------------
//bool isProductionMaxedProject(ProjectTypes  eProject);
int CvLuaPlayer::lIsProductionMaxedProject(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isProductionMaxedProject);
}
//------------------------------------------------------------------------------
//int getUnitProductionNeeded(UnitTypes  iIndex);
int CvLuaPlayer::lGetUnitProductionNeeded(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const UnitTypes iIndex = (UnitTypes)lua_tointeger(L, 2);

	const int iResult = pkPlayer->getProductionNeeded(iIndex);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int getBuildingProductionNeeded(BuildingTypes  iIndex);
int CvLuaPlayer::lGetBuildingProductionNeeded(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const BuildingTypes iIndex = (BuildingTypes)lua_tointeger(L, 2);

	const int iResult = pkPlayer->getProductionNeeded(iIndex);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int getProjectProductionNeeded(ProjectTypes  iIndex);
int CvLuaPlayer::lGetProjectProductionNeeded(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const ProjectTypes iIndex = (ProjectTypes)lua_tointeger(L, 2);

	const int iResult = pkPlayer->getProductionNeeded(iIndex);
	lua_pushinteger(L, iResult);
	return 1;
}
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_PROCESS_STOCKPILE)
//------------------------------------------------------------------------------
//int getMaxStockpile();
int CvLuaPlayer::lGetMaxStockpile(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->getMaxStockpile();
	lua_pushinteger(L, iResult);
	return 1;
}
#endif
//------------------------------------------------------------------------------
//bool hasReadyUnit() const;
int CvLuaPlayer::lHasReadyUnit(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const bool bResult = pkPlayer->hasReadyUnit();
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetFirstReadyUnit(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const UnitHandle MyUnitHandle;
	MyUnitHandle = pkPlayer->GetFirstReadyUnit();

	CvLuaUnit::Push(L, MyUnitHandle);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetFirstReadyUnitPlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pPlot = NULL;
	const CvUnit* pUnit = pkPlayer->GetFirstReadyUnit();
	if(pUnit)
	{
		pPlot = pUnit->plot();
	}

	CvLuaPlot::Push(L, pPlot);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lHasBusyUnit(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->hasBusyUnit());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lHasBusyMovingUnit(lua_State* L)
{
	lua_pushboolean(L, false);	// Obsolete function.  Units are never busy moving, movement is always instant in the game core.
	return 1;
}

//------------------------------------------------------------------------------
//int getBuildingClassPrereqBuilding(BuildingTypes  eBuilding, BuildingClassTypes  ePrereqBuildingClass, int iExtra);
int CvLuaPlayer::lGetBuildingClassPrereqBuilding(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getBuildingClassPrereqBuilding);
}

//------------------------------------------------------------------------------
//void removeBuildingClass(BuildingClassTypes  eBuildingClass);
int CvLuaPlayer::lRemoveBuildingClass(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::removeBuildingClass);
}

//------------------------------------------------------------------------------
//bool canBuild(CyPlot* pPlot, BuildTypes  eBuild, bool bTestEra = false, bool bTestVisible = false, bool bTestGold = false);
int CvLuaPlayer::lCanBuild(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pkPlot = CvLuaPlot::GetInstance(L, 2);
	const BuildTypes eBuild = (BuildTypes)lua_tointeger(L, 3);
	const bool bTestEra = luaL_optint(L, 4, 0);
	const bool bTestVisible = luaL_optint(L, 5, 0);
	const bool bTestGold = luaL_optint(L, 6, 0);

	const bool bResult = pkPlayer->canBuild(pkPlot, eBuild, bTestEra, bTestVisible, bTestGold);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool IsBuildBlockedByFeature(BuildTypes  eBuild, FeatureTypes eFeature);
int CvLuaPlayer::lIsBuildBlockedByFeature(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const BuildTypes eBuild = (BuildTypes)lua_tointeger(L, 2);
	const FeatureTypes eFeature = (FeatureTypes)lua_tointeger(L, 3);

	const bool bResult = pkPlayer->IsBuildBlockedByFeature(eBuild, eFeature);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//RouteTypes  getBestRoute(CyPlot* pPlot) const;
int CvLuaPlayer::lGetBestRoute(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pkPlot = CvLuaPlot::GetInstance(L, 2);

	const RouteTypes eBestRoute = pkPlayer->getBestRoute(pkPlot);
	lua_pushinteger(L, eBestRoute);
	return 1;
}
//------------------------------------------------------------------------------
//int getImprovementUpgradeRate() const;
int CvLuaPlayer::lGetImprovementUpgradeRate(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getImprovementUpgradeRate);
}
//------------------------------------------------------------------------------
//int calculateTotalYield(YieldTypes  eYield);
int CvLuaPlayer::lCalculateTotalYield(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::calculateTotalYield);
}

//------------------------------------------------------------------------------
//int calculateUnitCost();
int CvLuaPlayer::lCalculateUnitCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::calculateUnitCost);
}
//------------------------------------------------------------------------------
//int calculateUnitSupply();
int CvLuaPlayer::lCalculateUnitSupply(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->calculateUnitSupply();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetNumMaintenanceFreeUnits();
int CvLuaPlayer::lGetNumMaintenanceFreeUnits(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumMaintenanceFreeUnits);
}

//------------------------------------------------------------------------------
//int GetBuildingGoldMaintenance();
int CvLuaPlayer::lGetBuildingGoldMaintenance(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetTreasury()->GetBuildingGoldMaintenance();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int SetBaseBuildingGoldMaintenance();
int CvLuaPlayer::lSetBaseBuildingGoldMaintenance(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iValue = lua_tointeger(L, 2);

	pkPlayer->GetTreasury()->SetBaseBuildingGoldMaintenance(iValue);
	return 1;
}
//------------------------------------------------------------------------------
//int ChangeBaseBuildingGoldMaintenance();
int CvLuaPlayer::lChangeBaseBuildingGoldMaintenance(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iValue = lua_tointeger(L, 2);

	pkPlayer->GetTreasury()->ChangeBaseBuildingGoldMaintenance(iValue);
	return 1;
}
//------------------------------------------------------------------------------
//int GetImprovementGoldMaintenance();
int CvLuaPlayer::lGetImprovementGoldMaintenance(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetTreasury()->GetImprovementGoldMaintenance();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int calculateGoldRate();
int CvLuaPlayer::lCalculateGoldRate(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::calculateGoldRate);
}
//------------------------------------------------------------------------------
//int CalculateGoldRateTimes100();
int CvLuaPlayer::lCalculateGoldRateTimes100(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::calculateGoldRateTimes100);
}
//------------------------------------------------------------------------------
//int GetEconomicAidExpensePerTurn();
int CvLuaPlayer::lGetEconomicAidExpensePerTurn(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetEconomicAidExpensePerTurn);
}
//------------------------------------------------------------------------------
//int GetTradableGoldRate();
int CvLuaPlayer::lGetTradableGoldRate(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetTradableGoldRate);
}
//------------------------------------------------------------------------------
//int CalculateGrossGoldTimes100();
int CvLuaPlayer::lCalculateGrossGoldTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetTreasury()->CalculateGrossGoldTimes100();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int CalculateInflatedCosts();
int CvLuaPlayer::lCalculateInflatedCosts(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetTreasury()->CalculateInflatedCosts();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int calculateResearchModifier(TechTypes  eTech);
int CvLuaPlayer::lCalculateResearchModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::calculateResearchModifier);
}
//------------------------------------------------------------------------------
//bool isResearch();
int CvLuaPlayer::lIsResearch(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const bool bResult = pkPlayer->GetPlayerTechs()->IsResearch();
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool canEverResearch(TechTypes  eTech);
int CvLuaPlayer::lCanEverResearch(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TechTypes eTech = (TechTypes)lua_tointeger(L, 2);

	const bool bResult
	    = pkPlayer->GetPlayerTechs()->CanEverResearch(eTech);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanResearch(TechTypes eTech, bool bTrade = false);
int CvLuaPlayer::lCanResearch(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TechTypes eTech = (TechTypes)luaL_checkinteger(L, 2);
	const bool bTrade = luaL_optint(L, 3, 0);

	const bool bResult
	    = pkPlayer->GetPlayerTechs()->CanResearch(eTech, bTrade);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanResearchForFree(TechTypes eTech);
int CvLuaPlayer::lCanResearchForFree(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TechTypes eTech = (TechTypes)luaL_checkinteger(L, 2);

	const bool bResult = pkPlayer->GetPlayerTechs()->CanResearchForFree(eTech);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//TechTypes getCurrentResearch();
int CvLuaPlayer::lGetCurrentResearch(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TechTypes iResult = pkPlayer->GetPlayerTechs()->GetCurrentResearch();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool isCurrentResearchRepeat();
int CvLuaPlayer::lIsCurrentResearchRepeat(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const bool bResult
	    = pkPlayer->GetPlayerTechs()->IsCurrentResearchRepeat();
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool isNoResearchAvailable();
int CvLuaPlayer::lIsNoResearchAvailable(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const bool bResult
	    = pkPlayer->GetPlayerTechs()->IsNoResearchAvailable();
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//int getResearchTurnsLeft(TechTypes  eTech, bool bOverflow);
int CvLuaPlayer::lGetResearchTurnsLeft(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TechTypes eTech	= (TechTypes)lua_tointeger(L, 2);
	const bool bOverflow	= lua_toboolean(L, 3);

	const int iResult
	    = pkPlayer->GetPlayerTechs()->GetResearchTurnsLeft(eTech, bOverflow);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetResearchCost(TechTypes  eTech);
int CvLuaPlayer::lGetResearchCost(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TechTypes eTech	= (TechTypes)lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetPlayerTechs()->GetResearchCost(eTech);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetResearchProgress(TechTypes  eTech);
int CvLuaPlayer::lGetResearchProgress(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TechTypes eTech	= (TechTypes)lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetPlayerTechs()->GetResearchProgress(eTech);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetResearchProgressExceptOverflow(TechTypes  eTech);
int CvLuaPlayer::lGetResearchProgressExceptOverflow(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TechTypes eTech = (TechTypes)lua_tointeger(L, 2);
	const int iResult = GET_TEAM(pkPlayer->getTeam()).GetTeamTechs()->GetResearchProgress(eTech);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetResearchThresholdMod();
// Returns the city-count research threshold (the "research threshold") broken into its parts:
// iModPerCity, iEffectiveCities, iPuppetDiscount, iBuildingClassCut (threshold points, not a percent),
// iGoldenAgePercent, iTotal.
int CvLuaPlayer::lGetResearchThresholdMod(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iModPerCity = 0;
	int iEffectiveCities = 0;
	int iPuppetDiscount = 0;
	int iBuildingClassCut = 0;
	int iGoldenAgePercent = 0;
	const int iTotal = pkPlayer->GetResearchThresholdMod(&iModPerCity, &iEffectiveCities,
		&iPuppetDiscount, &iBuildingClassCut, &iGoldenAgePercent);
	lua_pushinteger(L, iModPerCity);
	lua_pushinteger(L, iEffectiveCities);
	lua_pushinteger(L, iPuppetDiscount);
	lua_pushinteger(L, iBuildingClassCut);
	lua_pushinteger(L, iGoldenAgePercent);
	lua_pushinteger(L, iTotal);
	return 6;
}

//------------------------------------------------------------------------------
//int unitsRequiredForGoldenAge();
int CvLuaPlayer::lUnitsRequiredForGoldenAge(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::unitsRequiredForGoldenAge);
}
//------------------------------------------------------------------------------
//int unitsGoldenAgeCapable();
int CvLuaPlayer::lUnitsGoldenAgeCapable(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::unitsGoldenAgeCapable);
}
//------------------------------------------------------------------------------
//int unitsGoldenAgeReady();
int CvLuaPlayer::lUnitsGoldenAgeReady(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::unitsGoldenAgeReady);
}
//------------------------------------------------------------------------------
//int GreatGeneralThreshold(bool bMilitary);
int CvLuaPlayer::lGreatGeneralThreshold(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::greatGeneralThreshold);
}
//------------------------------------------------------------------------------
//int GreatAdmiralThreshold(bool bMilitary);
int CvLuaPlayer::lGreatAdmiralThreshold(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::greatAdmiralThreshold);
}
//------------------------------------------------------------------------------
//int specialistYield(SpecialistTypes  eSpecialist, YieldTypes  eYield);
int CvLuaPlayer::lSpecialistYield(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::specialistYield);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lSetGreatGeneralCombatBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iValue = lua_tointeger(L, 2);

	pkPlayer->SetGreatGeneralCombatBonus(iValue);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGreatGeneralCombatBonus(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetGreatGeneralCombatBonus);
}

//------------------------------------------------------------------------------
//CvPlot* getStartingPlot()
int CvLuaPlayer::lGetStartingPlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	CvPlot* pkPlot = pkPlayer->getStartingPlot();
	CvLuaPlot::Push(L, pkPlot);
	return 1;
}
//------------------------------------------------------------------------------
//void setStartingPlot(CyPlot* pPlot);
int CvLuaPlayer::lSetStartingPlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pkPlot = CvLuaPlot::GetInstance(L, 2);
	pkPlayer->setStartingPlot(pkPlot);
	return 0;
}
//------------------------------------------------------------------------------
//int getTotalPopulation();
int CvLuaPlayer::lGetTotalPopulation(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getTotalPopulation);
}
//------------------------------------------------------------------------------
//int getAveragePopulation();
int CvLuaPlayer::lGetAveragePopulation(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getAveragePopulation);
}
//------------------------------------------------------------------------------
//long long getRealPopulation();
int CvLuaPlayer::lGetRealPopulation(lua_State* L)
{
	// as a Lua number (a double, exact to 2^53): lua_pushinteger would cut it to 32 bits
	lua_pushnumber(L, static_cast<lua_Number>(GetInstance(L)->getRealPopulation()));
	return 1;
}
//------------------------------------------------------------------------------
//int GetNewCityExtraPopulation() const;
int CvLuaPlayer::lGetNewCityExtraPopulation(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNewCityExtraPopulation);
}
//------------------------------------------------------------------------------
//void ChangeNewCityExtraPopulation(int iChange);
int CvLuaPlayer::lChangeNewCityExtraPopulation(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iValue = lua_tointeger(L, 2);
	pkPlayer->ChangeNewCityExtraPopulation(iValue);

	return 1;
}
//------------------------------------------------------------------------------
//int getTotalLand();
int CvLuaPlayer::lGetTotalLand(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getTotalLand);
}
//------------------------------------------------------------------------------
//int getTotalLandScored();
int CvLuaPlayer::lGetTotalLandScored(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getTotalLandScored);
}
//------------------------------------------------------------------------------
//int getGold();
int CvLuaPlayer::lGetGold(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetGold());
	return 1;
}
//------------------------------------------------------------------------------
//void setGold(int iNewValue);
int CvLuaPlayer::lSetGold(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iValue = lua_tointeger(L, 2);
	pkPlayer->GetTreasury()->SetGold(iValue);

	return 1;
}
//------------------------------------------------------------------------------
//void changeGold(int iChange);
int CvLuaPlayer::lChangeGold(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iValue = lua_tointeger(L, 2);
	pkPlayer->GetTreasury()->ChangeGold(iValue);

	return 1;
}

//------------------------------------------------------------------------------
//int CalculateGrossGold();
int CvLuaPlayer::lCalculateGrossGold(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->CalculateGrossGold());
	return 1;
}
//------------------------------------------------------------------------------
//int GetLifetimeGrossGold();
int CvLuaPlayer::lGetLifetimeGrossGold(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetLifetimeGrossGold());
	return 1;
}
//------------------------------------------------------------------------------
//int GetGoldFromCitiesTimes100();
int CvLuaPlayer::lGetGoldFromCitiesTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetGoldFromCitiesTimes100());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGoldFromCitiesMinusTradeRoutesTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iResult = pkPlayer->GetTreasury()->GetGoldFromCitiesTimes100(true);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetGoldPerTurnFromDiplomacy();
int CvLuaPlayer::lGetGoldPerTurnFromDiplomacy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetGoldPerTurnFromDiplomacy());
	return 1;
}
//------------------------------------------------------------------------------
//int GetCityConnectionRouteGoldTimes100(CvCity* pCity);
int CvLuaPlayer::lGetCityConnectionRouteGoldTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 2);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetCityConnectionRouteGoldTimes100(pkCity));
	return 1;
}
//------------------------------------------------------------------------------
//int GetCityConnectionGold();
int CvLuaPlayer::lGetCityConnectionGold(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetCityConnectionGold());
	return 1;
}
//------------------------------------------------------------------------------
//int GetCityConnectionGoldTimes100();
int CvLuaPlayer::lGetCityConnectionGoldTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetCityConnectionGoldTimes100());
	return 1;
}
//------------------------------------------------------------------------------
//int GetGoldPerTurnFromReligion();
int CvLuaPlayer::lGetGoldPerTurnFromReligion(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetGoldPerTurnFromReligion());
	return 1;
}
//------------------------------------------------------------------------------
//int GetGoldPerTurnFromTradeRoutes();
int CvLuaPlayer::lGetGoldPerTurnFromTradeRoutes(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetGoldPerTurnFromTradeRoutes());
	return 1;
}
//------------------------------------------------------------------------------
//int GetGoldPerTurnFromTradeRoutes();
int CvLuaPlayer::lGetGoldPerTurnFromTradeRoutesTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetGoldPerTurnFromTradeRoutesTimes100());
	return 1;
}
//------------------------------------------------------------------------------
//int GetGoldPerTurnFromTraits();
int CvLuaPlayer::lGetGoldPerTurnFromTraits(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetTreasury()->GetGoldPerTurnFromTraits());
	return 1;
}
//------------------------------------------------------------------------------
//int GetTotalJONSCulturePerTurn();
int CvLuaPlayer::lGetTotalJONSCulturePerTurn(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetTotalJONSCulturePerTurn);
}
//------------------------------------------------------------------------------
//int getJONSCulturePerTurnFromCities();
int CvLuaPlayer::lGetJONSCulturePerTurnFromCities(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetJONSCulturePerTurnFromCities);
}
//------------------------------------------------------------------------------
//int getJONSCulturePerTurnFromExcessHappiness();
int CvLuaPlayer::lGetJONSCulturePerTurnFromExcessHappiness(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetJONSCulturePerTurnFromExcessHappiness);
}
//------------------------------------------------------------------------------
//int getJONSCulturePerTurnFromTraits();
int CvLuaPlayer::lGetJONSCulturePerTurnFromTraits(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetJONSCulturePerTurnFromTraits);
}
//------------------------------------------------------------------------------
//int GetCultureWonderMultiplier();
int CvLuaPlayer::lGetCultureWonderMultiplier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCultureWonderMultiplier);
}
//------------------------------------------------------------------------------
//int getJONSCulturePerTurnForFree();
int CvLuaPlayer::lGetJONSCulturePerTurnForFree(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetJONSCulturePerTurnForFree);
}
//------------------------------------------------------------------------------
//void changeJONSCulturePerTurnForFree(int iChange);
int CvLuaPlayer::lChangeJONSCulturePerTurnForFree(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeJONSCulturePerTurnForFree);
}
//------------------------------------------------------------------------------
// DEPRECATED, use lGetCulturePerTurnFromMinorCivs instead
//int getJONSCulturePerTurnFromMinorCivs();
int CvLuaPlayer::lGetJONSCulturePerTurnFromMinorCivs(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetJONSCulturePerTurnFromMinorCivs);
}
//------------------------------------------------------------------------------
// DEPRECATED, does nothing
//void changeJONSCulturePerTurnFromMinorCivs(int iChange);
int CvLuaPlayer::lChangeJONSCulturePerTurnFromMinorCivs(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeJONSCulturePerTurnFromMinorCivs);
}
//------------------------------------------------------------------------------
//int GetCulturePerTurnFromMinorCivs();
int CvLuaPlayer::lGetCulturePerTurnFromMinorCivs(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCulturePerTurnFromMinorCivs);
}
//------------------------------------------------------------------------------
//int GetCulturePerTurnFromMinor(int iMinor);
int CvLuaPlayer::lGetCulturePerTurnFromMinor(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCulturePerTurnFromMinor);
}
//------------------------------------------------------------------------------
//int GetCulturePerTurnFromReligion();
int CvLuaPlayer::lGetCulturePerTurnFromReligion(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCulturePerTurnFromReligion);
}
//------------------------------------------------------------------------------
//int GetCulturePerTurnFromBonusTurns();
int CvLuaPlayer::lGetCulturePerTurnFromBonusTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCulturePerTurnFromBonusTurns);
}
//------------------------------------------------------------------------------
//int GetCultureCityModifier();
int CvLuaPlayer::lGetCultureCityModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetJONSCultureCityModifier);
}

//------------------------------------------------------------------------------
//int getJONSCulture();
int CvLuaPlayer::lGetJONSCulture(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getJONSCulture);
}
//------------------------------------------------------------------------------
//void setJONSCulture(int iNewValue);
int CvLuaPlayer::lSetJONSCulture(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::setJONSCulture);
}

//------------------------------------------------------------------------------
//void changeJONSCulture(int iChange);
int CvLuaPlayer::lChangeJONSCulture(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::changeJONSCulture);
}
//------------------------------------------------------------------------------
//int GetJONSCultureEverGenerated();
int CvLuaPlayer::lGetJONSCultureEverGenerated(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetJONSCultureEverGenerated);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGoldenAgePointPerTurnFromReligion(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetYieldPerTurnFromReligion(YIELD_GOLDEN_AGE_POINTS);
	lua_pushinteger(L, iResult);
	return 1;
}
int CvLuaPlayer::lGetGoldenAgePointPerTurnFromTraits(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetYieldPerTurnFromTraits(YIELD_GOLDEN_AGE_POINTS);
	lua_pushinteger(L, iResult);
	return 1;
}
int CvLuaPlayer::lGetGoldenAgePointPerTurnFromCitys(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetGoldenAgePointPerTurnFromCitys();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetLastTurnLifetimeCulture();
int CvLuaPlayer::lGetLastTurnLifetimeCulture(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetCulture()->GetLastTurnLifetimeCulture();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetInfluenceOn();
int CvLuaPlayer::lGetInfluenceOn(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, ePlayer, "GetInfluenceOn"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}
	const int iResult = pkPlayer->GetCulture()->GetInfluenceOn(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetLastTurnInfluenceOn();
int CvLuaPlayer::lGetLastTurnInfluenceOn(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, ePlayer, "GetLastTurnInfluenceOn"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}
	const int iResult = pkPlayer->GetCulture()->GetLastTurnInfluenceOn(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetInfluencePerTurn();
int CvLuaPlayer::lGetInfluencePerTurn(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	const int iResult = pkPlayer->GetCulture()->GetInfluencePerTurn(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetInfluenceLevel();
int CvLuaPlayer::lGetInfluenceLevel(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, ePlayer, "GetInfluenceLevel"))
	{
		lua_pushinteger(L, NO_INFLUENCE_LEVEL);
		return 1;
	}
	InfluenceLevelTypes eResult = pkPlayer->GetCulture()->GetInfluenceLevel(ePlayer);
	lua_pushinteger(L, (int)eResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetInfluenceTrend();
int CvLuaPlayer::lGetInfluenceTrend(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, ePlayer, "GetInfluenceTrend"))
	{
		lua_pushinteger(L, INFLUENCE_TREND_STATIC);
		return 1;
	}
	InfluenceLevelTrend eResult = pkPlayer->GetCulture()->GetInfluenceTrend(ePlayer);
	lua_pushinteger(L, (int)eResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetTurnsToInfluential();
int CvLuaPlayer::lGetTurnsToInfluential(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, ePlayer, "GetTurnsToInfluential"))
	{
		lua_pushinteger(L, 999);
		return 1;
	}
	const int iResult = pkPlayer->GetCulture()->GetTurnsToInfluential(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetNumCivsInfluentialOn();
int CvLuaPlayer::lGetNumCivsInfluentialOn(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetCulture()->GetNumCivsInfluentialOn();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetNumCivsToBeInfluentialOn();
int CvLuaPlayer::lGetNumCivsToBeInfluentialOn(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetCulture()->GetNumCivsToBeInfluentialOn();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetInfluenceTradeRouteScienceBonus();
int CvLuaPlayer::lGetInfluenceTradeRouteScienceBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes)lua_tointeger(L, 2);
	const int iResult = pkPlayer->GetCulture()->GetInfluenceTradeRouteScienceBonus(eOtherPlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetInfluenceCityStateSpyRankBonus();
int CvLuaPlayer::lGetInfluenceCityStateSpyRankBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eCityStatePlayer = (PlayerTypes)lua_tointeger(L, 2);
	const int iResult = pkPlayer->GetCulture()->GetInfluenceCityStateSpyRankBonus(eCityStatePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetInfluenceMajorCivSpyRankBonus();
int CvLuaPlayer::lGetInfluenceMajorCivSpyRankBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes)lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetInfluenceMajorCivSpyRankBonus"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}
	const int iResult = pkPlayer->GetCulture()->GetInfluenceMajorCivSpyRankBonus(eOtherPlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetInfluenceSpyRankTooltip();
int CvLuaPlayer::lGetInfluenceSpyRankTooltip(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvString szSpyName = lua_tostring(L, 2);
	CvString szRank = lua_tostring(L, 3);
	PlayerTypes eOtherPlayer = (PlayerTypes)lua_tointeger(L, 4);
	if (eOtherPlayer != NO_PLAYER && !(eOtherPlayer >= MAX_MAJOR_CIVS && eOtherPlayer < MAX_CIV_PLAYERS && GET_PLAYER(eOtherPlayer).isMinorCiv())
		&& !IsLuaMajorCivIndex(L, eOtherPlayer, "GetInfluenceSpyRankTooltip"))
	{
		eOtherPlayer = NO_PLAYER;
	}
	const CvString szResult = pkPlayer->GetCulture()->GetInfluenceSpyRankTooltip(szSpyName, szRank, eOtherPlayer);
	lua_pushstring(L, szResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetTourism();
int CvLuaPlayer::lGetTourism(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCulture()->GetTourism());
	return 1;
}
//------------------------------------------------------------------------------
//int GetTourismModifierWith();
int CvLuaPlayer::lGetTourismModifierWith(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	const int iResult = pkPlayer->GetCulture()->GetTourismModifierWith(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//CvString GetTourismModifierWithTooltip();
int CvLuaPlayer::lGetTourismModifierWithTooltip(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushstring(L, pkPlayer->GetCulture()->GetTourismModifierWithTooltip(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
//PublicOpinionTypes GetPublicOpinionType();
int CvLuaPlayer::lGetPublicOpinionType(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCulture()->GetPublicOpinionType());
	return 1;
}
//------------------------------------------------------------------------------
//PolicyBranchTypes GetPublicOpinionPreferredIdeology();
int CvLuaPlayer::lGetPublicOpinionPreferredIdeology(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCulture()->GetPublicOpinionPreferredIdeology());
	return 1;
}
//------------------------------------------------------------------------------
//CvString GetPublicOpinionTooltip();
int CvLuaPlayer::lGetPublicOpinionTooltip(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->GetCulture()->GetPublicOpinionTooltip());
	return 1;
}
//------------------------------------------------------------------------------
//int GetPublicOpinionUnhappiness();
int CvLuaPlayer::lGetPublicOpinionUnhappiness(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCulture()->GetPublicOpinionUnhappiness());
	return 1;
}
//------------------------------------------------------------------------------
//CvString GetPublicOpinionUnhappinessTooltip();
int CvLuaPlayer::lGetPublicOpinionUnhappinessTooltip(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->GetCulture()->GetPublicOpinionUnhappinessTooltip());
	return 1;
}
#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
//int ChangeInfluenceOnAllPlayers(iBaseInfluence, bApplyModifiers=true, bModifyForGameSpeed=false);
int CvLuaPlayer::lChangeInfluenceOnAllPlayers(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iBaseInfluence = lua_tointeger(L, 2);
	bool bApplyModifiers = luaL_optbool(L, 3, true);
	bool bModifyForGameSpeed = luaL_optbool(L, 4, false);

	PlayerTypes eActivePlayer = GC.getGame().getActivePlayer();
	for (uint uiPlayer = 0; uiPlayer < MAX_MAJOR_CIVS; uiPlayer++)
	{
		PlayerTypes eOtherPlayer = (PlayerTypes)uiPlayer;
		if (eOtherPlayer != eActivePlayer) {
			pkPlayer->GetCulture()->ChangeInfluenceOn(eOtherPlayer, iBaseInfluence, bApplyModifiers, bModifyForGameSpeed);
		}
	}
	
	return 0;
}
//------------------------------------------------------------------------------
//int ChangeInfluenceOnPlayer(iOtherPlayer, iBaseInfluence, bApplyModifiers=true, bModifyForGameSpeed=false);
int CvLuaPlayer::lChangeInfluenceOnPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes)lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "ChangeInfluenceOnPlayer"))
	{
		return 0;
	}
	int iBaseInfluence = lua_tointeger(L, 3);
	bool bApplyModifiers = luaL_optbool(L, 4, true);
	bool bModifyForGameSpeed = luaL_optbool(L, 5, false);
	
	pkPlayer->GetCulture()->ChangeInfluenceOn(eOtherPlayer, iBaseInfluence, bApplyModifiers, bModifyForGameSpeed);

	return 0;
}
#endif
#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
//void DoSwapGreatWorks(eFocusYield);
int CvLuaPlayer::lDoSwapGreatWorks(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
#if defined(MOD_GLOBAL_GREATWORK_YIELDTYPES)
	YieldTypes eFocusYield = static_cast<YieldTypes>(lua_tointeger(L, 2));
	pkPlayer->GetCulture()->DoSwapGreatWorks(eFocusYield);
#else
	pkPlayer->GetCulture()->DoSwapGreatWorks();
#endif
	return 0;
}
#endif
//------------------------------------------------------------------------------
//bool HasAvailableGreatWorkSlot(eGreatWorkSlot);
int CvLuaPlayer::lHasAvailableGreatWorkSlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	GreatWorkSlotType eGreatWorkSlot = static_cast<GreatWorkSlotType>(lua_tointeger(L, 2));
	const bool bResult = pkPlayer->GetCulture()->HasAvailableGreatWorkSlot(eGreatWorkSlot);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//CvCity *GetCityOfClosestGreatWorkSlot(int iX, int iY, GreatWorkSlotType eGreatWorkSlot);
int CvLuaPlayer::lGetCityOfClosestGreatWorkSlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iX = lua_tointeger(L, 2);
	int iY = lua_tointeger(L, 3);
	GreatWorkSlotType eGreatWorkSlot = static_cast<GreatWorkSlotType>(lua_tointeger(L, 4));
	BuildingClassTypes eBuildingClass;
	int iSlot;
	CvCity* pkCity = pkPlayer->GetCulture()->GetClosestAvailableGreatWorkSlot(iX, iY, eGreatWorkSlot, &eBuildingClass, &iSlot);
	if (pkCity)
	{
		CvLuaCity::Push(L, pkCity);
		return 1;
	}
	else
	{
		return 0;
	}
}
//------------------------------------------------------------------------------
//BuildingType GetBuildingOfClosestGreatWorkSlot(int iX, int iY, GreatWorkSlotType eGreatWorkSlot);
int CvLuaPlayer::lGetBuildingOfClosestGreatWorkSlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iX = lua_tointeger(L, 2);
	int iY = lua_tointeger(L, 3);
	GreatWorkSlotType eGreatWorkSlot = static_cast<GreatWorkSlotType>(lua_tointeger(L, 4));
	BuildingClassTypes eBuildingClass;
	int iSlot;
	CvCity* pkCity = pkPlayer->GetCulture()->GetClosestAvailableGreatWorkSlot(iX, iY, eGreatWorkSlot, &eBuildingClass, &iSlot);
	if (pkCity)
	{
		int iBuilding = pkPlayer->GetCivBuilding(eBuildingClass);
		lua_pushinteger(L, iBuilding);
		return 1;
	}
	else
	{
		return 0;
	}
}
//------------------------------------------------------------------------------
//CvPlot *GetNextDigCompletePlot();
int CvLuaPlayer::lGetNextDigCompletePlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pkPlot = pkPlayer->GetCulture()->GetNextDigCompletePlot();
	CvLuaPlot::Push(L, pkPlot);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetWrittenArtifactCulture(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iCulture = pkPlayer->GetCulture()->GetWrittenArtifactCulture();
	lua_pushinteger(L, iCulture);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumGreatWorks(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	bool bIncludeArtifact = luaL_optbool(L, 2, true);
	bool bIncludeGreatWork = luaL_optbool(L, 3, true);
	int iNumWorks = pkPlayer->GetCulture()->GetNumGreatWorks(bIncludeArtifact, bIncludeGreatWork);
	lua_pushinteger(L, iNumWorks);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumGreatWorkSlots(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iNumWorks = pkPlayer->GetCulture()->GetNumGreatWorkSlots();
	lua_pushinteger(L, iNumWorks);
	return 1;
}
//--------------------------------------------------------------------------------
//int GetFaith();
int CvLuaPlayer::lGetFaith(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetFaith);
}
//------------------------------------------------------------------------------
//void SetFaith(int iNewValue);
int CvLuaPlayer::lSetFaith(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetFaith);
}
//------------------------------------------------------------------------------
//void ChangeFaith(int iNewValue);
int CvLuaPlayer::lChangeFaith(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeFaith);
}
//------------------------------------------------------------------------------
//int GetTotalFaithPerTurn();
int CvLuaPlayer::lGetTotalFaithPerTurn(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetTotalFaithPerTurn);
}
//------------------------------------------------------------------------------
//int GetFaithPerTurnFromCities();
int CvLuaPlayer::lGetFaithPerTurnFromCities(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetFaithPerTurnFromCities);
}
//------------------------------------------------------------------------------
//int GetFaithPerTurnFromMinorCivs();
int CvLuaPlayer::lGetFaithPerTurnFromMinorCivs(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetFaithPerTurnFromMinorCivs);
}
//------------------------------------------------------------------------------
//int GetFaithPerTurnFromReligion();
int CvLuaPlayer::lGetFaithPerTurnFromReligion(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetFaithPerTurnFromReligion);
}
//------------------------------------------------------------------------------
//bool HasCreatedPantheon();
int CvLuaPlayer::lHasCreatedPantheon(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const bool bResult = pkPlayer->GetReligions()->HasCreatedPantheon();
	lua_pushboolean(L, bResult);

	return 1;
}
//------------------------------------------------------------------------------
//bool GetBeliefInPantheon();
int CvLuaPlayer::lGetBeliefInPantheon(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const BeliefTypes eBelief = GC.getGame().GetGameReligions()->GetBeliefInPantheon(pkPlayer->GetID());
	lua_pushinteger(L, eBelief);

	return 1;
}
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_RELIGION)
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetBeliefsInPantheon(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_createtable(L, 0, 0);
	const int t = lua_gettop(L);
	int idx = 1;

	// If this player has created a (local) religion, we need to use that instead!
	ReligionTypes eReligion = GC.getGame().GetGameReligions()->GetReligionCreatedByPlayer(pkPlayer->GetID());
	if (eReligion == NO_RELIGION) eReligion = RELIGION_PANTHEON;

	CvReligionBeliefs beliefs = GC.getGame().GetGameReligions()->GetReligion(eReligion, pkPlayer->GetID())->m_Beliefs;
	for(int iI = 0; iI < beliefs.GetNumBeliefs(); iI++)
	{
		const BeliefTypes eBelief = beliefs.GetBelief(iI);
		lua_pushinteger(L, eBelief);
		lua_rawseti(L, t, idx++);
	}

	return 1;
}
#endif
//------------------------------------------------------------------------------
//bool CanCreatePantheon();
int CvLuaPlayer::lCanCreatePantheon(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	bool bCheckFaith = lua_toboolean(L, 2);

	const bool bResult = GC.getGame().GetGameReligions()->CanCreatePantheon(pkPlayer->GetID(), bCheckFaith) == CvGameReligions::FOUNDING_OK;
	lua_pushboolean(L, bResult);

	return 1;
}
//------------------------------------------------------------------------------
//bool HasCreatedReligion();
int CvLuaPlayer::lHasCreatedReligion(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_RELIGION_LOCAL_RELIGIONS)
	const bool bIgnoreLocal = luaL_optbool(L, 2, false);
	const bool bResult = pkPlayer->GetReligions()->HasCreatedReligion(bIgnoreLocal);
#else
	const bool bResult = pkPlayer->GetReligions()->HasCreatedReligion();
#endif
	lua_pushboolean(L, bResult);

	return 1;
}
//------------------------------------------------------------------------------
//bool GetReligionCreatedByPlayer();
int CvLuaPlayer::lGetReligionCreatedByPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const ReligionTypes eReligion = pkPlayer->GetReligions()->GetReligionCreatedByPlayer();
	lua_pushinteger(L, eReligion);

	return 1;
}
//------------------------------------------------------------------------------
//bool GetFoundedReligionEnemyCityCombatMod();
int CvLuaPlayer::lGetFoundedReligionEnemyCityCombatMod(lua_State* L)
{
	int iRtnValue = 0;

	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pkPlot = CvLuaPlot::GetInstance(L, 2);
	if(pkPlot)
	{
		CvCity* pPlotCity = pkPlot->getWorkingCity();
		if(pPlotCity)
		{
			CvGameReligions* pReligions = GC.getGame().GetGameReligions();
			ReligionTypes eReligion = pPlotCity->GetCityReligions()->GetReligiousMajority();
			ReligionTypes eFoundedReligion = pReligions->GetFounderBenefitsReligion(pkPlayer->GetID());
			if(eFoundedReligion != NO_RELIGION && eReligion == eFoundedReligion)
			{
				const CvReligion* pReligion = pReligions->GetReligion(eFoundedReligion, pkPlayer->GetID());
				if(pReligion)
				{
					iRtnValue = pReligion->m_Beliefs.GetCombatModifierEnemyCities();
				}
			}
		}

	}
	lua_pushinteger(L, iRtnValue);

	return 1;
}
//------------------------------------------------------------------------------
//bool GetFoundedReligionFriendlyCityCombatMod();
int CvLuaPlayer::lGetFoundedReligionFriendlyCityCombatMod(lua_State* L)
{
	int iRtnValue = 0;

	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pkPlot = CvLuaPlot::GetInstance(L, 2);
	if(pkPlot)
	{
		CvCity* pPlotCity = pkPlot->getWorkingCity();
		if(pPlotCity)
		{
			CvGameReligions* pReligions = GC.getGame().GetGameReligions();
			ReligionTypes eReligion = pPlotCity->GetCityReligions()->GetReligiousMajority();
			ReligionTypes eFoundedReligion = pReligions->GetFounderBenefitsReligion(pkPlayer->GetID());
			if(eFoundedReligion != NO_RELIGION && eReligion == eFoundedReligion)
			{
				const CvReligion* pReligion = pReligions->GetReligion(eFoundedReligion, pkPlayer->GetID());
				if(pReligion)
				{
					iRtnValue = pReligion->m_Beliefs.GetCombatModifierFriendlyCities();
				}
			}
		}

	}
	lua_pushinteger(L, iRtnValue);

	return 1;
}
//------------------------------------------------------------------------------
// int GetMinimumFaithNextGreatProphet() const
int CvLuaPlayer::lGetMinimumFaithNextGreatProphet(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	int iFaith = pkPlayer->GetReligions()->GetCostNextProphet(true /*bIncludeBeliefDiscounts*/, true /*bAdjustForSpeedDifficulty*/);
	lua_pushinteger(L, iFaith);

	return 1;
}
//------------------------------------------------------------------------------
// bool HasReligionInMostCities() const
int CvLuaPlayer::lHasReligionInMostCities(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	ReligionTypes eReligion = (ReligionTypes)lua_tointeger(L, 2);

	bool bResult = pkPlayer->GetReligions()->HasReligionInMostCities(eReligion);
	lua_pushboolean(L, bResult);

	return 1;
}
//------------------------------------------------------------------------------
// bool DoesUnitPassFaithPurchaseCheck(UnitTypes eUnit)
int CvLuaPlayer::lDoesUnitPassFaithPurchaseCheck(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	UnitTypes eUnit = (UnitTypes)lua_tointeger(L, 2);

	bool bRtnValue = CvReligionAIHelpers::DoesUnitPassFaithPurchaseCheck(*pkPlayer, eUnit);

	lua_pushboolean(L, bRtnValue);

	return 1;
}
//------------------------------------------------------------------------------
//int GetHappiness();
int CvLuaPlayer::lGetHappiness(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappiness);
}
//------------------------------------------------------------------------------
//void SetHappiness(int iNewValue);
int CvLuaPlayer::lSetHappiness(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetHappiness);
}

//------------------------------------------------------------------------------
//int GetExcessHappiness();
int CvLuaPlayer::lGetExcessHappiness(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetExcessHappiness);
}

//------------------------------------------------------------------------------
//bool IsEmpireUnhappy() const;
int CvLuaPlayer::lIsEmpireUnhappy(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::IsEmpireUnhappy);
}

//------------------------------------------------------------------------------
//bool IsEmpireVeryUnhappy() const;
int CvLuaPlayer::lIsEmpireVeryUnhappy(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::IsEmpireVeryUnhappy);
}

//------------------------------------------------------------------------------
//bool IsEmpireSuperUnhappy() const;
int CvLuaPlayer::lIsEmpireSuperUnhappy(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::IsEmpireSuperUnhappy);
}

//------------------------------------------------------------------------------
//int GetHappinessFromPolicies() const;
int CvLuaPlayer::lGetHappinessFromPolicies(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromPolicies);
}

//------------------------------------------------------------------------------
//int GetHappinessFromCities() const;
int CvLuaPlayer::lGetHappinessFromCities(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromCities);
}

//------------------------------------------------------------------------------
//int GetHappinessFromBuildings() const;
int CvLuaPlayer::lGetHappinessFromBuildings(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromBuildings);
}

//------------------------------------------------------------------------------
//int GetExtraHappinessPerCity() const;
int CvLuaPlayer::lGetExtraHappinessPerCity(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetExtraHappinessPerCity);
}

//------------------------------------------------------------------------------
//void ChangeExtraHappinessPerCity(int iChange);
int CvLuaPlayer::lChangeExtraHappinessPerCity(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeExtraHappinessPerCity);
}

//------------------------------------------------------------------------------
//int GetHappinessFromResources() const;
int CvLuaPlayer::lGetHappinessFromResources(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromResources);
}

//------------------------------------------------------------------------------
//int GetHappinessFromResourceVariety() const;
int CvLuaPlayer::lGetHappinessFromResourceVariety(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromResourceVariety);
}

//------------------------------------------------------------------------------
//int GetCSLuxuryHappinessModifier() const;
int CvLuaPlayer::lGetCSLuxuryHappinessModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCSLuxuryHappinessModifier);
}

//------------------------------------------------------------------------------
//int GetCSLuxuryHappinessValue() const;
int CvLuaPlayer::lGetCSLuxuryHappinessValue(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCSLuxuryHappinessValue);
}

//------------------------------------------------------------------------------
//int GetTotalLuxuryHappinessModifier() const;
int CvLuaPlayer::lGetTotalLuxuryHappinessModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetTotalLuxuryHappinessModifier);
}

//------------------------------------------------------------------------------
//int GetTotalLuxuryHappinessValue() const;
int CvLuaPlayer::lGetTotalLuxuryHappinessValue(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetTotalLuxuryHappinessValue);
}

//------------------------------------------------------------------------------
//int GetCrossContinentRouteUnhappinessReduction() const;
int CvLuaPlayer::lGetCrossContinentRouteUnhappinessReduction(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCrossContinentRouteUnhappinessReduction);
}

//------------------------------------------------------------------------------
//int GetCityStateSpecialistPointRate(SpecialistTypes eSpecialist) const;
int CvLuaPlayer::lGetCityStateSpecialistPointRate(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	SpecialistTypes eSpecialist = (SpecialistTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetCityStateSpecialistPointRate(eSpecialist));
	return 1;
}

//------------------------------------------------------------------------------
//int GetCSUAGreatPersonRateModifierFromGreatWorks() const;
int CvLuaPlayer::lGetCSUAGreatPersonRateModifierFromGreatWorks(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCSUAGreatPersonRateModifierFromGreatWorks());
	return 1;
}

//------------------------------------------------------------------------------
//int GetCSUAFaithRefundPerDonationPercent() const;
int CvLuaPlayer::lGetCSUAFaithRefundPerDonationPercent(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCSUAFaithRefundPerDonationPercent());
	return 1;
}

//------------------------------------------------------------------------------
//bool HasCSUAGoldDonationGamble() const;
int CvLuaPlayer::lHasCSUAGoldDonationGamble(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->HasCSUAGoldDonationGamble());
	return 1;
}

//------------------------------------------------------------------------------
//int GetCSUACityAttackIgnoreBuildingDefensePercent() const;
int CvLuaPlayer::lGetCSUACityAttackIgnoreBuildingDefensePercent(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCSACityAttackIgnoreBuildingDefensePercent());
	return 1;
}

//------------------------------------------------------------------------------
//int GetCSUAWoundedFixedDamage() const;
int CvLuaPlayer::lGetCSUAWoundedFixedDamage(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCSAWoundedFixedDamage());
	return 1;
}

//------------------------------------------------------------------------------
//int GetCSUAImmigrationRateModifier() const;
int CvLuaPlayer::lGetCSUAImmigrationRateModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCSUAImmigrationRateModifier());
	return 1;
}

//------------------------------------------------------------------------------
//int GetCSUAEmigrationRateModifier() const;
int CvLuaPlayer::lGetCSUAEmigrationRateModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCSUAEmigrationRateModifier());
	return 1;
}

//------------------------------------------------------------------------------
//int GetCSUACultureVictoryProgressModifier() const;
int CvLuaPlayer::lGetCSUACultureVictoryProgressModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCSUACultureVictoryProgressModifier());
	return 1;
}

//------------------------------------------------------------------------------
//void RefreshCSAlliesFriends();
// Recomputes city-state ally/friend counts and the CSUA effects derived from them.
// Normally only runs in doTurn(); exported so Lua can force a refresh right after a game load.
int CvLuaPlayer::lRefreshCSAlliesFriends(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	pkPlayer->RefreshCSAlliesFriends();
	return 0;
}

//------------------------------------------------------------------------------
//int GetExtraHappinessPerLuxury() const;
int CvLuaPlayer::lGetExtraHappinessPerLuxury(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetExtraHappinessPerLuxury);
}

//------------------------------------------------------------------------------
//int GetHappinessFromReligion() const;
int CvLuaPlayer::lGetHappinessFromReligion(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromReligion);
}

//------------------------------------------------------------------------------
//int GetHappinessFromNaturalWonders() const;
int CvLuaPlayer::lGetHappinessFromNaturalWonders(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromNaturalWonders);
}

//------------------------------------------------------------------------------
//int GetHappinessFromLeagues() const;
int CvLuaPlayer::lGetHappinessFromLeagues(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromLeagues);
}

//------------------------------------------------------------------------------
//int GetUnhappiness() const;
int CvLuaPlayer::lGetUnhappiness(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetUnhappiness);
}

//------------------------------------------------------------------------------
//int GetUnhappinessForecast() const;
int CvLuaPlayer::lGetUnhappinessForecast(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkAssumeCityAnnexed = CvLuaCity::GetInstance(L, 2, false);
	CvCity* pkAssumeCityPuppeted = CvLuaCity::GetInstance(L, 3, false);

	int iUnhappiness = pkPlayer->DoUpdateTotalUnhappiness(pkAssumeCityAnnexed, pkAssumeCityPuppeted);
	lua_pushinteger(L, iUnhappiness);
	return 1;
}

//------------------------------------------------------------------------------
//int GetUnhappinessFromCityForUI() const;
int CvLuaPlayer::lGetUnhappinessFromCityForUI(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 2, false);

	const int iUnhappiness = pkPlayer->GetUnhappinessFromCityForUI(pkCity);
	lua_pushinteger(L, iUnhappiness);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetUnhappinessFromCityCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pAnnexedCity = CvLuaCity::GetInstance(L, 2, false);
	CvCity* pPuppetedCity = CvLuaCity::GetInstance(L, 3, false);
	const int iResult = pkPlayer->GetUnhappinessFromCityCount(pAnnexedCity, pPuppetedCity);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetUnhappinessFromCorruption() const;
int CvLuaPlayer::lGetUnhappinessFromCorruption(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pAnnexedCity = CvLuaCity::GetInstance(L, 2, false);
	CvCity* pPuppetedCity = CvLuaCity::GetInstance(L, 3, false);
	const int iResult = pkPlayer->GetUnhappinessFromCorruption(pAnnexedCity, pPuppetedCity);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetUnhappinessFromCapturedCityCount() const;
int CvLuaPlayer::lGetUnhappinessFromCapturedCityCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetUnhappinessFromCapturedCityCount);
}

//------------------------------------------------------------------------------
//int GetUnhappinessFromCityPopulation() const;
int CvLuaPlayer::lGetUnhappinessFromCityPopulation(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetUnhappinessFromCityPopulation);
}

//------------------------------------------------------------------------------
//int GetUnhappinessFromCitySpecialists() const;
int CvLuaPlayer::lGetUnhappinessFromCitySpecialists(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pAnnexedCity = CvLuaCity::GetInstance(L, 2, false);
	CvCity* pPuppetedCity = CvLuaCity::GetInstance(L, 3, false);
	const int iResult = pkPlayer->GetUnhappinessFromCitySpecialists(pAnnexedCity, pPuppetedCity);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetUnhappinessFromPuppetCityPopulation() const;
int CvLuaPlayer::lGetUnhappinessFromPuppetCityPopulation(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetUnhappinessFromPuppetCityPopulation);
}

//------------------------------------------------------------------------------
//int GetUnhappinessFromOccupiedCities() const;
int CvLuaPlayer::lGetUnhappinessFromOccupiedCities(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetUnhappinessFromOccupiedCities);
}

//------------------------------------------------------------------------------
//int GetUnhappinessFromPublicOpinion() const;
int CvLuaPlayer::lGetUnhappinessFromPublicOpinion(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetCulture()->GetPublicOpinionUnhappiness();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetUnhappinessFromUnits() const;
int CvLuaPlayer::lGetUnhappinessFromUnits(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetUnhappinessFromUnits);
}

//------------------------------------------------------------------------------
//void ChangeUnhappinessFromUnits(int iChange);
int CvLuaPlayer::lChangeUnhappinessFromUnits(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeUnhappinessFromUnits);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetUnhappinessMod(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetUnhappinessMod);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCityCountUnhappinessMod(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCityCountUnhappinessMod);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetOccupiedPopulationUnhappinessMod(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetOccupiedPopulationUnhappinessMod);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCapitalUnhappinessMod(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCapitalUnhappinessMod);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTraitCityUnhappinessMod(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerTraits()->GetCityUnhappinessModifier();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTraitPopUnhappinessMod(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerTraits()->GetPopulationUnhappinessModifier();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lIsHalfSpecialistUnhappiness(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isHalfSpecialistUnhappiness);
}

//------------------------------------------------------------------------------
//int GetHappinessPerGarrisonedUnit() const;
int CvLuaPlayer::lGetHappinessPerGarrisonedUnit(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessPerGarrisonedUnit);
}
//------------------------------------------------------------------------------
//void SetHappinessPerGarrisonedUnit(int iValue);
int CvLuaPlayer::lSetHappinessPerGarrisonedUnit(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetHappinessPerGarrisonedUnit);
}
//------------------------------------------------------------------------------
//void ChangeHappinessPerGarrisonedUnit(int iChange);
int CvLuaPlayer::lChangeHappinessPerGarrisonedUnit(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeHappinessPerGarrisonedUnit);
}
//------------------------------------------------------------------------------
//int GetHappinessFromTradeRoutes() const;
int CvLuaPlayer::lGetHappinessFromTradeRoutes(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromTradeRoutes);
}
//------------------------------------------------------------------------------
//int GetHappinessPerTradeRoute() const;
int CvLuaPlayer::lGetHappinessPerTradeRoute(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessPerTradeRoute);
}
//------------------------------------------------------------------------------
//void SetHappinessPerTradeRoute(int iValue);
int CvLuaPlayer::lSetHappinessPerTradeRoute(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetHappinessPerTradeRoute);
}
//------------------------------------------------------------------------------
//void ChangeHappinessPerTradeRoute(int iChange);
int CvLuaPlayer::lChangeHappinessPerTradeRoute(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeHappinessPerTradeRoute);
}
//------------------------------------------------------------------------------
//void GetTradeRouteModifier ()
int CvLuaPlayer::lGetCityConnectionTradeRouteGoldModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetTreasury()->GetCityConnectionTradeRouteGoldModifier();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//void GetInternationalTradeRoutePlotToolTip ()
int CvLuaPlayer::lGetInternationalTradeRoutePlotToolTip(lua_State* L)
{
	lua_createtable(L, 0, 0);
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pPlot = CvLuaPlot::GetInstance(L, 2, false);
	std::vector<CvString> astrToolTips;
	astrToolTips = pkPlayer->GetTrade()->GetPlotToolTips(pPlot);

	int index = 1;
	for (int i = astrToolTips.size(); i > 0; i--)
	{
		lua_createtable(L, 0, 0);
		const int t = lua_gettop(L);
		lua_pushstring(L, astrToolTips[i - 1]);
		lua_setfield(L, t, "String");
		lua_rawseti(L, -2, index++);
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRoutePlotMouseoverToolTip(lua_State* L)
{
	lua_createtable(L, 0, 0);
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pPlot = CvLuaPlot::GetInstance(L, 2, false);
	std::vector<CvString> astrToolTips;
	astrToolTips = pkPlayer->GetTrade()->GetPlotMouseoverToolTips(pPlot);

	int index = 1;
	for (int i = astrToolTips.size(); i > 0; i--)
	{
		lua_createtable(L, 0, 0);
		const int t = lua_gettop(L);
		lua_pushstring(L, astrToolTips[i - 1]);
		lua_setfield(L, t, "String");
		lua_rawseti(L, -2, index++);
	}

	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumInternationalTradeRoutesUsed(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetTrade()->GetNumTradeRoutesUsed(true);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumInternationalTradeRoutesAvailable(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetTrade()->GetNumTradeRoutesPossible();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_TRADEROUTES)
int CvLuaPlayer::lGetPotentialInternationalTradeRouteDestinationsFrom(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvUnit* pkUnit = CvLuaUnit::GetInstance(L, 2, false);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 3, false);;

	return GetPotentialInternationalTradeRouteDestinationsHelper(L, pkPlayer, pkUnit, pkCity->plot());
}

int CvLuaPlayer::lGetPotentialInternationalTradeRouteDestinations(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvUnit* pkUnit = CvLuaUnit::GetInstance(L, 2, false);

	return GetPotentialInternationalTradeRouteDestinationsHelper(L, pkPlayer, pkUnit, pkUnit->plot());
}

int CvLuaPlayer::GetPotentialInternationalTradeRouteDestinationsHelper(lua_State* L, CvPlayerAI* pkPlayer, CvUnit* pkUnit, CvPlot* pkUnitPlot)
{
#else
int CvLuaPlayer::lGetPotentialInternationalTradeRouteDestinations(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvUnit* pkUnit = CvLuaUnit::GetInstance(L, 2, false);
	CvPlot* pkUnitPlot = pkUnit->plot();
#endif

	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();

	int iOriginX = pkUnitPlot->getX();
	int iOriginY = pkUnitPlot->getY();
	CvCity* pOriginCity = pkUnitPlot->getPlotCity();

	lua_createtable(L, 0, 0);
	int index = 1;

	if (pkUnit->canMakeTradeRoute(pkUnitPlot))
	{
		TradeConnection kTradeConnection;
		kTradeConnection.m_eOriginOwner = pkPlayer->GetID();
		kTradeConnection.m_iOriginX = iOriginX;
		kTradeConnection.m_iOriginY = iOriginY;
		kTradeConnection.m_eDomain = pkUnit->getDomainType();

		PlayerTypes ePlayer = NO_PLAYER;
		for (uint ui = 0; ui < MAX_CIV_PLAYERS; ui++)
		{
			ePlayer = (PlayerTypes)ui;

			if (!GET_PLAYER(ePlayer).isAlive())
			{
				continue;
			}

			if (GET_PLAYER(ePlayer).isBarbarian())
			{
				continue;
			}

			CvPlayerTrade* pOtherPlayerTrade = GET_PLAYER(ePlayer).GetTrade();

			int iCityLoop;
			CvCity* pLoopCity = NULL;
			for(pLoopCity = GET_PLAYER(ePlayer).firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(ePlayer).nextCity(&iCityLoop))
			{
				int iLoopCityX = pLoopCity->getX();
				int iLoopCityY = pLoopCity->getY();

				for (uint uiConnectionType = 0; uiConnectionType < NUM_TRADE_CONNECTION_TYPES; uiConnectionType++)
				{
					TradeConnectionType eConnectionType = (TradeConnectionType)uiConnectionType;
					if (pkUnit->canMakeTradeRouteAt(pkUnitPlot, iLoopCityX, iLoopCityY, eConnectionType))
					{
						kTradeConnection.m_iDestX = iLoopCityX;
						kTradeConnection.m_iDestY = iLoopCityY;
						kTradeConnection.m_eDestOwner = ePlayer;
						kTradeConnection.m_eConnectionType = eConnectionType;

						lua_createtable(L, 0, 0);
						const int t = lua_gettop(L);
						lua_pushinteger(L, pLoopCity->getX());
						lua_setfield(L, t, "X");
						lua_pushinteger(L, pLoopCity->getY());
						lua_setfield(L, t, "Y");
						lua_pushinteger(L, uiConnectionType);
						lua_setfield(L, t, "TradeConnectionType");
						
						ReligionTypes eToReligion = NO_RELIGION;
						int iToPressureAmount = 0;
						ReligionTypes eFromReligion = NO_RELIGION;
						int iFromPressureAmount = 0;

						pOriginCity->GetCityReligions()->WouldExertTradeRoutePressureToward(pLoopCity, eToReligion, iToPressureAmount);
						pLoopCity->GetCityReligions()->WouldExertTradeRoutePressureToward(pOriginCity, eFromReligion, iFromPressureAmount);

						int iTradeReligionModifer = pkPlayer->GetPlayerTraits()->GetTradeReligionModifier();
						if (iTradeReligionModifer != 0)
						{
							iToPressureAmount *= 100 + iTradeReligionModifer;
							iToPressureAmount /= 100;
						}

						// Internally pressure is now 10 times greater than what is shown to user
						iToPressureAmount /= GC.getRELIGION_MISSIONARY_PRESSURE_MULTIPLIER();
						iFromPressureAmount /= GC.getRELIGION_MISSIONARY_PRESSURE_MULTIPLIER();

						lua_pushinteger(L, eToReligion);
						lua_setfield(L, t, "ToReligion");
						lua_pushinteger(L, iToPressureAmount);
						lua_setfield(L, t, "ToPressureAmount");
						lua_pushinteger(L, eFromReligion);
						lua_setfield(L, t, "FromReligion");
						lua_pushinteger(L, iFromPressureAmount);
						lua_setfield(L, t, "FromPressureAmount");

						lua_pushboolean(L, pPlayerTrade->IsPreviousTradeRoute(pOriginCity, pLoopCity, pkUnit->getDomainType(), eConnectionType));
						lua_setfield(L, t, "OldTradeRoute");

						int iInnerIndex = 1;
						lua_createtable(L, 0, 0);
						for (uint uiYield = 0; uiYield < NUM_YIELD_TYPES; uiYield++)
						{
							lua_createtable(L, 0, 0);
							const int t2 = lua_gettop(L);
							lua_pushinteger(L, pPlayerTrade->GetTradeConnectionValueTimes100(kTradeConnection, (YieldTypes)uiYield, true));
							lua_setfield(L, t2, "Mine");
							lua_pushinteger(L, pOtherPlayerTrade->GetTradeConnectionValueTimes100(kTradeConnection, (YieldTypes)uiYield, false));
							lua_setfield(L, t2, "Theirs");
							lua_rawseti(L, -2, iInnerIndex++);
						}
						lua_setfield(L, t, "Yields");
						lua_rawseti(L, -2, index++);
					}
				}
			}
		}
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteBaseBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	bool bOrigin = lua_toboolean(L, 4);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();

	int iResult = pPlayerTrade->GetTradeConnectionBaseValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	lua_pushinteger(L, iResult);

	return 1;
}

//------------------------------------------------------------------------------


//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteGPTBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	bool bOrigin = lua_toboolean(L, 4);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();

	int iResult = pPlayerTrade->GetTradeConnectionGPTValueTimes100(kTradeConnection, YIELD_GOLD, true, bOrigin);
	lua_pushinteger(L, iResult);

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteResourceBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	bool bOrigin = lua_toboolean(L, 4);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();

	int iResult = pPlayerTrade->GetTradeConnectionResourceValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	lua_pushinteger(L, iResult);

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteResourceTraitModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetPlayerTraits()->GetTradeRouteResourceModifier());

	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteExclusiveBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();

	int iResult = pPlayerTrade->GetTradeConnectionExclusiveValueTimes100(kTradeConnection, YIELD_GOLD);
	lua_pushinteger(L, iResult);

	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteYourBuildingBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);
	bool bOrigin = lua_toboolean(L, 5);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;

	int iResult = pPlayerTrade->GetTradeConnectionYourBuildingValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	lua_pushinteger(L, iResult);
	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteTheirBuildingBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);
	bool bOrigin = lua_toboolean(L, 5);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;

	int iResult = pPlayerTrade->GetTradeConnectionTheirBuildingValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	lua_pushinteger(L, iResult);
	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRoutePolicyBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;
	kTradeConnection.m_eConnectionType = TRADE_CONNECTION_INTERNATIONAL;

	int iResult = pPlayerTrade->GetTradeConnectionPolicyValueTimes100(kTradeConnection, YIELD_GOLD);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteCityStateBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;
	kTradeConnection.m_eConnectionType = TRADE_CONNECTION_INTERNATIONAL;

	int iResult = pPlayerTrade->GetTradeConnectionCityStateValueTimes100(kTradeConnection, YIELD_GOLD);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteOtherTraitBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);
	bool bOrigin = lua_toboolean(L, 5);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;
	kTradeConnection.m_eConnectionType = TRADE_CONNECTION_INTERNATIONAL;

	int iResult = pPlayerTrade->GetTradeConnectionOtherTraitValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	lua_pushinteger(L, iResult);
	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteTraitBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);
	bool bOrigin = lua_toboolean(L, 5);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;
	kTradeConnection.m_eConnectionType = TRADE_CONNECTION_INTERNATIONAL;

	int iResult = pPlayerTrade->GetTradeConnectionTraitValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	lua_pushinteger(L, iResult);
	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteRiverModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);
	bool bOrigin = lua_toboolean(L, 5);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;

	int iResult = pPlayerTrade->GetTradeConnectionRiverValueModifierTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	lua_pushinteger(L, iResult);
	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteDomainModifier(lua_State* L)
{
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 2);
	int iResult = GC.getGame().GetGameTrade()->GetDomainModifierTimes100(eDomain);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
// Returns the 11 fixed-value components of the gold base plus their sum (all x100).
// Order (mirrors GetTradeConnectionValueTimes100 gold origin branch, traits split):
//   total, base, gptOrigin, gptDest, resource, exclusive, policy, cityState,
//   yourBuilding, theirBuilding, trait, otherTrait
int CvLuaPlayer::lGetInternationalTradeRouteBaseValueDetail(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);
	bool bOrigin = lua_toboolean(L, 5);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;
	kTradeConnection.m_eConnectionType = TRADE_CONNECTION_INTERNATIONAL;

	int iBase = pPlayerTrade->GetTradeConnectionBaseValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	int iGPTOrigin = pPlayerTrade->GetTradeConnectionGPTValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin, true);
	int iGPTDest = pPlayerTrade->GetTradeConnectionGPTValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin, false);
	int iResource = pPlayerTrade->GetTradeConnectionResourceValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	int iExclusive = pPlayerTrade->GetTradeConnectionExclusiveValueTimes100(kTradeConnection, YIELD_GOLD);
	int iPolicy = pPlayerTrade->GetTradeConnectionPolicyValueTimes100(kTradeConnection, YIELD_GOLD);
	int iCityState = pPlayerTrade->GetTradeConnectionCityStateValueTimes100(kTradeConnection, YIELD_GOLD);
	int iYourBuilding = pPlayerTrade->GetTradeConnectionYourBuildingValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	int iTheirBuilding = pPlayerTrade->GetTradeConnectionTheirBuildingValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	int iTrait = pPlayerTrade->GetTradeConnectionTraitValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	int iOtherTrait = pPlayerTrade->GetTradeConnectionOtherTraitValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);

	int iTotal = iBase + iGPTOrigin + iGPTDest + iResource + iExclusive + iPolicy + iCityState + iYourBuilding + iTheirBuilding + iTrait + iOtherTrait;

	lua_pushinteger(L, iTotal);
	lua_pushinteger(L, iBase);
	lua_pushinteger(L, iGPTOrigin);
	lua_pushinteger(L, iGPTDest);
	lua_pushinteger(L, iResource);
	lua_pushinteger(L, iExclusive);
	lua_pushinteger(L, iPolicy);
	lua_pushinteger(L, iCityState);
	lua_pushinteger(L, iYourBuilding);
	lua_pushinteger(L, iTheirBuilding);
	lua_pushinteger(L, iTrait);
	lua_pushinteger(L, iOtherTrait);

	return 12;
}

#if defined(MOD_SP_UNIQUE_CITYSTATE)
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCSUATradeRouteGoldModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;
	kTradeConnection.m_eConnectionType = TRADE_CONNECTION_INTERNATIONAL;

	int iResult = pkPlayer->GetCSUATradeRouteGoldModifier(kTradeConnection);
	lua_pushinteger(L, iResult);
	return 1;
}
#endif

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteTotal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);
	bool bOrigin = lua_toboolean(L, 5);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;

	if (pOriginCity->getOwner() != pDestCity->getOwner())
	{
		kTradeConnection.m_eConnectionType = TRADE_CONNECTION_INTERNATIONAL;
	}

	int iResult = pPlayerTrade->GetTradeConnectionValueTimes100(kTradeConnection, YIELD_GOLD, bOrigin);
	lua_pushinteger(L, iResult);

	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetInternationalTradeRouteScience(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	CvCity* pOriginCity = CvLuaCity::GetInstance(L, 2, true);
	CvCity* pDestCity = CvLuaCity::GetInstance(L, 3, true);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 4);
	bool bOrigin = lua_toboolean(L, 5);

	TradeConnection kTradeConnection;
	kTradeConnection.m_iOriginX = pOriginCity->getX();
	kTradeConnection.m_iOriginY = pOriginCity->getY();
	kTradeConnection.m_iDestX = pDestCity->getX();
	kTradeConnection.m_iDestY = pDestCity->getY();
	kTradeConnection.m_eOriginOwner = pOriginCity->getOwner();
	kTradeConnection.m_eDestOwner = pDestCity->getOwner();
	kTradeConnection.m_eDomain = eDomain;

	if (pOriginCity->getOwner() != pDestCity->getOwner())
	{
		kTradeConnection.m_eConnectionType = TRADE_CONNECTION_INTERNATIONAL;
	}

	int iResult = pPlayerTrade->GetTradeConnectionValueTimes100(kTradeConnection, YIELD_SCIENCE, bOrigin);
	lua_pushinteger(L, iResult);

	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPotentialTradeUnitNewHomeCity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvUnit* pkUnit = CvLuaUnit::GetInstance(L, 2, false);
	CvPlot* pkUnitPlot = pkUnit->plot();

	lua_createtable(L, 0, 0);
	int index = 1;

	if (pkUnit->canChangeTradeUnitHomeCity(pkUnitPlot))
	{
		int iCityLoop;
		CvCity* pLoopCity = NULL;
		for(pLoopCity = pkPlayer->firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = pkPlayer->nextCity(&iCityLoop))
		{
			int iLoopCityX = pLoopCity->getX();
			int iLoopCityY = pLoopCity->getY();

			// can't change to its own home city
			if (pLoopCity->plot() == pkUnitPlot)
			{
				continue;
			}

			if (pkUnit->canChangeTradeUnitHomeCityAt(pkUnitPlot, iLoopCityX, iLoopCityY))
			{
				lua_createtable(L, 0, 0);
				const int t = lua_gettop(L);
				lua_pushinteger(L, pLoopCity->getX());
				lua_setfield(L, t, "X");
				lua_pushinteger(L, pLoopCity->getY());
				lua_setfield(L, t, "Y");
				lua_rawseti(L, -2, index++);
			}
		}
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPotentialAdmiralNewPort(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvUnit* pkUnit = CvLuaUnit::GetInstance(L, 2, false);
	CvPlot* pkUnitPlot = pkUnit->plot();

	lua_createtable(L, 0, 0);
	int index = 1;

	if (pkUnit->canChangeAdmiralPort(pkUnitPlot))
	{
		int iCityLoop;
		CvCity* pLoopCity = NULL;
		for(pLoopCity = pkPlayer->firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = pkPlayer->nextCity(&iCityLoop))
		{
			int iLoopCityX = pLoopCity->getX();
			int iLoopCityY = pLoopCity->getY();

			// can't change to its own home city
			if (pLoopCity->plot() == pkUnitPlot)
			{
				continue;
			}

			if (pkUnit->canChangeAdmiralPortAt(pkUnitPlot, iLoopCityX, iLoopCityY))
			{
				lua_createtable(L, 0, 0);
				const int t = lua_gettop(L);
				lua_pushinteger(L, pLoopCity->getX());
				lua_setfield(L, t, "X");
				lua_pushinteger(L, pLoopCity->getY());
				lua_setfield(L, t, "Y");
				lua_rawseti(L, -2, index++);
			}
		}
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumAvailableTradeUnits(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 2);
	CvGameTrade* pTrade = GC.getGame().GetGameTrade();

	int iCount = 0;
	int iLoopUnit;
	CvUnit* pLoopUnit;
	for (pLoopUnit = pkPlayer->firstUnit(&iLoopUnit); pLoopUnit != NULL; pLoopUnit = pkPlayer->nextUnit(&iLoopUnit))
	{
		if (pLoopUnit->isTrade() && pLoopUnit->getDomainType() == eDomain && !pTrade->IsUnitIDUsed(pLoopUnit->GetID()))
		{
			iCount++;
		}
	}

	lua_pushinteger(L, iCount);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTradeUnitType(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 2);
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_BUGFIX_UNITCLASS_NOT_UNIT)
	lua_pushinteger(L, pkPlayer->GetTrade()->GetTradeUnit(eDomain, pkPlayer));
#else
	lua_pushinteger(L, pkPlayer->GetTrade()->GetTradeUnit(eDomain));
#endif
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTradeYourRoutesTTString(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvGameTrade* pTrade = GC.getGame().GetGameTrade();
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();

	CvString strResult = "";	

	TradeConnection* pConnection = NULL;
	for (uint ui = 0; ui < pTrade->m_aTradeConnections.size(); ui++)
	{
		if (pTrade->IsTradeRouteIndexEmpty(ui))
		{
			continue;
		}

		pConnection = &(pTrade->m_aTradeConnections[ui]);
		if (pConnection->m_eOriginOwner == pkPlayer->GetID())
		{
			CvPlot* pOriginPlot = GC.getMap().plot(pConnection->m_iOriginX, pConnection->m_iOriginY);
			CvPlot* pDestPlot = GC.getMap().plot(pConnection->m_iDestX, pConnection->m_iDestY);
			if (pOriginPlot == NULL || pDestPlot == NULL)
			{
				continue;
			}

			CvCity* pOriginCity = pOriginPlot->getPlotCity();
			CvCity* pDestCity = pDestPlot->getPlotCity();

			if (pOriginCity == NULL || pDestCity == NULL)
			{
				continue;
			}


			CvString strOriginYieldsStr = "";
			for (uint uiYield = 0; uiYield < NUM_YIELD_TYPES; uiYield++)
			{
				YieldTypes eYield = (YieldTypes)uiYield;
				int iYieldQuantity = pPlayerTrade->GetTradeConnectionValueTimes100(*pConnection, eYield, true);
				if (iYieldQuantity != 0)
				{
					if (strOriginYieldsStr != "") 
					{
						strOriginYieldsStr += ", ";
					}

					switch (eYield)
					{
					case YIELD_FOOD:
						strOriginYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_FOOD_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_PRODUCTION:
						strOriginYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_PRODUCTION_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_GOLD:
						strOriginYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_GOLD_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_SCIENCE:
						strOriginYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_SCIENCE_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_CULTURE:
						strOriginYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_CULTURE_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_FAITH:
						strOriginYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_FAITH_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_TOURISM:
						strOriginYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_TOURISM_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_GOLDEN_AGE_POINTS:
						strOriginYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_GOLDEN_AGE_POINTS_YIELD_TT", iYieldQuantity / 100);
						break;
					}
				}
			}

			CvString strDestYieldsStr = "";
			for (uint uiYield = 0; uiYield < NUM_YIELD_TYPES; uiYield++)
			{
				YieldTypes eYield = (YieldTypes)uiYield;
				int iYieldQuantity = pPlayerTrade->GetTradeConnectionValueTimes100(*pConnection, eYield, false);
				if (iYieldQuantity != 0)
				{
					switch (eYield)
					{
					case YIELD_FOOD:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_FOOD_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_PRODUCTION:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_PRODUCTION_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_GOLD:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_GOLD_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_SCIENCE:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_SCIENCE_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_CULTURE:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_CULTURE_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_FAITH:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_FAITH_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_TOURISM:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_TOURISM_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_GOLDEN_AGE_POINTS:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_GOLDEN_AGE_POINTS_YIELD_TT", iYieldQuantity / 100);
						break;
					}
				}
			}

			//CvUnitEntry* pUnitEntry = GC.getUnitInfo(pPlayerTrade->GetTradeUnit(pConnection->m_eDomain));

			Localization::String strBuffer;
			if (pConnection->m_eConnectionType == TRADE_CONNECTION_INTERNATIONAL)
			{
				if (strOriginYieldsStr != "" && strDestYieldsStr != "")
				{
					strBuffer = Localization::Lookup("TXT_KEY_TOP_PANEL_ITR_YOUR_ROUTE_BOTH_TT");
				}
				else if (strOriginYieldsStr != "")
				{
					strBuffer = Localization::Lookup("TXT_KEY_TOP_PANEL_ITR_YOUR_ROUTE_ONLY_ORIGIN_TT");
				}
				else if (strDestYieldsStr != "")
				{
					strBuffer = Localization::Lookup("TXT_KEY_TOP_PANEL_ITR_YOUR_ROUTE_ONLY_DEST_TT");
				}
			}
			else
			{
				if (strOriginYieldsStr != "" && strDestYieldsStr != "")
				{
					strBuffer = Localization::Lookup("TXT_KEY_TOP_PANEL_ITR_INTERNAL_YOUR_ROUTE_BOTH_TT");
				}
				else if (strOriginYieldsStr != "")
				{
					strBuffer = Localization::Lookup("TXT_KEY_TOP_PANEL_ITR_INTERNAL_YOUR_ROUTE_ONLY_ORIGIN_TT");
				}
				else if (strDestYieldsStr != "")
				{
					strBuffer = Localization::Lookup("TXT_KEY_TOP_PANEL_ITR_INTERNAL_YOUR_ROUTE_ONLY_DEST_TT");
				}
			}

			strBuffer << pOriginCity->getNameKey();
			if (strOriginYieldsStr != "")
			{
				strBuffer << strOriginYieldsStr;
			}
			
			if (pConnection->m_eConnectionType == TRADE_CONNECTION_INTERNATIONAL)
			{
				if (GET_PLAYER(pDestCity->getOwner()).isMinorCiv())
				{
					strBuffer << "TXT_KEY_TOP_PANEL_ITR_CITY_STATE_TT";
				}
				else
				{
					strBuffer << GET_PLAYER(pDestCity->getOwner()).getCivilizationShortDescription();
				}
			}

			strBuffer << pDestCity->getNameKey();
			if (strDestYieldsStr != "")
			{
				strBuffer << strDestYieldsStr;
			}

			if (strResult != "")
			{
				strResult += "[NEWLINE]";
			}

			strResult += strBuffer.toUTF8();
		}
	}
	
	lua_pushstring(L, strResult);

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTradeToYouRoutesTTString(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvGameTrade* pTrade = GC.getGame().GetGameTrade();
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();

	CvString strResult = "";	

	TradeConnection* pConnection = NULL;
	for (uint ui = 0; ui < pTrade->m_aTradeConnections.size(); ui++)
	{
		if (pTrade->IsTradeRouteIndexEmpty(ui))
		{
			continue;
		}

		pConnection = &(pTrade->m_aTradeConnections[ui]);

		// don't include internal trade, but does this not count teams sharing stuff between each other
		if (pConnection->m_eConnectionType != TRADE_CONNECTION_INTERNATIONAL)
		{
			continue;
		}

		if (pConnection->m_eDestOwner == pkPlayer->GetID())
		{
			CvPlot* pOriginPlot = GC.getMap().plot(pConnection->m_iOriginX, pConnection->m_iOriginY);
			CvPlot* pDestPlot = GC.getMap().plot(pConnection->m_iDestX, pConnection->m_iDestY);
			if (pOriginPlot == NULL || pDestPlot == NULL)
			{
				continue;
			}

			CvCity* pOriginCity = pOriginPlot->getPlotCity();
			CvCity* pDestCity = pDestPlot->getPlotCity();

			if (pOriginCity == NULL || pDestCity == NULL)
			{
				continue;
			}

			CvString strOriginYieldsStr = "";


			CvString strDestYieldsStr = "";

			for (uint uiYield = 0; uiYield < NUM_YIELD_TYPES; uiYield++)
			{
				YieldTypes eYield = (YieldTypes)uiYield;
				int iYieldQuantity = pPlayerTrade->GetTradeConnectionValueTimes100(*pConnection, eYield, false);
				if (iYieldQuantity != 0)
				{
					if (strDestYieldsStr != "") 
					{
						strDestYieldsStr += ", ";
					}
					switch (eYield)
					{
					case YIELD_FOOD:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_FOOD_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_PRODUCTION:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_PRODUCTION_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_GOLD:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_GOLD_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_SCIENCE:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_SCIENCE_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_CULTURE:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_CULTURE_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_FAITH:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_FAITH_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_TOURISM:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_TOURISM_YIELD_TT", iYieldQuantity / 100);
						break;
					case YIELD_GOLDEN_AGE_POINTS:
						strDestYieldsStr += GetLocalizedText("TXT_KEY_TOP_PANEL_ITR_GOLDEN_AGE_POINTS_YIELD_TT", iYieldQuantity / 100);
						break;
					}
				}
			}

			//CvUnitEntry* pUnitEntry = GC.getUnitInfo(pPlayerTrade->GetTradeUnit(pConnection->m_eDomain));

			Localization::String strBuffer;
			if (strOriginYieldsStr != "" && strDestYieldsStr != "")
			{
				strBuffer = Localization::Lookup("TXT_KEY_TOP_PANEL_ITR_TO_YOU_ROUTE_BOTH_TT");
			}
			else if (strOriginYieldsStr != "")
			{
				strBuffer = Localization::Lookup("TXT_KEY_TOP_PANEL_ITR_TO_YOU_ROUTE_ONLY_ORIGIN_TT");
			}
			else if (strDestYieldsStr != "")
			{
				strBuffer = Localization::Lookup("TXT_KEY_TOP_PANEL_ITR_TO_YOU_ROUTE_ONLY_DEST_TT");
			}

			if (pConnection->m_eConnectionType == TRADE_CONNECTION_INTERNATIONAL)
			{
				if (GET_PLAYER(pDestCity->getOwner()).isMinorCiv())
				{
					strBuffer << "TXT_KEY_TOP_PANEL_ITR_CITY_STATE_TT";
				}
				else
				{
					strBuffer << GET_PLAYER(pOriginCity->getOwner()).getCivilizationShortDescription();
				}
			}

			strBuffer << pOriginCity->getNameKey();
			if (strOriginYieldsStr != "")
			{
				strBuffer << strOriginYieldsStr;
			}

			strBuffer << pDestCity->getNameKey();
			if (strDestYieldsStr != "")
			{
				strBuffer << strDestYieldsStr;
			}

			if (strResult != "")
			{
				strResult += "[NEWLINE]";
			}

			strResult += strBuffer.toUTF8();
		}
	}

	lua_pushstring(L, strResult);

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTradeRoutes(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_createtable(L, 0, 0);
	int index = 1;

	CvGameTrade* pTrade = GC.getGame().GetGameTrade();
	for (uint ui = 0; ui < pTrade->m_aTradeConnections.size(); ui++)
	{
		if (pTrade->IsTradeRouteIndexEmpty(ui))
		{
			continue;
		}

		TradeConnection* pConnection = &(pTrade->m_aTradeConnections[ui]);
		if (pConnection->m_eOriginOwner != pkPlayer->GetID())
		{
			continue;
		}

		CvCity* pFromCity = GC.getMap().plot(pConnection->m_iOriginX, pConnection->m_iOriginY)->getPlotCity();
		CvCity* pToCity = GC.getMap().plot(pConnection->m_iDestX, pConnection->m_iDestY)->getPlotCity();

		CvPlayer* pToPlayer = &GET_PLAYER(pToCity->getOwner());

		lua_createtable(L, 0, 0);
		const int t = lua_gettop(L);

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_TRADEROUTES)
		lua_pushinteger(L, pConnection->m_eConnectionType);
		lua_setfield(L, t, "TradeConnectionType");
#endif
		lua_pushinteger(L, pConnection->m_eDomain);
		lua_setfield(L, t, "Domain");
		lua_pushinteger(L, pkPlayer->getCivilizationType());
		lua_setfield(L, t, "FromCivilizationType");
		lua_pushinteger(L , pkPlayer->GetID());
		lua_setfield(L, t, "FromID");
		lua_pushstring(L, pFromCity->getName());
		lua_setfield(L, t, "FromCityName");
		CvLuaCity::Push(L, pFromCity);
		lua_setfield(L, t, "FromCity");
		lua_pushinteger(L, GET_PLAYER(pConnection->m_eDestOwner).getCivilizationType());
		lua_setfield(L, t, "ToCivilizationType");
		lua_pushinteger(L, pToPlayer->GetID());
		lua_setfield(L, t, "ToID");
		lua_pushstring(L, pToCity->getName());
		lua_setfield(L, t, "ToCityName");
		CvLuaCity::Push(L, pToCity);
		lua_setfield(L, t, "ToCity");
		lua_pushinteger(L, pkPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_GOLD, true));
		lua_setfield(L, t, "FromGPT");
		lua_pushinteger(L, pToPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_GOLD, false));
		lua_setfield(L, t, "ToGPT");
		lua_pushinteger(L, pToPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_FOOD, false));
		lua_setfield(L, t, "ToFood");
		lua_pushinteger(L, pToPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_PRODUCTION, false));
		lua_setfield(L, t, "ToProduction");
		lua_pushinteger(L, pkPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_SCIENCE, true));
		lua_setfield(L, t, "FromScience");
		lua_pushinteger(L, pToPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_SCIENCE, false));
		lua_setfield(L, t, "ToScience");

		lua_pushinteger(L, pkPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_CULTURE, true));
		lua_setfield(L, t, "FromCulture");
		lua_pushinteger(L, pToPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_CULTURE, false));
		lua_setfield(L, t, "ToCulture");


		ReligionTypes eToReligion = NO_RELIGION;
		int iToPressure = 0;
		ReligionTypes eFromReligion = NO_RELIGION;
		int iFromPressure = 0;

		pFromCity->GetCityReligions()->WouldExertTradeRoutePressureToward(pToCity, eToReligion, iToPressure);
		pToCity->GetCityReligions()->WouldExertTradeRoutePressureToward(pFromCity, eFromReligion, iFromPressure);
		
		// Internally pressure is now 10 times greater than what is shown to user
		iToPressure /= GC.getRELIGION_MISSIONARY_PRESSURE_MULTIPLIER();
		iFromPressure /= GC.getRELIGION_MISSIONARY_PRESSURE_MULTIPLIER();

		lua_pushinteger(L, eToReligion);
		lua_setfield(L, t, "ToReligion");
		lua_pushinteger(L, iToPressure);
		lua_setfield(L, t, "ToPressure");
		lua_pushinteger(L, eFromReligion);
		lua_setfield(L, t, "FromReligion");
		lua_pushinteger(L, iFromPressure);
		lua_setfield(L, t, "FromPressure");

		int iToDelta = pFromCity->GetBaseTourism() * pFromCity->GetCityCulture()->GetTourismMultiplier(pToPlayer->GetID(), true, true, false, true, true);
		int iFromDelta = pToCity->GetBaseTourism() * pToCity->GetCityCulture()->GetTourismMultiplier(pkPlayer->GetID(), true, true, false, true, true);
		lua_pushinteger(L, iFromDelta);
		lua_setfield(L, t, "FromTourism");
		lua_pushinteger(L, iToDelta);
		lua_setfield(L, t, "ToTourism");

		lua_pushinteger(L, pConnection->m_iTurnRouteComplete - GC.getGame().getGameTurn());
		lua_setfield(L, t, "TurnsLeft");
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_TRADEROUTES)
		lua_pushinteger(L, pConnection->m_unitID);
		lua_setfield(L, t, "UnitID");
		lua_pushboolean(L, pConnection->m_bTradeUnitRecalled);
		lua_setfield(L, t, "IsRecalled");
		lua_pushinteger(L, pConnection->m_iCircuitsCompleted);
		lua_setfield(L, t, "CircuitsCompleted");
		lua_pushinteger(L, pConnection->m_iCircuitsToComplete);
		lua_setfield(L, t, "CircuitsToComplete");
		lua_pushboolean(L, pConnection->m_bTradeUnitMovingForward);
		lua_setfield(L, t, "MovingForward");
#endif

		lua_rawseti(L, -2, index++);
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTradeRoutesAvailable(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_createtable(L, 0, 0);
	int index = 1;

	//CvGameTrade* pTrade = GC.getGame().GetGameTrade();
	CvPlayerTrade* pPlayerTrade = pkPlayer->GetTrade();
	// for each domain type
	//  for each origin city
	//    for each destination city
	//      display if a connection can be made

	int iOriginCityLoop;
	CvCity* pOriginCity = NULL;
	for (pOriginCity = pkPlayer->firstCity(&iOriginCityLoop); pOriginCity != NULL; pOriginCity = pkPlayer->nextCity(&iOriginCityLoop))
	{
		PlayerTypes eOtherPlayer = NO_PLAYER;
		for (uint ui = 0; ui < MAX_CIV_PLAYERS; ui++)
		{
			eOtherPlayer = (PlayerTypes)ui;

			if (!GET_PLAYER(eOtherPlayer).isAlive())
			{
				continue;
			}

			if (GET_PLAYER(eOtherPlayer).isBarbarian())
			{
				continue;
			}

			int iDestCityLoop;
			CvCity* pDestCity = NULL;
			for (pDestCity = GET_PLAYER(eOtherPlayer).firstCity(&iDestCityLoop); pDestCity != NULL; pDestCity = GET_PLAYER(eOtherPlayer).nextCity(&iDestCityLoop))
			{
				// if this is the same city
				if (pOriginCity == pDestCity)
				{
					continue;
				}

				DomainTypes eDomain = NO_DOMAIN;
				for (eDomain = (DomainTypes)0; eDomain < NUM_DOMAIN_TYPES; eDomain = (DomainTypes)(eDomain + 1))
				{
					// if this isn't a valid trade domain, ignore
					if (eDomain != DOMAIN_LAND && eDomain != DOMAIN_SEA)
					{
						continue;
					}

					bool bCheckPath = true;
					TradeConnectionType eConnection = NUM_TRADE_CONNECTION_TYPES;
					for (uint uiConnectionTypes = 0; uiConnectionTypes < NUM_TRADE_CONNECTION_TYPES; uiConnectionTypes++)
					{
						eConnection = (TradeConnectionType)uiConnectionTypes;
				
						bool bTradeAvailable = pPlayerTrade->CanCreateTradeRoute(pOriginCity, pDestCity, eDomain, eConnection, true, bCheckPath);
						if (!bTradeAvailable)
						{
							continue;
						}

						bCheckPath = false;	// Once a trade route is valid for a domain, all further connections can assume the path is valid.

						lua_createtable(L, 0, 0);
						const int t = lua_gettop(L);

						TradeConnection kConnection;
						kConnection.m_iOriginX = pOriginCity->getX();
						kConnection.m_iOriginY = pOriginCity->getY();
						kConnection.m_iDestX = pDestCity->getX();
						kConnection.m_iDestY = pDestCity->getY();
						kConnection.m_eConnectionType = eConnection;
						kConnection.m_eDomain = eDomain;
						kConnection.m_eOriginOwner = pOriginCity->getOwner();
						kConnection.m_eDestOwner = pDestCity->getOwner();

						int iTurnsLeft = -1;
						TradeConnection* pConnection = pPlayerTrade->GetTradeConnection(pOriginCity, pDestCity);
						if (pConnection && pConnection->m_eDomain == eDomain)
						{
							iTurnsLeft = pConnection->m_iTurnRouteComplete - GC.getGame().getGameTurn();
						}

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_TRADEROUTES)
						lua_pushinteger(L, kConnection.m_eConnectionType);
						lua_setfield(L, t, "TradeConnectionType");
#endif
						lua_pushinteger(L, eDomain);
						lua_setfield(L, t, "Domain");
						lua_pushinteger(L, pkPlayer->getCivilizationType());
						lua_setfield(L, t, "FromCivilizationType");
						lua_pushinteger(L , pkPlayer->GetID());
						lua_setfield(L, t, "FromID");
						lua_pushstring(L, pOriginCity->getName());
						lua_setfield(L, t, "FromCityName");
						CvLuaCity::Push(L, pOriginCity);
						lua_setfield(L, t, "FromCity");
						lua_pushinteger(L, GET_PLAYER(eOtherPlayer).getCivilizationType());
						lua_setfield(L, t, "ToCivilizationType");
						lua_pushinteger(L, eOtherPlayer);
						lua_setfield(L, t, "ToID");
						lua_pushstring(L, pDestCity->getName());
						lua_setfield(L, t, "ToCityName");
						CvLuaCity::Push(L, pDestCity);
						lua_setfield(L, t, "ToCity");
						lua_pushinteger(L, pkPlayer->GetTrade()->GetTradeConnectionValueTimes100(kConnection, YIELD_GOLD, true));
						lua_setfield(L, t, "FromGPT");
						lua_pushinteger(L, GET_PLAYER(eOtherPlayer).GetTrade()->GetTradeConnectionValueTimes100(kConnection, YIELD_GOLD, false));
						lua_setfield(L, t, "ToGPT");
						lua_pushinteger(L, GET_PLAYER(eOtherPlayer).GetTrade()->GetTradeConnectionValueTimes100(kConnection, YIELD_FOOD, false));
						lua_setfield(L, t, "ToFood");
						lua_pushinteger(L, GET_PLAYER(eOtherPlayer).GetTrade()->GetTradeConnectionValueTimes100(kConnection, YIELD_PRODUCTION, false));
						lua_setfield(L, t, "ToProduction");
						lua_pushinteger(L,  GET_PLAYER(eOtherPlayer).GetTrade()->GetTradeConnectionValueTimes100(kConnection, YIELD_SCIENCE, true));
						lua_setfield(L, t, "FromScience");
						lua_pushinteger(L, GET_PLAYER(eOtherPlayer).GetTrade()->GetTradeConnectionValueTimes100(kConnection, YIELD_SCIENCE, false));
						lua_setfield(L, t, "ToScience");

						lua_pushinteger(L, GET_PLAYER(eOtherPlayer).GetTrade()->GetTradeConnectionValueTimes100(kConnection, YIELD_CULTURE, true));
						lua_setfield(L, t, "FromCulture");
						lua_pushinteger(L, GET_PLAYER(eOtherPlayer).GetTrade()->GetTradeConnectionValueTimes100(kConnection, YIELD_CULTURE, false));
						lua_setfield(L, t, "ToCulture");

						ReligionTypes eToReligion = NO_RELIGION;
						int iToPressure = 0;
						ReligionTypes eFromReligion = NO_RELIGION;
						int iFromPressure = 0;

						pOriginCity->GetCityReligions()->WouldExertTradeRoutePressureToward(pDestCity, eToReligion, iToPressure);
						pDestCity->GetCityReligions()->WouldExertTradeRoutePressureToward(pOriginCity, eFromReligion, iFromPressure);

						if (iTurnsLeft < 0)
						{
							int iTradeReligionModifer = pkPlayer->GetPlayerTraits()->GetTradeReligionModifier();
							if (iTradeReligionModifer != 0)
							{
								iToPressure *= 100 + iTradeReligionModifer;
								iToPressure /= 100;
							}
						}

						// Internally pressure is now 10 times greater than what is shown to user
						iToPressure /= GC.getRELIGION_MISSIONARY_PRESSURE_MULTIPLIER();
						iFromPressure /= GC.getRELIGION_MISSIONARY_PRESSURE_MULTIPLIER();

						lua_pushinteger(L, eToReligion);
						lua_setfield(L, t, "ToReligion");
						lua_pushinteger(L, iToPressure);
						lua_setfield(L, t, "ToPressure");
						lua_pushinteger(L, eFromReligion);
						lua_setfield(L, t, "FromReligion");
						lua_pushinteger(L, iFromPressure);
						lua_setfield(L, t, "FromPressure");

						int iToDelta = pOriginCity->GetBaseTourism() * pOriginCity->GetCityCulture()->GetTourismMultiplier(eOtherPlayer, true, true, false, true, true);
						int iFromDelta = pDestCity->GetBaseTourism() * pDestCity->GetCityCulture()->GetTourismMultiplier(pkPlayer->GetID(), true, true, false, true, true);
						lua_pushinteger(L, iFromDelta);
						lua_setfield(L, t, "FromTourism");
						lua_pushinteger(L, iToDelta);
						lua_setfield(L, t, "ToTourism");

						lua_pushinteger(L, iTurnsLeft);
						lua_setfield(L, t, "TurnsLeft");

						lua_rawseti(L, -2, index++);


					}
				}
			}
		}
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTradeRoutesToYou(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_createtable(L, 0, 0);
	int index = 1;

	CvGameTrade* pTrade = GC.getGame().GetGameTrade();
	for (uint ui = 0; ui < pTrade->m_aTradeConnections.size(); ui++)
	{
		if (pTrade->IsTradeRouteIndexEmpty(ui))
		{
			continue;
		}

		TradeConnection* pConnection = &(pTrade->m_aTradeConnections[ui]);
		// internal trade route. Ignore.
		if (pConnection->m_eOriginOwner == pConnection->m_eDestOwner)
		{
			continue;
		}

		// trade route does not involve target player. Ignore.
		if (pConnection->m_eDestOwner != pkPlayer->GetID())
		{
			continue;
		}

		CvCity* pFromCity = GC.getMap().plot(pConnection->m_iOriginX, pConnection->m_iOriginY)->getPlotCity();
		CvCity* pToCity = GC.getMap().plot(pConnection->m_iDestX, pConnection->m_iDestY)->getPlotCity();

		CvPlayer* pFromPlayer = &GET_PLAYER(pFromCity->getOwner());
		CvPlayer* pToPlayer = &GET_PLAYER(pToCity->getOwner());

		lua_createtable(L, 0, 0);
		const int t = lua_gettop(L);

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_TRADEROUTES)
		lua_pushinteger(L, pConnection->m_eConnectionType);
		lua_setfield(L, t, "TradeConnectionType");
#endif
		lua_pushinteger(L, pConnection->m_eDomain);
		lua_setfield(L, t, "Domain");
		lua_pushinteger(L, pkPlayer->getCivilizationType());
		lua_setfield(L, t, "FromCivilizationType");
		lua_pushinteger(L , pFromCity->getOwner());
		lua_setfield(L, t, "FromID");
		lua_pushstring(L, pFromCity->getName());
		lua_setfield(L, t, "FromCityName");
		CvLuaCity::Push(L, pFromCity);
		lua_setfield(L, t, "FromCity");
		lua_pushinteger(L, GET_PLAYER(pConnection->m_eDestOwner).getCivilizationType());
		lua_setfield(L, t, "ToCivilizationType");
		lua_pushinteger(L, pToCity->getOwner());
		lua_setfield(L, t, "ToID");
		lua_pushstring(L, pToCity->getName());
		lua_setfield(L, t, "ToCityName");
		CvLuaCity::Push(L, pToCity);
		lua_setfield(L, t, "ToCity");
		lua_pushinteger(L, pFromPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_GOLD, true));
		lua_setfield(L, t, "FromGPT");
		lua_pushinteger(L, pToPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_GOLD, false));
		lua_setfield(L, t, "ToGPT");
		lua_pushinteger(L, pToPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_FOOD, false));
		lua_setfield(L, t, "ToFood");
		lua_pushinteger(L, pToPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_PRODUCTION, false));
		lua_setfield(L, t, "ToProduction");
		lua_pushinteger(L, pFromPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_SCIENCE, true));
		lua_setfield(L, t, "FromScience");
		lua_pushinteger(L, pToPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_SCIENCE, false));
		lua_setfield(L, t, "ToScience");

		lua_pushinteger(L, pFromPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_CULTURE, true));
		lua_setfield(L, t, "FromCulture");
		lua_pushinteger(L, pToPlayer->GetTrade()->GetTradeConnectionValueTimes100(*pConnection, YIELD_CULTURE, false));
		lua_setfield(L, t, "ToCulture");

		ReligionTypes eToReligion = NO_RELIGION;
		int iToPressure = 0;
		ReligionTypes eFromReligion = NO_RELIGION;
		int iFromPressure = 0;

		pFromCity->GetCityReligions()->WouldExertTradeRoutePressureToward(pToCity, eToReligion, iToPressure);
		pToCity->GetCityReligions()->WouldExertTradeRoutePressureToward(pFromCity, eFromReligion, iFromPressure);

		// Internally pressure is now 10 times greater than what is shown to user
		iToPressure /= GC.getRELIGION_MISSIONARY_PRESSURE_MULTIPLIER();
		iFromPressure /= GC.getRELIGION_MISSIONARY_PRESSURE_MULTIPLIER();

		lua_pushinteger(L, eToReligion);
		lua_setfield(L, t, "ToReligion");
		lua_pushinteger(L, iToPressure);
		lua_setfield(L, t, "ToPressure");
		lua_pushinteger(L, eFromReligion);
		lua_setfield(L, t, "FromReligion");
		lua_pushinteger(L, iFromPressure);
		lua_setfield(L, t, "FromPressure");

		int iToDelta = pFromCity->GetBaseTourism() * pFromCity->GetCityCulture()->GetTourismMultiplier(pToPlayer->GetID(), true, true, false, true, true);
		int iFromDelta = pToCity->GetBaseTourism() * pToCity->GetCityCulture()->GetTourismMultiplier(pkPlayer->GetID(), true, true, false, true, true);
		lua_pushinteger(L, iFromDelta);
		lua_setfield(L, t, "FromTourism");
		lua_pushinteger(L, iToDelta);
		lua_setfield(L, t, "ToTourism");

		lua_pushinteger(L, GC.getGame().getGameTurn() - pConnection->m_iTurnRouteComplete);
		lua_setfield(L, t, "TurnsLeft");

		lua_rawseti(L, -2, index++);
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumTechDifference(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, GC.getGame().GetGameTrade()->GetTechDifference(pkPlayer->GetID(), eOtherPlayer));
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGreatWorks(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	GreatWorkClass eGreatWorkClass = (GreatWorkClass)lua_tointeger(L, 2);

	lua_createtable(L, 0, 0);
	int index = 1;

	int iCityLoop;
	CvCity* pCity = NULL;
	for (pCity = pkPlayer->firstCity(&iCityLoop); pCity != NULL; pCity = pkPlayer->nextCity(&iCityLoop))
	{
		for(int iBuildingClassLoop = 0; iBuildingClassLoop < GC.getNumBuildingClassInfos(); iBuildingClassLoop++)
		{
			if(pCity->GetNumBuildingClass((BuildingClassTypes)iBuildingClassLoop) <= 0) continue;
			BuildingTypes eBuilding = pkPlayer->GetCivBuilding((BuildingClassTypes)iBuildingClassLoop);
			if (eBuilding != NO_BUILDING)
			{
				CvBuildingEntry *pkBuilding = GC.getBuildingInfo(eBuilding);
				if (pkBuilding)
				{
					if (pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
					{
						int iNumSlots = pkBuilding->GetGreatWorkCount();
						for (int iI = 0; iI < iNumSlots; iI++)
						{
							int iGreatWorkIndex = pCity->GetCityBuildings()->GetBuildingGreatWork((BuildingClassTypes)iBuildingClassLoop, iI);
							if (iGreatWorkIndex != -1)
							{
								if (GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iGreatWorkIndex].m_eClassType == eGreatWorkClass)
								{
									lua_createtable(L, 0, 0);
									const int t = lua_gettop(L);
									lua_pushinteger(L, iGreatWorkIndex);
									lua_setfield(L, t, "Index");
									lua_pushinteger(L, GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iGreatWorkIndex].m_ePlayer);
									lua_setfield(L, t, "Creator");
									int iEra = GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iGreatWorkIndex].m_eEra;
									lua_pushinteger(L, iEra);
									lua_setfield(L, t, "Era");
									lua_rawseti(L, -2, index++);
								}
							}
						}
					}
				}
			}
		}
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetOthersGreatWorks(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_createtable(L, 0, 0);
	int index = 1;

	for (uint uiPlayer = 0; uiPlayer < MAX_MAJOR_CIVS; uiPlayer++)
	{
		PlayerTypes eOtherPlayer = (PlayerTypes)uiPlayer;

		// skip if me
		if (eOtherPlayer == pkPlayer->GetID())
		{
			continue;
		}

		// skip if dead
		if (!GET_PLAYER(eOtherPlayer).isAlive())
		{
			continue;
		}

		// skip if at war
		if (GET_TEAM(pkPlayer->getTeam()).isAtWar(GET_PLAYER(eOtherPlayer).getTeam()))
		{
			continue;
		}

		// skip if have not met
		if (!GET_TEAM(pkPlayer->getTeam()).isHasMet(GET_PLAYER(eOtherPlayer).getTeam()))
		{
			continue;
		}

		lua_createtable(L, 0, 0);
		const int t = lua_gettop(L);

		lua_pushinteger(L, eOtherPlayer);
		lua_setfield(L, t, "iPlayer");

		// writing
		int iWritingWorkIndex = GET_PLAYER(eOtherPlayer).GetCulture()->GetSwappableWritingIndex();
		PlayerTypes eWritingWorkPlayer = NO_PLAYER;
		EraTypes eWritingWorkEra = NO_ERA;
		lua_pushinteger(L, iWritingWorkIndex);
		lua_setfield(L, t, "WritingIndex");
		if (iWritingWorkIndex != -1)
		{
			eWritingWorkPlayer = GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iWritingWorkIndex].m_ePlayer;
			eWritingWorkEra = GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iWritingWorkIndex].m_eEra;
		}
		lua_pushinteger(L, eWritingWorkPlayer);
		lua_setfield(L, t, "WritingCreator");
		lua_pushinteger(L, eWritingWorkEra);
		lua_setfield(L, t, "WritingEra");

		// art
		int iArtWorkIndex = GET_PLAYER(eOtherPlayer).GetCulture()->GetSwappableArtIndex();
		PlayerTypes eArtWorkPlayer = NO_PLAYER;
		EraTypes eArtWorkEra = NO_ERA;
		lua_pushinteger(L, iArtWorkIndex);
		lua_setfield(L, t, "ArtIndex");
		if (iArtWorkIndex != -1)
		{
			eArtWorkPlayer = GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iArtWorkIndex].m_ePlayer;
			eArtWorkEra = GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iArtWorkIndex].m_eEra;
		}
		lua_pushinteger(L, eArtWorkPlayer);
		lua_setfield(L, t, "ArtCreator");
		lua_pushinteger(L, eArtWorkEra);
		lua_setfield(L, t, "ArtEra");

		// artifact
		int iArtifactWorkIndex = GET_PLAYER(eOtherPlayer).GetCulture()->GetSwappableArtifactIndex();
		PlayerTypes eArtifactWorkPlayer = NO_PLAYER;
		EraTypes eArtifactWorkEra = NO_ERA;
		lua_pushinteger(L, iArtifactWorkIndex);
		lua_setfield(L, t, "ArtifactIndex");
		if (iArtifactWorkIndex != -1)
		{
			eArtifactWorkPlayer = GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iArtifactWorkIndex].m_ePlayer;
			eArtifactWorkEra = GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iArtifactWorkIndex].m_eEra;
		}
		lua_pushinteger(L, eArtifactWorkPlayer);
		lua_setfield(L, t, "ArtifactCreator");
		lua_pushinteger(L, eArtifactWorkEra);
		lua_setfield(L, t, "ArtifactEra");

		// music
		int iMusicWorkIndex = GET_PLAYER(eOtherPlayer).GetCulture()->GetSwappableMusicIndex();
		PlayerTypes eMusicWorkPlayer = NO_PLAYER;
		EraTypes eMusicWorkEra = NO_ERA;
		lua_pushinteger(L, iMusicWorkIndex);
		lua_setfield(L, t, "MusicIndex");
		if (iMusicWorkIndex != -1)
		{
			eMusicWorkPlayer = GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iMusicWorkIndex].m_ePlayer;
			eMusicWorkEra = GC.getGame().GetGameCulture()->m_CurrentGreatWorks[iMusicWorkIndex].m_eEra;
		}
		lua_pushinteger(L, eMusicWorkPlayer);
		lua_setfield(L, t, "MusicCreator");
		lua_pushinteger(L, eMusicWorkEra);
		lua_setfield(L, t, "MusicEra");

		lua_rawseti(L, -2, index++);
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSwappableGreatWriting (lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCulture()->GetSwappableWritingIndex());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSwappableGreatArt (lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCulture()->GetSwappableArtIndex());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSwappableGreatArtifact (lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCulture()->GetSwappableArtifactIndex());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSwappableGreatMusic (lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCulture()->GetSwappableMusicIndex());
	return 1;
}

//------------------------------------------------------------------------------
//int GetHappinessFromMinorCivs() const;
int CvLuaPlayer::lGetHappinessFromMinorCivs(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromMinorCivs);
}
//------------------------------------------------------------------------------
//int GetHappinessFromMinor(PlayerTypes eMinor) const;
int CvLuaPlayer::lGetHappinessFromMinor(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHappinessFromMinor);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetBarbarianCombatBonus(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetBarbarianCombatBonus);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lSetBarbarianCombatBonus(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetBarbarianCombatBonus);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lChangeBarbarianCombatBonus(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeBarbarianCombatBonus);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCombatBonusVsHigherTech(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerTraits()->GetCombatBonusVsHigherTech());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetAwayFromCapitalCombatModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerTraits()->GetAwayFromCapitalCombatModifier());
	}
	return 1;
}
int CvLuaPlayer::lGetAwayFromCapitalCombatModifierMax(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerTraits()->GetAwayFromCapitalCombatModifierMax());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCombatBonusVsLargerCiv(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerTraits()->GetCombatBonusVsLargerCiv());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsAlwaysSeeBarbCamps(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::IsAlwaysSeeBarbCamps);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lSetAlwaysSeeBarbCampsCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetAlwaysSeeBarbCampsCount);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lChangeAlwaysSeeBarbCampsCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeAlwaysSeeBarbCampsCount);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGarrisonedCityRangeStrikeModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetGarrisonedCityRangeStrikeModifier);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lChangeGarrisonedCityRangeStrikeModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeGarrisonedCityRangeStrikeModifier);
}

//------------------------------------------------------------------------------
//bool IsPolicyBlocked();
int CvLuaPlayer::lIsPolicyBlocked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyTypes ePolicy = (PolicyTypes)lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetPlayerPolicies()->IsPolicyBlocked(ePolicy);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool IsPolicyBranchBlocked();
int CvLuaPlayer::lIsPolicyBranchBlocked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyBranchTypes ePolicyBranch = (PolicyBranchTypes)lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetPlayerPolicies()->IsPolicyBranchBlocked(ePolicyBranch);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool IsPolicyBranchUnlocked();
int CvLuaPlayer::lIsPolicyBranchUnlocked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyBranchTypes eBranchType = (PolicyBranchTypes)lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetPlayerPolicies()->IsPolicyBranchUnlocked(eBranchType);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//void SetPolicyBranchUnlocked();
int CvLuaPlayer::lSetPolicyBranchUnlocked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyBranchTypes eBranchType = (PolicyBranchTypes)lua_tointeger(L, 2);
	const bool bNewValue = lua_toboolean(L, 3);
	const bool bRevolution = lua_toboolean(L, 4);

	pkPlayer->GetPlayerPolicies()->SetPolicyBranchUnlocked(eBranchType, bNewValue, bRevolution);
	return 1;
}

//------------------------------------------------------------------------------
//int GetNumPolicyBranchesUnlocked();
int CvLuaPlayer::lGetNumPolicyBranchesUnlocked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetPlayerPolicies()->GetNumPolicyBranchesUnlocked();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetNumPolicyBranchesAllowed();
int CvLuaPlayer::lGetNumPolicyBranchesAllowed(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetPlayerPolicies()->GetNumPolicyBranchesAllowed();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool GetPolicyBranchChosen(PolicyTypes  iIndex);
int CvLuaPlayer::lGetPolicyBranchChosen(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iID = lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetPlayerPolicies()->GetPolicyBranchChosen(iID);
	lua_pushinteger(L, iResult);
	return 1;
}


//------------------------------------------------------------------------------
//int GetNumPolicies();
int CvLuaPlayer::lGetNumPolicies(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

#if defined(MOD_BUGFIX_DUMMY_POLICIES)
	bool bExcludeOrphans = luaL_optbool(L, 2, MOD_BUGFIX_DUMMY_POLICIES);
	
	const int iResult = pkPlayer->GetPlayerPolicies()->GetNumPoliciesOwned(bExcludeOrphans);
#else
	const int iResult = pkPlayer->GetPlayerPolicies()->GetNumPoliciesOwned();
#endif
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetNumPolicies();
int CvLuaPlayer::lGetNumPoliciesInBranch(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyBranchTypes eIndex = (PolicyBranchTypes)lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetPlayerPolicies()->GetNumPoliciesOwnedInBranch(eIndex);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool hasPolicy(PolicyTypes  iIndex);
int CvLuaPlayer::lHasPolicy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyTypes iIndex = (PolicyTypes)lua_tointeger(L, 2);

	const bool bResult
	    = pkPlayer->GetPlayerPolicies()->HasPolicy(iIndex);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//void setHasPolicy(PolicyTypes  eIndex, bool bNewValue, bool bFree);
int CvLuaPlayer::lSetHasPolicy(lua_State* L)
{
#if defined(MOD_API_EXTENSIONS)
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyTypes iIndex = (PolicyTypes)lua_tointeger(L, 2);
	bool bValue = lua_toboolean(L, 3);
	bool bFree = luaL_optbool(L, 4, false);

	pkPlayer->setHasPolicy(iIndex, bValue, bFree);
	return 0;
#else
	return BasicLuaMethod(L, &CvPlayerAI::setHasPolicy);
#endif
}

//------------------------------------------------------------------------------
//int getNextPolicyCost();
int CvLuaPlayer::lGetNextPolicyCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNextPolicyCost);
}
//------------------------------------------------------------------------------
//int GetPolicyCostModifierBreakdown(); returns the policy cost modifier split into its sources.
// Returns: totalPct, policiesPct, buildingsPct, minorCivsPct, traitsPct, culturedCSPct,
//          corruptionPct, uncappedTotalPct, discountCapPct.
// totalPct is what the real math (CvPlayer::recomputePolicyCostModifier) ends up applying; the
// individual sources are re-summed from the same getters so the tooltip can never disagree with
// the amount actually charged. Sources that are inactive in this build report 0.
// Keep this in sync with CvPlayer::recomputePolicyCostModifier().
int CvLuaPlayer::lGetPolicyCostModifierBreakdown(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	int iPoliciesPct = 0;
	int iBuildingsPct = 0;
	int iMinorCivsPct = 0;
	int iTraitsPct = 0;
	int iCulturedCSPct = 0;
	int iCorruptionPct = 0;
	int iUncappedTotalPct = 0;
	int iTotalPctApplied = 0;
	const int iDiscountCapPct = GC.getPOLICY_COST_DISCOUNT_MAX();

	if (pkPlayer)
	{
		CvPlayerPolicies* pPolicies = pkPlayer->GetPlayerPolicies();
		if (pPolicies)
		{
			iPoliciesPct = pPolicies->GetNumericModifier(POLICYMOD_POLICY_COST_MODIFIER);
		}

		iBuildingsPct = pkPlayer->GetPolicyCostBuildingModifier();
		iMinorCivsPct = pkPlayer->GetPolicyCostMinorCivModifier();
		iTraitsPct = pkPlayer->GetPlayerTraits()->GetPolicyCostModifier();

#if defined(MOD_SP_CITYSTATE_BASIC)
		// SP: allied Cultured city-states lower the policy cost (CvPlayer::GetCSPolicyCostModifier)
		iCulturedCSPct = pkPlayer->GetCSPolicyCostModifier();
#endif

#ifdef MOD_GLOBAL_CORRUPTION
		// Corruption: per-city corruption levels plus the player-wide corruption modifier
		if (MOD_GLOBAL_CORRUPTION && pkPlayer->EnableCorruption())
		{
			int iSum = 0;
			CvCity* pLoopCity = nullptr;
			int iLoop = 0;
			for(pLoopCity = pkPlayer->firstCity(&iLoop); pLoopCity != nullptr; pLoopCity = pkPlayer->nextCity(&iLoop))
			{
				auto level = pLoopCity->GetCorruptionLevel();
				iSum += pkPlayer->GetCorruptionLevelPolicyCostModifier(level);
			}
			iSum += pkPlayer->GetCorruptionPolicyCostModifier();
			if(MOD_GLOBAL_CORRUPTION_POLICY_COST_MIN_ZERO) iSum = iSum < 0 ? 0 : iSum;
			iCorruptionPct = iSum;
		}
#endif

		iUncappedTotalPct = iPoliciesPct + iBuildingsPct + iMinorCivsPct + iTraitsPct
			+ iCulturedCSPct + iCorruptionPct;

		iTotalPctApplied = iUncappedTotalPct;
		if(iTotalPctApplied < iDiscountCapPct)
			iTotalPctApplied = iDiscountCapPct;
	}

	lua_pushinteger(L, iTotalPctApplied);
	lua_pushinteger(L, iPoliciesPct);
	lua_pushinteger(L, iBuildingsPct);
	lua_pushinteger(L, iMinorCivsPct);
	lua_pushinteger(L, iTraitsPct);
	lua_pushinteger(L, iCulturedCSPct);
	lua_pushinteger(L, iCorruptionPct);
	lua_pushinteger(L, iUncappedTotalPct);
	lua_pushinteger(L, iDiscountCapPct);
	return 9;
}
//------------------------------------------------------------------------------
//bool canAdoptPolicy(PolicyTypes  iIndex);
int CvLuaPlayer::lCanAdoptPolicy(lua_State* L)
{
	const PolicyTypes ePolicy = static_cast<PolicyTypes>(luaL_checkinteger(L, 2));
	bool bIgnoreCost = luaL_optbool(L, 3, false);

	CvPlayerAI* pkPlayer = GetInstance(L);
	CvAssert(pkPlayer != NULL);
	if(pkPlayer != NULL)
	{
		CvPlayerPolicies* pkPolicies = pkPlayer->GetPlayerPolicies();
		CvAssert(pkPolicies != NULL);
		if(pkPolicies != NULL)
		{
			bool bResult = pkPolicies->CanAdoptPolicy(ePolicy, bIgnoreCost);
			lua_pushboolean(L, bResult);
			return 1;
		}
	}

	return 0;
}
//------------------------------------------------------------------------------
//void doAdoptPolicy(PolicyTypes  eIndex);
int CvLuaPlayer::lDoAdoptPolicy(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::doAdoptPolicy);
}


//------------------------------------------------------------------------------
//bool CanUnlockPolicyBranch(PolicyBranchTypes  iIndex);
int CvLuaPlayer::lCanUnlockPolicyBranch(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyBranchTypes iIndex = (PolicyBranchTypes)lua_tointeger(L, 2);

	const bool bResult
	    = pkPlayer->GetPlayerPolicies()->CanUnlockPolicyBranch(iIndex);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool GetDominantPolicyBranchForTitle();
int CvLuaPlayer::lGetDominantPolicyBranchForTitle(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerPolicies()->GetDominantPolicyBranchForTitle();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//PolicyBranchTypes GetLateGamePolicyTree() const;
int CvLuaPlayer::lGetLateGamePolicyTree(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerPolicies()->GetLateGamePolicyTree();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool GetBranchPicked1();
int CvLuaPlayer::lGetBranchPicked1(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerPolicies()->GetBranchPicked1();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool GetBranchPicked2();
int CvLuaPlayer::lGetBranchPicked2(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerPolicies()->GetBranchPicked2();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool GetBranchPicked3();
int CvLuaPlayer::lGetBranchPicked3(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerPolicies()->GetBranchPicked3();
	lua_pushinteger(L, iResult);
	return 1;
}

#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
//void GrantPolicy(PolicyTypes iPolicy, bool bFree=false);
int CvLuaPlayer::lGrantPolicy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyTypes iPolicy = (PolicyTypes)lua_tointeger(L, 2);
	bool bFree = luaL_optbool(L, 3, false);

	const bool bResult = pkPlayer->grantPolicy(iPolicy, bFree);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//void RevokePolicy(PolicyTypes iPolicy);
int CvLuaPlayer::lRevokePolicy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyTypes iPolicy = (PolicyTypes)lua_tointeger(L, 2);

	const bool bResult = pkPlayer->revokePolicy(iPolicy);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//void SwapPolicy(PolicyTypes iNewPolicy, PolicyTypes iOldPolicy);
int CvLuaPlayer::lSwapPolicy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyTypes iPolicyNew = (PolicyTypes)lua_tointeger(L, 2);
	const PolicyTypes iPolicyOld = (PolicyTypes)lua_tointeger(L, 3);

	const bool bResult = pkPlayer->swapPolicy(iPolicyNew, iPolicyOld);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool CanAdoptIdeology(PolicyBranchTypes  iIndex);
int CvLuaPlayer::lCanAdoptIdeology(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyBranchTypes iIndex = (PolicyBranchTypes)lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetPlayerPolicies()->CanAdoptIdeology(iIndex);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//bool CanAdoptTenet();
int CvLuaPlayer::lCanAdoptTenet(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyTypes ePolicy = static_cast<PolicyTypes>(luaL_checkinteger(L, 2));
	bool bIgnoreCost = luaL_optbool(L, 3, false);

	bool bResult = false;

	CvPlayerPolicies* pkPolicies = pkPlayer->GetPlayerPolicies();
	CvAssert(pkPolicies != NULL);
	if(pkPolicies != NULL)
	{
		bResult = pkPolicies->CanAdoptPolicy(ePolicy, bIgnoreCost);
	}

	lua_pushboolean(L, bResult);
	return 1;
}
#endif

//------------------------------------------------------------------------------
//int GetPolicyCatchSpiesModifier();
int CvLuaPlayer::lGetPolicyCatchSpiesModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerPolicies()->GetNumericModifier(POLICYMOD_CATCH_SPIES_MODIFIER);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int GetNumPolicyBranchesFinished();
int CvLuaPlayer::lGetNumPolicyBranchesFinished(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerPolicies()->GetNumPolicyBranchesFinished();
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int IsPolicyBranchFinished();
int CvLuaPlayer::lIsPolicyBranchFinished(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iID = lua_tointeger(L, 2);

	const bool iResult = pkPlayer->GetPlayerPolicies()->IsPolicyBranchFinished(PolicyBranchTypes(iID));
	lua_pushboolean(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//<list of PolicyTypes> GetAvailableTenets(int iLevel);
int CvLuaPlayer::lGetAvailableTenets(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iLevel = lua_tointeger(L, 2);

	lua_createtable(L, 0, 0);
	const int t = lua_gettop(L);
	int idx = 1;

	PolicyBranchTypes eBranch = pkPlayer->GetPlayerPolicies()->GetLateGamePolicyTree();
	if (eBranch != NO_POLICY_BRANCH_TYPE)
	{
		std::vector<PolicyTypes> availableTenets = pkPlayer->GetPlayerPolicies()->GetAvailableTenets(eBranch, iLevel);
		for(std::vector<PolicyTypes>::iterator it = availableTenets.begin();
			it!= availableTenets.end(); ++it)
		{
			const PolicyTypes ePolicy = (*it);
			lua_pushinteger(L, ePolicy);
			lua_rawseti(L, t, idx++);
		}
	}

	return 1;
}

//------------------------------------------------------------------------------
//int GetTenet(PolicyBranchTypes eBranch, int iLevel, int iIndex);
int CvLuaPlayer::lGetTenet(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PolicyBranchTypes eBranch = (PolicyBranchTypes)lua_tointeger(L, 2);
	const int iLevel = lua_tointeger(L, 3);
	const int iIndex = lua_tointeger(L, 4);

	const int iResult = pkPlayer->GetPlayerPolicies()->GetTenet(eBranch, iLevel, iIndex);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int IsAnarchy();
int CvLuaPlayer::lIsAnarchy(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::IsAnarchy);
}
//------------------------------------------------------------------------------
//int GetAnarchyNumTurns();
int CvLuaPlayer::lGetAnarchyNumTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetAnarchyNumTurns);
}
//------------------------------------------------------------------------------
//int SetAnarchyNumTurns();
int CvLuaPlayer::lSetAnarchyNumTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetAnarchyNumTurns);
}

//------------------------------------------------------------------------------
//int ChangeAnarchyNumTurns();
int CvLuaPlayer::lChangeAnarchyNumTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeAnarchyNumTurns);
}

//------------------------------------------------------------------------------
//int getAdvancedStartPoints();
int CvLuaPlayer::lGetAdvancedStartPoints(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getAdvancedStartPoints);
}
//------------------------------------------------------------------------------
//void setAdvancedStartPoints(int iNewValue);
int CvLuaPlayer::lSetAdvancedStartPoints(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::setAdvancedStartPoints);
}
//------------------------------------------------------------------------------
//void changeAdvancedStartPoints(int iChange);
int CvLuaPlayer::lChangeAdvancedStartPoints(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::changeAdvancedStartPoints);
}
//------------------------------------------------------------------------------
//int getAdvancedStartUnitCost(UnitTypes  eUnit, bool bAdd, CyPlot* pPlot);
int CvLuaPlayer::lGetAdvancedStartUnitCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getAdvancedStartUnitCost);
}
//------------------------------------------------------------------------------
//int getAdvancedStartCityCost(bool bAdd, CyPlot* pPlot);
int CvLuaPlayer::lGetAdvancedStartCityCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getAdvancedStartCityCost);
}
//------------------------------------------------------------------------------
//int getAdvancedStartPopCost(bool bAdd, CyCity* pCity);
int CvLuaPlayer::lGetAdvancedStartPopCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getAdvancedStartPopCost);
}
//------------------------------------------------------------------------------
//int getAdvancedStartBuildingCost(BuildingTypes  eBuilding, bool bAdd, CyCity* pCity);
int CvLuaPlayer::lGetAdvancedStartBuildingCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getAdvancedStartBuildingCost);
}
//------------------------------------------------------------------------------
//int getAdvancedStartImprovementCost(ImprovementTypes  eImprovement, bool bAdd, CyPlot* pPlot);
int CvLuaPlayer::lGetAdvancedStartImprovementCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getAdvancedStartImprovementCost);
}
//------------------------------------------------------------------------------
//int getAdvancedStartRouteCost(RouteTypes  eRoute, bool bAdd, CyPlot* pPlot);
int CvLuaPlayer::lGetAdvancedStartRouteCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getAdvancedStartRouteCost);
}
//------------------------------------------------------------------------------
//int getAdvancedStartTechCost(TechTypes  eTech, bool bAdd);
int CvLuaPlayer::lGetAdvancedStartTechCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getAdvancedStartTechCost);
}
//------------------------------------------------------------------------------
//int getAdvancedStartVisibilityCost(bool bAdd, CyPlot* pPlot);
int CvLuaPlayer::lGetAdvancedStartVisibilityCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getAdvancedStartVisibilityCost);
}

//------------------------------------------------------------------------------
//int GetAttackBonusTurns();
int CvLuaPlayer::lGetAttackBonusTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetAttackBonusTurns);
}

//------------------------------------------------------------------------------
//int GetCultureBonusTurns();
int CvLuaPlayer::lGetCultureBonusTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCultureBonusTurns);
}

//------------------------------------------------------------------------------
//int GetTourismBonusTurns();
int CvLuaPlayer::lGetTourismBonusTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetTourismBonusTurns);
}

//------------------------------------------------------------------------------
//CvString GetInternationalTourismTooltip();
int CvLuaPlayer::lGetInternationalTourismTooltip(lua_State* L)
{
	CvString toolTip;
	CvPlayerAI* pkPlayer = GetInstance(L);
	toolTip = pkPlayer->GetInternationalTourismTooltip();
	lua_pushstring(L, toolTip.c_str());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGoldenAgeProgressThreshold(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetGoldenAgeProgressThreshold);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGoldenAgeProgressMeter(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetGoldenAgeProgressMeter);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lSetGoldenAgeProgressMeter(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetGoldenAgeProgressMeter);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lChangeGoldenAgeProgressMeter(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeGoldenAgeProgressMeter);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumGoldenAges(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumGoldenAges);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lSetNumGoldenAges(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetNumGoldenAges);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lChangeNumGoldenAges(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeNumGoldenAges);
}

//------------------------------------------------------------------------------
//int getGoldenAgeTurns();
int CvLuaPlayer::lGetGoldenAgeTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGoldenAgeTurns);
}
//------------------------------------------------------------------------------
//int getGoldenAgeLength();
int CvLuaPlayer::lGetGoldenAgeLength(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGoldenAgeLength);
}
//------------------------------------------------------------------------------
//bool isGoldenAge();
int CvLuaPlayer::lIsGoldenAge(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isGoldenAge);
}
//------------------------------------------------------------------------------
//void changeGoldenAgeTurns(int iChange);
int CvLuaPlayer::lChangeGoldenAgeTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::changeGoldenAgeTurns);
}
//------------------------------------------------------------------------------
//int getNumUnitGoldenAges();
int CvLuaPlayer::lGetNumUnitGoldenAges(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNumUnitGoldenAges);
}
//------------------------------------------------------------------------------
//void changeNumUnitGoldenAges(int iChange);
int CvLuaPlayer::lChangeNumUnitGoldenAges(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::changeNumUnitGoldenAges);
}
//------------------------------------------------------------------------------
//int getStrikeTurns();
int CvLuaPlayer::lGetStrikeTurns(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getStrikeTurns);
}
//------------------------------------------------------------------------------
//int getGoldenAgeModifier();
int CvLuaPlayer::lGetGoldenAgeModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGoldenAgeModifier);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGoldenAgeTourismModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerTraits()->GetGoldenAgeTourismModifier();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGoldenAgeGreatWriterRateModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerTraits()->GetGoldenAgeGreatWriterRateModifier();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGoldenAgeGreatArtistRateModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerTraits()->GetGoldenAgeGreatArtistRateModifier();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetGoldenAgeGreatMusicianRateModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetPlayerTraits()->GetGoldenAgeGreatMusicianRateModifier();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int getHurryModifier(HurryTypes  eHurry);
int CvLuaPlayer::lGetHurryModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getHurryModifier);
}
//------------------------------------------------------------------------------
//void CreateGreatGeneral(int eGreatPersonUnit, bool bIncrementThreshold, bool bIncrementExperience, int iX, int iY);
int CvLuaPlayer::lCreateGreatGeneral(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const UnitTypes eGreatPersonUnit = (UnitTypes)lua_tointeger(L, 2);
	const int x = lua_tointeger(L, 3);
	const int y = lua_tointeger(L, 4);

	const bool bIsFree = luaL_optint(L, 5, 0);
	pkPlayer->createGreatGeneral(eGreatPersonUnit, x, y, bIsFree);
	return 0;
}
//------------------------------------------------------------------------------
//int getGreatPeopleCreated();
int CvLuaPlayer::lGetGreatPeopleCreated(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatPeopleCreated);
}
//------------------------------------------------------------------------------
//int GetNumGreatPeopleBorn();
// Lifetime great people born, every class and every source (production, purchase, free unit, city-state gift),
// i.e. the counter the Zurich/Bratislava city-state UA reads.
int CvLuaPlayer::lGetNumGreatPeopleBorn(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumGreatPeopleBorn);
}
//------------------------------------------------------------------------------
//int GetBornGreatPersonCount(GreatPersonTypes eGP);
// Births of one great person type (GreatPersons table index), the per-type counter of the Zurich/Bratislava UA.
int CvLuaPlayer::lGetBornGreatPersonCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iGP = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetBornGreatPersonCount(iGP));
	return 1;
}
//------------------------------------------------------------------------------
//int getGreatGeneralsCreated();
int CvLuaPlayer::lGetGreatGeneralsCreated(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatGeneralsCreated);
}
//------------------------------------------------------------------------------
//int getGreatPeopleThresholdModifier();
int CvLuaPlayer::lGetGreatPeopleThresholdModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatPeopleThresholdModifier);
}
//------------------------------------------------------------------------------
//int getGreatGeneralsThresholdModifier();
int CvLuaPlayer::lGetGreatGeneralsThresholdModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatGeneralsThresholdModifier);
}
//------------------------------------------------------------------------------
//int getGreatAdmiralsThresholdModifier();
int CvLuaPlayer::lGetGreatAdmiralsThresholdModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatAdmiralsThresholdModifier);
}
//------------------------------------------------------------------------------
//int getGreatPeopleRateModifier();
int CvLuaPlayer::lGetGreatPeopleRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatPeopleRateModifier);
}
//------------------------------------------------------------------------------
//int getGreatGeneralRateModifier();
int CvLuaPlayer::lGetGreatGeneralRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatGeneralRateModifier);
}
//------------------------------------------------------------------------------
//int getDomesticGreatGeneralRateModifier();
int CvLuaPlayer::lGetDomesticGreatGeneralRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getDomesticGreatGeneralRateModifier);
}

//------------------------------------------------------------------------------
//int getGreatWriterRateModifier();
int CvLuaPlayer::lGetGreatWriterRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatWriterRateModifier);
}

//------------------------------------------------------------------------------
//int getGreatArtistRateModifier();
int CvLuaPlayer::lGetGreatArtistRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatArtistRateModifier);
}

//------------------------------------------------------------------------------
//int getGreatMusicianRateModifier();
int CvLuaPlayer::lGetGreatMusicianRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatMusicianRateModifier);
}

//------------------------------------------------------------------------------
//int getGreatScientistRateModifier();
int CvLuaPlayer::lGetGreatScientistRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatScientistRateModifier);
}

//------------------------------------------------------------------------------
//int getGreatMerchantRateModifier();
int CvLuaPlayer::lGetGreatMerchantRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatMerchantRateModifier);
}

//------------------------------------------------------------------------------
//int getGreatEngineerRateModifier();
int CvLuaPlayer::lGetGreatEngineerRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGreatEngineerRateModifier);
}

//------------------------------------------------------------------------------
//int GetPolicyGreatPeopleRateModifier();
int CvLuaPlayer::lGetPolicyGreatPeopleRateModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerPolicies()->GetNumericModifier(POLICYMOD_GREAT_PERSON_RATE));
	}
	return 1;
}

//------------------------------------------------------------------------------
//int GetPolicyGreatWriterRateModifier();
int CvLuaPlayer::lGetPolicyGreatWriterRateModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerPolicies()->GetNumericModifier(POLICYMOD_GREAT_WRITER_RATE));
	}
	return 1;
}

//------------------------------------------------------------------------------
//int GetPolicyGreatArtistRateModifier();
int CvLuaPlayer::lGetPolicyGreatArtistRateModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerPolicies()->GetNumericModifier(POLICYMOD_GREAT_ARTIST_RATE));
	}
	return 1;
}

//------------------------------------------------------------------------------
//int GetPolicyGreatMusicianRateModifier();
int CvLuaPlayer::lGetPolicyGreatMusicianRateModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerPolicies()->GetNumericModifier(POLICYMOD_GREAT_MUSICIAN_RATE));
	}
	return 1;
}

//------------------------------------------------------------------------------
//int GetPolicyGreatScientistRateModifier();
int CvLuaPlayer::lGetPolicyGreatScientistRateModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerPolicies()->GetNumericModifier(POLICYMOD_GREAT_SCIENTIST_RATE));
	}
	return 1;
}

//------------------------------------------------------------------------------
//int GetPolicyGreatMerchantRateModifier();
int CvLuaPlayer::lGetPolicyGreatMerchantRateModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerPolicies()->GetNumericModifier(POLICYMOD_GREAT_MERCHANT_RATE));
	}
	return 1;
}

//------------------------------------------------------------------------------
//int GetPolicyGreatEngineerRateModifier();
int CvLuaPlayer::lGetPolicyGreatEngineerRateModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, 0);
	}
	return 1;
}

//------------------------------------------------------------------------------
//void GetProductionModifier();
int CvLuaPlayer::lGetProductionModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->getProductionModifier());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetUnitProductionModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const UnitTypes eUnit = (UnitTypes)luaL_checkinteger(L, 2);
	lua_pushinteger(L, pkPlayer->getProductionModifier(eUnit));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetBuildingProductionModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const BuildingTypes eBuilding = (BuildingTypes)luaL_checkinteger(L, 2);
	lua_pushinteger(L, pkPlayer->getProductionModifier(eBuilding));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetProjectProductionModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const ProjectTypes eProject = (ProjectTypes)luaL_checkinteger(L, 2);
	lua_pushinteger(L, pkPlayer->getProductionModifier(eProject));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSpecialistProductionModifier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const SpecialistTypes eSpecialist = (SpecialistTypes)luaL_checkinteger(L, 2);
	lua_pushinteger(L, pkPlayer->getProductionModifier(eSpecialist));
	return 1;
}
//------------------------------------------------------------------------------
//int getMaxGlobalBuildingProductionModifier();
int CvLuaPlayer::lGetMaxGlobalBuildingProductionModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getMaxGlobalBuildingProductionModifier);
}
//------------------------------------------------------------------------------
//int getMaxTeamBuildingProductionModifier();
int CvLuaPlayer::lGetMaxTeamBuildingProductionModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getMaxTeamBuildingProductionModifier);
}
//------------------------------------------------------------------------------
//int getMaxPlayerBuildingProductionModifier();
int CvLuaPlayer::lGetMaxPlayerBuildingProductionModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getMaxPlayerBuildingProductionModifier);
}
//------------------------------------------------------------------------------
//int getFreeExperience();
int CvLuaPlayer::lGetFreeExperience(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getFreeExperience);
}

int CvLuaPlayer::lGetUnitCombatFreeExperiences(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getUnitCombatFreeExperiences);
}

int CvLuaPlayer::lGetDomainFreeExperience(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetDomainFreeExperience);
}

//------------------------------------------------------------------------------
//int getFeatureProductionModifier();
int CvLuaPlayer::lGetFeatureProductionModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getFeatureProductionModifier);
}
//------------------------------------------------------------------------------
//int getWorkerSpeedModifier();
int CvLuaPlayer::lGetWorkerSpeedModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getWorkerSpeedModifier);
}
//------------------------------------------------------------------------------
//int getImprovementUpgradeRateModifier();
int CvLuaPlayer::lGetImprovementUpgradeRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getImprovementUpgradeRateModifier);
}
//------------------------------------------------------------------------------
//int getMilitaryProductionModifier();
int CvLuaPlayer::lGetMilitaryProductionModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getMilitaryProductionModifier);
}
//------------------------------------------------------------------------------
//int getSpaceProductionModifier();
int CvLuaPlayer::lGetSpaceProductionModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getSpaceProductionModifier);
}
//------------------------------------------------------------------------------
//int getSettlerProductionModifier();
int CvLuaPlayer::lGetSettlerProductionModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getSettlerProductionModifier);
}
//------------------------------------------------------------------------------
//int getCapitalSettlerProductionModifier();
int CvLuaPlayer::lGetCapitalSettlerProductionModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getCapitalSettlerProductionModifier);
}
//------------------------------------------------------------------------------
//int getWonderProductionModifier();
int CvLuaPlayer::lGetWonderProductionModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getWonderProductionModifier);
}
//------------------------------------------------------------------------------
//int GetGoldDonationHappiness();
int CvLuaPlayer::lGetGoldDonationHappiness(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetGoldDonationHappiness);
}
//------------------------------------------------------------------------------
//int GetUnitProductionMaintenanceMod();
int CvLuaPlayer::lGetUnitProductionMaintenanceMod(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetUnitProductionMaintenanceMod);
}
//------------------------------------------------------------------------------
//int GetNumUnitsSupplied();
int CvLuaPlayer::lGetNumUnitsSupplied(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumUnitsSupplied);
}
//------------------------------------------------------------------------------
//int GetNumUnitsSuppliedByHandicap();
int CvLuaPlayer::lGetNumUnitsSuppliedByHandicap(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumUnitsSuppliedByHandicap);
}
//------------------------------------------------------------------------------
//int GetNumUnitsSuppliedByCities();
int CvLuaPlayer::lGetNumUnitsSuppliedByCities(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumUnitsSuppliedByCities);
}
//------------------------------------------------------------------------------
//int GetNumUnitsSuppliedByPopulation();
int CvLuaPlayer::lGetNumUnitsSuppliedByPopulation(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumUnitsSuppliedByPopulation);
}
//------------------------------------------------------------------------------
//int GetNumUnitsOutOfSupply();
int CvLuaPlayer::lGetNumUnitsOutOfSupply(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumUnitsOutOfSupply);
}
//------------------------------------------------------------------------------
//int getCityDefenseModifier();
int CvLuaPlayer::lGetCityDefenseModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getCityDefenseModifier);
}
//------------------------------------------------------------------------------
//int getNumNukeUnits();
int CvLuaPlayer::lGetNumNukeUnits(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNumNukeUnits);
}
//------------------------------------------------------------------------------
//int getNumOutsideUnits();
int CvLuaPlayer::lGetNumOutsideUnits(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNumOutsideUnits);
}

//------------------------------------------------------------------------------
//int getGoldPerUnit();
int CvLuaPlayer::lGetGoldPerUnit(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGoldPerUnit);
}
//------------------------------------------------------------------------------
//void ChangeGoldPerUnitTimes100();
int CvLuaPlayer::lChangeGoldPerUnitTimes100(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::changeGoldPerUnitTimes100);
}
//------------------------------------------------------------------------------
//int getGoldPerMilitaryUnit();
int CvLuaPlayer::lGetGoldPerMilitaryUnit(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getGoldPerMilitaryUnit);
}
//------------------------------------------------------------------------------
//int getExtraUnitCost();
int CvLuaPlayer::lGetExtraUnitCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getExtraUnitCost);
}
//------------------------------------------------------------------------------
//int getNumMilitaryUnits();
int CvLuaPlayer::lGetNumMilitaryUnits(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNumMilitaryUnits);
}
//------------------------------------------------------------------------------
//int getHappyPerMilitaryUnit();
int CvLuaPlayer::lGetHappyPerMilitaryUnit(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getHappyPerMilitaryUnit);
}
//------------------------------------------------------------------------------
//bool isMilitaryFoodProduction();
int CvLuaPlayer::lIsMilitaryFoodProduction(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isMilitaryFoodProduction);
}
//------------------------------------------------------------------------------
//int getHighestUnitLevel();
int CvLuaPlayer::lGetHighestUnitLevel(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getHighestUnitLevel);
}

//------------------------------------------------------------------------------
//int getConscriptCount();
int CvLuaPlayer::lGetConscriptCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getConscriptCount);
}
//------------------------------------------------------------------------------
//void setConscriptCount(int iNewValue);
int CvLuaPlayer::lSetConscriptCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::setConscriptCount);
}
//------------------------------------------------------------------------------
//void changeConscriptCount(int iChange);
int CvLuaPlayer::lChangeConscriptCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::changeConscriptCount);
}

//------------------------------------------------------------------------------
//int getMaxConscript();
int CvLuaPlayer::lGetMaxConscript(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getMaxConscript);
}
//------------------------------------------------------------------------------
//int getOverflowResearch();
int CvLuaPlayer::lGetOverflowResearch(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getOverflowResearch);
}
#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
//int getOverflowResearch();
int CvLuaPlayer::lSetOverflowResearch(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::setOverflowResearch);
}
//------------------------------------------------------------------------------
//int getOverflowResearch();
int CvLuaPlayer::lChangeOverflowResearch(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::changeOverflowResearch);
}
#endif
//------------------------------------------------------------------------------
//bool getExpInBorderModifier();
int CvLuaPlayer::lGetExpInBorderModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getExpInBorderModifier);
}
//------------------------------------------------------------------------------
//int getLevelExperienceModifier();
int CvLuaPlayer::lGetLevelExperienceModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getLevelExperienceModifier);
}
//------------------------------------------------------------------------------
//int getCultureBombTimer();
int CvLuaPlayer::lGetCultureBombTimer(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getCultureBombTimer);
}
//------------------------------------------------------------------------------
//int getConversionTimer();
int CvLuaPlayer::lGetConversionTimer(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getConversionTimer);
}
//------------------------------------------------------------------------------
//CvCity* getCapitalCity()
int CvLuaPlayer::lGetCapitalCity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	CvCity* pkCity = pkPlayer->getCapitalCity();
	CvLuaCity::Push(L, pkCity);
	return 1;
}
//------------------------------------------------------------------------------
//int IsHasLostCapital();
int CvLuaPlayer::lIsHasLostCapital(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::IsHasLostCapital);
}
//------------------------------------------------------------------------------
//int getCitiesLost();
int CvLuaPlayer::lGetCitiesLost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getCitiesLost);
}

//------------------------------------------------------------------------------
//int getPower();
int CvLuaPlayer::lGetPower(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getPower);
}
//------------------------------------------------------------------------------
//int GetMilitaryMight();
int CvLuaPlayer::lGetMilitaryMight(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetMilitaryMight);
}
//------------------------------------------------------------------------------
//int getTotalTimePlayed();
int CvLuaPlayer::lGetTotalTimePlayed(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getTotalTimePlayed);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScore(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScore);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromCities(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromCities);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromPopulation(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromPopulation);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromLand(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromLand);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromWonders(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromWonders);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromTechs(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromTechs);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromFutureTech(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromFutureTech);
}
//------------------------------------------------------------------------------
//void ChangeScoreFromFutureTech(int iChange);
int CvLuaPlayer::lChangeScoreFromFutureTech(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iChange = lua_tointeger(L, 2);

	pkPlayer->ChangeScoreFromFutureTech(iChange);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromScenario1(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromScenario1);
}
//------------------------------------------------------------------------------
//void ChangeScoreFromScenario1(int iChange);
int CvLuaPlayer::lChangeScoreFromScenario1(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iChange = lua_tointeger(L, 2);

	pkPlayer->ChangeScoreFromScenario1(iChange);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromScenario2(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromScenario2);
}
//------------------------------------------------------------------------------
//void ChangeScoreFromScenario2(int iChange);
int CvLuaPlayer::lChangeScoreFromScenario2(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iChange = lua_tointeger(L, 2);

	pkPlayer->ChangeScoreFromScenario2(iChange);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromScenario3(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromScenario3);
}
//------------------------------------------------------------------------------
//void ChangeScoreFromScenario3(int iChange);
int CvLuaPlayer::lChangeScoreFromScenario3(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iChange = lua_tointeger(L, 2);

	pkPlayer->ChangeScoreFromScenario3(iChange);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromScenario4(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromScenario4);
}
//------------------------------------------------------------------------------
//void ChangeScoreFromScenario4(int iChange);
int CvLuaPlayer::lChangeScoreFromScenario4(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iChange = lua_tointeger(L, 2);

	pkPlayer->ChangeScoreFromScenario4(iChange);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromPolicies(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromPolicies);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromGreatWorks(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromGreatWorks);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetScoreFromReligion(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScoreFromReligion);
}

int CvLuaPlayer::lIsGoldenAgeCultureBonusDisabled(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::IsGoldenAgeCultureBonusDisabled);
}

#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
//bool isMajorCiv();
int CvLuaPlayer::lIsMajorCiv(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isMajorCiv);
}

int CvLuaPlayer::lGetCivBuilding(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCivBuilding);
}

int CvLuaPlayer::lGetCivUnit(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCivUnit);
}

//------------------------------------------------------------------------------
//bool IsPermanentAlly(PlayerTypes e);
int CvLuaPlayer::lIsPermanentAlly(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->IsPermanentAlly(e));
	return 1;
}

#if defined(MOD_GLOBAL_SUZERAIN)
//------------------------------------------------------------------------------
//PlayerTypes GetOverlord();
int CvLuaPlayer::lGetOverlord(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetOverlord());
	return 1;
}
//------------------------------------------------------------------------------
//bool IsVassalOf(PlayerTypes e);
int CvLuaPlayer::lIsVassalOf(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->IsVassalOf(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool IsOverlordOf(PlayerTypes e);
int CvLuaPlayer::lIsOverlordOf(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->IsOverlordOf(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool HasAnyVassal();
int CvLuaPlayer::lHasAnyVassal(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::HasAnyVassal);
}
//------------------------------------------------------------------------------
//int GetVassalLoyalty(PlayerTypes e);
int CvLuaPlayer::lGetVassalLoyalty(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalLoyalty(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalLoyaltyCap(PlayerTypes e);
int CvLuaPlayer::lGetVassalLoyaltyCap(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalLoyaltyCap(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalRank(PlayerTypes e);
int CvLuaPlayer::lGetVassalRank(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalRank(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanRankUpVassal(PlayerTypes e);
int CvLuaPlayer::lCanRankUpVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->CanRankUpVassal(e));
	return 1;
}
//------------------------------------------------------------------------------
//void DoVassalRankUp(PlayerTypes e);
int CvLuaPlayer::lDoVassalRankUp(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	pkPlayer->DoVassalRankUp(e);
	return 0;
}
//------------------------------------------------------------------------------
//int GetVassalRankUpGold(PlayerTypes e);
int CvLuaPlayer::lGetVassalRankUpGold(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalRankUpGold(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalGiftLoyalty(PlayerTypes e);
int CvLuaPlayer::lGetVassalGiftLoyalty(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalGiftLoyalty(e));
	return 1;
}
//------------------------------------------------------------------------------
//void DoVassalGift(PlayerTypes e);
int CvLuaPlayer::lDoVassalGift(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	pkPlayer->DoVassalGift(e);
	return 0;
}
//------------------------------------------------------------------------------
//int GetVassalGiftOptionCount(PlayerTypes e, int iKind);
int CvLuaPlayer::lGetVassalGiftOptionCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	int iKind = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetVassalGiftOptionCount(e, iKind));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalGiftOptionField(PlayerTypes e, int iKind, int iIndex, int iField);
int CvLuaPlayer::lGetVassalGiftOptionField(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	int iKind = lua_tointeger(L, 3);
	int iIndex = lua_tointeger(L, 4);
	int iField = lua_tointeger(L, 5);
	lua_pushinteger(L, pkPlayer->GetVassalGiftOptionField(e, iKind, iIndex, iField));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoVassalGiftOption(PlayerTypes e, int iKind, int iIndex);
int CvLuaPlayer::lDoVassalGiftOption(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	int iKind = lua_tointeger(L, 3);
	int iIndex = lua_tointeger(L, 4);
	lua_pushboolean(L, pkPlayer->DoVassalGiftOption(e, iKind, iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetCourtGiftCount();
int CvLuaPlayer::lGetCourtGiftCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCourtGiftCount());
	return 1;
}
//------------------------------------------------------------------------------
//int GetCourtGiftVassal(int iIndex);
int CvLuaPlayer::lGetCourtGiftVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetCourtGiftVassal(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetCourtGiftGold(int iIndex);
int CvLuaPlayer::lGetCourtGiftGold(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetCourtGiftGold(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetCourtGiftResource(int iIndex);
int CvLuaPlayer::lGetCourtGiftResource(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetCourtGiftResource(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetCourtGiftAmount(int iIndex);
int CvLuaPlayer::lGetCourtGiftAmount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetCourtGiftAmount(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//PlayerTypes GetVassalAggressor(PlayerTypes e);
int CvLuaPlayer::lGetVassalAggressor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalAggressor(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoVassalProtect(PlayerTypes e, bool bProtect);
int CvLuaPlayer::lDoVassalProtect(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	bool bProtect = luaL_optbool(L, 3, false);
	lua_pushboolean(L, pkPlayer->DoVassalProtect(e, bProtect));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMediateVassals(PlayerTypes eA, PlayerTypes eB);
int CvLuaPlayer::lCanMediateVassals(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eA = (PlayerTypes)lua_tointeger(L, 2);
	PlayerTypes eB = (PlayerTypes)lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->CanMediateVassals(eA, eB));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoVassalMediate(PlayerTypes eA, PlayerTypes eB);
int CvLuaPlayer::lDoVassalMediate(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eA = (PlayerTypes)lua_tointeger(L, 2);
	PlayerTypes eB = (PlayerTypes)lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->DoVassalMediate(eA, eB));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanReturnCityToVassal(CvCity* pCity);
int CvLuaPlayer::lCanReturnCityToVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 2);
	lua_pushboolean(L, pkPlayer->CanReturnCityToVassal(pkCity));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoReturnCityToVassal(CvCity* pCity);
int CvLuaPlayer::lDoReturnCityToVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 2);
	lua_pushboolean(L, pkPlayer->DoReturnCityToVassal(pkCity));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoReturnCityToVassalByID(int iCityID);
int CvLuaPlayer::lDoReturnCityToVassalByID(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iCityID = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->DoReturnCityToVassalByID(iCityID));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalExecutionTier(PlayerTypes e);
int CvLuaPlayer::lGetVassalExecutionTier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalExecutionTier(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalRevoltScore(PlayerTypes e);
int CvLuaPlayer::lGetVassalRevoltScore(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalRevoltScore(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanVassalRevolt(PlayerTypes e);
int CvLuaPlayer::lCanVassalRevolt(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->CanVassalRevolt(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalMemorialCount();
int CvLuaPlayer::lGetVassalMemorialCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetVassalMemorialCount());
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalMemorialField(int iIndex, int iField);
int CvLuaPlayer::lGetVassalMemorialField(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetVassalMemorialField(iIndex, iField));
	return 1;
}
//------------------------------------------------------------------------------
//int GetMemorialDefault(int iType);
int CvLuaPlayer::lGetMemorialDefault(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iType = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMemorialDefault(iType));
	return 1;
}
//------------------------------------------------------------------------------
//void SetMemorialDefault(int iType, int iValue);
int CvLuaPlayer::lSetMemorialDefault(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iType = lua_tointeger(L, 2);
	int iValue = lua_tointeger(L, 3);
	pkPlayer->SetMemorialDefault(iType, iValue);
	return 0;
}
//------------------------------------------------------------------------------
//bool ResolveVassalMemorial(int iIndex, bool bApprove);
int CvLuaPlayer::lResolveVassalMemorial(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	bool bApprove = luaL_optbool(L, 3, false);
	lua_pushboolean(L, pkPlayer->ResolveVassalMemorial(iIndex, bApprove));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalCourtInterval();
int CvLuaPlayer::lGetVassalCourtInterval(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetVassalCourtInterval());
	return 1;
}
//------------------------------------------------------------------------------
//bool IsVassalCourtTurn();
int CvLuaPlayer::lIsVassalCourtTurn(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->IsVassalCourtTurn());
	return 1;
}
//------------------------------------------------------------------------------
//bool IsVassalLosingWar(PlayerTypes e);
int CvLuaPlayer::lIsVassalLosingWar(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->IsVassalLosingWar(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool IsVassalMismanaging(PlayerTypes e);
int CvLuaPlayer::lIsVassalMismanaging(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->IsVassalMismanaging(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoVassalAid(PlayerTypes e);
int CvLuaPlayer::lDoVassalAid(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->DoVassalAid(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalCourtPolicy();
int CvLuaPlayer::lGetVassalCourtPolicy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetVassalCourtPolicy());
	return 1;
}
//------------------------------------------------------------------------------
//bool SetVassalCourtPolicy(int iPolicy);
int CvLuaPlayer::lSetVassalCourtPolicy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iPolicy = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->SetVassalCourtPolicy(iPolicy));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalBreachCount(PlayerTypes e);
int CvLuaPlayer::lGetVassalBreachCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalBreachCount(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool HasVassalPunishRight(PlayerTypes e);
int CvLuaPlayer::lHasVassalPunishRight(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->HasVassalPunishRight(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalPunishRightTurns(PlayerTypes e);
int CvLuaPlayer::lGetVassalPunishRightTurns(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalPunishRightTurns(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool IsVassalIncompetent(PlayerTypes e);
int CvLuaPlayer::lIsVassalIncompetent(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->IsVassalIncompetent(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanPunishVassal(PlayerTypes e);
int CvLuaPlayer::lCanPunishVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->CanPunishVassal(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoVassalPunish(PlayerTypes e);
int CvLuaPlayer::lDoVassalPunish(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->DoVassalPunish(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetMandate();
int CvLuaPlayer::lGetMandate(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetMandate());
	return 1;
}
//------------------------------------------------------------------------------
//int GetDaoPoints();
int CvLuaPlayer::lGetDaoPoints(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetDaoPoints());
	return 1;
}
//------------------------------------------------------------------------------
//void AddChronicle(int iType, int iSubject, int iObject, int iValue);
int CvLuaPlayer::lAddChronicle(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iType = lua_tointeger(L, 2);
	int iSubject = lua_tointeger(L, 3);
	int iObject = lua_tointeger(L, 4);
	int iValue = lua_tointeger(L, 5);
	pkPlayer->AddChronicle(iType, iSubject, iObject, iValue);
	return 0;
}
//------------------------------------------------------------------------------
//int GetChronicleCount();
int CvLuaPlayer::lGetChronicleCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetChronicleCount());
	return 1;
}
//------------------------------------------------------------------------------
//int GetChronicleValue(int iIndex, int iField);
int CvLuaPlayer::lGetChronicleValue(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetChronicleValue(iIndex, iField));
	return 1;
}
//------------------------------------------------------------------------------
//int GetEmpireSnapshotCount();
int CvLuaPlayer::lGetEmpireSnapshotCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetEmpireSnapshotCount());
	return 1;
}
//------------------------------------------------------------------------------
//int GetEmpireSnapshotValue(int iIndex, int iField);
int CvLuaPlayer::lGetEmpireSnapshotValue(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetEmpireSnapshotValue(iIndex, iField));
	return 1;
}
//------------------------------------------------------------------------------
//int GetDaoGraceCost(int iGrace);
int CvLuaPlayer::lGetDaoGraceCost(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iGrace = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetDaoGraceCost(iGrace));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoDaoGrace(int iGrace);
int CvLuaPlayer::lDoDaoGrace(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iGrace = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->DoDaoGrace(iGrace));
	return 1;
}
//------------------------------------------------------------------------------
//bool HasDaoPerk(int iPerk);
int CvLuaPlayer::lHasDaoPerk(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iPerk = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->HasDaoPerk(iPerk));
	return 1;
}
//------------------------------------------------------------------------------
//int GetDaoUCPicks();
int CvLuaPlayer::lGetDaoUCPicks(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetDaoUCPicks());
	return 1;
}
//------------------------------------------------------------------------------
//void AddDaoUC(int iType, int iIndex);
int CvLuaPlayer::lAddDaoUC(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iType = lua_tointeger(L, 2);
	int iIndex = lua_tointeger(L, 3);
	pkPlayer->AddDaoUC(iType, iIndex);
	return 0;
}
//------------------------------------------------------------------------------
//int GetDaoBeliefCost();
int CvLuaPlayer::lGetDaoBeliefCost(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetDaoBeliefCost());
	return 1;
}
//------------------------------------------------------------------------------
//int GetDaoBeliefOptionCount();
int CvLuaPlayer::lGetDaoBeliefOptionCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetDaoBeliefOptionCount());
	return 1;
}
//------------------------------------------------------------------------------
//int GetDaoBeliefOption(int iIndex);
int CvLuaPlayer::lGetDaoBeliefOption(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetDaoBeliefOption(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//bool PurchaseDaoBelief(BeliefTypes eBelief);
int CvLuaPlayer::lPurchaseDaoBelief(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BeliefTypes eBelief = (BeliefTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->PurchaseDaoBelief(eBelief));
	return 1;
}
//------------------------------------------------------------------------------
//int GetMandateMax();
int CvLuaPlayer::lGetMandateMax(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetMandateMax());
	return 1;
}
//------------------------------------------------------------------------------
//bool IsMandateFull();
int CvLuaPlayer::lIsMandateFull(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->IsMandateFull());
	return 1;
}
//------------------------------------------------------------------------------
//bool CanFengshan();
int CvLuaPlayer::lCanFengshan(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->CanFengshan());
	return 1;
}
//------------------------------------------------------------------------------
//bool DoFengshan();
int CvLuaPlayer::lDoFengshan(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->DoFengshan());
	return 1;
}
//------------------------------------------------------------------------------
//bool CanQifeng();
int CvLuaPlayer::lCanQifeng(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->CanQifeng());
	return 1;
}
//------------------------------------------------------------------------------
//bool DoQifeng();
int CvLuaPlayer::lDoQifeng(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->DoQifeng());
	return 1;
}
//------------------------------------------------------------------------------
//bool CanRangzai();
int CvLuaPlayer::lCanRangzai(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->CanRangzai());
	return 1;
}
//------------------------------------------------------------------------------
//bool DoRangzai();
int CvLuaPlayer::lDoRangzai(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->DoRangzai());
	return 1;
}
//------------------------------------------------------------------------------
//bool CanTianfa(PlayerTypes e);
int CvLuaPlayer::lCanTianfa(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->CanTianfa(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoTianfa(PlayerTypes e);
int CvLuaPlayer::lDoTianfa(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->DoTianfa(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool IsUnderMandatePunishment();
int CvLuaPlayer::lIsUnderMandatePunishment(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->IsUnderMandatePunishment());
	return 1;
}
//------------------------------------------------------------------------------
//int GetPunishBy();
int CvLuaPlayer::lGetPunishBy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetPunishBy());
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalWonderPoolCapacity();
int CvLuaPlayer::lGetVassalWonderPoolCapacity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetVassalWonderPoolCapacity());
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalWonderPoolCount();
int CvLuaPlayer::lGetVassalWonderPoolCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetVassalWonderPoolCount());
	return 1;
}
//------------------------------------------------------------------------------
//int GetVassalWonderPoolEntry(int iIndex);
int CvLuaPlayer::lGetVassalWonderPoolEntry(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalWonderPoolEntry(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanAddVassalWonderToPool(BuildingTypes e);
int CvLuaPlayer::lCanAddVassalWonderToPool(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BuildingTypes e = (BuildingTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->CanAddVassalWonderToPool(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool AddVassalWonderToPool(BuildingTypes e);
int CvLuaPlayer::lAddVassalWonderToPool(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BuildingTypes e = (BuildingTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->AddVassalWonderToPool(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool RemoveVassalWonderFromPool(BuildingTypes e);
int CvLuaPlayer::lRemoveVassalWonderFromPool(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BuildingTypes e = (BuildingTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->RemoveVassalWonderFromPool(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool RequestVassalWonder(BuildingTypes e);
int CvLuaPlayer::lRequestVassalWonder(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BuildingTypes e = (BuildingTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->RequestVassalWonder(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetWonderRequest();
int CvLuaPlayer::lGetWonderRequest(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetWonderRequest());
	return 1;
}
//------------------------------------------------------------------------------
//bool ApproveVassalWonderRequest(PlayerTypes e, bool bApprove);
int CvLuaPlayer::lApproveVassalWonderRequest(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	bool bApprove = luaL_optbool(L, 3, false);
	lua_pushboolean(L, pkPlayer->ApproveVassalWonderRequest(e, bApprove));
	return 1;
}
//------------------------------------------------------------------------------
//bool SetWonderRequestCondition(PlayerTypes e, int iType, int iValue, PlayerTypes eTarget);
int CvLuaPlayer::lSetWonderRequestCondition(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	int iType = lua_tointeger(L, 3);
	int iValue = lua_tointeger(L, 4);
	PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 5);
	pkPlayer->SetWonderRequestCondition(e, iType, iValue, eTarget);
	lua_pushboolean(L, true);
	return 1;
}
//------------------------------------------------------------------------------
//int GetWonderConditionType();
int CvLuaPlayer::lGetWonderConditionType(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetWonderConditionType());
	return 1;
}
//------------------------------------------------------------------------------
//int GetWonderConditionValue();
int CvLuaPlayer::lGetWonderConditionValue(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetWonderConditionValue());
	return 1;
}
//------------------------------------------------------------------------------
//int GetWonderConditionTarget();
int CvLuaPlayer::lGetWonderConditionTarget(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetWonderConditionTarget());
	return 1;
}
//------------------------------------------------------------------------------
//int GetWonderConditionTurns();
int CvLuaPlayer::lGetWonderConditionTurns(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetWonderConditionTurns());
	return 1;
}
//------------------------------------------------------------------------------
//bool CanVassalBuildWonder(PlayerTypes e, BuildingTypes eBuilding);
int CvLuaPlayer::lCanVassalBuildWonder(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	BuildingTypes eBuilding = (BuildingTypes)lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->CanVassalBuildWonder(e, eBuilding));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanInviteVassal(PlayerTypes e);
int CvLuaPlayer::lCanInviteVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->CanInviteVassal(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoInviteVassal(PlayerTypes e);
int CvLuaPlayer::lDoInviteVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->DoInviteVassal(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanSubjugate(PlayerTypes e);
int CvLuaPlayer::lCanSubjugate(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->CanSubjugate(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoSubjugate(PlayerTypes e);
int CvLuaPlayer::lDoSubjugate(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->DoSubjugate(e));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanSubmitPrayer();
int CvLuaPlayer::lCanSubmitPrayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->CanSubmitPrayer());
	return 1;
}
//------------------------------------------------------------------------------
//bool SubmitPrayer(int iScience, int iCulture, int iFaith, int iGold, int iWish);
int CvLuaPlayer::lSubmitPrayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iScience = lua_tointeger(L, 2);
	int iCulture = lua_tointeger(L, 3);
	int iFaith = lua_tointeger(L, 4);
	int iGold = lua_tointeger(L, 5);
	int iWish = lua_tointeger(L, 6);
	lua_pushboolean(L, pkPlayer->SubmitPrayer(iScience, iCulture, iFaith, iGold, iWish));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerCount();
int CvLuaPlayer::lGetPrayerCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetPrayerCount());
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerVassal(int iIndex);
int CvLuaPlayer::lGetPrayerVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPrayerVassal(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerScience(int iIndex);
int CvLuaPlayer::lGetPrayerScience(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPrayerScience(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerCulture(int iIndex);
int CvLuaPlayer::lGetPrayerCulture(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPrayerCulture(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerFaith(int iIndex);
int CvLuaPlayer::lGetPrayerFaith(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPrayerFaith(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerGold(int iIndex);
int CvLuaPlayer::lGetPrayerGold(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPrayerGold(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerWish(int iIndex);
int CvLuaPlayer::lGetPrayerWish(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPrayerWish(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerChance(int iIndex);
int CvLuaPlayer::lGetPrayerChance(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPrayerChance(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//bool ResolvePrayer(int iIndex, bool bGrant);
int CvLuaPlayer::lResolvePrayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	bool bGrant = (lua_toboolean(L, 3) != 0);
	lua_pushboolean(L, pkPlayer->ResolvePrayer(iIndex, bGrant));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerDenyStreak(PlayerTypes e);
int CvLuaPlayer::lGetPrayerDenyStreak(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPrayerDenyStreak(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerChanceForInvestment(int iTotal);
int CvLuaPlayer::lGetPrayerChanceForInvestment(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iTotal = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPrayerChanceForInvestment(iTotal));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerFreeTechs();
int CvLuaPlayer::lGetPrayerFreeTechs(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetPrayerFreeTechs());
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerTechOptionCount();
int CvLuaPlayer::lGetPrayerTechOptionCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetPrayerTechOptionCount());
	return 1;
}
//------------------------------------------------------------------------------
//int GetPrayerTechOption(int iIndex);
int CvLuaPlayer::lGetPrayerTechOption(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPrayerTechOption(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//bool ChoosePrayerTech(TechTypes eTech);
int CvLuaPlayer::lChoosePrayerTech(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	TechTypes eTech = (TechTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->ChoosePrayerTech(eTech));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanEmbargoResource(PlayerTypes e, ResourceTypes eResource);
int CvLuaPlayer::lCanEmbargoResource(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	ResourceTypes eResource = (ResourceTypes)lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->CanEmbargoResource(e, eResource));
	return 1;
}
//------------------------------------------------------------------------------
//bool DoEmbargoResource(PlayerTypes e, ResourceTypes eResource);
int CvLuaPlayer::lDoEmbargoResource(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	ResourceTypes eResource = (ResourceTypes)lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->DoEmbargoResource(e, eResource));
	return 1;
}
//------------------------------------------------------------------------------
//bool IsResourceEmbargoed(ResourceTypes eResource);
int CvLuaPlayer::lIsResourceEmbargoed(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	ResourceTypes eResource = (ResourceTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->IsResourceEmbargoed(eResource));
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMandateVictory();
int CvLuaPlayer::lCanMandateVictory(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->CanMandateVictory());
	return 1;
}
//------------------------------------------------------------------------------
//bool DoMandateVictory();
int CvLuaPlayer::lDoMandateVictory(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->DoMandateVictory());
	return 1;
}
//------------------------------------------------------------------------------
//int GetScienceTimes100FromVassals();
int CvLuaPlayer::lGetScienceTimes100FromVassals(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushnumber(L, (double)pkPlayer->GetScienceTimes100FromVassals());
	return 1;
}
//------------------------------------------------------------------------------
//int GetCultureFromVassals();
int CvLuaPlayer::lGetCultureFromVassals(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetCultureFromVassals);
}
//------------------------------------------------------------------------------
//int GetFaithFromVassals();
int CvLuaPlayer::lGetFaithFromVassals(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetFaithFromVassals);
}
//------------------------------------------------------------------------------
//int GetGoldFromVassals();
int CvLuaPlayer::lGetGoldFromVassals(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetGoldFromVassals);
}
//------------------------------------------------------------------------------
//int GetScienceTimes100FromOneVassal(PlayerTypes e);
int CvLuaPlayer::lGetScienceTimes100FromOneVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushnumber(L, (double)pkPlayer->GetScienceTimes100FromOneVassal(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetCultureFromOneVassal(PlayerTypes e);
int CvLuaPlayer::lGetCultureFromOneVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetCultureFromOneVassal(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetFaithFromOneVassal(PlayerTypes e);
int CvLuaPlayer::lGetFaithFromOneVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetFaithFromOneVassal(e));
	return 1;
}
//------------------------------------------------------------------------------
//int GetGoldFromOneVassal(PlayerTypes e);
int CvLuaPlayer::lGetGoldFromOneVassal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes e = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetGoldFromOneVassal(e));
	return 1;
}
//------------------------------------------------------------------------------
//unsigned long long GetScienceTimes100ToOverlord();
int CvLuaPlayer::lGetScienceTimes100ToOverlord(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushnumber(L, (double)pkPlayer->GetScienceTimes100ToOverlord());
	return 1;
}
//------------------------------------------------------------------------------
//int GetCultureToOverlord();
int CvLuaPlayer::lGetCultureToOverlord(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetCultureToOverlord);
}
//------------------------------------------------------------------------------
//int GetFaithToOverlord();
int CvLuaPlayer::lGetFaithToOverlord(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetFaithToOverlord);
}
//------------------------------------------------------------------------------
//int GetGoldToOverlord();
int CvLuaPlayer::lGetGoldToOverlord(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetGoldToOverlord);
}
//------------------------------------------------------------------------------
//int GetGoldFromVassalDeals();
int CvLuaPlayer::lGetGoldFromVassalDeals(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetGoldFromVassalDeals);
}
//------------------------------------------------------------------------------
//int GetGoldFromVassalDealsLumpSum();
int CvLuaPlayer::lGetGoldFromVassalDealsLumpSum(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetGoldFromVassalDealsLumpSum);
}
#endif

int CvLuaPlayer::lGetCivBuildingWithDefault(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)lua_tointeger(L, 2);
	int iResult = pkPlayer->GetCivBuilding(eBuildingClass);
	if (iResult == NO_BUILDING)
	{
		CvBuildingClassInfo* pBuildingClassInfo = GC.getBuildingClassInfo(eBuildingClass);
		if(pBuildingClassInfo) iResult = pBuildingClassInfo->getDefaultBuildingIndex();
	}
	lua_pushinteger(L, iResult);
	return 1;
}

int CvLuaPlayer::lGetCivUnitWithDefault(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	UnitClassTypes eUnitClass = (UnitClassTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetCivUnitWithDefault(eUnitClass));
	return 1;
}
int CvLuaPlayer::lGetCivUnitNowTech(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	UnitClassTypes eUnitClass = (UnitClassTypes)lua_tointeger(L, 2);
	UnitTypes eResUnitType = NO_UNIT;
	while(eUnitClass != NO_UNITCLASS)
	{
		UnitTypes eUnitType = pkPlayer->GetCivUnitWithDefault(eUnitClass);
		CvUnitEntry* pUnitEntry = GC.getUnitInfo(eUnitType);
		if(pUnitEntry == nullptr) break;
		// eResUnitType should have a default value
		if(eResUnitType == NO_UNIT || pkPlayer->HasTech((TechTypes)pUnitEntry->GetPrereqAndTech()))
		{
			eResUnitType = eUnitType;
		}
		else break;
		eUnitClass = (UnitClassTypes)pUnitEntry->GetGoodyHutUpgradeUnitClass();
	}
	lua_pushinteger(L, eResUnitType);
	return 1;
}
int CvLuaPlayer::lIsBuildingObsolete(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BuildingTypes eBuilding = (BuildingTypes)lua_tointeger(L, 2);
	CvBuildingEntry* pBuildingInfo = GC.getBuildingInfo(eBuilding);
	if (pBuildingInfo && pBuildingInfo->GetObsoleteTech() != NO_TECH)
	{
		lua_pushboolean(L, pkPlayer->HasTech((TechTypes)pBuildingInfo->GetObsoleteTech()));
	}
	else
	{
		lua_pushboolean(L, false);
	}
	return 1;
}
int CvLuaPlayer::lIsUnitObsolete(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	UnitTypes eUnit = (UnitTypes)lua_tointeger(L, 2);
	CvUnitEntry* pUnitInfo = GC.getUnitInfo(eUnit);
	if (pUnitInfo && pUnitInfo->GetObsoleteTech() != NO_TECH)
	{
		lua_pushboolean(L, pkPlayer->HasTech((TechTypes)pUnitInfo->GetObsoleteTech()));
	}
	else
	{
		lua_pushboolean(L, false);
	}
	return 1;
}
#endif
//------------------------------------------------------------------------------
//bool isMinorCiv();
int CvLuaPlayer::lIsMinorCiv(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isMinorCiv);
}
//------------------------------------------------------------------------------
//bool getMinorCivID();
int CvLuaPlayer::lGetMinorCivType(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetMinorCivAI()->GetMinorCivType();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivTrait(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetMinorCivAI()->GetTrait();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPersonality(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetMinorCivAI()->GetPersonality();
	lua_pushinteger(L, iResult);
	return 1;
}
#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
int CvLuaPlayer::lSetPersonality(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iPersonality = lua_tointeger(L, 2);

	pkPlayer->GetMinorCivAI()->SetPersonality((MinorCivPersonalityTypes) iPersonality);
	return 0;
}
#endif
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsMinorCivHasUniqueUnit(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsHasUniqueUnit();
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivUniqueUnit(lua_State *L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetMinorCivAI()->GetUniqueUnit();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lSetMinorCivUniqueUnit(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const UnitTypes eUnit = (UnitTypes) lua_tointeger(L, 2);

	pkPlayer->GetMinorCivAI()->SetUniqueUnit(eUnit);
	return 0;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetAlly(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetMinorCivAI()->GetAlly();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetAlliedTurns(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iResult = pkPlayer->GetMinorCivAI()->GetAlliedTurns();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsFriends(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsFriends(ePlayer);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsAllies(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsAllies(ePlayer);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
// Monaco CS UA: whether this city-state has already had ePlayer's first-donation wager this turn
int CvLuaPlayer::lGetMinorCivGoldGambleUsedThisTurn(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->GetGoldGambleUsedThisTurn(ePlayer);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
// Monaco CS UA: the refund multiplier this city-state rolled for ePlayer's wager (-1 = not wagered yet)
int CvLuaPlayer::lGetMinorCivGoldGambleLastMultiplier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetMinorCivAI()->GetGoldGambleLastMultiplier(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerHasOpenBorders(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsPlayerHasOpenBorders(ePlayer);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerHasOpenBordersAutomatically(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsPlayerHasOpenBordersAutomatically(ePlayer);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetFriendshipChangePerTurnTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetMinorCivAI()->GetFriendshipChangePerTurnTimes100(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivFriendshipWithMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetMinorCivAI()->GetEffectiveFriendshipWithMajor(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//void ChangeMinorCivFriendshipWithMajor(PlayerTypes ePlayer, int iChange);
int CvLuaPlayer::lChangeMinorCivFriendshipWithMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	int iChange = lua_tointeger(L, 3);

	pkPlayer->GetMinorCivAI()->ChangeFriendshipWithMajor(ePlayer, iChange);
	return 1;
}

//void GetMinorBullyInfluenceLoss(PlayerTypes eMajor, int iOriginalLoss);
int CvLuaPlayer::lGetMinorBullyInfluenceLoss(lua_State* L)
{
	CvPlayerAI* pMinor = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);
	int iOriginalLoss = lua_tointeger(L, 3);

	int iResult = pMinor->GetMinorCivAI()->GetBullyInfluenceLoss(eMajor, iOriginalLoss);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//void GetMinorCivFriendshipAnchorWithMajor(PlayerTypes eMajor);
int CvLuaPlayer::lGetMinorCivFriendshipAnchorWithMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetMinorCivAI()->GetFriendshipAnchorWithMajor(eMajor);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPeaceBlocked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TeamTypes eTeam = (TeamTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsPeaceBlocked(eTeam);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsMinorPermanentWar(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TeamTypes eTeam = (TeamTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsPermanentWar(eTeam);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumMinorCivsMet(lua_State* L)
{
	int iNumMinorCivsMet = 0;
	CvPlayerAI* pkPlayer = GetInstance(L);
	TeamTypes eTeam = pkPlayer->getTeam();

	for(int i = MAX_MAJOR_CIVS; i < MAX_CIV_PLAYERS; i++)
	{
		TeamTypes eOtherTeam = GET_PLAYER((PlayerTypes)i).getTeam();

		if(eOtherTeam == eTeam)
		{
			continue;
		}

		if(GET_TEAM(eTeam).isHasMet(eOtherTeam))
		{
			iNumMinorCivsMet += 1;
		}
	}

	lua_pushinteger(L, iNumMinorCivsMet);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetFriendshipNeededForNextLevel(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetMinorCivAI()->GetFriendshipNeededForNextLevel(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivFriendshipLevelWithMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetMinorCivAI()->GetFriendshipLevelWithMajor(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
// Deprecated
int CvLuaPlayer::lGetActiveQuestForPlayer(lua_State* L)
{
	return lIsMinorCivActiveQuestForPlayer(L);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsMinorCivActiveQuestForPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	const QuestTypes eType = (QuestTypes) lua_tointeger(L, 3);

	const int bResult = pkPlayer->GetMinorCivAI()->IsActiveQuestForPlayer(ePlayer, eType);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivNumActiveQuestsForPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetMinorCivAI()->GetNumActiveQuestsForPlayer(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsMinorCivDisplayedQuestForPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	const QuestTypes eType = (QuestTypes) lua_tointeger(L, 3);

	const int bResult = pkPlayer->GetMinorCivAI()->IsDisplayedQuestForPlayer(ePlayer, eType);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivNumDisplayedQuestsForPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetMinorCivAI()->GetNumDisplayedQuestsForPlayer(ePlayer);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetQuestData1(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	const QuestTypes eType = (QuestTypes) lua_tointeger(L, 3);

	const int iResult = pkPlayer->GetMinorCivAI()->GetQuestData1(ePlayer, eType);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetQuestData2(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	const QuestTypes eType = (QuestTypes) lua_tointeger(L, 3);

	const int iResult = pkPlayer->GetMinorCivAI()->GetQuestData2(ePlayer, eType);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetQuestTurnsRemaining(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	const QuestTypes eType = (QuestTypes) lua_tointeger(L, 3);
	const int iGameTurn = lua_tointeger(L, 4);

	const int iResult = pkPlayer->GetMinorCivAI()->GetQuestTurnsRemaining(ePlayer, eType, iGameTurn);
	lua_pushinteger(L, iResult);
	return 1;
}
#if defined(MOD_EVENTS_QUESTS)
//------------------------------------------------------------------------------
int CvLuaPlayer::lDoMinorCivStartQuestForPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	const QuestTypes eType = (QuestTypes) lua_tointeger(L, 3);

	// A script can pass any index and any quest type: only issue quests this city-state could
	// issue itself, otherwise a quest without a resolvable target gets created.
	if(ePlayer < 0 || ePlayer >= MAX_MAJOR_CIVS || eType < 0 || eType >= GC.getNumQuestInfos())
		return 0;

	CvMinorCivAI* pkMinorAI = pkPlayer->GetMinorCivAI();
	if(pkMinorAI == NULL || !pkMinorAI->IsValidQuestForPlayer(ePlayer, eType))
		return 0;

	pkMinorAI->AddQuestForPlayer(ePlayer, eType, GC.getGame().getGameTurn());
	return 0;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetQuestTurnsDuration(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	const QuestTypes eType = (QuestTypes) lua_tointeger(L, 3);

	const int iResult = pkPlayer->GetMinorCivAI()->GetQuestTurnsDuration(ePlayer, eType);
	lua_pushinteger(L, iResult);
	return 1;
}
#endif
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsMinorCivContestLeader(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	const QuestTypes eType = (QuestTypes) lua_tointeger(L, 3);
	
	const bool bResult = pkPlayer->GetMinorCivAI()->IsContestLeader(ePlayer, eType);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivContestValueForLeader(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const QuestTypes eType = (QuestTypes) lua_tointeger(L, 2);

	const int iResult = pkPlayer->GetMinorCivAI()->GetContestValueForLeader(eType);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivContestValueForPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	const QuestTypes eType = (QuestTypes) lua_tointeger(L, 3);

	const int iResult = pkPlayer->GetMinorCivAI()->GetContestValueForPlayer(ePlayer, eType);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsMinorCivUnitSpawningDisabled(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsUnitSpawningDisabled(ePlayer);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsMinorCivRouteEstablishedWithMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsRouteConnectionEstablished(ePlayer);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsMinorWarQuestWithMajorActive(lua_State* L)
{
	const bool bResult = false;
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorWarQuestWithMajorRemainingCount(lua_State* L)
{
	const int iResult = 0;
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsProxyWarActiveForMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsProxyWarActiveForMajor(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsThreateningBarbariansEventActiveForPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsThreateningBarbariansEventActiveForPlayer(ePlayer);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
// antonjs: Deprecated, kept here for backwards compatibility
int CvLuaPlayer::lGetTurnsSinceThreatenedByBarbarians(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetMinorCivAI()->GetTurnsSinceThreatenedAnnouncement();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTurnsSinceThreatenedAnnouncement(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetMinorCivAI()->GetTurnsSinceThreatenedAnnouncement();
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetFriendshipFromGoldGift(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);
	const int iGold = lua_tointeger(L, 3);

	const int iResult = pkPlayer->GetMinorCivAI()->GetFriendshipFromGoldGift(eMajor, iGold);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCSUAFaithInfluencePurchaseRemaining(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCSUAFaithInfluencePurchaseRemaining());
	return 1;
}

int CvLuaPlayer::lGetCSUAFaithInfluencePurchaseCostDivisor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetCSUAFaithInfluencePurchaseCostDivisor());
	return 1;
}

int CvLuaPlayer::lGetMinorCivFavoriteMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetAlly());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivScienceFriendshipBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetScienceFriendshipBonus());
	return 1;
}
//------------------------------------------------------------------------------
// antonjs: Deprecated, kept here for backwards compatibility
int CvLuaPlayer::lGetMinorCivCultureFriendshipBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);

	int iValue = 0;
	iValue += pkPlayer->GetMinorCivAI()->GetCultureFlatFriendshipBonus(ePlayer);
	iValue += pkPlayer->GetMinorCivAI()->GetCulturePerBuildingFriendshipBonus(ePlayer);
	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivCurrentCultureFlatBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentCultureFlatBonus(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivCurrentCulturePerBuildingBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentCulturePerBuildingBonus(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
// antonjs: Deprecated, kept here for backwards compatibility
int CvLuaPlayer::lGetCurrentCultureBonus(lua_State* L)
{
	return lGetMinorCivCurrentCultureBonus(L);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivCurrentCultureBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentCultureBonus(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
// antonjs: Deprecated, kept here for backwards compatibility
int CvLuaPlayer::lGetMinorCivHappinessFriendshipBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);

	int iValue = 0;
	iValue += pkPlayer->GetMinorCivAI()->GetHappinessFlatFriendshipBonus(ePlayer);
	iValue += pkPlayer->GetMinorCivAI()->GetHappinessPerLuxuryFriendshipBonus(ePlayer);
	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivCurrentHappinessFlatBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentHappinessFlatBonus(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivCurrentHappinessPerLuxuryBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentHappinessPerLuxuryBonus(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivCurrentHappinessBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentHappinessBonus(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivCurrentFaithBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentFaithBonus(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCurrentCapitalFoodBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentCapitalFoodBonus(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCurrentOtherCityFoodBonus(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentOtherCityFoodBonus(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCurrentSpawnEstimate(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentSpawnEstimate(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCurrentScienceFriendshipBonusTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMinorCivAI()->GetCurrentScienceFriendshipBonusTimes100(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
//void DoMinorLiberationByMajor(PlayerTypes eLiberator, TeamTypes eConquerorTeam);
int CvLuaPlayer::lDoMinorLiberationByMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eLiberator = (PlayerTypes) lua_tointeger(L, 2);
	TeamTypes eConquerorTeam = (TeamTypes) lua_tointeger(L, 3);

	pkPlayer->GetMinorCivAI()->DoLiberationByMajor(eLiberator, eConquerorTeam);
	return 1;
}
//------------------------------------------------------------------------------
//bool IsProtectedByMajor(PlayerTypes eMajor);
int CvLuaPlayer::lIsProtectedByMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsProtectedByMajor(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMajorProtect(PlayerTypes eMajor);
int CvLuaPlayer::lCanMajorProtect(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->CanMajorProtect(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMajorStartProtection(PlayerTypes eMajor);
int CvLuaPlayer::lCanMajorStartProtection(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->CanMajorStartProtection(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMajorWithdrawProtection(PlayerTypes eMajor);
int CvLuaPlayer::lCanMajorWithdrawProtection(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->CanMajorWithdrawProtection(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool IsEconomicAidFromMajor(PlayerTypes eMajor);
int CvLuaPlayer::lIsEconomicAidFromMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsEconomicAidFromMajor(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMajorStartEconomicAid(PlayerTypes eMajor);
int CvLuaPlayer::lCanMajorStartEconomicAid(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->CanMajorStartEconomicAid(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMajorWithdrawEconomicAid(PlayerTypes eMajor);
int CvLuaPlayer::lCanMajorWithdrawEconomicAid(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->CanMajorWithdrawEconomicAid(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool IsEconomicAidOpenThisRound();
int CvLuaPlayer::lIsEconomicAidOpenThisRound(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsEconomicAidOpenThisRound();
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool IsEconomicAidAutoRenew(PlayerTypes eMajor);
int CvLuaPlayer::lIsEconomicAidAutoRenew(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int eMajor = lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsEconomicAidAutoRenew((PlayerTypes)eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//void SetEconomicAidAutoRenew(PlayerTypes eMajor, bool bRenew);
int CvLuaPlayer::lSetEconomicAidAutoRenew(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int eMajor = lua_tointeger(L, 2);
	const bool bRenew = lua_toboolean(L, 3);

	pkPlayer->GetMinorCivAI()->SetEconomicAidAutoRenew((PlayerTypes)eMajor, bRenew);
	return 0;
}
//------------------------------------------------------------------------------
//int TryBuyFoodFromVenice(int iFood, int iGold);  (Super Power V11)
// Broadcast from the City-State Diplo popup so the authoritative per-player cooldown,
// gold deduction and food gain run in lock-step on every client in multiplayer.
int CvLuaPlayer::lTryBuyFoodFromVenice(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iFood = lua_tointeger(L, 2);
	const int iGold = lua_tointeger(L, 3);

	const int iResult = pkPlayer->TryBuyFoodFromVenice(iFood, iGold);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetLastVeniceBuyFoodTurn() const;  (Super Power V11)
int CvLuaPlayer::lGetLastVeniceBuyFoodTurn(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetLastVeniceBuyFoodTurn());
	return 1;
}
//------------------------------------------------------------------------------
//int GetEconomicAidPoints(PlayerTypes eMajor);
int CvLuaPlayer::lGetEconomicAidPoints(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int eMajor = lua_tointeger(L, 2);

	const int iPoints = pkPlayer->GetMinorCivAI()->GetEconomicAidPoints((PlayerTypes)eMajor);
	lua_pushinteger(L, iPoints);
	return 1;
}
//------------------------------------------------------------------------------
//void ChangeEconomicAidPoints(PlayerTypes eMajor, int iDelta);
int CvLuaPlayer::lChangeEconomicAidPoints(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int eMajor = lua_tointeger(L, 2);
	const int iDelta = lua_tointeger(L, 3);

	pkPlayer->GetMinorCivAI()->ChangeEconomicAidPoints((PlayerTypes)eMajor, iDelta);
	return 0;
}
//------------------------------------------------------------------------------
//int GetAidPointCostDenounce();
int CvLuaPlayer::lGetAidPointCostDenounce(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetAidPointCostDenounce());
	return 1;
}
//------------------------------------------------------------------------------
//int GetAidPointCostPermanentVote();
int CvLuaPlayer::lGetAidPointCostPermanentVote(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetAidPointCostPermanentVote());
	return 1;
}
//------------------------------------------------------------------------------
//int GetAidPointCost(AidPointActionTypes eAction);
int CvLuaPlayer::lGetAidPointCost(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iAction = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetAidPointCost((AidPointActionTypes)iAction));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPendingGiftUnit(PlayerTypes eMajor);
// Economic Aid point spending (Super Power V11): the unit this city-state will gift to eMajor (NO_UNIT = none)
int CvLuaPlayer::lGetPendingGiftUnit(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int eMajor = lua_tointeger(L, 2);

	const int eUnit = pkPlayer->GetMinorCivAI()->GetPendingGiftUnit((PlayerTypes)eMajor);
	lua_pushinteger(L, eUnit);
	return 1;
}
//------------------------------------------------------------------------------
//int GetNextGreatPersonChoice();
// Economic Aid point spending (Super Power V11): preselected patronage gift Great Person (NO_UNIT = random)
int CvLuaPlayer::lGetNextGreatPersonChoice(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_pushinteger(L, pkPlayer->GetNextGreatPersonChoice());
	return 1;
}
//------------------------------------------------------------------------------
//int GetTurnLastPledgedProtectionByMajor(PlayerTypes eMajor);
int CvLuaPlayer::lGetTurnLastPledgedProtectionByMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const int iValue = pkPlayer->GetMinorCivAI()->GetTurnLastPledgedProtectionByMajor(eMajor);
	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
//int GetTurnLastPledgeBrokenByMajor(PlayerTypes eMajor);
int CvLuaPlayer::lGetTurnLastPledgeBrokenByMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const int iValue = pkPlayer->GetMinorCivAI()->GetTurnLastPledgeBrokenByMajor(eMajor);
	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
//int GetMinorCivBullyGoldAmount(PlayerTypes eMajor);
int CvLuaPlayer::lGetMinorCivBullyGoldAmount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const int iValue = pkPlayer->GetMinorCivAI()->GetBullyGoldAmount(eMajor);
	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMajorBullyGold(PlayerTypes eMajor);
int CvLuaPlayer::lCanMajorBullyGold(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->CanMajorBullyGold(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool GetMajorBullyGoldDetails(PlayerTypes eMajor);
int CvLuaPlayer::lGetMajorBullyGoldDetails(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const CvString sResult = pkPlayer->GetMinorCivAI()->GetMajorBullyGoldDetails(eMajor);
	lua_pushstring(L, sResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMajorBullyUnit(PlayerTypes eMajor);
int CvLuaPlayer::lCanMajorBullyUnit(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->CanMajorBullyUnit(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool GetMajorBullyUnitDetails(PlayerTypes eMajor);
int CvLuaPlayer::lGetMajorBullyUnitDetails(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const CvString sResult = pkPlayer->GetMinorCivAI()->GetMajorBullyUnitDetails(eMajor);
	lua_pushstring(L, sResult);
	return 1;
}
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_EVENTS_QUESTS)
//------------------------------------------------------------------------------
//bool GetMajorBullyUnitDetails(PlayerTypes eMajor);
int CvLuaPlayer::lIsEverBulliedByMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes)lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsEverBulliedByMajor(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool GetMajorBullyUnitDetails(PlayerTypes eMajor);
int CvLuaPlayer::lIsRecentlyBulliedByMajor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes)lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->IsRecentlyBulliedByMajor(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
#endif
//------------------------------------------------------------------------------
//bool CanMajorBuyout(PlayerTypes eMajor);
int CvLuaPlayer::lCanMajorBuyout(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->CanMajorBuyout(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetBuyoutCost(PlayerTypes eMajor);
int CvLuaPlayer::lGetBuyoutCost(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const int iCost = pkPlayer->GetMinorCivAI()->GetBuyoutCost(eMajor);
	lua_pushinteger(L, iCost);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMajorGiftTileImprovement(PlayerTypes eMajor);
int CvLuaPlayer::lCanMajorGiftTileImprovement(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetMinorCivAI()->CanMajorGiftTileImprovement(eMajor);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool CanMajorGiftTileImprovementAtPlot(PlayerTypes eMajor, int iPlotX, int iPlotY);
int CvLuaPlayer::lCanMajorGiftTileImprovementAtPlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);
	const int iX = lua_tointeger(L, 3);
	const int iY = lua_tointeger(L, 4);

	const bool bResult = pkPlayer->GetMinorCivAI()->CanMajorGiftTileImprovementAtPlot(eMajor, iX, iY);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetGiftTileImprovementCost(PlayerTypes eMajor);
int CvLuaPlayer::lGetGiftTileImprovementCost(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);

	const int iCost = pkPlayer->GetMinorCivAI()->GetGiftTileImprovementCost(eMajor);
	lua_pushinteger(L, iCost);
	return 1;
}
//------------------------------------------------------------------------------
//bool AddMinorCivQuestIfAble(PlayerTypes eMajor, QuestTypes eQuest);
int CvLuaPlayer::lAddMinorCivQuestIfAble(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);
	QuestTypes eQuest = (QuestTypes) lua_tointeger(L, 3);

	const bool bResult = pkPlayer->GetMinorCivAI()->AddQuestIfAble(eMajor, eQuest);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetFriendshipFromUnitGift(PlayerTypes eMajor, bool bGreatPerson, bool bDistanceGift);
int CvLuaPlayer::lGetFriendshipFromUnitGift(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMajor = (PlayerTypes) lua_tointeger(L, 2);
	bool bGreatPerson = lua_toboolean(L, 3);
	bool bDistanceGift = lua_toboolean(L, 4);

	const int iResult = pkPlayer->GetMinorCivAI()->GetFriendshipFromUnitGift(eMajor, bGreatPerson, bDistanceGift);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//bool isAlive();
int CvLuaPlayer::lIsAlive(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isAlive);
}
//------------------------------------------------------------------------------
//bool isEverAlive();
int CvLuaPlayer::lIsEverAlive(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isEverAlive);
}
//------------------------------------------------------------------------------
//bool isExtendedGame();
int CvLuaPlayer::lIsExtendedGame(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isExtendedGame);
}
//------------------------------------------------------------------------------
//bool isFoundedFirstCity();
int CvLuaPlayer::lIsFoundedFirstCity(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isFoundedFirstCity);
}

//------------------------------------------------------------------------------
//EndTurnBlockingType GetEndTurnBlockingType()
int CvLuaPlayer::lGetEndTurnBlockingType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetEndTurnBlockingType);
}
//------------------------------------------------------------------------------
//EndTurnBlockingType GetEndTurnBlockingNotificationIndex()
int CvLuaPlayer::lGetEndTurnBlockingNotificationIndex(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetEndTurnBlockingNotificationIndex);
}

//------------------------------------------------------------------------------
//bool isStrike();
int CvLuaPlayer::lIsStrike(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isStrike);
}
//------------------------------------------------------------------------------
//int getID();
int CvLuaPlayer::lGetID(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetID);
}
//------------------------------------------------------------------------------
//int HandicapTypes getHandicapType();
int CvLuaPlayer::lGetHandicapType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getHandicapType);
}
//------------------------------------------------------------------------------
//int CivilizationTypes getCivilizationType();
int CvLuaPlayer::lGetCivilizationType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getCivilizationType);
}
//------------------------------------------------------------------------------
//LeaderHeadTypes  getLeaderType();
int CvLuaPlayer::lGetLeaderType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getLeaderType);
}
#if defined(MOD_API_EXTENSIONS) && defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
//void  setLeaderType(LeaderHeadTypes eNewleader);
int CvLuaPlayer::lSetLeaderType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::setLeaderType);
}
#endif
//------------------------------------------------------------------------------
//LeaderHeadTypes  getPersonalityType()
int CvLuaPlayer::lGetPersonalityType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getPersonalityType);
}
//------------------------------------------------------------------------------
//void setPersonalityType(LeaderHeadTypes  eNewValue);
int CvLuaPlayer::lSetPersonalityType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::setPersonalityType);
}
//------------------------------------------------------------------------------
//ErasTypes  GetCurrentEra();
int CvLuaPlayer::lGetCurrentEra(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCurrentEra);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivAlliesThreshold(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetMinorCivAlliesThreshold);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDiplomaticPrestige(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetDiplomaticPrestige);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetExtraDiplomaticPrestige(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetExtraDiplomaticPrestige);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumCityStateAllies(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetNumCityStateAllies);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDiplomaticOverextensionCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetDiplomaticOverextensionCount);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDiplomaticOverextensionDecayPenalty(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetDiplomaticOverextensionDecayPenalty);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDiplomaticOverextensionRisePenalty(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetDiplomaticOverextensionRisePenalty);
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDiplomaticOverextensionUnhappinessPercent(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetDiplomaticOverextensionUnhappinessPercent);
}
//------------------------------------------------------------------------------
//int getTeam();
int CvLuaPlayer::lGetTeam(lua_State* L)
{
	return CvLuaMethodWrapper<CvLuaPlayer, CvPlayerAI>::BasicLuaMethod<TeamTypes>(L, &CvPlayerAI::getTeam);
}
//------------------------------------------------------------------------------
//ColorTypes GetPlayerColor();
int CvLuaPlayer::lGetPlayerColor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerColorTypes eColor = CvPreGame::playerColor(pkPlayer->GetID());
	lua_pushinteger(L, eColor);
	return 1;
}
//------------------------------------------------------------------------------
//primaryColor, secondaryColor  getPlayerColors();
int CvLuaPlayer::lGetPlayerColors(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerColorTypes eColor = CvPreGame::playerColor(pkPlayer->GetID());

	CvPlayerColorInfo* pkPlayerColor = GC.GetPlayerColorInfo(eColor);

	if(pkPlayerColor == NULL)
	{
		luaL_error(L, "Could not find player color at row %d", eColor);
		return 0;
	}

	const ColorTypes ePrimaryColor	 = (ColorTypes)pkPlayerColor->GetColorTypePrimary();
	const ColorTypes eSecondaryColor = (ColorTypes)pkPlayerColor->GetColorTypeSecondary();

	CvColorInfo* pkPrimaryColor = GC.GetColorInfo(ePrimaryColor);
	if(pkPrimaryColor == NULL)
	{
		luaL_error(L, "Could not find primary color at row %d", ePrimaryColor);
		return 0;
	}
	const CvColorA& kPrimaryColor = pkPrimaryColor->GetColor();

	CvColorInfo* pkSecondaryColor = GC.GetColorInfo(eSecondaryColor);
	if(pkSecondaryColor == NULL)
	{
		luaL_error(L, "Could not find secondary color at row %d", eSecondaryColor);
		return 0;
	}
	const CvColorA& kSecondaryColor = pkSecondaryColor->GetColor();

	//Now export colors
	lua_createtable(L, 0, 4);
	lua_pushnumber(L, kPrimaryColor.r);
	lua_setfield(L, -2, "x");
	lua_pushnumber(L, kPrimaryColor.g);
	lua_setfield(L, -2, "y");
	lua_pushnumber(L, kPrimaryColor.b);
	lua_setfield(L, -2, "z");
	lua_pushnumber(L, kPrimaryColor.a);
	lua_setfield(L, -2, "w");

	lua_createtable(L, 0, 4);
	lua_pushnumber(L, kSecondaryColor.r);
	lua_setfield(L, -2, "x");
	lua_pushnumber(L, kSecondaryColor.g);
	lua_setfield(L, -2, "y");
	lua_pushnumber(L, kSecondaryColor.b);
	lua_setfield(L, -2, "z");
	lua_pushnumber(L, kSecondaryColor.a);
	lua_setfield(L, -2, "w");

	return 2;
}
//------------------------------------------------------------------------------
//int getSeaPlotYield(YieldTypes eIndex);
int CvLuaPlayer::lGetSeaPlotYield(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getSeaPlotYield);
}
//------------------------------------------------------------------------------
//int getYieldRateModifier(YieldTypes eIndex);
int CvLuaPlayer::lGetCityLoveKingDayYieldMod(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getCityLoveKingDayYieldMod);
}
//------------------------------------------------------------------------------
//int getYieldRateModifier(YieldTypes eIndex);
int CvLuaPlayer::lGetYieldRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getYieldRateModifier);
}
//------------------------------------------------------------------------------
//int getCapitalYieldRateModifier(YieldTypes eIndex);
int CvLuaPlayer::lGetCapitalYieldRateModifier(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getCapitalYieldRateModifier);
}
//------------------------------------------------------------------------------
//int getExtraYieldThreshold(YieldTypes eIndex);
int CvLuaPlayer::lGetExtraYieldThreshold(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getExtraYieldThreshold);
}
//------------------------------------------------------------------------------
//int getScience();
int CvLuaPlayer::lGetScience(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScience);
}
//------------------------------------------------------------------------------
//int GetScienceTimes100();
int CvLuaPlayer::lGetScienceTimes100(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScienceTimes100);
}
//int GetScienceFromCitiesTimes100();
int CvLuaPlayer::lGetScienceFromCitiesTimes100(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScienceFromCitiesTimes100);
}
//int GetScienceFromOtherPlayersTimes100();
int CvLuaPlayer::lGetScienceFromOtherPlayersTimes100(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScienceFromOtherPlayersTimes100);
}
//int GetScienceFromHappinessTimes100();
int CvLuaPlayer::lGetScienceFromHappinessTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetScienceFromHappinessTimes100(pkPlayer->GetScienceFromCitiesTimes100(false));
	lua_pushinteger(L, iResult);
	return 1;
}
//int GetScienceFromResearchAgreementsTimes100();
int CvLuaPlayer::lGetScienceFromResearchAgreementsTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetScienceFromResearchAgreementsTimes100(pkPlayer->GetScienceFromCitiesTimes100(false));
	lua_pushinteger(L, iResult);
	return 1;
}
//int GetScienceFromBudgetDeficitTimes100();
int CvLuaPlayer::lGetScienceFromBudgetDeficitTimes100(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetScienceFromBudgetDeficitTimes100);
}
//int GetScienceFromReligion();
int CvLuaPlayer::lGetScienceFromReligion(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iResult = pkPlayer->GetYieldPerTurnFromReligion(YIELD_SCIENCE);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetAllTradeValueTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const YieldTypes eIndex = (YieldTypes)lua_tointeger(L, 2);
	const int iResult = pkPlayer->GetTrade()->GetAllTradeValueTimes100(eIndex);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int GetProximityToPlayer(PlayerTypes  eIndex);
int CvLuaPlayer::lGetProximityToPlayer(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetProximityToPlayer);
}
//------------------------------------------------------------------------------
//void DoUpdateProximityToPlayer(PlayerTypes  eIndex);
int CvLuaPlayer::lDoUpdateProximityToPlayer(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::DoUpdateProximityToPlayer);
}
//------------------------------------------------------------------------------
//int GetIncomingUnitType(PlayerTypes eFromPlayer);
int CvLuaPlayer::lGetIncomingUnitType(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetIncomingUnitType);
}
//------------------------------------------------------------------------------
//int GetIncomingUnitCountdown(PlayerTypes eFromPlayer);
int CvLuaPlayer::lGetIncomingUnitCountdown(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayer::GetIncomingUnitCountdown);
}
//------------------------------------------------------------------------------
//bool isOption(PlayerOptionTypes  eIndex);
int CvLuaPlayer::lIsOption(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isOption);
}
//------------------------------------------------------------------------------
//void setOption(PlayerOptionTypes  eIndex, bool bNewValue);
int CvLuaPlayer::lSetOption(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::setOption);
}
//------------------------------------------------------------------------------
//bool isPlayable();
int CvLuaPlayer::lIsPlayable(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isPlayable);
}
//------------------------------------------------------------------------------
//void setPlayable(bool bNewValue);
int CvLuaPlayer::lSetPlayable(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::setPlayable);
}
//------------------------------------------------------------------------------
//int getNumResourceUsed(ResourceTypes  iIndex);
int CvLuaPlayer::lGetNumResourceUsed(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNumResourceUsed);
}
//------------------------------------------------------------------------------
//int getNumResourceTotal(ResourceTypes  iIndex, bool bIncludeImport);
int CvLuaPlayer::lGetNumResourceTotal(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNumResourceTotal);
}
//------------------------------------------------------------------------------
//void changeNumResourceTotal(ResourceTypes  iIndex, int iChange);
int CvLuaPlayer::lChangeNumResourceTotal(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::changeNumResourceTotal);
}

//------------------------------------------------------------------------------
//int getNumResourceAvailable(ResourceTypes  iIndex, bool bIncludeImport);
int CvLuaPlayer::lGetNumResourceAvailable(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNumResourceAvailable);
}

//------------------------------------------------------------------------------
//int getResourceExport(ResourceTypes  iIndex);
int CvLuaPlayer::lGetResourceExport(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getResourceExport);
}
//------------------------------------------------------------------------------
//int getResourceImport(ResourceTypes  iIndex);
int CvLuaPlayer::lGetResourceImport(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getResourceImport);
}
//------------------------------------------------------------------------------
//int getResourceFromMinors(ResourceTypes  iIndex);
int CvLuaPlayer::lGetResourceFromMinors(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getResourceFromMinors);
}

//------------------------------------------------------------------------------
//int getImprovementCount(ImprovementTypes  iIndex);
int CvLuaPlayer::lGetImprovementCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getImprovementCount);
}

//------------------------------------------------------------------------------
//bool isBuildingFree(BuildingTypes  iIndex);
int CvLuaPlayer::lIsBuildingFree(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isBuildingFree);
}
//------------------------------------------------------------------------------
//int getUnitClassCount(UnitClassTypes  eIndex);
int CvLuaPlayer::lGetUnitClassCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getUnitClassCount);
}
//------------------------------------------------------------------------------
//int getUnitCountFromHasPromotion(UnitClassTypes eIndex);
int CvLuaPlayer::lGetUnitCountFromHasPromotion(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getUnitCountFromHasPromotion);
}
//------------------------------------------------------------------------------
//bool isUnitClassMaxedOut(UnitClassTypes  eIndex, int iExtra);
int CvLuaPlayer::lIsUnitClassMaxedOut(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isUnitClassMaxedOut);
}
//------------------------------------------------------------------------------
//int getUnitClassMaking(UnitClassTypes  eIndex);
int CvLuaPlayer::lGetUnitClassMaking(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getUnitClassMaking);
}
//------------------------------------------------------------------------------
//int getUnitClassCountPlusMaking(UnitClassTypes  eIndex);
int CvLuaPlayer::lGetUnitClassCountPlusMaking(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getUnitClassCountPlusMaking);
}
//------------------------------------------------------------------------------
//int getBuildingClassCount(BuildingClassTypes  iIndex);
int CvLuaPlayer::lGetBuildingClassCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getBuildingClassCount);
}
//------------------------------------------------------------------------------
//bool isBuildingClassMaxedOut(BuildingClassTypes  iIndex, int iExtra);
int CvLuaPlayer::lIsBuildingClassMaxedOut(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isBuildingClassMaxedOut);
}
//------------------------------------------------------------------------------
//int getBuildingClassMaking(BuildingClassTypes  iIndex);
int CvLuaPlayer::lGetBuildingClassMaking(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getBuildingClassMaking);
}
//------------------------------------------------------------------------------
//int getBuildingClassCountPlusMaking(BuildingClassTypes  iIndex);
int CvLuaPlayer::lGetBuildingClassCountPlusMaking(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getBuildingClassCountPlusMaking);
}
//------------------------------------------------------------------------------
//int getHurryCount(HurryTypes  eIndex);
int CvLuaPlayer::lGetHurryCount(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getHurryCount);
}
//------------------------------------------------------------------------------
//bool IsHasAccessToHurry(HurryTypes  eIndex);
int CvLuaPlayer::lIsHasAccessToHurry(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::IsHasAccessToHurry);
}
//------------------------------------------------------------------------------
//bool IsCanHurry(HurryTypes  eIndex);
int CvLuaPlayer::lIsCanHurry(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::IsCanHurry);
}
//------------------------------------------------------------------------------
//int GetHurryGoldCost(HurryTypes  eIndex);
int CvLuaPlayer::lGetHurryGoldCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetHurryGoldCost);
}

//------------------------------------------------------------------------------
//bool isResearchingTech(TechTypes  iIndex);
int CvLuaPlayer::lIsResearchingTech(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const TechTypes iIndex = (TechTypes)lua_tointeger(L, 2);

	const bool bResult = pkPlayer->GetPlayerTechs()->IsResearchingTech(iIndex);
	lua_pushboolean(L, bResult);
	return 1;
}
//------------------------------------------------------------------------------
//void setResearchingTech(TechTypes eIndex, bool bNewValue);
int CvLuaPlayer::lSetResearchingTech(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::setResearchingTech);
}

//------------------------------------------------------------------------------
//int getCombatExperience();
int CvLuaPlayer::lGetCombatExperience(lua_State* L)
{
#if defined(MOD_UNITS_XP_TIMES_100)
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_pushinteger(L, pkPlayer->getCombatExperienceTimes100() / 100);
	return 1;
#else
	return BasicLuaMethod(L, &CvPlayerAI::getCombatExperience);
#endif
}
//------------------------------------------------------------------------------
//void changeCombatExperience(int iChange);
int CvLuaPlayer::lChangeCombatExperience(lua_State* L)
{
#if defined(MOD_UNITS_XP_TIMES_100)
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iExperience = lua_tointeger(L, 2);

	pkPlayer->changeCombatExperienceTimes100(iExperience * 100);
	return 0;
#else
	return BasicLuaMethod(L, &CvPlayerAI::changeCombatExperience);
#endif
}
//------------------------------------------------------------------------------
//void setCombatExperience(int iExperience);
int CvLuaPlayer::lSetCombatExperience(lua_State* L)
{
#if defined(MOD_UNITS_XP_TIMES_100)
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iExperience = lua_tointeger(L, 2);

	pkPlayer->setCombatExperienceTimes100(iExperience * 100);
	return 0;
#else
	return BasicLuaMethod(L, &CvPlayerAI::setCombatExperience);
#endif
}
//------------------------------------------------------------------------------
//int getLifetimeCombatExperience();
int CvLuaPlayer::lGetLifetimeCombatExperience(lua_State* L)
{
#if defined(MOD_UNITS_XP_TIMES_100)
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_pushinteger(L, pkPlayer->getLifetimeCombatExperienceTimes100() / 100);
	return 1;
#else
	return BasicLuaMethod(L, &CvPlayerAI::getLifetimeCombatExperience);
#endif
}
//------------------------------------------------------------------------------
//int getNavalCombatExperience();
int CvLuaPlayer::lGetNavalCombatExperience(lua_State* L)
{
#if defined(MOD_UNITS_XP_TIMES_100)
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_pushinteger(L, pkPlayer->getNavalCombatExperienceTimes100() / 100);
	return 1;
#else
	return BasicLuaMethod(L, &CvPlayerAI::getNavalCombatExperience);
#endif
}
//------------------------------------------------------------------------------
//void changeNavalCombatExperience(int iChange);
int CvLuaPlayer::lChangeNavalCombatExperience(lua_State* L)
{
#if defined(MOD_UNITS_XP_TIMES_100)
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iExperience = lua_tointeger(L, 2);

	pkPlayer->changeNavalCombatExperienceTimes100(iExperience * 100);
	return 0;
#else
	return BasicLuaMethod(L, &CvPlayerAI::changeNavalCombatExperience);
#endif
}
//------------------------------------------------------------------------------
//void setCombatExperience(int iExperience);
int CvLuaPlayer::lSetNavalCombatExperience(lua_State* L)
{
#if defined(MOD_UNITS_XP_TIMES_100)
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iExperience = lua_tointeger(L, 2);

	pkPlayer->setNavalCombatExperienceTimes100(iExperience * 100);
	return 0;
#else
	return BasicLuaMethod(L, &CvPlayerAI::setNavalCombatExperience);
#endif
}
//------------------------------------------------------------------------------
//int getSpecialistExtraYield(SpecialistTypes  eIndex1, YieldTypes  eIndex2);
int CvLuaPlayer::lGetSpecialistExtraYield(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const SpecialistTypes eIndex1 = (SpecialistTypes)lua_tointeger(L, 2);
	const YieldTypes eIndex2 = (YieldTypes)lua_tointeger(L, 3);

	const int iResult = pkPlayer->getSpecialistExtraYield(eIndex1, eIndex2) +
	                    pkPlayer->GetPlayerTraits()->GetSpecialistYieldChange(eIndex1, eIndex2);
	lua_pushinteger(L, iResult);
	return 1;
}
//------------------------------------------------------------------------------
//int findPathLength(TechTypes  eTech, bool bCost);
int CvLuaPlayer::lFindPathLength(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::findPathLength);
}
//------------------------------------------------------------------------------
//int getQueuePosition( TechTypes  eTech );
int CvLuaPlayer::lGetQueuePosition(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getQueuePosition);
}
//------------------------------------------------------------------------------
//void clearResearchQueue();
int CvLuaPlayer::lClearResearchQueue(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::clearResearchQueue);
}
//------------------------------------------------------------------------------
//bool pushResearch(TechTypes  iIndex, bool bClear);
int CvLuaPlayer::lPushResearch(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::pushResearch);
}
//------------------------------------------------------------------------------
//void popResearch(TechTypes  eTech);
int CvLuaPlayer::lPopResearch(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::popResearch);
}
//------------------------------------------------------------------------------
//int getLengthResearchQueue();
int CvLuaPlayer::lGetLengthResearchQueue(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getLengthResearchQueue);
}
//------------------------------------------------------------------------------
//void addCityName(string szName);
int CvLuaPlayer::lAddCityName(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		CvString cityName = lua_tostring(L, 2);
		pkPlayer->addCityName(cityName);
	}

	return 0;
}
//------------------------------------------------------------------------------
//int getNumCityNames();
int CvLuaPlayer::lGetNumCityNames(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNumCityNames);
}
//------------------------------------------------------------------------------
//string getCityName(int iIndex);
int CvLuaPlayer::lGetCityName(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		const int index = luaL_checkint(L, 2);
		CvString cityName = pkPlayer->getCityName(index);
		lua_pushstring(L, cityName.c_str());
		return 1;
	}

	return 0;
}
//------------------------------------------------------------------------------
// Aux Method used by lCities.
int CvLuaPlayer::lCitiesAux(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pkCity = NULL;

	int i = -1;
	lua_pushvalue(L, lua_upvalueindex(1));
	int t = lua_gettop(L);

	lua_rawgeti(L, t, 1);
	if(!lua_isnil(L, -1))
	{
		i = lua_tointeger(L, -1);
	}
	lua_pop(L, 1);

	pkCity = (i == -1)? pkPlayer->firstCity(&i) : pkPlayer->nextCity(&i);

	lua_pushinteger(L, i);
	lua_rawseti(L, t, 1);

	if(pkCity)
	{
		CvLuaCity::Push(L, pkCity);
		return 1;
	}

	return 0;
}
//------------------------------------------------------------------------------
// Method for iterating through cities (behaves like pairs)
int CvLuaPlayer::lCities(lua_State* L)
{
	lua_createtable(L, 1, 0);
	lua_pushcclosure(L, lCitiesAux, 1);		/* generator, */
	lua_pushvalue(L, 1);					/* state (self) */
	return 2;
}
//------------------------------------------------------------------------------
//int getNumCities();
int CvLuaPlayer::lGetNumCities(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNumCities);
}

#if defined(MOD_ROG_CORE)
int CvLuaPlayer::lGetNumOriginalCapital(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::CountAllOriginalCapitalCity);
}
#endif

#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
//int getNumCities();
int CvLuaPlayer::lGetNumPuppetCities(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumPuppetCities);
}
#endif
//------------------------------------------------------------------------------
//CyCity* getCity(int iID);
int CvLuaPlayer::lGetCityByID(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int id = lua_tointeger(L, 2);

	CvCity* pkCity = pkPlayer->getCity(id);
	CvLuaCity::Push(L, pkCity);
	return 1;
}
//------------------------------------------------------------------------------
// Aux Method used by lUnits.
int CvLuaPlayer::lUnitsAux(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvUnit* pkUnit = NULL;

	lua_pushvalue(L, lua_upvalueindex(1));
	int t = lua_gettop(L);

	lua_rawgeti(L, t, 1);
	int i = -1;
	if(!lua_isnil(L, -1))
	{
		i = lua_tointeger(L, -1);
	}
	lua_pop(L, 1);

	pkUnit = (i == -1)? pkPlayer->firstUnit(&i) : pkPlayer->nextUnit(&i);

	lua_pushinteger(L, i);
	lua_rawseti(L, t, 1);

	if(pkUnit)
	{
		CvLuaUnit::Push(L, pkUnit);
		return 1;
	}

	return 0;
}
//------------------------------------------------------------------------------
// Method for iterating through units (behaves like pairs)
int CvLuaPlayer::lUnits(lua_State* L)
{
	lua_createtable(L, 1, 0);
	lua_pushcclosure(L, lUnitsAux, 1);		/* generator, */
	lua_pushvalue(L, 1);					/* state (self)*/
	return 2;
}
//------------------------------------------------------------------------------
// Method for iterating through units have given Promotion (behaves like pairs)
int CvLuaPlayer::lGetUnitsListFromHasPromotion(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PromotionTypes ePromotion = (PromotionTypes)lua_tointeger(L, 2);

	lua_createtable(L, 0, 0);
	const int t = lua_gettop(L);
	int idx = 1;

	std::vector<const CvUnit*> unitsListFromHasPromotion;
	pkPlayer->getUnitsListFromHasPromotion(ePromotion, unitsListFromHasPromotion);

	for(std::vector<const CvUnit*>::iterator it = unitsListFromHasPromotion.begin();
	        it!= unitsListFromHasPromotion.end(); ++it)
	{
		CvLuaUnit::Push(L, const_cast<CvUnit*>(*it));
		lua_rawseti(L, t, idx++);
	}
	return 1;
}
//------------------------------------------------------------------------------
//CvUnit GetUnitByID();
int CvLuaPlayer::lGetUnitByID(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int id = lua_tointeger(L, 2);

	CvLuaUnit::Push(L, pkPlayer->getUnit(id));
	return 1;
}
//------------------------------------------------------------------------------
//int getNumUnits();
int CvLuaPlayer::lGetNumUnits(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getNumUnits);
}
//------------------------------------------------------------------------------
//void AI_updateFoundValues(bool bStartingLoc);
int CvLuaPlayer::lAI_updateFoundValues(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::AI_updateFoundValues);
}
//------------------------------------------------------------------------------
//int AI_foundValue(int iX, int iY, int iMinUnitRange/* = -1*/, bool bStartingLoc/* = false*/);
int CvLuaPlayer::lAI_foundValue(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::AI_foundValue);
}

//------------------------------------------------------------------------------
//int getScoreHistory(int iTurn) const;
int CvLuaPlayer::lGetScoreHistory(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	unsigned int uiTurn = (unsigned int)luaL_checkint(L, 2);
	unsigned int uiDataSet = pkPlayer->getReplayDataSetIndex("REPLAYDATASET_SCORE");
	lua_pushinteger(L, pkPlayer->getReplayDataValue(uiDataSet, uiTurn));
	return 1;
}
//------------------------------------------------------------------------------
//int getEconomyHistory(int iTurn) const;
int CvLuaPlayer::lGetEconomyHistory(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	unsigned int uiTurn = (unsigned int)luaL_checkint(L, 2);
	unsigned int uiDataSet = pkPlayer->getReplayDataSetIndex("REPLAYDATASET_ECONOMY");
	lua_pushinteger(L, pkPlayer->getReplayDataValue(uiDataSet, uiTurn));
	return 1;
}
//------------------------------------------------------------------------------
//int getIndustryHistory(int iTurn) const;
int CvLuaPlayer::lGetIndustryHistory(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	unsigned int uiTurn = (unsigned int)luaL_checkint(L, 2);
	unsigned int uiDataSet = pkPlayer->getReplayDataSetIndex("REPLAYDATASET_AGRICULTURE");
	lua_pushinteger(L, pkPlayer->getReplayDataValue(uiDataSet, uiTurn));
	return 1;
}
//------------------------------------------------------------------------------
//int getAgricultureHistory(int iTurn) const;
int CvLuaPlayer::lGetAgricultureHistory(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	unsigned int uiTurn = (unsigned int)luaL_checkint(L, 2);
	unsigned int uiDataSet = pkPlayer->getReplayDataSetIndex("REPLAYDATASET_AGRICULTURE");
	lua_pushinteger(L, pkPlayer->getReplayDataValue(uiDataSet, uiTurn));
	return 1;
}
//------------------------------------------------------------------------------
//int getPowerHistory(int iTurn) const;
int CvLuaPlayer::lGetPowerHistory(lua_State* /*L*/)
{
	return 0;
}
//------------------------------------------------------------------------------
//table[dataSetName][turn] GetReplayData(nil)
int CvLuaPlayer::lGetReplayData(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const unsigned int numDataSets = pkPlayer->getNumReplayDataSets();

	lua_createtable(L, 0, numDataSets);
	for(unsigned int uiDataSet = 0; uiDataSet < numDataSets; ++uiDataSet)
	{
		lua_pushstring(L, pkPlayer->getReplayDataSetName(uiDataSet));

		CvPlayer::TurnData data = pkPlayer->getReplayDataHistory(uiDataSet);

		lua_createtable(L, data.size() - 1, 1);

		for(CvPlayer::TurnData::const_iterator it = data.begin(); it != data.end(); ++it)
		{
			lua_pushinteger(L, (*it).second);
			lua_rawseti(L, -2, (*it).first);
		}

		lua_rawset(L, -3);
	}

	return 1;
}
//------------------------------------------------------------------------------
//void SetReplayDataValue(string DataSetName, int turn, int Value)
int CvLuaPlayer::lSetReplayDataValue(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szDataSet = luaL_checkstring(L, 2);
	int iTurn = luaL_checkint(L, 3);
	int iValue = luaL_checkint(L, 4);

	unsigned int uiDataSet = pkPlayer->getReplayDataSetIndex(szDataSet);
	pkPlayer->setReplayDataValue(uiDataSet, iTurn, iValue);

	return 0;
}
//------------------------------------------------------------------------------
//string getScriptData() const;
int CvLuaPlayer::lGetScriptData(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getScriptData().c_str());
	return 1;
}
//------------------------------------------------------------------------------
//void setScriptData(string szNewValue);
int CvLuaPlayer::lSetScriptData(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* strScriptData = lua_tostring(L, 2);

	pkPlayer->setScriptData(strScriptData);
	return 0;
}
//------------------------------------------------------------------------------
//int GetNumPlots();
int CvLuaPlayer::lGetNumPlots(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumPlots);
}
//------------------------------------------------------------------------------
//int GetNumPlotsBought();
int CvLuaPlayer::lGetNumPlotsBought(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetNumPlotsBought);
}
//------------------------------------------------------------------------------
//void SetNumPlotsBought(int iValue);
int CvLuaPlayer::lSetNumPlotsBought(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::SetNumPlotsBought);
}
//------------------------------------------------------------------------------
//void ChangeNumPlotsBought(int iChange);
int CvLuaPlayer::lChangeNumPlotsBought(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeNumPlotsBought);
}
//------------------------------------------------------------------------------
//int GetBuyPlotCost();
int CvLuaPlayer::lGetBuyPlotCost(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetBuyPlotCost);
}
//------------------------------------------------------------------------------
// int GetPlotDanger();
int CvLuaPlayer::lGetPlotDanger(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pkPlot = CvLuaPlot::GetInstance(L, 2);

	lua_pushinteger(L, pkPlayer->GetPlotDanger(*pkPlot));
	return 1;
}
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_GLOBAL_CITY_WORKING)
//------------------------------------------------------------------------------
//int getBuyPlotDistance();
int CvLuaPlayer::lGetBuyPlotDistance(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getBuyPlotDistance);
}
//------------------------------------------------------------------------------
//int getWorkPlotDistance();
int CvLuaPlayer::lGetWorkPlotDistance(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::getWorkPlotDistance);
}
#endif
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_TRAITS_CITY_WORKING) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_BUILDINGS_CITY_WORKING) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_POLICIES_CITY_WORKING) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_TECHS_CITY_WORKING)
//------------------------------------------------------------------------------
//int getCityWorkingChange();
int CvLuaPlayer::lGetCityWorkingChange(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCityWorkingChange);
}
//------------------------------------------------------------------------------
//void changeCityWorkingChange(int iChange);
int CvLuaPlayer::lChangeCityWorkingChange(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeCityWorkingChange);
}
#endif
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_TRAITS_CITY_AUTOMATON_WORKERS) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_BUILDINGS_CITY_AUTOMATON_WORKERS) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_POLICIES_CITY_AUTOMATON_WORKERS) || defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_TECHS_CITY_AUTOMATON_WORKERS)
//------------------------------------------------------------------------------
//int getCityAutomatonWorkersChange();
int CvLuaPlayer::lGetCityAutomatonWorkersChange(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::GetCityAutomatonWorkersChange);
}
//------------------------------------------------------------------------------
//void changeCityAutomatonWorkersChange(int iChange);
int CvLuaPlayer::lChangeCityAutomatonWorkersChange(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::ChangeCityAutomatonWorkersChange);
}
#endif
//------------------------------------------------------------------------------
//void DoBeginDiploWithHuman();
int CvLuaPlayer::lDoBeginDiploWithHuman(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	pkPlayer->GetDiplomacyAI()->DoBeginDiploWithHuman();
	return 1;
}
//------------------------------------------------------------------------------
//void DoTradeScreenOpened();
int CvLuaPlayer::lDoTradeScreenOpened(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	pkPlayer->GetDealAI()->DoTradeScreenOpened();
	return 1;
}
//------------------------------------------------------------------------------
//void DoTradeScreenClosed();
int CvLuaPlayer::lDoTradeScreenClosed(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	bool bAIWasMakingOffer = lua_toboolean(L, 2);

	pkPlayer->GetDealAI()->DoTradeScreenClosed(bAIWasMakingOffer);
	return 1;
}
//------------------------------------------------------------------------------
//void GetApproachTowardsUsGuess(PlayerTypes ePlayer);
int CvLuaPlayer::lGetApproachTowardsUsGuess(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	lua_pushinteger(L, pkPlayer->GetDiplomacyAI()->GetApproachTowardsUsGuess(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMajorCivApproach(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);

	lua_pushinteger(L, pkPlayer->GetDiplomacyAI()->GetMajorCivApproach(ePlayer, /*bHideTrueFeelings*/ false));
	return 1;
}
//------------------------------------------------------------------------------
//void IsWillAcceptPeaceWithPlayer(PlayerTypes ePlayer);
int CvLuaPlayer::lIsWillAcceptPeaceWithPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, ePlayer, "IsWillAcceptPeaceWithPlayer"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bWantsPeace = pkPlayer->GetDiplomacyAI()->IsWantsPeaceWithPlayer(ePlayer);

	lua_pushboolean(L, bWantsPeace);
	return 1;
}
//------------------------------------------------------------------------------
//void IsProtectingMinor(PlayerTypes ePlayer);
int CvLuaPlayer::lIsProtectingMinor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eMinor = (PlayerTypes) lua_tointeger(L, 2);

	const bool bProtecting = GET_PLAYER(eMinor).GetMinorCivAI()->IsProtectedByMajor(pkPlayer->GetID());

	lua_pushboolean(L, bProtecting);
	return 1;
}
//------------------------------------------------------------------------------
//void IsDontSettleMessageTooSoon(PlayerTypes eWithPlayer);
int CvLuaPlayer::lIsDontSettleMessageTooSoon(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bTooSoon = pkPlayer->GetDiplomacyAI()->IsDontSettleMessageTooSoon(eWithPlayer);

	lua_pushboolean(L, bTooSoon);
	return 1;
}
//------------------------------------------------------------------------------
//void IsStopSpyingMessageTooSoon(PlayerTypes eWithPlayer);
int CvLuaPlayer::lIsStopSpyingMessageTooSoon(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bTooSoon = pkPlayer->GetDiplomacyAI()->IsStopSpyingMessageTooSoon(eWithPlayer);

	lua_pushboolean(L, bTooSoon);
	return 1;
}

//------------------------------------------------------------------------------
//void IsAskedToStopConverting(PlayerTypes eWithPlayer);
int CvLuaPlayer::lIsAskedToStopConverting(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eWithPlayer, "IsAskedToStopConverting"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bAsked = pkPlayer->GetDiplomacyAI()->IsPlayerAskedNotToConvert(eWithPlayer);

	lua_pushboolean(L, bAsked);
	return 1;
}

//------------------------------------------------------------------------------
//void IsAskedToStopDigging(PlayerTypes eWithPlayer);
int CvLuaPlayer::lIsAskedToStopDigging(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eWithPlayer, "IsAskedToStopDigging"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bAsked = pkPlayer->GetDiplomacyAI()->IsPlayerAskedNotToDig(eWithPlayer);

	lua_pushboolean(L, bAsked);
	return 1;
}

//------------------------------------------------------------------------------
//void IsDoFMessageTooSoon(PlayerTypes eWithPlayer);
int CvLuaPlayer::lIsDoFMessageTooSoon(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eWithPlayer, "IsDoFMessageTooSoon"))
	{
		lua_pushboolean(L, true);
		return 1;
	}

	const bool bTooSoon = pkPlayer->GetDiplomacyAI()->IsDoFMessageTooSoon(eWithPlayer);

	lua_pushboolean(L, bTooSoon);
	return 1;
}
//------------------------------------------------------------------------------
//void IsDoF(PlayerTypes eWithPlayer);
int CvLuaPlayer::lIsDoF(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eWithPlayer, "IsDoF"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bTooSoon = pkPlayer->GetDiplomacyAI()->IsDoFAccepted(eWithPlayer);

	lua_pushboolean(L, bTooSoon);
	return 1;
}

int CvLuaPlayer::lIsMarriageAccepted(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bTooSoon = pkPlayer->GetDiplomacyAI()->IsMarriageAccepted(eWithPlayer);

	lua_pushboolean(L, bTooSoon);
	return 1;
}

int CvLuaPlayer::lGetMarriageCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const short iCounter = pkPlayer->GetDiplomacyAI()->GetMarriageCounter(eWithPlayer);

	lua_pushinteger(L, iCounter);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDoFCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eWithPlayer, "GetDoFCounter"))
	{
		lua_pushinteger(L, -1);
		return 1;
	}

	const int iTurnsLeft = pkPlayer->GetDiplomacyAI()->GetDoFCounter(eWithPlayer);

	lua_pushinteger(L, iTurnsLeft);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerDoFwithAnyFriend(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bTooSoon = pkPlayer->GetDiplomacyAI()->IsPlayerDoFwithAnyFriend(eWithPlayer);

	lua_pushboolean(L, bTooSoon);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerDoFwithAnyEnemy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bTooSoon = pkPlayer->GetDiplomacyAI()->IsPlayerDoFwithAnyEnemy(eWithPlayer);

	lua_pushboolean(L, bTooSoon);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerDenouncedFriend(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bTooSoon = pkPlayer->GetDiplomacyAI()->IsPlayerDenouncedFriend(eWithPlayer);

	lua_pushboolean(L, bTooSoon);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerDenouncedEnemy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bTooSoon = pkPlayer->GetDiplomacyAI()->IsPlayerDenouncedEnemy(eWithPlayer);

	lua_pushboolean(L, bTooSoon);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsUntrustworthyFriend(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsUntrustworthyFriend();

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumFriendsDenouncedBy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iValue = pkPlayer->GetDiplomacyAI()->GetNumFriendsDenouncedBy();

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsFriendDenouncedUs(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, ePlayer, "IsFriendDenouncedUs"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsFriendDenouncedUs(ePlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetWeDenouncedFriendCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iValue = pkPlayer->GetDiplomacyAI()->GetWeDenouncedFriendCount();

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsFriendDeclaredWarOnUs(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes ePlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, ePlayer, "IsFriendDeclaredWarOnUs"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsFriendDeclaredWarOnUs(ePlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetWeDeclaredWarOnFriendCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const int iValue = pkPlayer->GetDiplomacyAI()->GetWeDeclaredWarOnFriendCount();

	lua_pushinteger(L, iValue);
	return 1;
}
////------------------------------------------------------------------------------
////void IsWorkingAgainstPlayerAccepted(PlayerTypes eWithPlayer, eAgainstPlayer);
//int CvLuaPlayer::lIsWorkingAgainstPlayerAccepted(lua_State* L)
//{
//	CvPlayerAI* pkPlayer = GetInstance(L);
//	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);
//	PlayerTypes eAgainstPlayer = (PlayerTypes) lua_tointeger(L, 3);
//
//	const bool bAccepted = pkPlayer->GetDiplomacyAI()->IsWorkingAgainstPlayerAccepted(eWithPlayer, eAgainstPlayer);
//
//	lua_pushboolean(L, bAccepted);
//	return 1;
//}
//------------------------------------------------------------------------------
//void GetCoopWarAcceptedState(PlayerTypes eWithPlayer, eAgainstPlayer);
int CvLuaPlayer::lGetCoopWarAcceptedState(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eWithPlayer, "GetCoopWarAcceptedState"))
	{
		lua_pushinteger(L, NO_COOP_WAR_STATE);
		return 1;
	}
	PlayerTypes eAgainstPlayer = (PlayerTypes) lua_tointeger(L, 3);
	if (!IsLuaMajorCivIndex(L, eAgainstPlayer, "GetCoopWarAcceptedState"))
	{
		lua_pushinteger(L, NO_COOP_WAR_STATE);
		return 1;
	}

	const int iState = pkPlayer->GetDiplomacyAI()->GetCoopWarAcceptedState(eWithPlayer, eAgainstPlayer);

	lua_pushinteger(L, iState);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumWarsFought(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);

	if (!IsLuaCivPlayerIndex(L, eWithPlayer, "GetNumWarsFought"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}
	const int iNum = pkPlayer->GetDiplomacyAI()->GetNumWarsFought(eWithPlayer);

	lua_pushinteger(L, iNum);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetLandDisputeLevel(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	if (!IsLuaCivPlayerIndex(L, eOtherPlayer, "GetLandDisputeLevel"))
	{
		lua_pushinteger(L, DISPUTE_LEVEL_NONE);
		return 1;
	}
	const int iValue = pkPlayer->GetDiplomacyAI()->GetLandDisputeLevel(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetVictoryDisputeLevel(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetVictoryDisputeLevel"))
	{
		lua_pushinteger(L, DISPUTE_LEVEL_NONE);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetVictoryDisputeLevel(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetWonderDisputeLevel(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetWonderDisputeLevel"))
	{
		lua_pushinteger(L, DISPUTE_LEVEL_NONE);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetWonderDisputeLevel(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMinorCivDisputeLevel(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetMinorCivDisputeLevel"))
	{
		lua_pushinteger(L, DISPUTE_LEVEL_NONE);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetMinorCivDisputeLevel(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetWarmongerThreat(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetWarmongerThreat"))
	{
		lua_pushinteger(L, THREAT_NONE);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetWarmongerThreat(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerNoSettleRequestEverAsked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerNoSettleRequestEverAsked(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerStopSpyingRequestEverAsked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerStopSpyingRequestEverAsked(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsDemandEverMade(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsDemandEverMade"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsDemandEverMade(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumCiviliansReturnedToMe(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetNumCiviliansReturnedToMe"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetNumCiviliansReturnedToMe(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumLandmarksBuiltForMe(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetNumLandmarksBuiltForMe"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetNumLandmarksBuiltForMe(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumTimesCultureBombed(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetNumTimesCultureBombed"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetNumTimesCultureBombed(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNegativeReligiousConversionPoints(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetNegativeReligiousConversionPoints"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetNegativeReligiousConversionPoints(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNegativeArchaeologyPoints(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetNegativeArchaeologyPoints"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetNegativeArchaeologyPoints(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lHasOthersReligionInMostCities(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = pkPlayer->GetReligions()->HasOthersReligionInMostCities(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerBrokenMilitaryPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerBrokenMilitaryPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerBrokenMilitaryPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerIgnoredMilitaryPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerIgnoredMilitaryPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerIgnoredMilitaryPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerBrokenExpansionPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerBrokenExpansionPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerBrokenExpansionPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerIgnoredExpansionPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerIgnoredExpansionPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerIgnoredExpansionPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerBrokenBorderPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerBrokenBorderPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerBrokenBorderPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerIgnoredBorderPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerIgnoredBorderPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerIgnoredBorderPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerBrokenAttackCityStatePromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerBrokenAttackCityStatePromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerBrokenAttackCityStatePromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerIgnoredAttackCityStatePromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerIgnoredAttackCityStatePromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerIgnoredAttackCityStatePromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerBrokenBullyCityStatePromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerBrokenBullyCityStatePromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerBrokenBullyCityStatePromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerIgnoredBullyCityStatePromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerIgnoredBullyCityStatePromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerIgnoredBullyCityStatePromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerBrokenSpyPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerBrokenSpyPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerBrokenSpyPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerIgnoredSpyPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerIgnoredSpyPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerIgnoredSpyPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerForgivenForSpying(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerForgivenForSpying"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerForgaveForSpying(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerBrokenNoConvertPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerBrokenNoConvertPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerBrokenNoConvertPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerIgnoredNoConvertPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerIgnoredNoConvertPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerIgnoredNoConvertPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerBrokenNoDiggingPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerBrokenNoDiggingPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerBrokenNoDiggingPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerIgnoredNoDiggingPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerIgnoredNoDiggingPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerIgnoredNoDiggingPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerBrokenCoopWarPromise(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerBrokenCoopWarPromise"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerBrokenCoopWarPromise(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetOtherPlayerNumProtectedMinorsKilled(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetOtherPlayerNumProtectedMinorsKilled"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetOtherPlayerNumProtectedMinorsKilled(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetOtherPlayerNumProtectedMinorsAttacked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetOtherPlayerNumProtectedMinorsAttacked"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetOtherPlayerNumProtectedMinorsAttacked(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
// int GetTurnsSincePlayerBulliedProtectedMinor(int iOtherPlayer);
// Returns MAX_TURNS_SAFE_ESTIMATE if OtherPlayer has never bullied a protected minor
int CvLuaPlayer::lGetTurnsSincePlayerBulliedProtectedMinor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const int iValue = pkPlayer->GetDiplomacyAI()->GetTurnsSincePlayerBulliedProtectedMinor(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
// bool IsHasPlayerBulliedProtectedMinor(int iOtherPlayer);
int CvLuaPlayer::lIsHasPlayerBulliedProtectedMinor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = (pkPlayer->GetDiplomacyAI()->GetOtherPlayerProtectedMinorBullied(eOtherPlayer) != NO_PLAYER);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsDenouncedPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsDenouncedPlayer"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsDenouncedPlayer(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsDenounceImmunity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_pushboolean(L, pkPlayer->IsDenounceImmunity());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDenouncedPlayerCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetDenouncedPlayerCounter"))
	{
		lua_pushinteger(L, -1);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetDenouncedPlayerCounter(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsDenouncingPlayer(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsDenouncingPlayer"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsDenouncingPlayer(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsPlayerRecklessExpander(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsPlayerRecklessExpander"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsPlayerRecklessExpander(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetRecentTradeValue(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetRecentTradeValue"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetRecentTradeValue(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCommonFoeValue(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetCommonFoeValue"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetCommonFoeValue(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetRecentAssistValue(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetRecentAssistValue"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetRecentAssistValue(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsGaveAssistanceTo(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsGaveAssistanceTo(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsHasPaidTributeTo(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	if (!IsLuaMajorCivIndex(L, pkPlayer->GetID(), "IsHasPaidTributeTo"))
	{
		lua_pushboolean(L, false);
		return 1;
	}
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsHasPaidTributeTo(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsNukedBy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsNukedBy"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsNukedBy(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsCapitalCapturedBy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsCapitalCapturedBy(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsAngryAboutProtectedMinorKilled(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsAngryAboutProtectedMinorKilled(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsAngryAboutProtectedMinorAttacked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsAngryAboutProtectedMinorAttacked(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsAngryAboutProtectedMinorBullied(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsAngryAboutProtectedMinorBullied(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsAngryAboutSidedWithTheirProtectedMinor(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "IsAngryAboutSidedWithTheirProtectedMinor"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bValue = pkPlayer->GetDiplomacyAI()->IsAngryAboutSidedWithTheirProtectedMinor(eOtherPlayer);

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumTimesRobbedBy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetNumTimesRobbedBy"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetNumTimesRobbedBy(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumTimesIntrigueSharedBy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "GetNumTimesIntrigueSharedBy"))
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	const int iValue = pkPlayer->GetDiplomacyAI()->GetNumTimesIntrigueSharedBy(eOtherPlayer);

	lua_pushinteger(L, iValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lDoForceDoF(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	if (!IsLuaMajorCivIndex(L, pkPlayer->GetID(), "DoForceDoF"))
	{
		return 1;
	}
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "DoForceDoF"))
	{
		return 1;
	}

	pkPlayer->GetDiplomacyAI()->SetDoFCounter(eOtherPlayer, 0);
	pkPlayer->GetDiplomacyAI()->SetDoFAccepted(eOtherPlayer, true);
	GET_PLAYER(eOtherPlayer).GetDiplomacyAI()->SetDoFCounter(pkPlayer->GetID(), 0);
	GET_PLAYER(eOtherPlayer).GetDiplomacyAI()->SetDoFAccepted(pkPlayer->GetID(), true);

	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lDoForceDenounce(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eOtherPlayer, "DoForceDenounce"))
	{
		return 1;
	}

	pkPlayer->GetDiplomacyAI()->DoDenouncePlayer(eOtherPlayer);

	// Show leader if active player is being denounced
	if(GC.getGame().getActivePlayer() == eOtherPlayer)
	{
#if defined(MOD_DIPLOMACY_STFU)
		pkPlayer->GetDiplomacyAI()->DisplayAILeaderMessage(pkPlayer->GetID(), DIPLO_UI_STATE_BLANK_DISCUSSION_MEAN_AI, DIPLO_MESSAGE_REPEAT_NO, LEADERHEAD_ANIM_NEGATIVE);
#else
		const char* strText = pkPlayer->GetDiplomacyAI()->GetDiploStringForMessage(DIPLO_MESSAGE_REPEAT_NO);
		gDLL->GameplayDiplomacyAILeaderMessage(pkPlayer->GetID(), DIPLO_UI_STATE_BLANK_DISCUSSION_MEAN_AI, strText, LEADERHEAD_ANIM_NEGATIVE);
#endif
	}

	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsCanDiplomaticMarriage(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const bool bValue = pkPlayer->GetPlayerTraits()->CanDiplomaticMarriage();

	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsAbleToDualEmpire(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const bool bValue = pkPlayer->GetPlayerTraits()->IsAbleToDualEmpire();

	lua_pushboolean(L, bValue);
	return 1;
}

//------------------------------------------------------------------------------
//void AddNotification()
int CvLuaPlayer::lAddNotification(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvNotifications* pNotifications = pkPlayer->GetNotifications();
	int notificationID = -1;
	if(pNotifications)
	{
		int iExtraData = -1;
		if(lua_gettop(L) >= 8)
			iExtraData = lua_tointeger(L, 8);

		notificationID = pNotifications->Add((NotificationTypes) lua_tointeger(L, 2),
		                                     lua_tostring(L, 3),
		                                     lua_tostring(L, 4),
		                                     lua_tointeger(L, 5),
		                                     lua_tointeger(L, 6),
		                                     lua_tointeger(L, 7),
		                                     iExtraData);
	}
	lua_pushinteger(L, notificationID);

	return 1;
}

#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
//void DismissNotification()
int CvLuaPlayer::lDismissNotification(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvNotifications* pNotifications = pkPlayer->GetNotifications();
	if (pNotifications) {
		int iIndex = lua_tointeger(L, 2);
		bool bUserInvoked = lua_toboolean(L, 3);
		
		pNotifications->Dismiss(iIndex, bUserInvoked);
	}

	return 0;
}
#endif

#if defined(MOD_EVENTS_QUESTS)
//------------------------------------------------------------------------------
//void AddNotification()
int CvLuaPlayer::lAddQuestNotification(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes iCS = (PlayerTypes)lua_tointeger(L, 2);
	
	GET_PLAYER(iCS).GetMinorCivAI()->AddQuestNotification(lua_tostring(L, 3), lua_tostring(L, 4), pkPlayer->GetID(), luaL_optint(L, 5, -1), luaL_optint(L, 6, -1), luaL_optbool(L, 7, false));

	return 0;
}
#endif

//------------------------------------------------------------------------------
//int GetNumNotifications();
int CvLuaPlayer::lGetNumNotifications(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetNotifications()->GetNumNotifications());
	return 1;
}
//------------------------------------------------------------------------------
//CvString GetNotificationStr();
int CvLuaPlayer::lGetNotificationStr(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);

	lua_pushstring(L, pkPlayer->GetNotifications()->GetNotificationStr(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNotificationSummaryStr(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);

	lua_pushstring(L, pkPlayer->GetNotifications()->GetNotificationSummary(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetNotificationIndex();
int CvLuaPlayer::lGetNotificationIndex(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);

	lua_pushinteger(L, pkPlayer->GetNotifications()->GetNotificationID(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetNotificationTurn();
int CvLuaPlayer::lGetNotificationTurn(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);

	lua_pushinteger(L, pkPlayer->GetNotifications()->GetNotificationTurn(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetNotificationDismissed();
int CvLuaPlayer::lGetNotificationDismissed(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->GetNotifications()->IsNotificationDismissed(iIndex));
	return 1;
}

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_PLAYER_LOGS)
int CvLuaPlayer::lGetDiplomacyLog(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_createtable(L, 0, 0);
	int index = 1;

	CvEventLog* pDiplomacyLog = pkPlayer->GetDiplomacyLog();
	for (int i = 0; i < pDiplomacyLog->GetNumEvents(); i++)
	{
		lua_createtable(L, 0, 0);
		const int t = lua_gettop(L);

		lua_pushinteger(L, pDiplomacyLog->GetTurn(i));
		lua_setfield(L, t, "Turn");
		lua_pushstring(L, pDiplomacyLog->GetMessage(i));
		lua_setfield(L, t, "Message");
		lua_pushinteger(L, pDiplomacyLog->GetOtherPlayer(i));
		lua_setfield(L, t, "OtherPlayer");
		lua_pushinteger(L, pDiplomacyLog->GetData1(i));
		lua_setfield(L, t, "Data1");
		lua_pushinteger(L, pDiplomacyLog->GetData2(i));
		lua_setfield(L, t, "Data2");
		lua_pushinteger(L, pDiplomacyLog->GetData3(i));
		lua_setfield(L, t, "Data3");
		lua_pushinteger(L, pDiplomacyLog->GetData4(i));
		lua_setfield(L, t, "Data4");

		lua_rawseti(L, -2, index++);
	}

	return 1;
}

int CvLuaPlayer::lGetMilitaryLog(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_createtable(L, 0, 0);
	int index = 1;

	CvEventLog* pMilitaryLog = pkPlayer->GetMilitaryLog();
	for (int i = 0; i < pMilitaryLog->GetNumEvents(); i++)
	{
		lua_createtable(L, 0, 0);
		const int t = lua_gettop(L);

		lua_pushinteger(L, pMilitaryLog->GetTurn(i));
		lua_setfield(L, t, "Turn");
		lua_pushstring(L, pMilitaryLog->GetMessage(i));
		lua_setfield(L, t, "Message");
		lua_pushinteger(L, pMilitaryLog->GetOtherPlayer(i));
		lua_setfield(L, t, "OtherPlayer");
		CvLuaPlot::Push(L, pMilitaryLog->GetPlot(i));
		lua_setfield(L, t, "Plot");
		lua_pushinteger(L, pMilitaryLog->GetData1(i));
		lua_setfield(L, t, "Data1");
		lua_pushinteger(L, pMilitaryLog->GetData2(i));
		lua_setfield(L, t, "Data2");
		lua_pushinteger(L, pMilitaryLog->GetData3(i));
		lua_setfield(L, t, "Data3");
		lua_pushinteger(L, pMilitaryLog->GetData4(i));
		lua_setfield(L, t, "Data4");

		lua_rawseti(L, -2, index++);
	}

	return 1;
}
#endif

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetRecommendedWorkerPlots(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	CvUnit* pWorkerUnit = NULL;

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_UNITS_LOCAL_WORKERS)
	if (MOD_UNITS_LOCAL_WORKERS) {
		//Get head selected unit (which will be a worker).
		auto_ptr<ICvUnit1> pSelectedUnit(DLLUI->GetHeadSelectedUnit());
		pWorkerUnit = GC.UnwrapUnitPointer(pSelectedUnit.get());
	} else {
#endif
		//Get first selected worker.
		CvEnumerator<ICvUnit1> selectedUnits(GC.GetEngineUserInterface()->GetSelectedUnits());
		while(selectedUnits.MoveNext())
		{
			auto_ptr<ICvUnit1> pUnit(selectedUnits.GetCurrent());
			if(pUnit.get() != NULL)
			{
				CvUnitEntry* pUnitEntry = GC.getUnitInfo(pUnit->GetUnitType());
				if(pUnitEntry && pUnitEntry->GetWorkRate() > 0)
				{
					pWorkerUnit = GC.UnwrapUnitPointer(pUnit.get());
					break;
				}
			}
		}
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_UNITS_LOCAL_WORKERS)
	}
#endif

	//Early out
	if(pWorkerUnit == NULL)
	{
		return 0;
	}

	const size_t cuiMaxDirectives = 3;
	const size_t cuiDirectiveSize = 4;
	BuilderDirective aDirective[ cuiDirectiveSize ];
	bool bUseDirective[cuiDirectiveSize];
	CvPlot* pDirectivePlots[cuiDirectiveSize] = {0};

	std::list<CvPlot*> lPlayerPlots;
	pkPlayer->AddPlotsToList(lPlayerPlots);

	pkPlayer->GetBuilderTaskingAI()->EvaluateBuilder(pWorkerUnit, aDirective, cuiDirectiveSize, lPlayerPlots, true, false, MOD_UNITS_LOCAL_WORKERS);

	for(uint ui = 0; ui < cuiDirectiveSize; ui++)
	{
		bUseDirective[ui] = false;

		if(aDirective[ui].m_eDirective != BuilderDirective::NUM_DIRECTIVES)
		{
			CvPlot* pPlot = GC.getMap().plot(aDirective[ui].m_sX, aDirective[ui].m_sY);
			if(pPlot != NULL)
			{
				// Don't recommend plots that are already improved
				if(aDirective[ui].m_eDirective != BuilderDirective::BUILD_IMPROVEMENT || pPlot->getImprovementType() == NO_IMPROVEMENT)
				{
					pDirectivePlots[ui] = pPlot;
					bUseDirective[ui] = true;
				}
			}
		}
	}

	lua_createtable(L, cuiMaxDirectives, 0);
	int iPositionIndex = lua_gettop(L);
	int i = 1;

	for(uint ui = 0; ui < cuiDirectiveSize && i < cuiMaxDirectives; ui++)
	{
		if(bUseDirective[ui] == true)
		{
			lua_createtable(L, 0, 2);
			CvLuaPlot::Push(L, pDirectivePlots[ui]);
			lua_setfield(L, -2, "plot");
			lua_pushinteger(L, aDirective[ui].m_eBuild);
			lua_setfield(L, -2, "buildType");

			lua_rawseti(L, iPositionIndex, i);
			i++;
		}
	}

	return 1;
}

typedef CvWeightedVector<CvPlot*, 800, true> WeightedPlotVector;

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetRecommendedFoundCityPlots(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	CvUnit* pFoundingUnit = NULL;

	//Get first selected unit that can found cities.
	CvEnumerator<ICvUnit1> selectedUnits(GC.GetEngineUserInterface()->GetSelectedUnits());
	while(selectedUnits.MoveNext())
	{
		auto_ptr<ICvUnit1> pUnit(selectedUnits.GetCurrent());
		if(pUnit.get() != NULL)
		{
			CvUnit* pkUnit = GC.UnwrapUnitPointer(pUnit.get());
			if(pkUnit != NULL && pkUnit->isFound())
			{
				pFoundingUnit = pkUnit;
				break;
			}
		}
	}

	if(pFoundingUnit == NULL)
		return 0;

	int iSettlerDistance;
	int iDistanceDropoff;
	int iSettlerX, iSettlerY;
	int iPathTurns;
	int iValue;
	int iDanger;

	// Get coordinates for settler's plot
	iSettlerX = pFoundingUnit->getX();
	iSettlerY = pFoundingUnit->getY();

	int iEvalDistance = GC.getSETTLER_EVALUATION_DISTANCE();
	int iDistanceDropoffMod = GC.getSETTLER_DISTANCE_DROPOFF_MODIFIER();
	int iBeginSearchX = iSettlerX - iEvalDistance;
	int iBeginSearchY = iSettlerY - iEvalDistance;
	int iEndSearchX   = iSettlerX + iEvalDistance;
	int iEndSearchY   = iSettlerY + iEvalDistance;

	CvMap& kMap = GC.getMap();

	TeamTypes eUnitTeam = pFoundingUnit->getTeam();

	CvCity* pCapital = pkPlayer->getCapitalCity();
	int iCapArea = NULL;
	if(pCapital)
	{
		iCapArea = pCapital->getArea();
	}

	WeightedPlotVector aBestPlots;
	aBestPlots.reserve((iEvalDistance+1) * 2);

	for(int iPlotX = iBeginSearchX; iPlotX != iEndSearchX; iPlotX++)
	{
		for(int iPlotY = iBeginSearchY; iPlotY != iEndSearchY; iPlotY++)
		{
			CvPlot* pPlot = kMap.plot(iPlotX, iPlotY);
			if(!pPlot)
			{
				continue;
			}

			//if (!pPlot->isVisible(pUnit->getTeam(), false /*bDebug*/))
			if(!pPlot->isRevealed(eUnitTeam))
			{
				continue;
			}

			// Can't actually found here!
			if(!pkPlayer->canFound(iPlotX, iPlotY))
			{
				continue;
			}

			//// This operation is just for settling on the same continent as the capital
			//if(pCapital && pPlot->getArea() != iCapArea)
			//{
			//	continue;
			//}

			// Do we have to check if this is a safe place to go?
			if(!pPlot->isVisibleEnemyUnit(pkPlayer->GetID()))
			{
				iSettlerDistance = plotDistance(iPlotX, iPlotY, iSettlerX, iSettlerY);

				//iValue = pPlot->getFoundValue(pkPlayer->GetID());
				iValue = pkPlayer->AI_foundValue(iPlotX, iPlotY, -1, false);

				iDistanceDropoff = (iDistanceDropoffMod * iSettlerDistance) / iEvalDistance;
				iValue = iValue * (100 - iDistanceDropoff) / 100;
				iDanger = pkPlayer->GetPlotDanger(*pPlot);
				if(iDanger < 1000)
				{
					iValue = ((1000 - iDanger) * iValue) / 1000;

					aBestPlots.push_back(pPlot, iValue);
				}
			}
		}
	}

	int iReturnSize = 0;
	int iFailLimit = 20;		// Paths can be really slow to create, bail if we fail too many times.
	#define MAX_RECCOMEND_RETURN 3
	CvPlot* aPlots[MAX_RECCOMEND_RETURN];

	uint uiListSize;
	if ((uiListSize = aBestPlots.size()) > 0)
	{
		aBestPlots.SortItems();	// highest score will be first.
		for (uint i = 0; i < uiListSize; ++i )	
		{
			CvPlot* pPlot = aBestPlots.GetElement(i);
			bool bCanFindPath = pFoundingUnit->GeneratePath(pPlot, MOVE_TERRITORY_NO_UNEXPLORED, true, &iPathTurns);
			if(bCanFindPath)
			{
				aPlots[iReturnSize] = pPlot;
				++iReturnSize;
				if (iReturnSize == MAX_RECCOMEND_RETURN)
					break;
			}
			else
			{
				if (iFailLimit-- == 0)
					break;
			}
		}
	}

	lua_createtable(L, iReturnSize, 0);
	if (iReturnSize > 0)
	{
		int iPositionIndex = lua_gettop(L);
		for(int i = 0; i < iReturnSize; i++)
		{
			CvLuaPlot::Push(L, aPlots[i]);
			lua_rawseti(L, iPositionIndex, i + 1);
		}
	}

	return 1;
}


//------------------------------------------------------------------------------
int CvLuaPlayer::lGetUnimprovedAvailableLuxuryResource(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	CvPlot* pResultPlot = NULL;

	const CvPlotsVector& aiPlots = pkPlayer->GetPlots();
	// go through all the plots the player has under their control
	for(uint uiPlotIndex = 0; uiPlotIndex < aiPlots.size(); uiPlotIndex++)
	{
		// when we encounter the first plot that is invalid, the rest of the list will be invalid
		if(aiPlots[uiPlotIndex] == -1)
		{
			break;
		}

		CvPlot* pPlot = GC.getMap().plotByIndex(aiPlots[uiPlotIndex]);

		// check to see if a resource is here. If not, bail out!
		ResourceTypes eResource = pPlot->getResourceType(pkPlayer->getTeam());
		if(eResource == NO_RESOURCE)
		{
			continue;
		}

		CvResourceInfo* pkResource = GC.getResourceInfo(eResource);
		if(pkResource == NULL)
		{
			continue;
		}

		// Is this a Luxury Resource?
		if(pkResource->getResourceUsage() != RESOURCEUSAGE_LUXURY)
		{
			continue;
		}

		if(pkPlayer->getNumResourceTotal(eResource) > 0)
		{
			continue;
		}

		// if the resource is already improved
		ImprovementTypes eExistingPlotImprovement = pPlot->getImprovementType();
		if(eExistingPlotImprovement != NO_IMPROVEMENT)
		{
			CvImprovementEntry* pkImprovement = GC.getImprovementInfo(eExistingPlotImprovement);
			if(pkImprovement != NULL)
			{
				if(pkImprovement->IsImprovementResourceTrade(eResource))
				{
					continue;
				}
			}
		}

		// see if we can improve the resource
		for(int iBuildIndex = 0; iBuildIndex < GC.getNumBuildInfos(); iBuildIndex++)
		{
			BuildTypes eBuild = (BuildTypes)iBuildIndex;
			CvBuildInfo* buildInfo = GC.getBuildInfo(eBuild);
			if(buildInfo == NULL)
				continue;

			ImprovementTypes eImprovement = (ImprovementTypes)buildInfo->getImprovement();
			if(eImprovement == NO_IMPROVEMENT)
			{
				continue;
			}

			CvImprovementEntry* pkImprovementInfo = GC.getImprovementInfo(eImprovement);
			if(pkImprovementInfo == NULL)
			{
				continue;
			}

			if(!pkImprovementInfo->IsImprovementResourceTrade(eResource))
			{
				continue;
			}

			if(!pkPlayer->canBuild(pPlot, eBuild, false, true /*bTestVisible*/, false /*bTestGold*/))
			{
				continue;
			}

			int iBuildTurnsLeft = pPlot->getBuildTurnsLeft(eBuild, pkPlayer->GetID(), 0, 0);
			if(iBuildTurnsLeft > 0 && iBuildTurnsLeft < 4000)
			{
				continue;
			}

			pResultPlot = pPlot;
			break;
		}

		if(pResultPlot != NULL)
		{
			break;
		}
	}

	if(pResultPlot)
	{
		CvLuaPlot::Push(L, pResultPlot);
	}
	else
	{
		lua_pushnil(L);
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lIsAnyPlotImproved(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	const CvPlotsVector& aiPlots = pkPlayer->GetPlots();

	bool bResult = false;

	// go through all the plots the player has under their control
	for(uint uiPlotIndex = 0; uiPlotIndex < aiPlots.size(); uiPlotIndex++)
	{
		// when we encounter the first plot that is invalid, the rest of the list will be invalid
		if(aiPlots[uiPlotIndex] == -1)
		{
			break;
		}

		CvPlot* pPlot = GC.getMap().plotByIndex(aiPlots[uiPlotIndex]);
		if(!pPlot)
		{
			continue;
		}

		if(pPlot->getPlotCity())
		{
			continue;
		}

		if(pPlot->getImprovementType() != NO_IMPROVEMENT || pPlot->getRouteType() != NO_ROUTE)
		{
			bResult = true;
			break;
		}
	}

	lua_pushboolean(L, bResult);

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPlayerVisiblePlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlayerAI* pkPlayer2 = CvLuaPlayer::GetInstance(L, 2);

	const CvPlotsVector& aiPlots = pkPlayer->GetPlots();

	// go through all the plots the player has under their control
	for(uint uiPlotIndex = 0; uiPlotIndex < aiPlots.size(); uiPlotIndex++)
	{
		// when we encounter the first plot that is invalid, the rest of the list will be invalid
		if(aiPlots[uiPlotIndex] == -1)
		{
			break;
		}

		CvPlot* pPlot = GC.getMap().plotByIndex(aiPlots[uiPlotIndex]);
		if(!pPlot)
		{
			continue;
		}

		if(pPlot->isRevealed(pkPlayer2->getTeam()))
		{
			CvLuaPlot::Push(L, pPlot);
			return 1;
		}
	}

	lua_pushnil(L);
	return 1;
}


//------------------------------------------------------------------------------
//bool GetEverPoppedGoody (void); // has this player ever popped a goody hut
int CvLuaPlayer::lGetEverPoppedGoody(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->GetEverPoppedGoody());
	return 1;
}
//------------------------------------------------------------------------------
// bool CanAccessGoody (void); // can any of the player's units access any of the goody huts
int CvLuaPlayer::lGetClosestGoodyPlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pPlot = pkPlayer->GetClosestGoodyPlot();

	if(pPlot)
	{
		CvLuaPlot::Push(L, pPlot);
	}
	else
	{
		lua_pushnil(L);
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lIsAnyGoodyPlotAccessible(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pPlot = pkPlayer->GetClosestGoodyPlot(true /*bStopAfterFindingFirst*/);

	lua_pushboolean(L, pPlot ? true : false);

	return 1;
}

//------------------------------------------------------------------------------
// bool GetPlotHasOrder (CvPlot* Plot); // are any of the player's units directed to this plot?
int CvLuaPlayer::lGetPlotHasOrder(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvPlot* pkPlot = CvLuaPlot::GetInstance(L, 2);

	lua_pushboolean(L, pkPlayer->GetPlotHasOrder(pkPlot));
	return 1;
}
//------------------------------------------------------------------------------
// bool GetAnyUnitHasOrderToGoody (void);
int CvLuaPlayer::lGetAnyUnitHasOrderToGoody(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->GetAnyUnitHasOrderToGoody());
	return 1;
}
//------------------------------------------------------------------------------
// bool GetEverTrainedBuilder (void);
int CvLuaPlayer::lGetEverTrainedBuilder(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->GetEverTrainedBuilder());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumFreeTechs(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushnumber(L, pkPlayer->GetNumFreeTechs());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lSetNumFreeTechs(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumTechs = lua_tointeger(L, 2);

	pkPlayer->SetNumFreeTechs(iNumTechs);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lChooseFreeTechs(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumTechs = lua_tointeger(L, 2);

	pkPlayer->ChooseFreeTechs(iNumTechs);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumFreePolicies(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushnumber(L, pkPlayer->GetNumFreePolicies());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lSetNumFreePolicies(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumPolicies = lua_tointeger(L, 2);

	pkPlayer->SetNumFreePolicies(iNumPolicies);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lChangeNumFreePolicies(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumPolicies = lua_tointeger(L, 2);

	pkPlayer->ChangeNumFreePolicies(iNumPolicies);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumFreeTenets(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushnumber(L, pkPlayer->GetNumFreeTenets());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lSetNumFreeTenets(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumTenets = lua_tointeger(L, 2);
	const bool bCountAsFreePolicies = lua_toboolean(L, 3);

	pkPlayer->SetNumFreeTenets(iNumTenets, bCountAsFreePolicies);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lChangeNumFreeTenets(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumTenets = lua_tointeger(L, 2);
	const bool bCountAsFreePolicies = lua_toboolean(L, 3);

	pkPlayer->ChangeNumFreeTenets(iNumTenets, bCountAsFreePolicies);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumFreeGreatPeople(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushnumber(L, pkPlayer->GetNumFreeGreatPeople());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lSetNumFreeGreatPeople(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumGreatPeople = lua_tointeger(L, 2);

	pkPlayer->SetNumFreeGreatPeople(iNumGreatPeople);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lChangeNumFreeGreatPeople(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumGreatPeople = lua_tointeger(L, 2);

	pkPlayer->ChangeNumFreeGreatPeople(iNumGreatPeople);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumMayaBoosts(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushnumber(L, pkPlayer->GetNumMayaBoosts());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lSetNumMayaBoosts(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumBoosts = lua_tointeger(L, 2);

	pkPlayer->SetNumMayaBoosts(iNumBoosts);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lChangeNumMayaBoosts(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumBoosts = lua_tointeger(L, 2);

	pkPlayer->ChangeNumMayaBoosts(iNumBoosts);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumFaithGreatPeople(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushnumber(L, pkPlayer->GetNumFaithGreatPeople());
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lSetNumFaithGreatPeople(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumGreatPeople = lua_tointeger(L, 2);

	pkPlayer->SetNumFaithGreatPeople(iNumGreatPeople);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lChangeNumFaithGreatPeople(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iNumGreatPeople = lua_tointeger(L, 2);

	pkPlayer->ChangeNumFaithGreatPeople(iNumGreatPeople);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetUnitBaktun(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const UnitTypes eUnit = (UnitTypes)lua_tointeger(L, 2);
	lua_pushnumber(L, pkPlayer->GetPlayerTraits()->GetUnitBaktun(eUnit));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsFreeMayaGreatPersonChoice(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushboolean(L, pkPlayer->GetPlayerTraits()->IsFreeMayaGreatPersonChoice());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lHasReceivedNetTurnComplete(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushboolean(L, gDLL->HasReceivedTurnComplete(pkPlayer->GetID()));
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTraitGoldenAgeCombatModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerTraits()->GetGoldenAgeCombatModifier());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTraitCityStateCombatModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerTraits()->GetCityStateCombatModifier());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTraitCityStateFriendshipModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetStrengthModifierFromAlly());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTraitGreatGeneralExtraBonus(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerTraits()->GetGreatGeneralExtraBonus());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTraitGreatScientistRateModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerTraits()->GetGreatScientistRateModifier());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTraitUnitMaxHitPointChangePerRazedCityPopLimit(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetPlayerTraits()->GetUnitMaxHitPointChangePerRazedCityPopLimit());
	}
	return 1;
}
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_TRAITS_ANY_BELIEF)
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsTraitAnyBelief(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->GetPlayerTraits()->IsAnyBelief());
	return 1;
}
#endif
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsTraitBonusReligiousBelief(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushboolean(L, pkPlayer->GetPlayerTraits()->IsBonusReligiousBelief());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetHappinessFromLuxury(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		const ResourceTypes eResource = (ResourceTypes)lua_tointeger(L, 2);
		int iLuxuryHappiness = pkPlayer->GetHappinessFromLuxury(eResource);
		if (iLuxuryHappiness > 0) 
		{
			iLuxuryHappiness += pkPlayer->GetExtraHappinessPerLuxury();
		}
		lua_pushinteger(L, iLuxuryHappiness);
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsAbleToAnnexCityStates(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushboolean(L, pkPlayer->IsAbleToAnnexCityStates());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsUsingMayaCalendar(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushboolean(L, pkPlayer->GetPlayerTraits()->IsUsingMayaCalendar());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMayaCalendarString(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushstring(L, pkPlayer->GetPlayerTraits()->GetMayaCalendarString());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetMayaCalendarLongString(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushstring(L, pkPlayer->GetPlayerTraits()->GetMayaCalendarLongString());
	}
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetExtraBuildingHappinessFromPolicies(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		const BuildingTypes eBuilding = (BuildingTypes) lua_tointeger(L, 2);
		CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
		if(pkBuildingInfo)
		{
			BuildingClassTypes eBuildingClass = (BuildingClassTypes)pkBuildingInfo->GetBuildingClassType();

			int iExtraHappiness = 0;

			for(int iPolicyLoop = 0; iPolicyLoop < GC.getNumPolicyInfos(); iPolicyLoop++)
			{
				const PolicyTypes ePolicy = static_cast<PolicyTypes>(iPolicyLoop);
				CvPolicyEntry* pkPolicyInfo = GC.getPolicyInfo(ePolicy);
				if(pkPolicyInfo)
				{
					if(pkPlayer->GetPlayerPolicies()->HasPolicy(ePolicy) && !pkPlayer->GetPlayerPolicies()->IsPolicyBlocked(ePolicy))
					{
						iExtraHappiness += pkPolicyInfo->GetBuildingClassHappiness(eBuildingClass);
					}
				}
			}

			lua_pushinteger(L, iExtraHappiness);
			return 1;
		}
	}

	//BUG: This can't be right...
	lua_pushinteger(L, -1);
	return 0;
}


//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNextCity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pCurrentCity = CvLuaCity::GetInstance(L, 2);
	CvCity* pLoopCity = NULL;
	CvCity* pNextCity = NULL;
	int	iLoop = pCurrentCity->getIndex();
	iLoop++;

	do
	{
		pLoopCity = pkPlayer->nextCity(&iLoop, false);

		if(pLoopCity == NULL)
		{
			pLoopCity = pkPlayer->firstCity(&iLoop, false);
		}

		if((pLoopCity != NULL) && (pLoopCity != pCurrentCity) && !pLoopCity->IsPuppet())  // we don't want the player to be able to cycle to puppeted cities - it kind of defeats teh whole purpose
		{
			pNextCity = pLoopCity;
		}

	}
	while((pLoopCity != pCurrentCity) && !pNextCity);


	CvLuaCity::Push(L, pNextCity);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPrevCity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	CvCity* pCurrentCity = CvLuaCity::GetInstance(L, 2);
	CvCity* pLoopCity = NULL;
	CvCity* pPrevCity = NULL;
	int	iLoop = pCurrentCity->getIndex();
	iLoop--;

	do
	{
		pLoopCity = pkPlayer->nextCity(&iLoop, true);

		if(pLoopCity == NULL)
		{
			pLoopCity = pkPlayer->firstCity(&iLoop, true);
		}

		if((pLoopCity != NULL) && (pLoopCity != pCurrentCity) && !pLoopCity->IsPuppet())  // we don't want the player to be able to cycle to puppeted cities - it kind of defeats teh whole purpose
		{
			pPrevCity = pLoopCity;
		}

	}
	while((pLoopCity != pCurrentCity) && !pPrevCity);

	CvLuaCity::Push(L, pPrevCity);
	return 1;
}

//------------------------------------------------------------------------------
//int GetFreePromotionCount() const;
int CvLuaPlayer::lGetFreePromotionCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iPromotionIndex = lua_tointeger(L, 2);
	int iResult = pkPlayer->GetFreePromotionCount((PromotionTypes)iPromotionIndex);
	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
//int IsFreePromotion() const;
int CvLuaPlayer::lIsFreePromotion(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iPromotionIndex = lua_tointeger(L, 2);
	bool bResult = pkPlayer->IsFreePromotion((PromotionTypes)iPromotionIndex);
	lua_pushboolean(L, bResult);
	return 1;
}

//------------------------------------------------------------------------------
//void ChangeFreePromotionCount(PromotionTypes ePromotion, int iChange);
int CvLuaPlayer::lChangeFreePromotionCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	int iPromotionIndex = lua_tointeger(L, 2);
	const int iValue = lua_tointeger(L, 3);
	pkPlayer->ChangeFreePromotionCount((PromotionTypes)iPromotionIndex, iValue);
	return 1;
}

//------------------------------------------------------------------------------
//CvString GetEmbarkedGraphicOverride() const
int CvLuaPlayer::lGetEmbarkedGraphicOverride(lua_State* L)
{
	CvPlayer* pPlayer = GetInstance(L);
	lua_pushstring(L, pPlayer->GetEmbarkedGraphicOverride());
	return 1;
}

//------------------------------------------------------------------------------
//void SetEmbarkedGraphicOverride(CvString szGraphic)
int CvLuaPlayer::lSetEmbarkedGraphicOverride(lua_State* L)
{
	CvPlayer* pPlayer = GetInstance(L);
	const CvString szGraphic = lua_tostring(L, 2);

	pPlayer->SetEmbarkedGraphicOverride(szGraphic);
	return 0;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lAddTemporaryDominanceZone(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iX = lua_tointeger(L, 2);
	const int iY = lua_tointeger(L, 3);

	// Notify tactical AI to focus on this area
	CvTemporaryZone zone;
	zone.SetX(iX);
	zone.SetY(iY);
	zone.SetTargetType(AI_TACTICAL_TARGET_CITY);
	zone.SetLastTurn(GC.getGame().getGameTurn() + GC.getAI_TACTICAL_MAP_TEMP_ZONE_TURNS());
	pkPlayer->GetTacticalAI()->AddTemporaryZone(zone);

	return 1;
}
//------------------------------------------------------------------------------
int  CvLuaPlayer::lGetNaturalWonderYieldModifier(lua_State* L)
{
	int iYieldModifier = 0;
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		CvPlayerTraits* pkPlayerTraits = pkPlayer->GetPlayerTraits();
		if(pkPlayerTraits)
		{
			iYieldModifier = pkPlayerTraits->GetNaturalWonderYieldModifier();
		}
	}

	lua_pushinteger(L, iYieldModifier);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNaturalWonderYieldModifierPerEra(lua_State* L)
{
	int iYieldModifierPerEra = 0;
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		CvPlayerTraits* pkPlayerTraits = pkPlayer->GetPlayerTraits();
		if(pkPlayerTraits)
		{
			iYieldModifierPerEra = pkPlayerTraits->GetNaturalWonderYieldModifierPerEra();
		}
	}

	lua_pushinteger(L, iYieldModifierPerEra);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetImmigrationRegressandModifier(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		lua_pushinteger(L, pkPlayer->GetImmigrationRegressandModifier());
		return 1;
	}
	return 0;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPolicyBuildingClassYieldModifier(lua_State* L)
{
	const BuildingClassTypes eBuildingClass = (BuildingClassTypes)luaL_checkint(L, 2);
	const YieldTypes eYieldType = (YieldTypes)luaL_checkint(L, 3);

	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		int modifier = pkPlayer->GetPlayerPolicies()->GetBuildingClassYieldModifier(eBuildingClass, eYieldType);
#if defined(MOD_ROG_CORE)
		modifier += pkPlayer->GetBuildingClassYieldModifier(eBuildingClass, eYieldType);
#endif
		lua_pushinteger(L, modifier);

		return 1;
	}

	return 0;
}



//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPolicyBuildingClassYieldChange(lua_State* L)
{
	const BuildingClassTypes eBuildingClass = (BuildingClassTypes)luaL_checkint(L, 2);
	const YieldTypes eYieldType = (YieldTypes)luaL_checkint(L, 3);

	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		int modifier = pkPlayer->GetPlayerPolicies()->GetBuildingClassYieldChange(eBuildingClass, eYieldType);
		lua_pushinteger(L, modifier);

		return 1;
	}

	return 0;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPolicyEspionageModifier(lua_State* L)
{
	const PolicyTypes iIndex = (PolicyTypes)lua_tointeger(L, 2);
	CvPolicyEntry* pkPolicyInfo = GC.getPolicyInfo(iIndex);
	CvAssertMsg(pkPolicyInfo, "pkPolicyInfo is null!");
	if (!pkPolicyInfo)
	{
		return 0;
	}

	lua_pushinteger(L, pkPolicyInfo->GetStealTechSlowerModifier());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPolicyEspionageCatchSpiesModifier(lua_State* L)
{
	const PolicyTypes iIndex = (PolicyTypes)lua_tointeger(L, 2);
	CvPolicyEntry* pkPolicyInfo = GC.getPolicyInfo(iIndex);
	CvAssertMsg(pkPolicyInfo, "pkPolicyInfo is null!");
	if (!pkPolicyInfo)
	{
		return 0;
	}

	lua_pushinteger(L, pkPolicyInfo->GetCatchSpiesModifier());
	return 1;
}

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_RELIGION_CONVERSION_MODIFIERS)
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPolicyConversionModifier(lua_State* L)
{
	const PolicyTypes iIndex = (PolicyTypes)lua_tointeger(L, 2);
	CvPolicyEntry* pkPolicyInfo = GC.getPolicyInfo(iIndex);
	CvAssertMsg(pkPolicyInfo, "pkPolicyInfo is null!");
	if (!pkPolicyInfo)
	{
		return 0;
	}

	lua_pushinteger(L, pkPolicyInfo->GetConversionModifier());
	return 1;
}
#endif

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPlayerBuildingClassYieldChange(lua_State* L)
{
	const BuildingClassTypes eBuildingClass = (BuildingClassTypes)luaL_checkint(L, 2);
	const YieldTypes eYieldType = (YieldTypes)luaL_checkint(L, 3);

	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		int iChange = pkPlayer->GetBuildingClassYieldChange(eBuildingClass, eYieldType);
		lua_pushinteger(L, iChange);

		return 1;
	}

	return 0;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetPlayerBuildingClassHappiness(lua_State* L)
{
	const BuildingClassTypes eOtherBuildingClass = (BuildingClassTypes)luaL_checkint(L, 2);

	CvPlayer* pkPlayer = GetInstance(L);
	if(pkPlayer)
	{
		int iChange = 0;

		for(int iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
		{
			BuildingClassTypes eParentBuildingClass = (BuildingClassTypes) iI;

			CvBuildingClassInfo* pkBuildingClassInfo = GC.getBuildingClassInfo(eParentBuildingClass);
			if(!pkBuildingClassInfo)
			{
				continue;
			}
			
			BuildingTypes eParentBuilding = (BuildingTypes)pkPlayer->getCivilizationInfo().getCivilizationBuildings(eParentBuildingClass);
			if (eParentBuilding != NO_BUILDING && pkPlayer->countNumBuildings(eParentBuilding) > 0)
			{
				CvBuildingEntry* pkParentBuilding = GC.getBuildingInfo(eParentBuilding);
				if (pkParentBuilding)
				{
					iChange += pkParentBuilding->GetBuildingClassHappiness(eOtherBuildingClass);
				}
			}
		}

		lua_pushinteger(L, iChange);

		return 1;
	}

	return 0;
	
}


//------------------------------------------------------------------------------
int CvLuaPlayer::lWasResurrectedBy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eWithPlayer, "WasResurrectedBy"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bResurrected = pkPlayer->GetDiplomacyAI()->WasResurrectedBy(eWithPlayer);

	lua_pushboolean(L, bResurrected);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lWasResurrectedThisTurnBy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes) lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eWithPlayer, "WasResurrectedThisTurnBy"))
	{
		lua_pushboolean(L, false);
		return 1;
	}

	const bool bResurrected = pkPlayer->GetDiplomacyAI()->WasResurrectedThisTurnBy(eWithPlayer);

	lua_pushboolean(L, bResurrected);
	return 1;
}
//------------------------------------------------------------------------------
#if !defined(MOD_EVENTS_DIPLO_MODIFIERS)
struct Opinion
{
	Localization::String m_str;
	int m_iValue;
};
#endif

struct OpinionEval
{
	bool operator()(Opinion const& a, Opinion const& b) const
	{
		return a.m_iValue < b.m_iValue;
	}
};

int CvLuaPlayer::lGetOpinionTable(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eWithPlayer = (PlayerTypes)lua_tointeger(L, 2);
	if (!IsLuaMajorCivIndex(L, eWithPlayer, "GetOpinionTable"))
	{
		lua_createtable(L, 0, 0);
		return 1;
	}
	CvDiplomacyAI* pDiploAI = pkPlayer->GetDiplomacyAI();


	std::vector<Opinion> aOpinions;
	int iValue;

	int iVisibleApproach = GET_PLAYER(eWithPlayer).GetDiplomacyAI()->GetApproachTowardsUsGuess(pkPlayer->GetID());
	if (GET_TEAM(pkPlayer->getTeam()).isAtWar(GET_PLAYER(eWithPlayer).getTeam()))
	{
		Opinion kOpinion;
		kOpinion.m_iValue = 99999;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_AT_WAR");
		aOpinions.push_back(kOpinion);
	}
	else
	{
		if (GET_PLAYER(eWithPlayer).GetDiplomacyAI()->GetNumWarsFought(pkPlayer->GetID()) > 0)
		{
			if (iVisibleApproach == MAJOR_CIV_APPROACH_FRIENDLY || iVisibleApproach == MAJOR_CIV_APPROACH_NEUTRAL)
			{
				Opinion kOpinion;
				kOpinion.m_iValue = 0;
				kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_PAST_WAR_NEUTRAL");
				aOpinions.push_back(kOpinion);
			}
			else
			{
				Opinion kOpinion;
				kOpinion.m_iValue = 0;
				kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_PAST_WAR_BAD");
				aOpinions.push_back(kOpinion);
			}
		}
	}

	if (iVisibleApproach != MAJOR_CIV_APPROACH_FRIENDLY) 
	{
		// land dispute
		iValue = pDiploAI->GetLandDisputeLevelScore(eWithPlayer);
		if (iValue < 0)
		{
			Opinion kOpinion;
			kOpinion.m_iValue = iValue;
			kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_NO_LAND_DISPUTE");
			aOpinions.push_back(kOpinion);
		}
		else if (iValue > 0)
		{
			Opinion kOpinion;
			kOpinion.m_iValue = iValue;
			kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_LAND_DISPUTE");
			aOpinions.push_back(kOpinion);
		}

		// wonder dispute
		iValue = pDiploAI->GetWonderDisputeLevelScore(eWithPlayer);
		if (iValue != 0)
		{
			Opinion kOpinion;
			kOpinion.m_iValue = iValue;
			kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_WONDER_DISPUTE");
			aOpinions.push_back(kOpinion);
		}

		// minor civ dispute
		iValue = pDiploAI->GetMinorCivDisputeLevelScore(eWithPlayer);
		if (iValue != 0)
		{
			Opinion kOpinion;
			kOpinion.m_iValue = iValue;
			kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_MINOR_CIV_DISPUTE");
			aOpinions.push_back(kOpinion);
		}

		// warmonger dispute
		iValue = pDiploAI->GetWarmongerThreatScore(eWithPlayer);
		if (iValue != 0)
		{
			Opinion kOpinion;
			kOpinion.m_iValue = iValue;
			CvString str;
			
			if (pDiploAI->GetWarmongerThreat(eWithPlayer) == THREAT_CRITICAL)
			{
				str = Localization::Lookup("TXT_KEY_DIPLO_WARMONGER_THREAT_CRITICAL").toUTF8();
			}
			else if (pDiploAI->GetWarmongerThreat(eWithPlayer) == THREAT_SEVERE)
			{
				str = Localization::Lookup("TXT_KEY_DIPLO_WARMONGER_THREAT_SEVERE").toUTF8();
			}
			else if (pDiploAI->GetWarmongerThreat(eWithPlayer) == THREAT_MAJOR)
			{
				str = Localization::Lookup("TXT_KEY_DIPLO_WARMONGER_THREAT_MAJOR").toUTF8();
			}
			else 
			{
				str = Localization::Lookup("TXT_KEY_DIPLO_WARMONGER_THREAT_MINOR").toUTF8();
			}

			if (pDiploAI->GetWarmongerHate() >= 7)
			{
				str += " ";
				str += Localization::Lookup("TXT_KEY_WARMONGER_HATE_HIGH").toUTF8();
			}
			else if (pDiploAI->GetWarmongerHate() >= 5)
			{
				str += " ";
				str += Localization::Lookup("TXT_KEY_WARMONGER_HATE_MID").toUTF8();
			}
			else 
			{
				str += " ";
				str += Localization::Lookup("TXT_KEY_WARMONGER_HATE_LOW").toUTF8();
			}

			kOpinion.m_str = str;

			aOpinions.push_back(kOpinion);
		}
	}

	if (iVisibleApproach == MAJOR_CIV_APPROACH_AFRAID)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = 0;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_AFRAID");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetCiviliansReturnedToMeScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_CIVILIANS_RETURNED");
		aOpinions.push_back(kOpinion);
	}
	
	iValue = pDiploAI->GetLandmarksBuiltForMeScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_LANDMARKS_BUILT");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetResurrectedScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_RESURRECTED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetLiberatedCitiesScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_CITIES_LIBERATED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetEmbassyScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_HAS_EMBASSY");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetForgaveForSpyingScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_FORGAVE_FOR_SPYING");
		aOpinions.push_back(kOpinion);
	}
	
	iValue = pDiploAI->GetNoSetterRequestScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_NO_SETTLE_ASKED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetStopSpyingRequestScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_STOP_SPYING_ASKED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetDemandEverMadeScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_TRADE_DEMAND");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetTimesCultureBombedScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_CULTURE_BOMB");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetReligiousConversionPointsScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_RELIGIOUS_CONVERSIONS");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetHasAdoptedHisReligionScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_ADOPTING_MY_RELIGION");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetHasAdoptedMyReligionScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_ADOPTING_HIS_RELIGION");
		aOpinions.push_back(kOpinion);
	}
	
	iValue = pDiploAI->GetSameLatePoliciesScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_SAME_LATE_POLICY_TREES");
		PolicyBranchTypes eBranch = pkPlayer->GetPlayerPolicies()->GetLateGamePolicyTree();
		CvPolicyBranchEntry* pkBranch = (eBranch != NO_POLICY_BRANCH_TYPE) ? GC.getPolicyBranchInfo(eBranch) : NULL;
		if (pkBranch != NULL)
		{
			kOpinion.m_str << pkBranch->GetDescription();
			aOpinions.push_back(kOpinion);
		}
	}

	iValue = pDiploAI->GetDifferentLatePoliciesScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_DIFFERENT_LATE_POLICY_TREES");
		PolicyBranchTypes eTheirBranch = pkPlayer->GetPlayerPolicies()->GetLateGamePolicyTree();
		PolicyBranchTypes eMyBranch = GET_PLAYER(eWithPlayer).GetPlayerPolicies()->GetLateGamePolicyTree();
		CvPolicyBranchEntry* pkTheirBranch = (eTheirBranch != NO_POLICY_BRANCH_TYPE) ? GC.getPolicyBranchInfo(eTheirBranch) : NULL;
		CvPolicyBranchEntry* pkMyBranch = (eMyBranch != NO_POLICY_BRANCH_TYPE) ? GC.getPolicyBranchInfo(eMyBranch) : NULL;
		if (pkMyBranch != NULL && pkTheirBranch != NULL)
		{
			kOpinion.m_str << pkMyBranch->GetDescription();
			kOpinion.m_str << pkTheirBranch->GetDescription();
			aOpinions.push_back(kOpinion);
		}
	}

	iValue = pDiploAI->GetTimesRobbedScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_CAUGHT_STEALING");
		aOpinions.push_back(kOpinion);
	}

	// Almaty CSUA: neutral trade-route plundering (decays 1/turn, never reset)
	iValue = pDiploAI->GetCSUAPlunderedTradeRouteScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_CSUA_PLUNDERED_TRADE_ROUTE");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetTimesIntrigueSharedScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_SHARED_INTRIGUE");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetBrokenMilitaryPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_MILITARY_PROMISE");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetBrokenMilitaryPromiseWithAnybodyScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_MILITARY_PROMISE_BROKEN_WITH_OTHERS");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetIgnoredMilitaryPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_MILITARY_PROMISE_IGNORED");
		aOpinions.push_back(kOpinion);
	}
	
	iValue = pDiploAI->GetBrokenExpansionPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_EXPANSION_PROMISE");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetIgnoredExpansionPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_EXPANSION_PROMISE_IGNORED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetBrokenBorderPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_BORDER_PROMISE");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetIgnoredBorderPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_BORDER_PROMISE_IGNORED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetBrokenAttackCityStatePromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_CITY_STATE_PROMISE");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetBrokenAttackCityStatePromiseWithAnybodyScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_CITY_STATE_PROMISE_BROKEN_WITH_OTHERS");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetIgnoredAttackCityStatePromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_CITY_STATE_PROMISE_IGNORED");
		aOpinions.push_back(kOpinion);
	}
	
	iValue = pDiploAI->GetBrokenBullyCityStatePromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_BULLY_CITY_STATE_PROMISE_BROKEN");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetIgnoredBullyCityStatePromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_BULLY_CITY_STATE_PROMISE_IGNORED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetBrokenNoConvertPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_NO_CONVERT_PROMISE_BROKEN");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetIgnoredNoConvertPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_NO_CONVERT_PROMISE_IGNORED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetBrokenNoDiggingPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_NO_DIG_PROMISE_BROKEN");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetIgnoredNoDiggingPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_NO_DIG_PROMISE_IGNORED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetBrokenSpyPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_SPY_PROMISE_BROKEN");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetIgnoredSpyPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_SPY_PROMISE_IGNORED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetBrokenCoopWarPromiseScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_COOP_WAR_PROMISE");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetWeBreakOurComplianceScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_BREAK_COMPLIANCE");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetAngryAboutProtectedMinorKilledScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_PROTECTED_MINORS_KILLED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetAngryAboutProtectedMinorAttackedScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_PROTECTED_MINORS_ATTACKED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetAngryAboutProtectedMinorBulliedScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_PROTECTED_MINORS_BULLIED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetAngryAboutSidedWithProtectedMinorScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_SIDED_WITH_MINOR");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetDOFAcceptedScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_DOF");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetDOFWithAnyFriendScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_MUTUAL_DOF");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetDOFWithAnyEnemyScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_HUMAN_DOF_WITH_ENEMY");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetMarriageAcceptedScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_MARRIAGE");
		aOpinions.push_back(kOpinion);
	}

	// TRAITOR BEGIN
	{
		iValue = 0;
		Localization::String str;
		int iTempValue;

		iTempValue = pDiploAI->GetFriendDenouncementScore(eWithPlayer);
		if (iTempValue > iValue)
		{
			iValue = iTempValue;
			str = Localization::Lookup("TXT_KEY_DIPLO_DENOUNCED_BY_PEOPLE_WE_TRUST_MORE");
		}

		iTempValue = pDiploAI->GetWeDenouncedFriendScore(eWithPlayer);
		if (iTempValue > iValue)
		{
			iValue = iTempValue;
			str = Localization::Lookup("TXT_KEY_DIPLO_HUMAN_DENOUNCED_FRIENDS");
		}

		iTempValue = pDiploAI->GetFriendDenouncedUsScore(eWithPlayer);
		if (iTempValue > iValue)
		{
			iValue = iTempValue;
			str = Localization::Lookup("TXT_KEY_DIPLO_HUMAN_FRIEND_DENOUNCED");
		}

		iTempValue = pDiploAI->GetWeDeclaredWarOnFriendScore(eWithPlayer);
		if (iTempValue > iValue)
		{
			iValue = iTempValue;
			str = Localization::Lookup("TXT_KEY_DIPLO_HUMAN_DECLARED_WAR_ON_FRIENDS");
		}

		iTempValue = pDiploAI->GetFriendDeclaredWarOnUsScore(eWithPlayer);
		if (iTempValue > iValue)
		{
			iValue = iTempValue;
			str = Localization::Lookup("TXT_KEY_DIPLO_HUMAN_FRIEND_DECLARED_WAR");
		}

		if (iValue != 0)
		{
			Opinion kOpinion;
			kOpinion.m_iValue = iValue;
			kOpinion.m_str = str;
			aOpinions.push_back(kOpinion);
		}
	}
	// TRAITOR END

	//iValue = pDiploAI->GetRequestsRefusedScore(eWithPlayer);
	//if (iValue != 0)
	//{
	//	Opinion kOpinion;
	//	kOpinion.m_iValue = iValue;
	//	kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_REFUSED_REQUESTS");
	//	aOpinions.push_back(kOpinion);
	//}

	iValue = pDiploAI->GetDenouncedUsScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_DENOUNCED_BY_US");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetDenouncedThemScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_DENOUNCED_BY_THEM");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetDenouncedFriendScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_HUMAN_DENOUNCED_FRIEND");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetDenouncedEnemyScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_MUTUAL_ENEMY");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetRecklessExpanderScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_RECKLESS_EXPANDER");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetRecentTradeScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_TRADE_PARTNER");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetCommonFoeScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_COMMON_FOE");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetRecentAssistScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		if (iValue > 0)
		{
			kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_REFUSED_REQUESTS");
		}
		else if (iValue < 0)
		{
			kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_ASSISTANCE_TO_THEM");
		}
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetNukedByScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_NUKED");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetCapitalCapturedByScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_CAPTURED_CAPITAL");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetReligionCapturedByScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_CAPTURED_RELIGION");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetGaveAssistanceToScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_ASSISTANCE_FROM_THEM");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetPaidTributeToScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_PAID_TRIBUTE");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetLikedTheirProposalScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_LIKED_OUR_PROPOSAL");
		aOpinions.push_back(kOpinion);
	}
	
	iValue = pDiploAI->GetDislikedTheirProposalScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_DISLIKED_OUR_PROPOSAL");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetSupportedMyProposalScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_SUPPORTED_THEIR_PROPOSAL");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetFoiledMyProposalScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_FOILED_THEIR_PROPOSAL");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetSupportedMyHostingScore(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_DIPLO_SUPPORTED_THEIR_HOSTING");
		aOpinions.push_back(kOpinion);
	}

#if defined(MOD_EVENTS_DIPLO_MODIFIERS)
	iValue = pDiploAI->GetDiploModifiers(eWithPlayer, aOpinions);
#else
	iValue = pDiploAI->GetScenarioModifier1(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_SPECIFIC_DIPLO_STRING_1");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetScenarioModifier2(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_SPECIFIC_DIPLO_STRING_2");
		aOpinions.push_back(kOpinion);
	}

	iValue = pDiploAI->GetScenarioModifier3(eWithPlayer);
	if (iValue != 0)
	{
		Opinion kOpinion;
		kOpinion.m_iValue = iValue;
		kOpinion.m_str = Localization::Lookup("TXT_KEY_SPECIFIC_DIPLO_STRING_3");
		aOpinions.push_back(kOpinion);
	}
#endif

	std::stable_sort(aOpinions.begin(), aOpinions.end(), OpinionEval());

	lua_createtable(L, 0, 0);
	int index = 1;
	std::string strOutput;
	const char* strEmpty = "";
	std::string strEndColor = "[ENDCOLOR]";
	size_t EndColorFound;
	std::string strColorPrefix = "[COLOR_";
	size_t BeginColorPrefixFound;
	std::string strColorSuffix = "]";
	size_t BeginColorSuffixFound;
	std::string strFullPositiveColor = "[COLOR_POSITIVE_TEXT]";
	std::string strPartialPositiveColor = "[COLOR_FADING_POSITIVE_TEXT]";
	std::string strNeutralColor = "[COLOR_GREY]";
	std::string strPartialNegativeColor = "[COLOR_FADING_NEGATIVE_TEXT]";
	std::string strFullNegativeColor = "[COLOR_NEGATIVE_TEXT]";

	for (uint ui = 0; ui < aOpinions.size(); ui++)
	{
		strOutput = aOpinions[ui].m_str.toUTF8();

		EndColorFound = strOutput.rfind(strEndColor);
		if (EndColorFound != string::npos)
		{
			strOutput.replace(EndColorFound, strEndColor.length(), strEmpty);
		}

		BeginColorPrefixFound = strOutput.find(strColorPrefix);
		if (BeginColorPrefixFound != string::npos)
		{
			BeginColorSuffixFound = strOutput.find(strColorSuffix);
			if (BeginColorSuffixFound != string::npos)
			{
				strOutput.erase(BeginColorPrefixFound, (BeginColorSuffixFound - BeginColorPrefixFound) + 1);
			}
		}

		if (aOpinions[ui].m_iValue > 10)
		{
			strOutput.insert(0, strFullNegativeColor);
		}
		else if (aOpinions[ui].m_iValue > 0)
		{
			strOutput.insert(0, strPartialNegativeColor);
		}
		else if (aOpinions[ui].m_iValue == 0)
		{
			strOutput.insert(0, strNeutralColor);
		}
		else if (aOpinions[ui].m_iValue >= -10)
		{
			strOutput.insert(0, strPartialPositiveColor);
		}
		else if (aOpinions[ui].m_iValue < -10)
		{
			strOutput.insert(0, strFullPositiveColor);
		}
#if defined(MOD_DIPLOMACY_BY_NUMBERS)
		if(MOD_DIPLOMACY_BY_NUMBERS)
		{
			CvString strTemp;
			// Reverse the value of the opinion so as to not confuse players
			strTemp.Format(" (%d)", -(aOpinions[ui].m_iValue));

			strOutput += strTemp;
		}
#endif
		strOutput += strEndColor;

		lua_pushstring(L, strOutput.c_str());
		lua_rawseti(L, -2, index);
		index++;
	}

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDealValue (lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvDeal* pkDeal = CvLuaDeal::GetInstance(L, 2);
	int iValueImOffering, iValueTheirOffering;
	lua_pushinteger(L, pkThisPlayer->GetDealAI()->GetDealValue(pkDeal, iValueImOffering, iValueTheirOffering, false));
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDealMyValue(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvDeal* pkDeal = CvLuaDeal::GetInstance(L, 2);
	int iValueImOffering, iValueTheyreOffering;
	pkThisPlayer->GetDealAI()->GetDealValue(pkDeal, iValueImOffering, iValueTheyreOffering, false);
	lua_pushinteger(L, iValueImOffering);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDealTheyreValue(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvDeal* pkDeal = CvLuaDeal::GetInstance(L, 2);
	int iValueImOffering, iValueTheyreOffering;
	pkThisPlayer->GetDealAI()->GetDealValue(pkDeal, iValueImOffering, iValueTheyreOffering, false);
	lua_pushinteger(L, iValueTheyreOffering);
	return 1;
}

//------------------------------------------------------------------------------
// Returns the AI's evaluation of a deal, exposed to the "Consult Diplomat"
// trade-screen feature. Must be called on the AI player that the human is dealing with.
// Returns a table:
//   iTotalValueToMe         - net value of the deal to the AI (positive = AI gains)
//   iValueImOffering        - total value of what the AI is giving away
//   iValueTheyreOffering    - total value of what the AI is receiving
//   iAmountOverWeWillRequest - upper accept threshold: AI accepts while iTotalValueToMe <= this
//   iAmountUnderWeWillOffer  - lower accept threshold: AI accepts while iTotalValueToMe >= this
//   bCantMatchOffer          - true if the AI currently wants more than we can give
//   bAcceptable              - whether the AI would actually accept this exact deal right now
int CvLuaPlayer::lGetDiplomatTradeAdvice(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvDeal* pkDeal = CvLuaDeal::GetInstance(L, 2);

	int iTotalValueToMe = 0;
	int iValueImOffering = 0;
	int iValueTheyreOffering = 0;
	int iAmountOverWeWillRequest = 0;
	int iAmountUnderWeWillOffer = 0;
	bool bCantMatchOffer = false;
	bool bAcceptable = false;

	if (pkDeal)
	{
		PlayerTypes eOtherPlayer = pkDeal->GetOtherPlayer(pkThisPlayer->GetID());
		bAcceptable = pkThisPlayer->GetDealAI()->IsDealWithHumanAcceptable(pkDeal, eOtherPlayer,
			/*Passed by reference*/ iTotalValueToMe, iValueImOffering, iValueTheyreOffering,
			iAmountOverWeWillRequest, iAmountUnderWeWillOffer, bCantMatchOffer);

		// Mirror DoHumanOfferDealToThisAI: a deal that hands the AI more than it gives away is
		// accepted outright, even though it sits outside the normal accept band below.
		if (!bAcceptable && !pkDeal->IsPeaceTreatyTrade(eOtherPlayer) && iValueTheyreOffering > iValueImOffering)
		{
			bAcceptable = true;
		}
	}

	lua_createtable(L, 0, 7);
	lua_pushinteger(L, iTotalValueToMe);
	lua_setfield(L, -2, "iTotalValueToMe");
	lua_pushinteger(L, iValueImOffering);
	lua_setfield(L, -2, "iValueImOffering");
	lua_pushinteger(L, iValueTheyreOffering);
	lua_setfield(L, -2, "iValueTheyreOffering");
	lua_pushinteger(L, iAmountOverWeWillRequest);
	lua_setfield(L, -2, "iAmountOverWeWillRequest");
	lua_pushinteger(L, iAmountUnderWeWillOffer);
	lua_setfield(L, -2, "iAmountUnderWeWillOffer");
	lua_pushboolean(L, bCantMatchOffer);
	lua_setfield(L, -2, "bCantMatchOffer");
	lua_pushboolean(L, bAcceptable);
	lua_setfield(L, -2, "bAcceptable");

	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lMayNotAnnex(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	lua_pushboolean(L, pkThisPlayer->GetPlayerTraits()->IsNoAnnexing());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetEspionageCityStatus(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();

	lua_createtable(L, 0, 0);
	int index = 1;

	// first pass to get the largest base potential available
	int iLargestBasePotential = 0;
	for(int i = 0; i < MAX_PLAYERS; ++i)
	{
		const PlayerTypes ePlayer(static_cast<PlayerTypes>(i));
		CvPlayerAI& kPlayer = GET_PLAYER(ePlayer);

		if(!kPlayer.isAlive() || kPlayer.isBarbarian())
		{
			continue;
		}

		int iLoop = 0;
		for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if(pkPlayerEspionage->CanEverMoveSpyTo(pCity))
			{
				CvCityEspionage* pCityEspionage = pCity->GetCityEspionage();
				int iPotential = 0;
				if (pCity->getOwner() == pkThisPlayer->GetID())
				{
					iPotential = pkPlayerEspionage->CalcPerTurn(SPY_STATE_GATHERING_INTEL, pCity, -1);
				}
				else
				{
					iPotential = pCityEspionage->m_aiLastBasePotential[pkThisPlayer->GetID()];
				}

				if (iPotential > iLargestBasePotential)
				{
					iLargestBasePotential = iPotential;
				}
			}
		}
	}

	// second pass to set the values
	for(int i = 0; i < MAX_PLAYERS; ++i)
	{
		const PlayerTypes ePlayer(static_cast<PlayerTypes>(i));
		CvPlayerAI& kPlayer = GET_PLAYER(ePlayer);

		if(!kPlayer.isAlive() || kPlayer.isBarbarian())
		{
			continue;
		}

		int iLoop = 0;
		for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if(pkPlayerEspionage->CanEverMoveSpyTo(pCity))
			{
				CvCityEspionage* pCityEspionage = pCity->GetCityEspionage();
				lua_createtable(L, 0, 0);
				const int t = lua_gettop(L);

				lua_pushinteger(L, kPlayer.GetID());
				lua_setfield(L, t, "PlayerID");

				lua_pushinteger(L, pCity->GetID());
				lua_setfield(L, t, "CityID");

				lua_pushinteger(L, pCity->getX());
				lua_setfield(L, t, "CityX");

				lua_pushinteger(L, pCity->getY());
				lua_setfield(L, t, "CityY");

				lua_pushinteger(L, kPlayer.getCivilizationType());
				lua_setfield(L, t, "CivilizationType");

				lua_pushinteger(L, kPlayer.getTeam());
				lua_setfield(L, t, "Team");

				CvString strName = pCity->getNameKey();
				lua_pushstring(L, strName.c_str());
				lua_setfield(L, t, "Name");

				lua_pushinteger(L, pCity->getPopulation());
				lua_setfield(L, t, "Population");

				if(pCity->getOwner() == pkThisPlayer->GetID())
				{
					int iRate = pkPlayerEspionage->CalcPerTurn(SPY_STATE_GATHERING_INTEL, pCity, -1);
					lua_pushinteger(L, iRate);
				}
				else
				{
					lua_pushinteger(L, pCityEspionage->m_aiLastPotential[pkThisPlayer->GetID()]);
				}
				lua_setfield(L, t, "Potential");

				if (pCity->getOwner() == pkThisPlayer->GetID())
				{
					lua_pushinteger(L, pkPlayerEspionage->CalcPerTurn(SPY_STATE_GATHERING_INTEL, pCity, -1));
				}
				else
				{
					lua_pushinteger(L,  pCityEspionage->m_aiLastBasePotential[pkThisPlayer->GetID()]);
				}
				lua_setfield(L, t, "BasePotential");

				lua_pushinteger(L, iLargestBasePotential);
				lua_setfield(L, t, "LargestBasePotential");

				lua_rawseti(L, -2, index++);
			}
		}
	}

	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumSpies(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();

	const int lNumSpies = (pkPlayerEspionage != NULL)? pkPlayerEspionage->GetNumSpies() : 0;

	lua_pushinteger(L, lNumSpies);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSpyPoints(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);

	lua_pushinteger(L, pkThisPlayer->GetSpyPoints());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSpyPointsThreshold(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);

	lua_pushinteger(L, pkThisPlayer->GetSpyPointsThreshold());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSpyPointsCreated(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);

	lua_pushinteger(L, pkThisPlayer->GetSpyPointsCreated());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetSpyPointsPerTurn(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);

	lua_pushinteger(L, pkThisPlayer->GetSpyPointsPerTurn());
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumUnassignedSpies(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();

	const int lNumSpies = (pkPlayerEspionage != NULL)? pkPlayerEspionage->GetNumUnassignedSpies() : 0;

	lua_pushinteger(L, lNumSpies);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetEspionageSpies(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();

	lua_createtable(L, 0, 0);
	int index = 1;

	for(uint uiSpy = 0; uiSpy < pkPlayerEspionage->m_aSpyList.size(); ++uiSpy)
	{
		CvEspionageSpy* pSpy = &(pkPlayerEspionage->m_aSpyList[uiSpy]);

		lua_createtable(L, 0, 0);
		const int t = lua_gettop(L);

		lua_pushinteger(L, uiSpy);
		lua_setfield(L, t, "AgentID");

		lua_pushinteger(L, pSpy->m_iCityX);
		lua_setfield(L, t, "CityX");

		lua_pushinteger(L, pSpy->m_iCityY);
		lua_setfield(L, t, "CityY");

#if defined(MOD_BUGFIX_SPY_NAMES)
		const char* szSpyName = pSpy->GetSpyName(pkThisPlayer);
#else
		const char* szSpyName = pkThisPlayer->getCivilizationInfo().getSpyNames(pSpy->m_iName);
#endif
		lua_pushstring(L, szSpyName);
		lua_setfield(L, t, "Name");

		switch(pSpy->m_eRank)
		{
		case SPY_RANK_RECRUIT:
			lua_pushstring(L, "TXT_KEY_SPY_RANK_0");
			break;
		case SPY_RANK_AGENT:
			lua_pushstring(L, "TXT_KEY_SPY_RANK_1");
			break;
		case SPY_RANK_SPECIAL_AGENT:
			lua_pushstring(L, "TXT_KEY_SPY_RANK_2");
			break;
		// SP: the master spy rank is handed out by the "capture an original capital" quest reward
		case SPY_RANK_MASTER_SPY:
			lua_pushstring(L, "TXT_KEY_SPY_RANK_3");
			break;
		default:
			CvAssertMsg(false, "pSpy->m_eRank not in case statement");
			// Always push something - lua_setfield below pops the stack, so leaving the value
			// unpushed would unbalance the stack and corrupt every later field of this spy
			lua_pushstring(L, "");
			break;
		}
		lua_setfield(L, t, "Rank");

		switch(pSpy->m_eSpyState)
		{
		case SPY_STATE_UNASSIGNED:
			lua_pushstring(L, "TXT_KEY_SPY_STATE_UNASSIGNED");
			break;
		case SPY_STATE_TRAVELLING:
			lua_pushstring(L, "TXT_KEY_SPY_STATE_TRAVELLING");
			break;
		case SPY_STATE_SURVEILLANCE:
			lua_pushstring(L, "TXT_KEY_SPY_STATE_SURVEILLANCE");
			break;
		case SPY_STATE_GATHERING_INTEL:
			lua_pushstring(L, "TXT_KEY_SPY_STATE_GATHERING_INTEL");
			break;
		case SPY_STATE_RIG_ELECTION:
			lua_pushstring(L, "TXT_KEY_SPY_STATE_RIGGING_ELECTION");
			break;
		case SPY_STATE_COUNTER_INTEL:
			lua_pushstring(L, "TXT_KEY_SPY_STATE_COUNTER_INTEL");
			break;
		case SPY_STATE_DEAD:
			lua_pushstring(L, "TXT_KEY_SPY_STATE_DEAD");
			break;
		case SPY_STATE_MAKING_INTRODUCTIONS:
			lua_pushstring(L, "TXT_KEY_SPY_STATE_MAKING_INTRODUCTIONS");
			break;
		case SPY_STATE_SCHMOOZE:
			lua_pushstring(L, "TXT_KEY_SPY_STATE_SCHMOOZING");
			break;
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_ESPIONAGE)
		case SPY_STATE_TERMINATED:
			lua_pushstring(L, "TXT_KEY_SPY_STATE_TERMINATED");
			break;
#endif
		default:
			CvAssertMsg(false, "pSpy->m_eSpyState not in case statement");
			// Same stack balance requirement as the rank switch above
			lua_pushstring(L, "");
			break;
		}
		lua_setfield(L, t, "State");

		lua_pushinteger(L, pkPlayerEspionage->GetTurnsUntilStateComplete(uiSpy));
		lua_setfield(L, t, "TurnsLeft");

		lua_pushinteger(L, pkPlayerEspionage->GetPercentOfStateComplete(uiSpy));
		lua_setfield(L, t, "PercentComplete");

		lua_pushboolean(L, pkPlayerEspionage->HasEstablishedSurveillance(uiSpy));
		lua_setfield(L, t, "EstablishedSurveillance");

		lua_pushboolean(L, pkPlayerEspionage->IsDiplomat(uiSpy));
		lua_setfield(L, t, "IsDiplomat");

#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_ESPIONAGE)
		lua_pushboolean(L, pSpy->m_bPassive);
		lua_setfield(L, t, "Passive");
#endif
		// SP: expose the Master Spy promotion conditions so the UI can show per-spy progress
		lua_pushboolean(L, pSpy->m_bHasStolenTech);
		lua_setfield(L, t, "HasStolenTech");

		lua_pushboolean(L, pSpy->m_bHasKilledSpy);
		lua_setfield(L, t, "HasKilledSpy");

		lua_pushboolean(L, pSpy->m_bHasCoupSuccess);
		lua_setfield(L, t, "HasCoupSuccess");

		lua_rawseti(L, -2, index++);
	}
	return 1;
}
#if defined(MOD_API_LUA_EXTENSIONS) && defined(MOD_API_ESPIONAGE)
//------------------------------------------------------------------------------
int CvLuaPlayer::lEspionageCreateSpy(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	pkPlayer->GetEspionage()->CreateSpy();

	return 0;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lEspionagePromoteSpy(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iSpyIndex = lua_tointeger(L, 2);
	pkPlayer->GetEspionage()->LevelUpSpy(iSpyIndex);

	return 0;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lEspionageSetPassive(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iSpyIndex = lua_tointeger(L, 2);
	bool bPassive = lua_toboolean(L, 3);
	pkPlayer->GetEspionage()->SetPassive(iSpyIndex, bPassive);

	return 0;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lEspionageSetOutcome(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iSpyIndex = lua_tointeger(L, 2);
	int iSpyResult = lua_tointeger(L, 3);
	bool bAffectsDiplomacy = lua_toboolean(L, 4);
	pkPlayer->GetEspionage()->SetOutcome(iSpyIndex, iSpyResult, bAffectsDiplomacy);

	return 0;
}
#endif
//------------------------------------------------------------------------------
int CvLuaPlayer::lHasSpyEstablishedSurveillance(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iSpyIndex = lua_tointeger(L, 2);
	bool bSurveillance = pkPlayer->GetEspionage()->HasEstablishedSurveillance(iSpyIndex);

	lua_pushboolean(L, bSurveillance);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsSpyDiplomat(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iSpyIndex = lua_tointeger(L, 2);
	bool bIsDiplomat = pkPlayer->GetEspionage()->IsDiplomat(iSpyIndex);

	lua_pushboolean(L, bIsDiplomat);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lIsSpySchmoozing(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iSpyIndex = lua_tointeger(L, 2);
	bool bIsDiplomat = pkPlayer->GetEspionage()->IsSchmoozing(iSpyIndex);

	lua_pushboolean(L, bIsDiplomat);
	return 1;	
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lCanSpyStageCoup(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iSpyIndex = lua_tointeger(L, 2);
	bool bCanStageCoup = pkPlayer->GetEspionage()->CanStageCoup(iSpyIndex);

	lua_pushboolean(L, bCanStageCoup);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetAvailableSpyRelocationCities(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();

	uint uiSpyIndex = luaL_checkinteger(L, 2);

	lua_createtable(L, 0, 0);
	int index = 1;

	for(int i = 0; i < MAX_CIV_PLAYERS; ++i)
	{
		const PlayerTypes ePlayer(static_cast<PlayerTypes>(i));
		CvPlayerAI& kPlayer = GET_PLAYER(ePlayer);

		if(kPlayer.isAlive())
		{
			int iLoop = 0;
			// Just find first coastal city
			for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
			{
				if(pkPlayerEspionage->CanMoveSpyTo(pCity, uiSpyIndex, false))
				{
					lua_createtable(L, 0, 0);
					const int t = lua_gettop(L);

					lua_pushinteger(L, kPlayer.GetID());
					lua_setfield(L, t, "PlayerID");

					lua_pushinteger(L, pCity->GetID());
					lua_setfield(L, t, "CityID");

					lua_pushinteger(L, kPlayer.getCivilizationType());
					lua_setfield(L, t, "CivilizationType");

					lua_pushinteger(L, kPlayer.getTeam());
					lua_setfield(L, t, "Team");

					CvString strName = pCity->getName();
					lua_pushstring(L, strName.c_str());
					lua_setfield(L, t, "Name");

					lua_pushinteger(L, pCity->getPopulation());
					lua_setfield(L, t, "Population");

					//TODO: Replace temp 99 w/ City Potential Espionage Value.
					lua_pushinteger(L, 99);
					lua_setfield(L, t, "Potential");

					lua_rawseti(L, -2, index++);
				}
			}
		}
	}

	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetNumTechsToSteal(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();

	int iPlayer = lua_tointeger(L, 2);
	CvAssertMsg(iPlayer >= 0 && iPlayer < MAX_MAJOR_CIVS, "iPlayer out of bounds");
	PlayerTypes ePlayer = (PlayerTypes)iPlayer;
	lua_pushinteger(L, pkPlayerEspionage->GetNumTechsToSteal(ePlayer));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetEspionageGatheringIntelInfo(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	int iSpyIndex = lua_tointeger(L, 2);

	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();
	CvCity* pCity = pkPlayerEspionage->GetCityWithSpy(iSpyIndex);
	if(pCity == NULL)
	{
		lua_pushnil(L);
		return 1;
	}

	SpyGatheringIntelInfo kInfo;
	pkPlayerEspionage->CalcGatheringIntelPerTurn(pCity, iSpyIndex, &kInfo);

	lua_createtable(L, 0, 0);
	const int t = lua_gettop(L);

	lua_pushinteger(L, kInfo.iBaseRate);
	lua_setfield(L, t, "iBaseRate");

	lua_pushinteger(L, kInfo.iCityMod);
	lua_setfield(L, t, "iCityMod");

	lua_pushinteger(L, kInfo.iPlayerMod);
	lua_setfield(L, t, "iPlayerMod");

	lua_pushinteger(L, kInfo.iTheirPolicyMod);
	lua_setfield(L, t, "iTheirPolicyMod");

	lua_pushinteger(L, kInfo.iMyPolicyMod);
	lua_setfield(L, t, "iMyPolicyMod");

	lua_pushinteger(L, kInfo.iCSUAMod);
	lua_setfield(L, t, "iCSUAMod");

	lua_pushinteger(L, kInfo.iSpyRank);
	lua_setfield(L, t, "iSpyRank");

	lua_pushinteger(L, kInfo.iSpyRankMod);
	lua_setfield(L, t, "iSpyRankMod");

	lua_pushinteger(L, kInfo.iSpeedMod);
	lua_setfield(L, t, "iSpeedMod");

	lua_pushinteger(L, kInfo.iResult);
	lua_setfield(L, t, "iResult");

	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetIntrigueMessages(lua_State* L)
{
	lua_createtable(L, 0, 0);
	int index = 1;

	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();

	for(int i = pkPlayerEspionage->m_aIntrigueNotificationMessages.size(); i > 0; i--)
	{
		lua_createtable(L, 0, 0);
		const int t = lua_gettop(L);

		Localization::String strIntrigueMessage = pkPlayerEspionage->GetIntrigueMessage(i - 1);
		const char* szIntrigueMessage = strIntrigueMessage.toUTF8();
		lua_pushstring(L, szIntrigueMessage);
		lua_setfield(L, t, "String");
		lua_pushinteger(L, pkPlayerEspionage->m_aIntrigueNotificationMessages[i - 1].m_iTurnNum);
		lua_setfield(L, t, "Turn");
		lua_pushinteger(L, pkPlayerEspionage->m_aIntrigueNotificationMessages[i - 1].m_eDiscoveringPlayer);
		lua_setfield(L, t, "DiscoveringPlayer");
		const char* szIntrigueSpy = pkPlayerEspionage->m_aIntrigueNotificationMessages[i - 1].m_strSpyName.c_str();
		lua_pushstring(L, szIntrigueSpy);
		lua_setfield(L, t, "SpyName");

		lua_rawseti(L, -2, index++);
	}

	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lHasRecentIntrigueAbout(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();

	int iPlayer = lua_tointeger(L, 2);
	CvAssertMsg(iPlayer >= 0 && iPlayer < MAX_MAJOR_CIVS, "iPlayer out of bounds");
	PlayerTypes ePlayer = (PlayerTypes)iPlayer;
	lua_pushboolean(L, pkPlayerEspionage->HasRecentIntrigueAbout(ePlayer));

	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetRecentIntrigueInfo(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();

	int iPlayer = lua_tointeger(L, 2);
	CvAssertMsg(iPlayer >= 0 && iPlayer < MAX_MAJOR_CIVS, "iPlayer out of bounds");
	PlayerTypes eTargetPlayer = (PlayerTypes)iPlayer;
	IntrigueNotificationMessage* pNotificationMessage = pkPlayerEspionage->GetRecentIntrigueInfo(eTargetPlayer);

	PlayerTypes ePlotter = NO_PLAYER;
	CvIntrigueType eIntrigueType = NUM_INTRIGUE_TYPES;
	if (pNotificationMessage)
	{
		ePlotter = pNotificationMessage->m_eSourcePlayer;
		eIntrigueType = (CvIntrigueType)pNotificationMessage->m_iIntrigueType;
	}

	lua_pushinteger(L, ePlotter);
	lua_pushinteger(L, eIntrigueType);

	return 2;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCoupChanceOfSuccess(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();
	CvCity* pkCity = CvLuaCity::GetInstance(L, 2);

	int iSpyIndex = pkPlayerEspionage->GetSpyIndexInCity(pkCity);
	CvAssertMsg(iSpyIndex >= 0, "iSpyIndex out of bounds");
	if(iSpyIndex < 0)
	{
		lua_pushinteger(L, 0);
		return 1;
	}

	lua_pushinteger(L, pkPlayerEspionage->GetCoupChanceOfSuccess(iSpyIndex));
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsMyDiplomatVisitingThem(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = pkPlayerEspionage->IsMyDiplomatVisitingThem(eOtherPlayer);
	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
int CvLuaPlayer::lIsOtherDiplomatVisitingMe(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);

	const bool bValue = pkPlayerEspionage->IsOtherDiplomatVisitingMe(eOtherPlayer);
	lua_pushboolean(L, bValue);
	return 1;
}
//------------------------------------------------------------------------------
// Returns the rank of our spy that is stationed as a diplomat in ePlayer's capital,
// or -1 if we have no diplomat stationed there. Used to gate the "Consult Diplomat" feature.
int CvLuaPlayer::lGetSpyRankVisitingThem(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();
	PlayerTypes eOtherPlayer = (PlayerTypes) lua_tointeger(L, 2);
	bool bIncludeTravelling = lua_toboolean(L, 3);

	int iRank = -1;
	if (pkPlayerEspionage)
	{
		iRank = pkPlayerEspionage->GetSpyRankVisitingThem(eOtherPlayer, bIncludeTravelling);
	}

	lua_pushinteger(L, iRank);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lHasDiplomacyBargainBuff(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();
	PlayerTypes eTargetPlayer = (PlayerTypes) lua_tointeger(L, 2);

	bool bHasBuff = false;
	if (pkPlayerEspionage)
	{
		bHasBuff = pkPlayerEspionage->HasDiplomacyBargainBuff(eTargetPlayer);
	}

	lua_pushboolean(L, bHasBuff);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDiplomacyBargainCooldown(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();
	PlayerTypes eTargetPlayer = (PlayerTypes) lua_tointeger(L, 2);

	int iCooldown = 0;
	if (pkPlayerEspionage)
	{
		iCooldown = pkPlayerEspionage->GetDiplomacyBargainCooldown(eTargetPlayer);
	}

	lua_pushinteger(L, iCooldown);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetDiplomacyBargainChance(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();
	PlayerTypes eTargetPlayer = (PlayerTypes) lua_tointeger(L, 2);

	int iChance = -1;
	if (pkPlayerEspionage)
	{
		iChance = pkPlayerEspionage->GetDiplomacyBargainChance(eTargetPlayer);
	}

	lua_pushinteger(L, iChance);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lTryDiplomacyBargain(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	CvPlayerEspionage* pkPlayerEspionage = pkThisPlayer->GetEspionage();
	PlayerTypes eTargetPlayer = (PlayerTypes) lua_tointeger(L, 2);

	int iResult = -2;
	if (pkPlayerEspionage)
	{
		iResult = pkPlayerEspionage->TryDiplomacyBargain(eTargetPlayer);
	}

	lua_pushinteger(L, iResult);
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetTradeRouteRange(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	const DomainTypes eDomain = (DomainTypes)lua_tointeger(L, 2);
	CvCity* pkCity = CvLuaCity::GetInstance(L, 3);

	CvPlayerTrade* pkPlayerTrade = pkThisPlayer->GetTrade();
	lua_pushinteger(L, pkPlayerTrade->GetTradeRouteRange(eDomain, pkCity));
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lCanCommitVote(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	const PlayerTypes eToPlayer = (PlayerTypes) lua_tointeger(L, 2);

	CvLeagueAI* pkPlayerLeagueAI = pkThisPlayer->GetLeagueAI();
	lua_pushboolean(L, pkPlayerLeagueAI->CanCommitVote(eToPlayer));
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lGetCommitVoteDetails(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	const PlayerTypes eToPlayer = (PlayerTypes) lua_tointeger(L, 2);

	CvLeagueAI* pkPlayerLeagueAI = pkThisPlayer->GetLeagueAI();
	lua_pushstring(L, pkPlayerLeagueAI->GetCommitVoteDetails(eToPlayer));
	return 1;
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lIsConnected(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isConnected);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lIsObserver(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::isObserver);
}

//------------------------------------------------------------------------------
int CvLuaPlayer::lHasTurnTimerExpired(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::hasTurnTimerExpired);
}

//-------------------------------------------------------------------------
int CvLuaPlayer::lHasUnitOfClassType(lua_State* L)
{
	CvPlayerAI* pkThisPlayer = GetInstance(L);
	
	UnitClassTypes eUnitClass = static_cast<UnitClassTypes>(luaL_checkint(L, 2));

	bool bResult = false;
	int iUnitLoop;
	CvUnit* pLoopUnit;

	for(pLoopUnit = pkThisPlayer->firstUnit(&iUnitLoop); pLoopUnit != NULL; pLoopUnit = pkThisPlayer->nextUnit(&iUnitLoop))
	{
		if(pLoopUnit != NULL && pLoopUnit->getUnitClassType() == eUnitClass)
		{
			bResult = true;
			break;
		}
	}

	lua_pushboolean(L, bResult);
	return 1;
}

//-------------------------------------------------------------------------
int CvLuaPlayer::lGetWarmongerPreviewString(lua_State* L)
{
	const PlayerTypes eOwner = (PlayerTypes) lua_tointeger(L, 2);
	const bool bIsCapital = luaL_optbool(L, 3, false);
	const PlayerTypes eConqueror = GC.getGame().getActivePlayer();
	lua_pushstring(L, CvDiplomacyAIHelpers::GetWarmongerPreviewString(eOwner, bIsCapital, eConqueror));
	return 1;
}

int CvLuaPlayer::lGetLiberationPreviewString(lua_State* L)
{
	const PlayerTypes eOriginalOwner = (PlayerTypes) lua_tointeger(L, 2);
	const bool bIsCapital = luaL_optbool(L, 3, false);
	const PlayerTypes eConqueror = GC.getGame().getActivePlayer();
	lua_pushstring(L, CvDiplomacyAIHelpers::GetLiberationPreviewString(eOriginalOwner, bIsCapital, eConqueror));
	return 1;
}

#if defined(MOD_API_LUA_EXTENSIONS)
//------------------------------------------------------------------------------
int CvLuaPlayer::lAddMessage(lua_State* L)
{
	SHOW_PLAYER_MESSAGE(GetInstance(L), lua_tostring(L, 2));
	return 0;
}
#endif

#ifdef MOD_API_RELIGION_EXTENSIONS
int CvLuaPlayer::lIsSecondReligionPantheon(lua_State* L)
{
	return BasicLuaMethod(L, &CvPlayerAI::IsSecondReligionPantheon);
}
#endif // MOD_API_RELIGION_EXTENSIONS

#ifdef MOD_GLOBAL_WAR_CASUALTIES
LUAAPIIMPL(Player, GetWarCasualtiesCounter)
LUAAPIIMPL(Player, ChangeWarCasualtiesCounter)
LUAAPIIMPL(Player, SetWarCasualtiesCounter)
LUAAPIIMPL(Player, CheckAndUpdateWarCasualtiesCounter)
#endif

#if defined(MOD_API_LUA_EXTENSIONS)
LUAAPIIMPL(Player, HasBelief)
LUAAPIIMPL(Player, HasBuilding)
LUAAPIIMPL(Player, HasBuildingClass)
LUAAPIIMPL(Player, HasAnyWonder)
LUAAPIIMPL(Player, HasWonder)
LUAAPIIMPL(Player, IsCivilization)
LUAAPIIMPL(Player, IsInEra)
LUAAPIIMPL(Player, HasReachedEra)
LUAAPIIMPL(Player, HasAnyNaturalWonder)
LUAAPIIMPL(Player, HasNaturalWonder)
// LUAAPIIMPL(Player, HasPolicy)
LUAAPIIMPL(Player, HasTenet)
LUAAPIIMPL(Player, HasPolicyBranch)
LUAAPIIMPL(Player, HasIdeology)
LUAAPIIMPL(Player, HasProject)
LUAAPIIMPL(Player, IsAtPeace)
LUAAPIIMPL(Player, IsAtPeaceAllMajors)
LUAAPIIMPL(Player, IsAtPeaceAllMinors)
LUAAPIIMPL(Player, IsAtPeaceWith)
LUAAPIIMPL(Player, IsAtWar)
LUAAPIIMPL(Player, IsAtWarAnyMajor)
LUAAPIIMPL(Player, IsAtWarAnyMinor)
LUAAPIIMPL(Player, IsAtWarWith)
LUAAPIIMPL(Player, HasPantheon)
LUAAPIIMPL(Player, HasAnyReligion)
LUAAPIIMPL(Player, HasReligion)
LUAAPIIMPL(Player, HasEnhancedReligion)
LUAAPIIMPL(Player, IsConnectedTo)
LUAAPIIMPL(Player, HasSpecialistSlot)
LUAAPIIMPL(Player, HasSpecialist)
LUAAPIIMPL(Player, HasTech)
LUAAPIIMPL(Player, HasAnyDomesticTradeRoute)
LUAAPIIMPL(Player, HasAnyInternationalTradeRoute)
LUAAPIIMPL(Player, HasAnyTradeRoute)
LUAAPIIMPL(Player, HasAnyTradeRouteWith)
LUAAPIIMPL(Player, HasUnit)
LUAAPIIMPL(Player, HasUnitClass)

LUAAPIIMPL(Player, HasTrait)
LUAAPIIMPL(Player, HasAnyHolyCity)
LUAAPIIMPL(Player, HasHolyCity)
LUAAPIIMPL(Player, HasCapturedHolyCity)
LUAAPIIMPL(Player, HasEmbassyWith)
LUAAPIIMPL(Player, DoForceDefPact)

LUAAPIIMPL(Player, CountAllFeature)
LUAAPIIMPL(Player, CountAllWorkedFeature)
LUAAPIIMPL(Player, CountAllImprovement)
LUAAPIIMPL(Player, CountAllWorkedImprovement)
LUAAPIIMPL(Player, CountAllPlotType)
LUAAPIIMPL(Player, CountAllWorkedPlotType)
LUAAPIIMPL(Player, CountAllResource)
LUAAPIIMPL(Player, CountAllWorkedResource)
LUAAPIIMPL(Player, CountAllTerrain)
LUAAPIIMPL(Player, CountAllWorkedTerrain)
#endif

#if defined(MOD_API_LUA_EXTENSIONS)
//-------------------------------------------------------------------------
int CvLuaPlayer::lGetActiveEconomicStrategies(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_createtable(L, 0, 0);
	
	if (!pkPlayer->isHuman())
	{
		const int t = lua_gettop(L);
		int idx = 1;

		CvEconomicAI* pEconomicAI = pkPlayer->GetEconomicAI();

		// Loop through all strategies
		for(int iStrategy = 0; iStrategy < pEconomicAI->GetEconomicAIStrategies()->GetNumEconomicAIStrategies(); iStrategy++)
		{
			if (pEconomicAI->IsUsingStrategy((EconomicAIStrategyTypes)iStrategy))
			{
				lua_pushinteger(L, iStrategy);
				lua_rawseti(L, t, idx++);
			}
		}
	}

	return 1;
}
//-------------------------------------------------------------------------
int CvLuaPlayer::lIsActiveEconomicStrategy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	EconomicAIStrategyTypes eStrategy = (EconomicAIStrategyTypes) lua_tointeger(L, 2);

	const int bResult = !pkPlayer->isHuman() && pkPlayer->GetEconomicAI()->IsUsingStrategy(eStrategy);
	lua_pushboolean(L, bResult);
	return 1;
}
//-------------------------------------------------------------------------
int CvLuaPlayer::lActivateEconomicStrategy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	EconomicAIStrategyTypes eStrategy = (EconomicAIStrategyTypes) lua_tointeger(L, 2);

	if (!pkPlayer->isHuman() && pkPlayer->GetEconomicAI()->IsUsingStrategy(eStrategy) == false)
	{
		pkPlayer->GetEconomicAI()->UseStrategy(eStrategy, true);
	}
	return 0;
}
//-------------------------------------------------------------------------
int CvLuaPlayer::lDeactivateEconomicStrategy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	EconomicAIStrategyTypes eStrategy = (EconomicAIStrategyTypes) lua_tointeger(L, 2);

	if (!pkPlayer->isHuman() && pkPlayer->GetEconomicAI()->IsUsingStrategy(eStrategy) == true)
	{
		pkPlayer->GetEconomicAI()->UseStrategy(eStrategy, false);
	}
	return 0;
}

//-------------------------------------------------------------------------
int CvLuaPlayer::lGetActiveMilitaryStrategies(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);

	lua_createtable(L, 0, 0);
	
	if (!pkPlayer->isHuman())
	{
		const int t = lua_gettop(L);
		int idx = 1;

		CvMilitaryAI* pMilitaryAI = pkPlayer->GetMilitaryAI();

		// Loop through all strategies
		for(int iStrategy = 0; iStrategy < pMilitaryAI->GetMilitaryAIStrategies()->GetNumMilitaryAIStrategies(); iStrategy++)
		{
			if (pMilitaryAI->IsUsingStrategy((MilitaryAIStrategyTypes)iStrategy))
			{
				lua_pushinteger(L, iStrategy);
				lua_rawseti(L, t, idx++);
			}
		}
	}

	return 1;
}
//-------------------------------------------------------------------------
int CvLuaPlayer::lIsActiveMilitaryStrategy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	MilitaryAIStrategyTypes eStrategy = (MilitaryAIStrategyTypes) lua_tointeger(L, 2);

	const int bResult = !pkPlayer->isHuman() && pkPlayer->GetMilitaryAI()->IsUsingStrategy(eStrategy);
	lua_pushboolean(L, bResult);
	return 1;
}
//-------------------------------------------------------------------------
int CvLuaPlayer::lActivateMilitaryStrategy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	MilitaryAIStrategyTypes eStrategy = (MilitaryAIStrategyTypes) lua_tointeger(L, 2);

	if (!pkPlayer->isHuman() && pkPlayer->GetMilitaryAI()->IsUsingStrategy(eStrategy) == false)
	{
		pkPlayer->GetMilitaryAI()->UseStrategy(eStrategy, true);
	}
	return 0;
}
//-------------------------------------------------------------------------
int CvLuaPlayer::lDeactivateMilitaryStrategy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	MilitaryAIStrategyTypes eStrategy = (MilitaryAIStrategyTypes) lua_tointeger(L, 2);

	if (!pkPlayer->isHuman() && pkPlayer->GetMilitaryAI()->IsUsingStrategy(eStrategy) == true)
	{
		pkPlayer->GetMilitaryAI()->UseStrategy(eStrategy, false);
	}
	return 0;
}
#endif

int CvLuaPlayer::lGetMinorFriendCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	bool bExcludeNonAlive = lua_toboolean(L, 2);

	lua_pushinteger(L, pkPlayer->GetMinorFriendCount(bExcludeNonAlive));

	return 1;
}

int CvLuaPlayer::lGetMinorAllyCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	bool bExcludeNonAlive = lua_toboolean(L, 2);

	lua_pushinteger(L, pkPlayer->GetMinorAllyCount(bExcludeNonAlive));

	return 1;
}

#ifdef MOD_SPECIALIST_RESOURCES
int CvLuaPlayer::lGetSpecialistResources(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	SpecialistTypes eSpecialist = static_cast<SpecialistTypes>(lua_tointeger(L, 2));
	CvSpecialistInfo* pkSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
	if (pkSpecialistInfo == nullptr) {
		lua_pushnil(L);
		return 1;
	}

	std::tr1::unordered_map<ResourceTypes, int> mapResources;
    for (auto& info : pkSpecialistInfo->GetResourceInfo())
    {
        if (pkPlayer->MeetSpecialistResourceRequirement(info))
        {
			mapResources[info.m_eResource] += info.m_iQuantity;
        }
    }

	lua_createtable(L, mapResources.size(), 2);
	int index = 1;
	for (auto& pair : mapResources)
	{
		lua_createtable(L, 0, 0);
		const int t = lua_gettop(L);

		lua_pushinteger(L, pair.first);
		lua_setfield(L, t, "ResourceType");

		lua_pushinteger(L, pair.second);
		lua_setfield(L, t, "Quantity");

		lua_rawseti(L, -2, index++);
	}

	return 1;
}
#endif

LUAAPIIMPL(Player, GetHappinessFromFaith)

#ifdef MOD_RESOURCE_EXTRA_BUFF
// player:GetUnHappinessModFromResourceByIndex(eResource)
int CvLuaPlayer::lGetUnHappinessModFromResourceByIndex(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	ResourceTypes eResource = static_cast<ResourceTypes>(lua_tointeger(L, 2));
	int result = pkPlayer->CalculateUnhappinessModFromResource(GC.getResourceInfo(eResource), pkPlayer->getNumResourceAvailable(eResource));
	lua_pushinteger(L, result);
	return 1;
}

// player:GetCityConnectionTradeRouteGoldModifierFromResourceByIndex(eResource)
int CvLuaPlayer::lGetCityConnectionTradeRouteGoldModifierFromResourceByIndex(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	ResourceTypes eResource = static_cast<ResourceTypes>(lua_tointeger(L, 2));
	int result = pkPlayer->CalculateCityConnectionTradeRouteGoldModifierFromResource(GC.getResourceInfo(eResource), pkPlayer->getNumResourceAvailable(eResource));
	lua_pushinteger(L, result);
	return 1;
}

int CvLuaPlayer::lGetGoldHurryCostModifierFromResourceByIndex(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	ResourceTypes eResource = static_cast<ResourceTypes>(lua_tointeger(L, 2));
	int result = pkPlayer->CalculateGoldHurryModFromResource(GC.getResourceInfo(eResource), pkPlayer->getNumResourceAvailable(eResource));
	lua_pushinteger(L, result);
	return 1;
}

#endif

int CvLuaPlayer::lGetYieldModifierFromHappiness(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	YieldTypes eYield = static_cast<YieldTypes>(lua_tointeger(L, 2));
	int result = pkPlayer->GetYieldModifierFromHappiness(GC.getYieldInfo(eYield));
	lua_pushinteger(L, result);
	return 1;
}

int CvLuaPlayer::lGetYieldModifierFromNumGreakWork(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	YieldTypes eYield = static_cast<YieldTypes>(lua_tointeger(L, 2));
	int result = pkPlayer->GetYieldModifierFromNumGreakWork(GC.getYieldInfo(eYield));
	lua_pushinteger(L, result);
	return 1;
}

int CvLuaPlayer::lGetYieldModifierFromNumArtifact(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	YieldTypes eYield = static_cast<YieldTypes>(lua_tointeger(L, 2));
	int result = pkPlayer->GetYieldModifierFromNumArtifact(GC.getYieldInfo(eYield));
	lua_pushinteger(L, result);
	return 1;
}

int CvLuaPlayer::lGetYieldModifierFromHappinessPolicy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	YieldTypes eYield = static_cast<YieldTypes>(lua_tointeger(L, 2));
	int result = pkPlayer->GetYieldModifierFromHappinessPolicy(GC.getYieldInfo(eYield));
	lua_pushinteger(L, result);
	return 1;
}

int CvLuaPlayer::lGetGlobalYieldModifierFromResource(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	YieldTypes eYield = static_cast<YieldTypes>(lua_tointeger(L, 2));
	int result = pkPlayer->GetGlobalYieldModifierFromResource(eYield);
	lua_pushinteger(L, result);
	return 1;
}

int CvLuaPlayer::lGetPolicyYieldPerGlobalPop(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	YieldTypes eYield = static_cast<YieldTypes>(lua_tointeger(L, 2));
	int result = pkPlayer->GetPolicyYieldPerGlobalPop(eYield);
	lua_pushinteger(L, result);
	return 1;
}

LUAAPIIMPL(Player, IsCorruptionLevelReduceByOne)
LUAAPIIMPL(Player, GetCorruptionScoreModifierFromPolicy)
LUAAPIIMPL(Player, GetCorruptionScoreGlobalChangeFromBuilding)


#if defined(MOD_TROOPS_AND_CROPS_FOR_SP)
int CvLuaPlayer::lGetDomainTroopsTotalTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	DomainTypes eDomain = (DomainTypes)luaL_optint(L, 2, int(DOMAIN_SEA));
	lua_pushinteger(L, pkPlayer->GetDomainTroopsTotalTimes100(eDomain));
	return 1;
}
int CvLuaPlayer::lChangeDomainTroopsTotalTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iChange = lua_tointeger(L, 2);
	DomainTypes eDomain = (DomainTypes)luaL_optint(L, 3, int(DOMAIN_SEA));
	pkPlayer->ChangeDomainTroopsTotalTimes100(iChange, eDomain);
	return 0;
}
int CvLuaPlayer::lSetDomainTroopsTotalTimes100(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iValue = lua_tointeger(L, 2);
	DomainTypes eDomain = (DomainTypes)luaL_optint(L, 3, int(DOMAIN_SEA));
	pkPlayer->SetDomainTroopsTotalTimes100(iValue, eDomain);
	return 0;
}

int CvLuaPlayer::lGetDomainTroopsUsed(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	DomainTypes eDomain = (DomainTypes)luaL_optint(L, 2, int(DOMAIN_SEA));
	lua_pushinteger(L, pkPlayer->GetDomainTroopsUsed(eDomain));
	return 1;
}
int CvLuaPlayer::lChangeDomainTroopsUsed(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iChange = lua_tointeger(L, 2);
	DomainTypes eDomain = (DomainTypes)luaL_optint(L, 3, int(DOMAIN_SEA));
	pkPlayer->ChangeDomainTroopsUsed(iChange, eDomain);
	return 0;
}
int CvLuaPlayer::lSetDomainTroopsUsed(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const int iValue = lua_tointeger(L, 2);
	DomainTypes eDomain = (DomainTypes)luaL_optint(L, 3, int(DOMAIN_SEA));
	pkPlayer->SetDomainTroopsUsed(iValue, eDomain);
	return 0;
}

LUAAPIIMPL(Player, GetTroopsRateTimes100)

int CvLuaPlayer::lGetDomainTroopsTotal(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	DomainTypes eDomain = (DomainTypes)luaL_optint(L, 2, int(DOMAIN_SEA));
	lua_pushinteger(L, pkPlayer->GetDomainTroopsTotal(eDomain));
	return 1;
}
int CvLuaPlayer::lIsLackingTroops(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	DomainTypes eDomain = (DomainTypes)luaL_optint(L, 2, int(DOMAIN_SEA));
	lua_pushboolean(L, pkPlayer->IsLackingTroops(eDomain));
	return 1;
}
int CvLuaPlayer::lGetDomainTroopsActive(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	DomainTypes eDomain = (DomainTypes)luaL_optint(L, 2, int(DOMAIN_SEA));
	lua_pushinteger(L, pkPlayer->GetDomainTroopsActive(eDomain));
	return 1;
}

int CvLuaPlayer::lGetScienceTimes100FromFriendsTable(lua_State* L)
{
    CvPlayerAI* pkPlayer = GetInstance(L);
    lua_newtable(L); // Create a new table on the Lua stack

    for (int i = 0; i < MAX_MAJOR_CIVS; ++i) {
        unsigned long long value = pkPlayer->GetScienceTimes100FromOneFriend((PlayerTypes)i);
        if (value != 0) {
            lua_pushinteger(L, i); // Push the index
            lua_pushinteger(L, value); // Push the value
            lua_settable(L, -3); // Sets the table at index -3 with key at index -2 and value at index -1
        }
    }

    // The table is now at the top of the stack. When the function returns, Lua will take it.
    return 1; // Number of return values
}

#if defined(MOD_GLOBAL_SUZERAIN)
int CvLuaPlayer::lGetScienceTimes100FromVassalsTable(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_newtable(L);
	for (int i = 0; i < MAX_MAJOR_CIVS; ++i)
	{
		unsigned long long value = pkPlayer->GetScienceTimes100FromOneVassal((PlayerTypes)i);
		if (value != 0)
		{
			lua_pushinteger(L, i);
			lua_pushinteger(L, value);
			lua_settable(L, -3);
		}
	}
	return 1;
}

int CvLuaPlayer::lGetCultureFromVassalsTable(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_newtable(L);
	for (int i = 0; i < MAX_MAJOR_CIVS; ++i)
	{
		int value = pkPlayer->GetCultureFromOneVassal((PlayerTypes)i);
		if (value != 0)
		{
			lua_pushinteger(L, i);
			lua_pushinteger(L, value);
			lua_settable(L, -3);
		}
	}
	return 1;
}

int CvLuaPlayer::lGetFaithFromVassalsTable(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_newtable(L);
	for (int i = 0; i < MAX_MAJOR_CIVS; ++i)
	{
		int value = pkPlayer->GetFaithFromOneVassal((PlayerTypes)i);
		if (value != 0)
		{
			lua_pushinteger(L, i);
			lua_pushinteger(L, value);
			lua_settable(L, -3);
		}
	}
	return 1;
}

int CvLuaPlayer::lGetGoldFromVassalsTable(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_newtable(L);
	for (int i = 0; i < MAX_MAJOR_CIVS; ++i)
	{
		int value = pkPlayer->GetGoldFromOneVassal((PlayerTypes)i);
		if (value != 0)
		{
			lua_pushinteger(L, i);
			lua_pushinteger(L, value);
			lua_settable(L, -3);
		}
	}
	return 1;
}
#endif

LUAAPIIMPL(Player, GetNumCropsTotalTimes100)
LUAAPIIMPL(Player, ChangeNumCropsTotalTimes100)
LUAAPIIMPL(Player, GetNumCropsUsed)
LUAAPIIMPL(Player, ChangeNumCropsUsed)
LUAAPIIMPL(Player, GetNumCropsTotal)
LUAAPIIMPL(Player, IsCanEstablishCrops)

LUAAPIIMPL(Player, GetNumArmeeTotalTimes100)
LUAAPIIMPL(Player, ChangeNumArmeeTotalTimes100)
LUAAPIIMPL(Player, GetNumArmeeUsed)
LUAAPIIMPL(Player, ChangeNumArmeeUsed)
LUAAPIIMPL(Player, GetNumArmeeTotal)
LUAAPIIMPL(Player, IsCanEstablishArmee)
#endif

#if defined(MOD_INTERNATIONAL_IMMIGRATION_FOR_SP)
LUAAPIIMPL(Player, GetImmigrationCounter)
// MP: raw setters, see the registration note above. ChangeTotalImmigrantsReceived no longer pays out
// the Sydney CS UA cash - that now runs explicitly in CvPlayer::DoImmigration.
LUAAPIIMPL(Player, ChangeImmigrationCounter)
LUAAPIIMPL(Player, SetImmigrationCounter)
LUAAPIIMPL(Player, GetTotalImmigrantsReceived)
LUAAPIIMPL(Player, ChangeTotalImmigrantsReceived)
LUAAPIIMPL(Player, GetTotalImmigrantsEmigrated)
LUAAPIIMPL(Player, ChangeTotalImmigrantsEmigrated)
int CvLuaPlayer::lGetImmigrationRate(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eTargetPlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetImmigrationRate(eTargetPlayer));
	return 1;
}
int CvLuaPlayer::lGetImmigrationInRateFromPolicy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->getPolicyModifiers(POLICYMOD_IMMIGRATION_IN_MODIFIER));
	return 1;
}
int CvLuaPlayer::lGetImmigrationOutRateFromPolicy(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->getPolicyModifiers(POLICYMOD_IMMIGRATION_OUT_MODIFIER));
	return 1;
}
#endif

LUAAPIIMPL(Player, GetBossLevel)
LUAAPIIMPL(Player, ChangeBossLevel)
LUAAPIIMPL(Player, SetBossLevel)

int CvLuaPlayer::lGetUUFromExtra(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	UnitTypes eUnitTypes = (UnitTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetUUFromExtra().count(eUnitTypes));
	return 1;
}
int CvLuaPlayer::lGetUBFromExtra(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BuildingTypes eBuildingTypes = (BuildingTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetUBFromExtra().count(eBuildingTypes));
	return 1;
}
int CvLuaPlayer::lGetUIFromExtra(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	ImprovementTypes eImprovementTypes = (ImprovementTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetUIFromExtra().count(eImprovementTypes));
	return 1;
}
int CvLuaPlayer::lChangeUUFromExtra(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	UnitTypes eUnitTypes = (UnitTypes)lua_tointeger(L, 2);
	bool bIsAdd = luaL_optbool(L, 3, true);
	pkPlayer->ChangeUUFromExtra(eUnitTypes, bIsAdd);
	return 0;
}
int CvLuaPlayer::lChangeUBFromExtra(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BuildingTypes eBuildingTypes = (BuildingTypes)lua_tointeger(L, 2);
	bool bIsAdd = luaL_optbool(L, 3, true);
	pkPlayer->ChangeUBFromExtra(eBuildingTypes, bIsAdd);
	return 0;
}
int CvLuaPlayer::lChangeUIFromExtra(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	ImprovementTypes eImprovementTypes = (ImprovementTypes)lua_tointeger(L, 2);
	bool bIsAdd = luaL_optbool(L, 3, true);
	pkPlayer->ChangeUIFromExtra(eImprovementTypes, bIsAdd);
	return 0;
}

LUAAPIIMPL(Player, IsLostUC)
LUAAPIIMPL(Player, SetLostUC)

int CvLuaPlayer::lGetNumTechsKnown(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushinteger(L, GET_TEAM(pkPlayer->getTeam()).GetTeamTechs()->GetNumTechsKnown());
	return 1;
}

int CvLuaPlayer::lGetFreeBuildingCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BuildingTypes eBuildingTypes = (BuildingTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->getFreeBuildingCount(eBuildingTypes));
	return 1;
}

int CvLuaPlayer::lChangeFreeBuildingCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	BuildingTypes eBuildingTypes = (BuildingTypes)lua_tointeger(L, 2);
	int iNum = lua_tointeger(L, 3);
	pkPlayer->changeFreeBuildingCount(eBuildingTypes, iNum);
	return 0;
}

int CvLuaPlayer::lGetMilitaryPromiseTurnLeft(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eTargetPlayer = (PlayerTypes)lua_tointeger(L, 2);
	if (pkPlayer->GetDiplomacyAI()->IsPlayerMadeMilitaryPromise(eTargetPlayer))
	{
		lua_pushinteger(L, 20 - pkPlayer->GetDiplomacyAI()->GetPlayerMilitaryPromiseCounter(eTargetPlayer));
	}
	else
	{
		lua_pushinteger(L, -1);
	}
	return 1;
}

int CvLuaPlayer::lGetExpansionPromiseTurnLeft(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eTargetPlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetDiplomacyAI()->GetExpansionPromiseTurnsLeft(eTargetPlayer));
	return 1;
}

int CvLuaPlayer::lGetBorderPromiseTurnLeft(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eTargetPlayer = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetDiplomacyAI()->GetBorderPromiseTurnsLeft(eTargetPlayer));
	return 1;
}

//----------------------------------------------------------------------------
// Promotion rank API
int CvLuaPlayer::lGetPromotionRankCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szCounter = luaL_checkstring(L, 2);
	lua_pushinteger(L, PromotionRank::GetCounter(*pkPlayer, szCounter));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lSetPromotionRankCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szCounter = luaL_checkstring(L, 2);
	const int iValue = luaL_checkint(L, 3);
	PromotionRank::SetCounter(*pkPlayer, szCounter, iValue);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lChangePromotionRankCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szCounter = luaL_checkstring(L, 2);
	const int iDelta = luaL_checkint(L, 3);
	PromotionRank::ChangeCounter(*pkPlayer, szCounter, iDelta);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetPromotionRankGatePoints(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szLadder = luaL_checkstring(L, 2);
	lua_pushinteger(L, PromotionRank::GetGatePoints(*pkPlayer, szLadder));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetPromotionRankMaxCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szLadder = luaL_checkstring(L, 2);
	const int iRank = luaL_checkint(L, 3);
	lua_pushinteger(L, PromotionRank::GetMaxCount(*pkPlayer, szLadder, iRank));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lCountPromotionRankUnits(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szLadder = luaL_checkstring(L, 2);
	const int iRank = luaL_checkint(L, 3);
	lua_pushinteger(L, PromotionRank::CountUnitsAtRank(*pkPlayer, szLadder, iRank));
	return 1;
}
//----------------------------------------------------------------------------
static void PushAuraClaimEntry(lua_State* L, const BuildingCityAura::Claim& kClaim)
{
	lua_newtable(L);
	lua_pushstring(L, kClaim.sTargetKind.c_str());
	lua_setfield(L, -2, "kind");
	lua_pushinteger(L, kClaim.iSourceCity);
	lua_setfield(L, -2, "sourceCity");
	lua_pushinteger(L, kClaim.iSourceX);
	lua_setfield(L, -2, "x");
	lua_pushinteger(L, kClaim.iSourceY);
	lua_setfield(L, -2, "y");
	lua_pushinteger(L, kClaim.iTargetPlayer);
	lua_setfield(L, -2, "targetPlayer");
	lua_pushinteger(L, kClaim.iTargetCity);
	lua_setfield(L, -2, "targetCity");
	lua_pushinteger(L, kClaim.iTargetCity);
	lua_setfield(L, -2, "city");
	lua_pushinteger(L, kClaim.iMinor);
	lua_setfield(L, -2, "minor");
	lua_pushinteger(L, kClaim.iDist);
	lua_setfield(L, -2, "dist");
	lua_pushinteger(L, kClaim.iRank);
	lua_setfield(L, -2, "rank");
	lua_pushinteger(L, kClaim.iCount);
	lua_setfield(L, -2, "sliceCount");
	lua_pushinteger(L, kClaim.iCap);
	lua_setfield(L, -2, "cap");
	lua_pushinteger(L, kClaim.iPop);
	lua_setfield(L, -2, "pop");
	lua_pushinteger(L, kClaim.iUnits);
	lua_setfield(L, -2, "units");
	lua_newtable(L);
	for (size_t i = 0; i < kClaim.vCandidateSources.size(); ++i)
	{
		lua_pushinteger(L, kClaim.vCandidateSources[i]);
		lua_rawseti(L, -2, (int)i + 1);
	}
	lua_setfield(L, -2, "candidates");
}

static void EnsureAuraArrayField(lua_State* L, int iParent, int iKey)
{
	lua_pushinteger(L, iKey);
	lua_rawget(L, iParent);
	if (!lua_istable(L, -1))
	{
		lua_pop(L, 1);
		lua_newtable(L);
		lua_pushinteger(L, iKey);
		lua_pushvalue(L, -2);
		lua_rawset(L, iParent);
	}
}

int CvLuaPlayer::lGetBuildingCityAuraRange(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushinteger(L, BuildingCityAura::GetRange(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetBuildingCityAuraClaims(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const BuildingCityAura::ClaimSet kClaims = BuildingCityAura::GetClaims(*pkPlayer, szType);

	lua_newtable(L);
	const int iRoot = lua_gettop(L);

	lua_newtable(L);
	const int iByCity = lua_gettop(L);
	for (size_t i = 0; i < kClaims.vClaims.size(); ++i)
	{
		const BuildingCityAura::Claim& kClaim = kClaims.vClaims[i];
		if (kClaim.sTargetKind != "CITY_STATE")
		{
			continue;
		}
		EnsureAuraArrayField(L, iByCity, kClaim.iSourceCity);
		const int iLen = (int)lua_objlen(L, -1);
		PushAuraClaimEntry(L, kClaim);
		lua_rawseti(L, -2, iLen + 1);
		lua_pop(L, 1);
	}
	lua_pushstring(L, "byCity");
	lua_pushvalue(L, iByCity);
	lua_settable(L, iRoot);
	lua_pop(L, 1);

	lua_newtable(L);
	const int iByMinor = lua_gettop(L);
	std::map<int, const BuildingCityAura::Claim*> kMinorById;
	for (size_t i = 0; i < kClaims.vClaims.size(); ++i)
	{
		const BuildingCityAura::Claim& kClaim = kClaims.vClaims[i];
		if (kClaim.sTargetKind != "CITY_STATE")
		{
			continue;
		}
		if (kMinorById.find(kClaim.iTargetPlayer) == kMinorById.end())
		{
			kMinorById[kClaim.iTargetPlayer] = &kClaim;
		}
	}
	for (std::map<int, const BuildingCityAura::Claim*>::const_iterator it = kMinorById.begin(); it != kMinorById.end(); ++it)
	{
		const BuildingCityAura::Claim& kClaim = *it->second;
		lua_newtable(L);
		lua_pushinteger(L, kClaim.iCount);
		lua_setfield(L, -2, "n");
		lua_pushinteger(L, kClaim.iCap);
		lua_setfield(L, -2, "cap");
		lua_newtable(L);
		for (size_t j = 0; j < kClaim.vCandidateSources.size(); ++j)
		{
			lua_pushinteger(L, kClaim.vCandidateSources[j]);
			lua_rawseti(L, -2, (int)j + 1);
		}
		lua_setfield(L, -2, "cities");
		lua_pushinteger(L, it->first);
		lua_pushvalue(L, -2);
		lua_settable(L, iByMinor);
		lua_pop(L, 1);
	}
	lua_pushstring(L, "byMinor");
	lua_pushvalue(L, iByMinor);
	lua_settable(L, iRoot);
	lua_pop(L, 1);

	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetBuildingCityAuraPuppetClaims(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const BuildingCityAura::ClaimSet kClaims = BuildingCityAura::GetClaims(*pkPlayer, szType);
	lua_newtable(L);
	const int iRoot = lua_gettop(L);
	for (size_t i = 0; i < kClaims.vClaims.size(); ++i)
	{
		const BuildingCityAura::Claim& kClaim = kClaims.vClaims[i];
		if (kClaim.sTargetKind != "PUPPET")
		{
			continue;
		}
		EnsureAuraArrayField(L, iRoot, kClaim.iSourceCity);
		const int iLen = (int)lua_objlen(L, -1);
		PushAuraClaimEntry(L, kClaim);
		lua_rawseti(L, -2, iLen + 1);
		lua_pop(L, 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetBuildingCityAuraYields(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iCityID = luaL_checkint(L, 3);
	const BuildingCityAura::Yields kYields = BuildingCityAura::GetYields(*pkPlayer, szType, iCityID);
	lua_pushinteger(L, kYields.iCulture);
	lua_pushinteger(L, kYields.iFood);
	lua_pushinteger(L, kYields.iProduction);
	lua_pushinteger(L, kYields.iScience);
	lua_pushinteger(L, kYields.iGold);
	lua_pushinteger(L, kYields.iCityStateClaims);
	lua_pushinteger(L, kYields.iPuppetClaims);
	lua_pushinteger(L, kYields.iPuppetPop);
	return 8;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetBuildingCityAuraUpkeep(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iCityID = luaL_checkint(L, 3);
	lua_pushinteger(L, BuildingCityAura::GetCityUpkeep(*pkPlayer, szType, iCityID));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetBuildingExtraHelp(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szBuildingType = luaL_checkstring(L, 2);
	const int iCityID = luaL_optint(L, 3, -1);
	const std::vector<std::pair<std::string, int>> vLines =
		BuildingCityAura::GetBuildingExtraHelp(*pkPlayer, szBuildingType, iCityID);
	lua_newtable(L);
	for (size_t i = 0; i < vLines.size(); ++i)
	{
		lua_newtable(L);
		lua_pushstring(L, vLines[i].first.c_str());
		lua_setfield(L, -2, "key");
		lua_pushinteger(L, vLines[i].second);
		lua_setfield(L, -2, "value");
		lua_rawseti(L, -2, (int)i + 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetBuildingCityAuraGuard(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iTargetOwner = luaL_checkint(L, 3);
	const int iTargetCityID = luaL_checkint(L, 4);
	int iBase = 0;
	int iExtra = 0;
	const int iTotal = BuildingCityAura::GetGuardTotal(*pkPlayer, szType, iTargetOwner, iTargetCityID, &iBase, &iExtra);
	lua_pushinteger(L, iTotal);
	lua_pushinteger(L, iBase);
	lua_pushinteger(L, iExtra);
	return 3;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lRefreshBuildingCityAuraDefense(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	BuildingCityAura::RefreshDefense(*pkPlayer, szType);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGrantBuildingCityAuraYields(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iCityID = luaL_checkint(L, 3);
	lua_pushboolean(L, BuildingCityAura::GrantCityYields(*pkPlayer, szType, iCityID));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetCityStateRelationTier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const PlayerTypes eMinor = (PlayerTypes)luaL_checkint(L, 2);
	const char* szTierSet = luaL_checkstring(L, 3);
	const char* szTier = BuildingCityAura::GetRelationTier(*pkPlayer, eMinor, szTierSet);
	lua_pushstring(L, szTier ? szTier : "neutral");
	return 1;
}
//----------------------------------------------------------------------------
static void PushChronicleTierInfo(lua_State* L, const PlayerChronicle::TierInfo& kInfo)
{
	lua_newtable(L);
	lua_pushinteger(L, kInfo.iTierOrder);
	lua_setfield(L, -2, "tierOrder");
	lua_pushinteger(L, kInfo.iPointsRequired);
	lua_setfield(L, -2, "pointsRequired");
	lua_pushstring(L, kInfo.sNameKey.c_str());
	lua_setfield(L, -2, "nameKey");
	lua_pushstring(L, kInfo.sHistoryKey.c_str());
	lua_setfield(L, -2, "historyKey");
	lua_pushinteger(L, kInfo.iWeiMax);
	lua_setfield(L, -2, "weiMax");
	lua_pushinteger(L, kInfo.iHouCap);
	lua_setfield(L, -2, "houCap");
	lua_pushstring(L, kInfo.sPolicyType.c_str());
	lua_setfield(L, -2, "policyType");
	lua_newtable(L);
	for (std::map<std::string, int>::const_iterator it = kInfo.mValues.begin(); it != kInfo.mValues.end(); ++it)
	{
		lua_pushinteger(L, it->second);
		lua_setfield(L, -2, it->first.c_str());
	}
	lua_setfield(L, -2, "values");
}

static void PushChronicleCounterInfo(lua_State* L, const PlayerChronicle::CounterInfo& kInfo)
{
	lua_newtable(L);
	lua_pushstring(L, kInfo.sCounterType.c_str());
	lua_setfield(L, -2, "counterType");
	lua_pushinteger(L, kInfo.iPointsTimes100);
	lua_setfield(L, -2, "pointsTimes100");
	lua_pushinteger(L, kInfo.iCap);
	lua_setfield(L, -2, "cap");
	lua_pushinteger(L, kInfo.iOverflowPointsTimes100);
	lua_setfield(L, -2, "overflowPointsTimes100");
	lua_pushinteger(L, kInfo.iSortOrder);
	lua_setfield(L, -2, "sortOrder");
	lua_pushinteger(L, kInfo.iValue);
	lua_setfield(L, -2, "value");
	lua_pushstring(L, kInfo.sNameKey.c_str());
	lua_setfield(L, -2, "nameKey");
	lua_pushstring(L, kInfo.sUnitKey.c_str());
	lua_setfield(L, -2, "unitKey");
	lua_pushstring(L, kInfo.sArtKey.c_str());
	lua_setfield(L, -2, "artKey");
	lua_pushstring(L, kInfo.sGlyphKey.c_str());
	lua_setfield(L, -2, "glyphKey");
}

static void PushChronicleBreakdownEntry(lua_State* L, const PlayerChronicle::BreakdownEntry& kEntry)
{
	lua_newtable(L);
	lua_pushstring(L, kEntry.sKey.c_str());
	lua_setfield(L, -2, "key");
	lua_pushinteger(L, kEntry.iCount);
	lua_setfield(L, -2, "count");
	lua_pushnumber(L, kEntry.iPointsTimes100 / 100.0);
	lua_setfield(L, -2, "points");
}

static void PushChronicleLogEntry(lua_State* L, const PlayerChronicle::LogEntry& kEntry)
{
	lua_newtable(L);
	lua_pushstring(L, kEntry.sKind.c_str());
	lua_setfield(L, -2, "kind");
	lua_pushinteger(L, kEntry.iTurn);
	lua_setfield(L, -2, "turn");
	lua_pushinteger(L, kEntry.iTier);
	lua_setfield(L, -2, "tier");
	lua_pushstring(L, kEntry.sA.c_str());
	lua_setfield(L, -2, "a");
	lua_pushstring(L, kEntry.sB.c_str());
	lua_setfield(L, -2, "b");
}

int CvLuaPlayer::lGetChronicleTiers(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const std::vector<PlayerChronicle::TierInfo> vTiers = PlayerChronicle::GetTiers(*pkPlayer, szType);
	lua_newtable(L);
	for (size_t i = 0; i < vTiers.size(); ++i)
	{
		PushChronicleTierInfo(L, vTiers[i]);
		lua_rawseti(L, -2, (int)i + 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetChronicleCounterInfos(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const std::vector<PlayerChronicle::CounterInfo> vInfos = PlayerChronicle::GetCounterInfos(*pkPlayer, szType);
	lua_newtable(L);
	for (size_t i = 0; i < vInfos.size(); ++i)
	{
		PushChronicleCounterInfo(L, vInfos[i]);
		lua_rawseti(L, -2, (int)i + 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetChroniclePoints(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushnumber(L, PlayerChronicle::GetPoints(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetChronicleTier(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushinteger(L, PlayerChronicle::GetTier(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetChronicleTierValue(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szKey = luaL_checkstring(L, 3);
	lua_pushinteger(L, PlayerChronicle::GetTierValue(*pkPlayer, szType, szKey));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetChronicleBreakdown(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szPrefix = luaL_optstring(L, 3, "");
	const std::vector<PlayerChronicle::BreakdownEntry> vEntries = PlayerChronicle::GetBreakdown(*pkPlayer, szType, szPrefix);
	lua_newtable(L);
	for (size_t i = 0; i < vEntries.size(); ++i)
	{
		PushChronicleBreakdownEntry(L, vEntries[i]);
		lua_rawseti(L, -2, (int)i + 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetChronicleCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szCounter = luaL_checkstring(L, 3);
	lua_pushinteger(L, PlayerChronicle::GetCounter(*pkPlayer, szType, szCounter));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lAddChronicleCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szCounter = luaL_checkstring(L, 3);
	const int iDelta = luaL_checkint(L, 4);
	lua_pushinteger(L, PlayerChronicle::AddCounter(*pkPlayer, szType, szCounter, iDelta));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lSetChronicleCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szCounter = luaL_checkstring(L, 3);
	const int iValue = luaL_checkint(L, 4);
	lua_pushinteger(L, PlayerChronicle::SetCounter(*pkPlayer, szType, szCounter, iValue));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lResetChronicleCounters(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	PlayerChronicle::ResetCounters(*pkPlayer, szType);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lCheckChronicleTierChange(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	int iNewTier = 0;
	const bool bChanged = PlayerChronicle::CheckTierChange(*pkPlayer, szType, iNewTier);
	lua_pushboolean(L, bChanged);
	lua_pushinteger(L, iNewTier);
	return 2;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lResetChronicleTierNotice(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	PlayerChronicle::ResetTierNotice(*pkPlayer, szType);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lRecordChronicleAlliance(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iMinor = luaL_checkint(L, 3);
	lua_pushboolean(L, PlayerChronicle::RecordAlliance(*pkPlayer, szType, iMinor));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lRecordChronicleEnfeoffment(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	lua_pushboolean(L, PlayerChronicle::RecordEnfeoffment(*pkPlayer, szType, iSlot));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetChronicleAllies(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const std::vector<int> vAllies = PlayerChronicle::GetAllies(*pkPlayer, szType);
	lua_newtable(L);
	for (size_t i = 0; i < vAllies.size(); ++i)
	{
		lua_pushinteger(L, vAllies[i]);
		lua_rawseti(L, -2, (int)i + 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lSetChronicleAllies(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	std::vector<int> vAllies;
	if (lua_istable(L, 3))
	{
		const int iLen = (int)lua_objlen(L, 3);
		for (int i = 1; i <= iLen; ++i)
		{
			lua_rawgeti(L, 3, i);
			if (lua_isnumber(L, -1))
			{
				vAllies.push_back((int)lua_tointeger(L, -1));
			}
			lua_pop(L, 1);
		}
	}
	PlayerChronicle::SetAllies(*pkPlayer, szType, vAllies);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetChronicleHouMask(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushinteger(L, PlayerChronicle::GetHouMask(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lSetChronicleHouMask(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iMask = luaL_checkint(L, 3);
	PlayerChronicle::SetHouMask(*pkPlayer, szType, iMask);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetChronicleFlag(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szFlag = luaL_checkstring(L, 3);
	lua_pushboolean(L, PlayerChronicle::GetFlag(*pkPlayer, szType, szFlag));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lSetChronicleFlag(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szFlag = luaL_checkstring(L, 3);
	const bool bValue = lua_toboolean(L, 4) != 0;
	PlayerChronicle::SetFlag(*pkPlayer, szType, szFlag, bValue);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lAddChronicleLog(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szKind = luaL_checkstring(L, 3);
	const char* szA = luaL_optstring(L, 4, "");
	const char* szB = luaL_optstring(L, 5, "");
	lua_pushboolean(L, PlayerChronicle::AddLog(*pkPlayer, szType, szKind, szA, szB));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetChronicleLog(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const std::vector<PlayerChronicle::LogEntry> vEntries = PlayerChronicle::GetLog(*pkPlayer, szType);
	lua_newtable(L);
	for (size_t i = 0; i < vEntries.size(); ++i)
	{
		PushChronicleLogEntry(L, vEntries[i]);
		lua_rawseti(L, -2, (int)i + 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lSyncChronicleLinkedCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	PlayerChronicle::SyncLinkedPromotionRankCounter(*pkPlayer, szType);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lRunChronicleSyncPhase(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szPhase = luaL_checkstring(L, 3);
	lua_pushboolean(L, PlayerChronicle::RunSyncPhase(*pkPlayer, szType, szPhase) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetPolicySlotSetOptions(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	const std::vector<PolicySlots::OptionInfo> vOptions = PolicySlots::GetOptions(*pkPlayer, szSetType);
	lua_newtable(L);
	for (size_t i = 0; i < vOptions.size(); ++i)
	{
		const PolicySlots::OptionInfo& kInfo = vOptions[i];
		lua_newtable(L);
		lua_pushinteger(L, kInfo.iOptionIndex);
		lua_setfield(L, -2, "optionIndex");
		lua_pushstring(L, kInfo.sPolicyType.c_str());
		lua_setfield(L, -2, "policyType");
		lua_pushinteger(L, kInfo.iUnlockTier);
		lua_setfield(L, -2, "unlockTier");
		lua_pushinteger(L, kInfo.iSortOrder);
		lua_setfield(L, -2, "sortOrder");
		lua_pushboolean(L, kInfo.bPassive);
		lua_setfield(L, -2, "passive");
		lua_rawseti(L, -2, (int)i + 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetPolicySlotSetCapacity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	lua_pushinteger(L, PolicySlots::GetCapacity(*pkPlayer, szSetType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetPolicySlotSetSlots(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	int aiSlots[4];
	PolicySlots::GetSlots(*pkPlayer, szSetType, aiSlots);
	lua_pushinteger(L, aiSlots[0]);
	lua_pushinteger(L, aiSlots[1]);
	lua_pushinteger(L, aiSlots[2]);
	lua_pushinteger(L, aiSlots[3]);
	return 4;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lIsPolicySlotOptionUnlocked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	const int iOption = luaL_checkint(L, 3);
	lua_pushboolean(L, PolicySlots::IsOptionUnlocked(*pkPlayer, szSetType, iOption));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lIsPolicySlotOptionPassive(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	const int iOption = luaL_checkint(L, 3);
	lua_pushboolean(L, PolicySlots::IsOptionPassive(*pkPlayer, szSetType, iOption));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lEnsurePolicySlotBaseline(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	lua_pushboolean(L, PolicySlots::EnsureBaseline(*pkPlayer, szSetType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lReconcilePolicySlots(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	PolicySlots::Reconcile(*pkPlayer, szSetType);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lTogglePolicySlotOption(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	const int iOption = luaL_checkint(L, 3);
	const int iSelectedSlot = luaL_optint(L, 4, 0);
	lua_pushboolean(L, PolicySlots::ToggleOption(*pkPlayer, szSetType, iOption, iSelectedSlot));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lClearPolicySlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	lua_pushboolean(L, PolicySlots::ClearSlot(*pkPlayer, szSetType, iSlot));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lResetPolicySlotSet(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	PolicySlots::ResetSet(*pkPlayer, szSetType);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lSyncPolicySlotPromotions(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szSetType = luaL_checkstring(L, 2);
	PolicySlots::SyncPromotions(*pkPlayer, szSetType);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lApplyPolicySlotTurnEffects(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PolicySlots::ApplyTurnEffects(*pkPlayer);
	return 0;
}
//----------------------------------------------------------------------------
static void PushFiefSlotInfo(lua_State* L, const PlayerFief::SlotInfo& kSlot)
{
	lua_newtable(L);
	lua_pushinteger(L, kSlot.iSlot);
	lua_setfield(L, -2, "slot");
	lua_pushstring(L, kSlot.sCountyKey.c_str());
	lua_setfield(L, -2, "countyKey");
	lua_pushstring(L, kSlot.sJunKey.c_str());
	lua_setfield(L, -2, "junKey");
	lua_pushinteger(L, kSlot.iPlotX);
	lua_setfield(L, -2, "plotX");
	lua_pushinteger(L, kSlot.iPlotY);
	lua_setfield(L, -2, "plotY");
	lua_pushinteger(L, kSlot.iFounder);
	lua_setfield(L, -2, "founder");
	lua_pushinteger(L, kSlot.iFounderType);
	lua_setfield(L, -2, "founderType");
	lua_pushstring(L, kSlot.sState.c_str());
	lua_setfield(L, -2, "state");
	lua_pushinteger(L, kSlot.iLostTurn);
	lua_setfield(L, -2, "lostTurn");
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetFiefMaxSlots(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushinteger(L, PlayerFief::GetMaxSlots(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetFiefCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushinteger(L, PlayerFief::GetCount(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetFiefSlots(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const std::vector<PlayerFief::SlotInfo> vSlots = PlayerFief::GetSlots(*pkPlayer, szType);
	lua_newtable(L);
	for (size_t i = 0; i < vSlots.size(); ++i)
	{
		lua_pushinteger(L, vSlots[i].iSlot);
		PushFiefSlotInfo(L, vSlots[i]);
		lua_settable(L, -3);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetFiefSlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	PlayerFief::SlotInfo kSlot;
	if (PlayerFief::GetSlot(*pkPlayer, szType, iSlot, kSlot))
	{
		PushFiefSlotInfo(L, kSlot);
	}
	else
	{
		lua_pushnil(L);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lSetFiefSlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	const char* szCounty = luaL_checkstring(L, 4);
	const char* szJun = luaL_checkstring(L, 5);
	PlayerFief::SlotInfo kSlot;
	kSlot.iSlot = iSlot;
	kSlot.sCountyKey = szCounty ? szCounty : "";
	kSlot.sJunKey = szJun ? szJun : "";
	kSlot.iPlotX = luaL_optint(L, 6, -1);
	kSlot.iPlotY = luaL_optint(L, 7, -1);
	kSlot.iFounder = luaL_optint(L, 8, -1);
	kSlot.iFounderType = luaL_optint(L, 9, -1);
	const char* szState = luaL_optstring(L, 10, "NORMAL");
	kSlot.sState = szState ? szState : "NORMAL";
	kSlot.iLostTurn = luaL_optint(L, 11, 0);
	lua_pushboolean(L, PlayerFief::SetSlot(*pkPlayer, szType, kSlot) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lClearFiefSlot(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	lua_pushboolean(L, PlayerFief::ClearSlot(*pkPlayer, szType, iSlot) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lFindFiefSlotByFounder(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iUnit = luaL_checkint(L, 3);
	lua_pushinteger(L, PlayerFief::FindSlotByFounder(*pkPlayer, szType, iUnit));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lValidateFiefs(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushboolean(L, PlayerFief::Validate(*pkPlayer, szType) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetFiefUnlockedMax(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushinteger(L, PlayerFief::GetUnlockedMax(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lIsFiefSlotUnlocked(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	lua_pushboolean(L, PlayerFief::IsSlotUnlocked(*pkPlayer, szType, iSlot) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetFiefCandidates(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	const int iMaxGroups = luaL_optint(L, 4, 0);
	const int iMaxPerGroup = luaL_optint(L, 5, 0);
	const std::vector<PlayerFief::Candidate> vCandidates =
		PlayerFief::GetCandidates(*pkPlayer, szType, iSlot, iMaxGroups, iMaxPerGroup);
	lua_newtable(L);
	for (size_t i = 0; i < vCandidates.size(); ++i)
	{
		const PlayerFief::Candidate& kCandidate = vCandidates[i];
		lua_newtable(L);
		lua_pushinteger(L, kCandidate.iX);
		lua_setfield(L, -2, "x");
		lua_pushinteger(L, kCandidate.iY);
		lua_setfield(L, -2, "y");
		lua_pushinteger(L, kCandidate.iDist);
		lua_setfield(L, -2, "dist");
		lua_pushstring(L, kCandidate.sJunKey.c_str());
		lua_setfield(L, -2, "junKey");
		lua_pushstring(L, kCandidate.sSeatKey.c_str());
		lua_setfield(L, -2, "seatKey");
		lua_pushstring(L, kCandidate.sCountyKey.c_str());
		lua_setfield(L, -2, "countyKey");
		lua_rawseti(L, -2, (int)i + 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetFiefSlotTitles(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	const std::vector<PlayerFief::SlotTitle> vTitles = PlayerFief::GetSlotTitles(*pkPlayer, szType, iSlot);
	lua_newtable(L);
	for (size_t i = 0; i < vTitles.size(); ++i)
	{
		lua_newtable(L);
		lua_pushinteger(L, vTitles[i].iSlot);
		lua_setfield(L, -2, "slot");
		lua_pushinteger(L, vTitles[i].iTitleIndex);
		lua_setfield(L, -2, "titleIndex");
		lua_pushstring(L, vTitles[i].sCountyKey.c_str());
		lua_setfield(L, -2, "countyKey");
		lua_pushstring(L, vTitles[i].sTitleKey.c_str());
		lua_setfield(L, -2, "titleKey");
		lua_rawseti(L, -2, (int)i + 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lCanEnfeoffFief(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iUnitID = luaL_checkint(L, 3);
	const int iSlot = luaL_checkint(L, 4);
	std::string sWhy;
	const bool bOk = PlayerFief::CanEnfeoff(*pkPlayer, szType, iUnitID, iSlot, sWhy);
	lua_pushboolean(L, bOk ? 1 : 0);
	lua_pushstring(L, sWhy.c_str());
	return 2;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lEnfeoffFief(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iUnitID = luaL_checkint(L, 3);
	const int iSlot = luaL_checkint(L, 4);
	const int iX = luaL_checkint(L, 5);
	const int iY = luaL_checkint(L, 6);
	const char* szCounty = luaL_optstring(L, 7, "");
	const char* szJun = luaL_optstring(L, 8, "");
	std::string sWhy;
	const bool bOk = PlayerFief::Enfeoff(*pkPlayer, szType, iUnitID, iSlot, iX, iY, szCounty, szJun, sWhy);
	lua_pushboolean(L, bOk ? 1 : 0);
	lua_pushstring(L, sWhy.c_str());
	return 2;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lRepairFief(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	std::string sWhy;
	const bool bOk = PlayerFief::Repair(*pkPlayer, szType, iSlot, sWhy);
	lua_pushboolean(L, bOk ? 1 : 0);
	lua_pushstring(L, sWhy.c_str());
	return 2;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lStripFief(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	std::string sWhy;
	const bool bOk = PlayerFief::Strip(*pkPlayer, szType, iSlot, sWhy);
	lua_pushboolean(L, bOk ? 1 : 0);
	lua_pushstring(L, sWhy.c_str());
	return 2;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lCanStripFief(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iSlot = luaL_checkint(L, 3);
	lua_pushboolean(L, PlayerFief::CanStrip(*pkPlayer, szType, iSlot) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetRelicMask(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushinteger(L, PlayerRelic::GetMask(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lSetRelicMask(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iMask = luaL_checkint(L, 3);
	lua_pushboolean(L, PlayerRelic::SetMask(*pkPlayer, szType, iMask) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGrantRelic(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szItem = luaL_checkstring(L, 3);
	lua_pushboolean(L, PlayerRelic::Grant(*pkPlayer, szType, szItem) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lHasRelic(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szItem = luaL_checkstring(L, 3);
	lua_pushboolean(L, PlayerRelic::Has(*pkPlayer, szType, szItem) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lClearRelic(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szItem = luaL_checkstring(L, 3);
	lua_pushboolean(L, PlayerRelic::Clear(*pkPlayer, szType, szItem) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetRelicCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushinteger(L, PlayerRelic::GetCount(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetRelicThemeCulture(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushinteger(L, PlayerRelic::GetThemeCulture(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lEnsureRelicBuilding(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const char* szItem = luaL_checkstring(L, 3);
	lua_pushinteger(L, PlayerRelic::EnsureBuilding(*pkPlayer, szType, szItem));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lEnsureRelicBuildings(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	PlayerRelic::EnsureBuildings(*pkPlayer, szType);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lTidyRelics(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushinteger(L, PlayerRelic::Tidy(*pkPlayer, szType));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetModEventDone(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const std::vector<ModEvents::DoneEntry> vDone = ModEvents::GetDone(*pkPlayer);
	lua_newtable(L);
	for (size_t i = 0; i < vDone.size(); ++i)
	{
		lua_newtable(L);
		lua_pushinteger(L, vDone[i].iChoice);
		lua_setfield(L, -2, "opt");
		lua_pushinteger(L, vDone[i].iTurn);
		lua_setfield(L, -2, "turn");
		lua_pushboolean(L, vDone[i].bSuccess ? 1 : 0);
		lua_setfield(L, -2, "success");
		lua_setfield(L, -2, vDone[i].sType.c_str());
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetModEventQueue(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const std::vector<std::string> vQueue = ModEvents::GetQueue(*pkPlayer);
	lua_newtable(L);
	for (size_t i = 0; i < vQueue.size(); ++i)
	{
		lua_pushstring(L, vQueue[i].c_str());
		lua_rawseti(L, -2, (int)i + 1);
	}
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lIsModEventDone(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	lua_pushboolean(L, ModEvents::IsDone(*pkPlayer, szType) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lIsModEventChoiceValid(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iChoice = luaL_checkint(L, 3);
	lua_pushboolean(L, ModEvents::IsChoiceValid(*pkPlayer, szType, iChoice) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lChooseModEventChoice(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iChoice = luaL_checkint(L, 3);
	lua_pushboolean(L, ModEvents::ChooseChoice(*pkPlayer, szType, iChoice) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lPreviewModEventChoice(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szType = luaL_checkstring(L, 2);
	const int iChoice = luaL_checkint(L, 3);
	lua_pushinteger(L, ModEvents::PreviewChoice(*pkPlayer, szType, iChoice));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lCheckModEvents(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushboolean(L, ModEvents::CheckPlayer(*pkPlayer) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lResetModEventState(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	ModEvents::ResetState(*pkPlayer);
	return 0;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetModEventCounter(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szKey = luaL_checkstring(L, 2);
	lua_pushinteger(L, ModEvents::GetCounter(*pkPlayer, szKey));
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetModEventFlag(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	const char* szKey = luaL_checkstring(L, 2);
	lua_pushboolean(L, ModEvents::GetFlag(*pkPlayer, szKey) ? 1 : 0);
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lGetModEventState(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	lua_pushstring(L, pkPlayer->getPlayerEventState().c_str());
	return 1;
}
//----------------------------------------------------------------------------
int CvLuaPlayer::lClearModEventState(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	pkPlayer->setPlayerEventState("");
	return 0;
}
//int ProposeVassalPeace(PlayerTypes eA, PlayerTypes eB, PlayerTypes ePayer, int iGoldPercent, bool bReturnCities, int iTruceTurns, PlayerTypes eCensure);
int CvLuaPlayer::lProposeVassalPeace(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eA = (PlayerTypes)lua_tointeger(L, 2);
	const PlayerTypes eB = (PlayerTypes)lua_tointeger(L, 3);
	const PlayerTypes ePayer = (PlayerTypes)lua_tointeger(L, 4);
	const int iGoldPercent = lua_tointeger(L, 5);
	const bool bReturnCities = lua_toboolean(L, 6);
	const int iTruceTurns = lua_tointeger(L, 7);
	const PlayerTypes eCensure = (PlayerTypes)lua_tointeger(L, 8);
	lua_pushinteger(L, pkPlayer->ProposeVassalPeace(eA, eB, ePayer, iGoldPercent, bReturnCities, iTruceTurns, eCensure));
	return 1;
}
//bool AcceptVassalPeaceCounter(PlayerTypes eA, PlayerTypes eB);
int CvLuaPlayer::lAcceptVassalPeaceCounter(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eA = (PlayerTypes)lua_tointeger(L, 2);
	const PlayerTypes eB = (PlayerTypes)lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->AcceptVassalPeaceCounter(eA, eB));
	return 1;
}
//int GetPendingVassalInvite();
int CvLuaPlayer::lGetPendingVassalInvite(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetPendingVassalInvite());
	return 1;
}
//bool ResolveVassalInvite(bool bAccept);
int CvLuaPlayer::lResolveVassalInvite(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const bool bAccept = lua_toboolean(L, 2);
	lua_pushboolean(L, pkPlayer->ResolveVassalInvite(bAccept));
	return 1;
}
//int CanRequestSubmission(PlayerTypes eProtector);
int CvLuaPlayer::lCanRequestSubmission(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eProtector = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->CanRequestSubmission(eProtector));
	return 1;
}
//int RequestVassalSubmission(PlayerTypes eProtector);
int CvLuaPlayer::lRequestVassalSubmission(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eProtector = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->RequestVassalSubmission(eProtector));
	return 1;
}
//int CanSurrenderTo(PlayerTypes eWinner);
int CvLuaPlayer::lCanSurrenderTo(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eWinner = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->CanSurrenderTo(eWinner));
	return 1;
}
//int SurrenderTo(PlayerTypes eWinner);
int CvLuaPlayer::lSurrenderTo(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eWinner = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->SurrenderTo(eWinner));
	return 1;
}
//int GetPendingWarOrder(int iField);
int CvLuaPlayer::lGetPendingWarOrder(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iField = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPendingWarOrder(iField));
	return 1;
}
//bool ResolveWarOrder(bool bObey);
int CvLuaPlayer::lResolveWarOrder(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const bool bObey = lua_toboolean(L, 2);
	lua_pushboolean(L, pkPlayer->ResolveWarOrder(bObey));
	return 1;
}
//int SubmitVassalMemorial(int iType, int iTarget);
int CvLuaPlayer::lSubmitVassalMemorial(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iType = lua_tointeger(L, 2);
	const int iTarget = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->SubmitVassalMemorial(iType, iTarget));
	return 1;
}
//bool IsSuzerainCiv();
int CvLuaPlayer::lIsSuzerainCiv(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->IsSuzerainCiv());
	return 1;
}
//int GetPendingDecreeCount();
int CvLuaPlayer::lGetPendingDecreeCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetPendingDecreeCount());
	return 1;
}
//int GetPendingDecreeField(int iIndex, int iField);
int CvLuaPlayer::lGetPendingDecreeField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	const int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetPendingDecreeField(iIndex, iField));
	return 1;
}
//bool ResolveDecree(int iIndex, bool bAccept);
int CvLuaPlayer::lResolveDecree(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	const bool bAccept = lua_toboolean(L, 3);
	// Optional snapshot prevents a delayed UI/network reply from answering a different decree.
	if (lua_gettop(L) >= 7)
	{
		if (iIndex < 0 || iIndex >= pkPlayer->GetPendingDecreeCount()
			|| pkPlayer->GetPendingDecreeField(iIndex, 0) != lua_tointeger(L, 4)
			|| pkPlayer->GetPendingDecreeField(iIndex, 1) != lua_tointeger(L, 5)
			|| pkPlayer->GetPendingDecreeField(iIndex, 2) + GC.getGame().getGameTurn() != lua_tointeger(L, 6)
			|| pkPlayer->GetPendingDecreeField(iIndex, 3) != lua_tointeger(L, 7))
		{
			lua_pushboolean(L, false);
			return 1;
		}
	}
	lua_pushboolean(L, pkPlayer->ResolveDecree(iIndex, bAccept));
	return 1;
}
//bool IssueDecree(int iType, PlayerTypes eVassal, int iTarget);
int CvLuaPlayer::lIssueDecree(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iType = lua_tointeger(L, 2);
	const PlayerTypes eVassal = (PlayerTypes)lua_tointeger(L, 3);
	const int iTarget = lua_tointeger(L, 4);
	lua_pushboolean(L, pkPlayer->IssueDecree(iType, eVassal, iTarget));
	return 1;
}
//bool CanIssueDecree(int iType, PlayerTypes eVassal, int iTarget);
int CvLuaPlayer::lCanIssueDecree(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iType = lua_tointeger(L, 2);
	const PlayerTypes eVassal = (PlayerTypes)lua_tointeger(L, 3);
	const int iTarget = lua_tointeger(L, 4);
	lua_pushboolean(L, pkPlayer->CanIssueDecree(iType, eVassal, iTarget));
	return 1;
}
//int GetVassalTitle(PlayerTypes eVassal);
int CvLuaPlayer::lGetVassalTitle(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eVassal = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetVassalTitle(eVassal));
	return 1;
}
//int GetConcubineTemplateField(int iTemplate, int iField);
int CvLuaPlayer::lGetConcubineTemplateField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iTemplate = lua_tointeger(L, 2);
	const int iField = lua_tointeger(L, 3);
	CvString sVal = pkPlayer->GetConcubineTemplateField(iTemplate, iField);
	lua_pushstring(L, sVal.c_str());
	return 1;
}
//int GetConcubineCount();
int CvLuaPlayer::lGetConcubineCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetConcubineCount());
	return 1;
}
//int GetConcubineField(int iIndex, int iField);
int CvLuaPlayer::lGetConcubineField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	const int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetConcubineField(iIndex, iField));
	return 1;
}
//int GetConcubineRank(int iIndex);
int CvLuaPlayer::lGetConcubineRank(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetConcubineRank(iIndex));
	return 1;
}
//int GetEmpress();
int CvLuaPlayer::lGetEmpress(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetEmpress());
	return 1;
}
//bool SetEmpress(int iIndex);
int CvLuaPlayer::lSetEmpress(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->SetEmpress(iIndex));
	return 1;
}
//bool FavorConcubine(int iIndex);
int CvLuaPlayer::lFavorConcubine(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->FavorConcubine(iIndex));
	return 1;
}
//bool GiftConcubine(int iIndex);
int CvLuaPlayer::lGiftConcubine(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->GiftConcubine(iIndex));
	return 1;
}
//int GetConcubineGiftGold(int iIndex);
int CvLuaPlayer::lGetConcubineGiftGold(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetConcubineGiftGold(iIndex));
	return 1;
}
//int GetConcubineFavor(int iIndex);
int CvLuaPlayer::lGetConcubineFavor(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetConcubineFavor(iIndex));
	return 1;
}
//bool IsConcubineHostage(int iIndex);
int CvLuaPlayer::lIsConcubineHostage(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->IsConcubineHostage(iIndex));
	return 1;
}
//bool DethroneEmpress();
int CvLuaPlayer::lDethroneEmpress(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushboolean(L, pkPlayer->DethroneEmpress());
	return 1;
}
//int GetConcubineWish(int iIndex);
int CvLuaPlayer::lGetConcubineWish(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetConcubineWish(iIndex));
	return 1;
}
//bool SatisfyConcubineWish(int iIndex);
int CvLuaPlayer::lSatisfyConcubineWish(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->SatisfyConcubineWish(iIndex));
	return 1;
}
//bool CanSatisfyConcubineWish(int iIndex);
int CvLuaPlayer::lCanSatisfyConcubineWish(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->CanSatisfyConcubineWish(iIndex));
	return 1;
}
//bool CanRestoreConcubineHomeland(int iIndex);
int CvLuaPlayer::lCanRestoreConcubineHomeland(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->CanRestoreConcubineHomeland(iIndex));
	return 1;
}
//bool RestoreConcubineHomeland(int iIndex);
int CvLuaPlayer::lRestoreConcubineHomeland(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->RestoreConcubineHomeland(iIndex));
	return 1;
}
//int GetOfficialField(int iPost, int iField);
int CvLuaPlayer::lGetOfficialField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iPost = lua_tointeger(L, 2);
	const int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetOfficialField(iPost, iField));
	return 1;
}
//int GetOfficialCandidateCount();
int CvLuaPlayer::lGetOfficialCandidateCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetOfficialCandidateCount());
	return 1;
}
//int GetOfficialCandidateField(int iIndex, int iField);
int CvLuaPlayer::lGetOfficialCandidateField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	const int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetOfficialCandidateField(iIndex, iField));
	return 1;
}
//bool AppointOfficial(int iPost, int iCandidate);
int CvLuaPlayer::lAppointOfficial(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iPost = lua_tointeger(L, 2);
	const int iCandidate = lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->AppointOfficial(iPost, iCandidate));
	return 1;
}
//bool DismissOfficial(int iPost);
int CvLuaPlayer::lDismissOfficial(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iPost = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->DismissOfficial(iPost));
	return 1;
}
//------------------------------------------------------------------------------
//bool RemoveOfficialCandidate(int iIndex);
int CvLuaPlayer::lRemoveOfficialCandidate(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->RemoveOfficialCandidate(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetOfficialExamStart();
int CvLuaPlayer::lGetOfficialExamStart(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetOfficialExamStart());
	return 1;
}
//------------------------------------------------------------------------------
//int GetOfficialExamCount();
int CvLuaPlayer::lGetOfficialExamCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetOfficialExamCount());
	return 1;
}
//------------------------------------------------------------------------------
//void ClearOfficialExam();
int CvLuaPlayer::lClearOfficialExam(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	pkPlayer->ClearOfficialExam();
	return 0;
}
//------------------------------------------------------------------------------
//int GetProvinceCount();
int CvLuaPlayer::lGetProvinceCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetProvinceCount());
	return 1;
}
//------------------------------------------------------------------------------
//int GetProvinceField(int iProv, int iField);
int CvLuaPlayer::lGetProvinceField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetProvinceField(iProv, iField));
	return 1;
}
//------------------------------------------------------------------------------
//bool CreateProvince(int iNameIndex);
int CvLuaPlayer::lCreateProvince(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iNameIndex = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->CreateProvince(iNameIndex));
	return 1;
}
//------------------------------------------------------------------------------
//bool SetCityProvince(int iCityID, int iProv);
int CvLuaPlayer::lSetCityProvince(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iCityID = lua_tointeger(L, 2);
	int iProv = lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->SetCityProvince(iCityID, iProv));
	return 1;
}
//------------------------------------------------------------------------------
//int GetCityProvince(int iCityID);
int CvLuaPlayer::lGetCityProvince(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iCityID = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetCityProvince(iCityID));
	return 1;
}
//------------------------------------------------------------------------------
//int GetProvinceCityCount(int iProv);
int CvLuaPlayer::lGetProvinceCityCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceCityCount(iProv));
	return 1;
}
//------------------------------------------------------------------------------
//bool AppointProvinceOfficial(int iProv, int iPost, int iCandidate);
int CvLuaPlayer::lAppointProvinceOfficial(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iPost = lua_tointeger(L, 3);
	int iCandidate = lua_tointeger(L, 4);
	lua_pushboolean(L, pkPlayer->AppointProvinceOfficial(iProv, iPost, iCandidate));
	return 1;
}
//------------------------------------------------------------------------------
//void DismissProvinceOfficial(int iProv, int iPost);
int CvLuaPlayer::lDismissProvinceOfficial(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iPost = lua_tointeger(L, 3);
	pkPlayer->DismissProvinceOfficial(iProv, iPost);
	return 0;
}
//int GetProvinceTreasury(int iProv);
int CvLuaPlayer::lGetProvinceTreasury(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceTreasury(iProv));
	return 1;
}
//int GetProvinceTreasuryCap(int iProv);
int CvLuaPlayer::lGetProvinceTreasuryCap(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceTreasuryCap(iProv));
	return 1;
}
//int GetProvinceAutonomy(int iProv);
int CvLuaPlayer::lGetProvinceAutonomy(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceAutonomy(iProv));
	return 1;
}
//void SetProvinceAutonomy(int iProv, int iValue);
int CvLuaPlayer::lSetProvinceAutonomy(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iValue = lua_tointeger(L, 3);
	pkPlayer->SetProvinceAutonomy(iProv, iValue);
	return 0;
}
//bool IsCapitalProvince(int iProv);
int CvLuaPlayer::lIsCapitalProvince(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->IsCapitalProvince(iProv));
	return 1;
}
//------------------------------------------------------------------------------
//int GetNationalStrategy();
int CvLuaPlayer::lGetNationalStrategy(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetNationalStrategy());
	return 1;
}
//------------------------------------------------------------------------------
//void SetNationalStrategy(int iStrategy);
int CvLuaPlayer::lSetNationalStrategy(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iStrategy = lua_tointeger(L, 2);
	pkPlayer->SetNationalStrategy(iStrategy);
	return 0;
}
//------------------------------------------------------------------------------
//int GetProvinceChronicleCount();
int CvLuaPlayer::lGetProvinceChronicleCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetProvinceChronicleCount());
	return 1;
}
//------------------------------------------------------------------------------
//int GetProvinceChronicleField(int iIndex, int iField);
int CvLuaPlayer::lGetProvinceChronicleField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetProvinceChronicleField(iIndex, iField));
	return 1;
}
//------------------------------------------------------------------------------
//int GetProvinceChronicleEventCount(int iIndex);
int CvLuaPlayer::lGetProvinceChronicleEventCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceChronicleEventCount(iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetProvinceChronicleEventField(int iIndex, int iEvent, int iField);
int CvLuaPlayer::lGetProvinceChronicleEventField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	int iEvent = lua_tointeger(L, 3);
	int iField = lua_tointeger(L, 4);
	lua_pushinteger(L, pkPlayer->GetProvinceChronicleEventField(iIndex, iEvent, iField));
	return 1;
}
//------------------------------------------------------------------------------
//int GetProvinceQueueCount(int iProv);
int CvLuaPlayer::lGetProvinceQueueCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceQueueCount(iProv));
	return 1;
}
//int GetProvinceQueueField(int iProv, int iIndex, int iField);
int CvLuaPlayer::lGetProvinceQueueField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iIndex = lua_tointeger(L, 3);
	int iField = lua_tointeger(L, 4);
	lua_pushinteger(L, pkPlayer->GetProvinceQueueField(iProv, iIndex, iField));
	return 1;
}
//bool AddProvinceQueueItem(int iProv, int iType, int iTarget, int iCount);
int CvLuaPlayer::lAddProvinceQueueItem(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iType = lua_tointeger(L, 3);
	int iTarget = lua_tointeger(L, 4);
	int iCount = lua_tointeger(L, 5);
	lua_pushboolean(L, pkPlayer->AddProvinceQueueItem(iProv, iType, iTarget, iCount));
	return 1;
}
//void RemoveProvinceQueueItem(int iProv, int iIndex);
int CvLuaPlayer::lRemoveProvinceQueueItem(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iIndex = lua_tointeger(L, 3);
	pkPlayer->RemoveProvinceQueueItem(iProv, iIndex);
	return 0;
}
//void ClearProvinceQueue(int iProv);
int CvLuaPlayer::lClearProvinceQueue(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	pkPlayer->ClearProvinceQueue(iProv);
	return 0;
}
//int GetProvinceGarrisonCount(int iProv);
int CvLuaPlayer::lGetProvinceGarrisonCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceGarrisonCount(iProv));
	return 1;
}
//int GetProvinceGarrisonTarget(int iProv);
int CvLuaPlayer::lGetProvinceGarrisonTarget(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceGarrisonTarget(iProv));
	return 1;
}
//int GetProvinceMissionField(int iProv, int iField);
int CvLuaPlayer::lGetProvinceMissionField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetProvinceMissionField(iProv, iField));
	return 1;
}
//int GetProvinceMissionFieldAt(int iProv, int iIndex, int iField);
int CvLuaPlayer::lGetProvinceMissionFieldAt(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iIndex = lua_tointeger(L, 3);
	int iField = lua_tointeger(L, 4);
	lua_pushinteger(L, pkPlayer->GetProvinceMissionFieldAt(iProv, iIndex, iField));
	return 1;
}
//int GetProvinceMissionCount(int iProv);
int CvLuaPlayer::lGetProvinceMissionCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceMissionCount(iProv));
	return 1;
}
//bool RemoveProvinceMissionAt(int iProv, int iIndex);
int CvLuaPlayer::lRemoveProvinceMissionAt(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iIndex = lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->RemoveProvinceMissionAt(iProv, iIndex));
	return 1;
}
//int LaunchGlobalRaidMissions();
int CvLuaPlayer::lLaunchGlobalRaidMissions(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->LaunchGlobalRaidMissions());
	return 1;
}
//int ReinforceAllWarProvinces();
int CvLuaPlayer::lReinforceAllWarProvinces(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->ReinforceAllWarProvinces());
	return 1;
}
//void SetProvinceMission(int iProv, int iType, int iX, int iY, int iDeadline, bool bCrossBorder);
int CvLuaPlayer::lSetProvinceMission(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iType = lua_tointeger(L, 3);
	int iX = lua_tointeger(L, 4);
	int iY = lua_tointeger(L, 5);
	int iDeadline = lua_tointeger(L, 6);
	bool bCrossBorder = lua_toboolean(L, 7) != 0;
	pkPlayer->SetProvinceMission(iProv, iType, iX, iY, iDeadline, bCrossBorder);
	return 0;
}
//void ClearProvinceMission(int iProv);
int CvLuaPlayer::lClearProvinceMission(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	pkPlayer->ClearProvinceMission(iProv);
	return 0;
}
//int LevyProvinceGarrison(int iProv);
int CvLuaPlayer::lLevyProvinceGarrison(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->LevyProvinceGarrison(iProv));
	return 1;
}
//void ReturnProvinceGarrison(int iProv);
int CvLuaPlayer::lReturnProvinceGarrison(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	pkPlayer->ReturnProvinceGarrison(iProv);
	return 0;
}
//int GetProvinceLevyCount(int iProv);
int CvLuaPlayer::lGetProvinceLevyCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceLevyCount(iProv));
	return 1;
}
//int GetOfficialAutonomy(int iPost);
int CvLuaPlayer::lGetOfficialAutonomy(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iPost = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetOfficialAutonomy(iPost));
	return 1;
}
//void SetOfficialAutonomy(int iPost, int iValue);
int CvLuaPlayer::lSetOfficialAutonomy(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iPost = lua_tointeger(L, 2);
	int iValue = lua_tointeger(L, 3);
	pkPlayer->SetOfficialAutonomy(iPost, iValue);
	return 0;
}
//int GetMemorialBacklog(int iPost);
int CvLuaPlayer::lGetMemorialBacklog(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iPost = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMemorialBacklog(iPost));
	return 1;
}
//int GetMemorialAdvice(int iIndex);
int CvLuaPlayer::lGetMemorialAdvice(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iIndex = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetMemorialAdvice(iIndex));
	return 1;
}
//int GetProvinceWar(int iProv);
int CvLuaPlayer::lGetProvinceWar(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceWar(iProv));
	return 1;
}
//int GetProvinceMobilization();
int CvLuaPlayer::lGetProvinceMobilization(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetProvinceMobilization());
	return 1;
}
//void SetProvinceMobilization(int iValue);
int CvLuaPlayer::lSetProvinceMobilization(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iValue = lua_tointeger(L, 2);
	pkPlayer->SetProvinceMobilization(iValue);
	return 0;
}
//int GetProvinceBorder(int iProv);
int CvLuaPlayer::lGetProvinceBorder(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceBorder(iProv));
	return 1;
}
//void SetProvinceBorder(int iProv, int iValue);
int CvLuaPlayer::lSetProvinceBorder(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iValue = lua_tointeger(L, 3);
	pkPlayer->SetProvinceBorder(iProv, iValue);
	return 0;
}
//int OrderLevyToProvince(int iProv);
int CvLuaPlayer::lOrderLevyToProvince(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->OrderLevyToProvince(iProv));
	return 1;
}
//void OrderLevyRally(int iX, int iY);
int CvLuaPlayer::lOrderLevyRally(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iX = lua_tointeger(L, 2);
	int iY = lua_tointeger(L, 3);
	pkPlayer->OrderLevyRally(iX, iY);
	return 0;
}
//int DispatchSupportToProvince(int iProv, int iSourceProv, int iCount);
int CvLuaPlayer::lDispatchSupportToProvince(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iSourceProv = luaL_optint(L, 3, -1);
	int iCount = luaL_optint(L, 4, -1);
	lua_pushinteger(L, pkPlayer->DispatchSupportToProvince(iProv, iSourceProv, iCount));
	return 1;
}
//int GetProvinceReportCount(int iProv);
int CvLuaPlayer::lGetProvinceReportCount(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetProvinceReportCount(iProv));
	return 1;
}
//int GetProvinceReportField(int iProv, int iIndex, int iField);
int CvLuaPlayer::lGetProvinceReportField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iIndex = lua_tointeger(L, 3);
	int iField = lua_tointeger(L, 4);
	lua_pushinteger(L, pkPlayer->GetProvinceReportField(iProv, iIndex, iField));
	return 1;
}
//void AutoFillProvinceProduction();
int CvLuaPlayer::lAutoFillProvinceProduction(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	pkPlayer->AutoFillProvinceProduction();
	return 0;
}
//bool DepositProvinceTreasury(int iProv, int iGold);
int CvLuaPlayer::lDepositProvinceTreasury(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iGold = lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->DepositProvinceTreasury(iProv, iGold));
	return 1;
}
//bool SpendProvinceTreasury(int iProv, int iGold);
int CvLuaPlayer::lSpendProvinceTreasury(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	int iProv = lua_tointeger(L, 2);
	int iGold = lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->SpendProvinceTreasury(iProv, iGold));
	return 1;
}
//int GetOfficialAdvicePost();
int CvLuaPlayer::lGetOfficialAdvicePost(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetOfficialAdvicePost());
	return 1;
}
//int GetOfficialAdviceTurn();
int CvLuaPlayer::lGetOfficialAdviceTurn(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetOfficialAdviceTurn());
	return 1;
}
//bool ResolveOfficialAdvice(bool bAdopt);
int CvLuaPlayer::lResolveOfficialAdvice(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const bool bAdopt = lua_toboolean(L, 2) != 0;
	lua_pushboolean(L, pkPlayer->ResolveOfficialAdvice(bAdopt));
	return 1;
}
//int GetOfficialEffectPercent(int iPost);
int CvLuaPlayer::lGetOfficialEffectPercent(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const int iPost = lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetOfficialEffectPercent(iPost));
	return 1;
}
//int TryReleaseVassal(PlayerTypes eVassal);
int CvLuaPlayer::lTryReleaseVassal(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eVassal = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->TryReleaseVassal(eVassal));
	return 1;
}
//bool ForceReleaseVassal(PlayerTypes eVassal);
int CvLuaPlayer::lForceReleaseVassal(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eVassal = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->ForceReleaseVassal(eVassal));
	return 1;
}
//bool KeepVassal(PlayerTypes eVassal);
int CvLuaPlayer::lKeepVassal(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eVassal = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->KeepVassal(eVassal));
	return 1;
}
//int GetVassalPeaceCounterField(PlayerTypes eA, PlayerTypes eB, int iField);
int CvLuaPlayer::lGetVassalPeaceCounterField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eA = (PlayerTypes)lua_tointeger(L, 2);
	const PlayerTypes eB = (PlayerTypes)lua_tointeger(L, 3);
	const int iField = lua_tointeger(L, 4);
	lua_pushinteger(L, pkPlayer->GetVassalPeaceCounterField(eA, eB, iField));
	return 1;
}
//bool AcceptVassalPeaceCounterEx(PlayerTypes eA, PlayerTypes eB, PlayerTypes ePayer, int iGoldPercent, bool bReturnCities, PlayerTypes eCensure);
int CvLuaPlayer::lAcceptVassalPeaceCounterEx(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eA = (PlayerTypes)lua_tointeger(L, 2);
	const PlayerTypes eB = (PlayerTypes)lua_tointeger(L, 3);
	const PlayerTypes ePayer = (PlayerTypes)lua_tointeger(L, 4);
	const int iGoldPercent = lua_tointeger(L, 5);
	const bool bReturnCities = lua_toboolean(L, 6);
	const PlayerTypes eCensure = (PlayerTypes)lua_tointeger(L, 7);
	lua_pushboolean(L, pkPlayer->AcceptVassalPeaceCounterEx(eA, eB, ePayer, iGoldPercent, bReturnCities, eCensure));
	return 1;
}
//int GetStrongestLandUnit();
int CvLuaPlayer::lGetStrongestLandUnit(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetStrongestLandUnit());
	return 1;
}
//int GetStrongestLandUnitCost();
int CvLuaPlayer::lGetStrongestLandUnitCost(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	lua_pushinteger(L, pkPlayer->GetStrongestLandUnitCost());
	return 1;
}
//bool GiftUnitToVassal(PlayerTypes eVassal, int iUnitID);
int CvLuaPlayer::lGiftUnitToVassal(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eVassal = (PlayerTypes)lua_tointeger(L, 2);
	const int iUnitID = lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->GiftUnitToVassal(eVassal, iUnitID));
	return 1;
}
//bool SpawnUnitForVassal(PlayerTypes eVassal);
int CvLuaPlayer::lSpawnUnitForVassal(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eVassal = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->SpawnUnitForVassal(eVassal));
	return 1;
}
//bool OrderVassalJoinWar(PlayerTypes eVassal, PlayerTypes eTarget);
int CvLuaPlayer::lOrderVassalJoinWar(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eVassal = (PlayerTypes)lua_tointeger(L, 2);
	const PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->OrderVassalJoinWar(eVassal, eTarget));
	return 1;
}
//bool DoEmbargoMonopoly(PlayerTypes eTarget);
int CvLuaPlayer::lDoEmbargoMonopoly(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->DoEmbargoMonopoly(eTarget));
	return 1;
}
//void DenounceTarget(PlayerTypes eTarget);
int CvLuaPlayer::lDenounceTarget(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	pkPlayer->DenounceTarget(eTarget);
	return 0;
}
//void OrderPermanentAllyCityStatesWar(PlayerTypes eTarget);
int CvLuaPlayer::lOrderPermanentAllyCityStatesWar(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	pkPlayer->OrderPermanentAllyCityStatesWar(eTarget);
	return 0;
}
//bool DoTradeBlock(PlayerTypes eTarget);
int CvLuaPlayer::lDoTradeBlock(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->DoTradeBlock(eTarget));
	return 1;
}
//int ProposePeaceDemand(...);
int CvLuaPlayer::lProposePeaceDemand(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	const PlayerTypes eBeneficiary = (PlayerTypes)lua_tointeger(L, 3);
	const int iGoldPercent = lua_tointeger(L, 4);
	const bool bReturnCities = lua_toboolean(L, 5);
	const bool bCedeCity = lua_toboolean(L, 6);
	const bool bCeaseFire = lua_toboolean(L, 7);
	lua_pushinteger(L, pkPlayer->ProposePeaceDemand(eTarget, eBeneficiary, iGoldPercent, bReturnCities, bCedeCity, bCeaseFire));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPeaceReturnCityCount(PlayerTypes eTarget);
int CvLuaPlayer::lGetPeaceReturnCityCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPeaceReturnCityCount(eTarget));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPeaceReturnCityField(PlayerTypes eTarget, int iIndex);
int CvLuaPlayer::lGetPeaceReturnCityField(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	int iIndex = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetPeaceReturnCityField(eTarget, iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPeaceCedeCityCount(PlayerTypes eTarget);
int CvLuaPlayer::lGetPeaceCedeCityCount(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushinteger(L, pkPlayer->GetPeaceCedeCityCount(eTarget));
	return 1;
}
//------------------------------------------------------------------------------
//int GetPeaceCedeCityField(PlayerTypes eTarget, int iIndex);
int CvLuaPlayer::lGetPeaceCedeCityField(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	int iIndex = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetPeaceCedeCityField(eTarget, iIndex));
	return 1;
}
//------------------------------------------------------------------------------
//int ProposePeaceDemandWithCity(PlayerTypes eTarget, PlayerTypes eBeneficiary, int iGoldPercent, int iReturnCityID, int iCedeCityID, bool bCeaseFire);
int CvLuaPlayer::lProposePeaceDemandWithCity(lua_State* L)
{
	CvPlayerAI* pkPlayer = GetInstance(L);
	PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	PlayerTypes eBeneficiary = (PlayerTypes)lua_tointeger(L, 3);
	int iGoldPercent = lua_tointeger(L, 4);
	int iReturnCityID = lua_tointeger(L, 5);
	int iCedeCityID = lua_tointeger(L, 6);
	bool bCeaseFire = lua_toboolean(L, 7) != 0;
	lua_pushinteger(L, pkPlayer->ProposePeaceDemandWithCity(eTarget, eBeneficiary, iGoldPercent, iReturnCityID, iCedeCityID, bCeaseFire));
	return 1;
}
//int GetPeaceCounterField(PlayerTypes eTarget, int iField);
int CvLuaPlayer::lGetPeaceCounterField(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	const int iField = lua_tointeger(L, 3);
	lua_pushinteger(L, pkPlayer->GetPeaceCounterField(eTarget, iField));
	return 1;
}
//bool AcceptPeaceCounter(PlayerTypes eTarget, PlayerTypes eBeneficiary);
int CvLuaPlayer::lAcceptPeaceCounter(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eTarget = (PlayerTypes)lua_tointeger(L, 2);
	const PlayerTypes eBeneficiary = (PlayerTypes)lua_tointeger(L, 3);
	lua_pushboolean(L, pkPlayer->AcceptPeaceCounter(eTarget, eBeneficiary));
	return 1;
}
//bool PunishVassal(PlayerTypes eVassal);
int CvLuaPlayer::lPunishVassal(lua_State* L)
{
	CvPlayer* pkPlayer = GetInstance(L);
	const PlayerTypes eVassal = (PlayerTypes)lua_tointeger(L, 2);
	lua_pushboolean(L, pkPlayer->PunishVassal(eVassal));
	return 1;
}
