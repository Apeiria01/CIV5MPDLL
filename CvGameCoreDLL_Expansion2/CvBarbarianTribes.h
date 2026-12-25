/*	-------------------------------------------------------------------------------------------------------
	Barbarian kings and their tribes

	A camp can turn into a barbarian city, and every such city has a king of its own. The troops that it trains are his
	tribe. They follow him (CvBarbarianTribeAI), and no other barbarian does. Whoever beats the king in battle gets him
	and his city. Whoever takes the city gets the king. Without him the tribe falls apart.
	If kings keep the cities that they take (KeepsCities), the victor gets those as well.

	Part of every game whose mods fill the BarbarianKings table. Without a row in it nothing here does anything.
	------------------------------------------------------------------------------------------------------- */
#ifndef CVBARBARIANTRIBES_H
#define CVBARBARIANTRIBES_H

#pragma once

#include "CvPlot.h"
#include "CvInfos.h"

//!  \brief One row of the BarbarianKings table: a king who appears at most once per game
class CvBarbarianKingEntry : public CvBaseInfo
{
public:
	virtual bool CacheResults(Database::Results& kResults, CvDatabaseUtility& kUtility);

	UnitTypes GetUnitType() const { return m_eUnit; }
	UnitClassTypes GetLineUnitClass() const { return m_eLineUnitClass; }
	const CvString& GetCityName() const { return m_strCityName; }
	int GetWeight(bool bCoastal) const { return bCoastal ? m_iSeaWeight : m_iLandWeight; }
	DomainTypes GetDomain() const;
	int GetUnitClassPercent(UnitClassTypes eClass) const;
	PromotionTypes GetPromotion() const;

private:
	UnitTypes m_eUnit = NO_UNIT;
	mutable int m_iPromotion = -2;			// GetPromotion, -2 = not looked up yet
	UnitClassTypes m_eLineUnitClass = NO_UNITCLASS;
	CvString m_strCityName;
	int m_iLandWeight = 0;
	int m_iSeaWeight = 0;
	std::vector<int> m_viUnitClassPercents;	// BarbarianKing_UnitClassWeights, empty = 100 for every class
};

class CvBarbarianTribes
{
public:
	// What a tribe is up to
	enum Strategy
	{
		STRATEGY_GATHER,		// its troops gather at home
		STRATEGY_RAID,			// they pillage the land around a city
		STRATEGY_INVADE,		// they take one city of a civilization or city-state after the other
	};
	enum Phase
	{
		PHASE_MARCH,			// the troops go to the meeting place and wait there for the others
		PHASE_ATTACK,
	};
	struct Campaign
	{
		Strategy eStrategy = STRATEGY_GATHER;
		Phase ePhase = PHASE_MARCH;
		PlayerTypes eEnemy = NO_PLAYER;
		int iCityID = -1;				// the city of the enemy that they are after
		int iLandMeeting = -1;			// plot where those on land meet, -1 = none go on land
		int iSeaMeeting = -1;			// plot where the ships meet, -1 = no ships
		int iPhaseTurn = 0;				// turn when the phase began
		int iMarchUntil = 0;			// whoever is not at the meeting place by then is stuck
		int iMeetingTurn = -1;			// turn when half of the troops had come to the meeting place
		int iCommitUntil = 0;			// an invasion is not given up before this turn
		int iStrength = 0;				// of the troops when they left, in hundredths
		int iNextTurn = 0;				// no new campaign before this turn
		std::vector<int> viUnits;		// the troops, without the king

		bool IsActive() const { return eStrategy != STRATEGY_GATHER; }
		bool HasUnit(int iUnitID) const { return std::find(viUnits.begin(), viUnits.end(), iUnitID) != viUnits.end(); }
	};
	struct Tribe
	{
		int iKing = -1;					// row of the BarbarianKings table, and the number of the tribe (CvUnit::GetBarbarianTribe)
		int iUnitID = -1;				// the king himself
		int iCityID = -1;				// his own city
		std::vector<int> viHeld;		// cities that the tribe took and did not burn. They train troops too
		std::vector<int> viCaptured;	// cities that it has just taken (DoCaptured)
		int iBurned = 0;				// cities that it has burned
		int iPillageTurn = -1;			// last turn when pillaging brought it a free unit, or something for its cities
		Campaign kCampaign;
	};

