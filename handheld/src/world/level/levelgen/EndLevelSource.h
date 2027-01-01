#ifndef NET_MINECRAFT_WORLD_LEVEL_LEVELGEN__EndLevelSource_H__
#define NET_MINECRAFT_WORLD_LEVEL_LEVELGEN__EndLevelSource_H__

// Terrain for the End: one island of end stone floating in the void, shaped
// like an upside-down dome. Ten obsidian pillars stand in a ring around the
// middle, each topped with bedrock and an end crystal, and in the very middle
// sits the bedrock exit fountain. The ender dragon (EnderDragon) lives here;
// killing it opens the fountain into an end portal home.
//
// Players arrive on a small obsidian platform out towards the island's edge
// (buildArrivalPlatform, rebuilt every time someone comes through).

#include "../chunk/ChunkSource.h"
#include "../chunk/LevelChunk.h"
#include "../Level.h"
#include "../tile/Tile.h"
#include "../../entity/MobCategory.h"
#include "../../../util/Random.h"
#include "../../../util/Mth.h"
#include <cmath>
#include <cstdint>
#include <algorithm>

class EndLevelSource : public ChunkSource
{
public:
	static const int ISLAND_RADIUS = 72;
	static const int SURFACE_Y = 62;     // top block of the island (roughly)
	static const int FOUNTAIN_Y = 64;    // floor of the exit fountain's pool
	static const int PILLAR_COUNT = 10;
	static const int PILLAR_RING = 42;
	static const int PLATFORM_Y = 48;

	struct Pillar { int x, z, radius, height; };

	EndLevelSource(Level* level, long seed)
	:	level(level), seed(seed)
	{
		getPillars(level, pillars);
	}

	// Middle of the island: (0, 0), or the middle of the map in old-style finite worlds.
	static int centerX(Level* level) { return level->isInfinite() ? 0 : 128; }
	static int centerZ(Level* level) { return level->isInfinite() ? 0 : 128; }

	// The pillars, the same every time for a given world (Java Edition's layout:
	// heights 76..103 in steps of 3 shuffled around the ring, the taller the wider).
	static void getPillars(Level* level, Pillar* out) {
		int heights[PILLAR_COUNT];
		for (int i = 0; i < PILLAR_COUNT; ++i) heights[i] = i;
		Random rnd((long)((uint32_t)level->getSeed() ^ 0xE4D5A7C1u));
		for (int i = PILLAR_COUNT - 1; i > 0; --i) {
			int j = rnd.nextInt(i + 1);
			std::swap(heights[i], heights[j]);
		}
		const int cx = centerX(level), cz = centerZ(level);
		for (int i = 0; i < PILLAR_COUNT; ++i) {
			double a = 2.0 * (-Mth::PI + (Mth::PI / PILLAR_COUNT) * i);
			out[i].x = cx + Mth::floor((float)(PILLAR_RING * std::cos(a)));
			out[i].z = cz + Mth::floor((float)(PILLAR_RING * std::sin(a)));
			int k = heights[i];
			out[i].radius = 2 + k / 3;
			out[i].height = 76 + k * 3;
		}
	}

	// Where each pillar's crystal sits.
	static void crystalPos(const Pillar& p, int& x, int& y, int& z) { x = p.x; y = p.height + 1; z = p.z; }

	// The exit fountain: is it open (holding end portal blocks)?
	static bool isFountainOpen(Level* level) {
		return Tile::endPortal && level->getTile(centerX(level) + 2, FOUNTAIN_Y, centerZ(level)) == Tile::endPortal->id;
	}

	// Open the fountain (the dragon is dead): end portal in its pool, the egg on top.
	static void openFountain(Level* level) {
		const int cx = centerX(level), cz = centerZ(level);
		for (int dx = -3; dx <= 3; ++dx)
			for (int dz = -3; dz <= 3; ++dz) {
				if (fountainCell(dx, dz) != POOL) continue;
				level->setTile(cx + dx, FOUNTAIN_Y, cz + dz, Tile::endPortal->id);
			}
		level->setTile(cx, FOUNTAIN_Y + 4, cz, Tile::dragonEgg->id);
	}

