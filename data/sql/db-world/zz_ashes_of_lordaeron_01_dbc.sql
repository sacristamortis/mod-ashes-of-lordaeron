-- The Ashes of Lordaeron (mod-ashes-of-lordaeron) - three items of the original game
-- Generated for AzerothCore 3.3.5a world databases. Applied automatically by the AzerothCore
-- database updater (modules). Safe to re-run: every owned row is deleted by key and re-inserted.
-- License: AGPL-3.0. Contains story text (spoilers).

DELETE FROM `item_dbc` WHERE (`ID`) IN (('20131'),('20207'),('20210'));
INSERT INTO `item_dbc` (`ID`,`ClassID`,`SubclassID`,`Sound_Override_Subclassid`,`Material`,`DisplayInfoID`,`InventoryType`,`SheatheType`) VALUES
('20131','4','0','-1','7','32694','19','0'),
('20207','4','3','-1','6','34394','6','0'),
('20210','4','3','-1','6','34395','8','0');
