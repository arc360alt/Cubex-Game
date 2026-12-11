#include "Villager.h"
#include "../player/Player.h"
#include "../player/Inventory.h"
#include "../../item/Item.h"
#include "../../../util/Random.h"
#include "../../level/Level.h"
#include "../../level/tile/Tile.h"
#include "../../../nbt/CompoundTag.h"
#include "../../../util/Mth.h"
#include <cstdio>

Villager::Villager(Level* level)
:	super(level),
	hasHome(false), homeX(0), homeY(0), homeZ(0)
{
	entityRendererId = ER_VILLAGER_RENDERER;
	textureName = "mob/villager_0.png";
	setSize(0.6f, 1.95f);
	runSpeed = 0.5f;
	entityData.define(DATA_PROFESSION, (SynchedEntityData::TypeChar)random.nextInt(NUM_PROFESSIONS));
	entityData.define(DATA_TRADE_SEED, (SynchedEntityData::TypeInt)(random.nextInt(1 << 30)));
}

int Villager::getEntityTypeId() const { return MobTypes::Villager; }
int Villager::getMaxHealth() { return 20; }

int Villager::getProfession()
{
	int p = entityData.getByte(DATA_PROFESSION);
	return (p < 0 || p >= NUM_PROFESSIONS) ? 0 : p;
}

void Villager::setProfession(int p) { entityData.set(DATA_PROFESSION, (SynchedEntityData::TypeChar)p); }

std::string Villager::getTexture()
{
	char buf[32];
	sprintf(buf, "mob/villager_%d.png", getProfession());
	return buf;
}

void Villager::setHome(int x, int y, int z)
{
	hasHome = true;
	homeX = x; homeY = y; homeZ = z;
}

// somewhere near home, and the village's paths more than anywhere
float Villager::getWalkTargetValue(int x, int y, int z)
{
	float v = super::getWalkTargetValue(x, y, z);
	if (hasHome) {
		const float dx = (float)(x - homeX), dz = (float)(z - homeZ);
		const float d = Mth::sqrt(dx * dx + dz * dz);
		if (d > 24) v -= (d - 24);
	}
	if (level->getTile(x, y - 1, z) == Tile::gravel->id) v += 2;
	return v;
}

void Villager::addAdditonalSaveData(CompoundTag* tag)
{
	super::addAdditonalSaveData(tag);
	tag->putInt("Profession", getProfession());
	tag->putInt("TradeSeed", entityData.getInt(DATA_TRADE_SEED));
	if (hasHome) {
		tag->putInt("HomeX", homeX);
		tag->putInt("HomeY", homeY);
		tag->putInt("HomeZ", homeZ);
	}
}

void Villager::readAdditionalSaveData(CompoundTag* tag)
{
	super::readAdditionalSaveData(tag);
	setProfession(tag->getInt("Profession"));
	if (tag->contains("TradeSeed")) entityData.set(DATA_TRADE_SEED, (SynchedEntityData::TypeInt)tag->getInt("TradeSeed"));
	if (tag->contains("HomeX")) setHome(tag->getInt("HomeX"), tag->getInt("HomeY"), tag->getInt("HomeZ"));
}

const char* Villager::getProfessionName()
{
	static const char* names[NUM_PROFESSIONS] = { "Farmer", "Librarian", "Priest", "Smith", "Butcher" };
	return names[getProfession()];
}

// ---- trading -----------------------------------------------------------

void (*Villager::openTrading)(Player* player, Villager* villager) = NULL;

namespace {
	// A possible trade: `count` of what's bought or sold is lo..hi.
	// sell: we give emeralds for it; else it costs `price` emeralds.
	struct TradeDef { int id; int aux; int lo, hi; bool sell; int price; };
	ItemInstance make(int id, int count, int aux) {
		if (id < 256) return ItemInstance(Tile::tiles[id], count, aux);
		return ItemInstance(id, count, aux);
	}
}

