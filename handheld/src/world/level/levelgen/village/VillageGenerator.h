#ifndef NET_MINECRAFT_WORLD_LEVEL_LEVELGEN_VILLAGE__VillageGenerator_H__
#define NET_MINECRAFT_WORLD_LEVEL_LEVELGEN_VILLAGE__VillageGenerator_H__

// Village generation.
//
// A village is laid out (deterministically, from the world seed) the first
// time any chunk near it is decorated: a centre piece (fountain or meeting
// point), a network of gravel roads leading out of it, and buildings placed
// along both sides of the roads with their doors facing the road.
//
// Blocks are then written chunk by chunk: RandomLevelSource::postProcess
// decorates the 16x16 column window [xo+8, xo+24) x [zo+8, zo+24), and
// writeWindow() places exactly the village blocks inside that window. Every
// column belongs to exactly one window, so every block is placed once, and
// only into chunks that are loaded.
//
// Heights come from the raw terrain generator (before decoration), so every
// chunk agrees on the height of a building no matter which chunk is
// generated first.
//
// The piece data lives in VillageStructures.h, generated from the .nbt files
// in tools/structures/village/plains by tools/VillageNbtToHeader.py.

#include "VillageStructures.h"
#include "../RandomLevelSource.h"
#include "../../Level.h"
#include "../../biome/Biome.h"
#include "../../biome/BiomeSource.h"
#include "../../tile/Tile.h"
#include "../../tile/entity/ChestTileEntity.h"
#include "../../../entity/animal/Villager.h"
#include "../../../item/Item.h"
#include "../../../item/ItemInstance.h"
#include <cstring>
#include "../../../../util/Random.h"

#include <vector>
#include <map>
#include <cstdint>
#include <cstdlib>
#include <algorithm>
#include <cstdio>

class VillageGenerator
{
public:
	// Villages are placed on a grid of REGION_CHUNKS x REGION_CHUNKS chunks,
	// at most one per region.
	static const int REGION_CHUNKS = 32;
	static const int REGION_BLOCKS = REGION_CHUNKS * 16;
	static const int ROAD_RADIUS = 80;      // roads stay this close to the centre
	static const int MAX_RADIUS = 112;      // nothing of a village is further away
	static const int MAX_ROADS = 24;
	static const int SEA_LEVEL_Y = 63 + LEVEL_Y_OFFSET;
	static const int BUILDING_GAP = 3;      // free blocks kept between buildings

	struct Box {
		int x0, z0, x1, z1; // inclusive
		bool intersects(const Box& o) const {
			return x0 <= o.x1 && x1 >= o.x0 && z0 <= o.z1 && z1 >= o.z0;
		}
		bool contains(int x, int z) const {
			return x >= x0 && x <= x1 && z >= z0 && z <= z1;
		}
		Box grown(int m) const { Box b = { x0 - m, z0 - m, x1 + m, z1 + m }; return b; }
	};

	struct Piece {
		int def;      // index into VILLAGE_PIECES
		int rot;      // clockwise quarter turns
		int ox, oy, oz;
		Box box;
	};

	struct Village {
		bool valid;
		int cx, cz;
		Box bounds;
		std::vector<Piece> pieces;
		std::vector<Box> roads;
	};

	VillageGenerator(RandomLevelSource* source, Level* level)
	:	source(source), level(level), budgetLeft(0)
	{}

	// True if (x, z) is within `margin` blocks of a building or road.
	// Used to keep trees from growing through houses.
	bool isNearVillage(int x, int z, int margin) {
		trimCache();
		std::vector<const Village*> vs;
		collectVillages(x, z, x, z, vs);
		for (size_t i = 0; i < vs.size(); ++i) {
			const Village& v = *vs[i];
			if (!v.bounds.grown(margin).contains(x, z)) continue;
			for (size_t p = 0; p < v.pieces.size(); ++p)
				if (v.pieces[p].box.grown(margin).contains(x, z)) return true;
			for (size_t r = 0; r < v.roads.size(); ++r)
				if (v.roads[r].grown(margin).contains(x, z)) return true;
		}
		return false;
	}

