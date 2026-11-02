/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */
#pragma once

#ifndef CIV5_MINOR_CIV_AI_H
#define CIV5_MINOR_CIV_AI_H

#include <CvLocalization.h>

#define SAFE_ESTIMATE_NUM_XML_WIDGETS 100

#define ENABLE_QUESTS_AT_START false
#define ENABLE_PERMANENT_WAR false
#define SAFE_ESTIMATE_NUM_QUESTS_PER_PLAYER (5)

// Hard floor for a permanent ally's influence, far above any normal attainable value, so the ally cannot be displaced
#define PERMANENT_ALLY_INFLUENCE_FLOOR 10000

enum MinorCivStatusTypes
{
    NO_MINOR_CIV_STATUS_TYPE = -1,

    MINOR_CIV_STATUS_NORMAL,
    MINOR_CIV_STATUS_ELEVATED,
    MINOR_CIV_STATUS_CRITICAL,

    NUM_MINOR_CIV_STATUS_TYPES,
};
FDataStream& operator<<(FDataStream&, const MinorCivStatusTypes&);
FDataStream& operator>>(FDataStream&, MinorCivStatusTypes&);

enum MinorCivPersonalityTypes
{
    NO_MINOR_CIV_PERSONALITY_TYPE = -1,

    MINOR_CIV_PERSONALITY_FRIENDLY,
    MINOR_CIV_PERSONALITY_NEUTRAL,
    MINOR_CIV_PERSONALITY_HOSTILE,
    MINOR_CIV_PERSONALITY_IRRATIONAL,

    NUM_MINOR_CIV_PERSONALITY_TYPES,
};
FDataStream& operator<<(FDataStream&, const MinorCivPersonalityTypes&);
FDataStream& operator>>(FDataStream&, MinorCivPersonalityTypes&);

// =====================================================================
// City-state quest types are fully database driven (autoincrement ID in Quests); no ID enum.
//   QuestTypes      -- quest type = database row ID
//   QuestBehaviors  -- quest behavior (semantic dispatch, independent of ID)
//   g_QuestTypeIDs  -- IDs resolved from the Type strings at startup
// =====================================================================
typedef int QuestTypes;

#define NO_QUEST_TYPE (-1)
#define MAX_QUEST_TYPES (64)

enum QuestBehaviors
{
	QB_NONE = 0,
	QB_ROUTE,
	QB_KILL_CAMP,
	QB_CONNECT_RESOURCE,
	QB_CONSTRUCT_WONDER,
	QB_GREAT_PERSON,
	QB_KILL_CITY_STATE,
	QB_FIND_PLAYER,
	QB_FIND_NATURAL_WONDER,
	QB_GIVE_GOLD,
	QB_PLEDGE_TO_PROTECT,
	QB_CONTEST_CULTURE,
	QB_CONTEST_FAITH,
	QB_CONTEST_TECHS,
	QB_INVEST,
	QB_BULLY_CITY_STATE,
	QB_DENOUNCE_MAJOR,
	QB_SPREAD_RELIGION,
	QB_TRADE_ROUTE,
	QB_RESEARCH_TECH,
	QB_CONSTRUCT_NATIONAL_WONDER,
	QB_SPREAD_BUILDING,
	QB_FIND_CITY_STATE,
	QB_DISCONNECT_TRADE_ROUTE,
	QB_BECOME_ALLY,
	QB_RIG_ELECTION,
	QB_DECLARE_WAR,
	QB_CAPTURE_ORIGINAL_CAPITAL,
	QB_LEAGUE_PROTECT_CITY_STATE,
	QB_LEAGUE_SANCTION,
	QB_LEAGUE_REPEAL_EMBARGO,
	QB_DONATE_GOLD,
	QB_RESEARCH_AGREEMENT,
	QB_CONTEST_WORLD_WONDERS,
	QB_CONTEST_CONVERTS,
	QB_CONTEST_GREAT_PEOPLE,
	QB_CONTEST_CITIES_FOUNDED,
	QB_CONTEST_CITIES_CAPTURED,
	QB_TRADE_ROUTE_TO_CITY
};

struct CvQuestTypeIDs
{
	int ROUTE;
	int KILL_CAMP;
	int CONNECT_RESOURCE;
	int CONSTRUCT_WONDER;
	int GREAT_PERSON;
	int KILL_CITY_STATE;
	int FIND_PLAYER;
	int FIND_NATURAL_WONDER;
	int GIVE_GOLD;
	int PLEDGE_TO_PROTECT;
	int CONTEST_CULTURE;
	int CONTEST_FAITH;
	int CONTEST_TECHS;
	int INVEST;
	int BULLY_CITY_STATE;
	int DENOUNCE_MAJOR;
	int SPREAD_RELIGION;
	int TRADE_ROUTE;
	int RESEARCH_TECH;
	int CONSTRUCT_NATIONAL_WONDER;
	int SPREAD_BUILDING;
	int FIND_CITY_STATE;
	int DISCONNECT_TRADE_ROUTE;
	int BECOME_ALLY;
	int RIG_ELECTION;
	int DECLARE_WAR;
	int CAPTURE_ORIGINAL_CAPITAL;
	int LEAGUE_PROTECT_CITY_STATE;
	int LEAGUE_SANCTION;
	int LEAGUE_REPEAL_EMBARGO;
	int DONATE_GOLD;
	int RESEARCH_AGREEMENT;
	int CONTEST_WORLD_WONDERS;
	int CONTEST_CONVERTS;
	int CONTEST_GREAT_PEOPLE;
	int CONTEST_CITIES_FOUNDED;
	int CONTEST_CITIES_CAPTURED;
	int TRADE_ROUTE_TO_CITY;
};

extern CvQuestTypeIDs g_QuestTypeIDs;

// Called once the Quests table has been loaded (CvDllDatabaseUtility)
void CvQuestTypeIDsInit();

// Quest ID -> behavior; QB_NONE for unknown IDs
QuestBehaviors GetQuestBehavior(QuestTypes eType);

// ---------------------------------------------------------------------
// Data-driven quests: the Metric column selects the contest score source
// ---------------------------------------------------------------------
enum QuestMetrics
{
	QM_NONE = 0,
	QM_CULTURE,
	QM_FAITH,
	QM_TECHS,
	QM_WORLD_WONDERS,
	QM_CONVERTS,
	QM_GREAT_PEOPLE,
	QM_CITIES_FOUNDED,
	QM_CITIES_CAPTURED,
	QM_GOLD_GIFTED
};

