--==========================================================================================================================
-- Super Power V11: city-state denouncement notifications
--==========================================================================================================================
-- Dedicated notification types so the right-side notification panel can show era- and
-- role-specific artwork. EARLY = Ancient/Classical/Medieval, MID = Renaissance/Industrial/
-- Electric, LATE = after the Electric era. OTHERS = the reader is not the denounced target,
-- SELF = the reader is the denounced target.
-- The SPV11_ICON_ATLAS rows are registered by SPV11_INDEPENDENCE_WAVE.sql.
INSERT OR REPLACE INTO Notifications (NotificationType, Welcomeness, Urgent)
VALUES ('NOTIFICATION_SP_CITY_STATE_DENOUNCE_EARLY_OTHERS', 0, 0),
       ('NOTIFICATION_SP_CITY_STATE_DENOUNCE_EARLY_SELF', 0, 0),
       ('NOTIFICATION_SP_CITY_STATE_DENOUNCE_MID_OTHERS', 0, 0),
       ('NOTIFICATION_SP_CITY_STATE_DENOUNCE_MID_SELF', 0, 0),
       ('NOTIFICATION_SP_CITY_STATE_DENOUNCE_LATE_OTHERS', 0, 0),
       ('NOTIFICATION_SP_CITY_STATE_DENOUNCE_LATE_SELF', 0, 0);
