INSERT INTO Defines(Name, Value) VALUES('ORIGINAL_CAPITAL_MODMAX', 10);
INSERT INTO Defines(Name, Value) VALUES('BONUS_PER_ADJACENT_FRIEND_RANGED', 0);

INSERT INTO Defines(Name, Value) VALUES('HEALTH_DISEASE_CONNECTION_MOD', 10);
INSERT INTO Defines(Name, Value) VALUES('HEALTH_DISEASE_TRADE_MOD',10);
INSERT INTO Defines(Name, Value) VALUES('FRESH_WATER_HEALTH_YIELD', 2);
INSERT INTO Defines(Name, Value) VALUES('AI_CITIZEN_VALUE_HEALTH', 7);

INSERT INTO Defines(Name, Value) VALUES('VERY_UNHAPPY_DISEASE_PENALTY_PER_UNHAPPY', 2);
INSERT INTO Defines(Name, Value) VALUES('VERY_UNHAPPY_MAX_DISEASE_PENALTY', 100);
INSERT INTO Defines(Name, Value) VALUES('VERY_UNHAPPY_CRIME_PENALTY_PER_UNHAPPY', 2);
INSERT INTO Defines(Name, Value) VALUES('VERY_UNHAPPY_MAX_CRIME_PENALTY', 100);

INSERT INTO Defines(Name, Value) VALUES('CITY_CRIME_SPY_YIELD', 6);
INSERT INTO Defines(Name, Value) VALUES('CITY_CRIME_OPINION_REVOLUTIONARY_WAVE_YIELD', 10);
INSERT INTO Defines(Name, Value) VALUES('CITY_CRIME_OPINION_CIVIL_RESISTANCE_YIELD', 4);
INSERT INTO Defines(Name, Value) VALUES('CITY_CRIME_OPINION_DISSIDENTS_YIELD', 1);
INSERT INTO Defines(Name, Value) VALUES('CITY_CRIME_GOLDEN_AGE_YIELD',-10);
INSERT INTO Defines(Name, Value) VALUES('CITY_LOYALTY_GOLDEN_AGE_YIELD', -10);

-- Spy points system: threshold progression (base 100, +50 per spy)
INSERT INTO Defines(Name, Value) VALUES('SPY_POINTS_THRESHOLD_BASE', 100);
INSERT INTO Defines(Name, Value) VALUES('SPY_POINTS_THRESHOLD_INCREASE', 50);

alter table Features add PseudoNaturalWonder integer default 0;
alter table Features add Volcano boolean default 0;

alter table HandicapInfos add StrategicResourceMod integer default 100;
alter table HandicapInfos add StrategicResourceModPerEra integer default 0;
-- If AIFirstProphetPercent is positive, it overrides AITrainPercent on AI's First Prophet Cost
alter table HandicapInfos add AIFirstProphetPercent integer default 0;

alter table Worlds add ExtraCityDistance integer default 0;
create table World_HandicapExtraAIStartingUnit (
    WorldType text references Worlds(Type),
    HandicapType text references HandicapInfos(Type),
    ExtraAIStartingUnit integer default 0
);

alter table GameSpeeds add FreePromotion text references UnitPromotions(Type);
alter table GameSpeeds add SetterExtraPercent integer default 0;

alter table Processes add DefenseValue integer default 0;

alter table Projects add FreePromotion text references UnitPromotions(Type);
alter table Projects add NoBroadcast boolean default 0;
alter table Projects add PolicyBranchPrereq text references PolicyBranchTypes(Type);
create table Project_PolicyNeeded (
    ProjectType text references Projects(Type),
    PolicyType text references Policies(Type)
);

alter table Builds add ObsoleteTech text default null;
create table Build_ResourceRemove (
    BuildType text references Builds(Type),
    ResourceType text references Resources(Type)
);

-- Build action modifies plot terrain (e.g., land reclamation/canal building)
-- Empty/NULL TerrainType means this build does not involve terrain modification
create table Build_TerrainChange (
    BuildType text references Builds(Type),
    TerrainType text references Terrains(Type)
);

-- Terrains where the build action is allowed (whitelist)
-- When records exist, the build is only available on listed terrains; unrestricted when no records
create table Build_ValidTerrains (
    BuildType text references Builds(Type),
    TerrainType text references Terrains(Type)
);

