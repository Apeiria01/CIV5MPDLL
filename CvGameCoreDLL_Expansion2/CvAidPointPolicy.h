#pragma once

// Decisions of the aid-point spending AI (CvDiplomacyAI::DoCityStateAidPointAI) that need no game
// state. Everything here is a pure integer function: no RNG, no floats, nothing saved. That keeps the
// result identical on every client and lets sp64/server/tests/aid_points test it off line.

// Quest rerolls are bought from the pools of this many top city-states
const int AID_POINT_REROLL_RANKS = 3;

// Value of a routine denouncement, on the scale of the AID_POINT_SCORE_* constants (a quest reroll
// is about 700): 10 for each percent of an ally threshold that the target loses, plus the alliances.
const int AID_POINT_DENOUNCE_BROKEN_ALLIANCE = 150;
const int AID_POINT_DENOUNCE_TAKEOVER = 100;
const int AID_POINT_DENOUNCE_MAX_BENEFIT = 600;

// What a pool saves up for
enum AidPointGoal
{
	AID_POINT_GOAL_NONE,
	AID_POINT_GOAL_EMERGENCY_PROPOSAL,
	AID_POINT_GOAL_PERMANENT_VOTE
};

// One city-state pool as the savings plan sees it
struct AidPointPoolState
{
	bool bAvailable; // Alive, met and not at war with us
	bool bAided;     // Gains a point every turn
	bool bHasVote;   // Our permanent vote is already bought here
	int iRerollRank; // 1 to AID_POINT_REROLL_RANKS if quest rerolls use this pool, otherwise 0
	int iPoints;     // Balance without the annexation reserve
};

// What one bought denouncement would do to its target
struct AidPointDenounceImpact
{
	int iInfluencePermille; // Lasting influence loss in 1/1000 of the ally threshold, over all city-states
	int iBrokenAlliances;
	int iTakeovers;         // Broken alliances that would become ours
	int iRecent;            // City-states that denounced the target within the cooldown, whoever paid
	int iTurnsSinceLast;    // Turns since the last of them
};

/// Fullest pool that can save iCost points for eGoal, or -1. Ties go to the lowest index. Only pools
/// of rank iRerollRank count: 0 for all pools that quest rerolls do not use.
inline int PickAidPointSavingsPool(const AidPointPoolState* pPools, const AidPointGoal* pGoals, int iNumPools,
	AidPointGoal eGoal, int iCost, int iRerollRank)
{
	int iBest = -1;
	for (int i = 0; i < iNumPools; i++)
	{
		const AidPointPoolState& kPool = pPools[i];
		if (!kPool.bAvailable || pGoals[i] != AID_POINT_GOAL_NONE || kPool.iRerollRank != iRerollRank)
			continue;
		if (eGoal == AID_POINT_GOAL_PERMANENT_VOTE && kPool.bHasVote)
			continue;
		if (!kPool.bAided && kPool.iPoints < iCost)
			continue;
		if (iBest < 0 || kPool.iPoints > pPools[iBest].iPoints)
			iBest = i;
	}
	return iBest;
}

