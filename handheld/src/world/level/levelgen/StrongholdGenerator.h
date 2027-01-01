#ifndef NET_MINECRAFT_WORLD_LEVEL_LEVELGEN__StrongholdGenerator_H__
#define NET_MINECRAFT_WORLD_LEVEL_LEVELGEN__StrongholdGenerator_H__

// Strongholds, built from the Java Edition structure pieces in
// stronghold/StrongholdStructures.h (see tools/StrongholdNbtToHeader.py).
//
// Eight of them sit in a ring 1600-2400 blocks out from the middle of the world
// (and always at least 1500 blocks from the world spawn), spread evenly around
// it like Java Edition's first ring. Each one starts with a staircase going
// down, branches out through corridors, crossings and more stairs, and has
// libraries (with chests) and exactly one end portal room. Eyes of ender lead
// to the portal room.
//
// Layouts depend only on the world seed, so each decoration window writes just
// the part of a stronghold that falls inside it.

#include "stronghold/StrongholdStructures.h"
#include "../Level.h"
#include "../tile/Tile.h"
#include "../tile/entity/ChestTileEntity.h"
#include "../../item/Item.h"
#include "../../item/ItemInstance.h"
#include "../../../util/Random.h"
#include "../../../util/Mth.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>
#include <memory>
#include <algorithm>

class StrongholdGenerator
{
public:
	static const int COUNT = 8;
	static const int MIN_SPAWN_DISTANCE = 1500;
	static const int START_FLOOR = 44 + LEVEL_Y_OFFSET;    // top of the first staircase
	static const int MAX_RADIUS = 72;
	static const int MAX_DEPTH = 16;
	static const int MAX_PIECES = 60;
	static const int MIN_PIECES = 20;

	struct Piece {
		const StrongholdPieceDef* def;
		int rot, ox, oy, oz;
		int x0, y0, z0, x1, y1, z1;
	};
	struct Box { int x0, y0, z0, x1, y1, z1; };
	struct Layout {
		std::vector<Piece> pieces;
		std::vector<Box> plugs;
		Box bounds;
		int portalX, portalY, portalZ;   // middle of the portal frame ring
		bool hasPortal;
	};

	StrongholdGenerator(Level* level, long seed)
	:	level(level), seed(seed), placed(false)
	{}

	// Write the parts of any stronghold inside [x0, x0+16) x [z0, z0+16).
	void writeWindow(int wx0, int wz0) {
		if (!level->isInfinite()) return;
		ensurePlaced();
		int wx1 = wx0 + 15, wz1 = wz0 + 15;
		for (int i = 0; i < COUNT; ++i) {
			const Layout& l = *layouts[i];
			if (l.bounds.x1 < wx0 || l.bounds.x0 > wx1 || l.bounds.z1 < wz0 || l.bounds.z0 > wz1) continue;
			for (size_t p = 0; p < l.pieces.size(); ++p)
				writePiece(l.pieces[p], wx0, wz0, wx1, wz1);
			for (size_t p = 0; p < l.plugs.size(); ++p)
				fillBox(l.plugs[p], wx0, wz0, wx1, wz1);
		}
	}

	// The nearest stronghold's portal room.
	bool findNearest(int x, int z, int maxDistance, int& sx, int& sy, int& sz) {
		if (!level->isInfinite()) return false;
		ensurePlaced();
		long long best = -1;
		for (int i = 0; i < COUNT; ++i) {
			const Layout& l = *layouts[i];
			long long dx = l.portalX - x, dz = l.portalZ - z, d = dx * dx + dz * dz;
			if (d > (long long)maxDistance * maxDistance) continue;
			if (best < 0 || d < best) { best = d; sx = l.portalX; sy = l.portalY; sz = l.portalZ; }
		}
		return best >= 0;
	}

private:
	// ------------------------------------------------------------------
	// Where the strongholds go
	// ------------------------------------------------------------------
	void ensurePlaced() {
		std::lock_guard<std::mutex> lock(mutex);
		if (placed) return;
		placed = true;
		uint32_t s = (uint32_t)seed ^ (uint32_t)((int64_t)seed >> 32) ^ 0x57A0C4D5u;
		Random rnd((long)s);
		const Pos spawn = level->getSharedSpawnPos();
		float start = rnd.nextFloat() * Mth::PI * 2;
		for (int i = 0; i < COUNT; ++i) {
			float angle = start + i * Mth::PI * 2 / COUNT + (rnd.nextFloat() - 0.5f) * 0.5f;
			float dist = 1600.0f + rnd.nextInt(800);
			int cx = 0, cz = 0;
			// keep well away from wherever the world spawn ended up
			for (int tries = 0; tries < 16; ++tries) {
				cx = (int)(std::cos(angle) * dist);
				cz = (int)(std::sin(angle) * dist);
				float dx = (float)(cx - spawn.x), dz = (float)(cz - spawn.z);
				if (dx * dx + dz * dz >= (float)(MIN_SPAWN_DISTANCE + MAX_RADIUS) * (MIN_SPAWN_DISTANCE + MAX_RADIUS)) break;
				dist += 100;
			}
			layouts[i] = std::make_shared<const Layout>(build(cx, cz, rnd.nextInt()));
		}
	}

