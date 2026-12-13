/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */
#pragma once

#ifndef CIV5_CITY_CITIZENS_H
#define CIV5_CITY_CITIZENS_H

//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//  CLASS:      CvCityCitizens
//!  \brief		Keeps track of Citizens and Specialists in a City
//
//!  Key Attributes:
//!  - One instance for each city
//++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
class CvCityCitizens
{
public:
	CvCityCitizens(void);
	~CvCityCitizens(void);

	void Init(CvCity* pCity);
	void Uninit();
	void Reset();
	void Read(FDataStream& kStream);
	void Write(FDataStream& kStream);

	CvCity* GetCity();
	CvPlayer* GetPlayer();
	PlayerTypes GetOwner() const;
	TeamTypes GetTeam() const;

	void DoFoundCity();
	void DoTurn();

	int GetPlotValue(CvPlot* pPlot, bool bUseAllowGrowthFlag);
	// Same value with the city's excess food (yield rate - consumption, times 100) hoisted by
	// the caller; a search over several candidates reads it once instead of once per candidate.
	int GetPlotValue(CvPlot* pPlot, bool bUseAllowGrowthFlag, int iExcessFoodTimes100);
	int GetPlotValueNew(CvPlot* pPlot, bool bUseAllowGrowthFlag, int iExcessFoodTimes100);

	// Are this City's Citizens automated? (always true for AI civs)
	bool IsAutomated() const;
	void SetAutomated(bool bValue);

	bool IsNoAutoAssignSpecialists() const;
	void SetNoAutoAssignSpecialists(bool bValue);

	bool IsAvoidGrowth();
	bool IsForcedAvoidGrowth();
	void SetForcedAvoidGrowth(bool bAvoidGrowth);
	CityAIFocusTypes GetFocusType() const;
	void SetFocusType(CityAIFocusTypes eFocus);

	// Specialist AI
	bool IsAIWantSpecialistRightNow();
	BuildingTypes GetAIBestSpecialistBuilding(int& iSpecialistValue);
	BuildingTypes GetAIBestSpecialistBuilding(int& iSpecialistValue, int iExcessFoodTimes100);
	// SP_SPECIALIST_AI_BY_TYPE: pick the best Specialist TYPE from the City-owned slot pool
	// instead of walking every building that offers a slot.
	SpecialistTypes GetAIBestSpecialist(int& iSpecialistValue);
	// Slot count of the best building offering this Specialist type (0 if none)
	int GetMaxSpecialistSlotsInBuildingsForType(SpecialistTypes eSpecialist);
	int GetSpecialistValue(SpecialistTypes eSpecialist);
	int GetSpecialistValue(SpecialistTypes eSpecialist, int iExcessFoodTimes100);
	int GetSpecialistValueNew(SpecialistTypes eSpecialist, int iExcessFoodTimes100);
	bool IsBetterThanDefaultSpecialist(SpecialistTypes eSpecialist);

	// Citizen Assignment
	int GetNumUnassignedCitizens() const;
	void ChangeNumUnassignedCitizens(int iChange);
	int GetNumCitizensWorkingPlots() const;
	void ChangeNumCitizensWorkingPlots(int iChange);

	bool DoAddBestCitizenFromUnassigned();
	bool DoRemoveWorstCitizen(bool bRemoveForcedStatus = false, SpecialistTypes eDontChangeSpecialist = NO_SPECIALIST, int iCurrentCityPopulation = -1);

	void DoReallocateCitizens();
	// SP_CITIZEN_REALLOC_PLANNED: plan the whole assignment, then apply only the differences.
	void DoReallocateCitizensPlanned();

	CvPlot* GetBestCityPlotWithValue(int& iValue, bool bWantBest, bool bWantWorked);
	CvPlot* GetBestCityPlotWithValue(int& iValue, bool bWantBest, bool bWantWorked, int iExcessFoodTimes100);

	// Worked Plots
	bool IsWorkingPlot(const CvPlot* pPlot) const;
	void SetWorkingPlot(CvPlot* pPlot, bool bNewValue, bool bUseUnassignedPool = true);
	void DoAlterWorkingPlot(int iIndex);

	// Forced Working Plots (human override)
	bool IsForcedWorkingPlot(const CvPlot* pPlot) const;
	void SetForcedWorkingPlot(CvPlot* pPlot, bool bNewValue);

	void DoValidateForcedWorkingPlots();
	void DoDemoteWorstForcedWorkingPlot();

	int GetNumForcedWorkingPlots() const;
	void ChangeNumForcedWorkingPlots(int iChange);

	bool IsCanWork(CvPlot* pPlot) const;
	bool IsPlotBlockaded(CvPlot* pPlot) const;
	bool IsAnyPlotBlockaded() const;

	// Rebuild the cached blockaded plots when it is marked dirty; bForce rebuilds it
	// unconditionally, which is what the per-turn hooks use to pick up unit movement.
	void RefreshBlockades(bool bForce = false) const;

	void DoVerifyWorkingPlot(CvPlot* pPlot);
	void DoVerifyWorkingPlots();

	// Helpful Stuff
	int GetCityIndexFromPlot(const CvPlot* pPlot) const;
	CvPlot* GetCityPlotFromIndex(int iIndex) const;

	// Specialists
	void DoSpecialists();

