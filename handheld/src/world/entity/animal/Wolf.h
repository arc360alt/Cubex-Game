#ifndef NET_MINECRAFT_WORLD_ENTITY_ANIMAL__Wolf_H__
#define NET_MINECRAFT_WORLD_ENTITY_ANIMAL__Wolf_H__

// Wolves: in packs in forests and taigas. Hit one and the pack turns on
// you; feed one bones and (now and then) it's yours: it follows you,
// sits when you tell it to (use it), fights what you fight and what
// fights you, and heals on meat.

#include "Animal.h"
#include <string>

class Player;

class Wolf : public Animal
{
	typedef Animal super;
	static const int DATA_FLAGS = 16;   // 1 sitting, 2 angry, 4 tame
	static const int DATA_OWNER = 17;   // the owner's name
public:
	Wolf(Level* level);

	int getEntityTypeId() const;
	int getMaxHealth();
	std::string getTexture();
	bool interact(Player* player);
	bool hurt(Entity* source, int dmg);

	bool isSitting();
	void setSitting(bool v);
	bool isAngry();
	void setAngry(bool v);
	bool isTame();
	void setTame(bool v);
	std::string getOwnerName();
	void setOwnerName(const std::string& name);
	Player* getOwner();

	void addAdditonalSaveData(CompoundTag* tag);
	void readAdditionalSaveData(CompoundTag* tag);

protected:
	void updateAi();
	bool removeWhenFarAway();
	Entity* findAttackTarget();
	void checkHurtTarget(Entity* target, float d);
	float getWalkingSpeedModifier();
	int getDeathLoot() { return 0; }
	const char* getAmbientSound() { return NULL; }

private:
	bool getFlag(int bit);
	void setFlag(int bit, bool v);
	bool teleportToOwner(Player* owner);
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_ANIMAL__Wolf_H__*/
