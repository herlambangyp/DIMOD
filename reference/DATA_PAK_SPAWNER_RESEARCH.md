# DIMOD — DATA.PAK ZOMBIE SPAWNER RESEARCH

**Date:** 8 December 2026  
**Game:** Dead Island Definitive Edition  
**Branch:** feature/zombie-spawner

## Scope change

The user has explicitly paused all native reverse engineering for the zombie spawner. Do not continue Ghidra scripts, DLL analysis, global-address searches, vtable scans, or native function tracing unless the user explicitly reauthorizes that direction.

New priority: investigate the normal Data.pak modding path, especially existing game scripts/configuration and quest/encounter spawner definitions. Prefer documented modding methods and inspectable game data. No whole-engine disassembly.

## Public documentation findings

1. Overkiller's Dead Island Definitive Edition Modding Guide:
   https://steamcommunity.com/sharedfiles/filedetails/?id=3479649672
   - Identifies .scr as source files containing functions (guide labels this cautiously as "maybe C language").
   - Recommends creating Data3.pak for modified files, preserving original directory structure.
   - Demonstrates replacing files under Data0.pak with Data3.pak overrides.
   - Shows edits to player stats, skill data, and AI configuration.
   - The guide does not document a manually callable runtime zombie-spawn function.

2. Draco Agariz's Modding Guide for Dead Island DE:
   https://steamcommunity.com/sharedfiles/filedetails/?id=3558891961
   - Recommends extracting Data0.pak, preparing an empty Data3.pak, preserving directory paths, and using Data3.pak for overrides.
   - Lists zombie AI files: data/ai/zombie/vessel_data.scr and vessel_data_preset_custom_*.scr.
   - Explains these files change enemy parameters such as health and movement speed.
   - Notes modding documentation is limited.
   - Does not document an input/hotkey API or a manual runtime spawn API.

3. Nexus Mods "More Zombies" for Dead Island Definitive Edition:
   https://www.nexusmods.com/deadisland/mods/41
   - Reports doubled quest-specific zombie counts.
   - Increased random zombie count multiplier.
   - Increased maximum number of zombies that can target/attack the player simultaneously.
   - Changed spawner types for some quests.
   - This proves existing quest/encounter spawn definitions can be modified through a mod, but does not prove arbitrary manual spawn from an in-game hotkey.

## Key distinction / current conclusion

A Data.pak mod can change existing spawn definitions, counts, multipliers, and spawner types. Whether a script can create a new zombie at an arbitrary time/position from a player input remains unproven. Do not claim that .scr supports hotkeys or manual spawn until the actual script system and existing trigger scripts demonstrate it.

## Next investigation — data-only

1. Obtain a file listing of the user's Data0.pak (or inspect the relevant extracted files).
2. Locate quest/encounter/spawner definitions and scripts; identify the exact files changed by More Zombies if its archive becomes available.
3. Compare vanilla files with modded More Zombies files where possible.
4. Trace the script-level spawn declarations and trigger conditions using text search only.
5. First target a Data3.pak-only test that changes a known quest spawner/count. This validates the packaging/override path.
6. Then assess whether an existing script event can be invoked by a player-facing trigger/hotkey using documented script features.
7. If the script system has no accessible input or arbitrary runtime spawn call, report that precise limitation. Do not resume native reverse engineering automatically.

## User action needed

Provide either:
- a text listing of the contents of Data0.pak, or
- extracted relevant files/directories once their paths are identified.

Do not ask the user to analyze assembly or pseudocode. All investigation should be performed by the assistant from archive listings, text scripts, mod files, and documentation.


## Direct inspection — quest XML and arena test candidate (8 December 2026)

### Quest object definitions
`data/quests/_underlay/quests_object_defs.xml` defines a QuestObject named `Spawner` with classes `AISpawnBoxNumber`, `AIDeadBodySpawnBoxNumber`, and `AIDeadBodySpawnBoxAuto`.

### Quest XML evidence
The Act 1A quest XML references pre-existing level objects such as `Bungalow1_zombies_001` through `Bungalow1_zombies_006`. They are referenced inside `<Spawner>` elements in `type="kill"` phases. This is evidence that quest phases can wait for/track named spawner objects already placed in a level. It is not evidence that the quest XML creates a new spawner or assigns arbitrary spawn coordinates.

The TestEnemy quest XML only contains a commented example of a `kill` command referencing `AISpawnBoxNumber Zombie_surv`. Invoke scripts inspected contain `QuestStage(...)` listings and no demonstrated direct spawn function.

### Arena A-D
The four files `arena_a_simpleprogram.scr`, `arena_b_simpleprogram.scr`, `arena_c_simpleprogram.scr`, and `arena_d_simpleprogram.scr` share the same arena DSL structure, including `Spawn(s,f,f)`, `Place(s)`, `DelayBtwSpawns(f)`, `Condition(s,f)`, and `RunProgram(s,i)`. Arena identifiers map to `arena_a` through `arena_d` in `campaign_arena.scr`.

### Test candidate
A minimal diagnostic override was added at `mods/arena_single_spawn_test/data/dlc/ai/spawners/arena_a_simpleprogram.scr`. It contains one Spawn directive:
```
Spawn("JungleVillageInfected", 1.0, 0.0)
```
and launches one program sequence after a short pause. The meaning of the float arguments is not established; actual AI count must be measured in-game. The candidate is only for Arena A script override validation, not the final campaign/free-roam hotkey feature.

### Packaging reference
Overkiller's guide documents creating Data3.pak as a ZIP archive containing the `data/` root and placing it in the game's `DI` folder. Draco Agariz's guide likewise documents Data3.pak overrides preserving the original relative file path:
- https://steamcommunity.com/sharedfiles/filedetails/?id=3479649672
- https://steamcommunity.com/sharedfiles/filedetails/?id=3558891961

### Current next action
User must package the candidate's `data/` directory as Data3.pak and test Arena A. Report whether the game loads and whether an infected spawns. This is required to validate the script override path. Do not resume native reverse engineering without explicit user authorization.
