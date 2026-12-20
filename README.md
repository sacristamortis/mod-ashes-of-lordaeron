<h1 align="center">World of Warcraft: The Ashes of Lordaeron</h1>
<div align="center">

![Status](https://img.shields.io/badge/Status-In_Development-orange)
![Platform](https://img.shields.io/badge/Platform-AzerothCore-blue)
![Client](https://img.shields.io/badge/Client-3.3.5a-red)
![Campaign](https://img.shields.io/badge/Campaign-Level_1--60-gold)
![Experience](https://img.shields.io/badge/Experience-Classic+-darkgreen)

</div>

**World of Warcraft: The Ashes of Lordaeron** is a story-driven Classic+ expansion for the Forsaken. The main campaign spans levels 1–60 and develops the regions most closely associated with Lordaeron and the history of the northern Eastern Kingdoms (Tirisfal, Silverpine, Hillsbrad, Arathi, Western & Eastern Plaguelands), with hundreds of original quests, ranging from small, character-driven stories to extensive, multi-region campaigns. Every new quest is intended to contribute something worthwhile to the world, whether through characterization, atmosphere, exploration, gameplay, or narrative development. In addition to this, the Forsaken also receive the Paladin class, with its own extensive campaign and memorable characters.



## Features

<img src="assets/forsaken-paladin.png">

An extensive class-exclusive campaign has been developed for the Forsaken Paladins. It explores the complex relationship between undeath, the Holy Light, faith, duty, and the surviving traditions of Lordaeron's former knights and priests. Designed to accompany the player throughout their adventures, the Order of the Ashen Dawn features a continuous questline spanning levels 1 to 60. Unlike traditional class quests, which primarily serve to unlock new abilities and gameplay mechanics, the campaign places a strong emphasis on storytelling; with over 66 quests, tightly connected with the stories throughout the different regions.

<img src="assets/quest-hubs.png">

Several original Vanilla quests have been expanded to enrich underdeveloped regions and bring previously unfinished story arcs to a meaningful conclusion. In many cases, these additions also serve as natural narrative transitions, guiding the player towards new zones and points of interest without breaking immersion. As such, new quest hubs have been created where needed (e.g. the Dalaran quest chain now has a Forsaken camp on the hills overlooking the Dalaran dome).

The prerequisites of certain Vanilla quests have also been revised to improve narrative continuity. Many original quests reference events, characters, or accomplishments from other questlines without requiring the player to have experienced them beforehand. By introducing appropriate quest dependencies, these inconsistencies are addressed, ensuring that the narrative reflects the player's actual actions and accomplishments. The intention is to preserve the spirit of the original Vanilla experience while creating a more cohesive, interconnected world in which individual quests feel like meaningful parts of a larger, evolving narrative rather than isolated encounters.

<img src="assets/animated-events.png">

Major corner stones throughout the different regions have received special attention (within the bounds of the 3.3.5a engine). From the siege of Stromgarde in Arathi Highlands, the coming of Naxxramas over the Eastern Plaguelands, to even the rising of Dalaran city from the ruins. Small moments that enrich the story telling in-game, without taking control from the player away. NPC's now emote during their quest dialogues, move throughout their camps and villages, and over a dozen have received new animations, to further immerse yourself in the world.

[![Video preview](https://img.youtube.com/vi/jbzrhKa5qPA/maxresdefault.jpg)](https://www.youtube.com/watch?v=jbzrhKa5qPA)

<img src="assets/phased-world.png">

To feel that your every step and action matters, many quest chains received phased world changes attached to them. The Battle for Hillsbrad now plays out visually as well, with the town changing as the quest chain progresses. Smaller phased world events also occur in different parts of Lordaeron; may that be the Rot Gnoll problem in Tirisfal, the Ambermill mystery, or the clearing of the Ruins of Alterac. This also goes hand in hand with animated events, bringing a visual side to your characters progression through the Forsaken campaign.

Yet this is also touches on developing relationships between the player and the inhabitants of Lordaeron. Characters encountered during the earliest adventures may return throughout the campaign, appearing in different circumstances as their lives and responsibilities develop.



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
