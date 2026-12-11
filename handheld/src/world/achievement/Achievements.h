#ifndef NET_MINECRAFT_WORLD_ACHIEVEMENT__Achievements_H__
#define NET_MINECRAFT_WORLD_ACHIEVEMENT__Achievements_H__

// Achievements, like Java Edition's old ones: a tree of them per dimension
// (the Overworld, the Nether, the End), each needing the one before it.
// The server (or a single-player game) unlocks them: every second it looks
// at what the player carries and where they are, and it hears about kills.
// An unlock goes in the player's save (Player::achievements) and is
// announced to everyone in chat; a player online gets the list sent along.

#include <string>
#include <vector>
#include <stdint.h>

class Player;
class Mob;

struct Achievement
{
	std::string key;        // saved by this, so the list can grow
	std::string name;
	std::string description;
	int tab;                // Achievements::OVERWORLD / NETHER / END
	int x, y;               // on the tab's map, in 24px cells
	int parent;             // index of the one it needs, -1: none
	int iconId, iconAux;
};

// Statistics (the Statistics screen), kept by the server like achievements
namespace PlayerStats {
	enum { PLAY_TIME, WALK_CM, BLOCKS_MINED, MOB_KILLS, DEATHS, NUM };
	const char* key(int stat);        // saved as
	const char* name(int stat);       // shown as
	std::string format(int stat, int value);
	std::string save(const int* stats);
	void load(int* stats, const std::string& saved);
}

class Achievements
{
public:
	enum { OVERWORLD, NETHER, END, NUM_TABS };

	static const std::vector<Achievement>& all();
	static int indexOf(const std::string& key);

	static bool has(const Player* player, int index);
	// Can it be got yet? (its parent's been got, or it has none)
	static bool available(const Player* player, int index);

	// Server side: look at what the player has and where they are
	static void check(Player* player);
	// Server side: the player killed this
	static void onKill(Player* player, Mob* victim);
	// Server side: unlock it (if they haven't got it), and say so
	static void award(Player* player, int index);

	// A client asking (AchievementsPacket the other way): this one only it
	// can know about (opening the inventory), or REQUEST: send me my list
	static const uint64_t REQUEST = ~(uint64_t)0;
	static const char* CLIENT_ACHIEVEMENT;   // "openInventory"

	// The game's: tell everyone about an unlock (chat, the owner's list)
	static void (*announce)(Player* player, int index);

	// Saved as the keys, comma-separated
	static std::string save(uint64_t bits);
	static uint64_t load(const std::string& saved);
};

#endif /*NET_MINECRAFT_WORLD_ACHIEVEMENT__Achievements_H__*/
