#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__PortalTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__PortalTile_H__

// Nether portal block.
//
// Lit with flint and steel inside an obsidian frame (inside 2..21 wide,
// 3..21 tall, like Java Edition; the smallest frame is 4x5 with no corners
// needed). Rendered as a thin purple sheet, has no collision, and breaks
// (along with the rest of the sheet) when its frame is broken.
//
// data: 0 = sheet runs along X (thin in Z), 1 = sheet runs along Z (thin in X)

#include "Tile.h"
#include "../Level.h"
#include "../material/Material.h"
#include "FireTile.h"

class PortalTile : public Tile
{
	typedef Tile super;
public:
	static const int TEXTURE = 4 + 11 * 16; // solid purple slot in terrain.png
	static const int MIN_WIDTH = 2, MAX_WIDTH = 21;
	static const int MIN_HEIGHT = 3, MAX_HEIGHT = 21;

	PortalTile(int id)
	:	super(id, TEXTURE, Material::portal)
	{}

	bool isSolidRender() { return false; }
	bool isCubeShaped() { return false; }
	bool mayPick() { return false; }
	int getResourceCount(Random* random) { return 0; }

	AABB* getAABB(Level* level, int x, int y, int z) { return NULL; }

	void updateShape(LevelSource* level, int x, int y, int z) {
		// thin like a glass pane (2/16 of a block)
		const float a = 7.0f / 16.0f, b = 9.0f / 16.0f;
		if ((level->getData(x, y, z) & 1) == 0) setShape(0, 0, a, 1, 1, b);
		else                                     setShape(a, 0, 0, b, 1, 1);
	}
	void updateDefaultShape() { setShape(0, 0, 7.0f / 16.0f, 1, 1, 9.0f / 16.0f); }

	bool shouldRenderFace(LevelSource* level, int x, int y, int z, int face) {
		// one seamless sheet: hide faces between portal blocks
		if (level->getTile(x, y, z) == id) return false;
		return true;
	}

	void neighborChanged(Level* level, int x, int y, int z, int type) {
		// each block needs portal or obsidian on all four sides within the sheet;
		// removing one cascades through the whole portal
		int axis = level->getData(x, y, z) & 1;
		int dx = axis == 0 ? 1 : 0, dz = axis == 0 ? 0 : 1;
		if (!isFrameOrPortal(level, x, y + 1, z) || !isFrameOrPortal(level, x, y - 1, z) ||
			!isFrameOrPortal(level, x + dx, y, z + dz) || !isFrameOrPortal(level, x - dx, y, z - dz)) {
			level->setTile(x, y, z, 0);
		}
	}

	// Try to light a portal whose inside contains (x, y, z). Returns true if one was made.
	static bool trySpawnPortal(Level* level, int x, int y, int z) {
		for (int axis = 0; axis < 2; ++axis) {
			int x0, y0, z0, w, h;
			if (findFrame(level, x, y, z, axis, x0, y0, z0, w, h)) {
				fill(level, x0, y0, z0, axis, w, h);
				return true;
			}
		}
		return false;
	}

