#ifndef NET_MINECRAFT_WORLD_ITEM__SpawnEggItem_H__
#define NET_MINECRAFT_WORLD_ITEM__SpawnEggItem_H__

// A spawn egg: one item, its aux value the mob type. There's one for every
// mob in MobFactory's list (but the dragon). Their icons aren't drawn by
// hand: the game paints each one from gui/spawn_egg.png in the colours of
// that mob's own texture, into free items.png slots (see paintIcons).

#include "Item.h"
#include <string>
#include <vector>

struct TextureData;

class SpawnEggItem : public Item
{
	typedef Item super;
public:
	static const int FIRST_ICON = 208;   // items.png slots 208-239 are free
	static const int MAX_EGGS = 32;

	SpawnEggItem(int id);
	int getIcon(int auxValue);
	std::string getNameOverride(const ItemInstance* instance) const;
	bool useOn(ItemInstance* instance, Player* player, Level* level, int x, int y, int z, int face, float clickX, float clickY, float clickZ);

	// the mob types with eggs, in icon order
	static const std::vector<int>& eggTypes();

	// (client) learn each mob's texture from a level's test mobs; true if
	// anything new was learnt (then items.png wants loading again)
	static bool learnTextures(Level* level);
	// (client) the mob textures learnt so far, by egg index ("" not yet)
	static std::vector<std::string> mobTextures;
};

#endif /*NET_MINECRAFT_WORLD_ITEM__SpawnEggItem_H__*/
