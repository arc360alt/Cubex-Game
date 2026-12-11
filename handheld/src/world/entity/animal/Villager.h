#ifndef NET_MINECRAFT_WORLD_ENTITY_ANIMAL__Villager_H__
#define NET_MINECRAFT_WORLD_ENTITY_ANIMAL__Villager_H__

// Villagers: live in villages (they're there when a village is made),
// wander about it, and keep close to home. Five trades, each its own look:
// farmer, librarian, priest, smith, butcher.

#include "Animal.h"
#include "../../item/ItemInstance.h"
#include <vector>

class Player;

// One trade: give `cost` (and `cost2`, if it isn't empty), get `result`.
struct TradeOffer {
	ItemInstance cost, cost2, result;
};

class Villager : public Animal
{
	typedef Animal super;
	static const int DATA_PROFESSION = 16;
	static const int DATA_TRADE_SEED = 17;
public:
	enum { FARMER, LIBRARIAN, PRIEST, SMITH, BUTCHER, NUM_PROFESSIONS };

	Villager(Level* level);
	int getEntityTypeId() const;
	int getMaxHealth();
	std::string getTexture();

	int getProfession();
	void setProfession(int p);
	void setHome(int x, int y, int z);
	const char* getProfessionName();

	// Trading: what it offers (the same on every machine: from its trade,
	// and a number it's born with), and using it opens the trading screen.
	std::vector<TradeOffer> getOffers();
	bool interact(Player* player);
	static void (*openTrading)(Player* player, Villager* villager);   // (the game's)
	// Can the player pay for it? Take the cost, give the result (true: done)
	static bool canAfford(Player* player, const TradeOffer& offer);
	static bool trade(Player* player, const TradeOffer& offer);

	void addAdditonalSaveData(CompoundTag* tag);
	void readAdditionalSaveData(CompoundTag* tag);

	bool canSpawn() { return true; }

protected:
	bool removeWhenFarAway() { return false; }
	float getWalkTargetValue(int x, int y, int z);
	int getDeathLoot() { return 0; }
	const char* getAmbientSound() { return NULL; }

private:
	bool hasHome;
	int homeX, homeY, homeZ;
};

#endif /*NET_MINECRAFT_WORLD_ENTITY_ANIMAL__Villager_H__*/
