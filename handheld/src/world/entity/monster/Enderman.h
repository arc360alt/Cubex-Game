#ifndef NET_MINECRAFT_WORLD_ENTITY_MONSTER__Enderman_H__
#define NET_MINECRAFT_WORLD_ENTITY_MONSTER__Enderman_H__

// The enderman: tall, black, leaves you be unless you look it in the eyes
// or hit it. It teleports (out of water and rain, away from arrows, out of
// the sun, after a target that's got away), and moves blocks about.

#include "Monster.h"

class Enderman : public Monster
{
	typedef Monster super;
	static const int DATA_CARRY_ID = 16;     // short: the block it holds
	static const int DATA_CARRY_DATA = 17;   // char
	static const int DATA_FLAGS = 18;        // char: bit 0 angry
public:
	Enderman(Level* level);

	void aiStep();
	bool hurt(Entity* source, int dmg);
	int getMaxHealth();
	int getEntityTypeId() const;

	int getCarryTile();
	int getCarryData();
	void setCarry(int tile, int data);
	bool isAngry();
	void setAngry(bool angry);

	void addAdditonalSaveData(CompoundTag* tag);
	void readAdditionalSaveData(CompoundTag* tag);

	static bool canCarry(int tile);

protected:
	Entity* findAttackTarget();
	bool lookedAtBy(Player* player);
	bool teleport();
	bool teleportTowards(Entity* e);
	bool teleportTo(float x, float y, float z);
	int getDeathLoot();
	const char* getAmbientSound() { return NULL; }
	std::string getHurtSound() { return "mob.zombiehurt"; }
	std::string getDeathSound() { return "mob.zombiedeath"; }

	int stareTime;
	int teleportTime;
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_MONSTER__Enderman_H__*/
