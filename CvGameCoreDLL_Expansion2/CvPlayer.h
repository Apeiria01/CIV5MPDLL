/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */
#pragma once

// player.h

#ifndef CIV5_PLAYER_H
#define CIV5_PLAYER_H

#define SAFE_ESTIMATE_NUM_IMPROVEMENTS 50
#define SAFE_ESTIMATE_NUM_CITIES       64
#define MAX_INCOMING_UNITS	20

#include "CvCityAI.h"
#include "CvUnit.h"
#include "CvArmyAI.h"
#include "LinkedList.h"
#include "FFastVector.h"
#include "CvPreGame.h"
#include "CvAchievementUnlocker.h"
#include "CvUnitCycler.h"


// Prayer: a vassal offers yields to its overlord and asks for a grace. The overlord
// later grants it or keeps the offering in court.
enum TiandaoPrayerWish
{
	PRAYER_WISH_BLESSING = 0,
	PRAYER_WISH_THRESHOLD,
	PRAYER_WISH_GREAT_PERSON,
	PRAYER_WISH_POLICY,
	PRAYER_WISH_TECH,
	PRAYER_WISH_BELIEF,
	PRAYER_WISH_HAPPINESS,
	PRAYER_WISH_PURCHASE,
	PRAYER_WISH_WAR,
	PRAYER_WISH_COUNT
};

struct TiandaoPrayerRequest
{
	PlayerTypes eVassal;
	int iScience;
	int iCulture;
	int iFaith;
	int iGold;
	int iWish;
	int iTurn;
};

class CvPlayerPolicies;
class CvEconomicAI;
class CvMilitaryAI;
class CvCitySpecializationAI;
class CvWonderProductionAI;
class CvGrandStrategyAI;
class CvDiplomacyAI;
class CvPlayerReligions;
class CvReligionAI;
class CvPlayerTechs;
class CvFlavorManager;
class CvTacticalAI;
class CvHomelandAI;
class CvNationalMilitaryDispatcher;
class CvProvinceProductionAI;
class CvCentralTreasury;
class CvProvinceChronicle;
class CvMinorCivAI;
class CvDealAI;
class CvBuilderTaskingAI;
class CvDangerPlots;
class CvCityConnections;
class CvNotifications;
#if defined(MOD_API_PLAYER_LOGS)
class CvEventLog;
#endif
class CvTreasury;
class CvPlayerTraits;
class CvPlayerCityStateUA;
class CvGameInitialItemsOverrides;
class CvDiplomacyRequests;
class CvPlayerEspionage;
class CvEspionageAI;
class CvPlayerTrade;
struct TradeConnection;
class CvTradeAI;
class CvLeagueAI;
class CvPlayerCulture;

typedef std::list<CvPopupInfo*> CvPopupQueue;

typedef std::vector< std::pair<UnitCombatTypes, PromotionTypes> > UnitCombatPromotionArray;
typedef std::vector< std::pair<UnitClassTypes, PromotionTypes> > UnitClassPromotionArray;
typedef std::vector< std::pair<CivilizationTypes, LeaderHeadTypes> > CivLeaderArray;
typedef FStaticVector<int, 180*92, true, c_eCiv5GameplayDLL, 0> CvPlotsVector; // allocate the size of HUGE Terra world just in case (this is max that we ship with)

// x64: a player's replay data per data set was std::map<unsigned int, int> (one tree node per turn).
// The turns of a data set are written in ascending order and are very sparse (one entry per turn), so a
// sorted vector with binary search is smaller and faster; the save format is the same (see CvPlayer.cpp).
class CvReplayTurnData
{
public:
	typedef std::pair<unsigned int, int> value_type;
	typedef std::vector<value_type>::size_type size_type;
	typedef std::vector<value_type>::const_iterator const_iterator;

	const_iterator begin() const { return m_entries.begin(); }
	const_iterator end() const { return m_entries.end(); }
	size_type size() const { return m_entries.size(); }
	bool empty() const { return m_entries.empty(); }

	const_iterator find(unsigned int uiTurn) const;
	// Sets the value for a turn, replacing the old one if the turn is already present.
	void set(unsigned int uiTurn, int iValue);
	// Adds the value only if the turn is not present yet, like std::map::insert.
	void insert(unsigned int uiTurn, int iValue);

	friend FDataStream& operator<<(FDataStream& saveTo, const CvReplayTurnData& readFrom);
	friend FDataStream& operator>>(FDataStream& loadFrom, CvReplayTurnData& writeTo);

private:
	size_type lowerBound(unsigned int uiTurn) const;
	std::vector<value_type> m_entries;
};

// Chronicle event types. The numeric ranges are stable: the Lua UI maps each
// type to a text template, and saved chronicles must stay readable forever.
// Subject/object/value carry the IDs and numbers the template needs.
enum TiandaoChronicleType
{
	CHRONICLE_NONE = 0,

	// Vassals 1-19: subject = the vassal, value = loyalty/rank when relevant.
	CHRONICLE_VASSAL_INVITE = 1,
	CHRONICLE_VASSAL_SEEK = 2,
	CHRONICLE_VASSAL_SUBJUGATE = 3,
	CHRONICLE_VASSAL_ALLEGIANCE = 4,
	CHRONICLE_VASSAL_RELEASE = 5,
	CHRONICLE_VASSAL_REVOLT = 6,
	CHRONICLE_VASSAL_RESTORE = 7,
	CHRONICLE_VASSAL_PUNISH = 8,
	CHRONICLE_VASSAL_INDEPENDENCE = 9,
	CHRONICLE_VASSAL_BECOME = 10,
	CHRONICLE_VASSAL_LOST = 11,

	// Ranks 20-29: subject = the vassal, value = the new rank.
	CHRONICLE_RANK_UP = 20,
	CHRONICLE_RANK_PETITION = 21,
	CHRONICLE_RANK_DECLINE = 22,

	// Memorials 30-39: subject = the vassal, object = memorial type,
	// value = 0 rejected, 1 approved, 2 held.
	CHRONICLE_MEMORIAL_APPROVED = 30,
	CHRONICLE_MEMORIAL_REJECTED = 31,
	CHRONICLE_MEMORIAL_HELD = 32,

	// Decrees 40-49: subject = the vassal, object = decree type,
	// value = 0 sent, 1 obeyed, 2 refused, 3 completed.
	CHRONICLE_DECREE_SENT = 40,
	CHRONICLE_DECREE_OBEYED = 41,
	CHRONICLE_DECREE_REFUSED = 42,
	CHRONICLE_DECREE_DONE = 43,

	// Palace 50-79: subject = the concubine index or template, value = amount.
	CHRONICLE_CONCUBINE_JOIN = 50,
	CHRONICLE_CONCUBINE_GIFT = 51,
	CHRONICLE_EMPRESS_CROWN = 52,
	CHRONICLE_EMPRESS_DEPOSE = 53,
	CHRONICLE_CONCUBINE_WISH = 54,
	CHRONICLE_CONCUBINE_WISH_DONE = 55,
	CHRONICLE_CONCUBINE_LETTER = 56,
	CHRONICLE_CONCUBINE_ADVICE = 57,
	CHRONICLE_CONCUBINE_BLESS = 58,
	CHRONICLE_CONCUBINE_FESTIVAL = 59,
	CHRONICLE_CONCUBINE_PERFORM = 60,
	CHRONICLE_CONCUBINE_CRAFT = 61,
	CHRONICLE_CONCUBINE_BOND = 62,
	CHRONICLE_CONCUBINE_TITLE = 63,
	CHRONICLE_CONCUBINE_HOSTAGE = 64,
	CHRONICLE_CONCUBINE_LEAVE = 65,
	CHRONICLE_CONCUBINE_PLEA = 66,
	CHRONICLE_CONCUBINE_WARN = 67,
	CHRONICLE_CONCUBINE_INTEL = 68,
	CHRONICLE_CONCUBINE_REVOLT_PREP = 69,
	CHRONICLE_CONCUBINE_WAR_INTEL = 70,
	CHRONICLE_CONCUBINE_RESTORE = 71,
	CHRONICLE_CONCUBINE_FAVOR = 72,

	// Officials 80-99: subject = post, object = candidate, value = ability.
	CHRONICLE_EXAM = 80,
	CHRONICLE_OFFICIAL_APPOINT = 81,
	CHRONICLE_OFFICIAL_DISMISS = 82,
	CHRONICLE_OFFICIAL_ADVICE = 83,
	CHRONICLE_OFFICIAL_RESIGN = 84,
	CHRONICLE_OFFICIAL_RETIRE = 85,

	// Provinces 100-109: subject = province, object = post, value = city count.
	CHRONICLE_PROVINCE_FOUND = 100,
	CHRONICLE_PROVINCE_APPOINT = 101,
	CHRONICLE_PROVINCE_CITY = 102,
	CHRONICLE_PROVINCE_DISMISS = 103,

	// Mandate 110-119: value = cost or amount.
	CHRONICLE_MANDATE_TIANFA = 110,
	CHRONICLE_MANDATE_FENGSHAN = 111,
	CHRONICLE_MANDATE_QIFENG = 112,
	CHRONICLE_MANDATE_RANGZAI = 113,
	CHRONICLE_MANDATE_GRACE = 114,

	// Diplomacy 120-139: subject = the other player, value = clause amount.
	CHRONICLE_PEACE = 120,
	CHRONICLE_WAR = 121,
	CHRONICLE_DEMAND = 122,
	CHRONICLE_TECH_SALE = 123,
	CHRONICLE_GIFT = 124,
	CHRONICLE_LEVY = 125,
	CHRONICLE_INFIGHT = 126,
	CHRONICLE_WONDER = 127,
	CHRONICLE_RESEARCH_PACT = 128,
	CHRONICLE_CITY_STATE = 129,

	// Empire milestones 140-149.
	CHRONICLE_ERA = 140,
	CHRONICLE_EMPIRE_PEAK = 141
};

class CvPlayer : public CvGameObjectExtractable
{
	friend class CvPlayerPolicies;
	friend class CvProvinceChronicle;

public:
	typedef CvReplayTurnData TurnData;


	CvPlayer();
	virtual ~CvPlayer();

	void ExtractToArg(BasicArguments* arg);
	static void PushToLua(lua_State* L, BasicArguments* arg);
	static void RegistInstanceFunctions();
	static void RegistStaticFunctions();
	static CvPlayerAI* Provide(PlayerTypes player);

	void init(PlayerTypes eID);
	void setupGraphical();
	void reset(PlayerTypes eID = NO_PLAYER, bool bConstructorCall = false);
	void gameStartInit();
	void uninit();

	void initFreeState(CvGameInitialItemsOverrides& kOverrides);
	void initFreeUnits(CvGameInitialItemsOverrides& kOverrides);
	void addFreeUnitAI(UnitAITypes eUnitAI, int iCount);
	CvPlot* addFreeUnit(UnitTypes eUnit, UnitAITypes eUnitAI = NO_UNITAI);

	CvCity* initCity(int iX, int iY, bool bBumpUnits = true, bool bInitialFounding = true, ReligionTypes eInitialReligion = NO_RELIGION, const char* szName = NULL);
	CvCity* acquireCity(CvCity* pCity, bool bConquest, bool bGift, bool bKeepResources = false, bool bIsMajorCivBuyout = false, bool bNoKillPunishment = false);
	void killCities();
	CvString getNewCityName() const;
	CvString GetBorrowedCityName(CivilizationTypes eCivToBorrowFrom) const;
	void getCivilizationCityName(CvString& szBuffer, CivilizationTypes eCivilization) const;
	bool isCityNameValid(CvString& szName, bool bTestDestroyed = true) const;

#if defined(MOD_GLOBAL_CITY_WORKING)
	int getBuyPlotDistance() const;
	int getWorkPlotDistance() const;
	//! Distance if the player's (or its team's) working change moved by iChange, clamped at the end
	int getWorkPlotDistanceWithChange(int iChange) const;
	int GetNumWorkablePlots() const;
#endif


	

	int GetMinorFriendCount(const bool bExcludeNonAlive) const;
	int GetMinorAllyCount(const bool bExcludeNonAlive) const;

	void DoLiberatePlayer(PlayerTypes ePlayer, int iOldCityID);
	bool CanLiberatePlayer(PlayerTypes ePlayer);
	bool CanLiberatePlayerCity(PlayerTypes ePlayer);

	CvUnit* initUnit(UnitTypes eUnit, int iX, int iY, UnitAITypes eUnitAI = NO_UNITAI, DirectionTypes eFacingDirection = NO_DIRECTION, bool bNoMove=false, bool bSetupGraphical=true, int iMapLayer = 0, int iNumGoodyHutsPopped = 0);
	CvUnit* initUnitForUpgrade(const CvUnit& kOriginal, UnitTypes eUnit, int iX, int iY, UnitAITypes eUnitAI, int iNumGoodyHutsPopped = 0);
	CvUnit* initUnitWithNameOffset(UnitTypes eUnit, int nameOffset, int iX, int iY, UnitAITypes eUnitAI = NO_UNITAI, DirectionTypes eFacingDirection = NO_DIRECTION, bool bNoMove = false, bool bSetupGraphical = true, int iMapLayer = 0, int iNumGoodyHutsPopped = 0);

	void disbandUnit(bool bAnnounce);
	void killUnits();

#if defined(MOD_API_EXTENSIONS) || defined(MOD_BUGFIX_UNITCLASS_NOT_UNIT)
	UnitTypes GetSpecificUnitType(const char* szUnitClass, bool hideAssert = false);
#endif
#if defined(MOD_API_EXTENSIONS) || defined(MOD_BUGFIX_BUILDINGCLASS_NOT_BUILDING)
	BuildingTypes GetSpecificBuildingType(const char* szBuildingClass, bool hideAssert = false);
#endif

	CvPlot *GetGreatAdmiralSpawnPlot (CvUnit *pUnit);

	int GetNumBuilders() const;
	void SetNumBuilders(int iNum);
	void ChangeNumBuilders(int iChange);
	int GetMaxNumBuilders() const;
	void SetMaxNumBuilders(int iNum);
	void ChangeMaxNumBuilders(int iChange);

	int GetNumUnitsWithUnitAI(UnitAITypes eUnitAIType, bool bIncludeBeingTrained = false, bool bIncludeWater = true);
	int GetNumUnitsWithDomain(DomainTypes eDomain, bool bMilitaryOnly);
	int GetNumUnitsWithUnitCombat(UnitCombatTypes eDomain);

	void InitDangerPlots();
	void UpdateDangerPlots();
	void SetDangerPlotsDirty();

	bool isHuman() const;
	bool isObserver() const;
	bool isBarbarian() const;
	void doBarbarianRansom(int iOption, int iUnitID);

	const char* getName() const;
	const char* getNameKey() const;
	const char* const getNickName() const;
	const char* getCivilizationDescription() const;
	const char* getCivilizationDescriptionKey() const;
	const char* getCivilizationShortDescription() const;
	const char* getCivilizationShortDescriptionKey() const;
	const char* getCivilizationAdjective() const;
	const char* getCivilizationAdjectiveKey() const;
	const char* getCivilizationTypeKey() const;
	const char* getLeaderTypeKey() const;

	bool isWhiteFlag() const;
	const char* GetStateReligionName() const;
	CvString GetStateReligionKey() const;
	void SetStateReligionKey(const char* strKey);
	const CvString getWorstEnemyName() const;
	ArtStyleTypes getArtStyleType() const;

	void doTurn();
	void doTurnPostDiplomacy();
	void doTurnUnits();
	void SetAllUnitsUnprocessed();
	void DoUnitReset();
	void DoUnitAttrition();
	void RespositionInvalidUnits();

	void updateYield();
	void updateExtraSpecialistYield();
	void updateCityPlotYield();
	void updateCitySight(bool bIncrement);
	void UpdateNotifications();
	void UpdateReligion();

	void updateTimers();

	bool hasPromotableUnit() const;

	bool hasReadyUnit() const;
	int GetCountReadyUnits() const;
	const CvUnit* GetFirstReadyUnit() const;
	void EndTurnsForReadyUnits();
	bool hasAutoUnit() const;
	bool hasBusyUnit() const;
	const UnitHandle getBusyUnit() const;
	bool hasBusyCity() const;
	bool hasBusyUnitOrCity() const;
	const CvCity* getBusyCity() const;
	void chooseTech(int iDiscover = 0, const char* strTxt=0, TechTypes iTechJustDiscovered=NO_TECH);

	// Civ 5 Score
	int GetScore(bool bFinal = false, bool bVictory = false) const;

	int GetScoreFromCities() const;
	int GetScoreFromPopulation() const;
	int GetScoreFromLand() const;
	int GetScoreFromWonders() const;
	int GetScoreFromPolicies() const;
	int GetScoreFromGreatWorks() const;
	int GetScoreFromReligion() const;
	int GetScoreFromTechs() const;
	int GetScoreFromFutureTech() const;
	void ChangeScoreFromFutureTech(int iChange);
	int GetScoreFromScenario1() const;
	void ChangeScoreFromScenario1(int iChange);
	int GetScoreFromScenario2() const;
	void ChangeScoreFromScenario2(int iChange);
	int GetScoreFromScenario3() const;
	void ChangeScoreFromScenario3(int iChange);
	int GetScoreFromScenario4() const;
	void ChangeScoreFromScenario4(int iChange);
	// End Civ 5 Score

	int countCityFeatures(FeatureTypes eFeature) const;
	int countNumBuildings(BuildingTypes eBuilding, bool bReset = false) const;

	void setNumBuildings(BuildingTypes eBuilding, int iValue);
	int getNumBuildings(BuildingTypes eBuilding) const;
	//int countNumCitiesConnectedToCapital() const;

	int countCitiesFeatureSurrounded() const;

	bool IsCityConnectedToCity(CvCity* pCity1, CvCity* pCity2, RouteTypes eRestrictRouteType = NO_ROUTE, bool bIgnoreHarbors = false);
	bool IsCapitalConnectedToPlayer(PlayerTypes ePlayer, RouteTypes eRestrictRouteType = NO_ROUTE);
	bool IsCapitalConnectedToCity(CvCity* pCity, RouteTypes eRestrictRouteType = NO_ROUTE);
#if defined(MOD_API_EXTENSIONS)
	bool IsPlotConnectedToPlot(CvPlot* pFromPlot, CvPlot* pToPlot, RouteTypes eRestrictRoute = NO_ROUTE, bool bIgnoreHarbors = false);
#endif

	void findNewCapital();

	bool canRaze(CvCity* pCity, bool bIgnoreCapitals = false) const;
	void raze(CvCity* pCity);
	void unraze(CvCity* pCity);
	void disband(CvCity* pCity);

	bool canReceiveGoody(CvPlot* pPlot, GoodyTypes eGoody, CvUnit* pUnit) const;
	void receiveGoody(CvPlot* pPlot, GoodyTypes eGoody, CvUnit* pUnit);
	void doGoody(CvPlot* pPlot, CvUnit* pUnit);

	CvCity* findClosestCity(CvPlot& pPlot);

	void AwardFreeBuildings(CvCity* pCity); // slewis - broken out so that Venice can get free buildings when they purchase something
	bool canFound(int iX, int iY, bool bTestVisible = false) const;

#if defined(MOD_GLOBAL_RELIGIOUS_SETTLERS)
	void found(int iX, int iY, ReligionTypes eReligion = NO_RELIGION);
#else
	void found(int iX, int iY);
#endif

	bool canTrain(UnitTypes eUnit, bool bContinue = false, bool bTestVisible = false, bool bIgnoreCost = false, bool bIgnoreUniqueUnitStatus = false, CvString* toolTipSink = NULL) const;
	bool canConstruct(BuildingTypes eBuilding, bool bContinue = false, bool bTestVisible = false, bool bIgnoreCost = false, CvString* toolTipSink = NULL) const;
	bool canCreate(ProjectTypes eProject, bool bContinue = false, bool bTestVisible = false) const;
	bool canPrepare(SpecialistTypes eSpecialist, bool bContinue = false) const;
	bool canMaintain(ProcessTypes eProcess, bool bContinue = false) const;
	bool IsCanPurchaseAnyCity(bool bTestPurchaseCost, bool bTestTrainable, UnitTypes eUnit, BuildingTypes eBuilding, YieldTypes ePurchaseYield);
	bool isProductionMaxedUnitClass(UnitClassTypes eUnitClass) const;
	bool isProductionMaxedBuildingClass(BuildingClassTypes eBuildingClass, bool bAcquireCity = false) const;
	bool isProductionMaxedProject(ProjectTypes eProject) const;
	int getProductionNeeded(UnitTypes eUnit) const;
	int getProductionNeeded(BuildingTypes eBuilding) const;
	int getProductionNeeded(ProjectTypes eProject) const;
	int getProductionNeeded(SpecialistTypes eSpecialist) const;

#if defined(MOD_PROCESS_STOCKPILE)
	int getMaxStockpile() const;
#endif

	int getProductionModifier(CvString* toolTipSink = NULL) const;
	int getProductionModifier(UnitTypes eUnit, CvString* toolTipSink = NULL) const;
	int getProductionModifier(BuildingTypes eBuilding, CvString* toolTipSink = NULL) const;
	int getProductionModifier(ProjectTypes eProject, CvString* toolTipSink = NULL) const;
	int getProductionModifier(SpecialistTypes eSpecialist, CvString* toolTipSink = NULL) const;
	int getProductionModifier(ProcessTypes eProcess, CvString* toolTipSink = NULL) const;

#if defined(MOD_ROG_CORE)
	int GetWorldWonderYieldChange(int iYield);

	int GetBuildingClassYieldModifier(BuildingClassTypes eBuildingClass, YieldTypes eYieldType);
	int GetBuildingClassYieldModifier(BuildingClassTypes eBuildingClass, YieldTypes eYieldType, const vector<int>& preexistingBuildingsCount);
#endif

	int getBuildingClassPrereqBuilding(BuildingTypes eBuilding, BuildingClassTypes ePrereqBuildingClass, int iExtra = 0) const;
	void removeBuildingClass(BuildingClassTypes eBuildingClass);
	void processBuilding(BuildingTypes eBuilding, int iChange, bool bFirst, CvArea* pArea);
	int GetBuildingClassYieldChange(BuildingClassTypes eBuildingClass, YieldTypes eYieldType);

	bool canBuild(const CvPlot* pPlot, BuildTypes eBuild, bool bTestEra = false, bool bTestVisible = false, bool bTestGold = true, bool bTestPlotOwner = true) const;
	bool IsBuildBlockedByFeature(BuildTypes eBuild, FeatureTypes eFeature) const;
	int getBuildCost(const CvPlot* pPlot, BuildTypes eBuild) const;
	RouteTypes getBestRoute(CvPlot* pPlot = NULL) const;
	int getImprovementUpgradeRate() const;

	int GetAllFeatureProduction() const;
	void ChangeAllFeatureProduction(int iChange);

	int calculateTotalYield(YieldTypes eYield) const;

	int GetUnitProductionMaintenanceMod() const;
	void UpdateUnitProductionMaintenanceMod();
	int calculateUnitProductionMaintenanceMod() const;

	int GetNumUnitsSupplied() const;
	int GetNumUnitsSuppliedByHandicap() const;
	int GetNumUnitsSuppliedByCities() const;
	int GetNumUnitsSuppliedByPopulation() const;

	int GetNumUnitsOutOfSupply() const;

	int calculateUnitCost() const;
	int calculateUnitSupply() const;
	int calculateResearchModifier(TechTypes eTech);
	int calculateGoldRate() const;
	int calculateGoldRateTimes100() const;
	int GetEconomicAidExpensePerTurn() const;
	int GetTradableGoldRate() const;
	bool IsAidingCityState(PlayerTypes eMinor) const;

	int unitsRequiredForGoldenAge() const;
	int unitsGoldenAgeCapable() const;
	int unitsGoldenAgeReady() const;

	int greatGeneralThreshold() const;
	int greatAdmiralThreshold() const;

	int specialistYield(SpecialistTypes eSpecialist, YieldTypes eYield) const;

	int GetCityYieldChangeTimes100(YieldTypes eYield) const;
	void ChangeCityYieldChangeTimes100(YieldTypes eYield, int iChange);

	int GetCoastalCityYieldChange(YieldTypes eYield) const;
	void ChangeCoastalCityYieldChange(YieldTypes eYield, int iChange);

	int GetCapitalYieldChangeTimes100(YieldTypes eYield) const;
	void ChangeCapitalYieldChangeTimes100(YieldTypes eYield, int iChange);

	int GetCapitalYieldPerPopChange(YieldTypes eYield) const;
	void ChangeCapitalYieldPerPopChange(YieldTypes eYield, int iChange);

	int GetYieldPerPopChange(YieldTypes eYield) const;
	void ChangeYieldPerPopChange(YieldTypes eYield, int iChange);

	int GetGreatWorkYieldChange(YieldTypes eYield) const;
	void ChangeGreatWorkYieldChange(YieldTypes eYield, int iChange);

	CvPlot* getStartingPlot() const;
	void setStartingPlot(CvPlot* pNewValue);

	int getTotalPopulation() const;
	int getAveragePopulation() const;
	void changeTotalPopulation(int iChange);
	long long getRealPopulation() const;

	int GetNewCityExtraPopulation() const;
	void ChangeNewCityExtraPopulation(int iChange);

	int GetFreeFoodBox() const;
	void ChangeFreeFoodBox(int iChange);

	int getTotalLand() const;
	void changeTotalLand(int iChange);

	int getTotalLandScored() const;
	void changeTotalLandScored(int iChange);

	int GetHappinessFromTradeRoutes() const;
	void DoUpdateCityConnectionHappiness();

	// Culture

	int GetTotalJONSCulturePerTurn() const;

	int GetJONSCulturePerTurnFromCities() const;

	int GetJONSCulturePerTurnFromExcessHappiness() const;
	int GetJONSCulturePerTurnFromTraits() const;

	int GetJONSCulturePerTurnForFree() const;
	void ChangeJONSCulturePerTurnForFree(int iChange);

	int GetJONSCulturePerTurnFromMinorCivs() const; // DEPRECATED, use GetCulturePerTurnFromMinorCivs() instead
	void ChangeJONSCulturePerTurnFromMinorCivs(int iChange); // DEPRECATED, does nothing
	int GetCulturePerTurnFromMinorCivs() const;
	int GetCulturePerTurnFromMinor(PlayerTypes eMinor) const;

	int GetCulturePerTurnFromReligion() const;

	int GetCulturePerTurnFromBonusTurns() const;

	int GetJONSCultureCityModifier() const;
	void ChangeJONSCultureCityModifier(int iChange);

	int getJONSCulture() const;
	void setJONSCulture(int iNewValue);
	void changeJONSCulture(int iChange);

	int GetJONSCultureEverGenerated() const;
	void SetJONSCultureEverGenerated(int iNewValue);
	void ChangeJONSCultureEverGenerated(int iChange);

	int GetJONSCulturePerCityPerTurn() const;

	int GetCulturePerWonder() const;
	void ChangeCulturePerWonder(int iChange);

	int GetCultureWonderMultiplier() const;
	void ChangeCultureWonderMultiplier(int iChange);

	int GetCulturePerTechResearched() const;
	void ChangeCulturePerTechResearched(int iChange);

	int GetSpecialistCultureChange() const;
	void ChangeSpecialistCultureChange(int iChange);

	int GetCultureYieldFromPreviousTurns(int iGameTurn, int iNumPreviousTurnsToCount);

	int GetNumCitiesFreeCultureBuilding() const;
	void ChangeNumCitiesFreeCultureBuilding(int iChange);
	int GetNumCitiesFreeFoodBuilding() const;
	void ChangeNumCitiesFreeFoodBuilding(int iChange);