	// Find the village centre nearest to (x, z) within maxDistance blocks.
	// Searches regions in rings outward, so close villages are found fast.
	bool findNearest(int x, int z, int maxDistance, int& vx, int& vy, int& vz) {
		trimCache();
		int rx0 = floorDiv(x, REGION_BLOCKS), rz0 = floorDiv(z, REGION_BLOCKS);
		int maxRing = maxDistance / REGION_BLOCKS + 1;
		int64_t best = -1;
		for (int ring = 0; ring <= maxRing; ++ring) {
			// every region in this ring is at least this far away
			if (best >= 0) {
				int64_t minDist = (int64_t)(ring - 1) * REGION_BLOCKS;
				if (minDist > 0 && minDist * minDist > best) break;
			}
			for (int rx = rx0 - ring; rx <= rx0 + ring; ++rx)
				for (int rz = rz0 - ring; rz <= rz0 + ring; ++rz) {
					if (std::abs(rx - rx0) != ring && std::abs(rz - rz0) != ring) continue;
					const Village& v = getVillage(rx, rz);
					if (!v.valid) continue;
					int64_t ddx = v.cx - x, ddz = v.cz - z;
					int64_t d = ddx * ddx + ddz * ddz;
					if (d > (int64_t)maxDistance * maxDistance) continue;
					if (best < 0 || d < best) {
						best = d;
						vx = v.cx; vz = v.cz; vy = v.pieces[0].oy;
					}
				}
		}
		return best >= 0;
	}

	// Place every village block in the 16x16 column window starting at (wx0, wz0).
	void writeWindow(int wx0, int wz0) {
		trimCache();
		Box win = { wx0, wz0, wx0 + 15, wz0 + 15 };
		std::vector<const Village*> vs;
		collectVillages(win.x0, win.z0, win.x1, win.z1, vs);
		for (size_t i = 0; i < vs.size(); ++i) {
			const Village& v = *vs[i];
			if (!v.bounds.intersects(win)) continue;
			for (size_t r = 0; r < v.roads.size(); ++r)
				if (v.roads[r].intersects(win)) writeRoad(v, v.roads[r], win);
			for (size_t p = 0; p < v.pieces.size(); ++p)
				if (v.pieces[p].box.intersects(win)) writePiece(v.pieces[p], win);
		}
	}

	// Villagers for any village whose centre is in this window (once: when
	// the window's made), a few for each building, around the centre.
	void spawnVillagers(int wx0, int wz0) {
		Box win = { wx0, wz0, wx0 + 15, wz0 + 15 };
		std::vector<const Village*> vs;
		collectVillages(win.x0, win.z0, win.x1, win.z1, vs);
		for (size_t i = 0; i < vs.size(); ++i) {
			const Village& v = *vs[i];
			if (!win.contains(v.cx, v.cz)) continue;
			int buildings = 0;
			for (size_t p = 0; p < v.pieces.size(); ++p)
				if (VILLAGE_PIECES[v.pieces[p].def].kind == 0) ++buildings;
			Random rnd((long)(v.cx * 341873128712LL + v.cz * 132897987541LL));
			const int count = std::min(2 + buildings / 2, 8);
			for (int n = 0; n < count; ++n) {
				const int x = v.cx + rnd.nextInt(9) - 4, z = v.cz + rnd.nextInt(9) - 4;
				const int y = level->getTopSolidBlock(x, z);
				if (y <= 0) continue;
				Villager* villager = new Villager(level);
				villager->setProfession(rnd.nextInt(Villager::NUM_PROFESSIONS));
				villager->setHome(v.cx, y, v.cz);
				villager->moveTo(x + 0.5f, (float)y, z + 0.5f, rnd.nextFloat() * 360, 0);
				villager->health = villager->getMaxHealth();
				level->addEntity(villager);
			}
		}
	}

private:
	// ------------------------------------------------------------------
	// Direction helpers: 0 = north (-z), 1 = east (+x), 2 = south (+z), 3 = west (-x)
	// ------------------------------------------------------------------
	static int dx(int d) { static const int v[4] = { 0, 1, 0, -1 }; return v[d & 3]; }
	static int dz(int d) { static const int v[4] = { -1, 0, 1, 0 }; return v[d & 3]; }

