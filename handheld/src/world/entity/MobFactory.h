#ifndef NET_MINECRAFT_WORLD_ENTITY__MobFactory_H__
#define NET_MINECRAFT_WORLD_ENTITY__MobFactory_H__

#include "EntityTypes.h"
#include <string>
#include "animal/AnimalInclude.h"
#include "monster/MonsterInclude.h"

// Every mob there is, once: making them, and the list of them (spawn eggs
// use it, so a mob added here gets its own egg).
#define MOB_FACTORY_LIST(X) \
	X(Chicken) \
	X(Cow) \
	X(Pig) \
	X(Sheep) \
	X(Wolf) \
	X(Squid) \
	X(Villager) \
	X(Creeper) \
	X(Zombie) \
	X(Skeleton) \
	X(Spider) \
	X(PigZombie) \
	X(Blaze) \
	X(Enderman) \
	X(EnderDragon)

class MobFactory {
public:
	// all the mob types, and their names ("PigZombie" -> "Pig Zombie")
	static int getMobTypeCount() {
		static const int types[] = {
#define MOB_FACTORY_ID(Name) MobTypes::Name,
			MOB_FACTORY_LIST(MOB_FACTORY_ID)
#undef MOB_FACTORY_ID
		};
		return sizeof(types) / sizeof(types[0]);
	}
	static int getMobType(int i) {
		static const int types[] = {
#define MOB_FACTORY_ID(Name) MobTypes::Name,
			MOB_FACTORY_LIST(MOB_FACTORY_ID)
#undef MOB_FACTORY_ID
		};
		return types[i];
	}
	static std::string getMobName(int mobType) {
		const char* raw = NULL;
		switch (mobType) {
#define MOB_FACTORY_NAME(Name) case MobTypes::Name: raw = #Name; break;
			MOB_FACTORY_LIST(MOB_FACTORY_NAME)
#undef MOB_FACTORY_NAME
			default: return "Mob";
		}
		std::string s;
		for (const char* c = raw; *c; ++c) {
			if (c != raw && *c >= 'A' && *c <= 'Z') s += ' ';
			s += *c;
		}
		return s;
	}

    static Mob* CreateMob(int mobType, Level* level) {
		Mob* mob = NULL;
		switch(mobType) {
#define MOB_FACTORY_CASE(Name) case MobTypes::Name: mob = new Name(level); break;
			MOB_FACTORY_LIST(MOB_FACTORY_CASE)
#undef MOB_FACTORY_CASE
			default:
                LOGE("Unknown mob type requested: %d\n", mobType);
                break;
        }

		if (mob) {
			mob->health = mob->getMaxHealth();
		}
		return mob;
    }

	static void clearStaticTestMobs() {
		getStaticTestMob(0, NULL);
	}

	// @huge @attn: Those needs to be cleared for every new level
	static Mob* getStaticTestMob(int mobType, Level* level) {
		static std::map<int, Mob*> _mobs;
		static Level* lastLevel = NULL;

		bool wantClear = (mobType == 0) && (level == NULL);
		bool newLevel  = (level != lastLevel);
		lastLevel = level;

		// We either want to clear all mobs, or a new level is created
		if (wantClear || newLevel) {
			for (std::map<int, Mob*>::iterator it = _mobs.begin(); it != _mobs.end(); ++it)
				delete it->second;
			_mobs.clear();

			if (wantClear) return NULL;
		}

		std::map<int, Mob*>::iterator it = _mobs.find(mobType);

		if (it != _mobs.end())
			return it->second;

		// Didn't exist, add it
		Mob* mob = CreateMob(mobType, level);
		_mobs.insert(std::make_pair(mobType, mob));
		return mob;
	}
};

#endif /*NET_MINECRAFT_WORLD_ENTITY__MobFactory_H__*/
