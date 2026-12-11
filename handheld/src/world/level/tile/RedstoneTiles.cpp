#include "RedstoneTiles.h"
#include "EntityTile.h"
#include "../Level.h"
#include "../material/Material.h"
#include "../../Facing.h"
#include "../../entity/Mob.h"
#include "../../entity/player/Player.h"
#include "../../item/Item.h"
#include "../../../util/Mth.h"
#include "../../../util/Random.h"
#include <vector>
#include <map>
#include <deque>
#include <cmath>

static inline int SX(int f) { return Facing::STEP_X[f]; }
static inline int SY(int f) { return Facing::STEP_Y[f]; }
static inline int SZ(int f) { return Facing::STEP_Z[f]; }

// ---------------------------------------------------------------- lever

LeverTile::LeverTile(int id, int tex) : Tile(id, tex, Material::decoration) {}

bool LeverTile::canAttach(Level* level, int x, int y, int z, int att)
{
	if (att == Facing::UP) return false;
	return level->isSolidBlockingTile(x + SX(att), y + SY(att), z + SZ(att));
}

bool LeverTile::mayPlace(Level* level, int x, int y, int z)
{
	for (int f = 0; f < 6; ++f) if (canAttach(level, x, y, z, f)) return true;
	return false;
}

int LeverTile::getPlacedOnFaceDataValue(Level* level, int x, int y, int z, int face, float cx, float cy, float cz, int itemValue)
{
	int att = Facing::OPPOSITE_FACING[face & 7];
	if (!canAttach(level, x, y, z, att))
		for (int f = 0; f < 6; ++f) if (canAttach(level, x, y, z, f)) { att = f; break; }
	return att;
}

void LeverTile::neighborChanged(Level* level, int x, int y, int z, int type)
{
	const int att = level->getData(x, y, z) & 7;
	if (!canAttach(level, x, y, z, att)) {
		spawnResources(level, x, y, z, level->getData(x, y, z));
		level->setTile(x, y, z, 0);
	}
}

void LeverTile::updateAround(Level* level, int x, int y, int z, int data)
{
	const int att = data & 7;
	level->updateNeighborsAt(x, y, z, id);
	level->updateNeighborsAt(x + SX(att), y + SY(att), z + SZ(att), id);
}

void LeverTile::onRemove(Level* level, int x, int y, int z)
{
	// (the data's gone by now: let everything round about look again)
	level->updateNeighborsAt(x, y, z, id);
	for (int f = 0; f < 6; ++f) level->updateNeighborsAt(x + SX(f), y + SY(f), z + SZ(f), id);
}

bool LeverTile::use(Level* level, int x, int y, int z, Player* player)
{
	if (level->isClientSide) return true;
	const int data = level->getData(x, y, z) ^ 8;
	level->setData(x, y, z, data);
	level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.click", 0.3f, (data & 8) ? 0.6f : 0.5f);
	updateAround(level, x, y, z, data);
	return true;
}

void LeverTile::updateShape(LevelSource* level, int x, int y, int z)
{
	const int att = level->getData(x, y, z) & 7;
	const float r = 0.1875f;
	switch (att) {
	case Facing::DOWN:  setShape(0.5f - r, 0, 0.5f - r, 0.5f + r, 0.6f, 0.5f + r); break;
	case Facing::NORTH: setShape(0.5f - r, 0.2f, 0, 0.5f + r, 0.8f, r * 2); break;
	case Facing::SOUTH: setShape(0.5f - r, 0.2f, 1 - r * 2, 0.5f + r, 0.8f, 1); break;
	case Facing::WEST:  setShape(0, 0.2f, 0.5f - r, r * 2, 0.8f, 0.5f + r); break;
	default:            setShape(1 - r * 2, 0.2f, 0.5f - r, 1, 0.8f, 0.5f + r); break;
	}
}

bool LeverTile::getSignal(LevelSource* level, int x, int y, int z, int dir)
{
	return (level->getData(x, y, z) & 8) != 0;
}

