#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__EndPortalTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__EndPortalTile_H__

// End portal: a flat dark gray sheet lying in the middle of the frame (and in
// the exit fountain once the dragon is dead). Walk in and you're taken to the
// End, or out of it (Minecraft::tickPortal). Unbreakable, no collision.

#include "Tile.h"
#include "../Level.h"
#include "../material/Material.h"

class EndPortalTile : public Tile
{
	typedef Tile super;
public:
	static const int TEXTURE = 9 + 11 * 16;

	EndPortalTile(int id)
	:	super(id, TEXTURE, Material::portal)
	{}

	bool isSolidRender() { return false; }
	bool isCubeShaped() { return false; }
	bool mayPick() { return false; }
	int getResourceCount(Random* random) { return 0; }
	AABB* getAABB(Level* level, int x, int y, int z) { return NULL; }

	void updateShape(LevelSource* level, int x, int y, int z) { updateDefaultShape(); }
	void updateDefaultShape() { setShape(0, 0, 0, 1, 12.0f / 16.0f, 1); }

	bool shouldRenderFace(LevelSource* level, int x, int y, int z, int face) {
		// one seamless surface: only the top, and only sides facing out of the pool
		if (face == 0) return false;
		if (level->getTile(x, y, z) == id) return false;
		return super::shouldRenderFace(level, x, y, z, face);
	}
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__EndPortalTile_H__*/
