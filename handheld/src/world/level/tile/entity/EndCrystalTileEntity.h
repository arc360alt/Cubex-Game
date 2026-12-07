#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE_ENTITY__EndCrystalTileEntity_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE_ENTITY__EndCrystalTileEntity_H__

#include "TileEntity.h"

// Lets an end crystal block be drawn as a floating, spinning crystal
// (EndCrystalRenderer). It has no state of its own, but is saved so the
// crystal still shows after the world is reloaded.
class EndCrystalTileEntity: public TileEntity
{
	typedef TileEntity super;
public:
	EndCrystalTileEntity()
	:	super(TileEntityType::EndCrystal)
	{
		rendererId = TR_ENDCRYSTAL_RENDERER;
	}

	bool shouldSave() { return true; }
};

#endif /*NET_MINECRAFT_WORLD_LEVEL_TILE_ENTITY__EndCrystalTileEntity_H__*/