QuestMetrics GetQuestMetric(QuestTypes eType);
int QuestMetricCurrentValue(QuestMetrics eMetric, PlayerTypes ePlayer, PlayerTypes eMinor);


typedef FStaticVector< PlayerTypes, MAX_PLAYERS, true, c_eCiv5GameplayDLL > CivsList;
typedef CvWeightedVector< PlayerTypes, MAX_PLAYERS, true > WeightedCivsList;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//  CLASS:      CvMinorCivQuest
//!  \brief		Quest given by a minor civ to a player
//
//!  Author:	Anton Strenger
//
//!  Key Attributes:
//!  - Will be contained inside the CvMinorCivAI of the minor civ that gave the quest
//!  - Plan is to be mostly accessed by CvMinorCivAI class, but perhaps by other gameplay classes as well
//!  - May be extended with functions for checking if quest is complete, etc.
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
class CvMinorCivQuest
{
public:
	// Constants
	static const int NO_QUEST_DATA = -1;
	static const int NO_TURN = -1;

	// Functions

	CvMinorCivQuest();
	CvMinorCivQuest(PlayerTypes eMinor, PlayerTypes eAssignedPlayer, QuestTypes eType);

	~CvMinorCivQuest();

	PlayerTypes GetMinor() const;
	PlayerTypes GetPlayerAssignedTo() const;
	QuestTypes GetType() const;
	int GetStartTurn() const;
	int GetEndTurn() const;
	int GetTurnsRemaining(int iCurrentTurn) const;
#if defined(MOD_EVENTS_QUESTS)
	int GetTurnsDuration() const;
#endif
	int GetPrimaryData() const;
	int GetSecondaryData() const;
	int GetInfluenceReward() const;

	// Contest helper functions
	int GetContestValueForPlayer(PlayerTypes ePlayer);
	int GetContestValueForLeader();
	CivsList GetContestLeaders();

#if defined(MOD_EVENTS_QUESTS)
	bool UseEvents() const;
	bool IsInternal() const;
#endif

	// Quest status for assigned player
	bool IsContestLeader(PlayerTypes ePlayer = NO_PLAYER);
	bool IsComplete();
	bool IsRevoked();
	bool IsExpired();
	bool IsObsolete();
	bool IsHandled();
	void SetHandled(bool bValue);

	// Starting and finishing
	//! Initialises the quest's target data and sends the start notification. Returns false when the
	//! target cannot be resolved any more (the caller must not keep the quest in that case).
	bool DoStartQuest(int iStartTurn, PlayerTypes eForcedTarget = NO_PLAYER);
	void DoStartQuestUsingExistingData(CvMinorCivQuest* pExistingQuest);
	bool DoFinishQuest();
	bool DoCancelQuest();

	// Public data
	PlayerTypes m_eMinor;
	PlayerTypes m_eAssignedPlayer;
	QuestTypes m_eType;
	int m_iStartTurn;
	int m_iData1;
	int m_iData2;
	bool m_bHandled;
#if defined(MOD_EVENTS_QUESTS)
	CvQuestInfo* m_pQuestInfo;
#endif
};
FDataStream& operator>>(FDataStream&, CvMinorCivQuest&);
FDataStream& operator<<(FDataStream&, const CvMinorCivQuest&);


class CvPlayer;

typedef FStaticVector< CvMinorCivQuest, SAFE_ESTIMATE_NUM_QUESTS_PER_PLAYER, false, c_eCiv5GameplayDLL > QuestListForPlayer; // will grow size if needed
typedef FStaticVector< QuestListForPlayer, MAX_MAJOR_CIVS, false, c_eCiv5GameplayDLL > QuestListForAllPlayers;

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//  CLASS:      CvMinorCivAI
//!  \brief		Special Information relating to Minor Civs only
//
//!  Author:	Jon Shafer
//
//!  Key Attributes:
//!  - Plan is it will be contained in CvPlayerState object within CvPlayer class
//!  - Should be one instance for each Minor Civ (right now there's one for EVERY Player though)
//!  - Accessed by any class that needs information relating to Minor Civs
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

// Economic Aid termination reason (Super Power V11)
enum EconomicAidTerminationReason
{
	ECON_AID_TERM_NONE = 0,      // normal / not terminated
	ECON_AID_TERM_PLAYER_QUIT,   // player quit: ally -20 influence + locked for this round
	ECON_AID_TERM_WAR,           // player declared war on the city-state: settled as mid-round quit (ally -20 + locked)
	ECON_AID_TERM_ALLY_PACT,     // city-state joined via ally pact: terminate without penalty, can rejoin this round after peace
};

// Number of cities a city-state spread-building quest asks the player to build the building in
#define MINOR_CIV_QUEST_SPREAD_BUILDING_CITIES 3

class CvMinorCivAI
{
public:
	CvMinorCivAI(void);
	~CvMinorCivAI(void);
	void Init(CvPlayer* pPlayer);
	void Uninit();
	void Reset();
	void ResetQuestList();
	void Read(FDataStream& kStream);
	void Write(FDataStream& kStream) const;

	void DoPickInitialItems();

	CvPlayer* GetPlayer();

	MinorCivTypes GetMinorCivType() const;

	MinorCivPersonalityTypes GetPersonality() const;
#if defined(MOD_API_EXTENSIONS)
	void SetPersonality(MinorCivPersonalityTypes ePersonality);
#endif
	void DoPickPersonality();

	MinorCivTraitTypes GetTrait() const;

	bool IsHasUniqueUnit() const;
	UnitTypes GetUniqueUnit() const;
	void SetUniqueUnit(UnitTypes eUnit);
	void DoPickUniqueUnit();

	// ******************************
	// Main functions
	// ******************************

	void DoTurn();

	void DoChangeAliveStatus(bool bAlive);

	void DoFirstContactWithMajor(TeamTypes eTeam, bool bSuppressMessages);

	void DoTestEndWarsVSMinors(PlayerTypes eOldAlly, PlayerTypes eNewAlly);
#if defined(MOD_GLOBAL_CS_NO_ALLIED_SKIRMISHES)
	void DoTestEndSkirmishes(PlayerTypes eNewAlly);
#endif

	void DoTurnStatus();
	MinorCivStatusTypes GetStatus() const;

