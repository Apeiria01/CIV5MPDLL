-- Local unrest that eats into a city's own happiness.
-- 1) RELIGIOUS_UNREST_PERCENT: a city with a majority religion charges PERCENT of
--    (foreign followers x foreign religions).
-- 2) CLASS_DIVIDE_UNREST_PERCENT_PER_ERA: PERCENT x era of
--    (non-specialists x specialists / population).
-- 3) UNEMPLOYMENT_UNREST_PERCENT: PERCENT of the city's unemployed citizens (the
--    default citizen specialists with no plot or slot), so 100 = one unhappiness each.
-- 4) ETHNIC_CONFLICT_UNREST_PERCENT: PERCENT of (recent international immigrants x city
--    population), charged for ETHNIC_CONFLICT_UNREST_TURNS turns after each arrival.
-- The percents default to 0 (mechanic off) and the duration to 15 turns; a mod raises
-- them in its own SQL.
INSERT INTO Defines(Name, Value) VALUES('RELIGIOUS_UNREST_PERCENT', 0);
INSERT INTO Defines(Name, Value) VALUES('CLASS_DIVIDE_UNREST_PERCENT_PER_ERA', 0);
INSERT INTO Defines(Name, Value) VALUES('UNEMPLOYMENT_UNREST_PERCENT', 0);
INSERT INTO Defines(Name, Value) VALUES('ETHNIC_CONFLICT_UNREST_PERCENT', 0);
INSERT INTO Defines(Name, Value) VALUES('ETHNIC_CONFLICT_UNREST_TURNS', 15);
