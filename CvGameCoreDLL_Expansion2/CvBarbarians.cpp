/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */

#include "CvGameCoreDLLPCH.h"
#include "CvBarbarians.h"
#include "CvGameCoreUtils.h"
#include "CvTypes.h"
#include "CvNotifications.h"

//static 
short* CvBarbarians::m_aiPlotBarbCampSpawnCounter = NULL;
short* CvBarbarians::m_aiPlotBarbCampNumUnitsSpawned = NULL;
FStaticVector<DirectionTypes, 6, true, c_eCiv5GameplayDLL, 0> CvBarbarians::m_aeValidBarbSpawnDirections;
std::vector<CvBarbarianKingEntry*> CvBarbarians::m_vpKingInfos;
std::vector<BuildingTypes> CvBarbarians::m_veCityBuildings;
std::vector<bool> CvBarbarians::m_vbKingSeen;
std::vector<CvBarbarians::KingBond> CvBarbarians::m_vKings;
std::vector<CvBarbarians::KingSurrender> CvBarbarians::m_vSurrenders;

static void UpdateKingStrength(CvUnit& kUnit, const CvBarbarianKingEntry& kKing);
static void HealTroops(const CvCity& kCity);

//	---------------------------------------------------------------------------
bool CvBarbarians::IsPlotValidForBarbCamp(CvPlot* pPlot)
{
	int iRange = 4;
	int iDY;

	int iPlotX = pPlot->getX();
	int iPlotY = pPlot->getY();

	CvMap& kMap = GC.getMap();
	for (int iDX = -(iRange); iDX <= iRange; iDX++)
	{
		for (iDY = -(iRange); iDY <= iRange; iDY++)
		{
			int iLoopPlotX = iPlotX + iDX;
			int iLoopPlotY = iPlotY + iDY;

			// Cut off corners
			if (plotDistance(iPlotX, iPlotY, iLoopPlotX, iLoopPlotY) > iRange)
				continue;

			// If the counter is below -1 that means a camp was cleared recently
			CvPlot* pLoopPlot = kMap.plot(iLoopPlotX, iLoopPlotY);
			if (pLoopPlot)
			{
				if (m_aiPlotBarbCampSpawnCounter[pLoopPlot->GetPlotIndex()] < -1)
					return false;
			}
		}
	}

#if defined(MOD_EVENTS_BARBARIANS)
	if (MOD_EVENTS_BARBARIANS) {
		if (GAMEEVENTINVOKE_TESTALL(GAMEEVENT_BarbariansCanFoundCamp, iPlotX, iPlotY) == GAMEEVENTRETURN_FALSE) {
			return false;
		}
	}
#endif
	
	return true;
}

//	--------------------------------------------------------------------------------
/// Camp cleared, so reset counter
void CvBarbarians::DoBarbCampCleared(CvPlot* pPlot, PlayerTypes ePlayer)
{
	m_aiPlotBarbCampSpawnCounter[pPlot->GetPlotIndex()] = -16;

	pPlot->AddArchaeologicalRecord(CvTypes::getARTIFACT_BARBARIAN_CAMP(), ePlayer, NO_PLAYER);

#if defined(MOD_EVENTS_BARBARIANS)
	if (MOD_EVENTS_BARBARIANS) {
		GAMEEVENTINVOKE_HOOK(GAMEEVENT_BarbariansCampCleared, pPlot->getX(), pPlot->getY(), ePlayer);
	}
#endif
}

//	--------------------------------------------------------------------------------
/// What turn are we now allowed to Spawn Barbarians on?
bool CvBarbarians::CanBarbariansSpawn()
{
	CvGame& kGame = GC.getGame();
	int iMinTurn = 10;
	if(MOD_GLOBAL_SP_BARBARIAN_ENHANCE)
	{
		iMinTurn /= 2;
		if (kGame.isOption(GAMEOPTION_RAGING_BARBARIANS)) iMinTurn /= 2;
	}

	if (kGame.getElapsedGameTurns() < iMinTurn)
	{
		return false;
	}

	return true;
}

//	--------------------------------------------------------------------------------
/// Determines when to Spawn a new Barb Unit from a Camp
bool CvBarbarians::ShouldSpawnBarbFromCamp(CvPlot* pPlot)
{
#if defined(MOD_EVENTS_BARBARIANS)
	if (MOD_EVENTS_BARBARIANS) {
		if (GAMEEVENTINVOKE_TESTALL(GAMEEVENT_BarbariansCampCanSpawnUnit, pPlot->getX(), pPlot->getY()) == GAMEEVENTRETURN_FALSE) {
			return false;
		}
	}
#endif
	
	if (m_aiPlotBarbCampSpawnCounter[pPlot->GetPlotIndex()] == 0)
	{
		return true;
	}

	return false;
}

//	--------------------------------------------------------------------------------
/// Gameplay informing us when a Camp has either been created or spawned a Unit so we can reseed the spawn counter
void CvBarbarians::DoCampActivationNotice(CvPlot* pPlot)
{
	CvGame& kGame = GC.getGame();
	// Default to between 8 and 12 turns per spawn
	int iBaseTurnToSpawn = 8;
	if(MOD_GLOBAL_SP_BARBARIAN_ENHANCE) iBaseTurnToSpawn = 6;
	int iNumTurnsToSpawn = iBaseTurnToSpawn + kGame.getJonRandNum(5, "Barb Spawn Rand call");

	// Raging
	if (kGame.isOption(GAMEOPTION_RAGING_BARBARIANS))
		iNumTurnsToSpawn /= 2;

#if defined(MOD_BUGFIX_BARB_CAMP_SPAWNING)
	if (m_aiPlotBarbCampNumUnitsSpawned == NULL) {
		// Probably means we are being called as CvWorldBuilderMapLoaded is adding camps, MapInit() will follow soon and set everything up correctly
		return;
	}
#endif
		
	// Num Units Spawned
	int iNumUnitsSpawned = m_aiPlotBarbCampNumUnitsSpawned[pPlot->GetPlotIndex()];

	// Reduce turns between spawn if we've pumped out more guys (meaning we're further into the game)
	iNumTurnsToSpawn -= min(3, iNumUnitsSpawned);	// -1 turns if we've spawned one Unit, -3 turns if we've spawned three

	// Increment # of barbs spawned from this camp
	m_aiPlotBarbCampNumUnitsSpawned[pPlot->GetPlotIndex()]++;	// This starts at -1 so when a camp is first created it will bump up to 0, which is correct

	//// If it's too early to spawn then add in a small amount to delay things a bit - between 3 and 6 extra turns
	//if (CanBarbariansSpawn())
	//{
	//	iNumTurnsToSpawn += 3;
	//	iNumTurnsToSpawn += auto_ptr<ICvGame1> pGame = GameCore::GetGame();\n.getJonRandNum(4, "Early game Barb Spawn Rand call");
	//}

	// Difficulty level can add time between spawns (e.g. Settler is +8 turns)
	CvHandicapInfo* pHandicapInfo = GC.getHandicapInfo(kGame.getHandicapType());
	if (pHandicapInfo)
		iNumTurnsToSpawn += pHandicapInfo->getBarbSpawnMod();

	// Game Speed can increase or decrease amount of time between spawns (ranges from 67 on Quick to 400 on Marathon)
	CvGameSpeedInfo* pGameSpeedInfo = GC.getGameSpeedInfo(kGame.getGameSpeedType());
	if (pGameSpeedInfo)
	{
		iNumTurnsToSpawn *= pGameSpeedInfo->getBarbPercent();
		iNumTurnsToSpawn /= 100;
	}

	m_aiPlotBarbCampSpawnCounter[pPlot->GetPlotIndex()] = iNumTurnsToSpawn;
}

//	--------------------------------------------------------------------------------
/// Gameplay informing a camp has been attacked - make it more likely to spawn
void CvBarbarians::DoCampAttacked(CvPlot* pPlot)
{
	int iCounter = m_aiPlotBarbCampSpawnCounter[pPlot->GetPlotIndex()];

	// Halve the amount of time to spawn
	int iNewValue = iCounter / 2;

	m_aiPlotBarbCampSpawnCounter[pPlot->GetPlotIndex()] = iNewValue;
}

//	---------------------------------------------------------------------------
/// Called every turn
void CvBarbarians::BeginTurn()
{
	CvGame &kGame = GC.getGame();
	const ImprovementTypes eCamp = kGame.GetBarbarianCampImprovementType();

	// Forget kings who died without being beaten by a player. The others keep up with what barbarians know.
	for (size_t i = m_vKings.size(); i-- > 0;)
	{
		CvUnit* pKing = GET_PLAYER(BARBARIAN_PLAYER).getUnit(m_vKings[i].iUnitID);
		if (pKing == NULL)
		{
			m_vKings.erase(m_vKings.begin() + i);
			continue;
		}
		UpdateKingStrength(*pKing, *m_vpKingInfos[m_vKings[i].iKing]);
		const CvCity* pCity = GET_PLAYER(BARBARIAN_PLAYER).getCity(m_vKings[i].iCityID);
		if (pCity != NULL)
			HealTroops(*pCity);
	}

	CvMap& kMap = GC.getMap();
	int iWorldNumPlots = kMap.numPlots();
	for (int iPlotLoop = 0; iPlotLoop < iWorldNumPlots; iPlotLoop++)
	{
		if (m_aiPlotBarbCampSpawnCounter[iPlotLoop] > 0)
		{
			// No Camp here any more
			CvPlot* pPlot = kMap.plotByIndex(iPlotLoop);

			if (pPlot->getImprovementType() != eCamp)
			{
				m_aiPlotBarbCampSpawnCounter[iPlotLoop] = -1;
				m_aiPlotBarbCampNumUnitsSpawned[iPlotLoop] = -1;
			}
			else
			{
				m_aiPlotBarbCampSpawnCounter[iPlotLoop]--;
			}
		}

		// Counter is negative, meaning a camp was cleared here recently and isn't allowed to respawn in the area for a while
		else if (m_aiPlotBarbCampSpawnCounter[iPlotLoop] < -1)
		{
			m_aiPlotBarbCampSpawnCounter[iPlotLoop]++;
		}
		
	}
}

//	--------------------------------------------------------------------------------
void CvBarbarians::MapInit(int iWorldNumPlots)
{
	ResetKings();

	if (m_aiPlotBarbCampSpawnCounter != NULL)
	{
		SAFE_DELETE_ARRAY(m_aiPlotBarbCampSpawnCounter);
	}
	if (m_aiPlotBarbCampNumUnitsSpawned != NULL)
	{
		SAFE_DELETE_ARRAY(m_aiPlotBarbCampNumUnitsSpawned);
	}

	int iI;

	if (iWorldNumPlots > 0)
	{
		if (m_aiPlotBarbCampSpawnCounter == NULL)
		{
			m_aiPlotBarbCampSpawnCounter = FNEW(short[iWorldNumPlots], c_eCiv5GameplayDLL, 0);
		}
		if (m_aiPlotBarbCampNumUnitsSpawned == NULL)
		{
			m_aiPlotBarbCampNumUnitsSpawned = FNEW(short[iWorldNumPlots], c_eCiv5GameplayDLL, 0);
		}
		
		// Default values
		for (iI = 0; iI < iWorldNumPlots; ++iI)
		{
			m_aiPlotBarbCampSpawnCounter[iI] = -1;
			m_aiPlotBarbCampNumUnitsSpawned[iI] = -1;
		}
	}
}

//	---------------------------------------------------------------------------
/// Uninit
void CvBarbarians::Uninit()
{
	ResetKings();

	if (m_aiPlotBarbCampSpawnCounter != NULL)
	{
		SAFE_DELETE_ARRAY(m_aiPlotBarbCampSpawnCounter);
	}

	if (m_aiPlotBarbCampNumUnitsSpawned != NULL)
	{
		SAFE_DELETE_ARRAY(m_aiPlotBarbCampNumUnitsSpawned);
	}
}

//	---------------------------------------------------------------------------
static void ReadRaid(FDataStream& kStream, CvBarbarians::KingRaid& kRaid)
{
	int iPhase = CvBarbarians::RAID_NONE;
	int iTarget = NO_PLAYER;
	int iCount = 0;
	kStream >> iPhase >> kRaid.bAssault >> kRaid.bKing >> iTarget >> kRaid.iTargetCityID >> kRaid.iLandMeeting >> kRaid.iSeaMeeting >> kRaid.iStrength;
	kStream >> kRaid.iPhaseTurn >> kRaid.iMeetingTurn >> kRaid.iReadyTurn >> kRaid.iNextTurn >> kRaid.iPlannedTurn >> iCount;
	kRaid.ePhase = (CvBarbarians::RaidPhase)iPhase;
	kRaid.eTarget = (PlayerTypes)iTarget;
	for (int i = 0; i < iCount; i++)
	{
		CvBarbarians::Raider kRaider;
		kStream >> kRaider.iUnitID >> kRaider.iPlot;
		kRaid.vRaiders.push_back(kRaider);
	}
}

//	---------------------------------------------------------------------------
static void WriteRaid(FDataStream& kStream, const CvBarbarians::KingRaid& kRaid)
{
	kStream << (int)kRaid.ePhase << kRaid.bAssault << kRaid.bKing << (int)kRaid.eTarget << kRaid.iTargetCityID << kRaid.iLandMeeting << kRaid.iSeaMeeting << kRaid.iStrength;
	kStream << kRaid.iPhaseTurn << kRaid.iMeetingTurn << kRaid.iReadyTurn << kRaid.iNextTurn << kRaid.iPlannedTurn << (int)kRaid.vRaiders.size();
	for (size_t i = 0; i < kRaid.vRaiders.size(); i++)
	{
		kStream << kRaid.vRaiders[i].iUnitID << kRaid.vRaiders[i].iPlot;
	}
}

