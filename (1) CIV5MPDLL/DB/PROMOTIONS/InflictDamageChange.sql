alter table UnitPromotions add AttackInflictDamageChange integer default 0;
alter table UnitPromotions add AttackInflictDamageChangeMaxHPPercent integer default 0;

alter table UnitPromotions add DefenseInflictDamageChange integer default 0;
alter table UnitPromotions add DefenseInflictDamageChangeMaxHPPercent integer default 0;

alter table UnitPromotions add SiegeInflictDamageChange integer default 0;
alter table UnitPromotions add SiegeInflictDamageChangeMaxHPPercent integer default 0;

alter table UnitPromotions add OutsideFriendlyLandsInflictDamageChange integer default 0;
alter table UnitPromotions add OutsideFriendlyLandsInflictDamageBonusFromPromotion text default null;
alter table UnitPromotions add OutsideFriendlyLandsInflictDamageBonusPercent integer default 0;
alter table UnitPromotions add FortifyTurnsInflictDamageChange integer default 0;
alter table UnitPromotions add FortifyTurnsInflictDamageChangeMax integer default 0;

CREATE TABLE IF NOT EXISTS UnitPromotions_BuildingInflictDamage (
    PromotionType text not null references UnitPromotions(Type),
    BuildingType text not null references Buildings(Type),
    DamagePerBuilding integer default 1,
    MaxDamage integer default 0,
    PRIMARY KEY (PromotionType, BuildingType)
);

alter table UnitPromotions add OriginalCapitalDamageFix integer default 0;
alter table UnitPromotions add OriginalCapitalSpecialDamageFix integer default 0;

alter table UnitPromotions add FixDamagePerPromotionMod integer default 0;
alter table UnitPromotions add FixReducePerPromotionMod integer default 0;

alter table UnitPromotions add MeleeAttackCityReduceDamage integer default 0;
alter table UnitPromotions add MeleeAttackUnitReduceDamage integer default 0;
