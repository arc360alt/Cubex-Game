#include "Achievements.h"
#include "../entity/player/Player.h"
#include "../entity/player/Inventory.h"
#include "../entity/Mob.h"
#include "../entity/EntityTypes.h"
#include "../item/Item.h"
#include "../item/ItemInstance.h"
#include "../level/Level.h"
#include "../level/tile/Tile.h"
#include "../level/dimension/Dimension.h"
#include <cstdio>
#include <cstdlib>

void (*Achievements::announce)(Player* player, int index) = NULL;
const char* Achievements::CLIENT_ACHIEVEMENT = "openInventory";

// The trees. (Built the first time they're asked for: the items and tiles
// they show have to exist by then.)
const std::vector<Achievement>& Achievements::all()
{
	static std::vector<Achievement> list;
	if (!list.empty() || !Tile::treeTrunk || !Item::pickAxe_wood) return list;

	struct Def { const char* key; const char* name; const char* desc; int tab, x, y; const char* parent; int icon, aux; };
	const Def defs[] = {
		// The Overworld
		{ "openInventory",     "Taking Inventory",   "Press 'E' to open your inventory",                   OVERWORLD, -2, -1, NULL,               Item::book ? Item::book->id : Tile::bookshelf->id, 0 },
		{ "mineWood",          "Getting Wood",       "Punch a tree until a block of wood pops out",        OVERWORLD,  0,  0, "openInventory",    Tile::treeTrunk->id, 0 },
		{ "buildWorkBench",    "Benchmarking",       "Craft a workbench with four blocks of planks",       OVERWORLD,  2,  1, "mineWood",         Tile::workBench->id, 0 },
		{ "buildPickaxe",      "Time to Mine!",      "Use planks and sticks to make a pickaxe",            OVERWORLD,  4,  2, "buildWorkBench",   Item::pickAxe_wood->id, 0 },
		{ "buildFurnace",      "Hot Topic",          "Construct a furnace out of eight cobblestone blocks", OVERWORLD,  3,  4, "buildPickaxe",     Tile::furnace->id, 0 },
		{ "acquireIron",       "Acquire Hardware",   "Smelt an iron ingot",                                OVERWORLD,  1,  4, "buildFurnace",     Item::ironIngot->id, 0 },
		{ "diamonds",          "DIAMONDS!",          "Acquire diamonds with your iron tools",              OVERWORLD, -1,  5, "acquireIron",      Item::emerald->id, 0 },
		{ "buildBetterPickaxe","Getting an Upgrade", "Construct a better pickaxe",                         OVERWORLD,  6,  2, "buildPickaxe",     Item::pickAxe_stone->id, 0 },
		{ "buildHoe",          "Time to Farm!",      "Use planks and sticks to make a hoe",                OVERWORLD,  2, -3, "buildWorkBench",   Item::hoe_wood->id, 0 },
		{ "makeBread",         "Bake Bread",         "Turn wheat into bread",                              OVERWORLD, -1, -3, "buildHoe",         Item::bread->id, 0 },
		{ "buildSword",        "Time to Strike!",    "Use planks and sticks to make a sword",              OVERWORLD,  6, -1, "buildWorkBench",   Item::sword_wood->id, 0 },
		{ "killEnemy",         "Monster Hunter",     "Attack and destroy a monster",                       OVERWORLD,  8, -1, "buildSword",       Item::bone->id, 0 },
		{ "killCow",           "Cow Tipper",         "Harvest some leather",                               OVERWORLD,  7, -3, "buildSword",       Item::leather->id, 0 },
		{ "obsidian",          "Ice Bucket Challenge","Get a block of obsidian",                           OVERWORLD,  1,  7, "diamonds",         Tile::obsidian->id, 0 },
		// The Nether
		{ "enterNether",       "We Need to Go Deeper","Build, light and enter a Nether Portal",            NETHER,     0,  0, NULL,               Tile::obsidian->id, 0 },
		{ "netherBrick",       "Hot Bricks",         "Smelt netherrack into a Nether Brick",               NETHER,     2, -2, "enterNether",      Item::netherbrick->id, 0 },
		{ "netherQuartz",      "Quartz Collector",   "Mine some Nether Quartz",                            NETHER,     3,  0, "enterNether",      Item::netherQuartz->id, 0 },
		{ "blazeRod",          "Into Fire",          "Relieve a Blaze of its rod",                         NETHER,     2,  2, "enterNether",      Item::blazeRod->id, 0 },
		{ "blazePowder",       "Hot Stuff",          "Turn a blaze rod into blaze powder",                 NETHER,     4,  3, "blazeRod",         Item::blazePowder->id, 0 },
		// The End
		{ "enderPearl",        "Pearl of the End",   "Find an Ender Pearl",                                END,        0,  0, NULL,               Item::enderPearl->id, 0 },
		{ "eyeOfEnder",        "Eye Spy",            "Make an Eye of Ender",                               END,        2,  1, "enderPearl",       Item::eyeOfEnder->id, 0 },
		{ "enterEnd",          "The End?",           "Enter the End",                                      END,        4,  0, "eyeOfEnder",       Tile::endStone->id, 0 },
		{ "killDragon",        "The End.",           "Kill the Ender Dragon",                              END,        6,  1, "enterEnd",         Tile::dragonEgg->id, 0 },
		{ "dragonEgg",         "The Next Generation","Hold the Dragon Egg",                                END,        8,  0, "killDragon",       Tile::dragonEgg->id, 0 },
	};
	const int n = sizeof(defs) / sizeof(defs[0]);
	for (int i = 0; i < n; ++i) {
		Achievement a;
		a.key = defs[i].key; a.name = defs[i].name; a.description = defs[i].desc;
		a.tab = defs[i].tab; a.x = defs[i].x; a.y = defs[i].y;
		a.parent = -1;
		a.iconId = defs[i].icon; a.iconAux = defs[i].aux;
		list.push_back(a);
	}
	for (int i = 0; i < n; ++i)
		if (defs[i].parent) list[i].parent = indexOf(defs[i].parent);
	return list;
}