	void DoAddStartingResources(CvPlot* pCityPlot);
#if defined(MOD_GLOBAL_VENICE_KEEPS_RESOURCES) ||  defined(MOD_GLOBAL_CS_MARRIAGE_KEEPS_RESOURCES)
	void DoRemoveStartingResources(CvPlot* pCityPlot, bool bKeepResources);
#else
	void DoRemoveStartingResources(CvPlot* pCityPlot);
#endif

	void AddNotification(CvString sString, CvString sSummaryString, PlayerTypes ePlayer, int iX = -1, int iY = -1);
	void AddQuestNotification(CvString sString, CvString sSummaryString, PlayerTypes ePlayer, int iX = -1, int iY = -1, bool bNewQuest = false);
	void AddBuyoutNotification(CvString sString, CvString sSummaryString, PlayerTypes ePlayer, int iX = -1, int iY = -1);

	// ******************************
	// Threatened by Barbarians event
	// ******************************

	bool IsThreateningBarbariansEventActiveForPlayer(PlayerTypes ePlayer);
	int GetNumThreateningBarbarians();

	void DoTestThreatenedAnnouncement();
	int GetTurnsSinceThreatenedAnnouncement() const;
	void SetTurnsSinceThreatenedAnnouncement(int iValue);
	void ChangeTurnsSinceThreatenedAnnouncement(int iChange);
	void DoTestThreatenedAnnouncementForPlayer(PlayerTypes ePlayer);
	bool IsPlayerCloseEnoughForThreatenedAnnouncement(PlayerTypes eMajor);
	
	void DoThreateningBarbKilled(PlayerTypes eKillingPlayer, int iX, int iY);

	// ******************************
	// Proxy War event
	// ******************************

	void DoTestProxyWarAnnouncement();
	void DoTestProxyWarAnnouncementOnFirstContact(PlayerTypes eMajor);

	bool IsProxyWarActiveForMajor(PlayerTypes eMajor, PlayerTypes eOtherMajor);
	bool IsProxyWarActiveForMajor(PlayerTypes eMajor);

	// ******************************
	// ***** Quests *****
	// ******************************

	void DoTurnQuests();

	int GetFirstPossibleTurnForPersonalQuests() const;
	int GetFirstPossibleTurnForGlobalQuests() const;
	int GetMaxActivePersonalQuestsForPlayer() const;
	int GetMaxActiveGlobalQuests() const;

	void DoTestStartGlobalQuest();
	// Super Power V11: pveExclude (optional) forbids handing back quest types the caller just
	// dropped, used by the aid-point quest reroll so a reroll cannot return the old quests.
	// iForcedDraw (optional, < 0 = off) supplies an already-drawn random value instead of pulling
	// one from the shared stream, so the reroll can advance the stream by a fixed amount up front.
	void DoTestStartPersonalQuest(PlayerTypes ePlayer, const std::vector<QuestTypes>* pveExclude = NULL, int iForcedDraw = -1);
	void AddQuestForPlayer(PlayerTypes ePlayer, QuestTypes eType, int iStartTurn, PlayerTypes eForcedTarget = NO_PLAYER);
	void AddQuestCopyForPlayer(PlayerTypes ePlayer, CvMinorCivQuest* pQuest);
	void DoTestQuestsOnFirstContact(PlayerTypes eMajor);

	void DoTestActiveQuests(bool bTestComplete, bool bTestObsolete);
	void DoTestActiveQuestsForPlayer(PlayerTypes ePlayer, bool bTestComplete, bool bTestObsolete, QuestTypes eSpecifyQuestType = NO_QUEST_TYPE);
	void DoCompletedQuests();
	WeightedCivsList CalculateFriendshipFromQuests();
	void DoCompletedQuestsForPlayer(PlayerTypes ePlayer, QuestTypes eSpecifyQuestType = NO_QUEST_TYPE);
	void DoObsoleteQuests();
	void DoObsoleteQuestsForPlayer(PlayerTypes ePlayer, QuestTypes eSpecifyQuestType = NO_QUEST_TYPE);
	void DoQuestsCleanup();
	void DoQuestsCleanupForPlayer(PlayerTypes ePlayer);

	bool IsEnabledQuest(QuestTypes eQuest);
	bool IsValidQuestForPlayer(PlayerTypes ePlayer, QuestTypes eQuest);
	bool IsValidQuestCopyForPlayer(PlayerTypes ePlayer, CvMinorCivQuest* pQuest);
	bool IsGlobalQuest(QuestTypes eQuest) const;
	bool IsPersonalQuest(QuestTypes eQuest) const;
	int GetMinPlayersNeededForQuest(QuestTypes eQuest) const;
	int GetPersonalityQuestBias(QuestTypes eQuest);

	int GetNumActiveGlobalQuests() const;
	int GetNumActiveQuestsForPlayer(PlayerTypes ePlayer) const;
	int GetNumActivePersonalQuestsForPlayer(PlayerTypes ePlayer) const;
	bool IsActiveQuestForPlayer(PlayerTypes ePlayer, QuestTypes eType);
	bool IsQuestExpired(PlayerTypes ePlayer, QuestTypes eType);
	void EndAllActiveQuestsForPlayer(PlayerTypes ePlayer);

	// SP extended quests: drop a single active quest of the given type from the player's list
	void CancelQuestForPlayer(PlayerTypes ePlayer, MinorCivQuestTypes eType);
	void CancelBannedBuildingQuests();

	int GetNumDisplayedQuestsForPlayer(PlayerTypes ePlayer);
	bool IsDisplayedQuestForPlayer(PlayerTypes ePlayer, QuestTypes eType);

	void DoTestSeedGlobalQuestCountdown(bool bForceSeed = false);
	int GetGlobalQuestCountdown();
	void SetGlobalQuestCountdown(int iValue);
	void ChangeGlobalQuestCountdown(int iChange);
	void DoTestSeedQuestCountdownForPlayer(PlayerTypes ePlayer, bool bForceSeed = false);
	int GetQuestCountdownForPlayer(PlayerTypes ePlayer);
	void SetQuestCountdownForPlayer(PlayerTypes ePlayer, int iValue);
	void ChangeQuestCountdownForPlayer(PlayerTypes ePlayer, int iChange);

	// For debugging and testing:
	bool AddQuestIfAble(PlayerTypes eMajor, QuestTypes eQuest);

	// Specific Details for Quests:

