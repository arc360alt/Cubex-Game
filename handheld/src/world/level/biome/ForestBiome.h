#ifndef NET_MINECRAFT_WORLD_LEVEL_BIOME__ForestBiome_H__
#define NET_MINECRAFT_WORLD_LEVEL_BIOME__ForestBiome_H__

//package net.minecraft.world.level.biome;

#include "Biome.h"
#include "../../entity/EntityTypes.h"
#include "../levelgen/feature/TreeFeature.h"
#include "../levelgen/feature/BirchFeature.h"

class ForestBiome: public Biome
{
public:
    ForestBiome() {
        // wolves, in packs
        _friendlies.insert(_friendlies.end(), MobSpawnerData(MobTypes::Wolf, 2, 4, 4));
    }
    Feature* getTreeFeature(Random* random) {
        if (random->nextInt(5) == 0) {
            return new BirchFeature();
        }
        if (random->nextInt(3) == 0) {
            //return new BasicTree();
        }
        return new TreeFeature(false);
    }
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_BIOME__ForestBiome_H__*/
