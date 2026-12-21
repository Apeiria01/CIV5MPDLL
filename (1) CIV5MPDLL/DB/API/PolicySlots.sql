-- Generic policy-slot set tables.
-- A slot set chooses a small number of active policies from an option list and
-- stores the choice in C++ player state.

CREATE TABLE IF NOT EXISTS PolicySlotSets (
    Type          text primary key,
    ChronicleType text default null references PlayerChronicles(Type),
    BaseCapacity  integer not null default 0,
    MaxSlots      integer not null default 0
);

CREATE TABLE IF NOT EXISTS PolicySlotSet_Options (
    SetType      text not null references PolicySlotSets(Type),
    OptionIndex  integer not null,
    PolicyType   text not null references Policies(Type),
    UnlockTier   integer not null default 0,
    SortOrder    integer not null default 0,
    Passive      integer not null default 0,
    PRIMARY KEY (SetType, OptionIndex)
);

CREATE TABLE IF NOT EXISTS PolicySlotSet_Unlocks (
    SetType      text not null references PolicySlotSets(Type),
    UnlockOrder  integer not null,
    Kind         text not null,
    UnlockKey    text default '',
    Threshold    integer not null default 0,
    PRIMARY KEY (SetType, UnlockOrder)
);

CREATE TABLE IF NOT EXISTS PolicySlotSet_Baseline (
    SetType      text not null references PolicySlotSets(Type),
    SlotNumber   integer not null,
    OptionIndex  integer not null,
    RequiredTier integer not null default 0,
    PRIMARY KEY (SetType, SlotNumber)
);

CREATE TABLE IF NOT EXISTS PolicySlotSet_TurnEffects (
    SetType    text not null references PolicySlotSets(Type),
    PolicyType text not null references Policies(Type),
    EffectType text not null,
    YieldType  text not null default '',
    Value      integer not null default 0,
    PRIMARY KEY (SetType, PolicyType, EffectType, YieldType)
);

CREATE TABLE IF NOT EXISTS PolicySlotSet_PromotionSync (
    SetType        text not null references PolicySlotSets(Type),
    PolicyType     text not null references Policies(Type),
    PromotionType  text not null references UnitPromotions(Type),
    UnitCombatType text not null default '',
    PRIMARY KEY (SetType, PolicyType, PromotionType, UnitCombatType)
);

CREATE TABLE IF NOT EXISTS PolicySlotSet_LegacyKeys (
    SetType      text not null references PolicySlotSets(Type),
    Kind         text not null,
    ScriptPrefix text not null,
    PRIMARY KEY (SetType, Kind)
);
