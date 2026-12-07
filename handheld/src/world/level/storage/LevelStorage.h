#ifndef NET_MINECRAFT_WORLD_LEVEL_STORAGE__LevelStorage_H__
#define NET_MINECRAFT_WORLD_LEVEL_STORAGE__LevelStorage_H__

//package net.minecraft.world.level.storage;

#include <vector>
#include <string>

class LevelData;
class ChunkStorage;
class Dimension;
class Player;
class Level;
class LevelChunk;
class CompoundTag;

class LevelStorage
{
public:
	virtual ~LevelStorage() {}
	
    virtual LevelData* prepareLevel(Level* level) = 0;

	virtual ChunkStorage* createChunkStorage(Dimension* dimension) = 0;

    virtual void saveLevelData(LevelData& levelData, std::vector<Player*>* players) = 0;
	virtual void saveLevelData(LevelData& levelData) {
		saveLevelData(levelData, NULL);
	}

    virtual void closeAll() = 0;

	virtual void saveGame(Level* level) {}
	virtual void loadEntities(Level* level, LevelChunk* levelChunk) {}
	virtual void finishPreload() {}
	// A second, independent storage for the same world (a server's nether and
	// end levels each have their own), or NULL if this kind can't do that.
	virtual LevelStorage* openAnother() { return NULL; }

	// Per-user player state save/load (used by dedicated server)
	virtual void saveServerPlayer(Player* player) {}
	// Returns true if a previously-saved position/inventory was actually found
	// and loaded for this player, false if they're new (defaults left as-is).
	virtual bool loadServerPlayer(Player* player) { return false; }
	virtual bool hasOperators() const { return false; }
	virtual bool isOperator(const std::string& name) const { return false; }
	virtual bool setOperator(const std::string& name, bool isOp) { return false; }

	//void checkSession() throws LevelConflictException;
	//PlayerIO getPlayerIO();
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_STORAGE__LevelStorage_H__*/