bool LeverTile::getDirectSignal(Level* level, int x, int y, int z, int dir)
{
	const int data = level->getData(x, y, z);
	return (data & 8) != 0 && Facing::OPPOSITE_FACING[dir] == (data & 7);
}

// ---------------------------------------------------------------- button

ButtonTile::ButtonTile(int id, int tex) : LeverTile(id, tex) { updateDefaultShape(); }

bool ButtonTile::canAttach(Level* level, int x, int y, int z, int att)
{
	if (att == Facing::UP) return false;
	return level->isSolidBlockingTile(x + SX(att), y + SY(att), z + SZ(att));
}

void ButtonTile::updateDefaultShape()
{
	setShape(0.3125f, 0.375f, 0.5f - 0.0625f, 0.6875f, 0.625f, 0.5f + 0.0625f);
}

void ButtonTile::updateShape(LevelSource* level, int x, int y, int z)
{
	const int data = level->getData(x, y, z);
	const int att = data & 7;
	const float d = (data & 8) ? 0.0625f : 0.125f;   // (pressed in)
	const float a = 0.3125f, b = 0.6875f, lo = 0.375f, hi = 0.625f;
	switch (att) {
	case Facing::DOWN:  setShape(a, 0, lo, b, d, hi); break;
	case Facing::NORTH: setShape(a, lo, 0, b, hi, d); break;
	case Facing::SOUTH: setShape(a, lo, 1 - d, b, hi, 1); break;
	case Facing::WEST:  setShape(0, lo, a, d, hi, b); break;
	default:            setShape(1 - d, lo, a, 1, hi, b); break;
	}
}

bool ButtonTile::use(Level* level, int x, int y, int z, Player* player)
{
	if (level->isClientSide) return true;
	const int data = level->getData(x, y, z);
	if (data & 8) return true;
	level->setData(x, y, z, data | 8);
	level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.click", 0.3f, 0.6f);
	updateAround(level, x, y, z, data | 8);
	level->addToTickNextTick(x, y, z, id, 20);
	return true;
}

void ButtonTile::tick(Level* level, int x, int y, int z, Random* random)
{
	if (level->isClientSide) return;
	const int data = level->getData(x, y, z);
	if (!(data & 8)) return;
	level->setData(x, y, z, data & 7);
	level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.click", 0.3f, 0.5f);
	updateAround(level, x, y, z, data & 7);
}

// ---------------------------------------------------------------- dust

bool RedstoneWireTile::noPower = false;
bool RedstoneWireTile::updating = false;

RedstoneWireTile::RedstoneWireTile(int id, int tex) : Tile(id, tex, Material::decoration)
{
	setShape(0, 0, 0, 1, 0.0625f, 1);
}

bool RedstoneWireTile::mayPlace(Level* level, int x, int y, int z)
{
	return level->isSolidBlockingTile(x, y - 1, z);
}

int RedstoneWireTile::getResource(int data, Random* random)
{
	return Item::redStone ? Item::redStone->id : 0;
}

static bool isPowerTile(int t)
{
	return t > 0 && (t == Tile::lever->id || t == Tile::button->id || t == Tile::redStoneDust->id);
}

bool RedstoneWireTile::connectsTo(LevelSource* level, int x, int y, int z, int dx, int dz)
{
	const int w = Tile::redStoneDust->id;
	const int t = level->getTile(x + dx, y, z + dz);
	if (isPowerTile(t)) return true;
	if (t == Tile::pistonBase->id || t == Tile::pistonSticky->id) return true;
	if (t == Tile::notGate_on->id || t == Tile::notGate_off->id) return true;
	if (t == Tile::diode_on->id || t == Tile::diode_off->id) {
		const int f = DiodeTile::outFacing(level->getData(x + dx, y, z + dz));
		return SX(f) == dx && SZ(f) == dz ? true : (SX(f) == -dx && SZ(f) == -dz);
	}
	const bool solidSide = t > 0 && Tile::solid[t];
	if (!solidSide && level->getTile(x + dx, y - 1, z + dz) == w) return true;          // a step down
	const int above = level->getTile(x, y + 1, z);
	if (solidSide && !(above > 0 && Tile::solid[above]) && level->getTile(x + dx, y + 1, z + dz) == w) return true;   // a step up
	return false;
}

