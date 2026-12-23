/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */
#include "CvGameCoreDLLPCH.h"
#include "CvCityStateUAClasses.h"
#include "ICvDLLUserInterface.h"
#include "CvGameCoreUtils.h"
#include "CvCitySpecializationAI.h"
#include "CvEconomicAI.h"
#include "CvGrandStrategyAI.h"
#include "CvDllInterfaces.h"
#include "CvInfosSerializationHelper.h"
#include "cvStopWatch.h"

// must be included after all other headers
#include "LintFree.h"


//=====================================
// CvCityCitizens
//=====================================

/// Constructor
CvCityCitizens::CvCityCitizens()
{
	m_aiSpecialistCounts = NULL;
	m_aiSpecialistGreatPersonProgressTimes100 = NULL;
	m_aiNumSpecialistsInBuilding = NULL;
	m_aiNumForcedSpecialistsInBuilding = NULL;
	m_piBuildingGreatPeopleRateChanges = NULL;

	m_bBlockadesDirty = true;
}

/// Destructor
CvCityCitizens::~CvCityCitizens()
{
	Uninit();
}

/// Initialize
void CvCityCitizens::Init(CvCity* pCity)
{
	m_pCity = pCity;

	// Clear variables
	Reset();

	m_bInited = true;
}

/// Deallocate memory created in initialize
void CvCityCitizens::Uninit()
{
	if(m_bInited)
	{
		SAFE_DELETE_ARRAY(m_aiSpecialistCounts);
		SAFE_DELETE_ARRAY(m_aiSpecialistGreatPersonProgressTimes100);
		SAFE_DELETE_ARRAY(m_aiNumSpecialistsInBuilding);
		SAFE_DELETE_ARRAY(m_aiNumForcedSpecialistsInBuilding);
		SAFE_DELETE_ARRAY(m_piBuildingGreatPeopleRateChanges);
	}
	m_bInited = false;
}

/// Reset member variables
void CvCityCitizens::Reset()
{
	m_bAutomated = false;
	m_bNoAutoAssignSpecialists = false;
	m_iNumUnassignedCitizens = 0;
	m_iNumCitizensWorkingPlots = 0;
	m_iNumForcedWorkingPlots = 0;

	m_eCityAIFocusTypes = NO_CITY_AI_FOCUS_TYPE;

	int iI;

#if defined(MOD_GLOBAL_CITY_WORKING)
	CvAssertMsg((0 < MAX_CITY_PLOTS),  "MAX_CITY_PLOTS is not greater than zero but an array is being allocated in CvCityCitizens::reset");
	for(iI = 0; iI < MAX_CITY_PLOTS; iI++)
#else
	CvAssertMsg((0 < NUM_CITY_PLOTS),  "NUM_CITY_PLOTS is not greater than zero but an array is being allocated in CvCityCitizens::reset");
	for(iI = 0; iI < NUM_CITY_PLOTS; iI++)
#endif
	{
		m_pabWorkingPlot[iI] = false;
		m_pabForcedWorkingPlot[iI] = false;
	}

	m_vBlockadedPlots.clear();
	m_bBlockadesDirty = true;

	m_iNumDefaultSpecialists = 0;
	m_iNumForcedDefaultSpecialists = 0;

	CvAssertMsg(m_aiSpecialistCounts==NULL, "about to leak memory, CvCityCitizens::m_aiSpecialistCounts");
	m_aiSpecialistCounts = FNEW(int[GC.getNumSpecialistInfos()], c_eCiv5GameplayDLL, 0);
	for(iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
	{
		m_aiSpecialistCounts[iI] = 0;
	}

	CvAssertMsg(m_aiSpecialistGreatPersonProgressTimes100==NULL, "about to leak memory, CvCityCitizens::m_aiSpecialistGreatPersonProgressTimes100");
	m_aiSpecialistGreatPersonProgressTimes100 = FNEW(int[GC.getNumSpecialistInfos()], c_eCiv5GameplayDLL, 0);
	for(iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
	{
		m_aiSpecialistGreatPersonProgressTimes100[iI] = 0;
	}

	CvAssertMsg(m_aiNumSpecialistsInBuilding==NULL, "about to leak memory, CvCityCitizens::m_aiNumSpecialistsInBuilding");
	m_aiNumSpecialistsInBuilding = FNEW(int[GC.getNumBuildingInfos()], c_eCiv5GameplayDLL, 0);
	for(iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		m_aiNumSpecialistsInBuilding[iI] = 0;
	}

	CvAssertMsg(m_aiNumForcedSpecialistsInBuilding==NULL, "about to leak memory, CvCityCitizens::m_aiNumForcedSpecialistsInBuilding");
	m_aiNumForcedSpecialistsInBuilding = FNEW(int[GC.getNumBuildingInfos()], c_eCiv5GameplayDLL, 0);
	for(iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		m_aiNumForcedSpecialistsInBuilding[iI] = 0;
	}

	CvAssertMsg(m_piBuildingGreatPeopleRateChanges==NULL, "about to leak memory, CvCityCitizens::m_piBuildingGreatPeopleRateChanges");
	m_piBuildingGreatPeopleRateChanges = FNEW(int[GC.getNumSpecialistInfos()], c_eCiv5GameplayDLL, 0);
	for(iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
	{
		m_piBuildingGreatPeopleRateChanges[iI] = 0;
	}

	m_bForceAvoidGrowth = false;
}

/// Serialization read
void CvCityCitizens::Read(FDataStream& kStream)
{
	// Version number to maintain backwards compatibility
	uint uiVersion;
	kStream >> uiVersion;
	MOD_SERIALIZE_INIT_READ(kStream);

	kStream >> m_bAutomated;
	kStream >> m_bNoAutoAssignSpecialists;
	kStream >> m_iNumUnassignedCitizens;
	kStream >> m_iNumCitizensWorkingPlots;
	kStream >> m_iNumForcedWorkingPlots;

	kStream >> m_eCityAIFocusTypes;

	kStream >> 	m_bForceAvoidGrowth;

	kStream >> m_pabWorkingPlot;
	kStream >> m_pabForcedWorkingPlot;

	kStream >> m_iNumDefaultSpecialists;
	kStream >> m_iNumForcedDefaultSpecialists;

	CvInfosSerializationHelper::ReadHashedDataArray(kStream, m_aiSpecialistCounts, GC.getNumSpecialistInfos());
	CvInfosSerializationHelper::ReadHashedDataArray(kStream, m_aiSpecialistGreatPersonProgressTimes100, GC.getNumSpecialistInfos());

	BuildingArrayHelpers::Read(kStream, m_aiNumSpecialistsInBuilding);
	BuildingArrayHelpers::Read(kStream, m_aiNumForcedSpecialistsInBuilding);

	CvInfosSerializationHelper::ReadHashedDataArray(kStream, m_piBuildingGreatPeopleRateChanges, GC.getNumSpecialistInfos());

	// The city-wide specialist slot inventory lives in CvCity::m_paiMaxSpecialistCount. It is
	// serialized, but saves made before the inventory was introduced always wrote zero there,
	// so restore it from the buildings this City owns. Buildings are read before the citizens
	// in CvCity::read(), so they are available here.
	if (GetCity() != NULL && GetCity()->IsRebuildMaxSpecialistCountsNeeded())
	{
		GetCity()->RebuildMaxSpecialistCountsFromBuildings();

		// A save written before the inventory existed can hold more assigned Specialists of a type
		// than its buildings supply, because nothing trimmed them back then. The inventory is the
		// source of truth from here on, so bring the assignments within it now rather than leaving
		// the City over its limit until the Citizens happen to be reassigned.
		for (int iSpecialistLoop = 0; iSpecialistLoop < GC.getNumSpecialistInfos(); iSpecialistLoop++)
		{
			DoEnforceSpecialistSlotLimit((SpecialistTypes) iSpecialistLoop);
		}
	}
}

/// Serialization write
void CvCityCitizens::Write(FDataStream& kStream)
{
	// Current version number
	uint uiVersion = 1;
	kStream << uiVersion;
	MOD_SERIALIZE_INIT_WRITE(kStream);

	kStream << m_bAutomated;
	kStream << m_bNoAutoAssignSpecialists;
	kStream << m_iNumUnassignedCitizens;
	kStream << m_iNumCitizensWorkingPlots;
	kStream << m_iNumForcedWorkingPlots;

	kStream << m_eCityAIFocusTypes;

	kStream << 	m_bForceAvoidGrowth;

	kStream << m_pabWorkingPlot;
	kStream << m_pabForcedWorkingPlot;

	kStream << m_iNumDefaultSpecialists;
	kStream << m_iNumForcedDefaultSpecialists;

	CvInfosSerializationHelper::WriteHashedDataArray<SpecialistTypes, int>(kStream, m_aiSpecialistCounts, GC.getNumSpecialistInfos());
	CvInfosSerializationHelper::WriteHashedDataArray<SpecialistTypes, int>(kStream, m_aiSpecialistGreatPersonProgressTimes100, GC.getNumSpecialistInfos());

	BuildingArrayHelpers::Write(kStream, m_aiNumSpecialistsInBuilding, GC.getNumBuildingInfos());
	BuildingArrayHelpers::Write(kStream, m_aiNumForcedSpecialistsInBuilding, GC.getNumBuildingInfos());

	CvInfosSerializationHelper::WriteHashedDataArray<SpecialistTypes, int>(kStream, m_piBuildingGreatPeopleRateChanges, GC.getNumSpecialistInfos());
}

/// Returns the City object this set of Citizens is associated with
CvCity* CvCityCitizens::GetCity()
{
	return m_pCity;
}

/// Returns the Player object this City belongs to
CvPlayer* CvCityCitizens::GetPlayer()
{
	return &GET_PLAYER(GetOwner());
}

/// Helper function to return Player owner of our City
PlayerTypes CvCityCitizens::GetOwner() const
{
	return m_pCity->getOwner();
}

/// Helper function to return Team owner of our City
TeamTypes CvCityCitizens::GetTeam() const
{
	return m_pCity->getTeam();
}

/// What happens when a City is first founded?
void CvCityCitizens::DoFoundCity()
{
	// always work the home plot (center)
	CvPlot* pHomePlot = GetCityPlotFromIndex(CITY_HOME_PLOT);
	if(pHomePlot != NULL)
	{
		bool bWorkPlot = IsCanWork(pHomePlot);
		SetWorkingPlot(pHomePlot, bWorkPlot, /*bUseUnassignedPool*/ false);
	}
}

/// Processed every turn
void CvCityCitizens::DoTurn()
{
	AI_PERF_FORMAT("City-AI-perf.csv", ("CvCityCitizens::DoTurn, Turn %03d, %s, %s", GC.getGame().getElapsedGameTurns(), m_pCity->GetPlayer()->getCivilizationShortDescription(), m_pCity->getName().c_str()) );
	RefreshBlockades();
	DoVerifyWorkingPlots();

	CvPlayerAI& thisPlayer = GET_PLAYER(GetOwner());

#if defined(MOD_AI_SMART_V3)
	bool bWonder = false;
	bool bSettler = false;
	
	if (MOD_AI_SMART_V3)
	{
		const OrderData* pOrderNode = m_pCity->headOrderQueueNode();
		CvUnitEntry* pkUnitInfo = NULL;
		CvBuildingClassInfo* pkBuildingClassInfo = NULL;
	
		if(pOrderNode != NULL && pOrderNode->eOrderType == ORDER_TRAIN)
		{
			pkUnitInfo = GC.getUnitInfo((UnitTypes)pOrderNode->iData1);
			if(pkUnitInfo != NULL && pkUnitInfo->IsFound())
			{
				bSettler = true;
			}
		}
		else if (pOrderNode != NULL && pOrderNode->eOrderType == ORDER_CONSTRUCT)
		{
			CvBuildingEntry* pkOrderBuildingInfo = GC.getBuildingInfo((BuildingTypes)pOrderNode->iData1);

			if(pkOrderBuildingInfo)
			{
				const BuildingClassTypes eOrderBuildingClass = (BuildingClassTypes)pkOrderBuildingInfo->GetBuildingClassType();
				if(eOrderBuildingClass != NO_BUILDINGCLASS)
				{
					pkBuildingClassInfo = GC.getBuildingClassInfo(eOrderBuildingClass);
					if(pkBuildingClassInfo && pkBuildingClassInfo->getMaxGlobalInstances() == 1)
					{
						bWonder = true;
					}
				}
			}
		}
	}
#endif

	if(m_pCity->IsPuppet())
	{
#if defined(MOD_UI_CITY_PRODUCTION)
		if(!(MOD_UI_CITY_PRODUCTION && thisPlayer.isHuman()))
		{
#endif
			SetFocusType(CITY_AI_FOCUS_TYPE_GOLD);
			SetNoAutoAssignSpecialists(false);
			SetForcedAvoidGrowth(false);
			int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
			if(iExcessFoodTimes100 < 0)
			{
				SetFocusType(NO_CITY_AI_FOCUS_TYPE);
				//SetNoAutoAssignSpecialists(true);
				SetForcedAvoidGrowth(false);
			}
#if defined(MOD_UI_CITY_PRODUCTION)
		}
#endif
	}
	else if(!thisPlayer.isHuman())
	{
		CitySpecializationTypes eWonderSpecializationType = thisPlayer.GetCitySpecializationAI()->GetWonderSpecialization();

		if(GC.getGame().getGameTurn() % 8 == 0)
		{
			SetFocusType(CITY_AI_FOCUS_TYPE_GOLD_GROWTH);
			SetNoAutoAssignSpecialists(true);
			SetForcedAvoidGrowth(false);
			int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
			if(iExcessFoodTimes100 < 200)
			{
				SetFocusType(NO_CITY_AI_FOCUS_TYPE);
				//SetNoAutoAssignSpecialists(true);
			}
		}
#if defined(MOD_AI_SMART_V3)
		if(m_pCity->isCapital() && !thisPlayer.isMinorCiv() && (m_pCity->GetCityStrategyAI()->GetSpecialization() != eWonderSpecializationType) && !bWonder && !bSettler)
#else
		if(m_pCity->isCapital() && !thisPlayer.isMinorCiv() && m_pCity->GetCityStrategyAI()->GetSpecialization() != eWonderSpecializationType)
#endif
		{
			SetFocusType(NO_CITY_AI_FOCUS_TYPE);
			SetNoAutoAssignSpecialists(false);
			SetForcedAvoidGrowth(false);
			int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
			if(iExcessFoodTimes100 < 400)
			{
				SetFocusType(CITY_AI_FOCUS_TYPE_FOOD);
				//SetNoAutoAssignSpecialists(true);
			}
		}
#if defined(MOD_AI_SMART_V3)
		else if((m_pCity->GetCityStrategyAI()->GetSpecialization() == eWonderSpecializationType) || bWonder || bSettler)
#else
		else if(m_pCity->GetCityStrategyAI()->GetSpecialization() == eWonderSpecializationType)
#endif
		{
			SetFocusType(CITY_AI_FOCUS_TYPE_PRODUCTION);
			SetNoAutoAssignSpecialists(false);
			//SetForcedAvoidGrowth(true);
			int iExcessFoodTimes100;// = m_pCity->getYieldRateTimes100(YIELD_FOOD) - (m_pCity->foodConsumption() * 100);
			//if (iExcessFoodTimes100 < 200)
			//{
			SetForcedAvoidGrowth(false);
			//}
#if defined(MOD_AI_SMART_V3)
			if (!MOD_AI_SMART_V3 || !bSettler)
			{
#endif
			iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
			if(iExcessFoodTimes100 < 200)
			{
				SetFocusType(CITY_AI_FOCUS_TYPE_PROD_GROWTH);
				//SetNoAutoAssignSpecialists(true);
				SetForcedAvoidGrowth(false);
			}
			iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
			if(iExcessFoodTimes100 < 200)
			{
				SetFocusType(NO_CITY_AI_FOCUS_TYPE);
				//SetNoAutoAssignSpecialists(true);
				SetForcedAvoidGrowth(false);
			}
#if defined(MOD_AI_SMART_V3)
			}
#endif
		}
		else if(m_pCity->getPopulation() < 5)  // we want a balanced growth
		{
			SetFocusType(NO_CITY_AI_FOCUS_TYPE);
			//SetNoAutoAssignSpecialists(true);
			SetForcedAvoidGrowth(false);
		}
		else
		{
			// Are we running at a deficit?
			EconomicAIStrategyTypes eStrategyLosingMoney = (EconomicAIStrategyTypes) GC.getInfoTypeForString("ECONOMICAISTRATEGY_LOSING_MONEY", true);
			bool bInDeficit = false;
			if (eStrategyLosingMoney != NO_ECONOMICAISTRATEGY)
			{
				bInDeficit = thisPlayer.GetEconomicAI()->IsUsingStrategy(eStrategyLosingMoney);
			}

			if(bInDeficit)
			{
				SetFocusType(CITY_AI_FOCUS_TYPE_GOLD_GROWTH);
				SetNoAutoAssignSpecialists(false);
				SetForcedAvoidGrowth(false);
				int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
				if(iExcessFoodTimes100 < 200)
				{
					SetFocusType(NO_CITY_AI_FOCUS_TYPE);
					//SetNoAutoAssignSpecialists(true);
				}
			}
			else if(GC.getGame().getGameTurn() % 3 == 0 && thisPlayer.GetGrandStrategyAI()->GetActiveGrandStrategy() == (AIGrandStrategyTypes) GC.getInfoTypeForString("AIGRANDSTRATEGY_CULTURE"))
			{
				SetFocusType(CITY_AI_FOCUS_TYPE_CULTURE);
				SetNoAutoAssignSpecialists(true);
				SetForcedAvoidGrowth(false);
				int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
				if(iExcessFoodTimes100 < 200)
				{
					SetFocusType(NO_CITY_AI_FOCUS_TYPE);
					//SetNoAutoAssignSpecialists(true);
				}
			}
			else // we aren't a small city, building a wonder, or going broke
			{
				SetNoAutoAssignSpecialists(false);
				SetForcedAvoidGrowth(false);
				CitySpecializationTypes eSpecialization = m_pCity->GetCityStrategyAI()->GetSpecialization();
				if(eSpecialization != -1)
				{
					CvCitySpecializationXMLEntry* pCitySpecializationEntry =  GC.getCitySpecializationInfo(eSpecialization);
					if(pCitySpecializationEntry)
					{
						YieldTypes eYield = pCitySpecializationEntry->GetYieldType();
						if(eYield == YIELD_FOOD)
						{
							SetFocusType(CITY_AI_FOCUS_TYPE_FOOD);
						}
						else if(eYield == YIELD_PRODUCTION)
						{
							SetFocusType(CITY_AI_FOCUS_TYPE_PROD_GROWTH);
						}
						else if(eYield == YIELD_GOLD)
						{
							SetFocusType(CITY_AI_FOCUS_TYPE_GOLD);
						}
						else if(eYield == YIELD_SCIENCE)
						{
							SetFocusType(CITY_AI_FOCUS_TYPE_SCIENCE);
						}
						else
						{
							SetFocusType(NO_CITY_AI_FOCUS_TYPE);
						}
					}
					else
					{
						SetFocusType(NO_CITY_AI_FOCUS_TYPE);
					}
				}
				else
				{
					SetFocusType(NO_CITY_AI_FOCUS_TYPE);
				}
			}
		}
	}

#if defined(MOD_GLOBAL_CITY_AUTOMATON_WORKERS)
	CvAssertMsg((GetNumCitizensWorkingPlots() + GetTotalSpecialistCount() + GetNumUnassignedCitizens()) <= GetCity()->getPopulation(true), "Gameplay: More workers than population in the city.");
#else
	CvAssertMsg((GetNumCitizensWorkingPlots() + GetTotalSpecialistCount() + GetNumUnassignedCitizens()) <= GetCity()->getPopulation(), "Gameplay: More workers than population in the city.");
#endif
	{
		AI_PERF_FORMAT_NESTED("City-AI-perf.csv", ("CvCityCitizens::DoReallocateCitizens, Turn %03d, %s, %s", GC.getGame().getElapsedGameTurns(), m_pCity->GetPlayer()->getCivilizationShortDescription(), m_pCity->getName().c_str()) );
		if (MOD_SP_CITIZEN_REALLOC_PLANNED)
		{
			DoReallocateCitizensPlanned();
		}
		else
		{
			DoReallocateCitizens();
		}
	}
#if defined(MOD_GLOBAL_CITY_AUTOMATON_WORKERS)
	CvAssertMsg((GetNumCitizensWorkingPlots() + GetTotalSpecialistCount() + GetNumUnassignedCitizens()) <= GetCity()->getPopulation(true), "Gameplay: More workers than population in the city.");
#else
	CvAssertMsg((GetNumCitizensWorkingPlots() + GetTotalSpecialistCount() + GetNumUnassignedCitizens()) <= GetCity()->getPopulation(), "Gameplay: More workers than population in the city.");
#endif
	{
		AI_PERF_FORMAT_NESTED("City-AI-perf.csv", ("CvCityCitizens::DoSpecialists, Turn %03d, %s, %s", GC.getGame().getElapsedGameTurns(), m_pCity->GetPlayer()->getCivilizationShortDescription(), m_pCity->getName().c_str()) );
		DoSpecialists();
	}

#if defined(MOD_GLOBAL_CITY_AUTOMATON_WORKERS)
	CvAssertMsg((GetNumCitizensWorkingPlots() + GetTotalSpecialistCount() + GetNumUnassignedCitizens()) <= GetCity()->getPopulation(true), "Gameplay: More workers than population in the city.");
#else
	CvAssertMsg((GetNumCitizensWorkingPlots() + GetTotalSpecialistCount() + GetNumUnassignedCitizens()) <= GetCity()->getPopulation(), "Gameplay: More workers than population in the city.");
#endif
}

/// What is the overall value of the current Plot?
int CvCityCitizens::GetPlotValue(CvPlot* pPlot, bool bUseAllowGrowthFlag)
{
	const int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
	return GetPlotValue(pPlot, bUseAllowGrowthFlag, iExcessFoodTimes100);
}

/// What is the overall value of the current Plot? iExcessFoodTimes100 is the city's
/// getYieldRateTimes100(YIELD_FOOD, false) - foodConsumption() * 100, hoisted by the caller.
int CvCityCitizens::GetPlotValue(CvPlot* pPlot, bool bUseAllowGrowthFlag, int iExcessFoodTimes100)
{
	if(MOD_SP_NEW_AI_CITIZEN_VALUE)
	{
		return GetPlotValueNew(pPlot, bUseAllowGrowthFlag, iExcessFoodTimes100);
	}

	int iValue = 0;

	// Yield Values
	int iFoodYieldValue = (/*12*/ GC.getAI_CITIZEN_VALUE_FOOD() * pPlot->getYield(YIELD_FOOD));
	int iProductionYieldValue = (/*8*/ GC.getAI_CITIZEN_VALUE_PRODUCTION() * pPlot->getYield(YIELD_PRODUCTION));
	int iGoldYieldValue = (/*10*/ GC.getAI_CITIZEN_VALUE_GOLD() * pPlot->getYield(YIELD_GOLD));
	int iScienceYieldValue = (/*6*/ GC.getAI_CITIZEN_VALUE_SCIENCE() * pPlot->getYield(YIELD_SCIENCE));
	int iCultureYieldValue = (GC.getAI_CITIZEN_VALUE_CULTURE() * pPlot->getYield(YIELD_CULTURE));
	int iFaithYieldValue = (GC.getAI_CITIZEN_VALUE_FAITH() * pPlot->getYield(YIELD_FAITH));
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	// AI: Health is a positive yield; Disease is a negative yield.
	int iHealthYieldValue = (GC.getAI_CITIZEN_VALUE_HEALTH() * pPlot->getYield(YIELD_HEALTH));
	int iDiseaseYieldValue = -(GC.getAI_CITIZEN_VALUE_HEALTH() * pPlot->getYield(YIELD_DISEASE));
#endif

	bool bAvoidGrowth = IsAvoidGrowth();

	// City Focus
	CityAIFocusTypes eFocus = GetFocusType();
	if(eFocus == CITY_AI_FOCUS_TYPE_FOOD)
		iFoodYieldValue *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_PRODUCTION)
		iProductionYieldValue *= 3;
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	else if (eFocus == CITY_AI_FOCUS_TYPE_HEALTH)
	{
		iHealthYieldValue *= 3;
		iDiseaseYieldValue *= 3;
	}
#endif
	else if(eFocus == CITY_AI_FOCUS_TYPE_GOLD)
		iGoldYieldValue *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_SCIENCE)
		iScienceYieldValue *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_CULTURE)
		iCultureYieldValue *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_GOLD_GROWTH)
	{
		iFoodYieldValue *= 2;
		iGoldYieldValue *= 2;
	}
	else if(eFocus == CITY_AI_FOCUS_TYPE_PROD_GROWTH)
	{
		iFoodYieldValue *= 2;
		iProductionYieldValue *= 2;
	}
	else if(eFocus == CITY_AI_FOCUS_TYPE_FAITH)
	{
		iFaithYieldValue *= 3;
	}

	// Food can be worth less if we don't want to grow
	if(bUseAllowGrowthFlag && iExcessFoodTimes100 >= 0 && bAvoidGrowth)
	{
		// If we at least have enough Food to feed everyone, zero out the value of additional food
		iFoodYieldValue = 0;
	}
	// We want to grow here
	else
	{
		// If we have a non-default and non-food focus, only worry about getting to 0 food
		if(eFocus != NO_CITY_AI_FOCUS_TYPE && eFocus != CITY_AI_FOCUS_TYPE_FOOD && eFocus != CITY_AI_FOCUS_TYPE_PROD_GROWTH && eFocus != CITY_AI_FOCUS_TYPE_GOLD_GROWTH)
		{
			if(iExcessFoodTimes100 < 0)
			{
				iFoodYieldValue *= 8;
			}
			else
			{
				iFoodYieldValue /= 2;
			}
		}
		// If our surplus is not at least 2, really emphasize food plots
		else if(!bAvoidGrowth)
		{
			if(iExcessFoodTimes100 < 200)
			{
				iFoodYieldValue *= 8;
			}
			else if (eFocus != CITY_AI_FOCUS_TYPE_FOOD)
			{
				iFoodYieldValue /= 2;
			}
		}
	}

	if((eFocus == NO_CITY_AI_FOCUS_TYPE || eFocus == CITY_AI_FOCUS_TYPE_PROD_GROWTH || eFocus == CITY_AI_FOCUS_TYPE_GOLD_GROWTH) && !bAvoidGrowth && m_pCity->getPopulation() < 5)
	{
		iFoodYieldValue *= 4;
	}

	iValue += iFoodYieldValue;
	iValue += iProductionYieldValue;
	iValue += iGoldYieldValue;
	iValue += iScienceYieldValue;
	iValue += iCultureYieldValue;
	iValue += iFaithYieldValue;
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	iValue += iHealthYieldValue;
	iValue += iDiseaseYieldValue;