int Achievements::indexOf(const std::string& key)
{
	const std::vector<Achievement>& l = all();
	for (size_t i = 0; i < l.size(); ++i)
		if (l[i].key == key) return (int)i;
	return -1;
}

bool Achievements::has(const Player* player, int index)
{
	return player && index >= 0 && index < 64 && (player->achievements & ((uint64_t)1 << index)) != 0;
}

bool Achievements::available(const Player* player, int index)
{
	const std::vector<Achievement>& l = all();
	if (index < 0 || index >= (int)l.size()) return false;
	return l[index].parent < 0 || has(player, l[index].parent);
}

void Achievements::award(Player* player, int index)
{
	if (!player || index < 0 || index >= (int)all().size() || has(player, index)) return;
	if (!available(player, index)) return;   // (as Java: in order)
	player->achievements |= ((uint64_t)1 << index);
	if (announce) announce(player, index);
}

static void awardKey(Player* player, const char* key)
{
	Achievements::award(player, Achievements::indexOf(key));
}

static bool carries(Player* player, int id)
{
	Inventory* inv = player->inventory;
	if (!inv) return false;
	for (int i = 0; i < inv->getContainerSize(); ++i) {
		ItemInstance* it = inv->getItem(i);
		if (it && !it->isNull() && it->count > 0 && it->id == id) return true;
	}
	return false;
}

void Achievements::check(Player* player)
{
	if (!player || !player->level || player->level->isClientSide) return;
	// (creative hands you everything: no achievements there)
	if (player->abilities.instabuild) return;
	if (all().empty()) return;

	// (several passes, so a chain that's all there unlocks in one go)
	for (int pass = 0; pass < 3; ++pass) {
		if (carries(player, Tile::treeTrunk->id))     awardKey(player, "mineWood");
		if (carries(player, Tile::workBench->id))     awardKey(player, "buildWorkBench");
		if (carries(player, Item::pickAxe_wood->id))  awardKey(player, "buildPickaxe");
		if (carries(player, Tile::furnace->id))       awardKey(player, "buildFurnace");
		if (carries(player, Item::ironIngot->id))     awardKey(player, "acquireIron");
		if (carries(player, Item::emerald->id))       awardKey(player, "diamonds");
		if (carries(player, Item::pickAxe_stone->id) || carries(player, Item::pickAxe_iron->id) || carries(player, Item::pickAxe_emerald->id))
			awardKey(player, "buildBetterPickaxe");
		if (carries(player, Item::hoe_wood->id))      awardKey(player, "buildHoe");
		if (carries(player, Item::bread->id))         awardKey(player, "makeBread");
		if (carries(player, Item::sword_wood->id))    awardKey(player, "buildSword");
		if (carries(player, Item::leather->id))       awardKey(player, "killCow");
		if (carries(player, Tile::obsidian->id))      awardKey(player, "obsidian");

		if (player->dimension == Dimension::NETHER)   awardKey(player, "enterNether");
		if (carries(player, Item::netherbrick->id))   awardKey(player, "netherBrick");
		if (carries(player, Item::netherQuartz->id))  awardKey(player, "netherQuartz");
		if (carries(player, Item::blazeRod->id))      awardKey(player, "blazeRod");
		if (carries(player, Item::blazePowder->id))   awardKey(player, "blazePowder");

		if (carries(player, Item::enderPearl->id))    awardKey(player, "enderPearl");
		if (carries(player, Item::eyeOfEnder->id))    awardKey(player, "eyeOfEnder");
		if (player->dimension == Dimension::END)      awardKey(player, "enterEnd");
		if (carries(player, Tile::dragonEgg->id))     awardKey(player, "dragonEgg");
	}
}

