#ifndef NET_MINECRAFT_WORLD_ITEM__EnderpearlItem_H__
#define NET_MINECRAFT_WORLD_ITEM__EnderpearlItem_H__

#include "Item.h"
#include "../entity/player/Player.h"
#include "../entity/projectile/ThrownEnderpearl.h"
#include "../level/Level.h"

class EnderpearlItem: public Item {
	typedef Item super;
public:
	EnderpearlItem(int id)
	:	super(id)
	{
		maxStackSize = 16;
	}

	ItemInstance* use(ItemInstance* instance, Level* level, Player* player) {
		if (!player->abilities.instabuild)
			instance->count--;
		level->playSound(player, "random.bow", 0.5f, 0.4f / (random.nextFloat() * 0.4f + 0.8f));
		if (!level->isClientSide) level->addEntity(new ThrownEnderpearl(level, player));
		return instance;
	}
};

#endif /*NET_MINECRAFT_WORLD_ITEM__EnderpearlItem_H__*/
