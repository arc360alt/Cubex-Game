#ifndef NET_MINECRAFT_WORLD_LEVEL_CHUNK__ChunkCache_H__
#define NET_MINECRAFT_WORLD_LEVEL_CHUNK__ChunkCache_H__

//package net.minecraft.world.level.chunk;

#include "ChunkSource.h"
#include "storage/ChunkStorage.h"
#include "EmptyLevelChunk.h"
#include "../Level.h"
#include "../LevelConstants.h"
#include <unordered_map>
#include <cstdint>
#include <mutex>

class ChunkCache: public ChunkSource {
    //static const int CHUNK_CACHE_WIDTH = CHUNK_CACHE_WIDTH; // WAS 32;
    static const int MAX_SAVES = 2;
public:
    ChunkCache(Level* level_, ChunkStorage* storage_, ChunkSource* source_)
	:	xLast(-999999999),
		zLast(-999999999),
		last(NULL),
		level(level_),
		storage(storage_),
		source(source_)
	{
		isChunkCache = true;
		emptyChunk = new EmptyLevelChunk(level_, NULL, 0, 0);
    }

	~ChunkCache() {
        std::lock_guard<std::recursive_mutex> lock(_chunksMutex);
		delete source;
		delete emptyChunk;
		for (auto& kv : chunks) {
			if (kv.second && kv.second != emptyChunk) {
				kv.second->deleteBlockData();
				delete kv.second;
			}
		}
	}

	static int64_t chunkKey(int x, int z) {
		return ((int64_t)(uint32_t)x << 32) | (uint32_t)z;
	}

    bool fits(int x, int z) {
        if (level->isInfinite()) return true;
        return (x >= 0 && z >= 0 && x < CHUNK_CACHE_WIDTH && z < CHUNK_CACHE_WIDTH);
    }

    bool hasChunk(int x, int z) {
		std::lock_guard<std::recursive_mutex> lock(_chunksMutex);
        if (!fits(x, z)) return true;
        if (x == xLast && z == zLast && last != NULL) return true;
        int64_t key = chunkKey(x, z);
        auto it = chunks.find(key);
        return it != chunks.end() && it->second != NULL && (it->second == emptyChunk || it->second->isAt(x, z));
    }

    LevelChunk* create(int x, int z) {
        return getChunk(x, z);
    }

    LevelChunk* getChunk(int x, int z) {
        std::lock_guard<std::recursive_mutex> lock(_chunksMutex);
		if (x == xLast && z == zLast && last != NULL) return last;
		if (!fits(x, z)) return emptyChunk;

        int64_t key = chunkKey(x, z);
        if (!hasChunk(x, z)) {
            // No eviction needed — hash map holds each (x,z) independently
            LevelChunk* newChunk = load(x, z);
			bool updateLights = false;
            if (newChunk == NULL) {
                if (source == NULL) newChunk = emptyChunk;
                else {
                    newChunk = source->getChunk(x, z);
                    if (newChunk == NULL) newChunk = emptyChunk;
                }
            } else {
				updateLights = true;
            }
            chunks[key] = newChunk;
            if (newChunk != NULL) newChunk->lightLava();
            if (newChunk != NULL && newChunk != emptyChunk) linkBlockLight(x, z, newChunk);

			// Block light of a loaded chunk is rebuilt by lightLava() and linkBlockLight()
			// above; only sky light still needs this per-column pass (and dimensions with
			// a ceiling, like the nether, have no sky light at all).
			if (updateLights && !level->dimension->hasCeiling) {
				for (int cx = 0; cx < 16; cx++) {
					for (int cz = 0; cz < 16; cz++) {
						int height = level->getHeightmap(cx + x * 16, cz + z * 16);
						for (int cy = height; cy >= 0; cy--) {
							level->updateLight(LightLayer::Sky, cx + x * 16, cy, cz + z * 16, cx + x * 16, cy, cz + z * 16);
						}
					}
				}
			}

            LevelChunk* stored = chunks[key];
            if (stored != NULL) stored->load();

            // Tell the renderer (via LevelListener) that this chunk's blocks exist now,
            // so it rebuilds the faces at the boundary with already-rendered neighbours.
            level->setTilesDirty(x * 16, 0, z * 16, x * 16 + 15, Level::DEPTH - 1, z * 16 + 15);

            if (chunks[key] != NULL && !chunks[key]->terrainPopulated && hasChunk(x + 1, z + 1) && hasChunk(x, z + 1) && hasChunk(x + 1, z)) postProcess(this, x, z);
            if (hasChunk(x - 1, z) && !getChunk(x - 1, z)->terrainPopulated && hasChunk(x - 1, z + 1) && hasChunk(x, z + 1) && hasChunk(x - 1, z)) postProcess(this, x - 1, z);
            if (hasChunk(x, z - 1) && !getChunk(x, z - 1)->terrainPopulated && hasChunk(x + 1, z - 1) && hasChunk(x, z - 1) && hasChunk(x + 1, z)) postProcess(this, x, z - 1);
            if (hasChunk(x - 1, z - 1) && !getChunk(x - 1, z - 1)->terrainPopulated && hasChunk(x - 1, z - 1) && hasChunk(x, z - 1) && hasChunk(x - 1, z)) postProcess(this, x - 1, z - 1);
        }
        xLast = x;
        zLast = z;
        last = chunks[key];
        return chunks[key];
    }

