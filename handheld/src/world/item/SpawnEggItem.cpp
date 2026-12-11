#include "SpawnEggItem.h"
#include "ItemInstance.h"
#include "../entity/MobFactory.h"
#include "../entity/player/Player.h"
#include "../level/Level.h"
#include "../Facing.h"

std::vector<std::string> SpawnEggItem::mobTextures;

SpawnEggItem::SpawnEggItem(int id) : Item(id)
{
	setStackedByData(true);
	setIcon(FIRST_ICON % 16, FIRST_ICON / 16);
}

const std::vector<int>& SpawnEggItem::eggTypes()
{
	static std::vector<int> types;
	if (types.empty()) {
		for (int i = 0; i < MobFactory::getMobTypeCount() && (int)types.size() < MAX_EGGS; ++i) {
			const int t = MobFactory::getMobType(i);
			if (t == MobTypes::EnderDragon) continue;   // (the dragon belongs in the End)
			types.push_back(t);
		}
	}
	return types;
}

int SpawnEggItem::getIcon(int auxValue)
{
	const std::vector<int>& types = eggTypes();
	for (size_t i = 0; i < types.size(); ++i)
		if (types[i] == auxValue) return FIRST_ICON + (int)i;
	return FIRST_ICON;
}

std::string SpawnEggItem::getNameOverride(const ItemInstance* instance) const
{
	return "Spawn " + MobFactory::getMobName(instance ? instance->getAuxValue() : 0);
}

bool SpawnEggItem::useOn(ItemInstance* instance, Player* player, Level* level, int x, int y, int z, int face, float clickX, float clickY, float clickZ)
{
	if (level->isClientSide) return true;
	x += Facing::STEP_X[face];
	y += Facing::STEP_Y[face];
	z += Facing::STEP_Z[face];
	Mob* mob = MobFactory::CreateMob(instance->getAuxValue(), level);
	if (!mob) return false;
	mob->moveTo(x + 0.5f, (float)y, z + 0.5f, level->random.nextFloat() * 360, 0);
	level->addEntity(mob);
	if (!player || !player->abilities.instabuild) instance->count--;
	return true;
}

bool SpawnEggItem::learnTextures(Level* level)
{
	if (!level) return false;
	const std::vector<int>& types = eggTypes();
	if (mobTextures.size() < types.size()) mobTextures.resize(types.size());
	bool learnt = false;
	for (size_t i = 0; i < types.size(); ++i) {
		if (!mobTextures[i].empty()) continue;
		Mob* mob = MobFactory::getStaticTestMob(types[i], level);
		if (!mob) continue;
		mobTextures[i] = mob->getTexture();
		learnt = true;
	}
	return learnt;
}