	void DoCombatStrengthChangeFromKill(CvUnit* pAttackingUnit, CvUnit* pDefendingUnit, int iX, int iY, int iExistingDelay);

#if defined(MOD_API_UNIFIED_YIELDS)
	void DoYieldsFromKill(CvUnit* pAttackingUnit, CvUnit* pDefendingUnit, int iX, int iY, int iExistingDelay);
#if defined(MOD_API_EXTENSIONS)
	void DoYieldBonusFromKill(YieldTypes eYield, CvUnit* pAttackingUnit, CvUnit* pKilledUnit, UnitTypes eKilledUnitType, int iX, int iY, bool bWasBarbarian, int &iNumBonuses);
#else
	void DoYieldBonusFromKill(YieldTypes eYield, CvUnit* pAttackingUnit, UnitTypes eKilledUnitType, int iX, int iY, bool bWasBarbarian, int &iNumBonuses);
#endif
#else
	void DoYieldsFromKill(UnitTypes eAttackingUnitType, UnitTypes eKilledUnitType, int iX, int iY, bool bWasBarbarian, int iExistingDelay);
#if defined(MOD_API_EXTENSIONS)
	void DoYieldBonusFromKill(YieldTypes eYield, UnitTypes eAttackingUnitType, CvUnit* pKilledUnit, UnitTypes eKilledUnitType, int iX, int iY, bool bWasBarbarian, int &iNumBonuses);
#else
	void DoYieldBonusFromKill(YieldTypes eYield, UnitTypes eAttackingUnitType, UnitTypes eKilledUnitType, int iX, int iY, bool bWasBarbarian, int &iNumBonuses);
#endif
#endif
#if defined(MOD_API_EXTENSIONS)
	void DoUnresearchedTechBonusFromKill(CvUnit* pKilledUnit, UnitTypes eKilledUnitType, int iX, int iY, int &iNumBonuses);
#else
	void DoUnresearchedTechBonusFromKill(UnitTypes eKilledUnitType, int iX, int iY, int &iNumBonuses);
#endif
	void ReportYieldFromKill(YieldTypes eYield, int iValue, int iX, int iY, int iDelay);

	void DoTechFromCityConquer(CvCity* pConqueredCity);

#if defined(MOD_API_UNIFIED_YIELDS)
	int GetYieldPerTurnFromReligion(YieldTypes eYield) const;
	int GetYieldPerTurnFromTraits(YieldTypes eYield) const;
#endif


#if defined(MOD_ROG_CORE)
	void DoHealGlobal(int iValue);
#endif

	// Faith
	int GetTotalFaithPerTurn() const;
	int GetFaithPerTurnFromCities() const;
	int GetFaithPerTurnFromMinorCivs() const;
	int GetFaithPerTurnFromMinor(PlayerTypes eMinor) const;
	int GetFaithPerTurnFromReligion() const;
	int GetFaith() const;
	void SetFaith(int iNewValue);
	void ChangeFaith(int iChange);
	int GetFaithEverGenerated() const;
	void SetFaithEverGenerated(int iNewValue);
	void ChangeFaithEverGenerated(int iChange);
	int GetCachedTotalFaithPerTurn() const;
	void SetCachedTotalFaithPerTurn(int iValue);

	void DoUpdateAllCityYields();

	// Happiness

	void DoUpdateHappiness();
	int GetHappiness() const;
	void SetHappiness(int iNewValue);

	void DoUpdateTotalHappiness();
	int GetExcessHappiness() const;
	int GetCachedExcessHappiness() const;
	void SetCachedExcessHappiness(int value);
	bool IsEmpireUnhappy() const;
	bool IsEmpireVeryUnhappy() const;
	bool IsEmpireSuperUnhappy() const;

	void DoUpdateUprisings();
	int GetUprisingCounter() const;
	void SetUprisingCounter(int iValue);
	void ChangeUprisingCounter(int iChange);
	void DoResetUprisingCounter(bool bFirstTime);
	void DoUprising();

	void DoUpdateCityRevolts();
	int GetCityRevoltCounter() const;
	void SetCityRevoltCounter(int iValue);
	void ChangeCityRevoltCounter(int iChange);
	void DoResetCityRevoltCounter();
	void DoCityRevolt();
	CvCity *GetMostUnhappyCity();
	PlayerTypes GetMostUnhappyCityRecipient();

	int GetHappinessFromPolicies() const;
	int GetHappinessFromCities() const;
	int GetHappinessFromBuildings() const;

	int GetExtraHappinessPerCity() const;
	void ChangeExtraHappinessPerCity(int iChange);
	int GetExtraHappinessPerXPolicies() const;
	void ChangeExtraHappinessPerXPolicies(int iChange);

	int GetLuxuryHappinessBaseTotal() const;
	int GetHappinessFromResources() const;
	int GetHappinessFromResourceVariety() const;
	int GetHappinessFromReligion();
	int GetHappinessFromNaturalWonders() const;

	void SetNaturalWonderOwned(FeatureTypes eFeature, bool bValue);

	int GetExtraHappinessPerLuxury() const;
	void ChangeExtraHappinessPerLuxury(int iChange);

	int GetHappinessFromLuxury(ResourceTypes eResource) const;
	int GetAdequateLuxuryKindCount(int threshold) const;
	// City-state UA: count of luxury types currently producing happiness (used by Malacca)
	int GetHappyLuxuryTypeCount() const;
	int GetStrengthModifierFromAlly() const;

	int GetUnhappiness() const;
	void SetUnhappiness(int iNewValue);
	int DoUpdateTotalUnhappiness(CvCity* pAssumeCityAnnexed = NULL, CvCity* pAssumeCityPuppeted = NULL);
	int GetUnhappinessFromCityForUI(CvCity* pCity) const;

	int GetUnhappinessFromCityCount(CvCity* pAssumeCityAnnexed = NULL, CvCity* pAssumeCityPuppeted = NULL) const;
	int GetUnhappinessFromCorruption(CvCity* pAssumeCityAnnexed = NULL, CvCity* pAssumeCityPuppeted = NULL) const;
	int GetUnhappinessFromCapturedCityCount(CvCity* pAssumeCityAnnexed = NULL, CvCity* pAssumeCityPuppeted = NULL) const;
	int GetUnhappinessFromCityPopulation(CvCity* pAssumeCityAnnexed = NULL, CvCity* pAssumeCityPuppeted = NULL) const;
	int GetUnhappinessFromCitySpecialists(CvCity* pAssumeCityAnnexed, CvCity* pAssumeCityPuppeted) const;
	int GetUnhappinessFromPuppetCityPopulation() const;
	int GetUnhappinessFromOccupiedCities(CvCity* pAssumeCityAnnexed = NULL, CvCity* pAssumeCityPuppeted = NULL) const;

	int GetUnhappinessFromUnits() const;
	void ChangeUnhappinessFromUnits(int iChange);

	int GetUnhappinessFromUnitsMod() const;
	void ChangeUnhappinessFromUnitsMod(int iChange);

	int GetUnhappinessMod() const;
	void ChangeUnhappinessMod(int iChange);

	int GetCityCountUnhappinessMod() const;
	void ChangeCityCountUnhappinessMod(int iChange);

	// Global percent modifier applied to every owned city's local-happiness cap:
	// cap = population * (100 + this) / 100. Aggregates policies, buildings and traits.
	int GetLocalHappinessCapModifier() const;
	void ChangeLocalHappinessCapModifier(int iChange);
	void RecomputeLocalHappinessCapModifier();

	int GetCorruptionUnhappinessModifier() const;
	void ChangeCorruptionUnhappinessModifier(int iChange);

	int GetOccupiedPopulationUnhappinessMod() const;
	void ChangeOccupiedPopulationUnhappinessMod(int iChange);

	int GetCapitalUnhappinessMod() const;
	void ChangeCapitalUnhappinessMod(int iChange);

	int GetHappinessPerGarrisonedUnit() const;
	void SetHappinessPerGarrisonedUnit(int iValue);
	void ChangeHappinessPerGarrisonedUnit(int iChange);

	int GetHappinessPerTradeRoute() const;
	void SetHappinessPerTradeRoute(int iValue);
	void ChangeHappinessPerTradeRoute(int iChange);

	int GetHappinessPerXPopulation() const;
	void SetHappinessPerXPopulation(int iValue);
	void ChangeHappinessPerXPopulation(int iChange);

	int GetPolicyYieldPerGlobalPop(YieldTypes eYield) const;
	void ChangePolicyYieldPerGlobalPop(YieldTypes eYield, int iChange);

	int GetHappinessFromMinorCivs() const;
	int GetHappinessFromMinor(PlayerTypes eMinor) const;

	int GetHappinessFromLeagues() const;
	void SetHappinessFromLeagues(int iValue);
	void ChangeHappinessFromLeagues(int iChange);

	// END Happiness

	// Espionage
	int GetEspionageModifier() const;
	void ChangeEspionageModifier(int iChange);
	int GetEspionageSpeedModifier() const;
	void ChangeEspionageSpeedModifier(int iChange);
	int GetStartingSpyRank() const;
	void ChangeStartingSpyRank(int iChange);
	int GetSpyLevelUpWhenRiggingCount() const;
	int GetSpyPoints(bool bTotal = false) const;
	int GetSpyPointsThreshold() const;
	int GetSpyPointsCreated() const;
	int GetSpyPointsPerTurn() const;
	void ChangeSpyPoints(int iChange);
	int getSpyPointsThresholdModifier() const;
	void changeSpyPointsThresholdModifier(int iChange);
	void ChangeSpyPointsPerTurn(int iChange);
#if defined(MOD_BELIEF_NEW_EFFECT_FOR_SP)
	int GetSpyPointsPerTurnFromBeliefCity() const;
#endif
	// END Espionage

#if defined(MOD_RELIGION_CONVERSION_MODIFIERS)
	int GetConversionModifier() const;
	void ChangeConversionModifier(int iChange);
#endif

	int GetExtraLeagueVotes() const;
	void ChangeExtraLeagueVotes(int iChange);

	// Super Power V11: one permanent World Congress vote purchase per city-state.
	bool HasAidPointPermanentVote(PlayerTypes eMinor) const;
	void SetAidPointPermanentVote(PlayerTypes eMinor);
	// Percent modifier from adopted policies applied to one aid-point action (negative = cheaper)
	int GetAidPointCostModifier(AidPointActionTypes eAction) const;
	// Cost of one aid-point action with this player's policy discount applied
	int GetAidPointCost(AidPointActionTypes eAction) const;
	// Convenience wrappers used by the current call sites. GetAidPointCostDenounce() is the
	// target-independent baseline (policy modifier only); the price actually charged for a
	// city-state denouncement also includes the target influence ratio, see
	// CvGame::GetMinorCivDenounceAidPointCost.
	int GetAidPointCostDenounce() const;
	int GetAidPointCostPermanentVote() const;
	// Aid points granted on quest completion / contest victory, summed over adopted policies
	int GetAidPointQuestReward() const;
	int GetAidPointContestReward() const;

	int GetWoundedUnitDamageMod() const;
	void SetWoundedUnitDamageMod(int iValue);
	void ChangeWoundedUnitDamageMod(int iChange);

	int GetUnitUpgradeCostMod() const;
	void SetUnitUpgradeCostMod(int iValue);
	void ChangeUnitUpgradeCostMod(int iChange);

	int GetAllowPuppetPurchase() const;
	void ChangeAllowPuppetPurchase(int iChange);
	bool IsAllowPuppetPurchase()const;

	int GetBarbarianCombatBonus() const;
	void SetBarbarianCombatBonus(int iValue);
	void ChangeBarbarianCombatBonus(int iChange);

	bool IsAlwaysSeeBarbCamps() const;
	void SetAlwaysSeeBarbCampsCount(int iValue);
	void ChangeAlwaysSeeBarbCampsCount(int iChange);

#if defined(MOD_API_EXTENSIONS)
	bool grantPolicy(PolicyTypes iPolicy, bool bFree=false);
	bool revokePolicy(PolicyTypes iPolicy);
	bool swapPolicy(PolicyTypes iNewPolicy, PolicyTypes iOldPolicy);
	void setHasPolicy(PolicyTypes eIndex, bool bNewValue, bool bFree=false);
#else
	void setHasPolicy(PolicyTypes eIndex, bool bNewValue);
#endif
	int getNextPolicyCost() const;
	void DoUpdateNextPolicyCost();
	bool canAdoptPolicy(PolicyTypes ePolicy) const;
	void doAdoptPolicy(PolicyTypes ePolicy);
	void DoBuyNewBranch(PolicyBranchTypes eBranch);

	bool IsAnarchy() const;
	int GetAnarchyNumTurns() const;
	void SetAnarchyNumTurns(int iValue);
	void ChangeAnarchyNumTurns(int iChange);

	int getAdvancedStartPoints() const;
	void setAdvancedStartPoints(int iNewValue);
	void changeAdvancedStartPoints(int iChange);

	bool canStealTech(PlayerTypes eTarget, TechTypes eTech) const;
	bool canSpyDestroyUnit(PlayerTypes eTarget, CvUnit& kUnit) const;
	bool canSpyBribeUnit(PlayerTypes eTarget, CvUnit& kUnit) const;
	bool canSpyDestroyBuilding(PlayerTypes eTarget, BuildingTypes eBuilding) const;
	bool canSpyDestroyProject(PlayerTypes eTarget, ProjectTypes eProject) const;

	void doAdvancedStartAction(AdvancedStartActionTypes eAction, int iX, int iY, int iData, bool bAdd);
	int getAdvancedStartUnitCost(UnitTypes eUnit, bool bAdd, CvPlot* pPlot = NULL);
	int getAdvancedStartCityCost(bool bAdd, CvPlot* pPlot = NULL);
	int getAdvancedStartPopCost(bool bAdd, CvCity* pCity = NULL);
	int getAdvancedStartBuildingCost(BuildingTypes eBuilding, bool bAdd, CvCity* pCity = NULL);
	int getAdvancedStartImprovementCost(ImprovementTypes eImprovement, bool bAdd, CvPlot* pPlot = NULL);
	int getAdvancedStartRouteCost(RouteTypes eRoute, bool bAdd, CvPlot* pPlot = NULL);
	int getAdvancedStartTechCost(TechTypes eTech, bool bAdd);
	int getAdvancedStartVisibilityCost(bool bAdd, CvPlot* pPlot = NULL);

	// Temporary Bonuses
	int GetAttackBonusTurns() const;
	void ChangeAttackBonusTurns(int iChange);
	int GetCultureBonusTurns() const;
	void ChangeCultureBonusTurns(int iChange);
	int GetTourismBonusTurns() const;
	void ChangeTourismBonusTurns(int iChange);
	CvString GetInternationalTourismTooltip();

	int GetGoldenAgePointPerTurnFromCitys() const;

#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	void DoChangeGreatGeneralRate();
	void DoChangeGreatAdmiralRate();
#endif

	// Golden Age Stuff

	void DoProcessGoldenAge();

	int GetGoldenAgeProgressThreshold() const;

	int GetGoldenAgeProgressMeter() const;
	void SetGoldenAgeProgressMeter(int iValue);
	void ChangeGoldenAgeProgressMeter(int iChange);

	int GetGoldenAgeMeterMod() const;
	void SetGoldenAgeMeterMod(int iValue);
	void ChangeGoldenAgeMeterMod(int iChange);

	int GetNumGoldenAges() const;
	void SetNumGoldenAges(int iValue);
	void ChangeNumGoldenAges(int iChange);

	int getGoldenAgeTurns() const;
	bool isGoldenAge() const;
	void changeGoldenAgeTurns(int iChange);
	int getGoldenAgeLength() const;

	int getNumUnitGoldenAges() const;
	void changeNumUnitGoldenAges(int iChange);

	int getStrikeTurns() const;
	void changeStrikeTurns(int iChange);

	int getGoldenAgeModifier() const;
	void changeGoldenAgeModifier(int iChange);

#ifdef MOD_BUILDINGS_GOLDEN_AGE_EXTEND
	int CvPlayer::GetGoldenAgeUnitCombatModifier() const;

	void CvPlayer::SetGoldenAgeUnitCombatModifier(int iValue);

	void CvPlayer::ChangeGoldenAgeUnitCombatModifier(int iValue);
#endif

	// Great People Stuff
	void createGreatGeneral(UnitTypes eGreatPersonUnit, int iX, int iY, bool bIsFree);
	void createGreatAdmiral(UnitTypes eGreatPersonUnit, int iX, int iY, bool bIsFree);

	int getGreatPeopleCreated(bool bExcludeFree = MOD_GLOBAL_TRULY_FREE_GP) const;
	void incrementGreatPeopleCreated(bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);

	int getGreatGeneralsCreated(bool bExcludeFree = MOD_GLOBAL_TRULY_FREE_GP) const;
	void incrementGreatGeneralsCreated(bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);
	int getGreatAdmiralsCreated(bool bExcludeFree = MOD_GLOBAL_TRULY_FREE_GP) const;
	void incrementGreatAdmiralsCreated(bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);
#if defined(MOD_GLOBAL_SEPARATE_GP_COUNTERS)
	int getGreatMerchantsCreated(bool bExcludeFree = MOD_GLOBAL_TRULY_FREE_GP) const;
	void incrementGreatMerchantsCreated(bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);
	int getGreatScientistsCreated(bool bExcludeFree = MOD_GLOBAL_TRULY_FREE_GP) const;
	void incrementGreatScientistsCreated(bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);
	int getGreatEngineersCreated(bool bExcludeFree = MOD_GLOBAL_TRULY_FREE_GP) const;
	void incrementGreatEngineersCreated(bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);
#endif
	int getGreatWritersCreated(bool bExcludeFree = MOD_GLOBAL_TRULY_FREE_GP) const;
	void incrementGreatWritersCreated(bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);
	int getGreatArtistsCreated(bool bExcludeFree = MOD_GLOBAL_TRULY_FREE_GP) const;
	void incrementGreatArtistsCreated(bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);
	int getGreatMusiciansCreated(bool bExcludeFree = MOD_GLOBAL_TRULY_FREE_GP) const;
	void incrementGreatMusiciansCreated(bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);

	int getUnitClassesFromFaith(UnitClassTypes eIndex) const;
	void incrementUnitClassesFromFaith(UnitClassTypes eIndex);

	int getGreatPeopleThresholdModifier() const;
	void changeGreatPeopleThresholdModifier(int iChange);

	int getGreatGeneralsThresholdModifier() const;
	void changeGreatGeneralsThresholdModifier(int iChange);
	int getGreatAdmiralsThresholdModifier() const;
	void changeGreatAdmiralsThresholdModifier(int iChange);

	int getPolicyCostModifier() const;
	void recomputePolicyCostModifier();

	int getGreatPeopleRateModifier() const;
	int getGreatGeneralRateModifier() const;
	int getGreatAdmiralRateModifier() const;
	int getGreatWriterRateModifier() const;
	int getGreatArtistRateModifier() const;
	int getGreatMusicianRateModifier() const;
	int getGreatMerchantRateModifier() const;
	int getGreatScientistRateModifier() const;
	int getGreatEngineerRateModifier() const;
	int getDomesticGreatGeneralRateModifier() const;
	void changeGreatPeopleRateModFromBldgs(int ichange);
	void changeGreatGeneralRateModFromBldgs(int ichange);
	void recomputeGreatPeopleModifiers();
	int GetGreatPeopleRateModFromFriendships() const;

	int GetGreatScientistBeakerPolicyMod() const;
	void SetGreatScientistBeakerPolicyMod(int iValue);
	void ChangeGreatScientistBeakerPolicyMod(int iChange);

	int GetInstantTourismBombWhenFirstConquerMajorCapital() const;
	void SetInstantTourismBombWhenFirstConquerMajorCapital(int iValue);
	void ChangeInstantTourismBombWhenFirstConquerMajorCapital(int iChange);

	int GetNaturalWonderFirstFinderPolicies() const;
	void SetNaturalWonderFirstFinderPolicies(int iValue);
	void ChangeNaturalWonderFirstFinderPolicies(int iChange);
	int GetNaturalWonderFirstFinderTech() const;
	void SetNaturalWonderFirstFinderTech(int iValue);
	void ChangeNaturalWonderFirstFinderTech(int iChange);
	int GetNaturalWonderSubsequentFinderPolicies() const;
	void SetNaturalWonderSubsequentFinderPolicies(int iValue);
	void ChangeNaturalWonderSubsequentFinderPolicies(int iChange);
	int GetNaturalWonderSubsequentFinderTech() const;
	void SetNaturalWonderSubsequentFinderTech(int iValue);
	void ChangeNaturalWonderSubsequentFinderTech(int iChange);

	// Venice buy-food: authoritative per-player cooldown (returns 1=success, 0=cooldown, 2=not enough gold).
	int TryBuyFoodFromVenice(int iFood, int iGold);
	int GetLastVeniceBuyFoodTurn() const;
	void SetLastVeniceBuyFoodTurn(int iTurn);


	int GetGreatScientistBeakerMod() const;
	void SetGreatScientistBeakerMod(int iValue);
	void ChangeGreatScientistBeakerMod(int iChange);

	int GetProductionBeakerMod() const;
	void SetProductionBeakerMod(int iValue);
	void ChangeProductionBeakerMod(int iChange);

	bool CanAlwaysWeLoveKindDayInGoldenAge() const;
	int GetAlwaysWeLoveKindDayInGoldenAge() const;
	void ChangeAlwaysWeLoveKindDayInGoldenAge(int iValue);

	bool CanNoResistance() const;
	int GetNoResistance() const;
	void ChangeNoResistance(int iValue);
	
	bool CanTechBoostFromCityWonderBuildings() const;
	int GetTechBoostFromCityWonderBuildings() const;
	void ChangeTechBoostFromCityWonderBuildings(int iValue);

	bool CanUpgradeAllTerritory() const;
	int GetUpgradeAllTerritory() const;
	void ChangeUpgradeAllTerritory(int iValue);

	bool CanNoTechForWonder() const;
	int GetNoTechForWonder() const;
	void ChangeNoTechForWonder(int iChange);
	bool CanNoTechForProject() const;
	int GetNoTechForProject() const;
	void ChangeNoTechForProject(int iChange);

	int getCityCaptureHealGlobal() const;
	void changeCityCaptureHealGlobal(int iChange);
	int getOriginalCapitalCaptureTech() const;
	void changeOriginalCapitalCaptureTech(int iChange);
	int getOriginalCapitalCapturePolicy() const;
	void changeOriginalCapitalCapturePolicy(int iChange);
	int getOriginalCapitalCaptureGreatPerson() const;
	void changeOriginalCapitalCaptureGreatPerson(int iChange);

	int GetGreatGeneralCombatBonus() const;
	void SetGreatGeneralCombatBonus(int iValue);

	// Unit Killed in Combat
	void DoUnitKilledCombat(CvUnit* pKillingUnit, PlayerTypes eKilledPlayer, UnitTypes eUnitType, CvUnit* pKilledUnit);

	// Great People Expenditure
#if defined(MOD_EVENTS_GREAT_PEOPLE)
	void DoGreatPersonExpended(UnitTypes eGreatPersonUnit, CvUnit* pGreatPersonUnit);
#else
	void DoGreatPersonExpended(UnitTypes eGreatPersonUnit);
#endif
	int GetGreatPersonExpendGold() const;
	void ChangeGreatPersonExpendGold(int iChange);

	// Great People Spawning
	void DoSeedGreatPeopleSpawnCounter();
	void DoApplyNewAllyGPBonus();
	int GetGreatPeopleSpawnCounter();
	void SetGreatPeopleSpawnCounter(int iValue);
	void ChangeGreatPeopleSpawnCounter(int iChange);

	void DoSpawnGreatPerson(PlayerTypes eMinor, bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);
	void DoGreatPeopleSpawnTurn();

	// Economic Aid point spending (Super Power V11): the Great Person type the next city-state
	// gift should spawn (NO_UNIT = random). One-shot: consumed by DoSpawnGreatPerson.
	UnitTypes GetNextGreatPersonChoice() const;
	void SetNextGreatPersonChoice(UnitTypes eUnit);
	CvCity* GetGreatPersonSpawnCity(UnitTypes eUnit);

	// End Great People Stuff

	int getMaxGlobalBuildingProductionModifier() const;
	void changeMaxGlobalBuildingProductionModifier(int iChange);

	int getMaxTeamBuildingProductionModifier() const;
	void changeMaxTeamBuildingProductionModifier(int iChange);

	int getMaxPlayerBuildingProductionModifier() const;
	void changeMaxPlayerBuildingProductionModifier(int iChange);

	int getFreeExperience() const;
	void changeFreeExperienceFromBldgs(int ichange);
	void changeFreeExperienceFromMinors(int ichange);
	void recomputeFreeExperience();

	void doUpdateBarbarianCampVisibility();

	int getFeatureProductionModifier() const;
	void changeFeatureProductionModifier(int iChange);

	int getWorkerSpeedModifier() const;
	void changeWorkerSpeedModifier(int iChange);

	int getSharedIdeologyTourismModifier() const;
	void changeSharedIdeologyTourismModifier(int iChange);

	bool IsRemoveOceanImpassableCombatUnit() const;
	void ChangeRemoveOceanImpassableCombatUnit(int iChange);

	bool IsRemoveOceanImpassableCivilian() const;
	void ChangeRemoveOceanImpassableCivilian(int iChange);
#if defined(MOD_POLICY_NEW_EFFECT_FOR_SP)
	int getDifferentIdeologyTourismModifier() const;
	void changeDifferentIdeologyTourismModifier(int iChange);

	int getHappinessPerPolicy() const;
	void changeHappinessPerPolicy(int iChange);

	int getWaterBuildSpeedModifier() const;
	void changeWaterBuildSpeedModifier(int iChange);

	int getSettlerProductionEraModifier(EraTypes eEra) const;
	void changeSettlerProductionEraModifier(EraTypes eStartEra, int iChange);

	int getBuildSpeedModifier(BuildTypes eBuild) const;
	void changeBuildSpeedModifier(BuildTypes eBuild, int iChange);
#endif
	bool isNullifyInfluenceModifier() const;
	void changeNullifyInfluenceModifier(int iChange);

	int getNumTradeRouteBonus() const;
	void changeNumTradeRouteBonus(int iChange);

	int getTradeRouteDomainExtraRange(DomainTypes eIndex) const;
	void changeTradeRouteDomainExtraRange(DomainTypes eIndex, int iChange);

#if defined(MOD_BUILDING_NEW_EFFECT_FOR_SP)
	int getCityDefenseModifierGlobal() const;
	void changeCityDefenseModifierGlobal(int iChange);

	int GetCityStateTradeRouteYieldModifierGlobal(YieldTypes eYield) const;
	void ChangeCityStateTradeRouteYieldModifierGlobal(YieldTypes eYield, int iChange);

	int getLandmarksTourismPercentGlobal() const;
	void changeLandmarksTourismPercentGlobal(int iChange);

	int getGreatWorksTourismModifierGlobal() const;
	void changeGreatWorksTourismModifierGlobal(int iChange);

	int getTradeRouteSeaGoldBonusGlobal() const;
	void changeTradeRouteSeaGoldBonusGlobal(int iChange);

	int getTradeRouteLandGoldBonusGlobal() const;
	void changeTradeRouteLandGoldBonusGlobal(int iChange);
#endif

	int getImprovementCostModifier() const;
	void changeImprovementCostModifier(int iChange);

	int getImprovementUpgradeRateModifier() const;
	void changeImprovementUpgradeRateModifier(int iChange);

	int getSpecialistProductionModifier() const;
	void changeSpecialistProductionModifier(int iChange);

	int getMilitaryProductionModifier() const;
	void changeMilitaryProductionModifier(int iChange);

	int getSpaceProductionModifier() const;
	void changeSpaceProductionModifier(int iChange);

	int getCityDefenseModifier() const;
	void changeCityDefenseModifier(int iChange);

	int getUnitFortificationModifier() const;
	void changeUnitFortificationModifier(int iChange);

	int getUnitBaseHealModifier() const;
	void changeUnitBaseHealModifier(int iChange);

	int getWonderProductionModifier() const;
	void changeWonderProductionModifier(int iChange);
#if defined(MOD_SP_UNIQUE_CITYSTATE)
	int GetGoldDonationHappiness() const;
	int GetTotalGoldDonated() const;
	void ChangeTotalGoldDonated(int iChange);
	int GetGoldDonatedToMinor(int iMinor) const;
	void ChangeGoldDonatedToMinor(int iMinor, int iChange);
	int GetBornGreatPersonCount(int iGP) const;
	void ChangeBornGreatPersonCount(int iGP, int iChange);
#endif

	int getSettlerProductionModifier() const;
	void changeSettlerProductionModifier(int iChange);

	int getCapitalSettlerProductionModifier() const;
	void changeCapitalSettlerProductionModifier(int iChange);

	int GetPolicyCostBuildingModifier() const;
	void ChangePolicyCostBuildingModifier(int iChange);

