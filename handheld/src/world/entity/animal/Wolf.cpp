#include "Wolf.h"
#include "../player/Player.h"
#include "../player/Inventory.h"
#include "../monster/Monster.h"
#include "../../item/Item.h"
#include "../../item/ItemInstance.h"
#include "../../item/FoodItem.h"
#include "../../level/Level.h"
#include "../../level/tile/Tile.h"
#include "../../level/material/Material.h"
#include "../../../nbt/CompoundTag.h"
#include "../../../util/Mth.h"

Wolf::Wolf(Level* level)
:	super(level)
{
	entityRendererId = ER_WOLF_RENDERER;
	textureName = "mob/wolf.png";
	setSize(0.6f, 0.8f);
	runSpeed = 1.1f;
	entityData.define(DATA_FLAGS, (SynchedEntityData::TypeChar)0);
	entityData.define(DATA_OWNER, std::string(""));
}

int Wolf::getEntityTypeId() const { return MobTypes::Wolf; }
int Wolf::getMaxHealth() { return isTame() ? 20 : 8; }

std::string Wolf::getTexture()
{
	if (isTame()) return "mob/wolf_tame.png";
	if (isAngry()) return "mob/wolf_angry.png";
	return "mob/wolf.png";
}

bool Wolf::getFlag(int bit) { return (entityData.getByte(DATA_FLAGS) & bit) != 0; }
void Wolf::setFlag(int bit, bool v)
{
	int f = entityData.getByte(DATA_FLAGS);
	f = v ? (f | bit) : (f & ~bit);
	entityData.set(DATA_FLAGS, (SynchedEntityData::TypeChar)f);
}
bool Wolf::isSitting() { return getFlag(1); }
void Wolf::setSitting(bool v) { setFlag(1, v); }
bool Wolf::isAngry() { return getFlag(2); }
void Wolf::setAngry(bool v) { setFlag(2, v); }
bool Wolf::isTame() { return getFlag(4); }
void Wolf::setTame(bool v) { setFlag(4, v); }
std::string Wolf::getOwnerName() { return entityData.getString(DATA_OWNER); }
void Wolf::setOwnerName(const std::string& name) { entityData.set(DATA_OWNER, name); }

Player* Wolf::getOwner()
{
	const std::string owner = getOwnerName();
	if (owner.empty()) return NULL;
	for (unsigned int i = 0; i < level->players.size(); ++i)
		if (level->players[i]->name == owner) return level->players[i];
	return NULL;
}

bool Wolf::removeWhenFarAway() { return !isTame(); }

float Wolf::getWalkingSpeedModifier()
{
	return (isAngry() || attackTargetId) ? 1.4f : 1.0f;
}

void Wolf::addAdditonalSaveData(CompoundTag* tag)
{
	super::addAdditonalSaveData(tag);
	tag->putString("Owner", getOwnerName());
	tag->putByte("Sitting", isSitting() ? 1 : 0);
	tag->putByte("Angry", isAngry() ? 1 : 0);
}

void Wolf::readAdditionalSaveData(CompoundTag* tag)
{
	super::readAdditionalSaveData(tag);
	const std::string owner = tag->getString("Owner");
	setOwnerName(owner);
	setTame(!owner.empty());
	setSitting(tag->getByte("Sitting") != 0);
	setAngry(tag->getByte("Angry") != 0);
}

bool Wolf::interact(Player* player)
{
	ItemInstance* item = player->inventory->getSelected();
	if (!isTame()) {
		if (item && item->id == Item::bone->id && !isAngry()) {
			if (!player->abilities.instabuild && --item->count <= 0)
				player->inventory->clearSlot(player->inventory->selected);
			if (!level->isClientSide && random.nextInt(3) == 0) {
				setTame(true);
				setOwnerName(player->name);
				setSitting(true);
				path.destroy();
				attackTargetId = 0;
				health = 20;
			}
			return true;
		}
	} else {
		FoodItem* food = (item && item->id > 0 && Item::items[item->id]) ? dynamic_cast<FoodItem*>(Item::items[item->id]) : NULL;
		if (food && food->isMeat() && health < 20) {
			if (!player->abilities.instabuild && --item->count <= 0)
				player->inventory->clearSlot(player->inventory->selected);
			heal(food->getNutrition());
			return true;
		}
		if (player->name == getOwnerName()) {
			if (!level->isClientSide) {
				setSitting(!isSitting());
				jumping = false;
				path.destroy();
				attackTargetId = 0;
			}
			return true;
		}
	}
	return super::interact(player);
}

