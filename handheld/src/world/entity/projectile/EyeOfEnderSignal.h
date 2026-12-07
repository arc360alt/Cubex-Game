#ifndef NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__EyeOfEnderSignal_H__
#define NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__EyeOfEnderSignal_H__

// A thrown eye of ender: floats up and about 12 blocks towards the nearest
// stronghold, hangs there for a moment, then drops back down as an item
// (or, one time in five, shatters).

#include "../Entity.h"
#include "../EntityTypes.h"
#include "../item/ItemEntity.h"
#include "../../item/Item.h"
#include "../../item/ItemInstance.h"
#include "../../level/Level.h"
#include "../../../util/Mth.h"
#include <cmath>

class EyeOfEnderSignal: public Entity
{
	typedef Entity super;
public:
	EyeOfEnderSignal(Level* level)
	:	super(level),
		tx(0), ty(0), tz(0),
		life(0),
		surviveAfterDeath(true)
	{
		init();
	}

	EyeOfEnderSignal(Level* level, float x, float y, float z)
	:	super(level),
		tx(0), ty(0), tz(0),
		life(0),
		surviveAfterDeath(true)
	{
		init();
		moveTo(x, y, z, 0, 0);
		heightOffset = 0;
	}

	int getEntityTypeId() const { return EntityTypes::IdEyeOfEnderSignal; }

	// head towards (x, y, z), at most 12 blocks along
	void signalTo(float x2, int y2, float z2) {
		float dx = x2 - x, dz = z2 - z;
		float dist = Mth::sqrt(dx * dx + dz * dz);
		if (dist > 12) {
			tx = x + dx / dist * 12;
			tz = z + dz / dist * 12;
			ty = y + 8;
		} else {
			tx = x2;
			ty = (float)y2;
			tz = z2;
		}
		life = 0;
		surviveAfterDeath = sharedRandom.nextInt(5) > 0;
	}

	// Multiplayer: the target goes to clients packed into the add-entity
	// packet's data, relative to where the eye starts (x and z to 1/8 of a
	// block, y to the block), so they can fly it the same way.
	int getAuxData() {
		int dx = clampByte(Mth::floor((tx - x) * 8 + 0.5f));
		int dz = clampByte(Mth::floor((tz - z) * 8 + 0.5f));
		int dy = clampByte(Mth::floor(ty - y + 0.5f));
		return (1 << 24) | ((dy + 128) << 16) | ((dz + 128) << 8) | (dx + 128);
	}
	void setTargetFromAuxData(int data) {
		if (!(data & (1 << 24))) return;
		tx = x + ((data & 0xff) - 128) / 8.0f;
		tz = z + (((data >> 8) & 0xff) - 128) / 8.0f;
		ty = y + (((data >> 16) & 0xff) - 128);
		life = 0;
	}

	void tick() {
		xOld = x; yOld = y; zOld = z;
		super::tick();

		x += xd; y += yd; z += zd;

		float hs = Mth::sqrt(xd * xd + zd * zd);
		yRot = (float)(std::atan2(xd, zd) * Mth::RADDEG);

		{   // (on clients too: they know the target, see setTargetFromAuxData)
			float dx = tx - x, dz = tz - z;
			float hd = Mth::sqrt(dx * dx + dz * dz);
			float angle = (float)std::atan2(dz, dx);
			float speed = hs + (hd - hs) * 0.0025f;
			if (hd < 1) {
				speed *= 0.8f;
				yd *= 0.8f;
			}
			xd = Mth::cos(angle) * speed;
			zd = Mth::sin(angle) * speed;
			if (y < ty) yd = yd + (1 - yd) * 0.015f;
			else        yd = yd + (-1 - yd) * 0.015f;
		}

		for (int i = 0; i < 2; i++)
			level->addParticle(PARTICLETYPE(reddust), x - xd * 0.25f + sharedRandom.nextFloat() * 0.6f - 0.3f,
				y - yd * 0.25f - 0.5f, z - zd * 0.25f + sharedRandom.nextFloat() * 0.6f - 0.3f, 0, 0, 0);

		setPos(x, y, z);

		if (!level->isClientSide && ++life > 80) {
			remove();
			if (surviveAfterDeath)
				level->addEntity(new ItemEntity(level, x, y, z, ItemInstance(Item::eyeOfEnder)));
			else
				for (int i = 0; i < 8; i++)
					level->addParticle(PARTICLETYPE(iconcrack), x, y, z,
						sharedRandom.nextFloat() * 0.2f - 0.1f, 0.2f, sharedRandom.nextFloat() * 0.2f - 0.1f);
		}
	}

	float getBrightness(float a) { return 1.0f; }
	bool shouldRenderAtSqrDistance(float distance) { return distance < 64 * 64 * 4; }

protected:
	void readAdditionalSaveData(CompoundTag* tag) {}
	void addAdditonalSaveData(CompoundTag* tag) {}

private:
	void init() {
		entityRendererId = ER_EYEOFENDER_RENDERER;
		setSize(0.25f, 0.25f);
		noPhysics = true;
	}

	static int clampByte(int v) { return v < -127 ? -127 : v > 127 ? 127 : v; }

	float tx, ty, tz;
	int life;
	bool surviveAfterDeath;
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_PROJECTILE__EyeOfEnderSignal_H__*/
