# Changelog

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