bool Wolf::hurt(Entity* source, int dmg)
{
	setSitting(false);
	if (!super::hurt(source, dmg)) return false;
	fleeTime = 0;   // (wolves don't run)
	if (level->isClientSide || !source || source == this) return true;
	if (isTame()) {
		// not the owner, though
		if (source->isPlayer() && ((Player*)source)->name == getOwnerName()) return true;
		if (source->isMob()) attackTargetId = source->entityId;
		return true;
	}
	if (source->isPlayer() || source->isMob()) {
		setAngry(true);
		attackTargetId = source->entityId;
		// the pack joins in
		EntityList nearby = level->getEntities(this, bb.grow(16, 4, 16));
		for (unsigned int i = 0; i < nearby.size(); ++i) {
			Entity* e = nearby[i];
			if (e->getEntityTypeId() != MobTypes::Wolf) continue;
			Wolf* w = (Wolf*)e;
			if (w->isTame() || w->attackTargetId) continue;
			w->setAngry(true);
			w->attackTargetId = source->entityId;
		}
	}
	return true;
}

Entity* Wolf::findAttackTarget()
{
	if (isAngry()) return level->getNearestPlayer(this, 16);
	if (!isTame()) return NULL;
	Player* owner = getOwner();
	if (!owner) return NULL;
	// what the owner's just hit, or what's after them
	if (owner->lastAttackedId && owner->lastAttackedTime > 0) {
		Entity* e = level->getEntity(owner->lastAttackedId);
		if (e && e->isAlive() && e->isMob() && e != this && !e->isPlayer() && distanceToSqr(e) < 16 * 16) {
			if (!(e->getEntityTypeId() == MobTypes::Wolf && ((Wolf*)e)->getOwnerName() == getOwnerName()))
				return e;
		}
	}
	EntityList nearby = level->getEntities(this, owner->bb.grow(10, 4, 10));
	for (unsigned int i = 0; i < nearby.size(); ++i) {
		Entity* e = nearby[i];
		if (!e->isAlive() || !e->isMob() || ((Mob*)e)->getCreatureBaseType() != MobTypes::BaseEnemy) continue;
		Entity* t = ((PathfinderMob*)e)->getAttackTarget();
		if (t == owner) return e;
	}
	return NULL;
}

void Wolf::checkHurtTarget(Entity* target, float d)
{
	if (d > 2 && d < 6 && onGround && random.nextInt(10) == 0) {
		// a leap at it
		const float xdd = target->x - x, zdd = target->z - z;
		const float dd = Mth::sqrt(xdd * xdd + zdd * zdd);
		if (dd > 0.01f) {
			xd = (xdd / dd * 0.5f) * 0.8f + xd * 0.2f;
			zd = (zdd / dd * 0.5f) * 0.8f + zd * 0.2f;
			yd = 0.4f;
		}
	} else if (attackTime <= 0 && d < 1.5f && target->bb.y1 > bb.y0 && target->bb.y0 < bb.y1) {
		attackTime = 20;
		target->hurt(this, isTame() ? 4 : 2);
	}
}

bool Wolf::teleportToOwner(Player* owner)
{
	const int ox = Mth::floor(owner->x) - 2, oz = Mth::floor(owner->z) - 2, oy = Mth::floor(owner->bb.y0);
	for (int dx = 0; dx <= 4; ++dx)
	for (int dz = 0; dz <= 4; ++dz) {
		if (dx >= 1 && dz >= 1 && dx <= 3 && dz <= 3) continue;   // (not right under them)
		const int t = level->getTile(ox + dx, oy - 1, oz + dz);
		if (t > 0 && Tile::tiles[t]->isCubeShaped() && !level->isSolidBlockingTile(ox + dx, oy, oz + dz)
			&& !level->isSolidBlockingTile(ox + dx, oy + 1, oz + dz)) {
			moveTo(ox + dx + 0.5f, (float)oy, oz + dz + 0.5f, yRot, xRot);
			path.destroy();
			return true;
		}
	}
	return false;
}

void Wolf::updateAi()
{
	if (isSitting()) {
		path.destroy();
		attackTargetId = 0;
		xxa = yya = 0;
		jumping = false;
		return;
	}
	if (isTame() && attackTargetId == 0) {
		Player* owner = getOwner();
		if (owner) {
			const float d2 = distanceToSqr(owner);
			if (d2 > 12 * 12) teleportToOwner(owner);
			else if (d2 > 4 * 4 && (path.isEmpty() || random.nextInt(10) == 0))
				level->findPath(&path, this, owner, 16, false, false);
		}
	}
	if (isAngry() && attackTargetId == 0 && random.nextInt(200) == 0) setAngry(false);
	super::updateAi();
}