void Achievements::onKill(Player* player, Mob* victim)
{
	if (!player || !victim || !player->level || player->level->isClientSide) return;
	if (player->abilities.instabuild) return;
	if (victim->getEntityTypeId() == MobTypes::EnderDragon) awardKey(player, "killDragon");
	if (victim->getCreatureBaseType() == MobTypes::BaseEnemy) awardKey(player, "killEnemy");
}

std::string Achievements::save(uint64_t bits)
{
	std::string out;
	const std::vector<Achievement>& l = all();
	for (size_t i = 0; i < l.size() && i < 64; ++i) {
		if (!(bits & ((uint64_t)1 << i))) continue;
		if (!out.empty()) out += ",";
		out += l[i].key;
	}
	return out;
}

uint64_t Achievements::load(const std::string& saved)
{
	uint64_t bits = 0;
	size_t start = 0;
	while (start < saved.size()) {
		size_t end = saved.find(',', start);
		if (end == std::string::npos) end = saved.size();
		const int i = indexOf(saved.substr(start, end - start));
		if (i >= 0 && i < 64) bits |= ((uint64_t)1 << i);
		start = end + 1;
	}
	return bits;
}

// Statistics
namespace PlayerStats {
	static const char* KEYS[NUM]  = { "playTime", "walkCm", "blocksMined", "mobKills", "deaths" };
	static const char* NAMES[NUM] = { "Time Played", "Distance Walked", "Blocks Mined", "Mobs Killed", "Deaths" };

	const char* key(int stat)  { return stat >= 0 && stat < NUM ? KEYS[stat] : ""; }
	const char* name(int stat) { return stat >= 0 && stat < NUM ? NAMES[stat] : ""; }

	std::string format(int stat, int value) {
		char buf[48];
		if (stat == PLAY_TIME) {
			const double minutes = value / 20.0 / 60.0;
			if (minutes < 60) sprintf(buf, "%.1f m", minutes);
			else if (minutes < 60 * 24) sprintf(buf, "%.2f h", minutes / 60);
			else sprintf(buf, "%.2f d", minutes / 60 / 24);
		} else if (stat == WALK_CM) {
			if (value < 100000) sprintf(buf, "%.2f m", value / 100.0);
			else sprintf(buf, "%.2f km", value / 100000.0);
		} else {
			sprintf(buf, "%d", value);
		}
		return buf;
	}

	std::string save(const int* stats) {
		std::string out;
		char buf[32];
		for (int i = 0; i < NUM; ++i) {
			sprintf(buf, "%d", stats[i]);
			out += std::string(i ? "," : "") + KEYS[i] + "=" + buf;
		}
		return out;
	}

	void load(int* stats, const std::string& saved) {
		size_t start = 0;
		while (start < saved.size()) {
			size_t end = saved.find(',', start);
			if (end == std::string::npos) end = saved.size();
			const std::string kv = saved.substr(start, end - start);
			const size_t eq = kv.find('=');
			if (eq != std::string::npos)
				for (int i = 0; i < NUM; ++i)
					if (kv.substr(0, eq) == KEYS[i]) stats[i] = atoi(kv.c_str() + eq + 1);
			start = end + 1;
		}
	}
}