-- Build action requires adjacent terrain (at least one match among 6 adjacent plots)
-- When records exist, the requirement must be met; unrestricted when no records
create table Build_AdjacentTerrainRequired (
    BuildType text references Builds(Type),
    TerrainType text references Terrains(Type)
);

-- Tech-triggered automatic building upgrade rules.
-- One UpgradeGroup upgrades at most once per city; SPriority decides which old
-- building is reported when several are present (lower = higher priority).
-- Human players always upgrade; AI players follow HandicapInfos.AIAutoBuildingUpgrade.
create table Building_AutoUpgrade (
    TechType text NOT NULL references Technologies(Type),
    UpgradeGroup text NOT NULL,
    OldBuildingClass text NOT NULL references BuildingClasses(Type),
    NewBuildingClass text NOT NULL references BuildingClasses(Type),
    SPriority integer NOT NULL default 0
);

-- 1 = AI players on this handicap also run the automatic building upgrade.
-- Human players are unaffected by this column.
alter table HandicapInfos add AIAutoBuildingUpgrade boolean default 0;

-- Turns before the same (target major, city-state) pair can be denounced again with aid points.
INSERT INTO Defines(Name, Value) VALUES('SP_AID_POINT_DENOUNCE_COOLDOWN', 20);
-- How many city-states the AI may pay to denounce the same target in one turn (0 = no limit).
INSERT INTO Defines(Name, Value) VALUES('SP_AID_POINT_DENOUNCE_MAX_POOLS_PER_TURN', 0);
-- The AI stops routine denouncements of a player whom this many city-states denounced within the
-- cooldown, whoever paid (0 = 3, negative = no routine denouncements).
INSERT INTO Defines(Name, Value) VALUES('SP_AID_POINT_DENOUNCE_TARGET_LIMIT', 3);
-- Extra gold (percent) both sides' international trade routes earn while a Trade Agreement runs.
INSERT INTO Defines(Name, Value) VALUES('TRADE_AGREEMENT_ROUTE_GOLD_PERCENT', 20);


-- Global percent modifier on every city's local-happiness cap:
-- LocalHappinessCap = population * (100 + Policy + Building + Trait) / 100.
-- Policies and traits apply once; each building copy applies once empire-wide.
alter table Policies add LocalHappinessCapModifier integer default 0;
alter table Buildings add LocalHappinessCapModifier integer default 0;
alter table Traits add LocalHappinessCapModifier integer default 0;

-- Building-local unrest modifiers in percent. Negative values lower that city's unrest,
-- clamped at -100 so an effect can remove a category but never create happiness.
alter table Buildings add ReligiousUnrestModifier integer default 0;
alter table Buildings add ClassDivideUnrestModifier integer default 0;
alter table Buildings add EthnicConflictUnrestModifier integer default 0;

-- Barbarian kings: a barbarian camp can turn into a city with a king. The table is empty here, and a mod that wants kings
-- adds one row for each. Every king appears at most once per game, so there are never more barbarian cities than kings.
CREATE TABLE IF NOT EXISTS BarbarianKings (
    ID integer primary key autoincrement,
    Type text NOT NULL UNIQUE,
    UnitType text NOT NULL references Units(Type),
    -- First unit class of his line. While barbarians own him he is as strong as the best unit of the line they know, and
    -- never weaker than his own unit row. Empty = always the strength in his unit row.
    LineUnitClassType text default NULL references UnitClasses(Type),
    -- Name of his city. Empty = a random barbarian city name.
    CityName text default NULL,
    -- How likely he is, compared with the other kings, at an inland and at a coastal camp.
    LandWeight integer NOT NULL default 0,
    SeaWeight integer NOT NULL default 0
);

-- Buildings every barbarian city starts with.
CREATE TABLE IF NOT EXISTS BarbarianCity_FreeBuildings (
    BuildingType text NOT NULL references Buildings(Type)
);

-- Buildings that plunder can bring to a king's city, see BARBARIAN_TRIBE_RAGING_PLUNDER. A city gets the cheapest one that it could build.
CREATE TABLE IF NOT EXISTS BarbarianCity_PlunderBuildings (
    BuildingType text NOT NULL references Buildings(Type)
);

-- How likely the cities of a king train units of a class, in percent of the usual chance: 200 = twice as likely, 0 = never. A class
-- without a row has 100. The cities decide between ships and land units first, so this only shifts the choice among the one or the other.
CREATE TABLE IF NOT EXISTS BarbarianKing_UnitClassWeights (
    KingType text NOT NULL references BarbarianKings(Type),
    UnitClassType text NOT NULL references UnitClasses(Type),
    Percent integer NOT NULL default 100
);