	int GetQuestData1(PlayerTypes ePlayer, QuestTypes eType) const;
	int GetQuestData2(PlayerTypes ePlayer, QuestTypes eType) const;
	int GetQuestStartTurn(PlayerTypes ePlayer, QuestTypes eType) const;
	int GetQuestTurnsRemaining(PlayerTypes ePlayer, QuestTypes eType, int iGameTurn) const;
#if defined(MOD_EVENTS_QUESTS)
	int GetQuestTurnsDuration(PlayerTypes ePlayer, QuestTypes eType) const;
#endif
	bool IsContestLeader(PlayerTypes ePlayer, QuestTypes eType);
	int GetContestValueForLeader(QuestTypes eType);
	int GetContestValueForPlayer(PlayerTypes ePlayer, QuestTypes eType);

	bool IsRouteConnectionEstablished(PlayerTypes eMajor) const;
	void SetRouteConnectionEstablished(PlayerTypes eMajor, bool bValue);
	CvPlot* GetBestNearbyCampToKill();
	ResourceTypes GetNearbyResourceForQuest(PlayerTypes ePlayer);
	BuildingTypes GetBestWonderForQuest(PlayerTypes ePlayer);
	UnitTypes GetBestGreatPersonForQuest(PlayerTypes ePlayer);
	TechTypes GetBestTechForQuest(PlayerTypes ePlayer);
	BuildingTypes GetBestNationalWonderForQuest(PlayerTypes ePlayer);
	BuildingTypes GetBestBuildingForQuest(PlayerTypes ePlayer, int iTargetCities = MINOR_CIV_QUEST_SPREAD_BUILDING_CITIES);
	PlayerTypes GetBestCityStateToFind(PlayerTypes ePlayer);
	PlayerTypes GetBestTradeRouteTargetForQuest(PlayerTypes ePlayer);
	PlayerTypes GetBestWarTargetForQuest(PlayerTypes ePlayer);
	PlayerTypes GetBestOriginalCapitalTargetForQuest(PlayerTypes ePlayer);
	PlayerTypes GetBestResearchAgreementTargetForQuest(PlayerTypes ePlayer);
	bool CanPairForResearchAgreementQuest(PlayerTypes ePlayer, PlayerTypes eOther);
	bool HasResearchAgreementTargetForQuest(PlayerTypes ePlayer);
	CvCity* GetBestTradeRouteToCityTargetForQuest(PlayerTypes ePlayer);
	bool HasTradeRouteToCityTargetForQuest(PlayerTypes ePlayer);
	PlayerTypes GetBestCityStateTarget(PlayerTypes eForPlayer);
	PlayerTypes GetMostRecentBullyForQuest() const;
	bool IsWantsMinorDead(PlayerTypes eMinor);
	PlayerTypes GetBestPlayerToFind(PlayerTypes ePlayer);
	bool IsGoodTimeForNaturalWonderQuest(PlayerTypes ePlayer);
	bool IsGoodTimeForGiveGoldQuest();
	bool IsGoodTimeForPledgeToProtectQuest();
	bool IsGoodTimeForDenounceMajorQuest();

	// ******************************
	// ***** Friendship *****
	// ******************************

	void DoFriendship();

	int GetFriendshipChangePerTurnTimes100(PlayerTypes ePlayer);

	int GetEffectiveFriendshipWithMajorTimes100(PlayerTypes ePlayer);
	int GetBaseFriendshipWithMajorTimes100(PlayerTypes ePlayer) const;
	void SetFriendshipWithMajorTimes100(PlayerTypes ePlayer, int iNum, bool bFromQuest = false);
	void ChangeFriendshipWithMajorTimes100(PlayerTypes ePlayer, int iChange, bool bFromQuest = false);

	int GetEffectiveFriendshipWithMajor(PlayerTypes ePlayer);
	int GetBaseFriendshipWithMajor(PlayerTypes ePlayer) const;
	void SetFriendshipWithMajor(PlayerTypes ePlayer, int iNum, bool bFromQuest = false);
	void ChangeFriendshipWithMajor(PlayerTypes ePlayer, int iChange, bool bFromQuest = false);

	int GetFriendshipAnchorWithMajor(PlayerTypes ePlayer);
	
	void ResetFriendshipWithMajor(PlayerTypes ePlayer);

	int GetAngerFreeIntrusionCounter(PlayerTypes ePlayer) const;
	void SetAngerFreeIntrusionCounter(PlayerTypes ePlayer, int iNum);
	void ChangeAngerFreeIntrusionCounter(PlayerTypes ePlayer, int iChange);

	void DoUpdateAlliesResourceBonus(PlayerTypes eNewAlly, PlayerTypes eOldAlly);

	int GetMostFriendshipWithAnyMajor(PlayerTypes& eBestPlayer);
	PlayerTypes GetAlly() const;
	void SetAlly(PlayerTypes eNewAlly);
	int GetAlliedTurns() const;

	bool IsAllies(PlayerTypes ePlayer) const;
	bool IsFriends(PlayerTypes ePlayer);

	bool IsEverFriends(PlayerTypes ePlayer);
	void SetEverFriends(PlayerTypes ePlayer, bool bValue);

	bool IsCloseToNotBeingAllies(PlayerTypes ePlayer);
	bool IsCloseToNotBeingFriends(PlayerTypes ePlayer);

	int GetFriendshipLevelWithMajor(PlayerTypes ePlayer);
	int GetFriendshipNeededForNextLevel(PlayerTypes ePlayer);

	void DoFriendshipChangeEffects(PlayerTypes ePlayer, int iOldFriendship, int iNewFriendship, bool bFromQuest = false, bool bIgnoreMinorDeath = false);

	bool IsFriendshipAboveFriendsThreshold(int iFriendship) const;
	int GetFriendsThreshold() const;
	bool IsFriendshipAboveAlliesThreshold(int iFriendship) const;
	bool IsFriendshipAboveAlliesThresholdForPlayer(PlayerTypes ePlayer, int iFriendship) const;
	int GetAlliesThreshold() const;
	int GetAlliesThresholdForPlayer(PlayerTypes ePlayer) const;
	int GetPermanentAllyTargetInfluence(PlayerTypes ePlayer);
	void DoSetBonus(PlayerTypes ePlayer, bool bAdd, bool bFriends, bool bAllies, bool bSuppressNotifications = false, bool bPassedBySomeone = false, PlayerTypes eNewAlly = NO_PLAYER);

	void DoIntrusion();