#endif
	return iValue;
}

/// SP_NEW_AI_CITIZEN_VALUE: the same plot value, but each Yield's weight comes from its own row
/// (Yields.DefaultValue) and, while unhappy, keeps the share Yields.ValueChangeWhenUnhappyMod asks
/// for instead of dropping food to nothing. Yields the classic Defines never named (Disease, Crime,
/// ...) take part through the same row.
int CvCityCitizens::GetPlotValueNew(CvPlot* pPlot, bool bUseAllowGrowthFlag, int iExcessFoodTimes100)
{
	int aiYieldValue[NUM_YIELD_TYPES] = {0};

	const bool bAvoidGrowth = bUseAllowGrowthFlag && IsAvoidGrowth();
	const CityAIFocusTypes eFocus = GetFocusType();

	for(int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
	{
		const YieldTypes eYield = (YieldTypes) iYield;
		CvYieldInfo* pYieldInfo = GC.getYieldInfo(eYield);
		if(pYieldInfo == NULL)
		{
			continue;
		}

		int iWeight = pYieldInfo->GetDefaultValue();
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
		// Health and Disease must still have a usable weight when DefaultValue is not filled in.
		if((eYield == YIELD_HEALTH || eYield == YIELD_DISEASE) && iWeight == 0)
		{
			iWeight = GC.getAI_CITIZEN_VALUE_HEALTH();
		}
#endif
		int iValue = iWeight * pPlot->getYield(eYield);
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
		// Disease is a negative yield.
		if(eYield == YIELD_DISEASE && iValue > 0)
		{
			iValue = -iValue;
		}
#endif
		if(bAvoidGrowth)
		{
			iValue = iValue * (100 + pYieldInfo->GetValueChangeWhenUnhappyMod()) / 100;
		}
		aiYieldValue[iYield] = iValue;
	}

	// City Focus
	if(eFocus == CITY_AI_FOCUS_TYPE_FOOD)
		aiYieldValue[YIELD_FOOD] *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_PRODUCTION)
		aiYieldValue[YIELD_PRODUCTION] *= 3;
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	else if(eFocus == CITY_AI_FOCUS_TYPE_HEALTH)
	{
		aiYieldValue[YIELD_HEALTH] *= 3;
		aiYieldValue[YIELD_DISEASE] *= 3;
	}
#endif
	else if(eFocus == CITY_AI_FOCUS_TYPE_GOLD)
		aiYieldValue[YIELD_GOLD] *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_SCIENCE)
		aiYieldValue[YIELD_SCIENCE] *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_CULTURE)
		aiYieldValue[YIELD_CULTURE] *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_FAITH)
		aiYieldValue[YIELD_FAITH] *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_GOLD_GROWTH)
	{
		aiYieldValue[YIELD_FOOD] *= 2;
		aiYieldValue[YIELD_GOLD] *= 2;
	}
	else if(eFocus == CITY_AI_FOCUS_TYPE_PROD_GROWTH)
	{
		aiYieldValue[YIELD_FOOD] *= 2;
		aiYieldValue[YIELD_PRODUCTION] *= 2;
	}

	// While growing, keep the classic surplus-food adjustments
	if(!bAvoidGrowth && bUseAllowGrowthFlag && eFocus != CITY_AI_FOCUS_TYPE_FOOD)
	{
		if(iExcessFoodTimes100 < 200)
			aiYieldValue[YIELD_FOOD] *= 8;
		else
			aiYieldValue[YIELD_FOOD] /= 2;
	}

	if(!bAvoidGrowth && (eFocus == NO_CITY_AI_FOCUS_TYPE || eFocus == CITY_AI_FOCUS_TYPE_PROD_GROWTH || eFocus == CITY_AI_FOCUS_TYPE_GOLD_GROWTH) && m_pCity->getPopulation() < 5)
	{
		aiYieldValue[YIELD_FOOD] *= 4;
	}

	int iValue = 0;
	for(int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
	{
		iValue += aiYieldValue[iYield];
	}

	return iValue;
}

/// Are this City's Citizens under automation?
bool CvCityCitizens::IsAutomated() const
{
	return m_bAutomated;
}

/// Sets this City's Citizens to be under automation
void CvCityCitizens::SetAutomated(bool bValue)
{
	m_bAutomated = bValue;
}

/// Are this City's Specialists under automation?
bool CvCityCitizens::IsNoAutoAssignSpecialists() const
{
	return m_bNoAutoAssignSpecialists;
}

/// Sets this City's Specialists to be under automation
void CvCityCitizens::SetNoAutoAssignSpecialists(bool bValue)
{
	if(m_bNoAutoAssignSpecialists != bValue)
	{
		m_bNoAutoAssignSpecialists = bValue;

		// If we're giving the AI control clear all manually assigned Specialists
		if(!bValue)
		{
			DoClearForcedSpecialists();
		}

		DoReallocateCitizens();
	}
}

/// Is this City avoiding growth?
bool CvCityCitizens::IsAvoidGrowth()
{
	if(GC.getGame().isOption(GAMEOPTION_NO_HAPPINESS))
	{
		return false;
	}

	if(GetPlayer()->GetExcessHappiness() < 0)
	{
		return true;
	}

	return IsForcedAvoidGrowth();
}

bool CvCityCitizens::IsForcedAvoidGrowth()
{
	return m_bForceAvoidGrowth;
}

void CvCityCitizens::SetForcedAvoidGrowth(bool bAvoidGrowth)
{
	if(m_bForceAvoidGrowth != bAvoidGrowth)
	{
		m_bForceAvoidGrowth = bAvoidGrowth;
		DoReallocateCitizens();
	}
}

/// What is this city focusing on?
CityAIFocusTypes CvCityCitizens::GetFocusType() const
{
	return m_eCityAIFocusTypes;
}

/// What is this city focusing on?
void CvCityCitizens::SetFocusType(CityAIFocusTypes eFocus)
{
	FAssert(eFocus >= NO_CITY_AI_FOCUS_TYPE);
	FAssert(eFocus < NUM_CITY_AI_FOCUS_TYPES);

	if(eFocus != m_eCityAIFocusTypes)
	{
		m_eCityAIFocusTypes = eFocus;
		// Reallocate with our new focus
		DoReallocateCitizens();
	}
}