	int GetPolicyCostMinorCivModifier() const;
	void ChangePolicyCostMinorCivModifier(int iChange);

	int GetInfluenceSpreadModifier() const;
	void ChangeInfluenceSpreadModifier(int iChange);

	int GetExtraVotesPerDiplomat() const;
	void ChangeExtraVotesPerDiplomat(int iChange);

	int getNumNukeUnits() const;
	void changeNumNukeUnits(int iChange);

	int getBaseFreeUnits() const;
	void changeBaseFreeUnits(int iChange);

	int getNumOutsideUnits();
	void changeNumOutsideUnits(int iChange);
	int GetVerifiedOutsideUnitCount();

	int getGoldPerUnit() const;
	void changeGoldPerUnit(int iChange);
	int getGoldPerUnitTimes100() const;
	void changeGoldPerUnitTimes100(int iChange);

	int getGoldPerMilitaryUnit() const;
	void changeGoldPerMilitaryUnit(int iChange);

	int GetRouteGoldMaintenanceMod() const;
	void ChangeRouteGoldMaintenanceMod(int iChange);

	int GetBuildingGoldMaintenanceMod() const;
	void ChangeBuildingGoldMaintenanceMod(int iChange);

	int GetUnitGoldMaintenanceMod() const;
	void ChangeUnitGoldMaintenanceMod(int iChange);

	int GetUnitSupplyMod() const;
	void ChangeUnitSupplyMod(int iChange);

	int getExtraUnitCost() const;
	void changeExtraUnitCost(int iChange);

	int GetNumMaintenanceFreeUnits(DomainTypes eDomain = NO_DOMAIN, bool bOnlyCombatUnits = false) const;

	int getNumMilitaryUnits() const;
	void changeNumMilitaryUnits(int iChange);

	int getHappyPerMilitaryUnit() const;
	void changeHappyPerMilitaryUnit(int iChange);

	int getHappinessToCulture() const;
	void changeHappinessToCulture(int iChange);

	int getHappinessToScience() const;
	void changeHappinessToScience(int iChange);

	int getHalfSpecialistUnhappinessCount() const;
	bool isHalfSpecialistUnhappiness() const;
	void changeHalfSpecialistUnhappinessCount(int iChange);

	int getHalfSpecialistFoodCount() const;
	bool isHalfSpecialistFood() const;
	void changeHalfSpecialistFoodCount(int iChange);

	bool IsPlayerMoveAfterCreated() const;
	void ChangePlayerMoveAfterCreated(int iChange);

#if defined(MOD_ROG_CORE)
	void ChangeDomainFreeExperiencePerGreatWorkGlobal(DomainTypes eDomain, int iChange);
	int GetDomainFreeExperiencePerGreatWorkGlobal(DomainTypes eDomain) const;
	
	int GetDomainFreeExperiencesPerPopGlobal(DomainTypes eDomain);
	void ChangeDomainFreeExperiencesPerTurnGlobal(DomainTypes eDomain, int iChange);
	int GetDomainFreeExperiencesPerTurnGlobal(DomainTypes eDomain) const;
	void ChangeDomainEnemyCombatModifierGlobal(DomainTypes eDomain, int iChange);
	int GetDomainEnemyCombatModifierGlobal(DomainTypes eDomain) const;
	void ChangeDomainFriendsCombatModifierGlobal(DomainTypes eDomain, int iChange);
	int GetDomainFriendsCombatModifierGlobal(DomainTypes eDomain) const;
	void ChangeDomainFreeExperience(DomainTypes eDomain, int iChange);
	int GetDomainFreeExperience(DomainTypes) const;

	void ChangeUnitTypePrmoteHealGlobal(UnitTypes eUnit, int iChange);
	int GetUnitTypePrmoteHealGlobal(UnitTypes) const;
#endif
	void ChangeEraUnitClassMaxInstances(UnitClassTypes eUnitClass, int iChange);
	int GetEraUnitClassMaxInstances(UnitClassTypes eUnitClass) const;

	int getPolicyModifiers(PolicyModifierType eIndex) const;
	void changePolicyModifiers(PolicyModifierType eIndex, int iChange);

	int getMilitaryFoodProductionCount() const;
	bool isMilitaryFoodProduction() const;
	void changeMilitaryFoodProductionCount(int iChange);

	int GetGoldenAgeCultureBonusDisabledCount() const;
	bool IsGoldenAgeCultureBonusDisabled() const;
	void ChangeGoldenAgeCultureBonusDisabledCount(int iChange);

	int GetSecondReligionPantheonCount() const;
	bool IsSecondReligionPantheon() const;
	void ChangeSecondReligionPantheonCount(int iChange);

	int GetEnablesSSPartHurryCount() const;
	bool IsEnablesSSPartHurry() const;
	void ChangeEnablesSSPartHurryCount(int iChange);

	int GetEnablesSSPartPurchaseCount() const;
	bool IsEnablesSSPartPurchase() const;
	void ChangeEnablesSSPartPurchaseCount(int iChange);

	int getHighestUnitLevel() const;
	void setHighestUnitLevel(int iNewValue);

	int getConscriptCount() const;
	void setConscriptCount(int iNewValue);
	void changeConscriptCount(int iChange);

	int getMaxConscript() const;
	void changeMaxConscript(int iChange);


	int GetNumCSAllies() const;
	void SetNumCSAllies(int iValue);

	int GetNumCSFriends() const;
	void SetNumCSFriends(int iValue);

	void RefreshCSAlliesFriends();


	int getOverflowResearch() const;
	void setOverflowResearch(int iNewValue);
	void changeOverflowResearch(int iChange);
	int getOverflowResearchTimes100() const;
	void setOverflowResearchTimes100(int iNewValue);
	void changeOverflowResearchTimes100(long long iChange);

	int getExpModifier() const;
	void changeExpModifier(int iChange);

	int getExpInBorderModifier() const;
	void changeExpInBorderModifier(int iChange);

	int getLevelExperienceModifier() const;
	void changeLevelExperienceModifier(int iChange);

	int getMinorQuestFriendshipMod() const;
	void changeMinorQuestFriendshipMod(int iChange);

	int getMinorGoldFriendshipMod() const;
	void changeMinorGoldFriendshipMod(int iChange);

#if defined(MOD_SP_UNIQUE_CITYSTATE)
	int GetCSUAGoldDonationInfluenceModifier() const;
	int GetCSUAYieldPercentModifier(YieldTypes eYield) const;
	int GetCSUAImmigrantYieldModifierFromImmigrants(YieldTypes eYield) const;
	// Sum of all CSUA trade-route gold % modifiers for this connection (settlement/preview/AI paths)
	int GetCSUATradeRouteGoldModifier(const TradeConnection& kTradeConnection) const;
	// Kyzyl CS UA: land trade-route range % gained per trade-route slot the player has (plain percent,
	// 10 = +10% per slot). Consumed by CvPlayerTrade::GetTradeRouteRange for DOMAIN_LAND.
	int GetCSUALandTradeRouteRangePerSlot() const;
	// Yerevan CS UA: if this plot is an improvement and an adjacent plot's improvement is eAdjacentImprovement,
	// this plot gains +Yield of eYield (flat yield, e.g. +1 culture next to a worked holy site).
	int GetCSUAAdjacentImprovementYieldChange(ImprovementTypes eImprovement, ImprovementTypes eAdjacentImprovement, YieldTypes eYield) const;
	// Bucharest CS UA: immigration / emigration rate modifiers derived from the player's cumulative
	// immigrant counts (applied in GetImmigrationRate).
	int GetCSUAImmigrationRateModifier() const;
	int GetCSUAEmigrationRateModifier() const;
	// Quebec CS UA: percent by which this player's lifetime culture is inflated when another
	// civilization computes its culture-victory progress against this player (0 = no effect).
	int GetCSUACultureVictoryProgressModifier() const;
	// Kiev CS UA: total national wonders completed by this player (used by the great-person rate modifier).
	int GetNumNationalWonders();
	// Kiev CS UA: great-person rate % modifier granted per national wonder completed (applied in
	// CvCity::getGreatPeopleRateModifier).
	int GetCSUAGreatPersonRateModifierFromNationalWonders() const;
	// Kiev CS UA: extra League delegate votes, one per civilization this player has a Declaration of
	// Friendship with (applied in CvLeague::CalculateStartingVotesForMember).
	int GetCSUALeagueVotesFromDoF() const;
	// Hanoi CS UA: cumulative number of war peace treaties this player has completed (serialized, never
	// decays). Consumed by GetCSUAYieldPercentModifier for a nation-wide Culture % modifier.
	int GetNumWarPeacesCompleted() const;
	void ChangeNumWarPeacesCompleted(int iChange);
	// Hanoi CS UA: cumulative number of times this player has been declared war on (serialized, never
	// decays). Consumed by CvUnit::GetGenericMaxStrengthModifier for an in-borders enemy strength penalty.
	int GetNumTimesDeclaredWarOn() const;
	void ChangeNumTimesDeclaredWarOn(int iChange);
#endif

	int GetMinorFriendshipAnchorMod() const;
	void SetMinorFriendshipAnchorMod(int iValue);
	void ChangeMinorFriendshipAnchorMod(int iChange);

	int GetMinorFriendshipDecayMod() const;
	void changeGetMinorFriendshipDecayMod(int iChange);

	bool IsMinorScienceAllies() const;
	int GetMinorScienceAlliesCount() const;
	void ChangeMinorScienceAlliesCount(int iChange);

	bool IsMinorResourceBonus() const;
	int GetMinorResourceBonusCount() const;
	void ChangeMinorResourceBonusCount(int iChange);

	bool IsAbleToAnnexCityStates() const;
	int GetAbleToAnnexCityStatesCount() const;
	void ChangeAbleToAnnexCityStatesCount(int iChange);

	int getCultureBombTimer() const;
	void setCultureBombTimer(int iNewValue);
	void changeCultureBombTimer(int iChange);

	int getConversionTimer() const;
	void setConversionTimer(int iNewValue);
	void changeConversionTimer(int iChange);

	CvCity* getCapitalCity();
	const CvCity* getCapitalCity() const;
	void setCapitalCity(CvCity* pNewCapitalCity);

	int GetOriginalCapitalX() const;
	int GetOriginalCapitalY() const;



	int GetYieldFromProcessModifierGlobal(YieldTypes eIndex1) const;
	void ChangeYieldFromProcessModifierGlobal(YieldTypes eIndex, int iChange);


	bool IsHasLostCapital() const;
	void SetHasLostCapital(bool bValue, PlayerTypes eConqueror);
#if defined(MOD_GLOBAL_NO_CONQUERED_SPACESHIPS)
	void disassembleSpaceship(CvPlot* pPlot);
#endif
	PlayerTypes GetCapitalConqueror() const;

	int getCitiesLost() const;
	void changeCitiesLost(int iChange);

	int getPower() const;
	int GetMilitaryMight() const;
	int GetEconomicMight() const;
	int calculateMilitaryMight() const;
	int calculateEconomicMight() const;
	int calculateProductionMight() const;

#if defined(MOD_UNITS_XP_TIMES_100)
	int getCombatExperienceTimes100() const;
#else
	int getCombatExperience() const;
#endif
#if defined(MOD_GLOBAL_LOCAL_GENERALS)
#if defined(MOD_UNITS_XP_TIMES_100)
	void setCombatExperienceTimes100(int iExperienceTimes100, CvUnit* pFromUnit = NULL);
	void changeCombatExperienceTimes100(int iChangeTimes100, CvUnit* pFromUnit = NULL);
#else
	void setCombatExperience(int iExperience, CvUnit* pFromUnit = NULL);
	void changeCombatExperience(int iChange, CvUnit* pFromUnit = NULL);
#endif
#else
#if defined(MOD_UNITS_XP_TIMES_100)
	void setCombatExperienceTimes100(int iExperienceTimes100);
	void changeCombatExperienceTimes100(int iChangeTimes100);
#else
	void setCombatExperience(int iExperience);
	void changeCombatExperience(int iChange);
#endif
#endif
#if defined(MOD_UNITS_XP_TIMES_100)
	int getLifetimeCombatExperienceTimes100() const;
	int getNavalCombatExperienceTimes100() const;
#else
	int getLifetimeCombatExperience() const;
	int getNavalCombatExperience() const;
#endif
#if defined(MOD_GLOBAL_LOCAL_GENERALS)
#if defined(MOD_UNITS_XP_TIMES_100)
	void setNavalCombatExperienceTimes100(int iExperienceTimes100, CvUnit* pFromUnit = NULL);
	void changeNavalCombatExperienceTimes100(int iChangeTimes100, CvUnit* pFromUnit = NULL);
#else
	void setNavalCombatExperience(int iExperience, CvUnit* pFromUnit = NULL);
	void changeNavalCombatExperience(int iChange, CvUnit* pFromUnit = NULL);
#endif
#else
#if defined(MOD_UNITS_XP_TIMES_100)
	void setNavalCombatExperienceTimes100(int iExperienceTimes100);
	void changeNavalCombatExperienceTimes100(int iChangeTimes100);
#else
	void setNavalCombatExperience(int iExperience);
	void changeNavalCombatExperience(int iChange);
#endif
#endif

	int getBorderObstacleCount() const;
	bool isBorderObstacle() const;
	void changeBorderObstacleCount(int iChange);

	int getForbiddenForeignSpyGlobalCount() const;
	bool isForbiddenForeignSpyGlobal() const;
	void changeForbiddenForeignSpyGlobalCount(int iChange);

	int getNetID() const;
	void setNetID(int iNetID);
	bool isConnected() const;
	void sendTurnReminder();

	uint getStartTime() const;
	void setStartTime(uint uiStartTime);
	uint getTotalTimePlayed() const;

	bool isMinorCiv() const;
#if defined(MOD_API_EXTENSIONS)
	bool isMajorCiv() const;
	BuildingTypes GetCivBuilding(BuildingClassTypes eBuildingClass) const;
	UnitTypes GetCivUnit(UnitClassTypes eUnitClass, int iFakeSeed = 0) const;
#endif
	bool IsHasBetrayedMinorCiv() const;
	void SetHasBetrayedMinorCiv(bool bValue);

	void setAlive(bool bNewValue, bool bNotify = true);
	void verifyAlive();
	bool isAlive() const
	{
		return m_bAlive;
	}

	bool isEverAlive() const
	{
		return m_bEverAlive;
	}

	void setBeingResurrected(bool bNewValue);
	bool isBeingResurrected() const
	{
		return m_bBeingResurrected;
	}

	bool isTurnActive() const;
	void setTurnActive(bool bNewValue, bool bDoTurn = true);
	bool isSimultaneousTurns() const;
	void setDynamicTurnsSimultMode(bool simultaneousTurns);

	bool isAutoMoves() const;
	void setAutoMoves(bool bNewValue);
	bool hasProcessedAutoMoves() const;
	void setProcessedAutoMoves(bool bNewValue);

	void setTurnActiveForPbem(bool bActive);

	bool isPbemNewTurn() const;
	void setPbemNewTurn(bool bNew);

	bool isEndTurn() const;
	void setEndTurn(bool bNewValue);

	EndTurnBlockingTypes GetEndTurnBlockingType(void) const;
	int GetEndTurnBlockingNotificationIndex(void) const;
	void SetEndTurnBlocking(EndTurnBlockingTypes eBlockingType, int iNotificationIndex);

	bool isTurnDone() const;
	bool isLocalPlayer() const;
	bool isExtendedGame() const;
	void makeExtendedGame();

	bool isFoundedFirstCity() const;
	void setFoundedFirstCity(bool bNewValue);
	int GetNumCitiesFounded() const;
	void ChangeNumCitiesFounded(int iValue);

	// SP contest quest counters (lifetime totals, used as quest baselines)
	int GetNumWorldWondersBuilt() const;
	void ChangeNumWorldWondersBuilt(int iValue);
	int GetNumFollowersConverted() const;
	void ChangeNumFollowersConverted(int iValue);
	int GetNumCitiesCaptured() const;
	void ChangeNumCitiesCaptured(int iValue);
	int GetNumGreatPeopleBorn() const;
	void ChangeNumGreatPeopleBorn(int iValue);

	// slewis - centralizing code where a player gets whacked by another player
	void CheckForMurder(PlayerTypes ePossibleVictimPlayer); // check to see if we defeated this other player

	bool isStrike() const;
	void setStrike(bool bNewValue);

	bool IsCramped() const;
	void DoUpdateCramped();

	CvHandicapInfo& getHandicapInfo() const;
	HandicapTypes getHandicapType() const;

	CvCivilizationInfo& getCivilizationInfo() const;
	CivilizationTypes getCivilizationType() const;

	CvLeaderHeadInfo& getLeaderInfo() const;
	LeaderHeadTypes getLeaderType() const;
#if defined(MOD_API_EXTENSIONS)
	void setLeaderType(LeaderHeadTypes eNewLeader);
#endif

	LeaderHeadTypes getPersonalityType() const;
	void setPersonalityType(LeaderHeadTypes eNewValue);

	EraTypes GetCurrentEra() const;

	PlayerTypes GetID() const
	{
		return m_eID;
	}

	static TeamTypes getTeam(PlayerTypes ePlayerID)
	{
		return CvPreGame::teamType(ePlayerID);
	}

	TeamTypes getTeam() const
	{
		return CvPreGame::teamType(m_eID);
	}

	void setTeam(TeamTypes eTeam);
	bool IsAITeammateOfHuman() const;

	// Player-level open borders (team-level counterpart lives on CvTeam and stays intact).
	// "This player allows its open borders to ePlayer."
	bool IsAllowsOpenBordersToPlayer(PlayerTypes ePlayer) const;
	void SetAllowsOpenBordersToPlayer(PlayerTypes ePlayer, bool bNewValue);

	PlayerColorTypes getPlayerColor() const;
	const CvColorA& getPlayerTextColor() const;

	int getSeaPlotYield(YieldTypes eIndex) const;
	void changeSeaPlotYield(YieldTypes eIndex, int iChange);

	int getRiverPlotYield(YieldTypes eIndex) const;
	void changeRiverPlotYield(YieldTypes eIndex, int iChange);

	int getCityLoveKingDayYieldMod(YieldTypes eIndex) const;
	void changeCityLoveKingDayYieldMod(YieldTypes eIndex, int iChange);

	int getYieldRateModifier(YieldTypes eIndex) const;
	void changeYieldRateModifier(YieldTypes eIndex, int iChange);

	int getGoldenAgeYieldRateModifier(YieldTypes eIndex) const;
	void changeGoldenAgeYieldRateModifier(YieldTypes eIndex, int iChange);

	int getCapitalYieldRateModifier(YieldTypes eIndex) const;
	void changeCapitalYieldRateModifier(YieldTypes eIndex, int iChange);

	int getExtraYieldThreshold(YieldTypes eIndex) const;
	void updateExtraYieldThreshold(YieldTypes eIndex);

#if defined(MOD_ROG_CORE)
	int getWorldWonderCityYieldRateModifier(YieldTypes eIndex) const;
	void changeWorldWonderCityYieldRateModifier(YieldTypes eIndex, int iChange);

	int GetImprovementExtraYield(ImprovementTypes eImprovement, YieldTypes eYield) const;
	void ChangeImprovementExtraYield(ImprovementTypes eImprovement, YieldTypes eYield, int iChange);
	int GetAdjacentImprovementYieldChangeFromBuildingsGlobal(ImprovementTypes eImprovement, ImprovementTypes eOtherImprovement, YieldTypes eYield) const;

	int GetYieldModifierFromSpecialistGlobal(SpecialistTypes eSpecialist, YieldTypes eYield) const;
	void ChangeYieldModifierFromSpecialistGlobal(SpecialistTypes eSpecialist, YieldTypes eYield, int iChange);


	int GetYieldFromPillage(YieldTypes eIndex) const;
	void ChangeYieldFromPillage(YieldTypes eIndex, int iChange);

	int GetYieldFromPillagePlayer(YieldTypes eIndex) const;
	void ChangeYieldFromPillagePlayer(YieldTypes eIndex, int iChange);
#endif

	// Science

	int GetScience() const;
	int GetScienceTimes100(bool bIgnoreFriendships = false) const;

	int GetScienceFromCitiesTimes100(bool bIgnoreTrade) const;
	int GetScienceFromOtherPlayersTimes100() const;
	int GetScienceFromHappinessTimes100(int iScienceFromCities) const;
	int GetScienceFromResearchAgreementsTimes100(int iScienceFromCities) const;
	int GetScienceFromBudgetDeficitTimes100() const;

	int GetScienceYieldFromPreviousTurns(int iGameTurn, int iNumPreviousTurnsToCount);

	bool IsGetsScienceFromPlayer(PlayerTypes ePlayer) const;
	void SetGetsScienceFromPlayer(PlayerTypes ePlayer, bool bValue);

	// END Science

	void DoDeficit();

	int getSpecialistExtraYield(YieldTypes eIndex) const;
	void changeSpecialistExtraYield(YieldTypes eIndex, int iChange);

	PlayerProximityTypes GetProximityToPlayer(PlayerTypes ePlayer) const;
	void SetProximityToPlayer(PlayerTypes ePlayer, PlayerProximityTypes eProximity);
	void DoUpdateProximityToPlayer(PlayerTypes ePlayer);

	void UpdateResearchAgreements(int iValue);
	int GetResearchAgreementCounter(PlayerTypes ePlayer) const;
	void SetResearchAgreementCounter(PlayerTypes ePlayer, int iValue);
	void ChangeResearchAgreementCounter(PlayerTypes ePlayer, int iChange);

	void DoCivilianReturnLogic(bool bReturn, PlayerTypes eToPlayer, int iUnitID);

	// Incoming Units
	void DoIncomingUnits();

	void DoDistanceGift(PlayerTypes eFromPlayer, CvUnit* pUnit);
	void AddIncomingUnit(PlayerTypes eFromPlayer, CvUnit* pUnit);

	UnitTypes GetIncomingUnitType(PlayerTypes eFromPlayer) const;
	void SetIncomingUnitType(PlayerTypes eFromPlayer, UnitTypes eUnitType);

	int GetIncomingUnitCountdown(PlayerTypes eFromPlayer) const;
	void SetIncomingUnitCountdown(PlayerTypes eFromPlayer, int iNumTurns);
	void ChangeIncomingUnitCountdown(PlayerTypes eFromPlayer, int iChange);

	bool isOption(PlayerOptionTypes eIndex) const;
	void setOption(PlayerOptionTypes eIndex, bool bNewValue);

	bool isPlayable() const;
	void setPlayable(bool bNewValue);

	int getNumResourceUsed(ResourceTypes eIndex) const;
	void changeNumResourceUsed(ResourceTypes eIndex, int iChange);
	int getNumResourceTotal(ResourceTypes eIndex, bool bIncludeImport = true) const;
	void changeNumResourceTotal(ResourceTypes eIndex, int iChange, bool bIgnoreResourceWarning = false);

	int getSiphonLuxuryCount(PlayerTypes eFromPlayer) const;
	void changeSiphonLuxuryCount(PlayerTypes eFromPlayer, int iChange);
	
	void UpdateResourcesSiphoned();

	void DoTestOverResourceNotification(ResourceTypes eIndex, bool bIsDoTurn = false);
	void DoTestOverResourceNotificationAll();

	int GetStrategicResourceMod() const;
	void ChangeStrategicResourceMod(int iChange);

	int getNumResourceAvailable(ResourceTypes eIndex, bool bIncludeImport = true) const;

	int getResourceGiftedToMinors(ResourceTypes eIndex) const;
	void changeResourceGiftedToMinors(ResourceTypes eIndex, int iChange);

	int getResourceExport(ResourceTypes eIndex) const;
	void changeResourceExport(ResourceTypes eIndex, int iChange);

	int getResourceImport(ResourceTypes eIndex) const;
	void changeResourceImport(ResourceTypes eIndex, int iChange);

	int getResourceFromMinors(ResourceTypes eIndex) const;
	void changeResourceFromMinors(ResourceTypes eIndex, int iChange);

	int getResourceSiphoned(ResourceTypes eIndex) const;
	void changeResourceSiphoned(ResourceTypes eIndex, int iChange);

#ifdef MOD_SPECIALIST_RESOURCES
	int getResourceFromSpecialists(ResourceTypes eIndex) const;
	void changeResourceFromSpecialists(ResourceTypes eIndex, int iChange);
	void UpdateResourceFromSpecialists();
	bool MeetSpecialistResourceRequirement(const CvSpecialistInfo::ResourceInfo& info) const;
#endif
	//the following func can only get a Fuzzy value, To help AI's resource strategies
	int getNumResourceTotalCache(ResourceTypes eIndex) const;
	void changeNumResourceTotalCache(ResourceTypes eIndex, int iChange);
	void setNumResourceTotalCache(ResourceTypes eIndex, int iValue);
	void updateNumResourceTotalCache();

	int getResourceInOwnedPlots(ResourceTypes eIndex);

	int getTotalImprovementsBuilt() const;
	void changeTotalImprovementsBuilt(int iChange);
	int getImprovementCount(ImprovementTypes eIndex) const;
	void changeImprovementCount(ImprovementTypes eIndex, int iChange);

	int getGreatPersonImprovementCount();

	int getFreeBuildingCount(BuildingTypes eIndex) const;
	bool isBuildingFree(BuildingTypes eIndex) const;
	void changeFreeBuildingCount(BuildingTypes eIndex, int iChange);

	int GetFreePromotionCount(PromotionTypes eIndex) const;
	bool IsFreePromotion(PromotionTypes eIndex) const;
	void ChangeFreePromotionCount(PromotionTypes eIndex, int iChange);
	void RemoveCurrentPromotion(PromotionTypes eIndex);
	void RemoveOceanImpassableCivilian();
	void RemoveOceanImpassableCombatUnit();

	int getUnitCombatProductionModifiers(UnitCombatTypes eIndex) const;
	void changeUnitCombatProductionModifiers(UnitCombatTypes eIndex, int iChange);
	int getUnitCombatFreeExperiences(UnitCombatTypes eIndex) const;
	void changeUnitCombatFreeExperiences(UnitCombatTypes eIndex, int iChange);

	int getUnitClassCount(UnitClassTypes eIndex) const;
	int getUnitCountFromHasPromotion(PromotionTypes ePromotion) const;
	void getUnitsListFromHasPromotion(PromotionTypes ePromotion, std::vector<const CvUnit*>& unitsListFromHasPromotion) const;
	bool isUnitClassMaxedOut(UnitClassTypes eIndex, int iExtra = 0) const;
	void changeUnitClassCount(UnitClassTypes eIndex, int iChange);
	int getUnitClassMaking(UnitClassTypes eIndex) const;
	void changeUnitClassMaking(UnitClassTypes eIndex, int iChange);
	int getUnitClassCountPlusMaking(UnitClassTypes eIndex) const;

	int getBuildingClassCount(BuildingClassTypes eIndex) const;
	bool isBuildingClassMaxedOut(BuildingClassTypes eIndex, int iExtra = 0) const;
	void changeBuildingClassCount(BuildingClassTypes eIndex, int iChange);
	int getBuildingClassMaking(BuildingClassTypes eIndex) const;
	void changeBuildingClassMaking(BuildingClassTypes eIndex, int iChange);
	int getBuildingClassCountPlusMaking(BuildingClassTypes eIndex) const;

	int getProjectMaking(ProjectTypes eIndex) const;
	void changeProjectMaking(ProjectTypes eIndex, int iChange);

	int getHurryCount(HurryTypes eIndex) const;
	bool IsHasAccessToHurry(HurryTypes eIndex) const;

	bool IsCanHurry(HurryTypes eIndex) const;
	int GetHurryGoldCost(HurryTypes eHurry) const;
	void DoHurry(HurryTypes eIndex);

	bool canPopRush();
	void changeHurryCount(HurryTypes eIndex, int iChange);
	int getHurryModifier(HurryTypes eIndex) const;
	void changeHurryModifier(HurryTypes eIndex, int iChange);

	void setResearchingTech(TechTypes eIndex, bool bNewValue);

	int getSpecialistExtraYield(SpecialistTypes eIndex1, YieldTypes eIndex2) const;
	void changeSpecialistExtraYield(SpecialistTypes eIndex1, YieldTypes eIndex2, int iChange);

