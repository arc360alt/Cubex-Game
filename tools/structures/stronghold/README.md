# Stronghold pieces

Java Edition stronghold pieces, exported with structure blocks. They are turned
into `handheld/src/world/level/levelgen/stronghold/StrongholdStructures.h` by:

    python3 tools/StrongholdNbtToHeader.py tools/structures/stronghold \
        handheld/src/world/level/levelgen/stronghold/StrongholdStructures.h

Blocks are translated with the village converter's table, plus a few
stronghold-only ones (stone bricks and their stairs, ladders, end portal
frames). Iron bars become glass panes, and the silverfish spawner in the portal
room is removed.

The pieces have no jigsaw blocks, so how they connect (the entrance on each
piece's +z side, its other openings and their floor heights) is listed in
`PIECES` in that script, along with each piece's weight and how many of it one
stronghold may have. `StrongholdGenerator.h` joins them into strongholds
starting from a staircase, with exactly one end portal room each.

The source textures for the End (end stone, dragon egg, ender dragon) are in
`tools/textures/end/`.