/// Does the AI want a Specialist?
bool CvCityCitizens::IsAIWantSpecialistRightNow()
{
	int iWeight = 100;

	// If the City is Size 1 or 2 then we probably don't want Specialists
	if(m_pCity->getPopulation() < 3)
	{
		iWeight /= 2;
	}

	int iFoodPerTurn = m_pCity->getYieldRate(YIELD_FOOD, false);
	int iFoodEatenPerTurn = m_pCity->foodConsumption();
	int iSurplusFood = iFoodPerTurn - iFoodEatenPerTurn;

	CityAIFocusTypes eFocusType = GetFocusType();

	// Don't want specialists until we've met our food needs
	if(iSurplusFood < 0)
	{
		return false;
	}
	else if(IsAvoidGrowth() && (eFocusType == NO_CITY_AI_FOCUS_TYPE || eFocusType == CITY_AI_FOCUS_TYPE_GREAT_PEOPLE))
	{
		iWeight *= 2;
	}
	else if(iSurplusFood <= 2)
	{
		iWeight /= 2;
	}
	else if(iSurplusFood > 2)
	{
		if(eFocusType == NO_CITY_AI_FOCUS_TYPE || eFocusType == CITY_AI_FOCUS_TYPE_GREAT_PEOPLE || eFocusType == CITY_AI_FOCUS_TYPE_PROD_GROWTH)
		{
			iWeight *= 100 + (20 * (iSurplusFood - 4));
			iWeight /= 100;
		}
	}

	// If we're deficient in Production then we're less likely to want Specialists
	if(m_pCity->GetCityStrategyAI()->IsYieldDeficient(YIELD_PRODUCTION))
	{
		iWeight *= 50;
		iWeight /= 100;
	}
	// if we've got some slackers in town (since they provide Production)
	else if(GetNumDefaultSpecialists() > 0 && eFocusType != CITY_AI_FOCUS_TYPE_PRODUCTION && eFocusType != CITY_AI_FOCUS_TYPE_PROD_GROWTH)
	{
		iWeight *= 150;
		iWeight /= 100;
	}

	// Someone told this AI it should be focused on something that is usually gotten from specialists
	if(eFocusType == CITY_AI_FOCUS_TYPE_GREAT_PEOPLE)
	{
		// Loop through all Buildings
		BuildingTypes eBuilding;
		for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
		{
			eBuilding = (BuildingTypes) iBuildingLoop;

			// Have this Building in the City?
			if(m_pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
			{
				// Can't add more than the max
				if(IsCanAddSpecialistToBuilding(eBuilding))
				{
					iWeight *= 3;
					break;
				}
			}
		}
	}
	else if(eFocusType == CITY_AI_FOCUS_TYPE_CULTURE)
	{
		// Loop through all Buildings
		for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
		{
			const BuildingTypes eBuilding = static_cast<BuildingTypes>(iBuildingLoop);
			CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
			if(pkBuildingInfo)
			{
				// Have this Building in the City?
				if(m_pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
				{
					// Can't add more than the max
					if(IsCanAddSpecialistToBuilding(eBuilding))
					{
						const SpecialistTypes eSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();
						CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
						if(pSpecialistInfo && pSpecialistInfo->getYieldChange(YIELD_CULTURE) > 0)
						{
							iWeight *= 3;
							break;
						}
					}
				}
			}
		}
	}
	else if(eFocusType == CITY_AI_FOCUS_TYPE_SCIENCE)
	{
		// Loop through all Buildings
		BuildingTypes eBuilding;
		for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
		{
			eBuilding = (BuildingTypes) iBuildingLoop;

			// Have this Building in the City?
			if(m_pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
			{
				// Can't add more than the max
				if(IsCanAddSpecialistToBuilding(eBuilding))
				{
					SpecialistTypes eSpecialist = (SpecialistTypes) GC.getBuildingInfo(eBuilding)->GetSpecialistType();
					CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
					if(pSpecialistInfo && pSpecialistInfo->getYieldChange(YIELD_SCIENCE) > 0)
					{
						iWeight *= 3;
					}

					if(GetPlayer()->getSpecialistExtraYield(YIELD_SCIENCE) > 0)
					{
						iWeight *= 3;
					}

					if(GetPlayer()->GetPlayerTraits()->GetSpecialistYieldChange(eSpecialist, YIELD_SCIENCE) > 0)
					{
						iWeight *= 3;
					}
					
#if defined(MOD_API_UNIFIED_YIELDS)
					if(GetPlayer()->getSpecialistYieldChange(eSpecialist, YIELD_SCIENCE) > 0)
					{
						iWeight *= 3;
					}

					ReligionTypes eMajority = m_pCity->GetCityReligions()->GetReligiousMajority();
					if(eMajority >= RELIGION_PANTHEON)
					{
						const CvReligion* pReligion = GC.getGame().GetGameReligions()->GetReligion(eMajority, m_pCity->getOwner());
						if(pReligion)
						{
							int iReligionChange = pReligion->m_Beliefs.GetSpecialistYieldChange(eSpecialist, YIELD_SCIENCE);
							BeliefTypes eSecondaryPantheon = m_pCity->GetCityReligions()->GetSecondaryReligionPantheonBelief();
							if (eSecondaryPantheon != NO_BELIEF)
							{
								iReligionChange += GC.GetGameBeliefs()->GetEntry(eSecondaryPantheon)->GetSpecialistYieldChange(eSpecialist, YIELD_SCIENCE);
							}

							if(iReligionChange > 0)
							{
								iWeight *= 3;
							}
						}
					}
#endif
				}
			}
		}
	}
	else if(eFocusType == CITY_AI_FOCUS_TYPE_PRODUCTION)
	{
		// Loop through all Buildings
		for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
		{
			const BuildingTypes eBuilding = static_cast<BuildingTypes>(iBuildingLoop);
			CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
			if(pkBuildingInfo)
			{
				// Have this Building in the City?
				if(m_pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
				{
					// Can't add more than the max
					if(IsCanAddSpecialistToBuilding(eBuilding))
					{
						SpecialistTypes eSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();
						CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
						if(NULL != pSpecialistInfo && pSpecialistInfo->getYieldChange(YIELD_PRODUCTION) > 0)
						{
							iWeight *= 150;
							iWeight /= 100;
						}

						if(GetPlayer()->getSpecialistExtraYield(YIELD_PRODUCTION) > 0)
						{
							iWeight *= 2;
						}

						if(GetPlayer()->GetPlayerTraits()->GetSpecialistYieldChange(eSpecialist, YIELD_PRODUCTION) > 0)
						{
							iWeight *= 2;
						}

#if defined(MOD_API_UNIFIED_YIELDS)
						if(GetPlayer()->getSpecialistYieldChange(eSpecialist, YIELD_PRODUCTION) > 0)
						{
							iWeight *= 2;
						}

						ReligionTypes eMajority = m_pCity->GetCityReligions()->GetReligiousMajority();
						if(eMajority >= RELIGION_PANTHEON)
						{
							const CvReligion* pReligion = GC.getGame().GetGameReligions()->GetReligion(eMajority, m_pCity->getOwner());
							if(pReligion)
							{
								int iReligionChange = pReligion->m_Beliefs.GetSpecialistYieldChange(eSpecialist, YIELD_PRODUCTION);
								BeliefTypes eSecondaryPantheon = m_pCity->GetCityReligions()->GetSecondaryReligionPantheonBelief();
								if (eSecondaryPantheon != NO_BELIEF)
								{
									iReligionChange += GC.GetGameBeliefs()->GetEntry(eSecondaryPantheon)->GetSpecialistYieldChange(eSpecialist, YIELD_PRODUCTION);
								}

								if(iReligionChange > 0)
								{
									iWeight *= 2;
								}
							}
						}
#endif
					}
				}
			}
		}
	}
	else if(eFocusType == CITY_AI_FOCUS_TYPE_GOLD)
	{
		// Loop through all Buildings
		BuildingTypes eBuilding;
		for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
		{
			eBuilding = (BuildingTypes) iBuildingLoop;

			// Have this Building in the City?
			if(m_pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
			{
				// Can't add more than the max
				if(IsCanAddSpecialistToBuilding(eBuilding))
				{
					SpecialistTypes eSpecialist = (SpecialistTypes) GC.getBuildingInfo(eBuilding)->GetSpecialistType();
					CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
					if(pSpecialistInfo && pSpecialistInfo->getYieldChange(YIELD_GOLD) > 0)
					{
						iWeight *= 150;
						iWeight /= 100;
						break;
					}
				}
			}
		}
	}

#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	else if (eFocusType == CITY_AI_FOCUS_TYPE_HEALTH)
	{
		// Loop through all Buildings
		BuildingTypes eBuilding;
		for (int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
		{
			eBuilding = (BuildingTypes)iBuildingLoop;

			// Have this Building in the City?
			if (m_pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
			{
				// Can't add more than the max
				if (IsCanAddSpecialistToBuilding(eBuilding))
				{
					SpecialistTypes eSpecialist = (SpecialistTypes)GC.getBuildingInfo(eBuilding)->GetSpecialistType();
					CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
					if (pSpecialistInfo && pSpecialistInfo->getYieldChange(YIELD_HEALTH) > 0)
					{
						iWeight *= 150;
						iWeight /= 100;
						break;
					}
				}
			}
		}
	}
#endif

	else if(eFocusType == CITY_AI_FOCUS_TYPE_FOOD)
	{
		iWeight *= 50;
		iWeight /= 100;
	}
	else if(eFocusType == CITY_AI_FOCUS_TYPE_PROD_GROWTH)
	{
		// Loop through all Buildings
		for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
		{
			const BuildingTypes eBuilding = static_cast<BuildingTypes>(iBuildingLoop);
			CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
			if(pkBuildingInfo)
			{
				// Have this Building in the City?
				if(m_pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
				{
					// Can't add more than the max
					if(IsCanAddSpecialistToBuilding(eBuilding))
					{
						SpecialistTypes eSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();
						CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
						if(pSpecialistInfo && pSpecialistInfo->getYieldChange(YIELD_PRODUCTION) > 0)
						{
							iWeight *= 150;
							iWeight /= 100;
							break;
						}
					}
				}
			}
		}
	}
	else if(eFocusType == CITY_AI_FOCUS_TYPE_GOLD_GROWTH)
	{
		// Loop through all Buildings
		for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
		{
			const BuildingTypes eBuilding = static_cast<BuildingTypes>(iBuildingLoop);
			CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
			if(pkBuildingInfo)
			{
				// Have this Building in the City?
				if(m_pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
				{
					// Can't add more than the max
					if(IsCanAddSpecialistToBuilding(eBuilding))
					{
						SpecialistTypes eSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();
						CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
						if(pSpecialistInfo && pSpecialistInfo->getYieldChange(YIELD_GOLD) > 0)
						{
							iWeight *= 150;
							iWeight /= 100;
						}

						if(GetPlayer()->getSpecialistExtraYield(YIELD_GOLD) > 0)
						{
							iWeight *= 2;
						}

						if(GetPlayer()->GetPlayerTraits()->GetSpecialistYieldChange(eSpecialist, YIELD_GOLD) > 0)
						{
							iWeight *= 2;
						}

#if defined(MOD_API_UNIFIED_YIELDS)
						if(GetPlayer()->getSpecialistYieldChange(eSpecialist, YIELD_GOLD) > 0)
						{
							iWeight *= 2;
						}

						ReligionTypes eMajority = m_pCity->GetCityReligions()->GetReligiousMajority();
						if(eMajority >= RELIGION_PANTHEON)
						{
							const CvReligion* pReligion = GC.getGame().GetGameReligions()->GetReligion(eMajority, m_pCity->getOwner());
							if(pReligion)
							{
								int iReligionChange = pReligion->m_Beliefs.GetSpecialistYieldChange(eSpecialist, YIELD_GOLD);
								BeliefTypes eSecondaryPantheon = m_pCity->GetCityReligions()->GetSecondaryReligionPantheonBelief();
								if (eSecondaryPantheon != NO_BELIEF)
								{
									iReligionChange += GC.GetGameBeliefs()->GetEntry(eSecondaryPantheon)->GetSpecialistYieldChange(eSpecialist, YIELD_GOLD);
								}

								if(iReligionChange > 0)
								{
									iWeight *= 2;
								}
							}
						}
#endif
					}
				}
			}
		}
	}
	else if(eFocusType == CITY_AI_FOCUS_TYPE_FAITH)
	{
		// Loop through all Buildings
		for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
		{
			const BuildingTypes eBuilding = (BuildingTypes) iBuildingLoop;
			CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
			if(pkBuildingInfo)
			{
				// Have this Building in the City?
				if(m_pCity->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
				{
					// Can't add more than the max
					if(IsCanAddSpecialistToBuilding(eBuilding))
					{
						const SpecialistTypes eSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();
						CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
						if(pSpecialistInfo && pSpecialistInfo->getYieldChange(YIELD_FAITH) > 0)
						{
							iWeight *= 3;
							break;
						}
					}
				}
			}
		}
	}

	// specialists are cheaper somehow
	if (m_pCity->GetPlayer()->isHalfSpecialistUnhappiness() || m_pCity->GetPlayer()->isHalfSpecialistFood())
	{
		iWeight *= 150;
		iWeight /= 100;
	}

	// Does the AI want it enough?
	if(iWeight >= 150)
	{
		return true;
	}

	return false;
}

/// What is the Building Type the AI likes the Specialist of most right now?
BuildingTypes CvCityCitizens::GetAIBestSpecialistBuilding(int& iSpecialistValue)
{
	const int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
	return GetAIBestSpecialistBuilding(iSpecialistValue, iExcessFoodTimes100);
}

BuildingTypes CvCityCitizens::GetAIBestSpecialistBuilding(int& iSpecialistValue, int iExcessFoodTimes100)
{
	BuildingTypes eBestBuilding = NO_BUILDING;
	int iBestSpecialistValue = -1;
	int iBestUnmodifiedSpecialistValue = -1;

	SpecialistTypes eSpecialist;
	int iValue;

	// GetSpecialistValue() only depends on the specialist type, so evaluate each type once instead
	// of once per building that offers it
	std::vector<int> aSpecialistValue100(GC.getNumSpecialistInfos(), MIN_INT);

	// Loop through all Buildings
	for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
	{
		const BuildingTypes eBuilding = static_cast<BuildingTypes>(iBuildingLoop);
		CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);

		if(pkBuildingInfo)
		{
			// Have this Building in the City?
			if(GetCity()->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
			{
				// Can't add more than the max
				if(IsCanAddSpecialistToBuilding(eBuilding))
				{
					eSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();

					iValue = aSpecialistValue100[eSpecialist];
					if(iValue == MIN_INT)
					{
						iValue = GetSpecialistValue(eSpecialist, iExcessFoodTimes100);
						aSpecialistValue100[eSpecialist] = iValue;
					}

					// Add a bit more weight to a Building if it has more slots (10% per).  This will bias the AI to fill a single building over spreading Specialists out
					int iTemp = ((GetNumSpecialistsAllowedByBuilding(*pkBuildingInfo) - 1) * iValue * 10);
					iTemp /= 100;
					iValue += iTemp;

					if(iValue > iBestSpecialistValue)
					{
						eBestBuilding = eBuilding;
						iBestSpecialistValue = iValue;
						iBestUnmodifiedSpecialistValue = iValue - iTemp;
					}
				}
			}
		}
	}

	iSpecialistValue = iBestUnmodifiedSpecialistValue;
	return eBestBuilding;
}

/// What is the Specialist Type the AI likes the most right now?
/// Specialist slots belong to the City (see CvCity::GetMaxSpecialistCount), so the choice is made
/// per specialist TYPE: a building only supplies the slot the citizen ends up sitting in, and
/// DoAddSpecialist() picks that building on its own.
SpecialistTypes CvCityCitizens::GetAIBestSpecialist(int& iSpecialistValue)
{
	SpecialistTypes eBestSpecialist = NO_SPECIALIST;
	int iBestSpecialistValue = -1;
	int iBestUnmodifiedSpecialistValue = -1;

	const int iNumSpecialistInfos = GC.getNumSpecialistInfos();
	for(int iSpecialistLoop = 0; iSpecialistLoop < iNumSpecialistInfos; iSpecialistLoop++)
	{
		const SpecialistTypes eSpecialist = static_cast<SpecialistTypes>(iSpecialistLoop);

		// The default (slacker) Specialist is not a slot type: it is handed out by
		// ChangeNumDefaultSpecialists() as the last resort and DoAddSpecialist() refuses it, so it
		// must never win the search here.
		if(eSpecialist == (SpecialistTypes) GC.getDEFAULT_SPECIALIST())
		{
			continue;
		}

		// City-wide slot inventory and the population cap; there is no per-building check any more
		if(!IsCanAddSpecialist(eSpecialist))
		{
			continue;
		}

		int iValue = GetSpecialistValue(eSpecialist);

		// A type with more slots gets a small bonus (10% each), the same shape as the old
		// per-building bias but read from the City-owned slot inventory.
		const int iSlots = GetCity()->GetMaxSpecialistCount(eSpecialist);
		int iTemp = ((iSlots - 1) * iValue * 10);
		iTemp /= 100;
		iValue += iTemp;

		if(iValue > iBestSpecialistValue)
		{
			eBestSpecialist = eSpecialist;
			iBestSpecialistValue = iValue;
			iBestUnmodifiedSpecialistValue = iValue - iTemp;
		}
	}

	// Callers compare this against the best Plot value, so it stays the value WITHOUT the bias
	iSpecialistValue = iBestUnmodifiedSpecialistValue;
	return eBestSpecialist;
}

/// Slot count of the building that offers the most slots of this Specialist type, or 0 when no
/// owned building offers it. Mirrors the per-building ranking of GetAIBestSpecialistBuilding(),
/// which is what the classical citizen search uses when SP_SPECIALIST_AI_BY_TYPE is off.
int CvCityCitizens::GetMaxSpecialistSlotsInBuildingsForType(SpecialistTypes eSpecialist)
{
	int iBestSlots = 0;

	const std::vector<BuildingTypes>& aOwnedBuildings = GetCity()->GetCityBuildings()->GetOwnedBuildings();
	for(size_t iBuildingLoop = 0; iBuildingLoop < aOwnedBuildings.size(); iBuildingLoop++)
	{
		const BuildingTypes eBuilding = aOwnedBuildings[iBuildingLoop];
		CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
		if(pkBuildingInfo == NULL)
		{
			continue;
		}

		if((SpecialistTypes) pkBuildingInfo->GetSpecialistType() != eSpecialist)
		{
			continue;
		}

		const int iSlots = GetNumSpecialistsAllowedByBuilding(*pkBuildingInfo);
		if(iSlots > iBestSlots)
		{
			iBestSlots = iSlots;
		}
	}

	return iBestSlots;
}

/// How valuable is eSpecialist?
int CvCityCitizens::GetSpecialistValue(SpecialistTypes eSpecialist)
{
	const int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
	return GetSpecialistValue(eSpecialist, iExcessFoodTimes100);
}

/// How valuable is eSpecialist? iExcessFoodTimes100 is the city's
/// getYieldRateTimes100(YIELD_FOOD, false) - foodConsumption() * 100, hoisted by the caller.
int CvCityCitizens::GetSpecialistValue(SpecialistTypes eSpecialist, int iExcessFoodTimes100)
{
	if(MOD_SP_NEW_AI_CITIZEN_VALUE)
	{
		return GetSpecialistValueNew(eSpecialist, iExcessFoodTimes100);
	}

	CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
	if (pSpecialistInfo == NULL)
	{
		//This function should NEVER be called with an invalid specialist info type.
		CvAssert(pSpecialistInfo);
		return 0;
	}

	int iValue = 0;

	CvPlayer* pPlayer = m_pCity->GetPlayer();

	// factor in the fact that specialists may need less food
	int iFoodConsumptionBonus = (pPlayer->isHalfSpecialistFood()) ? 1 : 0;

	// Yield Values
	int iFoodYieldValue = (GC.getAI_CITIZEN_VALUE_FOOD() * (pPlayer->specialistYield(eSpecialist, YIELD_FOOD) + iFoodConsumptionBonus));
	int iProductionYieldValue = (GC.getAI_CITIZEN_VALUE_PRODUCTION() * pPlayer->specialistYield(eSpecialist, YIELD_PRODUCTION));
	int iGoldYieldValue = (GC.getAI_CITIZEN_VALUE_GOLD() * pPlayer->specialistYield(eSpecialist, YIELD_GOLD));
	int iScienceYieldValue = (GC.getAI_CITIZEN_VALUE_SCIENCE() * pPlayer->specialistYield(eSpecialist, YIELD_SCIENCE));
	int iCultureYieldValue = (GC.getAI_CITIZEN_VALUE_CULTURE() * m_pCity->GetCultureFromSpecialist(eSpecialist)); 
#if defined(MOD_API_UNIFIED_YIELDS)
	iCultureYieldValue += (GC.getAI_CITIZEN_VALUE_CULTURE() * pPlayer->specialistYield(eSpecialist, YIELD_CULTURE));
#endif
	int iFaithYieldValue = (GC.getAI_CITIZEN_VALUE_FAITH() * pPlayer->specialistYield(eSpecialist, YIELD_FAITH));
	int iTourismYieldValue = (GC.getAI_CITIZEN_VALUE_CULTURE() * pPlayer->specialistYield(eSpecialist, YIELD_TOURISM));
	int iGoldenAgeYieldValue = (GC.getAI_CITIZEN_VALUE_CULTURE() * pPlayer->specialistYield(eSpecialist, YIELD_GOLDEN_AGE_POINTS));
	int iGPPYieldValue = pSpecialistInfo->getGreatPeopleRateChange() * 3; // TODO: un-hardcode this
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	// AI: Health is a positive yield; Disease is a negative yield.
	int iHealthYieldValue = GC.getAI_CITIZEN_VALUE_HEALTH() * pPlayer->specialistYield(eSpecialist, YIELD_HEALTH);
	int iDiseaseYieldValue = -(GC.getAI_CITIZEN_VALUE_HEALTH() * pPlayer->specialistYield(eSpecialist, YIELD_DISEASE));
#endif
	int iHappinessYieldValue = (m_pCity->GetPlayer()->isHalfSpecialistUnhappiness()) ? 5 : 0; // TODO: un-hardcode this
	iHappinessYieldValue = m_pCity->GetPlayer()->IsEmpireUnhappy() ? iHappinessYieldValue * 2 : iHappinessYieldValue; // TODO: un-hardcode this

	int iResourceValue = 0;
	/*for (auto &rinfo : pSpecialistInfo->GetResourceInfo())
	{
		if (pPlayer->MeetSpecialistResourceRequirement(rinfo))
		{
			//if lacking this resource(Fuzzy), multiply it
			int iNumResource = pPlayer->getNumResourceTotalCache(rinfo.m_eResource) - pPlayer->getNumResourceUsed(rinfo.m_eResource);
			iNumResource -= rinfo.m_iQuantity;
			if(iNumResource < 0) iResourceValue -= iNumResource * rinfo.m_iQuantity;
		}
	}*/

	bool bAvoidGrowth = IsAvoidGrowth();

	// City Focus
	CityAIFocusTypes eFocus = GetFocusType();
	if(eFocus == CITY_AI_FOCUS_TYPE_FOOD)
		iFoodYieldValue *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_PRODUCTION)
		iProductionYieldValue *= 3;
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	else if(eFocus == CITY_AI_FOCUS_TYPE_HEALTH)
	{
		iHealthYieldValue *= 3;
		iDiseaseYieldValue *= 3;
	}
#endif
	else if(eFocus == CITY_AI_FOCUS_TYPE_GOLD)
		iGoldYieldValue *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_SCIENCE)
		iScienceYieldValue *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_CULTURE)
	{
		iCultureYieldValue *= 3;
		iTourismYieldValue *= 2;
	}
	else if(eFocus == CITY_AI_FOCUS_TYPE_GOLD_GROWTH)
	{
		iFoodYieldValue *= 2;
		iGoldYieldValue *= 2;
	}
	else if(eFocus == CITY_AI_FOCUS_TYPE_PROD_GROWTH)
	{
		iFoodYieldValue *= 2;
		iProductionYieldValue *= 2;
	}
	else if(eFocus == CITY_AI_FOCUS_TYPE_FAITH)
	{
		iFaithYieldValue *= 3;
	}
	else if(eFocus == CITY_AI_FOCUS_TYPE_GREAT_PEOPLE)
	{
		iGPPYieldValue *= 3;
	}

	// Food can be worth less if we don't want to grow
	if(iExcessFoodTimes100 >= 0 && bAvoidGrowth)
	{
		// If we at least have enough Food to feed everyone, zero out the value of additional food
		iFoodYieldValue = 0;
	}
	// We want to grow here
	else
	{
		// If we have a non-default and non-food focus, only worry about getting to 0 food
		if(eFocus != NO_CITY_AI_FOCUS_TYPE && eFocus != CITY_AI_FOCUS_TYPE_FOOD && eFocus != CITY_AI_FOCUS_TYPE_PROD_GROWTH && eFocus != CITY_AI_FOCUS_TYPE_GOLD_GROWTH)
		{
			if(iExcessFoodTimes100 < 0)
			{
				iFoodYieldValue *= 8;
			}
			else
			{
				iFoodYieldValue /= 2;
			}
		}
		// If our surplus is not at least 2, really emphasize food plots
		else if(!bAvoidGrowth)
		{
			if(iExcessFoodTimes100 < 200)
			{
				iFoodYieldValue *= 8;
			}
			else if (eFocus != CITY_AI_FOCUS_TYPE_FOOD)
			{
				iFoodYieldValue /= 2;
			}
		}
	}

	if((eFocus == NO_CITY_AI_FOCUS_TYPE || eFocus == CITY_AI_FOCUS_TYPE_PROD_GROWTH || eFocus == CITY_AI_FOCUS_TYPE_GOLD_GROWTH) && !bAvoidGrowth && m_pCity->getPopulation() < 5)
	{
		iFoodYieldValue *= 4;
	}

	iValue += iFoodYieldValue;
	iValue += iProductionYieldValue;
	iValue += iGoldYieldValue;
	iValue += iScienceYieldValue;
	iValue += iCultureYieldValue;
	iValue += iFaithYieldValue;
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	iValue += iHealthYieldValue;
	iValue += iDiseaseYieldValue;
#endif
	iValue += iTourismYieldValue;
	iValue += iGoldenAgeYieldValue;
	iValue += iGPPYieldValue;
	iValue += iHappinessYieldValue;
	iValue += iResourceValue;

	return iValue;
}

/// SP_NEW_AI_CITIZEN_VALUE: the same specialist value from the Yields table (DefaultValue, and
/// ValueChangeWhenUnhappyMod while unhappy); great people points and the half-specialist bonuses
/// keep their classic weights.
int CvCityCitizens::GetSpecialistValueNew(SpecialistTypes eSpecialist, int iExcessFoodTimes100)
{
	CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
	if(pSpecialistInfo == NULL)
	{
		CvAssert(pSpecialistInfo);
		return 0;
	}

	CvPlayer* pPlayer = m_pCity->GetPlayer();
	const bool bAvoidGrowth = IsAvoidGrowth();
	const CityAIFocusTypes eFocus = GetFocusType();
	const int iFoodConsumptionBonus = (pPlayer->isHalfSpecialistFood()) ? 1 : 0;

	int aiYieldValue[NUM_YIELD_TYPES] = {0};
	for(int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
	{
		const YieldTypes eYield = (YieldTypes) iYield;
		CvYieldInfo* pYieldInfo = GC.getYieldInfo(eYield);
		if(pYieldInfo == NULL)
		{
			continue;
		}

		int iAmount = pPlayer->specialistYield(eSpecialist, eYield);
		if(eYield == YIELD_FOOD)
		{
			iAmount += iFoodConsumptionBonus;
		}

		int iWeight = pYieldInfo->GetDefaultValue();
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
		if((eYield == YIELD_HEALTH || eYield == YIELD_DISEASE) && iWeight == 0)
		{
			iWeight = GC.getAI_CITIZEN_VALUE_HEALTH();
		}
#endif
		int iValue = iWeight * iAmount;
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
		if(eYield == YIELD_DISEASE && iValue > 0)
		{
			iValue = -iValue;
		}
#endif
		if(bAvoidGrowth)
		{
			iValue = iValue * (100 + pYieldInfo->GetValueChangeWhenUnhappyMod()) / 100;
		}
		aiYieldValue[iYield] = iValue;
	}

	// City Focus
	if(eFocus == CITY_AI_FOCUS_TYPE_FOOD)
		aiYieldValue[YIELD_FOOD] *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_PRODUCTION)
		aiYieldValue[YIELD_PRODUCTION] *= 3;
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	else if(eFocus == CITY_AI_FOCUS_TYPE_HEALTH)
	{
		aiYieldValue[YIELD_HEALTH] *= 3;
		aiYieldValue[YIELD_DISEASE] *= 3;
	}
#endif
	else if(eFocus == CITY_AI_FOCUS_TYPE_GOLD)
		aiYieldValue[YIELD_GOLD] *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_SCIENCE)
		aiYieldValue[YIELD_SCIENCE] *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_CULTURE)
		aiYieldValue[YIELD_CULTURE] *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_FAITH)
		aiYieldValue[YIELD_FAITH] *= 3;
	else if(eFocus == CITY_AI_FOCUS_TYPE_GOLD_GROWTH)
	{
		aiYieldValue[YIELD_FOOD] *= 2;
		aiYieldValue[YIELD_GOLD] *= 2;
	}
	else if(eFocus == CITY_AI_FOCUS_TYPE_PROD_GROWTH)
	{
		aiYieldValue[YIELD_FOOD] *= 2;
		aiYieldValue[YIELD_PRODUCTION] *= 2;
	}

	int iValue = 0;
	for(int iYield = 0; iYield < NUM_YIELD_TYPES; iYield++)
	{
		iValue += aiYieldValue[iYield];
	}

	// Great people points and the half-specialist unhappiness bonus keep their classic weight
	iValue += pSpecialistInfo->getGreatPeopleRateChange() * 3;
	int iHappinessYieldValue = (pPlayer->isHalfSpecialistUnhappiness()) ? 5 : 0;
	iValue += pPlayer->IsEmpireUnhappy() ? iHappinessYieldValue * 2 : iHappinessYieldValue;

	return iValue;
}

/// Determine if eSpecialist is preferable to a default specialist, based on our focus
bool CvCityCitizens::IsBetterThanDefaultSpecialist(SpecialistTypes eSpecialist)
{
	CvSpecialistInfo* pSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
	CvAssertMsg(pSpecialistInfo, "Invalid specialist type when assigning citizens. Please send Anton your save file and version.");
	if(!pSpecialistInfo) return false; // Assumes that default specialist will work out

	SpecialistTypes eDefaultSpecialist = (SpecialistTypes) GC.getDEFAULT_SPECIALIST();
	CvSpecialistInfo* pDefaultSpecialistInfo = GC.getSpecialistInfo(eDefaultSpecialist);
	CvAssertMsg(pDefaultSpecialistInfo, "Invalid default specialist type when assigning citizens. Please send Anton your save file and version.");
	if(!pDefaultSpecialistInfo) return false;

	//antonjs: consider: deficient yield

	CityAIFocusTypes eFocus = GetFocusType();
	YieldTypes eYield = NO_YIELD;
	switch (eFocus)
	{
	case CITY_AI_FOCUS_TYPE_FOOD:
		eYield = YIELD_FOOD;
		break;
	case CITY_AI_FOCUS_TYPE_PRODUCTION:
		eYield = YIELD_PRODUCTION;
		break;
	case CITY_AI_FOCUS_TYPE_GOLD:
		eYield = YIELD_GOLD;
		break;
	case CITY_AI_FOCUS_TYPE_GREAT_PEOPLE:
		eYield = NO_YIELD;
		break;
	case CITY_AI_FOCUS_TYPE_SCIENCE:
		eYield = YIELD_SCIENCE;
		break;
	case CITY_AI_FOCUS_TYPE_CULTURE:
		eYield = YIELD_CULTURE;
		break;
	case CITY_AI_FOCUS_TYPE_PROD_GROWTH:
	case CITY_AI_FOCUS_TYPE_GOLD_GROWTH:
		eYield = YIELD_FOOD;
		break;
	case CITY_AI_FOCUS_TYPE_FAITH:
		eYield = YIELD_FAITH;
		break;
#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	case CITY_AI_FOCUS_TYPE_HEALTH:
		eYield = YIELD_HEALTH;
		break;
#endif
	default:
		eYield = NO_YIELD;
		break;
	}

	if (eYield == NO_YIELD)
		return true;

#if defined(MOD_API_UNIFIED_YIELDS_MORE)
	if (eFocus == CITY_AI_FOCUS_TYPE_HEALTH)
	{
		int iSpecialistNetHealth = pSpecialistInfo->getYieldChange(YIELD_HEALTH) - pSpecialistInfo->getYieldChange(YIELD_DISEASE);
		int iDefaultNetHealth = pDefaultSpecialistInfo->getYieldChange(YIELD_HEALTH) - pDefaultSpecialistInfo->getYieldChange(YIELD_DISEASE);
		return (iSpecialistNetHealth >= iDefaultNetHealth);
	}
#endif

	int iSpecialistYield = pSpecialistInfo->getYieldChange(eYield);
	int iDefaultSpecialistYield = pDefaultSpecialistInfo->getYieldChange(eYield);

	if (m_pCity->GetPlayer()->isHalfSpecialistUnhappiness() || m_pCity->GetPlayer()->isHalfSpecialistFood())
	{
		iSpecialistYield *= 2;
	}

	return (iSpecialistYield >= iDefaultSpecialistYield); // Unless default Specialist has strictly more, this Specialist is better
}

/// How many Citizens need to be given a job?
int CvCityCitizens::GetNumUnassignedCitizens() const
{
	return m_iNumUnassignedCitizens;
}

/// Changes how many Citizens need to be given a job
void CvCityCitizens::ChangeNumUnassignedCitizens(int iChange)
{
	m_iNumUnassignedCitizens += iChange;
	CvAssert(m_iNumUnassignedCitizens >= 0);
}

/// How many Citizens are working Plots?
int CvCityCitizens::GetNumCitizensWorkingPlots() const
{
	return m_iNumCitizensWorkingPlots;
}

/// Changes how many Citizens are working Plots
void CvCityCitizens::ChangeNumCitizensWorkingPlots(int iChange)
{
	m_iNumCitizensWorkingPlots += iChange;
}

/// Pick the best Plot to work from one of our unassigned pool
bool CvCityCitizens::DoAddBestCitizenFromUnassigned()
{
	// We only assign the unassigned here, folks
	if (GetNumUnassignedCitizens() == 0)
	{
		return false;
	}

	// The city's surplus food cannot change while this search runs, so read it once
	const int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);

	// First Specialist Pass
	int iSpecialistValue = 0;
	SpecialistTypes eBestSpecialist = NO_SPECIALIST;
	BuildingTypes eBestSpecialistBuilding = NO_BUILDING;
	bool bSpecialistSearched = false;

	if (!IsNoAutoAssignSpecialists())
	{
		if (MOD_SP_SPECIALIST_AI_BY_TYPE)
		{
			// Specialist slots belong to the City, so the best slot is searched per Specialist TYPE
			// and DoAddSpecialist() resolves the building that supplies it.
			eBestSpecialist = GetAIBestSpecialist(iSpecialistValue);
			bSpecialistSearched = true;
		}
		else
		{
			eBestSpecialistBuilding = GetAIBestSpecialistBuilding(iSpecialistValue, iExcessFoodTimes100);
			if (eBestSpecialistBuilding != NO_BUILDING)
			{
				CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBestSpecialistBuilding);
				if (pkBuildingInfo)
				{
					eBestSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();
				}
			}
		}
	}

	bool bBetterThanSlacker = false;
	if (eBestSpecialist != NO_SPECIALIST)
	{
		// Must not be worse than a default Specialist for our focus!
		if (IsBetterThanDefaultSpecialist(eBestSpecialist))
		{
			bBetterThanSlacker = true;
		}
	}

	int iBestPlotValue = 0;
	CvPlot* pBestPlot = GetBestCityPlotWithValue(iBestPlotValue, /*bBest*/ true, /*bWorked*/ false, iExcessFoodTimes100);

	bool bSpecialistBetterThanPlot = (eBestSpecialist != NO_SPECIALIST && iSpecialistValue >= iBestPlotValue);

	// Is there a Specialist we can assign?
	if (bSpecialistBetterThanPlot && bBetterThanSlacker)
	{
		if (MOD_SP_SPECIALIST_AI_BY_TYPE)
		{
			DoAddSpecialist(eBestSpecialist, /*bForced*/ false);
		}
		else
		{
			DoAddSpecialistToBuilding(eBestSpecialistBuilding, /*bForced*/ false);
		}
		return true;
	}
	// Found a Valid Plot to place a guy?
	else if (!bSpecialistBetterThanPlot && pBestPlot != NULL)
	{
		// Now assign the guy to the best possible Plot
		SetWorkingPlot(pBestPlot, true);
		return true;
	}
	// No Valid Plots left - and no good specialists
	else
	{
		CvPlayer* pOwner = &GET_PLAYER(GetOwner());
		CvAssertMsg(pOwner, "Could not find owner of city when assigning citizens. Please send Anton your save file and version.");

		// Assign a cool Specialist! Only do this for AI players, or humans who do not have manual specialist control set
		if (pOwner)
		{
			if (!GET_PLAYER(GetOwner()).isHuman() || !IsNoAutoAssignSpecialists())
			{
				if (MOD_SP_SPECIALIST_AI_BY_TYPE)
				{
					// The first pass already ran the search unless auto-assign is turned off
					SpecialistTypes eFallbackSpecialist = eBestSpecialist;
					if (!bSpecialistSearched)
					{
						eFallbackSpecialist = GetAIBestSpecialist(iSpecialistValue);
					}

					if(eFallbackSpecialist != NO_SPECIALIST)
					{
						// Must not be worse than a default Specialist for our focus!
						if (IsBetterThanDefaultSpecialist(eFallbackSpecialist))
						{
							DoAddSpecialist(eFallbackSpecialist, false);
							return true;
						}
					}
				}
				else
				{
					BuildingTypes eBestBuilding = GetAIBestSpecialistBuilding(iSpecialistValue, iExcessFoodTimes100);
					if(eBestBuilding != NO_BUILDING)
					{
						CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBestBuilding);
						if(pkBuildingInfo)
						{
							SpecialistTypes eSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();
							// Must not be worse than a default Specialist for our focus!
							if (IsBetterThanDefaultSpecialist(eSpecialist))
							{
								DoAddSpecialistToBuilding(eBestBuilding, false);
								return true;
							}
						}
					}
				}
			}
		}

		// Default Specialist if we can't do anything else
		ChangeNumDefaultSpecialists(1);
	}

	return false;
}

/// Pick the worst Plot to stop working
bool CvCityCitizens::DoRemoveWorstCitizen(bool bRemoveForcedStatus, SpecialistTypes eDontChangeSpecialist, int iCurrentCityPopulation)
{
	if (iCurrentCityPopulation == -1)
	{
#if defined(MOD_GLOBAL_CITY_AUTOMATON_WORKERS)
		iCurrentCityPopulation = GetCity()->getPopulation(true);
#else
		iCurrentCityPopulation = GetCity()->getPopulation();
#endif
	}

	// Are all of our guys already not working Plots?
#if defined(MOD_GLOBAL_CITY_AUTOMATON_WORKERS)
	if(GetNumUnassignedCitizens() == GetCity()->getPopulation(true))
#else
	if(GetNumUnassignedCitizens() == GetCity()->getPopulation())
#endif
	{
		return false;
	}

	// Find default Specialist to pull off, if there is one
	if(GetNumDefaultSpecialists() > 0)
	{
		// Do we either have unforced default specialists we can remove?
		if(GetNumDefaultSpecialists() > GetNumForcedDefaultSpecialists())
		{
			ChangeNumDefaultSpecialists(-1);
			return true;
		}
		if(GetNumDefaultSpecialists() > iCurrentCityPopulation)
		{
			ChangeNumForcedDefaultSpecialists(-1);
			ChangeNumDefaultSpecialists(-1);
			return true;
		}
	}

	// No Default Specialists, remove a working Pop, if there is one
	int iWorstPlotValue = 0;
	CvPlot* pWorstPlot = GetBestCityPlotWithValue(iWorstPlotValue, /*bBest*/ false, /*bWorked*/ true);

	if(pWorstPlot != NULL)
	{
		SetWorkingPlot(pWorstPlot, false);

		// If we were force-working this Plot, turn it off
		if(bRemoveForcedStatus)
		{
			if(IsForcedWorkingPlot(pWorstPlot))
			{
				SetForcedWorkingPlot(pWorstPlot, false);
			}
		}

		return true;
	}
	// Have to resort to pulling away a good Specialist
	else
	{
		if(DoRemoveWorstSpecialist(eDontChangeSpecialist))
		{
			return true;
		}
	}

	return false;
}

/// Find a Plot the City is either working or not, and the best/worst value for it - this function does "double duty" depending on what the user wants to find
CvPlot* CvCityCitizens::GetBestCityPlotWithValue(int& iValue, bool bWantBest, bool bWantWorked)
{
	const int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);
	return GetBestCityPlotWithValue(iValue, bWantBest, bWantWorked, iExcessFoodTimes100);
}

