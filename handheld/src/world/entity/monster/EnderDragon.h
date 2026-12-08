#ifndef NET_MINECRAFT_WORLD_ENTITY_MONSTER__EnderDragon_H__
#define NET_MINECRAFT_WORLD_ENTITY_MONSTER__EnderDragon_H__

// The ender dragon, the End's boss.
//
// It circles the island, now and then swoops at a player, and every so often
// lands on the exit fountain in the middle for a while. The end crystals on
// top of the obsidian pillars protect it: while any of them is left it can't
// be hurt, and a crystal near it slowly heals it. Blow them all up, then hit
// it (best while it's perched on the fountain). When it dies the fountain
// opens into an end portal home, with the dragon egg on top.
//
// Like Java Edition the dragon's yRot is turned round from other mobs': it
// flies towards (sin(yRot), -cos(yRot)). The renderer keeps a short history
// of its heading and height (getLatencyPos) to bend the neck and tail.

#include "../../Difficulty.h"
#include "../Mob.h"
#include "../EntityTypes.h"
#include "../player/Player.h"
#include "../../level/Level.h"
#include "../../level/levelgen/EndLevelSource.h"
#include "../../level/tile/Tile.h"
#include "../../../nbt/CompoundTag.h"
#include "../../../util/Mth.h"
#include <cmath>
#include <algorithm>

class EnderDragon: public Mob
{
	typedef Mob super;
public:
	static const int MAX_HEALTH = 200;
	static const int HISTORY = 64;
	static const int ALL_CRYSTALS = (1 << EndLevelSource::PILLAR_COUNT) - 1;
	enum Phase { CIRCLE, CHARGE, LAND, PERCH, TAKEOFF };

	// Multiplayer: the server flies the dragon; clients follow its position
	// packets and learn the rest from these (sent whenever they change).
	static const int DATA_HEALTH = 16;   // short
	static const int DATA_STATE = 17;    // char: phase | (healingFrom + 1) << 3

	EnderDragon(Level* level)
	:	super(level),
		flapTime(0), oFlapTime(0),
		posPointer(-1),
		phase(CIRCLE), phaseTicks(0), nextLanding(600),
		circleAngle(0), circleDir(1),
		tx(0), ty(0), tz(0),
		crystals(ALL_CRYSTALS),
		healingFrom(-1)
	{
		entityRendererId = ER_ENDERDRAGON_RENDERER;
		textureName = "mob/enderdragon.png";
		setSize(16, 6);
		noPhysics = true;
		fireImmune = true;
		health = MAX_HEALTH;
		EndLevelSource::getPillars(level, pillars);
		pickCirclePoint();
		entityData.define(DATA_HEALTH, (SynchedEntityData::TypeShort)MAX_HEALTH);
		entityData.define(DATA_STATE, (SynchedEntityData::TypeChar)CIRCLE);
	}

	int getEntityTypeId() const { return MobTypes::EnderDragon; }
	int getMaxHealth() { return MAX_HEALTH; }
	bool removeWhenFarAway() { return false; }
	bool isPushable() { return false; }
	float getBrightness(float a) { return 1.0f; }
	float getSoundVolume() { return 5.0f; }
	float getVoicePitch() { return 0.8f; }

	// how many end crystals are still standing
	int crystalsLeft() const {
		int n = 0;
		for (int i = 0; i < EndLevelSource::PILLAR_COUNT; ++i) if (crystals & (1 << i)) ++n;
		return n;
	}
	bool isPerched() const { return phase == PERCH; }

	// Heading and height `step` ticks ago (interpolated by a); out[0] = yRot, out[1] = y.
	void getLatencyPos(int step, float a, float* out) const {
		if (posPointer < 0) { out[0] = yRot; out[1] = y; return; }
		if (health <= 0) a = 0;
		a = 1 - a;
		int p0 = (posPointer - step) & (HISTORY - 1);
		int p1 = (posPointer - step - 1) & (HISTORY - 1);
		float yr0 = positions[p0][0];
		out[0] = yr0 + wrap(positions[p1][0] - yr0) * a;
		float y0 = positions[p0][1];
		out[1] = y0 + (positions[p1][1] - y0) * a;
	}

