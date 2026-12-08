#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__DirtTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__DirtTile_H__

//package net.minecraft.world.level.tile;

#include "../material/Material.h"
#include "../Level.h"
#include "../LevelSource.h"

#include "Tile.h"

class DirtTile: public Tile
{
	typedef Tile super;
public:
    // Grass grows back onto dirt that has grass beside it (level with it,
    // or a block up or down) and nothing solid on top, in steps tracked in
    // the dirt's data nibble: 0 = idle, 1..GROW_STEPS = a timer is running
    // (only ever one per block: that's what keeps the shared tick queue,
    // which leaf decay uses too, from filling up). Losing the grass or the
    // open top stops it and resets to 0.
    static const int GROW_STEPS = 15;
    static const int GROW_STEP_DELAY = 40; // ticks between steps (2s) -> ~30s to regrow

    /*protected*/
	DirtTile(int id, int tex)
	:	Tile(id, tex, Material::dirt)
    {
        // (no random ticks: they started extra timers on top of the one
        // running; the timers start from onPlace, neighborChanged and
        // Level::scanChunkForDirtGrowth)
        setTicking(false);
	}

    // Level::addToTickNextTick() runs the tile's tick() SYNCHRONOUSLY
    // whenever level->instaTick is set (world-gen spring placement); the
    // growth chain would then recurse across a whole field and overflow the
    // stack, so nothing is scheduled while it's on.
    void neighborChanged(Level* level, int x, int y, int z, int type) {
        startGrowing(level, x, y, z);
    }

    void onPlace(Level* level, int x, int y, int z) {
        startGrowing(level, x, y, z);
    }

    // Start the timer if there isn't one and grass could grow here
    static void startGrowing(Level* level, int x, int y, int z) {
        if (level->isClientSide || level->instaTick) return;
        if (level->getData(x, y, z) != 0) return;   // (already running)
        if (!canGrow(level, x, y, z)) return;
        level->setDataNoUpdate(x, y, z, 1);
        level->addToTickNextTick(x, y, z, Tile::dirt->id, GROW_STEP_DELAY);
    }

    void tick(Level* level, int x, int y, int z, Random* random) {
        if (level->isClientSide) return;

        const int progress = level->getData(x, y, z);
        if (progress == 0) return;   // (a stray tick: no timer running)

        if (!canGrow(level, x, y, z)) {
            level->setDataNoUpdate(x, y, z, 0);
            return;
        }
        if (progress >= GROW_STEPS) {
            if (level->getRawBrightness(x, y + 1, z) >= 4) {
                level->setTile(x, y, z, Tile::grass->id);
                return;
            }
            // too dark for now: try again a bit later
        } else {
            level->setDataNoUpdate(x, y, z, progress + 1);
        }
        if (level->instaTick) { level->setDataNoUpdate(x, y, z, 0); return; }
        level->addToTickNextTick(x, y, z, id, GROW_STEP_DELAY);
    }

    // Grass beside it (level, a block up or a block down) and an open top
    static bool canGrow(LevelSource* level, int x, int y, int z) {
        if (Tile::lightBlock[level->getTile(x, y + 1, z)] > 2) return false;
        if (level->getMaterial(x, y + 1, z)->isLiquid()) return false;
        return hasGrassNeighbor(level, x, y, z);
    }

    static bool hasGrassNeighbor(LevelSource* level, int x, int y, int z) {
        for (int dx = -1; dx <= 1; dx++) {
            for (int dz = -1; dz <= 1; dz++) {
                if (dx == 0 && dz == 0) continue;
                for (int dy = -1; dy <= 1; dy++)
                    if (level->getTile(x + dx, y + dy, z + dz) == Tile::grass->id) return true;
            }
        }
        return false;
    }
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__DirtTile_H__*/
