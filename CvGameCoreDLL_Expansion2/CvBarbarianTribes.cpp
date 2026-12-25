/*	-------------------------------------------------------------------------------------------------------
	Barbarian kings and their tribes
	------------------------------------------------------------------------------------------------------- */
#include "CvGameCoreDLLPCH.h"
#include "CvBarbarianTribes.h"
#include "CvBarbarianTribeAI.h"
#include "CvBarbarians.h"
#include "CvGameCoreUtils.h"
#include "CvTypes.h"
#include "CvNotifications.h"

std::vector<CvBarbarianKingEntry*> CvBarbarianTribes::m_vpKingInfos;
std::vector<BuildingTypes> CvBarbarianTribes::m_veCityBuildings;
std::vector<BuildingTypes> CvBarbarianTribes::m_vePlunderBuildings;
std::vector<bool> CvBarbarianTribes::m_vbKingSeen;
std::vector<CvBarbarianTribes::Tribe> CvBarbarianTribes::m_vTribes;
std::vector<CvBarbarianTribes::Surrender> CvBarbarianTribes::m_vSurrenders;
std::vector<CvBarbarianTribes::DeletedUnit> CvBarbarianTribes::m_vDeletedUnits;
PlayerTypes CvBarbarianTribes::m_eSparedPlayer = NO_PLAYER;
int CvBarbarianTribes::m_iHandedOver = -1;
bool CvBarbarianTribes::m_bMarked = true;
int CvBarbarianTribes::m_aiTurncoatNews[MAX_MAJOR_CIVS];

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

	m_viUnitClassPercents.clear();
	const char* szType = GetType();
	std::string strKey("BarbarianKing_UnitClassWeights");
	Database::Results* pResults = kUtility.GetResults(strKey);
	if(pResults == NULL)
		pResults = kUtility.PrepareResults(strKey, "select UnitClasses.ID, Percent from BarbarianKing_UnitClassWeights inner join UnitClasses on UnitClasses.Type = UnitClassType where KingType = ?");
	pResults->Bind(1, szType, strlen(szType), false);
	while(pResults->Step())
	{
		const int iClass = pResults->GetInt(0);
		if(m_viUnitClassPercents.empty())
			m_viUnitClassPercents.assign(kUtility.MaxRows("UnitClasses"), 100);
		if(iClass >= 0 && iClass < (int)m_viUnitClassPercents.size())
			m_viUnitClassPercents[iClass] = range(pResults->GetInt(1), 0, 10000);
	}
	pResults->Reset();
	return true;
}

//	--------------------------------------------------------------------------------
DomainTypes CvBarbarianKingEntry::GetDomain() const
{
	const CvUnitEntry* pkUnit = (m_eUnit != NO_UNIT) ? GC.getUnitInfo(m_eUnit) : NULL;
	return (pkUnit != NULL) ? (DomainTypes)pkUnit->GetDomainType() : NO_DOMAIN;
}

//	--------------------------------------------------------------------------------
/// How likely his cities train units of this class, in percent of the usual chance
int CvBarbarianKingEntry::GetUnitClassPercent(UnitClassTypes eClass) const
{
	return (eClass >= 0 && eClass < (int)m_viUnitClassPercents.size()) ? m_viUnitClassPercents[eClass] : 100;
}

//	--------------------------------------------------------------------------------
/// The promotion by which he is known whatever he fights as: the free promotion of his unit that no other unit has. NO_PROMOTION if there is none
PromotionTypes CvBarbarianKingEntry::GetPromotion() const
{
	if(m_iPromotion == -2)
	{
		int iFound = NO_PROMOTION;
		const CvUnitEntry* pkUnit = (m_eUnit != NO_UNIT) ? GC.getUnitInfo(m_eUnit) : NULL;
		for(int i = 0; pkUnit != NULL && i < GC.getNumPromotionInfos() && iFound == NO_PROMOTION; i++)
		{
			bool bOwn = pkUnit->GetFreePromotions(i);
			for(int j = 0; bOwn && j < GC.getNumUnitInfos(); j++)
			{
				const CvUnitEntry* pkOther = (j != (int)m_eUnit) ? GC.getUnitInfo((UnitTypes)j) : NULL;
				bOwn = (pkOther == NULL || !pkOther->GetFreePromotions(i));
			}
			if(bOwn)
				iFound = i;
		}
		m_iPromotion = iFound;
	}
	return (PromotionTypes)m_iPromotion;
}

//	--------------------------------------------------------------------------------
static void ReadBuildings(const char* szQuery, std::vector<BuildingTypes>& veBuildings)
{
	veBuildings.clear();
	Database::Results kResults;
	if(DB.Execute(kResults, szQuery))
	{
		while(kResults.Step())
		{
			veBuildings.push_back((BuildingTypes)kResults.GetInt(0));
		}
	}
}

//	--------------------------------------------------------------------------------
void CvBarbarianTribes::CacheCityBuildings()
{
	ReadBuildings("select Buildings.ID from BarbarianCity_FreeBuildings inner join Buildings on BuildingType = Buildings.Type order by Buildings.ID", m_veCityBuildings);
	ReadBuildings("select Buildings.ID from BarbarianCity_PlunderBuildings inner join Buildings on BuildingType = Buildings.Type order by Buildings.ID", m_vePlunderBuildings);
}

//	--------------------------------------------------------------------------------
/// Are barbarian cities and kings part of this game? They are when a mod brings kings along.
bool CvBarbarianTribes::IsEnabled()
{
	return !m_vpKingInfos.empty() && !GC.getGame().isOption(GAMEOPTION_NO_BARBARIANS);
}

//	--------------------------------------------------------------------------------
/// The unit row of the king that this unit is, also after he was won over and upgraded. NO_UNIT for everybody else
UnitTypes CvBarbarianTribes::GetKingUnit(const CvUnit& kUnit)
{
	for(size_t i = 0; i < m_vpKingInfos.size(); i++)
	{
		if(m_vpKingInfos[i] == NULL)
			continue;
		const PromotionTypes ePromotion = m_vpKingInfos[i]->GetPromotion();
		if(m_vpKingInfos[i]->GetUnitType() == kUnit.getUnitType() || (ePromotion != NO_PROMOTION && kUnit.isHasPromotion(ePromotion)))
			return m_vpKingInfos[i]->GetUnitType();
	}
	return NO_UNIT;
}

//	--------------------------------------------------------------------------------
/// Do kings keep the cities that they take, instead of burning them? They do with Raging Barbarians, if a mod wants it
bool CvBarbarianTribes::KeepsCities()
{
	return GC.getBARBARIAN_TRIBE_RAGING_KEEPS_CITIES() > 0 && GC.getGame().isOption(GAMEOPTION_RAGING_BARBARIANS);
}

//	--------------------------------------------------------------------------------
/// Does plunder heal a tribe and build up its cities? It does with Raging Barbarians, if a mod wants it
bool CvBarbarianTribes::IsPlunderUsed()
{
	return GC.getBARBARIAN_TRIBE_RAGING_PLUNDER() > 0 && GC.getGame().isOption(GAMEOPTION_RAGING_BARBARIANS);
}

//	--------------------------------------------------------------------------------
/// Saved games know kings by the hash of their type, so that the table can grow or change its order
uint CvBarbarianTribes::GetKingHash(int iKing)
{
	const bool bValid = iKing >= 0 && iKing < (int)m_vpKingInfos.size() && m_vpKingInfos[iKing] != NULL;
	return bValid ? FString::Hash(m_vpKingInfos[iKing]->GetType()) : 0;
}

//	--------------------------------------------------------------------------------
int CvBarbarianTribes::FindKingInfo(uint uiHash)
{
	for(size_t i = 0; uiHash != 0 && i < m_vpKingInfos.size(); i++)
	{
		if(GetKingHash((int)i) == uiHash)
			return (int)i;
	}
	return -1;
}

//	--------------------------------------------------------------------------------
CvBarbarianTribes::Tribe* CvBarbarianTribes::FindTribe(int iKing)
{
	for(size_t i = 0; iKing >= 0 && i < m_vTribes.size(); i++)
	{
		if(m_vTribes[i].iKing == iKing)
			return &m_vTribes[i];
	}
	return NULL;
}

//	--------------------------------------------------------------------------------
/// The tribe of a unit, or NULL
CvBarbarianTribes::Tribe* CvBarbarianTribes::FindTribe(const CvUnit& kUnit)
{
	return (kUnit.getOwner() == BARBARIAN_PLAYER) ? FindTribe(kUnit.GetBarbarianTribe()) : NULL;
}

//	--------------------------------------------------------------------------------
const CvBarbarianTribes::Tribe* CvBarbarianTribes::FindTribeOfCity(int iCityID)
{
	for(size_t i = 0; i < m_vTribes.size(); i++)
	{
		const std::vector<int>& viHeld = m_vTribes[i].viHeld;
		if(m_vTribes[i].iCityID == iCityID || std::find(viHeld.begin(), viHeld.end(), iCityID) != viHeld.end())
			return &m_vTribes[i];
	}
	return NULL;
}

//	--------------------------------------------------------------------------------
/// The cities where a tribe trains its troops, and the king's own is the first
std::vector<CvCity*> CvBarbarianTribes::GetBases(const Tribe& kTribe)
{
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	std::vector<CvCity*> vpBases;
	CvCity* pHome = kBarbarians.getCity(kTribe.iCityID);
	if(pHome != NULL)
		vpBases.push_back(pHome);
	for(size_t i = 0; i < kTribe.viHeld.size(); i++)
	{
		CvCity* pCity = kBarbarians.getCity(kTribe.viHeld[i]);
		if(pCity != NULL && pCity != pHome)
			vpBases.push_back(pCity);
	}
	return vpBases;
}

