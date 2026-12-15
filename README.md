<h1 align="center">World of Warcraft: The Ashes of Lordaeron</h1>
<div align="center">

![Status](https://img.shields.io/badge/Status-In_Development-orange)
![Platform](https://img.shields.io/badge/Platform-AzerothCore-blue)
![Client](https://img.shields.io/badge/Client-3.3.5a-red)
![Campaign](https://img.shields.io/badge/Campaign-Level_1--60-gold)
![Experience](https://img.shields.io/badge/Experience-Classic+-darkgreen)

</div>

## About the Project

**World of Warcraft: The Ashes of Lordaeron** is a story-driven Classic+ expansion for the Forsaken. The main campaign spans levels 1–60 and develops the regions most closely associated with Lordaeron and the history of the northern Eastern Kingdoms (Tirisfal, Silverpine, Hillsbrad, Arathi, Hinterlands, Western & Eastern Plaguelands), with hundreds of original quests, ranging from small, character-driven stories to extensive, multi-region campaigns. Every new quest is intended to contribute something worthwhile to the world, whether through characterization, atmosphere, exploration, gameplay, or narrative development. In addition to this, the Forsaken also receive the Paladin class, with its own extensive campaign and memorable characters.



## Features

<details>

### The Order of the Ashen Dawn

![Ruins of Lordaeron](https://img.shields.io/badge/Ruins_of_Lordaeron-In_Progress-orange)
![Custom Mount](https://img.shields.io/badge/Custom_Mount-In_Progress-orange)
![Custom Weapons](https://img.shields.io/badge/Custom_Weapons-In_Progress-orange)
![Gameplay Testing](https://img.shields.io/badge/Gameplay_Testing-In_Progress-orange)

The Order of the Ashen Dawn is an original, extensive class-exclusive campaign developed for Forsaken Paladins. It explores the complex relationship between undeath, the Holy Light, faith, duty, and the surviving traditions of Lordaeron's former knights and priests. Designed to accompany the player throughout their adventures, the Order of the Ashen Dawn features a continuous questline spanning levels 1 to 60. Unlike traditional class quests, which primarily serve to unlock new abilities and gameplay mechanics, the campaign places a strong emphasis on storytelling, introducing original Paladin characters, recurring mentors, and long-term character and faction development.

<img src="assets/ruins-of-lordaeron.png">

The campaign's crowning feature is the retroported Cataclysm version of the Ruins of Lordaeron, which gradually evolves alongside the player's progression. Throughout the campaign, the player witnesses and actively contributes to the establishment, expansion, and development of the Order. By the time the player reaches level 60, the once-desolate ruins have become a thriving stronghold, populated by the characters, recruits, and allies encountered throughout their journey. The Paladin order that the player helped establish from level 1 finally stands in full force as the culmination of their personal story.

<p align="center">
  <img src="assets/paladin-quests-1.png" width="49%">
  <img src="assets/paladin-quests-2.png" width="49%">
</p>

Quest progression is governed by level requirements and prerequisite quest completion, ensuring that the narrative unfolds naturally alongside the player's advancement through the campaign. All quests have been written and scripted events have been implemented. However, extensive gameplay testing and refinement are still required before the Forsaken Paladin can be considered fully playable. The primary development focus is currently on the gradual transformation of the Ruins of Lordaeron as the player progresses through the questline, alongside the creation of custom models for Forsaken Paladin mounts and class-specific weapons.

The Forsaken Paladin campaign is entirely independent of its Blood Elf counterpart. Blood Elf Paladins retain their original race-specific class quests, while Forsaken Paladins follow their own unique narrative, traditions, characters, and class progression. This ensures that both races retain their distinct cultural and thematic identities.

### Quest Expansions

![Gameplay Testing](https://img.shields.io/badge/Gameplay_Testing-Pending-lightgrey)

Several original Vanilla quests have been expanded to enrich underdeveloped regions and bring previously unfinished story arcs to a meaningful conclusion. In many cases, these additions also serve as natural narrative transitions, guiding the player towards new zones and points of interest without breaking immersion.

<p align="center">
  <img src="assets/quest-expansions-1.png" width="49%">
  <img src="assets/quest-expansions-2.png" width="49%">
</p>

The prerequisites of certain Vanilla quests have also been revised to improve narrative continuity. Many original quests reference events, characters, or accomplishments from other questlines without requiring the player to have experienced them beforehand. By introducing appropriate quest dependencies, these inconsistencies are addressed, ensuring that the narrative reflects the player's actual actions and accomplishments. The intention is to preserve the spirit of the original Vanilla experience while creating a more cohesive, interconnected world in which individual quests feel like meaningful parts of a larger, evolving narrative rather than isolated encounters.


### Recurring Characters and Companions

![Gameplay Testing](https://img.shields.io/badge/Gameplay_Testing-Pending-lightgrey)

The expansion places considerable emphasis on developing relationships between the player and the inhabitants of Lordaeron. Characters encountered during the earliest adventures may return throughout the campaign, appearing in different circumstances as their lives and responsibilities develop.


### Classic Dungeon Integration

![Implementation](https://img.shields.io/badge/Implementation-Pending-lightgrey)

Selected original dungeons form an optional part of the expansion's broader narrative framework.

These include:

- Shadowfang Keep
- Scarlet Monastery
- Scholomance
- Stratholme

Existing dungeon stories are being expanded through additional context, quest chains, character development, and appropriate follow-up adventures. The main outdoor campaign is designed to remain accessible without mandatory multiplayer content.

</details>

# Public alpha 0.1.0

> **Spoilers.** The SQL files contain every line of the story. If you want to play it fresh, don't read them.

## What the module contains
| | |
|---|---|
| Quests | 436 campaign quests (205 offered; the rest are retired IDs kept for save-game safety), plus rewrites and new prerequisites for original quests in the campaign's zones |
| Paladin chapters | 65 class quests, level 2 to 60 |
| Characters | 162 creature templates, personal per-player scenes, NPCs who move as the story moves |
| Classes | Undead Paladin, Undead Hunter, Human Hunter, Night Elf Mage (class foundation) |
| Script code | one AzerothCore module (C++), no core changes |
| Client | one patch file with the new data and appearances: [`client/`](client/README.md) |

## Status of this alpha
| Region | Levels | State |
|---|---|---|
| Tirisfal Glades, Deathknell, Brill, Undercity | 1–12 | Playtested |
| Silverpine Forest, Shadowfang Keep | 10–27 | Playtested |
| Paladin chapters to level 20 | 2–20 | Playtested |
| Hillsbrad Foothills | 23–33 | Built, not yet playtested |
| Alterac Mountains | 30–43 | Built, not yet playtested |
| Arathi Highlands | 36–44 | Built, not yet playtested |
| The Hinterlands | 43–50 | Built, not yet playtested |
| Western Plaguelands | 50–60 | Built, not yet playtested |
| Eastern Plaguelands | 56–60 | Built, not yet playtested |
| Paladin chapters 20–60, dungeons, raids | 20–60 | Built, not yet playtested |

"Built" means the quests are implemented, but it has not yet received playtesting, quest gating and pacing. Some quests in those areas might due to changes in the earlier area, not trigger correctly, and as such do not represent the finished campaign.

## Requirements
- AzerothCore WotLK, master branch. Developed and tested at commit
  `5b770ccdfaca790c0037c6ca0a753a39e0202c91` (28 Nov 2026). Newer revisions should work; schema changes in the
  world tables the module writes would show up as SQL errors at startup.
- A WoW 3.3.5a (12340) client.
- Recommended: [mod-autobalance](https://github.com/azerothcore/mod-autobalance). Dungeons and raids in the
  campaign are designed to be played solo with it.
- Optional: [mod-individual-progression](https://github.com/ZhengPeiRu21/mod-individual-progression). The
  campaign respects its Classic phase but does not need it.

## Installation
1. **Back up your world database.**
2. Put the module in your AzerothCore source tree:
   ```bash
   cd azerothcore-wotlk/modules
   git clone https://github.com/sacristamortis/mod-ashes-of-lordaeron.git
   ```
3. Re-run CMake and rebuild the server as you normally do.
4. Start the worldserver. AzerothCore's database updater applies the module's SQL from `data/sql/db-world`
   automatically (keep `Updates.EnableDatabases` including the world database, which is the default).
5. Client: copy [`client/patch-L.MPQ`](client/README.md) into your WoW `Data` folder and delete the client's
   `Cache` folder. Every player needs the patch.

The SQL files are idempotent: applying them again gives the same result.

## Playing
- Create a Forsaken character. Deathknell's quests lead into the campaign; the Paladin chapters also begin
  in Deathknell.
- Other Horde races can play the general campaign from Tirisfal onward.
- Quest markers are on the world map; no addons are needed.

## Compatibility and ID ranges
The module owns these IDs. Check them against your other modules before installing.

| Table / data | IDs |
|---|---|
| quest_template and related | 96000–99999, 100000–101999 |
| creature_template | 9600000–9609999 |
| creature (spawns) | guids 9600000–9600101 |
| item_template | 901000–901010 |
| npc_text, gossip_menu | 60200–60299, 61000–61099 |
| Spell (DBC) | 110100–110104 |
| CreatureDisplayInfo (DBC) | 32755, 32756, 110200–110204 |
| CreatureDisplayInfoExtra (DBC) | 110200–110204 |
| CreatureModelData (DBC) | 5000, 5001 |
| SkillLineAbility (DBC) | 21983, 22000–22003 |
| Item (DBC) | 901000–901010 |

It also changes text, prerequisites and quest givers of a number of original Horde quests in Tirisfal,
Silverpine and the later zones, and grants the four class combinations listed above.

**Client data.** The client patch replaces whole DBC files (Spell, Item, CreatureDisplayInfo,
CreatureDisplayInfoExtra, CreatureModelData, SkillLineAbility, CharBaseInfo, CharStartOutfit,
SkillRaceClassInfo). If another client patch on your server changes the same files, the two must be merged.
See [`client/README.md`](client/README.md).

## Uninstalling
Stop the server, remove the module from `modules/`, rebuild, then run `tools/uninstall-world.sql` against
your world database. It deletes the module's rows and restores the original rows it changed, and clears the
module's entries from the `updates` table. Remove `patch-L.MPQ` from the clients. Characters of the four new
class combinations are not converted; deal with them first.

## Known issues
- Hillsbrad: four level 35–37 quests still name three Silverpine characters who no longer travel with you.
- A character that has moved on for you can be visible for a moment when you first come into range.
- Some scripted moments after Silverpine were written for Forsaken players and may not react to other races.
- Class foundation: hunters get their first pet through the Orc and Dwarf hunter quest lines; Night Elf
  Mages have no class quests of their own yet.
- Please report problems as GitHub issues with the quest ID. Do not paste story text into issue titles.


## License and Disclaimer

World of Warcraft: The Ashes of Lordaeron is an independent, unofficial, non-commercial fan project. It is not affiliated with, endorsed by, sponsored by, or associated with Blizzard Entertainment or Microsoft. World of Warcraft, Warcraft III, Warcraft, and their associated characters, locations, trademarks, artwork, and intellectual property belong to their respective rights holders. Third-party software and assets remain subject to their respective licenses and ownership. Licensing and distribution terms for original project contributions will be established before public release.
