#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__EndPortalFrameTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__EndPortalFrameTile_H__

// End portal frame, found in stronghold portal rooms. Unbreakable.
// data: facing (0 south, 1 west, 2 north, 3 east) + 4 when it holds an eye of ender.
//
// Put an eye into all 12 frames around a 3x3 hole and the hole fills with
// end portal blocks (see EnderEyeItem::useOn and tryOpenPortal).

#include "Tile.h"
#include "../Level.h"
#include "../material/Material.h"

class EndPortalFrameTile : public Tile
{
	typedef Tile super;
public:
	static const int EYE_BIT = 4;
	static const int TEX_TOP = 14 + 9 * 16, TEX_SIDE = 15 + 9 * 16, TEX_BOTTOM = 15 + 10 * 16;
	static const int TEX_TOP_EYE = 8 + 11 * 16;

	EndPortalFrameTile(int id)
	:	super(id, TEX_SIDE, Material::stone)
	{}

	int getTexture(int face, int data) {
		if (face == 1) return (data & EYE_BIT) ? TEX_TOP_EYE : TEX_TOP;
		if (face == 0) return TEX_BOTTOM;
		return TEX_SIDE;
	}
	int getTexture(int face) { return getTexture(face, 0); }

	bool isSolidRender() { return false; }
	bool isCubeShaped() { return false; }
	void updateShape(LevelSource* level, int x, int y, int z) { updateDefaultShape(); }
	void updateDefaultShape() { setShape(0, 0, 0, 1, 13.0f / 16.0f, 1); }
	int getResourceCount(Random* random) { return 0; }

	static bool hasEye(Level* level, int x, int y, int z) {
		return Tile::endPortalFrame && level->getTile(x, y, z) == Tile::endPortalFrame->id &&
			(level->getData(x, y, z) & EYE_BIT) != 0;
	}

	// After an eye goes into the frame at (x, y, z): if that finished a ring of
	// 12 filled frames around a 3x3 hole, fill the hole with portal.
	static bool tryOpenPortal(Level* level, int x, int y, int z) {
		for (int cx = x - 2; cx <= x + 2; ++cx)
			for (int cz = z - 2; cz <= z + 2; ++cz) {
				if (std::abs(cx - x) != 2 && std::abs(cz - z) != 2) continue;
				bool ok = true;
				for (int i = -1; i <= 1 && ok; ++i)
					ok = hasEye(level, cx + i, y, cz - 2) && hasEye(level, cx + i, y, cz + 2) &&
						 hasEye(level, cx - 2, y, cz + i) && hasEye(level, cx + 2, y, cz + i);
				if (!ok) continue;
				for (int i = -1; i <= 1; ++i)
					for (int j = -1; j <= 1; ++j)
						level->setTileNoUpdate(cx + i, y, cz + j, Tile::endPortal->id);
				level->setTilesDirty(cx - 2, y - 1, cz - 2, cx + 2, y + 1, cz + 2);
				for (int i = -1; i <= 1; ++i)
					for (int j = -1; j <= 1; ++j)
						level->sendTileUpdated(cx + i, y, cz + j);   // (for a server's players)
				level->playSound(cx + 0.5f, y + 0.5f, cz + 0.5f, "random.explode", 1.0f, 0.6f);
				return true;
			}
		return false;
	}
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__EndPortalFrameTile_H__*/
