/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */

#include "CvGameCoreDLLPCH.h"
#include "ICvDLLUserInterface.h"
#include "CvGameCoreUtils.h"
#include "CvDiplomacyAI.h"
#include "CvMinorCivAI.h"
#include "CvCityStateUAClasses.h"
#include "CvDealAI.h"

// must be included after all other headers
#include "LintFree.h"

//=====================================
// TradeableItems
//====================================

/// Serialization read
FDataStream& operator>>(FDataStream& loadFrom, TradeableItems& writeTo)
{
	int v;
	loadFrom >> v;
	writeTo = static_cast<TradeableItems>(v);
	return loadFrom;
}

/// Serialization write
FDataStream& operator<<(FDataStream& saveTo, const TradeableItems& readFrom)
{
	saveTo << static_cast<int>(readFrom);
	return saveTo;
}

//====================================
// CvTradedItem
//====================================

/// Constructor
CvTradedItem::CvTradedItem()
{
	m_eItemType = TRADE_ITEM_NONE;
	m_iDuration = 0;
	m_iFinalTurn = 0;
	m_iData1 = 0;
	m_iData2 = 0;
	m_iData3 = 0;
	m_bFlag1 = false;
	m_eFromPlayer = NO_PLAYER;
	m_bFromRenewed = false;
	m_bToRenewed = false;
}

/// Equals operator
bool CvTradedItem::operator==(const CvTradedItem& rhs) const
{
	return (m_eItemType == rhs.m_eItemType &&
	        m_iData1 == rhs.m_iData1 &&
	        m_iData2 == rhs.m_iData2 &&
			m_iData3 == rhs.m_iData3 &&
			m_bFlag1 == rhs.m_bFlag1 &&
	        m_eFromPlayer == rhs.m_eFromPlayer &&
	        m_iDuration == rhs.m_iDuration &&
	        m_iFinalTurn == rhs.m_iFinalTurn);
}

FDataStream& OldLoad(FDataStream& loadFrom, CvTradedItem& writeTo)
{
	loadFrom >> writeTo.m_eItemType;
	loadFrom >> writeTo.m_iDuration;
	loadFrom >> writeTo.m_iFinalTurn;
	loadFrom >> writeTo.m_iData1;
	loadFrom >> writeTo.m_iData2;
	loadFrom >> writeTo.m_eFromPlayer;
	writeTo.m_bFromRenewed = false;
	writeTo.m_bToRenewed = false;
	return loadFrom;
}

/// Serialization read
FDataStream& operator>>(FDataStream& loadFrom, CvTradedItem& writeTo)
{
	uint uiVersion;
	loadFrom >> uiVersion;
	MOD_SERIALIZE_INIT_READ(loadFrom);
	loadFrom >> writeTo.m_eItemType;
	loadFrom >> writeTo.m_iDuration;
	loadFrom >> writeTo.m_iFinalTurn;
	loadFrom >> writeTo.m_iData1;
	loadFrom >> writeTo.m_iData2;
	if (uiVersion >= 2)
	{
		loadFrom >> writeTo.m_iData3;
		loadFrom >> writeTo.m_bFlag1;
	}
	else
	{
		writeTo.m_iData3 = 0;
		writeTo.m_bFlag1 = false;
	}
	loadFrom >> writeTo.m_eFromPlayer;
	loadFrom >> writeTo.m_bFromRenewed;
	loadFrom >> writeTo.m_bToRenewed;
	return loadFrom;
}

/// Serialization write
FDataStream& operator<<(FDataStream& saveTo, const CvTradedItem& readFrom)
{
	uint uiVersion = 2;
	saveTo << uiVersion;
	MOD_SERIALIZE_INIT_WRITE(saveTo);
	saveTo << readFrom.m_eItemType;
	saveTo << readFrom.m_iDuration;
	saveTo << readFrom.m_iFinalTurn;
	saveTo << readFrom.m_iData1;
	saveTo << readFrom.m_iData2;
	saveTo << readFrom.m_iData3;
	saveTo << readFrom.m_bFlag1;
	saveTo << readFrom.m_eFromPlayer;
	saveTo << readFrom.m_bFromRenewed;
	saveTo << readFrom.m_bToRenewed;
	return saveTo;
}

//=====================================
// CvDeal
//=====================================

/// Constructor
CvDeal::CvDeal()
{
	m_eFromPlayer = NO_PLAYER;
	m_eToPlayer = NO_PLAYER;
	m_ePeaceTreatyType = NO_PEACE_TREATY_TYPE;
	m_eSurrenderingPlayer = NO_PLAYER;
	m_eDemandingPlayer = NO_PLAYER;
	m_eRequestingPlayer = NO_PLAYER;
	m_TradedItems.clear();
	m_iStartTurn = 0;
	m_bConsideringForRenewal = false;
	m_bCheckedForRenewal = false;
	m_bDealCancelled = false;
}

/// Constructor with typical parameters
CvDeal::CvDeal(PlayerTypes eFromPlayer, PlayerTypes eToPlayer)
{
	m_eFromPlayer = eFromPlayer;
	m_eToPlayer = eToPlayer;
	m_TradedItems.clear();
	m_bConsideringForRenewal = false;
	m_bCheckedForRenewal = false;
	m_bDealCancelled = false;
}

/// Copy Constructor with typical parameters
CvDeal::CvDeal(const CvDeal& source)
{
	m_eFromPlayer = source.m_eFromPlayer;
	m_eToPlayer = source.m_eToPlayer;
	m_iDuration = source.m_iDuration;
	m_iFinalTurn = source.m_iFinalTurn;
	m_iStartTurn = source.m_iStartTurn;
	m_ePeaceTreatyType = source.m_ePeaceTreatyType;
	m_eSurrenderingPlayer = source.m_eSurrenderingPlayer;
	m_eDemandingPlayer = source.m_eDemandingPlayer;
	m_eRequestingPlayer = source.m_eRequestingPlayer;
	m_bConsideringForRenewal = source.m_bConsideringForRenewal;
	m_bCheckedForRenewal = source.m_bCheckedForRenewal;
	m_bDealCancelled = source.m_bDealCancelled;
	m_TradedItems.clear();
	TradedItemList::const_iterator it;
	for(it = source.m_TradedItems.begin(); it != source.m_TradedItems.end(); ++it)
	{
		m_TradedItems.push_back(*it);
	}
}

/// Destructor
CvDeal::~CvDeal()
{
}

/// Overloaded assignment operator
CvDeal& CvDeal::operator=(const CvDeal& source)
{
	m_eFromPlayer = source.m_eFromPlayer;
	m_eToPlayer = source.m_eToPlayer;
	m_iDuration = source.m_iDuration;
	m_iFinalTurn = source.m_iFinalTurn;
	m_iStartTurn = source.m_iStartTurn;
	m_ePeaceTreatyType = source.m_ePeaceTreatyType;
	m_eSurrenderingPlayer = source.m_eSurrenderingPlayer;
	m_eDemandingPlayer = source.m_eDemandingPlayer;
	m_eRequestingPlayer = source.m_eRequestingPlayer;
	m_bConsideringForRenewal = source.m_bConsideringForRenewal;
	m_bCheckedForRenewal = source.m_bCheckedForRenewal;
	m_bDealCancelled = source.m_bDealCancelled;
	m_TradedItems.clear();
	TradedItemList::const_iterator it;
	for(it = source.m_TradedItems.begin(); it != source.m_TradedItems.end(); ++it)
	{
		m_TradedItems.push_back(*it);
	}

	return (*this);
}

/// Burn it... burn it all...
void CvDeal::ClearItems()
{
	m_TradedItems.clear();

	m_iFinalTurn = -1;
	m_iDuration = -1;
	m_iStartTurn = -1;
	m_bConsideringForRenewal = false;
	m_bCheckedForRenewal = false;
	m_bDealCancelled = false;

	SetPeaceTreatyType(NO_PEACE_TREATY_TYPE);
	SetSurrenderingPlayer(NO_PLAYER);
	SetDemandingPlayer(NO_PLAYER);
	SetRequestingPlayer(NO_PLAYER);
}

/// How many trade items are in this deal?
int CvDeal::GetNumItems()
{
	return m_TradedItems.size();
}

