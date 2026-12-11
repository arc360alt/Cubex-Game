#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__RedstoneTiles_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__RedstoneTiles_H__

// Basic redstone: dust (carries power 15 blocks, weaker each block), levers
// and buttons (sources), and pistons / sticky pistons (pushed out when
// powered, up to 12 blocks; sticky ones pull one back). Enough for doors.
//
// Signals: getSignal(dir) is "does this tile power the one beside it",
// getDirectSignal(dir) "does it power the solid block beside it (so that
// block powers its neighbours too)"; dir is the way from that tile to this.

#include "Tile.h"
#include "TorchTile.h"

class Player;
class Mob;

// Attached to a block: bits 0-2 the way to it (Facing), bit 3 on.
class LeverTile : public Tile
{
public:
	LeverTile(int id, int tex);
	AABB* getAABB(Level* level, int x, int y, int z) { return NULL; }
	bool isSolidRender() { return false; }
	bool isCubeShaped() { return false; }
	int getRenderShape() { return SHAPE_LEVER; }
	int getRenderLayer() { return RENDERLAYER_ALPHATEST; }
	bool mayPlace(Level* level, int x, int y, int z);
	int getPlacedOnFaceDataValue(Level* level, int x, int y, int z, int face, float cx, float cy, float cz, int itemValue);
	void neighborChanged(Level* level, int x, int y, int z, int type);
	void onRemove(Level* level, int x, int y, int z);
	bool use(Level* level, int x, int y, int z, Player* player);
	void updateShape(LevelSource* level, int x, int y, int z);
	bool isSignalSource() { return true; }
	bool getSignal(LevelSource* level, int x, int y, int z, int dir);
	bool getDirectSignal(Level* level, int x, int y, int z, int dir);
protected:
	virtual bool canAttach(Level* level, int x, int y, int z, int att);
	void updateAround(Level* level, int x, int y, int z, int data);
};

// A button: like a lever on a wall, on for a second when pressed.
class ButtonTile : public LeverTile
{
public:
	ButtonTile(int id, int tex);
	int getRenderShape() { return SHAPE_BLOCK; }
	int getRenderLayer() { return RENDERLAYER_OPAQUE; }
	bool use(Level* level, int x, int y, int z, Player* player);
	void tick(Level* level, int x, int y, int z, Random* random);
	void updateShape(LevelSource* level, int x, int y, int z);
	void updateDefaultShape();
protected:
	bool canAttach(Level* level, int x, int y, int z, int att);
};

// Redstone dust: data is its power, 0-15.
class RedstoneWireTile : public Tile
{
public:
	RedstoneWireTile(int id, int tex);
	AABB* getAABB(Level* level, int x, int y, int z) { return NULL; }
	bool isSolidRender() { return false; }
	bool isCubeShaped() { return false; }
	int getRenderShape() { return SHAPE_RED_DUST; }
	int getRenderLayer() { return RENDERLAYER_ALPHATEST; }
	bool mayPlace(Level* level, int x, int y, int z);
	void onPlace(Level* level, int x, int y, int z);
	void onRemove(Level* level, int x, int y, int z);
	void neighborChanged(Level* level, int x, int y, int z, int type);
	int getResource(int data, Random* random);
	bool isSignalSource() { return !noPower; }
	bool getSignal(LevelSource* level, int x, int y, int z, int dir);
	bool getDirectSignal(Level* level, int x, int y, int z, int dir);

	// does the dust here run toward (x + dx, z + dz)? (for drawing it)
	static bool connectsTo(LevelSource* level, int x, int y, int z, int dx, int dz);
	static bool noPower;   // (while working out power: dust gives none)
private:
	void updatePower(Level* level, int x, int y, int z);
	static bool updating;
};