-- Combat strength in percent that all units have against barbarians with the game option Raging Barbarians (25 in the original game).
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_RAGING_COMBAT_MODIFIER', 25);

-- Both are scaled by the game speed's ConstructPercent: the first turn with a barbarian city, and the chance per camp and turn.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_CITY_START_TURN', 10);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_CITY_CHANCE_PERCENT', 1);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_CITY_POPULATION', 3);
-- Their cities train troops this much faster, in percent, on top of the discount that computer players have on the difficulty level
-- (HandicapInfos.AITrainPercent and AIPerEraModifier), and so much more for each era that barbarians have reached.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_CITY_UNIT_PRODUCTION_MODIFIER', 200);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_CITY_UNIT_PRODUCTION_MODIFIER_PER_ERA', 0);
-- A king attacks enemies this close to his city.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_KING_LEASH', 3);
-- HP that his troops regain each turn in or next to one of their cities, and next to him. They heal nowhere else.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_KING_CITY_HEAL', 10);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_KING_TROOP_HEAL', 10);
-- He leads his troops if he has this percentage of his HP, and leaves the front at the other one.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_KING_HEALTH_PERCENT', 75);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_KING_RETREAT_PERCENT', 50);
-- 1 = wild kings gain experience in every fight and choose promotions like computer players do. Other barbarians never gain any.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_KING_GAINS_EXPERIENCE', 0);
-- 1 = rules for barbarians who have land and cities. They pay nothing for units, choose no pantheon or ideology, have no original capital
-- and are not killed with their last city. Capitals that they hold still count for a conquest victory, and nobody frees a city that they
-- founded. They may enter their own land early, and scripts do not clear away the units of a city that changes hands. New barbarian units
-- learn at the normal rate, a unit that they capture keeps its experience, and theirs does not count for Great Generals.
-- 0 = only in games with kings, where these rules always apply. Elsewhere barbarians are treated as before.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_EMPIRE_RULES', 0);

-- The units that a king's city trains are his tribe. It trains nothing while they are this many, wherever they are.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_MAX_UNITS', 20);
-- So many of them are ships if the city is on the coast: for a king on land, and for a king at sea.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_SHIP_PERCENT_LAND', 25);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_SHIP_PERCENT_SEA', 75);
-- So many of them always stay by each of their cities, and fight enemies this close to it.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_GUARDS', 2);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_GUARD_RANGE', 5);
-- They can take cities, unlike other barbarians. Combat strength in percent when they attack one.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_CITY_ATTACK_MODIFIER', 200);
-- Their ships and kings at sea get this percentage of it, with what the difficulty level adds. City bonuses of their own always count.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_CITY_ATTACK_SHIP_PERCENT', 100);
-- What the difficulty level adds to BARBARIAN_TRIBE_MAX_UNITS and to BARBARIAN_TRIBE_CITY_ATTACK_MODIFIER. Can be negative.
ALTER TABLE HandicapInfos ADD BarbarianTribeMaxUnitsChange INTEGER DEFAULT 0;
ALTER TABLE HandicapInfos ADD BarbarianTribeCityAttackChange INTEGER DEFAULT 0;
-- They burn a city that they take. Each makes them stronger for good: combat strength in percent and HP. This works for so many cities.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_BURN_STRENGTH', 20);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_BURN_HIT_POINTS', 20);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_BURN_MAX_LEVEL', 5);
-- 1 = with the game option Raging Barbarians they keep every city that they take and train troops there. The two bonuses above then count
-- the cities that they hold instead of those that they burned, and whoever defeats the king gets all his cities.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_RAGING_KEEPS_CITIES', 0);
-- In such a game so many of them stay by each city that they took, and BARBARIAN_TRIBE_GUARDS only by the king's own.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_HELD_GUARDS', 1);
-- With the same game option a military unit that a tribe kills joins it with this chance in percent (0 = never), and with this percentage
-- of its HP. Not aircraft, embarked units, those that cannot move or that are used up in their attack, and kings.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_RAGING_TURNCOAT_CHANCE', 0);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_TURNCOAT_HEALTH_PERCENT', 50);
-- 1 = it only joins while the tribe has fewer units than BARBARIAN_TRIBE_MAX_UNITS with what the level adds. 0 = always.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_TURNCOAT_WITHIN_LIMIT', 0);
-- They hold the original capital of a civilization, and train troops there. Combat strength in percent against its founder meanwhile.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_CAPITAL_MODIFIER', 50);
-- Units that join them for each city that they take, and for the first improvement or trade route that they pillage in a turn.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_CITY_UNITS', 1);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_PILLAGE_UNITS', 1);
-- 1 = with the game option Raging Barbarians the first plunder of a turn also brings one of their cities an improvement and a building
-- from BarbarianCity_PlunderBuildings, even if the tribe has all its units, and every plunder heals them (the numbers below).
-- When no tile is left to improve, the city claims one that nobody owns instead. Whoever defeats the king or takes his first city gets his
-- cities with all the buildings of that table.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_RAGING_PLUNDER', 0);
-- HP for the unit that plunders, not less than PILLAGE_HEAL_AMOUNT for an improvement, and for each other one of its tribe this close to it.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_PLUNDER_HEAL', 50);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_PLUNDER_TROOP_HEAL', 25);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_PLUNDER_HEAL_RANGE', 2);
-- 1 = the improvement is of the pillaged kind if that fits a tile of the city, 0 = always a random one.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_PLUNDER_SAME_IMPROVEMENT', 1);

