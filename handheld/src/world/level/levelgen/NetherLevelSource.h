#ifndef NET_MINECRAFT_WORLD_LEVEL_LEVELGEN__NetherLevelSource_H__
#define NET_MINECRAFT_WORLD_LEVEL_LEVELGEN__NetherLevelSource_H__

// Terrain generator for the nether, after Java Edition's original nether:
// netherrack floor and ceiling with big open caverns between them, a lava sea
// below y = 32, bedrock at the top and bottom, gold and quartz ore veins in the
// netherrack, glowstone clusters hanging from the ceiling, mushrooms, zombie
// pigmen, and the ruins of old nether reactors with chests holding the things
// a nether reactor used to give out.

#include "../chunk/ChunkSource.h"
#include "../chunk/LevelChunk.h"
#include "../Level.h"
#include "../tile/Tile.h"
#include "../tile/HeavyTile.h"
#include "../tile/entity/ChestTileEntity.h"
#include "../../item/Item.h"
#include "../../item/ItemInstance.h"
#include "../../entity/EntityTypes.h"
#include "../../entity/MobCategory.h"
#include "synth/PerlinNoise.h"
#include "fortress/FortressGenerator.h"
#include "../../../util/Random.h"
#include "../../../util/Mth.h"
#include "../../../raknet/SimpleMutex.h"
#include <cmath>
#include <cstdint>
#include <cstring>

class NetherLevelSource : public ChunkSource
{
public:
	static const int LAVA_LEVEL = 32;
	static const int CELL_W = 4;   // noise is sampled every 4 blocks across...
	static const int CELL_H = 8;   // ...and every 8 blocks up
	static const int XS = 16 / CELL_W + 1, YS = 128 / CELL_H + 1, ZS = 16 / CELL_W + 1;

	NetherLevelSource(Level* level, long seed)
	:	level(level),
		seed(seed),
		random(seed),
		lperlinNoise1(&random, 16),
		lperlinNoise2(&random, 16),
		perlinNoise1(&random, 8),
		pnr(NULL), ar(NULL), br(NULL),
		fortresses(new FortressGenerator(level, seed))
	{}

	~NetherLevelSource() {
		delete fortresses;
		delete[] pnr;
		delete[] ar;
		delete[] br;
	}

	bool hasChunk(int x, int z) { return true; }
	LevelChunk* create(int x, int z) { return getChunk(x, z); }

	LevelChunk* getChunk(int xOffs, int zOffs) {
		mutex.Lock();
		unsigned char* blocks = new unsigned char[LevelChunk::ChunkBlockCount];
		memset(blocks, 0, LevelChunk::ChunkBlockCount);   // (the nether is 128 tall; air above its roof)
		LevelChunk* chunk = new LevelChunk(level, blocks, xOffs, zOffs);
		prepareHeights(xOffs, zOffs, blocks);
		buildSurfaces(xOffs, zOffs, blocks);
		chunk->recalcHeightmap();
		mutex.Unlock();
		return chunk;
	}

	void postProcess(ChunkSource* parent, int xt, int zt) {
		level->isGeneratingTerrain = true;
		HeavyTile::instaFall = true;
		int xo = xt * 16, zo = zt * 16;

		Random rnd;
		rnd.setSeed((long)(chunkSeed(xt, zt) ^ 0x2545F491u));

		// glowstone hanging from the ceiling
		int clusters = 1 + rnd.nextInt(rnd.nextInt(10) + 1);
		for (int i = 0; i < clusters; ++i)
			placeGlowstone(rnd, xo + rnd.nextInt(16) + 8, rnd.nextInt(120) + 4, zo + rnd.nextInt(16) + 8);
		for (int i = 0; i < 10; ++i)
			placeGlowstone(rnd, xo + rnd.nextInt(16) + 8, rnd.nextInt(128), zo + rnd.nextInt(16) + 8);

		// brown and red mushrooms on the cavern floors
		if (rnd.nextInt(2) == 0) placeMushrooms(rnd, Tile::mushroom1->id, xo, zo);
		if (rnd.nextInt(2) == 0) placeMushrooms(rnd, Tile::mushroom2->id, xo, zo);

		// a ruined nether reactor in about one chunk in ten (not inside fortresses)
		if (rnd.nextInt(10) == 0) {
			int rx = xo + 11 + rnd.nextInt(10), rz = zo + 11 + rnd.nextInt(10);
			if (!fortresses->isNear(rx, rz, 4))
				placeReactorRuin(rnd, rx, rz);
		}

		// nether fortresses, last so nothing grows into their corridors
		fortresses->writeWindow(xo + 8, zo + 8);

		HeavyTile::instaFall = false;
		level->isGeneratingTerrain = false;
	}