	int getYieldFromYieldGlobal(YieldTypes eIndex1, YieldTypes eIndex2) const;
	void changeYieldFromYieldGlobal(YieldTypes eIndex1, YieldTypes eIndex2, int iChange);

#if defined(MOD_API_UNIFIED_YIELDS) && defined(MOD_API_PLOT_YIELDS)
	int getPlotYieldChange(PlotTypes eIndex1, YieldTypes eIndex2) const;
	void changePlotYieldChange(PlotTypes eIndex1, YieldTypes eIndex2, int iChange);
#endif

#if defined(MOD_API_UNIFIED_YIELDS)
	int getFeatureYieldChange(FeatureTypes eIndex1, YieldTypes eIndex2) const;
	void changeFeatureYieldChange(FeatureTypes eIndex1, YieldTypes eIndex2, int iChange);

	int getCityYieldFromUnimprovedFeature(FeatureTypes eIndex1, YieldTypes eIndex2) const;
	void changeCityYieldFromUnimprovedFeature(FeatureTypes eIndex1, YieldTypes eIndex2, int iChange);

	int getUnimprovedFeatureYieldChange(FeatureTypes eIndex1, YieldTypes eIndex2) const;
	void changeUnimprovedFeatureYieldChange(FeatureTypes eIndex1, YieldTypes eIndex2, int iChange);

	int getResourceYieldChange(ResourceTypes eIndex1, YieldTypes eIndex2) const;
	void changeResourceYieldChange(ResourceTypes eIndex1, YieldTypes eIndex2, int iChange);

	int getTerrainYieldChange(TerrainTypes eIndex1, YieldTypes eIndex2) const;
	void changeTerrainYieldChange(TerrainTypes eIndex1, YieldTypes eIndex2, int iChange);

	int getTradeRouteYieldChange(DomainTypes eIndex1, YieldTypes eIndex2) const;
	void changeTradeRouteYieldChange(DomainTypes eIndex1, YieldTypes eIndex2, int iChange);

	int getSpecialistYieldChange(SpecialistTypes eIndex1, YieldTypes eIndex2) const;
	void changeSpecialistYieldChange(SpecialistTypes eIndex1, YieldTypes eIndex2, int iChange);

	int getGreatPersonExpendedYield(GreatPersonTypes eIndex1, YieldTypes eIndex2) const;
	void changeGreatPersonExpendedYield(GreatPersonTypes eIndex1, YieldTypes eIndex2, int iChange);

	int getGoldenAgeGreatPersonRateModifier(GreatPersonTypes eIndex1) const;
	void changeGoldenAgeGreatPersonRateModifier(GreatPersonTypes eIndex1, int iChange);

	int GetYieldFromKills(YieldTypes eYield) const;
	void changeYieldFromKills(YieldTypes eYield, int iChange);

	int GetYieldFromBarbarianKills(YieldTypes eYield) const;
	void changeYieldFromBarbarianKills(YieldTypes eYield, int iChange);

	int GetYieldChangeTradeRoute(YieldTypes eYield) const;
	void ChangeYieldChangeTradeRoute(YieldTypes eYield, int iChange);

	int GetYieldChangesNaturalWonder(YieldTypes eYield) const;
	void ChangeYieldChangesNaturalWonder(YieldTypes eYield, int iChange);

	int GetYieldChangeWorldWonder(YieldTypes eYield) const;
	void ChangeYieldChangeWorldWonder(YieldTypes eYield, int iChange);

	int getBuildingClassYieldChange(BuildingClassTypes eIndex1, YieldTypes eIndex2) const;
	void changeBuildingClassYieldChange(BuildingClassTypes eIndex1, YieldTypes eIndex2, int iChange);
#endif

	int getImprovementYieldChange(ImprovementTypes eIndex1, YieldTypes eIndex2) const;
	void changeImprovementYieldChange(ImprovementTypes eIndex1, YieldTypes eIndex2, int iChange);
	int getImprovementHappinessFromPolicies(ImprovementTypes eIndex) const;
	void changeImprovementHappinessFromPolicies(ImprovementTypes eIndex, int iChange);
	int getGreatPersonPointsFromPolicies(SpecialistTypes eIndex) const;
	void changeGreatPersonPointsFromPolicies(SpecialistTypes eIndex, int iChange);

	CvUnitCycler& GetUnitCycler() { return m_UnitCycle; };

	bool removeFromArmy(int iArmyID, int iID);
	bool removeFromArmy(int iID);

	int findPathLength(TechTypes eTech, bool bCost = true) const;
	int getQueuePosition(TechTypes eTech) const;
	void clearResearchQueue();
	bool pushResearch(TechTypes eTech, bool bClear = false);
	void popResearch(TechTypes eTech);
	int getLengthResearchQueue() const;
	CLLNode<TechTypes>* nextResearchQueueNode(CLLNode<TechTypes>* pNode);
	const CLLNode<TechTypes>* nextResearchQueueNode(const CLLNode<TechTypes>* pNode) const;
	CLLNode<TechTypes>* headResearchQueueNode();
	const CLLNode<TechTypes>* headResearchQueueNode() const;
	CLLNode<TechTypes>* tailResearchQueueNode();

	void addCityName(const CvString& szName);
	int getNumCityNames() const;
	CvString getCityName(int iIndex) const;
	CLLNode<CvString>* nextCityNameNode(CLLNode<CvString>* pNode);
	const CLLNode<CvString>* nextCityNameNode(const CLLNode<CvString>* pNode) const;
	CLLNode<CvString>* headCityNameNode();
	const CLLNode<CvString>* headCityNameNode() const;

	// city iteration
	const CvCity* firstCity(int* pIterIdx, bool bRev=false) const;
	CvCity* firstCity(int* pIterIdx, bool bRev=false);
	const CvCity* nextCity(int* pIterIdx, bool bRev=false) const;
	CvCity* nextCity(int* pIterIdx, bool bRev=false);
	int getNumCities() const;
	CvCity* getCity(int iID);
	const CvCity* getCity(int iID) const;
	CvCity* addCity();
	void deleteCity(int iID);
	CvCity* GetFirstCityWithBuildingClass(BuildingClassTypes eBuildingClass);

	// unit iteration
	int getNumUnits() const;
	const CvUnit* firstUnit(int* pIterIdx, bool bRev=false) const;
	const CvUnit* nextUnit(int* pIterIdx, bool bRev=false) const;
	const CvUnit* getUnit(int iID) const;
	CvUnit* firstUnit(int* pIterIdx, bool bRev=false);
	CvUnit* nextUnit(int* pIterIdx, bool bRev=false);
	CvUnit* getUnit(int iID);
	CvUnit* addUnit();
	void deleteUnit(int iID);
	void UpdateCityStrength();

	// army iteration
	const CvArmyAI* firstArmyAI(int* pIterIdx, bool bRev=false) const;
	const CvArmyAI* nextArmyAI(int* pIterIdx, bool bRev=false) const;
	CvArmyAI* firstArmyAI(int* pIterIdx, bool bRev=false);
	CvArmyAI* nextArmyAI(int* pIterIdx, bool bRev=false);
	int getNumArmyAIs() const;
	const CvArmyAI* getArmyAI(int iID) const;
	CvArmyAI* getArmyAI(int iID);
	CvArmyAI* addArmyAI();
	void deleteArmyAI(int iID);

	// operations
	CvAIOperation* getFirstAIOperation();
	CvAIOperation* getNextAIOperation();
	CvAIOperation* getAIOperation(int iID);
	const CvAIOperation* getAIOperation(int iID) const;
	CvAIOperation* addAIOperation(int iOperationType, PlayerTypes eEnemy=NO_PLAYER, int iArea=-1, CvCity* pTarget=NULL, CvCity* pMuster=NULL);
	void deleteAIOperation(int iID);
	bool haveAIOperationOfType(int iOperationType, int* piID=NULL, PlayerTypes eTargetPlayer = NO_PLAYER, CvPlot* pTargetPlot=NULL);
	int numOperationsOfType(int iOperationType);
	bool IsCityAlreadyTargeted(CvCity* pCity, DomainTypes eDomain=NO_DOMAIN, int iPercentToTarget=100, int iIgnoreOperationID=-1) const;
	bool IsPlotTargetedForCity(CvPlot *pPlot) const;
	void GatherPerTurnReplayStats(int iGameTurn);
	unsigned int getNumReplayDataSets() const;
	const char* getReplayDataSetName(unsigned int uiDataSet) const;
	unsigned int getReplayDataSetIndex(const char* szDataSetName);
	int getReplayDataValue(unsigned int uiDataSet, unsigned int uiTurn) const;
	void setReplayDataValue(unsigned int uiDataSet, unsigned int uiTurn, int iValue);
	TurnData getReplayDataHistory(unsigned int uiDataSet) const;

	// Arbitrary Script Data
	std::string getScriptData() const;
	void setScriptData(std::string szNewValue);
	std::string getPromotionRankState() const;
	void setPromotionRankState(const std::string& szNewValue);
	std::string getPlayerChronicleState() const;
	void setPlayerChronicleState(const std::string& szNewValue);
	std::string getPolicySlotState() const;
	void setPolicySlotState(const std::string& szNewValue);
	std::string getPlayerFiefState() const;
	void setPlayerFiefState(const std::string& szNewValue);
	std::string getPlayerRelicState() const;
	void setPlayerRelicState(const std::string& szNewValue);
	std::string getPlayerEventState() const;
	void setPlayerEventState(const std::string& szNewValue);

	const CvString& getPbemEmailAddress() const;
	void setPbemEmailAddress(const char* szAddress);

	int getUnitExtraCost(UnitClassTypes eUnitClass) const;
	void setUnitExtraCost(UnitClassTypes eUnitClass, int iCost);

	void launch(VictoryTypes victoryType);

	void invalidatePopulationRankCache();
	void invalidateYieldRankCache(YieldTypes eYield = NO_YIELD);

	PlayerTypes pickConqueredCityOwner(const CvCity& kCity) const;

	int getNewCityProductionValue() const;

	int getGrowthThreshold(int iPopulation) const;

	int GetCityStrengthMod() const;
	void SetCityStrengthMod(int iValue);
	void ChangeCityStrengthMod(int iChange);

#if defined(MOD_ROG_CORE)
	int GetGlobalCityStrengthMod() const;
	void SetGlobalCityStrengthMod(int iValue);
	void ChangeGlobalCityStrengthMod(int iChange);

	int GetGlobalRangedStrikeModifier() const;
	void SetGlobalRangedStrikeModifier(int iValue);
	void ChangeGlobalRangedStrikeModifier(int iChange);

	int GetResearchTotalCostModifier() const;
	void ChangeResearchTotalCostModifier(int iChange);
	int GetResearchTotalCostModifierGoldenAge() const;
	void ChangeResearchTotalCostModifierGoldenAge(int iChange);

	int GetImmigrationRegressandModifier() const;
	void ChangeImmigrationRegressandModifier(int iChange);

	int GetLiberatedInfluence() const;
	void SetLiberatedInfluence(int iValue);
	void ChangeLiberatedInfluence(int iChange);

#if defined(MOD_SP_UNIQUE_CITYSTATE)
	int GetExtraDiplomaticPrestige() const;
	void SetExtraDiplomaticPrestige(int iValue);
	void ChangeExtraDiplomaticPrestige(int iChange);
	int GetDiplomaticPrestige() const;
	int GetNumCityStateAllies() const;
	void SetNumCityStateAllies(int iValue);
	void ChangeNumCityStateAllies(int iChange);
	int GetDiplomaticOverextensionCount() const;
	int GetDiplomaticOverextensionDecayPenalty() const;
	int GetDiplomaticOverextensionRisePenalty() const;
	int GetDiplomaticOverextensionUnhappinessPercent() const;
	int GetMinorCivAlliesThresholdModifier() const;
	void SetMinorCivAlliesThresholdModifier(int iValue);
	void ChangeMinorCivAlliesThresholdModifier(int iChange);
	int GetMinorCivAlliesThreshold() const;
	void RefreshCSAllUAEffects();
	// Buyout (unit fields GainAlly/FriendCityStateUAOnBuy, or the Austria UA trait GainAnnexedCityStateUA):
	// record that we permanently keep this city-state's ally/friend-tier UA effect. Called from
	// CvUnit::buyCityState and CvMinorCivAI::DoBuyout.
	void GainCityStateUAOnBuyout(PlayerTypes eMinor, bool bAlly, bool bFriend);
#endif
#if defined(MOD_SP_CITYSTATE_BASIC)
	int GetCSAllyCountByTrait(MinorCivTraitTypes eTrait) const;
	int GetCSPolicyCostModifier() const;
	int GetCSImmigrationRegressandModifier() const;
	int GetCSLandXPPerTurn() const;
	int GetCSSeaTradeGoldBonus() const;
	int GetCSFaithCostModifier() const;
	int GetCSReligiousPressureModifier() const;
	int GetCSLuxuryHappinessModifier() const;
	int GetCSLuxuryHappinessValue() const;
	int GetCSTreasuryInterestRate() const;
#endif

	// Jerusalem CS UA: per holy city religious pressure / per following-city capital yield / denounce immunity
#if defined(MOD_SP_UNIQUE_CITYSTATE)
	int GetCSUAReligiousPressureModifier();
	int GetCSUACapitalYieldModifierPerFollowingCity(YieldTypes eYield) const;
	int GetCapturedHolyCityCount();
	void RefreshHolyCityCount();
	bool IsDenounceImmunity() const;
	// Sidon CS UA: % of a defended city's building defense bypassed by this player's attacking units
	int GetCSACityAttackIgnoreBuildingDefensePercent() const;
	// Sidon CS UA: % modifier on the per-turn XP granted by allied militaristic city-states
	int GetCSAMilitaryXPPerTurnModifier() const;
	// Sidon CS UA: whether the militaristic per-turn XP also applies to sea and air domains
	bool IsCSAMilitaryXPSeaAir() const;
	// Budapest CS UA: extra flat damage this player's units deal against an already-wounded target
	int GetCSAWoundedFixedDamage() const;
	// Vatican CS UA: spread speed of the founder's religion (ally +50% / friend +20%)
	int GetCSUAReligionSpreadSpeedModifier() const;
	// Ife CS UA: minimum remaining spread charges a great prophet still needs to construct a Holy Site
	int GetCSUAHolySiteMinSpreadsLeft() const;
	// Vatican CS UA: Papal Recognition league delegate votes granted to each following civilization (mainstream votes)
	int GetCSUAPapalRecognitionVotes() const;
	// Vatican CS UA: Papal Recognition league delegate votes granted to the ally per following civilization (including itself)
	int GetCSUAPapalRecognitionAllyVotes() const;
	// Vatican CS UA: per city worldwide following the player's religion, the holy city gains +Modifier% of the yield (100 = +1% per city)
	int GetCSUAHolyCityYieldModifierPerFollowingCity(YieldTypes eYield) const;
	// Vatican CS UA: number of major civs (including this player) following the founded religion, cached once per turn in doTurn()
	int GetCSUAPapalRecognitionFollowerCount();
	void RefreshPapalRecognitionFollowerCount();
	// Gangtok CS UA: per city worldwide following the player's religion, global happiness (100 = +1 happiness per city)
	int GetCSUAHappinessPerFollowingCity() const;
	// Vancouver CS UA: global happiness per coastal city owned by the player (100 = +1 happiness per coastal city)
	int GetCSUACoastalCityHappiness() const;
	// Vancouver CS UA: number of the player's coastal cities (cached once per turn; lazy on first access)
	int GetNumCoastalCities() const;
	// Vancouver CS UA: recompute the cached coastal-city count (called once per turn in RefreshCSAllUAEffects)
	void RefreshCoastalCityCount();
	// Gangtok CS UA: buy influence at ANY city-state with faith (gold price / divisor faith; divisor > 0 enables the feature)
	int GetCSUAFaithInfluencePurchaseCostDivisor() const;
	// Gangtok CS UA: how many faith influence purchases the ally may make per turn (globally)
	int GetCSUAFaithInfluencePurchasePerTurnLimit() const;
	// Gangtok CS UA: faith influence purchases already made this turn (reset in doTurn())
	int GetCSUAFaithInfluencePurchaseUsed() const;
	int GetCSUAFaithInfluencePurchaseRemaining() const;
	void ChangeCSUAFaithInfluencePurchaseUsed(int iChange);
	// Wittenberg CS UA: ally may spend faith to add one belief to the city-state's religion
	bool GetCSUAAnyFaithBeliefPurchase() const;
	// Wittenberg CS UA: keep this % of the followers when an inquisitor clears the city-state's religion
	int GetCSUAInquisitorRetentionPercent() const;
	// Wittenberg CS UA: the ally's inquisitors may remove heresy in any city-state city
	bool IsCSUAInquisitorCanUseOnCityState() const;
	// Wittenberg CS UA: does this city-state's own UA grant the faith-belief-purchase ability?
	bool HasCSUABeliefPurchaseUA() const;
	// La Venta CS UA: +X% great-person rate per masterpiece/artifact the player owns
	int GetCSUAGreatPersonRateModifierPerGreatWork() const;
	// La Venta CS UA: total great-person rate modifier from every masterpiece/artifact the player owns
	int GetCSUAGreatPersonRateModifierFromGreatWorks() const;
	// La Venta CS UA: ally may spend faith to add an idle pantheon belief to the religion the ally leads
	bool GetCSUAAnyFaithPantheonPurchase() const;
	// La Venta CS UA: does this city-state's own UA grant the faith-pantheon-purchase ability?
	bool HasCSUAFaithPantheonPurchaseUA() const;
	// Kathmandu CS UA: the first gold donation each turn refunds this % of the amount as faith
	int GetCSUAFaithRefundPerDonationPercent() const;
	// Monaco CS UA: does the player's activated CSUA grant the first-donation wager?
	bool HasCSUAGoldDonationGamble() const;
	// Monaco CS UA: roll the first-donation wager and return the refund multiplier (0 = no payout)
	int GetCSUAGoldDonationGambleMultiplier() const;
	// Monaco CS UA: building gold maintenance modifier while the player is in a golden age
	int GetCSUABuildingMaintenanceMod() const;
	// CSUA: does any city-state UA this player has activated (as ally or friend) grant the given effect id?
	bool HasCSUAEffect(int eEffect) const;
#endif

	int GetPrestigeExemptAllyCount() const;
	bool IsPermanentAlly(PlayerTypes eMinor) const;
	void SetPermanentAlly(PlayerTypes eMinor, bool bValue);

#if defined(MOD_GLOBAL_SUZERAIN)
	enum TiandaoMemorialField {
		SUZERAIN_MEMORIAL_TYPE = 0,
		SUZERAIN_MEMORIAL_LEVEL,
		SUZERAIN_MEMORIAL_MINISTRY,
		SUZERAIN_MEMORIAL_VASSAL,
		SUZERAIN_MEMORIAL_TARGET,
		SUZERAIN_MEMORIAL_CREATED,
		SUZERAIN_MEMORIAL_DEADLINE,
		SUZERAIN_MEMORIAL_STATE,
		SUZERAIN_MEMORIAL_STRIDE
	};
	// Vassal suzerain relationship
	PlayerTypes GetOverlord() const;
	void SetOverlord(PlayerTypes e);
	bool IsVassalOf(PlayerTypes e) const;
	bool IsOverlordOf(PlayerTypes e) const;
	// One check for every "is this a live vassal of mine" loop.
	bool IsLiveVassal(PlayerTypes eVassal) const;
	bool HasAnyVassal() const;
	const std::vector<int>& GetVassals() const;
	// iHow: how the vassalage began (0 unknown, 1 invitation, 2 protection,
	// 3 subjugation, 4 allegiance, 5 resolution, 6 restoration). Recorded in
	// the chronicle so the annals can say why a civ submitted.
	void AddVassal(PlayerTypes e, int iHow = 0);
	void RemoveVassal(PlayerTypes e);
	// Loyalty: willingness to stay, capped by rank
	int GetVassalLoyalty(PlayerTypes eVassal) const;
	void SetVassalLoyalty(PlayerTypes eVassal, int iValue);
	void ChangeVassalLoyalty(PlayerTypes eVassal, int iDelta);
	int GetVassalLoyaltyCap(PlayerTypes eVassal) const;
	int GetVassalRank(PlayerTypes eVassal) const;
	void SetVassalRank(PlayerTypes eVassal, int iRank);
	int GetVassalRankTurn(PlayerTypes eVassal) const;
	void SetVassalRankTurn(PlayerTypes eVassal, int iTurn);
	// Gold the overlord pays to promote a vassal to its next rank.
	int GetVassalRankUpGold(PlayerTypes eVassal) const;
	bool CanRankUpVassal(PlayerTypes eVassal) const;
	void DoVassalRankUp(PlayerTypes eVassal);
	void DoVassalRankMandateTurn();
	int GetVassalGiftLoyalty(PlayerTypes eVassal) const;
	void DoVassalGift(PlayerTypes eVassal);
	// Gift menu: kind 0 gold, 1 resource, 2 technology.
	int GetVassalGiftOptionCount(PlayerTypes eVassal, int iKind) const;
	// iField for gold: 0 cost, 1 loyalty. Resource: 0 type, 1 amount.
	// Technology: 0 type.
	int GetVassalGiftOptionField(PlayerTypes eVassal, int iKind, int iIndex, int iField) const;
	bool DoVassalGiftOption(PlayerTypes eVassal, int iKind, int iIndex);
	// Court gift log: who came to court this session and what they brought
	int GetCourtGiftCount() const;
	int GetCourtGiftVassal(int iIndex) const;
	int GetCourtGiftGold(int iIndex) const;
	int GetCourtGiftResource(int iIndex) const;
	int GetCourtGiftAmount(int iIndex) const;
	void ResetVassalGiftCounts();
	PlayerTypes GetVassalAggressor(PlayerTypes eVassal) const;
	bool DoVassalProtect(PlayerTypes eVassal, bool bProtect);
	void ResetVassalProtectFlags();
	bool CanMediateVassals(PlayerTypes eA, PlayerTypes eB) const;
	bool DoVassalMediate(PlayerTypes eA, PlayerTypes eB);
	int ProposeVassalPeace(PlayerTypes eA, PlayerTypes eB, PlayerTypes ePayer, int iGoldPercent, bool bReturnCities, int iTruceTurns, PlayerTypes eCensure);
	bool IsVassalTruceActive(PlayerTypes eA, PlayerTypes eB) const;
	bool AcceptVassalPeaceCounter(PlayerTypes eA, PlayerTypes eB);
	int GetVassalPeaceCounterField(PlayerTypes eA, PlayerTypes eB, int iField) const;
	bool AcceptVassalPeaceCounterEx(PlayerTypes eA, PlayerTypes eB, PlayerTypes ePayer, int iGoldPercent, bool bReturnCities, PlayerTypes eCensure);
	UnitTypes GetStrongestLandUnit() const;
	int GetStrongestLandUnitCost() const;
	bool GiftUnitToVassal(PlayerTypes eVassal, int iUnitID);
	bool SpawnUnitForVassal(PlayerTypes eVassal);
	void OrderVassalsJoinWar(PlayerTypes eTarget);
	bool OrderVassalJoinWar(PlayerTypes eVassal, PlayerTypes eTarget);
	bool DoEmbargoMonopoly(PlayerTypes eTarget);
	void DenounceTarget(PlayerTypes eTarget);
	void OrderPermanentAllyCityStatesWar(PlayerTypes eTarget);
	bool DoTradeBlock(PlayerTypes eTarget);
	int GetPressureOnCiv(PlayerTypes eTarget) const;
	void ChangePressureOnCiv(PlayerTypes eTarget, int iChange);
	void DoPressureTurn();
	bool CanDemandPeaceFrom(PlayerTypes eTarget) const;
	int ProposePeaceDemand(PlayerTypes eTarget, PlayerTypes eBeneficiary, int iGoldPercent, bool bReturnCities, bool bCedeCity, bool bCeaseFire, bool bForce = false);
	// Cities the peace panel can offer, and a demand naming one of each.
	int GetPeaceReturnCityCount(PlayerTypes eTarget) const;
	int GetPeaceReturnCityField(PlayerTypes eTarget, int iIndex) const;
	int GetPeaceCedeCityCount(PlayerTypes eTarget) const;
	int GetPeaceCedeCityField(PlayerTypes eTarget, int iIndex) const;
	int ProposePeaceDemandWithCity(PlayerTypes eTarget, PlayerTypes eBeneficiary,
		int iGoldPercent, int iReturnCityID, int iCedeCityID, bool bCeaseFire, bool bForce = false);
	int GetPendingVassalInvite() const;
	bool ResolveVassalInvite(bool bAccept);
	int GetPeaceCounterField(PlayerTypes eTarget, int iField) const;
	bool AcceptPeaceCounter(PlayerTypes eTarget, PlayerTypes eBeneficiary);
	bool CanReturnCityToVassal(CvCity* pCity) const;
	bool DoReturnCityToVassal(CvCity* pCity);
	bool DoReturnCityToVassalByID(int iCityID);
	// Shared by prayer offerings and wonder-request conditions: with valid
	// balances, move yields from a vassal to this (overlord) player.
	bool TransferYieldToOverlord(PlayerTypes eVassal, int iScience, int iCulture, int iFaith, int iGold);
	// Shared one-way gold transfer used by gifts, court gifts and memorial aid.
	void TransferGoldTo(PlayerTypes eTo, int iGold);
	void DoVassalCallToArms();
	void DoVassalAIDiplomacyTurn();
	// Breach detection and the overlord's right to punish
	void DoVassalBreachTurn();
	bool HasVassalPunishRight(PlayerTypes eVassal) const;
	void GrantVassalPunishRight(PlayerTypes eVassal, int iTurns);
	int GetVassalPunishRightTurns(PlayerTypes eVassal) const;
	void ClearVassalPunishRight(PlayerTypes eVassal);
	int GetVassalExecutionTier(PlayerTypes eVassal) const;
	int GetVassalRevoltScore(PlayerTypes eVassal) const;
	bool CanVassalRevolt(PlayerTypes eVassal) const;
	bool DoVassalRevolt(PlayerTypes eVassal);
	void DoVassalRevoltCheck();
	int GetVassalMemorialCount() const;
	int GetVassalMemorialField(int iIndex, int iField) const;
	bool HasPendingMemorial(PlayerTypes eVassal, int iType) const;
	bool IsVassalMilitarilyOvermatched(PlayerTypes eVassal) const;
	int GetMemorialDefault(int iType) const;
	void SetMemorialDefault(int iType, int iValue);
	int AddVassalMemorial(int iType, int iLevel, int iMinistry, PlayerTypes eVassal, PlayerTypes eTarget, int iDeadlineTurns);
	bool ResolveVassalMemorial(int iIndex, bool bApprove);
	void DoVassalMemorialTurn();
	void DoVassalAIMemorialTurn();
	int GetVassalCourtInterval() const;
	bool IsVassalCourtTurn() const;
	bool IsVassalLosingWar(PlayerTypes eVassal) const;
	bool IsVassalMismanaging(PlayerTypes eVassal) const;
	bool DoVassalAid(PlayerTypes eVassal);
	int GetVassalCourtPolicy() const;
	bool SetVassalCourtPolicy(int iPolicy);
	bool IsSuzerainCiv() const;
	int GetCourtPolicyType() const;
	int GetCourtPolicyPercent() const;
	void DoCourtPolicyTurn();
	int GetVassalBreachCount(PlayerTypes eVassal) const;
	void ChangeVassalBreachCount(PlayerTypes eVassal, int iChange);
	bool IsVassalIncompetent(PlayerTypes eVassal) const;
	bool CanPunishVassal(PlayerTypes eVassal) const;
	bool DoVassalPunish(PlayerTypes eVassal);
	// Chronicle: append-only event log and per-turn empire snapshots.
	// The log is never trimmed; the UI pages through the whole game.
	void AddChronicle(int iType, int iSubject = -1, int iObject = -1, int iValue = 0);
	int GetChronicleCount() const;
	int GetChronicleValue(int iIndex, int iField) const;
	void RecordEmpireSnapshot();
	int GetEmpireSnapshotCount() const;
	int GetEmpireSnapshotValue(int iIndex, int iField) const;
	int GetMandate() const;
	int GetMandateMax() const;
	void ChangeMandate(int iChange);
	// Dao points: rewards for good governance, spent on strong graces
	int GetDaoPoints() const;
	void ChangeDaoPoints(int iChange);
	bool CanSpendDaoPoints(int iCost) const;
	int GetDaoGraceCost(int iGrace) const;
	bool DoDaoGrace(int iGrace);
	void DoDaoTurn();
	// Permanent dao perks, bought once and kept for the rest of the game.
	// 0 abundance, 1 diligence, 2 industry, 3 learning, 4 war, 5 teaching, 6 insight, 7 talent
	bool HasDaoPerk(int iPerk) const { return (m_iDaoPerks & (1 << iPerk)) != 0; }
	void GrantDaoPerk(int iPerk) { m_iDaoPerks |= (1 << iPerk); }
	// Permanent unique content claimed by the dao insight grace. iType is
	// 0 = unit, 1 = building, 2 = improvement; stored in the existing
	// extra-UC sets, which are already serialized and usable.
	int GetDaoUCPicks() const;
	void AddDaoUC(int iType, int iIndex);
	void AutoPickDaoUC();
	// Faith purchase of beliefs (pantheon or a religion belief)
	int GetDaoBeliefCost() const;
	int GetDaoBeliefOptionCount() const;
	int GetDaoBeliefOption(int iIndex) const;
	bool PurchaseDaoBelief(BeliefTypes eBelief);
	// Shared helper: spawn one random great person at this player's capital.
	void SpawnRandomGreatPersonAtCapital();
	// Active dao grace effects
	int GetDaoCombatModifier() const;
	bool HasDaoSiegeNoHeal() const;
	bool HasDaoFaithGreatPeople() const;
	bool HasDaoDenounceImmunity() const;
	bool IsMandateFull() const;
	bool CanFengshan() const;
	bool DoFengshan();
	bool CanQifeng() const;
	bool DoQifeng();
	bool CanRangzai() const;
	bool DoRangzai();
	void RemoveMandateBlessing();
	void ApplyMandateBlessing(int iFood, int iProduction, int iCulture, int iTurns);
	void DoMandateBlessingTurn();
	bool CanTianfa(PlayerTypes eTarget) const;
	bool DoTianfa(PlayerTypes eTarget);
	bool IsUnderMandatePunishment() const;
	PlayerTypes GetPunishBy() const;
	bool IsTradeBlockedWith(PlayerTypes eOther) const;
	void DoMandatePunishmentTurn();
	bool CanMandateVictory() const;
	bool DoMandateVictory();
	bool CanVassalOverlordVictory() const;
	bool DoVassalOverlordVictory();
	void DoVassalOverlordVictoryCheck();
	void DoVassalCourtGiftTurn();
	int GetVassalWonderPoolCapacity() const;
	int GetVassalWonderPoolCount() const;
	int GetVassalWonderPoolEntry(int iIndex) const;
	bool CanAddVassalWonderToPool(BuildingTypes eBuilding) const;
	bool IsVassalWonderAvailable(BuildingTypes eBuilding) const;
	bool AddVassalWonderToPool(BuildingTypes eBuilding);
	bool RemoveVassalWonderFromPool(BuildingTypes eBuilding);
	bool RequestVassalWonder(BuildingTypes eBuilding);
	int GetWonderRequest() const;
	bool ApproveVassalWonderRequest(PlayerTypes eVassal, bool bApprove);
	// Wonder request conditions: the overlord may refuse and ask for something
	void SetWonderRequestCondition(PlayerTypes eVassal, int iType, int iValue, PlayerTypes eTarget);
	bool CheckWonderRequestCondition(PlayerTypes eVassal);
	int GetWonderConditionType() const;
	int GetWonderConditionValue() const;
	int GetWonderConditionTarget() const;
	int GetWonderConditionTurns() const;
	bool CanVassalBuildWonder(PlayerTypes eVassal, BuildingTypes eBuilding) const;
	void DoVassalWonderPoolTurn();
	void DoVassalWonderRequestTurn();
	bool PunishVassal(PlayerTypes eVassal);
	void DoVassalAutoJoinWarTurn();
	bool CanInviteVassal(PlayerTypes eTarget) const;
	bool DoInviteVassal(PlayerTypes eTarget);
	// A lesser civ asks a suzerain to take it in. 0 = allowed/accepted,
	// positive = reason the request cannot run, 2 = the protector declines.
	int CanRequestSubmission(PlayerTypes eProtector) const;
	int RequestVassalSubmission(PlayerTypes eProtector);
	// A civ losing a war to a suzerain may offer to submit. 0 = allowed/accepted.
	int CanSurrenderTo(PlayerTypes eWinner) const;
	int SurrenderTo(PlayerTypes eWinner);
	// A call to arms waiting for the human vassal's answer. iField:
	// 0 = overlord, 1 = target, 2 = turns left.
	int GetPendingWarOrder(int iField) const;
	bool ResolveWarOrder(bool bObey);
	void DoPendingWarOrderTurn();
	void WarnVassalRevolt(PlayerTypes eVassal);
	// Checks public works orders that have come due.
	void DoVassalWorksCheck();

