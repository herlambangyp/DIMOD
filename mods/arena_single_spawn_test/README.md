# DIMOD — Arena Single-Spawn Test

This is a **diagnostic Data3.pak override**, not the final free-roam DIMOD hotkey spawner.

## Install

Copy the included `data` directory into a workspace and create `Data3.pak` from it. The archive must contain the path:

`data/dlc/ai/spawners/arena_a_simpleprogram.scr`

Place `Data3.pak` in the game's `DI` directory (next to Data0.pak).

## Test

1. Back up any existing `Data3.pak`.
2. Start Dead Island Definitive Edition.
3. Enter Arena A (the arena map named `arena_a`).
4. Wait at least 5 seconds after the arena sequence starts.
5. Check whether a Jungle Village infected appears near the player/arena spawn area.

The test contains exactly one `Spawn(...)` declaration and runs one program sequence. The numeric arguments of the arena `Spawn(s,f,f)` directive have not yet been fully documented, so the actual number of AI produced must be confirmed in-game; do not assume this is already a verified one-zombie result.

To disable the test, remove `Data3.pak` or restore the backup.

## Important limitation

This test only checks that the existing arena script override and its arena spawn DSL work. It does not create a general-purpose hotkey or spawn zombies in campaign/free-roam.