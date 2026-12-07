#ifndef NET_MINECRAFT_WORLD_ITEM__EnderEyeItem_H__
#define NET_MINECRAFT_WORLD_ITEM__EnderEyeItem_H__

// Eye of ender: throw it and it floats off towards the nearest stronghold.

#include "Item.h"
#include "../entity/player/Player.h"
#include "../entity/projectile/EyeOfEnderSignal.h"
#include "../level/Level.h"
#include "../level/chunk/ChunkSource.h"
#include "../level/tile/EndPortalFrameTile.h"

class EnderEyeItem: public Item {
	typedef Item super;
public:
	EnderEyeItem(int id)
	:	super(id)
	{
		maxStackSize = 64;
	}

	// put the eye into an empty end portal frame
	bool useOn(ItemInstance* instance, Player* player, Level* level, int x, int y, int z, int face, float clickX, float clickY, float clickZ) {
		if (!Tile::endPortalFrame || level->getTile(x, y, z) != Tile::endPortalFrame->id) return false;
		int data = level->getData(x, y, z);
		if (data & EndPortalFrameTile::EYE_BIT) return false;
		if (level->isClientSide) return true;
		level->setData(x, y, z, data | EndPortalFrameTile::EYE_BIT);
		level->setTilesDirty(x, y, z, x, y, z);
		if (player && !player->abilities.instabuild)
			instance->count--;
		for (int i = 0; i < 12; ++i)
			level->addParticle(PARTICLETYPE(smoke), x + 0.2f + random.nextFloat() * 0.6f, y + 0.85f, z + 0.2f + random.nextFloat() * 0.6f, 0, 0, 0);
		EndPortalFrameTile::tryOpenPortal(level, x, y, z);
		return true;
	}

	ItemInstance* use(ItemInstance* instance, Level* level, Player* player) {
		if (level->isClientSide) return instance;
		ChunkSource* source = level->getChunkSource();
		int sx, sy, sz;
		if (!source || !source->findNearestStructure(ChunkSource::STRUCTURE_STRONGHOLD,
				(int)player->x, (int)player->z, 100000, sx, sy, sz)) {
			player->displayClientMessage("The eye doesn't react here.");
			return instance;
		}

		EyeOfEnderSignal* eye = new EyeOfEnderSignal(level, player->x, player->y + 1.62f - player->heightOffset, player->z);
		eye->signalTo((float)sx + 0.5f, sy, (float)sz + 0.5f);
		level->addEntity(eye);
		level->playSound(player, "random.bow", 0.5f, 0.4f / (random.nextFloat() * 0.4f + 0.8f));
		if (!player->abilities.instabuild)
			instance->count--;
		return instance;
	}
};

#endif /*NET_MINECRAFT_WORLD_ITEM__EnderEyeItem_H__*/