	bool IsCanAddSpecialistToBuilding(BuildingTypes eBuilding);
	void DoAddSpecialistToBuilding(BuildingTypes eBuilding, bool bForced);
	void DoRemoveSpecialistFromBuilding(BuildingTypes eBuilding, bool bForced, bool bEliminatePopulation = false);
	void DoRemoveAllSpecialistsFromBuilding(BuildingTypes eBuilding, bool bEliminatePopulation = false);
	void ClearSpecialistsInBuilding(BuildingTypes eBuilding);
	bool DoRemoveWorstSpecialist(SpecialistTypes eDontChangeSpecialist, const BuildingTypes eDontRemoveFromBuilding = NO_BUILDING);

	// Specialist slots are owned by the City, not by a building: a building only supplies
	// the slot (via CvCity::ChangeMaxSpecialistCountFromBuilding), the citizen filling it
	// belongs to the city-wide pool. These are the type-based entry points used by the UI
	// and the AI.
	bool IsCanAddSpecialist(SpecialistTypes eSpecialist);
	void DoAddSpecialist(SpecialistTypes eSpecialist, bool bForced);
	bool DoRemoveSpecialist(SpecialistTypes eSpecialist, bool bForced, bool bEliminatePopulation = false);
	int GetNumSpecialistsInBuildings(SpecialistTypes eSpecialist);
	BuildingTypes GetSpecialistProviderBuilding(SpecialistTypes eSpecialist);
	BuildingTypes GetSpecialistRemovalBuilding(SpecialistTypes eSpecialist);
	void DoEnforceSpecialistSlotLimit(SpecialistTypes eSpecialist);

	int GetNumDefaultSpecialists() const;
	void ChangeNumDefaultSpecialists(int iChange);
	int GetNumForcedDefaultSpecialists() const;
	void ChangeNumForcedDefaultSpecialists(int iChange);

	int GetSpecialistCount(SpecialistTypes eIndex) const;
	int GetTotalSpecialistCount() const;

	int GetBuildingGreatPeopleRateChanges(SpecialistTypes eSpecialist) const;
	void ChangeBuildingGreatPeopleRateChanges(SpecialistTypes eSpecialist, int iChange);

	int GetSpecialistGreatPersonProgress(SpecialistTypes eIndex) const;
	int GetSpecialistGreatPersonProgressTimes100(SpecialistTypes eIndex) const;
	void ChangeSpecialistGreatPersonProgressTimes100(SpecialistTypes eIndex, int iChange);
	void DoResetSpecialistGreatPersonProgressTimes100(SpecialistTypes eIndex);

	int GetNumSpecialistsInBuilding(BuildingTypes eBuilding) const;
	int GetNumForcedSpecialistsInBuilding(BuildingTypes eBuilding) const;

	void DoClearForcedSpecialists();

	int GetNumSpecialistsAllowedByBuilding(const CvBuildingEntry& kBuilding);

	int GetSpecialistUpgradeThreshold(UnitClassTypes eUnitClass);
	void DoSpawnGreatPerson(UnitTypes eUnit, bool bIncrementCount, bool bCountAsProphet, bool bIsFree = MOD_GLOBAL_TRULY_FREE_GP);

private:

	CvCity* m_pCity;

	bool m_bAutomated;
	bool m_bNoAutoAssignSpecialists;

	int m_iNumUnassignedCitizens;
	int m_iNumCitizensWorkingPlots;
	int m_iNumForcedWorkingPlots;

	CityAIFocusTypes m_eCityAIFocusTypes;
	bool m_bForceAvoidGrowth;

#if defined(MOD_GLOBAL_CITY_WORKING)
	bool m_pabWorkingPlot[MAX_CITY_PLOTS];
	bool m_pabForcedWorkingPlot[MAX_CITY_PLOTS];
#else
	bool m_pabWorkingPlot[NUM_CITY_PLOTS];
	bool m_pabForcedWorkingPlot[NUM_CITY_PLOTS];
#endif

	// Blockade cache, rebuilt by RefreshBlockades(): map plot indices of the workable
	// plots that are under a naval blockade. Not serialized.
	mutable std::vector<int> m_vBlockadedPlots;
	mutable bool m_bBlockadesDirty;

	int m_iNumDefaultSpecialists;
	int m_iNumForcedDefaultSpecialists;
	int* m_aiSpecialistCounts;
	int* m_aiSpecialistGreatPersonProgressTimes100;
	int* m_aiNumSpecialistsInBuilding;
	int* m_aiNumForcedSpecialistsInBuilding;
	int* m_piBuildingGreatPeopleRateChanges;

	bool m_bInited;

	// The uncached 5x5 neighbourhood rule; IsPlotBlockaded() is the cached view of it.
	bool ComputePlotBlockaded(CvPlot* pPlot) const;

	// Shared cores of the building-based and the type-based entry points above. eBuilding may be
	// NO_BUILDING, in which case the Specialist is only counted in the city-wide pool and no
	// per-building bookkeeping is done (its slot does not come from a building).
	void DoAddSpecialistInternal(SpecialistTypes eSpecialist, BuildingTypes eBuilding, bool bForced);
	bool DoRemoveSpecialistInternal(SpecialistTypes eSpecialist, BuildingTypes eBuilding, bool bForced, bool bEliminatePopulation);

};

#endif // CIV5_CITY_CITIZENS_H