/// Same as above, with the city's excess food hoisted by the caller: every candidate Plot is
/// valued against the same surplus.
CvPlot* CvCityCitizens::GetBestCityPlotWithValue(int& iValue, bool bWantBest, bool bWantWorked, int iExcessFoodTimes100)
{
	bool bPlotForceWorked;

	int iBestPlotValue = -1;
	int iBestPlotID = -1;

	CvPlot* pLoopPlot;

	// Look at all workable Plots
#if defined(MOD_GLOBAL_CITY_WORKING)
	for(int iPlotLoop = 0; iPlotLoop < GetCity()->GetNumWorkablePlots(); iPlotLoop++)
#else
	for(int iPlotLoop = 0; iPlotLoop < NUM_CITY_PLOTS; iPlotLoop++)
#endif
	{
		if(iPlotLoop != CITY_HOME_PLOT)
		{
			pLoopPlot = GetCityPlotFromIndex(iPlotLoop);

			if(pLoopPlot != NULL)
			{
				// Is this a Plot this City controls?
				if(pLoopPlot->getWorkingCity() != NULL && pLoopPlot->getWorkingCity()->GetID() == GetCity()->GetID())
				{
					// Working the Plot and wanting to work it, or Not working it and wanting to find one to work?
					if((IsWorkingPlot(pLoopPlot) && bWantWorked) ||
					        (!IsWorkingPlot(pLoopPlot) && !bWantWorked))
					{
						// Working the Plot or CAN work the Plot?
						if(bWantWorked || IsCanWork(pLoopPlot))
						{
							iValue = GetPlotValue(pLoopPlot, bWantBest, iExcessFoodTimes100);

							bPlotForceWorked = IsForcedWorkingPlot(pLoopPlot);

							if(bPlotForceWorked)
							{
								// Looking for best, unworked Plot: Forced plots are FIRST to be picked
								if(bWantBest && !bWantWorked)
								{
									iValue += 10000;
								}
								// Looking for worst, worked Plot: Forced plots are LAST to be picked, so make it's value incredibly high
								if(!bWantBest && bWantWorked)
								{
									iValue += 10000;
								}
							}

							if(iBestPlotValue == -1 ||							// First Plot?
							        (bWantBest && iValue > iBestPlotValue) ||		// Best Plot so far?
							        (!bWantBest && iValue < iBestPlotValue))			// Worst Plot so far?
							{
								iBestPlotValue = iValue;
								iBestPlotID = iPlotLoop;
							}
						}
					}
				}
			}
		}
	}

	// Passed in by reference
	iValue = iBestPlotValue;

	if(iBestPlotID == -1)
	{
		return NULL;
	}

	return GetCityPlotFromIndex(iBestPlotID);
}

/// Optimize our Citizen Placement
void CvCityCitizens::DoReallocateCitizens()
{
	// Make sure we don't have more forced working plots than we have citizens working.  If so, clean it up before reallocating
	DoValidateForcedWorkingPlots();

	// Remove all of the allocated guys
	{
		AI_PERF_FORMAT_NESTED("City-AI-perf.csv", ("CvCityCitizens::DoRealloc_RemoveCitizens, Turn %03d, %s, %s", GC.getGame().getElapsedGameTurns(), m_pCity->GetPlayer()->getCivilizationShortDescription(), m_pCity->getName().c_str()) );
		int iNumCitizensToRemove = GetNumCitizensWorkingPlots();
		for(int iWorkerLoop = 0; iWorkerLoop < iNumCitizensToRemove; iWorkerLoop++)
		{
			DoRemoveWorstCitizen();
		}
	}

	{
		AI_PERF_FORMAT_NESTED("City-AI-perf.csv", ("CvCityCitizens::DoRealloc_RemoveSpecialists, Turn %03d, %s, %s", GC.getGame().getElapsedGameTurns(), m_pCity->GetPlayer()->getCivilizationShortDescription(), m_pCity->getName().c_str()) );
		int iSpecialistLoop;

		// Remove Non-Forced Specialists in Buildings
		int iNumSpecialistsToRemove;
		const std::vector<BuildingTypes>& aOwnedBuildings = GetCity()->GetCityBuildings()->GetOwnedBuildings();
		for(size_t iBuildingLoop = 0; iBuildingLoop < aOwnedBuildings.size(); iBuildingLoop++)
		{
			const BuildingTypes eBuilding = aOwnedBuildings[iBuildingLoop];

			iNumSpecialistsToRemove = GetNumSpecialistsInBuilding(eBuilding) - GetNumForcedSpecialistsInBuilding(eBuilding);	// Don't include Forced guys

			// Loop through guys to remove (if there are any)
			for(iSpecialistLoop = 0; iSpecialistLoop < iNumSpecialistsToRemove; iSpecialistLoop++)
			{
				DoRemoveSpecialistFromBuilding(eBuilding, /*bForced*/ false);
			}
		}

		// Remove Default Specialists
		int iNumDefaultsToRemove = GetNumDefaultSpecialists() - GetNumForcedDefaultSpecialists();
		for(iSpecialistLoop = 0; iSpecialistLoop < iNumDefaultsToRemove; iSpecialistLoop++)
		{
			ChangeNumDefaultSpecialists(-1);
		}
	}



	// Now put all of the unallocated guys back
	{
		AI_PERF_FORMAT_NESTED("City-AI-perf.csv", ("CvCityCitizens::DoRealloc_ReAddCitizens, Turn %03d, %s, %s", GC.getGame().getElapsedGameTurns(), m_pCity->GetPlayer()->getCivilizationShortDescription(), m_pCity->getName().c_str()) );
		int iNumToAllocate = GetNumUnassignedCitizens();
		for(int iUnallocatedLoop = 0; iUnallocatedLoop < iNumToAllocate; iUnallocatedLoop++)
		{
			DoAddBestCitizenFromUnassigned();
		}
	}

	// do a single update, but treat player happiness as constant
	m_pCity->UpdateAllNonPlotYields();
}