	// Officials: seven posts (chancellor, then the six ministries). Candidates
	// come from a random pool; every official has ability, character, a leaning
	// and satisfaction, and the court hears one piece of advice at a time.
	static const int OFFICIAL_POSTS = 7;
	int GetOfficialField(int iPost, int iField) const;
	int GetOfficialCandidateCount() const;
	int GetOfficialCandidateField(int iIndex, int iField) const;
	bool AppointOfficial(int iPost, int iCandidate);
	bool DismissOfficial(int iPost);
	// Imperial examination: drop one candidate, and read/clear the cohort.
	bool RemoveOfficialCandidate(int iIndex);
	int GetOfficialExamStart() const;
	int GetOfficialExamCount() const;
	void ClearOfficialExam();
	// Provinces (dao): cities grouped under three local officials.
	int GetProvinceCount() const;
	int GetProvinceField(int iProv, int iField) const;
	void SetProvinceField(int iProv, int iField, int iValue);
	bool CreateProvince(int iNameIndex);
	bool SetCityProvince(int iCityID, int iProv);
	int GetCityProvince(int iCityID) const;
	int GetProvinceCityCount(int iProv) const;
	bool AppointProvinceOfficial(int iProv, int iPost, int iCandidate);
	void DismissProvinceOfficial(int iProv, int iPost);
	void DoProvinceTurn();
	// Migrate old save data (loyalty -> ability)
	void MigrateProvinceOfficialData();
	// National Military Dispatcher accessor
	CvNationalMilitaryDispatcher* GetNationalMilitaryDispatcher() const;
	// Province Production AI accessor
	CvProvinceProductionAI* GetProvinceProductionAI() const;
	// Central Treasury accessor
	CvCentralTreasury* GetCentralTreasury() const;
	// Province Chronicle accessor
	CvProvinceChronicle* GetProvinceChronicle() const;
	// Chronicle query methods
	int GetProvinceChronicleCount() const;
	int GetProvinceChronicleField(int iIndex, int iField) const;
	int GetProvinceChronicleEventCount(int iIndex) const;
	int GetProvinceChronicleEventField(int iIndex, int iEvent, int iField) const;
	// National strategy (affects all province AI decisions)
	int GetNationalStrategy() const;
	void SetNationalStrategy(int iStrategy);
	// Province treasury: a share of local gold kept for provincial spending.
	int GetProvinceTreasury(int iProv) const;
	int GetProvinceTreasuryCap(int iProv) const;
	void ChangeProvinceTreasury(int iProv, int iChange);
	bool SpendProvinceTreasury(int iProv, int iGold);
	bool DepositProvinceTreasury(int iProv, int iGold);
	bool IsCapitalProvince(int iProv) const;
	void DoProvinceTreasuryTurn();
	void DoProvinceBuildTurn();
	// 0 = direct rule, 1 = review (build only), 2 = full autonomy.
	int GetProvinceAutonomy(int iProv) const;
	void SetProvinceAutonomy(int iProv, int iValue);
	// Province production queue: player-ordered building/unit/project list.
	int GetProvinceQueueCount(int iProv) const;
	int GetProvinceQueueField(int iProv, int iIndex, int iField) const;
	bool AddProvinceQueueItem(int iProv, int iType, int iTarget, int iCount);
	void RemoveProvinceQueueItem(int iProv, int iIndex);
	void ClearProvinceQueue(int iProv);
	void DoProvinceQueueTurn();
	void DoProvincePatrolTurn();
	void DoProvinceDefenseTurn();
	// Fill empty production queues of autonomous provinces so the turn can end.
	void DoAutoProductionTurn();
	void AutoFillProvinceProduction();
	// Warn the player when a peaceful neighbour masses visible troops on the border.
	void DoBackstabWarningTurn();
	// Levied troops gathered at the capital engage enemies near it.
	void DoLevyDefenseTurn();
	int GetProvinceGarrisonCount(int iProv) const;
	int GetProvinceGarrisonTarget(int iProv) const;
	// Province military mission: 1 = exterminate barbarians near a target plot.
	// A province can hold several missions at once; slot 0 is exposed through
	// the legacy two-argument getter used by the province overview.
	int GetProvinceMissionField(int iProv, int iField) const;
	int GetProvinceMissionFieldAt(int iProv, int iIndex, int iField) const;
	int GetProvinceMissionCount(int iProv) const;
	void SetProvinceMissionState(int iProv, int iState);
	void SetProvinceMissionStateAt(int iProv, int iIndex, int iState);
	void SetProvinceMission(int iProv, int iType, int iX, int iY, int iDeadline, bool bCrossBorder);
	bool RemoveProvinceMissionAt(int iProv, int iIndex);
	void ClearProvinceMission(int iProv);
	void DoProvinceMissionTurn();
	void DoProvinceUnitOrders();
	void DoAIProvinceMissionTurn();
	// One-click orders: raise raid missions in every province, or rush aid to
	// every province currently at war.
	int LaunchGlobalRaidMissions();
	int ReinforceAllWarProvinces();
	// Levy: hand the province's garrison to the centre, or give it back.
	int LevyProvinceGarrison(int iProv);
	int LevyProvinceGarrisonUpTo(int iProv, int iCount, bool bMarchToBorder = false);
	// Manual support order: rush idle garrisons from the rest of the realm to
	// the given province and fortify them there. iSourceProv -1 means any
	// province; iCount <= 0 uses SUZERAIN_SUPPORT_DISPATCH_MAX_UNITS.
	int DispatchSupportToProvince(int iProv, int iSourceProv = -1, int iCount = -1);
	void ReturnProvinceGarrison(int iProv);
	int GetProvinceLevyCount(int iProv) const;
	// Wartime: a province near an active front levies its surplus garrison
	// and builds for war until the fighting moves away.
	int GetProvinceWar(int iProv) const;
	void SetProvinceWar(int iProv, int iValue);
	bool IsProvinceInWar(int iProv) const;
	// National mobilisation: puts every province on a wartime footing.
	int GetProvinceMobilization() const;
	void SetProvinceMobilization(int iValue);
	void DoProvinceWarTurn();
	bool LevyProvinceUnitTo(int iSourceProv, int iTargetProv);
	int OrderLevyToProvince(int iProv);
	void OrderLevyRally(int iX, int iY);
	// Province report log: stride 1 count + 16 entries * (turn, type, a, b).
	// Report type ids live in SQL as SUZERAIN_REPORT_* defines; the helper
	// returns the configured value with a fallback for missing defines.
	static int SuzerainReportType(const char* szName, int iDefault);
	void AddProvinceReport(int iProv, int iType, int iA, int iB);
	int GetProvinceReportCount(int iProv) const;
	int GetProvinceReportField(int iProv, int iIndex, int iField) const;
	// Border provinces keep a larger standing garrison; interior ones keep less.
	int GetProvinceBorder(int iProv) const;
	void SetProvinceBorder(int iProv, int iValue);
	void UpdateProvinceBorderFlags();
	void DoOfficialTurn();
	void DoOfficialAITurn();
	// Memorial delegation: 0 = the player handles everything, 1 = the ministry
	// handles what it can. Post 0 is the chancellor's master switch.
	int GetOfficialAutonomy(int iPost) const;
	void SetOfficialAutonomy(int iPost, int iValue);
	void DoOfficialMemorialTurn();
	int GetMemorialBacklog(int iPost) const;
	bool ShouldMemorialBeApproved(int iIndex);
	// -1 no advice, 0 reject, 1 approve (only when the ministry is on review).
	int GetMemorialAdvice(int iIndex);
	int GetOfficialAdvicePost() const;
	int GetOfficialAdviceTurn() const;
	bool ResolveOfficialAdvice(bool bAdopt);
	// Ability with satisfaction and leaning applied, as a percentage (50..125).
	int GetOfficialEffectPercent(int iPost) const;
	// A fond concubine reports the muster behind a coming revolt.
	void WarnConcubineRevoltPrep(PlayerTypes eVassal, int iPrepTurns);
	// Decrees the overlord issues; the vassal answers each with bAccept meaning
	// "comply" (receive/cooperate/confess/accept). Several may be pending.
	int GetPendingDecreeCount() const;
	// iField: 0 type, 1 target, 2 turns left, 3 sender.
	int GetPendingDecreeField(int iIndex, int iField) const;
	void CleanExpiredDecrees();
	bool ResolveDecree(int iIndex, bool bAccept);
	bool IssueDecree(int iType, PlayerTypes eVassal, int iTarget);
	bool CanIssueDecree(int iType, PlayerTypes eVassal, int iTarget) const;
	void DoVassalDecreeTurn();
	// An AI overlord issues decrees of its own on a cycle.
	void DoAIDecreeTurn();
	// Best decree for one vassal at a given loyalty percentage, or 0 for none.
	int PickAIDecree(PlayerTypes eVassal, int iLoyaltyPercent, int& iTarget);
	int GetVassalTitle(PlayerTypes eVassal) const;
	void SetVassalTitle(PlayerTypes eVassal, int iTitle);
	// First title index not yet held by any vassal, or 0 when all are taken.
	int PickFreeTitle() const;
	// Finance: tribute relief and loans
	int GetTributeRelief(PlayerTypes eVassal) const;
	void SetTributeRelief(PlayerTypes eVassal, int iTurns);
	int GetLoanDueTurn(PlayerTypes eVassal) const;
	int GetLoanAmount(PlayerTypes eVassal) const;
	void SetLoan(PlayerTypes eVassal, int iDueTurn, int iAmount);
	void DoVassalFinanceTurn();
	// Have a vassal trade unit open a route to one of our cities; false when
	// the vassal has no trade unit available.
	bool DoVassalTradeRoute(PlayerTypes eVassal);

	// Concubines: template data lives in SQL (SUZERAIN_CONCUBINE_<n>), the
	// DLL only stores runtime state.
	int GetConcubineCount() const;
	// iField: 0 template ID, 1 source vassal, 2 favour count, 3 last favour turn
	int GetConcubineField(int iIndex, int iField) const;
	// bDowry false means no dowry is paid. iKind: 0 offered, 1 taken, 2 tribute.
	bool ReceiveConcubine(PlayerTypes eVassal, int iTemplate, bool bDowry = true, int iKind = 0);
	// Pick a template not yet in the palace; 0 when every one is held.
	int PickFreeConcubineTemplate();
	bool FavorConcubine(int iIndex);
	int GetConcubineRank(int iIndex) const;
	int GetEmpress() const;
	bool SetEmpress(int iIndex);
	void DoConcubineTurn();
	// An AI vassal periodically offers a concubine to its overlord.
	void DoOfferConcubineTurn();
	// Bestow a gift on one concubine: costs gold, lifts the home vassal's loyalty.
	bool GiftConcubine(int iIndex);
	// What the next gift would cost, so the UI can check before sending.
	int GetConcubineGiftGold(int iIndex);
	int GetConcubineFavor(int iIndex) const;
	void ChangeConcubineFavor(int iIndex, int iDelta);
	// True when her homeland is dead or no longer our vassal: she is a hostage.
	bool IsConcubineHostage(int iIndex) const;
	// Drop one concubine from the palace (she leaves or dies) and fix the empress index.
	bool RemoveConcubine(int iIndex);
	// A fond concubine may ask the overlord to resurrect her fallen homeland in
	// one of our cities that was originally hers.
	bool CanRestoreConcubineHomeland(int iIndex);
	bool RestoreConcubineHomeland(int iIndex);
	bool DethroneEmpress();
	int GetConcubineWish(int iIndex) const;
	void SetConcubineWish(int iIndex, int iWish);
	bool SatisfyConcubineWish(int iIndex);
	// Whether her current wish can be granted right now (gold check).
	bool CanSatisfyConcubineWish(int iIndex);
	void DoConcubineWishTurn();
	// Periodic counsel from a random concubine.
	void DoConcubineAdviceTurn();
	// A palace performance: senior consorts bring culture to the capital.
	void DoConcubinePerformTurn();
	// A small keepsake, worth gold, culture or mandate depending on her origins.
	void DoConcubineCraftTurn();
	// Consorts from the same background draw each other's favour upward.
	void DoConcubineBondTurn();
	// A fond concubine reports an army on the march: where it left, its
	// composition, and where it is heading.
	void DoConcubineIntelTurn();
	// Template field from SQL: 0 name key, 1 origin index, 2 temperament,
	// 3 portrait path, 4 story key.
	CvString GetConcubineTemplateField(int iTemplate, int iField) const;
	// A human vassal petitions its overlord directly. 0 = accepted, 1 = not a
	// vassal, 2 = type cannot be raised manually, 3 = already pending,
	// 4 = invalid target.
	int SubmitVassalMemorial(int iType, int iTarget);
	// Voluntary release. 0 = released quietly, 1 = the vassal begs to stay,
	// -1 = not our vassal. ForceReleaseVassal skips the plea; KeepVassal
	// rewards a loyal vassal that asked to stay.
	int TryReleaseVassal(PlayerTypes eVassal);
	bool ForceReleaseVassal(PlayerTypes eVassal);
	bool KeepVassal(PlayerTypes eVassal);
	void DoSeekProtectionTurn();
	void DoSubjugateTurn();
	bool CanSubjugate(PlayerTypes eTarget) const;
	bool DoSubjugate(PlayerTypes eTarget);
	void DoSeekAllegianceTurn();
	int GetMonopolyResourceCount() const;
	bool HasMonopolyResource(ResourceTypes eResource) const;
	int GetMonopolyYieldBonus(YieldTypes eYield) const;
	int GetMonopolyHappiness() const;
	void DoMonopolyTurn();
	bool CanEmbargoResource(PlayerTypes eTarget, ResourceTypes eResource) const;
	bool DoEmbargoResource(PlayerTypes eTarget, ResourceTypes eResource);
	bool IsResourceEmbargoed(ResourceTypes eResource) const;
	void DoEmbargoTurn();
	void DoVassalLoyaltyDecay();
	void RefreshUCFromVassals();
	void ClearUCFromVassals();
	// Prayer: vassal offers, overlord adjudicates
	bool CanSubmitPrayer() const;
	bool SubmitPrayer(int iScience, int iCulture, int iFaith, int iGold, int iWish);
	int GetPrayerCount() const;
	int GetPrayerVassal(int iIndex) const;
	int GetPrayerScience(int iIndex) const;
	int GetPrayerCulture(int iIndex) const;
	int GetPrayerFaith(int iIndex) const;
	int GetPrayerGold(int iIndex) const;
	int GetPrayerWish(int iIndex) const;
	int GetPrayerChance(int iIndex) const;
	int GetPrayerChanceForInvestment(int iTotal) const;
	int GetPrayerFreeTechs() const { return m_iPrayerFreeTechs; }
	int GetPrayerTechOptionCount() const;
	int GetPrayerTechOption(int iIndex) const;
	bool ChoosePrayerTech(TechTypes eTech);
	bool ResolvePrayer(int iIndex, bool bGrant);
	int GetPrayerDenyStreak(PlayerTypes eVassal) const;
	int GetPrayerPolicyCostModifier() const { return m_iPrayerPolicyCostModifier; }
	void DoPrayerTurn();
	void DoPrayerOverlordTurn();
	void ApplyPrayerGrace(PlayerTypes eVassal, int iWish);
	void ApplyPrayerBlessing(int iYield, int iAmount, int iTurns);
	void RemovePrayerBlessing();
	std::tr1::unordered_set<UnitTypes>& GetUUFromVassals();
	std::tr1::unordered_set<BuildingTypes>& GetUBFromVassals();
	std::tr1::unordered_set<ImprovementTypes>& GetUIFromVassals();
	void UpdateVassalTaxation();
	unsigned long long GetScienceTimes100FromVassals() const;
	int GetCultureFromVassals() const;
	int GetFaithFromVassals() const;
	int GetGoldFromVassals() const;
	unsigned long long GetScienceTimes100FromOneVassal(PlayerTypes e) const;
	int GetCultureFromOneVassal(PlayerTypes e) const;
	int GetFaithFromOneVassal(PlayerTypes e) const;
	int GetGoldFromOneVassal(PlayerTypes e) const;
	// Tax paid to our overlord (vassal side)
	unsigned long long GetScienceTimes100ToOverlord() const;
	int GetCultureToOverlord() const;
	int GetFaithToOverlord() const;
	int GetGoldToOverlord() const;
	int GetVassalTaxPercentFor(PlayerTypes eVassal) const;
	int GetTariffPercentFor(PlayerTypes eOther) const;
	int GetVassalTechDiscount() const;
	int GetVassalDemandCityPopulationPercentFor(PlayerTypes eVassal) const;
	int GetVassalDemandGoldPercentFor(PlayerTypes eVassal) const;
	int GetVassalDemandGoldPerTurnPercentFor(PlayerTypes eVassal) const;
	int GetVassalDemandLuxuryResourcePercentFor(PlayerTypes eVassal) const;
	int GetVassalDemandStrategicResourcePercentFor(PlayerTypes eVassal) const;
	int GetVassalDemandCooldownTurnsFor(PlayerTypes eVassal) const;
	int GetGoldFromVassalDeals() const;
	int GetGoldFromVassalDealsLumpSum() const;
	void ResetGoldFromVassalDeals();
	void RecordVassalDealGold(PlayerTypes eVassal, PlayerTypes eCounterparty, int iTax);
	void RecordVassalDealGPT(PlayerTypes eVassal, PlayerTypes eCounterparty, int iTax);
	void RecordVassalDealGPTEnd(PlayerTypes eVassal, int iTax);
	void NotifyVassalDealTax(PlayerTypes eVassal, PlayerTypes eCounterparty, int iTax, bool bPerTurn);
	// Levy from vassals; the state is derived each turn and is not serialized.
	void DoVassalLevy();
#endif
	int GetExtraUnitPlayerInstances() const;
	void SetExtraUnitPlayerInstances(int iValue);
	void ChangeExtraUnitPlayerInstances(int iChange);

	int GetConquestCasualtiesModifier() const;
	void ChangeConquestCasualtiesModifier(int iChange);

	int GetWaterTileDamageGlobal() const;
	void SetWaterTileDamageGlobal(int iValue);
	void ChangeWaterTileDamageGlobal(int iChange);

	int GetWaterTileMovementReduceGlobal() const;
	void SetWaterTileMovementReduceGlobal(int iValue);
	void ChangeWaterTileMovementReduceGlobal(int iChange);

	int GetWaterTileTurnDamageGlobal() const;
	void SetWaterTileTurnDamageGlobal(int iValue);
	void ChangeWaterTileTurnDamageGlobal(int iChange);

	int GetLandTileDamageGlobal() const;
	void SetLandTileDamageGlobal(int iValue);
	void ChangeLandTileDamageGlobal(int iChange);

	int GetLandTileMovementReduceGlobal() const;
	void SetLandTileMovementReduceGlobal(int iValue);
	void ChangeLandTileMovementReduceGlobal(int iChange);

	int GetLandTileTurnDamageGlobal() const;
	void SetLandTileTurnDamageGlobal(int iValue);
	void ChangeLandTileTurnDamageGlobal(int iChange);
#endif

	int GetCityGrowthMod() const;
	void SetCityGrowthMod(int iValue);
	void ChangeCityGrowthMod(int iChange);

	int GetCapitalGrowthMod() const;
	void SetCapitalGrowthMod(int iValue);
	void ChangeCapitalGrowthMod(int iChange);

	void InitPlots();  // this needs to be called after the map is inited. It makes the list of how many plots the player controls
	void UpdatePlots();  // Modifies the list of plots and sets which ones the player owns
	void AddAPlot(CvPlot* pPlot); // adds a plot at the end of the list
	CvPlotsVector& GetPlots();  // gets the list of plots the player owns
	void AddPlotsToList(std::list<CvPlot*>& lTargetList);
	int GetNumPlots() const;

	int GetNumPlotsBought() const;
	void SetNumPlotsBought(int iValue);
	void ChangeNumPlotsBought(int iChange);

	int GetBuyPlotCost() const;

	int GetPlotGoldCostMod() const;
	void ChangePlotGoldCostMod(int iChange);
#if defined(MOD_TRAITS_CITY_WORKING) || defined(MOD_BUILDINGS_CITY_WORKING) || defined(MOD_POLICIES_CITY_WORKING) || defined(MOD_TECHS_CITY_WORKING)
	int GetCityWorkingChange() const;
	void ChangeCityWorkingChange(int iChange);
#endif

#if defined(MOD_TRAITS_CITY_AUTOMATON_WORKERS) || defined(MOD_BUILDINGS_CITY_AUTOMATON_WORKERS) || defined(MOD_POLICIES_CITY_AUTOMATON_WORKERS) || defined(MOD_TECHS_CITY_AUTOMATON_WORKERS)
	int GetCityAutomatonWorkersChange() const;
	void ChangeCityAutomatonWorkersChange(int iChange);
#endif

	int GetPlotCultureCostModifier() const;
	void ChangePlotCultureCostModifier(int iChange);
	int GetPlotCultureExponentModifier() const;
	void ChangePlotCultureExponentModifier(int iChange);

	int GetNumCitiesPolicyCostDiscount() const;
	void ChangeNumCitiesPolicyCostDiscount(int iChange);

	int GetGarrisonedCityRangeStrikeModifier() const;
	void ChangeGarrisonedCityRangeStrikeModifier(int iChange);
	bool IsGarrisonFreeMaintenance() const;
	void ChangeGarrisonFreeMaintenanceCount(int iChange);

	int GetUnitPurchaseCostModifier() const;
	void ChangeUnitPurchaseCostModifier(int iChange);

	int GetPlotDanger(CvPlot& Plot) const;
	bool IsPlotUnderImmediateThreat(CvPlot& Plot) const;
	CvCity* GetClosestFriendlyCity(CvPlot& plot, int iSearchRadius);

	int GetNumPuppetCities() const;
	int GetMaxEffectiveCities(bool bIncludePuppets = false);

	// Research threshold (the city-count tech cost modifier) broken into its component parts, for UI display.
	// Returns the final modifier; any non-NULL out-param receives one component. Shared with
	// CvPlayerTechs::GetResearchCost so the tooltip can never drift from the real math.
	// piBuildingClassCut is a number of threshold points subtracted (Singapore CS UA), not a percent.
	int GetResearchThresholdMod(int* piModPerCity = NULL, int* piEffectiveCities = NULL,
		int* piPuppetDiscount = NULL, int* piBuildingClassCut = NULL, int* piGoldenAgePercent = NULL);

	int GetNumNaturalWondersDiscoveredInArea() const;
	void SetNumNaturalWondersDiscoveredInArea(int iValue);
	void ChangeNumNaturalWondersDiscoveredInArea(int iChange);

	int GetNumNaturalWondersInOwnedPlots();

	int GetTurnsSinceSettledLastCity() const;
	void SetTurnsSinceSettledLastCity(int iValue);
	void ChangeTurnsSinceSettledLastCity(int iChange);

	int GetBestSettleAreas(int iMinScore, int& iFirstArea, int& iSecondArea);
	void updatePlotFoundValues();
	int getPlotFoundValue(int iX, int iY);
	void setPlotFoundValue(int iX, int iY, int iValue);
	void invalidatePlotFoundValues();
	CvPlot* GetBestSettlePlot(CvUnit* pUnit, bool bEscorted, int iArea = -1) const;

	// New Victory Stuff
	int GetNumWonders() const;
	void ChangeNumWonders(int iValue);
	int GetNumPolicies() const;
	void ChangeNumPolicies(int iValue);
	int GetNumGreatPeople() const;
	void ChangeNumGreatPeople(int iValue);
	// End New Victory Stuff

