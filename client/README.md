# Client patch

Every player needs `patch-L.MPQ`.

1. Close WoW.
2. Copy `patch-L.MPQ` into your client's `Data` folder (next to `common.MPQ` and `patch.MPQ`).
3. Delete the `Cache` folder in your WoW directory, so quest text and NPC data are fetched fresh.
4. Start WoW.

## What it contains
| File | Why |
|---|---|
| `DBFilesClient\CharBaseInfo.dbc`, `CharStartOutfit.dbc`, `SkillRaceClassInfo.dbc`, `SkillLineAbility.dbc` | The four new race/class combinations in character creation, their starting outfits and skills |
| `DBFilesClient\Spell.dbc` | The campaign's spells (a quest-item spell and the Paladin mounts) |
| `DBFilesClient\Item.dbc` | Icons and models for the campaign's quest items |
| `DBFilesClient\CreatureDisplayInfo.dbc`, `CreatureDisplayInfoExtra.dbc`, `CreatureModelData.dbc` | Appearances of the campaign's principal characters and the mount models |
| `Textures\BakedNPCTextures\AshesPrincipal1-5.blp` | Baked textures for those characters |
| `Creature\UndeadHorse\Ashes*`, `Creature\MountedDeathKnight\Ashes*` | The Paladin mount models |
| `DBFilesClient\GameObjectDisplayInfo.dbc` | The appearance of one object of the Alterac Mountains |

## Optional: the city model (`tools/add_city.py`)
One late scene in the Alterac Mountains shows a large building model. It is a one-third copy of a model every
3.3.5a client already has, so the module does not ship it: the tool makes the copy from your own client and adds it,
with its flight path (`TransportAnimation.dbc`) and appearance row, to `patch-L.MPQ`. Run it once and give the
result to your players, or let each player run it.

```bash
python3 tools/add_city.py --data "/path/to/WoW/Data" --storm /path/to/libstorm.so
```
Copy `patch-L.MPQ` into `Data` first. It needs Python 3.8+ and [StormLib](https://github.com/ladislav-zezula/StormLib)
(`libstorm.so` on Linux, `StormLib.dll` on Windows). It never writes to Blizzard's archives, keeps the old file as
`patch-L.MPQ.before-city`, refuses to run twice, and stops without changing anything if a patch that outranks `L`
has its own `TransportAnimation.dbc` or `GameObjectDisplayInfo.dbc`. Without it, that scene plays without the model.

## Other client patches
WoW loads `patch-*.MPQ` files in order, and a later patch wins when two contain the same file
(numbers before letters, then A to Z). `patch-L` replaces the whole DBC files listed above. If you already use
a patch that changes any of them (custom items, classes, spells), the two must be merged into one file, for
example with Ladik's MPQ Editor and a DBC editor: take the rows with the IDs listed in the main README from
this patch and add them to yours. You can rename `patch-L.MPQ` to another free letter if `L` is taken.

The server reads the same data from the module's SQL (`*_dbc` tables), so the server's own DBC files need no
changes.
