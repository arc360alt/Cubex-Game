#include "ExperienceOrb.h"
#include "../player/Player.h"
#include "../../level/Level.h"
#include "../../level/tile/Tile.h"
#include "../../level/material/Material.h"
#include "../../../util/Mth.h"
#include "../../../nbt/CompoundTag.h"

ExperienceOrb::ExperienceOrb(Level* level)
:	super(level), value(1), age(0), tickCount(0), throwTime(0)
{
	entityRendererId = ER_XPORB_RENDERER;
	setSize(0.5f, 0.5f);
	heightOffset = bbHeight / 2.0f;
	makeStepSound = false;
}

ExperienceOrb::ExperienceOrb(Level* level, float x, float y, float z, int value)
:	super(level), value(value), age(0), tickCount(0), throwTime(10)
{
	entityRendererId = ER_XPORB_RENDERER;
	setSize(0.5f, 0.5f);
	heightOffset = bbHeight / 2.0f;
	makeStepSound = false;
	setPos(x, y, z);
	yRot = (float)(Mth::random() * 360);
	xd = (float)(Mth::random() * 0.2f - 0.1f) * 2;
	yd = (float)(Mth::random() * 0.2f) * 2;
	zd = (float)(Mth::random() * 0.2f - 0.1f) * 2;
	if (value >= 100) { xd *= 4; zd *= 4; }   // (a big drop scatters)
}

int ExperienceOrb::getEntityTypeId() const { return EntityTypes::IdExperienceOrb; }

int ExperienceOrb::splitValue(int v)
{
	static const int sizes[] = { 2477, 1237, 617, 307, 149, 73, 37, 17, 7, 3, 1 };
	for (int i = 0; i < 11; ++i) if (v >= sizes[i]) return sizes[i];
	return 1;
}

void ExperienceOrb::dropOreExperience(Level* level, int tileId, int x, int y, int z)
{
	if (!level || level->isClientSide) return;
	int lo = 0, hi = 0;
	tileId = Tile::oreBase(tileId);
	if (tileId == Tile::coalOre->id) { lo = 0; hi = 2; }
	else if (tileId == Tile::emeraldOre->id) { lo = 3; hi = 7; }
	else if (tileId == Tile::lapisOre->id) { lo = 2; hi = 5; }
	else if (tileId == Tile::quartzOre->id) { lo = 2; hi = 5; }
	else if (tileId == Tile::redStoneOre->id || tileId == Tile::redStoneOre_lit->id) { lo = 1; hi = 5; }
	else return;
	int amount = lo + sharedRandom.nextInt(hi - lo + 1);
	if (amount > 0) award(level, x + 0.5f, y + 0.5f, z + 0.5f, amount);
}

void ExperienceOrb::award(Level* level, float x, float y, float z, int amount)
{
	if (level->isClientSide) return;
	int orbs = 0;
	// (lots of it - the dragon's - comes as a shower of smaller orbs)
	const int biggest = amount >= 2000 ? amount / 40 + 1 : amount;
	while (amount > 0 && orbs < 100) {
		const int v = splitValue(amount < biggest ? amount : biggest);
		amount -= v;
		level->addEntity(new ExperienceOrb(level, x, y, z, v));
		++orbs;
	}
	if (amount > 0) level->addEntity(new ExperienceOrb(level, x, y, z, amount));
}

void ExperienceOrb::tick()
{
	super::tick();
	if (throwTime > 0) --throwTime;
	xo = x; yo = y; zo = z;
	yd -= 0.03f;
	if (level->getMaterial(Mth::floor(x), Mth::floor(y), Mth::floor(z)) == Material::lava) {
		yd = 0.2f;
		xd = (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f;
		zd = (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f;
	}

	// to the nearest player
	Player* p = level->getNearestPlayer(this, 8);
	if (p) {
		float dx = (p->x - x) / 8, dy = (p->y - p->heightOffset + 0.9f - y) / 8, dz = (p->z - z) / 8;
		const float d = Mth::sqrt(dx * dx + dy * dy + dz * dz);
		float pull = 1 - d;
		if (pull > 0 && d > 0.0001f) {
			pull *= pull;
			xd += dx / d * pull * 0.1f;
			yd += dy / d * pull * 0.1f;
			zd += dz / d * pull * 0.1f;
		}
	}

	move(xd, yd, zd);
	float friction = 0.98f;
	if (onGround) {
		friction = 0.6f * 0.98f;
		const int t = level->getTile(Mth::floor(x), Mth::floor(bb.y0) - 1, Mth::floor(z));
		if (t > 0) friction = Tile::tiles[t]->friction * 0.98f;
	}
	xd *= friction;
	yd *= 0.98f;
	zd *= friction;
	if (onGround) yd *= -0.9f;

	++tickCount;
	if (++age >= 6000) remove();
}

void ExperienceOrb::playerTouch(Player* player)
{
	if (level->isClientSide || removed) return;
	if (throwTime == 0 && player->isAlive()) {
		level->playSound(this, "random.pop", 0.15f, 0.5f * ((sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.7f + 1.8f));
		player->giveExperience(value);
		remove();
	}
}

void ExperienceOrb::addAdditonalSaveData(CompoundTag* tag)
{
	tag->putShort("Value", (short)value);
	tag->putShort("Age", (short)age);
}

void ExperienceOrb::readAdditionalSaveData(CompoundTag* tag)
{
	value = tag->getShort("Value");
	age = tag->getShort("Age");
}