/// Who is player 1 in this deal (called from Lua because the interface has a static Deal that is initialized with both players as -1)
void CvDeal::SetFromPlayer(PlayerTypes ePlayer)
{
	CvAssertMsg(ePlayer >= 0, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(ePlayer < MAX_CIV_PLAYERS, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	m_eFromPlayer = ePlayer;
}

/// Who is player 2 in this deal (called from Lua because the interface has a static Deal that is initialized with both players as -1)
void CvDeal::SetToPlayer(PlayerTypes ePlayer)
{
	CvAssertMsg(ePlayer >= 0, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(ePlayer < MAX_CIV_PLAYERS, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	m_eToPlayer = ePlayer;
}

/// Helper function to figure out who the TO player is for a TradeableItem
PlayerTypes CvDeal::GetOtherPlayer(PlayerTypes eFromPlayer) const
{
	CvAssertMsg(eFromPlayer >= 0, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFromPlayer < MAX_CIV_PLAYERS, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(m_eFromPlayer != eFromPlayer)
	{
		return m_eFromPlayer;
	}
	else
	{
		return m_eToPlayer;
	}
}

/// How much Gold does ePlayer have available to be used in this Deal?
int CvDeal::GetGoldAvailable(PlayerTypes ePlayer, TradeableItems eItemToBeChanged)
{
	int iGoldAvailable = GET_PLAYER(ePlayer).GetTreasury()->GetGold();

	// Remove Gold we're sending to the other player in this deal (unless we're changing it)
	if(eItemToBeChanged != TRADE_ITEM_GOLD)
	{
		iGoldAvailable -= GetGoldTrade(ePlayer);
	}

	int iGoldCost;

	// Loop through all trade items to see if they have a cost
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		// Don't count something against itself when trying to add it
		if(it->m_eItemType != eItemToBeChanged)
		{
			if(it->m_eFromPlayer == ePlayer)
			{
				iGoldCost = GC.getGame().GetGameDeals()->GetTradeItemGoldCost(it->m_eItemType, m_eFromPlayer, m_eToPlayer);

				if(iGoldCost != 0)		// Negative cost valid?  Maybe ;-O
				{
					iGoldAvailable -= iGoldCost;
				}
			}
		}
	}

	return iGoldAvailable;
}

/// Is it actually possible for a player to offer up this trade item?
bool CvDeal::IsPossibleToTradeItem(PlayerTypes ePlayer, PlayerTypes eToPlayer, TradeableItems eItem, int iData1, int iData2, int iData3, bool bFlag1, bool bCheckOtherPlayerValidity, bool bFinalizing)
{
	// The Data parameters can be -1, which means we don't care about whatever data is stored there (e.g. -1 for Gold means can we trade ANY amount of Gold?)
	CvPlayer* pFromPlayer = &GET_PLAYER(ePlayer);
	CvPlayer* pToPlayer = &GET_PLAYER(eToPlayer);

	TeamTypes eFromTeam = pFromPlayer->getTeam();
	TeamTypes eToTeam = pToPlayer->getTeam();

	CvTeam* pFromTeam = &GET_TEAM(eFromTeam);
	CvTeam* pToTeam = &GET_TEAM(eToTeam);

	int iDealType = 0;
	CvDeal* pRenewDeal = pFromPlayer->GetDiplomacyAI()->GetDealToRenew(&iDealType);
	if (!pRenewDeal)
	{
		pRenewDeal = pToPlayer->GetDiplomacyAI()->GetDealToRenew(&iDealType);
	}

	int iGoldAvailable = GetGoldAvailable(ePlayer, eItem);

	// Some items require gold be spent (e.g. Research and Trade Agreements)
	int iCost = GC.getGame().GetGameDeals()->GetTradeItemGoldCost(eItem, ePlayer, eToPlayer);
	if(iCost > 0 && iGoldAvailable < iCost)
		return false;

	iGoldAvailable -= iCost;

	////////////////////////////////////////////////////

	// Gold
	if(eItem == TRADE_ITEM_GOLD)
	{
		// DoF has not been made with this player
		if (!this->IsPeaceTreatyTrade(eToPlayer) && !this->IsPeaceTreatyTrade(ePlayer))
		{
			if (pFromPlayer->getTeam() != pToPlayer->getTeam() && (!pFromPlayer->GetDiplomacyAI()->IsDoFAccepted(eToPlayer) || !pToPlayer->GetDiplomacyAI()->IsDoFAccepted(ePlayer)))
				return false;
		}

		// Can't trade more Gold than you have
		int iGold = iData1;
		if(iGold != -1 && iGoldAvailable < iGold)
			return false;
	}
	// Gold per Turn
	else if(eItem == TRADE_ITEM_GOLD_PER_TURN)
	{
		// Can't trade more GPT than you're making
		// GetTradableGoldRate() nets out the Economic Aid this player pays (Super Power V11). Without
		// it the AI would offer its full gross rate and then also pay the aid, draining the treasury
		// twice.
		int iGoldPerTurn = iData1;
		if(iGoldPerTurn != -1 && pFromPlayer->GetTradableGoldRate() < iGoldPerTurn)
			return false;

		//int iDuration = iData2;
		//if (iDuration != GC.getGame().GetDealDuration())
		//	return false;
	}
	// Map
	else if(eItem == TRADE_ITEM_MAPS)
	{
		return false;
	}
	// Resource
	else if(eItem == TRADE_ITEM_RESOURCES)
	{
		ResourceTypes eResource = (ResourceTypes) iData1;
		if(eResource != NO_RESOURCE)
		{
			int iResourceQuantity = iData2;

			// Can't trade a negative amount of something!
			if(iResourceQuantity < 0)
				return false;

#if defined(MOD_GLOBAL_SUZERAIN)
			// A resource embargo blocks any player from supplying that resource
			// to the embargoed civilization.
			if (MOD_GLOBAL_SUZERAIN && GET_PLAYER(eToPlayer).IsResourceEmbargoed(eResource))
				return false;
#endif

			if (GC.getGame().GetGameLeagues()->IsLuxuryHappinessBanned(ePlayer, eResource) || GC.getGame().GetGameLeagues()->IsLuxuryHappinessBanned(eToPlayer, eResource))
			{
				return false;
			}

			//int iNumAvailable = GetNumResource(ePlayer, eResource, true);

			int iNumAvailable = pFromPlayer->getNumResourceAvailable(eResource, false);
			int iNumInRenewDeal = 0;
			int iNumInExistingDeal = 0;

			// We should not count this in history Deal
			if (pRenewDeal && iDealType != 0)
			{
				// count any that are in the renew deal
				TradedItemList::iterator it;
				for(it = pRenewDeal->m_TradedItems.begin(); it != pRenewDeal->m_TradedItems.end(); ++it)
				{
					if(it->m_eItemType == TRADE_ITEM_RESOURCES && it->m_eFromPlayer == ePlayer && (ResourceTypes)it->m_iData1 == eResource)
					{
						// credit the amount
						iNumInRenewDeal += it->m_iData2;
					}
				}

				// remove any that are in this deal
				for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
				{
					if(it->m_eItemType == TRADE_ITEM_RESOURCES && it->m_eFromPlayer == ePlayer && (ResourceTypes)it->m_iData1 == eResource)
					{
						iNumInExistingDeal += it->m_iData2;
					}
				}
			}

			// Offering up more of a Resource than we have available
			if(iNumAvailable + iNumInRenewDeal - iNumInExistingDeal < iResourceQuantity)
				return false;

			// Must be a Luxury or a Strategic Resource
			ResourceUsageTypes eUsage = GC.getResourceInfo(eResource)->getResourceUsage();
			if(eUsage != RESOURCEUSAGE_LUXURY && eUsage != RESOURCEUSAGE_STRATEGIC)
				return false;

			if(eUsage == RESOURCEUSAGE_LUXURY)
			{
				// Can't trade Luxury if the other player already has one
				if(pToPlayer->getNumResourceAvailable(eResource) > MAX(iNumInRenewDeal - iNumInExistingDeal, 0))
				{
					return false;
				}
			}

			// Can't trade them something they're already giving us in the deal
			if(IsResourceTrade(eToPlayer, eResource))
				return false;

			// AI can't trade an obsolete resource
			if (!pFromTeam->isHuman() && pFromTeam->IsResourceObsolete(eResource))
			{
				return false;
			}

			if(MOD_SP_SMART_AI_DEAL)
			{
				// AI try to avoid human deception: never accept a not enough resource when trade done
				int iTrueAvailable = iNumAvailable + iNumInRenewDeal - iNumInExistingDeal;
				TradedItemList::iterator itCityLoop;
				for(itCityLoop = m_TradedItems.begin(); itCityLoop != m_TradedItems.end(); ++itCityLoop)
				{
					if(itCityLoop->m_eItemType != TRADE_ITEM_CITIES) continue;
					if(itCityLoop->m_eFromPlayer != ePlayer) continue;
					
					CvCity* pCity = NULL;
					CvPlot* pPlot = GC.getMap().plot(itCityLoop->m_iData1, itCityLoop->m_iData2);
					if(pPlot == NULL) continue;
					pCity = pPlot->getPlotCity();
					if(pCity == NULL) continue;
					iTrueAvailable -= pCity->GetNumResourceLocal(eResource);
					if(iTrueAvailable < iResourceQuantity) return false;
				}
			}
		}
	}
	// City
	else if(eItem == TRADE_ITEM_CITIES)
	{
		CvCity* pCity = NULL;
		CvPlot* pPlot = GC.getMap().plot(iData1, iData2);
		if(pPlot != NULL)
			pCity = pPlot->getPlotCity();

		if(pCity != NULL)
		{
			// Can't trade someone else's city
			if(pCity->getOwner() != ePlayer)
				return false;

			// Can't trade one's capital
			if(pCity->isCapital())
				return false;

			// Can't trade a city to a human in an OCC game
			if(GC.getGame().isOption(GAMEOPTION_ONE_CITY_CHALLENGE) && GET_PLAYER(eToPlayer).isHuman())
				return false;
		}
		// Can't trade a null city
		else
			return false;

		// Can't already have this city in the deal
		if(!bFinalizing && IsCityTrade(ePlayer, iData1, iData2))
			return false;
	}
	// Unit
	else if(eItem == TRADE_ITEM_UNITS)
	{
		return false;
	}
	// Technology sale: only the overlord may sell a technology to a direct vassal.
	else if(eItem == TRADE_ITEM_TECHS)
	{
		if (GC.getGame().isOption(GAMEOPTION_NO_SCIENCE))
			return false;
#if defined(MOD_GLOBAL_SUZERAIN)
		if (!MOD_GLOBAL_SUZERAIN || pToPlayer->GetOverlord() != ePlayer)
			return false;
#else
		return false;
#endif
		TechTypes eTech = (TechTypes)iData1;
		CvTechEntry* pTechInfo = eTech == NO_TECH ? NULL : GC.getTechInfo(eTech);
		if (pTechInfo == NULL || pTechInfo->IsRepeat() || !pFromTeam->GetTeamTechs()->HasTech(eTech))
			return false;
		if (!pToPlayer->GetPlayerTechs()->CanResearch(eTech, false))
			return false;
		if (!bFinalizing && IsTechTrade(ePlayer, eTech))
			return false;
	}
	// Embassy
	else if(eItem == TRADE_ITEM_ALLOW_EMBASSY)
	{
		// too few cities
		if (pToPlayer->getNumCities() < 1)
			return false;
		// Does not have tech for Embassy trading
		if(!pToTeam->isAllowEmbassyTradingAllowed())
			return false;
		// Already has embassy
		if(pToTeam->HasEmbassyAtTeam(eFromTeam))
			return false;
		// Same team
		if(eFromTeam == eToTeam)
			return false;
	}
	// Open Borders
	else if(eItem == TRADE_ITEM_OPEN_BORDERS)
	{
		// Neither of us yet has the Tech for OP
		if(!pFromTeam->isOpenBordersTradingAllowed() && !pToTeam->isOpenBordersTradingAllowed())
			return false;
		// Embassy has not been established
		if(!pFromTeam->HasEmbassyAtTeam(eToTeam))
			return false;
		
		bool bIgnoreExistingOP = true;
		if (pRenewDeal)
		{
			// count any that are in the renew deal
			int iEndingTurn = -1;
			TradedItemList::iterator it;
			for(it = pRenewDeal->m_TradedItems.begin(); it != pRenewDeal->m_TradedItems.end(); ++it)
			{
				if(it->m_eItemType == TRADE_ITEM_OPEN_BORDERS && (it->m_eFromPlayer == ePlayer || it->m_eFromPlayer == eToPlayer == ePlayer))
				{
					iEndingTurn = it->m_iFinalTurn;
				}
			}

			if (iEndingTurn == GC.getGame().getGameTurn())
			{
				bIgnoreExistingOP = false;
			}
		}

		// Already has OP
		if(GET_PLAYER(ePlayer).IsAllowsOpenBordersToPlayer(eToPlayer) && bIgnoreExistingOP)
			return false;
		// Same Team
		if(eFromTeam == eToTeam)
			return false;
	}
	// Defensive Pact
	else if(eItem == TRADE_ITEM_DEFENSIVE_PACT)
	{
		// Neither of us yet has the Tech for DP
		if(!pFromTeam->isDefensivePactTradingAllowed() && !pToTeam->isDefensivePactTradingAllowed())
			return false;
		// Embassy has not been established
		if(!pFromTeam->HasEmbassyAtTeam(eToTeam) || !pToTeam->HasEmbassyAtTeam(eFromTeam))
			return false;
		// Already has DP
		if(pFromTeam->IsHasDefensivePact(eToTeam))
			return false;
		// Same Team
		if(eFromTeam == eToTeam)
			return false;

		// Check to see if the other player can trade this item to us as well.  If we can't, we can't trade it either
		if(bCheckOtherPlayerValidity)
		{
			if(!IsPossibleToTradeItem(eToPlayer, ePlayer, eItem, iData1, iData2, iData3, bFlag1, /*bCheckOtherPlayerValidity*/ false))
				return false;
		}
	}
	// Research Agreement
	else if(eItem == TRADE_ITEM_RESEARCH_AGREEMENT)
	{
		if(GC.getGame().isOption(GAMEOPTION_NO_SCIENCE))
			return false;

		// Neither of us yet has the Tech for RA
		if(!pFromTeam->IsResearchAgreementTradingAllowed() && !pToTeam->IsResearchAgreementTradingAllowed())
			return false;
		// Embassy has not been established with this team
		if(!pFromTeam->HasEmbassyAtTeam(eToTeam) || !pToTeam->HasEmbassyAtTeam(eFromTeam))
			return false;
		// DoF has not been made with this player
		if(!pFromPlayer->GetDiplomacyAI()->IsDoFAccepted(eToPlayer) || !pToPlayer->GetDiplomacyAI()->IsDoFAccepted(ePlayer))
			return false;
		// Already has RA
		if(pFromTeam->IsHasResearchAgreement(eToTeam))
			return false;
		// Same Team
		if(eFromTeam == eToTeam)
			return false;
		// Someone already has all techs
		if(pFromTeam->GetTeamTechs()->HasResearchedAllTechs() || pToTeam->GetTeamTechs()->HasResearchedAllTechs())
			return false;

		// Check to see if the other player can trade this item to us as well.  If we can't, we can't trade it either
		if(bCheckOtherPlayerValidity)
		{
			if(!IsPossibleToTradeItem(eToPlayer, ePlayer, eItem, iData1, iData2, iData3, bFlag1, /*bCheckOtherPlayerValidity*/ false))
				return false;
		}
	}
	// Trade Agreement
	else if(eItem == TRADE_ITEM_TRADE_AGREEMENT)
	{
		// Neither of us yet has the Tech for TA
		if(!pFromTeam->IsTradeAgreementTradingAllowed() && !pToTeam->IsTradeAgreementTradingAllowed())
			return false;
		// Embassy has not been established
		if(!pFromTeam->HasEmbassyAtTeam(eToTeam) || !pToTeam->HasEmbassyAtTeam(eFromTeam))
			return false;
		// DoF has not been made with this player
		if(!pFromPlayer->GetDiplomacyAI()->IsDoFAccepted(eToPlayer) || !pToPlayer->GetDiplomacyAI()->IsDoFAccepted(ePlayer))
			return false;
		// Already has TA
		if(pFromTeam->IsHasTradeAgreement(eToTeam))
			return false;
		// Same Team
		if(eFromTeam == eToTeam)
			return false;

		// Check to see if the other player can trade this item to us as well.  If we can't, we can't trade it either
		if(bCheckOtherPlayerValidity)
		{
			if(!IsPossibleToTradeItem(eToPlayer, ePlayer, eItem, iData1, iData2, iData3, bFlag1, /*bCheckOtherPlayerValidity*/ false))
				return false;
		}
	}
	// Permanent Alliance
	else if(eItem == TRADE_ITEM_PERMANENT_ALLIANCE)
		return false;
	// Surrender
	else if(eItem == TRADE_ITEM_SURRENDER)
		return false;
	// Truce
	else if(eItem == TRADE_ITEM_TRUCE)
		return false;
	// Peace Treaty
	else if(eItem == TRADE_ITEM_PEACE_TREATY)
	{
		if(!pFromTeam->isAtWar(eToTeam))
			return false;

		if(!pToTeam->isAtWar(eFromTeam))
			return false;
			
#if defined(MOD_EVENTS_WAR_AND_PEACE)
		if (MOD_EVENTS_WAR_AND_PEACE) {
			if (GAMEEVENTINVOKE_TESTALL(GAMEEVENT_IsAbleToMakePeace, ePlayer, eToTeam) == GAMEEVENTRETURN_FALSE) {
				return false;
			}

			if (GAMEEVENTINVOKE_TESTALL(GAMEEVENT_PlayerCanMakePeace, ePlayer, eToTeam) == GAMEEVENTRETURN_FALSE) {
				return false;
			}
		} else {
#endif
		ICvEngineScriptSystem1* pkScriptSystem = gDLL->GetScriptSystem();
		if (pkScriptSystem)
		{
			// Construct and push in some event arguments.
			CvLuaArgsHandle args;
			args->Push(ePlayer);
			args->Push(eToTeam);

			// Attempt to execute the game events.
			// Will return false if there are no registered listeners.
			bool bResult = false;
			if (LuaSupport::CallTestAll(pkScriptSystem, "IsAbleToMakePeace", args.get(), bResult)) 
			{
				// Check the result.
				if (bResult == false)
				{
					return false;
				}
			}
		}
#if defined(MOD_EVENTS_WAR_AND_PEACE)
		}
#endif
	}
	// Third Party Peace
	else if(eItem == TRADE_ITEM_THIRD_PARTY_PEACE)
	{
		TeamTypes eThirdTeam = (TeamTypes) iData1;

		// Can't be the same team
		if(eFromTeam == eThirdTeam)
			return false;

		// Can't ask teammates
		if(eToTeam == eFromTeam)
			return false;

		// Must be alive
		if(!GET_TEAM(eThirdTeam).isAlive())
			return false;

		// Player that wants Peace hasn't yet met the 3rd Team
		if(!pToTeam->isHasMet(eThirdTeam))
			return false;
		// Player that would go to Peace hasn't yet met the 3rd Team
		if(!pFromTeam->isHasMet(eThirdTeam))
			return false;
		// Player that would go to peace is already at peace with the 3rd Team
		if(!pFromTeam->isAtWar(eThirdTeam))
			return false;

		// Can't already have this in the deal
		//if (IsThirdPartyPeaceTrade( ePlayer, GET_TEAM(eThirdTeam).getLeaderID() ))
		//	return false;

		// If eThirdTeam is an AI then they have to want peace with ToTeam
		CvPlayer* pOtherPlayer = &GET_PLAYER(GET_TEAM(eThirdTeam).getLeaderID());
		// Minor civ
		if(pOtherPlayer->isMinorCiv())
		{
			// Minor at permanent war with this player
			if(pOtherPlayer->GetMinorCivAI()->IsPermanentWar(eFromTeam))
				return false;

			// Minor's ally at war with this player?
			else if(pOtherPlayer->GetMinorCivAI()->IsPeaceBlocked(eFromTeam))
			{
				// If the ally is us, don't block peace here
				if(pOtherPlayer->GetMinorCivAI()->GetAlly() != eToPlayer)
					return false;
			}
		}
		// Major civ
		else
		{
			// Can't ask them to make peace with a human, because we have no way of knowing if the human wants peace
			if(pOtherPlayer->isHuman())
				return false;

			// Player does not want peace with eOtherPlayer
			if(pFromPlayer->isHuman() || pFromPlayer->GetDiplomacyAI()->GetWarGoal(pOtherPlayer->GetID()) < WAR_GOAL_DAMAGE)
				return false;

			// Other player does not want peace with eToPlayer
			if(!pOtherPlayer->GetDiplomacyAI()->IsWantsPeaceWithPlayer(ePlayer))
				return false;
		}
	}
	// Third Party War
	else if(eItem == TRADE_ITEM_THIRD_PARTY_WAR)
	{
		TeamTypes eThirdTeam = (TeamTypes) iData1;

		// Can't be the same team
		if(eFromTeam == eThirdTeam)
			return false;

		// Can't ask teammates
		if(eToTeam == eFromTeam)
			return false;

		// Must be alive
		if(!GET_TEAM(eThirdTeam).isAlive())
			return false;

		// Player that would go to war hasn't yet met the 3rd Team
		if(!pToTeam->isHasMet(eThirdTeam))
			return false;
		// Player that wants war not met this team
		if(!pFromTeam->isHasMet(eThirdTeam))
			return false;

		// Player that would go to war is already at war with the 3rd Team
		if(pFromTeam->isAtWar(eThirdTeam))
			return false;

		// Can this player actually declare war?
#if defined(MOD_EVENTS_WAR_AND_PEACE)
		if(!pFromTeam->canDeclareWar(eThirdTeam, ePlayer))
#else
		if(!pFromTeam->canDeclareWar(eThirdTeam))
#endif
			return false;

		// Can't already have this in the deal
		//if (IsThirdPartyWarTrade( ePlayer, GET_TEAM(eThirdTeam).getLeaderID() ))
		//	return false;

		// Can't ask a player to declare war on their ally
		if(GET_TEAM(eThirdTeam).isMinorCiv())
		{
			if(GET_PLAYER(GET_TEAM(eThirdTeam).getLeaderID()).GetMinorCivAI()->GetAlly() == ePlayer)
				return false;
		}
	}
	// Third Party Embargo
	else if(eItem == TRADE_ITEM_THIRD_PARTY_EMBARGO)
	{
		return false;
	}
	// Declaration of friendship
	else if(eItem == TRADE_ITEM_DECLARATION_OF_FRIENDSHIP)
	{
		// If we are at war, then we can't until we make peace
		if(pFromTeam->isAtWar(eToTeam))
			return false;

		// Already have a DoF?
		if (pFromPlayer->GetDiplomacyAI()->IsDoFAccepted(eToPlayer) && pToPlayer->GetDiplomacyAI()->IsDoFAccepted(ePlayer))
			return false;
	}
	// Promise to Vote in upcoming league session
	else if (eItem == TRADE_ITEM_VOTE_COMMITMENT)
	{
		// If we are at war, then we can't until we make peace
		if(pFromTeam->isAtWar(eToTeam))
			return false;

		int iID = iData1;
		//antonjs: todo: verify iChoice is valid as well:
		//int iChoice = iData2;
		int iNumVotes = iData3;
		bool bRepeal = bFlag1;

		DEBUG_VARIABLE(iNumVotes);

		if(GC.getGame().GetGameLeagues()->GetNumActiveLeagues() == 0)
			return false;

		CvLeague* pLeague = GC.getGame().GetGameLeagues()->GetActiveLeague();
		if(pLeague == NULL)
			return false;

		CvAssert(pLeague->IsProposed(iID, bRepeal));
		CvAssert(iNumVotes <= pLeague->GetCoreVotesForMember(ePlayer));
		
		// Can't already have a vote commitment in the deal
		if(!bFinalizing && IsVoteCommitmentTrade(ePlayer))
			return false;

		// Must be a valid proposal
		if(!pLeague->IsProposed(iID, bRepeal))
			return false;

		// This player must be allowed to
		if(!pFromPlayer->GetLeagueAI()->CanCommitVote(eToPlayer))
			return false;
	}
	else if (eItem == TRADE_ITEM_DIPLOMATIC_MARRIAGE)
	{
		if (!GET_PLAYER(ePlayer).GetPlayerTraits()->CanDiplomaticMarriage() && !GET_PLAYER(eToPlayer).GetPlayerTraits()->CanDiplomaticMarriage())
		{
			return false;
		}

		// A player can only have one diplomatic marriage at a time
		for (int i = 0; i < MAX_MAJOR_CIVS; ++i)
		{
			PlayerTypes otherPlayer = static_cast<PlayerTypes>(i);
			if (!GET_PLAYER(otherPlayer).isAlive())
			{
				continue;
			}
			if (otherPlayer != ePlayer && GET_PLAYER(ePlayer).GetDiplomacyAI()->IsMarriageAccepted(otherPlayer))
			{
				return false;
			}
			if (otherPlayer != eToPlayer && GET_PLAYER(eToPlayer).GetDiplomacyAI()->IsMarriageAccepted(otherPlayer))
			{
				return false;
			}
		}
		return true;
	}
	else if (eItem == TRADE_ITEM_DUAL_EMPIRE_TREATY)
	{
		if (GET_PLAYER(ePlayer).GetDiplomacyAI()->GetMarriageFinishCounter(eToPlayer) < 2 ||
			GET_PLAYER(eToPlayer).GetDiplomacyAI()->GetMarriageFinishCounter(ePlayer) < 2)
		{
			return false;
		}

		const int dualEmpireTimesLimit = 1;
		if (GET_PLAYER(ePlayer).GetDiplomacyAI()->GetDualEmpireTreatyCounter() >= dualEmpireTimesLimit ||
			GET_PLAYER(eToPlayer).GetDiplomacyAI()->GetDualEmpireTreatyCounter() >= dualEmpireTimesLimit)
		{
			return false;
		}

		CvPlayer* leader = nullptr;
		CvPlayer* follower = nullptr;
		if (GET_PLAYER(ePlayer).GetPlayerTraits()->IsAbleToDualEmpire())
		{
			leader = &GET_PLAYER(ePlayer);
			follower = &GET_PLAYER(eToPlayer);
		}
		else if (GET_PLAYER(eToPlayer).GetPlayerTraits()->IsAbleToDualEmpire())
		{
			leader = &GET_PLAYER(eToPlayer);
			follower = &GET_PLAYER(ePlayer);
		}
		else
		{
			return false;
		}

		if (follower->GetDiplomacyAI()->GetMajorCivApproach(leader->GetID(), false) <= MAJOR_CIV_APPROACH_HOSTILE)
		{
			return false;
		}

		if (leader->getTotalPopulation() < follower->getTotalPopulation() * 2
			|| leader->getNumCities() < follower->getNumCities() * 2)
		{
			return false;
		}

		return true;
	}
	else if (eItem == TRADE_ITEM_NON_AGGRESSION_PACT)
	{
		// Same team - teammates can never fight each other anyway
		if (eFromTeam == eToTeam)
			return false;

		// Only one pact item per deal: the initiator offers it and both sides are bound by it.
		// (Skip this when finalizing a deal that already contains the item.)
		if (!bFinalizing && ContainsItemType(TRADE_ITEM_NON_AGGRESSION_PACT))
			return false;

		// Both teams must be at peace. A pact is something you sign instead of fighting.
		if (pFromTeam->isAtWar(eToTeam))
			return false;

		// Both sides need an embassy in the other's capital
		if (!pFromTeam->HasEmbassyAtTeam(eToTeam) || !pToTeam->HasEmbassyAtTeam(eFromTeam))
			return false;

		// The initiator must have a spy in the other capital working as a diplomat
		if (!pFromPlayer->GetEspionage()->IsMyDiplomatVisitingThem(eToPlayer))
			return false;

		// No defensive pact between the two teams
		if (pFromTeam->IsHasDefensivePact(eToTeam))
			return false;

		// Only one pact at a time
		if (GC.getGame().GetGameDeals()->IsNonAggressionPactActive(eFromTeam, eToTeam))
			return false;

		// Cooldown between two signings
		if (GC.getGame().GetGameDeals()->GetNonAggressionPactCooldownTurns(eFromTeam, eToTeam) > 0)
			return false;
	}

	return true;
}

/// Get the number of resources available according to the deal being renewed and what's not on the table
int CvDeal::GetNumResource(PlayerTypes ePlayer, ResourceTypes eResource)
{
	int iNumAvailable = GET_PLAYER(ePlayer).getNumResourceAvailable(eResource, false);
	int iNumInRenewDeal = 0;
	int iNumInExistingDeal = 0;

	int iDealType = 0;
	CvDeal* pRenewDeal = GET_PLAYER(ePlayer).GetDiplomacyAI()->GetDealToRenew(&iDealType);
	if (!pRenewDeal)
	{
		PlayerTypes eOtherPlayer = GetOtherPlayer(ePlayer);
		if (eOtherPlayer != NO_PLAYER)
		{
			pRenewDeal = GET_PLAYER(eOtherPlayer).GetDiplomacyAI()->GetDealToRenew(&iDealType);
		}
	}

	// We should not count this in history Deal
	if (pRenewDeal && iDealType != 0)
	{
		// count any that are in the renew deal
		TradedItemList::iterator it;
		for(it = pRenewDeal->m_TradedItems.begin(); it != pRenewDeal->m_TradedItems.end(); ++it)
		{
			if(it->m_eItemType == TRADE_ITEM_RESOURCES && it->m_eFromPlayer == ePlayer && (ResourceTypes)it->m_iData1 == eResource)
			{
				// credit the amount
				iNumInRenewDeal += it->m_iData2;
			}
		}

		// remove any that are in this deal
		for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
		{
			if(it->m_eItemType == TRADE_ITEM_RESOURCES && it->m_eFromPlayer == ePlayer && (ResourceTypes)it->m_iData1 == eResource)
			{
				iNumInExistingDeal += it->m_iData2;
			}
		}
	}

	return iNumAvailable + iNumInRenewDeal - iNumInExistingDeal;
}


/// What kind of Peace Treaty (if any) is this Deal?
PeaceTreatyTypes CvDeal::GetPeaceTreatyType() const
{
	return m_ePeaceTreatyType;
}

/// Sets what kind of Peace Treaty (if any) is this Deal
void CvDeal::SetPeaceTreatyType(PeaceTreatyTypes eTreaty)
{
	CvAssertMsg(eTreaty >= NO_PEACE_TREATY_TYPE, "DEAL: Invalid PeaceTreatyType index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");	// NO_PEACE_TREATY_TYPE is valid because we could be clearing the deal out for other uses
	CvAssertMsg(eTreaty < NUM_PEACE_TREATY_TYPES, "DEAL: Invalid PeaceTreatyType index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	m_ePeaceTreatyType = eTreaty;
}

/// Who (if anyone) is surrendering in this Deal?
PlayerTypes CvDeal::GetSurrenderingPlayer() const
{
	return m_eSurrenderingPlayer;
}

/// Sets Who (if anyone) is surrendering in this Deal
void CvDeal::SetSurrenderingPlayer(PlayerTypes ePlayer)
{
	CvAssertMsg(ePlayer >= NO_PLAYER, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");	// NO_PLAYER is valid because we could be clearing the deal out for other uses
	CvAssertMsg(ePlayer < MAX_CIV_PLAYERS, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	m_eSurrenderingPlayer = ePlayer;
}

/// Who (if anyone) is making a demand in this Deal?
PlayerTypes CvDeal::GetDemandingPlayer() const
{
	return m_eDemandingPlayer;
}

/// Sets Who (if anyone) is making a demand in this Deal
void CvDeal::SetDemandingPlayer(PlayerTypes ePlayer)
{
	CvAssertMsg(ePlayer >= NO_PLAYER, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");	// NO_PLAYER is valid because we could be clearing the deal out for other uses
	CvAssertMsg(ePlayer < MAX_CIV_PLAYERS, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	m_eDemandingPlayer = ePlayer;
}

/// Who (if anyone) is making a request in this Deal?
PlayerTypes CvDeal::GetRequestingPlayer() const
{
	return m_eRequestingPlayer;
}

/// Sets Who (if anyone) is making a request in this Deal
void CvDeal::SetRequestingPlayer(PlayerTypes ePlayer)
{
	CvAssertMsg(ePlayer >= NO_PLAYER, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");	// NO_PLAYER is valid because we could be clearing the deal out for other uses
	CvAssertMsg(ePlayer < MAX_CIV_PLAYERS, "DEAL: Invalid Player Index.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	m_eRequestingPlayer = ePlayer;
}


// METHODS TO ADD A CvTradedItem TO A DEAL

/// Insert an immediate gold trade
void CvDeal::AddGoldTrade(PlayerTypes eFrom, int iAmount)
{
	CvAssertMsg(iAmount >= 0, "DEAL: Trying to add a negative amount of Gold to a deal.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_GOLD, iAmount))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_GOLD;
		item.m_iDuration = 0;
		item.m_iFinalTurn = -1;
		item.m_iData1 = iAmount;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
}

/// Insert a gold per turn trade
void CvDeal::AddGoldPerTurnTrade(PlayerTypes eFrom, int iAmount, int iDuration)
{
	CvAssertMsg(iAmount >= 0, "DEAL: Trying to add a negative amount of GPT to a deal.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_GOLD_PER_TURN, iAmount, iDuration))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_GOLD_PER_TURN;
		item.m_iDuration = iDuration;
		//item.m_iFinalTurn = iDuration + GC.getGame().getGameTurn();
		item.m_iFinalTurn = -1;
		item.m_iData1 = iAmount;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid GPT amount to a deal");
	}
}

/// Insert a map trade
void CvDeal::AddMapTrade(PlayerTypes eFrom)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_MAPS))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_MAPS;
		item.m_iDuration = 0;
		item.m_iFinalTurn = -1;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Map item to a deal");
	}
}

/// Insert a resource trade
void CvDeal::AddResourceTrade(PlayerTypes eFrom, ResourceTypes eResource, int iAmount, int iDuration)
{
	CvAssertMsg(iAmount >= 0, "DEAL: Trying to add a negative amount of a Resource to a deal.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_RESOURCES, eResource, iAmount))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_RESOURCES;
		item.m_iDuration = iDuration;
		//item.m_iFinalTurn = iDuration + GC.getGame().getGameTurn();
		item.m_iFinalTurn = -1;
		item.m_iData1 = (int)eResource;
		item.m_iData2 = iAmount;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Resource to a deal");
	}
}

/// Insert a city trade
void CvDeal::AddCityTrade(PlayerTypes eFrom, int iCityID)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	CvCity* pCity = GET_PLAYER(eFrom).getCity(iCityID);
	int x = pCity->getX();
	int y = pCity->getY();

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_CITIES, x, y))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_CITIES;
		item.m_iDuration = 0;
		item.m_iFinalTurn = -1;

		item.m_iData1 = x;
		item.m_iData2 = y;

		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid City to a deal");
	}
}

/// Insert a unit trade
void CvDeal::AddUnitTrade(PlayerTypes eFrom, int iUnitID)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_UNITS, iUnitID))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_UNITS;
		item.m_iDuration = 0;
		item.m_iFinalTurn = -1;
		item.m_iData1 = iUnitID;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Unit to a deal");
	}
}

/// Insert a technology trade.
void CvDeal::AddTechTrade(PlayerTypes eFrom, TechTypes eTech)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!");
	if (IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_TECHS, eTech))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_TECHS;
		item.m_iDuration = 0;
		item.m_iFinalTurn = -1;
		item.m_iData1 = (int)eTech;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
}

/// Insert adding an embassy to the deal
void CvDeal::AddAllowEmbassy(PlayerTypes eFrom)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_ALLOW_EMBASSY))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_ALLOW_EMBASSY;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Allow Embassy item to a deal");
	}
}

/// Insert an open borders pact
void CvDeal::AddOpenBorders(PlayerTypes eFrom, int iDuration)
{
	CvAssertMsg(iDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_OPEN_BORDERS, iDuration))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_OPEN_BORDERS;
		item.m_iDuration = iDuration;
		//item.m_iFinalTurn = iDuration + GC.getGame().getGameTurn();
		item.m_iFinalTurn = -1;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Open Borders item to a deal");
	}
}

/// Insert a defensive pact
void CvDeal::AddDefensivePact(PlayerTypes eFrom, int iDuration)
{
	CvAssertMsg(iDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_DEFENSIVE_PACT, iDuration))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_DEFENSIVE_PACT;
		item.m_iDuration = iDuration;
		//item.m_iFinalTurn = iDuration + GC.getGame().getGameTurn();
		item.m_iFinalTurn = -1;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Defensive Pact item to a deal");
	}
}

/// Insert a Research Agreement
void CvDeal::AddResearchAgreement(PlayerTypes eFrom, int iDuration)
{
	CvAssertMsg(iDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_RESEARCH_AGREEMENT, iDuration))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_RESEARCH_AGREEMENT;
		item.m_iDuration = iDuration;
		//item.m_iFinalTurn = iDuration + GC.getGame().getGameTurn();
		item.m_iFinalTurn = -1;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Research Agreement item to a deal");
	}
}

/// Insert a Trade Agreement
void CvDeal::AddTradeAgreement(PlayerTypes eFrom, int iDuration)
{
	CvAssertMsg(iDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_TRADE_AGREEMENT, iDuration))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_TRADE_AGREEMENT;
		item.m_iDuration = iDuration;
		//item.m_iFinalTurn = iDuration + GC.getGame().getGameTurn();
		item.m_iFinalTurn = -1;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Trade Agreement item to a deal");
	}
}

/// Insert a permanent alliance
void CvDeal::AddPermamentAlliance()
{
//	if (IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_PERMANENT_ALLIANCE, iDuration))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_PERMANENT_ALLIANCE;
		item.m_iDuration = 0;
		item.m_iFinalTurn = -1;
		m_TradedItems.push_back(item);
	}
//	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Permanent Alliance item to a deal");
	}
}

/// Insert one side surrendering in a war
void CvDeal::AddSurrender(PlayerTypes eFrom)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_SURRENDER))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_SURRENDER;
		item.m_iDuration = 0;
		item.m_iFinalTurn = -1;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Surrender item to a deal");
	}
}

/// Insert a short-term truce
void CvDeal::AddTruce()
{
//	if (IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_TRUCE))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_TRUCE;
		item.m_iDuration = 0;
		item.m_iFinalTurn = -1;
		m_TradedItems.push_back(item);
	}
//	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Truce item to a deal");
	}
}

/// Insert ending a war
void CvDeal::AddPeaceTreaty(PlayerTypes eFrom, int iDuration)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_PEACE_TREATY))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_PEACE_TREATY;
		item.m_iDuration = iDuration;
		item.m_iFinalTurn = -1;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Peace Treaty item to a deal");
	}
}

/// Insert going to peace with a third party
void CvDeal::AddThirdPartyPeace(PlayerTypes eFrom, TeamTypes eThirdPartyTeam, int iDuration)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_THIRD_PARTY_PEACE, eThirdPartyTeam))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_THIRD_PARTY_PEACE;
		item.m_iDuration = iDuration;
		item.m_iFinalTurn = -1;
		item.m_iData1 = eThirdPartyTeam;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Third Party Peace item to a deal");
	}
}