	// ------------------------------------------------------------------
	// Layout (same scheme as FortressGenerator)
	// ------------------------------------------------------------------
	static void rotXZ(int rot, int lx, int lz, int sx, int sz, int& wx, int& wz) {
		switch (rot & 3) {
			case 0:  wx = lx;          wz = lz;          break;
			case 1:  wx = sz - 1 - lz; wz = lx;          break;
			case 2:  wx = sx - 1 - lx; wz = sz - 1 - lz; break;
			default: wx = lz;          wz = sx - 1 - lx; break;
		}
	}
	static void unrotXZ(int rot, int wx, int wz, int sx, int sz, int& lx, int& lz) {
		switch (rot & 3) {
			case 0:  lx = wx;          lz = wz;          break;
			case 1:  lx = wz;          lz = sz - 1 - wx; break;
			case 2:  lx = sx - 1 - wx; lz = sz - 1 - wz; break;
			default: lx = sx - 1 - wz; lz = wx;          break;
		}
	}
	static int dirX(int d) { return d == 1 ? 1 : d == 3 ? -1 : 0; }
	static int dirZ(int d) { return d == 2 ? 1 : d == 0 ? -1 : 0; }

	struct Exit { int x, z, dir, floorY, depth; };

	static Piece makePiece(const StrongholdPieceDef* def, int rot, int ox, int oy, int oz) {
		Piece p;
		p.def = def; p.rot = rot; p.ox = ox; p.oy = oy; p.oz = oz;
		int fx = (rot & 1) ? def->sz : def->sx, fz = (rot & 1) ? def->sx : def->sz;
		p.x0 = ox; p.x1 = ox + fx - 1;
		p.y0 = oy; p.y1 = oy + def->sy - 1;
		p.z0 = oz; p.z1 = oz + fz - 1;
		return p;
	}

	// piece entered from the outside cell (x, z) heading in direction dir
	static Piece pieceAt(const StrongholdPieceDef* def, int x, int z, int dir, int floorY) {
		int ex, ez;
		rotXZ(dir, def->entranceX, def->sz - 1, def->sx, def->sz, ex, ez);
		return makePiece(def, dir, x - ex, floorY - def->entranceFloorY, z - ez);
	}

	static void exitsOf(const Piece& p, int depth, std::vector<Exit>& out) {
		const StrongholdPieceDef* d = p.def;
		for (int i = 0; i < d->exitCount; ++i) {
			int bx, bz;
			rotXZ(p.rot, d->exits[i].x, d->exits[i].z, d->sx, d->sz, bx, bz);
			Exit e;
			e.dir = (d->exits[i].dir + p.rot) & 3;
			e.x = p.ox + bx + dirX(e.dir);
			e.z = p.oz + bz + dirZ(e.dir);
			e.floorY = p.oy + d->exits[i].floorY;
			e.depth = depth;
			out.push_back(e);
		}
	}

	// brick up an opening (the cell behind the exit, 3 wide, 3 high)
	static Box plugFor(int x, int z, int dir, int floorY) {
		int bx = x - dirX(dir), bz = z - dirZ(dir);
		int px = dirZ(dir) != 0 ? 1 : 0, pz = dirX(dir) != 0 ? 1 : 0;
		Box b = { bx - px, floorY + 1, bz - pz, bx + px, floorY + 3, bz + pz };
		return b;
	}

	static bool overlaps(const Piece& a, const Piece& b) {
		return a.x0 <= b.x1 && a.x1 >= b.x0 && a.z0 <= b.z1 && a.z1 >= b.z0 && a.y0 <= b.y1 && a.y1 >= b.y0;
	}

	static const StrongholdPieceDef* byName(const char* name) {
		for (int i = 0; i < STRONGHOLD_PIECE_COUNT; ++i)
			if (std::strcmp(STRONGHOLD_PIECES[i].name, name) == 0) return &STRONGHOLD_PIECES[i];
		return NULL;
	}