	// local (x, z) of an sx * sz piece -> offset inside its rotated box
	static void rotate(int k, int sx, int sz, int x, int z, int& ox, int& oz) {
		switch (k & 3) {
			case 0: ox = x;          oz = z;          break;
			case 1: ox = sz - 1 - z; oz = x;          break;
			case 2: ox = sx - 1 - x; oz = sz - 1 - z; break;
			default: ox = z;         oz = sx - 1 - x; break;
		}
	}
	// offset inside the rotated box -> local (x, z)
	static void unrotate(int k, int sx, int sz, int ox, int oz, int& x, int& z) {
		switch (k & 3) {
			case 0: x = ox;          z = oz;          break;
			case 1: x = oz;          z = sz - 1 - ox; break;
			case 2: x = sx - 1 - ox; z = sz - 1 - oz; break;
			default: x = sx - 1 - oz; z = ox;         break;
		}
	}

	static Piece makePiece(int def, int rot, int ox, int oy, int oz) {
		const VillagePieceDef& d = VILLAGE_PIECES[def];
		int w = (rot & 1) ? d.sz : d.sx;
		int l = (rot & 1) ? d.sx : d.sz;
		Piece p;
		p.def = def; p.rot = rot & 3;
		p.ox = ox; p.oy = oy; p.oz = oz;
		p.box.x0 = ox; p.box.z0 = oz; p.box.x1 = ox + w - 1; p.box.z1 = oz + l - 1;
		return p;
	}

	// ------------------------------------------------------------------
	// Raw terrain heights (before decoration, from the chunk generator)
	// ------------------------------------------------------------------
	struct RawChunk { unsigned char h[256]; unsigned char water[256]; };

	const RawChunk& rawChunk(int cx, int cz) {
		int64_t key = ((int64_t)(uint32_t)cx << 32) | (uint32_t)cz;
		std::map<int64_t, RawChunk>::iterator it = rawCache.find(key);
		if (it != rawCache.end()) return it->second;
		if (rawCache.size() > 4096) rawCache.clear();
		RawChunk& rc = rawCache[key];
		source->sampleRawSurface(cx, cz, rc.h, rc.water);
		return rc;
	}
	int rawHeight(int x, int z) {
		return rawChunk(x >> 4, z >> 4).h[(x & 15) * 16 + (z & 15)];
	}
	bool rawWater(int x, int z) {
		return rawChunk(x >> 4, z >> 4).water[(x & 15) * 16 + (z & 15)] != 0;
	}

	// ------------------------------------------------------------------
	// Village lookup / cache
	// ------------------------------------------------------------------
	static int floorDiv(int a, int b) { return (a >= 0) ? a / b : -((-a + b - 1) / b); }

	void collectVillages(int x0, int z0, int x1, int z1, std::vector<const Village*>& out) {
		int rx0 = floorDiv(x0 - MAX_RADIUS, REGION_BLOCKS), rx1 = floorDiv(x1 + MAX_RADIUS, REGION_BLOCKS);
		int rz0 = floorDiv(z0 - MAX_RADIUS, REGION_BLOCKS), rz1 = floorDiv(z1 + MAX_RADIUS, REGION_BLOCKS);
		for (int rx = rx0; rx <= rx1; ++rx)
			for (int rz = rz0; rz <= rz1; ++rz) {
				const Village& v = getVillage(rx, rz);
				if (v.valid) out.push_back(&v);
			}
	}

	const Village& getVillage(int rx, int rz) {
		int64_t key = ((int64_t)(uint32_t)rx << 32) | (uint32_t)rz;
		std::map<int64_t, Village>::iterator it = villages.find(key);
		if (it != villages.end()) return it->second;
		Village& v = villages[key];
		layoutVillage(rx, rz, v);
		return v;
	}

	// Only clear the cache at the start of a public call, never while
	// references into it are held.
	void trimCache() {
		if (villages.size() > 2048) villages.clear();
	}

	static bool villageBiome(Biome* b) {
		return b == Biome::plains || b == Biome::savanna || b == Biome::shrubland;
	}

	// ------------------------------------------------------------------
	// Layout
	// ------------------------------------------------------------------
	struct RoadTask { int sx, sz, dir, depth, parent, attachAlong; };

	bool hitsPiece(const Village& v, const Box& b) const {
		for (size_t i = 0; i < v.pieces.size(); ++i) if (v.pieces[i].box.intersects(b)) return true;
		return false;
	}
	bool hitsRoad(const Village& v, const Box& b, int skip = -1) const {
		for (size_t i = 0; i < v.roads.size(); ++i)
			if ((int)i != skip && v.roads[i].intersects(b)) return true;
		return false;
	}
	static Box roadCell(int x, int z, int dir) {
		// one 3-wide slice of road centred on (x, z), running along dir
		int px = dx(dir + 1), pz = dz(dir + 1);
		Box b;
		b.x0 = std::min(x - px, x + px); b.x1 = std::max(x - px, x + px);
		b.z0 = std::min(z - pz, z + pz); b.z1 = std::max(z - pz, z + pz);
		return b;
	}

