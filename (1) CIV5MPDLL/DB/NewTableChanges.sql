INSERT INTO Defines(Name, Value) VALUES('ORIGINAL_CAPITAL_MODMAX', 10);
INSERT INTO Defines(Name, Value) VALUES('BONUS_PER_ADJACENT_FRIEND_RANGED', 0);

INSERT INTO Defines(Name, Value) VALUES('HEALTH_DISEASE_CONNECTION_MOD', 10);
INSERT INTO Defines(Name, Value) VALUES('HEALTH_DISEASE_TRADE_MOD',10);
INSERT INTO Defines(Name, Value) VALUES('FRESH_WATER_HEALTH_YIELD', 2);
INSERT INTO Defines(Name, Value) VALUES('AI_CITIZEN_VALUE_HEALTH', 7);

INSERT INTO Defines(Name, Value) VALUES('VERY_UNHAPPY_DISEASE_PENALTY_PER_UNHAPPY', 2);
INSERT INTO Defines(Name, Value) VALUES('VERY_UNHAPPY_MAX_DISEASE_PENALTY', 100);
INSERT INTO Defines(Name, Value) VALUES('VERY_UNHAPPY_CRIME_PENALTY_PER_UNHAPPY', 2);
INSERT INTO Defines(Name, Value) VALUES('VERY_UNHAPPY_MAX_CRIME_PENALTY', 100);

INSERT INTO Defines(Name, Value) VALUES('CITY_CRIME_SPY_YIELD', 6);
INSERT INTO Defines(Name, Value) VALUES('CITY_CRIME_OPINION_REVOLUTIONARY_WAVE_YIELD', 10);
INSERT INTO Defines(Name, Value) VALUES('CITY_CRIME_OPINION_CIVIL_RESISTANCE_YIELD', 4);
INSERT INTO Defines(Name, Value) VALUES('CITY_CRIME_OPINION_DISSIDENTS_YIELD', 1);
INSERT INTO Defines(Name, Value) VALUES('CITY_CRIME_GOLDEN_AGE_YIELD',-10);
INSERT INTO Defines(Name, Value) VALUES('CITY_LOYALTY_GOLDEN_AGE_YIELD', -10);

-- Spy points system: threshold progression (base 100, +50 per spy)
INSERT INTO Defines(Name, Value) VALUES('SPY_POINTS_THRESHOLD_BASE', 100);
INSERT INTO Defines(Name, Value) VALUES('SPY_POINTS_THRESHOLD_INCREASE', 50);

alter table Features add PseudoNaturalWonder integer default 0;
alter table Features add Volcano boolean default 0;

alter table HandicapInfos add StrategicResourceMod integer default 100;
alter table HandicapInfos add StrategicResourceModPerEra integer default 0;
-- If AIFirstProphetPercent is positive, it overrides AITrainPercent on AI's First Prophet Cost
alter table HandicapInfos add AIFirstProphetPercent integer default 0;

alter table Worlds add ExtraCityDistance integer default 0;
create table World_HandicapExtraAIStartingUnit (
    WorldType text references Worlds(Type),
    HandicapType text references HandicapInfos(Type),
    ExtraAIStartingUnit integer default 0
);

alter table GameSpeeds add FreePromotion text references UnitPromotions(Type);
alter table GameSpeeds add SetterExtraPercent integer default 0;

alter table Processes add DefenseValue integer default 0;

alter table Projects add FreePromotion text references UnitPromotions(Type);
alter table Projects add NoBroadcast boolean default 0;
alter table Projects add PolicyBranchPrereq text references PolicyBranchTypes(Type);
create table Project_PolicyNeeded (
    ProjectType text references Projects(Type),
    PolicyType text references Policies(Type)
);

alter table Builds add ObsoleteTech text default null;
create table Build_ResourceRemove (
    BuildType text references Builds(Type),
    ResourceType text references Resources(Type)
);

-- Build action modifies plot terrain (e.g., land reclamation/canal building)
-- Empty/NULL TerrainType means this build does not involve terrain modification
create table Build_TerrainChange (
    BuildType text references Builds(Type),
    TerrainType text references Terrains(Type)
);

-- Terrains where the build action is allowed (whitelist)
-- When records exist, the build is only available on listed terrains; unrestricted when no records
create table Build_ValidTerrains (
    BuildType text references Builds(Type),
    TerrainType text references Terrains(Type)
);