// A piston: bits 0-2 the way it faces, bit 3 extended.
class PistonBaseTile : public Tile
{
public:
	PistonBaseTile(int id, bool sticky);
	bool isSolidRender() { return false; }
	int getTexture(int face, int data);
	int getTexture(int face) { return getTexture(face, 1); }
	void setPlacedBy(Level* level, int x, int y, int z, Mob* by);
	void onPlace(Level* level, int x, int y, int z);
	void neighborChanged(Level* level, int x, int y, int z, int type);
	void onRemove(Level* level, int x, int y, int z);
	void updateShape(LevelSource* level, int x, int y, int z);
	void updateDefaultShape();
	void addAABBs(Level* level, int x, int y, int z, const AABB* box, std::vector<AABB>& boxes);

	static bool isMovable(Level* level, int x, int y, int z);
	bool sticky;
private:
	void check(Level* level, int x, int y, int z);
	bool powered(Level* level, int x, int y, int z, int facing);
	bool extend(Level* level, int x, int y, int z, int facing);
};

// The piston's arm and head: bits 0-2 its way, bit 3 sticky.
class PistonHeadTile : public Tile
{
public:
	PistonHeadTile(int id);
	bool isSolidRender() { return false; }
	bool isCubeShaped() { return false; }
	int getTexture(int face, int data);
	int getResourceCount(Random* random) { return 0; }
	void neighborChanged(Level* level, int x, int y, int z, int type);
	void onRemove(Level* level, int x, int y, int z);
	void updateShape(LevelSource* level, int x, int y, int z);
	void addAABBs(Level* level, int x, int y, int z, const AABB* box, std::vector<AABB>& boxes);
	static bool removing;
};

// A redstone torch: lit (and powering everything round it but the block
// it's on, and the block above it strongly) unless the block it's on is
// powered. Placed and drawn like a torch (data 1-5, see TorchTile).
class NotGateTile : public TorchTile
{
public:
	NotGateTile(int id, int tex, bool on);
	int getResource(int data, Random* random);
	void onPlace(Level* level, int x, int y, int z);
	void onRemove(Level* level, int x, int y, int z);
	void neighborChanged(Level* level, int x, int y, int z, int type);
	void tick(Level* level, int x, int y, int z, Random* random);
	void animateTick(Level* level, int x, int y, int z, Random* random);
	bool isSignalSource() { return true; }
	bool getSignal(LevelSource* level, int x, int y, int z, int dir);
	bool getDirectSignal(Level* level, int x, int y, int z, int dir);
	// the way from the torch to the block it's on
	static int attachedFacing(int data);
	bool on;
private:
	bool attachedPowered(Level* level, int x, int y, int z);
	void notify(Level* level, int x, int y, int z);
};

// A repeater: bits 0-1 the way its output points (0 south, 1 west, 2 north,
// 3 east - the way the placer looked), bits 2-3 its delay (1-4 redstone
// ticks; use it to change). Takes power from behind, gives it out in front
// (strongly, so the block there powers its neighbours too).
class DiodeTile : public Tile
{
public:
	DiodeTile(int id, bool on);
	bool isSolidRender() { return false; }
	bool isCubeShaped() { return false; }
	int getRenderShape() { return SHAPE_DIODE; }
	int getRenderLayer() { return RENDERLAYER_ALPHATEST; }
	int getTexture(int face, int data);
	int getTexture(int face) { return getTexture(face, 0); }
	int getResource(int data, Random* random);
	bool mayPlace(Level* level, int x, int y, int z);
	void setPlacedBy(Level* level, int x, int y, int z, Mob* by);
	void onPlace(Level* level, int x, int y, int z);
	void onRemove(Level* level, int x, int y, int z);
	void neighborChanged(Level* level, int x, int y, int z, int type);
	void tick(Level* level, int x, int y, int z, Random* random);
	bool use(Level* level, int x, int y, int z, Player* player);
	bool isSignalSource() { return true; }
	bool getSignal(LevelSource* level, int x, int y, int z, int dir);
	bool getDirectSignal(Level* level, int x, int y, int z, int dir);
	static int outFacing(int data);
	static int delayTicks(int data) { return (((data >> 2) & 3) + 1) * 2; }
	bool on;
private:
	bool inputPowered(Level* level, int x, int y, int z);
	void notify(Level* level, int x, int y, int z);
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__RedstoneTiles_H__*/