/// Insert going to war with a third party
void CvDeal::AddThirdPartyWar(PlayerTypes eFrom, TeamTypes eThirdPartyTeam)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_THIRD_PARTY_WAR, eThirdPartyTeam))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_THIRD_PARTY_WAR;
		item.m_iDuration = 0;
		item.m_iFinalTurn = -1;
		item.m_iData1 = eThirdPartyTeam;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Third Party War item to a deal");
	}
}

/// Insert starting an embargo on a third party
void CvDeal::AddThirdPartyEmbargo(PlayerTypes eFrom, PlayerTypes eThirdParty, int iDuration)
{
	CvAssertMsg(iDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_THIRD_PARTY_EMBARGO, eThirdParty, iDuration))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_THIRD_PARTY_EMBARGO;
		item.m_iDuration = iDuration;
		//item.m_iFinalTurn = iDuration + GC.getGame().getGameTurn();
		item.m_iFinalTurn = -1;
		item.m_iData1 = eThirdParty;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Third Party Embargo item to a deal");
	}
}

/// Insert adding a declaration of peace to the deal
void CvDeal::AddDeclarationOfFriendship(PlayerTypes eFrom)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_DECLARATION_OF_FRIENDSHIP))
	{
		if (!ContainsItemType(TRADE_ITEM_DECLARATION_OF_FRIENDSHIP, eFrom))
		{
			CvTradedItem item;
			item.m_eItemType = TRADE_ITEM_DECLARATION_OF_FRIENDSHIP;
			item.m_eFromPlayer = eFrom;
			m_TradedItems.push_back(item);
		}
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Declaration of Friendship item to a deal");
	}
}

/// Insert a vote commitment to the deal
void CvDeal::AddVoteCommitment(PlayerTypes eFrom, int iResolutionID, int iVoteChoice, int iNumVotes, bool bRepeal)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_VOTE_COMMITMENT, iResolutionID, iVoteChoice, iNumVotes, bRepeal))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_VOTE_COMMITMENT;
		item.m_eFromPlayer = eFrom;
		item.m_iData1 = iResolutionID;
		item.m_iData2 = iVoteChoice;
		item.m_iData3 = iNumVotes;
		item.m_bFlag1 = bRepeal;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Vote Commitment item to a deal");
	}
}

void CvDeal::AddDiplomaticMarriage(PlayerTypes eFrom, int iDuration)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!");
	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_DIPLOMATIC_MARRIAGE))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_DIPLOMATIC_MARRIAGE;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Vote Commitment item to a deal");
	}
}

void CvDeal::AddDualEmpireTreaty(PlayerTypes eFrom)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!");
	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_DUAL_EMPIRE_TREATY))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_DUAL_EMPIRE_TREATY;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Dual Empire Treaty to a deal");
	}
}

/// Insert a non-aggression pact. The length is fixed, whatever the caller passes in.
void CvDeal::AddNonAggressionPact(PlayerTypes eFrom, int iDuration)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Adding deal item for a player that's not actually in this deal!");

	if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_NON_AGGRESSION_PACT, iDuration))
	{
		CvTradedItem item;
		item.m_eItemType = TRADE_ITEM_NON_AGGRESSION_PACT;
		item.m_iDuration = CvGameDeals::GetNonAggressionPactLength();
		item.m_iFinalTurn = -1;
		item.m_eFromPlayer = eFrom;
		m_TradedItems.push_back(item);
	}
	else
	{
		CvAssertMsg(false, "DEAL: Trying to add an invalid Non-Aggression Pact item to a deal");
	}
}

int CvDeal::GetGoldTrade(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_GOLD && it->m_eFromPlayer == eFrom)
		{
			return it->m_iData1;
		}
	}
	return 0;
}

bool CvDeal::ChangeGoldTrade(PlayerTypes eFrom, int iNewAmount)
{
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Changing deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	int iOldValue;

	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_GOLD && it->m_eFromPlayer == eFrom)
		{
			// Reduce Gold value to 0 first, because otherwise IsPossibleToTradeItem will think we're trying to spend more than we have
			iOldValue = it->m_iData1;
			it->m_iData1 = 0;

			if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_GOLD, iNewAmount))
			{
				it->m_iData1 = iNewAmount;
				return true;
			}
			// If we can't do this then restore the previous Gold quantity
			else
			{
				it->m_iData1 = iOldValue;
			}
		}
	}
	return false;
}

int CvDeal::GetGoldPerTurnTrade(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_GOLD_PER_TURN && it->m_eFromPlayer == eFrom)
		{
			return it->m_iData1;
		}
	}
	return 0;
}

bool CvDeal::ChangeGoldPerTurnTrade(PlayerTypes eFrom, int iNewAmount, int iDuration)
{
	CvAssertMsg(iDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Changing deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_GOLD_PER_TURN && it->m_eFromPlayer == eFrom)
		{
			if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_GOLD_PER_TURN, iNewAmount, iDuration))
			{
				it->m_iData1 = iNewAmount;
				it->m_iDuration = iDuration;
				it->m_iFinalTurn = iDuration + GC.getGame().getGameTurn();
				return true;
			}
		}
	}
	return false;
}

bool CvDeal::IsResourceTrade(PlayerTypes eFrom, ResourceTypes eResource)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_RESOURCES &&
		        it->m_eFromPlayer == eFrom &&
		        (ResourceTypes)it->m_iData1 == eResource)
		{
			return true;
		}
	}
	return false;
}

bool CvDeal::ChangeResourceTrade(PlayerTypes eFrom, ResourceTypes eResource, int iAmount, int iDuration)
{
	CvAssertMsg(iDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(eFrom == m_eFromPlayer || eFrom == m_eToPlayer, "DEAL: Changing deal item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_RESOURCES &&
		        it->m_eFromPlayer == eFrom &&
		        (ResourceTypes)it->m_iData1 == eResource)
		{
			if(IsPossibleToTradeItem(eFrom, GetOtherPlayer(eFrom), TRADE_ITEM_RESOURCES, eResource, iAmount))
			{
				it->m_iData2 = iAmount;
				it->m_iDuration = iDuration;
				it->m_iFinalTurn = iDuration + GC.getGame().getGameTurn();
				return true;
			}
		}
	}
	return false;
}

bool CvDeal::IsCityTrade(PlayerTypes eFrom, int cityX, int cityY)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType   == TRADE_ITEM_CITIES &&
		        it->m_eFromPlayer == eFrom &&
		        it->m_iData1 == cityX &&
		        it->m_iData2 == cityY)
		{
			return true;
		}
	}
	return false;
}

bool CvDeal::IsAllowEmbassyTrade(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_ALLOW_EMBASSY && it->m_eFromPlayer == eFrom)
		{
			return true;
		}
	}
	return 0;
}

bool CvDeal::IsOpenBordersTrade(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_OPEN_BORDERS && it->m_eFromPlayer == eFrom)
		{
			return true;
		}
	}
	return 0;
}

bool CvDeal::IsDefensivePactTrade(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_DEFENSIVE_PACT && it->m_eFromPlayer == eFrom)
		{
			return true;
		}
	}
	return 0;
}

bool CvDeal::IsResearchAgreementTrade(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_RESEARCH_AGREEMENT && it->m_eFromPlayer == eFrom)
		{
			return true;
		}
	}
	return 0;
}

bool CvDeal::IsTradeAgreementTrade(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_TRADE_AGREEMENT && it->m_eFromPlayer == eFrom)
		{
			return true;
		}
	}
	return 0;
}

bool CvDeal::IsPeaceTreatyTrade(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_PEACE_TREATY && it->m_eFromPlayer == eFrom)
		{
			return true;
		}
	}
	return 0;
}

bool CvDeal::IsThirdPartyPeaceTrade(PlayerTypes eFrom, TeamTypes eThirdPartyTeam)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_PEACE && it->m_eFromPlayer == eFrom && it->m_iData1 == eThirdPartyTeam)
		{
			return true;
		}
	}
	return 0;
}

bool CvDeal::IsThirdPartyWarTrade(PlayerTypes eFrom, TeamTypes eThirdPartyTeam)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_WAR && it->m_eFromPlayer == eFrom && it->m_iData1 == eThirdPartyTeam)
		{
			return true;
		}
	}
	return 0;
}

bool CvDeal::IsVoteCommitmentTrade(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_VOTE_COMMITMENT && it->m_eFromPlayer == eFrom)
		{
			return true;
		}
	}
	return false;
}

bool CvDeal::IsDiplomaticMarriage(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_DIPLOMATIC_MARRIAGE && it->m_eFromPlayer == eFrom)
		{
			return true;
		}
	}
	return false;
}

bool CvDeal::IsDualEmpireTreaty(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_DUAL_EMPIRE_TREATY && it->m_eFromPlayer == eFrom)
		{
			return true;
		}
	}
	return false;
}

bool CvDeal::IsNonAggressionPactTrade(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_NON_AGGRESSION_PACT && it->m_eFromPlayer == eFrom)
		{
			return true;
		}
	}
	return false;
}

CvDeal::DealRenewStatus CvDeal::GetItemTradeableState(TradeableItems eTradeItem)
{
	switch(eTradeItem)
	{
		// not renewable
	case TRADE_ITEM_ALLOW_EMBASSY:
	case TRADE_ITEM_CITIES:
	case TRADE_ITEM_UNITS:
	case TRADE_ITEM_SURRENDER:
	case TRADE_ITEM_TRUCE:
	case TRADE_ITEM_PEACE_TREATY:
	case TRADE_ITEM_PERMANENT_ALLIANCE:
	case TRADE_ITEM_THIRD_PARTY_PEACE:
	case TRADE_ITEM_THIRD_PARTY_WAR:
	case TRADE_ITEM_VOTE_COMMITMENT:
	case TRADE_ITEM_DIPLOMATIC_MARRIAGE:
	case TRADE_ITEM_DUAL_EMPIRE_TREATY:
	case TRADE_ITEM_NON_AGGRESSION_PACT:
		return DEAL_NONRENEWABLE;
		break;

		// renewable
	case TRADE_ITEM_GOLD_PER_TURN:
	case TRADE_ITEM_RESOURCES:
	case TRADE_ITEM_OPEN_BORDERS:
	case TRADE_ITEM_DEFENSIVE_PACT:
	case TRADE_ITEM_THIRD_PARTY_EMBARGO: // dead!
		return DEAL_RENEWABLE;
		break;

		// doesn't matter
	case TRADE_ITEM_TRADE_AGREEMENT:
	case TRADE_ITEM_GOLD:
	case TRADE_ITEM_MAPS:
	case TRADE_ITEM_RESEARCH_AGREEMENT:
		return DEAL_SUPPLEMENTAL;
		break;
	}

	CvAssertMsg(false, "unknown eTradeItem passed in");
	return DEAL_NONRENEWABLE;
}

bool CvDeal::IsPotentiallyRenewable()
{
	TradedItemList::iterator it;
	bool bHasValidTradeItem = false;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		switch(GetItemTradeableState(it->m_eItemType))
		{
		case DEAL_NONRENEWABLE:
			return false;
		case DEAL_RENEWABLE:
			bHasValidTradeItem = true;
			break;
		case DEAL_SUPPLEMENTAL:
			break;
		}
	}
	return bHasValidTradeItem;
}

/// Delete a trade item that can be identified by type alone
void CvDeal::RemoveByType(TradeableItems eItemType, PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == eItemType &&
		        (eFrom == NO_PLAYER || eFrom == it->m_eFromPlayer))
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

/// Delete a resource trade
void CvDeal::RemoveResourceTrade(ResourceTypes eResource)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_RESOURCES &&
		        (ResourceTypes)it->m_iData1 == eResource)
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

/// Delete a city trade
void CvDeal::RemoveCityTrade(PlayerTypes eFrom, int iCityID)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_CITIES &&
		        it->m_eFromPlayer == eFrom)
		{
			CvCity* pCity = GET_PLAYER(eFrom).getCity(iCityID);
			if(it->m_iData1 == pCity->getX() &&
			        it->m_iData2 == pCity->getY())
			{
				m_TradedItems.erase(it);
				return;
			}
		}
	}
}

/// Delete a unit trade
void CvDeal::RemoveUnitTrade(int iUnitID)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_UNITS &&
		        it->m_iData1 == iUnitID)
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

void CvDeal::RemoveTechTrade(TechTypes eTech)
{
	TradedItemList::iterator it;
	for (it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if (it->m_eItemType == TRADE_ITEM_TECHS && (TechTypes)it->m_iData1 == eTech)
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

/// Delete a peace deal with a third party
void CvDeal::RemoveThirdPartyPeace(PlayerTypes eFrom, TeamTypes eThirdPartyTeam)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_PEACE &&
		        (TeamTypes)it->m_iData1 == eThirdPartyTeam &&
		        (PlayerTypes)it->m_eFromPlayer == eFrom)
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

/// Delete a war deal with a third party
void CvDeal::RemoveThirdPartyWar(PlayerTypes eFrom, TeamTypes eThirdPartyTeam)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_WAR &&
		        (PlayerTypes)it->m_iData1 == eThirdPartyTeam &&
		        (PlayerTypes)it->m_eFromPlayer == eFrom)
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

/// Delete an embargo deal with a third party
void CvDeal::RemoveThirdPartyEmbargo(PlayerTypes eFrom, PlayerTypes eThirdParty)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_EMBARGO &&
		        (PlayerTypes)it->m_iData1 == eThirdParty &&
		        (PlayerTypes)it->m_eFromPlayer == eFrom)
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

/// Delete a vote commitment
void CvDeal::RemoveVoteCommitment(PlayerTypes eFrom, int iResolutionID, int iVoteChoice, int iNumVotes, bool bRepeal)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_VOTE_COMMITMENT &&
			it->m_eFromPlayer == eFrom &&
			it->m_iData1 == iResolutionID &&
			it->m_iData2 == iVoteChoice &&
			it->m_iData3 == iNumVotes &&
			it->m_bFlag1 == bRepeal)
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

void CvDeal::RemoveDiplomaticMarriage(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if (it->m_eItemType == TRADE_ITEM_DIPLOMATIC_MARRIAGE &&
			it->m_eFromPlayer == eFrom)
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

void CvDeal::RemoveDualEmpireTreaty(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if (it->m_eItemType == TRADE_ITEM_DUAL_EMPIRE_TREATY &&
			it->m_eFromPlayer == eFrom)
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

void CvDeal::RemoveNonAggressionPact(PlayerTypes eFrom)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if (it->m_eItemType == TRADE_ITEM_NON_AGGRESSION_PACT &&
			it->m_eFromPlayer == eFrom)
		{
			m_TradedItems.erase(it);
			break;
		}
	}
}

void CvDeal::ChangeThirdPartyWarDuration(PlayerTypes eFrom, TeamTypes eThirdPartyTeam, int iNewDuration)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_WAR &&
		        (PlayerTypes)it->m_iData1 == eThirdPartyTeam &&
		        (PlayerTypes)it->m_eFromPlayer == eFrom)
		{
			it->m_iDuration = iNewDuration;
			break;
		}
	}
}


void CvDeal::ChangeThirdPartyPeaceDuration(PlayerTypes eFrom, TeamTypes eThirdPartyTeam, int iNewDuration)
{
	CvAssertMsg(iNewDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iNewDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_PEACE &&
		        (TeamTypes)it->m_iData1 == eThirdPartyTeam &&
		        (PlayerTypes)it->m_eFromPlayer == eFrom)
		{
			it->m_iDuration = iNewDuration;
			break;
		}
	}
}

void CvDeal::ChangeThirdPartyEmbargoDuration(PlayerTypes eFrom, PlayerTypes eThirdParty, int iNewDuration)
{
	CvAssertMsg(iNewDuration >= 0, "DEAL: Trying to add a negative duration to a TradeItem.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
	CvAssertMsg(iNewDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_EMBARGO &&
		        (PlayerTypes)it->m_iData1 == eThirdParty &&
		        (PlayerTypes)it->m_eFromPlayer == eFrom)
		{
			it->m_iDuration = iNewDuration;
			break;
		}
	}
}

bool CvDeal::ContainsItemType(TradeableItems eItemType, PlayerTypes eFrom /* = NO_PLAYER */)
{
	TradedItemList::iterator it;
	for(it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if(it->m_eItemType == eItemType && (eFrom == NO_PLAYER || it->m_eFromPlayer == eFrom))
		{
			return true;
		}
	}
	return false;
}

// PRIVATE METHODS

FDataStream& OldLoad(FDataStream& loadFrom, CvDeal& writeTo)
{
	int iEntriesToRead;
	CvTradedItem tempItem;

	loadFrom >> writeTo.m_eFromPlayer;
	loadFrom >> writeTo.m_eToPlayer;
	loadFrom >> writeTo.m_iFinalTurn;
	loadFrom >> writeTo.m_iDuration;
	loadFrom >> writeTo.m_iStartTurn;
	loadFrom >> writeTo.m_bConsideringForRenewal;
	loadFrom >> writeTo.m_bDealCancelled;
	loadFrom >> writeTo.m_ePeaceTreatyType;
	loadFrom >> writeTo.m_eSurrenderingPlayer;
	loadFrom >> writeTo.m_eDemandingPlayer;
	loadFrom >> writeTo.m_eRequestingPlayer;
	loadFrom >> iEntriesToRead;

	writeTo.m_TradedItems.clear();
	for(int iI = 0; iI < iEntriesToRead; iI++)
	{
		loadFrom = OldLoad(loadFrom, tempItem);
		writeTo.m_TradedItems.push_back(tempItem);
	}
	return loadFrom;
}

/// Serialization read
FDataStream& operator>>(FDataStream& loadFrom, CvDeal& writeTo)
{
	uint uiVersion;
	int iEntriesToRead;
	CvTradedItem tempItem;

	loadFrom >> uiVersion;
	MOD_SERIALIZE_INIT_READ(loadFrom);
	loadFrom >> writeTo.m_eFromPlayer;
	loadFrom >> writeTo.m_eToPlayer;
	loadFrom >> writeTo.m_iFinalTurn;
	loadFrom >> writeTo.m_iDuration;
	loadFrom >> writeTo.m_iStartTurn;
	loadFrom >> writeTo.m_bConsideringForRenewal;
	if (uiVersion >= 3)
	{
		loadFrom >> writeTo.m_bCheckedForRenewal;
	}
	else
	{
		writeTo.m_bCheckedForRenewal = false;
	}
	loadFrom >> writeTo.m_bDealCancelled;
	loadFrom >> writeTo.m_ePeaceTreatyType;
	loadFrom >> writeTo.m_eSurrenderingPlayer;
	loadFrom >> writeTo.m_eDemandingPlayer;
	loadFrom >> writeTo.m_eRequestingPlayer;
	loadFrom >> iEntriesToRead;

	writeTo.m_TradedItems.clear();
	for(int iI = 0; iI < iEntriesToRead; iI++)
	{
		if(uiVersion >= 2)
		{
			loadFrom >> tempItem;
		}
		else
		{
			loadFrom = OldLoad(loadFrom, tempItem);
		}
		writeTo.m_TradedItems.push_back(tempItem);
	}
	return loadFrom;
}

/// Serialization write
FDataStream& operator<<(FDataStream& saveTo, const CvDeal& readFrom)
{
	// Current version number
	uint uiVersion = 3;
	saveTo << uiVersion;
	MOD_SERIALIZE_INIT_WRITE(saveTo);
	saveTo << readFrom.m_eFromPlayer;
	saveTo << readFrom.m_eToPlayer;
	saveTo << readFrom.m_iFinalTurn;
	saveTo << readFrom.m_iDuration;
	saveTo << readFrom.m_iStartTurn;
	saveTo << readFrom.m_bConsideringForRenewal;
	saveTo << readFrom.m_bCheckedForRenewal;
	saveTo << readFrom.m_bDealCancelled;
	saveTo << readFrom.m_ePeaceTreatyType;
	saveTo << readFrom.m_eSurrenderingPlayer;
	saveTo << readFrom.m_eDemandingPlayer;
	saveTo << readFrom.m_eRequestingPlayer;
	saveTo << static_cast<unsigned int>(readFrom.m_TradedItems.size());
	TradedItemList::const_iterator it;
	for(it = readFrom.m_TradedItems.begin(); it != readFrom.m_TradedItems.end(); ++it)
	{
		saveTo << *it;
	}

	return saveTo;
}

//=====================================
// CvGameDeals
//=====================================

/// Constructor
CvGameDeals::CvGameDeals()
	: m_uiDealCounter(0)
{
	Init();
}

/// Destructor
CvGameDeals::~CvGameDeals()
{
	for(std::vector<std::pair<uint, CvDeal*> >::iterator it = m_Deals.begin();
	        it != m_Deals.end(); ++it)
	{
		delete(*it).second;
		it->second = NULL;
	}

	m_Deals.clear();
}

/// Initialize
void CvGameDeals::Init()
{
	m_ProposedDeals.clear();
	m_CurrentDeals.clear();
	m_HistoricalDeals.clear();
}

/// Save off a new deal that has been agreed to
void CvGameDeals::AddProposedDeal(CvDeal kDeal)
{
#if defined(MOD_AI_MP_DIPLOMACY)
	if (MOD_AI_MP_DIPLOMACY) {
		PlayerTypes eFrom = kDeal.GetFromPlayer();
		PlayerTypes eTo = kDeal.GetToPlayer();

		if (CvPreGame::isHuman(eFrom) && CvPreGame::isHuman(eTo))
		{
			// only one deal from Human to Human
			CvDeal kRemovedDeal;
			while (RemoveProposedDeal(eFrom, eTo, &kRemovedDeal, true))
			{//deal from eCancelPlayer
				FinalizeDeal(kRemovedDeal, false);
			}
			while (RemoveProposedDeal(eTo, eFrom, &kRemovedDeal, true))
			{//deal to eCancelPlayer
				FinalizeDeal(kRemovedDeal, false);
			}
		}
	}
#endif

	// Store Deal away
	m_ProposedDeals.push_back(kDeal);

	// Update UI if we were involved in the deal
	PlayerTypes eActivePlayer = GC.getGame().getActivePlayer();
	if(kDeal.m_eFromPlayer == eActivePlayer || kDeal.m_eToPlayer == eActivePlayer)
	{
		GC.GetEngineUserInterface()->setDirty(GameData_DIRTY_BIT, true);
	}
}

#if defined(MOD_AI_MP_DIPLOMACY)
/// Removes a deal from the proposed deals list (returns FALSE if deal not found)
bool CvGameDeals::RemoveProposedDeal(PlayerTypes eFromPlayer, PlayerTypes eToPlayer, CvDeal* pDealOut, bool latest)
{
	CvDeal* pDeal = GetProposedDeal(eFromPlayer, eToPlayer, latest);

	if (!pDeal)
		return false;

	if (pDealOut)
	{
		*pDealOut = *pDeal;
	}

	m_ProposedDeals.erase(pDeal);

	// Super Power V11: refresh the score list / diplomacy lists. They rebuild their
	// "proposal pending" icons from SerialEventGameDataDirty, which AddProposedDeal
	// already marks; without this the icons keep showing a proposal that was just
	// accepted/withdrawn until some unrelated dirty event happens.
	PlayerTypes eActivePlayer = GC.getGame().getActivePlayer();
	if(eFromPlayer == eActivePlayer || eToPlayer == eActivePlayer)
	{
		GC.GetEngineUserInterface()->setDirty(GameData_DIRTY_BIT, true);
	}

	return true;
}

#endif