	// A unit that a tribe has killed and that joins it
	struct Turncoat
	{
		UnitTypes eUnit = NO_UNIT;
		PlayerTypes eOldOwner = NO_PLAYER;
		int iTribe = -1;
		int iX = -1;
		int iY = -1;
		int iLevel = 1;
		int iExperienceTimes100 = 0;
		int iCombat = 0;
		int iRangedCombat = 0;
		int iCombatFromKills = 0;
		int iRangedCombatFromKills = 0;
		int iTotalKills = 0;
		int iHitPointsFromCities = 0;
		CvString strName;
		std::vector<std::pair<PromotionTypes, int> > vPromotions;	// and turns remaining, if they are limited
	};

	static bool IsEnabled();
	static bool KeepsCities();
	static bool IsPlunderUsed();
	static std::vector<CvBarbarianKingEntry*>& GetKingInfos() { return m_vpKingInfos; }
	static void CacheCityBuildings();
	static int FindKingInfo(uint uiHash);
	static uint GetKingHash(int iKing);

	static const std::vector<Tribe>& GetTribes() { return m_vTribes; }
	static Tribe* FindTribe(int iKing);
	static Tribe* FindTribe(const CvUnit& kUnit);
	static bool IsSeaTribe(const Tribe& kTribe) { return m_vpKingInfos[kTribe.iKing]->GetDomain() == DOMAIN_SEA; }
	static std::vector<CvCity*> GetBases(const Tribe& kTribe);
	static bool HoldsCapitalOf(const Tribe& kTribe, PlayerTypes ePlayer);
	static int GetGuards(const Tribe& kTribe, int iCityID);

	static bool IsKing(const CvUnit* pUnit);
	static UnitTypes GetKingUnit(const CvUnit& kUnit);
	static UnitTypes GetLineUnit(UnitTypes eUnit);
	static bool IsCommanded(const CvUnit* pUnit);
	static bool GainsExperience(const CvUnit& kUnit);
	static bool HasEmpireRules(PlayerTypes ePlayer);

	// What its members are better at than other barbarians
	static int GetExtraHitPoints(const CvUnit& kUnit);
	static int GetCombatModifier(const CvUnit& kUnit, PlayerTypes eEnemy);
	static int GetCityAttackModifier(const CvUnit& kUnit);
	static int GetMaxUnits();
	static bool CanCapture(const CvUnit& kUnit);

	// What a barbarian city can train next, each with its weight: land units [0] and ships [1] apart
	typedef std::vector<std::pair<UnitTypes, int> > UnitWeights;
	static void GetUnitWeights(const CvCity& kCity, UnitWeights avChoices[2]);

	static void BeginTurn();
	static void DoCities();
	static void DoCityProduction(CvCity* pCity);
	static void DoCaptured(Tribe& kTribe);
	static void DoSurrenders();
	static void FinishOrder();
	static bool IsSurrendering(int iCityID, PlayerTypes eNewOwner);
	static bool IsPlunderBuilding(BuildingTypes eBuilding);

	// Called when something happens to a barbarian unit or city
	static void DoUnitCreated(CvUnit* pUnit);
	static void DoUnitDeleted(const CvUnit& kUnit);
	static void DoUnitTrained(const CvCity& kCity, CvUnit* pUnit);
	static void DoPillaged(CvUnit& kUnit, ImprovementTypes eImprovement);
	static void DoCityCaptured(const CvUnit& kUnit, int iCityID);
	static void DoCityLost(int iCityID, PlayerTypes eNewOwner);
	static void DoKingBeaten(const CvUnit* pKing, PlayerTypes eVictor);

