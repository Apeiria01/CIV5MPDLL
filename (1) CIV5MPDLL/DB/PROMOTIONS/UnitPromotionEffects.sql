-- Generic promotion trigger and turn effects.
-- Single-value triggers are columns on UnitPromotions; multi-row effects live
-- in the two UnitPromotions_* child tables below.

alter table UnitPromotions add UnitCreatedTargetPromotion text default null references UnitPromotions(Type);
alter table UnitPromotions add UnitCreatedRequireUnitClass text default null references UnitClasses(Type);
alter table UnitPromotions add UnitCreatedCombatStrengthChange integer default 0;
alter table UnitPromotions add UnitCreatedRangedCombatStrengthChange integer default 0;

alter table UnitPromotions add TeamMeetRequireUnitClass text default null references UnitClasses(Type);
alter table UnitPromotions add TeamMeetCombatStrengthChange integer default 0;
alter table UnitPromotions add TeamMeetRangedCombatStrengthChange integer default 0;

alter table UnitPromotions add RangeAttackNonEnemyTargets boolean default 0;
alter table UnitPromotions add RangeAttackNonLethal boolean default 0;
alter table UnitPromotions add RangeAttackExperiencePerHit integer default 0;
alter table UnitPromotions add RangeAttackYieldType text default null references Yields(Type);
alter table UnitPromotions add RangeAttackYieldFormula text default null references LuaFormula(Type);
alter table UnitPromotions add RangeAttackYieldScale text not null default '';

alter table UnitPromotions add CanRebaseAnyOwnedCity boolean default 0;
alter table UnitPromotions add RestoreMovesOnRebase boolean default 0;

alter table UnitPromotions add UnitNameKey text default '';
alter table UnitPromotions add UnitNameExcludeUnitType text default null references Units(Type);
alter table UnitPromotions add UnitNamePriority integer default 0;

create table UnitPromotions_ImprovementTurnEffects (
    PromotionType text references UnitPromotions(Type),
    ImprovementType text references Improvements(Type),
    EffectType text default '',
    YieldType text references Yields(Type),
    BaseStat text default 'FIXED',
    Divisor integer default 1,
    Value integer default 0,
    Formula text references LuaFormula(Type)
);

create table UnitPromotions_BattleEffects (
    PromotionType text references UnitPromotions(Type),
    Trigger text not null default 'ATTACKER' check (Trigger in ('ATTACKER', 'DEFENDER')),
    BattleType text references BattleTypes(Type),
    RequireNotCity boolean default 0,
    SetOpponentMoves integer default -1,
    HealSelf integer default -1,
    AddMoves integer default -1,
    OverflowResearchScale text not null default '',
    OverflowResearchFormula text references LuaFormula(Type)
);
