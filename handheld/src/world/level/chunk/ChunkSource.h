#ifndef NET_MINECRAFT_WORLD_LEVEL_CHUNK__ChunkSource_H__
#define NET_MINECRAFT_WORLD_LEVEL_CHUNK__ChunkSource_H__

//package net.minecraft.world.level.chunk;

#include <string>
#include "../biome/Biome.h"

class ProgressListener;
class LevelChunk;

class ChunkSource
{
public:
	bool isChunkCache;

	ChunkSource()
	:	isChunkCache(false)
	{}

	virtual ~ChunkSource(){}

	virtual bool hasChunk(int x, int y) = 0;

    virtual LevelChunk* getChunk(int x, int z) = 0;

    virtual LevelChunk* create(int x, int z) = 0;

    virtual void postProcess(ChunkSource* parent, int x, int z) = 0;

    //virtual bool save(bool force, ProgressListener* progressListener) = 0;

    virtual bool tick() = 0;

    virtual bool shouldSave() = 0;
	virtual void saveAll(bool onlyUnsaved) {}

	virtual Biome::MobList getMobsAt(const MobCategory& mobCategory, int x, int y, int z) = 0;

    /**
     * Returns some stats that are rendered when the user holds F3.
     */
    virtual std::string gatherStats() = 0;

	// Find the generated village centre closest to (x, z), searching up to
	// maxDistance blocks away. Returns false if there is none.
	virtual bool findNearestVillage(int x, int z, int maxDistance, int& vx, int& vy, int& vz) { return false; }

	// Other generated structures (strongholds in the overworld, fortresses in the nether)
	enum { STRUCTURE_STRONGHOLD = 1, STRUCTURE_FORTRESS = 2 };
	virtual bool findNearestStructure(int kind, int x, int z, int maxDistance, int& sx, int& sy, int& sz) { return false; }
	// Is (x, y, z) inside a structure of this kind? (used for fortress mob spawning)
	virtual bool isInsideStructure(int kind, int x, int y, int z) { return false; }
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_CHUNK__ChunkSource_H__*/
