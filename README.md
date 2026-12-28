<h1 align="center">World of Warcraft: Ashes of Lordaeron</h1>
<div align="center">

![Status](https://img.shields.io/badge/Status-Complete-green)
![Platform](https://img.shields.io/badge/Platform-AzerothCore-blue)
![Client](https://img.shields.io/badge/Client-3.3.5a-red)
![Campaign](https://img.shields.io/badge/Campaign-Level_1--60-gold)
![Experience](https://img.shields.io/badge/Experience-Classic+-darkgreen)

</div>

<p align="center">
  <img src="assets/logo.png" width="400">
</p>

**World of Warcraft: The Ashes of Lordaeron** is a story-driven Classic+ expansion for the Forsaken. The main campaign spans levels 1–60 and develops the regions most closely associated with Lordaeron and the history of the northern Eastern Kingdoms (Tirisfal, Silverpine, Hillsbrad, Arathi, Western & Eastern Plaguelands), with hundreds of original quests, ranging from small, character-driven stories to extensive, multi-region campaigns. Every new quest is intended to contribute something worthwhile to the world, whether through characterization, atmosphere, exploration, gameplay, or narrative development. In addition to this, the Forsaken also receive the Paladin class, with its own extensive campaign and memorable characters.

[![Video 3](https://img.youtube.com/vi/6e4QGTuXkH0/maxresdefault.jpg)](https://www.youtube.com/watch?v=6e4QGTuXkH0)


## Features

<img src="assets/forsaken-paladin.png">

An extensive class-exclusive campaign has been developed for the Forsaken Paladin. It explores the complex relationship between undeath, the Holy Light, faith, duty, and the surviving traditions of Lordaeron's former knights and priests. Designed to accompany the player throughout their adventures, the Order of the Ashen Dawn features a continuous questline spanning levels 1 to 60. Unlike traditional class quests, which primarily serve to unlock new abilities and gameplay mechanics, the campaign places a strong emphasis on storytelling; with over 66 quests, tightly connected with the stories throughout the different regions.

<img src="assets/quest-hubs.png">

Several original Vanilla quests have been expanded to enrich underdeveloped regions and bring previously unfinished story arcs to a meaningful conclusion. In many cases, these additions also serve as natural narrative transitions, guiding the player towards new zones and points of interest without breaking immersion. As such, new quest hubs have been created where needed (e.g. the Dalaran quest chain now has a Forsaken camp on the hills overlooking the Dalaran dome).

The prerequisites of certain Vanilla quests have also been revised to improve narrative continuity. Many original quests reference events, characters, or accomplishments from other questlines without requiring the player to have experienced them beforehand. By introducing appropriate quest dependencies, these inconsistencies are addressed, ensuring that the narrative reflects the player's actual actions and accomplishments. The intention is to preserve the spirit of the original Vanilla experience while creating a more cohesive, interconnected world in which individual quests feel like meaningful parts of a larger, evolving narrative rather than isolated encounters.

<img src="assets/animated-events.png">

Major corner stones throughout the different regions have received special attention (within the bounds of the 3.3.5a engine). From the siege of Stromgarde in Arathi Highlands, the coming of Naxxramas over the Eastern Plaguelands, to even the rising of Dalaran city from the ruins. Small moments that enrich the story telling in-game, without taking control from the player away. NPC's now emote during their quest dialogues, and over a dozen have received new animations to further immerse yourself in the world.

| Naxxramas | Dalaran |
|:---:|:---:|
| [![Video 1](https://img.youtube.com/vi/Kjwmi43nzyI/maxresdefault.jpg)](https://www.youtube.com/watch?v=Kjwmi43nzyI) | [![Video 2](https://img.youtube.com/vi/jbzrhKa5qPA/maxresdefault.jpg)](https://www.youtube.com/watch?v=jbzrhKa5qPA) |

<img src="assets/phased-world.png">

To feel that your every step and action matters, many quest chains received phased world changes attached to them. The Battle for Hillsbrad now plays out visually as well, with the town changing as the quest chain progresses. Smaller phased world events also occur in different parts of Lordaeron; may that be the Rot Gnoll problem in Tirisfal, the Ambermill mystery, or the clearing of the Ruins of Alterac. This also goes hand in hand with animated events, bringing a visual side to your characters progression through the Forsaken campaign.

Developing relationships between the player and the inhabitants of Lordaeron has also been touched upon. Characters encountered during the earliest adventures may return throughout the campaign, appearing in different circumstances as their lives and responsibilities develop.



## Requirements
- AzerothCore WotLK, master branch. Developed and tested at commit
  `5b770ccdfaca790c0037c6ca0a753a39e0202c91` (28 Nov 2026). Newer revisions should work; schema changes in the
  world tables the module writes would show up as SQL errors at startup.
- A WoW 3.3.5a (12340) client.
- [**mod-cornerstone**](https://github.com/sacristamortis/mod-cornerstone) **1.0.0 or newer**, the shared base of these campaigns. It brings the client patch `patch-X.MPQ`.
- [mod-individual-progression](https://github.com/ZhengPeiRu21/mod-individual-progression).
- [mod-autobalance](https://github.com/azerothcore/mod-autobalance) is recommended. The dungeons and raids of the
  campaign are designed to be played solo with it.

## Installation
1. Back up your world and character databases.
2. Put `mod-cornerstone` and this module into the `modules` folder of your AzerothCore source, run CMake and build the server again.
3. Put `patch-X.MPQ` from the [release of mod-cornerstone](https://github.com/sacristamortis/mod-cornerstone/releases) into the `Data` folder of the client. **Take the old `patch-L.MPQ` out**, and delete the `Cache` folder.
4. Make the server maps again with the new patch, as the README of mod-cornerstone describes.
5. Start the worldserver. The SQL applies by itself, also over an older version. The log says whether the module has found mod-cornerstone.

**Coming from 1.0.0 or older:** Forsaken Hunters, Human Hunters and Night Elf Mages are no longer part of the module. Such characters can't log in any more after the update. Delete them or change their race **before** you update.

**After an update of mod-individual-progression** run `tools/reapply.sql` on the world database and restart the server. Its SQL puts some of the campaign's rows back, and this writes them again. Characters and finished quests are not touched. `docs/individual-progression.md` lists the rows of that module which the campaign changes; among them are the battleground quests of its envoys in the cities, which are no longer offered.

**To remove the module** take it out, build again and run `tools/uninstall-world.sql` with the server stopped.


## License and Disclaimer

World of Warcraft: The Ashes of Lordaeron is an independent, unofficial, non-commercial fan project. It is not affiliated with, endorsed by, sponsored by, or associated with Blizzard Entertainment or Microsoft. World of Warcraft, Warcraft III, Warcraft, and their associated characters, locations, trademarks, artwork, and intellectual property belong to their respective rights holders. Third-party software and assets remain subject to their respective licenses and ownership.
