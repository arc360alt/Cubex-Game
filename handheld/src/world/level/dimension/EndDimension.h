#ifndef NET_MINECRAFT_WORLD_LEVEL_DIMENSION__EndDimension_H__
#define NET_MINECRAFT_WORLD_LEVEL_DIMENSION__EndDimension_H__

#include "Dimension.h"
#include "../Level.h"
#include "../biome/BiomeSource.h"
#include "../levelgen/EndLevelSource.h"

// The End: no sky or day cycle (a dark void instead), and no sky light, but a
// fairly bright ambient light so the island is easy to see.
class EndDimension : public Dimension
{
public:
	EndDimension() {
		id = END;
		foggy = false;
		ultraWarm = false;
		hasCeiling = true;
	}

	ChunkSource* createRandomLevelSource() {
		return new EndLevelSource(level, level->getSeed());
	}

	float getTimeOfDay(long time, float a) { return 0.0f; }
	float* getSunriseColor(float td, float a) { return NULL; }
	Vec3 getFogColor(float td, float a) { return Vec3(0.09f, 0.07f, 0.12f); }

	bool isValidSpawn(int x, int z) { return false; }
	bool mayRespawn() { return false; }

	float getAmbientLight() { return 0.35f; }
protected:
	void updateLightRamp() {
		float ambientLight = 0.45f;
		for (int i = 0; i <= 15; i++) {
			float v = (1 - i / 16.0f);
			brightnessRamp[i] = ((1 - v) / (v * 3 + 1)) * (1 - ambientLight) + ambientLight;
		}
	}
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_DIMENSION__EndDimension_H__*/
