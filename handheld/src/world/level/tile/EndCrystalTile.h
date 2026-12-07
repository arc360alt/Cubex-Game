#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__EndCrystalTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__EndCrystalTile_H__

// End crystal, on top of each obsidian pillar in the End. Drawn by
// EndCrystalRenderer as a crystal spinning inside two glass cages above a
// small base (mob/endercrystal.png). Heals the ender dragon while it's nearby
// (see EnderDragon), and blows up as soon as it's hit.

#include "EntityTile.h"
#include "entity/TileEntity.h"
#include "../Level.h"
#include "../material/Material.h"

class EndCrystalTile : public EntityTile
{
	typedef EntityTile super;
public:
	static constexpr float EXPLOSION = 3.0f;

	EndCrystalTile(int id)
	:	super(id, 9 + 11 * 16, Material::explosive)   // break particles: dark gray
	{}

	TileEntity* newTileEntity() { return TileEntityFactory::createTileEntity(TileEntityType::EndCrystal); }

	int getRenderShape() { return Tile::SHAPE_INVISIBLE; }
	bool isSolidRender() { return false; }
	bool isCubeShaped() { return false; }
	bool blocksLight() { return false; }
	int getResourceCount(Random* random) { return 0; }

	void attack(Level* level, int x, int y, int z, Player* player) {
		blowUp(level, x, y, z);
	}
	void destroy(Level* level, int x, int y, int z, int data) {
		// broken some other way (creative players break instantly)
		explodeAt(level, x, y, z);
	}

	static void blowUp(Level* level, int x, int y, int z) {
		if (level->isClientSide) return;
		if (level->getTile(x, y, z) != 0) level->setTile(x, y, z, 0);
		explodeAt(level, x, y, z);
	}

private:
	static void explodeAt(Level* level, int x, int y, int z) {
		if (level->isClientSide) return;
		level->explode(NULL, x + 0.5f, y + 0.5f, z + 0.5f, EXPLOSION);
	}
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__EndCrystalTile_H__*/
