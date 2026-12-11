#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__AncientDebrisTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__AncientDebrisTile_H__

// Ancient debris: a rare, very tough block deep in the nether. It drops
// itself; smelt it for netherite scrap. Needs a diamond pickaxe or better.

#include "Tile.h"
#include "../material/Material.h"

class AncientDebrisTile : public Tile
{
public:
	AncientDebrisTile(int id, int texSide, int texTop)
	:	Tile(id, texSide, Material::stone), texTop(texTop) {}
	int getTexture(int face) { return face <= 1 ? texTop : tex; }
	int getTexture(int face, int data) { return getTexture(face); }
private:
	int texTop;
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE__AncientDebrisTile_H__*/