	bool hurt(Entity* source, int dmg) {
		// no suffocating in the island, no falling into the void: only real attacks count,
		// and only once the crystals are gone
		if (source == NULL || source == this) return false;
		if (crystalsLeft() > 0) {
			if (!level->isClientSide && source->isPlayer())
				level->playSound(this, "random.hurt", 0.4f, 2.0f);
			return false;
		}
		return super::hurt(source, dmg);
	}
	void knockback(Entity* source, int dmg, float xd, float zd) {}
	void causeFallDamage(float distance) {}
	void outOfWorld() {}

	void die(Entity* source) {
		super::die(source);
		if (!level->isClientSide && !EndLevelSource::isFountainOpen(level))
			EndLevelSource::openFountain(level);
	}

	void aiStep() {
		oFlapTime = flapTime;
		float speedXZ = Mth::sqrt(xd * xd + zd * zd);
		float flap = 0.2f / (speedXZ * 10.0f + 1);
		flap *= std::pow(2.0f, yd);
		flapTime += (phase == PERCH) ? flap * 0.5f : flap;

		if (health <= 0) {
			// rise slowly in a burst of explosions
			setPos(x, y + 0.1f, z);
			for (int i = 0; i < 2; ++i)
				level->addParticle(PARTICLETYPE(explode), x + (random.nextFloat() - 0.5f) * 8, y + 2 + (random.nextFloat() - 0.5f) * 4, z + (random.nextFloat() - 0.5f) * 8, 0, 0, 0);
			recordPos();
			return;
		}

		if (level->isClientSide) {
			clientStep();
			return;
		}

		if (tickCount % 10 == 0) updateCrystals();
		think();
		hitPlayers();

		// fly
		if (phase == PERCH) {
			xd = zd = 0;
			yd = 0;
			setPos(tx, ty, tz);
			Player* p = level->getNearestPlayer(this, 40);
			if (p) turnTowards(p->x, p->z, 4);
		} else if (phase == LAND && Mth::sqrt((tx - x) * (tx - x) + (tz - z) * (tz - z)) < 12) {
			// final approach: glide straight down onto the fountain
			float dx = tx - x, dy = ty - y, dz = tz - z;
			float d = Mth::sqrt(dx * dx + dy * dy + dz * dz);
			float speed = std::min(0.5f, 0.05f + d * 0.08f);
			if (d > 0.001f) { xd = dx / d * speed; yd = dy / d * speed; zd = dz / d * speed; }
			turnTowards(tx, tz, 2);
			setPos(x + xd, y + yd, z + zd);
		} else {
			float dist = Mth::sqrt((tx - x) * (tx - x) + (tz - z) * (tz - z));
			float speed = phase == CHARGE ? 1.1f : phase == LAND ? std::min(0.8f, 0.15f + dist * 0.05f) : 0.8f;
			turnTowards(tx, tz, phase == CHARGE ? 6 : 3.5f);
			float wantYd = Mth::clamp((ty - y) * 0.1f, -0.6f, 0.6f);
			yd += (wantYd - yd) * 0.2f;
			xd = Mth::sin(yRot * Mth::DEGRAD) * speed;
			zd = -Mth::cos(yRot * Mth::DEGRAD) * speed;
			setPos(x + xd, y + yd, z + zd);
		}
		yBodyRot = yRot;

		healingSparks();
		recordPos();

		entityData.set(DATA_HEALTH, (SynchedEntityData::TypeShort)health);
		entityData.set(DATA_STATE, (SynchedEntityData::TypeChar)(phase | ((healingFrom + 1) << 3)));
	}

	void addAdditonalSaveData(CompoundTag* tag) {
		super::addAdditonalSaveData(tag);
		tag->putInt("Crystals", crystals);
	}
	void readAdditionalSaveData(CompoundTag* tag) {
		super::readAdditionalSaveData(tag);
		if (tag->contains("Crystals")) crystals = tag->getInt("Crystals") & ALL_CRYSTALS;
	}