/// SP_CITIZEN_REALLOC_PLANNED: same assignment as DoReallocateCitizens(), but the assignment is
/// planned first and only the differences are applied to the City. A City whose citizens are
/// already where they belong therefore costs a few dozen comparisons instead of a full
/// "unassign everybody, then assign everybody again" pass.
void CvCityCitizens::DoReallocateCitizensPlanned()
{
	DoValidateForcedWorkingPlots();

	CvCity* pCity = GetCity();
	CvCityBuildings* pBuildings = pCity->GetCityBuildings();

#if defined(MOD_GLOBAL_CITY_AUTOMATON_WORKERS)
	const int iPopulation = pCity->getPopulation(true);
#else
	const int iPopulation = pCity->getPopulation();
#endif

	const int iNumSpecialistTypes = GC.getNumSpecialistInfos();
	const SpecialistTypes eDefaultSpecialist = (SpecialistTypes) GC.getDEFAULT_SPECIALIST();

	// Forced Specialists are never removed, so every plan keeps them where they are
	std::vector<int> aiForcedSpecialists(iNumSpecialistTypes, 0);
	int iNumForced = 0;
	{
		const std::vector<BuildingTypes>& aOwnedBuildings = pBuildings->GetOwnedBuildings();
		for(size_t iBuildingLoop = 0; iBuildingLoop < aOwnedBuildings.size(); iBuildingLoop++)
		{
			const BuildingTypes eBuilding = aOwnedBuildings[iBuildingLoop];
			CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
			if(pkBuildingInfo == NULL)
			{
				continue;
			}

			const SpecialistTypes eSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();
			if(eSpecialist == NO_SPECIALIST)
			{
				continue;
			}

			const int iForced = GetNumForcedSpecialistsInBuilding(eBuilding);
			if(iForced > 0)
			{
				aiForcedSpecialists[eSpecialist] += iForced;
				iNumForced += iForced;
			}
		}
	}
	iNumForced += GetNumForcedDefaultSpecialists();

	// Citizens this pass has to place (the forced ones stay assigned). Reduced below when the
	// existing specialists have to be kept.
	int iCitizensToPlace = iPopulation - iNumForced;

	// ---- 1. Value every candidate once ----
	// Nothing moves before the plan is applied, so the city's excess food is read once here
	// instead of once per Plot and once per Specialist type.
	const int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);

	// The values are computed before anything moves. GetPlotValue() and GetSpecialistValue() read
	// the city's live food rate, which does change as citizens are reassigned, so this plan can
	// differ slightly from the classical search, which re-values after every assignment.
#if defined(MOD_GLOBAL_CITY_WORKING)
	const int iNumPlotIndices = pCity->GetNumWorkablePlots();
#else
	const int iNumPlotIndices = NUM_CITY_PLOTS;
#endif

	std::vector<int> aiPlotValue(iNumPlotIndices, 0);
	std::vector<CvPlot*> apPlots(iNumPlotIndices, NULL);
	std::vector<char> abPlotUsable(iNumPlotIndices, 0);
	std::vector<char> abPlotPlanned(iNumPlotIndices, 0);

	for(int iPlotLoop = 0; iPlotLoop < iNumPlotIndices; iPlotLoop++)
	{
		if(iPlotLoop == CITY_HOME_PLOT)
		{
			continue;
		}

		CvPlot* pPlot = GetCityPlotFromIndex(iPlotLoop);
		if(pPlot == NULL)
		{
			continue;
		}

		// Only Plots this City controls can be worked (this is what the classic search checks)
		if(pPlot->getWorkingCity() == NULL || pPlot->getWorkingCity()->GetID() != pCity->GetID())
		{
			continue;
		}

		if(!IsCanWork(pPlot))
		{
			continue;
		}

		int iValue = GetPlotValue(pPlot, /*bUseAllowGrowthFlag*/ true, iExcessFoodTimes100);
		if(IsForcedWorkingPlot(pPlot))
		{
			// Forced Plots are picked first, exactly like the +10000 in GetBestCityPlotWithValue()
			iValue += 10000;
		}

		apPlots[iPlotLoop] = pPlot;
		aiPlotValue[iPlotLoop] = iValue;
		abPlotUsable[iPlotLoop] = 1;
	}

	std::vector<int> aiSpecialistValue(iNumSpecialistTypes, 0);
	std::vector<int> aiSpecialistRawValue(iNumSpecialistTypes, 0);
	std::vector<char> abSpecialistUsable(iNumSpecialistTypes, 0);
	std::vector<int> aiSpecialistPlanned(iNumSpecialistTypes, 0);

	// With specialist auto-assignment off the classical path never sheds a specialist: it only
	// stops looking for new ones. Keep every non-forced specialist the city already has and hand
	// out the remaining citizens, otherwise a city with every plot taken would drop its whole
	// specialist staff on each such turn.
	if(IsNoAutoAssignSpecialists())
	{
		for(int iSpecialistLoop = 0; iSpecialistLoop < iNumSpecialistTypes; iSpecialistLoop++)
		{
			if(iSpecialistLoop == (int) eDefaultSpecialist)
			{
				continue;
			}

			const SpecialistTypes eSpecialist = (SpecialistTypes) iSpecialistLoop;
			const int iKept = GetSpecialistCount(eSpecialist) - aiForcedSpecialists[iSpecialistLoop];
			if(iKept > 0)
			{
				aiSpecialistPlanned[iSpecialistLoop] = iKept;
				iCitizensToPlace -= iKept;
			}
		}

		if(iCitizensToPlace < 0)
		{
			iCitizensToPlace = 0;
		}
	}

	if(!IsNoAutoAssignSpecialists())
	{
		for(int iSpecialistLoop = 0; iSpecialistLoop < iNumSpecialistTypes; iSpecialistLoop++)
		{
			if(iSpecialistLoop == (int) eDefaultSpecialist)
			{
				continue;
			}

			const SpecialistTypes eSpecialist = (SpecialistTypes) iSpecialistLoop;
			const int iSlots = pCity->GetMaxSpecialistCount(eSpecialist);
			if(iSlots <= 0)
			{
				continue;
			}

			const int iValue = GetSpecialistValue(eSpecialist, iExcessFoodTimes100);

			// Same bias the classical search applies. SP_SPECIALIST_AI_BY_TYPE ranks the TYPES from
			// the City slot inventory; otherwise the ranking follows GetAIBestSpecialistBuilding()
			// and reads the slot count of the best building that offers this type.
			int iBias = 0;
			if(MOD_SP_SPECIALIST_AI_BY_TYPE)
			{
				iBias = ((iSlots - 1) * iValue * 10) / 100;
			}
			else
			{
				const int iBuildingSlots = GetMaxSpecialistSlotsInBuildingsForType(eSpecialist);
				if(iBuildingSlots <= 0)
				{
					// The classical ranking only sees slots that come from buildings
					continue;
				}

				iBias = ((iBuildingSlots - 1) * iValue * 10) / 100;
			}

			aiSpecialistRawValue[iSpecialistLoop] = iValue;
			aiSpecialistValue[iSpecialistLoop] = iValue + iBias;
			abSpecialistUsable[iSpecialistLoop] = 1;
		}
	}

	const bool bMayAssignSpecialist =
		!GET_PLAYER(GetOwner()).isHuman() || !IsNoAutoAssignSpecialists();

	int iNumPlannedSlackers = 0;

	// ---- 2b. Pull every non-forced citizen back into the pool ----
	// The plan is then seated from the citizens the city really has: the seat count it used to
	// compute up front (population minus forced) can differ by one when a city-center citizen or
	// a stale forced-default marker is in play, which left citizens unemployed next to empty
	// planned plots. Valuing each plot and specialist stays once per city (the expensive part).
	for(int iPlotLoop = 0; iPlotLoop < iNumPlotIndices; iPlotLoop++)
	{
		if(iPlotLoop == CITY_HOME_PLOT)
		{
			continue;
		}

		CvPlot* pPlot = GetCityPlotFromIndex(iPlotLoop);
		if(pPlot != NULL && IsWorkingPlot(pPlot))
		{
			SetWorkingPlot(pPlot, false);
		}
	}

	for(int iSpecialistLoop = 0; iSpecialistLoop < iNumSpecialistTypes; iSpecialistLoop++)
	{
		if(iSpecialistLoop == (int) eDefaultSpecialist)
		{
			continue;
		}

		const SpecialistTypes eSpecialist = (SpecialistTypes) iSpecialistLoop;
		int iToRemove = GetSpecialistCount(eSpecialist) - aiForcedSpecialists[iSpecialistLoop];
		if(iToRemove <= 0)
		{
			continue;
		}

		const std::vector<BuildingTypes>& aOwnedBuildings = pBuildings->GetOwnedBuildings();
		for(size_t iBuildingLoop = 0; iBuildingLoop < aOwnedBuildings.size() && iToRemove > 0; iBuildingLoop++)
		{
			const BuildingTypes eBuilding = aOwnedBuildings[iBuildingLoop];
			CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
			if(pkBuildingInfo == NULL || (SpecialistTypes) pkBuildingInfo->GetSpecialistType() != eSpecialist)
			{
				continue;
			}

			int iRemovable = GetNumSpecialistsInBuilding(eBuilding) - GetNumForcedSpecialistsInBuilding(eBuilding);
			while(iRemovable > 0 && iToRemove > 0)
			{
				DoRemoveSpecialistFromBuilding(eBuilding, /*bForced*/ false);
				iRemovable--;
				iToRemove--;
			}
		}

		while(iToRemove > 0 && DoRemoveSpecialist(eSpecialist, /*bForced*/ false))
		{
			iToRemove--;
		}
	}

	const int iNumUnforcedDefault = GetNumDefaultSpecialists() - GetNumForcedDefaultSpecialists();
	if(iNumUnforcedDefault > 0)
	{
		ChangeNumDefaultSpecialists(-iNumUnforcedDefault);
	}

	// What the city really has to hand out; the plan seats exactly this many citizens.
	iCitizensToPlace = GetNumUnassignedCitizens();


	// ---- 2. Greedy plan, decision order identical to DoAddBestCitizenFromUnassigned() ----
	for(int iCitizen = 0; iCitizen < iCitizensToPlace; iCitizen++)
	{
		SpecialistTypes eBestSpecialist = NO_SPECIALIST;
		int iBestSpecialistValue = -1;
		for(int iSpecialistLoop = 0; iSpecialistLoop < iNumSpecialistTypes; iSpecialistLoop++)
		{
			if(!abSpecialistUsable[iSpecialistLoop])
			{
				continue;
			}

			const SpecialistTypes eSpecialist = (SpecialistTypes) iSpecialistLoop;
			const int iAssigned = aiForcedSpecialists[iSpecialistLoop] + aiSpecialistPlanned[iSpecialistLoop];

			// Same two limits IsCanAddSpecialist() enforces
			if(iAssigned >= pCity->GetMaxSpecialistCount(eSpecialist) || iAssigned >= iPopulation)
			{
				continue;
			}

			if(aiSpecialistValue[iSpecialistLoop] > iBestSpecialistValue)
			{
				iBestSpecialistValue = aiSpecialistValue[iSpecialistLoop];
				eBestSpecialist = eSpecialist;
			}
		}

		int iBestPlotIndex = -1;
		int iBestPlotValue = -1;
		for(int iPlotLoop = 0; iPlotLoop < iNumPlotIndices; iPlotLoop++)
		{
			if(!abPlotUsable[iPlotLoop] || abPlotPlanned[iPlotLoop])
			{
				continue;
			}

			if(aiPlotValue[iPlotLoop] > iBestPlotValue)
			{
				iBestPlotValue = aiPlotValue[iPlotLoop];
				iBestPlotIndex = iPlotLoop;
			}
		}

		const bool bSpecialistExists = (eBestSpecialist != NO_SPECIALIST);
		const bool bBetterThanSlacker = bSpecialistExists && IsBetterThanDefaultSpecialist(eBestSpecialist);
		// With no Plot left GetBestCityPlotWithValue() reports -1, which any Specialist beats
		const int iBestPlotValueOrMinusOne = (iBestPlotIndex >= 0) ? iBestPlotValue : -1;
		const bool bSpecialistBetterThanPlot =
			bSpecialistExists && aiSpecialistRawValue[eBestSpecialist] >= iBestPlotValueOrMinusOne;

		if(bSpecialistBetterThanPlot && bBetterThanSlacker)
		{
			aiSpecialistPlanned[eBestSpecialist]++;
		}
		else if(!bSpecialistBetterThanPlot && iBestPlotIndex >= 0)
		{
			abPlotPlanned[iBestPlotIndex] = 1;
		}
		else if(bMayAssignSpecialist && bBetterThanSlacker)
		{
			// Parity with the fallback branch of DoAddBestCitizenFromUnassigned(): a Specialist that
			// beats the remaining Plots is taken here; one that loses to a slacker is not.
			aiSpecialistPlanned[eBestSpecialist]++;
		}
		else
		{
			iNumPlannedSlackers++;
		}
	}

	// ---- 3. Seat the plan ----
	for(int iPlotLoop = 0; iPlotLoop < iNumPlotIndices; iPlotLoop++)
	{
		if(!abPlotPlanned[iPlotLoop])
		{
			continue;
		}

		SetWorkingPlot(apPlots[iPlotLoop], true);
	}

	for(int iSpecialistLoop = 0; iSpecialistLoop < iNumSpecialistTypes; iSpecialistLoop++)
	{
		if(iSpecialistLoop == (int) eDefaultSpecialist)
		{
			continue;
		}

		const SpecialistTypes eSpecialist = (SpecialistTypes) iSpecialistLoop;
		const int iTarget = aiForcedSpecialists[iSpecialistLoop] + aiSpecialistPlanned[iSpecialistLoop];
		for(int iToAdd = iTarget - GetSpecialistCount(eSpecialist); iToAdd > 0; iToAdd--)
		{
			DoAddSpecialist(eSpecialist, /*bForced*/ false);
		}
	}

	// What the plan did not seat stays unemployed, and this is the count the city actually has.
	const int iLeftUnassigned = GetNumUnassignedCitizens();
	if(iLeftUnassigned > 0)
	{
		ChangeNumDefaultSpecialists(iLeftUnassigned);
	}

	CvAssertMsg(GetNumUnassignedCitizens() == 0, "Planned reallocation left citizens without a job");

	// Release builds drop the assert above, so the same check is repeated behind a switch: a plan
	// that cannot be applied leaves citizens unassigned, which silently loses yields.
	if(MOD_SP_CITIZEN_REALLOC_AUDIT && GetNumUnassignedCitizens() != 0)
	{
		CUSTOMLOG("Planned citizen reallocation left %d unassigned citizens in city %d (player %d)",
			GetNumUnassignedCitizens(), pCity->GetID(), GetOwner());
	}

	// do a single update, but treat player happiness as constant
	m_pCity->UpdateAllNonPlotYields();

	// Planned reallocation moved citizens and specialists around, so the cached per-turn
	// yield averages are stale
	pCity->GetCityStrategyAI()->InvalidateYieldAverages();
}



///////////////////////////////////////////////////
// Worked Plots
///////////////////////////////////////////////////



/// Is our City working a CvPlot?
bool CvCityCitizens::IsWorkingPlot(const CvPlot* pPlot) const
{
	int iIndex;

	iIndex = GetCityIndexFromPlot(pPlot);

	if(iIndex != -1)
	{
		return m_pabWorkingPlot[iIndex];
	}

	return false;
}

/// Tell a City to start or stop working a Plot.  Citizens will go to/from the Unassigned Pool if the 3rd argument is true
void CvCityCitizens::SetWorkingPlot(CvPlot* pPlot, bool bNewValue, bool bUseUnassignedPool)
{
	int iI;

	int iIndex = GetCityIndexFromPlot(pPlot);

	CvAssertMsg(iIndex >= 0, "iIndex expected to be >= 0");
#if defined(MOD_GLOBAL_CITY_WORKING)
	CvAssertMsg(iIndex < GetCity()->GetNumWorkablePlots(), "iIndex expected to be < NUM_CITY_PLOTS");

	if(IsWorkingPlot(pPlot) != bNewValue && iIndex >= 0 && iIndex < GetCity()->GetNumWorkablePlots())
#else
	CvAssertMsg(iIndex < NUM_CITY_PLOTS, "iIndex expected to be < NUM_CITY_PLOTS");

	if(IsWorkingPlot(pPlot) != bNewValue && iIndex >= 0 && iIndex < NUM_CITY_PLOTS)
#endif
	{
		m_pabWorkingPlot[iIndex] = bNewValue;

		// The worked plot set changed, so the cached per-turn yield averages are stale
		GetCity()->GetCityStrategyAI()->InvalidateYieldAverages();

		// Don't look at the center Plot of a City, because we always work it for free
		if(iIndex != CITY_HOME_PLOT)
		{
			// Alter the count of Plots being worked by Citizens
			if(bNewValue)
			{
				ChangeNumCitizensWorkingPlots(1);

				if(bUseUnassignedPool)
				{
					ChangeNumUnassignedCitizens(-1);
				}
			}
			else
			{
				ChangeNumCitizensWorkingPlots(-1);

				if(bUseUnassignedPool)
				{
					ChangeNumUnassignedCitizens(1);
				}
			}
		}

		if(pPlot != NULL)
		{
			// investigate later
			//CvAssertMsg(pPlot->getWorkingCity() == GetCity(), "WorkingCity is expected to be this");

			// Now working pPlot
			if(IsWorkingPlot(pPlot))
			{

				for(iI = 0; iI < NUM_YIELD_TYPES; iI++)
				{
					GetCity()->ChangeBaseYieldRateFromTerrain(((YieldTypes)iI), pPlot->getYield((YieldTypes)iI));
				}

				if (iIndex != CITY_HOME_PLOT)
				{
					if (!pPlot->isEffectiveOwner(m_pCity))
						pPlot->setWorkingCityOverride(m_pCity);

					if (pPlot->getTerrainType() != NO_TERRAIN)
					{
						GetCity()->ChangeNumTerrainWorked(pPlot->getTerrainType(), 1);

						if (pPlot->getFeatureType() == NO_FEATURE && !pPlot->isHills())
						{
							GetCity()->ChangeNumFeaturelessTerrainWorked(pPlot->getTerrainType(), 1);
						}
		
					}
					if (pPlot->getFeatureType() != NO_FEATURE)
					{
						GetCity()->ChangeNumFeatureWorked(pPlot->getFeatureType(), 1);
					}

#if defined(MOD_IMPROVEMENT_FUNCTION)
					if (MOD_IMPROVEMENT_FUNCTION)
					{
						if (pPlot->getImprovementType() != NO_IMPROVEMENT && !pPlot->IsImprovementPillaged())
						{
							GetCity()->ChangeNumImprovementWorked(pPlot->getImprovementType(), 1);
						}

					}
#endif
				}
#if defined(MOD_CHANGE_RESOURCE_LINK_AFTER_ALTER_PLOT)
				ResourceTypes eResourceType = pPlot->getResourceType();
				if(MOD_CHANGE_RESOURCE_LINK_AFTER_ALTER_PLOT && eResourceType != NO_RESOURCE && pPlot->GetResourceLinkedCity() != m_pCity)
				{
					pPlot->SetResourceLinkedCity(NULL);
					pPlot->SetResourceLinkedCity(m_pCity, eResourceType);
				}
#endif
			}
			// No longer working pPlot
			else
			{
	
				for(iI = 0; iI < NUM_YIELD_TYPES; iI++)
				{
					GetCity()->ChangeBaseYieldRateFromTerrain(((YieldTypes)iI), -pPlot->getYield((YieldTypes)iI));
				}

				if (iIndex != CITY_HOME_PLOT)
				{
					if (pPlot->getTerrainType() != NO_TERRAIN)
					{
						GetCity()->ChangeNumTerrainWorked(pPlot->getTerrainType(), -1);

						if (pPlot->getFeatureType() == NO_FEATURE && !pPlot->isHills())
						{
							GetCity()->ChangeNumFeaturelessTerrainWorked(pPlot->getTerrainType(), -1);
						}
					}
					if (pPlot->getFeatureType() != NO_FEATURE)
					{
						GetCity()->ChangeNumFeatureWorked(pPlot->getFeatureType(), -1);
					}

#if defined(MOD_IMPROVEMENT_FUNCTION)
					if (MOD_IMPROVEMENT_FUNCTION)
					{
						if (pPlot->getImprovementType() != NO_IMPROVEMENT && !pPlot->IsImprovementPillaged())
						{
							GetCity()->ChangeNumImprovementWorked(pPlot->getImprovementType(), -1);
						}

					}
#endif
				}
		
			}
		}

		m_pCity->UpdateAllNonPlotYields();

		if(GetCity()->isCitySelected())
		{
			GC.GetEngineUserInterface()->setDirty(CityInfo_DIRTY_BIT, true);
			//GC.GetEngineUserInterface()->setDirty(InfoPane_DIRTY_BIT, true );
			GC.GetEngineUserInterface()->setDirty(CityScreen_DIRTY_BIT, true);
			GC.GetEngineUserInterface()->setDirty(ColoredPlots_DIRTY_BIT, true);
		}

		GC.GetEngineUserInterface()->setDirty(CityInfo_DIRTY_BIT, true);
	}
}

