/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */
#ifndef CVBARBARIANS_H
#define CVBARBARIANS_H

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

private:
	UnitTypes m_eUnit = NO_UNIT;
	UnitClassTypes m_eLineUnitClass = NO_UNITCLASS;
	CvString m_strCityName;
	int m_iLandWeight = 0;
	int m_iSeaWeight = 0;
};

class CvBarbarians
{
public:
	// What the troops of a king are doing
	enum RaidPhase
	{
		RAID_NONE,			// they gather around his city
		RAID_MARCH,			// the raiders go to the meeting place and wait there for the others
		RAID_ATTACK,
		RAID_RETURN,		// the raid is over, and some raiders are still on their way home
	};
	struct Raider
	{
		int iUnitID;
		int iPlot;						// where he stood after his last turn
	};
	struct KingRaid
	{
		RaidPhase ePhase = RAID_NONE;
		bool bAssault = false;			// they storm the city, or else they pillage the land around it
		bool bKing = false;				// the king came along
		PlayerTypes eTarget = NO_PLAYER;
		int iTargetCityID = -1;
		int iLandMeeting = -1;			// plot where those on land meet
		int iSeaMeeting = -1;			// plot where the ships meet
		int iStrength = 0;				// of the raiders when they left, in hundredths
		int iPhaseTurn = 0;				// turn when the phase began
		int iMeetingTurn = -1;			// turn when half of the raiders had come to the meeting place
		int iReadyTurn = -1;			// turn when the king first had enough troops for the next raid
		int iNextTurn = 0;				// no new raid before this turn
		int iPlannedTurn = -1;			// last turn when he made his plans
		std::vector<Raider> vRaiders;

		bool IsActive() const { return ePhase == RAID_MARCH || ePhase == RAID_ATTACK; }
		bool HasUnit(int iUnitID) const
		{
			for(size_t i = 0; i < vRaiders.size(); i++)
			{
				if(vRaiders[i].iUnitID == iUnitID)
					return true;
			}
			return false;
		}
	};
	// A living king and his city
	struct KingBond
	{
		int iKing;
		int iUnitID;
		int iCityID;
		KingRaid kRaid;
	};

	static void DoBarbCampCleared(CvPlot* pPlot, PlayerTypes ePlayer);
	static bool ShouldSpawnBarbFromCamp(CvPlot* pPlot);
	static void DoCampAttacked(CvPlot* pPlot);
	static void BeginTurn();
	static void DoCamps();
	static void DoUnits();

	static void DoSpawnBarbarianUnit(CvPlot* pPlot, bool bIgnoreMaxBarbarians, bool bFinishMoves);

	// Barbarian cities and their kings, part of every game whose mods fill the BarbarianKings table
	static bool IsKingsEnabled();
	static std::vector<CvBarbarianKingEntry*>& GetKingInfos() { return m_vpKingInfos; }
	static void CacheCityBuildings();
	static void DoCities();
	static void DoCityProduction(CvCity* pCity);
	static void DoKings();
	static void DoSurrenders();
	static bool IsKing(const CvUnit* pUnit) { return FindKing(pUnit) >= 0; }
	static bool IsKingUnitType(UnitTypes eUnit);
	static const std::vector<KingBond>& GetKings() { return m_vKings; }
	static int FindCommander(const CvUnit* pUnit);
	static void DoKingBeaten(const CvUnit* pKing, PlayerTypes eVictor);
	static void DoCityTaken(int iCityID, PlayerTypes eNewOwner);
	static void DoCityRansomed(const CvCity* pCity);

	static void MapInit(int iWorldNumPlots);
	static void Uninit();

	static void Read(FDataStream& kStream, uint uiParentVersion);
	static void Write(FDataStream& kStream);

private:
	static bool CanBarbariansSpawn();
	static bool IsPlotValidForBarbCamp(CvPlot* pPlot);
#if defined(MOD_EVENTS_BARBARIANS)
	static UnitTypes GetRandomBarbarianUnitType(CvPlot* pPlot, UnitAITypes eUnitAI);
#else
	static UnitTypes GetRandomBarbarianUnitType(CvArea* pArea, UnitAITypes eUnitAI);
#endif
#if defined(MOD_BUGFIX_BARB_CAMP_SPAWNING)
public:
#endif
	static void DoCampActivationNotice(CvPlot* pPlot);
#if defined(MOD_BUGFIX_BARB_CAMP_SPAWNING)
private:
#endif

	// A beaten king on his way to a new owner
	struct KingSurrender
	{
		int iKing;
		PlayerTypes eVictor;
		int iCityID;
		int iX;
		int iY;
		int iCombat;
		int iRangedCombat;
	};
	static int FindKing(const CvUnit* pUnit);
	static KingBond* FindBond(int iKing);
	static bool DoTroop(int iKing, int iUnitID);
	static bool DoKing(int iKing);
	static int ChooseKing(const CvPlot* pPlot);
	static void FoundCity(CvPlot* pPlot, int iKing);
	static void AddSurrender(const KingBond& kBond, const CvUnit* pKing, PlayerTypes eVictor, int iCityID);
	static void ResetKings();

	static std::vector<CvBarbarianKingEntry*> m_vpKingInfos;
	static std::vector<BuildingTypes> m_veCityBuildings;
	static std::vector<bool> m_vbKingSeen;
	static std::vector<KingBond> m_vKings;
	static std::vector<KingSurrender> m_vSurrenders;

	static short* m_aiPlotBarbCampSpawnCounter;
	static short* m_aiPlotBarbCampNumUnitsSpawned;
	static FStaticVector<DirectionTypes, 6, true, c_eCiv5GameplayDLL, 0> m_aeValidBarbSpawnDirections;
};

#endif // CVBARBARIANS_H