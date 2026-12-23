// Off-line test of CvAidPointPolicy.h. Needs no game and no DLL, any C++ compiler will do:
//   clang++ -std=c++98 -Wall -Wextra -Werror -I CvGameCoreDLL_Expansion2 sp64/server/tests/aid_points/test_aid_point_policy.cpp -o t && ./t
#include <stdio.h>
#include "CvAidPointPolicy.h"

static int s_iFailed = 0;
static void Check(int iGot, int iWant, const char* szWhat)
{
	if (iGot != iWant)
	{
		printf("FAILED %s: got %d, want %d\n", szWhat, iGot, iWant);
		s_iFailed++;
	}
}

static AidPointPoolState Pool(int iPoints, bool bAided = true, int iRerollRank = 0, bool bHasVote = false, bool bAvailable = true)
{
	AidPointPoolState kPool;
	kPool.bAvailable = bAvailable;
	kPool.bAided = bAided;
	kPool.bHasVote = bHasVote;
	kPool.iRerollRank = iRerollRank;
	kPool.iPoints = iPoints;
	return kPool;
}

// The plan as text, one letter per pool: . free, E emergency proposal, V permanent vote
static void CheckPlan(const AidPointPoolState* pPools, int iNumPools, int iVoteCost, const char* szWant, const char* szWhat, int iEmergencyCost = 40)
{
	AidPointGoal aeGoals[8];
	char szGot[9];
	PlanAidPointSavings(pPools, iNumPools, iEmergencyCost, iVoteCost, aeGoals);
	bool bSame = true;
	for (int i = 0; i < iNumPools; i++)
	{
		szGot[i] = ".EV"[aeGoals[i]];
		bSame = bSame && szGot[i] == szWant[i];
	}
	szGot[iNumPools] = 0;
	if (!bSame)
	{
		printf("FAILED %s: got %s, want %s\n", szWhat, szGot, szWant);
		s_iFailed++;
	}
}

static void TestSavings()
{
	const AidPointPoolState akWide[7] = { Pool(90, true, 1), Pool(80, true, 2), Pool(70, true, 3), Pool(5), Pool(12), Pool(9), Pool(12) };
	CheckPlan(akWide, 7, 0, "....E..", "one emergency pool outside the reroll pools, lowest index on a tie");
	CheckPlan(akWide, 7, 60, "....VEV", "votes take all pools but two, the emergency proposal the next one");
	CheckPlan(akWide, 7, 0, ".......", "no price, no goal", 0);

	const AidPointPoolState akThreeWide[3] = { Pool(5), Pool(12), Pool(9) };
	CheckPlan(akThreeWide, 3, 60, ".VE", "one free pool out of three");
	const AidPointPoolState akSixWide[6] = { Pool(5), Pool(12), Pool(9), Pool(8), Pool(11), Pool(10) };
	CheckPlan(akSixWide, 6, 60, ".VVEVV", "one free pool out of six");

	const AidPointPoolState akOne[4] = { Pool(90, true, 1), Pool(80, true, 2), Pool(70, true, 3), Pool(5) };
	CheckPlan(akOne, 4, 60, "...V", "a single pool saves for the vote");
	const AidPointPoolState akBought[4] = { Pool(90, true, 1), Pool(80, true, 2), Pool(70, true, 3), Pool(5, true, 0, true) };
	CheckPlan(akBought, 4, 60, "...E", "and for the proposal once the vote is bought");

	const AidPointPoolState akThree[4] = { Pool(9, true, 1), Pool(8, true, 2), Pool(7, true, 3), Pool(5, false) };
	CheckPlan(akThree, 4, 0, "..E.", "only the last reroll pool when nothing else is aided");
	CheckPlan(akThree, 4, 60, "..V.", "one goal at most there");
	const AidPointPoolState akThreeBought[3] = { Pool(9, true, 1), Pool(8, true, 2), Pool(7, true, 3, true) };
	CheckPlan(akThreeBought, 3, 60, "..E", "the vote is bought there");
	const AidPointPoolState akTwo[2] = { Pool(9, true, 1), Pool(8, true, 2) };
	CheckPlan(akTwo, 2, 60, "..", "the first two reroll pools always stay free");

	const AidPointPoolState akThreeIdle[4] = { Pool(9, true, 1), Pool(8, true, 2), Pool(7, true, 3), Pool(45, false) };
	CheckPlan(akThreeIdle, 4, 60, "..VE", "an idle pool with the price of a proposal does not stop saving for the vote");
	CheckPlan(akThreeIdle, 4, 0, "...E", "nor does it add a second proposal");

	const AidPointPoolState akIdle[3] = { Pool(39, false), Pool(40, false), Pool(99, true, 0, false, false) };
	CheckPlan(akIdle, 3, 0, ".E.", "without income only a pool that has the price, never one at war");
	const AidPointPoolState akEmpty[1] = { Pool(0, false, 0, false, false) };
	CheckPlan(akEmpty, 1, 60, ".", "no city-states");
}