/// Tell City to work a Plot, pulling a Citizen from the worst location we can
void CvCityCitizens::DoAlterWorkingPlot(int iIndex)
{
	CvAssertMsg(iIndex >= 0, "iIndex expected to be >= 0");
#if defined(MOD_GLOBAL_CITY_WORKING)
	CvAssertMsg(iIndex < GetCity()->GetNumWorkablePlots(), "iIndex expected to be < NUM_CITY_PLOTS");
#else
	CvAssertMsg(iIndex < NUM_CITY_PLOTS, "iIndex expected to be < NUM_CITY_PLOTS");
#endif

	// Clicking ON the city "resets" it to default setup
	if(iIndex == CITY_HOME_PLOT)
	{
		CvPlot* pLoopPlot;

		// If we've forced any plots to be worked, reset them to the normal state
#if defined(MOD_GLOBAL_CITY_WORKING)
		for(int iPlotLoop = 0; iPlotLoop < GetCity()->GetNumWorkablePlots(); iPlotLoop++)
#else
		for(int iPlotLoop = 0; iPlotLoop < NUM_CITY_PLOTS; iPlotLoop++)
#endif
		{
			if(iPlotLoop != CITY_HOME_PLOT)
			{
				pLoopPlot = GetCityPlotFromIndex(iPlotLoop);

				if(pLoopPlot != NULL)
				{
					if(IsForcedWorkingPlot(pLoopPlot))
					{
						SetForcedWorkingPlot(pLoopPlot, false);
					}
				}
			}
		}

		// Reset Forced Default Specialists
		ChangeNumForcedDefaultSpecialists(-GetNumForcedDefaultSpecialists());

		DoReallocateCitizens();
	}
	else
	{
		CvPlot* pPlot = GetCityPlotFromIndex(iIndex);

		if(pPlot != NULL)
		{
			if(pPlot->getWorkingCity() != m_pCity)
			{
				pPlot->getWorkingCity()->GetCityCitizens()->SetForcedWorkingPlot(pPlot,false);
			}
			if(IsCanWork(pPlot))
			{
//				GetCity()->setCitizensAutomated(false);

				// If we're already working the Plot, then take the guy off and turn him into a Default Specialist
				if(IsWorkingPlot(pPlot))
				{
					SetWorkingPlot(pPlot, false);
					SetForcedWorkingPlot(pPlot, false);
					ChangeNumDefaultSpecialists(1);
					ChangeNumForcedDefaultSpecialists(1);
				}
				// Player picked a new Plot to work
				else
				{
					// Pull from the Default Specialist pool, if possible
					if(GetNumDefaultSpecialists() > 0)
					{
						ChangeNumDefaultSpecialists(-1);
						// Player is forcibly telling city to work a plot, so reduce count of forced default specialists
						if(GetNumForcedDefaultSpecialists() > 0)
							ChangeNumForcedDefaultSpecialists(-1);

						SetWorkingPlot(pPlot, true);
						SetForcedWorkingPlot(pPlot, true);
					}
					// No Default Specialists, so grab a better allocated guy
					else
					{
						// Working Plot
						if(DoRemoveWorstCitizen(true))
						{
							SetWorkingPlot(pPlot, true);
							SetForcedWorkingPlot(pPlot, true);
							//ChangeNumUnassignedCitizens(-1);
						}
						// Good Specialist
						else
						{
							CvAssert(false);
						}
					}
					//if ((GetCity()->extraSpecialists() > 0) || GetCity()->AI_removeWorstCitizen())
					//{
					//	SetWorkingPlot(pPlot, true);
					//}
				}
			}
			// JON: Need to update this block to work with new system
			else if(pPlot->getOwner() == GetOwner())
			{
				// Can't take away forced plots from puppet Cities
				if(pPlot->getWorkingCityOverride() != NULL)
				{
					if(pPlot->getWorkingCityOverride()->IsPuppet())
					{
						return;
					}
				}

				pPlot->setWorkingCityOverride(GetCity());
			}
		}
	}
}



/// Has our City been told it MUST a particular CvPlot?
bool CvCityCitizens::IsForcedWorkingPlot(const CvPlot* pPlot) const
{
	int iIndex;

	iIndex = GetCityIndexFromPlot(pPlot);

	if(iIndex != -1)
	{
		return m_pabForcedWorkingPlot[iIndex];
	}

	return false;
}

/// Tell our City it MUST work a particular CvPlot
void CvCityCitizens::SetForcedWorkingPlot(CvPlot* pPlot, bool bNewValue)
{
	int iIndex = GetCityIndexFromPlot(pPlot);

	CvAssertMsg(iIndex >= 0, "iIndex expected to be >= 0");
#if defined(MOD_GLOBAL_CITY_WORKING)
	CvAssertMsg(iIndex < GetCity()->GetNumWorkablePlots(), "iIndex expected to be < NUM_CITY_PLOTS");

	if(IsForcedWorkingPlot(pPlot) != bNewValue && iIndex >= 0 && iIndex < GetCity()->GetNumWorkablePlots())
#else
	CvAssertMsg(iIndex < NUM_CITY_PLOTS, "iIndex expected to be < NUM_CITY_PLOTS");

	if(IsForcedWorkingPlot(pPlot) != bNewValue && iIndex >= 0 && iIndex < NUM_CITY_PLOTS)
#endif
	{
		m_pabForcedWorkingPlot[iIndex] = bNewValue;

		// Change the count of how many are forced
		if(bNewValue)
		{
			ChangeNumForcedWorkingPlots(1);

			// More forced plots than we have citizens working?  If so, then pick someone to lose their forced status
			if(GetNumForcedWorkingPlots() > GetNumCitizensWorkingPlots())
			{
				DoValidateForcedWorkingPlots();
			}
		}
		else
		{
			ChangeNumForcedWorkingPlots(-1);
		}
	}
}

/// Make sure we don't have more forced working plots than we have citizens to work
void CvCityCitizens::DoValidateForcedWorkingPlots()
{
	int iNumForcedWorkingPlotsToDemote = GetNumForcedWorkingPlots() - GetNumCitizensWorkingPlots();

	if(iNumForcedWorkingPlotsToDemote > 0)
	{
		for(int iLoop = 0; iLoop < iNumForcedWorkingPlotsToDemote; iLoop++)
		{
			DoDemoteWorstForcedWorkingPlot();
		}
	}
}

/// Remove the Forced status from the worst ForcedWorking plot
void CvCityCitizens::DoDemoteWorstForcedWorkingPlot()
{
	int iValue;

	int iBestPlotValue = -1;
	int iBestPlotID = -1;

	CvPlot* pLoopPlot;

	// Every forced Plot is valued against the same surplus food
	const int iExcessFoodTimes100 = m_pCity->getYieldRateTimes100(YIELD_FOOD, false) - (m_pCity->foodConsumption() * 100);

	// Look at all workable Plots
#if defined(MOD_GLOBAL_CITY_WORKING)
	for(int iPlotLoop = 0; iPlotLoop < GetCity()->GetNumWorkablePlots(); iPlotLoop++)
#else
	for(int iPlotLoop = 0; iPlotLoop < NUM_CITY_PLOTS; iPlotLoop++)
#endif
	{
		if(iPlotLoop != CITY_HOME_PLOT)
		{
			pLoopPlot = GetCityPlotFromIndex(iPlotLoop);

			if(pLoopPlot != NULL)
			{
				if(IsForcedWorkingPlot(pLoopPlot))
				{
					iValue = GetPlotValue(pLoopPlot, false, iExcessFoodTimes100);

					// First, or worst yet?
					if(iBestPlotValue == -1 || iValue < iBestPlotValue)
					{
						iBestPlotValue = iValue;
						iBestPlotID = iPlotLoop;
					}
				}
			}
		}
	}

	if(iBestPlotID > -1)
	{
		pLoopPlot = GetCityPlotFromIndex(iBestPlotID);
		SetForcedWorkingPlot(pLoopPlot, false);
	}
}

/// How many plots have we forced to be worked?
int CvCityCitizens::GetNumForcedWorkingPlots() const
{
	return m_iNumForcedWorkingPlots;
}

/// Changes how many plots we have forced to be worked
void CvCityCitizens::ChangeNumForcedWorkingPlots(int iChange)
{
	if(iChange != 0)
	{
		m_iNumForcedWorkingPlots += iChange;
	}
}

/// Can our City work a particular CvPlot?
bool CvCityCitizens::IsCanWork(CvPlot* pPlot) const
{
	if(pPlot->getWorkingCity() != m_pCity)
	{
		return false;
	}

	const int iIndex = GetCityIndexFromPlot(pPlot);
	if (iIndex == CITY_HOME_PLOT)
	{
		return true;
	}

	CvAssertMsg(GetCityIndexFromPlot(pPlot) != -1, "GetCityIndexFromPlot(pPlot) is expected to be assigned (not -1)");

	if(pPlot->plotCheck(PUF_canSiege, GetOwner()) != NULL)
	{
		return false;
	}

	if(pPlot->isWater())
	{
		if(!(GET_TEAM(GetTeam()).isWaterWork()))
		{
			return false;
		}

	}

	if(!pPlot->hasYield())
	{
		return false;
	}

	if(IsPlotBlockaded(pPlot))
	{
		return false;
	}

	return true;
}

// Is there a naval blockade on this water tile? This is the uncached 5x5 neighbourhood
// rule; IsPlotBlockaded() is the cached view of it and the only thing callers should use.
bool CvCityCitizens::ComputePlotBlockaded(CvPlot* pPlot) const
{
	// See if there are any enemy boats near us that are blockading this plot
	int iBlockadeDistance = /*2*/ GC.getNAVAL_PLOT_BLOCKADE_RANGE();
	int iDX, iDY;
	CvPlot* pNearbyPlot;

	PlayerTypes ePlayer = m_pCity->getOwner();

#ifdef MOD_TRAITS_CAN_FOUND_COAST_CITY
	if (MOD_TRAITS_CAN_FOUND_COAST_CITY && pPlot->isCity() && pPlot->getTerrainType() == TERRAIN_COAST) {
		return false;
	}
#endif

	// Might be a better way to do this that'd be slightly less CPU-intensive
	for(iDX = -(iBlockadeDistance); iDX <= iBlockadeDistance; iDX++)
	{
		for(iDY = -(iBlockadeDistance); iDY <= iBlockadeDistance; iDY++)
		{
			pNearbyPlot = plotXY(pPlot->getX(), pPlot->getY(), iDX, iDY);

			if(pNearbyPlot != NULL)
			{
				// Must be water in the same Area
				if(pNearbyPlot->isWater() && pNearbyPlot->getArea() == pPlot->getArea())
				{
#if defined(MOD_GLOBAL_ALLIES_BLOCK_BLOCKADES)
					int iPlotDistance = plotDistance(pNearbyPlot->getX(), pNearbyPlot->getY(), pPlot->getX(), pPlot->getY());
					if(iPlotDistance <= iBlockadeDistance)
#else
					if(plotDistance(pNearbyPlot->getX(), pNearbyPlot->getY(), pPlot->getX(), pPlot->getY()) <= iBlockadeDistance)
#endif
					{
						// Enemy boat within range to blockade our plot?
#if defined(MOD_GLOBAL_SHORT_EMBARKED_BLOCKADES)
						if(pNearbyPlot->IsActualEnemyUnit(ePlayer, true, true))
#else
						if(pNearbyPlot->IsActualEnemyUnit(ePlayer))
#endif
						{
#if defined(MOD_GLOBAL_ALLIES_BLOCK_BLOCKADES)
							if (MOD_GLOBAL_ALLIES_BLOCK_BLOCKADES && iPlotDistance > 1) {
								// Is there an allied ship in the plot?
								if (pPlot->IsActualAlliedUnit(ePlayer)) {
									return false;
								}

								// We have an enemy ship 2 (or more) plots away,
								// so check if we have an immediately adjacent allied ship to keep this plot open (ships in port do not count!)
								for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++) {
									CvPlot* pAdjacentPlot = plotDirection(pPlot->getX(), pPlot->getY(), ((DirectionTypes)iI));

									if (pAdjacentPlot != NULL) {
										// Must be water in the same Area
										if (pAdjacentPlot->isWater() && pAdjacentPlot->getArea() == pPlot->getArea()) {
											// If there is an allied ship here the blockade from 2 (or more) tiles away is itself blocked!
											if (pAdjacentPlot->IsActualAlliedUnit(ePlayer)) {
												return false;
											}
										}
									}
								}
							}
#endif
							return true;
						}
					}
				}
			}
		}
	}

	return false;
}

// Is there a naval blockade on this water tile?
bool CvCityCitizens::IsPlotBlockaded(CvPlot* pPlot) const
{
	if(m_bBlockadesDirty)
	{
		RefreshBlockades();
	}

	return std::find(m_vBlockadedPlots.begin(), m_vBlockadedPlots.end(), pPlot->GetPlotIndex()) != m_vBlockadedPlots.end();
}

// Rebuild the cached list of blockaded workable plots
void CvCityCitizens::RefreshBlockades(bool bForce) const
{
	if(!bForce && !m_bBlockadesDirty)
	{
		return;
	}

	m_vBlockadedPlots.clear();

#if defined(MOD_GLOBAL_CITY_WORKING)
	for(int iPlotLoop = 0; iPlotLoop < m_pCity->GetNumWorkablePlots(); iPlotLoop++)
#else
	for(int iPlotLoop = 0; iPlotLoop < NUM_CITY_PLOTS; iPlotLoop++)
#endif
	{
		CvPlot* pLoopPlot = GetCityPlotFromIndex(iPlotLoop);

		// The city plot itself is land, so the water-only blockade rule never hits it
		if(pLoopPlot != NULL && ComputePlotBlockaded(pLoopPlot))
		{
			m_vBlockadedPlots.push_back(pLoopPlot->GetPlotIndex());
		}
	}

	m_bBlockadesDirty = false;
}

// Is there a naval blockade on any of this city's water tiles?
bool CvCityCitizens::IsAnyPlotBlockaded() const
{
	if(m_bBlockadesDirty)
	{
		RefreshBlockades();
	}

	return !m_vBlockadedPlots.empty();
}

/// If we're working this plot make sure we're allowed, and if we're not then correct the situation
void CvCityCitizens::DoVerifyWorkingPlot(CvPlot* pPlot)
{
	if(pPlot != NULL)
	{
		if(IsWorkingPlot(pPlot))
		{
			if(!IsCanWork(pPlot))
			{
				SetWorkingPlot(pPlot, false);
				DoAddBestCitizenFromUnassigned();
			}
		}
	}
}

/// Check all Plots by this City to see if we can actually be working them (if we are)
void CvCityCitizens::DoVerifyWorkingPlots()
{
	RefreshBlockades();

	int iI;
	CvPlot* pPlot;

#if defined(MOD_GLOBAL_CITY_WORKING)
	for(iI = 0; iI < GetCity()->GetNumWorkablePlots(); iI++)
#else
	for(iI = 0; iI < NUM_CITY_PLOTS; iI++)
#endif
	{
		pPlot = GetCityPlotFromIndex(iI);

		DoVerifyWorkingPlot(pPlot);
	}
}




///////////////////////////////////////////////////
// Helpful Stuff
///////////////////////////////////////////////////




/// Returns the Plot Index from a CvPlot
int CvCityCitizens::GetCityIndexFromPlot(const CvPlot* pPlot) const
{
	return plotCityXY(m_pCity, pPlot);
}


/// Returns the CvPlot from a Plot Index
CvPlot* CvCityCitizens::GetCityPlotFromIndex(int iIndex) const
{
	return plotCity(m_pCity->getX(), m_pCity->getY(), iIndex);
}




///////////////////////////////////////////////////
// Specialists
///////////////////////////////////////////////////



