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
	PromotionTypes GetWildPromotion() const { return m_eWildPromotion; }
	const CvString& GetCityName() const { return m_strCityName; }
	int GetWeight(bool bCoastal) const { return bCoastal ? m_iSeaWeight : m_iLandWeight; }

private:
	UnitTypes m_eUnit = NO_UNIT;
	UnitClassTypes m_eLineUnitClass = NO_UNITCLASS;
	PromotionTypes m_eWildPromotion = NO_PROMOTION;
	CvString m_strCityName;
	int m_iLandWeight = 0;
	int m_iSeaWeight = 0;
};

class CvBarbarians
{
public:
	static void DoBarbCampCleared(CvPlot* pPlot, PlayerTypes ePlayer);
	static bool ShouldSpawnBarbFromCamp(CvPlot* pPlot);
	static void DoCampAttacked(CvPlot* pPlot);
	static void BeginTurn();
	static void DoCamps();
	static void DoUnits();

	static void DoSpawnBarbarianUnit(CvPlot* pPlot, bool bIgnoreMaxBarbarians, bool bFinishMoves);

	// Barbarian cities and their kings (start option GAMEOPTION_SP_BARBARIAN_KING)
	static bool IsKingsEnabled();
	static std::vector<CvBarbarianKingEntry*>& GetKingInfos() { return m_vpKingInfos; }
	static void CacheCityBuildings();
	static void DoCities();
	static void DoCityProduction(CvCity* pCity);
	static void DoKings();
	static void DoSurrenders();
	static bool IsKing(const CvUnit* pUnit) { return FindKing(pUnit) >= 0; }
	static bool IsKingUnitType(UnitTypes eUnit);
	static CvCity* GetKingCity(const CvUnit* pUnit);
	static void DoKingBeaten(const CvUnit* pKing, PlayerTypes eVictor);
	static void DoCityTaken(int iCityID, PlayerTypes eNewOwner);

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

	// A living king and his city
	struct KingBond
	{
		int iKing;
		int iUnitID;
		int iCityID;
	};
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