	Biome::MobList getMobsAt(const MobCategory& mobCategory, int x, int y, int z) {
		return source->getMobsAt(mobCategory, x, y, z);
	}

    void postProcess(ChunkSource* parent, int x, int z) {
		std::lock_guard<std::recursive_mutex> lock(_chunksMutex);
		if (!fits(x, z)) return;
        LevelChunk* chunk = getChunk(x, z);
        if (!chunk->terrainPopulated) {
            chunk->terrainPopulated = true;
            if (source != NULL) {
                source->postProcess(parent, x, z);
				chunk->clearUpdateMap();
            }
        }
    }

    //bool save(bool force, ProgressListener progressListener) {
    //    int saves = 0;
    //    int count = 0;
    //    if (progressListener != NULL) {
    //        for (int i = 0; i < chunks.length; i++) {
    //            if (chunks[i] != NULL && chunks[i].shouldSave(force)) {
    //                count++;
    //            }
    //        }
    //    }
    //    int cc = 0;
    //    for (int i = 0; i < chunks.length; i++) {
    //        if (chunks[i] != NULL) {
    //            if (force && !chunks[i].dontSave) saveEntities(chunks[i]);
    //            if (chunks[i].shouldSave(force)) {
    //                save(chunks[i]);
    //                chunks[i].unsaved = false;
    //                if (++saves == MAX_SAVES && !force) return false;
    //                if (progressListener != NULL) {
    //                    if (++cc % 10 == 0) {
    //                        progressListener.progressStagePercentage(cc * 100 / count);
    //                    }
    //                }
    //            }
    //        }
    //    }

    //    if (force) {
    //        if (storage == NULL) return true;
    //        storage.flush();
    //    }
    //    return true;
    //}

    bool tick() {
        if (storage != NULL) storage->tick();
        return source->tick();
    }

    bool shouldSave() {
        return true;
    }

	bool findNearestVillage(int x, int z, int maxDistance, int& vx, int& vy, int& vz) {
		std::lock_guard<std::recursive_mutex> lock(_chunksMutex);
		return source != NULL && source->findNearestVillage(x, z, maxDistance, vx, vy, vz);
	}

	bool findNearestStructure(int kind, int x, int z, int maxDistance, int& sx, int& sy, int& sz) {
		std::lock_guard<std::recursive_mutex> lock(_chunksMutex);
		return source != NULL && source->findNearestStructure(kind, x, z, maxDistance, sx, sy, sz);
	}

	bool isInsideStructure(int kind, int x, int y, int z) {
		std::lock_guard<std::recursive_mutex> lock(_chunksMutex);
		return source != NULL && source->isInsideStructure(kind, x, y, z);
	}

    std::string gatherStats() {
        return "ChunkCache: 1024";
    }
	
