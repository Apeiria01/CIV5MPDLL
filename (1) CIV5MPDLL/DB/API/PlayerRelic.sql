-- Generic per-player relic/treasure collection tables.
-- State is stored in CvPlayer; these tables hold the item/building/theme rules.

CREATE TABLE IF NOT EXISTS PlayerRelics (
    Type             text primary key,
    CivType          text default null,
    ChronicleType    text default null references PlayerChronicles(Type),
    CounterType      text default null,
    LegacyMaskPrefix text default ''
);

CREATE TABLE IF NOT EXISTS PlayerRelic_Items (
    RelicType     text not null references PlayerRelics(Type),
    ItemType      text not null,
    SortOrder     integer not null default 0,
    ThemeType     text default '',
    BuildingType  text references Buildings(Type),
    SlotIndex     integer not null default 0,
    GreatWorkType text references GreatWorks(Type),
    CreatorKey    text not null default '',
    PRIMARY KEY (RelicType, ItemType)
);

CREATE TABLE IF NOT EXISTS PlayerRelic_Themes (
    RelicType      text not null references PlayerRelics(Type),
    ThemeType      text not null,
    SortOrder      integer not null default 0,
    NameKey        text default '',
    DescriptionKey text default '',
    Culture        integer not null default 0,
    EngineTheming  boolean not null default 0,
    PRIMARY KEY (RelicType, ThemeType)
);

CREATE TABLE IF NOT EXISTS PlayerRelic_Yields (
    RelicType  text not null references PlayerRelics(Type),
    Scope      text not null,
    ApplyTo    text not null default 'PLAYER',
    YieldType  text not null references Yields(Type),
    Value      integer not null default 0,
    PRIMARY KEY (RelicType, Scope, ApplyTo, YieldType)
);

CREATE TABLE IF NOT EXISTS PlayerRelic_Effects (
    RelicType                    text not null references PlayerRelics(Type),
    Scope                        text not null,
    ExtraHappiness               integer not null default 0,
    GreatPeopleRateModifier      integer not null default 0,
    BuildingClassTourismModifier integer not null default 0,
    PRIMARY KEY (RelicType, Scope)
);
