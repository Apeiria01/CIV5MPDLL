--******************** New Yield Bonus ********************--
alter table Policies add ScienceModifierFromRANum integer default 0;
-- Aid point action master data, keyed by Type like the other info tables.
-- This table is the single source of truth: an action with no row here is not available at all,
-- and DefaultCost is its price (CvGame::GetAidPointBaseCost).
create table AidPointActions (
    Type text primary key,
    DefaultCost integer default 0,
    Discountable boolean default 0, -- 0 = policy cost modifiers are ignored for this action
    InSpendList boolean default 1,  -- 1 = shown in the city-state aid-point spend list
    TextTag text,
    HelpTag text
);

-- Per-policy cost modifiers for individual aid point actions (negative = cheaper)
create table Policy_AidPointCostModifiers (
    PolicyType text not null references Policies(Type),
    ActionType text not null references AidPointActions(Type),
    Modifier integer default 0,
    primary key (PolicyType, ActionType)
);
-- Aid points granted when completing a city-state quest / winning a city-state contest
alter table Policies add AidPointQuestReward integer default 0;
alter table Policies add AidPointContestReward integer default 0;
create table Policy_CityNumberCityYieldModifier (
    PolicyType text references Policies(Type),
    YieldType text references Yields(Type),
    Yield integer default 0
);
create table Policy_CityWithWorldWonderYieldModifier (
    PolicyType text references Policies(Type),
    YieldType text references Yields(Type),
    Yield integer default 0
);
create table Policy_YieldModifierPerArtifacts (
    PolicyType text references Policies(Type),
    YieldType text references Yields(Type),
    Yield integer default 0
);
create table Policy_CityLoveKingDayYieldMod (
    PolicyType text references Policies(Type),
    YieldType text references Yields(Type),
    Yield integer default 0
);
create table Policy_TradeRouteCityYieldModifier (
    PolicyType text references Policies(Type),
    YieldType text references Yields(Type),
    Yield integer default 0
);
create table Policy_MinorsTradeRouteYieldRate (
    PolicyType text references Policies(Type),
    YieldType text references Yields(Type),
    Rate integer default 0
);
create table Policy_InternalTradeRouteDestYieldRate (
    PolicyType text references Policies(Type),
    YieldType text references Yields(Type),
    Rate integer default 0
);
create table Policy_HappinessYieldModifier (
    PolicyType text references Policies(Type),
    YieldType text references Yields(Type),
    YieldFormula text references LuaFormula(Type)
);
--******************** New Instant Effect ********************--
alter table Policies add FreePopulation integer default 0;
alter table Policies add FreePopulationCapital integer default 0;
alter table Policies add InstantFoodThresholdPercent integer not null default 0;
alter table Policies add InstantFoodKeptPercent integer not null default 0;
alter table Policies add FreeBuildingClass text default null references BuildingClasses(Type);
alter table Policies add ExtraSpies integer default 0;
--Spy points per turn granted to the city owner while this policy is active
alter table Policies add SpyPoints integer default 0;
--******************** New Effect ********************--
alter table Policies add DefenseBoostAllCities integer default 0;
alter table Policies add AlwaysWeLoveKindDayInGoldenAge boolean default 0;

alter table Policies add MinorLocalBullyScoreModifier integer default 0;
alter table Policies add MinorAllyBullyScoreModifier integer default 0;
alter table Policies add MinorBullyInfluenceLossModifier int default 0;
alter table Policies add RiggingElectionInfluenceModifier integer default 0;
alter table Policies add SpyLevelUpWhenRigging boolean default 0;

alter table Policies add IdeologyPressureModifier integer not null default 0;
alter table Policies add IdeologyUnhappinessModifier integer not null default 0;
alter table Policies add NullifyInfluenceModifier boolean default 0;
alter table Policies add DifferentIdeologyTourismModifier integer default 0;
alter table Policies add TourismModifierPerGPCreation boolean default 0;
alter table Policies add DiplomatPropagandaModifier integer default 0;

alter table Policies add GlobalHappinessFromFaithPercent integer not null default 0;
-- Local happiness from city faith output (percent form; 10 = +1 local happiness per 10 faith/turn).
-- Faith converted from local happiness itself is excluded to avoid a feedback loop.
alter table Policies add LocalHappinessFromFaithPercent integer not null default 0;
alter table Policies add HappinessInWLTKDCities integer not null default 0;
alter table Policies add HappinessPerReligionInCity integer default 0;
alter table Policies add HappinessPerPolicy integer default 0;

alter table Policies add NoResistance boolean default 0;
alter table Policies add UpgradeAllTerritory boolean default 0;
alter table Policies add CityCaptureHealGlobal integer default 0;
alter table Policies add ConquestCasualtiesModifier integer default 0;
alter table Policies add OriginalCapitalCaptureTech integer default 0;
alter table Policies add OriginalCapitalCapturePolicy integer default 0;
alter table Policies add OriginalCapitalCaptureGreatPerson integer default 0;
alter table Policies add CaptureCityResistanceTurnsChangeFormula text references LuaFormula(Type);
alter table Policies add NoOccupiedUnhappinessGarrisonedCity boolean default 0;

alter table Policies add FreePromotionRemoved integer default -1;
alter table Policies add RemoveCurrentPromotion boolean default 0;
alter table Policies add RemoveOceanImpassableCombatUnit boolean default 0;