#if defined(MOD_GLOBAL_SUZERAIN)
bool CvDeal::ValidateVassalDemand() const
{
	const PlayerTypes eOverlord = GetDemandingPlayer();
	if (eOverlord == NO_PLAYER || eOverlord < 0 || eOverlord >= MAX_MAJOR_CIVS) return true;
	const PlayerTypes eVassal = GetOtherPlayer(eOverlord);
	if (eVassal == NO_PLAYER || eVassal < 0 || eVassal >= MAX_MAJOR_CIVS || GET_PLAYER(eVassal).GetOverlord() != eOverlord) return true;
	const CvPlayer& kOverlord = GET_PLAYER(eOverlord);
	const CvPlayer& kVassal = GET_PLAYER(eVassal);
	int iGold = 0;
	int iGoldPerTurn = 0;
	int iCityPopulation = 0;
	std::vector<int> vResourceDemand(GC.getNumResourceInfos(), 0);
	bool bHasItem = false;
	for (TradedItemList::const_iterator it = m_TradedItems.begin(); it != m_TradedItems.end(); ++it)
	{
		if (it->m_eFromPlayer != eVassal) return false;
		bHasItem = true;
		switch (it->m_eItemType)
		{
		case TRADE_ITEM_GOLD:
			if (it->m_iData1 < 0 || iGold > INT_MAX - it->m_iData1) return false;
			iGold += it->m_iData1;
			break;
		case TRADE_ITEM_GOLD_PER_TURN:
			if (it->m_iData1 < 0 || iGoldPerTurn > INT_MAX - it->m_iData1) return false;
			iGoldPerTurn += it->m_iData1;
			break;
		case TRADE_ITEM_CITIES:
		{
			CvPlot* pPlot = GC.getMap().plot(it->m_iData1, it->m_iData2);
			CvCity* pCity = pPlot ? pPlot->getPlotCity() : NULL;
			if (pCity == NULL || pCity->getOwner() != eVassal) return false;
			for (TradedItemList::const_iterator itPrevious = m_TradedItems.begin(); itPrevious != it; ++itPrevious)
			{
				if (itPrevious->m_eItemType == TRADE_ITEM_CITIES && itPrevious->m_iData1 == it->m_iData1 && itPrevious->m_iData2 == it->m_iData2) return false;
			}
			iCityPopulation += pCity->getPopulation();
			break;
		}
		case TRADE_ITEM_RESOURCES:
		{
			const ResourceTypes eResource = (ResourceTypes)it->m_iData1;
			if (eResource < 0 || eResource >= GC.getNumResourceInfos() || it->m_iData2 < 0) return false;
			if (vResourceDemand[eResource] > INT_MAX - it->m_iData2) return false;
			vResourceDemand[eResource] += it->m_iData2;
			break;
		}
		default: return false;
		}
	}
	if (!bHasItem) return false;
	const int iCityPercent = kOverlord.GetVassalDemandCityPopulationPercentFor(eVassal);
	const int iGoldPercent = kOverlord.GetVassalDemandGoldPercentFor(eVassal);
	const int iGPTPercent = kOverlord.GetVassalDemandGoldPerTurnPercentFor(eVassal);
	const int iLuxuryPercent = kOverlord.GetVassalDemandLuxuryResourcePercentFor(eVassal);
	const int iStrategicPercent = kOverlord.GetVassalDemandStrategicResourcePercentFor(eVassal);
	if (iGold > (std::max(0, kVassal.GetTreasury()->GetGold()) * iGoldPercent) / 100) return false;
	if (iGoldPerTurn > (std::max(0, kVassal.calculateGoldRate()) * iGPTPercent) / 100) return false;
	if (iCityPopulation > (std::max(0, kVassal.getTotalPopulation()) * iCityPercent) / 100) return false;
	for (int iResource = 0; iResource < GC.getNumResourceInfos(); ++iResource)
	{
		if (vResourceDemand[iResource] <= 0) continue;
		CvResourceInfo* pResource = GC.getResourceInfo((ResourceTypes)iResource);
		if (pResource == NULL) return false;
		const int iPercent = pResource->getResourceUsage() == RESOURCEUSAGE_LUXURY ? iLuxuryPercent : (pResource->getResourceUsage() == RESOURCEUSAGE_STRATEGIC ? iStrategicPercent : 0);
		if (iPercent <= 0 || vResourceDemand[iResource] > (std::max(0, kVassal.getNumResourceAvailable((ResourceTypes)iResource, false)) * iPercent) / 100) return false;
	}
	return true;
}
#endif

#if defined(MOD_AI_MP_DIPLOMACY)
bool CvDeal::AreAllTradeItemsValid()
{
#if defined(MOD_GLOBAL_SUZERAIN)
	if (GetDemandingPlayer() != NO_PLAYER && !ValidateVassalDemand()) return false;
#endif
	TradedItemList::iterator iter;
	for (iter = m_TradedItems.begin(); iter != m_TradedItems.end(); ++iter)
	{
		if (iter->m_bToRenewed)  // slewis - added exception in case of something that was renewed
		{
			continue;
		}

		if (!IsPossibleToTradeItem(iter->m_eFromPlayer, GetOtherPlayer(iter->m_eFromPlayer), iter->m_eItemType, iter->m_iData1, iter->m_iData2, iter->m_iData3, iter->m_bFlag1, false, true))
			return false;
	}
	return true;
}
#endif

#if defined(MOD_GLOBAL_SUZERAIN)
//--------------------------------------------------------------------------------
void CvGameDeals::ApplyVassalDealTax(PlayerTypes eRecipient, PlayerTypes eCounterparty, int iAmount, bool bPerTurn)
{
	// The tariff applies when one side is an overlord and the other is not its
	// vassal. A vassal trades tariff-free with its overlord and with other
	// vassals.
	PlayerTypes eOverlord = NO_PLAYER;
	PlayerTypes ePayer = NO_PLAYER;

	if (GET_PLAYER(eCounterparty).HasAnyVassal() && !GET_PLAYER(eRecipient).IsVassalOf(eCounterparty))
	{
		eOverlord = eCounterparty;
		ePayer = eRecipient;
	}
	else if (GET_PLAYER(eRecipient).HasAnyVassal() && !GET_PLAYER(eCounterparty).IsVassalOf(eRecipient))
	{
		eOverlord = eRecipient;
		ePayer = eCounterparty;
	}
	else
	{
		return;
	}

	int iTariffPercent = GET_PLAYER(eOverlord).GetTariffPercentFor(ePayer);
	if (iTariffPercent <= 0) return;

	int iTariff = iAmount * iTariffPercent / 100;
	if (iTariff <= 0) return;

	PlayerTypes eOtherSide = (eOverlord == eCounterparty) ? eRecipient : eCounterparty;

	if (bPerTurn)
	{
		GET_PLAYER(ePayer).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iTariff);
		GET_PLAYER(eOverlord).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iTariff);
		GET_PLAYER(eOverlord).RecordVassalDealGPT(ePayer, eOtherSide, iTariff);
	}
	else
	{
		GET_PLAYER(ePayer).GetTreasury()->ChangeGold(-iTariff);
		GET_PLAYER(eOverlord).GetTreasury()->ChangeGold(iTariff);
		GET_PLAYER(eOverlord).RecordVassalDealGold(ePayer, eOtherSide, iTariff);
	}
}
#endif

#if defined(MOD_AI_MP_DIPLOMACY)
/// Moves a deal from the proposed list to the active one (returns FALSE if deal is not valid)
bool CvGameDeals::FinalizeDeal(PlayerTypes eFromPlayer, PlayerTypes eToPlayer, bool bAccepted, bool latest)
{
	CvDeal kDeal;
	if (!RemoveProposedDeal(eFromPlayer, eToPlayer, &kDeal, latest))
	{
		LogDealFailed(NULL, false, !bAccepted, false);
		return false;
	}
	return FinalizeDeal(kDeal, bAccepted);
}

/// Moves a deal from the proposed list to the active one (returns FALSE if deal not valid)
bool CvGameDeals::FinalizeDeal(CvDeal kDeal, bool bAccepted)
{
	PlayerTypes eFromPlayer = kDeal.m_eFromPlayer;
	PlayerTypes eToPlayer = kDeal.m_eToPlayer;
	bool bFoundIt = true;
	bool bValid = kDeal.AreAllTradeItemsValid();
	CvWeightedVector<TeamTypes, MAX_CIV_TEAMS, true> veNowAtPeacePairs; // hacked CvWeighedVector to keep track of third party minors that this deal makes at peace
	{
		if(!bValid || !bAccepted)
		{
			LogDealFailed(&kDeal, false, !bAccepted, true);
		}

		if(bValid && bAccepted)
		{
			FinalizeDealValidAndAccepted(eFromPlayer, eToPlayer, kDeal, bAccepted, veNowAtPeacePairs);
		}
	}
	
	FinalizeDealNotify(eFromPlayer, eToPlayer, veNowAtPeacePairs);

	return bFoundIt && bValid;
}

/// Moves a deal from the proposed list to the active one (returns FALSE if deal not found)
bool CvGameDeals::FinalizeDeal(PlayerTypes eFromPlayer, PlayerTypes eToPlayer, bool bAccepted)
{
	DealList::iterator dealIt;
	CvDeal kDeal;
	bool bFoundIt = false;
	bool bValid   = true;
	CvWeightedVector<TeamTypes, MAX_CIV_TEAMS, true> veNowAtPeacePairs; // hacked CvWeighedVector to keep track of third party minors that this deal makes at peace

	// Find the deal in the list of proposed deals
	for(dealIt = m_ProposedDeals.begin(); dealIt != m_ProposedDeals.end(); ++dealIt)
	{
		if(dealIt->m_eFromPlayer == eFromPlayer && dealIt->m_eToPlayer == eToPlayer)
		{
			kDeal = *dealIt;

// EFB: once we can use list containers in AutoVariables, go back to this way of deleting
//			m_ProposedDeals.erase(dealIt);
			bFoundIt = true;
		}
	}

	if(bFoundIt)
	{
#if defined(MOD_GLOBAL_SUZERAIN)
		if (kDeal.GetDemandingPlayer() != NO_PLAYER && !kDeal.ValidateVassalDemand())
			bValid = false;
#endif

		TradedItemList::iterator iter;
		for(iter = kDeal.m_TradedItems.begin(); iter != kDeal.m_TradedItems.end(); ++iter)
		{
			if(iter->m_bToRenewed)  // slewis - added exception in case of something that was renewed
			{
				continue;
			}

			if(!kDeal.IsPossibleToTradeItem(iter->m_eFromPlayer, kDeal.GetOtherPlayer(iter->m_eFromPlayer), iter->m_eItemType, iter->m_iData1, iter->m_iData2, iter->m_iData3, iter->m_bFlag1, false, true))
			{
				// mark that the deal is no longer valid. We will still delete the deal but not commit its actions
				bValid = false;
				break;
			}
		}


		// **** START HACK ****
		// EFB: temporary delete method; recopy vector without this element
		//
		// Copy the deals into a temporary container
		DealList tempDeals;
		for(dealIt = m_ProposedDeals.begin(); dealIt != m_ProposedDeals.end(); ++dealIt)
		{
			tempDeals.push_back(*dealIt);
		}

		// Copy back in minus this element
		m_ProposedDeals.clear();
		for(dealIt = tempDeals.begin(); dealIt != tempDeals.end(); ++dealIt)
		{
			if(dealIt->m_eFromPlayer != eFromPlayer || dealIt->m_eToPlayer != eToPlayer)
			{
				m_ProposedDeals.push_back(*dealIt);
			}
		}
		// **** END HACK ****

		// Super Power V11: make the UI drop the pending-proposal indicator right away.
		PlayerTypes eActivePlayer = GC.getGame().getActivePlayer();
		if(eFromPlayer == eActivePlayer || eToPlayer == eActivePlayer)
		{
			GC.GetEngineUserInterface()->setDirty(GameData_DIRTY_BIT, true);
		}

		if(bValid && bAccepted)
		{
			FinalizeDealValidAndAccepted(eFromPlayer, eToPlayer, kDeal, bAccepted, veNowAtPeacePairs);
		}
	}
	
	FinalizeDealNotify(eFromPlayer, eToPlayer, veNowAtPeacePairs);

	return bFoundIt && bValid;
}

void CvGameDeals::FinalizeDealValidAndAccepted(PlayerTypes eFromPlayer, PlayerTypes /* eToPlayer */, CvDeal& kDeal, bool bAccepted, CvWeightedVector<TeamTypes, MAX_CIV_TEAMS, true>& veNowAtPeacePairs)
{
	// Determine total duration of the Deal
	int iLatestItemLastTurn = 0;
	int iLongestDuration = 0;
	//int iTemp;

	TradedItemList::iterator it;
	for(it = kDeal.m_TradedItems.begin(); it != kDeal.m_TradedItems.end(); ++it)
	{
		CvAssertMsg(it->m_eFromPlayer == kDeal.m_eFromPlayer || it->m_eFromPlayer == kDeal.m_eToPlayer, "DEAL: Adding deal that has an item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

		// Calculate duration
		if(it->m_iDuration > 0)
		{
			it->m_iFinalTurn = it->m_iDuration + GC.getGame().getGameTurn();
			if(it->m_iDuration > iLongestDuration)
			{
				iLongestDuration = it->m_iDuration;
				iLatestItemLastTurn = it->m_iFinalTurn;
			}
		}
	}

	kDeal.m_iDuration = iLongestDuration;
	kDeal.m_iFinalTurn = iLatestItemLastTurn;
	kDeal.m_iStartTurn = GC.getGame().getGameTurn();

	// Add to current deals
	CvAssertMsg(kDeal.m_TradedItems.size() > 0, "New deal has no tradeable items!");
	m_CurrentDeals.push_back(kDeal);
	kDeal.m_iStartTurn = GC.getGame().getGameTurn();

	bool bSentResearchAgreementNotification = false;

	int iCost;

	// What effects does this Deal have right now?
	PlayerTypes eAcceptedFromPlayer;
	PlayerTypes eAcceptedToPlayer;
	TeamTypes eFromTeam;
	TeamTypes eToTeam;

	for(it = kDeal.m_TradedItems.begin(); it != kDeal.m_TradedItems.end(); ++it)
	{
		// if the deal is renewed do not start it up
		if(it->m_bToRenewed)
		{
			if (MOD_AI_MP_DIPLOMACY) {
				LogDealFailed(&kDeal, true, !bAccepted, false);
			}
			continue;
		}

		eAcceptedFromPlayer = it->m_eFromPlayer;
		eAcceptedToPlayer = kDeal.GetOtherPlayer(eAcceptedFromPlayer);
		eFromTeam = GET_PLAYER(eAcceptedFromPlayer).getTeam();
		eToTeam = GET_PLAYER(eAcceptedToPlayer).getTeam();

		CvAssertMsg(eAcceptedFromPlayer == kDeal.m_eFromPlayer || eAcceptedFromPlayer == kDeal.m_eToPlayer, "DEAL: Adding deal that has an item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

		// Deduct Gold cost (if applicable)
		iCost = GetTradeItemGoldCost(it->m_eItemType, eAcceptedFromPlayer, eAcceptedToPlayer);
		GET_PLAYER(eAcceptedFromPlayer).GetTreasury()->ChangeGold(-iCost);

		// Gold
		if(it->m_eItemType == TRADE_ITEM_GOLD)
		{
			int iGoldAmount = it->m_iData1;
			GET_PLAYER(eAcceptedFromPlayer).GetTreasury()->ChangeGold(-iGoldAmount);
			GET_PLAYER(eAcceptedToPlayer).GetTreasury()->ChangeGold(iGoldAmount);
#if defined(MOD_GLOBAL_SUZERAIN)
			ApplyVassalDealTax(eAcceptedToPlayer, eAcceptedFromPlayer, iGoldAmount, false);
#endif
		}
		// Gold Per Turn
		else if(it->m_eItemType == TRADE_ITEM_GOLD_PER_TURN)
		{
			int iGoldPerTurn = it->m_iData1;
			GET_PLAYER(eAcceptedFromPlayer).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iGoldPerTurn);
			GET_PLAYER(eAcceptedToPlayer).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iGoldPerTurn);
#if defined(MOD_GLOBAL_SUZERAIN)
			ApplyVassalDealTax(eAcceptedToPlayer, eAcceptedFromPlayer, iGoldPerTurn, true);
#endif
		}
		// Resource
		else if(it->m_eItemType == TRADE_ITEM_RESOURCES)
		{
			ResourceTypes eResource = (ResourceTypes) it->m_iData1;
			int iResourceQuantity = it->m_iData2;
			GET_PLAYER(eAcceptedFromPlayer).changeResourceExport(eResource, iResourceQuantity);
			GET_PLAYER(eAcceptedToPlayer).changeResourceImport(eResource, iResourceQuantity);

#if !defined(NO_ACHIEVEMENTS)
			//Resource Trading Achievements
			if(!GC.getGame().isGameMultiPlayer())
			{
				if(GET_PLAYER(eAcceptedFromPlayer).isHuman())
				{
					gDLL->IncrementSteamStatAndUnlock(ESTEAMSTAT_RESOURCESTRADED, 100, ACHIEVEMENT_100RESOURCES);

					if(GC.getResourceInfo(eResource)->getResourceUsage() == RESOURCEUSAGE_LUXURY)
					{
						//OutputDebugString("\nStep0");
						if(((CvString)GET_PLAYER(eAcceptedFromPlayer).getLeaderTypeKey() == "LEADER_HARUN_AL_RASHID"))
						{
							//OutputDebugString("\nStep1");
							int iJ;
							for(iJ = 0; iJ < GC.getNumBuildingInfos(); iJ++)
							{
								CvBuildingEntry* pkBuildingEntry = GC.getBuildingInfo((BuildingTypes)iJ);
								if(pkBuildingEntry)
								{
									if((CvString)pkBuildingEntry->GetType() == "BUILDING_BAZAAR")
									{
										//OutputDebugString("\nStep2");
										if(GET_PLAYER(eAcceptedFromPlayer).getBuildingClassCount((BuildingClassTypes)pkBuildingEntry->GetBuildingClassType()) >= 1)
										{
											gDLL->UnlockAchievement(ACHIEVEMENT_SPECIAL_TRADER);
										}

									}
								}
							}
						}
					}
				}
			}
#endif
		}
		// City
		else if(it->m_eItemType == TRADE_ITEM_CITIES)
		{
			CvCity* pCity = GC.getMap().plot(it->m_iData1, it->m_iData2)->getPlotCity();
			if(pCity != NULL)
				GET_PLAYER(eAcceptedToPlayer).acquireCity(pCity, false, true);
		}
		else if (it->m_eItemType == TRADE_ITEM_TECHS)
		{
			GET_TEAM(eToTeam).setHasTech((TechTypes)it->m_iData1, true, eAcceptedToPlayer, true, true);
		}
		else if(it->m_eItemType == TRADE_ITEM_ALLOW_EMBASSY)
		{
			GET_TEAM(eToTeam).SetHasEmbassyAtTeam(eFromTeam, true);
		}
		else if(it->m_eItemType == TRADE_ITEM_DECLARATION_OF_FRIENDSHIP)
		{
			// Declaration of friendship always goes both ways.  We will most likely have two entries in the deal for this
			// but just in case, set both anyway.
			GET_PLAYER(eAcceptedFromPlayer).GetDiplomacyAI()->SetDoFAccepted(eAcceptedToPlayer, true);
			GET_PLAYER(eAcceptedFromPlayer).GetDiplomacyAI()->SetDoFCounter(eAcceptedToPlayer, 0);
			GET_PLAYER(eAcceptedToPlayer).GetDiplomacyAI()->SetDoFAccepted(eAcceptedFromPlayer, true);
			GET_PLAYER(eAcceptedToPlayer).GetDiplomacyAI()->SetDoFCounter(eAcceptedFromPlayer, 0);
		}
		// Vote Commitment
		else if(it->m_eItemType == TRADE_ITEM_VOTE_COMMITMENT)
		{
			GET_PLAYER(eAcceptedFromPlayer).GetLeagueAI()->AddVoteCommitment(eAcceptedToPlayer, it->m_iData1, it->m_iData2, it->m_iData3, it->m_bFlag1);
		}
		else if (it->m_eItemType == TRADE_ITEM_DIPLOMATIC_MARRIAGE)
		{
			GET_PLAYER(eAcceptedFromPlayer).GetDiplomacyAI()->SetMarriageAccepted(eAcceptedToPlayer, true);
			GET_PLAYER(eAcceptedFromPlayer).GetDiplomacyAI()->SetMarriageCounter(eAcceptedToPlayer, 0);
			GET_PLAYER(eAcceptedToPlayer).GetDiplomacyAI()->SetMarriageAccepted(eAcceptedFromPlayer, true);
			GET_PLAYER(eAcceptedToPlayer).GetDiplomacyAI()->SetMarriageCounter(eAcceptedFromPlayer, 0);

			// let's forget the denounce
			GET_PLAYER(eAcceptedFromPlayer).GetDiplomacyAI()->SetDenouncedPlayer(eAcceptedToPlayer, false);
			GET_PLAYER(eAcceptedFromPlayer).GetDiplomacyAI()->SetDenouncedPlayerCounter(eAcceptedToPlayer, -1);
			GET_PLAYER(eAcceptedToPlayer).GetDiplomacyAI()->SetDenouncedPlayer(eAcceptedFromPlayer, false);
			GET_PLAYER(eAcceptedToPlayer).GetDiplomacyAI()->SetDenouncedPlayerCounter(eAcceptedFromPlayer, -1);
		}
		else if (it->m_eItemType == TRADE_ITEM_DUAL_EMPIRE_TREATY)
		{
			CvPlayer* pLeader = nullptr;
			CvPlayer* pFollower = nullptr;
			if (GET_PLAYER(eAcceptedFromPlayer).GetPlayerTraits()->IsAbleToDualEmpire())
			{
				pLeader = &GET_PLAYER(eAcceptedFromPlayer);
				pFollower = &GET_PLAYER(eAcceptedToPlayer);
			}
			else if (GET_PLAYER(eAcceptedToPlayer).GetPlayerTraits()->IsAbleToDualEmpire())
			{
				pLeader = &GET_PLAYER(eAcceptedToPlayer);
				pFollower = &GET_PLAYER(eAcceptedFromPlayer);
			}

			if (pLeader != nullptr && pFollower != nullptr)
			{
				auto* pFollowerCapital = pFollower->getCapitalCity();
				auto* pNewSecondCapital = pLeader->acquireCity(pFollowerCapital, false, true, true, true);
				if (pNewSecondCapital != nullptr)
				{
					pNewSecondCapital->SetSecondCapital(true);
					pLeader->AddSecondCapital(pNewSecondCapital->GetID());
				}

				int iLoop = 0;
				for (CvCity* pCity = pFollower->firstCity(&iLoop); pCity != NULL; pCity = pFollower->nextCity(&iLoop))
				{
					if(pCity->getOriginalOwner() == eAcceptedToPlayer)
					{
						pLeader->acquireCity(pCity, false, true, true, true, true);
					}
					else
					{
						pLeader->acquireCity(pCity, false, true, true, false, true);
					}
				}

				iLoop = 0;
				for (CvCity* pCity = pLeader->firstCity(&iLoop); pCity != NULL; pCity = pLeader->nextCity(&iLoop))
				{
					pCity->UpdateCorruption();
				}

				CvPlayer::GetUCTypesFromPlayer(*pFollower, &pLeader->GetUUFromDualEmpire(),
					&pLeader->GetUBFromDualEmpire(),
					&pLeader->GetUIFromDualEmpire());
			}

			GET_PLAYER(eAcceptedFromPlayer).GetDiplomacyAI()->ChangeDualEmpireTreatyCounter(1);
			GET_PLAYER(eAcceptedToPlayer).GetDiplomacyAI()->ChangeDualEmpireTreatyCounter(1);
		}
		// Open Borders
		else if(it->m_eItemType == TRADE_ITEM_OPEN_BORDERS)
		{
			GET_PLAYER(eAcceptedFromPlayer).SetAllowsOpenBordersToPlayer(eAcceptedToPlayer, true);
		}
		// Defensive Pact
		else if(it->m_eItemType == TRADE_ITEM_DEFENSIVE_PACT)
		{
			GET_TEAM(eFromTeam).SetHasDefensivePact(eToTeam, true);
		}
		// Research Agreement
		else if(it->m_eItemType == TRADE_ITEM_RESEARCH_AGREEMENT)
		{
			GET_TEAM(eFromTeam).SetHasResearchAgreement(eToTeam, true);
			GET_PLAYER(eAcceptedFromPlayer).GetTreasury()->LogExpenditure(GET_PLAYER(eAcceptedToPlayer).getCivilizationShortDescription(), iCost, 9);

			if(!bSentResearchAgreementNotification)
			{
				bSentResearchAgreementNotification = true;
				GC.getGame().DoResearchAgreementNotification(eFromTeam, eToTeam);
			}
		}
		// Trade Agreement
		else if(it->m_eItemType == TRADE_ITEM_TRADE_AGREEMENT)
		{
			GET_TEAM(eFromTeam).SetHasTradeAgreement(eToTeam, true);
		}
		// Third Party Peace
		else if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_PEACE)
		{
			TeamTypes eTargetTeam = (TeamTypes) it->m_iData1;
			bool bTargetTeamIsMinor = GET_TEAM(eTargetTeam).isMinorCiv();
#if defined(MOD_EVENTS_WAR_AND_PEACE)
					GET_TEAM(eFromTeam).makePeace(eTargetTeam, /*bBumpUnits*/ true, /*bSuppressNotification*/ bTargetTeamIsMinor, eFromPlayer);
#else
					GET_TEAM(eFromTeam).makePeace(eTargetTeam, /*bBumpUnits*/ true, /*bSuppressNotification*/ bTargetTeamIsMinor);
#endif
			GET_TEAM(eFromTeam).setForcePeace(eTargetTeam, true);
			GET_TEAM(eTargetTeam).setForcePeace(eFromTeam, true);

			if(bTargetTeamIsMinor)
				veNowAtPeacePairs.push_back(eTargetTeam, eFromTeam); //eFromTeam is second so we can take advantage of CvWeightedVector's sort by weights
		}
		// Third Party War
		else if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_WAR)
		{
			TeamTypes eTargetTeam = (TeamTypes) it->m_iData1;
#if defined(MOD_EVENTS_WAR_AND_PEACE)
					GET_TEAM(eFromTeam).declareWar(eTargetTeam, false, eFromPlayer);
#else
					GET_TEAM(eFromTeam).declareWar(eTargetTeam);
#endif

			int iLockedTurns = /*15*/ GC.getCOOP_WAR_LOCKED_LENGTH();
			GET_TEAM(eFromTeam).ChangeNumTurnsLockedIntoWar(eTargetTeam, iLockedTurns);
		}
		// **** Peace Treaty **** this should always be the last item processed!!!
		else if(it->m_eItemType == TRADE_ITEM_PEACE_TREATY)
		{
#if defined(MOD_EVENTS_WAR_AND_PEACE)
					GET_TEAM(eFromTeam).makePeace(eToTeam, true, false, eFromPlayer);
#else
					GET_TEAM(eFromTeam).makePeace(eToTeam);
#endif
			GET_TEAM(eFromTeam).setForcePeace(eToTeam, true);
		}
		//////////////////////////////////////////////////////////////////////
		// **** DO NOT PUT ANYTHING AFTER THIS LINE ****
		//////////////////////////////////////////////////////////////////////
	}

	LogDealComplete(&kDeal);

	// Everything the deal changed is now owned or promised, so both sides' cached item values are stale
	GET_PLAYER(kDeal.m_eFromPlayer).GetDealAI()->ClearCachedDealItemValues();
	GET_PLAYER(kDeal.m_eToPlayer).GetDealAI()->ClearCachedDealItemValues();
}