	// DEPRECATED
	bool IsMajorIntruding(PlayerTypes eMajor) const;
	void SetMajorIntruding(PlayerTypes eMajor, bool bValue);
	// END DEPRECATED

	bool IsPlayerHasOpenBorders(PlayerTypes ePlayer);
	bool IsPlayerHasOpenBordersAutomatically(PlayerTypes ePlayer);

	void DoLiberationByMajor(PlayerTypes eLiberator, TeamTypes eConquerorTeam);

	// Protection
	void DoChangeProtectionFromMajor(PlayerTypes eMajor, bool bProtect, bool bPledgeNowBroken = false);
	bool CanMajorProtect(PlayerTypes eMajor);
	bool CanMajorStartProtection(PlayerTypes eMajor);
	bool CanMajorWithdrawProtection(PlayerTypes eMajor);
	bool IsProtectedByMajor(PlayerTypes eMajor) const;
	bool IsProtectedByAnyMajor() const;
	
	int GetTurnLastPledgedProtectionByMajor(PlayerTypes eMajor) const;
	void SetTurnLastPledgedProtectionByMajor(PlayerTypes eMajor, int iTurn);
	int GetTurnLastPledgeBrokenByMajor(PlayerTypes eMajor) const;
	void SetTurnLastPledgeBrokenByMajor(PlayerTypes eMajor, int iTurn);

	// Economic Aid (Super Power V11)
	void DoChangeEconomicAidFromMajor(PlayerTypes eMajor, bool bAid, EconomicAidTerminationReason eReason = ECON_AID_TERM_NONE);
	bool CanMajorStartEconomicAid(PlayerTypes eMajor);
	bool CanMajorWithdrawEconomicAid(PlayerTypes eMajor);
	bool CanMajorEconomicAid(PlayerTypes eMajor);
	bool IsEconomicAidFromMajor(PlayerTypes eMajor) const;
	bool IsEconomicAidOpenThisRound() const;
	void SetEconomicAidOpenThisRound(bool bOpen);
	bool IsEconomicAidAutoRenew(PlayerTypes eMajor) const;
	void SetEconomicAidAutoRenew(PlayerTypes eMajor, bool bRenew);
	// Economic Aid points (Super Power V11): per-major accumulated aid points on this city-state
	int GetEconomicAidPoints(PlayerTypes eMajor) const;
	void ChangeEconomicAidPoints(PlayerTypes eMajor, int iDelta);
	// Economic Aid point spending (Super Power V11)
	// Reroll this major's personal quests (global quest copies are kept); returns false if no quest could be granted
	bool CanRerollPersonalQuestsForPlayer(PlayerTypes eMajor);
	bool DoRerollPersonalQuestsForPlayer(PlayerTypes eMajor);
	// Preselected military gift unit for this major (NO_UNIT = none); DoSpawnUnit uses it instead of the random pick
	UnitTypes GetPendingGiftUnit(PlayerTypes eMajor) const;
	void SetPendingGiftUnit(PlayerTypes eMajor, UnitTypes eUnit);
	// Bully gold paying the influence loss with aid points instead. No penalty of any kind is applied -
	// the city-state does not even record the bully. Returns false if the bully could not be pulled off.
	bool DoMajorBullyGoldWithAidPoints(PlayerTypes eMajor, int iGold);
	// Aid points charged to bully gold without penalty: twice the influence loss the bully would normally suffer
	int GetBullyGoldAidPointCost(PlayerTypes eMajor);
	void DoBullyTreasuryShare(PlayerTypes eMajor); // seize a share of the city-state treasury on bully gold
	// Wittenberg CS UA: faith-purchase beliefs into the religion the ally leads (up to
	// GetMaxFaithBeliefPurchases() per major; every purchase costs the previous price x multiplier)
	bool DoCityStateFaithBeliefPurchase(PlayerTypes eMajor, BeliefTypes eBelief);
	bool IsFaithBeliefPurchasedByMajor(PlayerTypes eMajor) const;
	void SetFaithBeliefPurchasedByMajor(PlayerTypes eMajor, bool bPurchased);
	int GetFaithBeliefPurchaseCount(PlayerTypes eMajor) const;
	void ChangeFaithBeliefPurchaseCount(PlayerTypes eMajor, int iChange);
	int GetMaxFaithBeliefPurchases() const;
	// Faith cost of the next belief purchase at this city-state (0 = not available or at the limit).
	// The AI difficulty discount is applied only when bApplyAIDiscount is set.
	int GetCityStateFaithBeliefPurchaseCost(PlayerTypes eMajor, bool bApplyAIDiscount) const;
	// Kathmandu CS UA: whether each major has already claimed this turn's first-donation faith refund
	bool GetFaithRefundUsedThisTurn(PlayerTypes eMajor) const;
	void SetFaithRefundUsedThisTurn(PlayerTypes eMajor, bool bUsed);
	// Monaco CS UA: whether each major has already made this turn's first gold donation (the wager)
	bool GetGoldGambleUsedThisTurn(PlayerTypes eMajor) const;
	// Monaco CS UA: the refund multiplier rolled for this turn's first gold donation (-1 = not wagered yet)
	int GetGoldGambleLastMultiplier(PlayerTypes eMajor) const;
	// La Venta CS UA: faith-purchase an idle pantheon belief into this city-state's religion (price doubles per purchase, per major)
	bool DoCityStateFaithPantheonPurchase(PlayerTypes eMajor, BeliefTypes eBelief);
	int GetCityStateFaithPantheonPurchaseCost(PlayerTypes eMajor) const;
	int GetFaithPantheonPurchaseCount(PlayerTypes eMajor) const;
	void SetFaithPantheonPurchaseCount(PlayerTypes eMajor, int iCount);
	void ChangeFaithPantheonPurchaseCount(PlayerTypes eMajor, int iDelta);

	// ************************************
	// ***** Friendship - with Benefits ***** - slewis: woah
	// ************************************

	bool DoMajorCivEraChange(PlayerTypes ePlayer, EraTypes eNewEra);

	int GetScienceFriendshipBonus();
	int GetScienceFriendshipBonusTimes100();
	int GetCurrentScienceFriendshipBonusTimes100(PlayerTypes ePlayer);

