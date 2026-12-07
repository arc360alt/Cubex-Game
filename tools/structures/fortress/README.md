# Nether fortress pieces

Java Edition nether fortress pieces, exported with structure blocks. They are
turned into `handheld/src/world/level/levelgen/fortress/FortressStructures.h` by:

    python3 tools/FortressNbtToHeader.py tools/structures/fortress \
        handheld/src/world/level/levelgen/fortress/FortressStructures.h

These pieces have no jigsaw blocks, so how they connect (the entrance on each
piece's +z side and its other openings) is listed in `PIECES` in that script.
`FortressGenerator.h` joins them into fortresses: bridges branching from a
central crossing, castle corridors (with loot chests) and blaze spawner thrones.

The source textures for the fortress update (blaze, blaze rod/powder, ender
pearl, eye of ender, nether bricks) are in `tools/textures/nether/`.
