#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__DragonEggTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__DragonEggTile_H__

// The dragon egg, left on top of the exit fountain when the ender dragon dies.
// A trophy: mine it and take it home.

#include "Tile.h"
#include "../material/Material.h"

class DragonEggTile : public Tile
{
	typedef Tile super;
public:
	DragonEggTile(int id, int tex)
	:	super(id, tex, Material::stone)
	{}

	bool isSolidRender() { return false; }
	bool isCubeShaped() { return false; }
	void updateShape(LevelSource* level, int x, int y, int z) { updateDefaultShape(); }
	void updateDefaultShape() { setShape(1.0f / 16, 0, 1.0f / 16, 15.0f / 16, 1, 15.0f / 16); }
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__DragonEggTile_H__*/