	void layoutVillage(int rx, int rz, Village& v) {
		v.valid = false;
		uint32_t s = (uint32_t)level->getSeed() ^ (uint32_t)((int64_t)level->getSeed() >> 32);
		s ^= (uint32_t)rx * 0x9E3779B1u;
		s ^= (uint32_t)rz * 0x85EBCA77u;
		s ^= 0x51ED270Bu;
		s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12;
		Random rnd((long)s);

		// pick the spot, keeping away from region edges so neighbouring
		// villages can't overlap
		int margin = (MAX_RADIUS + 15) / 16;
		int span = REGION_CHUNKS - 2 * margin;
		int cx = rx * REGION_BLOCKS + (margin + rnd.nextInt(span)) * 16 + 8;
		int cz = rz * REGION_BLOCKS + (margin + rnd.nextInt(span)) * 16 + 8;
		v.cx = cx; v.cz = cz;

		if (!villageBiome(level->getBiomeSource()->getBiome(cx, cz))) return;
		if (rawWater(cx, cz)) return;

		// centre piece
		std::vector<int> centres;
		for (int i = 0; i < VILLAGE_PIECE_COUNT; ++i) if (VILLAGE_PIECES[i].kind == 1) centres.push_back(i);
		if (centres.empty()) return;
		int cdef = centres[rnd.nextInt((int)centres.size())];
		int crot = rnd.nextInt(4);
		const VillagePieceDef& cd = VILLAGE_PIECES[cdef];
		int cw = (crot & 1) ? cd.sz : cd.sx, cl = (crot & 1) ? cd.sx : cd.sz;
		int cy = rawHeight(cx, cz);
		Piece centre = makePiece(cdef, crot, cx - cw / 2, cy, cz - cl / 2);
		// the centre needs fairly flat dry ground
		const int cxs[4] = { centre.box.x0, centre.box.x1, centre.box.x0, centre.box.x1 };
		const int czs[4] = { centre.box.z0, centre.box.z0, centre.box.z1, centre.box.z1 };
		for (int i = 0; i < 4; ++i) {
			if (rawWater(cxs[i], czs[i]) || std::abs(rawHeight(cxs[i], czs[i]) - cy) > 3) return;
		}
		v.pieces.push_back(centre);

		// roads
		std::vector<RoadTask> queue;
		for (int i = 0; i < cd.connectorCount; ++i) {
			const VillageConnector& c = cd.connectors[i];
			int ox, oz;
			rotate(crot, cd.sx, cd.sz, c.x, c.z, ox, oz);
			int dir = (c.dir + crot) & 3;
			RoadTask t = { centre.ox + ox + dx(dir), centre.oz + oz + dz(dir), dir, 0, -1, 0 };
			queue.push_back(t);
		}
		for (size_t qi = 0; qi < queue.size() && (int)v.roads.size() < MAX_ROADS; ++qi) {
			RoadTask task = queue[qi];
			buildRoad(v, rnd, task, queue);
		}

		// buildings along both sides of each road
		int counts[64] = { 0 };
		int buildings = 0;
		budgetLeft = 10 + rnd.nextInt(16); // village size varies
		for (size_t r = 0; r < roadInfo.size(); ++r) {
			for (int side = 0; side < 2; ++side) {
				buildings += placeAlongRoad(v, rnd, roadInfo[r], side == 0 ? 1 : 3, counts);
			}
		}
		trimRoads(v);
		roadInfo.clear();

		if (buildings < 3) { v.pieces.clear(); v.roads.clear(); return; }

		v.bounds = v.pieces[0].box;
		for (size_t i = 0; i < v.pieces.size(); ++i) grow(v.bounds, v.pieces[i].box);
		for (size_t i = 0; i < v.roads.size(); ++i) grow(v.bounds, v.roads[i]);
		v.valid = true;
		printf("Village generated at x=%d z=%d (%d buildings)\n", cx, cz, buildings);
	}

