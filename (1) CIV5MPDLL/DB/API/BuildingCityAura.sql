-- Generic building-provided city aura tables.
-- MPDLL defines the schema and exposes the C++/Lua APIs; mods provide aura rows and rules.

CREATE TABLE IF NOT EXISTS Building_CityAuras (
    Type      text primary key,
    BaseRange integer not null default 0
);

CREATE TABLE IF NOT EXISTS Building_CityAuraSource (
    BuildingType       text not null references Buildings(Type),
    AuraType           text not null references Building_CityAuras(Type),
    ExcludePuppetSource integer not null default 0,
    DisallowCapital    boolean not null default 0,
    DisallowPuppet     boolean not null default 0,
    RequireCityStateCapitalInRange boolean not null default 0,
    RemoveOnCapture    boolean not null default 0,
    CivType            text default null references Civilizations(Type),
    PRIMARY KEY (BuildingType, AuraType)
);

CREATE TABLE IF NOT EXISTS Policy_BuildingCityAuraRange (
    PolicyType  text not null references Policies(Type),
    AuraType    text not null references Building_CityAuras(Type),
    RangeChange integer not null default 0,
    PRIMARY KEY (PolicyType, AuraType)
);

CREATE TABLE IF NOT EXISTS BuildingCityAura_ClaimRules (
    AuraType             text not null references Building_CityAuras(Type),
    TargetKind           text not null,
    RequiredRelationTier text default null,
    RelationTierSet      text default null,
    MaxClaimsPerSource   integer not null default 0,
    PRIMARY KEY (AuraType, TargetKind)
);

CREATE TABLE IF NOT EXISTS BuildingCityAura_ClaimCaps (
    AuraType  text not null references Building_CityAuras(Type),
    TargetKind text not null,
    MinPop    integer not null,
    MaxPop    integer not null,
    MaxClaims integer not null,
    PRIMARY KEY (AuraType, TargetKind, MinPop)
);

CREATE TABLE IF NOT EXISTS BuildingCityAura_Yields (
    AuraType   text not null references Building_CityAuras(Type),
    TargetKind text not null,
    YieldType  text not null,
    ApplyTo    text not null,
    BaseAmount integer not null default 0,
    ScaleType  text not null,
    UseLog     integer not null default 0,
    EraScale   integer not null default 0,
    PRIMARY KEY (AuraType, TargetKind, YieldType)
);

CREATE TABLE IF NOT EXISTS BuildingCityAura_SourceModifiers (
    AuraType     text not null references Building_CityAuras(Type),
    Kind         text not null,
    TargetKind   text not null,
    BaseAmount   integer not null default 0,
    PerClaim     integer not null default 0,
    PerClaimRank integer not null default 0,
    PerEra       integer not null default 0,
    PerClaimEra  integer not null default 0,
    PRIMARY KEY (AuraType, Kind, TargetKind)
);

CREATE TABLE IF NOT EXISTS BuildingCityAura_TargetModifiers (
    AuraType         text not null references Building_CityAuras(Type),
    Kind             text not null,
    TargetKind       text not null,
    BaseAmount       integer not null default 0,
    PerClaim         integer not null default 0,
    PerEra           integer not null default 0,
    GarrisonBase     integer not null default 0,
    GarrisonPerEra   integer not null default 0,
    DefensePerLevel  integer not null default 0,
    PRIMARY KEY (AuraType, Kind, TargetKind)
);

CREATE TABLE IF NOT EXISTS CityStateRelationTiers (
    TierSet      text not null,
    Tier         text not null,
    MinInfluence integer not null,
    MaxInfluence integer not null,
    Priority     integer default 0,
    PRIMARY KEY (TierSet, Tier)
);

CREATE TABLE IF NOT EXISTS BuildingCityAura_TooltipLines (
    AuraType  text not null references Building_CityAuras(Type),
    Kind      text not null,
    TextKey   text not null default '',
    SortOrder integer not null default 0,
    PRIMARY KEY (AuraType, Kind)
);