std::vector<TradeOffer> Villager::getOffers()
{
	const int E = Item::emeraldGem->id;
	std::vector<TradeDef> pool;
	#define BUY(item, lo, hi)          { TradeDef d = { (item), 0, lo, hi, true, 1 }; pool.push_back(d); }
	#define SELL(item, lo, hi, price)  { TradeDef d = { (item), 0, lo, hi, false, price }; pool.push_back(d); }
	switch (getProfession()) {
	case FARMER:
		BUY(Item::wheat->id, 18, 22); BUY(Item::chicken_raw->id, 14, 18); BUY(Item::melon->id, 12, 16);
		SELL(Item::bread->id, 3, 5, 1); SELL(Item::apple->id, 5, 8, 1); SELL(Item::chicken_cooked->id, 6, 8, 1); SELL(Item::porkChop_cooked->id, 5, 7, 1);
		break;
	case LIBRARIAN:
		BUY(Item::paper->id, 24, 36); BUY(Item::book->id, 11, 13);
		SELL(Tile::bookshelf->id, 1, 1, 3); SELL(Item::compass->id, 1, 1, 6); SELL(Item::clock->id, 1, 1, 6); SELL(Tile::glass->id, 4, 6, 1);
		break;
	case PRIEST:
		BUY(Item::enderPearl->id, 2, 3); BUY(Item::yellowDust->id, 8, 12);
		SELL(Item::redStone->id, 2, 4, 1); SELL(Tile::lightGem->id, 2, 3, 1); SELL(Item::slimeBall->id, 2, 3, 1); SELL(Item::eyeOfEnder->id, 1, 1, 7);
		break;
	case SMITH:
		BUY(Item::coal->id, 16, 24); BUY(Item::ironIngot->id, 7, 9); BUY(Item::goldIngot->id, 7, 9);
		SELL(Item::sword_iron->id, 1, 1, 6); SELL(Item::pickAxe_iron->id, 1, 1, 7); SELL(Item::chestplate_chain->id, 1, 1, 6); SELL(Item::helmet_chain->id, 1, 1, 3);
		break;
	default:   // butcher
		BUY(Item::porkChop_raw->id, 14, 18); BUY(Item::beef_raw->id, 14, 18); BUY(Item::coal->id, 16, 24);
		SELL(Item::porkChop_cooked->id, 5, 7, 1); SELL(Item::beef_cooked->id, 5, 7, 1); SELL(Item::leather->id, 4, 6, 1);
		break;
	}
	#undef BUY
	#undef SELL

	// two things it buys and two it sells, picked by its seed
	Random rnd(entityData.getInt(DATA_TRADE_SEED));
	std::vector<TradeDef> buys, sells;
	for (size_t i = 0; i < pool.size(); ++i) (pool[i].sell ? buys : sells).push_back(pool[i]);
	std::vector<TradeOffer> offers;
	for (int pass = 0; pass < 2; ++pass) {
		std::vector<TradeDef>& from = pass == 0 ? buys : sells;
		for (int k = 0; k < 2 && !from.empty(); ++k) {
			const int i = rnd.nextInt((int)from.size());
			const TradeDef d = from[i];
			from.erase(from.begin() + i);
			const int count = d.lo + rnd.nextInt(d.hi - d.lo + 1);
			TradeOffer o;
			if (d.sell) {
				o.cost = make(d.id, count, d.aux);
				o.result = ItemInstance(E, 1, 0);
			} else {
				o.cost = ItemInstance(E, d.price, 0);
				o.result = make(d.id, count, d.aux);
			}
			offers.push_back(o);
		}
	}
	return offers;
}

static int countOf(Player* player, const ItemInstance& want)
{
	Inventory* inv = player->inventory;
	int n = 0;
	for (int i = 0; i < inv->getContainerSize(); ++i) {
		ItemInstance* it = inv->getItem(i);
		if (it && it->id == want.id && it->getAuxValue() == want.getAuxValue()) n += it->count;
	}
	return n;
}

bool Villager::canAfford(Player* player, const TradeOffer& offer)
{
	if (player->abilities.instabuild) return true;
	if (countOf(player, offer.cost) < offer.cost.count) return false;
	if (!offer.cost2.isNull() && countOf(player, offer.cost2) < offer.cost2.count) return false;
	return true;
}

bool Villager::trade(Player* player, const TradeOffer& offer)
{
	if (!canAfford(player, offer)) return false;
	if (!player->abilities.instabuild) {
		player->inventory->removeResource(offer.cost, true);
		if (!offer.cost2.isNull()) player->inventory->removeResource(offer.cost2, true);
	}
	ItemInstance* got = new ItemInstance(offer.result);
	if (!player->inventory->add(got) || got->count > 0)
		player->drop(new ItemInstance(*got), false);
	delete got;
	return true;
}

bool Villager::interact(Player* player)
{
	if (openTrading) openTrading(player, this);   // (it opens for the player at this machine only)
	return true;
}