	static void grow(Box& a, const Box& b) {
		a.x0 = std::min(a.x0, b.x0); a.z0 = std::min(a.z0, b.z0);
		a.x1 = std::max(a.x1, b.x1); a.z1 = std::max(a.z1, b.z1);
	}

	struct RoadInfo {
		int sx, sz, dir, len;
		int parent, attachAlong; // road this one branches from, and where along it
		int used;                // furthest point along this road that leads somewhere
	};
	std::vector<RoadInfo> roadInfo; // only used while laying out one village
	int budgetLeft;                 // buildings the village may still get

	void buildRoad(Village& v, Random& rnd, const RoadTask& task, std::vector<RoadTask>& queue) {
		int want = task.depth == 0 ? 20 + rnd.nextInt(20) : 10 + rnd.nextInt(22);
		int vx = dx(task.dir), vz = dz(task.dir);
		int len = 0;
		bool joined = false;
		int prevH = rawHeight(task.sx, task.sz);
		for (int t = 0; t < want; ++t) {
			int x = task.sx + vx * t, z = task.sz + vz * t;
			if (std::abs(x - v.cx) > ROAD_RADIUS || std::abs(z - v.cz) > ROAD_RADIUS) break;
			if (rawWater(x, z)) break;
			int h = rawHeight(x, z);
			if (std::abs(h - prevH) > 2) break;
			Box here = roadCell(x, z, task.dir);
			if (hitsPiece(v, here)) break;
			if (t > 0 && hitsRoad(v, here)) { joined = true; break; }
			// don't run alongside another road with no room for houses between
			Box beside = here;
			if (vx != 0) { beside.z0 -= 3; beside.z1 += 3; } else { beside.x0 -= 3; beside.x1 += 3; }
			if (hitsRoad(v, beside, task.parent) /* roadInfo and v.roads share indices */) break;
			prevH = h;
			len = t + 1;
			Box ahead = roadCell(x + vx * 2, z + vz * 2, task.dir);
			if (hitsPiece(v, ahead)) break;
			if (hitsRoad(v, ahead)) {
				// one more step meets the other road: a T junction
				int nx = x + vx, nz = z + vz;
				if (!rawWater(nx, nz) && std::abs(rawHeight(nx, nz) - h) <= 2) len = t + 2;
				joined = true;
				break;
			}
		}
		if (len < 3) return;

		int ex = task.sx + vx * (len - 1), ez = task.sz + vz * (len - 1);
		Box a = roadCell(task.sx, task.sz, task.dir), b = roadCell(ex, ez, task.dir);
		grow(a, b);
		v.roads.push_back(a);
		RoadInfo info = { task.sx, task.sz, task.dir, len, task.parent, task.attachAlong, -1 };
		int self = (int)roadInfo.size();
		roadInfo.push_back(info);

		if (joined || task.depth >= 3) return;
		int left = (task.dir + 3) & 3, right = (task.dir + 1) & 3;
		if (len == want && rnd.nextInt(10) < 4) {
			RoadTask t = { ex + vx, ez + vz, task.dir, task.depth + 1, self, len - 1 };
			queue.push_back(t);
		}
		if (rnd.nextInt(10) < 6) {
			RoadTask t = { ex + dx(left) * 2, ez + dz(left) * 2, left, task.depth + 1, self, len - 1 };
			queue.push_back(t);
		}
		if (rnd.nextInt(10) < 6) {
			RoadTask t = { ex + dx(right) * 2, ez + dz(right) * 2, right, task.depth + 1, self, len - 1 };
			queue.push_back(t);
		}
		// side streets off the middle of long roads
		if (task.depth < 2 && len >= 16) {
			for (int s = 0; s < 2; ++s) {
				if (rnd.nextInt(2) != 0) continue;
				int d = s == 0 ? left : right;
				int at = 6 + rnd.nextInt(len - 12);
				int mx = task.sx + vx * at, mz = task.sz + vz * at;
				RoadTask t = { mx + dx(d) * 2, mz + dz(d) * 2, d, task.depth + 1, self, at };
				queue.push_back(t);
			}
		}
	}

