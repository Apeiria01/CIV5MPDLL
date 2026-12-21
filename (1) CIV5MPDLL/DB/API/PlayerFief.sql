-- Generic per-player fief/holding definitions.
-- State is stored in CvPlayer; this table only holds definitions and legacy
-- ScriptData key mappings.

CREATE TABLE IF NOT EXISTS PlayerFiefs (
    Type                   text primary key,
    CivType                text default null,
    MaxSlots               integer not null default 0,
    ValidateImprovementType text default null references Improvements(Type),
    RankLadder             text default null,
    MaintainRank           integer not null default 0
);

CREATE TABLE IF NOT EXISTS PlayerFief_LegacyKeys (
    FiefType     text not null references PlayerFiefs(Type),
    Kind         text not null,
    ScriptPrefix text not null,
    PRIMARY KEY (FiefType, Kind)
);