-- Build action requires adjacent terrain (at least one match among 6 adjacent plots)
-- When records exist, the requirement must be met; unrestricted when no records
create table Build_AdjacentTerrainRequired (
    BuildType text references Builds(Type),
    TerrainType text references Terrains(Type)
);

-- Tech-triggered automatic building upgrade rules.
-- One UpgradeGroup upgrades at most once per city; SPriority decides which old
-- building is reported when several are present (lower = higher priority).
-- Human players always upgrade; AI players follow HandicapInfos.AIAutoBuildingUpgrade.
create table Building_AutoUpgrade (
    TechType text NOT NULL references Technologies(Type),
    UpgradeGroup text NOT NULL,
    OldBuildingClass text NOT NULL references BuildingClasses(Type),
    NewBuildingClass text NOT NULL references BuildingClasses(Type),
    SPriority integer NOT NULL default 0
);

-- 1 = AI players on this handicap also run the automatic building upgrade.
-- Human players are unaffected by this column.
alter table HandicapInfos add AIAutoBuildingUpgrade boolean default 0;

-- Turns before the same (target major, city-state) pair can be denounced again with aid points.
INSERT INTO Defines(Name, Value) VALUES('SP_AID_POINT_DENOUNCE_COOLDOWN', 20);
-- How many city-states the AI may pay to denounce the same target in one turn (0 = no limit).
INSERT INTO Defines(Name, Value) VALUES('SP_AID_POINT_DENOUNCE_MAX_POOLS_PER_TURN', 0);
-- Extra gold (percent) both sides' international trade routes earn while a Trade Agreement runs.
INSERT INTO Defines(Name, Value) VALUES('TRADE_AGREEMENT_ROUTE_GOLD_PERCENT', 20);


-- Global percent modifier on every city's local-happiness cap:
-- LocalHappinessCap = population * (100 + Policy + Building + Trait) / 100.
-- Policies and traits apply once; each building copy applies once empire-wide.
alter table Policies add LocalHappinessCapModifier integer default 0;
alter table Buildings add LocalHappinessCapModifier integer default 0;
alter table Traits add LocalHappinessCapModifier integer default 0;

-- Building-local unrest modifiers in percent. Negative values lower that city's unrest,
-- clamped at -100 so an effect can remove a category but never create happiness.
alter table Buildings add ReligiousUnrestModifier integer default 0;
alter table Buildings add ClassDivideUnrestModifier integer default 0;
alter table Buildings add EthnicConflictUnrestModifier integer default 0;

-- Barbarian kings (start option GAMEOPTION_SP_BARBARIAN_KING): a barbarian camp can turn into a city with a king.
-- One row per king. Each king appears at most once per game, so there are never more barbarian cities than kings.
CREATE TABLE IF NOT EXISTS BarbarianKings (
    ID integer primary key autoincrement,
    Type text NOT NULL UNIQUE,
    UnitType text NOT NULL references Units(Type),
    -- First unit class of his line. He appears once barbarians know its technology, as strong as the best unit
    -- of the line they know by then. Empty = the strength in his own unit row.
    LineUnitClassType text default NULL references UnitClasses(Type),
    -- Held only while barbarians own him.
    WildPromotionType text default NULL references UnitPromotions(Type),
    -- Name of his city. Empty = a random barbarian city name.
    CityName text default NULL,
    -- How likely he is, compared with the other kings, at an inland and at a coastal camp.
    LandWeight integer NOT NULL default 0,
    SeaWeight integer NOT NULL default 0
);

-- Buildings every barbarian city starts with.
CREATE TABLE IF NOT EXISTS BarbarianCity_FreeBuildings (
    BuildingType text NOT NULL references Buildings(Type)
);

-- Both are scaled by the game speed's BarbPercent: the first turn a camp can become a city, and the chance per camp and turn.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_CITY_START_TURN', 40);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_CITY_CHANCE_PERCENT', 1);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_CITY_POPULATION', 3);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_CITY_UNIT_PRODUCTION_MODIFIER', 200);
-- A barbarian city trains nothing while this many barbarian units are within five tiles.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_CITY_MAX_UNITS_NEARBY', 6);
-- How far from his city a king attacks.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_KING_LEASH', 3);