	float flapTime, oFlapTime;

protected:
	const char* getAmbientSound() { return "mob.zombiepig.zpigangry"; }
	std::string getHurtSound() { return "random.hurt"; }
	std::string getDeathSound() { return "random.explode"; }
	int getAmbientSoundInterval() { return 160; }

private:
	static float wrap(float d) {
		while (d >= 180) d -= 360;
		while (d < -180) d += 360;
		return d;
	}

	void recordPos() {
		if (posPointer < 0)
			for (int i = 0; i < HISTORY; ++i) { positions[i][0] = yRot; positions[i][1] = y; }
		if (++posPointer == HISTORY) posPointer = 0;
		positions[posPointer][0] = yRot;
		positions[posPointer][1] = y;
	}

	// a multiplayer client's dragon: moved by the server, everything else from its entity data
	void clientStep() {
		health = entityData.getShort(DATA_HEALTH);
		int state = entityData.getByte(DATA_STATE);
		phase = (Phase)(state & 7);
		healingFrom = (state >> 3) - 1;
		if (healingFrom >= EndLevelSource::PILLAR_COUNT) healingFrom = -1;
		yBodyRot = yRot;
		// the crystals came in as plain blocks: give them their tile entities so they get drawn
		if (tickCount % 20 == 0)
			for (int i = 0; i < EndLevelSource::PILLAR_COUNT; ++i) {
				int cx, cy, cz;
				EndLevelSource::crystalPos(pillars[i], cx, cy, cz);
				if (Tile::endCrystal && level->hasChunkAt(cx, cy, cz) && level->getTile(cx, cy, cz) == Tile::endCrystal->id)
					level->getTileEntity(cx, cy, cz);
			}
		healingSparks();
		recordPos();
	}

	// healing from a crystal is drawn as a trail of sparks
	void healingSparks() {
		if (healingFrom < 0) return;
		int cx, cy, cz;
		EndLevelSource::crystalPos(pillars[healingFrom], cx, cy, cz);
		for (int i = 0; i < 3; ++i) {
			float t = random.nextFloat();
			level->addParticle(PARTICLETYPE(crit),
				cx + 0.5f + (x - cx - 0.5f) * t, cy + 0.5f + (y + 3 - cy - 0.5f) * t, cz + 0.5f + (z - cz - 0.5f) * t, 0, 0, 0);
		}
	}

	void turnTowards(float px, float pz, float maxTurn) {
		float want = std::atan2(px - x, -(pz - z)) * Mth::RADDEG;
		float d = wrap(want - yRot);
		if (d > maxTurn) d = maxTurn;
		if (d < -maxTurn) d = -maxTurn;
		yRot = wrap(yRot + d);
	}

	void setPhase(Phase p) { phase = p; phaseTicks = 0; }

	void pickCirclePoint() {
		circleAngle += circleDir * (0.35f + random.nextFloat() * 0.3f);
		float r = 45 + random.nextFloat() * 20;
		tx = EndLevelSource::centerX(level) + std::cos(circleAngle) * r;
		tz = EndLevelSource::centerZ(level) + std::sin(circleAngle) * r;
		ty = 78 + random.nextFloat() * 20;
	}