-- Their campaigns. Turns are scaled by the game speed's ConstructPercent.
-- They meet this far from a city, and wait there for the others at most so many turns once half of them have come.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_MEETING_DISTANCE', 4);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_MEETING_TURNS', 3);
-- They leave the front at this percentage of their HP, and return to it at the other one if their king can heal them.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_RETREAT_PERCENT', 35);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_RETURN_PERCENT', 70);
-- Turns between two campaigns, unless they hold the original capital of a civilization.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_TRIBE_PAUSE_TURNS', 5);

-- Raids: at least so many units pillage the land around a city that is this close to one of theirs. They go home after so many turns, or
-- when they have lost this percentage of their strength.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_RAID_RANGE', 12);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_RAID_MIN_UNITS', 5);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_RAID_TURNS', 10);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_RAID_LOSS_PERCENT', 50);
-- What counts as the land around a city, also for its defenders.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_RAID_DEFENSE_RANGE', 3);

-- Invasions: at least so many units take one city after another, if they can expect the first to fall after a siege of so many turns.
-- The next one is this close to one of their own or to their king. If there is none to begin with, they go as far as the second range.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_INVASION_RANGE', 20);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_INVASION_FAR_RANGE', 40);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_INVASION_MIN_UNITS', 8);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_INVASION_SIEGE_TURNS', 8);
-- They do not give up for so many turns, which begin again with every city that they take, until fewer than so many units are left.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_INVASION_COMMIT_TURNS', 20);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_INVASION_RETREAT_UNITS', 3);
-- New troops follow them in groups of at least this many.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_INVASION_REINFORCEMENTS', 3);
-- Each tribe looks for a city of its own first, but if there is none, so many on land and so many at sea go for the same one.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_INVASION_TRIBES_PER_CITY', 2);
-- City-states are worth more to a tribe than civilizations, in percent: what it costs to take or raid one of their cities, in turns and
-- the like, is divided by this. At 150 a city-state's city that would fall in 9 turns counts as one of a civilization that falls in 6.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_INVASION_MINOR_PERCENT', 150);

-- 1 = computer players plan sieges of the cities that kings hold, as they do in a war against a civilization, if they know the city and can
-- spare the troops. 0 = their units only attack such a city when they happen to see it.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_SIEGES', 0);
-- 1 = they also sail to cities that they cannot walk to. 0 = only sieges over land, where the troops walk all the way.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_SIEGE_BY_SEA', 0);
-- Tiles from one of their own cities to the target.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_SIEGE_RANGE', 20);
-- They go if their army is this strong compared to what they see of the defense, in percent, and turn back below the second number.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_SIEGE_STRENGTH_PERCENT', 150);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_SIEGE_RETREAT_PERCENT', 75);
-- An army that has not reached the city after so many turns goes home.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_SIEGE_MAX_TURNS', 30);
-- What a city is worth to them, in percent of an ordinary one: the king's own, and so much more for each other city that he holds and
-- would lose with it.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_SIEGE_KING_PERCENT', 200);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_SIEGE_EMPIRE_PERCENT', 100);
-- One that is this close to a city of theirs is a threat, and its value is multiplied by this percentage.
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_SIEGE_THREAT_RANGE', 8);
INSERT INTO Defines(Name, Value) VALUES('BARBARIAN_SIEGE_THREAT_PERCENT', 150);