	// Edge of the island in direction `angle` (radians, from +x towards +z).
	static float islandRadius(long seed, float angle) {
		return ISLAND_RADIUS + 5.0f * std::sin(angle * 3 + seedPhase(seed, 0)) + 3.0f * std::sin(angle * 7 + seedPhase(seed, 1));
	}

	// Where players come into the End: a 5x5 obsidian platform with room above
	// it, inside the underside of the island's east end (like Java Edition, you
	// dig your way up from there).
	static void buildArrivalPlatform(Level* level, int& px, int& py, int& pz) {
		px = centerX(level) + (int)islandRadius(level->getSeed(), 0) - 12;
		py = PLATFORM_Y;
		pz = centerZ(level);
		for (int dx = -2; dx <= 2; ++dx)
			for (int dz = -2; dz <= 2; ++dz)
				for (int dy = -1; dy <= 3; ++dy)
					level->setTileNoUpdate(px + dx, py + dy, pz + dz, dy == -1 ? Tile::obsidian->id : 0);
		level->setTilesDirty(px - 3, py - 2, pz - 3, px + 3, py + 4, pz + 3);
		for (int dx = -2; dx <= 2; ++dx)
			for (int dz = -2; dz <= 2; ++dz)
				for (int dy = -1; dy <= 3; ++dy)
					level->sendTileUpdated(px + dx, py + dy, pz + dz);   // (anyone already in the End sees it)
	}

	bool hasChunk(int x, int z) { return true; }
	LevelChunk* create(int x, int z) { return getChunk(x, z); }

	LevelChunk* getChunk(int xOffs, int zOffs) {
		unsigned char* blocks = new unsigned char[LevelChunk::ChunkBlockCount];
		std::fill(blocks, blocks + LevelChunk::ChunkBlockCount, 0);
		LevelChunk* chunk = new LevelChunk(level, blocks, xOffs, zOffs);
		const int cx = centerX(level), cz = centerZ(level);
		const int stone = Tile::endStone->id, obsidian = Tile::obsidian->id, bedrock = Tile::unbreakable->id;

		for (int x = 0; x < 16; x++)
			for (int z = 0; z < 16; z++) {
				const int wx = xOffs * 16 + x, wz = zOffs * 16 + z;
				const int col = x << CHUNK_X_SHIFT | z << CHUNK_Z_SHIFT;

				// the island
				float dx = (float)(wx - cx), dz = (float)(wz - cz);
				float d = std::sqrt(dx * dx + dz * dz);
				float angle = std::atan2(dz, dx);
				float r = islandRadius(seed, angle);
				if (d < r) {
					float t = d / r;
					int top = SURFACE_Y;
					if (d > 8) top += (int)(1.5f * std::sin(wx * 0.11f + seedPhase(seed, 2)) + 1.5f * std::sin(wz * 0.13f + seedPhase(seed, 3)) - 1.5f * t * t);
					int depth = (int)(4 + 44 * std::sqrt(std::max(0.0f, 1 - t * t)) * (0.85f + 0.15f * std::sin(wx * 0.3f + wz * 0.21f)));
					for (int y = std::max(1, top - depth); y <= top; y++)
						blocks[col | y] = (unsigned char)stone;
				}

				// obsidian pillars, each with bedrock and a crystal on top
				for (int i = 0; i < PILLAR_COUNT; ++i) {
					const Pillar& p = pillars[i];
					int px = wx - p.x, pz = wz - p.z;
					if (px * px + pz * pz > p.radius * p.radius + p.radius) continue;
					for (int y = SURFACE_Y - 12; y <= p.height; y++)
						blocks[col | y] = (unsigned char)obsidian;
					if (px == 0 && pz == 0) {
						blocks[col | p.height] = (unsigned char)bedrock;
						blocks[col | (p.height + 1)] = (unsigned char)Tile::endCrystal->id;
					}
				}

				// the exit fountain in the middle
				int fx = wx - cx, fz = wz - cz;
				if (std::abs(fx) <= 3 && std::abs(fz) <= 3) {
					int cell = fountainCell(fx, fz);
					if (cell == RIM) {
						blocks[col | (FOUNTAIN_Y - 1)] = (unsigned char)bedrock;
						blocks[col | FOUNTAIN_Y] = (unsigned char)bedrock;
					} else if (cell == POOL) {
						blocks[col | (FOUNTAIN_Y - 1)] = (unsigned char)bedrock;
					} else if (cell == CENTER) {
						for (int y = FOUNTAIN_Y - 1; y <= FOUNTAIN_Y + 3; y++)
							blocks[col | y] = (unsigned char)bedrock;
					}
					if (cell != NONE)
						for (int y = FOUNTAIN_Y + (cell == RIM ? 1 : cell == CENTER ? 4 : 0); y < FOUNTAIN_Y + 6; y++)
							blocks[col | y] = 0;
				}
			}
		chunk->recalcHeightmap();
		return chunk;
	}

