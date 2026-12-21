-- Generic city-aura range and city-state relation tier tables.
-- Mods provide the named aura/tier data; MPDLL exposes the C++/Lua lookup API.

CREATE TABLE IF NOT EXISTS CityAuraRanges (
    Type      text primary key,
    BaseRange integer not null default 0
);

CREATE TABLE IF NOT EXISTS Policy_CityAuraRange (
    PolicyType  text not null references Policies(Type),
    AuraType    text not null references CityAuraRanges(Type),
    RangeChange integer not null default 0,
    PRIMARY KEY (PolicyType, AuraType)
);

CREATE TABLE IF NOT EXISTS CityStateRelationTiers (
    TierSet      text not null,
    Tier         text not null,
    MinInfluence integer not null,
    MaxInfluence integer not null,
    Priority     integer default 0,
    PRIMARY KEY (TierSet, Tier)
);
