#ifndef NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__ThrownEnderpearl_H__
#define NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__ThrownEnderpearl_H__

// A thrown ender pearl: wherever it lands, whoever threw it is teleported
// there (and takes a little damage from the trip).

#include "Throwable.h"
#include "../Mob.h"
#include "../player/Player.h"
#include "../EntityTypes.h"
#include "../../level/Level.h"
#include "../../phys/HitResult.h"

class ThrownEnderpearl: public Throwable
{
	typedef Throwable super;
public:
	ThrownEnderpearl(Level* level)
	:	super(level)
	{
		entityRendererId = ER_ENDERPEARL_RENDERER;
	}

	ThrownEnderpearl(Level* level, Mob* mob)
	:	super(level, mob)
	{
		entityRendererId = ER_ENDERPEARL_RENDERER;
	}

	int getEntityTypeId() const { return EntityTypes::IdThrownEnderpearl; }

protected:
	void onHit(const HitResult& res) {
		if (res.type == ENTITY && res.entity)
			res.entity->hurt(this, 0);

		for (int i = 0; i < 32; i++)
			level->addParticle(PARTICLETYPE(largesmoke), x, y + sharedRandom.nextFloat() * 2, z,
				(float)sharedRandom.nextGaussian() * 0.1f, 0, (float)sharedRandom.nextGaussian() * 0.1f);

		if (!level->isClientSide) {
			Entity* owner = level->getEntity(ownerId);
			if (owner && owner->isAlive()) {
				if (owner->isPlayer()) {
					((Player*)owner)->teleportTo(x, y, z);   // (tells a remote player's client)
				} else {
					owner->moveTo(x, y, z, owner->yRot, owner->xRot);
					owner->xd = owner->yd = owner->zd = 0;
					owner->fallDistance = 0;
				}
				owner->hurt(NULL, 5);
			}
			remove();
		}
	}
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__ThrownEnderpearl_H__*/