	// Culture bonuses
	int GetCultureFlatFriendshipBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA);
	int GetCultureFlatAlliesBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA);
	int GetCurrentCultureFlatBonus(PlayerTypes ePlayer);
	int GetCulturePerBuildingFriendshipBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA);
	int GetCulturePerBuildingAlliesBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA);
	int GetCurrentCulturePerBuildingBonus(PlayerTypes ePlayer);
	int GetCurrentCultureBonus(PlayerTypes ePlayer);

	// Happiness bonuses
	int GetHappinessFlatFriendshipBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA);
	int GetHappinessFlatAlliesBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA);
	int GetCurrentHappinessFlatBonus(PlayerTypes ePlayer);
	int GetHappinessPerLuxuryFriendshipBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA);
	int GetHappinessPerLuxuryAlliesBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA);
	int GetCurrentHappinessPerLuxuryBonus(PlayerTypes ePlayer);
	int GetCurrentHappinessBonus(PlayerTypes ePlayer);

	// Faith bonuses
	int GetFaithFlatFriendshipBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA) const;
	int GetFaithFlatAlliesBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA) const;
	int GetCurrentFaithFlatBonus(PlayerTypes ePlayer);
	int GetCurrentFaithBonus(PlayerTypes ePlayer);

	// Food bonuses
	int GetFriendsCapitalFoodBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA);
	int GetFriendsOtherCityFoodBonus(PlayerTypes ePlayer, EraTypes eAssumeEra = NO_ERA);
	int GetAlliesCapitalFoodBonus(PlayerTypes ePlayer);
	int GetAlliesOtherCityFoodBonus(PlayerTypes ePlayer);
	int GetCurrentCapitalFoodBonus(PlayerTypes ePlayer);
	int GetCurrentOtherCityFoodBonus(PlayerTypes ePlayer);

	// Unit bonuses
	void DoSeedUnitSpawnCounter(PlayerTypes ePlayer, bool bBias = false);
	int GetUnitSpawnCounter(PlayerTypes ePlayer);
	void SetUnitSpawnCounter(PlayerTypes ePlayer, int iValue);
	void ChangeUnitSpawnCounter(PlayerTypes ePlayer, int iChange);
	bool IsUnitSpawningAllowed(PlayerTypes ePlayer);
	bool IsUnitSpawningDisabled(PlayerTypes ePlayer) const;
	void SetUnitSpawningDisabled(PlayerTypes ePlayer, bool bValue);
#if defined(MOD_GLOBAL_CS_GIFTS)
	CvUnit* DoSpawnUnit(PlayerTypes eMajor, bool bLocal = false, bool bExplore = false);
#else
	void DoSpawnUnit(PlayerTypes eMajor);
#endif
	void DoUnitSpawnTurn();
	void DoBuildingPurchase();
	int GetSpawnBaseTurns(PlayerTypes ePlayer);
	int GetCurrentSpawnEstimate(PlayerTypes ePlayer);

	// Buyout by major civ (Austria UA)
	bool IsBoughtOut() const;
	PlayerTypes GetMajorBoughtOutBy() const;
	void SetMajorBoughtOutBy(PlayerTypes eMajor);
	bool CanMajorBuyout(PlayerTypes eMajor);
	int GetBuyoutCost(PlayerTypes eMajor);
#if defined(MOD_GLOBAL_CS_MARRIAGE_KEEPS_RESOURCES)
	void DoBuyout(PlayerTypes eMajor, bool bKeepResources = false);
#else
	void DoBuyout(PlayerTypes eMajor);
#endif

#if defined(MOD_GLOBAL_VENICE_KEEPS_RESOURCES) ||  defined(MOD_GLOBAL_CS_MARRIAGE_KEEPS_RESOURCES)
	void DoAcquire(PlayerTypes eMajor, int& iNumUnits, int& iCapitalX, int& iCapitalY, bool bKeepResources = false);
#else
	void DoAcquire(PlayerTypes eMajor, int& iNumUnits, int& iCapitalX, int& iCapitalY);
