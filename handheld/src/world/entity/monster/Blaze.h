#ifndef NET_MINECRAFT_WORLD_ENTITY_MONSTER__Blaze_H__
#define NET_MINECRAFT_WORLD_ENTITY_MONSTER__Blaze_H__

// Blaze: a floating fire spirit from nether fortresses. Hovers towards its
// target, shoots bursts of three fireballs from range, burns things up close,
// can't be hurt by fire or lava, and drops blaze rods.

#include "Monster.h"
#include "../EntityTypes.h"
#include "../projectile/SmallFireball.h"
#include "../player/Player.h"
#include "../../Difficulty.h"
#include "../../item/Item.h"
#include "../../level/Level.h"
#include "../../../util/Mth.h"
#include <cmath>

class Blaze: public Monster
{
	typedef Monster super;
public:
	Blaze(Level* level)
	:	super(level),
		allowedHeightOffset(0.5f),
		nextHeightOffsetChangeTick(0),
		attackCounter(0)
	{
		entityRendererId = ER_BLAZE_RENDERER;
		textureName = "mob/blaze.png";
		fireImmune = true;
		attackDamage = 6;
		setSize(0.6f, 1.8f);
	}

	int getEntityTypeId() const { return MobTypes::Blaze; }
	int getMaxHealth() { return 20; }

	// blazes glow
	float getBrightness(float a) { return 1.0f; }

	// spawned by fortress spawners, so they don't need darkness
	bool canSpawn() {
		return level->difficulty > Difficulty::PEACEFUL && level->isUnobstructed(bb) && level->getCubes(this, bb).empty();
	}

	void aiStep() {
		if (!level->isClientSide) {
			if (isInWater()) hurt(NULL, 1);

			// drift up and down a little around the target's height
			if (--nextHeightOffsetChangeTick <= 0) {
				nextHeightOffsetChangeTick = 100;
				allowedHeightOffset = 0.5f + (float)random.nextGaussian() * 3.0f;
			}
			Entity* target = attackTargetId ? level->getEntity(attackTargetId) : NULL;
			if (target && target->y + target->getHeadHeight() > y + getHeadHeight() + allowedHeightOffset)
				yd += (0.3f - yd) * 0.3f;
		}

		if (random.nextInt(4) == 0)
			level->addParticle(PARTICLETYPE(largesmoke), x + (random.nextFloat() - 0.5f) * bbWidth, y + random.nextFloat() * bbHeight, z + (random.nextFloat() - 0.5f) * bbWidth, 0, 0, 0);

		// float down slowly instead of falling
		if (!onGround && yd < 0) yd *= 0.6f;

		super::aiStep();
	}

	void causeFallDamage(float distance) {}
	void lavaHurt() {}

protected:
	Entity* findAttackTarget() {
		Player* player = level->getNearestPlayer(this, 32);
		if (player != NULL && canSee(player)) return player;
		return NULL;
	}

	void checkHurtTarget(Entity* target, float d) {
		if (attackTime <= 0 && d < 2.0f && target->bb.y1 > bb.y0 && target->bb.y0 < bb.y1) {
			// up close: burn
			attackTime = 20;
			doHurtTarget(target);
			target->onFire = 20 * 3;
		} else if (d < 30) {
			float xd = target->x - x;
			float yd = target->bb.y0 + target->bbHeight / 2 - (y + bbHeight / 2);
			float zd = target->z - z;

			if (attackTime == 0) {
				// wind up, then three quick fireballs, then rest
				++attackCounter;
				if (attackCounter == 1) attackTime = 60;
				else if (attackCounter <= 4) attackTime = 6;
				else { attackTime = 100; attackCounter = 0; }

				if (attackCounter > 1) {
					float spread = Mth::sqrt(d) * 0.5f;
					SmallFireball* ball = new SmallFireball(level, this,
						xd + (float)random.nextGaussian() * spread, yd, zd + (float)random.nextGaussian() * spread);
					ball->moveTo(x, y + bbHeight / 2 + 0.5f, z, ball->yRot, ball->xRot);
					level->addEntity(ball);
					level->playSound(this, "random.bow", 0.6f, 0.5f);
				}
			}
			yRot = (float)(std::atan2(zd, xd) * Mth::RADDEG) - 90;
			holdGround = true;
		}
	}

	const char* getAmbientSound() { return NULL; }
	std::string getHurtSound() { return "random.hurt"; }
	std::string getDeathSound() { return "random.explode"; }

	int getDeathLoot() { return Item::blazeRod->id; }
	void dropDeathLoot() {
		// always at least one rod, so the eye of ender stays reachable
		int count = 1 + (random.nextInt(3) == 0 ? 1 : 0);
		for (int i = 0; i < count; ++i)
			spawnAtLocation(Item::blazeRod->id, 1);
	}

private:
	float allowedHeightOffset;
	int nextHeightOffsetChangeTick;
	int attackCounter;
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_MONSTER__Blaze_H__*/
