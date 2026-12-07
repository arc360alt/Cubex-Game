#ifndef NET_MINECRAFT_WORLD_LEVEL_LEVELGEN_FORTRESS__FortressGenerator_H__
#define NET_MINECRAFT_WORLD_LEVEL_LEVELGEN_FORTRESS__FortressGenerator_H__

// Nether fortresses, built from the Java Edition structure pieces in
// FortressStructures.h (see tools/FortressNbtToHeader.py).
//
// The nether is split into regions of REGION_CHUNKS x REGION_CHUNKS chunks and
// every region holds one fortress. Its layout depends only on the world seed
// and the region, so it can be worked out at any time without touching the
// terrain: a crossing bridge in the middle, bridges branching off it, bridges
// leading into enclosed castle corridors (with loot chests), and at least one
// blaze spawner throne. Each decoration window then writes just the part of
// the fortress that falls inside it, so chunks can be generated in any order.

#include "FortressStructures.h"
#include "../../Level.h"
#include "../../tile/Tile.h"
#include "../../tile/entity/ChestTileEntity.h"
#include "../../../item/Item.h"
#include "../../../item/ItemInstance.h"
#include "../../../../util/Random.h"
#include <vector>
#include <map>
#include <mutex>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <memory>

class FortressGenerator
{
public:
	static const int REGION_CHUNKS = 24;
	static const int REGION_BLOCKS = REGION_CHUNKS * 16;
	static const int MAX_RADIUS = 96;   // pieces stay this close to the start (blocks)
	static const int MAX_DEPTH = 20;
	static const int MAX_PIECES = 90;

	struct Piece {
		const FortressPieceDef* def;
		int rot;                     // world direction the piece's -z side faces: 0 N, 1 E, 2 S, 3 W
		int ox, oy, oz;              // world position of the footprint's corner
		int x0, y0, z0, x1, y1, z1;  // inclusive bounds
	};
	struct Box { int x0, y0, z0, x1, y1, z1; };
	struct Fortress {
		int cx, cy, cz;              // the starting crossing (floor height)
		Box bounds;
		std::vector<Piece> pieces;
		std::vector<Box> plugs;      // dead-end corridor openings, bricked up
	};
	typedef std::shared_ptr<const Fortress> FortressPtr;

	FortressGenerator(Level* level, long seed)
	:	level(level), seed(seed)
	{}

	// Write every fortress block inside [x0, x0+16) x [z0, z0+16).
	void writeWindow(int wx0, int wz0) {
		int wx1 = wx0 + 15, wz1 = wz0 + 15;
		int rx = floorDiv(wx0 + 8, REGION_BLOCKS), rz = floorDiv(wz0 + 8, REGION_BLOCKS);
		for (int dx = -1; dx <= 1; ++dx)
			for (int dz = -1; dz <= 1; ++dz) {
				FortressPtr f = get(rx + dx, rz + dz);
				const Box& b = f->bounds;
				if (b.x1 < wx0 || b.x0 > wx1 || b.z1 < wz0 || b.z0 > wz1) continue;
				for (size_t i = 0; i < f->pieces.size(); ++i)
					writePiece(f->pieces[i], wx0, wz0, wx1, wz1);
				for (size_t i = 0; i < f->plugs.size(); ++i)
					fill(f->plugs[i], wx0, wz0, wx1, wz1, Tile::netherBrick->id);
			}
	}

	// Is any part of a fortress within `margin` blocks of (x, z)? (other
	// decorations keep out of the way)
	bool isNear(int x, int z, int margin) {
		int rx = floorDiv(x, REGION_BLOCKS), rz = floorDiv(z, REGION_BLOCKS);
		for (int dx = -1; dx <= 1; ++dx)
			for (int dz = -1; dz <= 1; ++dz) {
				FortressPtr f = get(rx + dx, rz + dz);
				if (x >= f->bounds.x0 - margin && x <= f->bounds.x1 + margin &&
					z >= f->bounds.z0 - margin && z <= f->bounds.z1 + margin) return true;
			}
		return false;
	}

	// Inside one of the fortress pieces?
	bool isInside(int x, int y, int z) {
		FortressPtr f = get(floorDiv(x, REGION_BLOCKS), floorDiv(z, REGION_BLOCKS));
		const Box& b = f->bounds;
		if (x < b.x0 || x > b.x1 || z < b.z0 || z > b.z1) return false;
		for (size_t i = 0; i < f->pieces.size(); ++i) {
			const Piece& p = f->pieces[i];
			if (x >= p.x0 && x <= p.x1 && y >= p.y0 && y <= p.y1 + 2 && z >= p.z0 && z <= p.z1) return true;
		}
		return false;
	}