/// Decide which pools keep the price of a World Congress purchase. A cost of 0 means no such goal.
///
/// The price stays reserved all the time, not only shortly before a session: sessions are 8 to 16 turns
/// apart and a pool gains one point a turn, so it has to save across several of them. Pools that feed
/// quest rerolls stay free, except the last of them when the AI aids no other city-state.
inline void PlanAidPointSavings(const AidPointPoolState* pPools, int iNumPools, int iEmergencyCost, int iVoteCost, AidPointGoal* pGoals)
{
	bool bOtherPoolAided = false;
	int iVotePools = 0;
	for (int i = 0; i < iNumPools; i++)
	{
		const AidPointPoolState& kPool = pPools[i];
		pGoals[i] = AID_POINT_GOAL_NONE;
		if (!kPool.bAvailable || kPool.iRerollRank != 0)
			continue;
		if (kPool.bAided)
			bOtherPoolAided = true;
		if (iVoteCost > 0 && !kPool.bHasVote && (kPool.bAided || kPool.iPoints >= iVoteCost))
			iVotePools++;
	}

	// Permanent votes: all pools that can still buy one except two, but at least one. The two are for the
	// emergency proposal, unless a pool that has its vote already saves for it, and for denouncements.
	bool bVoteSaving = false;
	for (int iLeft = (iVotePools <= 3) ? (iVotePools > 0) : iVotePools - 2; iLeft > 0; iLeft--)
	{
		const int iPool = PickAidPointSavingsPool(pPools, pGoals, iNumPools, AID_POINT_GOAL_PERMANENT_VOTE, iVoteCost, 0);
		if (iPool < 0)
			break;
		pGoals[iPool] = AID_POINT_GOAL_PERMANENT_VOTE;
		bVoteSaving = true;
	}

	// Emergency proposal: one more pool
	bool bEmergencySaving = false;
	if (iEmergencyCost > 0)
	{
		const int iPool = PickAidPointSavingsPool(pPools, pGoals, iNumPools, AID_POINT_GOAL_EMERGENCY_PROPOSAL, iEmergencyCost, 0);
		if (iPool >= 0)
		{
			pGoals[iPool] = AID_POINT_GOAL_EMERGENCY_PROPOSAL;
			bEmergencySaving = true;
		}
	}

	if (bVoteSaving || bOtherPoolAided)
		return;

	int iLast = -1;
	if (iVoteCost > 0)
		iLast = PickAidPointSavingsPool(pPools, pGoals, iNumPools, AID_POINT_GOAL_PERMANENT_VOTE, iVoteCost, AID_POINT_REROLL_RANKS);
	if (iLast >= 0)
	{
		pGoals[iLast] = AID_POINT_GOAL_PERMANENT_VOTE;
		return;
	}
	if (iEmergencyCost > 0 && !bEmergencySaving)
		iLast = PickAidPointSavingsPool(pPools, pGoals, iNumPools, AID_POINT_GOAL_EMERGENCY_PROPOSAL, iEmergencyCost, AID_POINT_REROLL_RANKS);
	if (iLast >= 0)
		pGoals[iLast] = AID_POINT_GOAL_EMERGENCY_PROPOSAL;
}

/// May this AI claim the emergency proposal now? There is one per session for everybody and the players
/// move in id order, so without a rotation the lowest id would always get it. The first turn of the
/// claim window is left to the humans, who move after the AI in simultaneous turns.
inline bool IsAidPointEmergencyTurn(int iTurnsUntilSession, int iPlayer, int iRotation, int iNumPlayers)
{
	if (iTurnsUntilSession == 2)
		return iPlayer >= ((iNumPlayers > 0) ? iRotation % iNumPlayers : 0);
	return iTurnsUntilSession == 1;
}

/// Benefit of a routine denouncement. It shrinks with every city-state that denounced the target within
/// the cooldown and ends at iTargetLimit. The AIs together also spread them evenly over the cooldown, so
/// that a player neither loses many alliances in a single turn nor is ground down by several rich rivals.
inline int GetAidPointDenounceBenefit(const AidPointDenounceImpact& kImpact, int iTargetLimit, int iCooldown)
{
	if (iTargetLimit <= 0 || kImpact.iRecent >= iTargetLimit)
		return 0;
	if (kImpact.iRecent > 0 && kImpact.iTurnsSinceLast * iTargetLimit < iCooldown)
		return 0;

	int iBenefit = kImpact.iInfluencePermille
		+ kImpact.iBrokenAlliances * AID_POINT_DENOUNCE_BROKEN_ALLIANCE
		+ kImpact.iTakeovers * AID_POINT_DENOUNCE_TAKEOVER;
	if (iBenefit > AID_POINT_DENOUNCE_MAX_BENEFIT)
		iBenefit = AID_POINT_DENOUNCE_MAX_BENEFIT;
	return iBenefit * (iTargetLimit - kImpact.iRecent) / iTargetLimit;
}
