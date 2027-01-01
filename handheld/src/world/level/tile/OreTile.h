#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__OreTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__OreTile_H__

//package net.minecraft.world.level.tile;

#include "../../../util/Random.h"
#include "../material/Material.h"

#include "Tile.h"
#include "../../item/DyePowderItem.h"

class OreTile: public Tile
{
public:
    // baseId: the ore a deepslate ore drops and acts as (-1: itself)
    OreTile(int id, int tex, int baseId = -1)
	:	Tile(id, tex, Material::stone), baseId(baseId)
	{
    }

    int getResource(int data, Random* random) {
        const int b = base();
        if (b == Tile::coalOre->id) return Item::coal->id;
        if (b == Tile::emeraldOre->id) return Item::emerald->id;
        if (b == Tile::lapisOre->id) return Item::dye_powder->id;
        if (Tile::quartzOre && b == Tile::quartzOre->id) return Item::netherQuartz->id;
        return id;   // (iron and gold drop the ore block itself)
    }

    int getResourceCount(Random* random) {
        if (base() == Tile::lapisOre->id) return 4 + random->nextInt(5);
        return 1;
    }

    int base() const { return baseId >= 0 ? baseId : id; }
    int baseId;

protected:
    //@Override
    int getSpawnResourcesAuxValue(int data) {
        // lapis spawns blue dye
        if (base() == Tile::lapisOre->id) return DyePowderItem::BLUE;
        return 0;
    }
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__OreTile_H__*/
