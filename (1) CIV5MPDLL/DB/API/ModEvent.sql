-- Generic event system tables.
-- Player-level events use Scope='PLAYER'; city-level events use Scope='CITY'.
-- State is stored in CvPlayer (including per-city event state) and is serialized.

CREATE TABLE IF NOT EXISTS ModEvents (
    Type                      text primary key,
    CivType                   text default null references Civilizations(Type),
    ChronicleType             text default null references PlayerChronicles(Type),
    Scope                     text not null default 'PLAYER',
    ChronicleTier             integer not null default 0,
    RequireHuman              boolean not null default 0,

    RandomChance              integer not null default 0,
    RandomChanceDelta         integer not null default 0,
    EventCooldown             integer not null default 0,
    IgnoresGlobalCooldown     boolean not null default 0,
    IsOneShot                 boolean not null default 0,
    Weight                    integer not null default 100,

    MinimumCities             integer not null default 0,
    MinimumCapitalPopulation  integer not null default 0,
    MinimumPolicies           integer not null default 0,
    MinimumTechs              integer not null default 0,
    MinimumGreatPeople        integer not null default 0,
    MinimumGold               integer not null default 0,
    MinimumAllies             integer not null default 0,
    MinimumWorldWonders       integer not null default 0,
    MinimumChronicleTier      integer not null default 0,
    MinimumBuildingClassCount integer not null default 0,
    MinimumKills              integer not null default 0,
    MinimumLost               integer not null default 0,
    MinimumPeaces             integer not null default 0,
    MinimumFounded            integer not null default 0,
    MinimumCaptured           integer not null default 0,
    RequiresAtWar             boolean not null default 0,
    RequiresFlagMonument      boolean not null default 0,
    RequiresFlagTemple        boolean not null default 0,
    RequiresFlagGarden        boolean not null default 0,
    RequiresFlagGranary       boolean not null default 0,
    RequiresFlagWonder        boolean not null default 0,
    RequiresFlagTradeRoute    boolean not null default 0,
    RequiresFlagMounted       boolean not null default 0,

    MinimumCityPopulation     integer not null default 0,
    MaximumCityPopulation     integer not null default 0,
    CityCapitalOnly           boolean not null default 0,
    CityCoastalOnly           boolean not null default 0,
    CityRiverOnly             boolean not null default 0,
    CityRequiresGarrison      boolean not null default 0,
    CityRequiresOccupied      boolean not null default 0,
    CityRequiresResistance    boolean not null default 0,
    CityRequiresWLTKD         boolean not null default 0,
    CityHasTradeConnection    boolean not null default 0,
    CityHasAnyReligion        boolean not null default 0,

    RequiredEra               text default null references Eras(Type),
    ObsoleteEra               text default null references Eras(Type)
);

CREATE TABLE IF NOT EXISTS ModEvent_Choices (
    EventType                text not null references ModEvents(Type),
    ChoiceIndex              integer not null,
    IsOneShot                boolean not null default 0,
    EventChance              integer not null default 0,
    EventDuration            integer not null default 0,
    EventDurationScaling     boolean not null default 0,
    Expires                  boolean not null default 0,
    AIWeight                 integer not null default 100,

    TreasureItemType         text default null,
    PolicyType               text default null references Policies(Type),
    BuildingType             text default null references Buildings(Type),
    UnitType                 text default null references Units(Type),
    SpecialistType           text default null references Specialists(Type),
    GreatPeopleScaleType     text not null default 'FLAT_PER_CITY',
    GreatPeopleValue         integer not null default 0,

    GoldenAgeTurns           integer not null default 0,
    CityStateInfluence       integer not null default 0,
    PopGrowthPercent         integer not null default 0,
    CombatExperience         integer not null default 0,
    WarPoints                integer not null default 0,
    FreePolicies             integer not null default 0,
    Plots                    integer not null default 0,
    Moves                    integer not null default 0,

    PRIMARY KEY (EventType, ChoiceIndex)
);

CREATE TABLE IF NOT EXISTS ModEventChoice_Yields (
    EventType   text not null references ModEvents(Type),
    ChoiceIndex integer not null,
    SortOrder   integer not null default 0,
    ApplyTo     text not null default 'PLAYER',
    YieldType   text not null references Yields(Type),
    ScaleType   text not null default 'FLAT',
    Value       integer not null default 0,
    PRIMARY KEY (EventType, ChoiceIndex, SortOrder)
);

CREATE TABLE IF NOT EXISTS ModEventChoice_CostYields (
    EventType   text not null references ModEvents(Type),
    ChoiceIndex integer not null,
    YieldType   text not null references Yields(Type),
    Value       integer not null default 0,
    PRIMARY KEY (EventType, ChoiceIndex, YieldType)
);

CREATE TABLE IF NOT EXISTS ModEventChoice_Flavors (
    EventType   text not null references ModEvents(Type),
    ChoiceIndex integer not null,
    FlavorType  text not null references Flavors(Type),
    Flavor      integer not null default 0,
    PRIMARY KEY (EventType, ChoiceIndex, FlavorType)
);

CREATE TABLE IF NOT EXISTS ModEvent_BuildingClasses (
    EventType         text not null references ModEvents(Type),
    BuildingClassType text not null references BuildingClasses(Type),
    PRIMARY KEY (EventType, BuildingClassType)
);

CREATE TABLE IF NOT EXISTS ModEvent_RequiredResources (
    EventType    text not null references ModEvents(Type),
    ResourceType text not null references Resources(Type),
    Quantity     integer not null default 1,
    PRIMARY KEY (EventType, ResourceType)
);

CREATE TABLE IF NOT EXISTS ModEvent_LegacyKeys (
    CivType      text not null references Civilizations(Type),
    Kind         text not null,
    ScriptPrefix text not null,
    PRIMARY KEY (CivType, Kind)
);

INSERT OR REPLACE INTO Defines (Name, Value) VALUES ('MOD_EVENT_PROBABILITY_EACH_TURN', 100);
INSERT OR REPLACE INTO Defines (Name, Value) VALUES ('MOD_EVENT_MIN_DURATION_BETWEEN', 10);
INSERT OR REPLACE INTO Defines (Name, Value) VALUES ('MOD_CITY_EVENT_PROBABILITY_EACH_TURN', 100);
INSERT OR REPLACE INTO Defines (Name, Value) VALUES ('MOD_CITY_EVENT_MIN_DURATION_BETWEEN', 25);