	int pickBuilding(Random& rnd, const int* counts) {
		if (budgetLeft <= 0) return -1;
		int total = 0;
		for (int i = 0; i < VILLAGE_PIECE_COUNT; ++i) {
			const VillagePieceDef& d = VILLAGE_PIECES[i];
			if (d.kind == 0 && counts[i] < d.maxCount) total += d.weight;
		}
		if (total <= 0) return -1;
		int r = rnd.nextInt(total);
		for (int i = 0; i < VILLAGE_PIECE_COUNT; ++i) {
			const VillagePieceDef& d = VILLAGE_PIECES[i];
			if (d.kind != 0 || counts[i] >= d.maxCount) continue;
			if (r < d.weight) return i;
			r -= d.weight;
		}
		return -1;
	}

	// Try to fit buildings along one side of a road. sideTurn: 1 = right, 3 = left.
	int placeAlongRoad(Village& v, Random& rnd, RoadInfo& road, int sideTurn, int* counts) {
		int side = (road.dir + sideTurn) & 3;
		int front = (side + 2) & 3;          // buildings face the road
		int rot = (front + 1) & 3;           // pieces face west (3) unrotated
		int vx = dx(road.dir), vz = dz(road.dir);
		int placed = 0;
		int cursor = 0;
		int tries = 0;
		while (cursor < road.len && tries < 40) {
			++tries;
			int def = pickBuilding(rnd, counts);
			if (def < 0) break;
			const VillagePieceDef& d = VILLAGE_PIECES[def];
			int eox, eoz;
			rotate(rot, d.sx, d.sz, 0, d.entranceZ, eox, eoz);

			// first put the entrance at the cursor, then slide the building
			// so its near edge starts at the cursor
			int along = cursor;
			Piece p;
			for (int pass = 0; pass < 2; ++pass) {
				int rx = road.sx + vx * along, rz = road.sz + vz * along;
				int ex = rx + dx(side) * 2, ez = rz + dz(side) * 2;
				p = makePiece(def, rot, ex - eox, 0, ez - eoz);
				int minA = alongOf(road, p.box, true);
				along += cursor - minA;
			}
			int maxA = alongOf(road, p.box, false);
			if (along >= road.len || maxA > road.len + 1) break;

			int rx = road.sx + vx * along, rz = road.sz + vz * along;
			int fx = rx + dx(side), fz = rz + dz(side); // road edge in front of the door
			bool ok = !hitsPiece(v, p.box.grown(BUILDING_GAP)) && !hitsRoad(v, p.box) && !rawWater(fx, fz);
			int baseY = ok ? rawHeight(fx, fz) : 0;
			if (ok) {
				const int xs[5] = { p.box.x0, p.box.x1, p.box.x0, p.box.x1, (p.box.x0 + p.box.x1) / 2 };
				const int zs[5] = { p.box.z0, p.box.z0, p.box.z1, p.box.z1, (p.box.z0 + p.box.z1) / 2 };
				for (int i = 0; i < 5 && ok; ++i) {
					if (std::abs(xs[i] - v.cx) > MAX_RADIUS || std::abs(zs[i] - v.cz) > MAX_RADIUS) ok = false;
					else if (rawWater(xs[i], zs[i]) || std::abs(rawHeight(xs[i], zs[i]) - baseY) > 5) ok = false;
				}
			}
			if (ok) {
				p.oy = baseY + d.raise;
				v.pieces.push_back(p);
				counts[def]++;
				budgetLeft--;
				placed++;
				cursor = maxA + 1 + BUILDING_GAP + rnd.nextInt(3);
				road.used = std::max(road.used, std::min(along + 1, road.len - 1));
			} else {
				cursor += 2;
			}
		}
		return placed;
	}

	// Cut road tails that lead to no building and no other road, and drop
	// roads with nothing on them at all.
	void trimRoads(Village& v) {
		std::vector<bool> keep(roadInfo.size(), false);
		for (int i = (int)roadInfo.size() - 1; i >= 0; --i) {
			RoadInfo& r = roadInfo[i];
			if (r.used < 0 && r.parent >= 0) continue; // dead branch
			keep[i] = true;
			if (r.used >= 0) r.len = std::min(r.len, r.used + 2);
			if (r.parent >= 0) {
				RoadInfo& p = roadInfo[r.parent];
				p.used = std::max(p.used, r.attachAlong);
			}
		}
		v.roads.clear();
		for (size_t i = 0; i < roadInfo.size(); ++i) {
			if (!keep[i]) continue;
			const RoadInfo& r = roadInfo[i];
			// unused roads off the centre are kept as short stubs
			int len = r.used < 0 ? std::min(r.len, 3) : r.len;
			int ex = r.sx + dx(r.dir) * (len - 1), ez = r.sz + dz(r.dir) * (len - 1);
			Box a = roadCell(r.sx, r.sz, r.dir), b = roadCell(ex, ez, r.dir);
			grow(a, b);
			v.roads.push_back(a);
		}
	}