	void DoAdoptedGreatPersonCityStatePolicy();
	bool IsAlliesGreatPersonBiasApplied() const;
	void SetAlliesGreatPersonBiasApplied(bool bValue);

	// New Religion Stuff
	bool IsHasAdoptedStateReligion() const;
	void SetHasAdoptedStateReligion(bool bValue);

	int GetNumCitiesWithStateReligion();

	// the following 2 functions seem to have no use
	CvCity* GetHolyCity();
	void SetHolyCity(int iCityID);

	PromotionTypes GetEmbarkationPromotion() const;
#if defined(MOD_PROMOTIONS_DEEP_WATER_EMBARKATION)
	PromotionTypes GetDeepWaterEmbarkationPromotion() const;
#endif

	void DoAnnounceReligionAdoption();
	void processReligion(ReligionTypes eReligion, int iChange);
	void processBelief(BeliefTypes eBelief, int iChange, bool bFirst = false);
	// End New Religion Stuff

#if defined(MOD_ROG_CORE)
	std::vector<int> GetTotalBuildingCount(bool bIncludePuppets = false) const;
#endif

	int GetNumFreeTechs() const;
	void SetNumFreeTechs(int iValue);
	void ChooseFreeTechs(int iNumTech, CvString strBuffer = "");

	int GetMedianTechPercentage() const;
	void ChangeMedianTechPercentage(int iValue);

	int GetNumFreeGreatPeople() const;
	void SetNumFreeGreatPeople(int iValue);
	void ChangeNumFreeGreatPeople(int iChange);

	int GetNumMayaBoosts() const;
	void SetNumMayaBoosts(int iValue);
	void ChangeNumMayaBoosts(int iChange);

	int GetNumFaithGreatPeople() const;
	void SetNumFaithGreatPeople(int iValue);
	void ChangeNumFaithGreatPeople(int iChange);

	int GetNumArchaeologyChoices() const;
	void SetNumArchaeologyChoices(int iValue);

	FaithPurchaseTypes GetFaithPurchaseType() const;
	void SetFaithPurchaseType(FaithPurchaseTypes eType);
	int GetFaithPurchaseIndex() const;
	void SetFaithPurchaseIndex(int iIndex);

	int GetNumFreePolicies() const;
	void SetNumFreePolicies(int iValue);
	void ChangeNumFreePolicies(int iChange);

	int GetNumFreePoliciesEver() const;
	void SetNumFreePoliciesEver(int iValue);
	void ChangeNumFreePoliciesEver(int iChange);

	int GetNumFreeTenets() const;
	void SetNumFreeTenets(int iValue, bool bCountAsFreePolicies);
	void ChangeNumFreeTenets(int iChange, bool bCountAsFreePolicies);

	int GetLastSliceMoved() const;
	void SetLastSliceMoved(int iValue);

	int GetNoProgressCount() const;
	void SetNoProgressCount(int iValue);
	void ChangeNoProgressCount(int iChange);

	void SetEverConqueredBy(PlayerTypes ePlayer, bool bValue);
	bool IsEverConqueredBy(PlayerTypes ePlayer);

	// slewis Tutorial functions
	bool GetEverPoppedGoody(void);  // has this player ever popped a goody hut
	CvPlot* GetClosestGoodyPlot(bool bStopAfterFindingFirst = false);  // find the goody plot that has the closest unit that can reach it, null means none could be found
	bool GetPlotHasOrder(CvPlot* Plot);  // are any of the player's units directed to this plot?
	bool GetAnyUnitHasOrderToGoody(void);
	bool GetEverTrainedBuilder(void);
	// end Tutorial functions

	// International Trade
	bool IsAllowedToTradeWith(PlayerTypes eOtherPlayer);
	// end International Trade

	CvPlayerPolicies* GetPlayerPolicies() const;
	CvPlayerTraits* GetPlayerTraits() const;
	CvPlayerCityStateUA* GetPlayerCityStateUA() const;
	int GetTotalLuxuryHappinessModifier() const;
	int GetTotalLuxuryHappinessValue() const;
	int GetCrossContinentRouteUnhappinessReduction() const;
	int GetCityStateSpecialistPointRate(SpecialistTypes eSpecialist) const;
	void DoUnitBornYield(UnitClassTypes eUnitClass);
	void DoCityStateUASpyKill(int iProgressGained);
	int GetSpyKillGainSpyProgressPerKill() const;
	int GetSpyKillGainSpyPointsPerKill() const;
	CvEconomicAI* GetEconomicAI() const;
	CvMilitaryAI* GetMilitaryAI() const;
	CvCitySpecializationAI* GetCitySpecializationAI() const;
	CvWonderProductionAI* GetWonderProductionAI() const;
	CvGrandStrategyAI* GetGrandStrategyAI() const;
	CvDiplomacyAI* GetDiplomacyAI() const;
	CvPlayerReligions* GetReligions() const;
	CvPlayerCulture* GetCulture() const;
	CvReligionAI* GetReligionAI() const;
	CvPlayerTechs* GetPlayerTechs() const;
	CvFlavorManager* GetFlavorManager() const;
	CvTacticalAI* GetTacticalAI() const;
	CvHomelandAI* GetHomelandAI() const;
	CvMinorCivAI* GetMinorCivAI() const;
	CvDealAI* GetDealAI() const;
	CvBuilderTaskingAI* GetBuilderTaskingAI() const;
	CvCityConnections* GetCityConnections() const;
	CvPlayerEspionage* GetEspionage() const;
	CvEspionageAI* GetEspionageAI() const;
	CvPlayerTrade* GetTrade() const;
	CvTradeAI* GetTradeAI() const;
	CvLeagueAI* GetLeagueAI() const;
	CvNotifications* GetNotifications() const;
#if defined(MOD_API_EXTENSIONS)
	int AddNotification(NotificationTypes eNotificationType, const char* sMessage, const char* sSummary, CvPlot* pPlot = NULL, int iGameDataIndex = -1, int iExtraGameData = -1);
	int AddNotification(NotificationTypes eNotificationType, const char* sMessage, const char* sSummary, int iGameDataIndex, int iExtraGameData = -1);
#endif
#if defined(MOD_API_PLAYER_LOGS)
	CvEventLog* GetDiplomacyLog() const;
	bool AddDiplomacyEvent(const char* sMessage, PlayerTypes eFromPlayer, int iData1 = -1, int iData2 = -1, int iData3 = -1, int iData4 = -1);

	CvEventLog* GetMilitaryLog() const;
	bool AddMilitaryEvent(const char* sMessage, CvPlot* pPlot, PlayerTypes eOtherPlayer, int iData1 = -1, int iData2 = -1, int iData3 = -1, int iData4 = -1);
#endif
	CvDiplomacyRequests* GetDiplomacyRequests() const;
	bool HasActiveDiplomacyRequests() const;

	CvTreasury* GetTreasury() const;

	int GetCityDistanceHighwaterMark() const;
	void SetCityDistanceHighwaterMark(int iNewValue);

	void SetEmbarkedGraphicOverride(CvString szGraphicName)
	{
		m_strEmbarkedGraphicOverride = szGraphicName;
	};
	const CvString& GetEmbarkedGraphicOverride() const
	{
		return m_strEmbarkedGraphicOverride;
	};

#if defined(MOD_API_EXTENSIONS)
	bool HasBelief(BeliefTypes iBeliefType) const;
	bool HasBuilding(BuildingTypes iBuildingType);
	bool HasBuildingClass(BuildingClassTypes iBuildingClassType);
	bool HasAnyWonder();
	bool HasWonder(BuildingTypes iBuildingType);
	bool IsCivilization(CivilizationTypes iCivilizationType) const;
	bool IsInEra(EraTypes iEraType) const;
	bool HasReachedEra(EraTypes iEraType) const;
	bool HasAnyNaturalWonder();
	bool HasNaturalWonder(FeatureTypes iFeatureType);
	bool HasPolicy(PolicyTypes iPolicyType) const;
	bool HasTenet(PolicyTypes iPolicyType) const;
	bool HasPolicyBranch(PolicyBranchTypes iPolicyBranchType) const;
	bool HasIdeology(PolicyBranchTypes iPolicyBranchType) const;
	bool HasProject(ProjectTypes iProjectType) const;
	bool IsAtPeace() const;
	bool IsAtPeaceAllMajors() const;
	bool IsAtPeaceAllMinors() const;
	bool IsAtPeaceWith(PlayerTypes iPlayer) const;
	bool IsAtWar() const;
	bool IsAtWarAnyMajor() const;
	bool IsAtWarAnyMinor() const;
	bool IsAtWarWith(PlayerTypes iPlayer) const;
	bool HasPantheon() const;
	bool HasAnyReligion() const;
	bool HasReligion(ReligionTypes iReligionType) const;
	bool HasEnhancedReligion() const;
	bool IsConnectedTo(PlayerTypes iPlayer);
	bool HasSpecialistSlot(SpecialistTypes iSpecialistType);
	bool HasSpecialist(SpecialistTypes iSpecialistType);
	bool HasTech(TechTypes iTechType) const;
	bool HasAnyDomesticTradeRoute() const;
	bool HasAnyInternationalTradeRoute() const;
	bool HasAnyTradeRoute() const;
	bool HasAnyTradeRouteWith(PlayerTypes iPlayer) const;
	bool HasUnit(UnitTypes iUnitType);
	bool HasUnitClass(UnitClassTypes iUnitClassType);

	bool HasTrait(TraitTypes eTrait) const;
	bool HasAnyHolyCity();
	bool HasHolyCity(ReligionTypes eReligion);
	bool HasCapturedHolyCity(ReligionTypes eReligion);
	bool HasEmbassyWith(PlayerTypes eOtherPlayer) const;
	void DoForceDefPact(PlayerTypes eOtherPlayer);

	int CountAllFeature(FeatureTypes iFeatureType);
	int CountAllWorkedFeature(FeatureTypes iFeatureType);
	int CountAllImprovement(ImprovementTypes iImprovementType);
	int CountAllWorkedImprovement(ImprovementTypes iImprovementType);
	int CountAllPlotType(PlotTypes iPlotType);
	int CountAllWorkedPlotType(PlotTypes iPlotType);
	int CountAllResource(ResourceTypes iResourceType);
	int CountAllWorkedResource(ResourceTypes iResourceType);
	int CountAllTerrain(TerrainTypes iTerrainType);
	int CountAllWorkedTerrain(TerrainTypes iTerrainType);
#endif

#if defined(MOD_ROG_CORE)
	int CountAllOriginalCapitalCity();
#endif
	int getYieldFromNonSpecialistCitizens(YieldTypes eIndex)	const;
	void changeYieldFromNonSpecialistCitizens(YieldTypes eIndex, int iChange);
	int GetYieldChangesPerReligionTimes100(YieldTypes eYield) const;
	void ChangeYieldChangesPerReligionTimes100(YieldTypes eYield, int iChange);
	void ChangeUnitClassProductionModifier(UnitClassTypes eUnitClass, int iValue);
	int GetUnitClassProductionModifier(UnitClassTypes eUnitClass) const;

	int getYieldModifierFromActiveSpies(YieldTypes eIndex) const;
	void changeYieldModifierFromActiveSpies(YieldTypes eIndex, int iChange);

	int getYieldModifierPerArtifacts(YieldTypes eIndex)	const;
	void changeYieldModifierPerArtifacts(YieldTypes eIndex, int iChange);

	int GetGreatPersonOutputModifierPerGWs(GreatPersonTypes eGreatPerson) const;
	void ChangeGreatPersonOutputModifierPerGWs(GreatPersonTypes eGreatPerson, int iChange);

#if defined(MOD_ROG_CORE)
	int GetNumWorldWonders();
#endif
#ifdef MOD_TRAIT_RELIGION_FOLLOWER_EFFECTS
	void SetPerMajorReligionFollowerYieldModifierTimes100(const YieldTypes eYieldType, const int iValue);
	void ChangePerMajorReligionFollowerYieldModifierTimes100(const YieldTypes eYieldType, const int iChange);
	int GetPerMajorReligionFollowerYieldModifierTimes100(const YieldTypes eYieldType) const;
#endif

	// for serialization
	virtual void Read(FDataStream& kStream);
	virtual void Write(FDataStream& kStream) const;

	virtual void AI_init() = 0;
	virtual void AI_reset() = 0;
	virtual void AI_doTurnPre() = 0;
	virtual void AI_doTurnPost() = 0;
	virtual void AI_doTurnUnitsPre() = 0;
	virtual void AI_doTurnUnitsPost() = 0;
	virtual void AI_updateFoundValues(bool bStartingLoc = false) = 0;
	virtual void AI_unitUpdate() = 0;
	virtual void AI_conquerCity(CvCity* pCity, PlayerTypes eOldOwner) = 0;
	virtual int AI_foundValue(int iX, int iY, int iMinUnitRange = -1, bool bStartingLoc = false) = 0;
	virtual void AI_chooseFreeGreatPerson() = 0;
	virtual void AI_chooseFreeTech() = 0;
	virtual void AI_chooseResearch() = 0;
	virtual int AI_plotTargetMissionAIs(CvPlot* pPlot, MissionAITypes eMissionAI, int iRange = 0) = 0;
	virtual void AI_launch(VictoryTypes eVictory) = 0;

	virtual OperationSlot PeekAtNextUnitToBuildForOperationSlot(int iAreaID) = 0;
	virtual OperationSlot CityCommitToBuildUnitForOperationSlot(int iAreaID, int iTurns, CvCity* pCity) = 0;
	virtual void CityUncommitToBuildUnitForOperationSlot(OperationSlot thisSlot) = 0;
	virtual void CityFinishedBuildingUnitForOperationSlot(OperationSlot thisSlot, CvUnit* pThisUnit) = 0;
	virtual int GetNumUnitsNeededToBeBuilt() = 0;
	const FAutoArchive& getSyncArchive() const;
	FAutoArchive& getSyncArchive();
	void SetTeamVisibilityHash(int iHash);
	void disconnected();
	void reconnected();
	bool hasBusyUnitUpdatesRemaining() const;
	void setBusyUnitUpdatesRemaining(int iUpdateCount);
	bool hasUnitsThatNeedAIUpdate() const;

	void checkInitialTurnAIProcessed();
	void checkRunAutoMovesForEveryone();
	std::string debugDump(const FAutoVariableBase&) const;
	std::string stackTraceRemark(const FAutoVariableBase&) const;

#ifdef MOD_API_TRADE_ROUTE_YIELD_RATE
	int GetMinorsTradeRouteYieldRate(const YieldTypes eYieldType) const;
	void ChangeMinorsTradeRouteYieldRate(const YieldTypes eYieldType, const int iChange);

	int GetInternalTradeRouteDestYieldRate(const YieldTypes eYieldType) const;
	void ChangeInternalTradeRouteDestYieldRate(const YieldTypes eYieldType, const int iChange);
#endif

#if !defined(NO_ACHIEVEMENTS)
	CvPlayerAchievements& GetPlayerAchievements(){return m_kPlayerAchievements;}
#endif

	bool hasTurnTimerExpired();

#ifdef MOD_TRAITS_CAN_FOUND_MOUNTAIN_CITY
	bool GetCanFoundMountainCity() const;
#endif

#ifdef MOD_TRAITS_CAN_FOUND_COAST_CITY
	bool GetCanFoundCoastCity() const;
#endif

	int GetDishonestyCounter() const;
	void ChangeDishonestyCounter(const int iChange);
#ifdef MOD_GLOBAL_WAR_CASUALTIES
	int GetWarCasualtiesCounter() const;
	void ChangeWarCasualtiesCounter(const int iChange);
	void SetWarCasualtiesCounter(const int iValue);
	bool CheckAndUpdateWarCasualtiesCounter();

	int GetWarCasualtiesModifier() const;
	void SetWarCasualtiesModifier(const int iValue);
	void ChangeWarCasualtiesModifier(const int iChange);
#endif

#ifdef MOD_POLICIY_PUBLIC_OPTION
	int GetIdeologyPressureModifier() const;
	int GetIdeologyUnhappinessModifier() const;
	void ChangeIdeologyPressureModifier(int iChange);
	void ChangeIdeologyUnhappinessModifier(int iChange);
#endif

	std::vector<PolicyYieldInfo>& GetCityWithWorldWonderYieldModifier();
	std::vector<PolicyYieldInfo>& GetTradeRouteCityYieldModifier();
	std::vector<PolicyYieldInfo>& GetCityNumberCityYieldModifier();
	std::vector<PolicyYieldInfo>& GetHappinessYieldModifier();
	std::vector<PolicyYieldInfo>& GetYieldPercentPerCityFollowingReligion();

	std::vector<PolicyResourceInfo>& GetCityResourcesFromPolicy();
	const std::vector<PolicyResourceInfo>& GetCityResourcesFromPolicy() const;
	int GetGlobalHappinessFromFaithPercent() const;
	void ChangeGlobalHappinessFromFaithPercent(int iChange);
	int GetLocalHappinessFromFaithPercent() const;

	int GetHappinessInWLTKDCities() const;
	void ChangeHappinessInWLTKDCities(int iChange);

	int GetHappinessFromFaith() const;

	LuaFormulaTypes GetCaptureCityResistanceTurnsChangeFormula() const;
	void SetCaptureCityResistanceTurnsChangeFormula(LuaFormulaTypes value);

	int GetCaptureCityResistanceTurnsChange(CvCity* city, int originalResistanceTurn, bool originalOwnerLostCaptal) const;

	CvCity* CvPlayer::GetRandomCity();

	int GetRazeSpeedModifier() const;

#ifdef MOD_RESOURCE_EXTRA_BUFF
	int GetUnhappinessModFromResource() const;
	int CalculateUnhappinessModFromResource(CvResourceInfo* pInfo, int num) const;

	int GetCityConnectionTradeRouteGoldModifierFromResource() const;
	int CalculateCityConnectionTradeRouteGoldModifierFromResource(CvResourceInfo* pInfo, int num) const;

	int GetHurryModifierFromResource(HurryTypes eIndex) const;
	int CalculateGoldHurryModFromResource(CvResourceInfo* pInfo, int num) const;

	int GetGlobalYieldModifierFromResource(YieldTypes eYield) const;
	int CalculateGlobalYieldModifierFromResource(CvResourceInfo* pInfo, int num, YieldTypes eYield) const;

	// modifiers from policies ...
	int GetResourceUnhappinessModifier() const;
	void ChangeResourceUnhappinessModifier(int value);
	int GetResourceCityConnectionTradeRouteGoldModifier() const;
	void ChangeResourceCityConnectionTradeRouteGoldModifier(int value);
#endif

	int GetYieldModifierFromHappiness(CvYieldInfo* info) const;
	int GetYieldModifierFromHappinessPolicy(CvYieldInfo* info) const;

	int GetYieldModifierFromNumGreakWork(CvYieldInfo* info) const;
	int GetYieldModifierFromNumArtifact(CvYieldInfo* info) const;

#ifdef MOD_TRAITS_COMBAT_BONUS_FROM_CAPTURED_HOLY_CITY
	int GetCachedCapturedHolyCity() const;
	void UpdateCachedCapturedHolyCity();
#endif

#ifdef MOD_GLOBAL_CORRUPTION
	bool EnableCorruption() const;

	int GetCorruptionScoreModifierFromPolicy() const;
	void ChangeCorruptionScoreModifierFromPolicy(int change);
	int GetGoldenAgeCorruptionScoreReduction() const;
	void ChangeGoldenAgeCorruptionScoreReduction(int change);
	int GetLocalHappinessCorruptionScoreMod() const;
	void ChangeLocalHappinessCorruptionScoreMod(int change);
	int GetCorruptionLevelReduceByOneRC() const;
	bool IsCorruptionLevelReduceByOne() const;
	void ChangeCorruptionLevelReduceByOneRC(int change);

	int GetCorruptionScoreGlobalChangeFromBuilding() const;
	void ChangeCorruptionScoreGlobalChangeFromBuilding(int change);

	int GetCorruptionPolicyCostModifier() const;
	void ChangeCorruptionPolicyCostModifier(int change);

	int GetCorruptionLevelPolicyCostModifier(CorruptionLevelTypes level) const;
	void ChangeCorruptionLevelPolicyCostModifier(CorruptionLevelTypes level, int change);
#endif

	int GetProductionNeededUnitModifier() const;
	void ChangeProductionNeededUnitModifier(int change);
	int GetProductionNeededBuildingModifier() const;
	void ChangeProductionNeededBuildingModifier(int change);
	int GetProductionNeededProjectModifier() const;
	void ChangeProductionNeededProjectModifier(int change);
	int GetProductionNeededUnitMax() const;
	void ChangeProductionNeededUnitMax(int change);
	int GetProductionNeededBuildingMax() const;
	void ChangeProductionNeededBuildingMax(int change);
	int GetProductionNeededProjectMax() const;
	void ChangeProductionNeededProjectMax(int change);

#if defined(MOD_PROMOTION_AURA_PROMOTION)
	const std::multimap<PromotionTypes, int>& GetAuraPromotionUnits() const;
	void AddUnitAuraPromotion(int iUnitID, PromotionTypes ePromotion);
	void RemoveUnitAuraPromotion(int iUnitID, PromotionTypes ePromotion);
	void RemoveAuraUnit(int iUnitID);
#endif

	// City-state gift unit free promotions aggregated from the player's adopted policies
	// (promotionID -> unitCombatID), so gifting only needs a single lookup
	const std::multimap<int, int>& GetCityStateGiftUnitFreePromotions() const;

#if defined(MOD_TROOPS_AND_CROPS_FOR_SP)
	int GetDomainTroopsTotalTimes100(DomainTypes eDomain = DOMAIN_SEA) const;
	void ChangeDomainTroopsTotalTimes100(int iChange, DomainTypes eDomain = DOMAIN_SEA);
	void SetDomainTroopsTotalTimes100(int iValue, DomainTypes eDomain = DOMAIN_SEA);

	int GetDomainTroopsUsed(DomainTypes eDomain = DOMAIN_SEA) const;
	void ChangeDomainTroopsUsed(int iChange, DomainTypes eDomain = DOMAIN_SEA);
	void SetDomainTroopsUsed(int iValue, DomainTypes eDomain = DOMAIN_SEA);

	int GetTroopsRateTimes100() const;
	int GetDomainTroopsTotal(DomainTypes eDomain = DOMAIN_SEA) const;
	bool IsLackingTroops(DomainTypes eDomain = DOMAIN_SEA) const;
	int GetDomainTroopsActive(DomainTypes eDomain = DOMAIN_SEA) const;

	int GetNumCropsTotalTimes100() const;
	void ChangeNumCropsTotalTimes100(int change);
	int GetNumCropsUsed() const;
	void ChangeNumCropsUsed(int change);
	int GetNumCropsTotal() const;
	bool IsCanEstablishCrops() const;

	int GetNumArmeeTotalTimes100() const;
	void ChangeNumArmeeTotalTimes100(int change);
	int GetNumArmeeUsed() const;
	void ChangeNumArmeeUsed(int change);
	int GetNumArmeeTotal() const;
	bool IsCanEstablishArmee() const;
#endif

#if defined(MOD_INTERNATIONAL_IMMIGRATION_FOR_SP)
	int GetImmigrationCounter(int iIndex) const;
	void ChangeImmigrationCounter(int iIndex, int iChange);
	void SetImmigrationCounter(int iIndex, int iValue);
	int GetImmigrationRate(PlayerTypes eTargetPlayer) const;
	int GetTotalImmigrantsReceived() const;
	void ChangeTotalImmigrantsReceived(int iChange);
	void DoImmigrantCashReward();
	int GetTotalImmigrantsEmigrated() const;
	void ChangeTotalImmigrantsEmigrated(int iChange);
	void DoInternationalImmigration();
	bool DoImmigration(PlayerTypes eOutPlayer, PlayerTypes eInPlayer);
#endif
	int GetNegateWarmongerTurn(int iIndex) const;
	void SetNegateWarmongerTurn(int iIndex, int iValue);

	void UpdateUCsFromCapturedOriginalCapitals();
	std::tr1::unordered_set<UnitTypes>& GetCanTrainUnitsFromCapturedOriginalCapitals();
	std::tr1::unordered_set<BuildingTypes>& GetCanConstructBuildingsFromCapturedOriginalCapitals();
	std::tr1::unordered_set<ImprovementTypes>& GetCanBuildImprovementsFromCapturedOriginalCapitals();

	std::tr1::unordered_set<UnitTypes>& GetUUFromDualEmpire();
	std::tr1::unordered_set<BuildingTypes>& GetUBFromDualEmpire();
	std::tr1::unordered_set<ImprovementTypes>& GetUIFromDualEmpire();

	std::tr1::unordered_set<UnitTypes>& GetUUFromExtra();
	std::tr1::unordered_set<BuildingTypes>& GetUBFromExtra();
	std::tr1::unordered_set<ImprovementTypes>& GetUIFromExtra();
	void ChangeUUFromExtra(UnitTypes eUnitTypes, bool bIsAdd = true);
	void ChangeUBFromExtra(BuildingTypes eBuildingTypes, bool bIsAdd = true);
	void ChangeUIFromExtra(ImprovementTypes eImprovementTypes, bool bIsAdd = true);

	static void GetUCTypesFromPlayer(const CvPlayer& player,
		std::tr1::unordered_set<UnitTypes>* m_sUU,
		std::tr1::unordered_set<BuildingTypes>* m_sUB,
		std::tr1::unordered_set<ImprovementTypes>* m_sUI);

	bool CanAllUc() const {
		return isHuman() && GC.getGame().isOption(GAMEOPTION_HUMAN_ALL_UC);
	}

	unsigned long long GetScienceTimes100FromFriendships() const;
	unsigned long long GetScienceTimes100FromOneFriend(PlayerTypes ePlayer) const;
	void UpdateScienceTimes100FromFriendships();

	void SetInstantResearchFromFriendlyGreatScientist(int value);
	void ChangeInstantResearchFromFriendlyGreatScientist(int change);
	int GetInstantResearchFromFriendlyGreatScientist() const;

	void DoInstantResearchFromFriendlyGreatScientist(CvUnit* pUnit, int iX, int iY);

	int GetGlobalGrowthFoodNeededModifier() const;
	void ChangeGlobalGrowthFoodNeededModifier(int iChange);

	const std::vector<int>& GetSecondCapitals() const;
	void AddSecondCapital(int iNewSecondCapitalID);
	void RemoveSecondCapital(int iSecondCapitalID);

	int GetBossLevel() const;
	void ChangeBossLevel(int iChange);
	void SetBossLevel(int iValue);

	bool IsLostUC() const;
	void SetLostUC(bool bValue);

	int GetNumGreatPersonSincePolicy() const;
	void ChangeNumGreatPersonSincePolicy(int iChange);

	int GetNumSpaceshipPartPurchased() const;
	void ChangeNumSpaceshipPartPurchased(int iChange);

	void doInstantYield(YieldTypes iYield, int iValue);
	UnitTypes GetCivUnitWithDefault(UnitClassTypes eUnitClass) const;

	// API_AREA_EFFECT_PROMOTIONS (ported from Community-Patch-DLL)
	void UpdateAreaEffectUnits();
	const std::vector< std::pair<int,int> >& GetAreaEffectPromotionUnits() const;
	std::vector< std::pair<int,int> >& GetAreaEffectPromotionUnits();
protected:
	CvUnit* initUnitInternal(UnitTypes eUnit, int iX, int iY, UnitAITypes eUnitAI, DirectionTypes eFacingDirection, bool bNoMove, bool bSetupGraphical, int iMapLayer, int iNumGoodyHutsPopped, bool bProtectedUpgrade);

	class ConqueredByBoolField
	{
	public:
		enum { eCount = 4, eSize = 32 };
		DWORD m_dwBits[eCount];

