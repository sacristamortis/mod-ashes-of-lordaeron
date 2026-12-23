# Changelog

## 5.0.4 (23 December 2026)
The complete campaign, level 1 to 60. The number follows the private builds; there is no public version between 3.0.0 and
this one.
- The Western Plaguelands, new: a region that changes in stages with each player's own quests, with a battle at its centre.
- The Eastern Plaguelands, new: livelier settlements, new quests and rewritten texts of original ones.
- Stratholme and Scholomance: build-up, quests inside and aftermath.
- The Paladin chapters from 50 to 60, and a quest chain for the level 60 mount.
- Naxxramas: its arrival over the Plaguelands, the last chapter for everyone and for the Paladin (needs
  mod-individual-progression). One quest each for the raids before it.
- Allies fight for real: they strike back, their kills count for the quest, and companions stay with the player.
- Rewards for the quests from level 50 on; quests announced by messengers, also for players who log in later.
- Quest givers name whoever has the next quest, or open its window themselves.
- Reputation with the Defilers and the Frostwolf Clan through the campaign in Arathi and Alterac; their vendors take money.
- No battleground quests in Hillsbrad, Alterac and Arathi, and no tower battles in the Eastern Plaguelands.
- Gossip for the people of five settlements; nine new appearances for named characters.
- Tirisfal to Arathi: fixes from further play, above all in Stromgarde and Hammerfall.
- Client: new appearances and objects, `WorldStateUI.dbc`, lighting and weather in `patch-L.MPQ`.
- SQL: the three files are now called `zz_ashes_of_lordaeron_*`, so that they apply after mod-individual-progression.
  Rows of that module are only updated where it is installed. Six quest rows of an unrelated mod that 3.0.0 carried by
  mistake are removed. Varimathras, who takes in several quests and is missing from a plain 3.3.5a world, is put back.
- Checked against stock AzerothCore at the developed commit: applied by the server's own updater, twice; an upgrade from
  0.2.0 or 3.0.0 and a fresh install end in the same world; the uninstall script returns each of them to a stock world.

## 3.0.0-alpha (21 December 2026)
The campaign from level 1 to the Arathi Highlands, complete, after a full playthrough on the development server.
The regions after Arathi are closed in this release while they are rewritten.
- Arathi Highlands rewritten: Stromgarde in stages that follow each player's own quests, a war camp, escorts,
  companions who fight beside the player, side quests in the camp.
- Scarlet Monastery chapters for the Forsaken and the Paladin, with build-up and aftermath; the Paladin mount chapter.
- Alterac Mountains: the three story lines no longer depend on each other.
- Zones open by level: Silverpine, Hillsbrad, Alterac and Arathi can be started without the zone before them.
- Hillsbrad, Alterac, Tirisfal and Silverpine revised from playtest notes; writing pass over many older texts.
- Map markers for every campaign quest, including dungeon objectives at the dungeon entrances.
- Closed in this alpha: the Hinterlands, the Western and Eastern Plaguelands, the Paladin chapters after Arathi and
  the raid chapters (their IDs stay reserved; original quests in those zones are back to their original state).
- PvP quests are no longer offered by quest givers in Hillsbrad, the Alterac Mountains and the Arathi Highlands.
- Scene engine: fixed posts for fighting soldiers, random ambushes on escorts, people placed by level, spoken exchanges
  in camps.
- Client: one `patch-L.MPQ` now holds everything, including the changed landscape and the city model that 0.2.0 left to
  the optional `add_city.py` tool (removed).
- SQL: an upgrade from 0.1.0 or 0.2.0 puts back original rows that earlier versions changed and this one leaves alone;
  upgrade and fresh install end in the same world, and the uninstall script returns either to a stock world (checked
  against stock AzerothCore at the developed commit).

## 0.2.0-alpha (20 December 2026)
Tirisfal Glades, Silverpine Forest, Hillsbrad Foothills and the Alterac Mountains complete (levels 1–43), after a full
playthrough on the development server.
- Hillsbrad Foothills rewritten: the battle for the town in nine stages that follow each player's own quests.
- Alterac Mountains rewritten: three story lines with their own camps and places that change as the story moves.
- Tirisfal and Silverpine revised from playtest notes: texts, scenes, where people stand, places that change.
- New quests and rewritten quest texts across all four regions; Paladin chapters revised to level 43.
- Scene engine: people walk in and out, walk between lines, kneel, sit and work; listeners turn to the speaker;
  talks in the gossip window; scenes after a quest is handed in; Paladin quests announced by letter or courier.
- Quest log: Alterac quests listed under the Alterac Mountains.
- Two gossip menus that shared their numbers with stock AzerothCore menus were renumbered.
- The SQL files now empty the module's own ID ranges before writing them, so an upgrade from 0.1.0 matches a fresh
  install exactly; the uninstall script restores a stock world (both checked against stock AzerothCore at the
  developed commit).
- Client: GameObjectDisplayInfo rows in `patch-L.MPQ`; new optional `client/tools/add_city.py`.

## 0.1.0-alpha (15 December 2026)
First public release, as a standard AzerothCore module.
- Full campaign, levels 1–60, eight regions, Paladin chapters 2–60, dungeon and raid chapters.
- Tirisfal Glades, Silverpine Forest, Shadowfang Keep and the Paladin chapters to level 20 playtested;
  everything later built and statically checked, not yet playtested.
- Class foundation included: Undead Paladin, Undead Hunter, Human Hunter, Night Elf Mage.
- World data as module SQL (applied by the AzerothCore database updater), server-side DBC data as
  `*_dbc` table rows, one client patch, an uninstall script.