	bool findNearest(int x, int z, int maxDistance, int& fx, int& fy, int& fz) {
		int rx = floorDiv(x, REGION_BLOCKS), rz = floorDiv(z, REGION_BLOCKS);
		int maxRing = maxDistance / REGION_BLOCKS + 1;
		long long best = -1;
		for (int r = 0; r <= maxRing; ++r) {
			if (best >= 0 && (long long)(r - 1) * REGION_BLOCKS * (r - 1) * REGION_BLOCKS > best) break;
			for (int dx = -r; dx <= r; ++dx)
				for (int dz = -r; dz <= r; ++dz) {
					if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
					int cx, cy, cz;
					startOf(rx + dx, rz + dz, cx, cy, cz);
					long long ddx = cx - x, ddz = cz - z, d = ddx * ddx + ddz * ddz;
					if (d > (long long)maxDistance * maxDistance) continue;
					if (best < 0 || d < best) { best = d; fx = cx; fy = cy; fz = cz; }
				}
		}
		return best >= 0;
	}

private:
	static int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

	uint32_t regionSeed(int rx, int rz, uint32_t salt) const {
		uint32_t s = (uint32_t)seed ^ (uint32_t)((int64_t)seed >> 32) ^ salt;
		s ^= (uint32_t)rx * 0x9E3779B1u;
		s ^= (uint32_t)rz * 0x85EBCA77u;
		s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12; s *= 0x297A2D39u; s ^= s >> 15;
		return s;
	}

	// where a region's fortress starts: somewhere in the middle third of the region
	void startOf(int rx, int rz, int& cx, int& cy, int& cz) const {
		Random rnd((long)regionSeed(rx, rz, 0xF0F7E55u));
		cx = rx * REGION_BLOCKS + 8 * 16 + rnd.nextInt(8 * 16);
		cz = rz * REGION_BLOCKS + 8 * 16 + rnd.nextInt(8 * 16);
		cy = 60 + rnd.nextInt(12);
	}

	// ------------------------------------------------------------------
	// Layout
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

	struct Exit { int x, z, dir, floorY, depth, kind; };

	static Piece makePiece(const FortressPieceDef* def, int rot, int ox, int oy, int oz) {
		Piece p;
		p.def = def; p.rot = rot; p.ox = ox; p.oy = oy; p.oz = oz;
		int fx = (rot & 1) ? def->sz : def->sx, fz = (rot & 1) ? def->sx : def->sz;
		p.x0 = ox; p.x1 = ox + fx - 1;
		p.y0 = oy; p.y1 = oy + def->sy - 1;
		p.z0 = oz; p.z1 = oz + fz - 1;
		return p;
	}

	// piece `def` entered from the outside cell (x, z), travelling in direction dir
	static Piece pieceAt(const FortressPieceDef* def, int x, int z, int dir, int floorY) {
		int ex, ez;
		rotXZ(dir, def->entranceX, def->sz - 1, def->sx, def->sz, ex, ez);
		return makePiece(def, dir, x - ex, floorY - def->floorY, z - ez);
	}

	static void exitsOf(const Piece& p, int depth, std::vector<Exit>& out, bool withEntrance) {
		const FortressPieceDef* d = p.def;
		for (int i = 0; i <= d->exitCount; ++i) {
			int lx, lz, ldir;
			if (i == d->exitCount) {
				if (!withEntrance) break;
				lx = d->entranceX; lz = d->sz - 1; ldir = 2;
			} else {
				lx = d->exits[i].x; lz = d->exits[i].z; ldir = d->exits[i].dir;
			}
			int bx, bz;
			rotXZ(p.rot, lx, lz, d->sx, d->sz, bx, bz);
			Exit e;
			e.dir = (ldir + p.rot) & 3;
			e.x = p.ox + bx + dirX(e.dir);
			e.z = p.oz + bz + dirZ(e.dir);
			e.floorY = p.oy + d->floorY;
			e.depth = depth;
			e.kind = d->kind;
			out.push_back(e);
		}
	}

	static bool overlaps(const Piece& a, const Piece& b) {
		return a.x0 <= b.x1 && a.x1 >= b.x0 && a.z0 <= b.z1 && a.z1 >= b.z0 && a.y0 <= b.y1 && a.y1 >= b.y0;
	}

	static const FortressPieceDef* byName(const char* name) {
		for (int i = 0; i < FORTRESS_PIECE_COUNT; ++i)
			if (std::strcmp(FORTRESS_PIECES[i].name, name) == 0) return &FORTRESS_PIECES[i];
		return NULL;
	}