	bool tick() { return false; }
	bool shouldSave() { return true; }

	// zombie pigmen roam the nether; fortresses also have blazes
	Biome::MobList getMobsAt(const MobCategory& mobCategory, int x, int y, int z) {
		Biome::MobList list;
		if (&mobCategory != &MobCategory::monster) return list;
		if (fortresses->isInside(x, y, z)) {
			list.push_back(Biome::MobSpawnerData(MobTypes::Blaze, 10, 1, 2));
			list.push_back(Biome::MobSpawnerData(MobTypes::PigZombie, 5, 2, 3));
		} else {
			list.push_back(Biome::MobSpawnerData(MobTypes::PigZombie, 20, 2, 4));
		}
		return list;
	}

	bool findNearestStructure(int kind, int x, int z, int maxDistance, int& sx, int& sy, int& sz) {
		if (kind != STRUCTURE_FORTRESS) return false;
		return fortresses->findNearest(x, z, maxDistance, sx, sy, sz);
	}

	bool isInsideStructure(int kind, int x, int y, int z) {
		return kind == STRUCTURE_FORTRESS && fortresses->isInside(x, y, z);
	}

	std::string gatherStats() { return "NetherLevelSource"; }

private:
	uint32_t chunkSeed(int x, int z) const {
		uint32_t s = (uint32_t)seed ^ (uint32_t)((int64_t)seed >> 32);
		s ^= (uint32_t)x * 0x9E3779B1u;
		s ^= (uint32_t)z * 0x85EBCA77u;
		s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12;
		return s;
	}

	void prepareHeights(int xOffs, int zOffs, unsigned char* blocks) {
		getHeights(xOffs * (16 / CELL_W), 0, zOffs * (16 / CELL_W));
		for (int xc = 0; xc < 16 / CELL_W; xc++)
		for (int zc = 0; zc < 16 / CELL_W; zc++)
		for (int yc = 0; yc < 128 / CELL_H; yc++) {
			float yStep = 1.0f / CELL_H;
			float s0 = buf[((xc + 0) * ZS + (zc + 0)) * YS + (yc + 0)];
			float s1 = buf[((xc + 0) * ZS + (zc + 1)) * YS + (yc + 0)];
			float s2 = buf[((xc + 1) * ZS + (zc + 0)) * YS + (yc + 0)];
			float s3 = buf[((xc + 1) * ZS + (zc + 1)) * YS + (yc + 0)];
			float s0a = (buf[((xc + 0) * ZS + (zc + 0)) * YS + (yc + 1)] - s0) * yStep;
			float s1a = (buf[((xc + 0) * ZS + (zc + 1)) * YS + (yc + 1)] - s1) * yStep;
			float s2a = (buf[((xc + 1) * ZS + (zc + 0)) * YS + (yc + 1)] - s2) * yStep;
			float s3a = (buf[((xc + 1) * ZS + (zc + 1)) * YS + (yc + 1)] - s3) * yStep;
			for (int y = 0; y < CELL_H; y++) {
				float xStep = 1.0f / CELL_W;
				float _s0 = s0, _s1 = s1;
				float _s0a = (s2 - s0) * xStep, _s1a = (s3 - s1) * xStep;
				for (int x = 0; x < CELL_W; x++) {
					int yy = yc * CELL_H + y;
					int offs = (x + xc * CELL_W) << CHUNK_X_SHIFT | (zc * CELL_W) << CHUNK_Z_SHIFT | yy;
					float zStep = 1.0f / CELL_W;
					float val = _s0, vala = (_s1 - _s0) * zStep;
					for (int z = 0; z < CELL_W; z++) {
						int tileId = 0;
						if (yy < LAVA_LEVEL) tileId = Tile::calmLava->id;
						if (val > 0) tileId = Tile::netherrack->id;
						blocks[offs] = (unsigned char)tileId;
						offs += 1 << CHUNK_Z_SHIFT;
						val += vala;
					}
					_s0 += _s0a;
					_s1 += _s1a;
				}
				s0 += s0a; s1 += s1a; s2 += s2a; s3 += s3a;
			}
		}
	}

