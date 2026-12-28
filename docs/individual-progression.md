# Rows of mod-individual-progression that this module changes

The Ashes of Lordaeron is installed after Individual Progression and changes some of its rows. Without Individual Progression these statements do nothing. After an update of Individual Progression run `tools/reapply.sql` on the world database; the server writes the campaign's rows again at its next start.

## Removed: battleground quests of its envoys
Its battleground envoys in the cities no longer offer quests. The quests themselves stay in the database.

| Person | Quests no longer offered |
|---|---|
| Stormpike Quartermaster (12096) | 7122 |
| Frostwolf Quartermaster (12097) | 7124 |
| Horde Warbringer (115350) | 8368, 8369, 8370, 8387, 8389, 8390, 8426, 8427, 8428, 8429, 8430, 8431, 8432, 8433, 8434, 8435, 8436, 8437, 8438, 8439, 8440, 8441, 8442, 8443, 13475, 13476 |
| Alliance Brigadier General (115351) | 8372, 8374, 8375, 8383, 8384, 8386, 8391, 8392, 8393, 8394, 8395, 8396, 8397, 8398, 8399, 8400, 8401, 8402, 8403, 8404, 8405, 8406, 8407, 8408, 13477, 13478 |
| Horde Warbringer (215350) | 8367, 8388, 11339, 11340, 11341, 11342 |

## Written at every start: the experience of quests
That module gives quests their original experience from its table `custom_quest_xp`. This one puts 655 rows of its own there whenever they are missing or differ: 589 for the campaign's quests, and 66 for original quests whose level the campaign changes. The values are in `src/shared/ashes_quest_xp_data.h`. They count only while `IndividualProgression.QuestXPFix` is on, which is the default.

## Changed
| Table | Row | Columns |
|---|---|---|
| `creature` | 695010 | phaseMask |
| `creature` | 695014 | phaseMask |
| `creature` | 695015 | phaseMask |
| `creature` | 695026 | phaseMask |
| `creature` | 695027 | phaseMask |
| `creature` | 695081 | phaseMask |
| `creature` | 695082 | phaseMask |
| `creature` | 695083 | phaseMask |
| `creature` | 695084 | phaseMask |
| `creature` | 695085 | phaseMask |
| `creature` | 695086 | phaseMask |
| `creature` | 695087 | phaseMask |
| `creature` | 695088 | phaseMask |
| `creature_template` | 614693 | minlevel, maxlevel |
| `gameobject` | 361002 | spawnMask |
