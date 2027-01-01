#ifndef NET_MINECRAFT_WORLD_LEVEL__Region_H__
#define NET_MINECRAFT_WORLD_LEVEL__Region_H__

//package net.minecraft.world.level;

#include "LevelSource.h"
#include <memory>
#include <atomic>
#include <cstring>

// Light from held / dropped light sources (PC), worked out on the main thread
// the way placed block light spreads (blocked by solid blocks) and read by
// chunk meshing as extra block light, so it looks exactly like a placed torch.
struct DynLightField {
	static const int R = 15, S = 2 * R + 1;
	struct Light { int x, y, z; int level; unsigned char v[S * S * S]; };
	int count;
	Light lights[8];
	DynLightField() : count(0) {}
	int at(int x, int y, int z) const {
		int best = 0;
		for (int i = 0; i < count; i++) {
			const Light& l = lights[i];
			const int dx = x - l.x + R, dy = y - l.y + R, dz = z - l.z + R;
			if ((unsigned)dx >= (unsigned)S || (unsigned)dy >= (unsigned)S || (unsigned)dz >= (unsigned)S) continue;
			const int v = l.v[(dy * S + dz) * S + dx];
			if (v > best) best = v;
		}
		return best;
	}
};

class Level;
class Material;
class LevelChunk;

class Region: public LevelSource
{
public:
    Region(Level* level, int x1, int y1, int z1, int x2, int y2, int z2);
	~Region();

	bool isSolidRenderTile(int x, int y, int z);
    bool isSolidBlockingTile(int x, int y, int z);
	int  getTile(int x, int y, int z);
	bool isEmptyTile(int x, int y, int z);

	float getBrightness(int x, int y, int z);
    int   getRawBrightness(int x, int y, int z);
	int   getRawBrightness(int x, int y, int z, bool propagate);

	int getData(int x, int y, int z);
	const Material* getMaterial(int x, int y, int z);
	Biome* getBiome(int x, int z);
	bool getClimate(int x, int z, float& temperature, float& downfall);
	// (PC chunk meshing) 0 normal; 1 sky light only, as at noon; 2 block
	// light only. Each mode meshes with its own Dimension light curve.
	static thread_local int lightMode;
	// /fullbright: chunks are meshed fully lit (read by the mesh threads)
	static std::atomic<bool> fullbright;
	// the dynamic light field a mesh is being built with (null: none)
	static thread_local const DynLightField* dynField;
	static std::shared_ptr<const DynLightField> getDynField();
	static void setDynField(const std::shared_ptr<const DynLightField>& f);
private:
    int xc1, zc1;
    LevelChunk*** chunks;
    Level* level;

	int size_x;
	int size_z;
};

#endif /*NET_MINECRAFT_WORLD_LEVEL__Region_H__*/
