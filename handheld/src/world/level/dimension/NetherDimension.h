#ifndef NET_MINECRAFT_WORLD_LEVEL_DIMENSION__NetherDimension_H__
#define NET_MINECRAFT_WORLD_LEVEL_DIMENSION__NetherDimension_H__

#include "Dimension.h"
#include "../Level.h"
#include "../biome/BiomeSource.h"
#include "../levelgen/NetherLevelSource.h"

// The nether: no sky or day cycle, a bedrock roof, red fog.
class NetherDimension : public Dimension
{
public:
	NetherDimension() {
		id = NETHER;
		foggy = true;
		ultraWarm = true;
		hasCeiling = true;
	}

	ChunkSource* createRandomLevelSource() {
		return new NetherLevelSource(level, level->getSeed());
	}

	float getTimeOfDay(long time, float a) { return 0.5f; }
	float* getSunriseColor(float td, float a) { return NULL; }
	Vec3 getFogColor(float td, float a) { return Vec3(0.2f, 0.03f, 0.03f); }

	bool isValidSpawn(int x, int z) { return false; }
	bool mayRespawn() { return false; }

	float getAmbientLight() { return 0.22f; }
protected:
	void updateLightRamp() {
		// unlit nether caverns are dim but readable (the overworld's darkest is 0.15)
		float ambientLight = 0.28f;
		for (int i = 0; i <= 15; i++) {
			float v = (1 - i / 16.0f);
			brightnessRamp[i] = ((1 - v) / (v * 3 + 1)) * (1 - ambientLight) + ambientLight;
		}
	}
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_DIMENSION__NetherDimension_H__*/