	Fortress build(int rx, int rz) const {
		Random rnd((long)regionSeed(rx, rz, 0xB1A2E5u));
		int cx, cy, cz;
		startOf(rx, rz, cx, cy, cz);

		const FortressPieceDef* straight = byName("bridge_straight");
		const FortressPieceDef* crossing = byName("bridge_crossing");
		const FortressPieceDef* corridor = byName("castle_small_corridor");
		const FortressPieceDef* corridorCross = byName("castle_small_corridor_crossing");
		const FortressPieceDef* left = byName("castle_small_corridor_left_turn");
		const FortressPieceDef* right = byName("castle_small_corridor_right_turn");
		const FortressPieceDef* balcony = byName("castle_corridor_t_balcony");
		const FortressPieceDef* throne = byName("monster_throne");

		Fortress best;
		int bestThrones = -1;
		for (int attempt = 0; attempt < 8; ++attempt) {
			Fortress f;
			f.cx = cx; f.cy = cy; f.cz = cz;
			int rot = rnd.nextInt(4);
			Piece start = makePiece(crossing, rot, cx - crossing->sx / 2, cy - crossing->floorY, cz - crossing->sz / 2);
			f.pieces.push_back(start);
			std::vector<Exit> open;
			exitsOf(start, 1, open, true);
			int thrones = 0, crossings = 1;

			while (!open.empty()) {
				int pick = rnd.nextInt((int)open.size());
				Exit e = open[pick];
				open[pick] = open.back();
				open.pop_back();

				// once the fortress is big enough, every remaining exit is closed off
				bool placed = false;
				if (e.depth <= MAX_DEPTH && (int)f.pieces.size() < MAX_PIECES) {
					for (int tries = 0; tries < 6 && !placed; ++tries) {
						// choose what comes next
						const FortressPieceDef* next;
						int roll;
						if (e.kind == FORTRESS_BRIDGE) {
							roll = rnd.nextInt(60);
							if (roll < 30) next = straight;
							else if (roll < 40) next = crossings < 4 ? crossing : straight;
							else next = e.depth >= 2 ? corridor : straight;   // into a castle
						} else {
							roll = rnd.nextInt(100);
							if (roll < 25) next = corridor;
							else if (roll < 40) next = corridorCross;
							else if (roll < 52) next = left;
							else if (roll < 64) next = right;
							else if (roll < 78) next = balcony;
							else next = (thrones < 2 && e.depth >= 3) ? throne : corridor;
						}
						Piece p = pieceAt(next, e.x, e.z, e.dir, e.floorY);
						if (std::max(std::abs(p.x0 - cx), std::abs(p.x1 - cx)) > MAX_RADIUS ||
							std::max(std::abs(p.z0 - cz), std::abs(p.z1 - cz)) > MAX_RADIUS) continue;
						bool clear = true;
						for (size_t i = 0; i < f.pieces.size() && clear; ++i)
							if (overlaps(p, f.pieces[i])) clear = false;
						if (!clear) continue;

						f.pieces.push_back(p);
						exitsOf(p, e.depth + 1, open, false);
						if (next == throne) ++thrones;
						if (next == crossing) ++crossings;
						placed = true;
					}
				}
				if (!placed && e.kind != FORTRESS_BRIDGE) {
					// brick up the dead-end corridor (the opening is the cell behind the exit)
					int bx = e.x - dirX(e.dir), bz = e.z - dirZ(e.dir);
					int px = dirZ(e.dir) != 0 ? 1 : 0, pz = dirX(e.dir) != 0 ? 1 : 0;
					Box b = { bx - px, e.floorY + 1, bz - pz, bx + px, e.floorY + 4, bz + pz };
					f.plugs.push_back(b);
				}
			}
			if (thrones > bestThrones) { best = f; bestThrones = thrones; }
			if (thrones > 0 && f.pieces.size() >= 12) break;
		}

		Box& b = best.bounds;
		b.x0 = b.z0 = b.y0 = 1 << 30; b.x1 = b.z1 = b.y1 = -(1 << 30);
		for (size_t i = 0; i < best.pieces.size(); ++i) {
			const Piece& p = best.pieces[i];
			b.x0 = std::min(b.x0, p.x0); b.y0 = std::min(b.y0, 1); b.z0 = std::min(b.z0, p.z0);
			b.x1 = std::max(b.x1, p.x1); b.y1 = std::max(b.y1, p.y1); b.z1 = std::max(b.z1, p.z1);
		}
		return best;
	}

	// layouts are shared, not copied: the mob spawner asks about them constantly
	FortressPtr get(int rx, int rz) {
		int64_t key = ((int64_t)rx << 32) ^ (uint32_t)rz;
		std::lock_guard<std::mutex> lock(cacheMutex);
		std::map<int64_t, FortressPtr>::iterator it = cache.find(key);
		if (it != cache.end()) return it->second;
		if (cache.size() > 64) cache.clear();
		FortressPtr f = std::make_shared<const Fortress>(build(rx, rz));
		cache[key] = f;
		return f;
	}