void CvGameDeals::FinalizeDealNotify(PlayerTypes eFromPlayer, PlayerTypes eToPlayer, CvWeightedVector<TeamTypes, MAX_CIV_TEAMS, true>& veNowAtPeacePairs)
{
	// Update UI if we were involved in the deal
	PlayerTypes eActivePlayer = GC.getGame().getActivePlayer();
	if(eFromPlayer == eActivePlayer || eToPlayer == eActivePlayer)
	{
		GC.GetEngineUserInterface()->setDirty(GameData_DIRTY_BIT, true);
	}

	// Send out a condensed notification if peace was made with third party minor civs in this deal
	if(veNowAtPeacePairs.size() > 0)
	{
		// Loop through all teams
		for(int iFromTeamIndex = 0; iFromTeamIndex < MAX_CIV_TEAMS; iFromTeamIndex++)
		{
			TeamTypes eFromTeam = (TeamTypes) iFromTeamIndex;
			TeamTypes eToTeam = NO_TEAM;
			bool bFromTeamMadePeace = false;

			Localization::String strTemp = Localization::Lookup("TXT_KEY_MISC_MADE_PEACE_WITH_MINOR_ALLIES");
			Localization::String strSummary = Localization::Lookup("TXT_KEY_MISC_MADE_PEACE_WITH_MINOR_ALLIES_SUMMARY");
			strTemp << GET_TEAM(eFromTeam).getName().GetCString();
			strSummary << GET_TEAM(eFromTeam).getName().GetCString();
			CvString strMessage = strTemp.toUTF8();

			// Did this team make peace with someone in this deal?
			for(int iPairIndex = 0; iPairIndex < veNowAtPeacePairs.size(); iPairIndex++)
			{
				if(veNowAtPeacePairs.GetWeight(iPairIndex) == (int) eFromTeam)
				{
					eToTeam = veNowAtPeacePairs.GetElement(iPairIndex);
					strTemp = Localization::Lookup(GET_TEAM(eToTeam).getName().GetCString());
					strMessage = strMessage + "[NEWLINE]" + strTemp.toUTF8();
					bFromTeamMadePeace = true;
				}
			}

			// Send out notifications if there was a change
			if(bFromTeamMadePeace)
			{
				// Send out the notifications to other players
				for(int iNotifPlayerLoop = 0; iNotifPlayerLoop < MAX_MAJOR_CIVS; iNotifPlayerLoop++)
				{
					PlayerTypes eNotifPlayer = (PlayerTypes) iNotifPlayerLoop;

					if(!GET_PLAYER(eNotifPlayer).isAlive())
						continue;

					if(GET_PLAYER(eNotifPlayer).getTeam() == eFromTeam)
						continue;

					if(GET_TEAM(GET_PLAYER(eNotifPlayer).getTeam()).isHasMet(eFromTeam))  //antonjs: consider: what if eNotifPlayer hasn't met one or more of the minors that eFromTeam made peace with?
					{
						if(GET_PLAYER(eNotifPlayer).GetNotifications())
						{
							GET_PLAYER(eNotifPlayer).GetNotifications()->Add(NOTIFICATION_PEACE, strMessage, strSummary.toUTF8(), -1, -1, GET_TEAM(eFromTeam).getLeaderID(), eToTeam);
						}
					}
				}
			}
		}
	}
}
#else
/// Moves a deal from the proposed list to the active one (returns FALSE if deal not found)
bool CvGameDeals::FinalizeDeal(PlayerTypes eFromPlayer, PlayerTypes eToPlayer, bool bAccepted)
{
	DealList::iterator dealIt;
	CvDeal kDeal;
	bool bFoundIt = false;
	bool bValid   = true;
	CvWeightedVector<TeamTypes, MAX_CIV_TEAMS, true> veNowAtPeacePairs; // hacked CvWeighedVector to keep track of third party minors that this deal makes at peace

	// Find the deal in the list of proposed deals
	for(dealIt = m_ProposedDeals.begin(); dealIt != m_ProposedDeals.end(); ++dealIt)
	{
		if(dealIt->m_eFromPlayer == eFromPlayer && dealIt->m_eToPlayer == eToPlayer)
		{
			kDeal = *dealIt;

// EFB: once we can use list containers in AutoVariables, go back to this way of deleting
//			m_ProposedDeals.erase(dealIt);
			bFoundIt = true;
		}
	}

	if(bFoundIt)
	{
#if defined(MOD_GLOBAL_SUZERAIN)
		if (kDeal.GetDemandingPlayer() != NO_PLAYER && !kDeal.ValidateVassalDemand())
			bValid = false;
#endif

		TradedItemList::iterator iter;
		for(iter = kDeal.m_TradedItems.begin(); iter != kDeal.m_TradedItems.end(); ++iter)
		{
			if(iter->m_bToRenewed)  // slewis - added exception in case of something that was renewed
			{
				continue;
			}

			if(!kDeal.IsPossibleToTradeItem(iter->m_eFromPlayer, kDeal.GetOtherPlayer(iter->m_eFromPlayer), iter->m_eItemType, iter->m_iData1, iter->m_iData2, iter->m_iData3, iter->m_bFlag1, false, true))
			{
				// mark that the deal is no longer valid. We will still delete the deal but not commit its actions
				bValid = false;
				break;
			}
		}


		// **** START HACK ****
		// EFB: temporary delete method; recopy vector without this element
		//
		// Copy the deals into a temporary container
		DealList tempDeals;
		for(dealIt = m_ProposedDeals.begin(); dealIt != m_ProposedDeals.end(); ++dealIt)
		{
			tempDeals.push_back(*dealIt);
		}

		// Copy back in minus this element
		m_ProposedDeals.clear();
		for(dealIt = tempDeals.begin(); dealIt != tempDeals.end(); ++dealIt)
		{
			if(dealIt->m_eFromPlayer != eFromPlayer || dealIt->m_eToPlayer != eToPlayer)
			{
				m_ProposedDeals.push_back(*dealIt);
			}
		}
		// **** END HACK ****


		if(bValid && bAccepted)
		{
			// Determine total duration of the Deal
			int iLatestItemLastTurn = 0;
			int iLongestDuration = 0;
			//int iTemp;

			TradedItemList::iterator it;
			for(it = kDeal.m_TradedItems.begin(); it != kDeal.m_TradedItems.end(); ++it)
			{
				CvAssertMsg(it->m_eFromPlayer == kDeal.m_eFromPlayer || it->m_eFromPlayer == kDeal.m_eToPlayer, "DEAL: Adding deal that has an item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

				// Calculate duration
				if(it->m_iDuration > 0)
				{
					it->m_iFinalTurn = it->m_iDuration + GC.getGame().getGameTurn();
					if(it->m_iDuration > iLongestDuration)
					{
						iLongestDuration = it->m_iDuration;
						iLatestItemLastTurn = it->m_iFinalTurn;
					}
				}
			}

			kDeal.m_iDuration = iLongestDuration;
			kDeal.m_iFinalTurn = iLatestItemLastTurn;
			kDeal.m_iStartTurn = GC.getGame().getGameTurn();

			// Add to current deals
			CvAssertMsg(kDeal.m_TradedItems.size() > 0, "New deal has no tradeable items!");
			m_CurrentDeals.push_back(kDeal);
			kDeal.m_iStartTurn = GC.getGame().getGameTurn();

			bool bSentResearchAgreementNotification = false;

			int iCost;

			// What effects does this Deal have right now?
			PlayerTypes eAcceptedFromPlayer;
			PlayerTypes eAcceptedToPlayer;
			TeamTypes eFromTeam;
			TeamTypes eToTeam;

			for(it = kDeal.m_TradedItems.begin(); it != kDeal.m_TradedItems.end(); ++it)
			{
				// if the deal is renewed do not start it up
				if(it->m_bToRenewed)
				{
					continue;
				}

				eAcceptedFromPlayer = it->m_eFromPlayer;
				eAcceptedToPlayer = kDeal.GetOtherPlayer(eAcceptedFromPlayer);
				eFromTeam = GET_PLAYER(eAcceptedFromPlayer).getTeam();
				eToTeam = GET_PLAYER(eAcceptedToPlayer).getTeam();

				CvAssertMsg(eAcceptedFromPlayer == kDeal.m_eFromPlayer || eAcceptedFromPlayer == kDeal.m_eToPlayer, "DEAL: Adding deal that has an item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

				// Deduct Gold cost (if applicable)
				iCost = GetTradeItemGoldCost(it->m_eItemType, eAcceptedFromPlayer, eAcceptedToPlayer);
				GET_PLAYER(eAcceptedFromPlayer).GetTreasury()->ChangeGold(-iCost);

				// Gold
				if(it->m_eItemType == TRADE_ITEM_GOLD)
				{
					int iGoldAmount = it->m_iData1;
					GET_PLAYER(eAcceptedFromPlayer).GetTreasury()->ChangeGold(-iGoldAmount);
					GET_PLAYER(eAcceptedToPlayer).GetTreasury()->ChangeGold(iGoldAmount);
#if defined(MOD_GLOBAL_SUZERAIN)
					ApplyVassalDealTax(eAcceptedToPlayer, eAcceptedFromPlayer, iGoldAmount, false);
#endif
				}
				// Gold Per Turn
				else if(it->m_eItemType == TRADE_ITEM_GOLD_PER_TURN)
				{
					int iGoldPerTurn = it->m_iData1;
					GET_PLAYER(eAcceptedFromPlayer).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iGoldPerTurn);
					GET_PLAYER(eAcceptedToPlayer).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iGoldPerTurn);
#if defined(MOD_GLOBAL_SUZERAIN)
					ApplyVassalDealTax(eAcceptedToPlayer, eAcceptedFromPlayer, iGoldPerTurn, true);
#endif
				}
				// Resource
				else if(it->m_eItemType == TRADE_ITEM_RESOURCES)
				{
					ResourceTypes eResource = (ResourceTypes) it->m_iData1;
					int iResourceQuantity = it->m_iData2;
					GET_PLAYER(eAcceptedFromPlayer).changeResourceExport(eResource, iResourceQuantity);
					GET_PLAYER(eAcceptedToPlayer).changeResourceImport(eResource, iResourceQuantity);

#if !defined(NO_ACHIEVEMENTS)
					//Resource Trading Achievements
					if(!GC.getGame().isGameMultiPlayer())
					{
						if(GET_PLAYER(eAcceptedFromPlayer).isHuman())
						{
							gDLL->IncrementSteamStatAndUnlock(ESTEAMSTAT_RESOURCESTRADED, 100, ACHIEVEMENT_100RESOURCES);

							if(GC.getResourceInfo(eResource)->getResourceUsage() == RESOURCEUSAGE_LUXURY)
							{
								//OutputDebugString("\nStep0");
								if(((CvString)GET_PLAYER(eAcceptedFromPlayer).getLeaderTypeKey() == "LEADER_HARUN_AL_RASHID"))
								{
									//OutputDebugString("\nStep1");
									int iJ;
									for(iJ = 0; iJ < GC.getNumBuildingInfos(); iJ++)
									{
										CvBuildingEntry* pkBuildingEntry = GC.getBuildingInfo((BuildingTypes)iJ);
										if(pkBuildingEntry)
										{
											if((CvString)pkBuildingEntry->GetType() == "BUILDING_BAZAAR")
											{
												//OutputDebugString("\nStep2");
												if(GET_PLAYER(eAcceptedFromPlayer).getBuildingClassCount((BuildingClassTypes)pkBuildingEntry->GetBuildingClassType()) >= 1)
												{
													gDLL->UnlockAchievement(ACHIEVEMENT_SPECIAL_TRADER);
												}

											}
										}
									}
								}
							}
						}
					}
#endif
				}
				// City
				else if(it->m_eItemType == TRADE_ITEM_CITIES)
				{
					CvCity* pCity = GC.getMap().plot(it->m_iData1, it->m_iData2)->getPlotCity();
					if(pCity != NULL)
						GET_PLAYER(eAcceptedToPlayer).acquireCity(pCity, false, true);
				}
				else if (it->m_eItemType == TRADE_ITEM_TECHS)
				{
					GET_TEAM(eToTeam).setHasTech((TechTypes)it->m_iData1, true, eAcceptedToPlayer, true, true);
				}
				else if(it->m_eItemType == TRADE_ITEM_ALLOW_EMBASSY)
				{
					GET_TEAM(eToTeam).SetHasEmbassyAtTeam(eFromTeam, true);
				}
				else if(it->m_eItemType == TRADE_ITEM_DECLARATION_OF_FRIENDSHIP)
				{
					// Declaration of friendship always goes both ways.  We will most likely have two entries in the deal for this
					// but just in case, set both anyway.
					GET_PLAYER(eAcceptedFromPlayer).GetDiplomacyAI()->SetDoFAccepted(eAcceptedToPlayer, true);
					GET_PLAYER(eAcceptedFromPlayer).GetDiplomacyAI()->SetDoFCounter(eAcceptedToPlayer, 0);
					GET_PLAYER(eAcceptedToPlayer).GetDiplomacyAI()->SetDoFAccepted(eAcceptedFromPlayer, true);
					GET_PLAYER(eAcceptedToPlayer).GetDiplomacyAI()->SetDoFCounter(eAcceptedFromPlayer, 0);
				}
				// Vote Commitment
				else if(it->m_eItemType == TRADE_ITEM_VOTE_COMMITMENT)
				{
					GET_PLAYER(eAcceptedFromPlayer).GetLeagueAI()->AddVoteCommitment(eAcceptedToPlayer, it->m_iData1, it->m_iData2, it->m_iData3, it->m_bFlag1);
				}
				else if (it->m_eItemType == TRADE_ITEM_DIPLOMATIC_MARRIAGE)
				{
					// NOTE: This scope will not be compile. leave it blank
				}
				else if (it->m_eItemType == TRADE_ITEM_DUAL_EMPIRE_TREATY)
				{
					// NOTE: This scope will not be compile. leave it blank
				}
				// Open Borders
				else if(it->m_eItemType == TRADE_ITEM_OPEN_BORDERS)
				{
					GET_PLAYER(eAcceptedFromPlayer).SetAllowsOpenBordersToPlayer(eAcceptedToPlayer, true);
				}
				// Defensive Pact
				else if(it->m_eItemType == TRADE_ITEM_DEFENSIVE_PACT)
				{
					GET_TEAM(eFromTeam).SetHasDefensivePact(eToTeam, true);
				}
				// Research Agreement
				else if(it->m_eItemType == TRADE_ITEM_RESEARCH_AGREEMENT)
				{
					GET_TEAM(eFromTeam).SetHasResearchAgreement(eToTeam, true);
					GET_PLAYER(eAcceptedFromPlayer).GetTreasury()->LogExpenditure(GET_PLAYER(eAcceptedToPlayer).getCivilizationShortDescription(), iCost, 9);

					if(!bSentResearchAgreementNotification)
					{
						bSentResearchAgreementNotification = true;
						GC.getGame().DoResearchAgreementNotification(eFromTeam, eToTeam);
					}
				}
				// Trade Agreement
				else if(it->m_eItemType == TRADE_ITEM_TRADE_AGREEMENT)
				{
					GET_TEAM(eFromTeam).SetHasTradeAgreement(eToTeam, true);
				}
				// Third Party Peace
				else if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_PEACE)
				{
					TeamTypes eTargetTeam = (TeamTypes) it->m_iData1;
					bool bTargetTeamIsMinor = GET_TEAM(eTargetTeam).isMinorCiv();
#if defined(MOD_EVENTS_WAR_AND_PEACE)
					GET_TEAM(eFromTeam).makePeace(eTargetTeam, /*bBumpUnits*/ true, /*bSuppressNotification*/ bTargetTeamIsMinor, eFromPlayer);
#else
					GET_TEAM(eFromTeam).makePeace(eTargetTeam, /*bBumpUnits*/ true, /*bSuppressNotification*/ bTargetTeamIsMinor);
#endif
					GET_TEAM(eFromTeam).setForcePeace(eTargetTeam, true);
					GET_TEAM(eTargetTeam).setForcePeace(eFromTeam, true);

					if(bTargetTeamIsMinor)
						veNowAtPeacePairs.push_back(eTargetTeam, eFromTeam); //eFromTeam is second so we can take advantage of CvWeightedVector's sort by weights
				}
				// Third Party War
				else if(it->m_eItemType == TRADE_ITEM_THIRD_PARTY_WAR)
				{
					TeamTypes eTargetTeam = (TeamTypes) it->m_iData1;
#if defined(MOD_EVENTS_WAR_AND_PEACE)
					GET_TEAM(eFromTeam).declareWar(eTargetTeam, false, eFromPlayer);
#else
					GET_TEAM(eFromTeam).declareWar(eTargetTeam);
#endif

					int iLockedTurns = /*15*/ GC.getCOOP_WAR_LOCKED_LENGTH();
					GET_TEAM(eFromTeam).ChangeNumTurnsLockedIntoWar(eTargetTeam, iLockedTurns);
				}
				// **** Peace Treaty **** this should always be the last item processed!!!
				else if(it->m_eItemType == TRADE_ITEM_PEACE_TREATY)
				{
#if defined(MOD_EVENTS_WAR_AND_PEACE)
					GET_TEAM(eFromTeam).makePeace(eToTeam, true, false, eFromPlayer);
#else
					GET_TEAM(eFromTeam).makePeace(eToTeam);
#endif
					GET_TEAM(eFromTeam).setForcePeace(eToTeam, true);
				}
				//////////////////////////////////////////////////////////////////////
				// **** DO NOT PUT ANYTHING AFTER THIS LINE ****
				//////////////////////////////////////////////////////////////////////
			}

			LogDealComplete(&kDeal);
		}
	}

	// Update UI if we were involved in the deal
	PlayerTypes eActivePlayer = GC.getGame().getActivePlayer();
	if(eFromPlayer == eActivePlayer || eToPlayer == eActivePlayer)
	{
		GC.GetEngineUserInterface()->setDirty(GameData_DIRTY_BIT, true);
	}

	// Send out a condensed notification if peace was made with third party minor civs in this deal
	if(veNowAtPeacePairs.size() > 0)
	{
		// Loop through all teams
		for(int iFromTeamIndex = 0; iFromTeamIndex < MAX_CIV_TEAMS; iFromTeamIndex++)
		{
			TeamTypes eFromTeam = (TeamTypes) iFromTeamIndex;
			TeamTypes eToTeam = NO_TEAM;
			bool bFromTeamMadePeace = false;

			Localization::String strTemp = Localization::Lookup("TXT_KEY_MISC_MADE_PEACE_WITH_MINOR_ALLIES");
			Localization::String strSummary = Localization::Lookup("TXT_KEY_MISC_MADE_PEACE_WITH_MINOR_ALLIES_SUMMARY");
			strTemp << GET_TEAM(eFromTeam).getName().GetCString();
			strSummary << GET_TEAM(eFromTeam).getName().GetCString();
			CvString strMessage = strTemp.toUTF8();

			// Did this team make peace with someone in this deal?
			for(int iPairIndex = 0; iPairIndex < veNowAtPeacePairs.size(); iPairIndex++)
			{
				if(veNowAtPeacePairs.GetWeight(iPairIndex) == (int) eFromTeam)
				{
					eToTeam = veNowAtPeacePairs.GetElement(iPairIndex);
					strTemp = Localization::Lookup(GET_TEAM(eToTeam).getName().GetCString());
					strMessage = strMessage + "[NEWLINE]" + strTemp.toUTF8();
					bFromTeamMadePeace = true;
				}
			}

			// Send out notifications if there was a change
			if(bFromTeamMadePeace)
			{
				// Send out the notifications to other players
				for(int iNotifPlayerLoop = 0; iNotifPlayerLoop < MAX_MAJOR_CIVS; iNotifPlayerLoop++)
				{
					PlayerTypes eNotifPlayer = (PlayerTypes) iNotifPlayerLoop;

					if(!GET_PLAYER(eNotifPlayer).isAlive())
						continue;

					if(GET_PLAYER(eNotifPlayer).getTeam() == eFromTeam)
						continue;

					if(GET_TEAM(GET_PLAYER(eNotifPlayer).getTeam()).isHasMet(eFromTeam))  //antonjs: consider: what if eNotifPlayer hasn't met one or more of the minors that eFromTeam made peace with?
					{
						if(GET_PLAYER(eNotifPlayer).GetNotifications())
						{
							GET_PLAYER(eNotifPlayer).GetNotifications()->Add(NOTIFICATION_PEACE, strMessage, strSummary.toUTF8(), -1, -1, GET_TEAM(eFromTeam).getLeaderID(), eToTeam);
						}
					}
				}
			}
		}
	}

	return bFoundIt && bValid;
}
#endif