	// Called when they kill a unit of somebody else, and when it is deleted
	static void DoUnitKilled(CvUnit& kUnit, PlayerTypes eKiller, int iKillerUnit);
	static void DoUnitKilledByCity(CvUnit& kUnit, const CvCity& kCity);
	static void NoteMark() { m_bMarked = true; }
	static bool GetTurncoat(const CvUnit& kUnit, Turncoat& kTurncoat);
	static void AddTurncoat(const Turncoat& kTurncoat);

	// Scripts cannot delete the units of this player for the moment
	static void SetSparedPlayer(PlayerTypes ePlayer) { m_eSparedPlayer = ePlayer; }
	static bool IsSpared(const CvUnit& kUnit);

	static void Reset();
	static void Read(FDataStream& kStream, uint uiVersion);
	static void Write(FDataStream& kStream);

private:
	// A beaten king on his way to a new owner
	struct Surrender
	{
		int iKing;
		PlayerTypes eVictor;
		int iCityID;
		std::vector<int> viCities;		// the others that he held, if he kept those that he took
		int iX;
		int iY;
		int iCombat;
		int iRangedCombat;
		std::vector<std::pair<uint, int> > vPromotions;	// type hash and turns remaining, -1 for permanent
	};
	// A script may replace an old unit with its upgrade on the same tile (DoUnitCreated).
	struct DeletedUnit
	{
		UnitTypes eType = NO_UNIT;
		int iTribe = -1;
		int iUnitID = -1;
		int iPlot = -1;
		int iTurn = -1;
	};

	static int GetStrengthLevel(const Tribe& kTribe);
	static std::vector<int> GetLiving(int iKing);
	static void KeepAlive(const std::vector<int>& viUnits);
	static const Tribe* FindTribeOfCity(int iCityID);
	static bool HasAvailableKing();
	static int ChooseKing(const CvPlot* pPlot);
	static void FoundCity(CvPlot* pPlot, int iKing);
	static void AddCityBuildings(CvCity& kCity);
	static void GetUnitWeights(const CvCity& kCity, const Tribe* pTribe, UnitWeights avChoices[2]);
	static UnitTypes ChooseUnit(const CvCity& kCity, const Tribe* pTribe);
	static int CountTroops(int iKing, int* piShips = NULL);
	static void AddFreeUnit(const Tribe& kTribe);
	static void HealFromPlunder(CvUnit& kPlunderer, bool bImprovement);
	static bool AddPlunderedImprovement(const Tribe& kTribe, ImprovementTypes eImprovement);
	static void ClaimLand(const Tribe& kTribe);
	static void AddPlunderedBuilding(const Tribe& kTribe);
	static void HealTroops(const Tribe& kTribe);
	static void AddSurrender(const Tribe& kTribe, const CvUnit& kKing, PlayerTypes eVictor, int iCityID);
	static void Dissolve(size_t iTribe);
	static void MarkTurncoat(CvUnit& kUnit, const Tribe* pTribe);
	static CvPlot* FindRoomForTurncoat(const Turncoat& kTurncoat);
	static void AdoptTroops();

	static std::vector<CvBarbarianKingEntry*> m_vpKingInfos;
	static std::vector<BuildingTypes> m_veCityBuildings;
	static std::vector<BuildingTypes> m_vePlunderBuildings;
	static std::vector<bool> m_vbKingSeen;
	static std::vector<Tribe> m_vTribes;
	static std::vector<Surrender> m_vSurrenders;
	static std::vector<DeletedUnit> m_vDeletedUnits;
	static PlayerTypes m_eSparedPlayer;
	static int m_iHandedOver;			// the city that DoSurrenders gives to the victor right now
	static bool m_bMarked;				// some unit that is not barbarian may have the number of a tribe (FinishOrder)
	static int m_aiTurncoatNews[MAX_MAJOR_CIVS];	// last turn when a player heard of turncoats, only to say it once
};

#endif // CVBARBARIANTRIBES_H
