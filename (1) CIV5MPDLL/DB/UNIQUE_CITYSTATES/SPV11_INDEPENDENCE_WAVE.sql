--==========================================================================================================================
-- Super Power V11: city-state alliance threshold ramp notification
--==========================================================================================================================
-- A dedicated notification type is needed so the right-side notification panel can
-- show the SPV11 icon instead of the generic notification artwork.
INSERT OR REPLACE INTO Notifications (NotificationType, Welcomeness, Urgent)
VALUES ('NOTIFICATION_SP_INDEPENDENCE_WAVE', 0, 0);

-- Icon atlas exported from SPV11IconAtlas256.psd (8x8 source tiles).
-- The notification panel uses the 80px variant; the other sizes are provided so the
-- same atlas can be reused by other UI at the standard icon sizes.
INSERT OR REPLACE INTO IconTextureAtlases (Atlas, IconSize, Filename, IconsPerRow, IconsPerColumn)
VALUES ('SPV11_ICON_ATLAS', 256, 'SPV11IconAtlas256.dds', '8', '8'),
       ('SPV11_ICON_ATLAS', 128, 'SPV11IconAtlas128.dds', '8', '8'),
       ('SPV11_ICON_ATLAS', 80,  'SPV11IconAtlas80.dds',  '8', '8'),
       ('SPV11_ICON_ATLAS', 64,  'SPV11IconAtlas64.dds',  '8', '8'),
       ('SPV11_ICON_ATLAS', 45,  'SPV11IconAtlas45.dds',  '8', '8');