#endif

	// ************************************
	// ***** Bullying *****
	// ************************************

	int GetBullyGoldAmount(PlayerTypes eBullyPlayer);

	int CalculateBullyMetric(PlayerTypes eBullyPlayer, bool bForUnit, CvString* sTooltipSink = NULL);

	// Inputs of CalculateBullyMetric that are cached across calls
	const std::vector<int>& GetBullyScanPlots(int iAnchorPlot);
	const std::vector<int>& GetBullyGlobalMilitaryScore();

	int GetBullyInfluenceLoss(PlayerTypes eBullyPlayer, int iOriginalLoss);

	bool CanMajorBullyGold(PlayerTypes ePlayer);
	bool CanMajorBullyGold(PlayerTypes ePlayer, int iSpecifiedBullyMetric);
	CvString GetMajorBullyGoldDetails(PlayerTypes ePlayer);
	bool CanMajorBullyUnit(PlayerTypes ePlayer);
	bool CanMajorBullyUnit(PlayerTypes ePlayer, int iSpecifiedBullyMetric);
	CvString GetMajorBullyUnitDetails(PlayerTypes ePlayer);

	void DoMajorBullyGold(PlayerTypes eBully, int iGold);
	void DoMajorBullyUnit(PlayerTypes eBully, UnitTypes eUnitType);
	
	void DoBulliedByMajorReaction(PlayerTypes eBully, int iInfluenceChangeTimes100);
	// Let other city-states settle any "bully a city-state" quest this fulfils for the bully. Has no
	// other effect, so an unrecorded bully (aid points) still hands the bully every quest reward.
	void NotifyOtherMinorsOfBully(PlayerTypes eBully);

	bool IsEverBulliedByAnyMajor() const;
	bool IsEverBulliedByMajor(PlayerTypes ePlayer) const;
	bool IsRecentlyBulliedByAnyMajor() const; //antonjs: consider: replace with a new fn, GetTurnLastBulliedByAnyMajor
	bool IsRecentlyBulliedByMajor(PlayerTypes ePlayer) const; //antonjs: consider: replace with GetTurnLastBulliedByMajor
	int GetTurnLastBulliedByMajor(PlayerTypes ePlayer) const;
	void SetTurnLastBulliedByMajor(PlayerTypes ePlayer, int iTurn);

	// SP extended quests: turn on which this major last staged a coup against us (-1 = never)
	int GetTurnLastRiggedElectionByMajor(PlayerTypes ePlayer) const;
	void SetTurnLastRiggedElectionByMajor(PlayerTypes ePlayer, int iTurn);
	//! Cooldown of the aid-point denounce action for this (target major, this city-state) pair.
	void SetTurnLastAidPointDenounce(PlayerTypes eTarget, int iTurn);
	int GetTurnLastAidPointDenounce(PlayerTypes eTarget) const;
	bool IsAidPointDenounceOnCooldown(PlayerTypes eTarget) const;

	// ****************
	// *** Election ***
	// ****************
	void DoElection();

	// ***********************************
	// ***** General Minor Civ Stuff *****
	// ***********************************

	int GetNumUnitsGifted(PlayerTypes ePlayer);
	void SetNumUnitsGifted(PlayerTypes ePlayer, int iValue);
	void ChangeNumUnitsGifted(PlayerTypes ePlayer, int iChange);

	bool HasPermanentAlly();
	void DoUnitGiftFromMajor(PlayerTypes eFromPlayer, CvUnit* pGiftUnit, bool bDistanceGift);
	int GetFriendshipFromUnitGift(PlayerTypes eFromPlayer, bool bGreatPerson, bool bDistanceGift);

	int GetNumGoldGifted(PlayerTypes ePlayer) const;
	void SetNumGoldGifted(PlayerTypes ePlayer, int iValue);
	void ChangeNumGoldGifted(PlayerTypes ePlayer, int iChange);

	void DoGoldGiftFromMajor(PlayerTypes ePlayer, int iGold);
	void DoFaithGiftFromMajor(PlayerTypes eMajor, int iEquivalentGold);
	int GetFriendshipFromGoldGift(PlayerTypes eMajor, int iGold);

	bool CanMajorGiftTileImprovement(PlayerTypes eMajor);
	bool IsLackingGiftableTileImprovementAtPlot(PlayerTypes eMajor, int iPlotX, int iPlotY);
	bool CanMajorGiftTileImprovementAtPlot(PlayerTypes eMajor, int iPlotX, int iPlotY);
	int GetGiftTileImprovementCost(PlayerTypes eMajor);
	void DoTileImprovementGiftFromMajor(PlayerTypes eMajor, int iPlotX, int iPlotY);

	void DoNowAtWarWithTeam(TeamTypes eTeam);
	void DoNowPeaceWithTeam(TeamTypes eTeam);

	bool IsPeaceBlocked(TeamTypes eTeam) const;

	void DoTeamDeclaredWarOnMe(TeamTypes eEnemyTeam);

	// SP extended quests: the "declare war on our aggressor" quest is not part of the regular
	// quest pool. It is handed out the moment we are attacked, to every met major not already
	// fighting the aggressor, and never competes for a personal or global quest slot.
	void DoStartDeclareWarQuests(TeamTypes eAttackerTeam);
	bool IsPermanentWar(TeamTypes eTeam) const;
	void SetPermanentWar(TeamTypes eTeam, bool bValue);

	bool IsWaryOfTeam(TeamTypes eTeam) const;
	void SetWaryOfTeam(TeamTypes eTeam, bool bValue);

	// ******************************
	// ***** Misc Helper Functions *****
	// ******************************

	bool IsHasMetPlayer(PlayerTypes ePlayer);
	bool IsAtWarWithPlayersTeam(PlayerTypes ePlayer);

	int GetNumResourcesMajorLacks(PlayerTypes eMajor);

	TechTypes GetGoodTechPlayerDoesntHave(PlayerTypes ePlayer, int iRoughTechValue) const;

	bool IsSameReligionAsMajor(PlayerTypes eMajor);
#if defined(MOD_BELIEF_NEW_EFFECT_FOR_SP)
	int GetSameReligionRecoveryModifier(PlayerTypes eMajor);
#endif

	CvString GetStatusChangeDetails(PlayerTypes ePlayer, bool bAdd, bool bFriends, bool bAllies);
	pair<CvString, CvString> GetStatusChangeNotificationStrings(PlayerTypes ePlayer, bool bAdd, bool bFriends, bool bAllies, PlayerTypes eOldAlly, PlayerTypes eNewAlly);
	CvString GetNamesListAsString(CivsList veNames);

	int GetMajorScratchPad(PlayerTypes ePlayer) const;
	void SetMajorScratchPad(PlayerTypes ePlayer, int iNum);

	bool IsDisableNotifications() const;
	void SetDisableNotifications(bool bDisableNotifications);

