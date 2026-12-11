#include "Enderman.h"
#include "../player/Player.h"
#include "../../item/Item.h"
#include "../../level/Level.h"
#include "../../level/tile/Tile.h"
#include "../../level/material/Material.h"
#include "../../phys/Vec3.h"
#include "../../../nbt/CompoundTag.h"
#include "../../../util/Mth.h"

Enderman::Enderman(Level* level)
:	super(level),
	stareTime(0),
	teleportTime(0)
{
	entityRendererId = ER_ENDERMAN_RENDERER;
	textureName = "mob/enderman.png";
	setSize(0.6f, 2.9f);
	runSpeed = 0.7f;
	attackDamage = 7;
	footSize = 1.0f;
	entityData.define(DATA_CARRY_ID, (SynchedEntityData::TypeShort)0);
	entityData.define(DATA_CARRY_DATA, (SynchedEntityData::TypeChar)0);
	entityData.define(DATA_FLAGS, (SynchedEntityData::TypeChar)0);
}

int Enderman::getMaxHealth() { return 40; }
int Enderman::getEntityTypeId() const { return MobTypes::Enderman; }
int Enderman::getDeathLoot() { return Item::enderPearl->id; }

int Enderman::getCarryTile() { return entityData.getShort(DATA_CARRY_ID); }
int Enderman::getCarryData() { return entityData.getByte(DATA_CARRY_DATA); }
void Enderman::setCarry(int tile, int data) {
	entityData.set(DATA_CARRY_ID, (SynchedEntityData::TypeShort)tile);
	entityData.set(DATA_CARRY_DATA, (SynchedEntityData::TypeChar)data);
}
bool Enderman::isAngry() { return entityData.getFlag<SynchedEntityData::TypeChar>(DATA_FLAGS, 0); }
void Enderman::setAngry(bool angry) {
	if (angry) entityData.setFlag<SynchedEntityData::TypeChar>(DATA_FLAGS, 0);
	else entityData.clearFlag<SynchedEntityData::TypeChar>(DATA_FLAGS, 0);
}

bool Enderman::canCarry(int t)
{
	return t > 0 && (t == Tile::grass->id || t == Tile::dirt->id || t == Tile::sand->id || t == Tile::gravel->id
		|| t == Tile::flower->id || t == Tile::rose->id || t == Tile::mushroom1->id || t == Tile::mushroom2->id
		|| t == Tile::tnt->id || t == Tile::cactus->id || t == Tile::clay->id
		|| t == Tile::melon->id);
}

void Enderman::addAdditonalSaveData(CompoundTag* tag)
{
	super::addAdditonalSaveData(tag);
	tag->putShort("carried", (short)getCarryTile());
	tag->putShort("carriedData", (short)getCarryData());
}

void Enderman::readAdditionalSaveData(CompoundTag* tag)
{
	super::readAdditionalSaveData(tag);
	setCarry(tag->getShort("carried"), tag->getShort("carriedData"));
}

// Is the player looking it in the face?
bool Enderman::lookedAtBy(Player* player)
{
	Vec3 look = player->getViewVector(1);
	float dx = x - player->x, dy = (bb.y0 + 2.6f) - player->y, dz = z - player->z;
	const float d = Mth::sqrt(dx * dx + dy * dy + dz * dz);
	if (d < 0.01f) return false;
	const float lookLen = Mth::sqrt(look.x * look.x + look.y * look.y + look.z * look.z);
	if (lookLen < 0.01f) return false;
	const float dot = (look.x * dx + look.y * dy + look.z * dz) / (d * lookLen);
	return dot > 1 - 0.025f / d && player->canSee(this);
}

Entity* Enderman::findAttackTarget()
{
	Player* player = level->getNearestPlayer(this, 64);
	if (player && lookedAtBy(player)) {
		if (++stareTime > 5) {
			stareTime = 0;
			setAngry(true);
			return player;
		}
	} else {
		stareTime = 0;
	}
	return NULL;
}

bool Enderman::hurt(Entity* source, int dmg)
{
	// arrows (and the like) never hit: it's gone first
	if (source && source->getEntityTypeId() == EntityTypes::IdArrow) {
		if (!level->isClientSide)
			for (int i = 0; i < 64; ++i)
				if (teleport()) break;
		return false;
	}
	if (!super::hurt(source, dmg)) return false;
	if (!level->isClientSide && source) setAngry(true);
	return true;
}

