# Village structures

`plains/*.nbt` are Java Edition structure files for the plains village pieces.
The game doesn't read them at runtime. `tools/VillageNbtToHeader.py` converts them into
`handheld/src/world/level/levelgen/village/VillageStructures.h`, which is compiled in.

After adding or editing an `.nbt` file, regenerate the header from the repo root:

    python3 tools/VillageNbtToHeader.py tools/structures/village/plains \
        handheld/src/world/level/levelgen/village/VillageStructures.h

Then do a clean rebuild (the Makefile doesn't track header changes).

* New pieces must be listed in `PIECES` in the script (weight, max per village, building or centre).
* Blocks the game doesn't have are swapped for similar ones in `BLOCK_MAP`. The script
  stops with an error on any block that has no mapping.
* Chest loot table names from the `.nbt` files are kept in the header (`VillageChest`)
  for a future loot system.