		bool GetBit(const uint uiEntry) const
		{
			const uint uiOffset = uiEntry/eSize;
			return m_dwBits[uiOffset] & 1<<(uiEntry-(eSize*uiOffset));
		}
		void SetBit(const uint uiEntry)
		{
			const uint uiOffset = uiEntry/eSize;
			m_dwBits[uiOffset] |= 1<<(uiEntry-(eSize*uiOffset));
		}
		void ClearBit(const uint uiEntry)
		{
			const uint uiOffset = uiEntry/eSize;
			m_dwBits[uiOffset] &= ~(1<<(uiEntry-(eSize*uiOffset)));
		}
		void ToggleBit(const uint uiEntry)
		{
			const uint uiOffset = uiEntry/eSize;
			m_dwBits[uiOffset] ^= 1<<(uiEntry-(eSize*uiOffset));
		}
		void ClearAll()
		{
			for(uint i = 0; i <eCount; ++i)
			{
				m_dwBits[i] = 0;
			}
		}

		bool ValidateFromBoolArray(const bool* pBools, uint uiCount) const
		{
			for(uint i = 0; i < uiCount; ++i)
				if(GetBit(i) != pBools[i]) return false;

			return true;
		}

		void InitFromBoolArray(bool* pBools, uint uiCount)
		{
			for(uint i = 0; i < uiCount; ++i)
				if(GetBit(i) != pBools[i]) ToggleBit(i);
		}
	};

	FAutoArchiveClassContainer<CvPlayer> m_syncArchive;

	FAutoVariable<PlayerTypes, CvPlayer> m_eID;
	FAutoVariable<LeaderHeadTypes, CvPlayer> m_ePersonalityType;

	FAutoVariable<int, CvPlayer> m_iStartingX;
	FAutoVariable<int, CvPlayer> m_iTeamVisibilityHash;
	FAutoVariable<int, CvPlayer> m_iStartingY;
	FAutoVariable<int, CvPlayer> m_iTotalPopulation;
	FAutoVariable<int, CvPlayer> m_iTotalLand;
	FAutoVariable<int, CvPlayer> m_iTotalLandScored;
	FAutoVariable<int, CvPlayer> m_iJONSCulturePerTurnForFree;
	FAutoVariable<int, CvPlayer> m_iJONSCulturePerTurnFromMinorCivs;
	FAutoVariable<int, CvPlayer> m_iJONSCultureCityModifier;
	FAutoVariable<int, CvPlayer> m_iJONSCulture;
	FAutoVariable<int, CvPlayer> m_iJONSCultureEverGenerated;
	FAutoVariable<int, CvPlayer> m_iCulturePerWonder;
	FAutoVariable<int, CvPlayer> m_iCultureWonderMultiplier;
	FAutoVariable<int, CvPlayer> m_iCulturePerTechResearched;
	int m_iFaith;
	int m_iFaithEverGenerated;
	int m_iCachedTotalFaithPerTurn;
	FAutoVariable<int, CvPlayer> m_iHappiness;
	FAutoVariable<int, CvPlayer> m_iUnhappiness;
	int m_iCachedExcessHappiness = 0;
	FAutoVariable<int, CvPlayer> m_iUprisingCounter;
	FAutoVariable<int, CvPlayer> m_iExtraHappinessPerLuxury;
	FAutoVariable<int, CvPlayer> m_iUnhappinessFromUnits;
	FAutoVariable<int, CvPlayer> m_iUnhappinessFromUnitsMod;
	FAutoVariable<int, CvPlayer> m_iUnhappinessMod;
	FAutoVariable<int, CvPlayer> m_iCityCountUnhappinessMod;
	FAutoVariable<int, CvPlayer> m_iLocalHappinessCapModifier;
	FAutoVariable<int, CvPlayer> m_iCorruptionUnhappinessModifier;
	FAutoVariable<int, CvPlayer> m_iOccupiedPopulationUnhappinessMod;
	FAutoVariable<int, CvPlayer> m_iCapitalUnhappinessMod;
	FAutoVariable<int, CvPlayer> m_iCityRevoltCounter;
	FAutoVariable<int, CvPlayer> m_iHappinessPerGarrisonedUnitCount;
	FAutoVariable<int, CvPlayer> m_iHappinessPerTradeRouteCount;
	int m_iHappinessPerXPopulation;
	int m_iHappinessFromLeagues;
	FAutoVariable<int, CvPlayer> m_iSpecialPolicyBuildingHappiness;  //unused
	FAutoVariable<int, CvPlayer> m_iWoundedUnitDamageMod;
	FAutoVariable<int, CvPlayer> m_iUnitUpgradeCostMod;
	FAutoVariable<int, CvPlayer> m_iAllowPuppetPurchase;
	FAutoVariable<int, CvPlayer> m_iBarbarianCombatBonus;
	FAutoVariable<int, CvPlayer> m_iAlwaysSeeBarbCampsCount;
	FAutoVariable<int, CvPlayer> m_iHappinessFromBuildings;
	FAutoVariable<int, CvPlayer> m_iHappinessPerCity;
	int m_iHappinessPerXPolicies;
	int m_iEspionageModifier;
	int m_iEspionageSpeedModifier;
	int m_iSpyStartingRank;
	int m_iSpyPoints;
	int m_iSpyPointsTotal;
	int m_iSpyPointsThresholdModifier;
	int m_iSpyPointsCreated;
	mutable int m_iSpyPointsPerTurn;
#if defined(MOD_RELIGION_CONVERSION_MODIFIERS)
	int m_iConversionModifier;
#endif
	int m_iExtraLeagueVotes;
	unsigned long long m_uiAidPointPermanentVoteMask;
	FAutoVariable<int, CvPlayer> m_iAdvancedStartPoints;
	FAutoVariable<int, CvPlayer> m_iAttackBonusTurns;
	int m_iCultureBonusTurns;
	int m_iTourismBonusTurns;
	FAutoVariable<int, CvPlayer> m_iGoldenAgeProgressMeter;
	FAutoVariable<int, CvPlayer> m_iGoldenAgeUnitCombatModifier;
	FAutoVariable<int, CvPlayer> m_iGoldenAgeMeterMod;
	FAutoVariable<int, CvPlayer> m_iNumGoldenAges;
	FAutoVariable<int, CvPlayer> m_iGoldenAgeTurns;
	FAutoVariable<int, CvPlayer> m_iNumUnitGoldenAges;
	FAutoVariable<int, CvPlayer> m_iStrikeTurns;
	FAutoVariable<int, CvPlayer> m_iGoldenAgeModifier;

	int m_iFreeGreatPeopleCreated;
	int m_iFreeGreatGeneralsCreated;
	int m_iFreeGreatAdmiralsCreated;
#if defined(MOD_GLOBAL_SEPARATE_GP_COUNTERS)
	int m_iFreeGreatMerchantsCreated;
	int m_iFreeGreatScientistsCreated;
	int m_iFreeGreatEngineersCreated;
#endif
	int m_iFreeGreatWritersCreated;
	int m_iFreeGreatArtistsCreated;
	int m_iFreeGreatMusiciansCreated;

	int m_iGreatPeopleCreated;
	int m_iGreatGeneralsCreated;
	int m_iGreatAdmiralsCreated;
#if defined(MOD_GLOBAL_SEPARATE_GP_COUNTERS)
	int m_iGreatMerchantsCreated;
	int m_iGreatScientistsCreated;
	int m_iGreatEngineersCreated;
#endif
	int m_iGreatWritersCreated;
	int m_iGreatArtistsCreated;
	int m_iGreatMusiciansCreated;
	std::tr1::unordered_map<UnitClassTypes, int> m_mUnitClassesFromFaith;
	FAutoVariable<int, CvPlayer> m_iGreatPeopleThresholdModifier;
	FAutoVariable<int, CvPlayer> m_iGreatGeneralsThresholdModifier;
	int m_iGreatAdmiralsThresholdModifier;
	int m_iAlwaysWeLoveKindDayInGoldenAge;
	int m_iNoResistance;
	int m_iTechBoostFromCityWonderBuildings;
	int m_iUpgradeAllTerritory;
	int m_iNoTechForWonder;
	int m_iNoTechForProject;
	int m_iCityCaptureHealGlobal;
	int m_iOriginalCapitalCaptureTech;
	int m_iOriginalCapitalCapturePolicy;
	int m_iOriginalCapitalCaptureGreatPerson;
	int m_iGreatGeneralCombatBonus;
	FAutoVariable<int, CvPlayer> m_iAnarchyNumTurns;
	FAutoVariable<int, CvPlayer> m_iPolicyCostModifier;
	FAutoVariable<int, CvPlayer> m_iGreatPeopleRateModifier;
	FAutoVariable<int, CvPlayer> m_iGreatPeopleRateModFromBldgs;
	FAutoVariable<int, CvPlayer> m_iGreatGeneralRateModifier;
	FAutoVariable<int, CvPlayer> m_iGreatGeneralRateModFromBldgs;
	FAutoVariable<int, CvPlayer> m_iDomesticGreatGeneralRateModifier;
	FAutoVariable<int, CvPlayer> m_iDomesticGreatGeneralRateModFromBldgs;
	int m_iGreatAdmiralRateModifier;
	int m_iGreatWriterRateModifier;
	int m_iGreatArtistRateModifier;
	int m_iGreatMusicianRateModifier;
	int m_iGreatMerchantRateModifier;
	int m_iGreatScientistRateModifier;
	int m_iGreatScientistBeakerModifier;
	int m_iGreatScientistBeakerPolicyModifier;
	int m_iInstantTourismBombWhenFirstConquerMajorCapital;
	int m_iNaturalWonderFirstFinderPolicies;
	int m_iNaturalWonderFirstFinderTech;
	int m_iNaturalWonderSubsequentFinderPolicies;
	int m_iNaturalWonderSubsequentFinderTech;
	int m_iLastVeniceBuyFoodTurn; // authoritative per-player Venice buy-food cooldown (MP-synced via broadcast)
	int m_iNumWorldWondersBuilt; // lifetime world wonders completed (SP contest quest baseline)
	int m_iNumFollowersConverted; // lifetime followers added by missionary/prophet spread
	int m_iNumCitiesCaptured; // lifetime cities captured by conquest
	int m_iNumGreatPeopleBorn; // lifetime great people born (every class, including prophets)
	int m_iProductionBeakerMod;
	int m_iGreatEngineerRateModifier;
	int m_iGreatPersonExpendGold;
	FAutoVariable<int, CvPlayer> m_iMaxGlobalBuildingProductionModifier;
	FAutoVariable<int, CvPlayer> m_iMaxTeamBuildingProductionModifier;
	FAutoVariable<int, CvPlayer> m_iMaxPlayerBuildingProductionModifier;
	FAutoVariable<int, CvPlayer> m_iFreeExperience;
	FAutoVariable<int, CvPlayer> m_iFreeExperienceFromBldgs;
	FAutoVariable<int, CvPlayer> m_iFreeExperienceFromMinors;
	FAutoVariable<int, CvPlayer> m_iFeatureProductionModifier;
	FAutoVariable<int, CvPlayer> m_iWorkerSpeedModifier;
	int m_iSharedIdeologyTourismModifier;
	int m_iRemoveOceanImpassableCombatUnit;
	int m_iRemoveOceanImpassableCivilian;
#if defined(MOD_POLICY_NEW_EFFECT_FOR_SP)
	int m_iDifferentIdeologyTourismModifier;
	int m_iHappinessPerPolicy;
	int m_iWaterBuildSpeedModifier;
	std::vector<int> m_vSettlerProductionEraModifier;
	std::vector<int> m_vBuildSpeedModifier;
#endif
	int m_iNullifyInfluenceModifier;
	int m_iNumTradeRouteBonus;
	FAutoVariable<std::vector<int>, CvPlayer> m_viTradeRouteDomainExtraRange;
#if defined(MOD_BUILDING_NEW_EFFECT_FOR_SP)
	int m_iCityDefenseModifierGlobal;
	int m_iLandmarksTourismPercentGlobal;
	int m_iGreatWorksTourismModifierGlobal;
	int m_iTradeRouteSeaGoldBonusGlobal;
	int m_iTradeRouteLandGoldBonusGlobal;
	std::vector<int> m_vCityStateTradeRouteYieldModifierGlobal;
#endif
	FAutoVariable<int, CvPlayer> m_iImprovementCostModifier;
	FAutoVariable<int, CvPlayer> m_iImprovementUpgradeRateModifier;
	FAutoVariable<int, CvPlayer> m_iSpecialistProductionModifier;
	FAutoVariable<int, CvPlayer> m_iMilitaryProductionModifier;
	FAutoVariable<int, CvPlayer> m_iSpaceProductionModifier;
	FAutoVariable<int, CvPlayer> m_iCityDefenseModifier;
	FAutoVariable<int, CvPlayer> m_iUnitFortificationModifier;
	FAutoVariable<int, CvPlayer> m_iUnitBaseHealModifier;
	FAutoVariable<int, CvPlayer> m_iWonderProductionModifier;
#if defined(MOD_SP_UNIQUE_CITYSTATE)
	FAutoVariable<int, CvPlayer> m_iTotalGoldDonated;
	std::vector<int> m_paiGoldDonatedToMinor;
	std::vector<int> m_paiBornGreatPersonCount;
#endif
	FAutoVariable<int, CvPlayer> m_iSettlerProductionModifier;
	FAutoVariable<int, CvPlayer> m_iCapitalSettlerProductionModifier;
	FAutoVariable<int, CvPlayer> m_iUnitProductionMaintenanceMod;
	FAutoVariable<int, CvPlayer> m_iPolicyCostBuildingModifier;
	FAutoVariable<int, CvPlayer> m_iPolicyCostMinorCivModifier;
	int m_iInfluenceSpreadModifier;
	int m_iExtraVotesPerDiplomat;
	FAutoVariable<int, CvPlayer> m_iNumNukeUnits;
	FAutoVariable<int, CvPlayer> m_iNumOutsideUnits;
	FAutoVariable<int, CvPlayer> m_iBaseFreeUnits;
	FAutoVariable<int, CvPlayer> m_iBaseFreeMilitaryUnits;
	FAutoVariable<int, CvPlayer> m_iFreeUnitsPopulationPercent;
	FAutoVariable<int, CvPlayer> m_iFreeMilitaryUnitsPopulationPercent;
	FAutoVariable<int, CvPlayer> m_iGoldPerUnit;
	FAutoVariable<int, CvPlayer> m_iGoldPerMilitaryUnit;
	FAutoVariable<int, CvPlayer> m_iRouteGoldMaintenanceMod;
	FAutoVariable<int, CvPlayer> m_iBuildingGoldMaintenanceMod;
	FAutoVariable<int, CvPlayer> m_iUnitGoldMaintenanceMod;
	FAutoVariable<int, CvPlayer> m_iUnitSupplyMod;
	FAutoVariable<int, CvPlayer> m_iExtraUnitCost;
	FAutoVariable<int, CvPlayer> m_iNumMilitaryUnits;
	FAutoVariable<int, CvPlayer> m_iHappyPerMilitaryUnit;
	FAutoVariable<int, CvPlayer> m_iHappinessToCulture;
	FAutoVariable<int, CvPlayer> m_iHappinessToScience;
	FAutoVariable<int, CvPlayer> m_iHalfSpecialistUnhappinessCount;
	FAutoVariable<int, CvPlayer> m_iHalfSpecialistFoodCount;
	FAutoVariable<int, CvPlayer> m_iMilitaryFoodProductionCount;
	int m_iGoldenAgeCultureBonusDisabledCount;
	int m_iSecondReligionPantheonCount;
	int m_iEnablesSSPartHurryCount;
	int m_iEnablesSSPartPurchaseCount;
	FAutoVariable<int, CvPlayer> m_iConscriptCount;
	FAutoVariable<int, CvPlayer> m_iMaxConscript;
	FAutoVariable<int, CvPlayer> m_iHighestUnitLevel;
	FAutoVariable<int, CvPlayer> m_iOverflowResearch;
	FAutoVariable<int, CvPlayer> m_iExpModifier;
	FAutoVariable<int, CvPlayer> m_iExpInBorderModifier;
	FAutoVariable<int, CvPlayer> m_iLevelExperienceModifier;
	FAutoVariable<int, CvPlayer> m_iMinorQuestFriendshipMod;
	FAutoVariable<int, CvPlayer> m_iMinorGoldFriendshipMod;
	FAutoVariable<int, CvPlayer> m_iMinorFriendshipMinimum;
	FAutoVariable<int, CvPlayer> m_iMinorFriendshipDecayMod;
	FAutoVariable<int, CvPlayer> m_iMinorScienceAlliesCount;
	FAutoVariable<int, CvPlayer> m_iMinorResourceBonusCount;
	int m_iAbleToAnnexCityStatesCount;
	FAutoVariable<int, CvPlayer> m_iFreeSpecialist;
	FAutoVariable<int, CvPlayer> m_iCultureBombTimer;
	FAutoVariable<int, CvPlayer> m_iConversionTimer;
	FAutoVariable<int, CvPlayer> m_iCapitalCityID;
	FAutoVariable<int, CvPlayer> m_iCitiesLost;
	FAutoVariable<int, CvPlayer> m_iMilitaryMight;
	FAutoVariable<int, CvPlayer> m_iEconomicMight;
	FAutoVariable<int, CvPlayer> m_iTurnMightRecomputed;
	FAutoVariable<int, CvPlayer> m_iNewCityExtraPopulation;
	FAutoVariable<int, CvPlayer> m_iFreeFoodBox;
	FAutoVariable<int, CvPlayer> m_iScenarioScore1;
	FAutoVariable<int, CvPlayer> m_iScenarioScore2;
	FAutoVariable<int, CvPlayer> m_iScenarioScore3;
	FAutoVariable<int, CvPlayer> m_iScenarioScore4;
	FAutoVariable<int, CvPlayer> m_iScoreFromFutureTech;
	FAutoVariable<int, CvPlayer> m_iCombatExperience;

	int m_iCSAllies;
	int m_iCSFriends;

	std::vector<int> m_piNumBuildings;

	int m_iLifetimeCombatExperience;
	int m_iNavalCombatExperience;
#if defined(MOD_UNITS_XP_TIMES_100)
	int m_iCombatExperienceTimes100;
	int m_iLifetimeCombatExperienceTimes100;
	int m_iNavalCombatExperienceTimes100;
#endif
	int m_iBorderObstacleCount;
	int m_iForbiddenForeignSpyGlobalCount;
	FAutoVariable<int, CvPlayer> m_iPopRushHurryCount;
	FAutoVariable<int, CvPlayer> m_iTotalImprovementsBuilt;
	FAutoVariable<int, CvPlayer> m_iNextOperationID;
	FAutoVariable<int, CvPlayer> m_iCostNextPolicy;
	FAutoVariable<int, CvPlayer> m_iNumBuilders;
	FAutoVariable<int, CvPlayer> m_iMaxNumBuilders;
	FAutoVariable<int, CvPlayer> m_iCityStrengthMod;
	FAutoVariable<int, CvPlayer> m_iCityGrowthMod;
	FAutoVariable<int, CvPlayer> m_iCapitalGrowthMod;
	FAutoVariable<int, CvPlayer> m_iNumPlotsBought;
	FAutoVariable<int, CvPlayer> m_iPlotGoldCostMod;

#if defined(MOD_ROG_CORE)
	int m_iGlobalCityStrengthMod;
	int m_iGlobalRangedStrikeModifier;
	int m_iResearchTotalCostModifier;
	int m_iResearchTotalCostModifierGoldenAge;
	int m_iImmigrationRegressandModifier;
	int m_iLiberatedInfluence;
#if defined(MOD_SP_UNIQUE_CITYSTATE)
	int m_iExtraDiplomaticPrestige;
	int m_iCityStateAllyCount;
	int m_iMinorCivAlliesThresholdModifier;
	// Rome trait (GainConqueredCityStateUA): indexed by city-state player id, true once we have
	// conquered that city-state's ORIGINAL capital. Permanent - survives later city loss, the
	// city-state's death and any later alliance. Rebuilt into UA effects each turn.
	bool m_abConqueredCityStateUA[MAX_CIV_PLAYERS];
	// Buyout record: indexed by city-state player id, true once that city-state has been bought out -
	// either by a unit carrying GainAlly/FriendCityStateUAOnBuy (Venice) or by the Austria UA trait
	// GainAnnexedCityStateUA (CvMinorCivAI::DoBuyout). Permanent - the city-state is gone for good,
	// so these effects can never be provided by diplomacy afterwards.
	bool m_abBoughtCityStateAllyUA[MAX_CIV_PLAYERS];
	bool m_abBoughtCityStateFriendUA[MAX_CIV_PLAYERS];
#endif
#if defined(MOD_SP_CITYSTATE_BASIC)
	int m_aiCSAllyCountByTrait[NUM_MINOR_CIV_TRAIT_TYPES]; // City-state ally count by trait type, refreshed each turn in RefreshCSAlliesFriends
#endif
	FAutoVariable<std::vector<int>, CvPlayer> m_vecPermanentAllies;
	int m_iExtraUnitPlayerInstances;
	int m_iConquestCasualtiesModifier;
	int m_iWaterTileDamageGlobal;
	int m_iWaterTileMovementReduceGlobal;
	int m_iWaterTileTurnDamageGlobal;
	int m_iLandTileDamageGlobal;
	int m_iLandTileMovementReduceGlobal;
	int m_iLandTileTurnDamageGlobal;
#endif

#if defined(MOD_GLOBAL_SUZERAIN)
	// Vassal suzerain relationship
	PlayerTypes m_eOverlord;
	std::vector<int> m_vecVassals;
	// Loyalty and rank per vassal, indexed by vassal player id
	FAutoVariable<std::vector<int>, CvPlayer> m_aiVassalLoyalty;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiVassalRank;
	// Turn of the last promotion per vassal (0 = never promoted)
	FAutoVariable<std::vector<int>, CvPlayer> m_aiVassalRankTurn;
	// Gifts given this turn, used for the diminishing return
	FAutoVariable<std::vector<int>, CvPlayer> m_aiVassalGiftCount;
	// 1 while the current war on a vassal has already been answered
	FAutoVariable<std::vector<int>, CvPlayer> m_aiVassalProtectHandled;
	// Vassal memorials, flat array of SUZERAIN_MEMORIAL_STRIDE ints per entry
	FAutoVariable<std::vector<int>, CvPlayer> m_aiVassalMemorials;
	// Court policy: 0 none, 1 military, 2 science, 3 culture, 4 economy
	FAutoVariable<int, CvPlayer> m_iVassalCourtPolicy;
	FAutoVariable<int, CvPlayer> m_iCourtPolicyRewardTurn;
	FAutoVariable<int, CvPlayer> m_iPrayerSubmissionTurn;
	FAutoVariable<int, CvPlayer> m_iPrayerSubmissions;
	FAutoVariable<int, CvPlayer> m_iPendingInviteFrom;
	FAutoVariable<int, CvPlayer> m_iPendingInviteTurn;
	// Call to arms from the overlord: who ordered it, whom to attack, deadline
	FAutoVariable<int, CvPlayer> m_iPendingWarOrderFrom;
	FAutoVariable<int, CvPlayer> m_iPendingWarOrderTarget;
	FAutoVariable<int, CvPlayer> m_iPendingWarOrderTurn;
	// Decrees waiting for this vassal's answer. Stride 4 per decree:
	// type (1 title, 2 inspection, 3 summon, 4 questioning, 5 fief),
	// target (city ID for fief, title index for a title), deadline turn,
	// and sender. Several decrees may be pending at once.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiPendingDecrees;
	// Title index granted to each vassal (0 = none, 1..N = named title)
	FAutoVariable<std::vector<int>, CvPlayer> m_aiVassalTitle;
	// Turns of full tribute relief remaining per vassal (0 = none)
	FAutoVariable<std::vector<int>, CvPlayer> m_aiTributeRelief;
	// Concubines in the overlord's palace. Stride 4: template ID, source
	// vassal, favour count, turn of the last favour.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiConcubines;
	// Index of the empress in m_aiConcubines (-1 = none)
	FAutoVariable<std::vector<int>, CvPlayer> m_aiConcubineFavor;
	FAutoVariable<int, CvPlayer> m_iEmpress;
	// How each concubine entered the palace, same order as favour:
	// 0 = offered by a vassal (she has a patron), 1 = taken, 2 = peace tribute.
	// Only kind 0 has a homeland that can patronise her.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiConcubineKind;
	// Turn on which the once-per-turn loyalty bonus was last granted
	FAutoVariable<int, CvPlayer> m_iFavourBonusTurn;
	// Loan due turn and amount owed per vassal
	FAutoVariable<std::vector<int>, CvPlayer> m_aiLoanDueTurn;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiLoanAmount;
	// Broken-obligation record: count and the turn of the last breach
	FAutoVariable<std::vector<int>, CvPlayer> m_aiVassalBreachCount;
	// Punish right expiry turn per vassal (serialized)
	std::vector<int> m_aiVassalPunishRight;
	// Revolt preparation: the turn an already-rebellious vassal actually rises
	std::vector<int> m_aiVassalRevoltPrep;
	// Public works order per vassal, stride 2: building ID and due turn
	std::vector<int> m_aiWorksOrder;
	// Palace officials: 7 posts, stride 5 (name index, ability, character,
	// leaning, satisfaction). An empty post has name index 0.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiOfficials;
	// Candidate pool, stride 4 (name index, ability, character, leaning)
	FAutoVariable<std::vector<int>, CvPlayer> m_aiOfficialCandidates;
	// Pending advice: post index and the turn it was raised
	FAutoVariable<int, CvPlayer> m_iOfficialAdvicePost;
	FAutoVariable<int, CvPlayer> m_iOfficialAdviceTurn;
	// Exam cohort: pool index of the first candidate from the last exam.
	FAutoVariable<int, CvPlayer> m_iOfficialExamStart;
	FAutoVariable<int, CvPlayer> m_iOfficialExamTurn;
	// Province data: stride 13 = name index, then three officials x
	// (name, ability, character, leaning).
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProvinces;
	// Province index per city ID (-1 = unassigned).
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProvinceCity;
	// Gold held by each province for local development.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProvinceTreasury;
	// Autonomy level per province: 0 direct rule, 1 review, 2 full autonomy.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProvinceAutonomy;
	// Memorial delegation per post: 0 direct, 1 delegated. Index 0 is the chancellor.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiOfficialAutonomy;
	// Wartime flag per province (1 = near an active front).
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProvinceWar;
	// Border flag per province (1 = frontier province, larger standing garrison).
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProvinceBorder;
	// Recent province report entries.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProvinceReport;
	// Compiled province chronicle: stride CHRONICLE_STRIDE ints per entry.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProvinceChronicle;
	// Turn of the last backstab warning (cooldown).
	FAutoVariable<int, CvPlayer> m_iLastBackstabWarnTurn;
	// Production queue per province: stride is one count + slots * (type, target, count).
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProvinceQueue;
	// Military mission per province: type, x, y, deadline, state, flags, spare, spare.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProvinceMission;
	// Full-game chronicle: stride 5 (turn, type, subject, object, value).
	// Append-only and never trimmed; the UI pages through it from turn 0.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiChronicle;
	// Empire snapshot: stride 8 (turn, vassals, rank sum, concubines,
	// officials, mandate, dao points, cities), one row per turn.
	FAutoVariable<std::vector<int>, CvPlayer> m_aiEmpireSnapshot;
	// Global unhappiness percentage currently applied by justices.
	FAutoVariable<int, CvPlayer> m_iProvinceUnhappinessMod;
	// National mobilisation: 1 = every province builds as if at war until
	// the player stands the realm down.
	FAutoVariable<int, CvPlayer> m_iProvinceMobilization;
	// National strategy (0=balanced, 1=military, 2=economic, 3=cultural, 4=scientific)
	FAutoVariable<int, CvPlayer> m_iNationalStrategy;
	// Wars already counted as breaches (derived, rebuilt each turn; not serialized)
	std::vector<int> m_aiVassalWarSeen;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiVassalBreachTurn;
	// Mandate of Heaven, 0..TIANDAO_MANDATE_MAX
	FAutoVariable<int, CvPlayer> m_iMandate;
	// Dao points and their temporary grace state
	int m_iDaoPoints;
	int m_iDaoPerks;
	int m_iDaoUCPicks;
	// Era of the last Fengshan, -1 when never used
	FAutoVariable<int, CvPlayer> m_iFengshanEra;
	// Last era recorded in the chronicle (only advances)
	FAutoVariable<int, CvPlayer> m_iChronicleEra;
	// Temporary mandate blessing: per-city yields and the turn it expires
	FAutoVariable<int, CvPlayer> m_iBlessingFood;
	FAutoVariable<int, CvPlayer> m_iBlessingProduction;
	FAutoVariable<int, CvPlayer> m_iBlessingCulture;
	FAutoVariable<int, CvPlayer> m_iBlessingEndTurn;
	// Mandate punishment applied to this player
	FAutoVariable<int, CvPlayer> m_iPunishEndTurn;
	FAutoVariable<int, CvPlayer> m_iPunishBy;
	FAutoVariable<int, CvPlayer> m_iPunishUnhappiness;
	FAutoVariable<int, CvPlayer> m_iPunishFood;
	FAutoVariable<int, CvPlayer> m_iPunishProduction;
	// Era-scoped wonder reward pool and the era it was filled for
	FAutoVariable<std::vector<int>, CvPlayer> m_aiWonderPool;
	FAutoVariable<int, CvPlayer> m_iWonderPoolEra;
	// A vassal's pending wonder request, and the overlord's approvals per vassal
	FAutoVariable<int, CvPlayer> m_iWonderRequest;
	// Wonder request condition set by the overlord and stored on the vassal.
	// 0 = none, 1 = gold, 2 = science, 3 = culture, 4 = faith, 5 = declare war.
	int m_iWonderConditionType;
	int m_iWonderConditionValue;
	int m_iWonderConditionTarget;
	int m_iWonderConditionDeadline;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiVassalWonderApproval;
	// Resources this overlord (with its vassals) monopolizes
	FAutoVariable<std::vector<int>, CvPlayer> m_aiMonopolyResources;
	// Cached monopoly bonuses, recomputed each turn
	FAutoVariable<std::vector<int>, CvPlayer> m_aiMonopolyYieldBonuses;
	FAutoVariable<int, CvPlayer> m_iMonopolyHappiness;
	// Resources an overlord has embargoed against this player
	FAutoVariable<std::vector<int>, CvPlayer> m_aiEmbargoedResources;
	FAutoVariable<int, CvPlayer> m_iEmbargoEndTurn;
	FAutoVariable<int, CvPlayer> m_iEmbargoBy;
	// UC caches from vassals
	std::tr1::unordered_set<UnitTypes> m_sUUFromVassals;
	std::tr1::unordered_set<BuildingTypes> m_sUBFromVassals;
	std::tr1::unordered_set<ImprovementTypes> m_sUIFromVassals;
	// Per-turn tax caches from vassals
	std::tr1::array<unsigned long long, MAX_MAJOR_CIVS> m_aScienceTimes100FromVassals;
	std::tr1::array<int, MAX_MAJOR_CIVS> m_aCultureFromVassals;
	std::tr1::array<int, MAX_MAJOR_CIVS> m_aFaithFromVassals;
	std::tr1::array<int, MAX_MAJOR_CIVS> m_aGoldFromVassals;