CvDeal* CvGameDeals::GetTempDeal()
{
	return &m_TempDeal;
}

void CvGameDeals::SetTempDeal(CvDeal* pDeal)
{
	m_TempDeal = *pDeal;
}

/// Update deals for the start of a new turn
void CvGameDeals::DoTurn()
{
	DealList::iterator it;

	if(m_CurrentDeals.size() > 0)
	{
		PlayerTypes eFromPlayer = NO_PLAYER;
		PlayerTypes eToPlayer = NO_PLAYER;

		bool bSomethingChanged = false;
		//int iTemp;
		//TradeableItems eTempItem;

		int iGameTurn = GC.getGame().getGameTurn();

		// Check to see if any of our TradeItems in any of our Deals expire this turn
		for(it = m_CurrentDeals.begin(); it != m_CurrentDeals.end(); ++it)
		{
			TradedItemList::iterator itemIter;
			for(itemIter = it->m_TradedItems.begin(); itemIter != it->m_TradedItems.end(); ++itemIter)
			{
				int iFinalTurn = itemIter->m_iFinalTurn;
				CvAssertMsg(iFinalTurn >= -1, "DEAL: Trade item has a negative final turn.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
				CvAssertMsg(iFinalTurn < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a final turn way beyond the end of the game.  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
				CvAssertMsg(itemIter->m_iDuration < GC.getGame().getEstimateEndTurn() * 2, "DEAL: Trade item has a crazy long duration (probably invalid).  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");
				CvAssertMsg(itemIter->m_eFromPlayer == it->m_eFromPlayer || itemIter->m_eFromPlayer == it->m_eToPlayer, "DEAL: Processing turn for a deal that has an item for a player that's not actually in this deal!  Please send Jon this with your last 5 autosaves and what changelist # you're playing.");

				if(iFinalTurn > -1 && iFinalTurn == iGameTurn)
				{
					//eTempItem = itemIter->m_eItemType;
					//iTemp = iFinalTurn;

					bSomethingChanged = true;

					eFromPlayer = itemIter->m_eFromPlayer;
					eToPlayer = it->GetOtherPlayer(eFromPlayer);

					DoEndTradedItem(&*itemIter, eToPlayer, false);
				}
			}
		}

		// check to see if one of our deals in no longer valid
		for(it = m_CurrentDeals.begin(); it != m_CurrentDeals.end(); ++it)
		{
			TradedItemList::iterator itemIter;
			bool bInvalidDeal = false;
			bool bUnbreakable = false;
			for(itemIter = it->m_TradedItems.begin(); itemIter != it->m_TradedItems.end(); ++itemIter)
			{
				int iFinalTurn = itemIter->m_iFinalTurn;
				if(iFinalTurn > -1 && iFinalTurn != iGameTurn)  // if this was the last turn the deal was ending anyways
				{
					eFromPlayer = itemIter->m_eFromPlayer;
					// check to see if we are negative on resource or gold
					bool bHaveEnoughGold = true;
					bool bHaveEnoughResource = true;
					//if (itemIter->m_eItemType == TRADE_ITEM_GOLD_PER_TURN)
					//{
					//	int iGoldPerTurn = itemIter->m_iData1;
					//	bHaveEnoughGold = GET_PLAYER(eFromPlayer).GetTreasury()->GetGold() > iGoldPerTurn;
					//}
					// Resource
					/*else */
					if(itemIter->m_eItemType == TRADE_ITEM_RESOURCES)
					{
						ResourceTypes eResource = (ResourceTypes) itemIter->m_iData1;
						//int iResourceQuantity = itemIter->m_iData2;
						bHaveEnoughResource = GET_PLAYER(eFromPlayer).getNumResourceTotal(eResource) >= 0;
					}
					else if(itemIter->m_eItemType == TRADE_ITEM_PEACE_TREATY)
					{
						bUnbreakable = true;
						break;
					}

					if(!bHaveEnoughGold || !bHaveEnoughResource)
					{
						bInvalidDeal = true;
					}
				}
			}

			if(!bUnbreakable && bInvalidDeal)
			{
				bSomethingChanged = true;
				it->m_iFinalTurn = iGameTurn;
				it->m_bDealCancelled = true;

				for(itemIter = it->m_TradedItems.begin(); itemIter != it->m_TradedItems.end(); ++itemIter)
				{
					// Cancel individual items
					itemIter->m_iFinalTurn = GC.getGame().getGameTurn();

					eFromPlayer = itemIter->m_eFromPlayer;
					eToPlayer = it->GetOtherPlayer(eFromPlayer);

					DoEndTradedItem(&*itemIter, eToPlayer, true);
				}
			}
		}

		if(bSomethingChanged)
		{
			// Update UI if we were involved in the deal
			PlayerTypes eActivePlayer = GC.getGame().getActivePlayer();
			if(eFromPlayer == eActivePlayer || eToPlayer == eActivePlayer)
			{
				GC.GetEngineUserInterface()->setDirty(GameData_DIRTY_BIT, true);
			}
		}

		DoUpdateCurrentDealsList();
	}
}


PlayerTypes CvGameDeals::HasMadeProposal(PlayerTypes ePlayer)
{
#if defined(MOD_AI_MP_DIPLOMACY)
	if (MOD_AI_MP_DIPLOMACY) {
		for (DealList::const_iterator it = m_ProposedDeals.begin(); it != m_ProposedDeals.end(); ++it)
		{
			if (it->GetFromPlayer() == ePlayer)
				return it->GetToPlayer();
		}
	} else {
#endif
	if(m_ProposedDeals.size() > 0)
	{
		DealList::iterator iter;
		for(iter = m_ProposedDeals.begin(); iter != m_ProposedDeals.end(); ++iter)
			if(iter->m_eFromPlayer == ePlayer)
				return iter->m_eToPlayer;
	}
#if defined(MOD_AI_MP_DIPLOMACY)
	}
#endif

	return NO_PLAYER;
}

bool CvGameDeals::ProposedDealExists(PlayerTypes eFromPlayer, PlayerTypes eToPlayer)
{
	if(m_ProposedDeals.size() > 0)
	{
		DealList::iterator iter;
		for(iter = m_ProposedDeals.begin(); iter != m_ProposedDeals.end(); ++iter)
		{
			if(iter->m_eFromPlayer == eFromPlayer && iter->m_eToPlayer == eToPlayer)
				return true;
		}
	}

	return false;
}

#if defined(MOD_AI_MP_DIPLOMACY)
CvDeal* CvGameDeals::GetProposedDeal(PlayerTypes eFromPlayer, PlayerTypes eToPlayer, bool latest)
#else
CvDeal* CvGameDeals::GetProposedDeal(PlayerTypes eFromPlayer, PlayerTypes eToPlayer)
#endif
{
#if defined(MOD_AI_MP_DIPLOMACY)
	if (MOD_AI_MP_DIPLOMACY) {
		int start = latest ? static_cast<int>(m_ProposedDeals.size()) - 1 : 0;
		int end = latest ? -1 : static_cast<int>(m_ProposedDeals.size());
		int inc = latest ? -1 : 1;
		for (int i = start; i != end; i += inc) {
			CvDeal* pDeal = &m_ProposedDeals[i];
			if (pDeal->GetFromPlayer() == eFromPlayer && pDeal->GetToPlayer() == eToPlayer)
				return pDeal;
		}
	} else {
#endif
	if(m_ProposedDeals.size() > 0)
	{
		DealList::iterator iter;
		for(iter = m_ProposedDeals.begin(); iter != m_ProposedDeals.end(); ++iter)
			if(iter->m_eFromPlayer == eFromPlayer && iter->m_eToPlayer == eToPlayer)
				return &(*iter);
	}
#if defined(MOD_AI_MP_DIPLOMACY)
	}
#endif

	return NULL;
}


/// If a deal has actually ended, move it from the current list to the historic list
void CvGameDeals::DoUpdateCurrentDealsList()
{
	DealList::iterator it;

	DealList tempDeals;

	// Copy the deals into a temporary container
	for(it = m_CurrentDeals.begin(); it != m_CurrentDeals.end(); ++it)
	{
		tempDeals.push_back(*it);
	}

	// Copy them to either current or historical deals based on whether or not they
	// are still active
	m_CurrentDeals.clear();
	for(it = tempDeals.begin(); it != tempDeals.end(); ++it)
	{
		if(it->m_iFinalTurn <= GC.getGame().getGameTurn())
		{
			m_HistoricalDeals.push_back(*it);
		}
		else
		{
			m_CurrentDeals.push_back(*it);
		}
	}
}

/// Deals between these two teams were interrupted (war or something)
void CvGameDeals::DoCancelDealsBetweenTeams(TeamTypes eTeam1, TeamTypes eTeam2)
{
	if(m_CurrentDeals.size() > 0)
	{
		PlayerTypes eFromPlayer, eToPlayer;
		int iPlayerLoop1, iPlayerLoop2;

		// Loop through first set of players
		for(iPlayerLoop1 = 0; iPlayerLoop1 < MAX_MAJOR_CIVS; iPlayerLoop1++)
		{
			eFromPlayer = (PlayerTypes) iPlayerLoop1;

			if(!GET_PLAYER(eFromPlayer).isEverAlive())
			{
				continue;
			}
			if(GET_PLAYER(eFromPlayer).getTeam() != eTeam1)
			{
				continue;
			}

			// Loop through second set of players
			for(iPlayerLoop2 = 0; iPlayerLoop2 < MAX_MAJOR_CIVS; iPlayerLoop2++)
			{
				eToPlayer = (PlayerTypes) iPlayerLoop2;

				if(!GET_PLAYER(eToPlayer).isEverAlive())
				{
					continue;
				}
				if(GET_PLAYER(eToPlayer).getTeam() != eTeam2)
				{
					continue;
				}

				// Called from a war declaration, so eFromPlayer (on the declaring team) is the aggressor
				DoCancelDealsBetweenPlayers(eFromPlayer, eToPlayer, eFromPlayer);
			}
		}
	}
}

/// Deals between these two Players were interrupted (death)
void CvGameDeals::DoCancelDealsBetweenPlayers(PlayerTypes eFromPlayer, PlayerTypes eToPlayer, PlayerTypes eWarAggressor)
{
	DealList::iterator it;
	DealList tempDeals;

	if(m_CurrentDeals.size() > 0)
	{
		bool bSomethingChanged = false;
		int iGoldToCompensate = 0;
		int iDealDuration = GC.getGame().GetDealDuration();
		const PlayerTypes eAttackPlayer = eFromPlayer;
		const PlayerTypes eDefensePlayer = eToPlayer;

		// Copy the deals into a temporary container
		for(it = m_CurrentDeals.begin(); it != m_CurrentDeals.end(); ++it)
		{
			tempDeals.push_back(*it);
		}

		m_CurrentDeals.clear();
		for(it = tempDeals.begin(); it != tempDeals.end(); ++it)
		{
			// Players on this deal match?
			if(it->m_eFromPlayer == eFromPlayer && it->m_eToPlayer == eToPlayer ||
			        it->m_eFromPlayer == eToPlayer && it->m_eToPlayer == eFromPlayer)
			{
				// Change final turn
				it->m_iFinalTurn = GC.getGame().getGameTurn();
				int iDurationTurn = it->m_iFinalTurn - it->m_iStartTurn;

				// Cancel individual items
				TradedItemList::iterator itemIter;
				for(itemIter = it->m_TradedItems.begin(); itemIter != it->m_TradedItems.end(); ++itemIter)
				{
					bSomethingChanged = true;

					itemIter->m_iFinalTurn = GC.getGame().getGameTurn();

					eFromPlayer = itemIter->m_eFromPlayer;
					eToPlayer = it->GetOtherPlayer(eFromPlayer);

					DoEndTradedItem(&*itemIter, eToPlayer, true, eWarAggressor);

					if(itemIter->m_eItemType == TRADE_ITEM_GOLD && eFromPlayer == eDefensePlayer)
					{
						iGoldToCompensate += itemIter->m_iData1 * (iDealDuration - iDurationTurn) / iDealDuration;
					}
				}
				m_HistoricalDeals.push_back(*it);
			}
			else
			{
				m_CurrentDeals.push_back(*it);
			}
		}

		if(bSomethingChanged)
		{
			// Update UI if we were involved in the deal
			PlayerTypes eActivePlayer = GC.getGame().getActivePlayer();
			if(eFromPlayer == eActivePlayer || eToPlayer == eActivePlayer)
			{
				GC.GetEngineUserInterface()->setDirty(GameData_DIRTY_BIT, true);
			}

			if(MOD_SP_SMART_AI_DEAL && iGoldToCompensate > iDealDuration * iDealDuration)
			{
				CvPlayerAI& pAttackPlayer = GET_PLAYER(eAttackPlayer);
				if(!pAttackPlayer.isHuman()) return;
				CvPlayerAI& pDefensePlayer = GET_PLAYER(eDefensePlayer);
				
				int iAttackGold = pAttackPlayer.GetTreasury()->GetGold();
				int iAttackGoldShort = iGoldToCompensate - iAttackGold;
				if(iAttackGoldShort > 0)
				{
					pAttackPlayer.ChangeDishonestyCounter(iAttackGoldShort / iDealDuration);
				}
				pAttackPlayer.GetTreasury()->ChangeGold(-iGoldToCompensate);
				pDefensePlayer.GetTreasury()->ChangeGold(iGoldToCompensate);
				if (eAttackPlayer == eActivePlayer)
				{
					CvNotifications *pNotifications = pAttackPlayer.GetNotifications();
					if (pNotifications)
					{
						Localization::String strMessage = Localization::Lookup("TXT_KEY_NOTIFICATION_CLOSE_TRANSACTION_EARLY");
						strMessage << pDefensePlayer.getName();
						strMessage << iGoldToCompensate;
						Localization::String strSummary = Localization::Lookup("TXT_KEY_NOTIFICATION_CLOSE_TRANSACTION_EARLY_SHORT");
						pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_GPT, strMessage.toUTF8(), strSummary.toUTF8(), -1, -1, -1);
					}
				}
				if(eDefensePlayer == eActivePlayer)
				{
					CvNotifications *pNotifications = pDefensePlayer.GetNotifications();
					if (pNotifications)
					{
						Localization::String strMessage = Localization::Lookup("TXT_KEY_NOTIFICATION_CLOSE_TRANSACTION_EARLY_2");
						strMessage << pAttackPlayer.getName();
						strMessage << iGoldToCompensate;
						Localization::String strSummary = Localization::Lookup("TXT_KEY_NOTIFICATION_CLOSE_TRANSACTION_EARLY_SHORT");
						pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_GPT, strMessage.toUTF8(), strSummary.toUTF8(), -1, -1, -1);
					}
				}

				// Diplomacy Bargain dishonesty punishment: if the human cheated on a deal that was struck while their
				// diplomat had a successful bargaining buff on us, demote that diplomat to a level-1 recruit.
				CvPlayerEspionage* pAttackEspionage = pAttackPlayer.GetEspionage();
				if(pAttackEspionage && pAttackEspionage->HasDiplomacyBargainOnDeal(eDefensePlayer)
				        && pAttackEspionage->DemoteDiplomatToRecruit(eDefensePlayer))
				{
					CvNotifications *pDemoteNotifications = pAttackPlayer.GetNotifications();
					if(pDemoteNotifications)
					{
						Localization::String strDemote = Localization::Lookup("TXT_KEY_DIPLO_BARGAIN_DEMOTED");
						strDemote << pDefensePlayer.getName();
						Localization::String strDemoteSum = Localization::Lookup("TXT_KEY_DIPLO_BARGAIN_DEMOTED_SHORT");
						pDemoteNotifications->Add(NOTIFICATION_DEAL_EXPIRED_GPT, strDemote.toUTF8(), strDemoteSum.toUTF8(), -1, -1, -1);
					}
				}
			}
		}
	}
}

/// End EVERYONE's deals with eCancelPlayer (typically upon death)
void CvGameDeals::DoCancelAllDealsWithPlayer(PlayerTypes eCancelPlayer)
{
	CvTeam* pCancelTeam = &GET_TEAM(GET_PLAYER(eCancelPlayer).getTeam());

	// Loop through first set of players
	TeamTypes eTeam;
	PlayerTypes ePlayer;
	for(int iPlayerLoop = 0; iPlayerLoop < MAX_MAJOR_CIVS; iPlayerLoop++)
	{
		ePlayer = (PlayerTypes) iPlayerLoop;

		if(!GET_PLAYER(ePlayer).isEverAlive())
		{
			continue;
		}

		if(ePlayer == eCancelPlayer)
		{
			continue;
		}

		eTeam = GET_PLAYER(ePlayer).getTeam();

		if(pCancelTeam->isHasMet(eTeam))
		{
			DoCancelDealsBetweenPlayers(eCancelPlayer, ePlayer);
		}
	}
}

#if defined(MOD_AI_MP_DIPLOMACY)
// JdH => added eTargetPlayers parameter to be able to control proposed deal removal
void CvGameDeals::DoCancelAllProposedDealsWithPlayer(PlayerTypes eCancelPlayer, DiplomacyPlayerType eTargetPlayers)
#else
void CvGameDeals::DoCancelAllProposedDealsWithPlayer(PlayerTypes eCancelPlayer)
#endif
{//Cancel all proposed deals involving eCancelPlayer.
	PlayerTypes eLoopPlayer;
	for(int iPlayerLoop = 0; iPlayerLoop < MAX_MAJOR_CIVS; iPlayerLoop++)
	{
		eLoopPlayer = (PlayerTypes) iPlayerLoop;
#if defined(MOD_AI_MP_DIPLOMACY)
		if (MOD_AI_MP_DIPLOMACY) {
			CvPlayer& kLoopPlayer = GET_PLAYER(eLoopPlayer);
			if (   (eTargetPlayers == DIPLO_AI_PLAYERS && !kLoopPlayer.isHuman())
				|| (eTargetPlayers == DIPLO_ALL_PLAYERS)
				|| (eLoopPlayer == static_cast<PlayerTypes>(eTargetPlayers)))
			{
				CvDeal kDeal;
				while (RemoveProposedDeal(eCancelPlayer, eLoopPlayer, &kDeal, true))
				{//deal from eCancelPlayer
					FinalizeDeal(kDeal, false);
				}
				while (RemoveProposedDeal(eLoopPlayer, eCancelPlayer, &kDeal, true))
				{//deal to eCancelPlayer
					FinalizeDeal(kDeal, false);
				}
			}
		} else {
#endif
		if(GetProposedDeal(eCancelPlayer, eLoopPlayer))
		{//deal from eCancelPlayer
			FinalizeDeal(eCancelPlayer, eLoopPlayer, false);
		}
		if(GetProposedDeal(eLoopPlayer, eCancelPlayer))
		{//deal to eCancelPlayer
			FinalizeDeal(eLoopPlayer, eCancelPlayer, false);
		}
#if defined(MOD_AI_MP_DIPLOMACY)
		}
#endif
	}
}

/// End a TradedItem (if it's an ongoing item)
void CvGameDeals::DoEndTradedItem(CvTradedItem* pItem, PlayerTypes eToPlayer, bool bCancelled, PlayerTypes eWarAggressor)
{
	CvString strBuffer;
	CvString strSummary;

	PlayerTypes eFromPlayer = pItem->m_eFromPlayer;

	CvPlayerAI& fromPlayer = GET_PLAYER(eFromPlayer);
	CvPlayerAI& toPlayer = GET_PLAYER(eToPlayer);

	// Ending an item changes what both sides can still offer
	fromPlayer.GetDealAI()->ClearCachedDealItemValues();
	toPlayer.GetDealAI()->ClearCachedDealItemValues();

	TeamTypes eFromTeam = fromPlayer.getTeam();
	TeamTypes eToTeam = toPlayer.getTeam();

	CvNotifications* pNotifications = NULL;

	pItem->m_bToRenewed = false; // if this item is properly ended, then don't have it marked with "to renew"

	if(pItem->m_bFromRenewed)
	{
		return;
	}

	// Gold Per Turn
	if(pItem->m_eItemType == TRADE_ITEM_GOLD_PER_TURN)
	{
		int iGoldPerTurn = pItem->m_iData1;
		fromPlayer.GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iGoldPerTurn);
		toPlayer.GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iGoldPerTurn);
#if defined(MOD_GLOBAL_SUZERAIN)
		// Reverse the tariff collected when this GPT deal was made.
		{
			PlayerTypes eTariffOverlord = NO_PLAYER;
			PlayerTypes eTariffPayer = NO_PLAYER;

			if (GET_PLAYER(eFromPlayer).HasAnyVassal() && !GET_PLAYER(eToPlayer).IsVassalOf(eFromPlayer))
			{
				eTariffOverlord = eFromPlayer;
				eTariffPayer = eToPlayer;
			}
			else if (GET_PLAYER(eToPlayer).HasAnyVassal() && !GET_PLAYER(eFromPlayer).IsVassalOf(eToPlayer))
			{
				eTariffOverlord = eToPlayer;
				eTariffPayer = eFromPlayer;
			}

			if (eTariffOverlord != NO_PLAYER)
			{
				int iTariffPercent = GET_PLAYER(eTariffOverlord).GetTariffPercentFor(eTariffPayer);
				if (iTariffPercent > 0)
				{
					int iTariff = iGoldPerTurn * iTariffPercent / 100;
					if (iTariff > 0)
					{
						GET_PLAYER(eTariffPayer).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iTariff);
						GET_PLAYER(eTariffOverlord).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iTariff);
						GET_PLAYER(eTariffOverlord).RecordVassalDealGPTEnd(eTariffPayer, iTariff);
					}
				}
			}
		}