	void saveAll(bool onlyUnsaved) {
        std::lock_guard<std::recursive_mutex> lock(_chunksMutex);
		if (storage != NULL) {
			std::vector<LevelChunk*> chunkList;
			for (auto& kv : chunks) {
				LevelChunk* chunk = kv.second;
				if (chunk && chunk != emptyChunk)
					if (!onlyUnsaved || chunk->shouldSave(false))
						chunkList.push_back(chunk);
			}
			storage->saveAll(level, chunkList);
		}
	}
private:
    // Each chunk lights its own lava/glowstone when it appears (lightLava). Light
    // that should spill over a chunk edge is handed to the level's light queue:
    // recompute the column of blocks on each side of every edge shared with an
    // already-loaded neighbour, if the other side has something giving off light.
    void linkBlockLight(int x, int z, LevelChunk* c) {
        static const int DX[4] = { -1, 1, 0, 0 }, DZ[4] = { 0, 0, -1, 1 };
        for (int d = 0; d < 4; ++d) {
            int nx = x + DX[d], nz = z + DZ[d];
            auto it = chunks.find(chunkKey(nx, nz));
            if (it == chunks.end() || it->second == NULL || it->second == emptyChunk || !it->second->isAt(nx, nz)) continue;
            LevelChunk* n = it->second;
            if (!n->hasLightEmitters && !c->hasLightEmitters) continue;
            int x0 = x * 16, z0 = z * 16;
            // the edge column of each chunk (local coordinates)
            int ourLX = DX[d] < 0 ? 0 : 15, ourLZ = DZ[d] < 0 ? 0 : 15;
            int nLX = DX[d] < 0 ? 15 : 0, nLZ = DZ[d] < 0 ? 15 : 0;
            int y0, y1;
            if (DX[d] != 0) {
                int ours = DX[d] < 0 ? x0 : x0 + 15, theirs = DX[d] < 0 ? x0 - 1 : x0 + 16;
                if (n->hasLightEmitters && litRange(n, nLX, -1, y0, y1)) level->updateLight(LightLayer::Block, ours, y0, z0, ours, y1, z0 + 15);
                if (c->hasLightEmitters && litRange(c, ourLX, -1, y0, y1)) level->updateLight(LightLayer::Block, theirs, y0, z0, theirs, y1, z0 + 15);
            } else {
                int ours = DZ[d] < 0 ? z0 : z0 + 15, theirs = DZ[d] < 0 ? z0 - 1 : z0 + 16;
                if (n->hasLightEmitters && litRange(n, -1, nLZ, y0, y1)) level->updateLight(LightLayer::Block, x0, y0, ours, x0 + 15, y1, ours);
                if (c->hasLightEmitters && litRange(c, -1, ourLZ, y0, y1)) level->updateLight(LightLayer::Block, x0, y0, theirs, x0 + 15, y1, theirs);
            }
        }
    }

    // Heights of the light (above 1) in one edge column of a chunk: lx fixed
    // (lz = -1) or lz fixed (lx = -1). False if that edge is dark.
    static bool litRange(LevelChunk* c, int lx, int lz, int& y0, int& y1) {
        y0 = Level::DEPTH; y1 = -1;
        for (int i = 0; i < 16; ++i) {
            int bx = lx < 0 ? i : lx, bz = lz < 0 ? i : lz;
            for (int y = 0; y < Level::DEPTH; ++y)
                if (c->getBrightness(LightLayer::Block, bx, y, bz) > 1) {
                    if (y < y0) y0 = y;
                    if (y > y1) y1 = y;
                }
        }
        return y1 >= 0;
    }

    LevelChunk* load(int x, int z) {
        if (storage == NULL) return NULL;
        LevelChunk* levelChunk = storage->load(level, x, z);
        if (levelChunk != NULL) {
            levelChunk->lastSaveTime = level->getTime();
        }
        return levelChunk;
    }

    void saveEntities(LevelChunk* levelChunk) {
        if (storage == NULL) return;
        //try {
            storage->saveEntities(level, levelChunk);
        //} catch (Error e) {
        //    e.printStackTrace();
        //}
    }

    void save(LevelChunk* levelChunk) {
        if (storage == NULL) return;
        //try {
            levelChunk->lastSaveTime = level->getTime();
            storage->save(level, levelChunk);
        //} catch (IOException e) {
        //    e.printStackTrace();
        //}
    }

public:
	int xLast;
    int zLast;
private:
    LevelChunk* emptyChunk;
    ChunkSource* source;
    ChunkStorage* storage;
    std::unordered_map<int64_t, LevelChunk*> chunks;
    mutable std::recursive_mutex _chunksMutex;
    Level* level;

    LevelChunk* last;

};

#endif /*NET_MINECRAFT_WORLD_LEVEL_CHUNK__ChunkCache_H__*/