alter table Policies add WaterBuildSpeedModifier integer default 0;
create table Policy_BuildSpeedModifier (
    PolicyType text references Policies(Type),
    BuildType text references Builds(Type),
    Modifier integer not null
);

alter table Policies add SettlerPopConsume boolean default 0;
alter table Policies add SettlerProductionEraModifier integer default 0;
alter table Policies add SettlerProductionStartEra text default null references Eras(Type);

alter table Policies add NumTradeRouteBonus integer default 0;
alter table Policies add CapitalTradeRouteGoldChange integer default 0;
alter table Policies add CapitalTradeRouteRangeChange integer default 0;

alter table Policies add ReligionProductionModifier integer default 0;
alter table Policies add NationalWonderCityCostModifier integer default 0;
alter table Policies add CityExtraProductionCount integer default 0;
alter table Policies add DeepWaterNavalStrengthCultureModifier integer default 0;

alter table Policies add NoTechForWonder boolean default 0;
alter table Policies add NoTechForProject boolean default 0;

alter table Policies add GreatScientistBeakerPolicyModifier integer default 0;
alter table Policies add ProductionBeakerMod integer default 0;
create table Policy_GreatPersonOutputModifierPerGWs (
    PolicyType text references Policies(Type),
    GreatPersonType text references GreatPersons(Type),
    Modifier integer default 0
);
alter table Policies add column InstantTourismBombWhenFirstConquerMajorCapital integer not null default 0;
alter table Policies add column NaturalWonderFirstFinderTech integer not null default 0;
alter table Policies add column NaturalWonderFirstFinderPolicies integer not null default 0;
alter table Policies add column NaturalWonderSubsequentFinderPolicies integer not null default 0;
alter table Policies add column NaturalWonderSubsequentFinderTech integer not null default 0;
alter table Policies add TechBoostFromCityWonderBuildings boolean default 0;
--******************** New Condition ********************--
create table PolicyBranch_CivilizationLocked (
    PolicyBranchType text references PolicyBranchTypes(Type),
    CivilizationType text references Civilizations(Type)
);
--******************** Adjacent Improvement Yield ********************--
create table Policy_AdjacentImprovementYieldChanges (
    PolicyType text references Policies(Type),
    ImprovementType text references Improvements(Type),
    OtherImprovementType text references Improvements(Type),
    YieldType text references Yields(Type),
    Yield integer default 0
);
--******************** Great Person Points (per SpecialistType) ********************--
create table Policy_GreatPersonPoints (
    PolicyType text references Policies(Type),
    SpecialistType text references Specialists(Type),
    Points integer default 0
);
--******************** Yield per Global Population ********************--
-- YieldModifier is a percentage conversion: total population x YieldModifier / 100 -> player-level yield (not per city)
-- e.g. YieldModifier 33 on YIELD_SCIENCE is roughly a 3:1 population-to-science conversion
create table Policy_YieldPerGlobalPop (
    PolicyType text references Policies(Type),
    YieldType text references Yields(Type),
    YieldModifier integer default 0
);

--******************** Yield Percent per City Following Founder Religion ********************--
-- Percent is added to all cities' YieldType output per city (worldwide) following the player's founder religion
-- e.g. Percent 2 on YIELD_CULTURE -> each city following the player's religion grants +2% national culture
create table Policy_YieldPercentPerCityFollowingReligion (
    PolicyType text references Policies(Type),
    YieldType text references Yields(Type),
    Percent integer default 0
);

--******************** Improvement Happiness When Worked ********************--
create table Policy_ImprovementHappinessWhenWorked (
    PolicyType text references Policies(Type),
    ImprovementType text references Improvements(Type),
    Happiness integer default 0
);

--******************** City-State Influence ********************--
-- SameReligionMinorFriendshipMinimum: friendship anchor bonus against a city-state whose majority
-- religion matches the religion the player follows in most of their cities (the player does NOT
-- need to be the founder of that religion)
alter table Policies add SameReligionMinorFriendshipMinimum integer default 0;
-- FoundedReligionMinorPerTurnInfluence: per-turn influence with a city-state following the religion
-- founded by the player
alter table Policies add FoundedReligionMinorPerTurnInfluence integer default 0;
-- CityStateGiftUnitExperience: extra experience granted to military units gifted by a city-state
alter table Policies add CityStateGiftUnitExperience integer default 0;

-- Minimum is the friendship anchor bonus against city-states of the given trait
create table Policy_MinorCivTraitFriendshipMinimum (
    PolicyType text references Policies(Type),
    MinorCivTraitType text,
    Minimum integer default 0
);

-- Free promotions granted to city-state gifted units of the given unit combat type
create table Policy_CityStateGiftUnitFreePromotion (
    PolicyType text references Policies(Type),
    UnitCombatType text references UnitCombatInfos(Type),
    PromotionType text references UnitPromotions(Type)
);

CREATE TABLE IF NOT EXISTS Policy_EnableUnitPurchase (
    PolicyType     TEXT    NOT NULL REFERENCES Policies(Type),
    UnitClassType  TEXT    NOT NULL REFERENCES UnitClasses(Type),
    CostModifier   INTEGER NOT NULL DEFAULT 100
);