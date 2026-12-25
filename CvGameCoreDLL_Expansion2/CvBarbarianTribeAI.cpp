/*	-------------------------------------------------------------------------------------------------------
	The orders of the barbarian kings
	------------------------------------------------------------------------------------------------------- */
#include "CvGameCoreDLLPCH.h"
#include "CvBarbarianTribeAI.h"
#include "CvBarbarianTribes.h"
#include "CvGameCoreUtils.h"
#include "CvNotifications.h"
#include "CvTypes.h"
#include "CvUnitMovement.h"
#include <map>
#include <set>

typedef CvBarbarianTribes::Tribe Tribe;
typedef CvBarbarianTribes::Campaign Campaign;

// Who can go on a campaign: troops on land, ships, or both
enum
{
	GO_BY_LAND = 1,
	GO_BY_SEA = 2,
};

// How they attack a city in this turn
enum Assault
{
	ASSAULT_WAIT,
	ASSAULT_CAREFUL,		// those strike who survive it well
	ASSAULT_ALL,			// the city falls if everyone strikes
};

// What it costs to enter a plot, in half moves
enum
{
	COST_ROAD = 1,
	COST_FLAT = 2,
	COST_ROUGH = 4,
	COST_IN_THE_WAY = 4,	// on top of that where an enemy stands, because they have to beat him
	COST_UNDER_FIRE = 4,	// and within range of an enemy city
	COST_EMBARK = 4,		// between land and water, because that ends the turn
};

// The way from every plot to the closest of some places for those on land [0] and for ships [1], in half moves, or -1 = there is none.
// Empty = the tribe has nobody to go that way
struct Ways
{
	std::vector<int> aviCosts[2];
};

// A siege that never succeeds takes so many turns
static const int NEVER = 1000;

// Nobody strikes a blow at a city that would leave less of him than this, in percent, unless the city falls
static const int MIN_HEALTH = 15;

// And the king not even then if he would have less than this
static const int MIN_KING_HEALTH = 20;

// They storm a city if their blows add up to this share of what is left of it, in percent, because some of them do less than expected
static const int ASSAULT_SURPLUS = 110;

// On the march nobody goes further ahead of the middle of the army than this, so that they arrive together. In a narrow pass they walk two
// by two, and then a quarter of their number is added
static const int MARCH_AHEAD = 4;

// Places where the king could die in the next turn are worse for him than any way, and than to be without his troops
static const int COST_NOT_ASHORE = 500;				// a king who comes over the sea does not wait in the water
static const int COST_DEADLY = 5000;

// Enemies who are further away than this do not get to somebody in one turn
static const int MAX_DANGER_RANGE = 6;

// Those who are in front of a city go no longer way than this to a place beside it or to loot around it, in half moves
static const int MAX_COST_AROUND = 60;

//	--------------------------------------------------------------------------------
//	WHAT THEY KNOW
//	--------------------------------------------------------------------------------

/// A number of turns at Standard speed, converted to the speed of this game
static int ScaledTurns(int iTurns)
{
	return (iTurns * GC.getGame().getGameSpeedInfo().getConstructPercent() + 50) / 100;
}

//	--------------------------------------------------------------------------------
static bool IsShip(const CvUnit& kUnit)
{
	return kUnit.getDomainType() == DOMAIN_SEA;
}

//	--------------------------------------------------------------------------------
static int GetDistance(const CvPlot& kPlot, const CvPlot& kOther)
{
	return plotDistance(kPlot.getX(), kPlot.getY(), kOther.getX(), kOther.getY());
}

//	--------------------------------------------------------------------------------
static int DistanceTo(const CvUnit& kUnit, const CvPlot& kPlot)
{
	return plotDistance(kUnit.getX(), kUnit.getY(), kPlot.getX(), kPlot.getY());
}

//	--------------------------------------------------------------------------------
/// A living barbarian, or NULL
static CvUnit* FindUnit(int iUnitID)
{
	CvUnit* pUnit = GET_PLAYER(BARBARIAN_PLAYER).getUnit(iUnitID);
	return (pUnit != NULL && !pUnit->isDelayedDeath() && pUnit->plot() != NULL) ? pUnit : NULL;
}

//	--------------------------------------------------------------------------------
/// All who follow the king of a tribe, and himself
static std::vector<int> GetMembers(const Tribe& kTribe)
{
	std::vector<int> viMembers;
	int iLoop = 0;
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	for(const CvUnit* pUnit = kBarbarians.firstUnit(&iLoop); pUnit != NULL; pUnit = kBarbarians.nextUnit(&iLoop))
	{
		if(pUnit->GetBarbarianTribe() == kTribe.iKing && pUnit->IsCombatUnit() && !pUnit->isDelayedDeath())
			viMembers.push_back(pUnit->GetID());
	}
	return viMembers;
}

//	--------------------------------------------------------------------------------
static CvCity* GetTarget(const Tribe& kTribe)
{
	const Campaign& kCampaign = kTribe.kCampaign;
	return kCampaign.IsActive() ? GET_PLAYER(kCampaign.eEnemy).getCity(kCampaign.iCityID) : NULL;
}

//	--------------------------------------------------------------------------------
/// In percent
static int HealthOf(const CvUnit& kUnit)
{
	return kUnit.GetCurrHitPoints() * 100 / max(1, kUnit.GetMaxHitPoints());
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
			if(pPlot != NULL && GetDistance(kPlace, *pPlot) >= iMin)
				vpPlots.push_back(pPlot);
		}
	}
}

//	--------------------------------------------------------------------------------
/// Strength of all barbarians around a place, or of all their enemies there, in hundredths
static int SumStrength(const CvPlot& kPlace, int iMin, int iMax, bool bEnemies)
{
	std::vector<CvPlot*> vpPlots;
	AddRing(kPlace, iMin, iMax, vpPlots);
	int iStrength = 0;
	for(size_t i = 0; i < vpPlots.size(); i++)
	{
		for(int iUnit = 0; iUnit < vpPlots[i]->getNumUnits(); iUnit++)
		{
			const CvUnit* pUnit = vpPlots[i]->getUnitByIndex(iUnit);
			if(pUnit == NULL || !pUnit->IsCombatUnit() || pUnit->isDelayedDeath())
				continue;
			if(bEnemies ? GET_TEAM(BARBARIAN_TEAM).isAtWar(pUnit->getTeam()) : pUnit->isBarbarian())
				iStrength += StrengthOf(*pUnit);
		}
	}
	return iStrength;
}

//	--------------------------------------------------------------------------------
/// Does a base need everyone who is there? A few enemies who pass by are no reason to stay
static bool IsUnderAttack(const CvCity& kBase)
{
	const int iRange = GC.getBARBARIAN_RAID_DEFENSE_RANGE();
	return 2 * SumStrength(*kBase.plot(), 0, iRange, true) > SumStrength(*kBase.plot(), 0, iRange, false);
}

//	--------------------------------------------------------------------------------
/// The base of the tribe that is the closest to a place
static CvCity* FindBase(const Tribe& kTribe, const CvPlot& kPlace, int* piDistance = NULL)
{
	const std::vector<CvCity*> vpBases = CvBarbarianTribes::GetBases(kTribe);
	CvCity* pBest = NULL;
	int iBestDistance = MAX_INT;
	for(size_t i = 0; i < vpBases.size(); i++)
	{
		const int iDistance = GetDistance(kPlace, *vpBases[i]->plot());
		if(iDistance < iBestDistance)
		{
			iBestDistance = iDistance;
			pBest = vpBases[i];
		}
	}
	if(piDistance != NULL)
		*piDistance = iBestDistance;
	return pBest;
}

//	--------------------------------------------------------------------------------
/// An improvement of this player that those on land, or ships, can pillage
static bool IsLoot(const CvPlot& kPlot, PlayerTypes eOwner, bool bShip)
{
	const ImprovementTypes eImprovement = kPlot.getImprovementType();
	if(kPlot.getOwner() != eOwner || eImprovement == NO_IMPROVEMENT || kPlot.IsImprovementPillaged() || kPlot.isWater() != bShip || kPlot.isCity())
		return false;
	const CvImprovementEntry* pkImprovement = GC.getImprovementInfo(eImprovement);
	return pkImprovement != NULL && !pkImprovement->IsPermanent() && !pkImprovement->IsGoody() && eImprovement != (ImprovementTypes)GC.getRUINS_IMPROVEMENT();
}

//	--------------------------------------------------------------------------------
/// Is a caravan or a cargo ship here?
static bool HasTrade(const CvPlot& kPlot, bool bShip)
{
	return kPlot.isWater() == bShip && !kPlot.isCity() && GET_PLAYER(BARBARIAN_PLAYER).GetTrade()->ContainsEnemyTradeUnit(&kPlot);
}

//	--------------------------------------------------------------------------------
/// What raiders find around a city
static int CountLoot(const CvCity& kCity, bool bShip)
{
	std::vector<CvPlot*> vpPlots;
	AddRing(*kCity.plot(), 1, GC.getBARBARIAN_RAID_DEFENSE_RANGE(), vpPlots);
	int iLoot = 0;
	for(size_t i = 0; i < vpPlots.size(); i++)
	{
		if(IsLoot(*vpPlots[i], kCity.getOwner(), bShip) || HasTrade(*vpPlots[i], bShip))
			iLoot++;
	}
	return iLoot;
}

//	--------------------------------------------------------------------------------
/// What these troops find around a city
static int CountLootFor(const std::vector<int>& viUnits, const CvCity& kCity)
{
	bool abThere[2] = {false, false};	// somebody on land, at sea
	for(size_t i = 0; i < viUnits.size(); i++)
	{
		const CvUnit* pUnit = FindUnit(viUnits[i]);
		if(pUnit != NULL)
			abThere[IsShip(*pUnit) ? 1 : 0] = true;
	}
	return (abThere[0] ? CountLoot(kCity, false) : 0) + (abThere[1] ? CountLoot(kCity, true) : 0);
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
/// How many enemies as strong as this unit could attack it here in their next turn?
static int GetRisk(const CvUnit& kUnit, const CvPlot& kPlot)
{
	return GET_PLAYER(BARBARIAN_PLAYER).GetPlotDanger(*GC.getMap().plotByIndex(kPlot.GetPlotIndex())) / max(1, StrengthOf(kUnit));
}

//	--------------------------------------------------------------------------------
/// Could all enemies who are in sight and close enough take these hit points from a unit in their next turn if it stood here? Only so many
/// of them find a place to strike a blow from. Nobody can attack those in a city. Optionally somebody who is about to fall does not count
static bool IsDeadly(const CvUnit& kUnit, const CvPlot& kPlot, int iHitPoints, const CvUnit* pFalling = NULL)
{
	if(kPlot.isCity())
		return false;
	int iDamage = 0;
	int iPlaces = 0;
	std::vector<int> viBlows;
	std::vector<CvPlot*> vpPlots;
	AddRing(kPlot, 1, MAX_DANGER_RANGE, vpPlots);
	for(size_t i = 0; i < vpPlots.size(); i++)
	{
		const CvPlot& kFrom = *vpPlots[i];
		const int iDistance = GetDistance(kPlot, kFrom);
		const CvCity* pCity = kFrom.getPlotCity();
		if(pCity != NULL && GET_TEAM(BARBARIAN_TEAM).isAtWar(pCity->getTeam()) && iDistance <= pCity->getBombardRange())
			iDamage += pCity->rangeCombatDamage(&kUnit, NULL, false);
		if(iDistance == 1 && kFrom.isWater() == kPlot.isWater() && !kFrom.isImpassable() && !kFrom.isMountain() && kFrom.getNumDefenders(BARBARIAN_PLAYER) == 0)
			iPlaces += kFrom.getUnitLimit();
		for(int iUnit = 0; kFrom.isVisible(BARBARIAN_TEAM) && iUnit < kFrom.getNumUnits(); iUnit++)
		{
			const CvUnit* pEnemy = kFrom.getUnitByIndex(iUnit);
			if(pEnemy == NULL || pEnemy == pFalling || !pEnemy->IsCombatUnit() || pEnemy->isDelayedDeath() || pEnemy->isEmbarked() || pEnemy->getDomainType() == DOMAIN_AIR
			    || pEnemy->isInvisible(BARBARIAN_TEAM, false) || !GET_TEAM(BARBARIAN_TEAM).isAtWar(pEnemy->getTeam()))
				continue;
			const int iMoves = (pEnemy->maxMoves() + GC.getMOVE_DENOMINATOR() - 1) / GC.getMOVE_DENOMINATOR();
			if(pEnemy->IsCanAttackRanged())
			{
				const int iSteps = max(0, iMoves - (pEnemy->isMustSetUpToRangedAttack() ? 2 : 1));
				if(iDistance <= pEnemy->GetRange() + iSteps)
					iDamage += pEnemy->GetRangeCombatDamage(&kUnit, NULL, false);
			}
			else if(IsShip(*pEnemy) == kPlot.isWater() && iDistance <= iMoves)
			{
				const bool bEmbarked = kPlot.isWater() && !IsShip(kUnit);
				const int iAttack = max(1, pEnemy->GetMaxAttackStrength(NULL, &kPlot, &kUnit));
				const int iDefense = max(1, bEmbarked ? kUnit.GetEmbarkedUnitDefense() : kUnit.GetMaxDefenseStrength(&kPlot, pEnemy));
				viBlows.push_back(pEnemy->getCombatDamage(iAttack, iDefense, pEnemy->getDamage(), false, false, false));
			}
		}
	}
	std::sort(viBlows.begin(), viBlows.end());
	for(; !viBlows.empty() && iPlaces > 0; iPlaces--)
	{
		iDamage += viBlows.back();
		viBlows.pop_back();
	}
	return iDamage >= iHitPoints;
}

//	--------------------------------------------------------------------------------
//	THIS TURN
//	--------------------------------------------------------------------------------

/// Is a place on another landmass, and can this unit get there over the sea? Troops do not embark for anything else
static bool MustCross(const CvUnit& kUnit, const CvPlot& kGoal)
{
	return !IsShip(kUnit) && !kGoal.isWater() && kUnit.plot()->getArea() != kGoal.getArea() && kUnit.CanEverEmbark();
}

//	--------------------------------------------------------------------------------
/// From one place on land to another nobody embarks
static int GetRouteFlags(const CvUnit& kUnit, const CvPlot& kGoal)
{
	return (IsShip(kUnit) || kUnit.plot()->isWater() || kGoal.isWater()) ? 0 : CvUnit::MOVEFLAG_NO_WATER_ON_PATH;
}

//	--------------------------------------------------------------------------------
// Where a unit can get to in this turn. To ask the pathfinder for every plot would be slow, because it searches the whole land if there is
// no way. Troops on land only go on board if they have to cross the sea
class Reach
{
public:
	explicit Reach(const CvUnit& kUnit, bool bCross = false);

	const std::vector<int>& GetPlots() const { return m_viPlots; }									// where it can stay, its own place included
	bool HasMovesLeft(const CvPlot& kPlot) const { return m_viMoves[kPlot.GetPlotIndex()] > 0; }	// after it got there
	int GetPlacesBeside(const CvPlot& kPlot, bool bIfRoom = false) const;
	bool CanAttack(const CvPlot& kPlot) const { return GetPlacesBeside(kPlot) != 0; }

private:
	std::vector<int> m_viMoves;
	std::vector<bool> m_vbStay;
	std::vector<int> m_viPlots;
};

Reach::Reach(const CvUnit& kUnit, bool bCross)
{
	CvMap& kMap = GC.getMap();
	const CvPlot& kHere = *kUnit.plot();
	const bool bAshore = !IsShip(kUnit) && !kHere.isWater() && !bCross;
	m_viMoves.assign(kMap.numPlots(), -1);
	m_vbStay.assign(kMap.numPlots(), false);
	m_viMoves[kHere.GetPlotIndex()] = kUnit.movesLeft();

	std::vector<bool> vbClosed(kMap.numPlots(), false);
	std::vector<int> viOpen(1, kHere.GetPlotIndex());
	for(size_t i = 0; i < viOpen.size(); i++)
	{
		const CvPlot* pPlot = kMap.plotByIndex(viOpen[i]);
		const int iMoves = m_viMoves[viOpen[i]];
		for(int iDirection = 0; iMoves > 0 && iDirection < NUM_DIRECTION_TYPES; iDirection++)
		{
			const CvPlot* pNext = plotDirection(pPlot->getX(), pPlot->getY(), (DirectionTypes)iDirection);
			if(pNext == NULL || vbClosed[pNext->GetPlotIndex()])
				continue;
			int& iNextMoves = m_viMoves[pNext->GetPlotIndex()];
			const bool bWrongGround = !pNext->isCity() && (pNext->isWater() ? bAshore : IsShip(kUnit));
			if(iNextMoves < 0 && (bWrongGround || !kUnit.canMoveInto(*pNext, CvUnit::MOVEFLAG_PRETEND_CORRECT_EMBARK_STATE)))
			{
				vbClosed[pNext->GetPlotIndex()] = true;
				continue;
			}
			const DomainTypes eDomain = (pNext->isWater() || kUnit.isEmbarked()) ? DOMAIN_SEA : kUnit.getDomainType();
			const int iLeft = max(0, iMoves - CvUnitMovement::MovementCost(&kUnit, pPlot, pNext, kUnit.baseMoves(eDomain), kUnit.maxMoves(), iMoves));
			if(iLeft > iNextMoves)
			{
				iNextMoves = iLeft;
				viOpen.push_back(pNext->GetPlotIndex());
			}
		}
	}

	for(size_t i = 0; i < viOpen.size(); i++)
	{
		const CvPlot& kPlot = *kMap.plotByIndex(viOpen[i]);
		if(m_vbStay[viOpen[i]] || (i > 0 && (kPlot.isMountain() || !kUnit.canMoveInto(kPlot, CvUnit::MOVEFLAG_DESTINATION | CvUnit::MOVEFLAG_PRETEND_CORRECT_EMBARK_STATE))))
			continue;
		m_vbStay[viOpen[i]] = true;
		m_viPlots.push_back(viOpen[i]);
	}
}

//	--------------------------------------------------------------------------------
/// Where does the unit get beside this plot with moves left, so that it can attack it? Bit by direction. With bIfRoom also where somebody
/// would have to make room for it
int Reach::GetPlacesBeside(const CvPlot& kPlot, bool bIfRoom) const
{
	int iPlaces = 0;
	for(int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
	{
		const CvPlot* pPlot = plotDirection(kPlot.getX(), kPlot.getY(), (DirectionTypes)iDirection);
		if(pPlot != NULL && (m_vbStay[pPlot->GetPlotIndex()] || (bIfRoom && !pPlot->isCity() && !pPlot->isMountain())) && HasMovesLeft(*pPlot))
			iPlaces |= 1 << iDirection;
	}
	return iPlaces;
}

//	--------------------------------------------------------------------------------
/// Send a unit to a plot, or let it attack whoever is there. False = it does not get there in this turn. The unit may be dead afterwards
static bool GoTo(CvUnit* pUnit, const CvPlot& kGoal)
{
	int iTurns = 0;
	const int iFlags = GetRouteFlags(*pUnit, kGoal);
	if(!pUnit->GeneratePath(&kGoal, iFlags, false, &iTurns) || iTurns > 1)
		return false;
	pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), kGoal.getX(), kGoal.getY(), iFlags);
	return true;
}

