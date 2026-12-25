-- Generic player chronicle / progress-track tables.
-- MPDLL defines the schema and runtime state; mods supply track data and rows.

CREATE TABLE IF NOT EXISTS PlayerChronicles (
    Type                        text primary key,
    CivType                     text default null,
    LinkedPromotionRankCounter  text default null
);

CREATE TABLE IF NOT EXISTS PlayerChronicle_Counters (
    ChronicleType           text not null references PlayerChronicles(Type),
    CounterType             text not null,
    PointsTimes100          integer not null default 0,
    Cap                     integer not null default 0,
    OverflowPointsTimes100  integer not null default 0,
    SortOrder               integer not null default 0,
    Scoring                 integer not null default 1,
    NameKey                 text not null default '',
    UnitKey                 text not null default '',
    ArtKey                  text not null default '',
    GlyphKey                text not null default '',
    PRIMARY KEY (ChronicleType, CounterType)
);

CREATE TABLE IF NOT EXISTS PlayerChronicle_Tiers (
    ChronicleType   text not null references PlayerChronicles(Type),
    TierOrder       integer not null,
    PointsRequired  integer not null,
    NameKey         text default '',
    HistoryKey      text default '',
    PRIMARY KEY (ChronicleType, TierOrder)
);

CREATE TABLE IF NOT EXISTS PlayerChronicle_TierValues (
    ChronicleType text not null references PlayerChronicles(Type),
    TierOrder     integer not null,
    Key           text not null,
    Value         integer not null default 0,
    PRIMARY KEY (ChronicleType, TierOrder, Key)
);

CREATE TABLE IF NOT EXISTS PlayerChronicle_TierPolicies (
    ChronicleType text not null references PlayerChronicles(Type),
    TierOrder     integer not null,
    PolicyType    text not null references Policies(Type),
    PRIMARY KEY (ChronicleType, TierOrder)
);

CREATE TABLE IF NOT EXISTS PlayerChronicle_EventRules (
    ChronicleType        text not null references PlayerChronicles(Type),
    EventType            text not null,
    CounterType          text not null,
    Points               integer not null default 1,
    FilterType           text not null default '',
    FilterValue          text not null default '',
    ContextType          text not null default '',
    RequireHuman         boolean not null default 1,
    RequireActivePlayer  boolean not null default 1,
    LogEntry             boolean not null default 1,
    PRIMARY KEY (ChronicleType, EventType, CounterType, FilterType, FilterValue)
);

CREATE TABLE IF NOT EXISTS PlayerChronicle_SyncRules (
    ChronicleType text not null references PlayerChronicles(Type),
    Phase         text not null,
    RuleType      text not null,
    CounterType   text not null default '',
    LogEntry      boolean not null default 0,
    SortOrder     integer not null default 0,
    PRIMARY KEY (ChronicleType, Phase, RuleType, CounterType)
);