/// Called at the end of every turn: Looks at the specialists in this City and levels them up
void CvCityCitizens::DoSpecialists()
{
	int iGPPChange;
	int iCount;
	int iMod;
	for(int iSpecialistLoop = 0; iSpecialistLoop < GC.getNumSpecialistInfos(); iSpecialistLoop++)
	{
		const SpecialistTypes eSpecialist = static_cast<SpecialistTypes>(iSpecialistLoop);
		CvSpecialistInfo* pkSpecialistInfo = GC.getSpecialistInfo(eSpecialist);
		if(pkSpecialistInfo)
		{
			int iGPThreshold = GetSpecialistUpgradeThreshold((UnitClassTypes)pkSpecialistInfo->getGreatPeopleUnitClass());

			// Does this Specialist spawn a GP?
			if(pkSpecialistInfo->getGreatPeopleUnitClass() != NO_UNITCLASS)
			{
				iCount = GetSpecialistCount(eSpecialist);

				// GPP from Specialists
				iGPPChange = pkSpecialistInfo->getGreatPeopleRateChange() * iCount * 100;

				// GPP from Buildings
				iGPPChange += GetBuildingGreatPeopleRateChanges(eSpecialist) * 100;
				iGPPChange += GetCity()->GetGreatPersonPointsFromPolicies(eSpecialist) * 100;
#if defined(MOD_SP_UNIQUE_CITYSTATE)
				// GPP from Policies and City-State UA (per SpecialistType)
				if (MOD_SP_UNIQUE_CITYSTATE)
				{
					iGPPChange += GetCity()->GetGreatPersonPointsFromUA(eSpecialist) * 100;
						iGPPChange += GetCity()->GetGreatPersonPointsFromUA_Building(eSpecialist) * 100;
						// Brussels UA: great works of a class grant great person points (Times100 units, Rate=100 => 1 great work = 1 point)
						iGPPChange += GetCity()->GetGreatPersonPointsFromUA_GreatWork(eSpecialist);
					}
#endif
#if defined(MOD_BELIEF_NEW_EFFECT_FOR_SP)
				// GPP from Religion
				if(MOD_BELIEF_NEW_EFFECT_FOR_SP)
				{
					iGPPChange += GetCity()->GetGreatPersonPointsFromReligion(GetGreatPersonFromSpecialist(eSpecialist)) * 100;
				}
#endif

				if(iGPPChange > 0)
				{
					iMod = 0;

					// City mod
					iMod += GetCity()->getGreatPeopleRateModifier();

					// Player mod
					iMod += GetPlayer()->getGreatPeopleRateModifier();
#if defined(MOD_SP_UNIQUE_CITYSTATE)
					if (MOD_SP_UNIQUE_CITYSTATE)
					{
						// Brussels UA: specialist great person point accumulation rate
						CvPlayerCityStateUA* pCSUA = GetPlayer()->GetPlayerCityStateUA();
						if (pCSUA != NULL)
						{
							iMod += pCSUA->GetSpecialistPointRate(eSpecialist);
						}
					}
#endif
#if defined(MOD_ROG_CORE)
					iMod += GetCity()->GetSpecialistRateModifier(eSpecialist);
#endif
					// Player and Golden Age mods to this specific class
					if((UnitClassTypes)pkSpecialistInfo->getGreatPeopleUnitClass() == GC.getInfoTypeForString("UNITCLASS_SCIENTIST"))
					{
						iMod += GetPlayer()->getGreatScientistRateModifier();
					}
					else if((UnitClassTypes)pkSpecialistInfo->getGreatPeopleUnitClass() == GC.getInfoTypeForString("UNITCLASS_WRITER"))
					{ 
						if (GetPlayer()->isGoldenAge())
						{
							iMod += GetPlayer()->GetPlayerTraits()->GetGoldenAgeGreatWriterRateModifier();
						}
						iMod += GetPlayer()->getGreatWriterRateModifier();
					}
					else if((UnitClassTypes)pkSpecialistInfo->getGreatPeopleUnitClass() == GC.getInfoTypeForString("UNITCLASS_ARTIST"))
					{
						if (GetPlayer()->isGoldenAge())
						{
							iMod += GetPlayer()->GetPlayerTraits()->GetGoldenAgeGreatArtistRateModifier();
						}
						iMod += GetPlayer()->getGreatArtistRateModifier();
					}
					else if((UnitClassTypes)pkSpecialistInfo->getGreatPeopleUnitClass() == GC.getInfoTypeForString("UNITCLASS_MUSICIAN"))
					{
						if (GetPlayer()->isGoldenAge())
						{
							iMod += GetPlayer()->GetPlayerTraits()->GetGoldenAgeGreatMusicianRateModifier();
						}
						iMod += GetPlayer()->getGreatMusicianRateModifier();
					}
					else if((UnitClassTypes)pkSpecialistInfo->getGreatPeopleUnitClass() == GC.getInfoTypeForString("UNITCLASS_MERCHANT"))
					{
						iMod += GetPlayer()->getGreatMerchantRateModifier();
					}
					else if((UnitClassTypes)pkSpecialistInfo->getGreatPeopleUnitClass() == GC.getInfoTypeForString("UNITCLASS_ENGINEER"))
					{
						iMod += GetPlayer()->getGreatEngineerRateModifier();
					}

#if defined(MOD_API_UNIFIED_YIELDS)
					if (GetPlayer()->isGoldenAge())
					{
						GreatPersonTypes eGreatPerson = GetGreatPersonFromSpecialist(eSpecialist);
						iMod += GetCity()->GetGoldenAgeGreatPersonRateModifier(eGreatPerson);
					}
#endif

					// Apply mod
					iGPPChange *= (100 + iMod);
					iGPPChange /= 100;

					ChangeSpecialistGreatPersonProgressTimes100(eSpecialist, iGPPChange);
				}

				// Enough to spawn a GP?
				if(GetSpecialistGreatPersonProgress(eSpecialist) >= iGPThreshold)
				{
					// No Minors
					if(!GET_PLAYER(GetCity()->getOwner()).isMinorCiv())
					{
						// Reset progress on this Specialist
						DoResetSpecialistGreatPersonProgressTimes100(eSpecialist);

						// Now... actually create the GP!
						const UnitClassTypes eUnitClass = (UnitClassTypes) pkSpecialistInfo->getGreatPeopleUnitClass();
						UnitTypes eUnit = GET_PLAYER(GetCity()->getOwner()).GetCivUnit(eUnitClass);
						if(eUnit != NO_UNIT)
						{
							DoSpawnGreatPerson(eUnit, true, false, false);
						}
					}
				}
			}
		}
	}
}

/// How many Specialists are assigned to this Building Type?
int CvCityCitizens::GetNumSpecialistsAllowedByBuilding(const CvBuildingEntry& kBuilding)
{
	return kBuilding.GetSpecialistCount();
}