	// ------------------------------------------------------------------
	// Writing blocks
	// ------------------------------------------------------------------
	void writePiece(const Piece& p, int wx0, int wz0, int wx1, int wz1) {
		int x0 = std::max(p.x0, wx0), x1 = std::min(p.x1, wx1);
		int z0 = std::max(p.z0, wz0), z1 = std::min(p.z1, wz1);
		if (x0 > x1 || z0 > z1) return;
		const FortressPieceDef* d = p.def;
		for (int x = x0; x <= x1; ++x)
			for (int z = z0; z <= z1; ++z) {
				int lx, lz;
				unrotXZ(p.rot, x - p.ox, z - p.oz, d->sx, d->sz, lx, lz);
				for (int ly = 0; ly < d->sy; ++ly) {
					int y = p.oy + ly;
					if (y < 1 || y > 126) continue;
					char c = d->cells[(ly * d->sz + lz) * d->sx + lx];
					switch (c) {
						case '_': if (level->getTile(x, y, z) != 0) level->setTileNoUpdate(x, y, z, 0); break;
						case '#': level->setTileNoUpdate(x, y, z, Tile::netherBrick->id); break;
						case 'f': level->setTileNoUpdate(x, y, z, Tile::netherFence->id); break;
						case 'S': level->setTileNoUpdate(x, y, z, Tile::mobSpawner->id); break;
						case 'C':
							level->setTileNoUpdate(x, y, z, Tile::chest->id);
							fillChest(x, y, z);
							break;
						default: break;
					}
				}
				// brick pillars down to the ground under the bottom layer
				if (d->cells[lz * d->sx + lx] == '#') {
					for (int y = p.oy - 1; y > 0; --y) {
						int t = level->getTile(x, y, z);
						if (t != 0 && t != Tile::lava->id && t != Tile::calmLava->id) break;
						level->setTileNoUpdate(x, y, z, Tile::netherBrick->id);
					}
				}
			}
	}

	void fill(const Box& b, int wx0, int wz0, int wx1, int wz1, int tile) {
		for (int x = std::max(b.x0, wx0); x <= std::min(b.x1, wx1); ++x)
			for (int z = std::max(b.z0, wz0); z <= std::min(b.z1, wz1); ++z)
				for (int y = b.y0; y <= b.y1; ++y)
					level->setTileNoUpdate(x, y, z, tile);
	}

	// Java's nether fortress loot, plus 2-5 ender pearls in every chest
	void fillChest(int x, int y, int z) {
		TileEntity* te = level->getTileEntity(x, y, z);
		if (!te) return;
		ChestTileEntity* chest = static_cast<ChestTileEntity*>(te);

		uint32_t s = (uint32_t)seed ^ ((uint32_t)x * 0x9E3779B1u) ^ ((uint32_t)z * 0x85EBCA77u) ^ ((uint32_t)y * 0xC2B2AE3Du) ^ 0xF0E7u;
		s ^= s >> 16; s *= 0x7FEB352Du; s ^= s >> 15;
		Random rnd((long)s);
		bool used[64];
		std::memset(used, 0, sizeof(used));

		put(chest, rnd, used, ItemInstance(Item::enderPearl, 2 + rnd.nextInt(4)));
		int rolls = 2 + rnd.nextInt(3);
		for (int i = 0; i < rolls; ++i) {
			int r = rnd.nextInt(52);
			if      (r < 5)  put(chest, rnd, used, ItemInstance(Item::emerald, 1 + rnd.nextInt(3))); // the diamond item
			else if (r < 10) put(chest, rnd, used, ItemInstance(Item::ironIngot, 1 + rnd.nextInt(5)));
			else if (r < 25) put(chest, rnd, used, ItemInstance(Item::goldIngot, 1 + rnd.nextInt(3)));
			else if (r < 30) put(chest, rnd, used, ItemInstance(Item::sword_gold));
			else if (r < 35) put(chest, rnd, used, ItemInstance(Item::chestplate_gold));
			else if (r < 40) put(chest, rnd, used, ItemInstance(Item::flintAndSteel));
			else if (r < 50) put(chest, rnd, used, ItemInstance(Item::helmet_gold));
			else             put(chest, rnd, used, ItemInstance(Tile::obsidian, 2 + rnd.nextInt(3)));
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
	std::mutex cacheMutex;
	std::map<int64_t, FortressPtr> cache;
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_LEVELGEN_FORTRESS__FortressGenerator_H__*/