	void think() {
		++phaseTicks;
		const float cx = EndLevelSource::centerX(level) + 0.5f, cz = EndLevelSource::centerZ(level) + 0.5f;
		const float dx = tx - x, dy = ty - y, dz = tz - z;
		const float dist2 = dx * dx + dy * dy + dz * dz;
		switch (phase) {
			case CIRCLE: {
				if (dist2 < 100) pickCirclePoint();
				if (random.nextInt(600) == 0) circleDir = -circleDir;
				if (--nextLanding <= 0) {
					nextLanding = 500 + random.nextInt(500);
					setPhase(LAND);
					break;
				}
				// now and then, swoop at someone
				if (phaseTicks > 200 && random.nextInt(250) == 0) {
					Player* p = level->getNearestPlayer(this, 120);
					if (p && !p->abilities.instabuild) setPhase(CHARGE);
				}
				break;
			}
			case CHARGE: {
				Player* p = level->getNearestPlayer(this, 150);
				if (!p || p->abilities.instabuild || phaseTicks > 160) { setPhase(CIRCLE); pickCirclePoint(); break; }
				tx = p->x; ty = p->y + 1; tz = p->z;
				if (dist2 < 25) { setPhase(CIRCLE); pickCirclePoint(); }
				break;
			}
			case LAND: {
				// glide in to the top of the fountain
				tx = cx; tz = cz;
				ty = EndLevelSource::FOUNTAIN_Y + 3;
				float hd = Mth::sqrt((tx - x) * (tx - x) + (tz - z) * (tz - z));
				if (hd > 20) ty += 12;
				if (hd < 1.5f && std::abs(ty - y) < 1.5f) {
					setPhase(PERCH);
					level->playSound(this, "mob.zombiepig.zpigangry", 4.0f, 0.5f);
				} else if (phaseTicks > 600) {
					setPhase(CIRCLE); pickCirclePoint();
				}
				break;
			}
			case PERCH:
				if (phaseTicks > 20 * 12) {
					setPhase(TAKEOFF);
					tx = x + Mth::sin(yRot * Mth::DEGRAD) * 30;
					tz = z - Mth::cos(yRot * Mth::DEGRAD) * 30;
					ty = 90;
				}
				break;
			case TAKEOFF:
				if (y > 80 || phaseTicks > 100) { setPhase(CIRCLE); pickCirclePoint(); }
				break;
		}
	}

	// which crystals are left, and heal from the nearest one in range
	void updateCrystals() {
		healingFrom = -1;
		float best = 32 * 32;
		for (int i = 0; i < EndLevelSource::PILLAR_COUNT; ++i) {
			if (!(crystals & (1 << i))) continue;
			int cx, cy, cz;
			EndLevelSource::crystalPos(pillars[i], cx, cy, cz);
			// only trust what we can see: unloaded chunks keep their crystal
			if (level->hasChunkAt(cx, cy, cz) && (!Tile::endCrystal || level->getTile(cx, cy, cz) != Tile::endCrystal->id)) {
				crystals &= ~(1 << i);
				continue;
			}
			if (level->hasChunkAt(cx, cy, cz)) level->getTileEntity(cx, cy, cz);   // make sure it's drawn
			float d = (cx + 0.5f - x) * (cx + 0.5f - x) + (cy - y) * (cy - y) + (cz + 0.5f - z) * (cz + 0.5f - z);
			if (d < best) { best = d; healingFrom = i; }
		}
		if (healingFrom >= 0 && health < MAX_HEALTH) ++health;
	}

	// players the dragon flies into get hurt and thrown back
	void hitPlayers() {
		for (unsigned i = 0; i < level->players.size(); ++i) {
			Player* p = level->players[i];
			if (!p || p->removed || p->abilities.instabuild) continue;
			if (!p->bb.intersects(bb.grow(0.5f, 0.5f, 0.5f))) continue;
			if (phase == PERCH) {
				// only the head bites while perched
				float hx = x + Mth::sin(yRot * Mth::DEGRAD) * 6, hz = z - Mth::cos(yRot * Mth::DEGRAD) * 6;
				if ((p->x - hx) * (p->x - hx) + (p->z - hz) * (p->z - hz) > 9) continue;
			}
			// Peaceful (as on Java today): the dragon's still there to beat,
			// but it only shoves you - no damage
			const bool peaceful = level->difficulty == Difficulty::PEACEFUL;
			if (peaceful ? (p->invulnerableTime <= 10) : p->hurt(this, phase == CHARGE ? 8 : 4)) {
				if (peaceful) p->invulnerableTime = 20;   // (one shove at a time, like a hit)
				float ddx = p->x - x, ddz = p->z - z;
				float d = Mth::sqrt(ddx * ddx + ddz * ddz);
				if (d < 0.1f) d = 0.1f;
				p->xd += ddx / d * 1.2f;
				p->zd += ddz / d * 1.2f;
				p->yd = 0.6f;
			}
		}
	}

	float positions[HISTORY][2];
	int posPointer;
	Phase phase;
	int phaseTicks, nextLanding;
	float circleAngle, circleDir;
	float tx, ty, tz;
	int crystals;
	int healingFrom;
	EndLevelSource::Pillar pillars[EndLevelSource::PILLAR_COUNT];
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_MONSTER__EnderDragon_H__*/
