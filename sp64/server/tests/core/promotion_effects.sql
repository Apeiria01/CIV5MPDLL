-- Test that ordinary promotions work without a single add-on unit.
-- Deliberately different parameters to catch accidental name or value checks.
INSERT INTO UnitPromotions_KillRewards(PromotionType, KilledUnitClassType, GrantedPromotionType) VALUES
('PROMOTION_SHOCK_1','UNITCLASS_SWORDSMAN','PROMOTION_COVER_1'),
('PROMOTION_SHOCK_1','UNITCLASS_SWORDSMAN','PROMOTION_MOBILITY'),
('PROMOTION_SHOCK_1','UNITCLASS_SPEARMAN','PROMOTION_EXTRA_SIGHT_I');
INSERT INTO UnitPromotions_Features(PromotionType, FeatureType, IgnoreFeatureCost, FirstAttackDamage)
VALUES ('PROMOTION_BLITZ','FEATURE_FOREST',1,62);
UPDATE UnitPromotions
SET ImprovementPillageGoldModifier=200, ImprovementPillageHeal=7,
    PillageExtraPlots=1, CityAttackPillagePlots=3,
    CityAttackSiegeTurns=3, SiegeCaptureRadius=2, SiegeCaptureDamage=17
WHERE Type='PROMOTION_MARCH';
UPDATE UnitPromotions
SET KeepBaseCombatOnUpgrade=1, LostWithUpgrade=0
WHERE Type='PROMOTION_BLITZ';