-- What kings can do. Nothing here is limited to them.
-- Base combat strength grows by this percentage of the summed base strength of all visible enemy units within this range.
ALTER TABLE UnitPromotions ADD NearbyEnemyStrengthPercent INTEGER DEFAULT 0;
ALTER TABLE UnitPromotions ADD NearbyEnemyStrengthRange INTEGER DEFAULT 0;
-- Base ranged strength is at least this percentage of base combat strength. Needs a RangeChange to shoot with.
ALTER TABLE UnitPromotions ADD RangedStrengthFromCombatPercent INTEGER DEFAULT 0;
-- After every tile moved, a random enemy unit next to the unit takes this percentage of its ranged damage.
ALTER TABLE UnitPromotions ADD MoveShotDamagePercent INTEGER DEFAULT 0;
-- Each promotion can teach one or more permanent promotions on defeating a particular unit class.
-- Unique replacements share their class. A reward already on the winner is not awarded a second time.
CREATE TABLE IF NOT EXISTS UnitPromotions_KillRewards (
    PromotionType TEXT NOT NULL REFERENCES UnitPromotions(Type),
    KilledUnitClassType TEXT NOT NULL REFERENCES UnitClasses(Type),
    GrantedPromotionType TEXT NOT NULL REFERENCES UnitPromotions(Type)
);
-- A multi-column PRIMARY KEY is not portable through the MPMP Maker XML exporter.
CREATE UNIQUE INDEX IF NOT EXISTS UnitPromotions_KillRewards_Key
    ON UnitPromotions_KillRewards(PromotionType, KilledUnitClassType, GrantedPromotionType);
-- Extra percent gold and flat HP for improvements. Pillaging a route alone never pays these bonuses.
ALTER TABLE UnitPromotions ADD ImprovementPillageGoldModifier INTEGER DEFAULT 0;
ALTER TABLE UnitPromotions ADD ImprovementPillageHeal INTEGER DEFAULT 0;
-- Pillage random additional improvements worked by the target city, without triggering further raids.
ALTER TABLE UnitPromotions ADD CityAttackPillagePlots INTEGER DEFAULT 0;
ALTER TABLE UnitPromotions ADD PillageExtraPlots INTEGER DEFAULT 0;
-- Damaging a city prevents healing and causes resistance for this many defending city turns.
-- On conquest by that attacker during the siege, hit military units of the previous owner within the radius.
ALTER TABLE UnitPromotions ADD CityAttackSiegeTurns INTEGER DEFAULT 0;
ALTER TABLE UnitPromotions ADD SiegeCaptureRadius INTEGER DEFAULT 0;
ALTER TABLE UnitPromotions ADD SiegeCaptureDamage INTEGER DEFAULT 0;
-- A fortress, that is a unit bound to the improvement on this tile, regains this many HP each turn while the unit is in it.
ALTER TABLE UnitPromotions ADD GarrisonedFortHeal INTEGER DEFAULT 0;
-- Never disbanded for lack of gold or by a computer player who has better units, and scripts cannot remove it while it is upgraded.
ALTER TABLE UnitPromotions ADD NoAutoDisband BOOLEAN DEFAULT 0;
-- When this promotion survives an upgrade, retain any higher base strength.
-- Ranged strength carries over only if the new unit has a ranged attack.
ALTER TABLE UnitPromotions ADD KeepBaseCombatOnUpgrade BOOLEAN DEFAULT 0;

-- Pay the underlying terrain cost, still respecting hills, rivers, roads and zones of control.
ALTER TABLE UnitPromotions_Features ADD IgnoreFeatureCost BOOLEAN DEFAULT 0;
-- Extra damage on the first attack of the turn if launched from this feature.
ALTER TABLE UnitPromotions_Features ADD FirstAttackDamage INTEGER DEFAULT 0;

-- The improvement can also be built on unowned land and on the land of enemies.
ALTER TABLE Builds ADD OutsideBorders BOOLEAN DEFAULT 0;
-- The builder receives this promotion, and cannot use the build again while he has it.
ALTER TABLE Builds ADD CooldownPromotionType TEXT DEFAULT NULL;
-- A unit of this class appears with the improvement, unless a unit bound to the improvement is already there.
ALTER TABLE Builds ADD GarrisonUnitClassType TEXT DEFAULT NULL;