	// Prayer state. The overlord keeps the queue; the vassal keeps its temporary grace.
	std::vector<TiandaoPrayerRequest> m_vPrayerRequests;
	std::vector<int> m_aiPrayerDenyStreak;
	std::vector<int> m_aiTruceUntil;
	std::vector<int> m_aiPeaceRejects;
	std::vector<int> m_aiPressureOnCiv;

	// Court gift log (derived, rebuilt each court turn; not serialized)
	std::vector<int> m_aiCourtGiftLog;
	// Minister default verdict per memorial type: 0 = reject, 1 = approve
	std::vector<int> m_aiMemorialDefault;
	std::vector<int> m_aiPrayerBlessing;
	int m_iPrayerBlessingEndTurn;
	int m_iPrayerThresholdTurns;
	int m_iPrayerResearchCostModifier;
	int m_iPrayerPolicyCostModifier;
	int m_iPrayerHappinessEndTurn;
	int m_iPrayerCorruptionTurns;
	int m_iPrayerFreeTechs;
	// Per-turn tax paid to our overlord (vassal side)
	unsigned long long m_iScienceTimes100ToOverlord;
	int m_iCultureToOverlord;
	int m_iFaithToOverlord;
	int m_iGoldToOverlord;
	// Vassal deal tax (gold received by our vassals from their own trades)
	int m_iGoldFromVassalDeals;        // this-turn lump-sum deal tax, reset each turn (not serialized)
	int m_iGoldPerTurnFromVassalDeals; // current total per-turn deal tax (serialized)
#endif

#if defined(MOD_TRAITS_CITY_WORKING) || defined(MOD_BUILDINGS_CITY_WORKING) || defined(MOD_POLICIES_CITY_WORKING) || defined(MOD_TECHS_CITY_WORKING)
	int m_iCityWorkingChange;
#endif
#if defined(MOD_TRAITS_CITY_AUTOMATON_WORKERS) || defined(MOD_BUILDINGS_CITY_AUTOMATON_WORKERS) || defined(MOD_POLICIES_CITY_AUTOMATON_WORKERS) || defined(MOD_TECHS_CITY_AUTOMATON_WORKERS)
	int m_iCityAutomatonWorkersChange;
#endif
	FAutoVariable<int, CvPlayer> m_iPlotCultureCostModifier;
	int m_iPlotCultureExponentModifier;
	int m_iNumCitiesPolicyCostDiscount;
	int m_iGarrisonedCityRangeStrikeModifier;
	int m_iGarrisonFreeMaintenanceCount;
	int m_iNumCitiesFreeCultureBuilding;
	int m_iNumCitiesFreeFoodBuilding;
	FAutoVariable<int, CvPlayer> m_iUnitPurchaseCostModifier;
	FAutoVariable<int, CvPlayer> m_iAllFeatureProduction;
	FAutoVariable<int, CvPlayer> m_iCityDistanceHighwaterMark; // this is used to determine camera zoom
	FAutoVariable<int, CvPlayer> m_iOriginalCapitalX;
	FAutoVariable<int, CvPlayer> m_iOriginalCapitalY;
	FAutoVariable<int, CvPlayer> m_iNumWonders;
	FAutoVariable<int, CvPlayer> m_iNumPolicies;
	FAutoVariable<int, CvPlayer> m_iNumGreatPeople;
	FAutoVariable<int, CvPlayer> m_iCityConnectionHappiness;
	FAutoVariable<int, CvPlayer> m_iHolyCityID;
	FAutoVariable<int, CvPlayer> m_iTurnsSinceSettledLastCity;
	FAutoVariable<int, CvPlayer> m_iNumNaturalWondersDiscoveredInArea;
	FAutoVariable<int, CvPlayer> m_iStrategicResourceMod;
	FAutoVariable<int, CvPlayer> m_iSpecialistCultureChange;
	FAutoVariable<int, CvPlayer> m_iGreatPeopleSpawnCounter;
	UnitTypes m_eNextGreatPersonChoice; // Economic Aid point spending: preselected next gifted Great Person (NO_UNIT = random)

	FAutoVariable<int, CvPlayer> m_iFreeTechCount;
	int m_iMedianTechPercentage;
	FAutoVariable<int, CvPlayer> m_iNumFreePolicies;
	FAutoVariable<int, CvPlayer> m_iNumFreePoliciesEver; 



	int m_iNumFreeTenets;
    int m_iMaxEffectiveCities;

	int m_iLastSliceMoved;
	int m_iNoProgressCount;  // Tracks consecutive AI slices where no unit moved (for stuck-unit detection)

	FAutoVariable<uint, CvPlayer> m_uiStartTime;  // XXX save these?

	FAutoVariable<bool, CvPlayer> m_bHasBetrayedMinorCiv;
	FAutoVariable<bool, CvPlayer> m_bAlive;
	FAutoVariable<bool, CvPlayer> m_bEverAlive;
	bool m_bBeingResurrected;
	FAutoVariable<bool, CvPlayer> m_bTurnActive;
	FAutoVariable<bool, CvPlayer> m_bAutoMoves;					// Signal that we can process the auto moves when ready.
	bool						  m_bProcessedAutoMoves;		// Signal that we have processed the auto moves
	FAutoVariable<bool, CvPlayer> m_bEndTurn;					// Signal that the player has completed their turn.  The turn will still be active until the auto-moves have been processed.
	bool						  m_bDynamicTurnsSimultMode;
	FAutoVariable<bool, CvPlayer> m_bPbemNewTurn;
	FAutoVariable<bool, CvPlayer> m_bExtendedGame;
	FAutoVariable<bool, CvPlayer> m_bFoundedFirstCity;
	int m_iNumCitiesFounded;
	FAutoVariable<bool, CvPlayer> m_bStrike;
	FAutoVariable<bool, CvPlayer> m_bCramped;
	FAutoVariable<bool, CvPlayer> m_bLostCapital;
	PlayerTypes m_eConqueror;
	FAutoVariable<bool, CvPlayer> m_bHasAdoptedStateReligion;
	FAutoVariable<bool, CvPlayer> m_bAlliesGreatPersonBiasApplied;

	FAutoVariable<std::vector<int>, CvPlayer> m_aiCityYieldChange;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiCoastalCityYieldChange;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiCapitalYieldChange;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiCapitalYieldPerPopChange;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiYieldPerPopChange;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiSeaPlotYield;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiRiverPlotYield;

	FAutoVariable<std::vector<int>, CvPlayer> m_aiYieldFromProcessModifierGlobal;

	FAutoVariable<std::vector<int>, CvPlayer> m_aiCityLoveKingDayYieldMod;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiYieldRateModifier;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiCapitalYieldRateModifier;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiExtraYieldThreshold;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiSpecialistExtraYield;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiProximityToPlayer;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiResearchAgreementCounter;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiIncomingUnitTypes;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiIncomingUnitCountdowns;
	FAutoVariable<std::vector<int>, CvPlayer> m_aiMinorFriendshipAnchors; // DEPRECATED
	std::vector<int> m_aiSiphonLuxuryCount;
	std::vector<int> m_aiGreatWorkYieldChange;

	std::vector<int> m_aiGoldenAgeYieldRateModifier;

	int m_iMoveAfterCreated;

#if defined(MOD_ROG_CORE)
	std::vector<int> m_aiWorldWonderCityYieldRateModifier;

	std::vector<int> m_aiDomainFreeExperiencePerGreatWorkGlobal;
	std::vector<int> m_aiDomainFreeExperiencesPerTurnGlobal;
	std::vector<int> m_aiDomainEnemyCombatModifierGlobal;
	std::vector<int> m_aiDomainFriendsCombatModifierGlobal;

	std::map<int, int> m_piDomainFreeExperience;
	std::tr1::unordered_map<int, int> m_piUnitTypePrmoteHealGlobal;
#endif
	std::tr1::unordered_map<int, int> m_mapEraUnitClassMaxInstances;

	FAutoVariable<std::vector<int>, CvPlayer> m_aiPolicyModifiers;

	std::vector<int> m_aiYieldFromNonSpecialistCitizens;
	std::vector<int> m_piYieldChangesPerReligion;
	std::vector<int> m_paiUnitClassProductionModifiers;

	std::vector<int> m_aiYieldModifierFromActiveSpies;
	std::vector<int> m_aiYieldModifierPerArtifacts;
	std::vector<int> m_aiGreatPersonOutputModifierPerGWs;

	std::vector<FeatureTypes> m_ownedNaturalWonders;

	typedef std::pair<uint, int> PlayerOptionEntry;
	typedef std::vector< PlayerOptionEntry > PlayerOptionsVector;
	FAutoVariable<PlayerOptionsVector, CvPlayer> m_aOptions;

	FAutoVariable<CvString, CvPlayer> m_strReligionKey;
	FAutoVariable<CvString, CvPlayer> m_strScriptData;

	CvString m_strEmbarkedGraphicOverride;

	FAutoVariable<std::vector<int>, CvPlayer> m_paiNumResourceUsed;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiNumResourceTotal;
	std::vector<int> m_paiNumResourceAvailableCache;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiResourceGiftedToMinors;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiResourceExport;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiResourceImport;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiResourceFromMinors;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiResourcesSiphoned;
#ifdef MOD_SPECIALIST_RESOURCES
	std::vector<int> m_paiResourcesFromSpecialists;
#endif
	std::vector<int> m_paiNumResourceTotalCache;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiImprovementCount;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiFreeBuildingCount;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiFreePromotionCount;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiUnitCombatProductionModifiers;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiUnitCombatFreeExperiences;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiUnitClassCount;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiUnitClassMaking;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiBuildingClassCount;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiBuildingClassMaking;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiProjectMaking;
	std::vector<int> m_paiImprovementHappinessFromPolicies;
	std::vector<int> m_aiGreatPersonPointsFromPolicies;
	std::vector<int> m_aiYieldPerGlobalPop;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiHurryCount;
	FAutoVariable<std::vector<int>, CvPlayer> m_paiHurryModifier;

	FAutoVariable<std::vector<bool>, CvPlayer> m_pabLoyalMember;

	FAutoVariable<std::vector<bool>, CvPlayer> m_pabGetsScienceFromPlayer;

	FAutoVariable< std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > >, CvPlayer> m_ppaaiSpecialistExtraYield;
	FAutoVariable< std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > >, CvPlayer> m_ppiYieldFromYieldGlobal;
#if defined(MOD_API_UNIFIED_YIELDS) && defined(MOD_API_PLOT_YIELDS)
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiPlotYieldChange;
#endif

#if defined(MOD_ROG_CORE)
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiImprovementYieldChange;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiSpecialistYieldModifierGlobal;
	std::vector<int> m_aiYieldFromPillageGlobal;
	std::vector<int> m_aiYieldFromPillage;
#endif

#if defined(MOD_API_UNIFIED_YIELDS)
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiFeatureYieldChange;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiResourceYieldChange;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiTerrainYieldChange;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiTradeRouteYieldChange;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiSpecialistYieldChange;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiGreatPersonExpendedYield;
	std::vector<int> m_piGoldenAgeGreatPersonRateModifier;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiUnimprovedFeatureYieldChange;
	std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > > m_ppiCityYieldFromUnimprovedFeature;
	std::vector<int> m_piYieldFromKills;
	std::vector<int> m_piYieldFromBarbarianKills;
	std::vector<int> m_piYieldChangeTradeRoute;
	std::vector<int> m_piYieldChangesNaturalWonder;
	std::vector<int> m_piYieldChangeWorldWonder;
	FAutoVariable< std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > >, CvPlayer> m_ppiBuildingClassYieldChange;
#endif
	FAutoVariable< std::vector< Firaxis::Array<int, NUM_YIELD_TYPES > >, CvPlayer> m_ppaaiImprovementYieldChange;

#ifdef MOD_API_TRADE_ROUTE_YIELD_RATE
	Firaxis::Array<int, YieldTypes::NUM_YIELD_TYPES> m_piMinorsTradeRouteYieldRate;
	Firaxis::Array<int, YieldTypes::NUM_YIELD_TYPES> m_piInternalTradeRouteDestYieldRate;
#endif

#ifdef MOD_GLOBAL_WAR_CASUALTIES
	int m_iWarCasualtiesModifier = 0;
#endif

#ifdef MOD_POLICIY_PUBLIC_OPTION
	int m_iIdeologyPressureModifier = 0;
	int m_iIdeologyUnhappinessModifier = 0;
#endif

	std::vector<PolicyYieldInfo> m_vCityWithWorldWonderYieldModifier;
	std::vector<PolicyYieldInfo> m_vTradeRouteCityYieldModifier;
	std::vector<PolicyYieldInfo> m_vCityNumberCityYieldModifier;
	std::vector<PolicyYieldInfo> m_vHappinessYieldModifier;
	std::vector<PolicyYieldInfo> m_vYieldPercentPerCityFollowingReligion;

	std::vector<PolicyResourceInfo> m_vCityResourcesFromPolicy;
	int m_iGlobalHappinessFromFaithPercent = 0;
	// Derived sum of Policy.LocalHappinessFromFaithPercent, recomputed on the first query after
	// processPolicies() runs. Not serialised: an unset cache just costs one policy scan.
	mutable int m_iLocalHappinessFromFaithPercentCache = 0;
	mutable bool m_bLocalHappinessFromFaithPercentValid = false;
	// Derived per-policy aid-point sums (cost discount per action, quest and contest rewards).
	// Not serialised; rebuilt on the first query after processPolicies() runs.
	mutable int m_aiAidPointCostModifierCache[NUM_AID_POINT_ACTION_TYPES];
	mutable int m_iAidPointQuestRewardCache = 0;
	mutable int m_iAidPointContestRewardCache = 0;
	mutable bool m_bAidPointPolicyCacheValid = false;
	void BuildAidPointPolicyCache() const;
	int m_iHappinessInWLTKDCities = 0;

	// Obsolete: only used to read old saves
	FAutoVariable< std::vector< Firaxis::Array< int, NUM_YIELD_TYPES > >, CvPlayer> m_ppaaiBuildingClassYieldMod;

	CvUnitCycler	m_UnitCycle;	

	// slewis's tutorial variables!
	FAutoVariable<bool, CvPlayer> m_bEverPoppedGoody;
	FAutoVariable<bool, CvPlayer> m_bEverTrainedBuilder;
	// end slewis's tutorial variables

	// Player-level open borders, indexed by the player we allow into our territory.
	Firaxis::Array< bool, REALLY_MAX_PLAYERS > m_abPlayerOpenBorders;
	// True after a save written by this code path is loaded; used to distinguish new saves from
	// old saves (which only carry legacy team-level open borders).
	bool m_bPlayerOBsValid;

	EndTurnBlockingTypes  m_eEndTurnBlockingType;
	int  m_iEndTurnBlockingNotificationIndex;

	CLinkList<TechTypes> m_researchQueue;

	CLinkList<CvString> m_cityNames;

	FFreeListTrashArray<CvCityAI> m_cities;

	FFreeListTrashArray<CvUnit> m_units;

	FFreeListTrashArray<CvArmyAI> m_armyAIs;

	std::map<int, CvAIOperation*> m_AIOperations;
	std::map<int, CvAIOperation*>::iterator m_CurrentOperation;

	std::vector< std::pair<int, PlayerVoteTypes> > m_aVote;
	std::vector< std::pair<UnitClassTypes, int> > m_aUnitExtraCosts;

	std::vector<CvString> m_ReplayDataSets;
	std::vector< TurnData > m_ReplayDataSetValues;

	void doResearch();
	void doWarnings();

	// Danger plots!
	CvDangerPlots* m_pDangerPlots;

	// Policies
	CvPlayerPolicies* m_pPlayerPolicies;
	void processPolicies(PolicyTypes ePolicy, int iChange);

	// AI Strategies
	CvEconomicAI* m_pEconomicAI;
	CvMilitaryAI* m_pMilitaryAI;
	CvCitySpecializationAI* m_pCitySpecializationAI;
	CvWonderProductionAI* m_pWonderProductionAI;

	// AI Grand Strategies
	CvGrandStrategyAI* m_pGrandStrategyAI;

	// Diplomacy AI
	CvDiplomacyAI* m_pDiplomacyAI;

	// Religion AI
	CvPlayerReligions* m_pReligions;
	CvReligionAI* m_pReligionAI;

	// AI Tactics
	CvTacticalAI* m_pTacticalAI;
	CvHomelandAI* m_pHomelandAI;

	// National Military Dispatcher (Tiandao Province System)
	CvNationalMilitaryDispatcher* m_pNationalMilitaryDispatcher;

	// Province Production AI (Tiandao Province System)
	CvProvinceProductionAI* m_pProvinceProductionAI;

	// Central Treasury (Tiandao Province System)
	CvCentralTreasury* m_pCentralTreasury;

	// Province Chronicle (Tiandao Province System)
	CvProvinceChronicle* m_pProvinceChronicle;

	// Techs
	CvPlayerTechs* m_pPlayerTechs;

	// Flavor Manager
	CvFlavorManager* m_pFlavorManager;

	// Minor Civ AI
	CvMinorCivAI* m_pMinorCivAI;

	// Deal AI
	CvDealAI* m_pDealAI;

	// Builder Tasking AI
	CvBuilderTaskingAI* m_pBuilderTaskingAI;

	// City Connections
	CvCityConnections* m_pCityConnections;

	// Espionage
	CvPlayerEspionage* m_pEspionage;
	CvEspionageAI* m_pEspionageAI;

	// Trade
	CvPlayerTrade* m_pTrade;
	CvTradeAI* m_pTradeAI;

	// League AI
	CvLeagueAI* m_pLeagueAI;

	// Culture
	CvPlayerCulture* m_pCulture;

	CvNotifications* m_pNotifications;
#if defined(MOD_API_PLAYER_LOGS)
	CvEventLog* m_pDiplomacyLog;
	CvEventLog* m_pMilitaryLog;
#endif
	CvDiplomacyRequests* m_pDiplomacyRequests;

	CvPlotsVector m_aiPlots;

	// Treasury
	CvTreasury* m_pTreasury;

	CvPlayerTraits* m_pTraits;
#if defined(MOD_SP_UNIQUE_CITYSTATE)
	CvPlayerCityStateUA* m_pCityStateUA;
	int m_iCityStateUASpyKillProgress;
	int m_iCachedHolyCityCount; // Jerusalem CS UA: cached holy-city count, refreshed once per turn in doTurn(); -1 = not computed yet
	int m_iCachedPapalRecognitionFollowerCount; // Vatican CS UA: cached follower-civ count, refreshed once per turn in doTurn(); -1 = not computed yet
	int m_iCachedCoastalCityCount; // Vancouver CS UA: cached coastal-city count, refreshed once per turn in RefreshCSAllUAEffects(); -1 = not computed yet
	int m_iCSUAFaithInfluencePurchaseUsed; // Gangtok CS UA: faith influence purchases made this turn (reset each turn in doTurn())
	int m_iNumWarPeacesCompleted; // Hanoi CS UA: cumulative completed war peace treaties (serialized, never decays)
	int m_iNumTimesDeclaredWarOn; // Hanoi CS UA: cumulative times declared war on (serialized, never decays)
#endif

	// human player wanted to end turn processing but hasn't received
	// the net turn complete message
	bool m_activeWaitingForEndTurnMessage;
	int  m_endTurnBusyUnitUpdatesLeft;

	int m_lastGameTurnInitialAIProcessed;

	ConqueredByBoolField m_bfEverConqueredBy;

	int m_iNumFreeGreatPeople;
	int m_iNumMayaBoosts;
	int m_iNumFaithGreatPeople;
    int m_iNumArchaeologyChoices;

	FaithPurchaseTypes m_eFaithPurchaseType;
	int m_iFaithPurchaseIndex;

	void doUpdateCacheOnTurn();

	void doArmySize();

	friend class CvPlayerManager;
	friend CvUnit* GetPlayerUnit(IDInfo& unit);
	friend const CvUnit* GetPlayerUnit(const IDInfo& unit);

	CvPlayerAchievements m_kPlayerAchievements;

	int m_iDishonestyCounter = 0;
#ifdef MOD_GLOBAL_WAR_CASUALTIES
	int m_iWarCasualtiesCounter = 0;
#endif

#ifdef MOD_TRAIT_RELIGION_FOLLOWER_EFFECTS
	int m_piPerMajorReligionFollowerYieldModifierTimes100[NUM_YIELD_TYPES];
#endif

#ifdef MOD_RESOURCE_EXTRA_BUFF
	int m_iResourceUnhappinessModifier = 0;
	int m_iResourceCityConnectionTradeRouteGoldModifier = 0;
#endif

	LuaFormulaTypes m_iCaptureCityResistanceTurnsChangeFormula = NO_LUA_FORMULA;

#ifdef MOD_TRAITS_COMBAT_BONUS_FROM_CAPTURED_HOLY_CITY
  	int m_iCachedCapturedHolyCity = 0;
#endif

#ifdef MOD_GLOBAL_CORRUPTION
	int m_iCorruptionScoreModifierFromPolicy = 0;
	int m_iGoldenAgeCorruptionScoreReduction = 0;
	int m_iLocalHappinessCorruptionScoreMod = 0;
	int m_iCorruptionLevelReduceByOneRC = 0;
	int m_iCorruptionPolicyCostModifier = 0;
	int m_iCorruptionScoreGlobalChangeFromBuilding = 0;
	bool m_bUpdatingReligion = false; // recursion guard for UpdateReligion()

	std::vector<int> m_paiCorruptionLevelPolicyCostModifier;
#endif

	int m_iProductionNeededUnitModifier = 0;
	int m_iProductionNeededBuildingModifier = 0;
	int m_iProductionNeededProjectModifier = 0;
	int m_iProductionNeededUnitMax = -20;
	int m_iProductionNeededBuildingMax = -20;
	int m_iProductionNeededProjectMax = -20;

#if defined(MOD_PROMOTION_AURA_PROMOTION)
	std::multimap<PromotionTypes, int> m_mAuraPromotionUnits;
#endif

	// City-state gift unit free promotions aggregated from the player's adopted policies
	// (promotionID -> unitCombatID)
	std::multimap<int, int> m_mCityStateGiftUnitFreePromotions;
#if defined(MOD_TROOPS_AND_CROPS_FOR_SP)
	std::vector<int> m_aiDomainTroopsTotal;
	std::vector<int> m_aiDomainTroopsUsed;

	int m_iNumCropsTotal = 0;
	int m_iNumCropsUsed = 0;
	int m_iNumArmeeTotal = 0;
	int m_iNumArmeeUsed = 0;
#endif

#if defined(MOD_INTERNATIONAL_IMMIGRATION_FOR_SP)
	std::vector<int> m_aiImmigrationCounter;
	int m_iTotalImmigrantsReceived = 0;
	int m_iTotalImmigrantsEmigrated = 0;
#endif
	std::vector<int> m_aiNegateWarmongerTurn;

	std::vector<int> m_viSecondCapitals;

	// not serialized: rebuilt on demand each turn
	std::vector<int> m_viPlotFoundValues;
	int m_iPlotFoundValuesUpdateTurn;

	std::tr1::unordered_set<UnitTypes> m_sCanTrainUnitsFromCapturedOriginalCapitals;
	std::tr1::unordered_set<BuildingTypes> m_sCanConstructBuildingsFromCapturedOriginalCapitals;
	std::tr1::unordered_set<ImprovementTypes> m_sCanBuildImprovementsFromCapturedOriginalCapitals;

	std::tr1::unordered_set<UnitTypes> m_sUUFromDualEmpire;
	std::tr1::unordered_set<BuildingTypes> m_sUBFromDualEmpire;
	std::tr1::unordered_set<ImprovementTypes> m_sUIFromDualEmpire;

	std::tr1::unordered_set<UnitTypes> m_sUUFromExtra;
	std::tr1::unordered_set<BuildingTypes> m_sUBFromExtra;
	std::tr1::unordered_set<ImprovementTypes> m_sUIFromExtra;

	bool m_bLostUC = false;

	std::tr1::array<unsigned long long, MAX_MAJOR_CIVS> m_aScienceTimes100FromMajorFriends; // length = MAX_MAJOR_CIVS

	int m_iInstantResearchFromFriendlyGreatScientist = 0;

	int m_iGlobalGrowthFoodNeededModifier = 0;

	int m_iBossLevel = 0;
	int m_iNumGreatPersonSincePolicy = 0;
	int m_iNumSpaceshipPartPurchased = 0;

	// API_AREA_EFFECT_PROMOTIONS: units with IsNearbyPromotion (unitID, plotIndex)
	std::vector< std::pair<int,int> > m_unitsAreaEffectPromotion;
	// Serialized promotion-rank counters (gate points, player stats); appended to the sync archive.
	FAutoVariable<CvString, CvPlayer> m_strPromotionRankState;
	// Serialized per-player chronicle state; appended to the sync archive.
	FAutoVariable<CvString, CvPlayer> m_strPlayerChronicleState;
	// Serialized per-player policy-slot state; appended to the sync archive.
	FAutoVariable<CvString, CvPlayer> m_strPolicySlotState;
	// Serialized per-player fief/holding state; appended to the sync archive.
	FAutoVariable<CvString, CvPlayer> m_strPlayerFiefState;
	// Serialized per-player relic/treasure state; appended to the sync archive.
	FAutoVariable<CvString, CvPlayer> m_strPlayerRelicState;
	// Serialized per-player event state (including per-city event state); appended to the sync archive.
	FAutoVariable<CvString, CvPlayer> m_strPlayerEventState;
};

extern bool CancelActivePlayerEndTurn();

namespace FSerialization
{
void SyncPlayer();
void ClearPlayerDeltas();
}



#endif
