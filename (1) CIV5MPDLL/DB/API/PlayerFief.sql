-- Generic per-player fief/holding definitions.
-- State is stored in CvPlayer; this table only holds definitions and legacy
-- ScriptData key mappings.

CREATE TABLE IF NOT EXISTS PlayerFiefs (
    Type                   text primary key,
    CivType                text default null,
    MaxSlots               integer not null default 0,
    ValidateImprovementType text default null references Improvements(Type),
    RankLadder             text default null,
    MaintainRank           integer not null default 0,
    ChronicleType          text default null references PlayerChronicles(Type),
    SecondaryRankLadder    text default null,
    EnfeoffRing            integer not null default 3,
    EnfeoffMaxGroups       integer not null default 2,
    EnfeoffMaxPerGroup     integer not null default 3,
    EnfeoffNoAdjacent      boolean not null default 1,
    RepairCost             integer not null default 0,
    RepairState            text not null default 'PILLAGED',
    StripState             text not null default 'LOST',
    AIEnfeoff              boolean not null default 0,
    AIRepair               boolean not null default 0,
    AIStrip                boolean not null default 0
);

CREATE TABLE IF NOT EXISTS PlayerFief_Slots (
    FiefType                text not null references PlayerFiefs(Type),
    Slot                    integer not null,
    UnlockNormalHouCount    integer not null default 0,
    RequiredUnitType        text default null references Units(Type),
    ForbiddenUnitType       text default null references Units(Type),
    RequiredMILRank         integer not null default 0,
    RequiredWURank          integer not null default 0,
    RequireAnyRank          boolean not null default 0,
    PRIMARY KEY (FiefType, Slot)
);

CREATE TABLE IF NOT EXISTS PlayerFief_Counties (
    FiefType    text not null references PlayerFiefs(Type),
    JunKey      text not null,
    SeatKey     text not null,
    CountyKey   text not null,
    IsSeat      boolean not null default 0,
    SortOrder   integer not null default 0,
    PRIMARY KEY (FiefType, CountyKey)
);

CREATE TABLE IF NOT EXISTS PlayerFief_SlotTitles (
    FiefType    text not null references PlayerFiefs(Type),
    Slot        integer not null,
    TitleIndex  integer not null,
    CountyKey   text not null,
    TitleKey    text not null default '',
    PRIMARY KEY (FiefType, Slot, TitleIndex)
);

CREATE TABLE IF NOT EXISTS PlayerFief_LegacyKeys (
    FiefType     text not null references PlayerFiefs(Type),
    Kind         text not null,
    ScriptPrefix text not null,
    PRIMARY KEY (FiefType, Kind)
);