//	--------------------------------------------------------------------------------
/// Send a unit to the best place that it can get to in this turn. Of two places the one with the lower rate is better, and MAX_INT means
/// not there. What takes long to find out about a place is not in its rate but in kExtra, which comes on top of it: only places that could be
/// the best are asked for that. False = it is where it was, because there is none better
template<class Rate, class Extra> static bool GoToBest(CvUnit* pUnit, const Reach& kReach, const Rate& kRate, const Extra& kExtra)
{
	const int iUnitID = pUnit->GetID();
	const CvPlot* pHere = pUnit->plot();
	int iRateHere = kRate(*pHere);
	if(iRateHere != MAX_INT)
		iRateHere += kExtra(*pHere);
	std::set<std::pair<std::pair<int, int>, bool> > sGoals;		// rate and plot, and whether that is all
	for(size_t i = 0; i < kReach.GetPlots().size(); i++)
	{
		const CvPlot& kPlot = *GC.getMap().plotByIndex(kReach.GetPlots()[i]);
		const int iRate = (&kPlot != pHere) ? kRate(kPlot) : iRateHere;
		if(iRate < iRateHere)
			sGoals.insert(std::make_pair(std::make_pair(iRate, kPlot.GetPlotIndex()), false));
	}
	for(int iTries = 0; iTries < 3 && !sGoals.empty();)
	{
		const std::pair<int, int> kGoal = sGoals.begin()->first;
		const bool bAll = sGoals.begin()->second;
		const CvPlot& kPlot = *GC.getMap().plotByIndex(kGoal.second);
		sGoals.erase(sGoals.begin());
		if(!bAll)
		{
			const int iRate = kGoal.first + kExtra(kPlot);
			if(iRate < iRateHere)
				sGoals.insert(std::make_pair(std::make_pair(iRate, kGoal.second), true));
			continue;
		}
		iTries++;
		if(!GoTo(pUnit, kPlot))
			continue;
		pUnit = FindUnit(iUnitID);
		return pUnit == NULL || pUnit->plot() != pHere;
	}
	return false;
}

//	--------------------------------------------------------------------------------
template<class Rate> static bool GoToBest(CvUnit* pUnit, const Reach& kReach, const Rate& kRate)
{
	return GoToBest(pUnit, kReach, kRate, [](const CvPlot&) -> int { return 0; });
}

//	--------------------------------------------------------------------------------
//	WAYS
//	They lead through enemies, because the troops attack whoever is in their way, but not through foreign cities
//	--------------------------------------------------------------------------------

// Ways that have been measured since the tribe began its turn
struct KnownWays
{
	std::vector<bool> vbUnderFire;									// plots within range of an enemy city
	std::map<std::pair<int, std::vector<int> >, std::vector<int> > mWays;	// goal and movement rules
};
static KnownWays s_kKnownWays;

