#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__DeepslateTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__DeepslateTile_H__

// Deepslate: the stone of the depths (the bottom 64 layers and a little
// above). Tougher than stone; breaks into cobbled deepslate, which smelts
// back into it.

#include "Tile.h"
#include "../material/Material.h"

class DeepslateTile : public Tile
{
public:
	DeepslateTile(int id, int texSide, int texTop)
	:	Tile(id, texSide, Material::stone), texTop(texTop) {}
	int getTexture(int face) { return face <= 1 ? texTop : tex; }
	int getTexture(int face, int data) { return getTexture(face); }
	int getResource(int data, Random* random) {
		return Tile::cobbledDeepslate ? Tile::cobbledDeepslate->id : id;
	}
private:
	int texTop;
};

class CobbledDeepslateTile : public Tile
{
public:
	CobbledDeepslateTile(int id, int tex) : Tile(id, tex, Material::stone) {}
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__DeepslateTile_H__*/