	// Build a fresh portal frame (inside 2x3) with its lower-left inside block at
	// (x, y, z), clearing a small room around it. Used when travelling and no
	// portal exists near the destination.
	static void buildPortal(Level* level, int x, int y, int z, int axis) {
		int dx = axis == 0 ? 1 : 0, dz = axis == 0 ? 0 : 1;
		int px = dz, pz = dx; // across the sheet
		for (int a = -1; a <= 2; ++a)
			for (int s = -1; s <= 1; ++s)
				for (int h = -1; h <= 3; ++h) {
					int bx = x + dx * a + px * s, by = y + h, bz = z + dz * a + pz * s;
					bool frame = s == 0 && (a == -1 || a == 2 || h == -1 || h == 3);
					if (frame) level->setTileNoUpdate(bx, by, bz, Tile::obsidian->id);
					else if (h == -1) {
						// floor to step out onto
						if (!Tile::solid[level->getTile(bx, by, bz)])
							level->setTileNoUpdate(bx, by, bz, Tile::obsidian->id);
					}
					else if (h < 3 || s == 0) level->setTileNoUpdate(bx, by, bz, 0);
				}
		fill(level, x, y, z, axis, 2, 3);
		level->setTilesDirty(x - 2, y - 2, z - 2, x + 3, y + 4, z + 3);
		// (the NoUpdate writes don't tell listeners: a server's players need to hear)
		for (int a = -1; a <= 2; ++a)
			for (int s = -1; s <= 1; ++s)
				for (int h = -1; h <= 3; ++h)
					level->sendTileUpdated(x + dx * a + px * s, y + h, z + dz * a + pz * s);
	}

private:
	static bool isEmpty(Level* level, int x, int y, int z) {
		int t = level->getTile(x, y, z);
		return t == 0 || t == Tile::fire->id;
	}
	static bool isFrame(Level* level, int x, int y, int z) {
		return level->getTile(x, y, z) == Tile::obsidian->id;
	}
	static bool isFrameOrPortal(Level* level, int x, int y, int z) {
		int t = level->getTile(x, y, z);
		return t == Tile::obsidian->id || (Tile::portalTile && t == Tile::portalTile->id);
	}

	static bool findFrame(Level* level, int x, int y, int z, int axis, int& x0, int& y0, int& z0, int& w, int& h) {
		if (!isEmpty(level, x, y, z)) return false;
		int dx = axis == 0 ? 1 : 0, dz = axis == 0 ? 0 : 1;

		// bottom of the inside
		int by = y;
		while (by > 1 && y - by < MAX_HEIGHT && isEmpty(level, x, by - 1, z)) --by;
		if (!isFrame(level, x, by - 1, z)) return false;

		// left and right walls along the bottom row
		int left = 0;
		while (left < MAX_WIDTH && isEmpty(level, x - dx * (left + 1), by, z - dz * (left + 1))) ++left;
		int right = 0;
		while (right < MAX_WIDTH && isEmpty(level, x + dx * (right + 1), by, z + dz * (right + 1))) ++right;
		w = left + right + 1;
		if (w < MIN_WIDTH || w > MAX_WIDTH) return false;
		x0 = x - dx * left; z0 = z - dz * left; y0 = by;

		// rows upward: each row is empty with obsidian at both ends, until an all-obsidian top
		h = 0;
		while (h <= MAX_HEIGHT) {
			int ry = y0 + h;
			bool top = true;
			for (int i = 0; i < w; ++i)
				if (!isFrame(level, x0 + dx * i, ry, z0 + dz * i)) { top = false; break; }
			if (top) break;
			if (!isFrame(level, x0 - dx, ry, z0 - dz) || !isFrame(level, x0 + dx * w, ry, z0 + dz * w)) return false;
			for (int i = 0; i < w; ++i)
				if (!isEmpty(level, x0 + dx * i, ry, z0 + dz * i)) return false;
			++h;
		}
		if (h < MIN_HEIGHT || h > MAX_HEIGHT) return false;

		// obsidian floor under the whole inside
		for (int i = 0; i < w; ++i)
			if (!isFrame(level, x0 + dx * i, y0 - 1, z0 + dz * i)) return false;
		return true;
	}

	static void fill(Level* level, int x0, int y0, int z0, int axis, int w, int h) {
		int dx = axis == 0 ? 1 : 0, dz = axis == 0 ? 0 : 1;
		// no neighbour updates while filling, or half-built sheets would break themselves
		for (int i = 0; i < w; ++i)
			for (int j = 0; j < h; ++j)
				level->setTileAndDataNoUpdate(x0 + dx * i, y0 + j, z0 + dz * i, Tile::portalTile->id, axis);
		level->setTilesDirty(x0 - 1, y0 - 1, z0 - 1, x0 + dx * w + 1, y0 + h + 1, z0 + dz * w + 1);
		for (int i = 0; i < w; ++i)
			for (int j = 0; j < h; ++j)
				level->sendTileUpdated(x0 + dx * i, y0 + j, z0 + dz * i);   // (for a server's players)
	}
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__PortalTile_H__*/