//	--------------------------------------------------------------------------------
/// Is the capital that this civilization founded in the hands of the tribe?
bool CvBarbarianTribes::HoldsCapitalOf(const Tribe& kTribe, PlayerTypes ePlayer)
{
	for(size_t i = 0; i < kTribe.viHeld.size(); i++)
	{
		const CvCity* pCity = GET_PLAYER(BARBARIAN_PLAYER).getCity(kTribe.viHeld[i]);
		if(pCity != NULL && pCity->getOriginalOwner() == ePlayer && pCity->IsOriginalCapital())
			return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// How many of its troops stay by this city. A king who keeps all cities needs his troops for more than guarding them
int CvBarbarianTribes::GetGuards(const Tribe& kTribe, int iCityID)
{
	return (KeepsCities() && iCityID != kTribe.iCityID) ? GC.getBARBARIAN_TRIBE_HELD_GUARDS() : GC.getBARBARIAN_TRIBE_GUARDS();
}

//	--------------------------------------------------------------------------------
bool CvBarbarianTribes::IsKing(const CvUnit* pUnit)
{
	const Tribe* pTribe = (pUnit != NULL) ? FindTribe(*pUnit) : NULL;
	return pTribe != NULL && pTribe->iUnitID == pUnit->GetID();
}

//	--------------------------------------------------------------------------------
/// The ordinary unit that a king fights as, for the types of kings. Every other type stands for itself
UnitTypes CvBarbarianTribes::GetLineUnit(UnitTypes eUnit)
{
	for(size_t i = 0; i < m_vpKingInfos.size(); i++)
	{
		const CvBarbarianKingEntry* pkKing = m_vpKingInfos[i];
		if(pkKing == NULL || pkKing->GetUnitType() != eUnit || pkKing->GetLineUnitClass() == NO_UNITCLASS)
			continue;
		const CvUnitClassInfo* pkClass = GC.getUnitClassInfo(pkKing->GetLineUnitClass());
		if(pkClass != NULL && pkClass->getDefaultUnitIndex() >= 0)
			return (UnitTypes)pkClass->getDefaultUnitIndex();
	}
	return eUnit;
}

//	--------------------------------------------------------------------------------
/// Does this barbarian follow the orders of a king (CvBarbarianTribeAI)? The tactical AI commands all the others. A king who died
/// without an enemy's doing is on the list until the next turn, but gives no more orders
bool CvBarbarianTribes::IsCommanded(const CvUnit* pUnit)
{
	const Tribe* pTribe = (pUnit != NULL) ? FindTribe(*pUnit) : NULL;
	return pTribe != NULL && pUnit->IsCombatUnit() && GET_PLAYER(BARBARIAN_PLAYER).getUnit(pTribe->iUnitID) != NULL && !GetBases(*pTribe).empty();
}

//	--------------------------------------------------------------------------------
/// Does this barbarian learn from his fights? Only wild kings do, if a mod wants it
bool CvBarbarianTribes::GainsExperience(const CvUnit& kUnit)
{
	return GC.getBARBARIAN_KING_GAINS_EXPERIENCE() > 0 && kUnit.isBarbarian() && IsKing(&kUnit);
}

//	--------------------------------------------------------------------------------
/// Is this player the barbarians, and do the rules for barbarians with land and cities apply to them? Always if there are kings, and in
/// other games if a mod wants it (BARBARIAN_EMPIRE_RULES)
bool CvBarbarianTribes::HasEmpireRules(PlayerTypes ePlayer)
{
	return ePlayer == BARBARIAN_PLAYER && (GC.getBARBARIAN_EMPIRE_RULES() != 0 || IsEnabled());
}

//	--------------------------------------------------------------------------------
//	THE STRENGTH OF A TRIBE
//	Every city that it burns makes all its members stronger for good, those who are born later included. The capital of a
//	civilization is not burned, and makes them stronger against that civilization for as long as they hold it.
//	If the king keeps his cities, each one that he took makes them stronger for as long as he holds it.
//	--------------------------------------------------------------------------------
int CvBarbarianTribes::GetStrengthLevel(const Tribe& kTribe)
{
	// Only a game that was saved before kings kept their cities has both
	const int iCities = kTribe.iBurned + (KeepsCities() ? (int)kTribe.viHeld.size() : 0);
	return min(iCities, GC.getBARBARIAN_TRIBE_BURN_MAX_LEVEL());
}

//	--------------------------------------------------------------------------------
int CvBarbarianTribes::GetExtraHitPoints(const CvUnit& kUnit)
{
	const Tribe* pTribe = FindTribe(kUnit);
	return (pTribe != NULL) ? GetStrengthLevel(*pTribe) * GC.getBARBARIAN_TRIBE_BURN_HIT_POINTS() : 0;
}

//	--------------------------------------------------------------------------------
/// In percent
int CvBarbarianTribes::GetCombatModifier(const CvUnit& kUnit, PlayerTypes eEnemy)
{
	const Tribe* pTribe = FindTribe(kUnit);
	if(pTribe == NULL)
		return 0;
	const bool bCapital = eEnemy != NO_PLAYER && HoldsCapitalOf(*pTribe, eEnemy);
	return GetStrengthLevel(*pTribe) * GC.getBARBARIAN_TRIBE_BURN_STRENGTH() + (bCapital ? GC.getBARBARIAN_TRIBE_CAPITAL_MODIFIER() : 0);
}

//	--------------------------------------------------------------------------------
/// In percent
int CvBarbarianTribes::GetCityAttackModifier(const CvUnit& kUnit)
{
	if(FindTribe(kUnit) == NULL)
		return 0;
	const int iModifier = GC.getBARBARIAN_TRIBE_CITY_ATTACK_MODIFIER() + GC.getGame().getHandicapInfo().GetBarbarianTribeCityAttackChange();
	return (kUnit.getDomainType() == DOMAIN_SEA) ? iModifier * GC.getBARBARIAN_TRIBE_CITY_ATTACK_SHIP_PERCENT() / 100 : iModifier;
}

//	--------------------------------------------------------------------------------
/// The cities of a tribe train nobody while it has this many troops
int CvBarbarianTribes::GetMaxUnits()
{
	return max(0, GC.getBARBARIAN_TRIBE_MAX_UNITS() + GC.getGame().getHandicapInfo().GetBarbarianTribeMaxUnitsChange());
}

//	--------------------------------------------------------------------------------
/// Does a city fall when this barbarian beats it? Only the members of a tribe take cities, those of city-states too. The others take a ransom
bool CvBarbarianTribes::CanCapture(const CvUnit& kUnit)
{
	return FindTribe(kUnit) != NULL && !kUnit.isNoCapture();
}

//	--------------------------------------------------------------------------------
/// Do units of this type enter the ocean from the start?
static bool IsOceanUnit(const CvUnitEntry& kUnit)
{
	for(int i = 0; i < GC.getNumPromotionInfos(); i++)
	{
		const CvPromotionEntry* pkPromotion = GC.getPromotionInfo((PromotionTypes)i);
		if(pkPromotion != NULL && kUnit.GetFreePromotions(i) && pkPromotion->GetTerrainImpassable(GC.getDEEP_WATER_TERRAIN()))
			return false;
	}
	return kUnit.GetDomainType() == DOMAIN_SEA;
}

//	--------------------------------------------------------------------------------
/// A wild king is as strong and as fast as the best units of his line that barbarians know by now, and never less than his own unit row.
/// At sea he can enter the ocean as soon as one of them can
static void UpdateKingStrength(CvUnit& kUnit, const CvBarbarianKingEntry& kKing)
{
	if(kKing.GetLineUnitClass() == NO_UNITCLASS)
		return;

	int iCombat = 0;
	int iRangedCombat = 0;
	int iMoves = 0;
	bool bOcean = false;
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
		// His line is what he would be upgraded to if he had an owner. Heavy cavalry goes on as armor
		if(pkUnit->GetDomainType() != pkFirst->GetDomainType())
			continue;
		const TechTypes eTech = (TechTypes)pkUnit->GetPrereqAndTech();
		if(eTech != NO_TECH && !pTechs->HasTech(eTech))
			continue;

		iCombat = max(iCombat, pkUnit->GetCombat());
		iRangedCombat = max(iRangedCombat, pkUnit->GetRangedCombat());
		iMoves = max(iMoves, pkUnit->GetMoves());
		bOcean = bOcean || IsOceanUnit(*pkUnit);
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
	kUnit.RaiseOwnMoves(iMoves);
	if(bOcean)
		kUnit.LiftOceanBan();
}

//	--------------------------------------------------------------------------------
/// The members of a tribe heal in and beside its cities and wherever they are beside their king, and nowhere else
void CvBarbarianTribes::HealTroops(const Tribe& kTribe)
{
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	const CvUnit* pKing = kBarbarians.getUnit(kTribe.iUnitID);
	const std::vector<CvCity*> vpBases = GetBases(kTribe);
	int iLoop = 0;
	for(CvUnit* pUnit = kBarbarians.firstUnit(&iLoop); pUnit != NULL; pUnit = kBarbarians.nextUnit(&iLoop))
	{
		if(pUnit->GetBarbarianTribe() != kTribe.iKing || pUnit->getDamage() <= 0 || pUnit->isDelayedDeath())
			continue;
		int iHeal = (pKing != NULL && plotDistance(pUnit->getX(), pUnit->getY(), pKing->getX(), pKing->getY()) <= 1) ? GC.getBARBARIAN_KING_TROOP_HEAL() : 0;
		for(size_t i = 0; i < vpBases.size(); i++)
		{
			if(plotDistance(pUnit->getX(), pUnit->getY(), vpBases[i]->getX(), vpBases[i]->getY()) <= 1)
				iHeal = max(iHeal, GC.getBARBARIAN_KING_CITY_HEAL());
		}
		if(iHeal > 0)
			pUnit->changeDamage(-min(iHeal, pUnit->getDamage()));
	}
}

//	--------------------------------------------------------------------------------
/// If the home city was destroyed, the oldest surviving base becomes home.
/// Keep it in viHeld for the occupied capital bonus and its guard assignment.
static bool EnsureHome(CvBarbarianTribes::Tribe& kTribe)
{
	const CvPlayer& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	if(kBarbarians.getCity(kTribe.iCityID) != NULL)
		return true;
	for(size_t i = 0; i < kTribe.viHeld.size(); i++)
	{
		if(kBarbarians.getCity(kTribe.viHeld[i]) != NULL)
		{
			kTribe.iCityID = kTribe.viHeld[i];
			return true;
		}
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Called every turn
void CvBarbarianTribes::BeginTurn()
{
	std::vector<int> viKings;	// scripts that run for one tribe may beat the king of another
	for(size_t i = m_vTribes.size(); i-- > 0;)
	{
		viKings.push_back(m_vTribes[i].iKing);
	}
	for(size_t j = 0; j < viKings.size(); j++)
	{
		const int iKing = viKings[j];
		size_t i = 0;
		while(i < m_vTribes.size() && m_vTribes[i].iKing != iKing)
			i++;
		if(i == m_vTribes.size())
			continue;
		CvUnit* pKing = GET_PLAYER(BARBARIAN_PLAYER).getUnit(m_vTribes[i].iUnitID);
		// Older saves may still contain tribes whose last city was destroyed.
		if(pKing == NULL || !EnsureHome(m_vTribes[i]))
		{
			Dissolve(i);
			continue;
		}
		UpdateKingStrength(*pKing, *m_vpKingInfos[iKing]);
		DoCaptured(iKing);
		const Tribe* pTribe = FindTribe(iKing);
		if(pTribe != NULL)
			HealTroops(*pTribe);
	}
}

//	--------------------------------------------------------------------------------
//	THEIR CITIES
//	--------------------------------------------------------------------------------

/// Tell everyone who knows the place, and the player whom it concerns most
static void Notify(const CvPlot& kPlot, PlayerTypes eConcerned, const char* szMessage, const char* szSummary, const CvUnitEntry& kKing, const CvCity& kCity)
{
	for(int iPlayerLoop = 0; iPlayerLoop < MAX_MAJOR_CIVS; iPlayerLoop++)
	{
		CvPlayerAI& kPlayer = GET_PLAYER((PlayerTypes)iPlayerLoop);
		CvNotifications* pNotifications = kPlayer.GetNotifications();
		if(!kPlayer.isAlive() || pNotifications == NULL || (iPlayerLoop != eConcerned && !kPlot.isRevealed(kPlayer.getTeam())))
			continue;
		Localization::String strMessage = Localization::Lookup(szMessage);
		strMessage << kKing.GetTextKey() << kCity.getNameKey();
		Localization::String strSummary = Localization::Lookup(szSummary);
		pNotifications->Add(NOTIFICATION_BARBARIAN, strMessage.toUTF8(), strSummary.toUTF8(), kPlot.getX(), kPlot.getY(), -1);
	}
}

//	--------------------------------------------------------------------------------
/// Pick a king for a new city on this plot, or -1 if none is left for it. Where no civilization or city-state is in reach he would only sit
/// in his city
int CvBarbarianTribes::ChooseKing(const CvPlot* pPlot)
{
	const bool bCoastal = pPlot->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN());
	const bool abTarget[2] = {CvBarbarianTribeAI::HasTarget(*pPlot, false), bCoastal && CvBarbarianTribeAI::HasTarget(*pPlot, true)};
	std::vector<int> viWeights(m_vpKingInfos.size(), 0);
	int iTotal = 0;
	for(size_t i = 0; i < m_vpKingInfos.size(); i++)
	{
		const CvBarbarianKingEntry* pkKing = m_vpKingInfos[i];
		if(pkKing == NULL || pkKing->GetUnitType() == NO_UNIT || m_vbKingSeen[i] || !abTarget[pkKing->GetDomain() == DOMAIN_SEA ? 1 : 0])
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
/// Database IDs can have gaps, including the first slot. A gap is never a candidate.
bool CvBarbarianTribes::HasAvailableKing()
{
	for(size_t i = 0; i < m_vpKingInfos.size(); i++)
	{
		const CvBarbarianKingEntry* pKing = m_vpKingInfos[i];
		if(pKing != NULL && !m_vbKingSeen[i] && pKing->GetUnitType() != NO_UNIT &&
		   (pKing->GetWeight(false) > 0 || pKing->GetWeight(true) > 0))
			return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Every camp may turn into a city, as long as a king is left to rule it
void CvBarbarianTribes::DoCities()
{
	if(!IsEnabled())
		return;

	CvGame& kGame = GC.getGame();
	const int iSpeed = max(1, kGame.getGameSpeedInfo().getConstructPercent());
	const ImprovementTypes eCamp = kGame.GetBarbarianCampImprovementType();
	// Players see the city on the turn that is about to begin
	if(eCamp == NO_IMPROVEMENT || (kGame.getElapsedGameTurns() + 1) * 100 < GC.getBARBARIAN_CITY_START_TURN() * iSpeed)
		return;
	if(!HasAvailableKing())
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
		{
			FoundCity(pPlot, iKing);
			if(!HasAvailableKing())
				break;
		}
	}
}

//	--------------------------------------------------------------------------------
void CvBarbarianTribes::AddCityBuildings(CvCity& kCity)
{
	for(size_t i = 0; i < m_veCityBuildings.size(); i++)
	{
		if(kCity.GetCityBuildings()->GetNumBuilding(m_veCityBuildings[i]) <= 0)
			kCity.GetCityBuildings()->SetNumRealBuilding(m_veCityBuildings[i], 1);
	}
}

//	--------------------------------------------------------------------------------
void CvBarbarianTribes::FoundCity(CvPlot* pPlot, int iKing)
{
	const CvBarbarianKingEntry& kKing = *m_vpKingInfos[iKing];
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	const int iX = pPlot->getX();
	const int iY = pPlot->getY();

	// The camp was not cleared, so nobody is paid for it
	CvBarbarians::RemoveCamp(pPlot);
	CvCity* pCity = kBarbarians.initCity(iX, iY, true, true, NO_RELIGION, kKing.GetCityName().empty() ? NULL : kKing.GetCityName().c_str());
	if(pCity == NULL)
		return;
	pCity->setPopulation(max(pCity->getPopulation(), GC.getBARBARIAN_CITY_POPULATION()));
	AddCityBuildings(*pCity);

	// The king takes the place of the camp's guard, who steps outside and is the first of the tribe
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
		else if(pGuard && pKing != NULL)
			pGuard->SetBarbarianTribe(iKing);
	}
	m_vbKingSeen[iKing] = true;
	if(pKing == NULL)
		return;

	UpdateKingStrength(*pKing, kKing);
	pKing->SetBarbarianTribe(iKing);
	pKing->finishMoves();

	Tribe kTribe;
	kTribe.iKing = iKing;
	kTribe.iUnitID = pKing->GetID();
	kTribe.iCityID = pCity->GetID();
	m_vTribes.push_back(kTribe);

	Notify(*pPlot, NO_PLAYER, "TXT_KEY_NOTIFICATION_BARBARIAN_KING", "TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_KING", pKing->getUnitInfo(), *pCity);
}

//	--------------------------------------------------------------------------------
/// The troops of a tribe, without the king. Optionally also how many of them are ships
int CvBarbarianTribes::CountTroops(int iKing, int* piShips)
{
	int iTroops = 0;
	int iShips = 0;
	int iLoop = 0;
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	for(const CvUnit* pUnit = kBarbarians.firstUnit(&iLoop); pUnit != NULL; pUnit = kBarbarians.nextUnit(&iLoop))
	{
		if(pUnit->GetBarbarianTribe() != iKing || !pUnit->IsCombatUnit() || pUnit->isDelayedDeath() || IsKing(pUnit))
			continue;
		iTroops++;
		if(pUnit->getDomainType() == DOMAIN_SEA)
			iShips++;
	}
	if(piShips != NULL)
		*piShips = iShips;
	return iTroops;
}

//	--------------------------------------------------------------------------------
/// The units that a barbarian city can train, each with its weight: the square of its strength, so modern troops are far likelier than
/// outdated ones. A king's cities train the unit classes that his rows in BarbarianKing_UnitClassWeights name more or less often
void CvBarbarianTribes::GetUnitWeights(const CvCity& kCity, const Tribe* pTribe, UnitWeights avChoices[2])
{
	const CvBarbarianKingEntry* pkKing = (pTribe != NULL) ? m_vpKingInfos[pTribe->iKing] : NULL;
	for(int iUnitLoop = 0; iUnitLoop < GC.getNumUnitInfos(); iUnitLoop++)
	{
		const UnitTypes eUnit = (UnitTypes)iUnitLoop;
		const CvUnitEntry* pkUnit = GC.getUnitInfo(eUnit);
		if(pkUnit == NULL || pkUnit->GetCombat() <= 0 || !kCity.canTrain(eUnit))
			continue;
		const int iPercent = (pkKing != NULL) ? pkKing->GetUnitClassPercent((UnitClassTypes)pkUnit->GetUnitClassType()) : 100;
		if(iPercent <= 0)
			continue;
		const int iStrength = max(pkUnit->GetCombat(), pkUnit->GetRangedCombat());
		avChoices[(pkUnit->GetDomainType() == DOMAIN_SEA) ? 1 : 0].push_back(std::make_pair(eUnit, max(1, iStrength * iStrength * iPercent / 1000)));
	}
}

//	--------------------------------------------------------------------------------
void CvBarbarianTribes::GetUnitWeights(const CvCity& kCity, UnitWeights avChoices[2])
{
	GetUnitWeights(kCity, FindTribeOfCity(kCity.GetID()), avChoices);
}

//	--------------------------------------------------------------------------------
/// What a barbarian city trains next
UnitTypes CvBarbarianTribes::ChooseUnit(const CvCity& kCity, const Tribe* pTribe)
{
	// Land units [0] and ships [1]
	UnitWeights avChoices[2];
	GetUnitWeights(kCity, pTribe, avChoices);
	int aiTotals[2] = {0, 0};
	for(int iSea = 0; iSea < 2; iSea++)
	{
		for(size_t i = 0; i < avChoices[iSea].size(); i++)
		{
			aiTotals[iSea] += avChoices[iSea][i].second;
		}
	}

	// A king at sea wants mostly ships and a king on land mostly land units. The others stay at home and live longer, so without a
	// limit they would use up all the places of the tribe
	CvGame& kGame = GC.getGame();
	int iSea = 0;
	if(avChoices[0].empty() || avChoices[1].empty())
	{
		iSea = avChoices[0].empty() ? 1 : 0;
	}
	else
	{
		const bool bSeaTribe = pTribe != NULL && IsSeaTribe(*pTribe);
		const int iShipPercent = bSeaTribe ? GC.getBARBARIAN_TRIBE_SHIP_PERCENT_SEA() : GC.getBARBARIAN_TRIBE_SHIP_PERCENT_LAND();
		int iShips = 0;
		const int iTroops = (pTribe != NULL) ? CountTroops(pTribe->iKing, &iShips) : 0;
		const int iMaxUnits = GetMaxUnits();
		if(bSeaTribe && (iTroops - iShips) * 100 >= iMaxUnits * (100 - iShipPercent))
			iSea = 1;
		else if(!bSeaTribe && iShips * 100 >= iMaxUnits * iShipPercent)
			iSea = 0;
		else
			iSea = (kGame.getJonRandNum(100, "Barbarian city trains a ship") < iShipPercent) ? 1 : 0;
	}

	const std::vector<std::pair<UnitTypes, int> >& vChoices = avChoices[iSea];
	if(vChoices.empty())
		return NO_UNIT;
	int iRoll = kGame.getJonRandNum(aiTotals[iSea], "Barbarian city trains a unit");
	for(size_t i = 0; i < vChoices.size(); i++)
	{
		iRoll -= vChoices[i].second;
		if(iRoll < 0)
			return vChoices[i].first;
	}
	return NO_UNIT;
}

//	--------------------------------------------------------------------------------
/// Barbarians who can fight within this distance of a place
static int CountBarbarians(const CvPlot& kPlace, int iRange)
{
	int iCount = 0;
	for(int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for(int iDY = -iRange; iDY <= iRange; iDY++)
		{
			const CvPlot* pPlot = plotXYWithRangeCheck(kPlace.getX(), kPlace.getY(), iDX, iDY, iRange);
			for(int i = 0; pPlot != NULL && i < pPlot->getNumUnits(); i++)
			{
				const CvUnit* pUnit = pPlot->getUnitByIndex(i);
				if(pUnit != NULL && pUnit->isBarbarian() && pUnit->IsCombatUnit() && !pUnit->isDelayedDeath())
					iCount++;
			}
		}
	}
	return iCount;
}

//	--------------------------------------------------------------------------------
/// A king's city is an army camp: it trains troops and builds nothing else. A city that has lost its king trains guards for itself
void CvBarbarianTribes::DoCityProduction(CvCity* pCity)
{
	const Tribe* pTribe = FindTribeOfCity(pCity->GetID());
	int iTroops = (pTribe != NULL) ? CountTroops(pTribe->iKing) : CountBarbarians(*pCity->plot(), 3);
	if(pTribe != NULL && KeepsCities())
	{
		// Many cities would overshoot the limit together, so those who are in training count as well
		const std::vector<CvCity*> vpBases = GetBases(*pTribe);
		for(size_t i = 0; i < vpBases.size(); i++)
		{
			if(vpBases[i] != pCity && vpBases[i]->isProductionUnit())
				iTroops++;
		}
	}
	if(iTroops >= ((pTribe != NULL) ? GetMaxUnits() : 2 * GC.getBARBARIAN_TRIBE_GUARDS()))
		return;

	const UnitTypes eUnit = ChooseUnit(*pCity, pTribe);
	if(eUnit != NO_UNIT)
		pCity->pushOrder(ORDER_TRAIN, eUnit, GC.getUnitInfo(eUnit)->GetDefaultUnitAIType(), false, true, false);
}

//	--------------------------------------------------------------------------------
/// A reward for a raid: a unit joins the tribe in its city at once
void CvBarbarianTribes::AddFreeUnit(const Tribe& kTribe)
{
	const int iKing = kTribe.iKing;	// a script may beat him when the unit appears
	const std::vector<CvCity*> vpBases = GetBases(kTribe);
	const UnitTypes eUnit = vpBases.empty() ? NO_UNIT : ChooseUnit(*vpBases[0], &kTribe);
	if(eUnit == NO_UNIT)
		return;

	const CvPlot* pPlot = vpBases[0]->plot();
	CvUnit* pUnit = GET_PLAYER(BARBARIAN_PLAYER).initUnit(eUnit, pPlot->getX(), pPlot->getY(), (UnitAITypes)GC.getUnitInfo(eUnit)->GetDefaultUnitAIType());
	if(pUnit == NULL)
		return;
	if(pPlot->getNumFriendlyUnitsOfType(pUnit) > pPlot->getUnitLimit() && !pUnit->jumpToNearestValidPlotWithinRange(3))
	{
		pUnit->kill(false);
		return;
	}
	if(FindTribe(iKing) != NULL)
		pUnit->SetBarbarianTribe(iKing);
	pUnit->finishMoves();
	pUnit->SetTurnProcessed(true);
}

//	--------------------------------------------------------------------------------
/// Burn the cities that a tribe has just taken, and hold those that cannot be burned, such as the capitals that civilizations founded,
/// or all of them if the king keeps his cities.
/// This waits until the fight is over. New units and burning cities run scripts, and if one of them beats the king, his tribe is gone.
/// So the tribe is looked up again after each of them, and callers have to do the same
void CvBarbarianTribes::DoCaptured(int iKing)
{
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	while(true)
	{
		Tribe* pTribe = FindTribe(iKing);
		if(pTribe == NULL || pTribe->viCaptured.empty())
			return;
		const int iCityID = pTribe->viCaptured.front();
		pTribe->viCaptured.erase(pTribe->viCaptured.begin());
		if(kBarbarians.getCity(iCityID) == NULL)
			continue;

		for(int i = 0; i < GC.getBARBARIAN_TRIBE_CITY_UNITS() && pTribe != NULL; i++)
		{
			AddFreeUnit(*pTribe);
			pTribe = FindTribe(iKing);
		}
		if(pTribe == NULL)
			return;
		CvCity* pCity = kBarbarians.getCity(iCityID);
		if(pCity == NULL)
			continue;
		const CvPlot& kPlot = *pCity->plot();
		const CvUnitEntry& kKing = *GC.getUnitInfo(m_vpKingInfos[iKing]->GetUnitType());
		const bool bKeep = KeepsCities();
		if(!bKeep && kBarbarians.canRaze(pCity))
		{
			Notify(kPlot, pCity->getPreviousOwner(), "TXT_KEY_NOTIFICATION_BARBARIAN_CITY_BURNED", "TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_CITY_BURNED", kKing, *pCity);
			pTribe->iBurned++;
			kBarbarians.disband(pCity);
		}
		else
		{
			// Whoever frees the capital of a city-state can give it back
			const bool bCityState = GET_PLAYER(pCity->getOriginalOwner()).isMinorCiv();
			const char* szMessage = "TXT_KEY_NOTIFICATION_BARBARIAN_CITY_HELD";
			if(bCityState)
				szMessage = "TXT_KEY_NOTIFICATION_BARBARIAN_CITY_STATE_HELD";
			else if(bKeep && !pCity->IsOriginalCapital())
				szMessage = "TXT_KEY_NOTIFICATION_BARBARIAN_CITY_KEPT";
			Notify(kPlot, pCity->getPreviousOwner(), szMessage, "TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_CITY_HELD", kKing, *pCity);
			// In resistance it would train nobody
			pCity->ChangeResistanceTurns(-pCity->GetResistanceTurns());
			AddCityBuildings(*pCity);
			pTribe = FindTribe(iKing);
			if(pTribe != NULL && kBarbarians.getCity(iCityID) != NULL)
				pTribe->viHeld.push_back(iCityID);
		}
	}
}

//	--------------------------------------------------------------------------------
//	WHAT HAPPENS TO THEM
//	--------------------------------------------------------------------------------

/// Super Power replaces an outdated unit with Kill() followed by InitUnit().
/// Only scripted removals without a killer enter this short-lived list. A spawn
/// on another tile must neither consume the match nor inherit the campaign.
void CvBarbarianTribes::DoUnitDeleted(const CvUnit& kUnit)
{
	if(!kUnit.plot() || kUnit.isDelayedDeath() || !kUnit.IsCombatUnit() || IsKing(&kUnit))
		return;

	const int iTurn = GC.getGame().getGameTurn();
	if(!m_vDeletedUnits.empty() && m_vDeletedUnits.back().iTurn != iTurn)
		m_vDeletedUnits.clear();

	DeletedUnit kDeleted;
	kDeleted.eType = kUnit.getUnitType();
	kDeleted.iTribe = kUnit.GetBarbarianTribe();
	kDeleted.iUnitID = kUnit.GetID();
	kDeleted.iPlot = kUnit.plot()->GetPlotIndex();
	kDeleted.iTurn = iTurn;
	m_vDeletedUnits.push_back(kDeleted);
}

//	--------------------------------------------------------------------------------
void CvBarbarianTribes::DoUnitCreated(CvUnit* pUnit)
{
	if(m_vDeletedUnits.empty() || !pUnit->plot() || !pUnit->IsCombatUnit() || pUnit->isDelayedDeath() || pUnit->GetBarbarianTribe() >= 0)
		return;
	if(m_vDeletedUnits.back().iTurn != GC.getGame().getGameTurn())
	{
		m_vDeletedUnits.clear();
		return;
	}

	const UnitClassTypes eClass = pUnit->getUnitClassType();
	for(size_t i = m_vDeletedUnits.size(); i-- > 0;)
	{
		const DeletedUnit& kDeleted = m_vDeletedUnits[i];
		if(kDeleted.iPlot != pUnit->plot()->GetPlotIndex() || eClass == NO_UNITCLASS || !GC.getUnitInfo(kDeleted.eType)->GetUpgradeUnitClass(eClass))
			continue;

		Tribe* pTribe = FindTribe(kDeleted.iTribe);
		if(pTribe != NULL)
		{
			pUnit->SetBarbarianTribe(kDeleted.iTribe);
			std::replace(pTribe->kCampaign.viUnits.begin(), pTribe->kCampaign.viUnits.end(), kDeleted.iUnitID, pUnit->GetID());
		}
		m_vDeletedUnits.erase(m_vDeletedUnits.begin() + i);
		return;
	}
}

//	--------------------------------------------------------------------------------
/// When an AI takes a city from another one, Super Power's scripts delete all units of the loser, so that this war is over sooner.
/// Barbarians who take a city do not get rid of its owner's army that way, and one lost city is not the end of all barbarians
bool CvBarbarianTribes::IsSpared(const CvUnit& kUnit)
{
	return m_eSparedPlayer != NO_PLAYER && kUnit.getOwner() == m_eSparedPlayer;
}

//	--------------------------------------------------------------------------------
void CvBarbarianTribes::DoUnitTrained(const CvCity& kCity, CvUnit* pUnit)
{
	const Tribe* pTribe = FindTribeOfCity(kCity.GetID());
	if(pTribe != NULL && pUnit->IsCombatUnit())
		pUnit->SetBarbarianTribe(pTribe->iKing);
}

//	--------------------------------------------------------------------------------
/// The unit that plunders and those of its tribe near it regain hit points
void CvBarbarianTribes::HealFromPlunder(CvUnit& kPlunderer, bool bImprovement)
{
	int iLoop = 0;
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	for(CvUnit* pUnit = kBarbarians.firstUnit(&iLoop); pUnit != NULL; pUnit = kBarbarians.nextUnit(&iLoop))
	{
		if(pUnit->GetBarbarianTribe() != kPlunderer.GetBarbarianTribe() || pUnit->getDamage() <= 0 || pUnit->isDelayedDeath() || pUnit->IsDead())
			continue;
		int iHeal = 0;
		if(pUnit == &kPlunderer)	// An improvement has already healed it like any other unit
			iHeal = GC.getBARBARIAN_TRIBE_PLUNDER_HEAL() - (bImprovement ? GC.getPILLAGE_HEAL_AMOUNT() : 0);
		else if(plotDistance(pUnit->getX(), pUnit->getY(), kPlunderer.getX(), kPlunderer.getY()) <= GC.getBARBARIAN_TRIBE_PLUNDER_HEAL_RANGE())
			iHeal = GC.getBARBARIAN_TRIBE_PLUNDER_TROOP_HEAL();
		if(iHeal > 0)
			pUnit->changeDamage(-min(iHeal, pUnit->getDamage()));
	}
}

//	--------------------------------------------------------------------------------
/// Improvements that workers of every civilization make to use a tile. Forts, unique improvements, those of great people and those that
/// change the land are not among them
static bool IsPlainImprovement(const CvBuildInfo& kBuild)
{
	const CvImprovementEntry* pkImprovement = (kBuild.getImprovement() != NO_IMPROVEMENT) ? GC.getImprovementInfo((ImprovementTypes)kBuild.getImprovement()) : NULL;
	return pkImprovement != NULL && kBuild.getTerrainChange() == NO_TERRAIN && !pkImprovement->IsCreatedByGreatPerson() && !pkImprovement->IsSpecificCivRequired() &&
	       !pkImprovement->IsPermanent() && !pkImprovement->IsNoRemove() && !pkImprovement->IsOutsideBorders() && !pkImprovement->IsRequiresImprovement() &&
	       !pkImprovement->IsRemovesResource() && pkImprovement->GetDefenseModifier() == 0 && pkImprovement->GetCreateItemMod() == 0;
}

//	--------------------------------------------------------------------------------
/// Improvements that this player can make here for Food or Production. bOwnLand = the tile has to be theirs already
static std::vector<BuildTypes> GetUsefulBuilds(const CvPlayer& kPlayer, const CvPlot& kPlot, bool bOwnLand)
{
	std::vector<BuildTypes> veBuilds;
	for(int iBuild = 0; iBuild < GC.getNumBuildInfos(); iBuild++)
	{
		const BuildTypes eBuild = (BuildTypes)iBuild;
		const CvBuildInfo* pkBuild = GC.getBuildInfo(eBuild);
		if(pkBuild == NULL || !IsPlainImprovement(*pkBuild) || !kPlayer.canBuild(&kPlot, eBuild, false, false, false, bOwnLand))
			continue;
		const ImprovementTypes eImprovement = (ImprovementTypes)pkBuild->getImprovement();
		if(kPlot.calculateImprovementYieldChange(eImprovement, YIELD_FOOD, kPlayer.GetID()) > 0 || kPlot.calculateImprovementYieldChange(eImprovement, YIELD_PRODUCTION, kPlayer.GetID()) > 0)
			veBuilds.push_back(eBuild);
	}
	return veBuilds;
}

//	--------------------------------------------------------------------------------
/// Repair the land of a city or improve a free tile that its citizens can work, with this improvement if it fits any. False = nothing to do
static bool ImproveLand(CvCity& kCity, ImprovementTypes eWanted)
{
	CvGame& kGame = GC.getGame();
	const CvPlayerAI& kOwner = GET_PLAYER(kCity.getOwner());
	std::vector<CvPlot*> vpPillaged;
	std::vector<CvPlot*> vpFree;
	for(int i = 1; i < kCity.GetNumWorkablePlots(); i++)	// 0 is the city
	{
		CvPlot* pPlot = kCity.GetCityCitizens()->GetCityPlotFromIndex(i);
		if(pPlot == NULL || pPlot->getOwner() != kCity.getOwner() || !kCity.GetCityCitizens()->IsCanWork(pPlot))
			continue;
		if(pPlot->getImprovementType() == NO_IMPROVEMENT)
			vpFree.push_back(pPlot);
		else if(pPlot->IsImprovementPillaged())
			vpPillaged.push_back(pPlot);
	}
	if(!vpPillaged.empty())
	{
		vpPillaged[kGame.getJonRandNum(vpPillaged.size(), "Barbarian plunder repairs a tile")]->SetImprovementPillaged(false);
		return true;
	}

	// First the improvement that they pillaged, whether barbarians know how to make it or not, then all that they know and that
	// gives Food or Production
	for(int iPass = (eWanted != NO_IMPROVEMENT) ? 0 : 1; iPass < 2; iPass++)
	{
		std::vector<std::pair<CvPlot*, std::vector<BuildTypes> > > vChoices;
		for(size_t i = 0; i < vpFree.size(); i++)
		{
			std::vector<BuildTypes> veBuilds;
			if(iPass == 1)
				veBuilds = GetUsefulBuilds(kOwner, *vpFree[i], true);
			for(int iBuild = 0; iPass == 0 && iBuild < GC.getNumBuildInfos(); iBuild++)
			{
				const BuildTypes eBuild = (BuildTypes)iBuild;
				const CvBuildInfo* pkBuild = GC.getBuildInfo(eBuild);
				if(pkBuild != NULL && pkBuild->getImprovement() == eWanted && IsPlainImprovement(*pkBuild) && vpFree[i]->canBuild(eBuild, kCity.getOwner()) && !kOwner.IsBuildBlockedByFeature(eBuild, vpFree[i]->getFeatureType()))
					veBuilds.push_back(eBuild);
			}
			if(!veBuilds.empty())
				vChoices.push_back(std::make_pair(vpFree[i], veBuilds));
		}
		if(vChoices.empty())
			continue;

		const std::pair<CvPlot*, std::vector<BuildTypes> >& kChoice = vChoices[kGame.getJonRandNum(vChoices.size(), "Barbarian plunder improves a tile")];
		const CvBuildInfo& kBuild = *GC.getBuildInfo(kChoice.second[kGame.getJonRandNum(kChoice.second.size(), "Barbarian plunder brings an improvement")]);
		// Not as the work of a unit (CvPlot::changeBuildProgress): Super Power's script for that turns some farms of the AI into citadels
		CvPlot& kPlot = *kChoice.first;
		kPlot.setImprovementType((ImprovementTypes)kBuild.getImprovement(), kCity.getOwner());
		if(kPlot.getFeatureType() != NO_FEATURE && kBuild.isFeatureRemove(kPlot.getFeatureType()))
			kPlot.setFeatureType(NO_FEATURE);
		return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Plunder improves the land of the king's own city, and that of the others when nothing is left to do there. False = nothing in any of them
bool CvBarbarianTribes::AddPlunderedImprovement(const Tribe& kTribe, ImprovementTypes eImprovement)
{
	const std::vector<CvCity*> vpBases = GetBases(kTribe);
	for(size_t i = 0; i < vpBases.size(); i++)
	{
		if(ImproveLand(*vpBases[i], GC.getBARBARIAN_TRIBE_PLUNDER_SAME_IMPROVEMENT() > 0 ? eImprovement : NO_IMPROVEMENT))
			return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
/// Can this city claim a tile next to its land? Nobody may own it, use it or stand on it
static bool IsFreeLand(const CvCity& kCity, CvPlot& kPlot)
{
	if(kPlot.isOwned() || kPlot.isCity() || kPlot.isGoody() || kPlot.getImprovementType() == GC.getGame().GetBarbarianCampImprovementType())
		return false;
	if(kPlot.isWater() ? !GET_TEAM(kCity.getTeam()).isWaterWork() : (kPlot.isImpassable() || kPlot.isMountain()))
		return false;
	if(!kPlot.hasYield() && kPlot.getResourceType(kCity.getTeam()) == NO_RESOURCE)
		return false;
	// A civilization keeps up this fort or road
	if(kPlot.GetPlayerResponsibleForImprovement() != NO_PLAYER || kPlot.GetPlayerResponsibleForRoute() != NO_PLAYER)
		return false;
	for(int i = 0; i < kPlot.getNumUnits(); i++)
	{
		const CvUnit* pUnit = kPlot.getUnitByIndex(i);
		if(pUnit != NULL && !pUnit->isBarbarian())
			return false;
	}

	bool bAdjacent = false;
	for(int i = 0; i < NUM_DIRECTION_TYPES && !bAdjacent; i++)
	{
		CvPlot* pNext = plotDirection(kPlot.getX(), kPlot.getY(), (DirectionTypes)i);
		bAdjacent = pNext != NULL && pNext->getOwner() == kCity.getOwner() && pNext->GetCityPurchaseID() == kCity.GetID();
	}
	if(!bAdjacent)
		return false;

	// The closest city works a tile, so it would be of no use to this one
	int iLoop = 0;
	const int iDistance = plotDistance(kPlot.getX(), kPlot.getY(), kCity.getX(), kCity.getY());
	const CvPlayerAI& kOwner = GET_PLAYER(kCity.getOwner());
	for(const CvCity* pOther = kOwner.firstCity(&iLoop); pOther != NULL; pOther = kOwner.nextCity(&iLoop))
	{
		if(plotDistance(kPlot.getX(), kPlot.getY(), pOther->getX(), pOther->getY()) < iDistance)
			return false;
	}
	return true;
}

//	--------------------------------------------------------------------------------
/// All their land is in use, so the first of their cities that can gets one more tile: best one that the next plunder can improve, then
/// one with a resource that they cannot use yet, then any other. Among those a close one
void CvBarbarianTribes::ClaimLand(const Tribe& kTribe)
{
	const std::vector<CvCity*> vpBases = GetBases(kTribe);
	for(size_t i = 0; i < vpBases.size(); i++)
	{
		CvCity& kCity = *vpBases[i];
		std::vector<CvPlot*> vpBest;
		int iBest = 0;
		for(int j = 1; j < kCity.GetNumWorkablePlots(); j++)	// 0 is the city
		{
			CvPlot* pPlot = kCity.GetCityCitizens()->GetCityPlotFromIndex(j);
			if(pPlot == NULL || !IsFreeLand(kCity, *pPlot))
				continue;
			int iValue = 100 - plotDistance(pPlot->getX(), pPlot->getY(), kCity.getX(), kCity.getY());
			if(pPlot->getImprovementType() == NO_IMPROVEMENT && !GetUsefulBuilds(GET_PLAYER(kCity.getOwner()), *pPlot, false).empty())
				iValue += 200;
			else if(pPlot->getResourceType(kCity.getTeam()) != NO_RESOURCE)
				iValue += 100;
			if(iValue > iBest)
			{
				iBest = iValue;
				vpBest.clear();
			}
			if(iValue == iBest)
				vpBest.push_back(pPlot);
		}
		if(vpBest.empty())
			continue;
		const CvPlot& kPlot = *vpBest[GC.getGame().getJonRandNum(vpBest.size(), "Barbarian plunder claims a tile")];
		kCity.DoAcquirePlot(kPlot.getX(), kPlot.getY());
		return;
	}
}

//	--------------------------------------------------------------------------------
/// Plunder brings the cheapest building of the list that the king's own city could build, or that the next of his cities could
void CvBarbarianTribes::AddPlunderedBuilding(const Tribe& kTribe)
{
	const std::vector<CvCity*> vpBases = GetBases(kTribe);
	for(size_t i = 0; i < vpBases.size(); i++)
	{
		CvCity& kCity = *vpBases[i];
		BuildingTypes eCheapest = NO_BUILDING;
		int iLowest = 0;
		for(size_t j = 0; j < m_vePlunderBuildings.size(); j++)
		{
			const BuildingTypes eBuilding = m_vePlunderBuildings[j];
			const CvBuildingEntry* pkBuilding = GC.getBuildingInfo(eBuilding);
			// A captured city can have the unique building of its founder instead
			if(pkBuilding == NULL || kCity.GetNumBuildingClass((BuildingClassTypes)pkBuilding->GetBuildingClassType()) > 0 || !kCity.canConstruct(eBuilding))
				continue;
			const int iCost = kCity.getProductionNeeded(eBuilding);
			if(eCheapest == NO_BUILDING || iCost < iLowest)
			{
				eCheapest = eBuilding;
				iLowest = iCost;
			}
		}
		if(eCheapest != NO_BUILDING)
		{
			kCity.GetCityBuildings()->SetNumRealBuilding(eCheapest, 1);
			return;
		}
	}
}

//	--------------------------------------------------------------------------------
/// Someone pillaged this improvement, or plundered a trade route (NO_IMPROVEMENT)
void CvBarbarianTribes::DoPillaged(CvUnit& kUnit, ImprovementTypes eImprovement)
{
	const int iTurn = GC.getGame().getGameTurn();
	Tribe* pTribe = FindTribe(kUnit);
	if(pTribe == NULL)
		return;
	const bool bPlunder = IsPlunderUsed();
	if(bPlunder)
		HealFromPlunder(kUnit, eImprovement != NO_IMPROVEMENT);
	if(pTribe->iPillageTurn == iTurn)
		return;
	const bool bRoom = CountTroops(pTribe->iKing) < GetMaxUnits();
	if(!bRoom && !bPlunder)
		return;

	pTribe->iPillageTurn = iTurn;
	const int iKing = pTribe->iKing;
	if(bPlunder)
	{
		if(!AddPlunderedImprovement(*pTribe, eImprovement))
			ClaimLand(*pTribe);
		AddPlunderedBuilding(*pTribe);
	}
	for(int i = 0; bRoom && i < GC.getBARBARIAN_TRIBE_PILLAGE_UNITS(); i++)
	{
		pTribe = FindTribe(iKing);
		if(pTribe == NULL)
			return;
		AddFreeUnit(*pTribe);
	}
}

//	--------------------------------------------------------------------------------
/// This unit took a city. What becomes of it is decided when the fight is over (DoCaptured)
void CvBarbarianTribes::DoCityCaptured(const CvUnit& kUnit, int iCityID)
{
	Tribe* pTribe = FindTribe(kUnit);
	if(pTribe != NULL)
		pTribe->viCaptured.push_back(iCityID);
}

//	--------------------------------------------------------------------------------
std::vector<int> CvBarbarianTribes::GetLiving(int iKing)
{
	int iLoop = 0;
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	std::vector<int> viLiving;
	for(const CvUnit* pUnit = kBarbarians.firstUnit(&iLoop); pUnit != NULL; pUnit = kBarbarians.nextUnit(&iLoop))
	{
		if(pUnit->GetBarbarianTribe() == iKing && !pUnit->isDelayedDeath() && !pUnit->IsDead())
			viLiving.push_back(pUnit->GetID());
	}
	return viLiving;
}

//	--------------------------------------------------------------------------------
/// These units were alive before their tribe became weaker. They lose the hit points that they owed to it, but not their lives
void CvBarbarianTribes::KeepAlive(const std::vector<int>& viUnits)
{
	for(size_t i = 0; i < viUnits.size(); i++)
	{
		CvUnit* pUnit = GET_PLAYER(BARBARIAN_PLAYER).getUnit(viUnits[i]);
		if(pUnit != NULL && pUnit->IsDead())
			pUnit->setDamage(pUnit->GetMaxHitPoints() - 1);
	}
}

//	--------------------------------------------------------------------------------
/// Without its king a tribe falls apart. Its members are ordinary barbarians from now on, and the cities that it held fight for themselves
void CvBarbarianTribes::Dissolve(size_t iTribe)
{
	int iLoop = 0;
	const int iKing = m_vTribes[iTribe].iKing;
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	const std::vector<int> viLiving = GetLiving(iKing);

	m_vTribes.erase(m_vTribes.begin() + iTribe);
	for(CvUnit* pUnit = kBarbarians.firstUnit(&iLoop); pUnit != NULL; pUnit = kBarbarians.nextUnit(&iLoop))
	{
		if(pUnit->GetBarbarianTribe() == iKing)
			pUnit->SetBarbarianTribe(-1);
	}
	KeepAlive(viLiving);
}

//	--------------------------------------------------------------------------------
/// The level and the experience of a beaten king travel in the list of his promotions, under names that no promotion has.
/// That needs no field of their own in saved games, and a DLL that does not know them skips them
static const char* const KING_LEVEL = "BARBARIAN_KING_LEVEL";
static const char* const KING_EXPERIENCE = "BARBARIAN_KING_EXPERIENCE_TIMES_100";

//	--------------------------------------------------------------------------------
void CvBarbarianTribes::AddSurrender(const Tribe& kTribe, const CvUnit& kKing, PlayerTypes eVictor, int iCityID)
{
	Surrender kSurrender;
	kSurrender.iKing = kTribe.iKing;
	kSurrender.eVictor = eVictor;
	kSurrender.iCityID = iCityID;
	if(KeepsCities())
	{
		// Those that he has just taken are his as well
		kSurrender.viCities = kTribe.viHeld;
		kSurrender.viCities.insert(kSurrender.viCities.end(), kTribe.viCaptured.begin(), kTribe.viCaptured.end());
		kSurrender.viCities.erase(std::remove(kSurrender.viCities.begin(), kSurrender.viCities.end(), kTribe.iCityID), kSurrender.viCities.end());
	}
	kSurrender.iX = kKing.getX();
	kSurrender.iY = kKing.getY();
	kSurrender.iCombat = kKing.GetOwnBaseCombatStrength();
	kSurrender.iRangedCombat = kKing.GetBaseRangedCombatStrength();

	// initUnit grants the unit type's own promotions. Carry over the ones earned
	// in the field, including any unexpired cooldown with its actual time left.
	for(int i = 0; i < GC.getNumPromotionInfos(); i++)
	{
		const PromotionTypes ePromotion = (PromotionTypes)i;
		if(!kKing.isHasPromotion(ePromotion) || kKing.getUnitInfo().GetFreePromotions(i))
			continue;
		const CvPromotionEntry* pPromotion = GC.getPromotionInfo(ePromotion);
		if(pPromotion == NULL || pPromotion->IsLostWithUpgrade())
			continue;
		int iTurns = -1;
#ifdef MOD_GLOBAL_PROMOTIONS_REMOVAL
		if(pPromotion->CanAutoRemove())
		{
			iTurns = kKing.GetPromotionTurnsRemaining(ePromotion);
			if(iTurns <= 0)
				continue;
		}
#endif
		kSurrender.vPromotions.push_back(std::make_pair(FString::Hash(pPromotion->GetType()), iTurns));
	}
	if(kKing.getLevel() > 1 || kKing.getExperienceTimes100() > 0)
	{
		kSurrender.vPromotions.push_back(std::make_pair(FString::Hash(KING_LEVEL), kKing.getLevel()));
		kSurrender.vPromotions.push_back(std::make_pair(FString::Hash(KING_EXPERIENCE), kKing.getExperienceTimes100()));
	}
	m_vSurrenders.push_back(kSurrender);
}

//	--------------------------------------------------------------------------------
/// A player killed this unit. If it was a king, he and his city, or all that he kept, surrender once the fight is over (DoSurrenders).
void CvBarbarianTribes::DoKingBeaten(const CvUnit* pKing, PlayerTypes eVictor)
{
	for(size_t i = 0; i < m_vTribes.size() && pKing->getOwner() == BARBARIAN_PLAYER; i++)
	{
		if(m_vTribes[i].iUnitID != pKing->GetID())
			continue;
		// Only a civilization can hold a king. Beaten by a city-state he is gone, and his cities fight on without him.
		if(eVictor >= 0 && eVictor < MAX_MAJOR_CIVS)
			AddSurrender(m_vTribes[i], *pKing, eVictor, m_vTribes[i].iCityID);
		Dissolve(i);
		return;
	}
}

//	--------------------------------------------------------------------------------
/// A king surrenders with his city on conquest. Destruction (NO_PLAYER)
/// leaves him alive and either relocates the tribe or releases its members.
void CvBarbarianTribes::DoCityLost(int iCityID, PlayerTypes eNewOwner)
{
	for(size_t i = 0; i < m_vSurrenders.size(); i++)
	{
		Surrender& kSurrender = m_vSurrenders[i];
		if(kSurrender.iCityID == iCityID)
			kSurrender.iCityID = -1;
		kSurrender.viCities.erase(std::remove(kSurrender.viCities.begin(), kSurrender.viCities.end(), iCityID), kSurrender.viCities.end());
	}
	for(size_t i = 0; i < m_vTribes.size(); i++)
	{
		Tribe& kTribe = m_vTribes[i];
		if(std::find(kTribe.viHeld.begin(), kTribe.viHeld.end(), iCityID) != kTribe.viHeld.end())
		{
			const std::vector<int> viLiving = GetLiving(kTribe.iKing);
			kTribe.viHeld.erase(std::remove(kTribe.viHeld.begin(), kTribe.viHeld.end(), iCityID), kTribe.viHeld.end());
			KeepAlive(viLiving);
		}
		kTribe.viCaptured.erase(std::remove(kTribe.viCaptured.begin(), kTribe.viCaptured.end(), iCityID), kTribe.viCaptured.end());
		if(kTribe.iCityID != iCityID)
			continue;

		if(eNewOwner == NO_PLAYER)
		{
			if(!EnsureHome(kTribe))
				Dissolve(i);
			return;
		}

		CvUnit* pKing = GET_PLAYER(BARBARIAN_PLAYER).getUnit(kTribe.iUnitID);
		const bool bKing = pKing != NULL && !pKing->isDelayedDeath();
		if(bKing && eNewOwner >= 0 && eNewOwner < MAX_MAJOR_CIVS)
			AddSurrender(kTribe, *pKing, eNewOwner, -1);
		Dissolve(i);
		if(bKing)
			pKing->kill(true);
		return;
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
/// The closest plot to a place within this range where a captured king can be put, optionally only if no barbarian is close enough to
/// kill him there before his new owner can move him
static CvPlot* FindRoomForKing(const CvPlot& kPlace, int iRange, TeamTypes eTeam, DomainTypes eDomain, bool bSafe)
{
	for(int iRing = 0; iRing <= iRange; iRing++)
	{
		for(int iDX = -iRing; iDX <= iRing; iDX++)
		{
			for(int iDY = -iRing; iDY <= iRing; iDY++)
			{
				CvPlot* pPlot = plotXYWithRangeCheck(kPlace.getX(), kPlace.getY(), iDX, iDY, iRing);
				if(pPlot != NULL && plotDistance(kPlace.getX(), kPlace.getY(), pPlot->getX(), pPlot->getY()) == iRing && IsRoomForKing(*pPlot, eTeam, eDomain)
				    && (!bSafe || CountBarbarians(*pPlot, 3) == 0))
					return pPlot;
			}
		}
	}
	return NULL;
}

//	--------------------------------------------------------------------------------
/// Where does a captured king appear? Close to where he was beaten, or else by the closest safe city of the one who has him now
static CvPlot* FindPlaceForKing(CvPlayerAI& kVictor, const CvPlot& kPlace, DomainTypes eDomain)
{
	CvPlot* pBest = FindRoomForKing(kPlace, 5, kVictor.getTeam(), eDomain, true);
	if(pBest != NULL)
		return pBest;
	int iBestDistance = MAX_INT;
	int iLoop = 0;
	for(const CvCity* pCity = kVictor.firstCity(&iLoop); pCity != NULL; pCity = kVictor.nextCity(&iLoop))
	{
		const int iDistance = plotDistance(kPlace.getX(), kPlace.getY(), pCity->getX(), pCity->getY());
		CvPlot* pPlot = (iDistance < iBestDistance) ? FindRoomForKing(*pCity->plot(), 2, kVictor.getTeam(), eDomain, true) : NULL;
		if(pPlot == NULL)
			continue;
		iBestDistance = iDistance;
		pBest = pPlot;
	}
	if(pBest == NULL)
		pBest = FindRoomForKing(kPlace, 5, kVictor.getTeam(), eDomain, false);
	if(pBest == NULL && eDomain == DOMAIN_LAND && kVictor.getCapitalCity() != NULL)
		pBest = kVictor.getCapitalCity()->plot();
	return pBest;
}

//	--------------------------------------------------------------------------------
/// Does this player get the city by defeating a king or by taking his first city? What plunder can build stays there then
/// (CvPlayer::acquireCity)
bool CvBarbarianTribes::IsSurrendering(int iCityID, PlayerTypes eNewOwner)
{
	if(!IsPlunderUsed())
		return false;
	if(iCityID == m_iHandedOver)
		return true;
	for(size_t i = 0; i < m_vTribes.size(); i++)
	{
		if(m_vTribes[i].iCityID == iCityID)
			return true;
	}
	// They have beaten the king in this fight and walk into a city before it is handed over
	for(size_t i = 0; i < m_vSurrenders.size(); i++)
	{
		const Surrender& kSurrender = m_vSurrenders[i];
		if(kSurrender.eVictor == eNewOwner && (kSurrender.iCityID == iCityID || std::find(kSurrender.viCities.begin(), kSurrender.viCities.end(), iCityID) != kSurrender.viCities.end()))
			return true;
	}
	return false;
}

//	--------------------------------------------------------------------------------
bool CvBarbarianTribes::IsPlunderBuilding(BuildingTypes eBuilding)
{
	return std::find(m_vePlunderBuildings.begin(), m_vePlunderBuildings.end(), eBuilding) != m_vePlunderBuildings.end();
}

//	--------------------------------------------------------------------------------
/// Hand over beaten kings and their cities. This waits for the end of the fight: a captured unit that appears
/// inside a city which has not fallen yet would conquer it.
void CvBarbarianTribes::DoSurrenders()
{
	if(m_vSurrenders.empty())
		return;

	std::vector<Surrender> vSurrenders;
	vSurrenders.swap(m_vSurrenders);
	for(size_t i = 0; i < vSurrenders.size(); i++)
	{
		const Surrender& kSurrender = vSurrenders[i];
		CvPlayerAI& kVictor = GET_PLAYER(kSurrender.eVictor);
		CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
		CvCity* pCity = kBarbarians.getCity(kSurrender.iCityID);
		bool bBusy = pCity != NULL && (pCity->isFighting() || pCity->IsBusy());
		for(size_t j = 0; j < kSurrender.viCities.size(); j++)
		{
			const CvCity* pOther = kBarbarians.getCity(kSurrender.viCities[j]);
			bBusy = bBusy || (pOther != NULL && (pOther->isFighting() || pOther->IsBusy()));
		}
		if(bBusy)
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
			m_iHandedOver = kSurrender.iCityID;
			kVictor.acquireCity(pCity, true, false);
		}
		// Scripts and the end of an owner may change the others while one is handed over, so each is looked up when its turn comes
		int iOthers = 0;
		for(size_t j = 0; j < kSurrender.viCities.size(); j++)
		{
			CvCity* pOther = kBarbarians.getCity(kSurrender.viCities[j]);
			if(pOther == NULL)
				continue;
			m_iHandedOver = kSurrender.viCities[j];
			kVictor.acquireCity(pOther, true, false);
			iOthers++;
		}
		m_iHandedOver = -1;

		const CvBarbarianKingEntry& kKing = *m_vpKingInfos[kSurrender.iKing];
		CvUnitEntry* pkUnit = GC.getUnitInfo(kKing.GetUnitType());
		const DomainTypes eDomain = (DomainTypes)pkUnit->GetDomainType();
		const CvPlot* pPlace = GC.getMap().plot(kSurrender.iX, kSurrender.iY);
		CvPlot* pRoom = (pPlace != NULL) ? FindPlaceForKing(kVictor, *pPlace, eDomain) : NULL;
		if(pRoom == NULL)
			continue;

		CvUnit* pUnit = kVictor.initUnit(kKing.GetUnitType(), pRoom->getX(), pRoom->getY(), (UnitAITypes)pkUnit->GetDefaultUnitAIType());
		if(pUnit == NULL)
			continue;
		pUnit->SetBaseCombatStrength(kSurrender.iCombat);
		if(kSurrender.iRangedCombat > 0)
			pUnit->SetBaseRangedCombatStrength(kSurrender.iRangedCombat);
		// He also keeps his Moves and the way into the ocean. Both follow from what barbarians know, so they are not part of the surrender
		UpdateKingStrength(*pUnit, kKing);
		for(size_t j = 0; j < kSurrender.vPromotions.size(); j++)
		{
			const uint uiHash = kSurrender.vPromotions[j].first;
			const int iTurns = kSurrender.vPromotions[j].second;
			if(uiHash == FString::Hash(KING_LEVEL))
			{
				pUnit->setLevel(iTurns);
				continue;
			}
			if(uiHash == FString::Hash(KING_EXPERIENCE))
			{
				// On top of what his new owner gives to every new unit, and in proportion to what a level costs there (CvUnit::convert)
				const int iExperience = (int)((long long)iTurns * max(1, 100 + kVictor.getLevelExperienceModifier()) / 100);
				pUnit->setExperienceTimes100(pUnit->getExperienceTimes100() + iExperience);
				continue;
			}
			const PromotionTypes ePromotion = (PromotionTypes)GC.getInfoTypeForHash(uiHash, true);
			if(ePromotion < 0 || ePromotion >= GC.getNumPromotionInfos())
				continue;
			const CvPromotionEntry* pPromotion = GC.getPromotionInfo(ePromotion);
			if(pPromotion == NULL || FString::Hash(pPromotion->GetType()) != uiHash)
				continue;
#ifdef MOD_GLOBAL_PROMOTIONS_REMOVAL
			if(iTurns > 0 && pPromotion->GetRemoveAfterXTurns() <= 0)
				continue;
#else
			if(iTurns > 0)
				continue;
#endif
			pUnit->setHasPromotion(ePromotion, true);
#ifdef MOD_GLOBAL_PROMOTIONS_REMOVAL
			if(iTurns > 0)
				pUnit->SetPromotionTurnsRemaining(ePromotion, iTurns);
#endif
		}
		pUnit->setDamage(pUnit->GetMaxHitPoints() / 2);
		pUnit->finishMoves();
		pUnit->testPromotionReady();

		CvNotifications* pNotifications = kVictor.GetNotifications();
		if(pNotifications != NULL)
		{
			const char* szMessage = strCity.empty() ? "TXT_KEY_NOTIFICATION_BARBARIAN_KING_CAPTURED" : "TXT_KEY_NOTIFICATION_BARBARIAN_KING_SURRENDERED";
			if(iOthers > 0)
				szMessage = strCity.empty() ? "TXT_KEY_NOTIFICATION_BARBARIAN_EMPIRE_CAPTURED" : "TXT_KEY_NOTIFICATION_BARBARIAN_EMPIRE_SURRENDERED";
			Localization::String strMessage = Localization::Lookup(szMessage);
			strMessage << pUnit->getUnitInfo().GetTextKey();
			if(!strCity.empty())
				strMessage << strCity.c_str();
			if(iOthers > 0)
				strMessage << iOthers;
			Localization::String strSummary = Localization::Lookup("TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_KING_CAPTURED");
			pNotifications->Add(NOTIFICATION_GENERIC, strMessage.toUTF8(), strSummary.toUTF8(), pRoom->getX(), pRoom->getY(), -1);
		}
	}
}

//	--------------------------------------------------------------------------------
//	TURNCOATS
//	With Raging Barbarians, if a mod wants it, the units that a tribe kills join it. A dying unit keeps the number of the tribe
//	(CvUnit::GetBarbarianTribe, which is part of saved games and means nothing else for a unit that is not barbarian) until the fight on
//	screen is over and it is deleted. Only then does the new unit appear, so its old owner has lost it like any other.
//	--------------------------------------------------------------------------------

/// This unit is dying. Will it join the tribe? NULL = the killer has none
void CvBarbarianTribes::MarkTurncoat(CvUnit& kUnit, const Tribe* pTribe)
{
	if(kUnit.isBarbarian())
		return;
	kUnit.SetBarbarianTribe(-1);
	const int iChance = GC.getBARBARIAN_TRIBE_RAGING_TURNCOAT_CHANCE();
	if(pTribe == NULL || iChance <= 0 || !GC.getGame().isOption(GAMEOPTION_RAGING_BARBARIANS))
		return;
	if(!kUnit.IsCombatUnit() || kUnit.getDomainType() == DOMAIN_AIR || kUnit.IsImmobile() || kUnit.isSuicide() || kUnit.isEmbarked() || kUnit.isCargo())
		return;
	// A king who was won over serves no other king, whatever he fights as by now
	if(GetKingUnit(kUnit) != NO_UNIT)
		return;
	if(GC.getGame().randRangeExclusive(0, 100, CvSeeder::fromRaw(0x7c0a7e51).mix(kUnit.GetID()).mix(kUnit.getOwner()).mix(kUnit.plot()->GetPseudoRandomSeed())) < iChance)
		kUnit.SetBarbarianTribe(pTribe->iKing);
}

//	--------------------------------------------------------------------------------
/// A unit of this player, or -1 = somebody or something else of his, has killed a unit
void CvBarbarianTribes::DoUnitKilled(CvUnit& kUnit, PlayerTypes eKiller, int iKillerUnit)
{
	const CvUnit* pKiller = (eKiller == BARBARIAN_PLAYER && iKillerUnit != -1) ? GET_PLAYER(eKiller).getUnit(iKillerUnit) : NULL;
	MarkTurncoat(kUnit, (pKiller != NULL) ? FindTribe(*pKiller) : NULL);
}

//	--------------------------------------------------------------------------------
/// The same for a city. CvUnit::setDamage takes its ID for that of a unit, so this is called afterwards and decides again
void CvBarbarianTribes::DoUnitKilledByCity(CvUnit& kUnit, const CvCity& kCity)
{
	if(kUnit.isDelayedDeath())
		MarkTurncoat(kUnit, kCity.isBarbarian() ? FindTribeOfCity(kCity.GetID()) : NULL);
}

//	--------------------------------------------------------------------------------
/// What is left of a unit that is about to be deleted, if it joins a tribe
bool CvBarbarianTribes::GetTurncoat(const CvUnit& kUnit, Turncoat& kTurncoat)
{
	if(kUnit.isBarbarian() || kUnit.plot() == NULL || FindTribe(kUnit.GetBarbarianTribe()) == NULL)
		return false;

	kTurncoat.eUnit = kUnit.getUnitType();
	kTurncoat.eOldOwner = kUnit.getOwner();
	kTurncoat.iTribe = kUnit.GetBarbarianTribe();
	kTurncoat.iX = kUnit.getX();
	kTurncoat.iY = kUnit.getY();
	kTurncoat.iLevel = kUnit.getLevel();
	kTurncoat.iExperienceTimes100 = kUnit.getExperienceTimes100();
	// Without the bonuses for kills and those of promotions, which it gets again on its own
	kTurncoat.iCombat = kUnit.GetRawBaseCombatStrength();
	kTurncoat.iRangedCombat = kUnit.GetRawBaseRangedCombatStrength();
	kTurncoat.iCombatFromKills = kUnit.GetCombatStrengthChangeFromKilledUnits();
	kTurncoat.iRangedCombatFromKills = kUnit.GetRangedCombatStrengthChangeFromKilledUnits();
	kTurncoat.iTotalKills = kUnit.GetTotalKills();
	kTurncoat.iHitPointsFromCities = kUnit.getMaxHitPointsChangeFromRazedCityPop();
	kTurncoat.strName = kUnit.getNameNoDesc();
	kTurncoat.vPromotions.clear();
	for(int i = 0; i < GC.getNumPromotionInfos(); i++)
	{
		const PromotionTypes ePromotion = (PromotionTypes)i;
		if(!kUnit.isHasPromotion(ePromotion))
			continue;
		int iTurns = -1;
#ifdef MOD_GLOBAL_PROMOTIONS_REMOVAL
		iTurns = kUnit.GetPromotionTurnsRemaining(ePromotion);
#endif
		kTurncoat.vPromotions.push_back(std::make_pair(ePromotion, iTurns));
	}
	return true;
}

//	--------------------------------------------------------------------------------
/// The plot where it fell, or else the free one beside it that is closest to the tribe, and so to the killer. NULL = there is none
CvPlot* CvBarbarianTribes::FindRoomForTurncoat(const Turncoat& kTurncoat)
{
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	const bool bShip = GC.getUnitInfo(kTurncoat.eUnit)->GetDomainType() == DOMAIN_SEA;
	const CvPlot& kPlace = *GC.getMap().plot(kTurncoat.iX, kTurncoat.iY);
	CvPlot* pBest = NULL;
	int iBestDistance = MAX_INT;
	for(int iDX = -1; iDX <= 1; iDX++)
	{
		for(int iDY = -1; iDY <= 1; iDY++)
		{
			CvPlot* pPlot = plotXYWithRangeCheck(kPlace.getX(), kPlace.getY(), iDX, iDY, 1);
			if(pPlot == NULL || pPlot->isCity() || pPlot->isWater() != bShip || pPlot->isImpassable() || pPlot->isMountain())
				continue;
			if(pPlot->getImprovementType() == GC.getGame().GetBarbarianCampImprovementType())
				continue;
			// Early ships cannot leave the coast
			if(bShip && !pPlot->isShallowWater() && (kPlace.isShallowWater() || !kPlace.isWater()))
				continue;
			int iTroops = 0;
			bool bEnemy = false;
			for(int i = 0; i < pPlot->getNumUnits(); i++)
			{
				const CvUnit* pUnit = pPlot->getUnitByIndex(i);
				if(pUnit == NULL || pUnit->isDelayedDeath())
					continue;
				bEnemy = bEnemy || !pUnit->isBarbarian();
				if(pUnit->IsCombatUnit() && !pUnit->isCargo())
					iTroops++;
			}
			if(bEnemy || iTroops >= pPlot->getUnitLimit())
				continue;
			if(pPlot == &kPlace)
				return pPlot;

			int iDistance = MAX_INT - 1;
			int iLoop = 0;
			for(const CvUnit* pUnit = kBarbarians.firstUnit(&iLoop); pUnit != NULL; pUnit = kBarbarians.nextUnit(&iLoop))
			{
				if(pUnit->GetBarbarianTribe() == kTurncoat.iTribe && !pUnit->isDelayedDeath())
					iDistance = min(iDistance, plotDistance(pPlot->getX(), pPlot->getY(), pUnit->getX(), pUnit->getY()));
			}
			if(iDistance < iBestDistance)
			{
				iBestDistance = iDistance;
				pBest = pPlot;
			}
		}
	}
	return pBest;
}

//	--------------------------------------------------------------------------------
/// The old unit is gone and a new one like it joins the tribe, unless a mod keeps the tribe within its limit. It waits for the tribe's next turn
void CvBarbarianTribes::AddTurncoat(const Turncoat& kTurncoat)
{
	const Tribe* pTribe = FindTribe(kTurncoat.iTribe);
	// Counted here and not when the unit dies, so that several who die in one turn find those who joined before them
	if(pTribe != NULL && GC.getBARBARIAN_TRIBE_TURNCOAT_WITHIN_LIMIT() != 0 && CountTroops(pTribe->iKing) >= GetMaxUnits())
		return;
	CvPlot* pPlot = (pTribe != NULL) ? FindRoomForTurncoat(kTurncoat) : NULL;
	if(pPlot == NULL)
		return;
	const CvUnitEntry& kInfo = *GC.getUnitInfo(kTurncoat.eUnit);
	CvUnit* pUnit = GET_PLAYER(BARBARIAN_PLAYER).initUnit(kTurncoat.eUnit, pPlot->getX(), pPlot->getY(), (UnitAITypes)kInfo.GetDefaultUnitAIType());
	if(pUnit == NULL)
		return;
	pUnit->SetBarbarianTribe(kTurncoat.iTribe);

	// It has the promotions that it had, and not those that new units of its type begin with if it had lost them. Only the way over the sea
	// is that of all barbarians
	size_t iNext = 0;
	for(int i = 0; i < GC.getNumPromotionInfos(); i++)
	{
		const PromotionTypes ePromotion = (PromotionTypes)i;
		const bool bHad = iNext < kTurncoat.vPromotions.size() && kTurncoat.vPromotions[iNext].first == ePromotion;
		const int iTurns = bHad ? kTurncoat.vPromotions[iNext++].second : -1;
		const CvPromotionEntry* pkPromotion = GC.getPromotionInfo(ePromotion);
		if(pkPromotion == NULL || pkPromotion->IsAllowsEmbarkation() || pkPromotion->IsEmbarkedAllWater() || pkPromotion->IsEmbarkedDeepWater())
			continue;
		if(bHad || kInfo.GetFreePromotions(i))
			pUnit->setHasPromotion(ePromotion, bHad);
#ifdef MOD_GLOBAL_PROMOTIONS_REMOVAL
		if(bHad && iTurns > 0)
			pUnit->SetPromotionTurnsRemaining(ePromotion, iTurns);
#endif
	}
	pUnit->setLevel(kTurncoat.iLevel);
	pUnit->setExperienceTimes100(kTurncoat.iExperienceTimes100);
	pUnit->SetBaseCombatStrength(kTurncoat.iCombat);
	pUnit->SetBaseRangedCombatStrength(kTurncoat.iRangedCombat);
	pUnit->SetCombatStrengthChangeFromKilledUnits(kTurncoat.iCombatFromKills);
	pUnit->SetRangedCombatStrengthChangeFromKilledUnits(kTurncoat.iRangedCombatFromKills);
	pUnit->SetTotalKills(kTurncoat.iTotalKills);
	pUnit->setMaxHitPointsChangeFromRazedCityPop(kTurncoat.iHitPointsFromCities);
	pUnit->setName(kTurncoat.strName);

	const int iMaxHitPoints = pUnit->GetMaxHitPoints();
	pUnit->setDamage(iMaxHitPoints - range(iMaxHitPoints * GC.getBARBARIAN_TRIBE_TURNCOAT_HEALTH_PERCENT() / 100, 1, iMaxHitPoints));
	pUnit->setMoves(pUnit->maxMoves());
	if(GET_PLAYER(BARBARIAN_PLAYER).isTurnActive())
	{
		// Units get their moves back at the end of their turn, so during the turn of somebody else it has to keep them for the next one
		pUnit->finishMoves();
		pUnit->SetTurnProcessed(true);
	}

	// Its old owner hears of it once per turn, however many there are
	CvNotifications* pNotifications = GET_PLAYER(kTurncoat.eOldOwner).GetNotifications();
	const int iTurn = GC.getGame().getGameTurn();
	if(pNotifications == NULL || kTurncoat.eOldOwner >= MAX_MAJOR_CIVS || m_aiTurncoatNews[kTurncoat.eOldOwner] == iTurn)
		return;
	m_aiTurncoatNews[kTurncoat.eOldOwner] = iTurn;
	Localization::String strMessage = Localization::Lookup("TXT_KEY_NOTIFICATION_BARBARIAN_TURNCOAT");
	strMessage << GC.getUnitInfo(m_vpKingInfos[pTribe->iKing]->GetUnitType())->GetTextKey() << kInfo.GetTextKey();
	Localization::String strSummary = Localization::Lookup("TXT_KEY_NOTIFICATION_SUMMARY_BARBARIAN_TURNCOAT");
	pNotifications->Add(NOTIFICATION_BARBARIAN, strMessage.toUTF8(), strSummary.toUTF8(), pPlot->getX(), pPlot->getY(), -1);
}

//	--------------------------------------------------------------------------------
//	ORDERS OF HUMANS
//	Every computer of a multiplayer game carries out the orders of all players in the same sequence, but it updates its game on its own clock,
//	and more than one order can come in between two updates. If a beaten king waited for the next update (CvPlayer::updateTimers), the next
//	order would find him and his cities with their new owner on one computer and not yet on another. So this happens at the end of the order
//	that beat him. Whatever happens outside of orders happens within an update, which finishes it as before.
//	--------------------------------------------------------------------------------
void CvBarbarianTribes::FinishOrder()
{
	// Decided only by what is part of saved games, so that somebody who has just joined decides alike. m_bMarked is not saved, but it
	// only skips a search that would find nothing: it is set by every mark and by loading, and cleared when a search meets no mark at all
	bool bPending = !m_vSurrenders.empty();
	if(!bPending && (m_vTribes.empty() || !m_bMarked))
		return;
	bool bMarked = false;
	for(int i = 0; i < MAX_PLAYERS && !bPending; i++)
	{
		int iLoop = 0;
		const CvPlayerAI& kPlayer = GET_PLAYER((PlayerTypes)i);
		for(const CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL && !bPending; pUnit = kPlayer.nextUnit(&iLoop))
		{
			if(pUnit->isBarbarian() || pUnit->GetBarbarianTribe() < 0)
				continue;
			bMarked = true;
			bPending = pUnit->isDelayedDeath() && FindTribe(pUnit->GetBarbarianTribe()) != NULL;
		}
	}
	if(!bPending)
	{
		m_bMarked = bMarked;
		return;
	}

	// The same steps as in an update: first the dead leave the map, and those who join a tribe appear, then the king is handed over
	for(int i = 0; i < MAX_PLAYERS; i++)
	{
		int iLoop = 0;
		CvPlayerAI& kPlayer = GET_PLAYER((PlayerTypes)i);
		if(!kPlayer.isAlive())
			continue;
		for(CvUnit* pUnit = kPlayer.firstUnit(&iLoop); pUnit != NULL; pUnit = kPlayer.nextUnit(&iLoop))
		{
			// Not doDelayedDeath: that waits for the timer of the last mission, which depends on what this computer shows
			if(pUnit->isDelayedDeath() && !pUnit->isFighting())
				pUnit->kill(false);
		}
	}
	DoSurrenders();
}

//	--------------------------------------------------------------------------------
//	SAVED GAMES
//	--------------------------------------------------------------------------------
void CvBarbarianTribes::Reset()
{
	m_vbKingSeen.assign(m_vpKingInfos.size(), false);
	m_vTribes.clear();
	m_vSurrenders.clear();
	m_vDeletedUnits.clear();
	m_bMarked = true;
	std::fill(m_aiTurncoatNews, m_aiTurncoatNews + MAX_MAJOR_CIVS, -1);
	CvBarbarianTribeAI::Reset();
}

//	--------------------------------------------------------------------------------
static void ReadList(FDataStream& kStream, std::vector<int>& viList)
{
	int iCount = 0;
	kStream >> iCount;
	viList.clear();
	for(int i = 0; i < iCount; i++)
	{
		int iValue = -1;
		kStream >> iValue;
		viList.push_back(iValue);
	}
}

//	--------------------------------------------------------------------------------
static void WriteList(FDataStream& kStream, const std::vector<int>& viList)
{
	kStream << (int)viList.size();
	for(size_t i = 0; i < viList.size(); i++)
	{
		kStream << viList[i];
	}
}

//	--------------------------------------------------------------------------------
static void ReadCampaign(FDataStream& kStream, CvBarbarianTribes::Campaign& kCampaign)
{
	int iStrategy = CvBarbarianTribes::STRATEGY_GATHER;
	int iPhase = CvBarbarianTribes::PHASE_MARCH;
	int iEnemy = NO_PLAYER;
	kStream >> iStrategy >> iPhase >> iEnemy >> kCampaign.iCityID >> kCampaign.iLandMeeting >> kCampaign.iSeaMeeting >> kCampaign.iPhaseTurn >> kCampaign.iMarchUntil;
	kStream >> kCampaign.iMeetingTurn >> kCampaign.iCommitUntil >> kCampaign.iStrength >> kCampaign.iNextTurn;
	kCampaign.eStrategy = (CvBarbarianTribes::Strategy)iStrategy;
	kCampaign.ePhase = (CvBarbarianTribes::Phase)iPhase;
	kCampaign.eEnemy = (PlayerTypes)iEnemy;
	ReadList(kStream, kCampaign.viUnits);
}

//	--------------------------------------------------------------------------------
static void WriteCampaign(FDataStream& kStream, const CvBarbarianTribes::Campaign& kCampaign)
{
	kStream << (int)kCampaign.eStrategy << (int)kCampaign.ePhase << (int)kCampaign.eEnemy << kCampaign.iCityID << kCampaign.iLandMeeting << kCampaign.iSeaMeeting;
	kStream << kCampaign.iPhaseTurn << kCampaign.iMarchUntil << kCampaign.iMeetingTurn << kCampaign.iCommitUntil << kCampaign.iStrength << kCampaign.iNextTurn;
	WriteList(kStream, kCampaign.viUnits);
}

//	--------------------------------------------------------------------------------
/// Version 3 had raids. They are over in a game that goes on with tribes, and only the units are still of interest
static void ReadOldRaid(FDataStream& kStream, std::vector<int>& viUnits)
{
	bool bValue = false;
	int iValue = 0;
	int iCount = 0;
	kStream >> iValue >> bValue >> bValue;
	for(int i = 0; i < 10; i++)
	{
		kStream >> iValue;
	}
	kStream >> iCount;
	for(int i = 0; i < iCount; i++)
	{
		int iUnitID = -1;
		kStream >> iUnitID >> iValue;
		viUnits.push_back(iUnitID);
	}
}

//	--------------------------------------------------------------------------------
/// Serialization Read. The version is that of CvBarbarians: 2 = kings, 3 = their raids, 4 = tribes,
/// 5 = promotions of beaten kings, 6 = all the cities that they lose
void CvBarbarianTribes::Read(FDataStream& kStream, uint uiVersion)
{
	m_bMarked = true;
	int iCount = 0;
	uint uiHash = 0;
	kStream >> iCount;
	for(int i = 0; i < iCount; i++)
	{
		kStream >> uiHash;
		const int iKing = FindKingInfo(uiHash);
		if(iKing >= 0)
			m_vbKingSeen[iKing] = true;
	}

	kStream >> iCount;
	for(int i = 0; i < iCount; i++)
	{
		Tribe kTribe;
		kStream >> uiHash >> kTribe.iUnitID >> kTribe.iCityID;
		if(uiVersion >= 4)
		{
			ReadList(kStream, kTribe.viHeld);
			ReadList(kStream, kTribe.viCaptured);
			kStream >> kTribe.iBurned >> kTribe.iPillageTurn;
			ReadCampaign(kStream, kTribe.kCampaign);
		}
		else if(uiVersion == 3)
		{
			ReadOldRaid(kStream, kTribe.kCampaign.viUnits);
		}
		kTribe.iKing = FindKingInfo(uiHash);
		if(kTribe.iKing >= 0)
			m_vTribes.push_back(kTribe);
	}

	kStream >> iCount;
	for(int i = 0; i < iCount; i++)
	{
		Surrender kSurrender;
		int iVictor = NO_PLAYER;
		kStream >> uiHash >> iVictor >> kSurrender.iCityID >> kSurrender.iX >> kSurrender.iY >> kSurrender.iCombat >> kSurrender.iRangedCombat;
		if(uiVersion >= 5)
		{
			int iPromotions = 0;
			kStream >> iPromotions;
			for(int j = 0; j < iPromotions; j++)
			{
				uint uiPromotion = 0;
				int iTurns = -1;
				kStream >> uiPromotion >> iTurns;
				kSurrender.vPromotions.push_back(std::make_pair(uiPromotion, iTurns));
			}
		}
		if(uiVersion >= 6)
			ReadList(kStream, kSurrender.viCities);
		kSurrender.iKing = FindKingInfo(uiHash);
		kSurrender.eVictor = (PlayerTypes)iVictor;
		if(kSurrender.iKing >= 0)
			m_vSurrenders.push_back(kSurrender);
	}

	if(uiVersion < 4)
		AdoptTroops();
}

//	--------------------------------------------------------------------------------
/// Before there were tribes, a king commanded his raiders and whoever was close to his city, except the guards of camps
void CvBarbarianTribes::AdoptTroops()
{
	int iLoop = 0;
	CvPlayerAI& kBarbarians = GET_PLAYER(BARBARIAN_PLAYER);
	for(CvUnit* pUnit = kBarbarians.firstUnit(&iLoop); pUnit != NULL && !m_vTribes.empty(); pUnit = kBarbarians.nextUnit(&iLoop))
	{
		if(!pUnit->IsCombatUnit() || pUnit->plot() == NULL)
			continue;
		const bool bCamp = pUnit->plot()->getImprovementType() == GC.getGame().GetBarbarianCampImprovementType();
		int iBestDistance = 6;
		for(size_t i = 0; i < m_vTribes.size(); i++)
		{
			const Tribe& kTribe = m_vTribes[i];
			const CvCity* pCity = kBarbarians.getCity(kTribe.iCityID);
			int iDistance = iBestDistance;
			if(kTribe.iUnitID == pUnit->GetID() || kTribe.kCampaign.HasUnit(pUnit->GetID()))
				iDistance = -1;
			else if(pCity != NULL && !bCamp)
				iDistance = plotDistance(pUnit->getX(), pUnit->getY(), pCity->getX(), pCity->getY());
			if(iDistance < iBestDistance)
			{
				iBestDistance = iDistance;
				pUnit->SetBarbarianTribe(kTribe.iKing);
			}
		}
	}
	for(size_t i = 0; i < m_vTribes.size(); i++)
	{
		m_vTribes[i].kCampaign = Campaign();
	}
}

//	--------------------------------------------------------------------------------
/// Serialization Write
void CvBarbarianTribes::Write(FDataStream& kStream)
{
	std::vector<uint> vuiSeen;
	for(size_t i = 0; i < m_vbKingSeen.size(); i++)
	{
		if(m_vbKingSeen[i])
			vuiSeen.push_back(GetKingHash((int)i));
	}
	kStream << (int)vuiSeen.size();
	for(size_t i = 0; i < vuiSeen.size(); i++)
	{
		kStream << vuiSeen[i];
	}

	kStream << (int)m_vTribes.size();
	for(size_t i = 0; i < m_vTribes.size(); i++)
	{
		const Tribe& kTribe = m_vTribes[i];
		kStream << GetKingHash(kTribe.iKing) << kTribe.iUnitID << kTribe.iCityID;
		WriteList(kStream, kTribe.viHeld);
		WriteList(kStream, kTribe.viCaptured);
		kStream << kTribe.iBurned << kTribe.iPillageTurn;
		WriteCampaign(kStream, kTribe.kCampaign);
	}

	kStream << (int)m_vSurrenders.size();
	for(size_t i = 0; i < m_vSurrenders.size(); i++)
	{
		const Surrender& kSurrender = m_vSurrenders[i];
		kStream << GetKingHash(kSurrender.iKing) << (int)kSurrender.eVictor << kSurrender.iCityID;
		kStream << kSurrender.iX << kSurrender.iY << kSurrender.iCombat << kSurrender.iRangedCombat;
		kStream << (int)kSurrender.vPromotions.size();
		for(size_t j = 0; j < kSurrender.vPromotions.size(); j++)
			kStream << kSurrender.vPromotions[j].first << kSurrender.vPromotions[j].second;
		WriteList(kStream, kSurrender.viCities);
	}
}
