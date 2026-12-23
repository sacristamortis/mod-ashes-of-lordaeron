-- The Ashes of Lordaeron (mod-ashes-of-lordaeron) - server-side DBC overrides (spells, items, appearances, mounts)
-- Generated for AzerothCore 3.3.5a world databases. Applied automatically by the AzerothCore
-- database updater (modules). Safe to re-run: every owned row is deleted by key and re-inserted.
-- License: AGPL-3.0. Contains story text (spoilers).

DELETE FROM `spell_dbc` WHERE (`ID`) IN (('110100'),('110101'),('110102'),('110103'),('110104'));
INSERT INTO `spell_dbc` (`ID`,`Category`,`DispelType`,`Mechanic`,`Attributes`,`AttributesEx`,`AttributesEx2`,`AttributesEx3`,`AttributesEx4`,`AttributesEx5`,`AttributesEx6`,`AttributesEx7`,`ShapeshiftMask`,`unk_320_2`,`ShapeshiftExclude`,`unk_320_3`,`Targets`,`TargetCreatureType`,`RequiresSpellFocus`,`FacingCasterFlags`,`CasterAuraState`,`TargetAuraState`,`ExcludeCasterAuraState`,`ExcludeTargetAuraState`,`CasterAuraSpell`,`TargetAuraSpell`,`ExcludeCasterAuraSpell`,`ExcludeTargetAuraSpell`,`CastingTimeIndex`,`RecoveryTime`,`CategoryRecoveryTime`,`InterruptFlags`,`AuraInterruptFlags`,`ChannelInterruptFlags`,`ProcTypeMask`,`ProcChance`,`ProcCharges`,`MaxLevel`,`BaseLevel`,`SpellLevel`,`DurationIndex`,`PowerType`,`ManaCost`,`ManaCostPerLevel`,`ManaPerSecond`,`ManaPerSecondPerLevel`,`RangeIndex`,`Speed`,`ModalNextSpell`,`CumulativeAura`,`Totem_1`,`Totem_2`,`Reagent_1`,`Reagent_2`,`Reagent_3`,`Reagent_4`,`Reagent_5`,`Reagent_6`,`Reagent_7`,`Reagent_8`,`ReagentCount_1`,`ReagentCount_2`,`ReagentCount_3`,`ReagentCount_4`,`ReagentCount_5`,`ReagentCount_6`,`ReagentCount_7`,`ReagentCount_8`,`EquippedItemClass`,`EquippedItemSubclass`,`EquippedItemInvTypes`,`Effect_1`,`Effect_2`,`Effect_3`,`EffectDieSides_1`,`EffectDieSides_2`,`EffectDieSides_3`,`EffectRealPointsPerLevel_1`,`EffectRealPointsPerLevel_2`,`EffectRealPointsPerLevel_3`,`EffectBasePoints_1`,`EffectBasePoints_2`,`EffectBasePoints_3`,`EffectMechanic_1`,`EffectMechanic_2`,`EffectMechanic_3`,`ImplicitTargetA_1`,`ImplicitTargetA_2`,`ImplicitTargetA_3`,`ImplicitTargetB_1`,`ImplicitTargetB_2`,`ImplicitTargetB_3`,`EffectRadiusIndex_1`,`EffectRadiusIndex_2`,`EffectRadiusIndex_3`,`EffectAura_1`,`EffectAura_2`,`EffectAura_3`,`EffectAuraPeriod_1`,`EffectAuraPeriod_2`,`EffectAuraPeriod_3`,`EffectMultipleValue_1`,`EffectMultipleValue_2`,`EffectMultipleValue_3`,`EffectChainTargets_1`,`EffectChainTargets_2`,`EffectChainTargets_3`,`EffectItemType_1`,`EffectItemType_2`,`EffectItemType_3`,`EffectMiscValue_1`,`EffectMiscValue_2`,`EffectMiscValue_3`,`EffectMiscValueB_1`,`EffectMiscValueB_2`,`EffectMiscValueB_3`,`EffectTriggerSpell_1`,`EffectTriggerSpell_2`,`EffectTriggerSpell_3`,`EffectPointsPerCombo_1`,`EffectPointsPerCombo_2`,`EffectPointsPerCombo_3`,`EffectSpellClassMaskA_1`,`EffectSpellClassMaskA_2`,`EffectSpellClassMaskA_3`,`EffectSpellClassMaskB_1`,`EffectSpellClassMaskB_2`,`EffectSpellClassMaskB_3`,`EffectSpellClassMaskC_1`,`EffectSpellClassMaskC_2`,`EffectSpellClassMaskC_3`,`SpellVisualID_1`,`SpellVisualID_2`,`SpellIconID`,`ActiveIconID`,`SpellPriority`,`Name_Lang_enUS`,`Name_Lang_enGB`,`Name_Lang_koKR`,`Name_Lang_frFR`,`Name_Lang_deDE`,`Name_Lang_enCN`,`Name_Lang_zhCN`,`Name_Lang_enTW`,`Name_Lang_zhTW`,`Name_Lang_esES`,`Name_Lang_esMX`,`Name_Lang_ruRU`,`Name_Lang_ptPT`,`Name_Lang_ptBR`,`Name_Lang_itIT`,`Name_Lang_Unk`,`Name_Lang_Mask`,`NameSubtext_Lang_enUS`,`NameSubtext_Lang_enGB`,`NameSubtext_Lang_koKR`,`NameSubtext_Lang_frFR`,`NameSubtext_Lang_deDE`,`NameSubtext_Lang_enCN`,`NameSubtext_Lang_zhCN`,`NameSubtext_Lang_enTW`,`NameSubtext_Lang_zhTW`,`NameSubtext_Lang_esES`,`NameSubtext_Lang_esMX`,`NameSubtext_Lang_ruRU`,`NameSubtext_Lang_ptPT`,`NameSubtext_Lang_ptBR`,`NameSubtext_Lang_itIT`,`NameSubtext_Lang_Unk`,`NameSubtext_Lang_Mask`,`Description_Lang_enUS`,`Description_Lang_enGB`,`Description_Lang_koKR`,`Description_Lang_frFR`,`Description_Lang_deDE`,`Description_Lang_enCN`,`Description_Lang_zhCN`,`Description_Lang_enTW`,`Description_Lang_zhTW`,`Description_Lang_esES`,`Description_Lang_esMX`,`Description_Lang_ruRU`,`Description_Lang_ptPT`,`Description_Lang_ptBR`,`Description_Lang_itIT`,`Description_Lang_Unk`,`Description_Lang_Mask`,`AuraDescription_Lang_enUS`,`AuraDescription_Lang_enGB`,`AuraDescription_Lang_koKR`,`AuraDescription_Lang_frFR`,`AuraDescription_Lang_deDE`,`AuraDescription_Lang_enCN`,`AuraDescription_Lang_zhCN`,`AuraDescription_Lang_enTW`,`AuraDescription_Lang_zhTW`,`AuraDescription_Lang_esES`,`AuraDescription_Lang_esMX`,`AuraDescription_Lang_ruRU`,`AuraDescription_Lang_ptPT`,`AuraDescription_Lang_ptBR`,`AuraDescription_Lang_itIT`,`AuraDescription_Lang_Unk`,`AuraDescription_Lang_Mask`,`ManaCostPct`,`StartRecoveryCategory`,`StartRecoveryTime`,`MaxTargetLevel`,`SpellClassSet`,`SpellClassMask_1`,`SpellClassMask_2`,`SpellClassMask_3`,`MaxTargets`,`DefenseType`,`PreventionType`,`StanceBarOrder`,`EffectChainAmplitude_1`,`EffectChainAmplitude_2`,`EffectChainAmplitude_3`,`MinFactionID`,`MinReputation`,`RequiredAuraVision`,`RequiredTotemCategoryID_1`,`RequiredTotemCategoryID_2`,`RequiredAreasID`,`SchoolMask`,`RuneCostID`,`SpellMissileID`,`PowerDisplayID`,`EffectBonusMultiplier_1`,`EffectBonusMultiplier_2`,`EffectBonusMultiplier_3`,`SpellDescriptionVariableID`,`SpellDifficultyID`) VALUES
('110100','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','7','0','0','15','0','0','0','101','0','0','12','12','0','0','0','0','0','0','5','0.0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','-1','0','0','3','0','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','38','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','0','0','0','41','0','121','0','50','Symbol of the Ashen Dawn','','','','','','','','','','','','','','','','16712190','','','','','','','','','','','','','','','','','16712190','Focus the prayer upon the fallen watchman at the Sepulcher.','','','','','','','','','','','','','','','','16712190','','','','','','','','','','','','','','','','','16712188','0','133','1500','0','0','0','0','0','0','1','1','0','1.0','1.0','1.0','0','0','0','0','0','0','2','0','0','0','0.0','0.0','0.0','0','0'),
('110101','0','0','21','269844752','0','0','536870912','0','0','131072','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','16','0','0','31','0','0','0','101','0','0','40','40','21','0','0','0','0','0','1','0.0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','-1','0','0','6','6','0','0','1','0','0.0','0.0','0.0','0','59','0','0','0','0','1','1','0','0','0','0','0','0','0','78','32','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','9600900','0','0','0','0','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','0','0','0','1706','0','1241','0','0','Warhorse of the Ashen Dawn','','','','','','','','','','','','','','','','16712190','','','','','','','','','','','','','','','','','16712188','Summons and dismisses your mount.','','','','','','','','','','','','','','','','16712190','','','','','','','','','','','','','','','','','16712190','0','330','0','0','0','0','0','0','0','0','0','0','1.0','1.0','1.0','0','0','0','0','0','0','1','0','0','0','0.0','0.0','0.0','0','0'),
('110102','0','0','0','262400','0','0','0','0','0','0','0','0','0','0','0','256','0','0','0','0','0','0','0','0','0','0','0','1','0','0','0','0','0','0','101','0','0','0','0','0','0','0','0','0','0','6','0.0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','-1','0','0','36','0','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','0','0','0','0','0','0','110101','0','0','0.0','0.0','0.0','0','0','0','0','0','0','0','0','0','107','0','121','0','0','Warhorse of the Ashen Dawn','','','','','','','','','','','','','','','','16712190','','','','','','','','','','','','','','','','','16712190','Learn to summon this mount.','','','','','','','','','','','','','','','','16712188','','','','','','','','','','','','','','','','','16712188','0','0','0','0','0','0','0','0','0','0','0','0','1.0','1.0','1.0','0','0','0','0','0','0','1','0','0','0','0.0','0.0','0.0','0','0'),
('110103','0','0','21','269844752','0','0','536870912','0','0','131072','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','16','0','0','31','0','0','0','101','0','0','60','60','21','0','0','0','0','0','1','0.0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','-1','0','0','6','6','0','0','1','0','0.0','0.0','0.0','0','99','0','0','0','0','1','1','0','0','0','0','0','0','0','78','32','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','9600901','0','0','0','0','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','0','0','0','1706','0','1241','0','0','The Hallowed Deathcharger','','','','','','','','','','','','','','','','16712190','','','','','','','','','','','','','','','','','16712188','Summons and dismisses your mount.','','','','','','','','','','','','','','','','16712190','','','','','','','','','','','','','','','','','16712190','0','330','0','0','0','0','0','0','0','0','0','0','1.0','1.0','1.0','0','0','0','0','0','0','1','0','0','0','0.0','0.0','0.0','0','0'),
('110104','0','0','0','262400','0','0','0','0','0','0','0','0','0','0','0','256','0','0','0','0','0','0','0','0','0','0','0','1','0','0','0','0','0','0','101','0','0','0','0','0','0','0','0','0','0','6','0.0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','-1','0','0','36','0','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0','0.0','0.0','0.0','0','0','0','0','0','0','0','0','0','0','0','0','110103','0','0','0.0','0.0','0.0','0','0','0','0','0','0','0','0','0','107','0','121','0','0','The Hallowed Deathcharger','','','','','','','','','','','','','','','','16712190','','','','','','','','','','','','','','','','','16712190','Learn to summon this mount.','','','','','','','','','','','','','','','','16712188','','','','','','','','','','','','','','','','','16712188','0','0','0','0','0','0','0','0','0','0','0','0','1.0','1.0','1.0','0','0','0','0','0','0','1','0','0','0','0.0','0.0','0.0','0','0');
DELETE FROM `creaturemodeldata_dbc` WHERE (`ID`) IN (('5000'),('5001'));
INSERT INTO `creaturemodeldata_dbc` (`ID`,`Flags`,`ModelName`,`SizeClass`,`ModelScale`,`BloodID`,`FootprintTextureID`,`FootprintTextureLength`,`FootprintTextureWidth`,`FootprintParticleScale`,`FoleyMaterialID`,`FootstepShakeSize`,`DeathThudShakeSize`,`SoundID`,`CollisionWidth`,`CollisionHeight`,`MountHeight`,`GeoBoxMinX`,`GeoBoxMinY`,`GeoBoxMinZ`,`GeoBoxMaxX`,`GeoBoxMaxY`,`GeoBoxMaxZ`,`WorldEffectScale`,`AttachedEffectScale`,`MissileCollisionRadius`,`MissileCollisionPush`,`MissileCollisionRaise`) VALUES
('5000','2','Creature\\UndeadHorse\\AshesRideA.mdx','1','1.0','3','6','18.0','12.0','1.0','0','0','10','428','0.6111','2.031','1.984926','-1.635544','-0.462955','-0.034097','1.856299','0.462889','2.579803','1.0','1.0','0.0','0.0','0.0'),
('5001','2','Creature\\MountedDeathKnight\\AshesRideB.mdx','2','1.0','3','6','18.0','12.0','1.0','0','0','10','1428','0.6111','2.031','1.86572','-1.437208','-0.936908','-0.01994','1.993951','0.909372','3.115737','1.0','1.0','0.0','0.0','0.0');
DELETE FROM `creaturedisplayinfo_dbc` WHERE (`ID`) IN (('32755'),('32756'),('110200'),('110201'),('110202'),('110203'),('110204'));
INSERT INTO `creaturedisplayinfo_dbc` (`ID`,`ModelID`,`SoundID`,`ExtendedDisplayInfoID`,`CreatureModelScale`,`CreatureModelAlpha`,`TextureVariation_1`,`TextureVariation_2`,`TextureVariation_3`,`PortraitTextureName`,`BloodLevel`,`BloodID`,`NPCSoundID`,`ParticleColorID`,`CreatureGeosetData`,`ObjectEffectPackageID`) VALUES
('32755','5000','0','0','1.0','255','AshesSkinA','','','','1','0','0','0','0','0'),
('32756','5001','0','0','1.0','255','AshesSkinB','','','','-1','0','0','0','0','0'),
('110200','57','0','110200','1.0','255','','','','','1','0','82','0','0','0'),
('110201','57','0','110201','1.0','255','','','','','1','0','82','0','0','0'),
('110202','57','0','110202','1.0','255','','','','','0','0','82','0','0','0'),
('110203','58','0','110203','1.0','255','','','','','1','0','79','0','0','0'),
('110204','57','0','110204','1.0','255','','','','','0','0','82','0','0','0');
DELETE FROM `creaturedisplayinfoextra_dbc` WHERE (`ID`) IN (('110200'),('110201'),('110202'),('110203'),('110204'));
INSERT INTO `creaturedisplayinfoextra_dbc` (`ID`,`DisplayRaceID`,`DisplaySexID`,`SkinID`,`FaceID`,`HairStyleID`,`HairColorID`,`FacialHairID`,`NPCItemDisplay1`,`NPCItemDisplay2`,`NPCItemDisplay3`,`NPCItemDisplay4`,`NPCItemDisplay5`,`NPCItemDisplay6`,`NPCItemDisplay7`,`NPCItemDisplay8`,`NPCItemDisplay9`,`NPCItemDisplay10`,`NPCItemDisplay11`,`Flags`,`BakeName`) VALUES
('110200','5','0','0','3','0','9','9','28389','27361','0','28398','4500','28402','27357','0','27358','0','0','0','AshesPrincipal1.blp'),
('110201','5','0','0','6','9','4','1','0','25677','7016','40746','4500','24506','6820','0','6822','0','0','0','AshesPrincipal2.blp'),
('110202','5','0','3','5','8','7','5','0','0','9891','0','16704','16701','10711','12935','0','0','0','0','AshesPrincipal3.blp'),
('110203','5','1','1','4','4','5','1','43221','0','7843','12653','0','0','28010','0','0','0','0','0','AshesPrincipal4.blp'),
('110204','5','0','1','7','5','9','10','0','27336','53424','34799','16767','16701','25227','12935','25224','0','0','0','AshesPrincipal5.blp');
DELETE FROM `skilllineability_dbc` WHERE (`ID`) IN (('22000'),('22001'),('22002'),('22003'));
INSERT INTO `skilllineability_dbc` (`ID`,`SkillLine`,`Spell`,`RaceMask`,`ClassMask`,`ExcludeRace`,`ExcludeClass`,`MinSkillLineRank`,`SupercededBySpell`,`AcquireMethod`,`TrivialSkillLineRankHigh`,`TrivialSkillLineRankLow`,`CharacterPoints_1`,`CharacterPoints_2`) VALUES
('22000','777','110101','16','2','0','0','1','0','0','0','0','0','0'),
('22001','594','110101','16','2','0','0','1','0','0','0','0','0','0'),
('22002','777','110103','16','2','0','0','1','0','0','0','0','0','0'),
('22003','594','110103','16','2','0','0','1','0','0','0','0','0','0');
DELETE FROM `item_dbc` WHERE (`ID`) IN (('901000'),('901001'),('20131'),('20207'),('20210'),('901002'),('901003'),('901004'),('901005'),('901006'),('901007'),('901008'),('901009'),('901010'),('901011'),('901012'),('901013'),('901014'),('901015'),('901016'),('901017'),('901018'),('901019'),('901020'),('901021'),('901022'),('901023'),('901024'),('901025'),('901026'),('901027'),('901028'),('901029'),('901030'),('901031'),('901032'),('901033'),('901034'),('901035'),('901036'),('901037'),('901038'),('901039'),('901040'),('901041'),('901042'),('901043'),('901044'),('901045'),('901046'),('901047'),('901048'),('901049'),('901050'),('901051'),('901052'),('901053'),('901054'),('901055'),('901056'),('901057'),('901058'));
INSERT INTO `item_dbc` (`ID`,`ClassID`,`SubclassID`,`Sound_Override_Subclassid`,`Material`,`DisplayInfoID`,`InventoryType`,`SheatheType`) VALUES
('901000','2','8','-1','1','28707','17','1'),
('901001','12','0','-1','-1','13144','0','0'),
('20131','4','0','-1','7','32694','19','0'),
('20207','4','3','-1','6','34394','6','0'),
('20210','4','3','-1','6','34395','8','0'),
('901002','12','0','-1','1','5165','0','0'),
('901003','2','8','-1','1','20179','17','1'),
('901004','2','7','-1','1','5165','13','3'),
('901005','2','4','-1','2','5198','13','3'),
('901006','12','0','-1','1','1134','0','0'),
('901007','12','0','-1','1','24011','0','0'),
('901008','4','0','-1','4','31253','19','0'),
('901009','12','0','-1','7','7798','0','0'),
('901010','12','0','-1','7','7798','0','0'),
('901011','12','0','-1','-1','8471','0','0'),
('901012','12','0','-1','-1','1134','0','0'),
('901013','12','0','-1','-1','7726','0','0'),
('901014','12','0','-1','-1','7289','0','0'),
('901015','12','0','-1','-1','6639','0','0'),
('901016','12','0','-1','-1','7629','0','0'),
('901017','12','0','-1','-1','7051','0','0'),
('901018','12','0','-1','-1','7030','0','0'),
('901019','12','0','-1','-1','7726','0','0'),
('901020','12','0','-1','-1','1134','0','0'),
('901021','12','0','-1','-1','18057','0','0'),
('901022','12','0','-1','-1','7233','0','0'),
('901023','12','0','-1','-1','7292','0','0'),
('901024','12','0','-1','-1','7289','0','0'),
('901025','12','0','-1','-1','7744','0','0'),
('901026','12','0','-1','-1','8928','0','0'),
('901027','12','0','-1','-1','1168','0','0'),
('901028','12','0','-1','-1','3788','0','0'),
('901029','12','0','-1','-1','16299','0','0'),
('901030','12','0','-1','-1','19225','0','0'),
('901031','12','0','-1','-1','7051','0','0'),
('901032','12','0','-1','-1','1134','0','0'),
('901033','12','0','-1','-1','2049','0','0'),
('901034','12','0','-1','-1','7086','0','0'),
('901035','12','0','-1','-1','7346','0','0'),
('901036','12','0','-1','-1','7084','0','0'),
('901037','12','0','-1','-1','22952','0','0'),
('901038','12','0','-1','-1','3429','0','0'),
('901039','12','0','-1','-1','7726','0','0'),
('901040','12','0','-1','-1','1134','0','0'),
('901041','12','0','-1','-1','7986','0','0'),
('901042','12','0','-1','-1','8471','0','0'),
('901043','12','0','-1','-1','7913','0','0'),
('901044','12','0','-1','-1','16487','0','0'),
('901045','12','0','-1','-1','5563','0','0'),
('901046','12','0','-1','-1','6448','0','0'),
('901047','12','0','-1','-1','9860','0','0'),
('901048','12','0','-1','-1','1134','0','0'),
('901049','12','0','-1','-1','7798','0','0'),
('901050','12','0','-1','-1','24166','0','0'),
('901051','12','0','-1','-1','3788','0','0'),
('901052','12','0','-1','-1','19498','0','0'),
('901053','12','0','-1','-1','16487','0','0'),
('901054','12','0','-1','-1','31350','0','0'),
('901055','12','0','-1','-1','6014','0','0'),
('901056','12','0','-1','-1','31208','0','0'),
('901057','2','8','-1','1','24166','17','1'),
('901058','2','4','-1','1','5198','21','3');