// The complaint this fixes: pools that pay 20 points whenever they can never hold 40. The plan is made
// anew every turn, so one pool must keep the price even if the goal moves between pools.
static void TestPriceBecomesReady()
{
	for (int iCost = 0; iCost <= 40; iCost += 40)
	{
		AidPointPoolState akPools[2] = { Pool(0), Pool(3) };
		for (int iTurn = 0; iTurn < 100; iTurn++)
		{
			AidPointGoal aeGoals[2];
			PlanAidPointSavings(akPools, 2, iCost, 0, aeGoals);
			for (int i = 0; i < 2; i++)
			{
				if (akPools[i].iPoints >= 20 + (aeGoals[i] != AID_POINT_GOAL_NONE ? iCost : 0))
					akPools[i].iPoints -= 20;
				akPools[i].iPoints++;
			}
			if (iTurn >= 45)
				Check(akPools[0].iPoints >= 40 || akPools[1].iPoints >= 40, iCost > 0, "the price stays ready exactly when it is reserved");
		}
	}
}

static void TestEmergencyTurn()
{
	for (int iRotation = 0; iRotation < 16; iRotation++)
	{
		int iFirst = -1;
		for (int iPlayer = 0; iPlayer < 8; iPlayer++)
		{
			Check(IsAidPointEmergencyTurn(4, iPlayer, iRotation, 8), 0, "before the window");
			Check(IsAidPointEmergencyTurn(3, iPlayer, iRotation, 8), 0, "first turn is for the humans");
			Check(IsAidPointEmergencyTurn(1, iPlayer, iRotation, 8), 1, "last turn is for everybody");
			Check(IsAidPointEmergencyTurn(0, iPlayer, iRotation, 8), 0, "session");
			if (iFirst < 0 && IsAidPointEmergencyTurn(2, iPlayer, iRotation, 8))
				iFirst = iPlayer;
		}
		Check(iFirst, iRotation % 8, "the first claimant rotates");
	}
	Check(IsAidPointEmergencyTurn(2, 0, 5, 0), 1, "no player count");
}

static AidPointDenounceImpact Impact(int iPermille, int iBroken, int iTakeovers, int iRecent, int iTurnsSinceLast = 19)
{
	AidPointDenounceImpact kImpact;
	kImpact.iInfluencePermille = iPermille;
	kImpact.iBrokenAlliances = iBroken;
	kImpact.iTakeovers = iTakeovers;
	kImpact.iRecent = iRecent;
	kImpact.iTurnsSinceLast = iTurnsSinceLast;
	return kImpact;
}

static void TestDenounceBenefit()
{
	Check(GetAidPointDenounceBenefit(Impact(180, 0, 0, 0), 3, 20), 180, "influence only");
	Check(GetAidPointDenounceBenefit(Impact(180, 1, 0, 0), 3, 20), 330, "a broken alliance");
	Check(GetAidPointDenounceBenefit(Impact(180, 1, 1, 0), 3, 20), 430, "a broken alliance we take over");
	Check(GetAidPointDenounceBenefit(Impact(180, 5, 0, 0), 3, 20), 600, "capped");
	Check(GetAidPointDenounceBenefit(Impact(180, 0, 0, 1), 3, 20), 120, "second in the cooldown");
	Check(GetAidPointDenounceBenefit(Impact(180, 0, 0, 2), 3, 20), 60, "third in the cooldown");
	Check(GetAidPointDenounceBenefit(Impact(180, 5, 5, 3), 3, 20), 0, "no fourth one");
	Check(GetAidPointDenounceBenefit(Impact(180, 5, 5, 0), -1, 20), 0, "turned off");
	Check(GetAidPointDenounceBenefit(Impact(180, 0, 0, 1, 0), 3, 20), 0, "not two in one turn");
	Check(GetAidPointDenounceBenefit(Impact(180, 0, 0, 1, 6), 3, 20), 0, "spread over the cooldown");
	Check(GetAidPointDenounceBenefit(Impact(180, 0, 0, 1, 7), 3, 20), 120, "every seventh turn");
	Check(GetAidPointDenounceBenefit(Impact(180, 0, 0, 0, 0), 3, 20), 180, "never denounced");
}

int main()
{
	TestSavings();
	TestPriceBecomesReady();
	TestEmergencyTurn();
	TestDenounceBenefit();
	if (s_iFailed)
		printf("%d checks failed\n", s_iFailed);
	else
		printf("aid point policy: all checks passed\n");
	return s_iFailed ? 1 : 0;
}
