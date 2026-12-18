#ifndef NET_MINECRAFT_WORLD_LEVEL__FoliageColor_H__
#define NET_MINECRAFT_WORLD_LEVEL__FoliageColor_H__

//package net.minecraft.world.level;

#include "LevelSource.h"

class FoliageColor
{
public:
    // Grass and leaf colours from the climate, as Java's colour maps did:
    // a mix of a cold colour (blue-green), a dry one (yellow-olive) and a
    // lush one (bright green). Climate changes smoothly, so colours blend
    // across biome edges by themselves.
    static int fromClimate(float temp, float rain, int cold, int dry, int lush) {
        if (temp < 0) temp = 0; if (temp > 1) temp = 1;
        if (rain < 0) rain = 0; if (rain > 1) rain = 1;
        const float wc = 1 - temp, wd = temp * (1 - rain), wl = temp * rain;
        int out = 0;
        for (int s = 16; s >= 0; s -= 8) {
            const float c = ((cold >> s) & 255) * wc + ((dry >> s) & 255) * wd + ((lush >> s) & 255) * wl;
            out |= ((int)(c + 0.5f) & 255) << s;
        }
        return out;
    }
    static int grass(float temp, float rain)   { return fromClimate(temp, rain, 0x80B497, 0xBFB755, 0x47CD33); }
    static int foliage(float temp, float rain) { return fromClimate(temp, rain, 0x60A17B, 0xAEA42A, 0x1ABF00); }

    // at a block (the last column looked up is remembered: a column's grass,
    // tall grass and leaves all ask for the same one)
    static bool climateAt(LevelSource* level, int x, int z, float& temp, float& rain) {
        static thread_local int lx = 0x7fffffff, lz = 0x7fffffff;
        static thread_local LevelSource* ll = 0;
        static thread_local float lt = 0.8f, lr = 0.4f;
        static thread_local bool lok = false;
        if (x != lx || z != lz || level != ll) {
            lx = x; lz = z; ll = level;
            lok = level && level->getClimate(x, z, lt, lr);
        }
        temp = lt; rain = lr;
        return lok;
    }
    static int grassAt(LevelSource* level, int x, int z) {
        float t, r;
        return climateAt(level, x, z, t, r) ? grass(t, r) : 0x91BD59;
    }
    static int foliageAt(LevelSource* level, int x, int z) {
        float t, r;
        return climateAt(level, x, z, t, r) ? foliage(t, r) : getDefaultColor();
    }

//     static void init(int[] pixels) {
//         FoliageColor::pixels = pixels;
//     }
// 
//     static int get(float temp, float rain) {
//         rain *= temp;
//         int x = (int) ((1 - temp) * 255);
//         int y = (int) ((1 - rain) * 255);
//         return pixels[y << 8 | x];
//     }

    static int getEvergreenColor() {
        return 0x619961;
    }

    static int getBirchColor() {
        return 0x80a755;
    }

    static int getDefaultColor() {
        return 0x48b518;
    }

private:
    //static int pixels[256*256];
};

#endif /*NET_MINECRAFT_WORLD_LEVEL__FoliageColor_H__*/