	// distance along the road of the near (min) or far edge of a box
	static int alongOf(const RoadInfo& road, const Box& b, bool nearEdge) {
		int vx = dx(road.dir), vz = dz(road.dir);
		int a0 = (b.x0 - road.sx) * vx + (b.z0 - road.sz) * vz;
		int a1 = (b.x1 - road.sx) * vx + (b.z1 - road.sz) * vz;
		return nearEdge ? std::min(a0, a1) : std::max(a0, a1);
	}

	// ------------------------------------------------------------------
	// Writing blocks
	// ------------------------------------------------------------------
	void writeRoad(const Village& v, const Box& road, const Box& win) {
		int x0 = std::max(road.x0, win.x0), x1 = std::min(road.x1, win.x1);
		int z0 = std::max(road.z0, win.z0), z1 = std::min(road.z1, win.z1);
		for (int x = x0; x <= x1; ++x)
			for (int z = z0; z <= z1; ++z) {
				bool covered = false;
				for (size_t p = 0; p < v.pieces.size() && !covered; ++p)
					covered = v.pieces[p].box.contains(x, z);
				if (covered || rawWater(x, z)) continue;
				int y = rawHeight(x, z);
				if (y < 1 || y > Level::DEPTH - 4) continue;
				// fill cave openings under the road so it doesn't float
				for (int yy = y - 1; yy > 0 && yy >= y - 12; --yy) {
					int t = level->getTile(x, yy, z);
					if (t != 0 && Tile::solid[t]) break;
					level->setTileNoUpdate(x, yy, z, Tile::dirt->id);
				}
				level->setTileNoUpdate(x, y, z, Tile::gravel->id);
				for (int yy = y + 1; yy <= y + 3; ++yy)
					if (level->getTile(x, yy, z) != 0) level->setTileNoUpdate(x, yy, z, 0);
			}
	}

	void writePiece(const Piece& p, const Box& win) {
		const VillagePieceDef& d = VILLAGE_PIECES[p.def];
		const unsigned short* pal = d.palette + p.rot * d.paletteSize;
		int x0 = std::max(p.box.x0, win.x0), x1 = std::min(p.box.x1, win.x1);
		int z0 = std::max(p.box.z0, win.z0), z1 = std::min(p.box.z1, win.z1);
		for (int x = x0; x <= x1; ++x)
			for (int z = z0; z <= z1; ++z) {
				int lx, lz;
				unrotate(p.rot, d.sx, d.sz, x - p.ox, z - p.oz, lx, lz);
				int surface = rawHeight(x, z);

				// foundation under the bottom layer, down to solid ground
				int bottom = d.cells[lz * d.sx + lx];
				if (bottom != 255) {
					bool open = (pal[bottom] & 0xff) == 0; // the open ground around the building
					int y = p.oy - 1;
					if (d.raise > 0) {
						if (open) {
							// ground level beside a raised house: grass on dirt
							int t = level->getTile(x, y, z);
							if (t == 0 || !Tile::solid[t]) level->setTileNoUpdate(x, y, z, Tile::grass->id);
						} else {
							// the cobblestone the house stands on
							level->setTileNoUpdate(x, y, z, Tile::stoneBrick->id);
						}
						--y;
					}
					int fill = (d.raise > 0 && !open) ? Tile::stoneBrick->id : Tile::dirt->id;
					for (; y > 0 && y >= p.oy - 16; --y) {
						int t = level->getTile(x, y, z);
						if (t != 0 && Tile::solid[t]) break;
						level->setTileNoUpdate(x, y, z, fill);
					}
				}

				for (int ly = 0; ly < d.sy; ++ly) {
					int y = p.oy + ly;
					if (y < 1 || y > Level::DEPTH - 1) continue;
					int c = d.cells[(ly * d.sz + lz) * d.sx + lx];
					if (c == 255) continue;
					int id = pal[c] & 0xff;
					int data = pal[c] >> 8;
					if (ly == 0 && id == 0) {
						int t = level->getTile(x, y, z);
						if (d.raise > 0) {
							// raised house: the ground is below this layer, keep it clear
							if (t != 0) level->setTileNoUpdate(x, y, z, 0);
						} else if (t == 0 || !Tile::solid[t]) {
							// open ground around the building: keep it as grass
							level->setTileNoUpdate(x, y, z, Tile::grass->id);
						}
						continue;
					}
					level->setTileAndDataNoUpdate(x, y, z, id, data);
					// chests, furnaces etc. pick their own facing in onPlace; put ours back
					if (data != 0 && level->getData(x, y, z) != data)
						level->setDataNoUpdate(x, y, z, data);
					if (id == Tile::chest->id)
						fillChest(d, lx, ly, lz, x, y, z);
				}

				// clear hillside left above the building
				for (int y = p.oy + d.sy; y <= surface + 2 && y < Level::DEPTH; ++y)
					if (level->getTile(x, y, z) != 0) level->setTileNoUpdate(x, y, z, 0);
			}
	}