//	---------------------------------------------------------------------------
/// Serialization Read
void CvBarbarians::Read(FDataStream& kStream, uint uiParentVersion)
{
	// Version number to maintain backwards compatibility
	uint uiVersion = 0;

	kStream >> uiVersion;	
	MOD_SERIALIZE_INIT_READ(kStream);

	int iWorldNumPlots = GC.getMap().numPlots();
	MapInit(iWorldNumPlots);	// Map will have been initialized/unserialized by now so this is ok.

	{ ArrayWrapper<short> w(iWorldNumPlots, m_aiPlotBarbCampSpawnCounter); kStream >> w; }
	{ ArrayWrapper<short> w(iWorldNumPlots, m_aiPlotBarbCampNumUnitsSpawned); kStream >> w; }

	// Kings are stored by the hash of their type, so that the table can grow or change its order
	if (uiVersion >= 2)
	{
		std::map<uint, int> kRows;
		for (size_t i = 0; i < m_vpKingInfos.size(); i++)
		{
			if (m_vpKingInfos[i] != NULL)
				kRows[FString::Hash(m_vpKingInfos[i]->GetType())] = (int)i;
		}

		int iCount = 0;
		uint uiHash = 0;
		kStream >> iCount;
		for (int i = 0; i < iCount; i++)
		{
			kStream >> uiHash;
			if (kRows.count(uiHash) > 0)
				m_vbKingSeen[kRows[uiHash]] = true;
		}
		kStream >> iCount;
		for (int i = 0; i < iCount; i++)
		{
			KingBond kBond;
			kStream >> uiHash >> kBond.iUnitID >> kBond.iCityID;
			if (uiVersion >= 3)
				ReadRaid(kStream, kBond.kRaid);
			if (kRows.count(uiHash) > 0)
			{
				kBond.iKing = kRows[uiHash];
				m_vKings.push_back(kBond);
			}
		}
		kStream >> iCount;
		for (int i = 0; i < iCount; i++)
		{
			KingSurrender kSurrender;
			int iVictor = NO_PLAYER;
			kStream >> uiHash >> iVictor >> kSurrender.iCityID >> kSurrender.iX >> kSurrender.iY >> kSurrender.iCombat >> kSurrender.iRangedCombat;
			if (kRows.count(uiHash) > 0)
			{
				kSurrender.iKing = kRows[uiHash];
				kSurrender.eVictor = (PlayerTypes)iVictor;
				m_vSurrenders.push_back(kSurrender);
			}
		}
	}
}

//	---------------------------------------------------------------------------
/// Serialization Write
void CvBarbarians::Write(FDataStream& kStream)
{
	// Current version number
	// 2: barbarian kings
	// 3: their raids
	uint uiVersion = 3;
	kStream << uiVersion;
	MOD_SERIALIZE_INIT_WRITE(kStream);

	int iWorldNumPlots = GC.getMap().numPlots();
	kStream << ArrayWrapper<short>(iWorldNumPlots, m_aiPlotBarbCampSpawnCounter);
	kStream << ArrayWrapper<short>(iWorldNumPlots, m_aiPlotBarbCampNumUnitsSpawned);

	std::vector<uint> vuiSeen;
	for (size_t i = 0; i < m_vbKingSeen.size(); i++)
	{
		if (m_vbKingSeen[i])
			vuiSeen.push_back(FString::Hash(m_vpKingInfos[i]->GetType()));
	}
	kStream << (int)vuiSeen.size();
	for (size_t i = 0; i < vuiSeen.size(); i++)
	{
		kStream << vuiSeen[i];
	}
	kStream << (int)m_vKings.size();
	for (size_t i = 0; i < m_vKings.size(); i++)
	{
		const KingBond& kBond = m_vKings[i];
		kStream << FString::Hash(m_vpKingInfos[kBond.iKing]->GetType()) << kBond.iUnitID << kBond.iCityID;
		WriteRaid(kStream, kBond.kRaid);
	}
	kStream << (int)m_vSurrenders.size();
	for (size_t i = 0; i < m_vSurrenders.size(); i++)
	{
		const KingSurrender& kSurrender = m_vSurrenders[i];
		kStream << FString::Hash(m_vpKingInfos[kSurrender.iKing]->GetType()) << (int)kSurrender.eVictor << kSurrender.iCityID
		        << kSurrender.iX << kSurrender.iY << kSurrender.iCombat << kSurrender.iRangedCombat;
	}
}

//	--------------------------------------------------------------------------------
void CvBarbarians::DoCamps()
{
	CvGame& kGame = GC.getGame();

	if(kGame.isOption(GAMEOPTION_NO_BARBARIANS))
	{
		return;
	}

	int iNumNotVisiblePlots = 0;
	int iNumCampsInExistence = 0;
	CvPlot* pLoopPlot;

	ImprovementTypes eCamp = (ImprovementTypes)GC.getBARBARIAN_CAMP_IMPROVEMENT();

	bool bAlwaysRevealedBarbCamp = false;

	// Is there an appropriate Improvement to place as a Barb Camp?
	if(eCamp != NO_IMPROVEMENT)
	{
		CvMap& kMap = GC.getMap();
		// Figure out how many Nonvisible tiles we have to base # of camps to spawn on
		for(int iI = 0; iI < kMap.numPlots(); iI++)
		{
			pLoopPlot = kMap.plotByIndexUnchecked(iI);

			// See how many camps we already have
			if(pLoopPlot->getImprovementType() == eCamp)
			{
				iNumCampsInExistence++;
			}

			if(!pLoopPlot->isWater())
			{
				if(!pLoopPlot->isVisibleToCivTeam())
				{
					iNumNotVisiblePlots++;
				}
			}
		}

		int iNumValidCampPlots;

		iNumValidCampPlots = iNumNotVisiblePlots;

		int iFogTilesPerBarbarianCamp = kMap.getWorldInfo().getFogTilesPerBarbarianCamp();
		int iCampTargetNum = (iFogTilesPerBarbarianCamp != 0)? iNumValidCampPlots / iFogTilesPerBarbarianCamp : 0;//getHandicapInfo().getFogTilesPerBarbarianCamp();
		int iNumCampsToAdd = iCampTargetNum - iNumCampsInExistence;

		int iMaxCampsThisArea;

		if(iNumCampsToAdd > 0 && GC.getBARBARIAN_CAMP_ODDS_OF_NEW_CAMP_SPAWNING() > 0) // slewis - added the barbarian chance for the FoR scenario
		{
			// First turn of the game add 1/3 of the Target number of Camps
			if(kGame.getElapsedGameTurns() == 0)
			{
				iNumCampsToAdd *= /*33*/ GC.getBARBARIAN_CAMP_FIRST_TURN_PERCENT_OF_TARGET_TO_ADD();
				iNumCampsToAdd /= 100;
			}
			// Every other turn of the game there's a 1 in 2 chance of adding a new camp if we're still below the target
			else
			{
				if(kGame.getJonRandNum(/*2*/ GC.getBARBARIAN_CAMP_ODDS_OF_NEW_CAMP_SPAWNING(), "Random roll to see if Barb Camp spawns this turn") > 0)
				{
					iNumCampsToAdd = 1;
				}
				else
				{
					iNumCampsToAdd = 0;
				}
			}

			// Don't want to get stuck in an infinite or almost so loop
			int iCount = 0;
			int iPlotIndex = -1;
			int iNumPlots = kMap.numPlots();

			UnitTypes eBestUnit;

			int iNumLandPlots = kMap.getLandPlots();

			// Do a random roll to bias in favor of Coastal land Tiles so that the Barbs will spawn Boats :) - required 1/6 of the time
			bool bWantsCoastal = kGame.getJonRandNum(/*6*/ GC.getBARBARIAN_CAMP_COASTAL_SPAWN_ROLL(), "Barb Camp Plot-Finding Roll - Coastal Bias 1") == 0 ? true : false;

			int iPlayerCapitalMinDistance = /*4*/ GC.getBARBARIAN_CAMP_MINIMUM_DISTANCE_CAPITAL();
			int iBarbCampMinDistance = /*7*/ GC.getBARBARIAN_CAMP_MINIMUM_DISTANCE_ANOTHER_CAMP();
			int iMaxDistanceToLook = iPlayerCapitalMinDistance > iBarbCampMinDistance ? iPlayerCapitalMinDistance : iBarbCampMinDistance;
			int iPlotDistance;

			int iDX, iDY;
			CvPlot* pNearbyCampPlot;
			bool bSomethingTooClose;

			CvString strBuffer;

			int iPlayerLoop;

			// Find Plots to put the Camps
			do
			{
				iCount++;

				iPlotIndex = kGame.getJonRandNum(iNumPlots, "Barb Camp Plot-Finding Roll");

				pLoopPlot = kMap.plotByIndex(iPlotIndex);

				// Plot must be valid (not Water, nonvisible)
				if(!pLoopPlot->isWater())
				{
					if(!pLoopPlot->isImpassable() && !pLoopPlot->isMountain())
					{
#if defined(MOD_BUGFIX_BARB_CAMP_TERRAINS)
						CvImprovementEntry* pkImprovementInfo = GC.getImprovementInfo(eCamp);
						if(MOD_BUGFIX_BARB_CAMP_TERRAINS == false || pkImprovementInfo == NULL || (pkImprovementInfo->GetTerrainMakesValid(pLoopPlot->getTerrainType()) && pkImprovementInfo->GetFeatureMakesValid(pLoopPlot->getFeatureType()))) {
#endif
						if(!pLoopPlot->isOwned() && !pLoopPlot->isVisibleToCivTeam())
						{
							// JON: NO RESOURCES FOR NOW, MAY REPLACE WITH SOMETHING COOLER
							if(pLoopPlot->getResourceType() == NO_RESOURCE)
							{
								// No camps on 1-tile islands
								if(kMap.getArea(pLoopPlot->getArea())->getNumTiles() > 1)
								{
									if(pLoopPlot->isCoastalLand() || !bWantsCoastal)
									{
										// Max Camps for this area
										iMaxCampsThisArea = iCampTargetNum * pLoopPlot->area()->getNumTiles() / iNumLandPlots;
										// Add 1 just in case the above algorithm rounded something off
										iMaxCampsThisArea++;

										// Already enough Camps in this Area?
										if(pLoopPlot->area()->getNumImprovements(eCamp) <= iMaxCampsThisArea)
										{
											// Don't look at Tiles that already have a Camp
											if(pLoopPlot->getImprovementType() == NO_IMPROVEMENT)
											{
												// Don't look at Tiles that can't have an improvement
												if(pLoopPlot->getFeatureType() == NO_FEATURE || !GC.getFeatureInfo(pLoopPlot->getFeatureType())->isNoImprovement())
												{
													bSomethingTooClose = false;

													// Look at nearby Plots to make sure another camp isn't too close
													for(iDX = -(iMaxDistanceToLook); iDX <= iMaxDistanceToLook; iDX++)
													{
														for(iDY = -(iMaxDistanceToLook); iDY <= iMaxDistanceToLook; iDY++)
														{
															pNearbyCampPlot = plotXY(pLoopPlot->getX(), pLoopPlot->getY(), iDX, iDY);

															if(pNearbyCampPlot != NULL)
															{
																iPlotDistance = plotDistance(pNearbyCampPlot->getX(), pNearbyCampPlot->getY(), pLoopPlot->getX(), pLoopPlot->getY());

																// Can't be too close to a player
																if(iPlotDistance <= iPlayerCapitalMinDistance)
																{
																	if(pNearbyCampPlot->isCity())
																	{
																		if(pNearbyCampPlot->getPlotCity()->isCapital())
																		{
																			// Only care about Majors' capitals
																			if(pNearbyCampPlot->getPlotCity()->getOwner() < MAX_MAJOR_CIVS)
																			{
																				bSomethingTooClose = true;
																				break;
																			}
																		}
																	}
																}

																// Can't be too close to another Camp
																if(iPlotDistance <= iBarbCampMinDistance)
																{
																	if(pNearbyCampPlot->getImprovementType() == eCamp)
																	{
																		bSomethingTooClose = true;
																		break;
																	}
																}
															}
														}
														if(bSomethingTooClose)
														{
															break;
														}
													}

													// Found a camp too close, check another Plot
													if(bSomethingTooClose)
														continue;

													// Last check
													if(!CvBarbarians::IsPlotValidForBarbCamp(pLoopPlot))
														continue;

													pLoopPlot->setImprovementType(eCamp);
#if !defined(MOD_BUGFIX_BARB_CAMP_SPAWNING)
													// The notification has been moved into the CvPlot::setImprovementType() method
													DoCampActivationNotice(pLoopPlot);
#endif

#if defined(MOD_EVENTS_BARBARIANS)
													eBestUnit = GetRandomBarbarianUnitType(pLoopPlot, UNITAI_DEFENSE);
#else
													eBestUnit = GetRandomBarbarianUnitType(kMap.getArea(pLoopPlot->getArea()), UNITAI_DEFENSE);
#endif

													CvUnit* pNewBarbarianUnit = NULL;

													if(eBestUnit != NO_UNIT)
													{												
														pNewBarbarianUnit = GET_PLAYER(BARBARIAN_PLAYER).initUnit(eBestUnit, pLoopPlot->getX(), pLoopPlot->getY(), (UnitAITypes) GC.getUnitInfo(eBestUnit)->GetDefaultUnitAIType());

#if defined(MOD_EVENTS_BARBARIANS)
														if (MOD_EVENTS_BARBARIANS) {
															GAMEEVENTINVOKE_HOOK(GAMEEVENT_BarbariansSpawnedUnit, pNewBarbarianUnit->getOwner(), pNewBarbarianUnit->GetID(), pLoopPlot->getX(), pLoopPlot->getY(), eBestUnit);
														}
#endif
													}

													// If we should update Camp visibility (for Policy), do so
													PlayerTypes ePlayer;
													TeamTypes eTeam;
													for(iPlayerLoop = 0; iPlayerLoop < MAX_MAJOR_CIVS; iPlayerLoop++)
													{
														ePlayer = (PlayerTypes) iPlayerLoop;
														eTeam = GET_PLAYER(ePlayer).getTeam();

														if(GET_PLAYER(ePlayer).IsAlwaysSeeBarbCamps())
														{
															if(pLoopPlot->isRevealed(eTeam))
															{
																pLoopPlot->setRevealedImprovementType(eTeam, eCamp);
																if(GC.getGame().getActivePlayer() == ePlayer)
																	bAlwaysRevealedBarbCamp = true;
															}
														}
													}

													// Add another Unit adjacent to the Camp to stir up some trouble (JON: Disabled for now 09/12/09)
													//doSpawnBarbarianUnit(pLoopPlot);

													iNumCampsToAdd--;

													// Seed the next Camp for Coast or not
													bWantsCoastal = kGame.getJonRandNum(/*5*/ GC.getBARBARIAN_CAMP_COASTAL_SPAWN_ROLL(), "Barb Camp Plot-Finding Roll - Coastal Bias 2") == 0 ? true : false;
												}
											}
										}
									}
								}
							}
						}
#if defined(MOD_BUGFIX_BARB_CAMP_TERRAINS)
						}
#endif
					}
				}
			}
			while(iNumCampsToAdd > 0 && iCount < iNumLandPlots);
		}
	}

	if(bAlwaysRevealedBarbCamp)
		GC.getMap().updateDeferredFog();
}