#endif

		pNotifications = GET_PLAYER(eFromPlayer).GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_GPT_FROM_US", toPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_GPT_FROM_US", toPlayer.getNameKey());
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_GPT, strBuffer, strSummary, -1, -1, -1);
		}

		pNotifications = toPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_GPT_TO_US", fromPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_GPT_TO_US", fromPlayer.getNameKey());
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_GPT, strBuffer, strSummary, -1, -1, -1);
		}
	}
	// Resource
	else if(pItem->m_eItemType == TRADE_ITEM_RESOURCES)
	{
		ResourceTypes eResource = (ResourceTypes) pItem->m_iData1;
		int iResourceQuantity = pItem->m_iData2;

		fromPlayer.changeResourceExport(eResource, -iResourceQuantity);
		toPlayer.changeResourceImport(eResource, -iResourceQuantity);

		CvResourceInfo* pkResourceInfo = GC.getResourceInfo(eResource);
		const char* szResourceDescription = (pkResourceInfo)? pkResourceInfo->GetDescriptionKey() : "";

		pNotifications = fromPlayer.GetNotifications();
		if(pNotifications)
		{

			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_RESOURCE_FROM_US", toPlayer.getNameKey(), szResourceDescription);
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_RESOURCE_FROM_US", toPlayer.getNameKey(), szResourceDescription);
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_RESOURCE, strBuffer, strSummary, -1, -1, -1);
		}

		pNotifications = toPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_RESOURCE_TO_US", fromPlayer.getNameKey(), szResourceDescription);
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_RESOURCE_TO_US", fromPlayer.getNameKey(), szResourceDescription);
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_RESOURCE, strBuffer, strSummary, -1, -1, -1);
		}
	}
	// Open Borders
	else if(pItem->m_eItemType == TRADE_ITEM_OPEN_BORDERS)
	{
		fromPlayer.SetAllowsOpenBordersToPlayer(toPlayer.GetID(), false);

		pNotifications = fromPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_OPEN_BORDERS_FROM_US", toPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_OPEN_BORDERS_FROM_US", toPlayer.getNameKey());
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_OPEN_BORDERS, strBuffer, strSummary, -1, -1, -1);
		}

		pNotifications = toPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_OPEN_BORDERS_TO_US", fromPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_OPEN_BORDERS_TO_US", fromPlayer.getNameKey());
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_OPEN_BORDERS, strBuffer, strSummary, -1, -1, -1);
		}
	}
	// Defensive Pact
	else if(pItem->m_eItemType == TRADE_ITEM_DEFENSIVE_PACT)
	{
		GET_TEAM(eFromTeam).SetHasDefensivePact(eToTeam, false);

		pNotifications = fromPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_DEFENSIVE_PACT_FROM_US", toPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_DEFENSIVE_PACT_FROM_US", toPlayer.getNameKey());
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_DEFENSIVE_PACT, strBuffer, strSummary, -1, -1, -1);
		}

		pNotifications = toPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_DEFENSIVE_PACT_TO_US", fromPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_DEFENSIVE_PACT_TO_US", fromPlayer.getNameKey());
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_DEFENSIVE_PACT, strBuffer, strSummary, -1, -1, -1);
		}
	}
	// Non-Aggression Pact
	else if(pItem->m_eItemType == TRADE_ITEM_NON_AGGRESSION_PACT)
	{
		// The pact has no per-turn effect; expiring it only needs to be announced. Reuse the
		// defensive pact notification type so both sides share the same icon and click action.
		// Announce it even when the deal was cancelled, matching the defensive pact branch.
		pNotifications = fromPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_NON_AGGRESSION_PACT_FROM_US", toPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_NON_AGGRESSION_PACT_FROM_US", toPlayer.getNameKey());
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_DEFENSIVE_PACT, strBuffer, strSummary, -1, -1, -1);
		}

		pNotifications = toPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_NON_AGGRESSION_PACT_TO_US", fromPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_NON_AGGRESSION_PACT_TO_US", fromPlayer.getNameKey());
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_DEFENSIVE_PACT, strBuffer, strSummary, -1, -1, -1);
		}
	}
	// Research Agreement
	else if(pItem->m_eItemType == TRADE_ITEM_RESEARCH_AGREEMENT)
	{
		GET_TEAM(eFromTeam).SetHasResearchAgreement(eToTeam, false);

		if(!GET_TEAM(eFromTeam).isAtWar(eToTeam) && !bCancelled)
		{
			// Beaker boost = ((sum of both players' beakers over term of RA) / 2) / 3) * (median tech percentage rate)
			CvTeam& kTeam = GET_TEAM(toPlayer.getTeam());
			int iToPlayerBeakers = toPlayer.GetResearchAgreementCounter(eFromPlayer);
			int iFromPlayerBeakers = fromPlayer.GetResearchAgreementCounter(eToPlayer);
#if defined(MOD_GLOBAL_SUZERAIN)
			bool bToPlayerCountsVassals = toPlayer.GetPlayerTraits()->IsResearchAgreementCountVassalScience() && toPlayer.HasAnyVassal();
			int iBeakersBonus = (bToPlayerCountsVassals ? iToPlayerBeakers : min(iToPlayerBeakers, iFromPlayerBeakers)) / GC.getRESEARCH_AGREEMENT_BOOST_DIVISOR();
#else
			int iBeakersBonus = min(iToPlayerBeakers, iFromPlayerBeakers) / GC.getRESEARCH_AGREEMENT_BOOST_DIVISOR(); //one (third) of minimum contribution
#endif
			iBeakersBonus = (iBeakersBonus * toPlayer.GetMedianTechPercentage()) / 100;

			TechTypes eCurrentTech = toPlayer.GetPlayerTechs()->GetCurrentResearch();
			if(eCurrentTech == NO_TECH)
			{
				toPlayer.changeOverflowResearch(iBeakersBonus);
			}
			else
			{
				kTeam.GetTeamTechs()->ChangeResearchProgress(eCurrentTech, iBeakersBonus, eToPlayer);
			}

			pNotifications = toPlayer.GetNotifications();
			if(pNotifications)
			{
				strBuffer = GetLocalizedText("TXT_KEY_NTFN_RA_FREE_TECH", fromPlayer.getNameKey());
				strSummary = GetLocalizedText("TXT_KEY_NTFN_RA_FREE_TECH_S", fromPlayer.getNameKey());
				pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_RESEARCH_AGREEMENT, strBuffer, strSummary, -1, -1, -1);
			}
		}
		else
		{
#if defined(MOD_SP_UNIQUE_CITYSTATE)
			// Mogadishu: if the agreement was broken by the OTHER side declaring war (and this player is
			// not on the aggressor's team), grant a multiple of the normal completion bonus
			if(eWarAggressor != NO_PLAYER && toPlayer.getTeam() != GET_PLAYER(eWarAggressor).getTeam())
			{
				CvPlayerCityStateUA* pCSUA = toPlayer.GetPlayerCityStateUA();
				int iPercent = pCSUA ? pCSUA->GetResearchAgreementBreakBonusPercent() : 0;
				if(iPercent > 0)
				{
					CvTeam& kTeam = GET_TEAM(toPlayer.getTeam());
					int iToPlayerBeakers = toPlayer.GetResearchAgreementCounter(eFromPlayer);
					int iFromPlayerBeakers = fromPlayer.GetResearchAgreementCounter(eToPlayer);
#if defined(MOD_GLOBAL_SUZERAIN)
					bool bToPlayerCountsVassals = toPlayer.GetPlayerTraits()->IsResearchAgreementCountVassalScience() && toPlayer.HasAnyVassal();
					int iBeakersBonus = (bToPlayerCountsVassals ? iToPlayerBeakers : min(iToPlayerBeakers, iFromPlayerBeakers)) / GC.getRESEARCH_AGREEMENT_BOOST_DIVISOR();
#else
					int iBeakersBonus = min(iToPlayerBeakers, iFromPlayerBeakers) / GC.getRESEARCH_AGREEMENT_BOOST_DIVISOR();
#endif
					iBeakersBonus = (iBeakersBonus * toPlayer.GetMedianTechPercentage()) / 100;
					iBeakersBonus = (iBeakersBonus * iPercent) / 100;

					TechTypes eCurrentTech = toPlayer.GetPlayerTechs()->GetCurrentResearch();
					if(eCurrentTech == NO_TECH)
					{
						toPlayer.changeOverflowResearch(iBeakersBonus);
					}
					else
					{
						kTeam.GetTeamTechs()->ChangeResearchProgress(eCurrentTech, iBeakersBonus, eToPlayer);
					}
				}
			}
#endif
			pNotifications = toPlayer.GetNotifications();
			if(pNotifications)
			{
				if(GET_TEAM(eFromTeam).isAtWar(eToTeam))
				{
					strBuffer = GetLocalizedText("TXT_KEY_NTFN_RA_FREE_TECH_WAR_CANCEL", fromPlayer.getNameKey());
					strSummary = GetLocalizedText("TXT_KEY_NTFN_RA_FREE_TECH_WAR_CANCEL_S");
				}
				else
				{
					strBuffer = GetLocalizedText("TXT_KEY_NTFN_RA_FREE_TECH_CANCEL", fromPlayer.getNameKey());
					strSummary = GetLocalizedText("TXT_KEY_NTFN_RA_FREE_TECH_CANCEL_S");
				}

				pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_RESEARCH_AGREEMENT, strBuffer, strSummary, -1, -1, -1);
			}
		}
	}
	// Trade Agreement
	else if(pItem->m_eItemType == TRADE_ITEM_TRADE_AGREEMENT)
	{
		GET_TEAM(eFromTeam).SetHasTradeAgreement(eToTeam, false);

		pNotifications = fromPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_TRADE_AGREEMENT_FROM_US", toPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_TRADE_AGREEMENT_FROM_US", toPlayer.getNameKey());
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_TRADE_AGREEMENT, strBuffer, strSummary, -1, -1, -1);
		}

		pNotifications = toPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_TRADE_AGREEMENT_TO_US", fromPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_TRADE_AGREEMENT_TO_US", fromPlayer.getNameKey());
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_TRADE_AGREEMENT, strBuffer, strSummary, -1, -1, -1);
		}
	}
	// Peace Treaty
	else if(pItem->m_eItemType == TRADE_ITEM_PEACE_TREATY)
	{
		GET_TEAM(eFromTeam).setForcePeace(eToTeam, false);

		pNotifications = toPlayer.GetNotifications();
		if(pNotifications)
		{
			strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_PEACE", fromPlayer.getNameKey());
			strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_PEACE");
			pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_TRADE_AGREEMENT, strBuffer, strSummary, -1, -1, -1);
		}
	}
	// Third Party Peace Treaty
	else if(pItem->m_eItemType == TRADE_ITEM_THIRD_PARTY_PEACE)
	{
		TeamTypes eTargetTeam = (TeamTypes) pItem->m_iData1;
		GET_TEAM(eFromTeam).setForcePeace(eTargetTeam, false);
		GET_TEAM(eTargetTeam).setForcePeace(eFromTeam, false);

		CvPlayer* targetPlayer = &GET_PLAYER(GET_TEAM(eTargetTeam).getLeaderID());

		if (targetPlayer->isAlive())
		{
			// Notification for FROM player
			pNotifications = fromPlayer.GetNotifications();
			if(pNotifications)
			{
				strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_PEACE", targetPlayer->getNameKey());
				strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_PEACE");
				pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_TRADE_AGREEMENT, strBuffer, strSummary, -1, -1, -1);
			}

			// Notification for TARGET player
			pNotifications = targetPlayer->GetNotifications();
			if(pNotifications)
			{
				strBuffer = GetLocalizedText("TXT_KEY_NOTIFICATION_DEAL_EXPIRED_PEACE", fromPlayer.getNameKey());
				strSummary = GetLocalizedText("TXT_KEY_NOTIFICATION_SUMMARY_DEAL_EXPIRED_PEACE");
				pNotifications->Add(NOTIFICATION_DEAL_EXPIRED_TRADE_AGREEMENT, strBuffer, strSummary, -1, -1, -1);
			}
		}
	}
	// Vote Commitment
	else if(pItem->m_eItemType == TRADE_ITEM_VOTE_COMMITMENT)
	{
		fromPlayer.GetLeagueAI()->CancelVoteCommitmentsToPlayer(eToPlayer);
		toPlayer.GetLeagueAI()->CancelVoteCommitmentsToPlayer(eFromPlayer);
	}
}

/// Non-Aggression Pact length in turns
int CvGameDeals::GetNonAggressionPactLength()
{
	return 10;
}

/// Turns that must pass before the same two teams may sign a new Non-Aggression Pact
int CvGameDeals::GetNonAggressionPactCooldown()
{
	return 15;
}

/// Is this deal between the two teams (in either player order)?
static bool IsDealBetweenTeams(const CvDeal& kDeal, TeamTypes eTeam1, TeamTypes eTeam2)
{
	if(kDeal.m_eFromPlayer == NO_PLAYER || kDeal.m_eToPlayer == NO_PLAYER)
		return false;

	TeamTypes eFromTeam = GET_PLAYER(kDeal.m_eFromPlayer).getTeam();
	TeamTypes eToTeam = GET_PLAYER(kDeal.m_eToPlayer).getTeam();

	return (eFromTeam == eTeam1 && eToTeam == eTeam2) || (eFromTeam == eTeam2 && eToTeam == eTeam1);
}

/// How many turns the pact between these two teams still has to run (0 if there is none)
int CvGameDeals::GetNonAggressionPactTurnsLeft(TeamTypes eTeam1, TeamTypes eTeam2) const
{
	if(eTeam1 == NO_TEAM || eTeam2 == NO_TEAM || eTeam1 == eTeam2)
		return 0;

	const int iGameTurn = GC.getGame().getGameTurn();
	int iTurnsLeft = 0;

	for(DealList::const_iterator it = m_CurrentDeals.begin(); it != m_CurrentDeals.end(); ++it)
	{
		if(!IsDealBetweenTeams(*it, eTeam1, eTeam2))
			continue;

		for(TradedItemList::const_iterator itemIter = it->m_TradedItems.begin(); itemIter != it->m_TradedItems.end(); ++itemIter)
		{
			if(itemIter->m_eItemType != TRADE_ITEM_NON_AGGRESSION_PACT)
				continue;

			int iTurns = (int)itemIter->m_iFinalTurn - iGameTurn;
			if(iTurns > iTurnsLeft)
				iTurnsLeft = iTurns;
		}
	}

	return iTurnsLeft;
}

/// Turns before these two teams may sign another pact (0 when they are free to sign)
int CvGameDeals::GetNonAggressionPactCooldownTurns(TeamTypes eTeam1, TeamTypes eTeam2) const
{
	if(eTeam1 == NO_TEAM || eTeam2 == NO_TEAM || eTeam1 == eTeam2)
		return 0;

	int iLastSignTurn = -1;

	// Look through current deals
	for(DealList::const_iterator it = m_CurrentDeals.begin(); it != m_CurrentDeals.end(); ++it)
	{
		if(!IsDealBetweenTeams(*it, eTeam1, eTeam2))
			continue;

		for(TradedItemList::const_iterator itemIter = it->m_TradedItems.begin(); itemIter != it->m_TradedItems.end(); ++itemIter)
		{
			if(itemIter->m_eItemType == TRADE_ITEM_NON_AGGRESSION_PACT && (int)it->m_iStartTurn > iLastSignTurn)
				iLastSignTurn = (int)it->m_iStartTurn;
		}
	}

	// Look through historical deals as well (a pact that expired or was cancelled)
	for(DealList::const_iterator it = m_HistoricalDeals.begin(); it != m_HistoricalDeals.end(); ++it)
	{
		if(!IsDealBetweenTeams(*it, eTeam1, eTeam2))
			continue;

		for(TradedItemList::const_iterator itemIter = it->m_TradedItems.begin(); itemIter != it->m_TradedItems.end(); ++itemIter)
		{
			if(itemIter->m_eItemType == TRADE_ITEM_NON_AGGRESSION_PACT && (int)it->m_iStartTurn > iLastSignTurn)
				iLastSignTurn = (int)it->m_iStartTurn;
		}
	}

	if(iLastSignTurn < 0)
		return 0;

	int iRemaining = GetNonAggressionPactCooldown() - (GC.getGame().getGameTurn() - iLastSignTurn);
	return max(0, iRemaining);
}

/// Is a Non-Aggression Pact in force between the two teams right now?
bool CvGameDeals::IsNonAggressionPactActive(TeamTypes eTeam1, TeamTypes eTeam2) const
{
	return GetNonAggressionPactTurnsLeft(eTeam1, eTeam2) > 0;
}

/// Some trade items require Gold to be spent by both players
int CvGameDeals::GetTradeItemGoldCost(TradeableItems eItem, PlayerTypes ePlayer1, PlayerTypes ePlayer2) const
{
	int iGoldCost = 0;

	switch(eItem)
	{
	case TRADE_ITEM_RESEARCH_AGREEMENT:
	{
		iGoldCost = GC.getGame().GetResearchAgreementCost(ePlayer1, ePlayer2);
		break;
	}
	case TRADE_ITEM_TRADE_AGREEMENT:
		iGoldCost = 0;
		break;
	}

	return iGoldCost;
}

/// Mark elements in the deal as renewed depending on if they are in both deals
void CvGameDeals::PrepareRenewDeal(CvDeal* pOldDeal, const CvDeal* pNewDeal)
{
	// Cancel individual items
	// HACK HACK HACK
	// bad slewis! bad! bad!!
	CvDeal* pNonConstNewDeal = (CvDeal*)pNewDeal;
	// end HACK HACK HACK

	CvAssertMsg(pOldDeal->m_eFromPlayer == pNewDeal->m_eFromPlayer, "Deal is not to the same from players");
	CvAssertMsg(pOldDeal->m_eToPlayer == pNewDeal->m_eToPlayer, "Deal is not to the same to players");

	CvPlayerAI& fromPlayer = GET_PLAYER(pOldDeal->m_eFromPlayer);
	CvPlayerAI& toPlayer = GET_PLAYER(pOldDeal->m_eToPlayer);

	TradedItemList::iterator oldDealItemIter;
	for(oldDealItemIter = pOldDeal->m_TradedItems.begin(); oldDealItemIter != pOldDeal->m_TradedItems.end(); ++oldDealItemIter)
	{
		// if this is not a renewable item, ignore
		if(CvDeal::GetItemTradeableState(oldDealItemIter->m_eItemType) != CvDeal::DEAL_RENEWABLE)
		{
			continue;
		}

		TradedItemList::iterator newDealItemIter;
		for(newDealItemIter = pNonConstNewDeal->m_TradedItems.begin(); newDealItemIter != pNonConstNewDeal->m_TradedItems.end(); ++newDealItemIter)
		{
			// if this is not a renewable item, ignore
			if(CvDeal::GetItemTradeableState(newDealItemIter->m_eItemType) != CvDeal::DEAL_RENEWABLE)
			{
				continue;
			}

			// if the from player doesn't match, ignore
			if(oldDealItemIter->m_eFromPlayer != newDealItemIter->m_eFromPlayer)
			{
				continue;
			}

			// if the item types don't match, ignore
			if(oldDealItemIter->m_eItemType != newDealItemIter->m_eItemType)
			{
				continue;
			}

			TradeableItems eItemType = oldDealItemIter->m_eItemType;

			if(eItemType == TRADE_ITEM_RESOURCES)
			{
				// resource type
				if(oldDealItemIter->m_iData1 != newDealItemIter->m_iData1)
				{
					continue;
				}

				ResourceTypes eResource = (ResourceTypes)oldDealItemIter->m_iData1;

				// quantity
				if(oldDealItemIter->m_iData2 != newDealItemIter->m_iData2)
				{
					int iResourceDelta = newDealItemIter->m_iData2 - oldDealItemIter->m_iData2;
					if(oldDealItemIter->m_eFromPlayer == pOldDeal->m_eFromPlayer)
					{
						fromPlayer.changeResourceExport(eResource, iResourceDelta);
						toPlayer.changeResourceImport(eResource, iResourceDelta);
					}
					else
					{
						toPlayer.changeResourceExport(eResource, iResourceDelta);
						fromPlayer.changeResourceImport(eResource, iResourceDelta);
					}
				}
			}

			if(oldDealItemIter->m_eItemType == TRADE_ITEM_GOLD_PER_TURN)
			{
				int iOldGPTAmount = oldDealItemIter->m_iData1;
				int iNewGPTAmount = newDealItemIter->m_iData1;

				// has the amount of gold amount changed?
				if(iOldGPTAmount != iNewGPTAmount)
				{
					int iGoldPerTurnDelta = iNewGPTAmount - iOldGPTAmount;
					if(oldDealItemIter->m_eFromPlayer == pOldDeal->m_eFromPlayer)
					{
						fromPlayer.GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iGoldPerTurnDelta);
						toPlayer.GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iGoldPerTurnDelta);
#if defined(MOD_GLOBAL_SUZERAIN)
						// Adjust tariff by the GPT delta (toPlayer is the recipient here).
						{
							PlayerTypes eOverlord = NO_PLAYER;
							PlayerTypes ePayer = NO_PLAYER;
							PlayerTypes eFrom = fromPlayer.GetID();
							PlayerTypes eTo = toPlayer.GetID();

							if (GET_PLAYER(eFrom).HasAnyVassal() && !GET_PLAYER(eTo).IsVassalOf(eFrom))
							{
								eOverlord = eFrom;
								ePayer = eTo;
							}
							else if (GET_PLAYER(eTo).HasAnyVassal() && !GET_PLAYER(eFrom).IsVassalOf(eTo))
							{
								eOverlord = eTo;
								ePayer = eFrom;
							}

							if (eOverlord != NO_PLAYER)
							{
								int iPercent = GET_PLAYER(eOverlord).GetTariffPercentFor(ePayer);
								if (iPercent > 0)
								{
									int iTariff = iGoldPerTurnDelta * iPercent / 100;
									if (iTariff > 0)
									{
										GET_PLAYER(ePayer).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iTariff);
										GET_PLAYER(eOverlord).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iTariff);
										GET_PLAYER(eOverlord).RecordVassalDealGPT(ePayer, ePayer == eTo ? eFrom : eTo, iTariff);
									}
									else if (iTariff < 0)
									{
										GET_PLAYER(ePayer).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iTariff);
										GET_PLAYER(eOverlord).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iTariff);
										GET_PLAYER(eOverlord).RecordVassalDealGPTEnd(ePayer, -iTariff);
									}
								}
							}
						}
#endif
					}
					else
					{
						toPlayer.GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iGoldPerTurnDelta);
						fromPlayer.GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iGoldPerTurnDelta);
#if defined(MOD_GLOBAL_SUZERAIN)
						// Adjust tariff by the GPT delta (fromPlayer is the recipient here).
						{
							PlayerTypes eOverlord = NO_PLAYER;
							PlayerTypes ePayer = NO_PLAYER;
							PlayerTypes eFrom = fromPlayer.GetID();
							PlayerTypes eTo = toPlayer.GetID();

							if (GET_PLAYER(eFrom).HasAnyVassal() && !GET_PLAYER(eTo).IsVassalOf(eFrom))
							{
								eOverlord = eFrom;
								ePayer = eTo;
							}
							else if (GET_PLAYER(eTo).HasAnyVassal() && !GET_PLAYER(eFrom).IsVassalOf(eTo))
							{
								eOverlord = eTo;
								ePayer = eFrom;
							}

							if (eOverlord != NO_PLAYER)
							{
								int iPercent = GET_PLAYER(eOverlord).GetTariffPercentFor(ePayer);
								if (iPercent > 0)
								{
									int iTariff = iGoldPerTurnDelta * iPercent / 100;
									if (iTariff > 0)
									{
										GET_PLAYER(ePayer).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iTariff);
										GET_PLAYER(eOverlord).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iTariff);
										GET_PLAYER(eOverlord).RecordVassalDealGPT(ePayer, ePayer == eFrom ? eTo : eFrom, iTariff);
									}
									else if (iTariff < 0)
									{
										GET_PLAYER(ePayer).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(-iTariff);
										GET_PLAYER(eOverlord).GetTreasury()->ChangeGoldPerTurnFromDiplomacy(iTariff);
										GET_PLAYER(eOverlord).RecordVassalDealGPTEnd(ePayer, -iTariff);
									}
								}
							}
						}
#endif
					}
				}
			}

			// mark the deals as appropriately renewed
			newDealItemIter->m_bToRenewed = true;
			oldDealItemIter->m_bFromRenewed = true;

			// break because we found the match and can continue on
			break;
		}
	}
}