	void getHeights(int x, int y, int z) {
		const float s = 684.412f;
		const float hs = 2053.236f;
		pnr = perlinNoise1.getRegion(pnr, (float)x, (float)y, (float)z, XS, YS, ZS, s / 80.0f, hs / 60.0f, s / 80.0f);
		ar = lperlinNoise1.getRegion(ar, (float)x, (float)y, (float)z, XS, YS, ZS, s, hs, s);
		br = lperlinNoise2.getRegion(br, (float)x, (float)y, (float)z, XS, YS, ZS, s, hs, s);

		// a wavy band of open space in the middle, solid towards the floor and ceiling
		float yoffs[YS];
		for (int yy = 0; yy < YS; yy++) {
			yoffs[yy] = std::cos(yy * Mth::PI * 6.0f / (float)YS) * 2.0f;
			float dd = (float)yy;
			if (yy > YS / 2) dd = (float)(YS - 1 - yy);
			if (dd < 4) {
				dd = 4 - dd;
				yoffs[yy] -= dd * dd * dd * 10.0f;
			}
		}

		int p = 0;
		for (int xx = 0; xx < XS; xx++)
		for (int zz = 0; zz < ZS; zz++)
		for (int yy = 0; yy < YS; yy++) {
			float bb = ar[p] / 512.0f;
			float cc = br[p] / 512.0f;
			float v = (pnr[p] / 10.0f + 1.0f) / 2.0f;
			float val;
			if (v < 0) val = bb;
			else if (v > 1) val = cc;
			else val = bb + (cc - bb) * v;
			val -= yoffs[yy];
			buf[p] = val;
			p++;
		}
	}

	void buildSurfaces(int xOffs, int zOffs, unsigned char* blocks) {
		Random rnd;
		rnd.setSeed((long)chunkSeed(xOffs, zOffs));
		const int rack = Tile::netherrack->id;

		// bedrock at both height limits
		for (int x = 0; x < 16; x++)
		for (int z = 0; z < 16; z++) {
			int col = x << CHUNK_X_SHIFT | z << CHUNK_Z_SHIFT;
			for (int y = 0; y < 128; y++) {
				if (y <= rnd.nextInt(5) || y >= 127 - rnd.nextInt(5))
					blocks[col | y] = (unsigned char)Tile::unbreakable->id;
			}
		}

		// ore veins in the netherrack
		placeVeins(rnd, blocks, Tile::goldOre->id, 8 + rnd.nextInt(6), 4, 6);
		placeVeins(rnd, blocks, Tile::quartzOre->id, 10 + rnd.nextInt(6), 3, 8);
		// ancient debris: lots in the netherrack by the bedrock at the bottom
		// and the top (4 veins in each band of ~16 blocks), a few further in,
		// hardly any in the middle
		for (int i = 0; i < 4; ++i)
			placeVein(rnd, blocks, Tile::ancientDebris->id, rnd.nextInt(16), 5 + rnd.nextInt(16), rnd.nextInt(16), 2 + rnd.nextInt(3));
		for (int i = 0; i < 4; ++i)
			placeVein(rnd, blocks, Tile::ancientDebris->id, rnd.nextInt(16), 107 + rnd.nextInt(16), rnd.nextInt(16), 2 + rnd.nextInt(3));
		for (int i = 0; i < 4; ++i) {
			const int y = 6 + rnd.nextInt(116);
			const float f = (y - 64) / 58.0f;
			if (rnd.nextFloat() < f * f)
				placeVein(rnd, blocks, Tile::ancientDebris->id, rnd.nextInt(16), y, rnd.nextInt(16), 2 + rnd.nextInt(3));
		}
	}