//	--------------------------------------------------------------------------------
#if defined(MOD_EVENTS_BARBARIANS)
UnitTypes CvBarbarians::GetRandomBarbarianUnitType(CvPlot* pPlot, UnitAITypes eUnitAI)
{
	CvArea* pArea = GC.getMap().getArea(pPlot->getArea());
#else
UnitTypes CvBarbarians::GetRandomBarbarianUnitType(CvArea* pArea, UnitAITypes eUnitAI)
{
#endif
	UnitTypes eBestUnit = NO_UNIT;
	int iBestValue = 0;
	int iValue = 0;

	CvPlayerAI& kBarbarianPlayer = GET_PLAYER(BARBARIAN_PLAYER);

	CvGame &kGame = GC.getGame();

	for(int iUnitClassLoop = 0; iUnitClassLoop < GC.getNumUnitClassInfos(); iUnitClassLoop++)
	{
		bool bValid = false;
		CvUnitClassInfo* pkUnitClassInfo = GC.getUnitClassInfo((UnitClassTypes)iUnitClassLoop);
		if(pkUnitClassInfo == NULL)
			continue;

		const UnitTypes eLoopUnit = ((UnitTypes)(kBarbarianPlayer.getCivilizationInfo().getCivilizationUnits(iUnitClassLoop)));
		if(eLoopUnit != NO_UNIT)
		{
			CvUnitEntry* pkUnitInfo = GC.getUnitInfo(eLoopUnit);
			if(pkUnitInfo == NULL)
			{
				continue;
			}

			CvUnitEntry& kUnit = *pkUnitInfo;

			bValid = (kUnit.GetCombat() > 0);
			if(bValid)
			{
				// Unit has combat strength, make sure it isn't only defensive (and with no ranged combat ability)
				if(kUnit.GetRange() == 0)
				{
					for(int iLoop = 0; iLoop < GC.getNumPromotionInfos(); iLoop++)
					{
						const PromotionTypes ePromotion = static_cast<PromotionTypes>(iLoop);
						CvPromotionEntry* pkPromotionInfo = GC.getPromotionInfo(ePromotion);
						if(pkPromotionInfo)
						{
							if(kUnit.GetFreePromotions(iLoop))
							{
								if(pkPromotionInfo->IsOnlyDefensive())
								{
									bValid = false;
									break;
								}
							}
						}
					}
				}
			}

			if(bValid)
			{
				if(pArea->isWater() && kUnit.GetDomainType() != DOMAIN_SEA)
				{
					bValid = false;
				}
				else if(!pArea->isWater() && kUnit.GetDomainType() != DOMAIN_LAND)
				{
					bValid = false;
				}
			}

			if(bValid)
			{
				if(MOD_GLOBAL_UNIT_BARBARIAN_CAN_TRAIN)
				{
					if(!kUnit.IsBarbarianCanTrait()) bValid = false;
					
					// Tech requirements
					if(!GET_TEAM(BARBARIAN_TEAM).GetTeamTechs()->HasTech((TechTypes)kUnit.GetPrereqAndTech()))
					{
						bValid = false;
					}
					// Obsolete Tech
					TechTypes eObsoleteTech = (TechTypes)kUnit.GetObsoleteTech();
					if(!kUnit.IsBarbarianTraitTechObsolete() && eObsoleteTech != NO_TECH)
					{
						if(GET_TEAM(BARBARIAN_TEAM).GetTeamTechs()->HasTech(eObsoleteTech))
						{
							bValid = false;
						}
					}
				}
				else if(!GET_PLAYER(BARBARIAN_PLAYER).canTrain(eLoopUnit))
				{
					bValid = false;
				}
			}

			if(bValid)
			{
				bool bFound = false;
				bool bRequires = false;
				for(int i = 0; i < GC.getNUM_UNIT_AND_TECH_PREREQS(); ++i)
				{
					TechTypes eTech = (TechTypes) kUnit.GetPrereqAndTechs(i);

					if(NO_TECH != eTech)
					{
						bRequires = true;

						if(GET_TEAM(BARBARIAN_TEAM).GetTeamTechs()->HasTech(eTech))
						{
							bFound = true;
							break;
						}
					}
				}

				if(bRequires && !bFound)
				{
					bValid = false;
				}
			}

			if(bValid)
			{
				iValue = (1 + kGame.getJonRandNum(1000, "Barb Unit Selection"));

				if(kUnit.GetUnitAIType(eUnitAI))
				{
					iValue += 200;
				}

				if(iValue > iBestValue)
				{
					eBestUnit = eLoopUnit;
					iBestValue = iValue;
				}
			}
		}
	}

#if defined(MOD_EVENTS_BARBARIANS)
	if (MOD_EVENTS_BARBARIANS) {
		int iValue = 0;
		if (GAMEEVENTINVOKE_VALUE(iValue, GAMEEVENT_BarbariansCampGetSpawnUnit, pPlot->getX(), pPlot->getY(), eBestUnit) == GAMEEVENTRETURN_VALUE) {
			// Defend against modder stupidity!
			UnitTypes eUnitType = (UnitTypes)iValue;
			if (eUnitType != NO_UNIT && GC.getUnitInfo(eUnitType) != NULL) {
				eBestUnit = eUnitType;
			}
		}
	}
#endif
	
	return eBestUnit;
}

//	--------------------------------------------------------------------------------
void CvBarbarians::DoUnits()
{
	CvGame& kGame = GC.getGame();

	if(kGame.isOption(GAMEOPTION_NO_BARBARIANS))
	{
		return;
	}

	if(!CanBarbariansSpawn())
	{
		return;
	}

	ImprovementTypes eCamp = (ImprovementTypes)GC.getBARBARIAN_CAMP_IMPROVEMENT();

	CvMap& kMap = GC.getMap();
	for(int iPlotLoop = 0; iPlotLoop < kMap.numPlots(); iPlotLoop++)
	{
		CvPlot* pLoopPlot = kMap.plotByIndexUnchecked(iPlotLoop);

		// Found a Camp to spawn near
		if(pLoopPlot->getImprovementType() == eCamp)
		{
			if(ShouldSpawnBarbFromCamp(pLoopPlot))
			{
				DoSpawnBarbarianUnit(pLoopPlot, false, false);
				DoCampActivationNotice(pLoopPlot);
			}
		}
	}
}

//	--------------------------------------------------------------------------------
/// Spawn a Barbarian Unit somewhere adjacent to pPlot
void CvBarbarians::DoSpawnBarbarianUnit(CvPlot* pPlot, bool bIgnoreMaxBarbarians, bool bFinishMoves)
{
	int iNumNearbyUnits;
	int iNearbyUnitLoop;
	int iRange = GC.getMAX_BARBARIANS_FROM_CAMP_NEARBY_RANGE();
	int iX;
	int iY;
	CvPlot* pNearbyPlot;
	DirectionTypes eDirection;

	CvGame& kGame = GC.getGame();

	if (pPlot == 0)
		return;

	// is this camp empty - first priority is to fill it
	if (pPlot && pPlot->GetNumCombatUnits() == 0)
	{
		UnitTypes eUnit;
#if defined(MOD_EVENTS_BARBARIANS)
		eUnit = GetRandomBarbarianUnitType(pPlot, UNITAI_FAST_ATTACK);
#else
		eUnit = GetRandomBarbarianUnitType(GC.getMap().getArea(pPlot->getArea()), UNITAI_FAST_ATTACK);
#endif

		if (eUnit != NO_UNIT)
		{
			CvUnit* pUnit = GET_PLAYER(BARBARIAN_PLAYER).initUnit(eUnit, pPlot->getX(), pPlot->getY(), UNITAI_FAST_ATTACK);
			pUnit->finishMoves();
			
#if defined(MOD_EVENTS_BARBARIANS)
			if (MOD_EVENTS_BARBARIANS) {
				GAMEEVENTINVOKE_HOOK(GAMEEVENT_BarbariansSpawnedUnit, pUnit->getOwner(), pUnit->GetID(), pPlot->getX(), pPlot->getY(), eUnit);
			}
#endif

			return;
		}
	}

	m_aeValidBarbSpawnDirections.clear();

	// Look at nearby Plots to see if there are already too many Barbs nearby
	iNumNearbyUnits = 0;

	for(iX = -iRange; iX <= iRange; iX++)
	{
		for(iY = -iRange; iY <= iRange; iY++)
		{
			// Cut off the corners of the area we're looking at that we don't want
			pNearbyPlot = plotXYWithRangeCheck(pPlot->getX(), pPlot->getY(), iX, iY, iRange);

			if(pNearbyPlot != NULL)
			{
				if(pNearbyPlot->getNumUnits() > 0)
				{
					for(iNearbyUnitLoop = 0; iNearbyUnitLoop < pNearbyPlot->getNumUnits(); iNearbyUnitLoop++)
					{
						const CvUnit* const unit = pNearbyPlot->getUnitByIndex(iNearbyUnitLoop);
						if(unit && pNearbyPlot->getUnitByIndex(iNearbyUnitLoop)->isBarbarian())
						{
							iNumNearbyUnits++;
						}
					}
				}
			}
		}
	}

	if(iNumNearbyUnits <= /*2*/ GC.getMAX_BARBARIANS_FROM_CAMP_NEARBY() || bIgnoreMaxBarbarians)
	{
		CvPlot* pLoopPlot;

		// Barbs only get boats after some period of time has passed
		bool bCanSpawnBoats = kGame.getElapsedGameTurns() > /*30*/ GC.getBARBARIAN_NAVAL_UNIT_START_TURN_SPAWN();

		// Look to see if adjacent Tiles are valid locations to spawn a Unit
		for(int iDirectionLoop = 0; iDirectionLoop < NUM_DIRECTION_TYPES; iDirectionLoop++)
		{
			eDirection = (DirectionTypes) iDirectionLoop;
			pLoopPlot = plotDirection(pPlot->getX(), pPlot->getY(), eDirection);

			if(pLoopPlot != NULL)
			{
				if(pLoopPlot->getNumUnits() == 0)
				{
					if(!pLoopPlot->isImpassable() && !pLoopPlot->isMountain())
					{
						if(!pLoopPlot->isCity())
						{
							if(!pLoopPlot->isLake())
							{
								// Water Tiles are only valid when the Barbs have the proper Tech
								if(!pLoopPlot->isWater() || bCanSpawnBoats)
								{
									m_aeValidBarbSpawnDirections.push_back(eDirection);
								}
							}
						}
					}
				}
			}
		}

		// Any valid locations?
		if(m_aeValidBarbSpawnDirections.size() > 0)
		{
			int iIndex = kGame.getJonRandNum(m_aeValidBarbSpawnDirections.size(), "Barb Unit Location Spawn Roll");
			eDirection = (DirectionTypes) m_aeValidBarbSpawnDirections[iIndex];
			CvPlot* pSpawnPlot = plotDirection(pPlot->getX(), pPlot->getY(), eDirection);
			UnitAITypes eUnitAI;
			UnitTypes eUnit;

			// Naval Barbs
			if(pSpawnPlot->isWater())
			{
				eUnitAI = UNITAI_ATTACK_SEA;
			}
			// Land Barbs
			else
			{
				eUnitAI = UNITAI_FAST_ATTACK;
			}

#if defined(MOD_EVENTS_BARBARIANS)
			eUnit = GetRandomBarbarianUnitType(pSpawnPlot, eUnitAI);
#else
			eUnit = GetRandomBarbarianUnitType(GC.getMap().getArea(pSpawnPlot->getArea()), eUnitAI);
#endif

			if(eUnit != NO_UNIT)
			{
				CvUnit* pUnit = GET_PLAYER(BARBARIAN_PLAYER).initUnit(eUnit, pSpawnPlot->getX(), pSpawnPlot->getY(), eUnitAI);
				if (bFinishMoves)
				{
					pUnit->finishMoves();
				}

#if defined(MOD_BUGFIX_MINOR)
				// Stop units from plundered trade routes ending up in the ocean
				if (!pUnit->jumpToNearestValidPlot())
				{
					pUnit->kill(false);	// Could not find a valid spot!
					pUnit = NULL;
				}
#endif

#if defined(MOD_EVENTS_BARBARIANS)
				if (pUnit != NULL && MOD_EVENTS_BARBARIANS) {
					GAMEEVENTINVOKE_HOOK(GAMEEVENT_BarbariansSpawnedUnit, pUnit->getOwner(), pUnit->GetID(), pSpawnPlot->getX(), pSpawnPlot->getY(), eUnit);
				}
#endif
			}
		}
	}
}

//	--------------------------------------------------------------------------------
//	BARBARIAN KINGS
//	A camp can turn into a barbarian city, and every such city has a king of its own. Whoever beats the king in
//	battle gets him and his city. Whoever takes the city gets the king.
//	--------------------------------------------------------------------------------
bool CvBarbarianKingEntry::CacheResults(Database::Results& kResults, CvDatabaseUtility& kUtility)
{
	if(!CvBaseInfo::CacheResults(kResults, kUtility))
		return false;

	const char* szUnit = kResults.GetText("UnitType");
	const char* szLine = kResults.GetText("LineUnitClassType");
	if(szUnit) m_eUnit = (UnitTypes)GC.getInfoTypeForString(szUnit, true);
	if(szLine) m_eLineUnitClass = (UnitClassTypes)GC.getInfoTypeForString(szLine, true);
	m_strCityName = kResults.GetText("CityName");
	m_iLandWeight = kResults.GetInt("LandWeight");
	m_iSeaWeight = kResults.GetInt("SeaWeight");
	return true;
}

//	--------------------------------------------------------------------------------
void CvBarbarians::CacheCityBuildings()
{
	m_veCityBuildings.clear();
	Database::Results kResults;
	if(DB.Execute(kResults, "select Buildings.ID from BarbarianCity_FreeBuildings inner join Buildings on BuildingType = Buildings.Type order by Buildings.ID"))
	{
		while(kResults.Step())
		{
			m_veCityBuildings.push_back((BuildingTypes)kResults.GetInt(0));
		}
	}
}

//	--------------------------------------------------------------------------------
void CvBarbarians::ResetKings()
{
	m_vbKingSeen.assign(m_vpKingInfos.size(), false);
	m_vKings.clear();
	m_vSurrenders.clear();
}

//	--------------------------------------------------------------------------------
/// Are barbarian cities and kings part of this game? They are when a mod brings kings along.
bool CvBarbarians::IsKingsEnabled()
{
	return !m_vpKingInfos.empty() && !GC.getGame().isOption(GAMEOPTION_NO_BARBARIANS);
}

//	--------------------------------------------------------------------------------
int CvBarbarians::FindKing(const CvUnit* pUnit)
{
	if(pUnit != NULL && pUnit->getOwner() == BARBARIAN_PLAYER)
	{
		for(size_t i = 0; i < m_vKings.size(); i++)
		{
			if(m_vKings[i].iUnitID == pUnit->GetID())
				return (int)i;
		}
	}
	return -1;
}

//	--------------------------------------------------------------------------------
/// Is this the unit of a king, whoever owns him now?
bool CvBarbarians::IsKingUnitType(UnitTypes eUnit)
{
	for(size_t i = 0; i < m_vpKingInfos.size(); i++)
	{
		if(m_vpKingInfos[i] != NULL && eUnit != NO_UNIT && m_vpKingInfos[i]->GetUnitType() == eUnit)
			return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
CvBarbarians::KingBond* CvBarbarians::FindBond(int iKing)
{
	for(size_t i = 0; i < m_vKings.size(); i++)
	{
		if(m_vKings[i].iKing == iKing)
			return &m_vKings[i];
	}
	return NULL;
}

//	--------------------------------------------------------------------------------
/// The king whose orders a barbarian follows, or -1. A king with a city commands himself, his raiders, and everyone who is
/// closer to that city than to another king's. Only the guards of camps stay where they are.
int CvBarbarians::FindCommander(const CvUnit* pUnit)
{
	if(pUnit == NULL || pUnit->getOwner() != BARBARIAN_PLAYER || m_vKings.empty())
		return -1;

	const CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	const int iKing = FindKing(pUnit);
	if(iKing >= 0)
		return (kBarbarians.getCity(m_vKings[iKing].iCityID) != NULL) ? iKing : -1;
	if(GC.getBARBARIAN_RAID_RANGE() <= 0 || !pUnit->IsCombatUnit() || pUnit->IsImmobile() || pUnit->isDelayedDeath())
		return -1;

	int iBest = -1;
	int iBestDistance = GC.getBARBARIAN_KING_MUSTER_RANGE() + 1;
	for(size_t i = 0; i < m_vKings.size(); i++)
	{
		// A king who died without an enemy's doing is on this list until the next turn, but gives no more orders
		const CvCity* pCity = kBarbarians.getCity(m_vKings[i].iCityID);
		if(pCity == NULL || kBarbarians.getUnit(m_vKings[i].iUnitID) == NULL)
			continue;
		if(m_vKings[i].kRaid.HasUnit(pUnit->GetID()))
			return (int)i;
		// Ships are of no use to a king without a harbor
		const int iDistance = plotDistance(pUnit->getX(), pUnit->getY(), pCity->getX(), pCity->getY());
		if(iDistance < iBestDistance && (pUnit->getDomainType() != DOMAIN_SEA || pCity->isCoastal()))
		{
			iBest = (int)i;
			iBestDistance = iDistance;
		}
	}
	return (pUnit->plot()->getImprovementType() == GC.getGame().GetBarbarianCampImprovementType()) ? -1 : iBest;
}

//	--------------------------------------------------------------------------------
/// Barbarians heal in and beside the city of a king, and nowhere else
static void HealTroops(const CvCity& kCity)
{
	const int iHeal = GC.getBARBARIAN_KING_CITY_HEAL();
	for(int iDX = -1; iDX <= 1 && iHeal > 0; iDX++)
	{
		for(int iDY = -1; iDY <= 1; iDY++)
		{
			const CvPlot* pPlot = plotXYWithRangeCheck(kCity.getX(), kCity.getY(), iDX, iDY, 1);
			for(int i = 0; pPlot != NULL && i < pPlot->getNumUnits(); i++)
			{
				CvUnit* pUnit = pPlot->getUnitByIndex(i);
				if(pUnit != NULL && pUnit->isBarbarian() && pUnit->IsCombatUnit() && !pUnit->isDelayedDeath() && pUnit->getDamage() > 0)
					pUnit->changeDamage(-min(iHeal, pUnit->getDamage()));
			}
		}
	}
}

//	--------------------------------------------------------------------------------
/// A wild king is as strong as the best unit of his line that barbarians know by now, and never weaker than his own unit row
static void UpdateKingStrength(CvUnit& kUnit, const CvBarbarianKingEntry& kKing)
{
	if(kKing.GetLineUnitClass() == NO_UNITCLASS)
		return;

	int iCombat = 0;
	int iRangedCombat = 0;
	const CvTeamTechs* pTechs = GET_TEAM(BARBARIAN_TEAM).GetTeamTechs();
	const CvUnitEntry* pkFirst = NULL;
	std::vector<bool> vbSeen(GC.getNumUnitClassInfos(), false);
	std::vector<UnitClassTypes> veOpen(1, kKing.GetLineUnitClass());
	vbSeen[kKing.GetLineUnitClass()] = true;
	while(!veOpen.empty())
	{
		const CvUnitClassInfo* pkClass = GC.getUnitClassInfo(veOpen.back());
		veOpen.pop_back();
		const CvUnitEntry* pkUnit = (pkClass && pkClass->getDefaultUnitIndex() >= 0) ? GC.getUnitInfo((UnitTypes)pkClass->getDefaultUnitIndex()) : NULL;
		if(pkUnit == NULL)
			continue;
		if(pkFirst == NULL)
			pkFirst = pkUnit;
		// Upgrades can lead into another line
		if(pkUnit->GetUnitCombatType() != pkFirst->GetUnitCombatType() || pkUnit->GetDomainType() != pkFirst->GetDomainType())
			continue;
		const TechTypes eTech = (TechTypes)pkUnit->GetPrereqAndTech();
		if(eTech != NO_TECH && !pTechs->HasTech(eTech))
			continue;

		iCombat = max(iCombat, pkUnit->GetCombat());
		iRangedCombat = max(iRangedCombat, pkUnit->GetRangedCombat());
		for(int i = 0; i < GC.getNumUnitClassInfos(); i++)
		{
			if(!vbSeen[i] && pkUnit->GetUpgradeUnitClass(i))
			{
				vbSeen[i] = true;
				veOpen.push_back((UnitClassTypes)i);
			}
		}
	}

	if(iCombat > kUnit.GetOwnBaseCombatStrength())
		kUnit.SetBaseCombatStrength(iCombat);
	if(iRangedCombat > kUnit.GetBaseRangedCombatStrength())
		kUnit.SetBaseRangedCombatStrength(iRangedCombat);
}

//	--------------------------------------------------------------------------------
/// Pick a king for a new city on this plot, or -1 if none is left for it
int CvBarbarians::ChooseKing(const CvPlot* pPlot)
{
	const bool bCoastal = pPlot->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN());
	std::vector<int> viWeights(m_vpKingInfos.size(), 0);
	int iTotal = 0;
	for(size_t i = 0; i < m_vpKingInfos.size(); i++)
	{
		const CvBarbarianKingEntry* pkKing = m_vpKingInfos[i];
		if(pkKing == NULL || pkKing->GetUnitType() == NO_UNIT || m_vbKingSeen[i])
			continue;
		viWeights[i] = max(0, pkKing->GetWeight(bCoastal));
		iTotal += viWeights[i];
	}
	if(iTotal <= 0)
		return -1;

	int iRoll = GC.getGame().getJonRandNum(iTotal, "Barbarian king of a new city");
	for(size_t i = 0; i < viWeights.size(); i++)
	{
		iRoll -= viWeights[i];
		if(iRoll < 0)
			return (int)i;
	}
	return -1;
}

//	--------------------------------------------------------------------------------
/// Every camp may turn into a city, as long as a king is left to rule it
void CvBarbarians::DoCities()
{
	if(!IsKingsEnabled())
		return;

	CvGame& kGame = GC.getGame();
	const int iSpeed = max(1, kGame.getGameSpeedInfo().getConstructPercent());
	const ImprovementTypes eCamp = kGame.GetBarbarianCampImprovementType();
	// Players see the city on the turn that is about to begin
	if(eCamp == NO_IMPROVEMENT || (kGame.getElapsedGameTurns() + 1) * 100 < GC.getBARBARIAN_CITY_START_TURN() * iSpeed)
		return;
	if(std::find(m_vbKingSeen.begin(), m_vbKingSeen.end(), false) == m_vbKingSeen.end())
		return;

	CvMap& kMap = GC.getMap();
	for(int iPlotLoop = 0; iPlotLoop < kMap.numPlots(); iPlotLoop++)
	{
		CvPlot* pPlot = kMap.plotByIndexUnchecked(iPlotLoop);
		if(pPlot->getImprovementType() != eCamp)
			continue;
		if(kGame.getJonRandNum(iSpeed * 100, "Barbarian camp becomes a city") >= GC.getBARBARIAN_CITY_CHANCE_PERCENT() * 100)
			continue;
		// Camps may stand closer to a city than another city may
		if(!GET_PLAYER(BARBARIAN_PLAYER).canFound(pPlot->getX(), pPlot->getY()))
			continue;
		const int iKing = ChooseKing(pPlot);
		if(iKing >= 0)
			FoundCity(pPlot, iKing);
	}
}

//	--------------------------------------------------------------------------------
void CvBarbarians::FoundCity(CvPlot* pPlot, int iKing)
{
	const CvBarbarianKingEntry& kKing = *m_vpKingInfos[iKing];
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	const int iX = pPlot->getX();
	const int iY = pPlot->getY();

	// The camp was not cleared, so nobody is paid for it
	pPlot->setImprovementType(NO_IMPROVEMENT);
	m_aiPlotBarbCampSpawnCounter[pPlot->GetPlotIndex()] = -1;
	m_aiPlotBarbCampNumUnitsSpawned[pPlot->GetPlotIndex()] = -1;

	CvCity* pCity = kBarbarians.initCity(iX, iY, true, true, NO_RELIGION, kKing.GetCityName().empty() ? NULL : kKing.GetCityName().c_str());
	if(pCity == NULL)
		return;

	pCity->setPopulation(max(pCity->getPopulation(), GC.getBARBARIAN_CITY_POPULATION()));
	for(size_t i = 0; i < m_veCityBuildings.size(); i++)
	{
		if(pCity->GetCityBuildings()->GetNumBuilding(m_veCityBuildings[i]) <= 0)
			pCity->GetCityBuildings()->SetNumRealBuilding(m_veCityBuildings[i], 1);
	}

	// The king takes the place of the camp's guard, who steps outside
	std::vector<int> viGuards;
	for(int i = 0; i < pPlot->getNumUnits(); i++)
	{
		const CvUnit* pGuard = pPlot->getUnitByIndex(i);
		if(pGuard && pGuard->isBarbarian() && pGuard->IsCombatUnit())
			viGuards.push_back(pGuard->GetID());
	}
	CvUnit* pKing = kBarbarians.initUnit(kKing.GetUnitType(), iX, iY, (UnitAITypes)GC.getUnitInfo(kKing.GetUnitType())->GetDefaultUnitAIType());
	for(size_t i = 0; i < viGuards.size(); i++)
	{
		CvUnit* pGuard = kBarbarians.getUnit(viGuards[i]);
		if(pGuard && !pGuard->jumpToNearestValidPlotWithinRange(2))
			pGuard->kill(false);
	}
	m_vbKingSeen[iKing] = true;
	if(pKing == NULL)
		return;

	UpdateKingStrength(*pKing, kKing);
	pKing->finishMoves();

	KingBond kBond;
	kBond.iKing = iKing;
	kBond.iUnitID = pKing->GetID();
	kBond.iCityID = pCity->GetID();
	m_vKings.push_back(kBond);

	for(int iPlayerLoop = 0; iPlayerLoop < MAX_MAJOR_CIVS; iPlayerLoop++)
	{
		CvPlayerAI& kPlayer = GET_PLAYER((PlayerTypes)iPlayerLoop);
		CvNotifications* pNotifications = kPlayer.GetNotifications();
		if(!kPlayer.isAlive() || pNotifications == NULL || !pPlot->isRevealed(kPlayer.getTeam()))
			continue;
		Localization::String strMessage = Localization::Lookup("TXT_KEY_NOTIFICATION_BARBARIAN_KING");
		strMessage << pKing->getUnitInfo().GetTextKey() << pCity->getNameKey();
		Localization::String strSummary = Localization::Lookup("TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_KING");
		pNotifications->Add(NOTIFICATION_BARBARIAN, strMessage.toUTF8(), strSummary.toUTF8(), iX, iY, -1);
	}
}

//	--------------------------------------------------------------------------------
/// A king's city is an army camp: it trains troops and builds nothing else
void CvBarbarians::DoCityProduction(CvCity* pCity)
{
	const int iRange = GC.getBARBARIAN_KING_MUSTER_RANGE();
	int iNearby = 0;
	for(int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for(int iDY = -iRange; iDY <= iRange; iDY++)
		{
			const CvPlot* pPlot = plotXYWithRangeCheck(pCity->getX(), pCity->getY(), iDX, iDY, iRange);
			for(int i = 0; pPlot != NULL && i < pPlot->getNumUnits(); i++)
			{
				const CvUnit* pUnit = pPlot->getUnitByIndex(i);
				if(pUnit && pUnit->isBarbarian() && pUnit->IsCombatUnit())
					iNearby++;
			}
		}
	}
	if(iNearby >= GC.getBARBARIAN_CITY_MAX_UNITS_NEARBY())
		return;

	// Land units and ships, weighted so that modern troops are far likelier than outdated ones
	std::vector<std::pair<UnitTypes, int> > avChoices[2];
	int aiTotals[2] = {0, 0};
	for(int iUnitLoop = 0; iUnitLoop < GC.getNumUnitInfos(); iUnitLoop++)
	{
		const UnitTypes eUnit = (UnitTypes)iUnitLoop;
		const CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
		if(pkUnit == NULL || pkUnit->GetCombat() <= 0 || !pCity->canTrain(eUnit))
			continue;
		const int iStrength = max(pkUnit->GetCombat(), pkUnit->GetRangedCombat());
		const int iWeight = max(1, iStrength * iStrength / 10);
		const int iSea = (pkUnit->GetDomainType() == DOMAIN_SEA) ? 1 : 0;
		avChoices[iSea].push_back(std::make_pair(eUnit, iWeight));
		aiTotals[iSea] += iWeight;
	}

	CvGame& kGame = GC.getGame();
	const bool bShip = !avChoices[1].empty() && (avChoices[0].empty() || kGame.getJonRandNum(4, "Barbarian city trains a ship") == 0);
	const std::vector<std::pair<UnitTypes, int> >& vChoices = avChoices[bShip ? 1 : 0];
	if(vChoices.empty())
		return;
	int iRoll = kGame.getJonRandNum(aiTotals[bShip ? 1 : 0], "Barbarian city trains a unit");
	for(size_t i = 0; i < vChoices.size(); i++)
	{
		iRoll -= vChoices[i].second;
		if(iRoll < 0)
		{
			pCity->pushOrder(ORDER_TRAIN, vChoices[i].first, GC.getUnitInfo(vChoices[i].first)->GetDefaultUnitAIType(), false, true, false);
			return;
		}
	}
}

//	--------------------------------------------------------------------------------
//	KINGS' TROOPS
//	The barbarians around a king's city are his troops. They gather there until enough of them can leave for a raid: they
//	meet near a city of a civilization, storm it or pillage the land around it, and come home to heal. The tactical AI has
//	no part in this (CvTacticalAI::CommandeerUnits).
//	--------------------------------------------------------------------------------

/// A number of turns at Standard speed, converted to the speed of this game
static int ScaledTurns(int iTurns)
{
	return (iTurns * GC.getGame().getGameSpeedInfo().getConstructPercent() + 50) / 100;
}

//	--------------------------------------------------------------------------------
/// The troops at home wait this close to the city
static int GetHomeRange()
{
	return min(3, GC.getBARBARIAN_KING_MUSTER_RANGE());
}

//	--------------------------------------------------------------------------------
/// Strength of a unit in hundredths, less if it is wounded
static int StrengthOf(const CvUnit& kUnit)
{
	const int iBase = max(kUnit.GetBaseCombatStrength(true), kUnit.GetBaseRangedCombatStrength());
	return iBase * 100 * kUnit.GetCurrHitPoints() / max(1, kUnit.GetMaxHitPoints());
}

//	--------------------------------------------------------------------------------
/// All plots whose distance from a place is within these bounds
static void AddRing(const CvPlot& kPlace, int iMin, int iMax, std::vector<CvPlot*>& vpPlots)
{
	for(int iDX = -iMax; iDX <= iMax; iDX++)
	{
		for(int iDY = -iMax; iDY <= iMax; iDY++)
		{
			CvPlot* pPlot = plotXYWithRangeCheck(kPlace.getX(), kPlace.getY(), iDX, iDY, iMax);
			if(pPlot != NULL && plotDistance(kPlace.getX(), kPlace.getY(), pPlot->getX(), pPlot->getY()) >= iMin)
				vpPlots.push_back(pPlot);
		}
	}
}

//	--------------------------------------------------------------------------------
/// Strength of a city and of its owner's units around it, in hundredths
static int DefenseOf(const CvCity& kCity)
{
	int iDefense = kCity.getStrengthValue();
	std::vector<CvPlot*> vpPlots;
	AddRing(*kCity.plot(), 0, GC.getBARBARIAN_RAID_DEFENSE_RANGE(), vpPlots);
	for(size_t i = 0; i < vpPlots.size(); i++)
	{
		for(int iUnit = 0; iUnit < vpPlots[i]->getNumUnits(); iUnit++)
		{
			const CvUnit* pUnit = vpPlots[i]->getUnitByIndex(iUnit);
			if(pUnit != NULL && pUnit->getOwner() == kCity.getOwner() && pUnit->IsCombatUnit() && !pUnit->isDelayedDeath())
				iDefense += StrengthOf(*pUnit);
		}
	}
	return max(1, iDefense);
}

//	--------------------------------------------------------------------------------
/// An improvement of this player that troops on land can pillage
static bool IsLoot(const CvPlot& kPlot, PlayerTypes eOwner)
{
	const ImprovementTypes eImprovement = kPlot.getImprovementType();
	if(kPlot.getOwner() != eOwner || eImprovement == NO_IMPROVEMENT || kPlot.IsImprovementPillaged() || kPlot.isWater() || kPlot.isCity())
		return false;
	const CvImprovementEntry* pkImprovement = GC.getImprovementInfo(eImprovement);
	return pkImprovement != NULL && !pkImprovement->IsPermanent() && !pkImprovement->IsGoody() && eImprovement != (ImprovementTypes)GC.getRUINS_IMPROVEMENT();
}

//	--------------------------------------------------------------------------------
static bool HasLoot(const CvCity& kCity)
{
	std::vector<CvPlot*> vpPlots;
	AddRing(*kCity.plot(), 1, GC.getBARBARIAN_RAID_DEFENSE_RANGE(), vpPlots);
	for(size_t i = 0; i < vpPlots.size(); i++)
	{
		if(IsLoot(*vpPlots[i], kCity.getOwner()))
			return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Is a worker, a settler or another unit here that cannot fight? Only of interest where nobody defends it
static bool HasPrey(const CvPlot& kPlot)
{
	for(int i = 0; i < kPlot.getNumUnits(); i++)
	{
		const CvUnit* pUnit = kPlot.getUnitByIndex(i);
		if(pUnit != NULL && !pUnit->IsCombatUnit() && !pUnit->isTrade() && !pUnit->isDelayedDeath() && pUnit->getDomainType() != DOMAIN_AIR
		    && !pUnit->isInvisible(BARBARIAN_TEAM, false) && GET_TEAM(BARBARIAN_TEAM).isAtWar(pUnit->getTeam()))
			return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Troops on land do not embark
static int GetRouteFlags(const CvUnit& kUnit, const CvPlot& kGoal)
{
	return (kUnit.getDomainType() == DOMAIN_SEA || kUnit.plot()->isWater() || kGoal.isWater()) ? 0 : CvUnit::MOVEFLAG_NO_WATER_ON_PATH;
}

//	--------------------------------------------------------------------------------
/// Can the unit move to this plot, or attack it, before its turn ends?
static bool CanReachNow(const CvUnit& kUnit, CvPlot* pPlot)
{
	int iTurns = 0;
	return kUnit.GetTurnsToReachTargetEstimate(pPlot, 0, 1) <= 1 && kUnit.GeneratePath(pPlot, GetRouteFlags(kUnit, *pPlot), false, &iTurns) && iTurns <= 1;
}

//	--------------------------------------------------------------------------------
/// The best enemy around a place that a unit can strike now, or NULL. With bCatch it also catches workers and the like. It
/// leaves alone who is within two tiles of pShun.
static CvPlot* ChooseTarget(CvUnit* pUnit, const CvPlot& kPlace, int iRange, bool bCatch, const CvPlot* pShun)
{
	CvPlot* pBestPlot = NULL;
	int iBestScore = 0;
	for(int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for(int iDY = -iRange; iDY <= iRange; iDY++)
		{
			CvPlot* pPlot = plotXYWithRangeCheck(kPlace.getX(), kPlace.getY(), iDX, iDY, iRange);
			if(pPlot == NULL || pPlot->isCity() || !pPlot->isVisible(BARBARIAN_TEAM))
				continue;
			if(pShun != NULL && plotDistance(pPlot->getX(), pPlot->getY(), pShun->getX(), pShun->getY()) <= 2)
				continue;

			int iScore = 0;
			const CvUnit* pDefender = pPlot->getBestDefender(NO_PLAYER, BARBARIAN_PLAYER, pUnit, true).pointer();
			if(pDefender == NULL)
			{
				if(!bCatch || !HasPrey(*pPlot) || !pUnit->canMoveOrAttackInto(*pPlot) || !CanReachNow(*pUnit, pPlot))
					continue;
				iScore = 300;
			}
			else
			{
				int iDealt = 0;
				int iTaken = 0;
				if(pUnit->IsCanAttackRanged())
				{
					if(!pUnit->canRangeStrikeAt(pPlot->getX(), pPlot->getY()))
						continue;
					iDealt = pUnit->GetRangeCombatDamage(pDefender, NULL, false);
				}
				else
				{
					if(!pUnit->canMoveOrAttackInto(*pPlot) || !CanReachNow(*pUnit, pPlot))
						continue;
					const int iAttack = pUnit->GetMaxAttackStrength(pUnit->plot(), pPlot, pDefender);
					const int iDefense = pDefender->GetMaxDefenseStrength(pPlot, pUnit);
					iDealt = pUnit->getCombatDamage(iAttack, iDefense, pUnit->getDamage(), false, false, false);
					iTaken = pDefender->getCombatDamage(iDefense, iAttack, pDefender->getDamage(), false, false, false);
				}

				// A unit strikes when it wins the exchange, and never risks its last third
				const bool bKills = iDealt >= pDefender->GetCurrHitPoints();
				if((!bKills && iDealt < iTaken) || pUnit->GetCurrHitPoints() - iTaken < pUnit->GetMaxHitPoints() / 3)
					continue;
				iScore = 200 + 2 * iDealt - iTaken + (bKills ? 200 : 0);
			}
			if(iScore > iBestScore)
			{
				iBestScore = iScore;
				pBestPlot = pPlot;
			}
		}
	}
	return pBestPlot;
}

//	--------------------------------------------------------------------------------
/// Strike the best enemy around a place. False = there is none
static bool Strike(CvUnit* pUnit, const CvPlot& kPlace, int iRange, bool bCatch, const CvPlot* pShun = NULL)
{
	const CvPlot* pPlot = ChooseTarget(pUnit, kPlace, iRange, bCatch, pShun);
	if(pPlot == NULL)
		return false;

	if(pUnit->IsCanAttackRanged() && pPlot->getBestDefender(NO_PLAYER, BARBARIAN_PLAYER, pUnit, true).pointer() != NULL)
		pUnit->PushMission(CvTypes::getMISSION_RANGE_ATTACK(), pPlot->getX(), pPlot->getY());
	else
		pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pPlot->getX(), pPlot->getY(), GetRouteFlags(*pUnit, *pPlot));
	return true;
}

//	--------------------------------------------------------------------------------
/// Can the unit hurt a city without dying for nothing?
static bool CanStorm(const CvUnit& kUnit, const CvCity& kCity)
{
	const int iLeft = kCity.GetMaxHitPoints() - kCity.getDamage();
	// Shots never take the last hit point
	if(kUnit.IsCanAttackRanged())
		return iLeft > 1;
	if(!kUnit.IsCanAttackWithMove())
		return false;
	const int iAttack = kUnit.GetMaxAttackStrength(kUnit.plot(), kCity.plot(), NULL);
	const int iDefense = kCity.getStrengthValue();
	return kUnit.getCombatDamage(iDefense, iAttack, kCity.getDamage(), false, true, false) < kUnit.GetCurrHitPoints()
	    || kUnit.getCombatDamage(iAttack, iDefense, kUnit.getDamage(), false, false, true) >= iLeft;
}

//	--------------------------------------------------------------------------------
/// Shoot at a city or storm it. False = not possible from here
static bool StrikeCity(CvUnit* pUnit, const CvCity& kCity)
{
	CvPlot* pPlot = kCity.plot();
	if(pUnit->IsCanAttackRanged())
	{
		if(pUnit->canEverRangeStrikeAt(pPlot->getX(), pPlot->getY()) && pUnit->canSetUpForRangedAttack(NULL))
			pUnit->setSetUpForRangedAttack(true);
		if(!pUnit->canRangeStrikeAt(pPlot->getX(), pPlot->getY()))
			return false;
		pUnit->PushMission(CvTypes::getMISSION_RANGE_ATTACK(), pPlot->getX(), pPlot->getY());
		return true;
	}
	if(!pUnit->canMoveOrAttackInto(*pPlot) || !CanReachNow(*pUnit, pPlot))
		return false;
	pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pPlot->getX(), pPlot->getY(), GetRouteFlags(*pUnit, *pPlot));
	return true;
}

//	--------------------------------------------------------------------------------
/// Send a unit towards the closest of these plots where it can stay. False = it did not move
static bool GoToClosest(CvUnit* pUnit, const std::vector<CvPlot*>& vpGoals)
{
	const bool bShip = pUnit->getDomainType() == DOMAIN_SEA;
	std::vector<std::pair<int, int> > vOrder;
	for(size_t i = 0; i < vpGoals.size(); i++)
	{
		const CvPlot& kPlot = *vpGoals[i];
		if(kPlot.isWater() == bShip && !kPlot.isCity() && pUnit->canMoveInto(kPlot, CvUnit::MOVEFLAG_DESTINATION | CvUnit::MOVEFLAG_PRETEND_CORRECT_EMBARK_STATE))
			vOrder.push_back(std::make_pair(plotDistance(pUnit->getX(), pUnit->getY(), kPlot.getX(), kPlot.getY()), kPlot.GetPlotIndex()));
	}
	std::sort(vOrder.begin(), vOrder.end());

	// A failed search is slow, so a unit that cannot reach the first few stays where it is
	for(size_t i = 0; i < vOrder.size() && i < 5; i++)
	{
		const CvPlot* pGoal = GC.getMap().plotByIndex(vOrder[i].second);
		const int iFlags = GetRouteFlags(*pUnit, *pGoal);
		if(!pUnit->GeneratePath(pGoal, iFlags))
			continue;
		const int iUnitID = pUnit->GetID();
		const CvPlot* pFrom = pUnit->plot();
		pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pGoal->getX(), pGoal->getY(), iFlags);
		pUnit = GET_PLAYER(BARBARIAN_PLAYER).getUnit(iUnitID);
		return pUnit != NULL && pUnit->plot() != pFrom;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Steps from a king's city to every plot that troops like this unit can get to, or -1. Cities of others are where a way ends
static void MeasureWays(const CvPlot& kHome, const CvUnit& kUnit, int iMaxSteps, std::vector<int>& viSteps)
{
	CvMap& kMap = GC.getMap();
	const bool bShip = kUnit.getDomainType() == DOMAIN_SEA;
	viSteps.assign(kMap.numPlots(), -1);
	viSteps[kHome.GetPlotIndex()] = 0;
	std::vector<int> viOpen(1, kHome.GetPlotIndex());
	for(size_t i = 0; i < viOpen.size(); i++)
	{
		const CvPlot* pPlot = kMap.plotByIndex(viOpen[i]);
		const int iSteps = viSteps[viOpen[i]] + 1;
		if(iSteps > iMaxSteps || (pPlot->isCity() && pPlot->getOwner() != BARBARIAN_PLAYER))
			continue;
		for(int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
		{
			const CvPlot* pNext = plotDirection(pPlot->getX(), pPlot->getY(), (DirectionTypes)iDirection);
			if(pNext == NULL || viSteps[pNext->GetPlotIndex()] >= 0)
				continue;
			if(!pNext->isCity() && (pNext->isWater() != bShip || !kUnit.canEnterTerrain(*pNext)))
				continue;
			viSteps[pNext->GetPlotIndex()] = iSteps;
			viOpen.push_back(pNext->GetPlotIndex());
		}
	}
}

//	--------------------------------------------------------------------------------
/// Follow the way from a city back to the king's city until it is far enough away for troops to meet there
static int FindMeetingPlot(const std::vector<int>& viSteps, const CvPlot& kCity)
{
	const CvPlot* pPlot = &kCity;
	while(pPlot != NULL && viSteps[pPlot->GetPlotIndex()] > 0 && plotDistance(pPlot->getX(), pPlot->getY(), kCity.getX(), kCity.getY()) < GC.getBARBARIAN_RAID_MEETING_DISTANCE())
	{
		const CvPlot* pNext = NULL;
		for(int iDirection = 0; iDirection < NUM_DIRECTION_TYPES && pNext == NULL; iDirection++)
		{
			const CvPlot* pLoopPlot = plotDirection(pPlot->getX(), pPlot->getY(), (DirectionTypes)iDirection);
			if(pLoopPlot != NULL && viSteps[pLoopPlot->GetPlotIndex()] == viSteps[pPlot->GetPlotIndex()] - 1 && (!pLoopPlot->isCity() || pLoopPlot->getOwner() == BARBARIAN_PLAYER))
				pNext = pLoopPlot;
		}
		pPlot = pNext;
	}
	return (pPlot != NULL) ? pPlot->GetPlotIndex() : -1;
}

//	--------------------------------------------------------------------------------
static const CvPlot* GetMeetingPlot(const CvBarbarians::KingRaid& kRaid, const CvUnit& kUnit)
{
	return GC.getMap().plotByIndex((kUnit.getDomainType() == DOMAIN_SEA) ? kRaid.iSeaMeeting : kRaid.iLandMeeting);
}

//	--------------------------------------------------------------------------------
static bool IsAtMeeting(const CvBarbarians::KingRaid& kRaid, const CvUnit& kUnit)
{
	const CvPlot* pMeeting = GetMeetingPlot(kRaid, kUnit);
	return pMeeting != NULL && plotDistance(kUnit.getX(), kUnit.getY(), pMeeting->getX(), pMeeting->getY()) <= 2;
}

//	--------------------------------------------------------------------------------
/// Go to a place behind the front line, at least so far from the city that is raided
static bool GoBehindFront(CvUnit* pUnit, const CvPlot& kPlace, const CvPlot& kCity, int iMinDistance)
{
	std::vector<CvPlot*> vpPlots;
	std::vector<CvPlot*> vpGoals;
	AddRing(kPlace, 0, 2, vpPlots);
	for(size_t i = 0; i < vpPlots.size(); i++)
	{
		if(plotDistance(vpPlots[i]->getX(), vpPlots[i]->getY(), kCity.getX(), kCity.getY()) >= iMinDistance)
			vpGoals.push_back(vpPlots[i]);
	}
	return GoToClosest(pUnit, vpGoals);
}

//	--------------------------------------------------------------------------------
/// The raiders go home, and the next raid has to wait
static void EndRaid(CvBarbarians::KingRaid& kRaid)
{
	const int iTurn = GC.getGame().getGameTurn();
	kRaid.ePhase = CvBarbarians::RAID_RETURN;
	kRaid.bKing = false;
	kRaid.iPhaseTurn = iTurn;
	kRaid.iReadyTurn = -1;
	kRaid.iNextTurn = iTurn + ScaledTurns(GC.getBARBARIAN_RAID_PAUSE_TURNS());
}

//	--------------------------------------------------------------------------------
/// Is another king already after this player?
static bool IsRaided(PlayerTypes ePlayer)
{
	const std::vector<CvBarbarians::KingBond>& vKings = CvBarbarians::GetKings();
	for(size_t i = 0; i < vKings.size(); i++)
	{
		if(vKings[i].kRaid.IsActive() && vKings[i].kRaid.eTarget == ePlayer)
			return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
static bool IsRaider(int iUnitID)
{
	const std::vector<CvBarbarians::KingBond>& vKings = CvBarbarians::GetKings();
	for(size_t i = 0; i < vKings.size(); i++)
	{
		if(vKings[i].kRaid.HasUnit(iUnitID))
			return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Send raiders to the city that they outmatch most, if there is one for them
static void StartRaid(CvBarbarians::KingBond& kBond, const std::vector<int>& viTroops)
{
	CvGame& kGame = GC.getGame();
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	CvBarbarians::KingRaid& kRaid = kBond.kRaid;
	const int iTurn = kGame.getGameTurn();
	const int iGuards = GC.getBARBARIAN_RAID_GUARDS();
	const int iMinUnits = max(1, GC.getBARBARIAN_RAID_MIN_UNITS());
	if((int)viTroops.size() < iGuards + iMinUnits)
		return;
	if(kRaid.iReadyTurn < 0)
		kRaid.iReadyTurn = iTurn;
	// Until the release turn no barbarian can enter the land of a civilization
	if(iTurn < kRaid.iNextTurn || iTurn < kGame.GetBarbarianReleaseTurn())
		return;

	const CvPlot& kHome = *kBarbarians.getCity(kBond.iCityID)->plot();
	std::vector<CvCity*> vpCities;
	for(int iPlayerLoop = 0; iPlayerLoop < MAX_MAJOR_CIVS; iPlayerLoop++)
	{
		CvPlayerAI& kPlayer = GET_PLAYER((PlayerTypes)iPlayerLoop);
		if(!kPlayer.isAlive() || !GET_TEAM(BARBARIAN_TEAM).isAtWar(kPlayer.getTeam()) || IsRaided((PlayerTypes)iPlayerLoop))
			continue;
		int iLoop = 0;
		for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			if(plotDistance(kHome.getX(), kHome.getY(), pCity->getX(), pCity->getY()) <= GC.getBARBARIAN_RAID_RANGE())
				vpCities.push_back(pCity);
		}
	}
	if(vpCities.empty())
		return;

	// The strongest go first, and the ways on land [0] and at sea [1] are the same for all of them
	std::vector<std::pair<int, int> > vTroops;
	std::vector<int> aviSteps[2];
	for(size_t i = 0; i < viTroops.size(); i++)
	{
		const CvUnit* pUnit = kBarbarians.getUnit(viTroops[i]);
		const bool bShip = pUnit->getDomainType() == DOMAIN_SEA;
		vTroops.push_back(std::make_pair(-StrengthOf(*pUnit), pUnit->GetID()));
		if(aviSteps[bShip ? 1 : 0].empty() && !pUnit->isEmbarked())
			MeasureWays(kHome, *pUnit, 2 * GC.getBARBARIAN_RAID_RANGE(), aviSteps[bShip ? 1 : 0]);
	}
	std::sort(vTroops.begin(), vTroops.end());

	const bool bPillage = iTurn >= kRaid.iReadyTurn + ScaledTurns(GC.getBARBARIAN_RAID_WAIT_TURNS());
	const CvCity* pTarget = NULL;
	int iBestRatio = 0;
	int iBestDistance = 0;
	for(size_t iCity = 0; iCity < vpCities.size(); iCity++)
	{
		const CvCity* pCity = vpCities[iCity];
		const int iCityPlot = pCity->plot()->GetPlotIndex();
		const int iDistance = plotDistance(kHome.getX(), kHome.getY(), pCity->getX(), pCity->getY());
		// Either everyone storms the city, or those on land pillage. Barbarian ships cannot
		for(int iTry = 0; iTry < 2; iTry++)
		{
			const bool bAssault = iTry == 0;
			if(!bAssault && (!bPillage || !HasLoot(*pCity)))
				break;

			std::vector<std::pair<int, int> > vUnits;
			for(size_t i = 0; i < vTroops.size(); i++)
			{
				const CvUnit* pUnit = kBarbarians.getUnit(vTroops[i].second);
				const int iSea = (pUnit->getDomainType() == DOMAIN_SEA) ? 1 : 0;
				const std::vector<int>& viSteps = aviSteps[iSea];
				if((bAssault || iSea == 0) && !viSteps.empty() && viSteps[iCityPlot] >= 0 && viSteps[pUnit->plot()->GetPlotIndex()] >= 0)
					vUnits.push_back(vTroops[i]);
			}
			// Those who cannot go there are the first guards, and the weakest of the others are the next
			const int iMore = max(0, iGuards - (int)(vTroops.size() - vUnits.size()));
			if((int)vUnits.size() < iMinUnits + iMore)
				continue;
			vUnits.resize(vUnits.size() - iMore);
			int iStrength = 0;
			for(size_t i = 0; i < vUnits.size(); i++)
			{
				iStrength -= vUnits[i].first;
			}
			const int iRatio = (int)((__int64)iStrength * 100 / DefenseOf(*pCity));
			if(bAssault && iRatio < GC.getBARBARIAN_RAID_ASSAULT_PERCENT())
				continue;

			if(pTarget == NULL || iRatio > iBestRatio || (iRatio == iBestRatio && iDistance < iBestDistance))
			{
				pTarget = pCity;
				iBestRatio = iRatio;
				iBestDistance = iDistance;
				kRaid.bAssault = bAssault;
				kRaid.iStrength = iStrength;
				kRaid.vRaiders.clear();
				for(size_t i = 0; i < vUnits.size(); i++)
				{
					const CvBarbarians::Raider kRaider = { vUnits[i].second, -1 };
					kRaid.vRaiders.push_back(kRaider);
				}
			}
			break;
		}
	}
	if(pTarget == NULL)
		return;

	kRaid.ePhase = CvBarbarians::RAID_MARCH;
	kRaid.eTarget = pTarget->getOwner();
	kRaid.iTargetCityID = pTarget->GetID();
	kRaid.iPhaseTurn = iTurn;
	kRaid.iMeetingTurn = -1;
	kRaid.iLandMeeting = -1;
	kRaid.iSeaMeeting = -1;
	for(size_t i = 0; i < kRaid.vRaiders.size(); i++)
	{
		const bool bShip = kBarbarians.getUnit(kRaid.vRaiders[i].iUnitID)->getDomainType() == DOMAIN_SEA;
		int& iMeeting = bShip ? kRaid.iSeaMeeting : kRaid.iLandMeeting;
		if(iMeeting < 0)
			iMeeting = FindMeetingPlot(aviSteps[bShip ? 1 : 0], *pTarget->plot());
	}

	// The king goes only where he is sure to win, and not alone on land or at sea
	const CvUnit* pKing = kBarbarians.getUnit(kBond.iUnitID);
	kRaid.bKing = GC.getBARBARIAN_RAID_KING_PERCENT() > 0 && iBestRatio >= GC.getBARBARIAN_RAID_KING_PERCENT() && GetMeetingPlot(kRaid, *pKing) != NULL
	              && pKing->GetCurrHitPoints() * 100 >= pKing->GetMaxHitPoints() * GC.getBARBARIAN_RAID_KING_HEALTH_PERCENT();

	CvNotifications* pNotifications = GET_PLAYER(kRaid.eTarget).GetNotifications();
	if(pNotifications != NULL)
	{
		Localization::String strMessage = Localization::Lookup("TXT_KEY_NOTIFICATION_BARBARIAN_RAID");
		strMessage << pKing->getUnitInfo().GetTextKey() << pTarget->getNameKey();
		Localization::String strSummary = Localization::Lookup("TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_RAID");
		pNotifications->Add(NOTIFICATION_BARBARIAN, strMessage.toUTF8(), strSummary.toUTF8(), pTarget->getX(), pTarget->getY(), -1);
	}
}

//	--------------------------------------------------------------------------------
/// When barbarians learn a technology, Super Power's scripts kill their outdated units and put new ones in the same places.
/// Those take over from the raiders who stood there
static void ReplaceRaiders(CvBarbarians::KingRaid& kRaid)
{
	for(size_t i = 0; i < kRaid.vRaiders.size(); i++)
	{
		CvBarbarians::Raider& kRaider = kRaid.vRaiders[i];
		const CvUnit* pUnit = GET_PLAYER(BARBARIAN_PLAYER).getUnit(kRaider.iUnitID);
		const CvPlot* pPlot = GC.getMap().plotByIndex(kRaider.iPlot);
		for(int iUnit = 0; (pUnit == NULL || pUnit->isDelayedDeath()) && pPlot != NULL && iUnit < pPlot->getNumUnits(); iUnit++)
		{
			const CvUnit* pLoopUnit = pPlot->getUnitByIndex(iUnit);
			if(pLoopUnit != NULL && pLoopUnit->isBarbarian() && pLoopUnit->IsCombatUnit() && !pLoopUnit->isDelayedDeath()
			    && pLoopUnit->getGameTurnCreated() == GC.getGame().getGameTurn() && !IsRaider(pLoopUnit->GetID()))
			{
				kRaider.iUnitID = pLoopUnit->GetID();
				pUnit = pLoopUnit;
			}
		}
	}
}

//	--------------------------------------------------------------------------------
/// Once per turn a king decides whether his troops gather, leave, fight or come home
static void PlanRaid(CvBarbarians::KingBond& kBond, const std::vector<int>& viTroops)
{
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	CvBarbarians::KingRaid& kRaid = kBond.kRaid;
	const int iTurn = GC.getGame().getGameTurn();
	if(kRaid.iPlannedTurn == iTurn)
		return;
	kRaid.iPlannedTurn = iTurn;

	// No way is longer than twice the range, so whoever needs more turns than that is stuck. Raiders are home when they are with
	// the other troops: from farther away the rest of the way could lead around water or mountains, and out of their king's reach
	const CvPlot& kHome = *kBarbarians.getCity(kBond.iCityID)->plot();
	const bool bStuck = iTurn >= kRaid.iPhaseTurn + 2 * GC.getBARBARIAN_RAID_RANGE();
	int iStrength = 0;
	int iArrived = 0;
	for(size_t i = kRaid.vRaiders.size(); i-- > 0;)
	{
		const CvUnit* pUnit = kBarbarians.getUnit(kRaid.vRaiders[i].iUnitID);
		if(pUnit == NULL || pUnit->isDelayedDeath()
		    || (!kRaid.IsActive() && (bStuck || plotDistance(pUnit->getX(), pUnit->getY(), kHome.getX(), kHome.getY()) <= GetHomeRange())))
		{
			kRaid.vRaiders.erase(kRaid.vRaiders.begin() + i);
			continue;
		}
		iStrength += StrengthOf(*pUnit);
		if(IsAtMeeting(kRaid, *pUnit))
			iArrived++;
	}

	if(!kRaid.IsActive())
	{
		if(kRaid.vRaiders.empty())
			kRaid.ePhase = CvBarbarians::RAID_NONE;
		if(kRaid.ePhase == CvBarbarians::RAID_NONE)
			StartRaid(kBond, viTroops);
		return;
	}

	const CvCity* pTarget = GET_PLAYER(kRaid.eTarget).getCity(kRaid.iTargetCityID);
	if(pTarget == NULL || kRaid.vRaiders.empty() || iStrength * 100 <= kRaid.iStrength * (100 - GC.getBARBARIAN_RAID_LOSS_PERCENT()))
	{
		EndRaid(kRaid);
		return;
	}
	const CvUnit* pKing = kBarbarians.getUnit(kBond.iUnitID);
	if(pKing->GetCurrHitPoints() * 100 <= pKing->GetMaxHitPoints() * GC.getBARBARIAN_RAID_KING_RETREAT_PERCENT())
		kRaid.bKing = false;

	if(kRaid.ePhase == CvBarbarians::RAID_MARCH)
	{
		const int iUnits = (int)kRaid.vRaiders.size();
		if(kRaid.iMeetingTurn < 0 && iArrived * 2 >= iUnits)
			kRaid.iMeetingTurn = iTurn;
		if(iArrived == iUnits || (kRaid.iMeetingTurn >= 0 && iTurn >= kRaid.iMeetingTurn + ScaledTurns(GC.getBARBARIAN_RAID_MEETING_TURNS())))
		{
			kRaid.ePhase = CvBarbarians::RAID_ATTACK;
			kRaid.iPhaseTurn = iTurn;
		}
		else if(bStuck)
		{
			EndRaid(kRaid);
		}
	}
	else if(iTurn >= kRaid.iPhaseTurn + ScaledTurns(GC.getBARBARIAN_RAID_TURNS()) || (!kRaid.bAssault && !HasLoot(*pTarget)))
	{
		EndRaid(kRaid);
	}
}

//	--------------------------------------------------------------------------------
/// One move or strike of a raider. False = nothing is left for him to do this turn
static bool StepRaider(CvUnit* pUnit, const CvBarbarians::KingRaid& kRaid, const CvPlot& kHome)
{
	std::vector<CvPlot*> vpGoals;
	const CvCity* pCity = kRaid.IsActive() ? GET_PLAYER(kRaid.eTarget).getCity(kRaid.iTargetCityID) : NULL;
	const CvPlot* pMeeting = GetMeetingPlot(kRaid, *pUnit);
	if(pCity == NULL || pMeeting == NULL)
	{
		if(plotDistance(pUnit->getX(), pUnit->getY(), kHome.getX(), kHome.getY()) <= GetHomeRange())
			return false;
		AddRing(kHome, 1, GetHomeRange(), vpGoals);
		return GoToClosest(pUnit, vpGoals);
	}

	const CvPlot& kCity = *pCity->plot();
	const CvPlot& kHere = *pUnit->plot();
	const bool bAttack = kRaid.ePhase == CvBarbarians::RAID_ATTACK;
	const bool bStorm = bAttack && kRaid.bAssault && CanStorm(*pUnit, *pCity);
	if(bStorm && StrikeCity(pUnit, *pCity))
		return true;
	// Pillaging heals, so in an assault it is for those who are too weak to storm the city
	if(bAttack && !bStorm && IsLoot(kHere, kRaid.eTarget) && pUnit->canPillage(&kHere))
	{
		pUnit->PushMission(CvTypes::getMISSION_PILLAGE());
		return true;
	}
	if(Strike(pUnit, kHere, max(pUnit->GetRange(), pUnit->baseMoves()), true))
		return true;

	if(bStorm)
	{
		const int iDistance = plotDistance(kHere.getX(), kHere.getY(), kCity.getX(), kCity.getY());
		const int iRange = pUnit->IsCanAttackRanged() ? pUnit->GetRange() : 1;
		if(pUnit->IsCanAttackRanged() ? pUnit->canEverRangeStrikeAt(kCity.getX(), kCity.getY()) : iDistance <= 1)
			return false;
		AddRing(kCity, 1, iRange, vpGoals);
		// He needs a clear shot, but cannot tell before he sees the city
		for(size_t i = vpGoals.size(); i-- > 0 && pUnit->IsCanAttackRanged() && kCity.isVisible(BARBARIAN_TEAM);)
		{
			if(!pUnit->canEverRangeStrikeAt(kCity.getX(), kCity.getY(), vpGoals[i]))
				vpGoals.erase(vpGoals.begin() + i);
		}
		if(GoToClosest(pUnit, vpGoals))
			return true;
		// Others are in the way
		if(iDistance <= iRange + 1)
			return false;
		vpGoals.clear();
		AddRing(kCity, iRange + 1, iRange + 1, vpGoals);
		return GoToClosest(pUnit, vpGoals);
	}
	if(bAttack)
	{
		std::vector<CvPlot*> vpPlots;
		AddRing(kCity, 1, GC.getBARBARIAN_RAID_DEFENSE_RANGE(), vpPlots);
		for(size_t i = 0; i < vpPlots.size(); i++)
		{
			if((pUnit->getUnitInfo().IsPillage() && IsLoot(*vpPlots[i], kRaid.eTarget)) || (vpPlots[i]->isVisible(BARBARIAN_TEAM) && HasPrey(*vpPlots[i])))
				vpGoals.push_back(vpPlots[i]);
		}
		if(GoToClosest(pUnit, vpGoals))
			return true;
	}
	return !IsAtMeeting(kRaid, *pUnit) && GoBehindFront(pUnit, *pMeeting, kCity, GC.getBARBARIAN_RAID_MEETING_DISTANCE() - 1);
}

//	--------------------------------------------------------------------------------
/// One move or strike of a unit that stays by the king's city. False = nothing is left for it to do this turn
static bool StepGuard(CvUnit* pUnit, const CvPlot& kHome)
{
	if(Strike(pUnit, kHome, GC.getBARBARIAN_KING_MUSTER_RANGE(), true))
		return true;

	// The places next to the city are for the wounded, who heal there. The city itself is the king's
	const bool bHurt = pUnit->getDamage() > 0 && GC.getBARBARIAN_KING_CITY_HEAL() > 0;
	const int iMin = bHurt ? 1 : min(2, GetHomeRange());
	const int iMax = bHurt ? 1 : GetHomeRange();
	const int iDistance = plotDistance(pUnit->getX(), pUnit->getY(), kHome.getX(), kHome.getY());
	if(iDistance >= iMin && iDistance <= iMax)
		return false;
	std::vector<CvPlot*> vpGoals;
	AddRing(kHome, iMin, iMax, vpGoals);
	if(GoToClosest(pUnit, vpGoals))
		return true;
	if(iDistance >= 1 && iDistance <= GetHomeRange())
		return false;
	vpGoals.clear();
	AddRing(kHome, 1, GetHomeRange(), vpGoals);
	return GoToClosest(pUnit, vpGoals);
}

//	--------------------------------------------------------------------------------
/// Orders for one of a king's troops. False = a fight is on screen, and the next update carries on from here
bool CvBarbarians::DoTroop(int iKing, int iUnitID)
{
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	CvUnit* pUnit = kBarbarians.getUnit(iUnitID);
	if(pUnit == NULL || pUnit->isDelayedDeath() || pUnit->TurnProcessed())
		return true;

	for(int iStep = 0; iStep < 8 && pUnit->canMove(); iStep++)
	{
		const KingBond* pBond = FindBond(iKing);
		const CvCity* pCity = (pBond != NULL) ? kBarbarians.getCity(pBond->iCityID) : NULL;
		if(pCity == NULL)
			return true;
		if(!(pBond->kRaid.HasUnit(iUnitID) ? StepRaider(pUnit, pBond->kRaid, *pCity->plot()) : StepGuard(pUnit, *pCity->plot())))
			break;
		pUnit = kBarbarians.getUnit(iUnitID);
		if(pUnit == NULL || pUnit->isDelayedDeath())
			return true;
		if(pUnit->isFighting() || pUnit->isInCombat())
			return false;
	}

	if(!pUnit->hasMoved() && pUnit->canFortify(pUnit->plot()))
	{
		pUnit->PushMission(CvTypes::getMISSION_FORTIFY());
		pUnit->SetFortifiedThisTurn(true);
	}
	pUnit->finishMoves();
	pUnit->SetTurnProcessed(true);
	return true;
}

//	--------------------------------------------------------------------------------
/// While a king is out, the troops that his city trains can fill it. One of them leaves when he returns
static void MakeRoomForKing(const CvUnit* pKing, const CvPlot* pHome)
{
	for(int iI = pHome->getNumUnits() - 1; iI >= 0 && pHome->getNumFriendlyUnitsOfType(pKing) >= pHome->getUnitLimit(); iI--)
	{
		CvUnit* pLoopUnit = pHome->getUnitByIndex(iI);
		if(pLoopUnit == NULL || pLoopUnit->isDelayedDeath() || !pLoopUnit->canMove() || !pLoopUnit->AreUnitsOfSameType(*pKing))
			continue;
		for(int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
		{
			const CvPlot* pPlot = plotDirection(pHome->getX(), pHome->getY(), (DirectionTypes)iDirection);
			if(pPlot != NULL && pPlot->isWater() == (pLoopUnit->getDomainType() == DOMAIN_SEA) && pLoopUnit->canMoveInto(*pPlot, CvUnit::MOVEFLAG_DESTINATION))
			{
				pLoopUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pPlot->getX(), pPlot->getY());
				break;
			}
		}
	}
}

//	--------------------------------------------------------------------------------
/// Where a king who came along on a raid belongs: with the last of the raiders, and at the meeting place while they attack.
/// NULL = he is not on a raid
static const CvPlot* GetKingPost(const CvBarbarians::KingRaid& kRaid, const CvUnit& kKing)
{
	const CvPlot* pMeeting = GetMeetingPlot(kRaid, kKing);
	if(!kRaid.bKing || !kRaid.IsActive() || pMeeting == NULL)
		return NULL;

	const CvPlot* pPost = pMeeting;
	for(size_t i = 0; i < kRaid.vRaiders.size() && kRaid.ePhase == CvBarbarians::RAID_MARCH; i++)
	{
		const CvUnit* pUnit = GET_PLAYER(BARBARIAN_PLAYER).getUnit(kRaid.vRaiders[i].iUnitID);
		if(pUnit != NULL && (pUnit->getDomainType() == DOMAIN_SEA) == (kKing.getDomainType() == DOMAIN_SEA)
		    && plotDistance(pUnit->getX(), pUnit->getY(), pMeeting->getX(), pMeeting->getY()) > plotDistance(pPost->getX(), pPost->getY(), pMeeting->getX(), pMeeting->getY()))
			pPost = pUnit->plot();
	}
	return pPost;
}

//	--------------------------------------------------------------------------------
/// A king strikes what comes close, and then returns to his city or to his place behind the raiders. False = as in DoTroop
bool CvBarbarians::DoKing(int iKing)
{
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	const KingBond* pBond = FindBond(iKing);
	const int iUnitID = (pBond != NULL) ? pBond->iUnitID : -1;
	const CvCity* pCity = (pBond != NULL) ? kBarbarians.getCity(pBond->iCityID) : NULL;
	CvUnit* pKing = kBarbarians.getUnit(iUnitID);
	if(pKing == NULL || pCity == NULL || pKing->isDelayedDeath() || pKing->TurnProcessed())
		return true;

	const CvPlot* pHome = pCity->plot();
	const CvPlot* pPost = GetKingPost(pBond->kRaid, *pKing);
	const CvPlot* pFront = (pPost != NULL) ? GET_PLAYER(pBond->kRaid.eTarget).getCity(pBond->kRaid.iTargetCityID)->plot() : NULL;
	for(int iStrike = 0; iStrike < 4 && pKing->canMove() && !pKing->isOutOfAttacks(); iStrike++)
	{
		if(!Strike(pKing, (pPost != NULL) ? *pKing->plot() : *pHome, GC.getBARBARIAN_KING_LEASH(), false, pFront))
			break;
		pKing = kBarbarians.getUnit(iUnitID);
		if(pKing == NULL || pKing->isDelayedDeath())
			return true;
		if(pKing->isFighting() || pKing->IsBusy())
			return false;
	}

	if(pKing->canMove() && pPost != NULL)
	{
		const int iMinDistance = GC.getBARBARIAN_RAID_MEETING_DISTANCE();
		if(plotDistance(pKing->getX(), pKing->getY(), pPost->getX(), pPost->getY()) > 2 || plotDistance(pKing->getX(), pKing->getY(), pFront->getX(), pFront->getY()) < iMinDistance)
			GoBehindFront(pKing, *pPost, *pFront, iMinDistance);
	}
	else if(pKing->canMove() && !pKing->atPlot(*pHome))
	{
		MakeRoomForKing(pKing, pHome);
		// At sea he would be easy prey, so he embarks only if there is no way on land
		const int iFlags = GetRouteFlags(*pKing, *pHome);
		pKing->PushMission(CvTypes::getMISSION_MOVE_TO(), pHome->getX(), pHome->getY(), pKing->GeneratePath(pHome, iFlags) ? iFlags : 0);
	}
	pKing = kBarbarians.getUnit(iUnitID);
	if(pKing != NULL)
	{
		pKing->finishMoves();
		pKing->SetTurnProcessed(true);
	}
	return true;
}

//	--------------------------------------------------------------------------------
/// Every king makes his plans, and then his raiders, the troops at home and he himself act
void CvBarbarians::DoKings()
{
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	std::vector<int> viKings;
	std::vector<std::vector<int> > vviTroops(m_vKings.size());
	for(size_t i = 0; i < m_vKings.size(); i++)
	{
		viKings.push_back(m_vKings[i].iKing);
		ReplaceRaiders(m_vKings[i].kRaid);
	}
	int iLoop = 0;
	for(const CvUnit* pLoopUnit = kBarbarians.firstUnit(&iLoop); pLoopUnit != NULL && !viKings.empty(); pLoopUnit = kBarbarians.nextUnit(&iLoop))
	{
		const int iCommander = FindCommander(pLoopUnit);
		if(iCommander >= 0 && m_vKings[iCommander].iUnitID != pLoopUnit->GetID())
			vviTroops[iCommander].push_back(pLoopUnit->GetID());
	}

	for(size_t i = 0; i < viKings.size(); i++)
	{
		KingBond* pBond = FindBond(viKings[i]);
		if(pBond == NULL || kBarbarians.getUnit(pBond->iUnitID) == NULL || kBarbarians.getCity(pBond->iCityID) == NULL)
			continue;
		PlanRaid(*pBond, vviTroops[i]);

		// First the raiders who shoot, then the others, the closest to the target first. At home the healthy ones make room for the wounded
		const CvCity* pTarget = pBond->kRaid.IsActive() ? GET_PLAYER(pBond->kRaid.eTarget).getCity(pBond->kRaid.iTargetCityID) : NULL;
		std::vector<std::pair<int, int> > vOrder;
		for(size_t iTroop = 0; iTroop < vviTroops[i].size(); iTroop++)
		{
			const CvUnit* pUnit = kBarbarians.getUnit(vviTroops[i][iTroop]);
			if(pUnit == NULL)
				continue;
			int iOrder = 2000 + pUnit->getDamage();
			if(pBond->kRaid.HasUnit(pUnit->GetID()))
				iOrder = (pUnit->IsCanAttackRanged() ? 0 : 1000) + ((pTarget != NULL) ? plotDistance(pUnit->getX(), pUnit->getY(), pTarget->getX(), pTarget->getY()) : 0);
			vOrder.push_back(std::make_pair(iOrder, pUnit->GetID()));
		}
		std::sort(vOrder.begin(), vOrder.end());
		for(size_t iTroop = 0; iTroop < vOrder.size(); iTroop++)
		{
			if(!DoTroop(viKings[i], vOrder[iTroop].second))
				return;
		}
		pBond = FindBond(viKings[i]);
		for(size_t iRaider = 0; pBond != NULL && iRaider < pBond->kRaid.vRaiders.size(); iRaider++)
		{
			const CvUnit* pUnit = kBarbarians.getUnit(pBond->kRaid.vRaiders[iRaider].iUnitID);
			if(pUnit != NULL)
				pBond->kRaid.vRaiders[iRaider].iPlot = pUnit->plot()->GetPlotIndex();
		}
		if(!DoKing(viKings[i]))
			return;
	}
}

//	--------------------------------------------------------------------------------
void CvBarbarians::AddSurrender(const KingBond& kBond, const CvUnit* pKing, PlayerTypes eVictor, int iCityID)
{
	KingSurrender kSurrender;
	kSurrender.iKing = kBond.iKing;
	kSurrender.eVictor = eVictor;
	kSurrender.iCityID = iCityID;
	kSurrender.iX = pKing->getX();
	kSurrender.iY = pKing->getY();
	kSurrender.iCombat = pKing->GetOwnBaseCombatStrength();
	kSurrender.iRangedCombat = pKing->GetBaseRangedCombatStrength();
	m_vSurrenders.push_back(kSurrender);
}

//	--------------------------------------------------------------------------------
/// A player killed this unit. If it was a king, he and his city surrender once the fight is over (DoSurrenders).
void CvBarbarians::DoKingBeaten(const CvUnit* pKing, PlayerTypes eVictor)
{
	const int i = FindKing(pKing);
	if(i < 0)
		return;

	const KingBond kBond = m_vKings[i];
	m_vKings.erase(m_vKings.begin() + i);
	// Only a civilization can hold a king. Beaten by a city-state he is gone, and his city fights on without him.
	if(eVictor >= 0 && eVictor < MAX_MAJOR_CIVS)
		AddSurrender(kBond, pKing, eVictor, kBond.iCityID);
}

//	--------------------------------------------------------------------------------
/// A barbarian city changed hands. Its king goes with it.
void CvBarbarians::DoCityTaken(int iCityID, PlayerTypes eNewOwner)
{
	for(size_t i = 0; i < m_vKings.size(); i++)
	{
		if(m_vKings[i].iCityID != iCityID)
			continue;

		const KingBond kBond = m_vKings[i];
		m_vKings.erase(m_vKings.begin() + i);
		CvUnit* pKing = GET_PLAYER(BARBARIAN_PLAYER).getUnit(kBond.iUnitID);
		if(pKing != NULL && !pKing->isDelayedDeath())
		{
			if(eNewOwner >= 0 && eNewOwner < MAX_MAJOR_CIVS)
				AddSurrender(kBond, pKing, eNewOwner, -1);
			pKing->kill(true);
		}
		return;
	}
}

//	--------------------------------------------------------------------------------
/// A city bought itself free, so nobody raids it any more
void CvBarbarians::DoCityRansomed(const CvCity* pCity)
{
	for(size_t i = 0; i < m_vKings.size(); i++)
	{
		KingRaid& kRaid = m_vKings[i].kRaid;
		if(kRaid.IsActive() && kRaid.eTarget == pCity->getOwner() && kRaid.iTargetCityID == pCity->GetID())
			EndRaid(kRaid);
	}
}

//	--------------------------------------------------------------------------------
/// Can a captured king be placed here without entering a fight or a full plot?
static bool IsRoomForKing(const CvPlot& kPlot, TeamTypes eTeam, DomainTypes eDomain)
{
	const CvCity* pCity = kPlot.getPlotCity();
	if(pCity != NULL && pCity->getTeam() != eTeam)
		return false;
	if(kPlot.isImpassable() || kPlot.isMountain() || kPlot.getImprovementType() == GC.getGame().GetBarbarianCampImprovementType())
		return false;
	if(eDomain == DOMAIN_SEA ? !(kPlot.isWater() || (pCity != NULL && pCity->isCoastal())) : kPlot.isWater())
		return false;
	if(kPlot.isOwned() && kPlot.getTeam() != eTeam && !GET_TEAM(eTeam).isAtWar(kPlot.getTeam()))
		return false;
	for(int i = 0; i < kPlot.getNumUnits(); i++)
	{
		const CvUnit* pUnit = kPlot.getUnitByIndex(i);
		if(pUnit && !pUnit->isDelayedDeath() && (pUnit->getTeam() != eTeam || (pUnit->IsCombatUnit() && pUnit->getDomainType() == eDomain)))
			return false;
	}
	return true;
}

//	--------------------------------------------------------------------------------
/// Hand over beaten kings and their cities. This waits for the end of the fight: a captured unit that appears
/// inside a city which has not fallen yet would conquer it.
void CvBarbarians::DoSurrenders()
{
	if(m_vSurrenders.empty())
		return;

	std::vector<KingSurrender> vSurrenders;
	vSurrenders.swap(m_vSurrenders);
	for(size_t i = 0; i < vSurrenders.size(); i++)
	{
		const KingSurrender& kSurrender = vSurrenders[i];
		CvPlayerAI& kVictor = GET_PLAYER(kSurrender.eVictor);
		CvCity* pCity = GET_PLAYER(BARBARIAN_PLAYER).getCity(kSurrender.iCityID);
		if(pCity != NULL && (pCity->isFighting() || pCity->IsBusy()))
		{
			m_vSurrenders.push_back(kSurrender);
			continue;
		}
		if(!kVictor.isAlive())
			continue;

		CvString strCity;
		if(pCity != NULL)
		{
			strCity = pCity->getNameKey();
			kVictor.acquireCity(pCity, true, false);
		}

		const CvBarbarianKingEntry& kKing = *m_vpKingInfos[kSurrender.iKing];
		CvUnitEntry* pkUnit = GC.getUnitInfo(kKing.GetUnitType());
		const DomainTypes eDomain = (DomainTypes)pkUnit->GetDomainType();
		CvPlot* pRoom = NULL;
		for(int iRing = 0; iRing <= 5 && pRoom == NULL; iRing++)
		{
			for(int iDX = -iRing; iDX <= iRing && pRoom == NULL; iDX++)
			{
				for(int iDY = -iRing; iDY <= iRing && pRoom == NULL; iDY++)
				{
					CvPlot* pPlot = plotXYWithRangeCheck(kSurrender.iX, kSurrender.iY, iDX, iDY, iRing);
					if(pPlot != NULL && plotDistance(kSurrender.iX, kSurrender.iY, pPlot->getX(), pPlot->getY()) == iRing && IsRoomForKing(*pPlot, kVictor.getTeam(), eDomain))
						pRoom = pPlot;
				}
			}
		}
		if(pRoom == NULL && eDomain == DOMAIN_LAND && kVictor.getCapitalCity() != NULL)
			pRoom = kVictor.getCapitalCity()->plot();
		if(pRoom == NULL)
			continue;

		CvUnit* pUnit = kVictor.initUnit(kKing.GetUnitType(), pRoom->getX(), pRoom->getY(), (UnitAITypes)pkUnit->GetDefaultUnitAIType());
		if(pUnit == NULL)
			continue;
		pUnit->SetBaseCombatStrength(kSurrender.iCombat);
		if(kSurrender.iRangedCombat > 0)
			pUnit->SetBaseRangedCombatStrength(kSurrender.iRangedCombat);
		pUnit->setDamage(pUnit->GetMaxHitPoints() / 2);
		pUnit->finishMoves();

		CvNotifications* pNotifications = kVictor.GetNotifications();
		if(pNotifications != NULL)
		{
			Localization::String strMessage = Localization::Lookup(strCity.empty() ? "TXT_KEY_NOTIFICATION_BARBARIAN_KING_CAPTURED" : "TXT_KEY_NOTIFICATION_BARBARIAN_KING_SURRENDERED");
			strMessage << pUnit->getUnitInfo().GetTextKey();
			if(!strCity.empty())
				strMessage << strCity.c_str();
			Localization::String strSummary = Localization::Lookup("TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_KING_CAPTURED");
			pNotifications->Add(NOTIFICATION_GENERIC, strMessage.toUTF8(), strSummary.toUTF8(), pRoom->getX(), pRoom->getY(), -1);
		}
	}
}