void CvGameDeals::LogDealComplete(CvDeal* pDeal)
{
	if(GC.getLogging() && GC.getAILogging())
	{
		CvString strLogName;

		CvString strOutBuf;
		CvString strBaseString;

#if defined(MOD_AI_MP_DIPLOMACY)
		CvString playerName = GET_PLAYER(pDeal->GetFromPlayer()).getCivilizationShortDescription();
#else
		CvString playerName;
#endif
		CvString otherPlayerName;

		CvString strTemp;

		// Open the log file
		if(GC.getPlayerAndCityAILogSplit())
		{
			strLogName = "DiplomacyAI_Messages_Log_" + playerName + ".csv";
		}
		else
		{
			strLogName = "DiplomacyAI_Messages_Log.csv";
		}

		FILogFile* pLog;
		pLog = LOGFILEMGR.GetLog(strLogName, FILogFile::kDontTimeStamp);

		PlayerTypes eFromPlayer;
		PlayerTypes eToPlayer;

		TradedItemList::iterator itemIter;
		for(itemIter = pDeal->m_TradedItems.begin(); itemIter != pDeal->m_TradedItems.end(); ++itemIter)
		{
			// Turn number
			strBaseString.Format("%03d, ", GC.getGame().getElapsedGameTurns());

			eFromPlayer = itemIter->m_eFromPlayer;
			eToPlayer = eFromPlayer == pDeal->m_eFromPlayer ? pDeal->m_eToPlayer : pDeal->m_eFromPlayer;

			playerName = GET_PLAYER(eFromPlayer).getCivilizationShortDescription();

			// Our Name
			strBaseString += playerName;

			// Their Name
			otherPlayerName = GET_PLAYER(eToPlayer).getCivilizationShortDescription();
			strBaseString += ", " + otherPlayerName;

			strOutBuf = strBaseString + ", , ";

			// Peace Treaty deal?
			if(pDeal->GetPeaceTreatyType() != NO_PEACE_TREATY_TYPE)
			{
				switch(pDeal->GetPeaceTreatyType())
				{
				case PEACE_TREATY_WHITE_PEACE:
					strTemp.Format("***** WHITE PEACE *****");
					break;
				case PEACE_TREATY_ARMISTICE:
					strTemp.Format("***** ARMISTICE *****");
					break;
				case PEACE_TREATY_SETTLEMENT:
					strTemp.Format("***** SETTLEMENT *****");
					break;
				case PEACE_TREATY_BACKDOWN:
					strTemp.Format("***** BACKDOWN *****");
					break;
				case PEACE_TREATY_SUBMISSION:
					strTemp.Format("***** SUBMISSION *****");
					break;
				case PEACE_TREATY_SURRENDER:
					strTemp.Format("***** SURRENDER *****");
					break;
				case PEACE_TREATY_CESSION:
					strTemp.Format("***** CESSION *****");
					break;
				case PEACE_TREATY_CAPITULATION:
					strTemp.Format("***** CAPITULATION *****");
					break;
				case PEACE_TREATY_UNCONDITIONAL_SURRENDER:
					strTemp.Format("***** UNCONDITIONAL SURRENDER *****");
					break;
				default:
					strTemp.Format("XXX NO VALID PEACE TREATY!!!");
					break;
				}
				strOutBuf += ", " + strTemp;
			}

			// Is someone surrendering?
			if(pDeal->GetSurrenderingPlayer() != NO_PLAYER)
			{
				playerName = GET_PLAYER(pDeal->GetSurrenderingPlayer()).getCivilizationShortDescription();
#if defined(MOD_AI_MP_DIPLOMACY)
				if (MOD_AI_MP_DIPLOMACY) {
					int iWarScore = GET_PLAYER(eFromPlayer).GetDiplomacyAI()->GetWarScore(eToPlayer);
					CvString strWarscore;
					strWarscore.Format("%d", iWarScore);
					strOutBuf += ", " + playerName + " is giving up" + " at a Warscore of: " + strWarscore;
				} else
#endif
				strOutBuf += ", " + playerName + " is giving up!";
			}
			// White Peace
			else if(pDeal->GetPeaceTreatyType() == PEACE_TREATY_WHITE_PEACE)
			{
				strOutBuf += ", White Peace!";
			}

			// Is this a demand?
			if(pDeal->GetDemandingPlayer() != NO_PLAYER)
			{
				playerName = GET_PLAYER(pDeal->GetDemandingPlayer()).getCivilizationShortDescription();
				strOutBuf += ", " + playerName + " has made a demand!";
			}

			// Is this a request?
			if(pDeal->GetRequestingPlayer() != NO_PLAYER)
			{
				playerName = GET_PLAYER(pDeal->GetRequestingPlayer()).getCivilizationShortDescription();
				strOutBuf += ", " + playerName + " has made a request!";
			}

			// What is this particular Trade item?
			switch(itemIter->m_eItemType)
			{
			case TRADE_ITEM_GOLD:
				strTemp.Format("***** Gold Trade: %d *****", itemIter->m_iData1);
				break;
			case TRADE_ITEM_GOLD_PER_TURN:
				strTemp.Format("***** GPT Trade: %d *****", itemIter->m_iData1);
				break;
			case TRADE_ITEM_RESOURCES:
				strTemp.Format("***** Resource Trade: ID %d *****", itemIter->m_iData1);
				break;
			case TRADE_ITEM_CITIES:
#if defined(MOD_AI_MP_DIPLOMACY)
			{
				CvPlot* pPlot = GC.getMap().plot(itemIter->m_iData1, itemIter->m_iData2);
				CvCity* pCity = 0;
				if (pPlot)
					pCity = pPlot->getPlotCity();
				if (pCity)
					strTemp.Format("***** City Trade: %s *****", pCity->getName().c_str());
				else
					strTemp.Format("***** City Trade: (%d, %d) *****", itemIter->m_iData1, itemIter->m_iData2);
				break;
			}
#else
				strTemp.Format("***** City Trade: ID %d %d *****", itemIter->m_iData1, itemIter->m_iData2);
				break;
#endif
			case TRADE_ITEM_OPEN_BORDERS:
				strTemp.Format("Open Borders Trade");
				break;
			case TRADE_ITEM_DEFENSIVE_PACT:
				strTemp.Format("***** Defensive Pact Trade *****");
				break;
			case TRADE_ITEM_RESEARCH_AGREEMENT:
				strTemp.Format("Research Agreement Trade");
				break;
			case TRADE_ITEM_PEACE_TREATY:
				strTemp.Format("***** Peace Treaty Trade *****");
				break;
			case TRADE_ITEM_THIRD_PARTY_PEACE:
				strTemp.Format("***** Third Party Peace Trade *****");
				break;
			case TRADE_ITEM_THIRD_PARTY_WAR:
				strTemp.Format("***** Third Party War Trade *****");
				break;
			case TRADE_ITEM_VOTE_COMMITMENT:
				strTemp.Format("***** Vote Commitment: ID %d, Choice %d *****", itemIter->m_iData1, itemIter->m_iData2);
				break;
			case TRADE_ITEM_TECHS:
				strTemp.Format("***** Technology Trade: ID %d *****", itemIter->m_iData1);
				break;
			case TRADE_ITEM_NON_AGGRESSION_PACT:
				strTemp.Format("***** Non-Aggression Pact Trade *****");
				break;
			default:
				strTemp.Format("***** UNKNOWN TRADE!!! *****");
				break;
			}
			strOutBuf += ", " + strTemp;

			pLog->Msg(strOutBuf);

			OutputDebugString("\n");
			OutputDebugString(strOutBuf);
			OutputDebugString("\n");
		}
	}
}

#if defined(MOD_AI_MP_DIPLOMACY)
void CvGameDeals::LogDealFailed(CvDeal* pDeal, bool bNoRenew, bool bNotAccepted, bool bNotValid)
{
	if (!pDeal) return;
	if(GC.getLogging() && GC.getAILogging())
	{
		CvString strLogName;

		CvString strOutBuf;
		CvString strBaseString;

		CvString playerName = GET_PLAYER(pDeal->GetFromPlayer()).getCivilizationShortDescription();
		CvString otherPlayerName;

		CvString strTemp;

		// Open the log file
		if(GC.getPlayerAndCityAILogSplit())
		{
			strLogName = "DiplomacyAI_Messages_Log_" + playerName + ".csv";
		}
		else
		{
			strLogName = "DiplomacyAI_Messages_Log.csv";
		}

		FILogFile* pLog;
		pLog = LOGFILEMGR.GetLog(strLogName, FILogFile::kDontTimeStamp);

		PlayerTypes eFromPlayer;
		PlayerTypes eToPlayer;

		// Turn number
		strBaseString.Format("%03d, ", GC.getGame().getElapsedGameTurns());

		if(bNoRenew)
		{
			strOutBuf = strBaseString + "FAILED: NOT RENEWED, ";
		}
		if(bNotAccepted)
		{
			strOutBuf = strBaseString + "CANCELED: NOT ACCEPTED, ";
		}
		if(bNotValid)
		{
			strOutBuf = strBaseString + "FAILED: NOT A VALID DEAL, ";
		}
		if(pDeal == NULL)
		{
			strOutBuf = strBaseString + "FAILED: NO DEAL FOUND";
			pLog->Msg(strOutBuf);
			return;
		}
		else if (!(bNoRenew || bNotAccepted || bNotValid))
		{
			strOutBuf = strBaseString + "FAILED: UNKNOWN, ";
		}

		TradedItemList::iterator itemIter;
		for(itemIter = pDeal->m_TradedItems.begin(); itemIter != pDeal->m_TradedItems.end(); ++itemIter)
		{
			

			eFromPlayer = itemIter->m_eFromPlayer;
			eToPlayer = eFromPlayer == pDeal->m_eFromPlayer ? pDeal->m_eToPlayer : pDeal->m_eFromPlayer;

			playerName = GET_PLAYER(eFromPlayer).getCivilizationShortDescription();

			// Our Name
			strBaseString += playerName;

			// Their Name
			otherPlayerName = GET_PLAYER(eToPlayer).getCivilizationShortDescription();
			strBaseString += ", " + otherPlayerName;

			// Peace Treaty deal?
			if(pDeal->GetPeaceTreatyType() != NO_PEACE_TREATY_TYPE)
			{
				switch(pDeal->GetPeaceTreatyType())
				{
				case PEACE_TREATY_WHITE_PEACE:
					strTemp.Format("***** WHITE PEACE *****");
					break;
				case PEACE_TREATY_ARMISTICE:
					strTemp.Format("***** ARMISTICE *****");
					break;
				case PEACE_TREATY_SETTLEMENT:
					strTemp.Format("***** SETTLEMENT *****");
					break;
				case PEACE_TREATY_BACKDOWN:
					strTemp.Format("***** BACKDOWN *****");
					break;
				case PEACE_TREATY_SUBMISSION:
					strTemp.Format("***** SUBMISSION *****");
					break;
				case PEACE_TREATY_SURRENDER:
					strTemp.Format("***** SURRENDER *****");
					break;
				case PEACE_TREATY_CESSION:
					strTemp.Format("***** CESSION *****");
					break;
				case PEACE_TREATY_CAPITULATION:
					strTemp.Format("***** CAPITULATION *****");
					break;
				case PEACE_TREATY_UNCONDITIONAL_SURRENDER:
					strTemp.Format("***** UNCONDITIONAL SURRENDER *****");
					break;
				default:
					strTemp.Format("XXX NO VALID PEACE TREATY!!!");
					break;
				}
				strOutBuf += ", " + strTemp;
			}

			// Is someone surrendering?
			if(pDeal->GetSurrenderingPlayer() != NO_PLAYER)
			{
				playerName = GET_PLAYER(pDeal->GetSurrenderingPlayer()).getCivilizationShortDescription();
				int iWarScore = GET_PLAYER(eFromPlayer).GetDiplomacyAI()->GetWarScore(eToPlayer);
				CvString strWarscore;
				strWarscore.Format("%d", iWarScore);
				strOutBuf += ", " + playerName + " is giving up" + " at a Warscore of: " + strWarscore;
			}
			// White Peace
			else if(pDeal->GetPeaceTreatyType() == PEACE_TREATY_WHITE_PEACE)
			{
				strOutBuf += ", White Peace!";
			}

			// Is this a demand?
			if(pDeal->GetDemandingPlayer() != NO_PLAYER)
			{
				playerName = GET_PLAYER(pDeal->GetDemandingPlayer()).getCivilizationShortDescription();
				strOutBuf += ", " + playerName + " has made a demand!";
			}

			// Is this a request?
			if(pDeal->GetRequestingPlayer() != NO_PLAYER)
			{
				playerName = GET_PLAYER(pDeal->GetRequestingPlayer()).getCivilizationShortDescription();
				strOutBuf += ", " + playerName + " has made a request!";
			}

			// What is this particular Trade item?
			switch(itemIter->m_eItemType)
			{
			case TRADE_ITEM_GOLD:
				strTemp.Format("***** Gold Trade: %d *****", itemIter->m_iData1);
				break;
			case TRADE_ITEM_GOLD_PER_TURN:
				strTemp.Format("***** GPT Trade: %d *****", itemIter->m_iData1);
				break;
			case TRADE_ITEM_RESOURCES:
				strTemp.Format("***** Resource Trade: ID %d *****", itemIter->m_iData1);
				break;
			case TRADE_ITEM_CITIES:
			{
				CvPlot* pPlot = GC.getMap().plot(itemIter->m_iData1, itemIter->m_iData2);
				CvCity* pCity = 0;
				if (pPlot)
					pCity = pPlot->getPlotCity();
				strTemp.Format("***** City Trade: ID %s *****", pCity ? pCity->getName().c_str() : "unknown" );
				break;
			}
			case TRADE_ITEM_OPEN_BORDERS:
				strTemp.Format("Open Borders Trade");
				break;
			case TRADE_ITEM_DEFENSIVE_PACT:
				strTemp.Format("***** Defensive Pact Trade *****");
				break;
			case TRADE_ITEM_RESEARCH_AGREEMENT:
				strTemp.Format("Research Agreement Trade");
				break;
			case TRADE_ITEM_PEACE_TREATY:
				strTemp.Format("***** Peace Treaty Trade *****");
				break;
			case TRADE_ITEM_THIRD_PARTY_PEACE:
				strTemp.Format("***** Third Party Peace Trade *****");
				break;
			case TRADE_ITEM_THIRD_PARTY_WAR:
				strTemp.Format("***** Third Party War Trade *****");
				break;
			case TRADE_ITEM_VOTE_COMMITMENT:
				strTemp.Format("***** Vote Commitment: ID %d, Choice %d *****", itemIter->m_iData1, itemIter->m_iData2);
				break;
			case TRADE_ITEM_DIPLOMATIC_MARRIAGE:
				strTemp.Format("***** Diplomatic Marriage *****");
				break;
			case TRADE_ITEM_DUAL_EMPIRE_TREATY:
				strTemp.Format("***** Dual Empire Treaty *****");
				break;
			case TRADE_ITEM_TECHS:
				strTemp.Format("***** Technology Trade: ID %d *****", itemIter->m_iData1);
				break;
			case TRADE_ITEM_NON_AGGRESSION_PACT:
				strTemp.Format("***** Non-Aggression Pact Trade *****");
				break;
			default:
				strTemp.Format("***** UNKNOWN TRADE!!! *****");
				break;
			}
			strOutBuf += ", " + strTemp;

			pLog->Msg(strOutBuf);
		}
	}
}
#endif

// ------------------------------------------------------------------------
// ------------------------------------------------------------------------
CvDeal* CvGameDeals::GetCurrentDeal(PlayerTypes ePlayer, uint index)
{
	DealList::iterator iter;
	DealList::iterator end = m_CurrentDeals.end();

	uint iCount = 0;
	for(iter = m_CurrentDeals.begin(); iter != end; ++iter)
	{
		if((iter->m_eToPlayer == ePlayer ||
		        iter->m_eFromPlayer == ePlayer) &&
		        (iCount++ == index))
		{
			return &(*iter);
		}
	}

	return NULL;
}


// ------------------------------------------------------------------------
// ------------------------------------------------------------------------
CvDeal* CvGameDeals::GetHistoricDeal(PlayerTypes ePlayer, uint index)
{
#if defined(MOD_AI_MP_DIPLOMACY)
	if (MOD_AI_MP_DIPLOMACY) {
		//iterate backwards, usually the latest deals are most interesting
		uint iCount = 0;
		for (int i = static_cast<int>(m_HistoricalDeals.size()) - 1; i >= 0; --i)
		{
			CvDeal& kDeal = m_HistoricalDeals[i];
			if((kDeal.m_eToPlayer == ePlayer || kDeal.m_eFromPlayer == ePlayer) && (iCount++ == index))
			{
				return &kDeal;
			}
		}
	} else {
#endif
	DealList::iterator iter;
	DealList::iterator end = m_HistoricalDeals.end();

	uint iCount = 0;
	for(iter = m_HistoricalDeals.begin(); iter != end; ++iter)
	{
		if((iter->m_eToPlayer == ePlayer ||
		        iter->m_eFromPlayer == ePlayer) &&
		        (iCount++ == index))
		{
			return &(*iter);
		}
	}
#if defined(MOD_AI_MP_DIPLOMACY)
	}
#endif

	return NULL;
}


// ------------------------------------------------------------------------
// ------------------------------------------------------------------------
uint CvGameDeals::GetNumCurrentDeals(PlayerTypes ePlayer)
{
	DealList::iterator iter;
	DealList::iterator end = m_CurrentDeals.end();

	uint iCount = 0;
	for(iter = m_CurrentDeals.begin(); iter != end; ++iter)
	{
		if(iter->m_eToPlayer == ePlayer ||
		        iter->m_eFromPlayer == ePlayer)
		{
			++iCount;
		}
	}

	return iCount;
}


// ------------------------------------------------------------------------
// ------------------------------------------------------------------------
uint CvGameDeals::GetNumHistoricDeals(PlayerTypes ePlayer)

{
	DealList::iterator iter;
	DealList::iterator end = m_HistoricalDeals.end();

	uint iCount = 0;
	for(iter = m_HistoricalDeals.begin(); iter != end; ++iter)
	{
		if(iter->m_eToPlayer == ePlayer ||
		        iter->m_eFromPlayer == ePlayer)
		{
			++iCount;
		}
	}

	return iCount;
}
//------------------------------------------------------------------------------
uint CvGameDeals::CreateDeal()
{
	uint index = m_uiDealCounter++;
	std::pair<uint, CvDeal*> entry(index, FNEW(CvDeal, c_eCiv5GameplayDLL, 0));

	m_Deals.push_back(entry);
	return index;
}
//------------------------------------------------------------------------------
CvDeal* CvGameDeals::GetDeal(uint index)
{
	for(std::vector<std::pair<uint, CvDeal*> >::iterator it = m_Deals.begin();
	        it != m_Deals.end(); ++it)
	{
		if((*it).first == index)
			return (*it).second;
	}

	return NULL;
}
//------------------------------------------------------------------------------
void CvGameDeals::DestroyDeal(uint index)
{
	std::vector<std::pair<uint, CvDeal*> >::iterator it = m_Deals.end();
	for(it = m_Deals.begin();
	        it != m_Deals.end(); ++it)
	{
		if((*it).first == index)
			break;
	}

	if(it != m_Deals.end())
	{
		delete(*it).second;
		m_Deals.erase(it);
	}
}
//------------------------------------------------------------------------------
FDataStream& OldLoad(FDataStream& loadFrom, CvGameDeals& writeTo)
{
	int iEntriesToRead;
	CvDeal tempItem;

#if defined(MOD_AI_MP_DIPLOMACY)
	if (MOD_AI_MP_DIPLOMACY) {
		// JdH => savegame compatible load
		loadFrom >> iEntriesToRead;
		for (int iI = 0; iI < iEntriesToRead; iI++)
		{
			loadFrom >> tempItem;
			if (CvPreGame::isHuman(tempItem.GetFromPlayer()) && CvPreGame::isHuman(tempItem.GetToPlayer())) 
			{
				// only load human to humand deals until other problems are fixed
				writeTo.m_ProposedDeals.push_back(tempItem);
			}
		}
	} else {
#endif
	writeTo.m_ProposedDeals.clear();
	loadFrom >> iEntriesToRead;
	for(int iI = 0; iI < iEntriesToRead; iI++)
	{
		loadFrom = OldLoad(loadFrom, tempItem);
		writeTo.m_ProposedDeals.push_back(tempItem);
	}
#if defined(MOD_AI_MP_DIPLOMACY)
	}
#endif

	writeTo.m_CurrentDeals.clear();
	loadFrom >> iEntriesToRead;
	for(int iI = 0; iI < iEntriesToRead; iI++)
	{
		loadFrom = OldLoad(loadFrom, tempItem);
		writeTo.m_CurrentDeals.push_back(tempItem);
	}

	writeTo.m_HistoricalDeals.clear();
	loadFrom >> iEntriesToRead;
	for(int iI = 0; iI < iEntriesToRead; iI++)
	{
		loadFrom = OldLoad(loadFrom, tempItem);
		writeTo.m_HistoricalDeals.push_back(tempItem);
	}

	return loadFrom;
}

/// Serialization read
FDataStream& operator>>(FDataStream& loadFrom, CvGameDeals& writeTo)
{
	uint uiVersion;
	int iEntriesToRead;
	CvDeal tempItem;

	loadFrom >> uiVersion;
	MOD_SERIALIZE_INIT_READ(loadFrom);

#if defined(MOD_AI_MP_DIPLOMACY)
	if (MOD_AI_MP_DIPLOMACY) {
		// JdH => savegame compatible load
		loadFrom >> iEntriesToRead;
		for (int iI = 0; iI < iEntriesToRead; iI++)
		{
			loadFrom >> tempItem;
			if (CvPreGame::isHuman(tempItem.GetFromPlayer()) && CvPreGame::isHuman(tempItem.GetToPlayer()))
			{
				// only load human to humand deals until other problems are fixed
				writeTo.m_ProposedDeals.push_back(tempItem);
			}
		}
	} else {
#endif
	writeTo.m_ProposedDeals.clear();
	loadFrom >> iEntriesToRead;
	for(int iI = 0; iI < iEntriesToRead; iI++)
	{
		loadFrom >> tempItem;
		writeTo.m_ProposedDeals.push_back(tempItem);
	}
#if defined(MOD_AI_MP_DIPLOMACY)
	}
#endif

	writeTo.m_CurrentDeals.clear();
	loadFrom >> iEntriesToRead;
	for(int iI = 0; iI < iEntriesToRead; iI++)
	{
		loadFrom >> tempItem;
		writeTo.m_CurrentDeals.push_back(tempItem);
	}

	writeTo.m_HistoricalDeals.clear();
	loadFrom >> iEntriesToRead;
	for(int iI = 0; iI < iEntriesToRead; iI++)
	{
		loadFrom >> tempItem;
		writeTo.m_HistoricalDeals.push_back(tempItem);
	}

	return loadFrom;
}

/// Serialization write
FDataStream& operator<<(FDataStream& saveTo, const CvGameDeals& readFrom)
{
	uint uiVersion = 1;
	DealList::const_iterator it;
	saveTo << uiVersion;
	MOD_SERIALIZE_INIT_WRITE(saveTo);

#if defined(MOD_AI_MP_DIPLOMACY)
	if (MOD_AI_MP_DIPLOMACY) {
		// JdH => savegame compatible save
		DealList saveList;
		for (it = readFrom.m_ProposedDeals.begin(); it != readFrom.m_ProposedDeals.end(); ++it)
		{
			if (CvPreGame::isHuman(it->GetFromPlayer()) && CvPreGame::isHuman(it->GetToPlayer()))
			{
				// only save human to human deals until we save notifications & requests too
				saveList.push_back(*it);
			}
		}
		saveTo << static_cast<unsigned int>(saveList.size());
		for (it = saveList.begin(); it != saveList.end(); ++it) 
		{
			saveTo << *it;
		}
	} else {
#endif
	saveTo << static_cast<unsigned int>(readFrom.m_ProposedDeals.size());
	for(it = readFrom.m_ProposedDeals.begin(); it != readFrom.m_ProposedDeals.end(); ++it)
	{
		saveTo << *it;
	}
#if defined(MOD_AI_MP_DIPLOMACY)
	}
#endif
	saveTo << static_cast<unsigned int>(readFrom.m_CurrentDeals.size());
	for(it = readFrom.m_CurrentDeals.begin(); it != readFrom.m_CurrentDeals.end(); ++it)
	{
		saveTo << *it;
	}
	saveTo << static_cast<unsigned int>(readFrom.m_HistoricalDeals.size());
	for(it = readFrom.m_HistoricalDeals.begin(); it != readFrom.m_HistoricalDeals.end(); ++it)
	{
		saveTo << *it;
	}

	return saveTo;
}
