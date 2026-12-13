-- Local unrest that eats into a city's own happiness.
-- 1) RELIGIOUS_UNREST_PERCENT: a city with a majority religion charges PERCENT of
--    (foreign followers x foreign religions).
-- 2) CLASS_DIVIDE_UNREST_PERCENT_PER_ERA: PERCENT x era of
--    (non-specialists x specialists / population).
-- 3) UNEMPLOYMENT_UNREST_PERCENT: PERCENT of the city's unemployed citizens (the
--    default citizen specialists with no plot or slot), so 100 = one unhappiness each.
-- All default to 0 (mechanic off); a mod raises them in its own SQL.
INSERT INTO Defines(Name, Value) VALUES('RELIGIOUS_UNREST_PERCENT', 0);
INSERT INTO Defines(Name, Value) VALUES('CLASS_DIVIDE_UNREST_PERCENT_PER_ERA', 0);
INSERT INTO Defines(Name, Value) VALUES('UNEMPLOYMENT_UNREST_PERCENT', 0);
