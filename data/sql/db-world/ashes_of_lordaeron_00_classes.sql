-- The Ashes of Lordaeron (mod-ashes-of-lordaeron) - class foundation (Undead Paladin, Undead Hunter, Human Hunter, Night Elf Mage)
-- Generated for AzerothCore 3.3.5a world databases. Applied automatically by the AzerothCore
-- database updater (modules). Safe to re-run: every owned row is deleted by key and re-inserted.
-- License: AGPL-3.0. Contains story text (spoilers).

DELETE FROM `playercreateinfo` WHERE (`race`,`class`) IN (('1','3'),('4','8'),('5','2'),('5','3'));
INSERT INTO `playercreateinfo` (`race`,`class`,`map`,`zone`,`position_x`,`position_y`,`position_z`,`orientation`) VALUES
('1','3','0','12','-8949.95','-132.493','83.5312','0.0'),
('4','8','1','141','10311.3','832.463','1326.41','5.69632'),
('5','2','0','85','1676.71','1678.31','121.67','2.70526'),
('5','3','0','85','1676.71','1678.31','121.67','2.70526');
DELETE FROM `playercreateinfo_action` WHERE (`race`,`class`,`button`) IN (('1','3','0'),('1','3','1'),('1','3','2'),('1','3','3'),('4','8','0'),('4','8','1'),('4','8','9'),('5','2','0'),('5','2','1'),('5','2','2'),('5','2','3'),('5','3','0'),('5','3','1'),('5','3','2'),('5','3','3'));
INSERT INTO `playercreateinfo_action` (`race`,`class`,`button`,`action`,`type`) VALUES
('1','3','0','6603','0'),
('1','3','1','2973','0'),
('1','3','2','75','0'),
('1','3','3','59752','0'),
('4','8','0','133','0'),
('4','8','1','168','0'),
('4','8','9','58984','0'),
('5','2','0','6603','0'),
('5','2','1','21084','0'),
('5','2','2','635','0'),
('5','2','3','20577','0'),
('5','3','0','6603','0'),
('5','3','1','2973','0'),
('5','3','2','75','0'),
('5','3','3','20577','0');
DELETE FROM `playercreateinfo_skills` WHERE (`raceMask`,`classMask`,`skill`) IN (('1','4','46'),('16','4','45'),('1','4','172'),('16','4','172'));
INSERT INTO `playercreateinfo_skills` (`raceMask`,`classMask`,`skill`,`rank`,`comment`) VALUES
('1','4','46','0','Ashen Dawn: starter gear'),
('16','4','45','0','Ashen Dawn: starter gear'),
('1','4','172','0','Ashen Dawn: starter two-handed axe'),
('16','4','172','0','Ashen Dawn: starter two-handed axe');
DELETE FROM `charstartoutfit_dbc` WHERE (`ID`) IN (('368'),('369'),('370'),('371'),('372'),('373'),('374'),('375'));
INSERT INTO `charstartoutfit_dbc` (`ID`,`RaceID`,`ClassID`,`SexID`,`OutfitID`,`ItemID_1`,`ItemID_2`,`ItemID_3`,`ItemID_4`,`ItemID_5`,`ItemID_6`,`ItemID_7`,`ItemID_8`,`ItemID_9`,`ItemID_10`,`ItemID_11`,`ItemID_12`,`ItemID_13`,`ItemID_14`,`ItemID_15`,`ItemID_16`,`ItemID_17`,`ItemID_18`,`ItemID_19`,`ItemID_20`,`ItemID_21`,`ItemID_22`,`ItemID_23`,`ItemID_24`,`DisplayItemID_1`,`DisplayItemID_2`,`DisplayItemID_3`,`DisplayItemID_4`,`DisplayItemID_5`,`DisplayItemID_6`,`DisplayItemID_7`,`DisplayItemID_8`,`DisplayItemID_9`,`DisplayItemID_10`,`DisplayItemID_11`,`DisplayItemID_12`,`DisplayItemID_13`,`DisplayItemID_14`,`DisplayItemID_15`,`DisplayItemID_16`,`DisplayItemID_17`,`DisplayItemID_18`,`DisplayItemID_19`,`DisplayItemID_20`,`DisplayItemID_21`,`DisplayItemID_22`,`DisplayItemID_23`,`DisplayItemID_24`,`InventoryType_1`,`InventoryType_2`,`InventoryType_3`,`InventoryType_4`,`InventoryType_5`,`InventoryType_6`,`InventoryType_7`,`InventoryType_8`,`InventoryType_9`,`InventoryType_10`,`InventoryType_11`,`InventoryType_12`,`InventoryType_13`,`InventoryType_14`,`InventoryType_15`,`InventoryType_16`,`InventoryType_17`,`InventoryType_18`,`InventoryType_19`,`InventoryType_20`,`InventoryType_21`,`InventoryType_22`,`InventoryType_23`,`InventoryType_24`) VALUES
('368','1','3','0','0','148','147','129','0','12282','-1','2102','2508','2516','-1','6948','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','9976','9975','9977','-1','22291','-1','1816','6606','5998','-1','6418','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','4','7','8','-1','17','-1','18','26','24','-1','0','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1'),
('369','1','3','1','0','148','147','129','0','12282','-1','2102','2508','2516','-1','6948','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','9976','9975','9977','-1','22291','-1','1816','6606','5998','-1','6418','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','4','7','8','-1','17','-1','18','26','24','-1','0','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1'),
('370','4','8','0','0','56','1395','55','35','6096','-1','-1','0','6948','-1','0','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','12647','9924','9929','472','2163','-1','-1','-1','6418','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','20','7','8','17','4','-1','-1','-1','0','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1'),
('371','4','8','1','0','56','1395','55','35','6096','-1','-1','0','6948','-1','0','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','12647','9924','9929','472','2163','-1','-1','-1','6418','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','20','7','8','17','4','-1','-1','-1','0','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1'),
('372','5','2','0','0','45','43','44','6948','2361','159','2070','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','3265','10272','9937','6418','8690','18084','6353','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','4','8','7','0','17','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0'),
('373','5','2','1','0','45','43','44','6948','2361','159','2070','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','3265','10272','9937','6418','8690','18084','6353','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','4','8','7','0','17','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0'),
('374','5','3','0','0','127','6126','6127','-1','12282','6948','2101','2504','-1','2512','0','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','9996','10002','10003','-1','22291','6418','21328','8106','-1','5996','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','4','7','8','-1','17','0','18','15','-1','24','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1'),
('375','5','3','1','0','127','6126','6127','-1','12282','6948','2101','2504','-1','2512','0','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','9996','10002','10003','-1','22291','6418','21328','8106','-1','5996','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','4','7','8','-1','17','0','18','15','-1','24','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1','-1');
DELETE FROM `skillraceclassinfo_dbc` WHERE (`ID`) IN (('971'),('972'),('973'),('974'),('975'),('976'),('977'));
INSERT INTO `skillraceclassinfo_dbc` (`ID`,`SkillID`,`RaceMask`,`ClassMask`,`Flags`,`MinLevel`,`SkillTierID`,`SkillCostIndex`) VALUES
('971','43','16','2','128','0','0','0'),
('972','44','1','4','128','0','0','0'),
('973','44','16','4','128','0','0','0'),
('974','46','1','4','128','0','0','0'),
('975','46','16','4','128','0','0','0'),
('976','173','1','4','128','0','0','0'),
('977','173','16','4','128','0','0','0');
DELETE FROM `skilllineability_dbc` WHERE (`ID`) IN (('21983'));
INSERT INTO `skilllineability_dbc` (`ID`,`SkillLine`,`Spell`,`RaceMask`,`ClassMask`,`ExcludeRace`,`ExcludeClass`,`MinSkillLineRank`,`SupercededBySpell`,`AcquireMethod`,`TrivialSkillLineRankHigh`,`TrivialSkillLineRankLow`,`CharacterPoints_1`,`CharacterPoints_2`) VALUES
('21983','126','21009','8','128','0','0','1','0','2','0','0','0','0');
-- Forsaken and Human hunters may take the Orc and Dwarf hunter pet quests.
UPDATE quest_template SET AllowableRaces=146 WHERE ID=6062 AND AllowableRaces=130;
UPDATE quest_template SET AllowableRaces=146 WHERE ID=6083 AND AllowableRaces=130;
UPDATE quest_template SET AllowableRaces=146 WHERE ID=6082 AND AllowableRaces=130;
UPDATE quest_template SET AllowableRaces=146 WHERE ID=6081 AND AllowableRaces=130;
UPDATE quest_template SET AllowableRaces=5 WHERE ID=6064 AND AllowableRaces=4;
UPDATE quest_template SET AllowableRaces=5 WHERE ID=6084 AND AllowableRaces=4;
UPDATE quest_template SET AllowableRaces=5 WHERE ID=6085 AND AllowableRaces=4;
UPDATE quest_template SET AllowableRaces=5 WHERE ID=6086 AND AllowableRaces=4;
