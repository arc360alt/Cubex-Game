#ifndef NET_MINECRAFT_WORLD_ENTITY_ANIMAL__Squid_H__
#define NET_MINECRAFT_WORLD_ENTITY_ANIMAL__Squid_H__

// Squid: drift about in the water now this way, now that, tentacles
// pulsing; on land they just flop. They drop ink sacs.

#include "WaterAnimal.h"

class Squid : public WaterAnimal
{
	typedef WaterAnimal super;
public:
	Squid(Level* level);
	int getEntityTypeId() const;
	int getMaxHealth();
	void travel(float xa, float ya);
	void aiStep();

	// the tentacles' animation (client side)
	float tentacleAngle, oldTentacleAngle;
	float tentacleSpeed, tentacleTime;

protected:
	void updateAi();
	void dropDeathLoot();
	const char* getAmbientSound() { return NULL; }
	float getSoundVolume() { return 0.4f; }

private:
	float swimX, swimY, swimZ;
	int swimTicks;
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_ANIMAL__Squid_H__*/
