#ifndef NET_MINECRAFT_WORLD_ITEM__LogTileItem_H__
#define NET_MINECRAFT_WORLD_ITEM__LogTileItem_H__

//package net.minecraft.world.item;

#include "AuxDataTileItem.h"
#include "../level/tile/TreeTile.h"

// Logs: one item for all the species, named after the one it is
// (tile.log.oak / .spruce / .birch)
class LogTileItem: public AuxDataTileItem
{
    typedef AuxDataTileItem super;
public:
    LogTileItem(int id, Tile* parentTile)
    :   super(id, parentTile)
    {
    }

    /*@Override*/
    std::string getDescriptionId(const ItemInstance* instance) const {
        static const char* SPECIES[] = { "oak", "spruce", "birch", "oak" };
        return TileItem::getDescriptionId() + "." + SPECIES[instance->getAuxValue() & TreeTile::TYPE_MASK];
    }
};

#endif /*NET_MINECRAFT_WORLD_ITEM__LogTileItem_H__*/