	void postProcess(ChunkSource* parent, int xt, int zt) {
		// torches around the top of the fountain's middle pillar
		const int cx = centerX(level), cz = centerZ(level);
		const int x0 = xt * 16, z0 = zt * 16;
		static const int TORCHES[4][3] = { {1, 0, 1}, {-1, 0, 2}, {0, 1, 3}, {0, -1, 4} };
		for (int i = 0; i < 4; ++i) {
			int x = cx + TORCHES[i][0], z = cz + TORCHES[i][1];
			if (x < x0 || x >= x0 + 16 || z < z0 || z >= z0 + 16) continue;
			level->setTileAndDataNoUpdate(x, FOUNTAIN_Y + 2, z, Tile::torch->id, TORCHES[i][2]);
		}
		// the crystals were written straight into the chunk: give them their
		// tile entities so they get drawn
		for (int i = 0; i < PILLAR_COUNT; ++i) {
			int x, y, z;
			crystalPos(pillars[i], x, y, z);
			if (x >= x0 && x < x0 + 16 && z >= z0 && z < z0 + 16 && level->getTile(x, y, z) == Tile::endCrystal->id)
				level->getTileEntity(x, y, z);
		}
	}

	bool tick() { return false; }
	bool shouldSave() { return true; }

	// nothing spawns in the End but the dragon
	// endermen live here
	Biome::MobList getMobsAt(const MobCategory& mobCategory, int x, int y, int z) {
		Biome::MobList list;
		if (&mobCategory == &MobCategory::monster)
			list.push_back(Biome::MobSpawnerData(MobTypes::Enderman, 10, 4, 4));
		return list;
	}

	std::string gatherStats() { return "EndLevelSource"; }

private:
	enum { NONE, RIM, POOL, CENTER };
	// the fountain: a 7x7 bedrock bowl with a pillar in the middle
	static int fountainCell(int dx, int dz) {
		int d2 = dx * dx + dz * dz;
		if (d2 == 0) return CENTER;
		if (d2 <= 6) return POOL;     // within ~2.5
		if (d2 <= 12) return RIM;     // within ~3.5
		return NONE;
	}

	static float seedPhase(long seed, int i) {
		uint32_t s = (uint32_t)seed * 0x9E3779B1u + (uint32_t)i * 0x85EBCA77u;
		s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12;
		return (s & 0xFFFF) / 65536.0f * Mth::PI * 2;
	}

	Level* level;
	long seed;
	Pillar pillars[PILLAR_COUNT];
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_LEVELGEN__EndLevelSource_H__*/
