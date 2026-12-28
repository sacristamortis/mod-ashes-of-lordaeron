-- The Ashes of Lordaeron (mod-ashes-of-lordaeron) - the Forsaken Paladin
-- Generated for AzerothCore 3.3.5a world databases. Applied automatically by the AzerothCore
-- database updater (modules). Safe to re-run: every owned row is deleted by key and re-inserted.
-- License: AGPL-3.0. Contains story text (spoilers).

-- The Forsaken Paladin
DELETE FROM `playercreateinfo` WHERE (`race`,`class`) IN (('5','2'));
INSERT INTO `playercreateinfo` (`race`,`class`,`map`,`zone`,`position_x`,`position_y`,`position_z`,`orientation`) VALUES
('5','2','0','85','1676.71','1678.31','121.67','2.70526');
DELETE FROM `playercreateinfo_action` WHERE (`race`,`class`,`button`) IN (('5','2','0'),('5','2','1'),('5','2','2'),('5','2','3'));
INSERT INTO `playercreateinfo_action` (`race`,`class`,`button`,`action`,`type`) VALUES
('5','2','0','6603','0'),
('5','2','1','21084','0'),
('5','2','2','635','0'),
('5','2','3','20577','0');

-- Forsaken Hunter, Human Hunter and Night Elf Mage of earlier versions are taken out (5.1.0).
DELETE FROM `playercreateinfo` WHERE (`race`,`class`) IN (('1','3'),('4','8'),('5','3'));
DELETE FROM `playercreateinfo_action` WHERE (`race`,`class`,`button`) IN (('1','3','0'),('1','3','1'),('1','3','2'),('1','3','3'),('4','8','0'),('4','8','1'),('4','8','9'),('5','3','0'),('5','3','1'),('5','3','2'),('5','3','3'));
DELETE FROM `playercreateinfo_skills` WHERE (`raceMask`,`classMask`,`skill`) IN (('1','4','46'),('16','4','45'),('1','4','172'),('16','4','172'));
-- The pet quests go back to the races they were made for.
UPDATE `quest_template` SET `AllowableRaces`=130 WHERE `ID`=6062 AND `AllowableRaces`=146;
UPDATE `quest_template` SET `AllowableRaces`=130 WHERE `ID`=6083 AND `AllowableRaces`=146;
UPDATE `quest_template` SET `AllowableRaces`=130 WHERE `ID`=6082 AND `AllowableRaces`=146;
UPDATE `quest_template` SET `AllowableRaces`=130 WHERE `ID`=6081 AND `AllowableRaces`=146;
UPDATE `quest_template` SET `AllowableRaces`=4 WHERE `ID`=6064 AND `AllowableRaces`=5;
UPDATE `quest_template` SET `AllowableRaces`=4 WHERE `ID`=6084 AND `AllowableRaces`=5;
UPDATE `quest_template` SET `AllowableRaces`=4 WHERE `ID`=6085 AND `AllowableRaces`=5;
UPDATE `quest_template` SET `AllowableRaces`=4 WHERE `ID`=6086 AND `AllowableRaces`=5;