	static Layout build(int cx, int cz, int salt) {
		Random rnd((long)salt);
		const StrongholdPieceDef* stairs = byName("stairs_down");
		const StrongholdPieceDef* portal = byName("portal_room");

		Layout best;
		best.hasPortal = false;
		for (int attempt = 0; attempt < 12; ++attempt) {
			Layout l;
			l.hasPortal = false;
			int counts[STRONGHOLD_PIECE_COUNT] = {0};

			// the first staircase, its top bricked up
			int rot = rnd.nextInt(4);
			Piece start = makePiece(stairs, rot, cx - stairs->sx / 2, START_FLOOR - stairs->entranceFloorY, cz - stairs->sz / 2);
			l.pieces.push_back(start);
			{
				int ex, ez;
				rotXZ(rot, stairs->entranceX, stairs->sz - 1, stairs->sx, stairs->sz, ex, ez);
				int dir = (2 + rot) & 3;
				l.plugs.push_back(plugFor(start.ox + ex + dirX(dir), start.oz + ez + dirZ(dir), dir, START_FLOOR));
			}
			std::vector<Exit> open;
			exitsOf(start, 1, open);

			while (!open.empty()) {
				int pick = rnd.nextInt((int)open.size());
				Exit e = open[pick];
				open[pick] = open.back();
				open.pop_back();

				bool done = false;
				if (e.depth <= MAX_DEPTH && (int)l.pieces.size() < MAX_PIECES) {
					for (int tries = 0; tries < 6 && !done; ++tries) {
						const StrongholdPieceDef* next = NULL;
						// the portal room, once, well inside (and not as the only way on,
						// which would end the stronghold there)
						if (!l.hasPortal && (int)l.pieces.size() >= MIN_PIECES / 2 &&
							((!open.empty() && rnd.nextInt(4) == 0) || (int)l.pieces.size() > MAX_PIECES - 10 || open.empty() && (int)l.pieces.size() >= MIN_PIECES))
							next = portal;
						else {
							int total = 0;
							for (int i = 0; i < STRONGHOLD_PIECE_COUNT; ++i)
								if (counts[i] < STRONGHOLD_PIECES[i].maxCount) total += STRONGHOLD_PIECES[i].weight;
							int r = rnd.nextInt(total);
							for (int i = 0; i < STRONGHOLD_PIECE_COUNT && !next; ++i) {
								if (counts[i] >= STRONGHOLD_PIECES[i].maxCount) continue;
								r -= STRONGHOLD_PIECES[i].weight;
								if (r < 0) next = &STRONGHOLD_PIECES[i];
							}
						}
						if (!next) break;
						Piece p = pieceAt(next, e.x, e.z, e.dir, e.floorY);
						if (p.y0 < 5) continue;
						if (std::max(std::abs(p.x0 - cx), std::abs(p.x1 - cx)) > MAX_RADIUS ||
							std::max(std::abs(p.z0 - cz), std::abs(p.z1 - cz)) > MAX_RADIUS) continue;
						bool clear = true;
						for (size_t i = 0; i < l.pieces.size() && clear; ++i)
							if (overlaps(p, l.pieces[i])) clear = false;
						if (!clear) continue;

						l.pieces.push_back(p);
						counts[next - STRONGHOLD_PIECES]++;
						exitsOf(p, e.depth + 1, open);
						if (next == portal) {
							l.hasPortal = true;
							int px, pz;
							rotXZ(p.rot, 5, 5, portal->sx, portal->sz, px, pz);
							l.portalX = p.ox + px; l.portalY = p.oy + 3; l.portalZ = p.oz + pz;
						}
						done = true;
					}
				}
				if (!done) l.plugs.push_back(plugFor(e.x, e.z, e.dir, e.floorY));
			}
			// keep the best: a portal room first, then size
			if (attempt == 0 || (l.hasPortal && !best.hasPortal) ||
				(l.hasPortal == best.hasPortal && l.pieces.size() > best.pieces.size()))
				best = l;
			if (best.hasPortal && (int)best.pieces.size() >= MIN_PIECES) break;
		}
		if (!best.hasPortal) { best.portalX = cx; best.portalY = START_FLOOR; best.portalZ = cz; }

		Box& b = best.bounds;
		b.x0 = b.y0 = b.z0 = 1 << 30; b.x1 = b.y1 = b.z1 = -(1 << 30);
		for (size_t i = 0; i < best.pieces.size(); ++i) {
			const Piece& p = best.pieces[i];
			b.x0 = std::min(b.x0, p.x0); b.y0 = std::min(b.y0, p.y0); b.z0 = std::min(b.z0, p.z0);
			b.x1 = std::max(b.x1, p.x1); b.y1 = std::max(b.y1, p.y1); b.z1 = std::max(b.z1, p.z1);
		}
		return best;
	}