private:
	CvPlayer* m_pPlayer;
	MinorCivTypes m_minorCivType;
	MinorCivPersonalityTypes m_ePersonality;
	MinorCivStatusTypes m_eStatus;
	UnitTypes m_eUniqueUnit;

	int m_iTurnsSinceThreatenedByBarbarians;
	int m_iGlobalQuestCountdown;
	bool m_bHasGivenGlobalQuest; // SP: whether this city-state has handed out its first global quest

	bool m_abWarQuestAgainstMajor[MAX_MAJOR_CIVS];
	int m_aaiNumEnemyUnitsLeftToKillByMajor[MAX_MAJOR_CIVS][MAX_MAJOR_CIVS];

	bool m_abRouteConnectionEstablished[MAX_MAJOR_CIVS];

	PlayerTypes m_eAlly;
	int m_iTurnAllied;
	PlayerTypes m_eMajorBoughtOutBy;

	int m_aiFriendshipWithMajorTimes100[MAX_MAJOR_CIVS];
	int m_aiAngerFreeIntrusionCounter[MAX_MAJOR_CIVS];
	int m_aiPlayerQuests[MAX_MAJOR_CIVS]; //antonjs: DEPRECATED
	int m_aiQuestData1[MAX_MAJOR_CIVS]; //antonjs: DEPRECATED
	int m_aiQuestData2[MAX_MAJOR_CIVS]; //antonjs: DEPRECATED
	int m_aiQuestCountdown[MAX_MAJOR_CIVS];
	int m_aiUnitSpawnCounter[MAX_MAJOR_CIVS];
	int m_aiNumUnitsGifted[MAX_MAJOR_CIVS];
	int m_aiNumGoldGifted[MAX_MAJOR_CIVS];
	int m_aiTurnLastBullied[MAX_MAJOR_CIVS];
	int m_aiTurnLastRiggedElection[MAX_MAJOR_CIVS]; // SP extended quests: last turn a major staged a coup here
	// SP: last turn this city-state was paid to denounce a major (indexed by the target major),
	// used as the cooldown of the aid-point denounce action for that (target, city-state) pair.
	int m_aiTurnLastAidPointDenounce[MAX_MAJOR_CIVS];
	// SP extended quests: memoised answer to "can this major reach any city with an international
	// trade route", valid for m_aiTradeRouteQuestTargetTurn only. Derived state, not serialised.
	int m_aiTradeRouteQuestTargetTurn[MAX_MAJOR_CIVS];
	bool m_abTradeRouteQuestTarget[MAX_MAJOR_CIVS];
	int m_aiTurnLastPledged[MAX_MAJOR_CIVS];
	int m_aiTurnLastBrokePledge[MAX_MAJOR_CIVS];
	bool m_abUnitSpawningDisabled[MAX_MAJOR_CIVS];
	bool m_abMajorIntruding[MAX_MAJOR_CIVS];
	bool m_abEverFriends[MAX_MAJOR_CIVS];
	bool m_abPledgeToProtect[MAX_MAJOR_CIVS];
	// Economic Aid (Super Power V11)
	bool m_abEconomicAidFromMajor[MAX_MAJOR_CIVS];
	bool m_abEconomicAidAutoRenew[MAX_MAJOR_CIVS];
	int m_aiTurnLastQuitEconomicAid[MAX_MAJOR_CIVS];
	// Wittenberg CS UA: whether each major has already faith-purchased a belief for this city-state's religion
	bool m_abFaithBeliefPurchasedByMajor[MAX_MAJOR_CIVS];
	int m_aiFaithBeliefPurchaseCount[MAX_MAJOR_CIVS];
	// Kathmandu CS UA: whether each major has already claimed this turn's first-donation faith refund
	bool m_abFaithRefundUsedThisTurn[MAX_MAJOR_CIVS];
	// Monaco CS UA: whether each major has already made this turn's first gold donation (the wager)
	bool m_abGoldGambleUsedThisTurn[MAX_MAJOR_CIVS];
	// Monaco CS UA: the refund multiplier rolled for this turn's first gold donation (-1 = not wagered yet)
	int m_aiGoldGambleLastMultiplier[MAX_MAJOR_CIVS];
	// La Venta CS UA: how many times each major has faith-purchased an idle pantheon belief (drives the doubling price)
	int m_aiFaithPantheonPurchaseCount[MAX_MAJOR_CIVS];
	int m_aiEconomicAidTerminationReason[MAX_MAJOR_CIVS]; // stores EconomicAidTerminationReason values
	int m_aiEconomicAidPoints[MAX_MAJOR_CIVS]; // per-major accumulated aid points on this city-state
	UnitTypes m_aePendingGiftUnit[MAX_MAJOR_CIVS]; // preselected military gift unit per major (NO_UNIT = none)
	bool m_bEconomicAidOpenThisRound;
	bool m_abPermanentWar[REALLY_MAX_TEAMS];
	bool m_abWaryOfTeam[REALLY_MAX_TEAMS];
	QuestListForAllPlayers m_QuestsGiven;

	int m_aiMajorScratchPad[MAX_MAJOR_CIVS];
	bool m_bDisableNotifications;

	// Bully metric caches, derived state only (not serialized)
	std::vector<int> m_vBullyScanPlots;              // plot indices around the capital, in scan order
	int m_iBullyScanAnchorPlot;                      // capital plot index m_vBullyScanPlots was built for
	int m_iBullyRankingsTurn;                        // turn m_vBullyMilitaryScoreByPlayer was built for
	std::vector<int> m_vBullyMilitaryScoreByPlayer;  // 0..75 global military score by player
};


//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//
//  class :	CvMinorCivInfo
//
//  DESC:		Similar class to CvCivilizationInfo.
//				Stores Minor Civ-specific information, since Minors are not
//				detailed in CvCivilizationInfo
//
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
class CvMinorCivInfo : public CvBaseInfo
{
public:
	CvMinorCivInfo();
	virtual ~CvMinorCivInfo();

	int getDefaultPlayerColor() const;
	int getArtStyleType() const;
	int getNumCityNames() const;
	const char* getArtStylePrefix() const;
	const char* getArtStyleSuffix() const;

	const char* getShortDescription() const;
	const char* getShortDescriptionKey() const;
	void setShortDescriptionKey(const char* szVal);

	const char* getAdjective() const;
	const char* getAdjectiveKey() const;
	void setAdjectiveKey(const char* szVal);

	const char* getFlagTexture() const;
	const char* getArtDefineTag() const;
	void setArtDefineTag(const char* szVal);
	void setArtStylePrefix(const char* szVal);
	void setArtStyleSuffix(const char* szVal);

	int GetMinorCivTrait() const;
	const char* GetUAType() const;
	// Cached index of this city-state's UAType within CvCityStateUAXMLEntries, resolved once after
	// the CityStateUAs table loads (CvCityStateUAXMLEntries::ResolveMinorCivUAIndexes). -1 when no
	// row matches. Lets every CSUA query read the entry by index instead of a linear strcmp lookup.
	int GetCityStateUAIndex() const;
	void SetCityStateUAIndex(int iIndex);
	bool isFreeBuildingClass(int i) const;
	bool isPurchaseBuildingClass(int i) const;

	// Deprecated Members
	const char* getAdjectiveKeyWide() const;
	const char* getShortDescriptionKeyWide() const;

	// Arrays
	int getFlavorValue(int i) const;
	const std::string& getCityNames(int i) const;

	virtual bool CacheResults(Database::Results& kResults, CvDatabaseUtility& kUtility);

protected:
	int m_iDefaultPlayerColor;
	int m_iArtStyleType;
	int m_iNumLeaders;				 // the number of leaders the Civ has, this is needed so that random leaders can be generated easily
	int m_iMinorCivTrait;
	CvString m_strUAType;
	int m_iCityStateUAIndex;		 // index into CvCityStateUAXMLEntries::GetUAEntries(), -1 if none

	bool m_bAIPlayable;
	bool m_bPlayable;

	CvString m_strArtDefineTag;
	CvString m_strArtStylePrefix;
	CvString m_strArtStyleSuffix;

	CvString m_strShortDescriptionKey;
	CvString m_wstrShortDescription;

	CvString m_strAdjectiveKey;
	CvString m_wstrAdjective;

	//Deprecated members (please remove these once the char mess is organized)
	CvString m_wstrAdjectiveKey;
	CvString m_wstrShortDescriptionKey;

	// Arrays
	int* m_piFlavorValue;
	bool* m_pbFreeBuildingClass;
	bool* m_pbPurchaseBuildingClass;
	std::vector<CvString> m_vCityNames;
};

#endif //CIV5_MINOR_CIV_AI_H
