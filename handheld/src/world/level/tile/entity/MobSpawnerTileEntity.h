#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE_ENTITY__MobSpawnerTileEntity_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE_ENTITY__MobSpawnerTileEntity_H__

// Monster spawner: while a player is within 16 blocks, spawns up to four of
// its mob around itself every 10-40 seconds, as long as there are fewer than
// six of them nearby. Used for the blaze spawner in nether fortresses.

#include "TileEntity.h"
#include "../../Level.h"
#include "../../../entity/EntityTypes.h"
#include "../../../entity/MobFactory.h"
#include "../../../phys/AABB.h"
#include "../../../../nbt/CompoundTag.h"

class MobSpawnerTileEntity: public TileEntity
{
	typedef TileEntity super;
public:
	static const int MIN_DELAY = 200, MAX_DELAY = 800;
	static const int SPAWN_COUNT = 4, MAX_NEARBY = 6, SPAWN_RANGE = 4, PLAYER_RANGE = 16;

	MobSpawnerTileEntity()
	:	super(TileEntityType::MobSpawner),
		entityId(MobTypes::Blaze),
		spawnDelay(20)
	{}

	bool shouldSave() { return true; }

	void load(CompoundTag* tag) {
		super::load(tag);
		if (tag->contains("EntityId")) entityId = tag->getInt("EntityId");
		spawnDelay = tag->getShort("Delay");
	}

	bool save(CompoundTag* tag) {
		if (!super::save(tag)) return false;
		tag->putInt("EntityId", entityId);
		tag->putShort("Delay", (short)spawnDelay);
		return true;
	}

	void tick() {
		if (!level || level->getNearestPlayer(x + 0.5f, y + 0.5f, z + 0.5f, (float)PLAYER_RANGE) == NULL)
			return;

		float px = x + level->random.nextFloat(), py = y + level->random.nextFloat(), pz = z + level->random.nextFloat();
		level->addParticle(PARTICLETYPE(smoke), px, py, pz, 0, 0, 0);
		level->addParticle(PARTICLETYPE(flame), px, py, pz, 0, 0, 0);

		if (level->isClientSide) return;
		if (spawnDelay > 0) { --spawnDelay; return; }

		for (int i = 0; i < SPAWN_COUNT; ++i) {
			EntityList nearby;
			AABB box((float)x, (float)y, (float)z, (float)x + 1, (float)y + 1, (float)z + 1);
			level->getEntitiesOfType(entityId, box.grow(8, 4, 8), nearby);
			if ((int)nearby.size() >= MAX_NEARBY) break;

			Mob* mob = MobFactory::CreateMob(entityId, level);
			if (!mob) break;
			float mx = x + (level->random.nextFloat() - level->random.nextFloat()) * SPAWN_RANGE + 0.5f;
			float my = (float)(y + level->random.nextInt(3) - 1);
			float mz = z + (level->random.nextFloat() - level->random.nextFloat()) * SPAWN_RANGE + 0.5f;
			mob->moveTo(mx, my, mz, level->random.nextFloat() * 360, 0);
			if (mob->canSpawn()) {
				level->addEntity(mob);
				for (int p = 0; p < 20; ++p)
					level->addParticle(PARTICLETYPE(explode), mx + (level->random.nextFloat() - 0.5f), my + level->random.nextFloat(), mz + (level->random.nextFloat() - 0.5f), 0, 0, 0);
			} else {
				delete mob;
			}
		}
		spawnDelay = MIN_DELAY + level->random.nextInt(MAX_DELAY - MIN_DELAY);
	}

	int entityId;
	int spawnDelay;
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE_ENTITY__MobSpawnerTileEntity_H__*/
