#ifndef NET_MINECRAFT_WORLD_ENTITY_ITEM__ExperienceOrb_H__
#define NET_MINECRAFT_WORLD_ENTITY_ITEM__ExperienceOrb_H__

// An experience orb: dropped by mobs (and players when they die), it drifts
// to the nearest player within 8 blocks and gives them its experience.

#include "../Entity.h"

class ExperienceOrb : public Entity
{
	typedef Entity super;
public:
	ExperienceOrb(Level* level);
	ExperienceOrb(Level* level, float x, float y, float z, int value);

	void tick();
	void playerTouch(Player* player);
	bool hurt(Entity* source, int damage) { return false; }
	int getEntityTypeId() const;
	int getAuxData() { return value; }

	// Split an amount into orbs the way Java does (bigger orbs for more)
	static int splitValue(int value);
	// Drop this much experience at (x, y, z) as orbs (server side)
	static void award(Level* level, float x, float y, float z, int amount);
	// Experience for mining an ore block (0 for non-ores); drops it at the block
	static void dropOreExperience(Level* level, int tileId, int x, int y, int z);

	int value;
	int age;
	int tickCount;
	int throwTime;

protected:
	void addAdditonalSaveData(CompoundTag* tag);
	void readAdditionalSaveData(CompoundTag* tag);
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_ITEM__ExperienceOrb_H__*/