	// one vein of ore from (x, y, z), wandering, in the netherrack only
	static void placeVein(Random& rnd, unsigned char* blocks, int ore, int x, int y, int z, int size) {
		const int rack = Tile::netherrack->id;
		for (int j = 0; j < size; ++j) {
			if (x >= 0 && x < 16 && z >= 0 && z < 16 && y > 0 && y < 127) {
				int o = x << CHUNK_X_SHIFT | z << CHUNK_Z_SHIFT | y;
				if (blocks[o] == rack) blocks[o] = (unsigned char)ore;
			}
			switch (rnd.nextInt(6)) {
				case 0: x++; break; case 1: x--; break;
				case 2: y++; break; case 3: y--; break;
				case 4: z++; break; default: z--; break;
			}
		}
	}

	static void placeVeins(Random& rnd, unsigned char* blocks, int ore, int veins, int minSize, int sizeRange) {
		const int rack = Tile::netherrack->id;
		for (int i = 0; i < veins; ++i) {
			int x = rnd.nextInt(16), y = 10 + rnd.nextInt(108), z = rnd.nextInt(16);
			int size = minSize + rnd.nextInt(sizeRange);
			for (int j = 0; j < size; ++j) {
				if (x >= 0 && x < 16 && z >= 0 && z < 16 && y > 0 && y < 127) {
					int o = x << CHUNK_X_SHIFT | z << CHUNK_Z_SHIFT | y;
					if (blocks[o] == rack) blocks[o] = (unsigned char)ore;
				}
				switch (rnd.nextInt(6)) {
					case 0: x++; break; case 1: x--; break;
					case 2: y++; break; case 3: y--; break;
					case 4: z++; break; default: z--; break;
				}
			}
		}
	}

	void placeMushrooms(Random& rnd, int id, int xo, int zo) {
		for (int i = 0; i < 24; ++i) {
			int x = xo + 8 + rnd.nextInt(16), z = zo + 8 + rnd.nextInt(16);
			int y = 33 + rnd.nextInt(90);
			// drop to the floor of whatever cavern we're in
			while (y > 32 && level->getTile(x, y, z) == 0 && level->getTile(x, y - 1, z) == 0) --y;
			if (level->getTile(x, y, z) == 0 && level->getTile(x, y - 1, z) == Tile::netherrack->id)
				level->setTileNoUpdate(x, y, z, id);
		}
	}

	// The remains of an old nether reactor: a cracked obsidian shell around a
	// chest of reactor loot, sitting on a cavern floor.
	void placeReactorRuin(Random& rnd, int cx, int cz) {
		// find a floor with headroom, searching down from a random height
		int y = 40 + rnd.nextInt(70);
		int floor = -1;
		for (; y > 34; --y) {
			if (level->getTile(cx, y - 1, cz) == Tile::netherrack->id &&
				level->getTile(cx, y, cz) == 0 && level->getTile(cx, y + 1, cz) == 0 &&
				level->getTile(cx, y + 2, cz) == 0 && level->getTile(cx, y + 3, cz) == 0) {
				floor = y;
				break;
			}
		}
		if (floor < 0) return;
		y = floor;

		const int obsidian = Tile::obsidian->id, glowing = Tile::glowingObsidian->id;
		for (int dx = -2; dx <= 2; ++dx)
		for (int dz = -2; dz <= 2; ++dz) {
			int x = cx + dx, z = cz + dz;
			bool core = dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1;
			bool corner = core && dx != 0 && dz != 0;
			// clear a room and put a solid floor under the whole thing
			for (int h = 0; h <= 4; ++h) level->setTileNoUpdate(x, y + h, z, 0);
			if (!Tile::solid[level->getTile(x, y - 1, z)])
				level->setTileNoUpdate(x, y - 1, z, Tile::netherrack->id);
			if (!core) {
				// scattered rubble around the shell
				if (rnd.nextInt(5) == 0) level->setTileNoUpdate(x, y, z, rnd.nextInt(3) == 0 ? glowing : obsidian);
				continue;
			}
			// base layer: obsidian with glowing corners, like a burnt-out reactor
			level->setTileNoUpdate(x, y, z, corner ? glowing : obsidian);
			// corner pillars, some of them broken
			if (corner) {
				int height = 1 + rnd.nextInt(3);
				for (int h = 1; h <= height; ++h)
					level->setTileNoUpdate(x, y + h, z, rnd.nextInt(4) == 0 ? glowing : obsidian);
			}
			// what's left of the roof
			if (!corner && rnd.nextInt(3) != 0)
				level->setTileNoUpdate(x, y + 3, z, obsidian);
		}

		// the chest in the middle, on the base
		level->setTileNoUpdate(cx, y + 1, cz, Tile::chest->id);
		fillReactorChest(cx, y + 1, cz);
		level->setTilesDirty(cx - 3, y - 2, cz - 3, cx + 3, y + 5, cz + 3);
	}

