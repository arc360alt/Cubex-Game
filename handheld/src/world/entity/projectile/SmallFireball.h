#ifndef NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__SmallFireball_H__
#define NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__SmallFireball_H__

// The fireball a blaze shoots: flies in a straight line (no gravity), hurts
// and sets fire to whatever it hits, and burns out after a few seconds.

#include "Throwable.h"
#include "../Mob.h"
#include "../EntityTypes.h"
#include "../../level/Level.h"
#include "../../phys/HitResult.h"

class SmallFireball: public Throwable
{
	typedef Throwable super;
public:
	static const int DAMAGE = 5;
	static const int MAX_AGE = 20 * 5;

	SmallFireball(Level* level)
	:	super(level),
		age(0)
	{
		init();
	}

	// fired by `mob` towards (xd, yd, zd)
	SmallFireball(Level* level, Mob* mob, float xd, float yd, float zd)
	:	super(level, mob),
		age(0)
	{
		init();
		shoot(xd, yd, zd, 0.9f, 4);
	}

	int getEntityTypeId() const { return EntityTypes::IdSmallFireball; }

	void tick() {
		super::tick();
		if (removed) return;
		level->addParticle(PARTICLETYPE(smoke), x, y + 0.2f, z, 0, 0, 0);
		if (!level->isClientSide && ++age > MAX_AGE) remove();
	}

	float getBrightness(float a) { return 1.0f; }

protected:
	float getGravity() { return 0; }

	void onHit(const HitResult& res) {
		if (!level->isClientSide) {
			if (res.type == ENTITY && res.entity) {
				Entity* owner = level->getEntity(ownerId);
				if (res.entity->hurt(owner ? owner : (Entity*)this, DAMAGE))
					res.entity->onFire = 20 * 5;
			}
			remove();
		}
		for (int i = 0; i < 4; i++)
			level->addParticle(PARTICLETYPE(flame), x, y, z, 0, 0, 0);
	}

private:
	void init() {
		entityRendererId = ER_SMALLFIREBALL_RENDERER;
		setSize(5 / 16.0f, 5 / 16.0f);
		fireImmune = true;
	}

	int age;
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__SmallFireball_H__*/
