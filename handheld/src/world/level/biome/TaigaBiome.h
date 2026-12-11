#ifndef NET_MINECRAFT_WORLD_LEVEL_BIOME__TaigaBiome_H__
#define NET_MINECRAFT_WORLD_LEVEL_BIOME__TaigaBiome_H__

//package net.minecraft.world.level.biome;

#include "Biome.h"
#include "../../entity/EntityTypes.h"
#include "../../../util/Random.h"
#include "../levelgen/feature/PineFeature.h"
#include "../levelgen/feature/SpruceFeature.h"

class TaigaBiome: public Biome
{
public:
    TaigaBiome() {
        // wolves, in packs
        _friendlies.insert(_friendlies.end(), MobSpawnerData(MobTypes::Wolf, 2, 4, 4));
    }
    Feature* getTreeFeature(Random* random) {
        if (random->nextInt(3) == 0) {
            return new PineFeature();
        }
        return new SpruceFeature();
    }
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_BIOME__TaigaBiome_H__*/