void Enderman::aiStep()
{
	if (!level->isClientSide) {
		const int xt = Mth::floor(x), yt = Mth::floor(y), zt = Mth::floor(z);

		// water and rain hurt it: it gets away
		if (isInWater() || level->isRainingAt(xt, yt + 2, zt)) {
			hurt(NULL, 1);
			attackTargetId = 0;
			setAngry(false);
			teleport();
		}

		// moving blocks about
		if (getCarryTile() == 0) {
			if (random.nextInt(20) == 0) {
				const int bx = xt - 2 + random.nextInt(5);
				const int by = yt + random.nextInt(4);
				const int bz = zt - 2 + random.nextInt(5);
				const int t = level->getTile(bx, by, bz);
				if (canCarry(t)) {
					setCarry(t, level->getData(bx, by, bz));
					level->setTile(bx, by, bz, 0);
				}
			}
		} else if (random.nextInt(2000) == 0) {
			const int bx = xt - 1 + random.nextInt(3);
			const int by = yt + random.nextInt(3) - 1;
			const int bz = zt - 1 + random.nextInt(3);
			const int below = level->getTile(bx, by - 1, bz);
			if (level->getTile(bx, by, bz) == 0 && below > 0 && Tile::tiles[below]->isCubeShaped()
				&& Tile::tiles[getCarryTile()]->mayPlace(level, bx, by, bz)) {
				level->setTileAndData(bx, by, bz, getCarryTile(), getCarryData());
				setCarry(0, 0);
			}
		}

		// out of the sun
		const float br = getBrightness(1);
		if (level->isDay() && br > 0.5f && level->canSeeSky(xt, yt, zt)
			&& random.nextFloat() * 30 < (br - 0.4f) * 2) {
			attackTargetId = 0;
			setAngry(false);
			teleport();
		}

		// after its target
		Entity* target = attackTargetId ? level->getEntity(attackTargetId) : NULL;
		if (target && target->isPlayer()) {
			if (lookedAtBy((Player*)target)) {
				if (distanceToSqr(target) < 16) teleport();
				teleportTime = 0;
			} else if (distanceToSqr(target) > 256 && teleportTime++ >= 30 && teleportTowards(target)) {
				teleportTime = 0;
			}
		} else if (!target && isAngry()) {
			setAngry(false);
		}
	}
	super::aiStep();
}

bool Enderman::teleport()
{
	return teleportTo(x + (random.nextFloat() - 0.5f) * 64, y + (random.nextInt(64) - 32), z + (random.nextFloat() - 0.5f) * 64);
}

bool Enderman::teleportTowards(Entity* e)
{
	float dx = x - e->x, dy = bb.y0 + bbHeight / 2 - e->y, dz = z - e->z;
	const float d = Mth::sqrt(dx * dx + dy * dy + dz * dz);
	if (d < 0.01f) return false;
	dx /= d; dy /= d; dz /= d;
	return teleportTo(x + (random.nextFloat() - 0.5f) * 8 - dx * 16, y + (random.nextInt(16) - 8) - dy * 16,
		z + (random.nextFloat() - 0.5f) * 8 - dz * 16);
}

bool Enderman::teleportTo(float tx, float ty, float tz)
{
	const float ox = x, oy = y, oz = z;
	int xt = Mth::floor(tx), yt = Mth::floor(ty), zt = Mth::floor(tz);
	if (yt < 1 || yt >= Level::DEPTH || !level->hasChunkAt(xt, yt, zt)) return false;
	// down to the ground
	bool ground = false;
	while (!ground && yt > 0) {
		const int t = level->getTile(xt, yt - 1, zt);
		if (t > 0 && Tile::tiles[t]->material->blocksMotion()) ground = true;
		else --yt;
	}
	if (!ground) return false;
	setPos(tx, (float)yt, tz);
	if (level->getCubes(this, bb).empty() && !level->containsAnyLiquid(bb)) {
		moveTo(tx, (float)yt, tz, yRot, xRot);
		xd = yd = zd = 0;
		level->playSound(ox, oy, oz, "random.pop", 0.6f, 0.4f);
		level->playSound(this, "random.pop", 0.6f, 0.4f);
		return true;
	}
	setPos(ox, oy, oz);
	return false;
}
