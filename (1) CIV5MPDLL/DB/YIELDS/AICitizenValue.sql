-- SP_NEW_AI_CITIZEN_VALUE: infrastructure only. The AI's value of one point of a Yield is read
-- from Yields.DefaultValue instead of the AI_CITIZEN_VALUE_* Defines, and
-- Yields.ValueChangeWhenUnhappyMod holds the percent of that value kept while the owner is unhappy.
-- The columns default to 0, so loading MPDLL alone leaves the classic estimate and the Defines in
-- charge; a mod fills the rows and switches SP_NEW_AI_CITIZEN_VALUE on.
ALTER TABLE Yields ADD DefaultValue INTEGER DEFAULT 0;
ALTER TABLE Yields ADD ValueChangeWhenUnhappyMod INTEGER DEFAULT 0;