bool RedstoneWireTile::getSignal(LevelSource* level, int x, int y, int z, int dir)
{
	if (noPower) return false;
	return level->getData(x, y, z) > 0 && dir != Facing::DOWN;
}

bool RedstoneWireTile::getDirectSignal(Level* level, int x, int y, int z, int dir)
{
	if (noPower) return false;
	// the block it lies on
	return level->getData(x, y, z) > 0 && dir == Facing::UP;
}

void RedstoneWireTile::onPlace(Level* level, int x, int y, int z)
{
	if (level->isClientSide) return;
	updatePower(level, x, y, z);
	level->updateNeighborsAt(x, y - 1, z, id);
	level->updateNeighborsAt(x, y + 1, z, id);
}

void RedstoneWireTile::onRemove(Level* level, int x, int y, int z)
{
	if (level->isClientSide) return;
	level->updateNeighborsAt(x, y - 1, z, id);
	level->updateNeighborsAt(x, y + 1, z, id);
	// the dust it was feeding works itself out again
	static const int d[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
	for (int i = 0; i < 4; ++i)
		for (int dy = -1; dy <= 1; ++dy)
			if (level->getTile(x + d[i][0], y + dy, z + d[i][1]) == id)
				updatePower(level, x + d[i][0], y + dy, z + d[i][1]);
}

void RedstoneWireTile::neighborChanged(Level* level, int x, int y, int z, int type)
{
	if (level->isClientSide) return;
	if (!mayPlace(level, x, y, z)) {
		spawnResources(level, x, y, z, 0);
		level->setTile(x, y, z, 0);
		return;
	}
	updatePower(level, x, y, z);
}

// All the dust joined to this: none, then 15 where something powers it,
// one less a block from there. Then the changes, and the neighbours told.
void RedstoneWireTile::updatePower(Level* level, int x, int y, int z)
{
	if (updating) return;
	updating = true;
	struct P { int x, y, z; bool operator<(const P& o) const { return x != o.x ? x < o.x : y != o.y ? y < o.y : z < o.z; } };
	static const int d[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
	std::map<P, int> power;   // dust found -> its new power
	std::vector<P> order;
	std::deque<P> open;
	P start = { x, y, z };
	power[start] = 0; open.push_back(start); order.push_back(start);
	while (!open.empty() && order.size() < 2048) {
		P p = open.front(); open.pop_front();
		for (int i = 0; i < 4; ++i)
			for (int dy = -1; dy <= 1; ++dy) {
				if (dy != 0) {
					// steps: up needs the space above p free, down the space beside it
					const int side = level->getTile(p.x + d[i][0], p.y, p.z + d[i][1]);
					if (dy > 0) { const int above = level->getTile(p.x, p.y + 1, p.z); if (above > 0 && Tile::solid[above]) continue; }
					if (dy < 0 && side > 0 && Tile::solid[side]) continue;
				}
				P q = { p.x + d[i][0], p.y + dy, p.z + d[i][1] };
				if (level->getTile(q.x, q.y, q.z) != id || power.count(q)) continue;
				power[q] = 0; open.push_back(q); order.push_back(q);
			}
	}
	// what powers it, besides itself
	noPower = true;
	std::deque<P> lit;
	for (size_t i = 0; i < order.size(); ++i) {
		const P& p = order[i];
		if (level->hasNeighborSignal(p.x, p.y, p.z)) { power[p] = 15; lit.push_back(p); }
	}
	noPower = false;
	while (!lit.empty()) {
		P p = lit.front(); lit.pop_front();
		const int next = power[p] - 1;
		if (next <= 0) continue;
		for (int i = 0; i < 4; ++i)
			for (int dy = -1; dy <= 1; ++dy) {
				P q = { p.x + d[i][0], p.y + dy, p.z + d[i][1] };
				std::map<P, int>::iterator it = power.find(q);
				if (it == power.end() || it->second >= next) continue;
				it->second = next;
				lit.push_back(q);
			}
	}
	std::vector<P> changed;
	for (size_t i = 0; i < order.size(); ++i) {
		const P& p = order[i];
		if (level->getData(p.x, p.y, p.z) != power[p]) {
			level->setData(p.x, p.y, p.z, power[p]);
			changed.push_back(p);
		}
	}
	updating = false;
	for (size_t i = 0; i < changed.size(); ++i) {
		const P& p = changed[i];
		level->updateNeighborsAt(p.x, p.y, p.z, id);
		level->updateNeighborsAt(p.x, p.y - 1, p.z, id);
	}
}

// ---------------------------------------------------------------- piston

static const int PISTON_TOP = 107, PISTON_STICKY_TOP = 106, PISTON_SIDE = 108, PISTON_BOTTOM = 109, PISTON_INNER = 110;

PistonBaseTile::PistonBaseTile(int id, bool sticky)
:	Tile(id, PISTON_SIDE, Material::stone), sticky(sticky)
{}

int PistonBaseTile::getTexture(int face, int data)
{
	const int facing = data & 7;
	if (face == facing) return (data & 8) ? PISTON_INNER : (sticky ? PISTON_STICKY_TOP : PISTON_TOP);
	if (face == Facing::OPPOSITE_FACING[facing]) return PISTON_BOTTOM;
	return PISTON_SIDE;
}

void PistonBaseTile::setPlacedBy(Level* level, int x, int y, int z, Mob* by)
{
	int facing = Facing::UP;
	if (by) {
		if (Mth::abs(by->x - (x + 0.5f)) < 2 && Mth::abs(by->z - (z + 0.5f)) < 2) {
			const float eye = by->y;   // (a player's y is at their eyes)
			if (eye - y > 2) facing = Facing::UP;
			else if (y - eye > 0) facing = Facing::DOWN;
			else facing = -1;
		} else facing = -1;
		if (facing < 0) {
			const int l = Mth::floor(by->yRot * 4 / 360 + 0.5f) & 3;
			static const int toFacing[4] = { Facing::NORTH, Facing::EAST, Facing::SOUTH, Facing::WEST };
			facing = toFacing[l];
		}
	}
	level->setData(x, y, z, facing);
	if (!level->isClientSide) check(level, x, y, z);
}

void PistonBaseTile::onPlace(Level* level, int x, int y, int z)
{
	if (!level->isClientSide && !level->isGeneratingTerrain) check(level, x, y, z);
}

void PistonBaseTile::neighborChanged(Level* level, int x, int y, int z, int type)
{
	if (!level->isClientSide) check(level, x, y, z);
}

bool PistonBaseTile::powered(Level* level, int x, int y, int z, int facing)
{
	for (int f = 0; f < 6; ++f) {
		if (f == facing) continue;
		const int nx = x + SX(f), ny = y + SY(f), nz = z + SZ(f);
		if (level->getSignal(nx, ny, nz, Facing::OPPOSITE_FACING[f])) return true;
	}
	// quasi-connectivity: power round the block above counts too (only
	// noticed when the piston itself gets a block update)
	for (int f = 0; f < 6; ++f) {
		if (f == Facing::DOWN) continue;   // (the piston itself)
		const int nx = x + SX(f), ny = y + 1 + SY(f), nz = z + SZ(f);
		if (level->getSignal(nx, ny, nz, Facing::OPPOSITE_FACING[f])) return true;
	}
	return false;
}

bool PistonBaseTile::isMovable(Level* level, int x, int y, int z)
{
	const int t = level->getTile(x, y, z);
	if (t <= 0) return true;
	Tile* tile = Tile::tiles[t];
	if (!tile) return true;
	if (t == Tile::obsidian->id || t == Tile::unbreakable->id || tile->destroySpeed < 0) return false;
	if (t == Tile::pistonHead->id) return false;
	if ((t == Tile::pistonBase->id || t == Tile::pistonSticky->id) && (level->getData(x, y, z) & 8)) return false;
	if (dynamic_cast<EntityTile*>(tile)) return false;   // (chests and the like keep their place)
	if (y <= 0 || y >= Level::DEPTH - 1) return false;
	return true;
}

static bool breaksWhenPushed(Level* level, int x, int y, int z)
{
	const int t = level->getTile(x, y, z);
	if (t <= 0) return true;
	const Material* m = Tile::tiles[t]->material;
	return m->isLiquid() || m == Material::plant || m == Material::replaceable_plant || m == Material::decoration
		|| m == Material::topSnow || m == Material::fire || m == Material::web;
}

bool PistonBaseTile::extend(Level* level, int x, int y, int z, int facing)
{
	const int dx = SX(facing), dy = SY(facing), dz = SZ(facing);
	// the line of blocks in front, up to 12, to the first space
	int n = 0;
	for (;; ++n) {
		const int px = x + dx * (n + 1), py = y + dy * (n + 1), pz = z + dz * (n + 1);
		if (py <= 0 || py >= Level::DEPTH - 1) return false;
		if (breaksWhenPushed(level, px, py, pz)) break;
		if (n >= 12 || !isMovable(level, px, py, pz)) return false;
	}
	// whatever's in the space breaks
	const int ex = x + dx * (n + 1), ey = y + dy * (n + 1), ez = z + dz * (n + 1);
	const int et = level->getTile(ex, ey, ez);
	if (et > 0 && !Tile::tiles[et]->material->isLiquid())
		Tile::tiles[et]->spawnResources(level, ex, ey, ez, level->getData(ex, ey, ez));
	// move them, the far one first
	for (int i = n; i >= 1; --i) {
		const int fx = x + dx * i, fy = y + dy * i, fz = z + dz * i;
		level->setTileAndData(fx + dx, fy + dy, fz + dz, level->getTile(fx, fy, fz), level->getData(fx, fy, fz));
	}
	level->setData(x, y, z, facing | 8);
	level->setTileAndData(x + dx, y + dy, z + dz, Tile::pistonHead->id, facing | (sticky ? 8 : 0));
	level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.door_open", 0.5f, level->random.nextFloat() * 0.25f + 0.6f);
	return true;
}

void PistonBaseTile::check(Level* level, int x, int y, int z)
{
	const int data = level->getData(x, y, z);
	const int facing = data & 7;
	if (facing > 5) return;
	const bool on = powered(level, x, y, z, facing);
	const int hx = x + SX(facing), hy = y + SY(facing), hz = z + SZ(facing);
	if (on && !(data & 8)) {
		extend(level, x, y, z, facing);
	} else if (!on && (data & 8)) {
		level->setData(x, y, z, facing);
		PistonHeadTile::removing = true;
		if (level->getTile(hx, hy, hz) == Tile::pistonHead->id) level->setTile(hx, hy, hz, 0);
		PistonHeadTile::removing = false;
		// sticky: the block in front of the head comes back with it
		if (sticky) {
			const int bx = hx + SX(facing), by = hy + SY(facing), bz = hz + SZ(facing);
			const int bt = level->getTile(bx, by, bz);
			if (bt > 0 && isMovable(level, bx, by, bz) && !breaksWhenPushed(level, bx, by, bz)) {
				const int bd = level->getData(bx, by, bz);
				level->setTile(bx, by, bz, 0);
				level->setTileAndData(hx, hy, hz, bt, bd);
			}
		}
		level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.door_close", 0.5f, level->random.nextFloat() * 0.15f + 0.6f);
	}
}

void PistonBaseTile::onRemove(Level* level, int x, int y, int z)
{
	// (broken while out: the head goes too)
	for (int f = 0; f < 6; ++f) {
		const int hx = x + SX(f), hy = y + SY(f), hz = z + SZ(f);
		if (level->getTile(hx, hy, hz) == Tile::pistonHead->id && (level->getData(hx, hy, hz) & 7) == f) {
			PistonHeadTile::removing = true;
			level->setTile(hx, hy, hz, 0);
			PistonHeadTile::removing = false;
		}
	}
}

void PistonBaseTile::updateShape(LevelSource* level, int x, int y, int z)
{
	const int data = level->getData(x, y, z);
	if (!(data & 8)) { setShape(0, 0, 0, 1, 1, 1); return; }
	const float s = 0.25f;
	switch (data & 7) {
	case Facing::DOWN:  setShape(0, s, 0, 1, 1, 1); break;
	case Facing::UP:    setShape(0, 0, 0, 1, 1 - s, 1); break;
	case Facing::NORTH: setShape(0, 0, s, 1, 1, 1); break;
	case Facing::SOUTH: setShape(0, 0, 0, 1, 1, 1 - s); break;
	case Facing::WEST:  setShape(s, 0, 0, 1, 1, 1); break;
	default:            setShape(0, 0, 0, 1 - s, 1, 1); break;
	}
}

void PistonBaseTile::updateDefaultShape() { setShape(0, 0, 0, 1, 1, 1); }

void PistonBaseTile::addAABBs(Level* level, int x, int y, int z, const AABB* box, std::vector<AABB>& boxes)
{
	updateShape(level, x, y, z);
	Tile::addAABBs(level, x, y, z, box, boxes);
	setShape(0, 0, 0, 1, 1, 1);
}

// ---------------------------------------------------------------- head

bool PistonHeadTile::removing = false;

PistonHeadTile::PistonHeadTile(int id) : Tile(id, PISTON_TOP, Material::stone) {}

int PistonHeadTile::getTexture(int face, int data)
{
	const int facing = data & 7;
	if (face == facing) return (data & 8) ? PISTON_STICKY_TOP : PISTON_TOP;
	return PISTON_SIDE;
}

void PistonHeadTile::neighborChanged(Level* level, int x, int y, int z, int type)
{
	// no piston behind it (any more): it goes
	const int facing = level->getData(x, y, z) & 7;
	const int bx = x - SX(facing), by = y - SY(facing), bz = z - SZ(facing);
	const int bt = level->getTile(bx, by, bz);
	if (bt != Tile::pistonBase->id && bt != Tile::pistonSticky->id) level->setTile(x, y, z, 0);
}

void PistonHeadTile::onRemove(Level* level, int x, int y, int z)
{
	if (removing || level->isClientSide) return;
	// broken by hand: the piston it belongs to goes (and drops) too
	for (int f = 0; f < 6; ++f) {
		const int bx = x + SX(f), by = y + SY(f), bz = z + SZ(f);
		const int bt = level->getTile(bx, by, bz);
		if ((bt == Tile::pistonBase->id || bt == Tile::pistonSticky->id) && (level->getData(bx, by, bz) & 8)
			&& Facing::OPPOSITE_FACING[level->getData(bx, by, bz) & 7] == f) {
			Tile::tiles[bt]->spawnResources(level, bx, by, bz, 0);
			level->setTile(bx, by, bz, 0);
		}
	}
}

void PistonHeadTile::updateShape(LevelSource* level, int x, int y, int z)
{
	const float s = 0.25f;
	switch (level->getData(x, y, z) & 7) {
	case Facing::DOWN:  setShape(0, 0, 0, 1, s, 1); break;
	case Facing::UP:    setShape(0, 1 - s, 0, 1, 1, 1); break;
	case Facing::NORTH: setShape(0, 0, 0, 1, 1, s); break;
	case Facing::SOUTH: setShape(0, 0, 1 - s, 1, 1, 1); break;
	case Facing::WEST:  setShape(0, 0, 0, s, 1, 1); break;
	default:            setShape(1 - s, 0, 0, 1, 1, 1); break;
	}
}

void PistonHeadTile::addAABBs(Level* level, int x, int y, int z, const AABB* box, std::vector<AABB>& boxes)
{
	updateShape(level, x, y, z);
	Tile::addAABBs(level, x, y, z, box, boxes);
	setShape(0, 0, 0, 1, 1, 1);
}

// ---------------------------------------------------------------- redstone torch

NotGateTile::NotGateTile(int id, int tex, bool on) : TorchTile(id, tex), on(on) {}

int NotGateTile::getResource(int data, Random* random) { return Tile::notGate_on->id; }

int NotGateTile::attachedFacing(int data)
{
	switch (data) {
	case 1: return Facing::WEST;
	case 2: return Facing::EAST;
	case 3: return Facing::NORTH;
	case 4: return Facing::SOUTH;
	default: return Facing::DOWN;
	}
}

bool NotGateTile::attachedPowered(Level* level, int x, int y, int z)
{
	const int f = attachedFacing(level->getData(x, y, z));
	return level->getSignal(x + SX(f), y + SY(f), z + SZ(f), f);
}

bool NotGateTile::getSignal(LevelSource* level, int x, int y, int z, int dir)
{
	if (!on) return false;
	// everything round it but the block it's on
	return dir != Facing::OPPOSITE_FACING[attachedFacing(level->getData(x, y, z))];
}

bool NotGateTile::getDirectSignal(Level* level, int x, int y, int z, int dir)
{
	// the block above it, strongly
	return on && dir == Facing::DOWN;
}

void NotGateTile::notify(Level* level, int x, int y, int z)
{
	level->updateNeighborsAt(x, y, z, id);
	level->updateNeighborsAt(x, y + 1, z, id);
	level->updateNeighborsAt(x, y - 1, z, id);
}

void NotGateTile::onPlace(Level* level, int x, int y, int z)
{
	// (switching between lit and unlit keeps the way it's attached)
	if (level->getData(x, y, z) == 0) TorchTile::onPlace(level, x, y, z);
	if (level->isClientSide || level->getTile(x, y, z) != id) return;
	notify(level, x, y, z);
	level->addToTickNextTick(x, y, z, id, 2);
}

void NotGateTile::onRemove(Level* level, int x, int y, int z)
{
	if (!level->isClientSide) notify(level, x, y, z);
}

void NotGateTile::neighborChanged(Level* level, int x, int y, int z, int type)
{
	TorchTile::neighborChanged(level, x, y, z, type);
	if (level->isClientSide || level->getTile(x, y, z) != id) return;
	if (attachedPowered(level, x, y, z) == on) level->addToTickNextTick(x, y, z, id, 2);
}

void NotGateTile::tick(Level* level, int x, int y, int z, Random* random)
{
	if (level->isClientSide) return;
	const int data = level->getData(x, y, z);
	if (data == 0) { TorchTile::onPlace(level, x, y, z); return; }
	const bool powered = attachedPowered(level, x, y, z);
	if (on && powered) level->setTileAndData(x, y, z, Tile::notGate_off->id, data);
	else if (!on && !powered) level->setTileAndData(x, y, z, Tile::notGate_on->id, data);
}

void NotGateTile::animateTick(Level* level, int xt, int yt, int zt, Random* random)
{
	if (!on) return;
	const int dir = level->getData(xt, yt, zt);
	float x = xt + 0.5f + (random->nextFloat() - 0.5f) * 0.2f;
	float y = yt + 0.7f + (random->nextFloat() - 0.5f) * 0.2f;
	float z = zt + 0.5f + (random->nextFloat() - 0.5f) * 0.2f;
	const float h = 0.22f, r = 0.27f;
	if (dir == 1) { x -= r; y += h; }
	else if (dir == 2) { x += r; y += h; }
	else if (dir == 3) { z -= r; y += h; }
	else if (dir == 4) { z += r; y += h; }
	level->addParticle(PARTICLETYPE(reddust), x, y, z, 0, 0, 0);
}

// ---------------------------------------------------------------- repeater

static const int REPEATER_OFF = 131, REPEATER_ON = 147, SLAB_TOP = 6, SLAB_SIDE = 5;

DiodeTile::DiodeTile(int id, bool on) : Tile(id, on ? REPEATER_ON : REPEATER_OFF, Material::decoration), on(on)
{
	setShape(0, 0, 0, 1, 0.125f, 1);
}

int DiodeTile::getTexture(int face, int data)
{
	if (face == 0) return SLAB_TOP;
	if (face == 1) return on ? REPEATER_ON : REPEATER_OFF;
	return SLAB_SIDE;
}

int DiodeTile::getResource(int data, Random* random) { return Item::diode ? Item::diode->id : 0; }

int DiodeTile::outFacing(int data)
{
	static const int f[4] = { Facing::SOUTH, Facing::WEST, Facing::NORTH, Facing::EAST };
	return f[data & 3];
}

bool DiodeTile::mayPlace(Level* level, int x, int y, int z)
{
	return level->isSolidBlockingTile(x, y - 1, z) && Tile::mayPlace(level, x, y, z);
}

bool DiodeTile::inputPowered(Level* level, int x, int y, int z)
{
	const int back = Facing::OPPOSITE_FACING[outFacing(level->getData(x, y, z))];
	return level->getSignal(x + SX(back), y, z + SZ(back), back);
}

bool DiodeTile::getSignal(LevelSource* level, int x, int y, int z, int dir)
{
	return on && dir == Facing::OPPOSITE_FACING[outFacing(level->getData(x, y, z))];
}

bool DiodeTile::getDirectSignal(Level* level, int x, int y, int z, int dir)
{
	return getSignal(level, x, y, z, dir);
}

void DiodeTile::notify(Level* level, int x, int y, int z)
{
	const int f = outFacing(level->getData(x, y, z));
	level->updateNeighborsAt(x, y, z, id);
	level->updateNeighborsAt(x + SX(f), y, z + SZ(f), id);
}

void DiodeTile::setPlacedBy(Level* level, int x, int y, int z, Mob* by)
{
	const int l = by ? (Mth::floor(by->yRot * 4 / 360 + 0.5f) & 3) : 0;
	level->setData(x, y, z, l);
	if (!level->isClientSide) {
		notify(level, x, y, z);
		if (inputPowered(level, x, y, z) != on) level->addToTickNextTick(x, y, z, id, delayTicks(l));
	}
}

void DiodeTile::onPlace(Level* level, int x, int y, int z)
{
	if (!level->isClientSide && !level->isGeneratingTerrain) notify(level, x, y, z);
}

void DiodeTile::onRemove(Level* level, int x, int y, int z)
{
	if (!level->isClientSide) notify(level, x, y, z);
}

void DiodeTile::neighborChanged(Level* level, int x, int y, int z, int type)
{
	if (!level->isSolidBlockingTile(x, y - 1, z)) {
		spawnResources(level, x, y, z, 0);
		level->setTile(x, y, z, 0);
		return;
	}
	if (level->isClientSide) return;
	if (inputPowered(level, x, y, z) != on) level->addToTickNextTick(x, y, z, id, delayTicks(level->getData(x, y, z)));
}

void DiodeTile::tick(Level* level, int x, int y, int z, Random* random)
{
	if (level->isClientSide) return;
	const int data = level->getData(x, y, z);
	const bool powered = inputPowered(level, x, y, z);
	if (on && !powered) {
		level->setTileAndData(x, y, z, Tile::diode_off->id, data);
		Tile::diode_off->neighborChanged(level, x, y, z, id);
	} else if (!on) {
		// it was told to come on: it does, for one delay at least
		level->setTileAndData(x, y, z, Tile::diode_on->id, data);
		if (!powered) level->addToTickNextTick(x, y, z, Tile::diode_on->id, delayTicks(data));
	}
	((DiodeTile*)Tile::tiles[level->getTile(x, y, z)])->notify(level, x, y, z);
}

bool DiodeTile::use(Level* level, int x, int y, int z, Player* player)
{
	const int data = level->getData(x, y, z);
	level->setData(x, y, z, (data & 3) | ((((data >> 2) + 1) & 3) << 2));
	return true;
}