	void fillReactorChest(int x, int y, int z) {
		TileEntity* te = level->getTileEntity(x, y, z);
		if (!te) return;
		ChestTileEntity* chest = static_cast<ChestTileEntity*>(te);

		uint32_t s = chunkSeed(x, z) ^ ((uint32_t)y * 0xC2B2AE3Du) ^ 0x5EAC7042u;
		s ^= s >> 16; s *= 0x7FEB352Du; s ^= s >> 15;
		Random rnd((long)s);

		bool used[64];
		memset(used, 0, sizeof(used));
		int rolls = 5 + rnd.nextInt(5);
		for (int i = 0; i < rolls; ++i)
			putItem(chest, rnd, used, reactorItem(rnd));
		if (rnd.nextInt(2) == 0)
			putItem(chest, rnd, used, ItemInstance(Item::goldIngot, 1 + rnd.nextInt(3)));
	}

	// the same things a nether reactor gave out, with the same odds
	static ItemInstance reactorItem(Random& rnd) {
		switch (rnd.nextInt(8)) {
			case 0: return ItemInstance(Item::yellowDust, 3);
			case 1: return ItemInstance(Item::seeds_melon);
			case 2: return ItemInstance(Tile::mushroom1);
			case 3: return ItemInstance(Tile::mushroom2);
			case 4: return ItemInstance(Item::reeds);
			case 5: return ItemInstance(Tile::cactus);
			case 6: return ItemInstance(Item::netherQuartz, 4);
			default: break;
		}
		if (rnd.nextInt(10) == 0) return ItemInstance(Tile::bookshelf);
		Item* items[] = { Item::arrow, Item::bed, Item::bone, Item::book, Item::bow,
		                  Item::bowl, Item::feather, Item::painting, Item::door_wood };
		return ItemInstance(items[rnd.nextInt(sizeof(items) / sizeof(items[0]))]);
	}

	static void putItem(ChestTileEntity* chest, Random& rnd, bool* used, ItemInstance item) {
		const int size = chest->getContainerSize() < 64 ? chest->getContainerSize() : 64;
		int slot = rnd.nextInt(size);
		for (int i = 0; i < size && used[slot]; ++i) slot = (slot + 1) % size;
		if (used[slot]) return;
		used[slot] = true;
		chest->setItem(slot, &item);
	}

	void placeGlowstone(Random& rnd, int x, int y, int z) {
		if (y < 2 || y > 125) return;
		if (level->getTile(x, y, z) != 0) return;
		if (level->getTile(x, y + 1, z) != Tile::netherrack->id) return;
		const int gem = Tile::lightGem->id;
		level->setTileNoUpdate(x, y, z, gem);
		for (int i = 0; i < 1500; i++) {
			int x2 = x + rnd.nextInt(8) - rnd.nextInt(8);
			int y2 = y - rnd.nextInt(12);
			int z2 = z + rnd.nextInt(8) - rnd.nextInt(8);
			if (y2 < 1 || level->getTile(x2, y2, z2) != 0) continue;
			int count = 0;
			if (level->getTile(x2 - 1, y2, z2) == gem) count++;
			if (level->getTile(x2 + 1, y2, z2) == gem) count++;
			if (level->getTile(x2, y2 - 1, z2) == gem) count++;
			if (level->getTile(x2, y2 + 1, z2) == gem) count++;
			if (level->getTile(x2, y2, z2 - 1) == gem) count++;
			if (level->getTile(x2, y2, z2 + 1) == gem) count++;
			if (count == 1) level->setTileNoUpdate(x2, y2, z2, gem);
		}
	}

	Level* level;
	long seed;
	Random random;
	PerlinNoise lperlinNoise1;
	PerlinNoise lperlinNoise2;
	PerlinNoise perlinNoise1;
	float* pnr;
	float* ar;
	float* br;
	float buf[XS * YS * ZS];
	FortressGenerator* fortresses;
	RakNet::SimpleMutex mutex;
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_LEVELGEN__NetherLevelSource_H__*/