	// ------------------------------------------------------------------
	// Writing blocks
	// ------------------------------------------------------------------
	uint32_t blockHash(int x, int y, int z) const {
		uint32_t s = (uint32_t)seed ^ ((uint32_t)x * 0x9E3779B1u) ^ ((uint32_t)z * 0x85EBCA77u) ^ ((uint32_t)y * 0xC2B2AE3Du);
		s ^= s >> 16; s *= 0x7FEB352Du; s ^= s >> 15; s *= 0x846CA68Bu; s ^= s >> 16;
		return s;
	}

	void writePiece(const Piece& p, int wx0, int wz0, int wx1, int wz1) {
		int x0 = std::max(p.x0, wx0), x1 = std::min(p.x1, wx1);
		int z0 = std::max(p.z0, wz0), z1 = std::min(p.z1, wz1);
		if (x0 > x1 || z0 > z1) return;
		const StrongholdPieceDef* d = p.def;
		const StrongholdBlock* pal = d->palettes[p.rot & 3];
		for (int x = x0; x <= x1; ++x)
			for (int z = z0; z <= z1; ++z) {
				int lx, lz;
				unrotXZ(p.rot, x - p.ox, z - p.oz, d->sx, d->sz, lx, lz);
				for (int ly = 0; ly < d->sy; ++ly) {
					int y = p.oy + ly;
					if (y < 1 || y > Level::DEPTH - 2) continue;
					int idx = d->cells[(ly * d->sz + lz) * d->sx + lx];
					if (idx == 0) continue;
					int id = pal[idx].id, data = pal[idx].data;
					if (id < 0) continue;
					if (id == Tile::stoneBrickSmooth->id) {
						// some mossy and cracked bricks, like Java's strongholds
						uint32_t h = blockHash(x, y, z) % 100;
						data = h < 12 ? 1 : h < 27 ? 2 : 0;
					} else if (Tile::endPortalFrame && id == Tile::endPortalFrame->id) {
						if (blockHash(x, y, z) % 10 == 0) data |= 4;   // one frame in ten already has an eye
					}
					if (id == 0) {
						if (level->getTile(x, y, z) != 0) level->setTileNoUpdate(x, y, z, 0);
						continue;
					}
					level->setTileAndDataNoUpdate(x, y, z, id, data);
					// chests, ladders etc. pick their own facing in onPlace; put ours back
					if (data != 0 && level->getData(x, y, z) != data)
						level->setDataNoUpdate(x, y, z, data);
					if (id == Tile::chest->id) fillLibraryChest(x, y, z);
				}
			}
	}

	void fillBox(const Box& b, int wx0, int wz0, int wx1, int wz1) {
		for (int x = std::max(b.x0, wx0); x <= std::min(b.x1, wx1); ++x)
			for (int z = std::max(b.z0, wz0); z <= std::min(b.z1, wz1); ++z)
				for (int y = b.y0; y <= b.y1; ++y)
					level->setTileNoUpdate(x, y, z, Tile::stoneBrickSmooth->id);
	}

	// Java's stronghold library loot: books, paper and the odd compass or clock
	void fillLibraryChest(int x, int y, int z) {
		TileEntity* te = level->getTileEntity(x, y, z);
		if (!te) return;
		ChestTileEntity* chest = static_cast<ChestTileEntity*>(te);
		Random rnd((long)blockHash(x, y, z));
		bool used[64];
		std::memset(used, 0, sizeof(used));
		int rolls = 2 + rnd.nextInt(9);
		for (int i = 0; i < rolls; ++i) {
			int r = rnd.nextInt(56);
			if      (r < 20) put(chest, rnd, used, ItemInstance(Item::book, 1 + rnd.nextInt(3)));
			else if (r < 40) put(chest, rnd, used, ItemInstance(Item::paper, 2 + rnd.nextInt(6)));
			else if (r < 45) put(chest, rnd, used, ItemInstance(Item::compass));
			else if (r < 50) put(chest, rnd, used, ItemInstance(Item::clock));
			else             put(chest, rnd, used, ItemInstance(Item::enderPearl, 1));
		}
	}

	static void put(ChestTileEntity* chest, Random& rnd, bool* used, ItemInstance item) {
		const int size = std::min(chest->getContainerSize(), 64);
		int slot = rnd.nextInt(size);
		for (int i = 0; i < size && used[slot]; ++i) slot = (slot + 1) % size;
		if (used[slot]) return;
		used[slot] = true;
		chest->setItem(slot, &item);
	}

	Level* level;
	long seed;
	bool placed;
	std::shared_ptr<const Layout> layouts[COUNT];
	std::mutex mutex;
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_LEVELGEN__StrongholdGenerator_H__*/