/// Are we in the position to add another Specialist to eBuilding?
bool CvCityCitizens::IsCanAddSpecialistToBuilding(BuildingTypes eBuilding)
{
	CvAssert(eBuilding > -1);
	CvAssert(eBuilding < GC.getNumBuildingInfos());

	CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
	if(pkBuildingInfo == NULL)
	{
		return false;
	}

	if(pkBuildingInfo->GetSpecialistType() == NO_SPECIALIST || pkBuildingInfo->GetSpecialistCount() <= 0)
	{
		return false;
	}

	int iNumSpecialistsAssigned = GetNumSpecialistsInBuilding(eBuilding);

#if defined(MOD_GLOBAL_CITY_AUTOMATON_WORKERS)
	if(iNumSpecialistsAssigned < GetCity()->getPopulation(true) &&	// Limit based on Pop of City
#else
	if(iNumSpecialistsAssigned < GetCity()->getPopulation() &&	// Limit based on Pop of City
#endif
	        iNumSpecialistsAssigned < pkBuildingInfo->GetSpecialistCount() &&				// Limit for this particular Building
	        iNumSpecialistsAssigned < GC.getMAX_SPECIALISTS_FROM_BUILDING() &&				// Overall Limit
	        IsCanAddSpecialist((SpecialistTypes) pkBuildingInfo->GetSpecialistType()))		// Limit for the Specialist type in the whole City
	{
		return true;
	}

	return false;
}

/// Are we in the position to add another Specialist of this type anywhere in the City?
/// The slot belongs to the City, so this only looks at the city-wide slot inventory.
bool CvCityCitizens::IsCanAddSpecialist(SpecialistTypes eSpecialist)
{
	if(eSpecialist < 0 || eSpecialist >= GC.getNumSpecialistInfos())
	{
		return false;
	}

	// No free slot of this type left in the City
	if(GetSpecialistCount(eSpecialist) >= GetCity()->GetMaxSpecialistCount(eSpecialist))
	{
		return false;
	}

#if defined(MOD_GLOBAL_CITY_AUTOMATON_WORKERS)
	if(GetSpecialistCount(eSpecialist) >= GetCity()->getPopulation(true))
#else
	if(GetSpecialistCount(eSpecialist) >= GetCity()->getPopulation())
#endif
	{
		return false;
	}

	return true;
}

/// How many Specialists of this type are (still) sitting in the City's buildings?
/// Bookkeeping only, used to decide whether a Specialist of this type can be taken out of a
/// building or lives in the city-wide pool alone.
int CvCityCitizens::GetNumSpecialistsInBuildings(SpecialistTypes eSpecialist)
{
	int iNumSpecialists = 0;

	const std::vector<BuildingTypes>& aOwnedBuildings = GetCity()->GetCityBuildings()->GetOwnedBuildings();
	for(size_t iBuildingLoop = 0; iBuildingLoop < aOwnedBuildings.size(); iBuildingLoop++)
	{
		const BuildingTypes eBuilding = aOwnedBuildings[iBuildingLoop];

		if(m_aiNumSpecialistsInBuilding[eBuilding] <= 0)
		{
			continue;
		}

		CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
		if(pkBuildingInfo != NULL && (SpecialistTypes) pkBuildingInfo->GetSpecialistType() == eSpecialist)
		{
			iNumSpecialists += m_aiNumSpecialistsInBuilding[eBuilding];
		}
	}

	return iNumSpecialists;
}

/// Which building of this City should give up a Specialist of this type?
/// Removal has to pick a building that really holds one of them: picking any building that
/// merely supplies the type would decrement the count of a building that has no such
/// occupant, leaving the City-wide count and the per-building counts out of step. Among the
/// candidates the fullest one is taken, so that draining a type empties one building at a
/// time. Returns NO_BUILDING when the slot of this type does not come from a building at
/// all, in which case the citizen lives in the city-wide pool alone.
BuildingTypes CvCityCitizens::GetSpecialistRemovalBuilding(SpecialistTypes eSpecialist)
{
	BuildingTypes eBestBuilding = NO_BUILDING;
	int iMostSpecialists = 0;

	const std::vector<BuildingTypes>& aOwnedBuildings = GetCity()->GetCityBuildings()->GetOwnedBuildings();
	for(size_t iBuildingLoop = 0; iBuildingLoop < aOwnedBuildings.size(); iBuildingLoop++)
	{
		const BuildingTypes eBuilding = aOwnedBuildings[iBuildingLoop];

		if(m_aiNumSpecialistsInBuilding[eBuilding] <= iMostSpecialists)
		{
			continue;
		}

		CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
		if(pkBuildingInfo != NULL && (SpecialistTypes) pkBuildingInfo->GetSpecialistType() == eSpecialist)
		{
			iMostSpecialists = m_aiNumSpecialistsInBuilding[eBuilding];
			eBestBuilding = eBuilding;
		}
	}

	return eBestBuilding;
}

/// Which building of this City should hold a Specialist of this type?
/// A building only supplies the slot, so any building providing this type will do; the one
/// with the most free room is picked to keep the per-building counts as close to the slot
/// layout as possible. Returns NO_BUILDING when no building supplies this type at all, in
/// which case the slot comes from a non-building source and the citizen is not tied to a
/// building.
BuildingTypes CvCityCitizens::GetSpecialistProviderBuilding(SpecialistTypes eSpecialist)
{
	BuildingTypes eBestBuilding = NO_BUILDING;
	int iBestFreeSlots = 0;

	const std::vector<BuildingTypes>& aOwnedBuildings = GetCity()->GetCityBuildings()->GetOwnedBuildings();
	for(size_t iBuildingLoop = 0; iBuildingLoop < aOwnedBuildings.size(); iBuildingLoop++)
	{
		const BuildingTypes eBuilding = aOwnedBuildings[iBuildingLoop];

		CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
		if(pkBuildingInfo == NULL || (SpecialistTypes) pkBuildingInfo->GetSpecialistType() != eSpecialist)
		{
			continue;
		}

		const int iNumAssigned = m_aiNumSpecialistsInBuilding[eBuilding];

		// The building only supplies the seat: both searches hand the citizen to the building with
		// the most free slots, so the limits below are the same either way. They mirror the two
		// checks DoAddSpecialistInternal() makes, so a building that cannot take the citizen is not
		// offered in the first place.
		if(iNumAssigned >= pkBuildingInfo->GetSpecialistCount() ||
		        iNumAssigned >= GC.getMAX_SPECIALISTS_FROM_BUILDING())
		{
			continue;
		}

		const int iFreeSlots = pkBuildingInfo->GetSpecialistCount() - iNumAssigned;
		if(iFreeSlots > iBestFreeSlots)
		{
			iBestFreeSlots = iFreeSlots;
			eBestBuilding = eBuilding;
		}
	}

	return eBestBuilding;
}

/// Adds and initializes a Specialist for this building
void CvCityCitizens::DoAddSpecialistToBuilding(BuildingTypes eBuilding, bool bForced)
{
	CvAssert(eBuilding > -1);
	CvAssert(eBuilding < GC.getNumBuildingInfos());

	CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
	if(pkBuildingInfo == NULL)
	{
		return;
	}

	// The building only supplies the slot, the citizen belongs to the city-wide pool
	DoAddSpecialistInternal((SpecialistTypes) pkBuildingInfo->GetSpecialistType(), eBuilding, bForced);
}

/// Adds and initializes a Specialist of this type, without naming a building
void CvCityCitizens::DoAddSpecialist(SpecialistTypes eSpecialist, bool bForced)
{
	DoAddSpecialistInternal(eSpecialist, GetSpecialistProviderBuilding(eSpecialist), bForced);
}

/// Shared core of the two entry points above. eBuilding may be NO_BUILDING, in which case the
/// Specialist is only counted in the city-wide pool.
void CvCityCitizens::DoAddSpecialistInternal(SpecialistTypes eSpecialist, BuildingTypes eBuilding, bool bForced)
{
	if(eSpecialist < 0 || eSpecialist >= GC.getNumSpecialistInfos())
	{
		return;
	}

	// SPECIALIST_CITIZEN is the City's default pool rather than a slot type: CvCityCitizens keeps it
	// in m_iNumDefaultSpecialists as well as in the inventory, and only ChangeNumDefaultSpecialists()
	// moves the two together. A slot source may not name it, so a slot of that type is refused here
	// instead of being counted on one side only.
	if(eBuilding == NO_BUILDING && eSpecialist == (SpecialistTypes) GC.getDEFAULT_SPECIALIST())
	{
		return;
	}

	// Same gate the city-wide API exposes: a free slot of this type, and a Citizen to fill it.
	// DoAddSpecialistToBuilding() used to reach this through IsCanAddSpecialistToBuilding();
	// routing both entry points through one predicate keeps the two in step.
	if(!IsCanAddSpecialist(eSpecialist))
	{
		return;
	}

	// When the caller named a building, that building's own limits stay in force as well
	if(eBuilding != NO_BUILDING)
	{
		CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
		if(pkBuildingInfo == NULL || (SpecialistTypes) pkBuildingInfo->GetSpecialistType() != eSpecialist)
		{
			return;
		}

		const int iNumSpecialistsAssigned = GetNumSpecialistsInBuilding(eBuilding);
		if(iNumSpecialistsAssigned >= pkBuildingInfo->GetSpecialistCount() ||
		        iNumSpecialistsAssigned >= GC.getMAX_SPECIALISTS_FROM_BUILDING())
		{
			return;
		}
	}

	// If we're force-assigning a specialist, then we can reduce the count on forced default specialists
	if(bForced)
	{
		if(GetNumForcedDefaultSpecialists() > 0)
			ChangeNumForcedDefaultSpecialists(-1);
	}

	// If we don't already have an Unassigned Citizen to turn into a Specialist, find one from somewhere
	if(GetNumUnassignedCitizens() == 0)
	{
		DoRemoveWorstCitizen(true, /*Don't remove this type*/ eSpecialist);
		if(GetNumUnassignedCitizens() == 0)
		{
			// Still nobody, all the citizens may be assigned to the eSpecialist we are looking for, try again
			if(!DoRemoveWorstSpecialist(NO_SPECIALIST, eBuilding))
			{
				return; // For some reason we can't do this, we must exit, else we will be going over the population count
			}
		}
	}

	// Increase count for the whole city
	m_aiSpecialistCounts[eSpecialist]++;

	// Bookkeeping for the building that supplied the slot (used for display and for the bonuses
	// that are tied to a building, eg the Guilds). A Specialist whose slot comes from a
	// non-building source has no building to sit in, and that is fine.
	if(eBuilding != NO_BUILDING)
	{
		m_aiNumSpecialistsInBuilding[eBuilding]++;

		if(bForced)
		{
			m_aiNumForcedSpecialistsInBuilding[eBuilding]++;
		}
	}

	GetCity()->processSpecialist(eSpecialist, 1);

	ChangeNumUnassignedCitizens(-1);

	//we added the first specialist, this may have religious effects
	if (GetTotalSpecialistCount() == 1)
	{
		GetCity()->UpdateReligiousYieldFromSpecialist(true);
		GetCity()->UpdateAllNonPlotYields();
	}

	ICvUserInterface2* pkIFace = GC.GetEngineUserInterface();
	pkIFace->setDirty(GameData_DIRTY_BIT, true);
	pkIFace->setDirty(CityInfo_DIRTY_BIT, true);
	//pkIFace->setDirty(InfoPane_DIRTY_BIT, true );
	pkIFace->setDirty(CityScreen_DIRTY_BIT, true);
	pkIFace->setDirty(ColoredPlots_DIRTY_BIT, true);

	CvCity* pkCity = GetCity();
	auto_ptr<ICvCity1> pCity = GC.WrapCityPointer(pkCity);

	pkIFace->SetSpecificCityInfoDirty(pCity.get(), CITY_UPDATE_TYPE_SPECIALISTS);
}

/// Removes and uninitializes a Specialist for this building
void CvCityCitizens::DoRemoveSpecialistFromBuilding(BuildingTypes eBuilding, bool bForced, bool bEliminatePopulation)
{
	CvAssert(eBuilding > -1);
	CvAssert(eBuilding < GC.getNumBuildingInfos());

	CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
	if(pkBuildingInfo == NULL)
	{
		return;
	}

	DoRemoveSpecialistInternal((SpecialistTypes) pkBuildingInfo->GetSpecialistType(), eBuilding, bForced, bEliminatePopulation);
}

/// Removes and uninitializes a Specialist of this type, without naming a building
bool CvCityCitizens::DoRemoveSpecialist(SpecialistTypes eSpecialist, bool bForced, bool bEliminatePopulation)
{
	return DoRemoveSpecialistInternal(eSpecialist, GetSpecialistRemovalBuilding(eSpecialist), bForced, bEliminatePopulation);
}

/// Shared core of the two entry points above. eBuilding may be NO_BUILDING, in which case the
/// Specialist is only counted in the city-wide pool.
bool CvCityCitizens::DoRemoveSpecialistInternal(SpecialistTypes eSpecialist, BuildingTypes eBuilding, bool bForced, bool bEliminatePopulation)
{
	if(eSpecialist < 0 || eSpecialist >= GC.getNumSpecialistInfos())
	{
		return false;
	}

	// See DoAddSpecialistInternal(): the default Specialist is not a slot type, and its two counters
	// are kept in step by ChangeNumDefaultSpecialists() alone.
	if(eBuilding == NO_BUILDING && eSpecialist == (SpecialistTypes) GC.getDEFAULT_SPECIALIST())
	{
		return false;
	}

	// Need at least 1 assigned to remove
	if(GetSpecialistCount(eSpecialist) <= 0)
	{
		return false;
	}

	// Decrease count for the whole city
	m_aiSpecialistCounts[eSpecialist]--;

	if(eBuilding != NO_BUILDING)
	{
		if(m_aiNumSpecialistsInBuilding[eBuilding] > 0)
		{
			m_aiNumSpecialistsInBuilding[eBuilding]--;
		}

		if(bForced)
		{
			if(m_aiNumForcedSpecialistsInBuilding[eBuilding] > 0)
			{
				m_aiNumForcedSpecialistsInBuilding[eBuilding]--;
			}
		}
	}

	GetCity()->processSpecialist(eSpecialist, -1);

	if (GetTotalSpecialistCount() == 0)
		GetCity()->UpdateReligiousYieldFromSpecialist(false);

	// Do we kill this population or reassign him?
	if(bEliminatePopulation)
	{
		GetCity()->changePopulation(-1, /*bReassignPop*/ false);
	}
	else
	{
		ChangeNumUnassignedCitizens(1);
	}

	GC.GetEngineUserInterface()->setDirty(GameData_DIRTY_BIT, true);
	GC.GetEngineUserInterface()->setDirty(CityInfo_DIRTY_BIT, true);
	//GC.GetEngineUserInterface()->setDirty(InfoPane_DIRTY_BIT, true );
	GC.GetEngineUserInterface()->setDirty(CityScreen_DIRTY_BIT, true);
	GC.GetEngineUserInterface()->setDirty(ColoredPlots_DIRTY_BIT, true);

	auto_ptr<ICvCity1> pCity = GC.WrapCityPointer(GetCity());

	GC.GetEngineUserInterface()->SetSpecificCityInfoDirty(pCity.get(), CITY_UPDATE_TYPE_SPECIALISTS);

	return true;
}

/// Bring the number of assigned Specialists of this type back within the City's slots.
/// Called whenever the slot inventory of a type shrinks (a building was sold, a policy was
/// lost, an effect expired, ...).
void CvCityCitizens::DoEnforceSpecialistSlotLimit(SpecialistTypes eSpecialist)
{
	if(eSpecialist < 0 || eSpecialist >= GC.getNumSpecialistInfos())
	{
		return;
	}

	const int iMaxSpecialists = GetCity()->GetMaxSpecialistCount(eSpecialist);

	while(GetSpecialistCount(eSpecialist) > iMaxSpecialists)
	{
		const BuildingTypes eBuilding = GetSpecialistRemovalBuilding(eSpecialist);

		// A Specialist carries no "forced" flag of its own; only the building keeps a count of
		// how many of its occupants were forced. Charge the removal to that count when the
		// building has one, so the bookkeeping stays as close to the truth as it can get.
		const bool bForced = (eBuilding != NO_BUILDING && m_aiNumForcedSpecialistsInBuilding[eBuilding] > 0);

		if(!DoRemoveSpecialistInternal(eSpecialist, eBuilding, bForced, false))
		{
			// Nothing left to take away from, don't spin
			return;
		}
	}
}

//	----------------------------------------------------------------------------
/// Clear EVERYONE from this Building
/// Any one in the building will be put in the unassigned citizens list.
/// It is up to the caller to reassign population.
void CvCityCitizens::DoRemoveAllSpecialistsFromBuilding(BuildingTypes eBuilding, bool bEliminatePopulation)
{
	CvAssert(eBuilding > -1);
	CvAssert(eBuilding < GC.getNumBuildingInfos());

	CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
	if(pkBuildingInfo == NULL)
	{
		return;
	}

	SpecialistTypes eSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();
	// A building that carries no Specialist has nothing to clear, and GetSpecialistCount() would
	// otherwise index the inventory at NO_SPECIALIST.
	if(eSpecialist == NO_SPECIALIST)
	{
		return;
	}

	// Never take away more of this type than the City actually has assigned; the per-building
	// count is bookkeeping and must not be able to drive the city-wide count below zero.
	int iNumSpecialists = std::min(GetNumSpecialistsInBuilding(eBuilding), GetSpecialistCount(eSpecialist));

	m_aiNumForcedSpecialistsInBuilding[eBuilding] = 0;

	// Pick the worst to remove
	for(int iAssignedLoop = 0; iAssignedLoop < iNumSpecialists; iAssignedLoop++)
	{
		// Decrease count for the whole city
		m_aiSpecialistCounts[eSpecialist]--;
		m_aiNumSpecialistsInBuilding[eBuilding]--;
		GetCity()->processSpecialist(eSpecialist, -1);

		// Do we kill this population or reassign him?
		if(bEliminatePopulation)
		{
			GetCity()->changePopulation(-1, /*bReassignPop*/ false);
		}
		else
		{
			ChangeNumUnassignedCitizens(1);
		}

		GC.GetEngineUserInterface()->setDirty(CityInfo_DIRTY_BIT, true);
		//GC.GetEngineUserInterface()->setDirty(InfoPane_DIRTY_BIT, true );
		GC.GetEngineUserInterface()->setDirty(CityScreen_DIRTY_BIT, true);
		GC.GetEngineUserInterface()->setDirty(ColoredPlots_DIRTY_BIT, true);

		auto_ptr<ICvCity1> pCity = GC.WrapCityPointer(GetCity());
		GC.GetEngineUserInterface()->SetSpecificCityInfoDirty(pCity.get(), CITY_UPDATE_TYPE_SPECIALISTS);
	}

	//we removed the last specialist, this may have religious effects
	if (iNumSpecialists>0 && GetTotalSpecialistCount() == 0)
		GetCity()->UpdateReligiousYieldFromSpecialist(false);
}


/// Forget the per-building Specialist bookkeeping.
/// Called when the City stops owning a building (see CvCity::ChangeMaxSpecialistCountFromBuilding).
/// The Citizens that filled its slots have already been returned to the city-wide pool by the time
/// this runs, so all that is left is to drop the counts that pointed at the building.
void CvCityCitizens::ClearSpecialistsInBuilding(BuildingTypes eBuilding)
{
	if(eBuilding < 0 || eBuilding >= GC.getNumBuildingInfos())
	{
		return;
	}

	m_aiNumSpecialistsInBuilding[eBuilding] = 0;
	m_aiNumForcedSpecialistsInBuilding[eBuilding] = 0;
}


/// Find the worst Specialist and remove him from duty
bool CvCityCitizens::DoRemoveWorstSpecialist(SpecialistTypes eDontChangeSpecialist, const BuildingTypes eDontRemoveFromBuilding /* = NO_BUILDING */)
{
	for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
	{
		const BuildingTypes eBuilding = static_cast<BuildingTypes>(iBuildingLoop);

		if(eBuilding == eDontRemoveFromBuilding)
		{
			continue;
		}

		CvBuildingEntry* pkBuildingInfo = GC.getBuildingInfo(eBuilding);
		if(pkBuildingInfo == NULL)
		{
			continue;
		}

		// We might not be allowed to change this Building's Specialists
		if(eDontChangeSpecialist == pkBuildingInfo->GetSpecialistType())
		{
			continue;
		}

		// A building the City no longer owns holds nobody: a building destroyed outside the
		// sell path (razed in combat, removed by a script) keeps a stale per-building count,
		// and removing "from" it would change nothing while still reporting success below.
		if(GetCity()->GetCityBuildings()->GetNumBuilding(eBuilding) <= 0)
		{
			continue;
		}

		if(GetNumSpecialistsInBuilding(eBuilding) > 0)
		{
			const SpecialistTypes eSpecialist = (SpecialistTypes) pkBuildingInfo->GetSpecialistType();
			if(eSpecialist == NO_SPECIALIST)
			{
				continue;
			}

			const int iNumBefore = GetSpecialistCount(eSpecialist);

			DoRemoveSpecialistFromBuilding(eBuilding, true);

			// DoRemoveSpecialistFromBuilding() returns nothing and quietly does nothing when the
			// City has no Specialist of that type left, so confirm one was really taken out
			// before telling the caller a Citizen is free again.
			if(GetSpecialistCount(eSpecialist) < iNumBefore)
			{
				return true;
			}
		}
	}

	// Specialists whose slot does not come from a building live in the city-wide pool only and
	// are not covered by the loop above.
	for(int iSpecialistLoop = 0; iSpecialistLoop < GC.getNumSpecialistInfos(); iSpecialistLoop++)
	{
		const SpecialistTypes eSpecialist = static_cast<SpecialistTypes>(iSpecialistLoop);

		// We might not be allowed to change this Specialist
		if(eSpecialist == eDontChangeSpecialist || eSpecialist == (SpecialistTypes) GC.getDEFAULT_SPECIALIST())
		{
			continue;
		}

		if(GetSpecialistCount(eSpecialist) > GetNumSpecialistsInBuildings(eSpecialist))
		{
			if(DoRemoveSpecialistInternal(eSpecialist, NO_BUILDING, true, false))
			{
				return true;
			}
		}
	}

	return false;
}

/// How many Default Specialists are assigned in this City?
int CvCityCitizens::GetNumDefaultSpecialists() const
{
	return m_iNumDefaultSpecialists;
}

/// Changes how many Default Specialists are assigned in this City
void CvCityCitizens::ChangeNumDefaultSpecialists(int iChange)
{
	m_iNumDefaultSpecialists += iChange;

	SpecialistTypes eSpecialist = (SpecialistTypes) GC.getDEFAULT_SPECIALIST();
	m_aiSpecialistCounts[eSpecialist] += iChange;

	GetCity()->processSpecialist(eSpecialist, iChange);

	ChangeNumUnassignedCitizens(-iChange);
}

/// How many Default Specialists have been forced assigned in this City?
int CvCityCitizens::GetNumForcedDefaultSpecialists() const
{
	return m_iNumForcedDefaultSpecialists;
}

/// How many Default Specialists have been forced assigned in this City?
void CvCityCitizens::ChangeNumForcedDefaultSpecialists(int iChange)
{
	m_iNumForcedDefaultSpecialists += iChange;
}

/// How many Specialists do we have assigned of this type in our City?
int CvCityCitizens::GetSpecialistCount(SpecialistTypes eIndex) const
{
	CvAssert(eIndex > -1);
	CvAssert(eIndex < GC.getNumSpecialistInfos());

	return m_aiSpecialistCounts[eIndex];
}

/// Count up all the Specialists we have here
int CvCityCitizens::GetTotalSpecialistCount() const
{
	int iNumSpecialists = 0;
	SpecialistTypes eSpecialist;

	for(int iSpecialistLoop = 0; iSpecialistLoop < GC.getNumSpecialistInfos(); iSpecialistLoop++)
	{
		eSpecialist = (SpecialistTypes) iSpecialistLoop;

		if (eSpecialist != (SpecialistTypes) GC.getDEFAULT_SPECIALIST())
		{
			iNumSpecialists += GetSpecialistCount(eSpecialist);
		}
	}

	return iNumSpecialists;
}

/// GPP changes from Buildings
int CvCityCitizens::GetBuildingGreatPeopleRateChanges(SpecialistTypes eSpecialist) const
{
	CvAssert(eSpecialist > -1);
	CvAssert(eSpecialist < GC.getNumSpecialistInfos());

	return m_piBuildingGreatPeopleRateChanges[eSpecialist];
}

/// Change GPP from Buildings
void CvCityCitizens::ChangeBuildingGreatPeopleRateChanges(SpecialistTypes eSpecialist, int iChange)
{
	CvAssert(eSpecialist > -1);
	CvAssert(eSpecialist < GC.getNumSpecialistInfos());

	m_piBuildingGreatPeopleRateChanges[eSpecialist] += iChange;
}

/// How much progress does this City have towards a Great Person from eIndex?
int CvCityCitizens::GetSpecialistGreatPersonProgress(SpecialistTypes eIndex) const
{
	CvAssert(eIndex > -1);
	CvAssert(eIndex < GC.getNumSpecialistInfos());

	return GetSpecialistGreatPersonProgressTimes100(eIndex) / 100;
}

/// How much progress does this City have towards a Great Person from eIndex? (in hundreds)
int CvCityCitizens::GetSpecialistGreatPersonProgressTimes100(SpecialistTypes eIndex) const
{
	CvAssert(eIndex > -1);
	CvAssert(eIndex < GC.getNumSpecialistInfos());

	return m_aiSpecialistGreatPersonProgressTimes100[eIndex];
}

/// How much progress does this City have towards a Great Person from eIndex?
void CvCityCitizens::ChangeSpecialistGreatPersonProgressTimes100(SpecialistTypes eIndex, int iChange)
{
	CvAssert(eIndex > -1);
	CvAssert(eIndex < GC.getNumSpecialistInfos());

	m_aiSpecialistGreatPersonProgressTimes100[eIndex] += iChange;
}

/// Reset Specialist progress
void CvCityCitizens::DoResetSpecialistGreatPersonProgressTimes100(SpecialistTypes eIndex)
{
	CvAssert(eIndex > -1);
	CvAssert(eIndex < GC.getNumSpecialistInfos());

	m_aiSpecialistGreatPersonProgressTimes100[eIndex] = 0;
}

/// How many Specialists are assigned to eBuilding?
int CvCityCitizens::GetNumSpecialistsInBuilding(BuildingTypes eBuilding) const
{
	CvAssert(eBuilding > -1);
	CvAssert(eBuilding < GC.getNumBuildingInfos());

	return m_aiNumSpecialistsInBuilding[eBuilding];
}

/// How many Forced Specialists are assigned to eBuilding?
int CvCityCitizens::GetNumForcedSpecialistsInBuilding(BuildingTypes eBuilding) const
{
	CvAssert(eBuilding > -1);
	CvAssert(eBuilding < GC.getNumBuildingInfos());

	return m_aiNumForcedSpecialistsInBuilding[eBuilding];
}

/// Remove forced status from all Specialists
void CvCityCitizens::DoClearForcedSpecialists()
{
	// Loop through all Buildings
	BuildingTypes eBuilding;
	for(int iBuildingLoop = 0; iBuildingLoop < GC.getNumBuildingInfos(); iBuildingLoop++)
	{
		eBuilding = (BuildingTypes) iBuildingLoop;

		// Have this Building in the City?
		if(GetCity()->GetCityBuildings()->GetNumBuilding(eBuilding) > 0)
		{
			m_aiNumForcedSpecialistsInBuilding[eBuilding] = 0;
		}
	}
}

/// What upgrade progress does a Specialist need to level up?
int CvCityCitizens::GetSpecialistUpgradeThreshold(UnitClassTypes eUnitClass)
{
	int iThreshold = /*100*/ GC.getGREAT_PERSON_THRESHOLD_BASE();
	int iNumCreated;

	if (eUnitClass == GC.getInfoTypeForString("UNITCLASS_WRITER", true))
	{
		iNumCreated = GET_PLAYER(GetCity()->getOwner()).getGreatWritersCreated();
	}
	else if (eUnitClass == GC.getInfoTypeForString("UNITCLASS_ARTIST", true))
	{
		iNumCreated = GET_PLAYER(GetCity()->getOwner()).getGreatArtistsCreated();
	}
	else if (eUnitClass == GC.getInfoTypeForString("UNITCLASS_MUSICIAN", true))
	{
		iNumCreated = GET_PLAYER(GetCity()->getOwner()).getGreatMusiciansCreated();
	}
	else
	{
#if defined(MOD_GLOBAL_SEPARATE_GP_COUNTERS)
		if (MOD_GLOBAL_SEPARATE_GP_COUNTERS)
		{
			if (eUnitClass == GC.getInfoTypeForString("UNITCLASS_MERCHANT", true))
			{
				iNumCreated = GET_PLAYER(GetCity()->getOwner()).getGreatMerchantsCreated();
			}
			else if(eUnitClass == GC.getInfoTypeForString("UNITCLASS_SCIENTIST", true))
			{
				iNumCreated = GET_PLAYER(GetCity()->getOwner()).getGreatScientistsCreated();
			}
			else if(eUnitClass == GC.getInfoTypeForString("UNITCLASS_ENGINEER", true))
			{
				iNumCreated = GET_PLAYER(GetCity()->getOwner()).getGreatEngineersCreated();
			}
			else
			{
				iNumCreated = GET_PLAYER(GetCity()->getOwner()).getGreatPeopleCreated();
			}
		} 
		else
#endif
		iNumCreated = GET_PLAYER(GetCity()->getOwner()).getGreatPeopleCreated();
	}

	// Increase threshold based on how many GP have already been spawned
	iThreshold += (/*50*/ GC.getGREAT_PERSON_THRESHOLD_INCREASE() * iNumCreated);

	// Game Speed mod
	iThreshold *= GC.getGame().getGameSpeedInfo().getGreatPeoplePercent();
	iThreshold /= 100;

	// Start era mod
	iThreshold *= GC.getGame().getStartEraInfo().getGreatPeoplePercent();
	iThreshold /= 100;

	return iThreshold;
}

/// Create a GP!
void CvCityCitizens::DoSpawnGreatPerson(UnitTypes eUnit, bool bIncrementCount, bool bCountAsProphet, bool bIsFree)
{
	CvAssert(eUnit != NO_UNIT);

	if (eUnit == NO_UNIT)
		return;	// Better than crashing.

	// If it's the active player then show the popup
	if(GetCity()->getOwner() == GC.getGame().getActivePlayer())
	{
		// Don't show in MP
#if defined(MOD_API_EXTENSIONS)
		if(!GC.getGame().isReallyNetworkMultiPlayer())
#else
		if(!GC.getGame().isNetworkMultiPlayer())	// KWG: Candidate for !GC.getGame().IsOption(GAMEOPTION_SIMULTANEOUS_TURNS)
#endif
		{
			CvPopupInfo kPopupInfo(BUTTONPOPUP_GREAT_PERSON_REWARD, eUnit, GetCity()->GetID());
			GC.GetEngineUserInterface()->AddPopup(kPopupInfo);
		}
	}

	CvPlayer& kPlayer = GET_PLAYER(GetCity()->getOwner());
	CvUnit* newUnit = kPlayer.initUnit(eUnit, GetCity()->getX(), GetCity()->getY());

	// Bump up the count
	if(bIncrementCount && !bCountAsProphet)
	{
		if(newUnit->IsGreatGeneral())
		{
			kPlayer.incrementGreatGeneralsCreated(bIsFree);
		}
		else if(newUnit->IsGreatAdmiral())
		{
			kPlayer.incrementGreatAdmiralsCreated(bIsFree);
			CvPlot *pSpawnPlot = kPlayer.GetGreatAdmiralSpawnPlot(newUnit);
			if (newUnit->plot() != pSpawnPlot)
			{
				newUnit->setXY(pSpawnPlot->getX(), pSpawnPlot->getY());
			}
		}
		else if (newUnit->getUnitInfo().GetUnitClassType() == GC.getInfoTypeForString("UNITCLASS_WRITER"))
		{
			kPlayer.incrementGreatWritersCreated(bIsFree);
		}							
		else if (newUnit->getUnitInfo().GetUnitClassType() == GC.getInfoTypeForString("UNITCLASS_ARTIST"))
		{
			kPlayer.incrementGreatArtistsCreated(bIsFree);
		}							
		else if (newUnit->getUnitInfo().GetUnitClassType() == GC.getInfoTypeForString("UNITCLASS_MUSICIAN"))
		{
			kPlayer.incrementGreatMusiciansCreated(bIsFree);
		}		
		else
		{
#if defined(MOD_GLOBAL_SEPARATE_GP_COUNTERS)
			if (MOD_GLOBAL_SEPARATE_GP_COUNTERS)
			{
				if (newUnit->getUnitInfo().GetUnitClassType() == GC.getInfoTypeForString("UNITCLASS_MERCHANT"))
				{
					kPlayer.incrementGreatMerchantsCreated(bIsFree);
				}
				else if (newUnit->getUnitInfo().GetUnitClassType() == GC.getInfoTypeForString("UNITCLASS_SCIENTIST"))
				{
					kPlayer.incrementGreatScientistsCreated(bIsFree);
				}
				else if(newUnit->getUnitInfo().GetUnitClassType() == GC.getInfoTypeForString("UNITCLASS_ENGINEER"))
				{
					kPlayer.incrementGreatEngineersCreated(bIsFree);
				}
				else
				{
					kPlayer.incrementGreatPeopleCreated(bIsFree);
				}
			} 
			else
#endif
			kPlayer.incrementGreatPeopleCreated(bIsFree);
		}
	}
	if(bCountAsProphet || newUnit->getUnitInfo().IsFoundReligion())
	{
		if (bIncrementCount)
			kPlayer.GetReligions()->ChangeNumProphetsSpawned(1, bIsFree);
	}

	// Setup prophet properly
	if(newUnit->getUnitInfo().IsFoundReligion())
	{
		ReligionTypes eReligion = kPlayer.GetReligions()->GetReligionCreatedByPlayer();
		int iReligionSpreads = newUnit->getUnitInfo().GetReligionSpreads();
		int iReligiousStrength = newUnit->getUnitInfo().GetReligiousStrength();
		if(iReligionSpreads > 0 && eReligion > RELIGION_PANTHEON)
		{
			newUnit->GetReligionData()->SetSpreadsLeft(iReligionSpreads);
			newUnit->GetReligionData()->SetReligiousStrength(iReligiousStrength);
			newUnit->GetReligionData()->SetReligion(eReligion);
		}
	}

	if (newUnit->getUnitInfo().GetOneShotTourism() > 0)
	{
		newUnit->SetTourismBlastStrength(kPlayer.GetCulture()->GetTourismBlastStrength(newUnit->getUnitInfo().GetOneShotTourism()));
	}

	// Notification
	if(GET_PLAYER(GetOwner()).GetNotifications())
	{
		Localization::String strText = Localization::Lookup("TXT_KEY_NOTIFICATION_GREAT_PERSON_ACTIVE_PLAYER");
		Localization::String strSummary = Localization::Lookup("TXT_KEY_NOTIFICATION_SUMMARY_GREAT_PERSON");
		GET_PLAYER(GetOwner()).GetNotifications()->Add(NOTIFICATION_GREAT_PERSON_ACTIVE_PLAYER, strText.toUTF8(), strSummary.toUTF8(), GetCity()->getX(), GetCity()->getY(), eUnit);
	}
}
