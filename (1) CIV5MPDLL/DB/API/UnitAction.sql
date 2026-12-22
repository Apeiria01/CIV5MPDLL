-- Generic unit action definitions (human UI + AI share the same C++ implementation).
-- Mods supply rows; C++ handles validation, execution and AI use.

CREATE TABLE IF NOT EXISTS UnitActions (
    Type                     text primary key,
    ActionType               text not null default 'TELEPORT',
    NameKey                  text not null default '',
    TitleKey                 text not null default '',
    ToolTipKey               text not null default '',
    IconAtlas                text not null default '',
    PortraitIndex            integer not null default 0,
    RequiredPromotionType    text default null references UnitPromotions(Type),
    RequiredPolicyType       text default null references Policies(Type),
    Range                    integer not null default 0,
    RequireCityPlot          boolean not null default 0,
    RequireFriendlyTerritory boolean not null default 0,
    RequireFullMoves         boolean not null default 0,
    SetMovesZero             boolean not null default 0,
    AIUse                    boolean not null default 0,
    AIWeight                 integer not null default 0,
    AIRequiresWar            boolean not null default 0
);
