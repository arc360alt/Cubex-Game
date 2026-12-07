#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__MobSpawnerTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__MobSpawnerTile_H__

// The monster spawner cage. All the work is done by MobSpawnerTileEntity.

#include "EntityTile.h"
#include "entity/TileEntity.h"
#include "../material/Material.h"

class MobSpawnerTile: public EntityTile
{
	typedef EntityTile super;
public:
	MobSpawnerTile(int id)
	:	super(id, 1 + 4 * 16, Material::stone)
	{}

	TileEntity* newTileEntity() { return TileEntityFactory::createTileEntity(TileEntityType::MobSpawner); }

	bool isSolidRender() { return false; }
	bool blocksLight() { return false; }
	int getRenderLayer() { return Tile::RENDERLAYER_ALPHATEST; }
	int getResourceCount(Random* random) { return 0; }
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__MobSpawnerTile_H__*/