	// ------------------------------------------------------------------
	// Chest loot
	// ------------------------------------------------------------------
	void fillChest(const VillagePieceDef& d, int lx, int ly, int lz, int x, int y, int z) {
		const char* table = "";
		for (int i = 0; i < d.chestCount; ++i) {
			const VillageChest& c = d.chests[i];
			if (c.x == lx && c.y == ly && c.z == lz) table = c.lootTable;
		}
		TileEntity* te = level->getTileEntity(x, y, z);
		if (!te) return;
		ChestTileEntity* chest = static_cast<ChestTileEntity*>(te);

		// same loot for the same chest in the same world
		uint32_t s = (uint32_t)level->getSeed() ^ ((uint32_t)x * 0x9E3779B1u) ^ ((uint32_t)z * 0x85EBCA77u) ^ ((uint32_t)y * 0xC2B2AE3Du);
		s ^= s >> 16; s *= 0x7FEB352Du; s ^= s >> 15;
		Random rnd((long)s);

		bool used[64];
		memset(used, 0, sizeof(used));
		if (std::strstr(table, "weaponsmith") || std::strstr(table, "toolsmith") || std::strstr(table, "armorer")) {
			// blacksmith: iron ingots, a few iron armor pieces, rarely diamonds / obsidian
			int ingotStacks = 1 + rnd.nextInt(2);
			for (int i = 0; i < ingotStacks; ++i)
				putItem(chest, rnd, used, ItemInstance(Item::ironIngot, 1 + rnd.nextInt(5)));
			Item* armor[4] = { Item::helmet_iron, Item::chestplate_iron, Item::leggings_iron, Item::boots_iron };
			int pieces = 1 + rnd.nextInt(2);
			int first = rnd.nextInt(4);
			for (int i = 0; i < pieces; ++i)
				putItem(chest, rnd, used, ItemInstance(armor[(first + i * (1 + rnd.nextInt(3))) & 3], 1));
			if (rnd.nextInt(10) == 0)
				putItem(chest, rnd, used, ItemInstance(Item::emerald, 1 + rnd.nextInt(2))); // Item::emerald is the diamond item
			if (rnd.nextInt(8) == 0)
				putItem(chest, rnd, used, ItemInstance(Tile::obsidian, 1 + rnd.nextInt(3)));
		} else {
			// houses: bread, wheat seeds and wheat
			Item* food[3] = { Item::bread, Item::seeds_wheat, Item::wheat };
			for (int i = 0; i < 3; ++i) {
				int stacks = 1 + rnd.nextInt(2);
				for (int j = 0; j < stacks; ++j)
					putItem(chest, rnd, used, ItemInstance(food[i], 1 + rnd.nextInt(6)));
			}
		}
	}

	static void putItem(ChestTileEntity* chest, Random& rnd, bool* used, ItemInstance item) {
		const int size = std::min(chest->getContainerSize(), 64);
		int slot = rnd.nextInt(size);
		for (int i = 0; i < size && used[slot]; ++i) slot = (slot + 1) % size;
		if (used[slot]) return;
		used[slot] = true;
		chest->setItem(slot, &item);
	}

	RandomLevelSource* source;
	Level* level;
	std::map<int64_t, Village> villages;
	std::map<int64_t, RawChunk> rawCache;
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_LEVELGEN_VILLAGE__VillageGenerator_H__*/
