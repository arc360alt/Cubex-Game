#include "Squid.h"
#include "../item/ItemEntity.h"
#include "../../item/Item.h"
#include "../../item/ItemInstance.h"
#include "../../level/Level.h"
#include "../../level/material/Material.h"
#include "../../../util/Mth.h"
#include <cmath>

Squid::Squid(Level* level)
:	super(level),
	tentacleAngle(0), oldTentacleAngle(0),
	tentacleSpeed(0), tentacleTime(0),
	swimX(0), swimY(0), swimZ(0), swimTicks(0)
{
	entityRendererId = ER_SQUID_RENDERER;
	textureName = "mob/squid.png";
	setSize(0.95f, 0.95f);
	tentacleSpeed = 1.0f / (random.nextFloat() + 1) * 0.2f;
}

int Squid::getEntityTypeId() const { return MobTypes::Squid; }
int Squid::getMaxHealth() { return 10; }

void Squid::dropDeathLoot()
{
	const int count = 1 + random.nextInt(3);
	spawnAtLocation(new ItemInstance(Item::dye_powder->id, count, 0), 0);   // ink sacs
}

void Squid::updateAi()
{
	// a new direction now and then
	if (--swimTicks <= 0 || (swimX == 0 && swimY == 0 && swimZ == 0)) {
		swimTicks = 40 + random.nextInt(60);
		const float a = random.nextFloat() * Mth::PI * 2;
		swimX = Mth::cos(a) * 0.12f;
		swimZ = Mth::sin(a) * 0.12f;
		swimY = -0.06f + random.nextFloat() * 0.12f;
	}
	// keep well under the surface: head for the depths when there's air
	// (or the surface) just above
	if (swimY > -0.02f) {
		const int xt = Mth::floor(x), zt = Mth::floor(z);
		const int above = Mth::floor(bb.y1 + 0.6f);
		if (level->getMaterial(xt, above, zt) != Material::water)
			swimY = -0.03f - random.nextFloat() * 0.05f;
	}
}

void Squid::aiStep()
{
	super::aiStep();
	// tentacles: a pulse, faster as it swims
	oldTentacleAngle = tentacleAngle;
	tentacleTime += tentacleSpeed;
	if (tentacleTime > Mth::PI * 2) {
		tentacleTime -= Mth::PI * 2;
		if (random.nextInt(10) == 0) tentacleSpeed = 1.0f / (random.nextFloat() + 1) * 0.2f;
	}
	if (isInWater()) {
		if (tentacleTime < Mth::PI) {
			const float f = tentacleTime / Mth::PI;
			tentacleAngle = Mth::sin(f * f * Mth::PI) * Mth::PI * 0.25f;
		} else {
			tentacleAngle = 0;
		}
		if (!level->isClientSide) {
			// face the way it's swimming, turning the short way round
			const float h = xd * xd + zd * zd;
			if (h > 0.0001f) {
				const float target = Mth::atan2(zd, xd) * Mth::RADDEG - 90;
				float d = target - yRot;
				while (d < -180) d += 360;
				while (d >= 180) d -= 360;
				yRot += d * 0.15f;
			}
		}
	} else {
		tentacleAngle = fabsf(Mth::sin(tentacleTime)) * Mth::PI * 0.25f;
	}
}

void Squid::travel(float xa, float ya)
{
	if (isInWater()) {
		if (!level->isClientSide) {
			// push along, a bit at the start of each tentacle pulse
			const float push = tentacleTime < Mth::PI ? 0.25f : 0.05f;
			xd += (swimX - xd) * push;
			yd += (swimY - yd) * push;
			zd += (swimZ - zd) * push;
			// never bob out of the water
			if (yd > 0 && level->getMaterial(Mth::floor(x), Mth::floor(bb.y1 + 0.1f), Mth::floor(z)) != Material::water)
				yd = 0;
		}
		move(xd, yd, zd);
		xd *= 0.95f; yd *= 0.95f; zd *= 0.95f;
	} else {
		yd -= 0.08f;
		move(xd, yd, zd);
		yd *= 0.98f;
		xd *= 0.5f; zd *= 0.5f;
	}
}
