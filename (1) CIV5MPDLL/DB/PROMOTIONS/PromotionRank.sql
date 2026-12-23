-- Generic promotion rank / merit tables.
-- MPDLL only defines the schema; mods supply the ladder, rank, rule and cap rows.

CREATE TABLE IF NOT EXISTS PromotionRankLadders (
    ID                       integer primary key autoincrement,
    Type                     text not null unique,
    CivType                  text default null,
    ExclusiveGroup           text default null,
    GatePointsType           text default null,
    BlockPointsUntilRanked   integer default 0,
    BlockPurchaseIfOtherRank integer default 0,
    CombatOnly               integer default 0,
    ChronicleType            text not null default '',
    ChronicleLogKind         text not null default ''
);

CREATE TABLE IF NOT EXISTS UnitPromotions_Rank (
    PromotionType      text not null references UnitPromotions(Type),
    RankType           text not null references PromotionRankLadders(Type),
    RankOrder          integer not null,
    PointsRequired     integer default 0,
    PurchaseCost       integer default 0,
    GatePointsRequired integer default 0,
    Band               integer not null default 0,
    PRIMARY KEY (PromotionType, RankType),
    UNIQUE (RankType, RankOrder)
);

CREATE TABLE IF NOT EXISTS PromotionRankConversions (
    SourceLadderType text not null,
    SourceRankOrder  integer not null,
    TargetLadderType text not null,
    TargetRankOrder  integer not null,
    PRIMARY KEY (SourceLadderType, SourceRankOrder, TargetLadderType, TargetRankOrder)
);

CREATE TABLE IF NOT EXISTS PromotionRankCaps (
    LadderType    text not null,
    RankOrder     integer not null,
    GatePointsMin integer default 0,
    MaxCount      integer not null,
    PRIMARY KEY (LadderType, RankOrder, GatePointsMin)
);

CREATE TABLE IF NOT EXISTS PromotionRankBirths (
    UnitType   text not null references Units(Type),
    LadderType text not null,
    RankOrder  integer not null,
    PRIMARY KEY (UnitType, LadderType)
);

CREATE TABLE IF NOT EXISTS PromotionRankRules (
    Type        text primary key,
    LadderType  text default null,
    CivType     text default null,
    EventType   text not null,
    Role        text not null,
    Target      text not null default 'UNIT',
    CounterType text default null,
    BasePoints  integer default 0,
    Divisor     integer default 0,
    InputCap    integer default 0,
    CapPerEvent integer default 0,
    FormulaType text not null default '',
    ElitePoints integer not null default 0,
    Formula     text default null references LuaFormula(Type),
    Enabled     integer default 1
);
