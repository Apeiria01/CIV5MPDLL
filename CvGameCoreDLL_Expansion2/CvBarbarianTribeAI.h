/*	-------------------------------------------------------------------------------------------------------
	The orders of the barbarian kings

	Once per turn every king decides what his tribe is up to. Its troops gather at home until enough of them can leave with
	him. If they can take a city, they invade its owner, a civilization or a city-state: they go from city to city, and do not
	give up as soon as they lose some units. City-states are worth more to them. If they cannot, they raid: they pillage the land around a city. The guards and whoever is trained in the
	meantime defend the home, and send reinforcements.

	The tactical AI has no part in this (CvTacticalAI::CommandeerUnits). CvBarbarianTribes has the rules for tribes.
	------------------------------------------------------------------------------------------------------- */
#ifndef CVBARBARIANTRIBEAI_H
#define CVBARBARIANTRIBEAI_H

#pragma once

class CvBarbarianTribeAI
{
public:
	static void DoTurn();
	static void Reset();

	static bool HasTarget(const CvPlot& kPlace, bool bShip);
};

#endif // CVBARBARIANTRIBEAI_H