//	--------------------------------------------------------------------------------
/// Is this plot within range of an enemy city?
static bool IsUnderFire(const CvPlot& kPlot)
{
	std::vector<bool>& vbUnderFire = s_kKnownWays.vbUnderFire;
	if(vbUnderFire.empty())
	{
		vbUnderFire.assign(GC.getMap().numPlots(), false);
		for(int iPlayerLoop = 0; iPlayerLoop < MAX_CIV_PLAYERS; iPlayerLoop++)
		{
			CvPlayerAI& kPlayer = GET_PLAYER((PlayerTypes)iPlayerLoop);
			if(!kPlayer.isAlive() || !GET_TEAM(BARBARIAN_TEAM).isAtWar(kPlayer.getTeam()))
				continue;
			int iLoop = 0;
			for(const CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
			{
				std::vector<CvPlot*> vpPlots;
				AddRing(*pCity->plot(), 0, pCity->getBombardRange(), vpPlots);
				for(size_t i = 0; i < vpPlots.size(); i++)
				{
					vbUnderFire[vpPlots[i]->GetPlotIndex()] = true;
				}
			}
		}
	}
	return vbUnderFire[kPlot.GetPlotIndex()];
}

//	--------------------------------------------------------------------------------
/// Is there room for this unit on a plot? As many fit there as its limit allows
static bool HasRoom(const CvPlot& kPlot, const CvUnit& kUnit)
{
	return kPlot.getNumFriendlyUnitsOfType(&kUnit) < kPlot.getUnitLimit() + (kUnit.atPlot(kPlot) ? 1 : 0);
}

//	--------------------------------------------------------------------------------
/// Can such a unit go this way? With bCross also over the sea if it is somebody on land
static bool IsOnWay(const CvUnit& kUnit, const CvPlot& kPlot, bool bCross)
{
	if(kPlot.isCity())
		return true;
	// The king's ship may be able to cross the ocean, but the others cannot follow it there
	return (IsShip(kUnit) ? kPlot.isShallowWater() : (bCross || !kPlot.isWater())) && kUnit.canEnterTerrain(kPlot, bCross ? CvUnit::MOVEFLAG_PRETEND_CORRECT_EMBARK_STATE : 0);
}

//	--------------------------------------------------------------------------------
/// The way from every plot to the closest of these places for such a unit, in half moves, or -1 = there is none or it is too long.
/// Optionally rather around plots where there is no room, or also over the sea for somebody on land
static void MeasureWay(const std::vector<int>& viPlaces, const CvUnit& kUnit, int iMaxCost, std::vector<int>& viCosts, bool bAround = false, bool bCross = false)
{
	CvMap& kMap = GC.getMap();
	viCosts.assign(kMap.numPlots(), -1);
	static std::vector<std::vector<int> > vviOpen;					// plots by cost, kept because so many lists take long to build
	vviOpen.resize(max((int)vviOpen.size(), iMaxCost + 1));
	for(size_t i = 0; i < vviOpen.size(); i++)
	{
		vviOpen[i].clear();
	}
	vviOpen[0] = viPlaces;
	for(int iCost = 0; iCost <= iMaxCost; iCost++)
	{
		for(size_t i = 0; i < vviOpen[iCost].size(); i++)
		{
			const CvPlot& kPlot = *kMap.plotByIndex(vviOpen[iCost][i]);
			if(viCosts[kPlot.GetPlotIndex()] >= 0)
				continue;
			viCosts[kPlot.GetPlotIndex()] = iCost;
			if(iCost > 0 && kPlot.isCity() && kPlot.getOwner() != BARBARIAN_PLAYER)
				continue;

			int iNextCost = iCost + COST_FLAT;
			if(!IsShip(kUnit) && !kPlot.isCity())
			{
				if(kPlot.isRoute() && !kPlot.IsRoutePillaged())
					iNextCost = iCost + COST_ROAD;
				else if(kPlot.isRoughGround() && !kUnit.ignoreTerrainCost() &&
					(kPlot.isHills() || kPlot.isMountain() || !kUnit.IsIgnoreFeatureCost(kPlot.getFeatureType())))
					iNextCost = iCost + COST_ROUGH;
			}
			if(IsUnderFire(kPlot))
				iNextCost += COST_UNDER_FIRE;
			if(kPlot.isVisibleEnemyUnit(BARBARIAN_PLAYER) || (bAround && !HasRoom(kPlot, kUnit)))
				iNextCost += COST_IN_THE_WAY;
			for(int iDirection = 0; iNextCost <= iMaxCost && iDirection < NUM_DIRECTION_TYPES; iDirection++)
			{
				const CvPlot* pNext = plotDirection(kPlot.getX(), kPlot.getY(), (DirectionTypes)iDirection);
				if(pNext == NULL)
					continue;
				int& iKnown = viCosts[pNext->GetPlotIndex()];		// or -2 minus the cost of the shortest way so far
				const int iStepCost = iNextCost + ((bCross && pNext->isWater() != kPlot.isWater()) ? COST_EMBARK : 0);
				if(iKnown >= 0 || iStepCost > iMaxCost || (iKnown < -1 && iStepCost >= -2 - iKnown) || (iKnown == -1 && !IsOnWay(kUnit, *pNext, bCross)))
					continue;
				iKnown = -2 - iStepCost;
				vviOpen[iStepCost].push_back(pNext->GetPlotIndex());
			}
		}
	}
}

//	--------------------------------------------------------------------------------
/// So much may the way from a base to a city cost if this is the range. A city that is close but a long way round is far away
static int GetMaxCost(int iRange)
{
	return 2 * COST_FLAT * iRange;
}

//	--------------------------------------------------------------------------------
/// No way that they go is longer than this. The troops may stand on the other side of their base
static int GetMaxCost()
{
	return GetMaxCost(max(GC.getBARBARIAN_INVASION_RANGE(), GC.getBARBARIAN_INVASION_FAR_RANGE()) + 2 * GC.getBARBARIAN_TRIBE_GUARD_RANGE());
}

//	--------------------------------------------------------------------------------
/// Are there terrains or features on its ways that only this unit cannot enter? The deep ocean does not count for ships, because nobody's ways
/// lead there (MeasureWay). Otherwise hardly two of the early ones would share theirs
static bool HasImpassable(const CvUnit& kUnit)
{
	const bool bDeep = IsShip(kUnit) && kUnit.isTerrainImpassable((TerrainTypes)GC.getDEEP_WATER_TERRAIN());
	return kUnit.getImpassableCount() > (bDeep ? 1 : 0);
}

//	--------------------------------------------------------------------------------
/// Share a cost map only when the movement rules used by MeasureWay agree.
static std::vector<int> WayProfile(const CvUnit& kUnit)
{
	std::vector<int> viProfile;
	viProfile.reserve(12);
	viProfile.push_back(kUnit.getDomainType());
	viProfile.push_back(kUnit.isEmbarked());
	viProfile.push_back(kUnit.ignoreTerrainCost());
	viProfile.push_back(kUnit.IsImmobile());
	viProfile.push_back(kUnit.IsHoveringUnit());
	viProfile.push_back(kUnit.canMoveImpassable());
	viProfile.push_back(kUnit.canMoveAllTerrain());
#if defined(MOD_PATHFINDER_CROSS_MOUNTAINS)
	viProfile.push_back(kUnit.canCrossMountains());
#endif
#if defined(MOD_PATHFINDER_CROSS_ICE)
	viProfile.push_back(kUnit.canCrossIce());
#endif
	// Special impassability rules can also depend on tech exceptions and transports.
	viProfile.push_back(HasImpassable(kUnit) ? kUnit.GetID() : -1);
	for(int i = 0; i < GC.getNumFeatureInfos(); i++)
	{
		if(kUnit.IsIgnoreFeatureCost((FeatureTypes)i))
			viProfile.push_back(i);
	}
	return viProfile;
}

//	--------------------------------------------------------------------------------
/// References remain valid while other goals are inserted during the tribe's turn.
static const std::vector<int>& GetWay(const CvUnit& kUnit, const CvPlot& kGoal)
{
	const bool bCross = MustCross(kUnit, kGoal);
	std::vector<int> viProfile = WayProfile(kUnit);
	viProfile.push_back(bCross ? -2 : -1);							// no feature
	std::vector<int>& viCosts = s_kKnownWays.mWays[std::make_pair(kGoal.GetPlotIndex(), viProfile)];
	if(viCosts.empty())
		MeasureWay(std::vector<int>(1, kGoal.GetPlotIndex()), kUnit, GetMaxCost(), viCosts, false, bCross);
	return viCosts;
}

//	--------------------------------------------------------------------------------
/// Could a king who appears here go out and take a city of a civilization or a city-state? Early ships do not cross the ocean
bool CvBarbarianTribeAI::HasTarget(const CvPlot& kPlace, bool bShip)
{
	CvMap& kMap = GC.getMap();
	const int iMaxSteps = 2 * GC.getBARBARIAN_INVASION_RANGE();
	std::vector<int> viSteps(kMap.numPlots(), -1);
	std::vector<int> viOpen(1, kPlace.GetPlotIndex());
	viSteps[viOpen[0]] = 0;
	for(size_t i = 0; i < viOpen.size(); i++)
	{
		const CvPlot* pPlot = kMap.plotByIndex(viOpen[i]);
		const int iSteps = viSteps[viOpen[i]] + 1;
		for(int iDirection = 0; iSteps <= iMaxSteps && iDirection < NUM_DIRECTION_TYPES; iDirection++)
		{
			const CvPlot* pNext = plotDirection(pPlot->getX(), pPlot->getY(), (DirectionTypes)iDirection);
			if(pNext == NULL || viSteps[pNext->GetPlotIndex()] >= 0)
				continue;
			viSteps[pNext->GetPlotIndex()] = iSteps;
			if(pNext->isCity())
			{
				const PlayerTypes eOwner = pNext->getOwner();
				if(eOwner >= 0 && eOwner < MAX_CIV_PLAYERS && GetDistance(kPlace, *pNext) <= GC.getBARBARIAN_INVASION_RANGE())
					return true;
			}
			else if((bShip ? pNext->isShallowWater() : !pNext->isWater()) && !pNext->isImpassable() && !pNext->isMountain())
			{
				viOpen.push_back(pNext->GetPlotIndex());
			}
		}
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// The ways to these places for these units, with bCross also those over the sea for the troops on land
static void MeasureWays(const std::vector<int>& viPlaces, const std::vector<int>& viUnits, Ways& kWays, bool bCross = false)
{
	for(size_t i = 0; i < viUnits.size(); i++)
	{
		const CvUnit* pUnit = FindUnit(viUnits[i]);
		if(pUnit == NULL || !kWays.aviCosts[IsShip(*pUnit) ? 1 : 0].empty() || (!IsShip(*pUnit) && (bCross ? !pUnit->CanEverEmbark() : pUnit->isEmbarked())))
			continue;
		MeasureWay(viPlaces, *pUnit, GetMaxCost(), kWays.aviCosts[IsShip(*pUnit) ? 1 : 0], false, bCross && !IsShip(*pUnit));
	}
}

//	--------------------------------------------------------------------------------
/// The unit in the middle of an army, on land or at sea, and optionally how many of them there are. The army may have none
static const CvUnit* FindMiddle(const std::vector<int>& viUnits, bool bShips, int* piCount = NULL)
{
	const CvUnit* pBest = NULL;
	int iBestSum = MAX_INT;
	int iCount = 0;
	for(size_t i = 0; i < viUnits.size(); i++)
	{
		const CvUnit* pUnit = FindUnit(viUnits[i]);
		if(pUnit == NULL || IsShip(*pUnit) != bShips)
			continue;
		iCount++;
		int iSum = 0;
		for(size_t j = 0; j < viUnits.size(); j++)
		{
			const CvUnit* pOther = FindUnit(viUnits[j]);
			if(pOther != NULL && IsShip(*pOther) == bShips)
				iSum += DistanceTo(*pUnit, *pOther->plot());
		}
		if(iSum < iBestSum)
		{
			iBestSum = iSum;
			pBest = pUnit;
		}
	}
	if(piCount != NULL)
		*piCount = iCount;
	return pBest;
}

//	--------------------------------------------------------------------------------
/// The ways to where the army of a campaign stands
static void MeasureWaysOfArmy(const Tribe& kTribe, Ways& kWays, bool bCross = false)
{
	std::vector<int> viArmy = kTribe.kCampaign.viUnits;
	viArmy.push_back(kTribe.iUnitID);
	for(int iSea = 0; iSea <= 1; iSea++)
	{
		const CvUnit* pMiddle = FindMiddle(viArmy, iSea == 1);
		if(pMiddle != NULL)
			MeasureWays(std::vector<int>(1, pMiddle->plot()->GetPlotIndex()), std::vector<int>(1, pMiddle->GetID()), kWays, bCross);
	}
}

//	--------------------------------------------------------------------------------
/// Follow the way from a city back to the troops until they can meet there, far enough away from it and not within range of another one
static int FindMeetingPlot(const std::vector<int>& viCosts, const CvPlot& kCity)
{
	const int iDistance = GC.getBARBARIAN_TRIBE_MEETING_DISTANCE();
	const CvPlot* pPlot = &kCity;
	while(pPlot != NULL && viCosts[pPlot->GetPlotIndex()] > 0 && (GetDistance(*pPlot, kCity) < iDistance || (IsUnderFire(*pPlot) && GetDistance(*pPlot, kCity) < 2 * iDistance)))
	{
		const CvPlot* pNext = NULL;
		int iBestCost = viCosts[pPlot->GetPlotIndex()];
		for(int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
		{
			const CvPlot* pLoopPlot = plotDirection(pPlot->getX(), pPlot->getY(), (DirectionTypes)iDirection);
			if(pLoopPlot == NULL || (pLoopPlot->isCity() && pLoopPlot->getOwner() != BARBARIAN_PLAYER))
				continue;
			const int iCost = viCosts[pLoopPlot->GetPlotIndex()];
			if(iCost >= 0 && iCost < iBestCost)
			{
				iBestCost = iCost;
				pNext = pLoopPlot;
			}
		}
		pPlot = pNext;
	}
	return (pPlot != NULL) ? pPlot->GetPlotIndex() : -1;
}

//	--------------------------------------------------------------------------------
/// Where troops who come over the sea go ashore and meet: on the side of the city that they come from, and better not within its range
static int FindLanding(const std::vector<int>& viCosts, const CvPlot& kCity)
{
	const int iDistance = GC.getBARBARIAN_TRIBE_MEETING_DISTANCE();
	std::vector<CvPlot*> vpPlots;
	AddRing(kCity, 1, 2 * iDistance, vpPlots);
	int iBest = -1;
	int iBestRate = MAX_INT;
	for(size_t i = 0; i < vpPlots.size(); i++)
	{
		const CvPlot& kPlot = *vpPlots[i];
		const int iCost = viCosts[kPlot.GetPlotIndex()];
		if(iCost < 0 || kPlot.isWater() || kPlot.isCity() || kPlot.isMountain() || kPlot.getArea() != kCity.getArea())
			continue;
		const int iRate = iCost + COST_FLAT * 2 * abs(GetDistance(kPlot, kCity) - iDistance) + (IsUnderFire(kPlot) ? 40 : 0);
		if(iRate < iBestRate)
		{
			iBestRate = iRate;
			iBest = kPlot.GetPlotIndex();
		}
	}
	return iBest;
}

//	--------------------------------------------------------------------------------
static const CvPlot* GetMeetingPlot(const Campaign& kCampaign, const CvUnit& kUnit)
{
	return GC.getMap().plotByIndex(IsShip(kUnit) ? kCampaign.iSeaMeeting : kCampaign.iLandMeeting);
}

//	--------------------------------------------------------------------------------
/// Does nothing but land lie between two places? However close they are, those who come over the sea have not arrived before they are ashore
static bool IsAshore(const CvUnit& kUnit, const CvPlot& kPlot, const CvPlot& kGoal)
{
	return IsShip(kUnit) || kGoal.isWater() || kPlot.getArea() == kGoal.getArea();
}

//	--------------------------------------------------------------------------------
static bool IsAtMeeting(const Campaign& kCampaign, const CvUnit& kUnit)
{
	const CvPlot* pMeeting = GetMeetingPlot(kCampaign, kUnit);
	if(pMeeting == NULL || !IsAshore(kUnit, *kUnit.plot(), *pMeeting))
		return false;
	const CvCity* pCity = GET_PLAYER(kCampaign.eEnemy).getCity(kCampaign.iCityID);
	return DistanceTo(kUnit, *pMeeting) <= 3 || (pCity != NULL && DistanceTo(kUnit, *pCity->plot()) <= GC.getBARBARIAN_TRIBE_MEETING_DISTANCE());
}

//	--------------------------------------------------------------------------------
//	THE SIEGE OF A CITY
//	--------------------------------------------------------------------------------

/// Hit points that a unit takes from a city with one blow, and optionally what that costs the unit. Only a blow can take a city
static int BlowOn(const CvUnit& kUnit, const CvCity& kCity, int* piTaken = NULL)
{
	if(!kUnit.IsCanAttackWithMove() || kUnit.isEmbarked())
		return 0;
	const int iAttack = max(1, kUnit.GetMaxAttackStrength(kUnit.plot(), kCity.plot(), NULL));
	const int iDefense = max(1, kCity.getStrengthValue());
	if(piTaken != NULL)
		*piTaken = kUnit.getCombatDamage(iDefense, iAttack, kCity.getDamage(), false, true, false);
	return kUnit.getCombatDamage(iAttack, iDefense, kUnit.getDamage(), false, false, true);
}

//	--------------------------------------------------------------------------------
/// Hit points that a unit takes from a city with one shot. The last one is always left
static int ShotAt(const CvUnit& kUnit, CvCity& kCity)
{
	return (kUnit.IsCanAttackRanged() && !kUnit.isEmbarked()) ? kUnit.GetRangeCombatDamage(NULL, &kCity, false) : 0;
}

//	--------------------------------------------------------------------------------
static int GetHitPointsLeft(const CvCity& kCity)
{
	return kCity.GetMaxHitPoints() - kCity.getDamage();
}

//	--------------------------------------------------------------------------------
/// Is a unit too badly wounded to fight on? Then it waits behind the front, and beside the king, who heals it, it stays until it has
/// recovered. Who is on the march and within range of an enemy city does not stop there
static bool IsResting(const Tribe& kTribe, const CvUnit& kUnit, const CvPlot& kCity)
{
	const bool bKing = kUnit.GetID() == kTribe.iUnitID;
	const int iHealth = HealthOf(kUnit);
	if(iHealth < (bKing ? GC.getBARBARIAN_KING_RETREAT_PERCENT() : GC.getBARBARIAN_TRIBE_RETREAT_PERCENT()))
		return bKing || kTribe.kCampaign.ePhase != CvBarbarianTribes::PHASE_MARCH || !IsUnderFire(*kUnit.plot());
	if(iHealth >= (bKing ? GC.getBARBARIAN_KING_HEALTH_PERCENT() : GC.getBARBARIAN_TRIBE_RETURN_PERCENT()))
		return false;
	const CvUnit* pKing = FindUnit(kTribe.iUnitID);
	return pKing != NULL && DistanceTo(kUnit, *pKing->plot()) <= 1 && DistanceTo(kUnit, kCity) > 1 && DistanceTo(*pKing, kCity) <= 2 * GC.getBARBARIAN_TRIBE_MEETING_DISTANCE();
}

// One who storms a city
struct Stormer
{
	int iBlow;			// hit points that a blow takes from the city
	int iTaken;			// and from him
	int iHitPoints;
	int iMinHitPoints;	// he stops at that

	bool operator<(const Stormer& kOther) const { return iBlow > kOther.iBlow; }
};

//	--------------------------------------------------------------------------------
/// In how many turns would these units take a city? Only so many of them find a place beside it, each blow costs them hit points, its
/// other defenders keep some of them busy, and it heals every turn
static int EstimateSiege(const Tribe& kTribe, const std::vector<int>& viUnits, CvCity& kCity, const Ways& kWays, int iMarchTurns = 0)
{
	int aiPlaces[2] = {0, 0};
	for(int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
	{
		const CvPlot* pPlot = plotDirection(kCity.getX(), kCity.getY(), (DirectionTypes)iDirection);
		const int iSea = (pPlot != NULL && pPlot->isWater()) ? 1 : 0;
		if(pPlot != NULL && !kWays.aviCosts[iSea].empty() && kWays.aviCosts[iSea][pPlot->GetPlotIndex()] >= 0)
			aiPlaces[iSea] += pPlot->getUnitLimit();
	}

	std::vector<Stormer> avStormers[2];
	__int64 iStrength = 0;
	int iShots = 0;
	bool bCapture = false;
	for(size_t i = 0; i < viUnits.size(); i++)
	{
		const CvUnit* pUnit = FindUnit(viUnits[i]);
		if(pUnit == NULL || IsResting(kTribe, *pUnit, *kCity.plot()))
			continue;
		Stormer kStormer = {0, 0, pUnit->GetCurrHitPoints(), pUnit->GetMaxHitPoints() * MIN_HEALTH / 100};
		kStormer.iBlow = BlowOn(*pUnit, kCity, &kStormer.iTaken);
		const int iShot = ShotAt(*pUnit, kCity);
		iStrength += StrengthOf(*pUnit);
		bCapture = bCapture || kStormer.iBlow > 0;
		if(iShot > 0 && pUnit->GetRange() > 1)
		{
			iShots += iShot;
			continue;
		}
		if(iShot > kStormer.iBlow)
		{
			kStormer.iBlow = iShot;
			kStormer.iTaken = 0;
		}
		avStormers[IsShip(*pUnit) ? 1 : 0].push_back(kStormer);
	}
	if(!bCapture || iStrength <= 0)
		return NEVER;

	const __int64 iDefenders = SumStrength(*kCity.plot(), 1, GC.getBARBARIAN_RAID_DEFENSE_RANGE(), true);
	const int iFree = (int)(max((__int64)0, iStrength - iDefenders) * 100 / iStrength);
	std::stable_sort(avStormers[0].begin(), avStormers[0].end());	// the order counts between those who strike alike
	std::stable_sort(avStormers[1].begin(), avStormers[1].end());
	int iLeft = GetHitPointsLeft(kCity);
	for(int i = 0; i < iMarchTurns && iLeft < kCity.GetMaxHitPoints(); i++)
		iLeft = min(kCity.GetMaxHitPoints(), iLeft + kCity.GetHealingPerTurn(i));
	for(int iTurn = 1; iTurn <= 2 * GC.getBARBARIAN_INVASION_SIEGE_TURNS(); iTurn++)
	{
		int iAll = iShots;			// if they spare nobody
		int iCareful = iShots;
		for(int iSea = 0; iSea <= 1; iSea++)
		{
			int iAllPlaces = aiPlaces[iSea];
			int iCarefulPlaces = aiPlaces[iSea];
			for(size_t i = 0; i < avStormers[iSea].size(); i++)
			{
				Stormer& kStormer = avStormers[iSea][i];
				if(kStormer.iHitPoints > 0 && iAllPlaces-- > 0)
					iAll += kStormer.iBlow;
				if(kStormer.iHitPoints - kStormer.iTaken >= kStormer.iMinHitPoints && iCarefulPlaces-- > 0)
				{
					iCareful += kStormer.iBlow;
					kStormer.iHitPoints -= kStormer.iTaken;
				}
			}
		}
		if(iAll * iFree / 100 >= iLeft)
			return iTurn;
		const int iProgress = iCareful * iFree / 100 - kCity.GetHealingPerTurn(iMarchTurns + iTurn - 1);
		if(iProgress <= 0)
			return NEVER;
		iLeft = min(iLeft - iProgress, kCity.GetMaxHitPoints());
	}
	return NEVER;
}

//	--------------------------------------------------------------------------------
/// The troops that take part in the siege of a city, with the king
static std::vector<int> GetBesiegers(const Tribe& kTribe, const CvPlot& kCity)
{
	std::vector<int> viUnits = kTribe.kCampaign.viUnits;
	viUnits.push_back(kTribe.iUnitID);
	std::vector<int> viBesiegers;
	for(size_t i = 0; i < viUnits.size(); i++)
	{
		const CvUnit* pUnit = FindUnit(viUnits[i]);
		if(pUnit != NULL && DistanceTo(*pUnit, kCity) <= 2 * GC.getBARBARIAN_TRIBE_MEETING_DISTANCE())
			viBesiegers.push_back(viUnits[i]);
	}
	return viBesiegers;
}

//	--------------------------------------------------------------------------------
//	CAMPAIGNS
//	--------------------------------------------------------------------------------

/// Troops at home who can leave. Every base keeps its guards: those who cannot go along are the first, and then the weakest. If it is known
/// where the others go, the furthest away from there stay instead, because nobody else has to pass them
static std::vector<int> GetReserves(const Tribe& kTribe, int iGo, const CvPlot* pGoal = NULL)
{
	std::vector<std::pair<int, int> > vBases;							// city, guards
	std::vector<std::vector<std::pair<int, int> > > vvTroops;			// for each of them: order, unit
	const std::vector<int> viMembers = GetMembers(kTribe);
	for(size_t i = 0; i < viMembers.size(); i++)
	{
		const CvUnit* pUnit = FindUnit(viMembers[i]);
		if(pUnit == NULL || pUnit->GetID() == kTribe.iUnitID || pUnit->IsImmobile() || kTribe.kCampaign.HasUnit(pUnit->GetID()))
			continue;
		int iDistance = 0;
		const CvCity* pBase = FindBase(kTribe, *pUnit->plot(), &iDistance);
		if(pBase == NULL || iDistance > GC.getBARBARIAN_TRIBE_GUARD_RANGE())
			continue;
		size_t iBase = 0;
		while(iBase < vBases.size() && vBases[iBase].first != pBase->GetID())
		{
			iBase++;
		}
		if(iBase == vBases.size())
		{
			vBases.push_back(std::make_pair(pBase->GetID(), 0));
			vvTroops.push_back(std::vector<std::pair<int, int> >());
		}
		const bool bGoes = (iGo & (IsShip(*pUnit) ? GO_BY_SEA : GO_BY_LAND)) && !pUnit->isEmbarked() && HealthOf(*pUnit) >= GC.getBARBARIAN_TRIBE_RETURN_PERCENT();
		const int iOrder = (pGoal == NULL) ? -StrengthOf(*pUnit) : (bGoes ? GetWay(*pUnit, *pGoal)[pUnit->plot()->GetPlotIndex()] : -1);
		if(bGoes && (pGoal == NULL || iOrder >= 0))
			vvTroops[iBase].push_back(std::make_pair(iOrder, pUnit->GetID()));
		else
			vBases[iBase].second++;
	}

	std::vector<int> viReserves;
	for(size_t iBase = 0; iBase < vBases.size(); iBase++)
	{
		if(IsUnderAttack(*GET_PLAYER(BARBARIAN_PLAYER).getCity(vBases[iBase].first)))
			continue;
		std::sort(vvTroops[iBase].begin(), vvTroops[iBase].end());
		const int iGuards = max(0, CvBarbarianTribes::GetGuards(kTribe, vBases[iBase].first) - vBases[iBase].second);
		for(int i = 0; i + iGuards < (int)vvTroops[iBase].size(); i++)
		{
			viReserves.push_back(vvTroops[iBase][i].second);
		}
	}
	return viReserves;
}

//	--------------------------------------------------------------------------------
/// How can the tribe get to this city? Its king has to be able to go along
static int GetWaysTo(const Tribe& kTribe, const CvCity& kCity, const Ways& kWays)
{
	const int iPlot = kCity.plot()->GetPlotIndex();
	const bool bSea = !kWays.aviCosts[1].empty() && kWays.aviCosts[1][iPlot] >= 0;
	if(CvBarbarianTribes::IsSeaTribe(kTribe))
		return bSea ? GO_BY_SEA : 0;
	const bool bLand = !kWays.aviCosts[0].empty() && kWays.aviCosts[0][iPlot] >= 0;
	return bLand ? (GO_BY_LAND | (bSea ? GO_BY_SEA : 0)) : 0;
}

//	--------------------------------------------------------------------------------
/// Turns that the march to a city takes if nobody holds them up. Most troops have two moves, and most ships three
static int GetMarchTurns(const Tribe& kTribe, const CvCity& kCity, const Ways& kWays)
{
	const bool bSea = CvBarbarianTribes::IsSeaTribe(kTribe);
	return kWays.aviCosts[bSea ? 1 : 0][kCity.plot()->GetPlotIndex()] / (COST_FLAT * (bSea ? 3 : 2));
}

//	--------------------------------------------------------------------------------
/// How many other tribes that go the same way, by land or by sea, are already after this player? Or after this city of his, with a king who is
/// as close to it as ours: nobody stays at home because of one who is still far away
static int CountRivals(const Tribe& kTribe, PlayerTypes ePlayer, const CvCity* pCity = NULL)
{
	const CvUnit* pKing = FindUnit(kTribe.iUnitID);
	const std::vector<Tribe>& vTribes = CvBarbarianTribes::GetTribes();
	int iCount = 0;
	for(size_t i = 0; i < vTribes.size(); i++)
	{
		const Campaign& kCampaign = vTribes[i].kCampaign;
		if(vTribes[i].iKing == kTribe.iKing || !kCampaign.IsActive() || kCampaign.eEnemy != ePlayer || CvBarbarianTribes::IsSeaTribe(vTribes[i]) != CvBarbarianTribes::IsSeaTribe(kTribe))
			continue;
		const CvUnit* pRival = FindUnit(vTribes[i].iUnitID);
		if(pCity == NULL || (kCampaign.iCityID == pCity->GetID() && pRival != NULL && DistanceTo(*pRival, *pCity->plot()) <= DistanceTo(*pKing, *pCity->plot())))
			iCount++;
	}
	return iCount;
}

//	--------------------------------------------------------------------------------
/// Troops for a campaign: those who are out already, and the reserves, as far as they can go there [GO_BY_...]
struct Troops
{
	std::vector<int> aviUnits[4];

	Troops(const Tribe& kTribe, bool bReserves)
	{
		for(int iGo = 1; iGo < 4; iGo++)
		{
			for(size_t i = 0; i < kTribe.kCampaign.viUnits.size(); i++)
			{
				const CvUnit* pUnit = FindUnit(kTribe.kCampaign.viUnits[i]);
				if(pUnit != NULL && (iGo & (IsShip(*pUnit) ? GO_BY_SEA : GO_BY_LAND)))
					aviUnits[iGo].push_back(pUnit->GetID());
			}
			const std::vector<int> viReserves = bReserves ? GetReserves(kTribe, iGo) : std::vector<int>();
			aviUnits[iGo].insert(aviUnits[iGo].end(), viReserves.begin(), viReserves.end());
		}
	}
	int GetMost() const
	{
		return (int)max(aviUnits[1].size(), max(aviUnits[2].size(), aviUnits[3].size()));
	}
};

//	--------------------------------------------------------------------------------
/// The cities of civilizations and city-states that a tribe can go for if no more than so many others are after the same one. Optionally only
/// those of one player, or only of those that no other tribe is after. The range counts from its bases, and for an army in the field also from
/// its king
static std::vector<CvCity*> GetTargets(const Tribe& kTribe, const Ways& kWays, int iRange, int iRivals, PlayerTypes eOnly = NO_PLAYER, bool bAlone = false)
{
	std::vector<CvCity*> vpCities;
	const CvUnit* pKing = FindUnit(kTribe.iUnitID);
	for(int iPlayerLoop = 0; iPlayerLoop < MAX_CIV_PLAYERS; iPlayerLoop++)
	{
		const PlayerTypes ePlayer = (PlayerTypes)iPlayerLoop;
		CvPlayerAI& kPlayer = GET_PLAYER(ePlayer);
		if(!kPlayer.isAlive() || !GET_TEAM(BARBARIAN_TEAM).isAtWar(kPlayer.getTeam()) || (eOnly != NO_PLAYER && eOnly != ePlayer) || (bAlone && CountRivals(kTribe, ePlayer) > 0))
			continue;
		int iLoop = 0;
		for(CvCity* pCity = kPlayer.firstCity(&iLoop); pCity != NULL; pCity = kPlayer.nextCity(&iLoop))
		{
			int iDistance = MAX_INT;
			FindBase(kTribe, *pCity->plot(), &iDistance);
			if(kTribe.kCampaign.IsActive())
				iDistance = min(iDistance, DistanceTo(*pKing, *pCity->plot()));
			const int iGo = GetWaysTo(kTribe, *pCity, kWays);
			if(iDistance > iRange || iGo == 0 || CountRivals(kTribe, ePlayer, pCity) > iRivals)
				continue;
			if(kWays.aviCosts[(iGo & GO_BY_LAND) ? 0 : 1][pCity->plot()->GetPlotIndex()] <= GetMaxCost(iRange))
				vpCities.push_back(pCity);
		}
	}
	return vpCities;
}

//	--------------------------------------------------------------------------------
/// A city-state is worth more to a tribe than a civilization: what it costs to get one of its cities, in turns or the like, counts less.
/// In hundredths
static int Discount(const CvCity& kCity, int iCost)
{
	return GET_PLAYER(kCity.getOwner()).isMinorCiv() ? (int)((__int64)iCost * 10000 / max(1, GC.getBARBARIAN_INVASION_MINOR_PERCENT())) : iCost * 100;
}

//	--------------------------------------------------------------------------------
/// The one of these cities that the troops would take soonest, the march included, or NULL if every siege takes longer than this. The
/// cities of city-states count as if they fell sooner
static CvCity* FindCityToTake(const Tribe& kTribe, const Troops& kTroops, const Ways& kWays, const std::vector<CvCity*>& vpCities, int iMinUnits, int iMaxTurns)
{
	CvCity* pBest = NULL;
	int iBestScore = MAX_INT;
	for(size_t i = 0; i < vpCities.size(); i++)
	{
		CvCity* pCity = vpCities[i];
		std::vector<int> viUnits = kTroops.aviUnits[GetWaysTo(kTribe, *pCity, kWays)];
		if((int)viUnits.size() < iMinUnits)
			continue;
		viUnits.push_back(kTribe.iUnitID);
		const int iMarchTurns = GetMarchTurns(kTribe, *pCity, kWays);
		const int iTurns = EstimateSiege(kTribe, viUnits, *pCity, kWays, iMarchTurns);
		// Two tribes rather go after two players than after the same
		const int iScore = Discount(*pCity, iTurns + iMarchTurns + (CountRivals(kTribe, pCity->getOwner()) > 0 ? 5 : 0));
		if(iTurns <= iMaxTurns && iScore < iBestScore)
		{
			iBestScore = iScore;
			pBest = pCity;
		}
	}
	return pBest;
}

//	--------------------------------------------------------------------------------
/// So many other tribes may be after the same city. Before it there is not much room for two armies, so everyone first looks for a city of
/// his own, but who finds none rather helps another tribe than stay at home
static int GetMaxRivals()
{
	return max(0, GC.getBARBARIAN_INVASION_TRIBES_PER_CITY() - 1);
}

//	--------------------------------------------------------------------------------
/// The city within reach of an invasion that the troops would take soonest, or NULL. Optionally only one of this player
static CvCity* FindCityToInvade(const Tribe& kTribe, const Troops& kTroops, const Ways& kWays, int iMinUnits, PlayerTypes eOnly = NO_PLAYER, const CvCity* pExcept = NULL)
{
	CvCity* pCity = NULL;
	for(int iRivals = 0; pCity == NULL && iRivals <= GetMaxRivals(); iRivals++)
	{
		std::vector<CvCity*> vpCities = GetTargets(kTribe, kWays, GC.getBARBARIAN_INVASION_RANGE(), iRivals, eOnly);
		vpCities.erase(std::remove(vpCities.begin(), vpCities.end(), pExcept), vpCities.end());
		pCity = FindCityToTake(kTribe, kTroops, kWays, vpCities, iMinUnits, GC.getBARBARIAN_INVASION_SIEGE_TURNS());
	}
	return pCity;
}

//	--------------------------------------------------------------------------------
/// The one of these cities with the most loot around it for the march and the defenders, or NULL. Those of city-states count as nearer and
/// weaker
static CvCity* FindCityToRaid(const Tribe& kTribe, const Troops& kTroops, const Ways& kWays, const std::vector<CvCity*>& vpCities)
{
	CvCity* pBest = NULL;
	int iBestScore = MAX_INT;
	for(size_t i = 0; i < vpCities.size(); i++)
	{
		const CvCity& kCity = *vpCities[i];
		const std::vector<int>& viUnits = kTroops.aviUnits[GetWaysTo(kTribe, kCity, kWays)];
		if((int)viUnits.size() < GC.getBARBARIAN_RAID_MIN_UNITS())
			continue;
		const int iLoot = CountLootFor(viUnits, kCity);
		int iStrength = 1;
		for(size_t iUnit = 0; iUnit < viUnits.size(); iUnit++)
		{
			iStrength += StrengthOf(*FindUnit(viUnits[iUnit]));
		}
		const int iDefense = kCity.getStrengthValue() / 2 + SumStrength(*kCity.plot(), 1, GC.getBARBARIAN_RAID_DEFENSE_RANGE(), true);
		const int iCost = GetMarchTurns(kTribe, kCity, kWays) + (int)((__int64)iDefense * 10 / iStrength) + (CountRivals(kTribe, kCity.getOwner()) > 0 ? 5 : 0);
		const int iScore = Discount(kCity, iCost) - 200 * min(iLoot, 6);
		if(iLoot > 0 && iDefense < iStrength && iScore < iBestScore)
		{
			iBestScore = iScore;
			pBest = vpCities[i];
		}
	}
	return pBest;
}

//	--------------------------------------------------------------------------------
/// Does the king have to cross the sea to a city, with his army on land?
static bool IsOverseas(const Tribe& kTribe, const CvCity& kCity)
{
	const CvUnit* pKing = FindUnit(kTribe.iUnitID);
	return pKing != NULL && MustCross(*pKing, *kCity.plot());
}

//	--------------------------------------------------------------------------------
/// The turns that an invasion goes on at least. A crossing takes long, and does not count
static int GetCommitTurns(const Tribe& kTribe, const CvCity& kCity, const Ways& kWays)
{
	return ScaledTurns(GC.getBARBARIAN_INVASION_COMMIT_TURNS()) + (IsOverseas(kTribe, kCity) ? GetMarchTurns(kTribe, kCity, kWays) : 0);
}

//	--------------------------------------------------------------------------------
/// Send the army of a campaign to a city
static void MarchTo(Tribe& kTribe, const CvCity& kCity, const Ways& kWays)
{
	Campaign& kCampaign = kTribe.kCampaign;
	const int iTurn = GC.getGame().getGameTurn();
	const int iGo = GetWaysTo(kTribe, kCity, kWays);
	kCampaign.ePhase = CvBarbarianTribes::PHASE_MARCH;
	kCampaign.eEnemy = kCity.getOwner();
	kCampaign.iCityID = kCity.GetID();
	kCampaign.iLandMeeting = (iGo & GO_BY_LAND) ? FindMeetingPlot(kWays.aviCosts[0], *kCity.plot()) : -1;
	if(IsOverseas(kTribe, kCity) && (iGo & GO_BY_LAND))
	{
		const int iLanding = FindLanding(kWays.aviCosts[0], *kCity.plot());
		if(iLanding >= 0)
			kCampaign.iLandMeeting = iLanding;
	}
	kCampaign.iSeaMeeting = (iGo & GO_BY_SEA) ? FindMeetingPlot(kWays.aviCosts[1], *kCity.plot()) : -1;
	kCampaign.iPhaseTurn = iTurn;
	kCampaign.iMeetingTurn = -1;
	// They have to fight their way there, but whoever needs longer than this is stuck
	kCampaign.iMarchUntil = iTurn + 2 * GetMarchTurns(kTribe, kCity, kWays) + 5;
	for(size_t i = kCampaign.viUnits.size(); i-- > 0;)
	{
		if(!(iGo & (IsShip(*FindUnit(kCampaign.viUnits[i])) ? GO_BY_SEA : GO_BY_LAND)))
			kCampaign.viUnits.erase(kCampaign.viUnits.begin() + i);
	}
}

//	--------------------------------------------------------------------------------
/// Warn the civilization that this tribe is coming. For a city-state its ally is warned
static void Warn(const Tribe& kTribe, const CvCity& kCity)
{
	const bool bInvasion = kTribe.kCampaign.eStrategy == CvBarbarianTribes::STRATEGY_INVADE;
	const CvUnit* pKing = FindUnit(kTribe.iUnitID);
	CvPlayerAI& kOwner = GET_PLAYER(kCity.getOwner());
	const bool bAlly = kOwner.isMinorCiv();
	const PlayerTypes eWarned = bAlly ? kOwner.GetMinorCivAI()->GetAlly() : kOwner.GetID();
	CvNotifications* pNotifications = (eWarned != NO_PLAYER) ? GET_PLAYER(eWarned).GetNotifications() : NULL;
	if(pNotifications == NULL || pKing == NULL)
		return;
	const char* szMessage = !bInvasion ? "TXT_KEY_NOTIFICATION_BARBARIAN_RAID" : bAlly ? "TXT_KEY_NOTIFICATION_BARBARIAN_INVASION_ALLY" : "TXT_KEY_NOTIFICATION_BARBARIAN_INVASION";
	if(bInvasion && !bAlly && CvBarbarianTribes::KeepsCities())
		szMessage = "TXT_KEY_NOTIFICATION_BARBARIAN_INVASION_KEEP";
	const char* szSummary = !bInvasion ? "TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_RAID" : bAlly ? "TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_INVASION_ALLY" : "TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_INVASION";
	Localization::String strMessage = Localization::Lookup(szMessage);
	strMessage << pKing->getUnitInfo().GetTextKey() << kCity.getNameKey();
	Localization::String strSummary = Localization::Lookup(szSummary);
	pNotifications->Add(NOTIFICATION_BARBARIAN, strMessage.toUTF8(), strSummary.toUTF8(), kCity.getX(), kCity.getY(), -1);
}

//	--------------------------------------------------------------------------------
/// The troops who are out already and the reserves go for a city
static void StartCampaign(Tribe& kTribe, CvBarbarianTribes::Strategy eStrategy, const CvCity& kCity, const Ways& kWays)
{
	Campaign& kCampaign = kTribe.kCampaign;
	const std::vector<int> viReserves = GetReserves(kTribe, GetWaysTo(kTribe, kCity, kWays), kCity.plot());
	kCampaign.viUnits.insert(kCampaign.viUnits.end(), viReserves.begin(), viReserves.end());
	kCampaign.eStrategy = eStrategy;
	kCampaign.iCommitUntil = GC.getGame().getGameTurn() + GetCommitTurns(kTribe, kCity, kWays);
	MarchTo(kTribe, kCity, kWays);
	kCampaign.iStrength = 0;
	for(size_t i = 0; i < kCampaign.viUnits.size(); i++)
	{
		kCampaign.iStrength += StrengthOf(*FindUnit(kCampaign.viUnits[i]));
	}
	Warn(kTribe, kCity);
}

//	--------------------------------------------------------------------------------
/// Everyone goes home. The next campaign has to wait, unless the capital of a civilization is in their hands
static void EndCampaign(Tribe& kTribe)
{
	bool bCapital = false;
	for(int iPlayerLoop = 0; iPlayerLoop < MAX_MAJOR_CIVS; iPlayerLoop++)
	{
		bCapital = bCapital || CvBarbarianTribes::HoldsCapitalOf(kTribe, (PlayerTypes)iPlayerLoop);
	}
	kTribe.kCampaign = Campaign();
	kTribe.kCampaign.iNextTurn = GC.getGame().getGameTurn() + (bCapital ? 0 : ScaledTurns(GC.getBARBARIAN_TRIBE_PAUSE_TURNS()));
}

//	--------------------------------------------------------------------------------
/// A tribe on land that has no city left to go for on its landmass, however strong they are, crosses the sea as soon as barbarians can. This
/// finds the city overseas that the troops would take soonest, or NULL. The ways lead to these places, or to the army with none of them
static CvCity* FindCityOverseas(const Tribe& kTribe, const Troops& kTroops, const Ways& kWaysOnLand, const std::vector<int>& viPlaces, Ways& kWays)
{
	if(CvBarbarianTribes::IsSeaTribe(kTribe) || !GET_TEAM(BARBARIAN_TEAM).canEmbark() || !GetTargets(kTribe, kWaysOnLand, GC.getBARBARIAN_INVASION_FAR_RANGE(), MAX_INT).empty())
		return NULL;
	// Only those who were in friendly territory at that time learned it from the technology
	const std::vector<int> viMembers = GetMembers(kTribe);
	const PromotionTypes ePromotion = GET_PLAYER(BARBARIAN_PLAYER).GetEmbarkationPromotion();
	for(size_t i = 0; i < viMembers.size(); i++)
	{
		CvUnit* pUnit = FindUnit(viMembers[i]);
		if(!IsShip(*pUnit) && !pUnit->CanEverEmbark() && ::IsPromotionValidForUnitCombatType(ePromotion, pUnit->getUnitType()))
			pUnit->setHasPromotion(ePromotion, true);
	}
	if(!FindUnit(kTribe.iUnitID)->CanEverEmbark())
		return NULL;

	kWays = Ways();
	if(viPlaces.empty())
		MeasureWaysOfArmy(kTribe, kWays, true);
	else
		MeasureWays(viPlaces, viMembers, kWays, true);
	CvCity* pCity = NULL;
	for(int iRivals = 0; pCity == NULL && iRivals <= GetMaxRivals(); iRivals++)
	{
		const std::vector<CvCity*> vpCities = GetTargets(kTribe, kWays, GC.getBARBARIAN_INVASION_FAR_RANGE(), iRivals);
		pCity = FindCityToTake(kTribe, kTroops, kWays, vpCities, GC.getBARBARIAN_INVASION_MIN_UNITS(), GC.getBARBARIAN_INVASION_SIEGE_TURNS());
	}
	return pCity;
}

//	--------------------------------------------------------------------------------
/// The king is at home. Are there enough troops for a campaign, and a city that is worth it?
static void PrepareCampaign(Tribe& kTribe)
{
	CvGame& kGame = GC.getGame();
	const CvUnit* pKing = FindUnit(kTribe.iUnitID);
	int iDistance = 0;
	const CvCity* pHome = FindBase(kTribe, *pKing->plot(), &iDistance);
	// Until the release turn no barbarian can enter the land of a civilization
	if(kGame.getGameTurn() < kTribe.kCampaign.iNextTurn || kGame.getGameTurn() < kGame.GetBarbarianReleaseTurn())
		return;
	if(iDistance > GC.getBARBARIAN_TRIBE_GUARD_RANGE() || HealthOf(*pKing) < GC.getBARBARIAN_KING_HEALTH_PERCENT() || IsUnderAttack(*pHome))
		return;
	const Troops kTroops(kTribe, true);
	if(kTroops.GetMost() < min(GC.getBARBARIAN_RAID_MIN_UNITS(), GC.getBARBARIAN_INVASION_MIN_UNITS()))
		return;

	const std::vector<CvCity*> vpBases = CvBarbarianTribes::GetBases(kTribe);
	std::vector<int> viPlaces;
	for(size_t i = 0; i < vpBases.size(); i++)
	{
		viPlaces.push_back(vpBases[i]->plot()->GetPlotIndex());
	}
	Ways kWays;
	MeasureWays(viPlaces, GetMembers(kTribe), kWays);

	// If there is no civilization or city-state nearby any more, they go further, but not all of them after the same
	const bool bFar = GetTargets(kTribe, kWays, GC.getBARBARIAN_INVASION_RANGE(), GetMaxRivals()).empty();
	std::vector<CvCity*> vpCities;
	if(bFar)
		vpCities = GetTargets(kTribe, kWays, GC.getBARBARIAN_INVASION_FAR_RANGE(), 0, NO_PLAYER, true);
	const int iMinUnits = GC.getBARBARIAN_INVASION_MIN_UNITS();
	const CvCity* pCity = bFar ? FindCityToTake(kTribe, kTroops, kWays, vpCities, iMinUnits, GC.getBARBARIAN_INVASION_SIEGE_TURNS())
	                           : FindCityToInvade(kTribe, kTroops, kWays, iMinUnits);
	if(pCity != NULL)
	{
		StartCampaign(kTribe, CvBarbarianTribes::STRATEGY_INVADE, *pCity, kWays);
		return;
	}
	const bool bSea = CvBarbarianTribes::IsSeaTribe(kTribe);
	for(int iRivals = 0; pCity == NULL && iRivals <= GetMaxRivals(); iRivals++)
	{
		if(!bSea || !bFar)
			vpCities = GetTargets(kTribe, kWays, bSea ? GC.getBARBARIAN_INVASION_RANGE() : GC.getBARBARIAN_RAID_RANGE(), iRivals);
		pCity = FindCityToRaid(kTribe, kTroops, kWays, vpCities);
	}
	if(pCity != NULL)
	{
		StartCampaign(kTribe, CvBarbarianTribes::STRATEGY_RAID, *pCity, kWays);
		return;
	}
	Ways kWaysOverseas;
	pCity = FindCityOverseas(kTribe, kTroops, kWays, viPlaces, kWaysOverseas);
	if(pCity != NULL)
		StartCampaign(kTribe, CvBarbarianTribes::STRATEGY_INVADE, *pCity, kWaysOverseas);
}

//	--------------------------------------------------------------------------------
/// Have enough of the troops come to the meeting place? They do not wait long for the last ones. The king keeps to the middle of his army,
/// so once he is there, they do not wait long either: who has not come by then is stuck behind others
static bool HasGathered(Tribe& kTribe)
{
	Campaign& kCampaign = kTribe.kCampaign;
	const int iTurn = GC.getGame().getGameTurn();
	int iArrived = 0;
	for(size_t i = 0; i < kCampaign.viUnits.size(); i++)
	{
		if(IsAtMeeting(kCampaign, *FindUnit(kCampaign.viUnits[i])))
			iArrived++;
	}
	// Others may have left home long after them
	const int iUnits = (int)kCampaign.viUnits.size();
	const int iEnough = (kCampaign.eStrategy == CvBarbarianTribes::STRATEGY_INVADE) ? GC.getBARBARIAN_INVASION_MIN_UNITS() : GC.getBARBARIAN_RAID_MIN_UNITS();
	const CvUnit* pKing = FindUnit(kTribe.iUnitID);
	if(kCampaign.iMeetingTurn < 0 && (iArrived >= min((iUnits + 1) / 2, iEnough) || (pKing != NULL && IsAtMeeting(kCampaign, *pKing))))
		kCampaign.iMeetingTurn = iTurn;
	return iArrived == iUnits || iTurn >= kCampaign.iMarchUntil || (kCampaign.iMeetingTurn >= 0 && iTurn >= kCampaign.iMeetingTurn + ScaledTurns(GC.getBARBARIAN_TRIBE_MEETING_TURNS()));
}

//	--------------------------------------------------------------------------------
static void SetPhase(Campaign& kCampaign, CvBarbarianTribes::Phase ePhase)
{
	kCampaign.ePhase = ePhase;
	kCampaign.iPhaseTurn = GC.getGame().getGameTurn();
}

//	--------------------------------------------------------------------------------
static void ReviewRaid(Tribe& kTribe)
{
	// If the raiders and those who have been trained in the meantime are enough to take a city, this is an invasion from now on
	Campaign& kCampaign = kTribe.kCampaign;
	const Troops kTroops(kTribe, true);
	if(kTroops.GetMost() >= GC.getBARBARIAN_INVASION_MIN_UNITS())
	{
		Ways kWays;
		MeasureWaysOfArmy(kTribe, kWays);
		const CvCity* pCity = FindCityToInvade(kTribe, kTroops, kWays, GC.getBARBARIAN_INVASION_MIN_UNITS());
		if(pCity != NULL)
		{
			StartCampaign(kTribe, CvBarbarianTribes::STRATEGY_INVADE, *pCity, kWays);
			return;
		}
	}

	int iStrength = 0;
	for(size_t i = 0; i < kCampaign.viUnits.size(); i++)
	{
		iStrength += StrengthOf(*FindUnit(kCampaign.viUnits[i]));
	}
	const CvCity* pCity = GetTarget(kTribe);
	if(pCity == NULL || (__int64)iStrength * 100 <= (__int64)kCampaign.iStrength * (100 - GC.getBARBARIAN_RAID_LOSS_PERCENT()))
	{
		EndCampaign(kTribe);
	}
	else if(kCampaign.ePhase == CvBarbarianTribes::PHASE_MARCH)
	{
		if(HasGathered(kTribe))
			SetPhase(kCampaign, CvBarbarianTribes::PHASE_ATTACK);
	}
	else if(GC.getGame().getGameTurn() >= kCampaign.iPhaseTurn + ScaledTurns(GC.getBARBARIAN_RAID_TURNS()) || CountLootFor(kCampaign.viUnits, *pCity) == 0)
	{
		EndCampaign(kTribe);
	}
}

//	--------------------------------------------------------------------------------
/// Those who have been trained in the meantime follow the army in groups
static void SendReinforcements(Tribe& kTribe, const CvCity& kCity)
{
	Campaign& kCampaign = kTribe.kCampaign;
	const int iGo = ((kCampaign.iLandMeeting >= 0) ? GO_BY_LAND : 0) | ((kCampaign.iSeaMeeting >= 0) ? GO_BY_SEA : 0);
	const std::vector<int> viReserves = GetReserves(kTribe, iGo, kCity.plot());
	if((int)viReserves.size() >= GC.getBARBARIAN_INVASION_REINFORCEMENTS())
		kCampaign.viUnits.insert(kCampaign.viUnits.end(), viReserves.begin(), viReserves.end());
}

//	--------------------------------------------------------------------------------
/// A city that they hold needs guards. The weakest of the troops beside it stay there, as long as enough are left to go on
static void LeaveGuards(Tribe& kTribe)
{
	std::vector<int>& viUnits = kTribe.kCampaign.viUnits;
	for(size_t i = 0; i < kTribe.viHeld.size(); i++)
	{
		const CvCity* pCity = GET_PLAYER(BARBARIAN_PLAYER).getCity(kTribe.viHeld[i]);
		if(pCity == NULL)
			continue;
		int iGuards = 0;
		std::vector<std::pair<int, int> > vTroops;
		const std::vector<int> viMembers = GetMembers(kTribe);
		for(size_t iMember = 0; iMember < viMembers.size(); iMember++)
		{
			const CvUnit& kUnit = *FindUnit(viMembers[iMember]);
			if(kUnit.GetID() == kTribe.iUnitID || DistanceTo(kUnit, *pCity->plot()) > GC.getBARBARIAN_RAID_DEFENSE_RANGE())
				continue;
			if(!kTribe.kCampaign.HasUnit(kUnit.GetID()))
				iGuards++;
			else
				vTroops.push_back(std::make_pair(StrengthOf(kUnit), kUnit.GetID()));
		}
		std::sort(vTroops.begin(), vTroops.end());
		for(size_t iTroop = 0; iTroop < vTroops.size() && iGuards < CvBarbarianTribes::GetGuards(kTribe, pCity->GetID()) && (int)viUnits.size() > GC.getBARBARIAN_INVASION_RETREAT_UNITS() + 1; iTroop++, iGuards++)
		{
			viUnits.erase(std::remove(viUnits.begin(), viUnits.end(), vTroops[iTroop].second), viUnits.end());
		}
	}
}

//	--------------------------------------------------------------------------------
/// Turn to the city that they can take soonest: one of the same player, or else of another one. If they can take none, they may go
/// before the closest one of the same player and wait for reinforcements there. False = there is nothing left for them to do
static bool GoOnWith(Tribe& kTribe, bool bWait, const CvCity* pExcept = NULL)
{
	LeaveGuards(kTribe);
	const Troops kTroops(kTribe, false);
	const PlayerTypes eEnemy = kTribe.kCampaign.eEnemy;
	Ways kWays;
	MeasureWaysOfArmy(kTribe, kWays);
	const CvCity* pCity = FindCityToInvade(kTribe, kTroops, kWays, 1, eEnemy, pExcept);
	if(pCity == NULL)
		pCity = FindCityToInvade(kTribe, kTroops, kWays, 1, NO_PLAYER, pExcept);
	if(pCity == NULL && bWait)
		pCity = FindCityToTake(kTribe, kTroops, kWays, GetTargets(kTribe, kWays, GC.getBARBARIAN_INVASION_RANGE(), 0, eEnemy), 1, NEVER);
	if(pCity == NULL)
	{
		Ways kWaysOverseas;
		pCity = FindCityOverseas(kTribe, kTroops, kWays, std::vector<int>(), kWaysOverseas);
		if(pCity != NULL)
			kWays = kWaysOverseas;
	}
	if(pCity == NULL)
		return false;
	const bool bNewCity = pCity != GetTarget(kTribe);
	if(bNewCity && IsOverseas(kTribe, *pCity))
		kTribe.kCampaign.iCommitUntil = GC.getGame().getGameTurn() + GetCommitTurns(kTribe, *pCity, kWays);
	MarchTo(kTribe, *pCity, kWays);
	if(bNewCity)
		Warn(kTribe, *pCity);
	return true;
}

//	--------------------------------------------------------------------------------
/// The city is theirs, or somebody else's. Right after that they are committed again
static void TakeNextCity(Tribe& kTribe)
{
	if(GoOnWith(kTribe, true))
		kTribe.kCampaign.iCommitUntil = max(kTribe.kCampaign.iCommitUntil, GC.getGame().getGameTurn() + ScaledTurns(GC.getBARBARIAN_INVASION_COMMIT_TURNS()));
	else
		EndCampaign(kTribe);
}

//	--------------------------------------------------------------------------------
/// An invasion goes on until they are too few, or until they can take no more cities and have been at it for long enough
static void ReviewInvasion(Tribe& kTribe)
{
	Campaign& kCampaign = kTribe.kCampaign;
	// The king may have taken a city before any of his troops were near enough to stay there
	if(CvBarbarianTribes::KeepsCities())
		LeaveGuards(kTribe);
	CvCity* pCity = GetTarget(kTribe);
	if(pCity != NULL)
		SendReinforcements(kTribe, *pCity);
	if((int)kCampaign.viUnits.size() < GC.getBARBARIAN_INVASION_RETREAT_UNITS())
	{
		EndCampaign(kTribe);
		return;
	}
	if(pCity == NULL)
	{
		TakeNextCity(kTribe);
		return;
	}

	const bool bMarch = kCampaign.ePhase == CvBarbarianTribes::PHASE_MARCH;
	if(bMarch && !HasGathered(kTribe))
		return;
	// A siege that has begun goes on even if it takes longer than expected, but not forever
	const int iTurn = GC.getGame().getGameTurn();
	const int iMaxTurns = GC.getBARBARIAN_INVASION_SIEGE_TURNS() * (bMarch ? 1 : 2);
	const bool bTooLong = !bMarch && iTurn >= kCampaign.iPhaseTurn + iMaxTurns;
	Ways kWays;
	MeasureWaysOfArmy(kTribe, kWays, IsOverseas(kTribe, *pCity));
	if(!bTooLong && EstimateSiege(kTribe, GetBesiegers(kTribe, *pCity->plot()), *pCity, kWays) <= iMaxTurns)
	{
		if(bMarch)
			SetPhase(kCampaign, CvBarbarianTribes::PHASE_ATTACK);
		return;
	}
	if(GoOnWith(kTribe, false, bTooLong ? pCity : NULL) && GetTarget(kTribe) != pCity)
		return;
	if(iTurn >= kCampaign.iCommitUntil)
		EndCampaign(kTribe);
	else if(!bMarch)
		SetPhase(kCampaign, CvBarbarianTribes::PHASE_MARCH);
}

//	--------------------------------------------------------------------------------
/// Strike the fallen off the list of the troops
static void RemoveFallen(Campaign& kCampaign)
{
	std::vector<int>& viUnits = kCampaign.viUnits;
	for(size_t i = viUnits.size(); i-- > 0;)
	{
		if(FindUnit(viUnits[i]) == NULL)
			viUnits.erase(viUnits.begin() + i);
	}
}

//	--------------------------------------------------------------------------------
/// Once per turn a king decides what his tribe is up to
static void MakePlans(Tribe& kTribe)
{
	RemoveFallen(kTribe.kCampaign);
	if(kTribe.kCampaign.eStrategy == CvBarbarianTribes::STRATEGY_INVADE)
		ReviewInvasion(kTribe);
	else if(kTribe.kCampaign.eStrategy == CvBarbarianTribes::STRATEGY_RAID)
		ReviewRaid(kTribe);
	if(!kTribe.kCampaign.IsActive())
		PrepareCampaign(kTribe);
}

//	--------------------------------------------------------------------------------
//	ORDERS
//	Each of these gives a unit at most one, and tells whether it did. A pointer to the unit or its tribe may be invalid after that
//	--------------------------------------------------------------------------------

/// A king on a campaign goes nowhere without his troops
static bool HasCompany(const Campaign& kCampaign, const CvPlot& kPlot)
{
	int iTroops = 0;
	for(size_t i = 0; i < kCampaign.viUnits.size(); i++)
	{
		const CvUnit* pUnit = FindUnit(kCampaign.viUnits[i]);
		if(pUnit != NULL && DistanceTo(*pUnit, kPlot) <= 2)
			iTroops++;
	}
	return iTroops >= min(3, (int)kCampaign.viUnits.size());
}

//	--------------------------------------------------------------------------------
/// Are the barbarians around this place so many that they can afford to lose some hit points in order to get rid of an enemy?
static bool IsSuperior(const CvPlot& kPlace, int iFactor)
{
	return SumStrength(kPlace, 0, 3, false) >= iFactor * SumStrength(kPlace, 0, 2, true);
}

// A way for a unit to strike at somebody
struct Chance
{
	int iScore;
	int iPlot;
	bool bShot;

	bool operator<(const Chance& kOther) const { return (iScore != kOther.iScore) ? iScore > kOther.iScore : iPlot < kOther.iPlot; }
};

//	--------------------------------------------------------------------------------
/// Strike the best enemy around a place that the unit can reach now, with a shot or a blow. With bCatch it also catches workers and the
/// like, and with bKill it only strikes at those whom it kills
static bool Strike(CvUnit* pUnit, const Reach& kReach, const CvPlot& kPlace, int iRange, bool bCatch, bool bKill = false)
{
	const bool bFight = !pUnit->isOutOfAttacks();
	if(!bFight && !bCatch)
		return false;
	const Tribe* pTribe = CvBarbarianTribes::FindTribe(*pUnit);
	const bool bKing = pTribe != NULL && pTribe->iUnitID == pUnit->GetID();
	const int iMinHitPoints = pUnit->GetMaxHitPoints() * (bKing ? GC.getBARBARIAN_KING_RETREAT_PERCENT() : 33) / 100;
	// Those who besiege a city have to clear the way to it, and do not wait until they are twice as strong
	const bool bBesieger = pTribe != NULL && pTribe->kCampaign.eStrategy == CvBarbarianTribes::STRATEGY_INVADE && pTribe->kCampaign.ePhase == CvBarbarianTribes::PHASE_ATTACK && pTribe->kCampaign.HasUnit(pUnit->GetID());
	std::vector<Chance> vChances;
	std::vector<CvPlot*> vpPlots;
	AddRing(kPlace, 0, iRange, vpPlots);
	for(size_t i = 0; i < vpPlots.size(); i++)
	{
		CvPlot* pPlot = vpPlots[i];
		if(pPlot->isCity() || pPlot->getNumUnits() == 0 || !pPlot->isVisible(BARBARIAN_TEAM) || (bKing && pTribe->kCampaign.IsActive() && !HasCompany(pTribe->kCampaign, *pPlot)))
			continue;
		const CvUnit* pDefender = pPlot->getBestDefender(NO_PLAYER, BARBARIAN_PLAYER, pUnit, true).pointer();
		const bool bBlow = kReach.CanAttack(*pPlot) && pUnit->canMoveOrAttackInto(*pPlot);
		if(pDefender == NULL)
		{
			const Chance kCatch = {300, pPlot->GetPlotIndex(), false};
			if(bCatch && bBlow && HasPrey(*pPlot))
				vChances.push_back(kCatch);
			continue;
		}
		for(int iShot = 0; bFight && iShot <= 1; iShot++)
		{
			int iDealt = 0;
			int iTaken = 0;
			if(iShot == 1)
			{
				if(!pUnit->IsCanAttackRanged() || !pUnit->canRangeStrikeAt(pPlot->getX(), pPlot->getY()))
					continue;
				iDealt = pUnit->GetRangeCombatDamage(pDefender, NULL, false);
			}
			else
			{
				if(!bBlow || !pUnit->IsCanAttackWithMove())
					continue;
				const int iAttack = max(1, pUnit->GetMaxAttackStrength(pUnit->plot(), pPlot, pDefender));
				const int iDefense = max(1, pDefender->GetMaxDefenseStrength(pPlot, pUnit));
				iDealt = pUnit->getCombatDamage(iAttack, iDefense, pUnit->getDamage(), false, false, false);
				iTaken = pDefender->getCombatDamage(iDefense, iAttack, pDefender->getDamage(), false, false, false);
			}

			// A unit strikes when it wins the exchange, or when there are enough of them to finish what it begins. It never risks its last third
			const bool bKills = iDealt >= pDefender->GetCurrHitPoints();
			if((bKill && !bKills) || (iTaken > 0 && (pUnit->GetCurrHitPoints() - iTaken < iMinHitPoints || (!bKills && iDealt < iTaken && !IsSuperior(*pPlot, bBesieger ? 1 : 2)))))
				continue;
			// The king does not strike a blow if the others could kill him then. Whoever kills somebody takes his place
			if(bKing && iShot == 0)
			{
				const CvPlot& kThere = (!bKills && DistanceTo(*pUnit, *pPlot) == 1) ? *pUnit->plot() : *pPlot;
				if(IsDeadly(*pUnit, kThere, pUnit->GetCurrHitPoints() - iTaken, bKills ? pDefender : NULL))
					continue;
			}
			const Chance kChance = {200 + 2 * iDealt - iTaken + (bKills ? 200 : 0), pPlot->GetPlotIndex(), iShot == 1};
			vChances.push_back(kChance);
		}
	}

	std::stable_sort(vChances.begin(), vChances.end());				// a blow before a shot that is worth as much
	for(size_t i = 0; i < vChances.size() && i < 3; i++)
	{
		const CvPlot& kPlot = *GC.getMap().plotByIndex(vChances[i].iPlot);
		if(vChances[i].bShot)
			pUnit->PushMission(CvTypes::getMISSION_RANGE_ATTACK(), kPlot.getX(), kPlot.getY());
		else if(!GoTo(pUnit, kPlot))
			continue;
		return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Plunder the trade route or pillage the improvement where the unit stands. The latter also heals it
static bool Plunder(CvUnit* pUnit, PlayerTypes eEnemy)
{
	const CvPlot* pPlot = pUnit->plot();
	if(pUnit->canPlunderTradeRoute(pPlot, false))
	{
		pUnit->PushMission(CvTypes::getMISSION_PLUNDER_TRADE_ROUTE());
		return true;
	}
	if(IsLoot(*pPlot, eEnemy, IsShip(*pUnit)) && pUnit->canPillage(pPlot))
	{
		pUnit->PushMission(CvTypes::getMISSION_PILLAGE());
		return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Go where there is something to plunder or to catch around a city. With bNow only as far as the unit gets in this turn
static bool GoToLoot(CvUnit* pUnit, const Reach& kReach, const CvCity& kCity, bool bNow)
{
	std::vector<CvPlot*> vpPlots;
	std::vector<int> viLoot;
	AddRing(*kCity.plot(), 1, GC.getBARBARIAN_RAID_DEFENSE_RANGE(), vpPlots);
	for(size_t i = 0; i < vpPlots.size(); i++)
	{
		const CvPlot& kPlot = *vpPlots[i];
		const bool bShip = IsShip(*pUnit);
		if((pUnit->getUnitInfo().IsPillage() && IsLoot(kPlot, kCity.getOwner(), bShip)) || HasTrade(kPlot, bShip) || (kPlot.isWater() == bShip && kPlot.isVisible(BARBARIAN_TEAM) && HasPrey(kPlot)))
			viLoot.push_back(kPlot.GetPlotIndex());
	}
	if(viLoot.empty())
		return false;
	std::vector<int> viCosts;
	if(!bNow)
		MeasureWay(viLoot, *pUnit, MAX_COST_AROUND, viCosts);
	return GoToBest(pUnit, kReach, [&](const CvPlot& kPlot) -> int
	{
		const int iCost = bNow ? (std::find(viLoot.begin(), viLoot.end(), kPlot.GetPlotIndex()) != viLoot.end() ? 0 : -1) : viCosts[kPlot.GetPlotIndex()];
		return (iCost >= 0) ? iCost : MAX_INT;
	});
}

//	--------------------------------------------------------------------------------
/// Storm a city. False = not possible from here
static bool StormCity(CvUnit* pUnit, const CvCity& kCity)
{
	const CvPlot& kPlot = *kCity.plot();
	return !pUnit->isOutOfAttacks() && pUnit->canMoveOrAttackInto(kPlot) && Reach(*pUnit).CanAttack(kPlot) && GoTo(pUnit, kPlot);
}

//	--------------------------------------------------------------------------------
// One of those who take part in the siege of a city. The places beside it go by their direction, and sets of them are bit masks
struct Besieger
{
	int iUnitID;
	int iDamage;			// hit points that the city loses if he attacks it from beside it, with a blow or a shot
	int iBlow;				// with a blow
	int iHealth;			// in percent
	int iPlace;				// where he stands beside the city, or -1
	int iNow;				// the places from where he can strike a blow in this turn
	int iNowIfRoom;			// or could if somebody made room for him
	int iLater;				// the places for such a unit
	bool bKing;
	bool bCanLeave;			// he could make room for somebody else
	bool bCareful;			// he survives a blow well

	int iRate;				// those with the highest get the first places
	int iCan;				// the places that he can get
	int iGoal;				// the one that he gets

	bool operator<(const Besieger& kOther) const { return (iRate != kOther.iRate) ? iRate > kOther.iRate : iUnitID < kOther.iUnitID; }
};
typedef std::vector<Besieger> Besiegers;

// For how many more there is room on each place beside a city
struct Room
{
	int aiFree[NUM_DIRECTION_TYPES];
	int aiIfLeft[NUM_DIRECTION_TYPES];	// if all those leave who can
};

// The plan for the siege of a city in this turn
struct Siege
{
	Assault eAssault;
	std::vector<std::pair<int, int> > vStormers;	// those who get a place beside the city, with its plot, and strike if there is an assault
	std::vector<int> viLeavers;						// those who have to make room for them
	bool bBlocked;									// somebody gets no place because enemies stand there

	Siege() : eAssault(ASSAULT_WAIT), bBlocked(false) {}
	bool IsLeaver(const CvUnit& kUnit) const { return std::find(viLeavers.begin(), viLeavers.end(), kUnit.GetID()) != viLeavers.end(); }
	bool IsStormer(const CvUnit& kUnit) const { return GetPlace(kUnit) != NULL; }
	const CvPlot* GetPlace(const CvUnit& kUnit) const
	{
		for(size_t i = 0; i < vStormers.size(); i++)
		{
			if(vStormers[i].first == kUnit.GetID())
				return GC.getMap().plotByIndex(vStormers[i].second);
		}
		return NULL;
	}
};

//	--------------------------------------------------------------------------------
/// Find a place for one of these besiegers. Somebody who has one already may get another one instead
static bool FindPlace(Besiegers& vChosen, size_t iWho, int* piRoom, int& iTried)
{
	for(int iPlace = 0; iPlace < NUM_DIRECTION_TYPES; iPlace++)
	{
		if((vChosen[iWho].iCan & (1 << iPlace)) == 0 || (iTried & (1 << iPlace)) != 0)
			continue;
		iTried |= 1 << iPlace;
		bool bRoom = piRoom[iPlace] > 0;
		if(bRoom)
			piRoom[iPlace]--;
		for(size_t i = 0; !bRoom && i < vChosen.size(); i++)
		{
			bRoom = i != iWho && vChosen[i].iGoal == iPlace && FindPlace(vChosen, i, piRoom, iTried);
		}
		if(bRoom)
		{
			vChosen[iWho].iGoal = iPlace;
			return true;
		}
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// The best of these besiegers for whom there is a place. Whoever stands beside the city keeps his, or with bReplace only if he cannot
/// leave it or nobody better needs it
static Besiegers Choose(Besiegers vBesiegers, const Room& kRoom, bool bReplace)
{
	std::sort(vBesiegers.begin(), vBesiegers.end());
	int aiRoom[NUM_DIRECTION_TYPES];
	for(int iPlace = 0; iPlace < NUM_DIRECTION_TYPES; iPlace++)
	{
		aiRoom[iPlace] = bReplace ? kRoom.aiIfLeft[iPlace] : kRoom.aiFree[iPlace];
	}
	Besiegers vChosen;
	for(size_t i = 0; i < vBesiegers.size(); i++)
	{
		const bool bKeeps = vBesiegers[i].iPlace >= 0 && !(bReplace && vBesiegers[i].bCanLeave);
		vChosen.push_back(vBesiegers[i]);
		vChosen.back().iGoal = bKeeps ? vBesiegers[i].iPlace : -1;
		int iTried = 0;
		if(!bKeeps && !FindPlace(vChosen, vChosen.size() - 1, aiRoom, iTried))
			vChosen.pop_back();
	}
	return vChosen;
}

//	--------------------------------------------------------------------------------
static int SumBlows(const Besiegers& vBesiegers)
{
	int iBlows = 0;
	for(size_t i = 0; i < vBesiegers.size(); i++)
	{
		iBlows += vBesiegers[i].iBlow;
	}
	return iBlows;
}

//	--------------------------------------------------------------------------------
static bool HasKing(const Besiegers& vBesiegers)
{
	for(size_t i = 0; i < vBesiegers.size(); i++)
	{
		if(vBesiegers[i].bKing)
			return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Give these besiegers their places. Where there is no room for them, the weakest of the others who stand there have to leave
static void GivePlaces(Siege& kSiege, const CvPlot& kCity, const Besiegers& vAll, const Besiegers& vChosen, const Room& kRoom)
{
	int aiNeeded[NUM_DIRECTION_TYPES];
	for(int iPlace = 0; iPlace < NUM_DIRECTION_TYPES; iPlace++)
	{
		aiNeeded[iPlace] = -kRoom.aiFree[iPlace];
	}
	std::vector<int> viChosen;
	for(size_t i = 0; i < vChosen.size(); i++)
	{
		const Besieger& kChosen = vChosen[i];
		viChosen.push_back(kChosen.iUnitID);
		kSiege.vStormers.push_back(std::make_pair(kChosen.iUnitID, plotDirection(kCity.getX(), kCity.getY(), (DirectionTypes)kChosen.iGoal)->GetPlotIndex()));
		if(kChosen.iPlace != kChosen.iGoal)
			aiNeeded[kChosen.iGoal]++;
	}
	for(size_t i = vAll.size(); i-- > 0;)
	{
		const Besieger& kOther = vAll[i];
		if(kOther.iPlace >= 0 && kOther.bCanLeave && std::find(viChosen.begin(), viChosen.end(), kOther.iUnitID) == viChosen.end() && aiNeeded[kOther.iPlace]-- > 0)
			kSiege.viLeavers.push_back(kOther.iUnitID);
	}
}

//	--------------------------------------------------------------------------------
/// What should they do in this turn of a siege? A city heals quickly, so blows that fall one at a time are wasted. They gather around it
/// until those who find a place beside it can take it soon. With bBegin somebody can still make room for a better one, above all for the king
static Siege PlanSiege(const Tribe& kTribe, CvCity& kCity, bool bBegin)
{
	const CvPlot& kPlace = *kCity.plot();
	Room kRoom;
	int aiPlaces[2] = {0, 0};					// the places on land and at sea
	int aiBlocked[2] = {0, 0};					// those that enemies hold
	for(int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
	{
		kRoom.aiFree[iDirection] = 0;
		const CvPlot* pPlot = plotDirection(kPlace.getX(), kPlace.getY(), (DirectionTypes)iDirection);
		if(pPlot != NULL && !pPlot->isCity() && !pPlot->isImpassable() && !pPlot->isMountain())
		{
			const int iSea = pPlot->isWater() ? 1 : 0;
			if(pPlot->isVisibleEnemyUnit(BARBARIAN_PLAYER))
				aiBlocked[iSea]++;
			else
			{
				aiPlaces[iSea] |= 1 << iDirection;
				int iFree = pPlot->getUnitLimit();
				for(int i = 0; i < pPlot->getNumUnits(); i++)
				{
					const CvUnit* pUnit = pPlot->getUnitByIndex(i);
					if(pUnit != NULL && pUnit->IsCombatUnit() && !pUnit->isDelayedDeath())
						iFree--;
				}
				kRoom.aiFree[iDirection] = max(0, iFree);
			}
		}
		kRoom.aiIfLeft[iDirection] = kRoom.aiFree[iDirection];
	}

	std::vector<int> viUnits = kTribe.kCampaign.viUnits;
	viUnits.push_back(kTribe.iUnitID);
	Besiegers vAll;
	int aiCount[2] = {0, 0};
	for(size_t i = 0; i < viUnits.size(); i++)
	{
		const CvUnit* pUnit = FindUnit(viUnits[i]);
		if(pUnit == NULL || DistanceTo(*pUnit, kPlace) > GC.getBARBARIAN_TRIBE_MEETING_DISTANCE() + 1)
			continue;
		Besieger kBesieger;
		kBesieger.iUnitID = pUnit->GetID();
		kBesieger.bKing = kBesieger.iUnitID == kTribe.iUnitID;
		kBesieger.bCanLeave = pUnit->canMove();
		kBesieger.iPlace = (DistanceTo(*pUnit, kPlace) == 1) ? (int)directionXY(&kPlace, pUnit->plot()) : -1;
		if(IsResting(kTribe, *pUnit, kPlace))
		{
			// He is about to go
			if(bBegin && kBesieger.iPlace >= 0 && kBesieger.bCanLeave)
			{
				kRoom.aiFree[kBesieger.iPlace]++;
				kRoom.aiIfLeft[kBesieger.iPlace]++;
			}
			continue;
		}
		int iTaken = 0;
		kBesieger.iBlow = BlowOn(*pUnit, kCity, &iTaken);
		kBesieger.iDamage = max(kBesieger.iBlow, (pUnit->GetRange() == 1) ? ShotAt(*pUnit, kCity) : 0);
		if(kBesieger.iDamage <= 0)
			continue;
		const int iHealthAfter = (pUnit->GetCurrHitPoints() - iTaken) * 100 / max(1, pUnit->GetMaxHitPoints());
		const int iSea = IsShip(*pUnit) ? 1 : 0;
		const int iHere = (kBesieger.iPlace >= 0) ? 1 << kBesieger.iPlace : 0;
		kBesieger.iHealth = HealthOf(*pUnit);
		kBesieger.bCareful = iHealthAfter >= (kBesieger.bKing ? GC.getBARBARIAN_KING_RETREAT_PERCENT() : MIN_HEALTH);
		kBesieger.iLater = (iHere != 0) ? iHere : aiPlaces[iSea];
		kBesieger.iNow = kBesieger.iNowIfRoom = 0;
		if(kBesieger.iBlow > 0 && pUnit->canMove() && !pUnit->isOutOfAttacks() && (!kBesieger.bKing || iHealthAfter >= MIN_KING_HEALTH))
		{
			const Reach kReach(*pUnit);
			kBesieger.iNow = (iHere != 0) ? iHere : (kReach.GetPlacesBeside(kPlace) & aiPlaces[iSea]);
			kBesieger.iNowIfRoom = (iHere != 0) ? iHere : (kReach.GetPlacesBeside(kPlace, true) & aiPlaces[iSea]);
		}
		// The king only goes where the others could not kill him after his blow
		for(int iDirection = 0; kBesieger.bKing && iDirection < NUM_DIRECTION_TYPES; iDirection++)
		{
			const int iPlace = 1 << iDirection;
			if(((kBesieger.iNow | kBesieger.iNowIfRoom | kBesieger.iLater) & iPlace) == 0)
				continue;
			if(!IsDeadly(*pUnit, *plotDirection(kPlace.getX(), kPlace.getY(), (DirectionTypes)iDirection), pUnit->GetCurrHitPoints() - iTaken))
				continue;
			kBesieger.iNow &= ~iPlace;
			kBesieger.iNowIfRoom &= ~iPlace;
			kBesieger.iLater &= ~iPlace;
		}
		kBesieger.iRate = kBesieger.iCan = 0;
		kBesieger.iGoal = -1;
		aiCount[iSea]++;
		if(kBesieger.iPlace >= 0 && kBesieger.bCanLeave)
			kRoom.aiIfLeft[kBesieger.iPlace]++;
		vAll.push_back(kBesieger);
	}

	// Can they take it now? If not as they stand, then perhaps if the weaker ones beside it make room for the stronger
	const int iLeft = GetHitPointsLeft(kCity);
	for(size_t i = 0; i < vAll.size(); i++)
	{
		vAll[i].iRate = vAll[i].iBlow;
	}
	std::sort(vAll.begin(), vAll.end());
	Siege kSiege;
	Besiegers vCareful;
	for(int iReplace = 0; iReplace <= (bBegin ? 1 : 0); iReplace++)
	{
		Besiegers vNow;
		Besiegers vNowCareful;
		for(size_t i = 0; i < vAll.size(); i++)
		{
			Besieger kBesieger = vAll[i];
			kBesieger.iCan = (iReplace == 1) ? kBesieger.iNowIfRoom : kBesieger.iNow;
			if(kBesieger.iCan != 0)
				vNow.push_back(kBesieger);
			if(kBesieger.iCan != 0 && kBesieger.bCareful)
				vNowCareful.push_back(kBesieger);
		}
		vNowCareful = Choose(vNowCareful, kRoom, iReplace == 1);
		if(SumBlows(vNowCareful) * 100 > SumBlows(vCareful) * ((HasKing(vNowCareful) && !HasKing(vCareful)) ? 100 : ASSAULT_SURPLUS))
			vCareful = vNowCareful;
		vNow = Choose(vNow, kRoom, iReplace == 1);
		if(SumBlows(vNow) * 100 < iLeft * ASSAULT_SURPLUS)
			continue;
		// No more of them than it takes
		while(vNow.size() > 1 && (SumBlows(vNow) - vNow.back().iBlow) * 100 >= iLeft * ASSAULT_SURPLUS)
		{
			vNow.pop_back();
		}
		kSiege.eAssault = ASSAULT_ALL;
		GivePlaces(kSiege, kPlace, vAll, vNow, kRoom);
		return kSiege;
	}

	// Can they take it within three turns, if those strike who survive it? There may also be no room for more
	Besiegers vSoon;
	for(size_t i = 0; i < vAll.size(); i++)
	{
		vAll[i].iCan = vAll[i].iLater;
		if(vAll[i].bCareful && vAll[i].iBlow > 0)
			vSoon.push_back(vAll[i]);
	}
	const int iNow = SumBlows(vCareful);
	const int iHeal = kCity.GetHealingPerTurn();
	if(iNow > iHeal && (3 * iNow - iHeal - kCity.GetHealingPerTurn(1) >= iLeft || iNow * 100 >= SumBlows(Choose(vSoon, kRoom, true)) * 90))
	{
		kSiege.eAssault = ASSAULT_CAREFUL;
		GivePlaces(kSiege, kPlace, vAll, vCareful, kRoom);
		return kSiege;
	}

	// Otherwise they get ready for that. The king waits behind them, and the healthy relieve the wounded
	Besiegers vReady;
	for(size_t i = 0; i < vAll.size(); i++)
	{
		vAll[i].iRate = vAll[i].iDamage * vAll[i].iHealth * ((vAll[i].iPlace >= 0) ? 3 : 2);
		if(!vAll[i].bKing)
			vReady.push_back(vAll[i]);
	}
	std::sort(vAll.begin(), vAll.end());
	vReady = Choose(vReady, kRoom, true);
	GivePlaces(kSiege, kPlace, vAll, vReady, kRoom);
	for(int iSea = 0; iSea <= 1; iSea++)
	{
		int iReady = 0;
		for(size_t i = 0; i < vReady.size(); i++)
		{
			iReady += ((aiPlaces[iSea] & (1 << vReady[i].iGoal)) != 0) ? 1 : 0;
		}
		kSiege.bBlocked = kSiege.bBlocked || (aiBlocked[iSea] > 0 && aiCount[iSea] > iReady);
	}
	return kSiege;
}

//	--------------------------------------------------------------------------------
/// Where the wounded of a campaign wait. The king heals those who are beside him, but not while he is at the front himself
static const CvPlot* GetRestPlot(const Tribe& kTribe, const CvUnit& kUnit, const CvPlot& kCity)
{
	const CvUnit* pKing = FindUnit(kTribe.iUnitID);
	if(pKing != NULL && IsShip(*pKing) == IsShip(kUnit) && !pKing->isEmbarked() && DistanceTo(*pKing, kCity) >= GC.getBARBARIAN_TRIBE_MEETING_DISTANCE() - 1)
		return pKing->plot();
	return GetMeetingPlot(kTribe.kCampaign, kUnit);
}

//	--------------------------------------------------------------------------------
/// Is another plot as good for a unit as its own? It is if this brings the unit closer to where it wants to go, or if it is there already
static bool WouldGo(const CvUnit& kUnit, const CvPlot& kPlot)
{
	const Tribe* pTribe = CvBarbarianTribes::FindTribe(kUnit);
	if(pTribe == NULL || pTribe->iUnitID == kUnit.GetID())
		return false;
	const Campaign& kCampaign = pTribe->kCampaign;
	const CvCity* pCity = kCampaign.HasUnit(kUnit.GetID()) ? GetTarget(*pTribe) : NULL;
	const CvPlot* pGoal = NULL;
	int iThere = 3;													// it does not matter where exactly
	if(pCity == NULL)
	{
		int iDistance = 0;
		const CvCity* pBase = FindBase(*pTribe, *kUnit.plot(), &iDistance);
		pGoal = (pBase != NULL) ? pBase->plot() : NULL;
		if(iDistance <= 1 && kUnit.getDamage() > 0)
			iThere = 1;												// it heals there
	}
	else
	{
		const CvPlot& kCity = *pCity->plot();
		const bool bAttack = kCampaign.ePhase == CvBarbarianTribes::PHASE_ATTACK;
		const bool bSiege = bAttack && kCampaign.eStrategy == CvBarbarianTribes::STRATEGY_INVADE;
		if(IsResting(*pTribe, kUnit, kCity) || (bSiege && HealthOf(kUnit) < GC.getBARBARIAN_TRIBE_RETURN_PERCENT() && DistanceTo(kUnit, kCity) > 1))
		{
			pGoal = GetRestPlot(*pTribe, kUnit, kCity);
			iThere = 2;												// it heals beside the king, but others have to pass
		}
		else
		{
			pGoal = bAttack ? &kCity : GetMeetingPlot(kCampaign, kUnit);
			iThere = bSiege ? 0 : 3;
		}
	}
	if(pGoal == NULL)
		return false;
	if(GetDistance(kPlot, *pGoal) <= iThere && IsAshore(kUnit, kPlot, *pGoal))
		return true;
	const std::vector<int>& viCosts = GetWay(kUnit, *pGoal);
	const int iCost = viCosts[kPlot.GetPlotIndex()];
	const int iCostHere = viCosts[kUnit.plot()->GetPlotIndex()];
	return iCost >= 0 && (iCostHere < 0 || iCost < iCostHere);
}

//	--------------------------------------------------------------------------------
/// The way is full, so a unit changes places with one of the next plot that wants to go the other way, or does not mind. Rates as in GoToBest
template<class Rate> static bool ChangePlaces(CvUnit* pUnit, const Rate& kRate)
{
	const CvPlot& kHere = *pUnit->plot();
	CvUnit* pBest = NULL;
	int iBestRate = kRate(kHere);
	if(iBestRate <= 1)
		return false;												// it is where it wants to be, more or less
	for(int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
	{
		const CvPlot* pPlot = plotDirection(kHere.getX(), kHere.getY(), (DirectionTypes)iDirection);
		if(pPlot == NULL || pPlot->isCity() || pPlot->isMountain() || HasRoom(*pPlot, *pUnit) || kRate(*pPlot) >= iBestRate || !pUnit->canMoveInto(*pPlot, CvUnit::MOVEFLAG_PRETEND_CORRECT_EMBARK_STATE))
			continue;
		for(int i = 0; i < pPlot->getNumUnits(); i++)
		{
			CvUnit* pOther = pPlot->getUnitByIndex(i);
			if(pOther == NULL || !pOther->isBarbarian() || pOther->isDelayedDeath() || !pOther->canMove() || !pOther->AreUnitsOfSameType(*pUnit)
			    || !pOther->canMoveInto(kHere, CvUnit::MOVEFLAG_PRETEND_CORRECT_EMBARK_STATE) || !WouldGo(*pOther, kHere))
				continue;
			pBest = pOther;
			iBestRate = kRate(*pPlot);
			break;
		}
	}
	if(pBest == NULL)
		return false;
	const CvPlot& kThere = *pBest->plot();
	pUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), kThere.getX(), kThere.getY(), GetRouteFlags(*pUnit, kThere) | MOVE_IGNORE_STACKING);
	return pUnit->atPlot(kThere) && GoTo(pBest, kHere);
}

//	--------------------------------------------------------------------------------
/// Like GoToBest, but if there is no better place with room for one more, somebody else may leave his
template<class Rate> static bool GoOrChange(CvUnit* pUnit, const Reach& kReach, const Rate& kRate)
{
	return GoToBest(pUnit, kReach, kRate) || (pUnit->canMove() && !pUnit->isInCombat() && ChangePlaces(pUnit, kRate));
}

//	--------------------------------------------------------------------------------
/// The same for a king, who avoids places where his enemies could kill him in their next turn
template<class Rate> static bool GoOrChangeSafely(CvUnit* pKing, const Reach& kReach, const Rate& kRate)
{
	const auto kDanger = [&](const CvPlot& kPlot) -> int { return IsDeadly(*pKing, kPlot, pKing->GetCurrHitPoints()) ? COST_DEADLY : 0; };
	if(GoToBest(pKing, kReach, kRate, kDanger))
		return true;
	return pKing->canMove() && !pKing->isInCombat() && ChangePlaces(pKing, [&](const CvPlot& kPlot) -> int
	{
		const int iRate = kRate(kPlot);
		return (iRate == MAX_INT) ? MAX_INT : iRate + kDanger(kPlot);
	});
}

//	--------------------------------------------------------------------------------
/// The king follows a way, but only where his troops are, and the less he can take the further he keeps away from his enemies. He avoids
/// places where they could kill him in their next turn, and rests where no city can hit him. In a siege that is all he fears, because
/// he can only storm the city with the others from close by
static bool StepKing(const Tribe& kTribe, CvUnit* pKing, const Reach& kReach, const CvPlot& kGoal, const CvPlot& kCity, int iMinDistance, bool bResting, bool bSiege = false)
{
	const Campaign& kCampaign = kTribe.kCampaign;
	const std::vector<int>& viCosts = GetWay(*pKing, kGoal);
	const CvUnit* pMiddle = FindMiddle(kCampaign.viUnits, IsShip(*pKing));
	const int iRiskCost = bSiege ? 0 : COST_FLAT * (bResting ? 10 : 2);
	return GoOrChangeSafely(pKing, kReach, [&](const CvPlot& kPlot) -> int
	{
		const int iCost = viCosts[kPlot.GetPlotIndex()];
		if(iCost < 0)
			return MAX_INT;
		int iRate = iCost + iRiskCost * GetRisk(*pKing, kPlot) + 100 * max(0, iMinDistance - GetDistance(kPlot, kCity)) + ((bResting && IsUnderFire(kPlot)) ? 500 : 0);
		if(pMiddle != NULL && !HasCompany(kCampaign, kPlot))
			iRate += 1000 + 100 * DistanceTo(*pMiddle, kPlot);
		if(!IsAshore(*pKing, kPlot, kGoal))
			iRate += COST_NOT_ASHORE;
		return iRate;
	});
}

//	--------------------------------------------------------------------------------
/// The badly wounded leave the front, the king as well, and wait behind it for better times. In a siege all of the wounded do who have no
/// place beside the city, because others have to pass them, and somebody may have to make room for a stronger one
static bool StepBack(const Tribe& kTribe, CvUnit* pUnit, const CvPlot& kCity, const Siege* pSiege)
{
	const CvPlot* pMeeting = GetMeetingPlot(kTribe.kCampaign, *pUnit);
	if(pMeeting == NULL)
		return false;
	const int iMinDistance = GC.getBARBARIAN_TRIBE_MEETING_DISTANCE() - 1;
	const bool bWounded = pSiege != NULL && pUnit->GetID() != kTribe.iUnitID && !pSiege->IsStormer(*pUnit) && HealthOf(*pUnit) < GC.getBARBARIAN_TRIBE_RETURN_PERCENT();
	if(!bWounded && !IsResting(kTribe, *pUnit, kCity))
	{
		if(pSiege == NULL || !pSiege->IsLeaver(*pUnit) || DistanceTo(*pUnit, kCity) > 1)
			return false;
		const std::vector<int>& viCosts = GetWay(*pUnit, kCity);
		return GoToBest(pUnit, Reach(*pUnit, MustCross(*pUnit, kCity)), [&](const CvPlot& kPlot) -> int
		{
			const int iCost = viCosts[kPlot.GetPlotIndex()];
			return (iCost < 0) ? MAX_INT : iCost + ((GetDistance(kPlot, kCity) <= 1) ? 1000 : 0);
		});
	}
	if(Plunder(pUnit, kTribe.kCampaign.eEnemy))
		return true;
	const Reach kReach(*pUnit, MustCross(*pUnit, *pMeeting));
	if(pUnit->GetID() == kTribe.iUnitID)
		return StepKing(kTribe, pUnit, kReach, *pMeeting, kCity, iMinDistance, true);

	const CvPlot& kGoal = *GetRestPlot(kTribe, *pUnit, kCity);
	const std::vector<int>& viCosts = GetWay(*pUnit, kGoal);
	return GoOrChange(pUnit, kReach, [&](const CvPlot& kPlot) -> int
	{
		const int iCost = viCosts[kPlot.GetPlotIndex()];
		if(iCost < 0)
			return MAX_INT;
		const int iTooClose = 100 * max(0, iMinDistance - GetDistance(kPlot, kCity)) + (IsUnderFire(kPlot) ? 500 : 0);
		return iTooClose + ((GetDistance(kPlot, kGoal) <= 1 && IsAshore(*pUnit, kPlot, kGoal)) ? 0 : iCost);
	});
}

//	--------------------------------------------------------------------------------
/// Those who shoot go first: at enemies who stand where the others want to attack from, and then at the city. With bFromHere they do not
/// move for it
static bool StepShoot(const Tribe& kTribe, CvUnit* pUnit, CvCity& kCity, const Siege& kSiege, bool bFromHere = false)
{
	const CvPlot& kPlot = *kCity.plot();
	if(!pUnit->IsCanAttackRanged() || pUnit->isOutOfAttacks() || IsResting(kTribe, *pUnit, kPlot))
		return false;

	// Whoever can also strike a blow takes the city with it as soon as that is possible
	int iTaken = 0;
	const int iLeft = GetHitPointsLeft(kCity);
	const int iBlow = BlowOn(*pUnit, kCity, &iTaken);
	if(iBlow >= iLeft && iTaken < pUnit->GetCurrHitPoints() && StormCity(pUnit, kCity))
		return true;
	if(iBlow > 0 && kSiege.eAssault == ASSAULT_ALL && kSiege.IsStormer(*pUnit))
		return false;

	if(pUnit->canEverRangeStrikeAt(kPlot.getX(), kPlot.getY()) && pUnit->canSetUpForRangedAttack(NULL))
		pUnit->setSetUpForRangedAttack(true);
	const Reach kReach(*pUnit, MustCross(*pUnit, kPlot));
	if(kSiege.bBlocked && Strike(pUnit, kReach, kPlot, 1, false))
		return true;
	if(iLeft > 1 && pUnit->canRangeStrikeAt(kPlot.getX(), kPlot.getY()))
	{
		pUnit->PushMission(CvTypes::getMISSION_RANGE_ATTACK(), kPlot.getX(), kPlot.getY());
		return true;
	}
	if(bFromHere || pUnit->canEverRangeStrikeAt(kPlot.getX(), kPlot.getY()))
		return false;

	// He needs a clear shot, but cannot tell before he sees the city
	const CvPlot* pPlace = kSiege.GetPlace(*pUnit);
	if(pPlace != NULL && DistanceTo(*pUnit, kPlot) > 1 && GoTo(pUnit, *pPlace))
		return true;
	const int iRange = pUnit->GetRange();
	const int iMinDistance = kSiege.IsStormer(*pUnit) ? 1 : max(2, iRange);
	const bool bVisible = kPlot.isVisible(BARBARIAN_TEAM);
	const std::vector<int>& viCosts = GetWay(*pUnit, kPlot);
	return GoToBest(pUnit, kReach, [&](const CvPlot& kPlace) -> int
	{
		const int iCost = viCosts[kPlace.GetPlotIndex()];
		const int iDistance = GetDistance(kPlace, kPlot);
		if(iCost < 0)
			return MAX_INT;
		const int iRate = (iDistance < iMinDistance) ? 1000 : 0;
		if(iDistance <= iRange && (!bVisible || pUnit->canEverRangeStrikeAt(kPlot.getX(), kPlot.getY(), &kPlace)))
			return iRate + (kReach.HasMovesLeft(kPlace) ? 0 : 100) - iDistance;
		return iRate + 200 + iCost;
	});
}

//	--------------------------------------------------------------------------------
/// Storm the city according to the plan. Whoever can take it with one blow does so in any case
static bool StepStorm(const Tribe& kTribe, CvUnit* pUnit, const CvCity& kCity, const Siege& kSiege)
{
	if(pUnit->isOutOfAttacks() || IsResting(kTribe, *pUnit, *kCity.plot()))
		return false;
	int iTaken = 0;
	const bool bKing = pUnit->GetID() == kTribe.iUnitID;
	const int iBlow = BlowOn(*pUnit, kCity, &iTaken);
	const int iHealth = (pUnit->GetCurrHitPoints() - iTaken) * 100 / max(1, pUnit->GetMaxHitPoints());
	const bool bTakes = iBlow >= GetHitPointsLeft(kCity) && iHealth > 0;
	// If it should have fallen and still stands after those who were meant to take it, the others try their luck as well
	if(iBlow <= 0 || (!bTakes && (kSiege.eAssault == ASSAULT_WAIT || (kSiege.eAssault == ASSAULT_CAREFUL && !kSiege.IsStormer(*pUnit)))))
		return false;
	int iMinHealth = bKing ? GC.getBARBARIAN_KING_RETREAT_PERCENT() : MIN_HEALTH;
	if(bTakes || kSiege.eAssault == ASSAULT_ALL)
		iMinHealth = bKing ? MIN_KING_HEALTH : -1000;
	if(iHealth < iMinHealth)
		return false;
	// He strikes from his own place, so that the others find theirs free
	const CvPlot* pPlace = kSiege.GetPlace(*pUnit);
	if(bKing && !bTakes && (pPlace == NULL || IsDeadly(*pUnit, *pPlace, pUnit->GetCurrHitPoints() - iTaken)))
		return false;
	if(pPlace != NULL && DistanceTo(*pUnit, *kCity.plot()) > 1 && Reach(*pUnit).HasMovesLeft(*pPlace) && GoTo(pUnit, *pPlace))
		return true;
	return StormCity(pUnit, kCity);
}

//	--------------------------------------------------------------------------------
/// Take one of the free places beside a city, or go around the others in order to get to one
static bool StepBeside(CvUnit* pUnit, const Reach& kReach, const CvPlot& kCity)
{
	std::vector<int> viPlaces;
	for(int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
	{
		const CvPlot* pPlot = plotDirection(kCity.getX(), kCity.getY(), (DirectionTypes)iDirection);
		if(pPlot != NULL && pPlot->isWater() == IsShip(*pUnit) && !pPlot->isVisibleEnemyUnit(BARBARIAN_PLAYER) && HasRoom(*pPlot, *pUnit))
			viPlaces.push_back(pPlot->GetPlotIndex());
	}
	std::vector<int> viCosts;
	MeasureWay(viPlaces, *pUnit, MAX_COST_AROUND, viCosts, true, MustCross(*pUnit, kCity));
	return GoToBest(pUnit, kReach, [&](const CvPlot& kPlot) -> int
	{
		const int iCost = viCosts[kPlot.GetPlotIndex()];
		return (iCost >= 0) ? iCost : MAX_INT;
	});
}

//	--------------------------------------------------------------------------------
/// Where those go who can still fight: to the meeting place, or in a siege as close to the city as there is room, so that they can attack in
/// the next turn
static bool StepOn(const Tribe& kTribe, CvUnit* pUnit, const Reach& kReach, const CvCity& kTarget, const Siege* pSiege)
{
	const Campaign& kCampaign = kTribe.kCampaign;
	const bool bAttack = kCampaign.ePhase == CvBarbarianTribes::PHASE_ATTACK;
	const CvPlot& kCity = *kTarget.plot();
	const CvPlot& kMeeting = *GetMeetingPlot(kCampaign, *pUnit);
	const CvPlot& kGoal = (pSiege != NULL) ? kCity : kMeeting;
	// An army that begins close to the city also meets there
	int iMinDistance = min(GC.getBARBARIAN_TRIBE_MEETING_DISTANCE() - 1, max(2, GetDistance(kMeeting, kCity)));
	if(pUnit->GetID() == kTribe.iUnitID)
	{
		if(pSiege != NULL)
			iMinDistance = min(iMinDistance, max(2, pUnit->baseMoves()));
		return StepKing(kTribe, pUnit, kReach, bAttack ? kCity : kMeeting, kCity, iMinDistance, false, pSiege != NULL);
	}
	// The siege comes before the loot: a blow is worth little without all the others
	if(pSiege != NULL && pSiege->IsStormer(*pUnit))
	{
		if(DistanceTo(*pUnit, kCity) <= 1)
			return false;
		if(StepBeside(pUnit, kReach, kCity))
			return true;
	}
	if(bAttack && (Plunder(pUnit, kCampaign.eEnemy) || GoToLoot(pUnit, kReach, kTarget, pSiege != NULL)))
		return true;
	if(pSiege != NULL)
		iMinDistance = max(2, pUnit->IsCanAttackRanged() ? pUnit->GetRange() : 0);

	// On the march the fast ones wait for the rest
	const std::vector<int>& viCosts = GetWay(*pUnit, kGoal);
	int iCount = 0;
	const CvUnit* pMiddle = bAttack ? NULL : FindMiddle(kCampaign.viUnits, IsShip(*pUnit), &iCount);
	const int iMiddleCost = (pMiddle != NULL && !IsUnderFire(*pUnit->plot())) ? viCosts[pMiddle->plot()->GetPlotIndex()] : 0;
	// While they wait for the others at the meeting place, the wounded gather around the king, who heals them, and the rest leave these
	// places to them
	const CvUnit* pKing = FindUnit(kTribe.iUnitID);
	const bool bKing = pSiege == NULL && pKing != NULL && IsShip(*pKing) == IsShip(*pUnit) && DistanceTo(*pKing, kGoal) <= 3;
	const bool bHurt = pUnit->getDamage() > 0;
	return GoOrChange(pUnit, kReach, [&](const CvPlot& kPlot) -> int
	{
		const int iCost = viCosts[kPlot.GetPlotIndex()];
		if(iCost < 0 || (iCost < iMiddleCost && DistanceTo(*pMiddle, kPlot) > MARCH_AHEAD + iCount / 4 && !pUnit->atPlot(kPlot)))
			return MAX_INT;
		const int iTooClose = 100 * max(0, iMinDistance - GetDistance(kPlot, kCity));
		const bool bByKing = bKing && GetDistance(kPlot, *pKing->plot()) <= 1;
		if(pSiege != NULL || (GetDistance(kPlot, kGoal) > 2 && !bByKing) || !IsAshore(*pUnit, kPlot, kGoal))
			return iTooClose + 2 + iCost;
		return iTooClose + ((bKing && bByKing != bHurt) ? 1 : 0);
	});
}

//	--------------------------------------------------------------------------------
/// Everyone who still can moves up, plunders, or strikes at enemies on the way
static bool StepFollow(const Tribe& kTribe, CvUnit* pUnit, const CvCity* pCity, const Siege* pSiege)
{
	const Campaign& kCampaign = kTribe.kCampaign;
	const bool bAttack = kCampaign.ePhase == CvBarbarianTribes::PHASE_ATTACK;
	const CvPlot* pMeeting = GetMeetingPlot(kCampaign, *pUnit);
	if(pSiege != NULL && pCity != NULL && StepStorm(kTribe, pUnit, *pCity, *pSiege))
		return true;
	// Whoever has a place beside the city takes it first (StepOn)
	const bool bToPlace = pSiege != NULL && pCity != NULL && pSiege->IsStormer(*pUnit) && DistanceTo(*pUnit, *pCity->plot()) > 1;
	if(bAttack && !bToPlace && Plunder(pUnit, kCampaign.eEnemy))
		return true;
	// On the march they only strike at what is close to their way, and rather go on than fight with somebody whom they cannot kill
	const Reach kReach(*pUnit, pCity != NULL && MustCross(*pUnit, *pCity->plot()));
	const int iReach = max(pUnit->GetRange(), pUnit->baseMoves());
	const int iRange = bAttack ? iReach : min(iReach, 2);
	const bool bStay = pCity == NULL || pMeeting == NULL || IsResting(kTribe, *pUnit, *pCity->plot());
	const bool bGoOn = !bAttack && !bStay && !IsAtMeeting(kCampaign, *pUnit);
	if(Strike(pUnit, kReach, *pUnit->plot(), iRange, true, bGoOn))
		return true;
	if(bStay)
		return false;
	return StepOn(kTribe, pUnit, kReach, *pCity, pSiege) || (bGoOn && pUnit->canMove() && !pUnit->isInCombat() && Strike(pUnit, kReach, *pUnit->plot(), iRange, true));
}

//	--------------------------------------------------------------------------------
/// Without a campaign they fight those who come close to their city. Who is still on his way there strikes at what is close to himself
static bool StrikeAtHome(CvUnit* pUnit, const Reach& kReach, const CvPlot& kHome, int iRange, bool bCatch)
{
	const bool bThere = DistanceTo(*pUnit, kHome) <= GC.getBARBARIAN_TRIBE_GUARD_RANGE();
	return Strike(pUnit, kReach, bThere ? kHome : *pUnit->plot(), bThere ? iRange : 2, bCatch);
}

//	--------------------------------------------------------------------------------
/// One of those who stay by a base
static bool StepGuard(const Tribe& kTribe, CvUnit* pUnit, const CvCity& kBase)
{
	const CvPlot& kHome = *kBase.plot();
	const Reach kReach(*pUnit, MustCross(*pUnit, kHome));
	if(StrikeAtHome(pUnit, kReach, kHome, GC.getBARBARIAN_TRIBE_GUARD_RANGE(), true))
		return true;

	// One of those on land holds the city, unless the king is there. The places next to it are for the wounded, who heal there
	const CvUnit* pKing = FindUnit(kTribe.iUnitID);
	const bool bKingsPlace = pKing != NULL && !IsShip(*pKing) && !kTribe.kCampaign.IsActive() && kBase.GetID() == CvBarbarianTribes::GetBases(kTribe)[0]->GetID();
	const bool bHolds = !IsShip(*pUnit) && !bKingsPlace && HasRoom(kHome, *pUnit);
	const bool bHurt = pUnit->getDamage() > 0 && GC.getBARBARIAN_KING_CITY_HEAL() > 0;
	const std::vector<int>& viCosts = GetWay(*pUnit, kHome);
	return GoOrChange(pUnit, kReach, [&](const CvPlot& kPlot) -> int
	{
		const int iCost = viCosts[kPlot.GetPlotIndex()];
		const int iDistance = GetDistance(kPlot, kHome);
		if(iCost < 0 || (iDistance == 0 && !bHolds))
			return MAX_INT;
		if(bHolds || iDistance > 3 || !IsAshore(*pUnit, kPlot, kHome))
			return iCost;
		return (bHurt ? iDistance == 1 : iDistance > 1) ? 0 : 1;
	});
}

//	--------------------------------------------------------------------------------
/// While a king is out, others stay in his city. One of them leaves when he returns
static void MakeRoomForKing(const CvUnit& kKing, const CvPlot& kHome)
{
	for(int iI = kHome.getNumUnits() - 1; iI >= 0 && kHome.getNumFriendlyUnitsOfType(&kKing) >= kHome.getUnitLimit(); iI--)
	{
		CvUnit* pLoopUnit = kHome.getUnitByIndex(iI);
		if(pLoopUnit == NULL || pLoopUnit->isDelayedDeath() || !pLoopUnit->canMove() || !pLoopUnit->AreUnitsOfSameType(kKing))
			continue;
		for(int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
		{
			const CvPlot* pPlot = plotDirection(kHome.getX(), kHome.getY(), (DirectionTypes)iDirection);
			if(pPlot != NULL && pPlot->isWater() == IsShip(*pLoopUnit) && pLoopUnit->canMoveInto(*pPlot, CvUnit::MOVEFLAG_DESTINATION))
			{
				pLoopUnit->PushMission(CvTypes::getMISSION_MOVE_TO(), pPlot->getX(), pPlot->getY());
				break;
			}
		}
	}
}

//	--------------------------------------------------------------------------------
/// Without a campaign the king strikes at what comes close to his city, and returns to it
static bool StepKingHome(CvUnit* pKing, const CvCity& kBase)
{
	const CvPlot& kHome = *kBase.plot();
	if(StrikeAtHome(pKing, Reach(*pKing), kHome, GC.getBARBARIAN_KING_LEASH(), false))
		return true;
	if(pKing->atPlot(kHome))
		return false;
	MakeRoomForKing(*pKing, kHome);
	const std::vector<int>& viCosts = GetWay(*pKing, kHome);
	return GoOrChangeSafely(pKing, Reach(*pKing, MustCross(*pKing, kHome)), [&](const CvPlot& kPlot) -> int
	{
		const int iCost = viCosts[kPlot.GetPlotIndex()];
		return (iCost >= 0) ? iCost : MAX_INT;
	});
}

//	--------------------------------------------------------------------------------
//	THE TURN OF A TRIBE
//	--------------------------------------------------------------------------------

// The tribes act one after the other, and each of them in these stages
enum Stage
{
	STAGE_PLANS,			// no orders yet
	STAGE_BACK,				// the badly wounded make room for others
	STAGE_RUSH,				// if blows are enough to take the city, they fall before anybody who moves up for a shot is in the way
	STAGE_SHOOT,
	STAGE_STORM,
	STAGE_FOLLOW,
	STAGE_HOME,				// those who are not on the campaign
	NUM_STAGES,
};

// How far the barbarians have come. A fight on screen interrupts them, and the next update carries on from here. The order in which they
// act is the same for all players of a game, whoever watches
struct Progress
{
	int iTurn = -1;
	std::vector<int> viKings;
	size_t iTribe = 0;
	int iStage = STAGE_PLANS;
	std::vector<int> viUnits;
	size_t iUnit = 0;
	int iStep = 0;
	bool bSiege = false;
	Siege kSiege;
};
static Progress s_kProgress;

//	--------------------------------------------------------------------------------
void CvBarbarianTribeAI::Reset()
{
	s_kProgress = Progress();
	s_kKnownWays = KnownWays();
}

//	--------------------------------------------------------------------------------
/// Who acts in this stage, and in which order
static void BeginStage(Progress& kProgress, Tribe& kTribe, int iStage)
{
	kProgress.iStage = iStage;
	kProgress.viUnits.clear();
	kProgress.iUnit = 0;
	kProgress.iStep = 0;
	kProgress.bSiege = false;
	// The city has just fallen, so those who can still move go on to the next one
	if(iStage == STAGE_FOLLOW && kTribe.kCampaign.eStrategy == CvBarbarianTribes::STRATEGY_INVADE && GetTarget(kTribe) == NULL)
	{
		RemoveFallen(kTribe.kCampaign);
		TakeNextCity(kTribe);
	}

	const Campaign& kCampaign = kTribe.kCampaign;
	CvCity* pCity = GetTarget(kTribe);
	if(iStage < STAGE_HOME && pCity != NULL && kCampaign.ePhase == CvBarbarianTribes::PHASE_ATTACK && kCampaign.eStrategy == CvBarbarianTribes::STRATEGY_INVADE)
	{
		kProgress.bSiege = true;
		kProgress.kSiege = PlanSiege(kTribe, *pCity, iStage == STAGE_BACK);
	}
	if((iStage == STAGE_RUSH || iStage == STAGE_SHOOT || iStage == STAGE_STORM) && !kProgress.bSiege)
		return;
	if(iStage == STAGE_RUSH && kProgress.kSiege.eAssault != ASSAULT_ALL)
		return;

	std::vector<std::pair<int, int> > vOrder;
	const std::vector<int> viMembers = GetMembers(kTribe);
	for(size_t i = 0; i < viMembers.size(); i++)
	{
		const CvUnit& kUnit = *FindUnit(viMembers[i]);
		const bool bKing = kUnit.GetID() == kTribe.iUnitID;
		const bool bCampaign = kCampaign.IsActive() && (bKing || kCampaign.HasUnit(kUnit.GetID()));
		if(bCampaign != (iStage < STAGE_HOME))
			continue;
		const bool bStormer = kProgress.bSiege && kProgress.kSiege.IsStormer(kUnit);
		int iOrder = 0;
		switch(iStage)
		{
		case STAGE_BACK:
			// The king first, because the others gather around him
			iOrder = bKing ? -1 : HealthOf(kUnit);
			break;
		case STAGE_RUSH:
		case STAGE_STORM:
			// The king comes last, unless he is the only one who is needed
			iOrder = (bKing ? 2 : 1) * 10000 - BlowOn(kUnit, *pCity);
			if(!bStormer)
				iOrder = (iStage == STAGE_RUSH) ? MIN_INT : iOrder + 50000;
			break;
		case STAGE_HOME:
			// The healthy make room for the wounded
			iOrder = bKing ? MAX_INT : kUnit.getDamage();
			break;
		default:
			iOrder = bKing ? MAX_INT : ((pCity != NULL) ? DistanceTo(kUnit, *pCity->plot()) : 0);
			break;
		}
		vOrder.push_back(std::make_pair(iOrder, kUnit.GetID()));
	}
	std::sort(vOrder.begin(), vOrder.end());
	for(size_t i = 0; i < vOrder.size(); i++)
	{
		kProgress.viUnits.push_back(vOrder[i].second);
	}
}

//	--------------------------------------------------------------------------------
/// The next order for a unit in this stage. False = there is none
static bool DoStep(const Progress& kProgress, const Tribe& kTribe, CvUnit* pUnit)
{
	CvCity* pCity = GetTarget(kTribe);
	const Siege* pSiege = (kProgress.bSiege && pCity != NULL) ? &kProgress.kSiege : NULL;
	switch(kProgress.iStage)
	{
	case STAGE_BACK:
		return pCity != NULL && StepBack(kTribe, pUnit, *pCity->plot(), pSiege);
	case STAGE_RUSH:
		if(pSiege == NULL)
			return false;
		return pSiege->IsStormer(*pUnit) ? StepStorm(kTribe, pUnit, *pCity, *pSiege) : StepShoot(kTribe, pUnit, *pCity, *pSiege, true);
	case STAGE_SHOOT:
		return pCity != NULL && StepShoot(kTribe, pUnit, *pCity, kProgress.kSiege);
	case STAGE_STORM:
		return pCity != NULL && StepStorm(kTribe, pUnit, *pCity, kProgress.kSiege);
	case STAGE_FOLLOW:
		return kTribe.kCampaign.IsActive() && StepFollow(kTribe, pUnit, pCity, pSiege);
	case STAGE_HOME:
		{
			const bool bKing = pUnit->GetID() == kTribe.iUnitID;
			const std::vector<CvCity*> vpBases = CvBarbarianTribes::GetBases(kTribe);
			if(vpBases.empty())
				return false;
			return bKing ? StepKingHome(pUnit, *vpBases[0]) : StepGuard(kTribe, pUnit, *FindBase(kTribe, *pUnit->plot()));
		}
	default:
		return false;
	}
}

//	--------------------------------------------------------------------------------
/// All orders for the next unit. False = a fight is on screen
static bool DoOrders(Progress& kProgress, int iKing)
{
	const int iUnitID = kProgress.viUnits[kProgress.iUnit];
	while(true)
	{
		Tribe* pTribe = CvBarbarianTribes::FindTribe(iKing);
		if(pTribe == NULL)
			return true;
		CvBarbarianTribes::DoCaptured(iKing);
		pTribe = CvBarbarianTribes::FindTribe(iKing);
		if(pTribe == NULL)
			return true;
		CvUnit* pUnit = FindUnit(iUnitID);
		if(pUnit == NULL || pUnit->TurnProcessed() || !pUnit->canMove() || kProgress.iStep >= 8)
			return true;
		kProgress.iStep++;
		if(!DoStep(kProgress, *pTribe, pUnit))
			return true;
		pUnit = GET_PLAYER(BARBARIAN_PLAYER).getUnit(iUnitID);
		if(pUnit != NULL && pUnit->isInCombat())
			return false;
	}
}

//	--------------------------------------------------------------------------------
/// Those who have not moved dig in, and nobody acts again in this turn
static void EndTurn()
{
	int iLoop = 0;
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	for(CvUnit* pUnit = kBarbarians.firstUnit(&iLoop); pUnit != NULL; pUnit = kBarbarians.nextUnit(&iLoop))
	{
		if(pUnit->TurnProcessed() || pUnit->isDelayedDeath() || !CvBarbarianTribes::IsCommanded(pUnit))
			continue;
		if(!pUnit->hasMoved() && pUnit->canFortify(pUnit->plot()))
		{
			pUnit->PushMission(CvTypes::getMISSION_FORTIFY());
			pUnit->SetFortifiedThisTurn(true);
		}
		pUnit->finishMoves();
		pUnit->SetTurnProcessed(true);
	}
}

//	--------------------------------------------------------------------------------
/// A tribe whose king can still give orders, or NULL
static Tribe* FindLedTribe(int iKing)
{
	Tribe* pTribe = CvBarbarianTribes::FindTribe(iKing);
	return (pTribe != NULL && FindUnit(pTribe->iUnitID) != NULL && !CvBarbarianTribes::GetBases(*pTribe).empty()) ? pTribe : NULL;
}

//	--------------------------------------------------------------------------------
/// All tribes make their plans and act. While a fight is on screen this returns early, and has to be called again
void CvBarbarianTribeAI::DoTurn()
{
	const std::vector<Tribe>& vTribes = CvBarbarianTribes::GetTribes();
	if(vTribes.empty())
		return;

	Progress& kProgress = s_kProgress;
	if(kProgress.iTurn != GC.getGame().getGameTurn())
	{
		kProgress = Progress();
		kProgress.iTurn = GC.getGame().getGameTurn();
		for(size_t i = 0; i < vTribes.size(); i++)
		{
			kProgress.viKings.push_back(vTribes[i].iKing);
		}
	}
	for(; kProgress.iTribe < kProgress.viKings.size(); kProgress.iTribe++, kProgress.iStage = STAGE_PLANS)
	{
		const int iKing = kProgress.viKings[kProgress.iTribe];
		while(Tribe* pTribe = FindLedTribe(iKing))
		{
			if(kProgress.iStage == STAGE_PLANS)
			{
				s_kKnownWays = KnownWays();
				CvBarbarianTribes::DoCaptured(iKing);
				pTribe = FindLedTribe(iKing);
				if(pTribe == NULL)
					break;
				MakePlans(*pTribe);
			}
			for(; kProgress.iStage > STAGE_PLANS && kProgress.iUnit < kProgress.viUnits.size(); kProgress.iUnit++, kProgress.iStep = 0)
			{
				if(!DoOrders(kProgress, iKing))
					return;
			}
			pTribe = FindLedTribe(iKing);
			if(pTribe == NULL || kProgress.iStage + 1 >= NUM_STAGES)
				break;
			BeginStage(kProgress, *pTribe, kProgress.iStage + 1);
		}
	}
	EndTurn();
}
