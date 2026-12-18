
#include "ServerSideNetworkHandler.h"
#include "../world/level/Level.h"
#include "../world/level/storage/LevelStorage.h"
#include "../world/level/chunk/ChunkSource.h"
#include "../world/entity/player/Player.h"
#include "../world/entity/player/Inventory.h"
#include "../world/Container.h"
#include "../world/inventory/BaseContainerMenu.h"
#include "packet/PacketInclude.h"

#include "RakNetInstance.h"
#include "../client/Minecraft.h"
#include "../client/player/LocalPlayer.h"
#include "../client/gamemode/GameMode.h"
#include "../world/Difficulty.h"
#include "../world/level/LevelSettings.h"
#include "../raknet/RakPeerInterface.h"
#include "../raknet/PacketPriority.h"
#include "../raknet/GetTime.h"
#ifndef STANDALONE_SERVER
#include "../client/sound/SoundEngine.h"
#endif
#include "../server/ServerPlayer.h"
#include "../world/entity/item/FallingTile.h"
#include "../world/entity/item/ItemEntity.h"
#include "../world/entity/item/ExperienceOrb.h"
#include "../world/item/Item.h"
#include "../world/item/ItemInstance.h"
#include "../locale/I18n.h"
#include "../world/level/DimensionTravel.h"
#include "../world/level/dimension/Dimension.h"
#include "../server/ServerLevel.h"
#include "NetScope.h"
#ifdef STANDALONE_SERVER
#include "../server/AccountAuth.h"
#endif

#include <algorithm>
#include <cmath>
#include <cctype>
#include <sstream>

static const unsigned int PLAYER_AUTOSAVE_INTERVAL_MS = 10000;

#define TIMES(x) for(int itc ## __LINE__ = 0; itc ## __LINE__ < x; ++ itc ## __LINE__)

static std::string lowerString(const std::string& value)
{
	std::string lowered(value);
	std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](char ch) {
		return char(std::tolower((unsigned char)ch));
	});
	return lowered;
}

static std::vector<std::string> splitWords(const std::string& value)
{
	std::vector<std::string> words;
	std::stringstream stream(value);
	std::string word;
	while (stream >> word)
		words.push_back(word);
	return words;
}

static bool parseIntValue(const std::string& value, int& out)
{
	char extra = 0;
	return std::sscanf(value.c_str(), "%d%c", &out, &extra) == 1;
}

ServerSideNetworkHandler::ServerSideNetworkHandler(Minecraft* minecraft, IRakNetInstance* raknetInstance)
:	minecraft(minecraft),
	raknetInstance(raknetInstance),
	level(NULL),
	_netherLevel(NULL),
	_endLevel(NULL),
	_lastSessionCheckMs(0)
{
	allowIncomingConnections(false);
	rakPeer = raknetInstance->getPeer();
}

namespace {
	// Hears what happens in a dedicated server's nether or end level, and
	// hands it on to the network handler along with which level it was.
	class DimensionListener : public LevelListener
	{
	public:
		DimensionListener(ServerSideNetworkHandler* handler, Level* level) : handler(handler), level(level) {}
		void tileChanged(int x, int y, int z) { handler->tileChanged(level, x, y, z); }
		void tileBrightnessChanged(int x, int y, int z) {}
		void entityAdded(Entity* e) { handler->entityAdded(level, e); }
		void entityRemoved(Entity* e) { handler->entityRemoved(level, e); }
		void levelEvent(Player* source, int type, int x, int y, int z, int data) { handler->levelEvent(level, source, type, x, y, z, data); }
		void tileEvent(int x, int y, int z, int b0, int b1) { handler->tileEvent(level, x, y, z, b0, b1); }
	private:
		ServerSideNetworkHandler* handler;
		Level* level;
	};
}

ServerSideNetworkHandler::~ServerSideNetworkHandler()
{
	raknetInstance->setBroadcastFilter(NULL);
	if (level) {
		level->removeListener(this);
	}

	for (unsigned int i = 0; i < _pendingPlayers.size(); ++i)
		delete _pendingPlayers[i];

	Level* others[2] = { _netherLevel, _endLevel };
	for (int i = 0; i < 2; ++i) {
		if (!others[i]) continue;
		for (unsigned int j = 0; j < _dimensionListeners.size(); ++j)
			others[i]->removeListener(_dimensionListeners[j]);
		LevelStorage* storage = others[i]->getLevelStorage();
		delete others[i];
		delete storage;
	}
	for (unsigned int j = 0; j < _dimensionListeners.size(); ++j)
		delete _dimensionListeners[j];
}

void ServerSideNetworkHandler::tileChanged(int x, int y, int z)
{
	tileChanged(level, x, y, z);
}

void ServerSideNetworkHandler::tileChanged(Level* from, int x, int y, int z)
{
	// broadcast change event (to the players in that level)
	NetScope scope(scopeOf(from));
	UpdateBlockPacket packet(x, y, z, from->getTile(x, y, z), from->getData(x, y, z));
	RakNet::BitStream bitStream;
	packet.write(&bitStream);
	sendToScope(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, rakPeer->GetMyGUID());
}

Packet* ServerSideNetworkHandler::getAddPacketFromEntity( Entity* entity ) {
	if (entity->isMob() && !entity->isPlayer()) { //@fix: This code is duplicated. See if it can be unified.
		// (this used to need minecraft->player, which a dedicated server never
		// has: its clients never saw a single mob)
		return new AddMobPacket((Mob*)entity);
	}
	else if (entity->isPlayer()) {

	} else if (entity->isItemEntity()) {
		AddItemEntityPacket* packet = new AddItemEntityPacket((ItemEntity*)entity);
		entity->xd = packet->xa();
		entity->yd = packet->ya();
		entity->zd = packet->za();
		//LOGI("item-entity @ server: %f, %f, %f\n", e->xd, e->yd, e->zd);
		return packet;
	} else if(entity->isHangingEntity()) {
		return new AddPaintingPacket((Painting*) entity);
	} else {
        int type = entity->getEntityTypeId();
        int data = entity->getAuxData();

        if (EntityTypes::IdFallingTile == type) {
            FallingTile* ft = (FallingTile*) entity;
            data = -(ft->tile | (ft->data << 16));
        }

		//LOGI("Server: adding entity with %f, %f, %f\n", e->xd, e->yd, e->zd);
		AddEntityPacket* packet = new AddEntityPacket(entity, data);
		/*
		entity->xd = packet->xd;
		entity->yd = packet->yd;
		entity->zd = packet->zd;
		*/
		return packet;
	}
	return NULL;
}
void ServerSideNetworkHandler::entityAdded(Entity* e) {
	entityAdded(level, e);
}

void ServerSideNetworkHandler::entityAdded(Level* from, Entity* e) {
	NetScope scope(scopeOf(from));
	Packet* packet = getAddPacketFromEntity(e);
	if(packet != NULL) {
		if (e->isMob() && !e->isPlayer()) {
			redistributePacket(packet, rakPeer->GetMyGUID());
			delete packet;
		} else {
			raknetInstance->send(packet);
			// raknetInstance->send always deletes package
		}
		
	}
}

void ServerSideNetworkHandler::entityRemoved(Entity* e)
{
	entityRemoved(level, e);
}

void ServerSideNetworkHandler::entityRemoved(Level* from, Entity* e)
{
	NetScope scope(scopeOf(from));
	if (!e->isPlayer()) { //@fix: This code MIGHT be duplicated. See if it can be unified.
		RemoveEntityPacket packet(e->entityId);
		redistributePacket(&packet, rakPeer->GetMyGUID());
	} else { // Is a player
		RemovePlayerPacket packet((Player*) e);
		redistributePacket(&packet, rakPeer->GetMyGUID());
	}
}

void ServerSideNetworkHandler::redistributePacket(Packet* packet, const RakNet::RakNetGUID& fromPlayer)
{
	// broadcast the new player to all other players
	RakNet::BitStream bitStream;
	packet->write(&bitStream);
	sendToScope(&bitStream, packet->priority, packet->reliability, fromPlayer);
}

void ServerSideNetworkHandler::displayGameMessage(const std::string& message)
{
	NetScope scope(NetScope::ALL);   // whatever dimension it's about, everyone hears it
#ifndef STANDALONE_SERVER
	minecraft->gui.addMessage(message);
#else
	LOGI("%s\n", message.c_str());
#endif
	MessagePacket packet(message.c_str());
	raknetInstance->send(packet);
}

void ServerSideNetworkHandler::broadcastChatMessage(const std::string& message)
{
	NetScope scope(NetScope::ALL);
#ifndef STANDALONE_SERVER
	minecraft->gui.addMessage(message);
#endif
	ChatPacket packet(message, false);
	raknetInstance->send(packet);
}

std::set<std::string> ServerSideNetworkHandler::configOperatorUuids;

void ServerSideNetworkHandler::setConfigOperators(const std::string& list)
{
	configOperatorUuids.clear();
	std::string uuid;
	for (size_t i = 0; i <= list.size(); ++i) {
		const char c = i < list.size() ? list[i] : ',';
		if (c == ',' || c == ' ' || c == '\t' || c == ';') {
			if (!uuid.empty()) configOperatorUuids.insert(uuid);
			uuid.clear();
		} else {
			uuid += (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
		}
	}
}

bool ServerSideNetworkHandler::isOperator(Player* player)
{
	if (!player) return false;
	// an operator by account (server.properties' ops=)
	if (!player->uuid.empty() && configOperatorUuids.count(lowerString(player->uuid))) return true;
	return level && level->getLevelStorage() && level->getLevelStorage()->isOperator(player->name);
}

Player* ServerSideNetworkHandler::findPlayerByName(const std::string& name)
{
	if (!level)
		return NULL;
	const std::string wanted = lowerString(name);
	std::vector<Level*> levels = allLevels();
	for (unsigned int l = 0; l < levels.size(); ++l)
		for (unsigned int i = 0; i < levels[l]->players.size(); ++i) {
			Player* player = levels[l]->players[i];
			if (lowerString(player->name) == wanted)
				return player;
		}
	return NULL;
}

// Structures /find can look for. To add one, give its ChunkSource a
// findNearestStructure case for a new STRUCTURE_ kind and add a line here.
namespace {
	enum { FIND_VILLAGE = 0 };   // villages have their own finder (findNearestVillage)
	struct FindableStructure {
		const char* name;          // what you type: /find <name> (a trailing "s" also works)
		int kind;                 // ChunkSource::STRUCTURE_*, or FIND_VILLAGE
		int searchRadius;         // blocks
		const char* notFoundHint;
	};
	const FindableStructure FINDABLE_STRUCTURES[] = {
		{ "village",    FIND_VILLAGE,                     10000,  "none within 10000 blocks; villages are in the overworld" },
		{ "stronghold", ChunkSource::STRUCTURE_STRONGHOLD, 100000, "strongholds are in infinite overworlds" },
		{ "fortress",   ChunkSource::STRUCTURE_FORTRESS,   5000,   "fortresses are in the nether" },
	};
	const int FINDABLE_STRUCTURE_COUNT = sizeof(FINDABLE_STRUCTURES) / sizeof(FINDABLE_STRUCTURES[0]);
}

// /give's item names: Java's style, from the English name ("Oak Log" ->
// oak_log, "Wooden Pickaxe" -> wooden_pickaxe), one per kind of item (each
// wool colour, log and so on). (Without the language file: from the
// internal name, tile.stoneBrick -> stone_brick.)
namespace {
	struct GiveName { std::string name; int id, aux; std::string display; };

	std::string commandName(const std::string& text) {
		std::string out;
		for (size_t i = 0; i < text.size(); ++i) {
			const char c = text[i];
			if (c >= 'A' && c <= 'Z') out += (char)(c - 'A' + 'a');
			else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
			else if ((c == ' ' || c == '-' || c == '_' || c == '.') && !out.empty() && out[out.size() - 1] != '_') out += '_';
		}
		while (!out.empty() && out[out.size() - 1] == '_') out.erase(out.size() - 1);
		return out;
	}

	std::string nameFromDescription(const std::string& desc) {
		const size_t dot = desc.find('.');
		const std::string rest = dot == std::string::npos ? desc : desc.substr(dot + 1);
		std::string out;
		for (size_t i = 0; i < rest.size(); ++i) {
			const char c = rest[i];
			if (c >= 'A' && c <= 'Z') { if (!out.empty()) out += '_'; out += (char)(c - 'A' + 'a'); }
			else out += c;
		}
		return commandName(out);
	}

	const std::vector<GiveName>& giveNames() {
		static std::vector<GiveName> list;
		if (!list.empty()) return list;
		for (int id = 1; id < Item::MAX_ITEMS; ++id) {
			Item* item = Item::items[id];
			if (!item || (id < 256 && !Tile::tiles[id])) continue;
			const int variants = item->isStackedByData() ? 16 : 1;
			std::string lastDesc;
			for (int aux = 0; aux < variants; ++aux) {
				ItemInstance inst(id, 1, aux);
				const std::string desc = inst.getDescriptionId();
				if (desc.empty() || desc == lastDesc) continue;   // (the same thing again)
				lastDesc = desc;
				GiveName g;
				g.id = id; g.aux = aux;
				if (!I18n::get(desc + ".name", g.display)) g.display = "";
				g.name = g.display.empty() ? nameFromDescription(desc) : commandName(g.display);
				if (g.name.empty()) continue;
				bool taken = false;
				for (size_t i = 0; i < list.size() && !taken; ++i) taken = list[i].name == g.name;
				if (!taken) list.push_back(g);
			}
		}
		return list;
	}
}

bool ServerSideNetworkHandler::handleChatCommand(Player* player, const std::string& message, bool isHost)
{
	std::vector<std::string> args = splitWords(message);
	if (args.empty())
		return true;

	const std::string command = lowerString(args[0]);
	Level* level = player->level;   // (the dimension the player is in)
	LevelStorage* storage = level ? level->getLevelStorage() : NULL;
	const bool playerIsOperator = isOperator(player);

	if (command == "help") {
		player->displayClientMessage("Commands: /help, /list, /op, /deop, /say, /time set, /weather, /tp, /setspawn, /gamemode, /find <structure>, /give <player> <item> [amount]");
		return true;
	}

	if (command == "list") {
		std::stringstream names;
		names << "Players: ";
		std::vector<Level*> levels = allLevels();
		int listed = 0;
		for (unsigned int l = 0; l < levels.size(); ++l)
			for (unsigned int i = 0; i < levels[l]->players.size(); ++i) {
				if (listed++)
					names << ", ";
				names << levels[l]->players[i]->name;
			}
		player->displayClientMessage(names.str());
		return true;
	}

	// (/help and /list above are for everyone)
	if (!isHost && !playerIsOperator) {
		player->displayClientMessage("You don't have permission to use /" + command + ": only operators can. "
			"Ask an operator to /op you, or the server owner to add your UUID to ops= in server.properties.");
		return true;
	}

	if (command == "op" || command == "deop") {
		if (!storage) {
			player->displayClientMessage("Operator storage is unavailable.");
			return true;
		}
		if (args.size() < 2) {
			player->displayClientMessage(command == "op" ? "Usage: /op <player>" : "Usage: /deop <player>");
			return true;
		}
		if (!storage->setOperator(args[1], command == "op")) {
			player->displayClientMessage("Failed to update operators.");
			return true;
		}
		broadcastChatMessage(std::string("[Server] ") + args[1] + (command == "op" ? " is now opped." : " is no longer opped."));
		return true;
	}

	if (command == "say") {
		if (args.size() < 2) {
			player->displayClientMessage("Usage: /say <message>");
			return true;
		}
		broadcastChatMessage("[Server] " + message.substr(message.find(' ') + 1));
		return true;
	}

	if (command == "weather") {
		const std::string what = args.size() >= 2 ? lowerString(args[1]) : "";
		int seconds = 0;
		if ((what != "clear" && what != "rain" && what != "thunder")
			|| (args.size() >= 3 && (!parseIntValue(args[2], seconds) || seconds < 0))) {
			player->displayClientMessage("Usage: /weather <clear|rain|thunder> [seconds]");
			return true;
		}
		std::vector<Level*> levels = allLevels();
		for (unsigned int l = 0; l < levels.size(); ++l)
			if (levels[l]->hasWeather())
				levels[l]->setWeather(what != "clear", what == "thunder", seconds * 20);
		broadcastChatMessage(what == "clear" ? "[Server] Changing to clear weather"
			: what == "rain" ? "[Server] Changing to rainy weather" : "[Server] Changing to rain and thunder");
		return true;
	}

	if (command == "time") {
		if (args.size() < 3 || lowerString(args[1]) != "set") {
			player->displayClientMessage("Usage: /time set <day|night|ticks>");
			return true;
		}
		long value = 0;
		const std::string when = lowerString(args[2]);
		if (when == "day") value = 1000;
		else if (when == "night") value = 13000;
		else {
			int parsed = 0;
			if (!parseIntValue(args[2], parsed)) {
				player->displayClientMessage("Usage: /time set <day|night|ticks>");
				return true;
			}
			value = parsed;
		}
		std::vector<Level*> levels = allLevels();
		for (unsigned int l = 0; l < levels.size(); ++l)
			levels[l]->setTime(value);
		NetScope everyone(NetScope::ALL);
		SetTimePacket packet(level->getTime());
		raknetInstance->send(packet);
		broadcastChatMessage("[Server] Time updated.");
		return true;
	}

	if (command == "gamemode" || command == "gm") {
		if (args.size() < 2) {
			player->displayClientMessage("Usage: /gamemode <survival|creative|0|1>");
			return true;
		}

		const std::string modeArg = lowerString(args[1]);
		bool isCreative = false;
		if (modeArg == "1" || modeArg == "c" || modeArg == "creative") {
			isCreative = true;
		} else if (modeArg == "0" || modeArg == "s" || modeArg == "survival") {
			isCreative = false;
		} else {
			player->displayClientMessage("Usage: /gamemode <survival|creative|0|1>");
			return true;
		}

		if (level && level->getLevelData()) {
			level->getLevelData()->setGameType(isCreative ? GameType::Creative : GameType::Survival);
			level->saveLevelData();
		}
		minecraft->setIsCreativeMode(isCreative);
		player->displayClientMessage(isCreative ? "Set own game mode to Creative" : "Set own game mode to Survival");
		broadcastChatMessage(isCreative ? "[Server] Game mode set to Creative." : "[Server] Game mode set to Survival.");
		return true;
	}

	if (command == "find" || command == "locate") {
		std::string names;
		for (int i = 0; i < FINDABLE_STRUCTURE_COUNT; ++i)
			names += std::string(i ? "|" : "") + FINDABLE_STRUCTURES[i].name;
		if (args.size() < 2) {
			player->displayClientMessage("Usage: /find <" + names + ">");
			return true;
		}
		const FindableStructure* what = NULL;
		const std::string wanted = lowerString(args[1]);
		for (int i = 0; i < FINDABLE_STRUCTURE_COUNT && !what; ++i)
			if (wanted == FINDABLE_STRUCTURES[i].name || wanted == std::string(FINDABLE_STRUCTURES[i].name) + "s")
				what = &FINDABLE_STRUCTURES[i];
		if (!what) {
			player->displayClientMessage("Unknown structure \"" + args[1] + "\". Try: " + names);
			return true;
		}
		ChunkSource* chunkSource = level->getChunkSource();
		int sx = 0, sy = 0, sz = 0;
		const int px = (int)player->x, pz = (int)player->z;
		bool found = false;
		if (chunkSource) {
			if (what->kind == FIND_VILLAGE)
				found = chunkSource->findNearestVillage(px, pz, what->searchRadius, sx, sy, sz);
			else
				found = chunkSource->findNearestStructure(what->kind, px, pz, what->searchRadius, sx, sy, sz);
		}
		if (!found) {
			player->displayClientMessage(std::string("No ") + what->name + " found (" + what->notFoundHint + ").");
			return true;
		}
		const float ddx = (float)sx - player->x, ddz = (float)sz - player->z;
		const int distance = (int)std::sqrt(ddx * ddx + ddz * ddz);
		std::stringstream msg;
		msg << "Nearest " << what->name << ": " << sx << " " << (sy + 1) << " " << sz << " (" << distance << " blocks away)";
		player->displayClientMessage(msg.str());
		return true;
	}

	if (command == "setspawn") {
		Pos spawn((int)player->x, (int)(player->y - player->heightOffset), (int)player->z);
		level->setSpawnPos(spawn);
		broadcastChatMessage("[Server] Spawn position updated.");
		return true;
	}

	if (command == "tp") {
		Player* target = player;
		if (args.size() == 3) {
			Player* destination = findPlayerByName(args[2]);
			target = findPlayerByName(args[1]);
			if (!target || !destination) {
				player->displayClientMessage("Usage: /tp <player> <target> or /tp [player] <x> <y> <z>");
				return true;
			}
			if (target->level != destination->level)
				transferPlayer(target, destination->level->dimension->id, TRAVEL_KEEP_POSITION);
			target->teleportTo(destination->x, destination->y - destination->heightOffset, destination->z);
			return true;
		}
		if (args.size() == 4 || args.size() == 5) {
			int index = 1;
			if (args.size() == 5) {
				target = findPlayerByName(args[1]);
				if (!target) {
					player->displayClientMessage("Unknown player.");
					return true;
				}
				index = 2;
			}
			int x = 0, y = 0, z = 0;
			if (!parseIntValue(args[index], x) || !parseIntValue(args[index + 1], y) || !parseIntValue(args[index + 2], z)) {
				player->displayClientMessage("Usage: /tp <player> <target> or /tp [player] <x> <y> <z>");
				return true;
			}
			target->teleportTo((float)x + 0.5f, (float)y, (float)z + 0.5f);
			return true;
		}
		player->displayClientMessage("Usage: /tp <player> <target> or /tp [player] <x> <y> <z>");
		return true;
	}

	if (command == "give") {
		const std::string usage = "Usage: /give <player> <item> [amount] (e.g. /give " + player->name + " oak_log 16)";
		if (args.size() < 3 || args.size() > 4) {
			player->displayClientMessage(usage);
			return true;
		}
		Player* target = (args[1] == "@s" || args[1] == "@p") ? player : findPlayerByName(args[1]);
		if (!target) {
			player->displayClientMessage("No player called \"" + args[1] + "\".");
			return true;
		}

		// the item: a name (minecraft: optional), or a number (id or id:data)
		std::string wanted = lowerString(args[2]);
		if (wanted.compare(0, 10, "minecraft:") == 0) wanted = wanted.substr(10);
		int id = -1, aux = 0;
		std::string display;
		const std::vector<GiveName>& names = giveNames();
		for (size_t i = 0; i < names.size() && id < 0; ++i)
			if (names[i].name == wanted) { id = names[i].id; aux = names[i].aux; display = names[i].display; }
		if (id < 0) {
			const size_t colon = wanted.find(':');
			int n = 0, d = 0;
			if (parseIntValue(wanted.substr(0, colon), n) && (colon == std::string::npos || parseIntValue(wanted.substr(colon + 1), d))
				&& n > 0 && n < Item::MAX_ITEMS && Item::items[n] && (n >= 256 || Tile::tiles[n])) {
				id = n; aux = d;
			}
		}
		if (id < 0) {
			// what it might have been
			std::string like;
			int shown = 0;
			for (size_t i = 0; i < names.size() && shown < 6; ++i)
				if (names[i].name.find(wanted) != std::string::npos) { like += (shown ? ", " : "") + names[i].name; ++shown; }
			player->displayClientMessage("Unknown item \"" + args[2] + "\"." + (shown ? " Did you mean: " + like + "?" : ""));
			return true;
		}

		int amount = 1;
		if (args.size() == 4 && (!parseIntValue(args[3], amount) || amount < 1)) {
			player->displayClientMessage(usage);
			return true;
		}
		if (amount > 64 * 36) amount = 64 * 36;   // (a full inventory's worth, as Java)

		// dropped on them in stacks, to be picked up straight away (it's
		// how they get synced to a player online)
		ItemInstance one(id, 1, aux);
		if (display.empty()) {
			if (!I18n::get(one.getDescriptionId() + ".name", display)) display = nameFromDescription(one.getDescriptionId());
		}
		const int stack = Mth::Max(1, one.getMaxStackSize());
		for (int left = amount; left > 0; ) {
			const int n = Mth::Min(stack, left);
			left -= n;
			ItemEntity* drop = new ItemEntity(target->level, target->x, target->y - target->heightOffset + 0.5f, target->z, ItemInstance(id, n, aux));
			drop->throwTime = 0;
			drop->xd = drop->yd = drop->zd = 0;
			target->level->addEntity(drop);
		}
		std::stringstream msg;
		msg << "Gave " << amount << " [" << display << "] to " << target->name;
		player->displayClientMessage(msg.str());
		if (target != player) target->displayClientMessage(msg.str());
		return true;
	}

	player->displayClientMessage("Unknown command.");
	return true;
}

void ServerSideNetworkHandler::onNewClient(const RakNet::RakNetGUID& clientGuid)
{
	LOGI("onNewClient, client guid: %s\n", clientGuid.ToString());
}

void ServerSideNetworkHandler::onDisconnect(const RakNet::RakNetGUID& guid)
{
	if (!level) return;
	LOGI("onDisconnect\n");

	// still logging in: just forget them
	for (unsigned int i = 0; i < _pendingPlayers.size(); ++i) {
		if (_pendingPlayers[i]->owner == guid) {
			releaseAccountSession(_pendingPlayers[i]);
			delete _pendingPlayers[i];
			_pendingPlayers.erase(_pendingPlayers.begin() + i);
			return;
		}
	}

	Player* player = getPlayer(guid);
	if (!player) return;
	Level* playerLevel = player->level;
	NetScope scope(scopeOf(playerLevel));

	std::string message = player->name;
	message += " disconnected from the game";
	displayGameMessage(message);

	// Save the player's state (health, food, inventory, position, dimension)
	playerLevel->getLevelStorage()->saveServerPlayer(player);
	releaseAccountSession(player);

	//RemoveEntityPacket packet(player->entityId);
	//raknetInstance->send(packet);
	player->reallyRemoveIfPlayer = true;
	playerLevel->removeEntity(player);
	//level->removePlayer(player);

	_lastMoveStateByEntityId.erase(player->entityId);
	_portalByEntityId.erase(player->entityId);
	_lastPlayerSaveMsByGuid.erase(guid.ToString());

	LOGI("&e@disc: %p", player);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, LoginPacket* packet)
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;
	if (!_allowIncoming) return;

	LOGI("LoginPacket\n");

	int loginStatus = LoginStatus::Success;
	//
	// Bad/incompatible client version
	//
	bool oldClient = packet->clientNetworkVersion < SharedConstants::NetworkProtocolLowestSupportedVersion;
	bool oldServer = packet->clientNetworkLowestSupportedVersion > SharedConstants::NetworkProtocolVersion;
	if (oldClient || oldServer)
		loginStatus = oldClient? LoginStatus::Failed_ClientOld : LoginStatus::Failed_ServerOld;

	//
	// Account authentication — only enforced when the dedicated server was
	// started with --accountsdb pointing at backend/accounts.db. This keeps
	// LAN/local-hosted play (from the regular game client) and servers that
	// haven't opted in working exactly as before.
	//
	std::string authenticatedName = packet->clientName.C_String();
	std::string authenticatedUuid;
#ifdef STANDALONE_SERVER
	if (LoginStatus::Success == loginStatus && !minecraft->accountsDbPath.empty()) {
		std::string canonicalName, uuid;
		if (AccountAuth::verify(minecraft->accountsDbPath, packet->accountToken.C_String(),
		                         packet->clientName.C_String(), canonicalName, uuid)) {
			authenticatedName = canonicalName;
			authenticatedUuid = uuid;
		} else {
			loginStatus = LoginStatus::Failed_NotAuthenticated;
		}
	}
#endif

	//
	// One account (or, without accounts, one name) can only be playing once:
	// the newest login wins, and whoever was already playing as it is kicked
	// ("logged in from another location"). The host of a game from the client
	// can't be kicked, so then it's the newcomer who's turned away.
	//
	if (LoginStatus::Success == loginStatus) {
		if (minecraft->player && minecraft->player->owner == rakPeer->GetMyGUID()
				&& lowerString(minecraft->player->name) == lowerString(authenticatedName)) {
			loginStatus = LoginStatus::Failed_AlreadyConnected;
		} else {
			while (Player* existing = findPlayerByAccount(authenticatedName, authenticatedUuid, true)) {
				if (existing->owner == source) break;
				LOGI("%s logged in again: kicking the old session\n", authenticatedName.c_str());
				kickPlayer(existing, LoginStatus::Kicked_LoggedInElsewhere);
			}
		}
	}

	RakNet::BitStream bitStream;
	LoginStatusPacket(loginStatus).write(&bitStream);
	rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);

	if (LoginStatus::Success != loginStatus)
		return;

	//
	// Valid client version
	//
	Player* newPlayer = new ServerPlayer(minecraft, level);

	minecraft->gameMode->initAbilities(newPlayer->abilities);
	newPlayer->owner = source;
	newPlayer->name = authenticatedName;
	newPlayer->uuid = authenticatedUuid;
#ifdef STANDALONE_SERVER
	// and the account is ours now, on every server sharing the accounts database
	if (!authenticatedUuid.empty()) {
		std::string token = AccountAuth::claimSession(minecraft->accountsDbPath, authenticatedUuid, _serverId);
		if (!token.empty()) _accountSessions[authenticatedUuid] = token;
	}
#endif

	// Load previously saved state (position, health, food, inventory)
	LOGI("[Server] Calling loadServerPlayer for %s, player ptr=%p", newPlayer->name.c_str(), newPlayer);
	bool hasSavedPosition = level->getLevelStorage()->loadServerPlayer(newPlayer);
	if (level->difficulty == Difficulty::PEACEFUL) {
		newPlayer->foodData.setHunger(20);
		newPlayer->foodData.setSaturation(20.0f);
	}

	_pendingPlayers.push_back(newPlayer);

	// Only run the "don't spawn inside blocks" safety net for genuinely new
	// players (spawning at the world's default spawn point, which could in
	// principle land inside terrain). A returning player's saved position was
	// somewhere they were already standing just fine — trust it completely.
	//
	// This loop only checks upward and has no cap, so a false-positive
	// collision (e.g. from a chunk that finished loading/decorating with a
	// slightly different shape than it had a moment ago) doesn't just nudge
	// the player — it walks them all the way up until it finds open air,
	// which surfaces as "I logged back in on my roof" or "on the surface"
	// when it misfires for a returning player standing under a low ceiling
	// or underground. That's exactly what got fixed for singleplayer at some
	// point; the dedicated server's own copy of this logic never got the
	// same treatment.
	if (!hasSavedPosition) {
		while (newPlayer->y > 0) {
			newPlayer->setPos(newPlayer->x, newPlayer->y, newPlayer->z);
			if (level->getCubes(newPlayer, newPlayer->bb).size() == 0) break;
			newPlayer->y += 1;
		}
		newPlayer->moveTo(newPlayer->x, newPlayer->y - newPlayer->heightOffset, newPlayer->z, newPlayer->yRot, newPlayer->xRot);
	}

	// send world seed
	{
		RakNet::BitStream bitStream;

		int gameType = LevelSettings::validateGameType(level->getLevelData()->getGameType());

        StartGamePacket(
            level->getSeed(),
            level->getLevelData()->getGeneratorVersion(),
            gameType,
			level->getLevelData()->getWorldType(),
            newPlayer->entityId,
            newPlayer->x, newPlayer->y - newPlayer->heightOffset, newPlayer->z,
            newPlayer->yRot, newPlayer->xRot
        ).write(&bitStream);

        rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
	}
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, ReadyPacket* packet)
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	if (packet->type == ReadyPacket::READY_CLIENTGENERATION)
		onReady_ClientGeneration(source);

	if (packet->type == ReadyPacket::READY_REQUESTEDCHUNKS)
		onReady_RequestedChunks(source);
}

void ServerSideNetworkHandler::onReady_ClientGeneration(const RakNet::RakNetGUID& source)
{
	Player* newPlayer = popPendingPlayer(source);
	if (!newPlayer) {
		for (int i = 0; i < 3; ++i)
			LOGE("We don't have a user associated with this player!\n");
		return;
	}
	// Create a bitstream that can be used by everyone (after ::reset() )
	RakNet::BitStream bitStream;

	// Players come back in the dimension they left in. The client starts out
	// in the overworld, so tell it first, before anything about the level.
	Level* level = this->level;
	if (hasSeparateDimensions() && newPlayer->dimension != Dimension::NORMAL) {
		if (Level* saved = getDimensionLevel(newPlayer->dimension, true)) {
			level = saved;
			ChangeDimensionPacket(newPlayer->dimension, newPlayer->x, newPlayer->y - newPlayer->heightOffset, newPlayer->z,
			                      newPlayer->yRot, newPlayer->xRot).write(&bitStream);
			rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
			bitStream.Reset();
		}
	}
	if (level == this->level) newPlayer->dimension = level->dimension->id;
	newPlayer->level = level;
	NetScope scope(scopeOf(level));

	// send level info
	SetTimePacket(level->getTime()).write(&bitStream);
	rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);

	// Enable nametags for the joining player
	{
		level->adventureSettings.showNameTags = true;
		AdventureSettingsPacket advPkt(level->adventureSettings);
		bitStream.Reset();
		advPkt.write(&bitStream);
		rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
	}

	// send all pre-existing players to the new player
	const PlayerList& players = level->players;
	for (unsigned int i = 0; i < players.size(); i++) {
		Player* player = players[i];

        bitStream.Reset();
        AddPlayerPacket(player).write(&bitStream);
        rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);

        if (player->getArmorTypeHash()) {
            bitStream.Reset();
            PlayerArmorEquipmentPacket(player).write(&bitStream);
            rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
        }
	}

	level->addEntity(newPlayer);
#ifndef STANDALONE_SERVER
	minecraft->gui.addMessage(newPlayer->name + " joined the game");
#else
	LOGW("%s joined the game\n", newPlayer->name.c_str());
#endif

	// Restore the player's inventory before sending entity packets.  Item entities
	// are included in the entity list below; if a TakeItemEntityPacket fires before
	// the client has its inventory, the client sends a sync with an empty inventory
	// that overwrites (and loses) items that were in slot 9 on the server.
	{
		SendInventoryPacket invPacket(newPlayer, false);
		bitStream.Reset();
		invPacket.write(&bitStream);
		rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
	}
	// and their achievements, for their achievements screen
	{
		AchievementsPacket achPacket(newPlayer->achievements, newPlayer->stats);
		bitStream.Reset();
		achPacket.write(&bitStream);
		rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
	}
	sendWeatherTo(source);
	{
		ExperiencePacket xp(newPlayer->experienceLevel, newPlayer->experienceProgress, newPlayer->totalExperience);
		raknetInstance->send(source, xp);
	}

	// Send all Entities to the new player
	for (unsigned int i = 0; i < level->entities.size(); ++i) {
		Entity* e = level->entities[i];
		Packet* packet = getAddPacketFromEntity(e);
		if(packet != NULL) {
			bitStream.Reset();
			packet->write(&bitStream);
			rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
			delete packet;
		}
	}

	// Additional packets
	// * set spawn
	/*
	bitStream.Reset();
	SetSpawnPositionPacket spawnPacket(level->getSharedSpawnPos());
	raknetInstance->send(source, spawnPacket);
	rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
	*/

	// broadcast the new player to all other players (in this dimension)
	bitStream.Reset();
	AddPlayerPacket(newPlayer).write(&bitStream);
	sendToScope(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, source);
}

//
// Messages to be sent after client has finished applying changes
//
void ServerSideNetworkHandler::onReady_RequestedChunks(const RakNet::RakNetGUID& source)
{
	Level* level = levelFor(source);
	if (!level) return;
	RakNet::BitStream bitStream;
	// Send all TileEntities to the new player
	for (unsigned int i = 0; i < level->tileEntities.size(); ++i) {
		TileEntity* e = level->tileEntities[i];
		Packet* packet = e->getUpdatePacket();
		if (packet != NULL) {
			bitStream.Reset();
			packet->write(&bitStream);
			rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
			delete packet;
		}
	}

}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, MovePlayerPacket* packet)
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	// A connection may only move the player entity it owns — never trust the
	// client-supplied entityId to authorize moving some other entity (that used
	// to fall back to level->getEntity(packet->entityId) for any unrecognized
	// source, which let a client move an arbitrary entity purely by guessing
	// its id).
	Player* player = getPlayer(source);
	if (!player) return;

	Entity* entity = player;
	packet->entityId = entity->entityId;

	const unsigned int nowMs = RakNet::GetTimeMS();
	PlayerMoveState& moveState = _lastMoveStateByEntityId[entity->entityId];
	ServerPlayer* serverPlayer = (player != minecraft->player) ? (ServerPlayer*)player : NULL;
	if (serverPlayer && serverPlayer->teleported) {
		// we moved them (pearl, /tp, another dimension): that's where they are
		// now, whatever their client said before it heard about it
		serverPlayer->teleported = false;
		moveState.x = entity->x;
		moveState.y = entity->y - entity->heightOffset;
		moveState.z = entity->z;
		moveState.lastMoveMs = nowMs;
	}
	if (moveState.lastMoveMs == 0) {
		// First move seen for this entity this session - seed state instead of
		// validating against (0,0,0).
		moveState.x = entity->x;
		moveState.y = entity->y;
		moveState.z = entity->z;
		moveState.lastMoveMs = nowMs;
	}

	// Sanity-check the move: reject implausible teleports/speedhacks. Flying
	// players can legitimately cover a lot of ground fast, so only clamp
	// grounded movement.
	bool accepted = true;
	if (!player->abilities.flying && !player->abilities.mayfly) {
		const float dx = packet->x - moveState.x;
		const float dy = packet->y - moveState.y;
		const float dz = packet->z - moveState.z;
		const float distSqr = dx * dx + dy * dy + dz * dz;
		const float elapsedS = std::max(0.05f, (nowMs - moveState.lastMoveMs) / 1000.0f);
		// Generous cap (~20 blocks/s) to tolerate sprinting, knockback, falling
		// and network jitter, while still catching cross-map teleports.
		const float maxDist = 20.0f * elapsedS;
		if (distSqr > maxDist * maxDist)
			accepted = false;
	}

	if (!accepted) {
		// Don't relay the rejected position to other clients; snap the sender
		// back to its last validated spot instead.
		MovePlayerPacket correction(entity->entityId, moveState.x, moveState.y, moveState.z, entity->xRot, entity->yRot);
		RakNet::BitStream bitStream;
		correction.write(&bitStream);
		rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
		return;
	}

	moveState.x = packet->x;
	moveState.y = packet->y;
	moveState.z = packet->z;
	moveState.lastMoveMs = nowMs;

	entity->xd = entity->yd = entity->zd = 0;
	entity->lerpTo(packet->x, packet->y, packet->z, packet->yRot, packet->xRot, 3);

	if (level->getLevelStorage()) {
		const std::string guidKey = source.ToString();
		unsigned int& lastSaveMs = _lastPlayerSaveMsByGuid[guidKey];
		if (nowMs - lastSaveMs >= PLAYER_AUTOSAVE_INTERVAL_MS) {
			level->getLevelStorage()->saveServerPlayer(player);
			lastSaveMs = nowMs;
		}
	}

	// broadcast this packet to other clients
	redistributePacket(packet, source);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, RemoveBlockPacket* packet){
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	Player* player = getPlayer(source);
	if (!player) return;

	player->swing();

	int x = packet->x, y = packet->y, z = packet->z;

	// code copied from GameMode.cpp
	int oldId = level->getTile(x, y, z);
	int data = level->getData(x, y, z);
	Tile* oldTile = Tile::tiles[oldId];
	bool changed = level->setTile(x, y, z, 0);
	if (oldTile != NULL && changed) {
		level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, oldTile->soundType->getBreakSound(), (oldTile->soundType->getVolume() + 1) / 2, oldTile->soundType->getPitch() * 0.8f);

		if (minecraft->gameMode->isSurvivalType())
			// In dedicated multiplayer we already accepted the break and changed the block,
			// so always emit normal drops for survival to avoid no-drop regressions.
			oldTile->playerDestroy(level, player, x, y, z, data);

		oldTile->destroy(level, x, y, z, data);
		player->causeFoodExhaustion(0.005f);
		++player->stats[PlayerStats::BLOCKS_MINED];
		if (minecraft->gameMode->isSurvivalType()) ExperienceOrb::dropOreExperience(level, oldId, x, y, z);
	}
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, PlayerExhaustionPacket* packet)
{
	Player* player = getPlayer(source);
	if (!player) return;
	// about a second's worth of movement; sprint-jumping is ~1 a second, so
	// anything past 4 is nonsense (and negative would be a free meal)
	float amount = packet->amount;
	if (!(amount > 0)) return;
	if (amount > 4.0f) amount = 4.0f;
	player->causeFoodExhaustion(amount);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, RequestChunkPacket* packet)
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level)
        return;

    LevelChunk* chunk = level->getChunk(packet->x, packet->z);

	if (!chunk)
        return;

	ChunkDataPacket cpacket(chunk->x, chunk->z, chunk);

	RakNet::BitStream bitStream;
	cpacket.write(&bitStream);
	rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, false);
    //LOGI("RequestChunkPacket @ (%d, %d). %d bytes\n", packet->x, packet->z, cpacket.chunkData.GetNumberOfBytesUsed());
	//LOGI("size: %d\n", bitStream.GetNumberOfBytesUsed());

    const LevelChunk::TEMap& teMap = chunk->getTileEntityMap();
    for (LevelChunk::TEMapCIterator cit = teMap.begin(); cit != teMap.end(); ++cit) {
        TileEntity* te = cit->second;
        if (Packet* p = te->getUpdatePacket()) {
            bitStream.Reset();
            p->write(&bitStream);
            raknetInstance->send(source, p);
        }
    }
}

void ServerSideNetworkHandler::levelGenerated( Level* level )
{
	this->level = level;
	
	if (minecraft->player) {
		minecraft->player->owner = rakPeer->GetMyGUID();
	}
	
	level->addListener(this);
#ifdef STANDALONE_SERVER
	// Minecraft::level is the overworld; the others get levels of their own
	if (level->dimension->id != Dimension::NORMAL)
		level->changeDimension(Dimension::NORMAL);
	raknetInstance->setBroadcastFilter(this);
	_serverId = AccountAuth::newServerId();
#endif
#ifndef STANDALONE_SERVER
	allowIncomingConnections(minecraft->options.serverVisible);
#else
	allowIncomingConnections(true);
#endif
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, PlayerEquipmentPacket* packet)
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	Player* player = getPlayer(source);
	if (!player) return;
	if (rakPeer->GetMyGUID() == player->owner) return;

	// This packet is purely cosmetic: it just says "this is the item I'm
	// currently holding" so everyone ELSE can render it in this player's hand
	// (see ClientSideNetworkHandler::handle(PlayerEquipmentPacket*), which
	// fakes it into inventory slot 9 of its own local, display-only copy of a
	// *remote* player purely to drive the third-person held-item model).
	//
	// The server must never do that to its own Player object for `source` —
	// that IS the player's real, authoritative inventory, and slot 9 is a
	// real storage slot (it's what hotbar slot 0 is linked to). Faking a
	// stack of the held item in there on every equip change was clobbering
	// the player's actual first inventory slot with a bogus item — count 128,
	// regardless of what was really stored or how many they actually had.
	redistributePacket(packet, source);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, PlayerArmorEquipmentPacket* packet) {
	Level* level = levelFor(source);   // (the dimension the sender is in)
    if (!level) return;

    Player* player = getPlayer(source);
    if (!player) return;
    if (rakPeer->GetMyGUID() == player->owner) return;

    packet->fillIn(player);
    redistributePacket(packet, source);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, InteractPacket* packet) {
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	Entity* src = level->getEntity(packet->sourceId);
	Entity* entity = level->getEntity(packet->targetId);
	if (src && entity && src->isPlayer())
	{
		Player* player = (Player*) src;
		if (InteractPacket::Attack == packet->action) {
			player->swing();
			minecraft->gameMode->attack(player, entity);
		}
		if (InteractPacket::Interact == packet->action) {
			player->swing();
			minecraft->gameMode->interact(player, entity);
		}

		redistributePacket(packet, source);
	}
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, AnimatePacket* packet)
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level)
        return;

    // Own player -> invalid
    if (minecraft->player && minecraft->player->entityId == packet->entityId) {
        return;
    }

	Entity* entity = level->getEntity(packet->entityId);
	if (!entity || !entity->isPlayer())
        return;

    Player* player = (Player*) entity;

	switch (packet->action) {
	case AnimatePacket::Swing:
		player->swing();
		break;
	default:
		LOGW("Unknown Animate action: %d\n", packet->action);
		break;
	}
	redistributePacket(packet, source);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, UseItemPacket* packet)
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	LOGI("UseItemPacket\n");
	Entity* entity = level->getEntity(packet->entityId);
	if (entity && entity->isPlayer()) {
		Player* player = (Player*) entity;
		int x = packet->x, y = packet->y, z = packet->z;
		Tile* t = Tile::tiles[level->getTile(x, y, z)];

		if (t == Tile::invisible_bedrock) return;
		if (t && t->use(level, x, y, z, player)) return;
		if (packet->item.isNull()) return;

		ItemInstance* item = &packet->item;

		if (packet->face != 255) {
			// Use their own stack of what they said they used (so it's the
			// right thing, and it's what gets used up): the selected slot if
			// it's that, else wherever it is in their inventory
			// (the data only tells items apart where it's a kind - wool colours,
			// saplings; on a tool it's wear, which can differ a little)
			Item* kind = (item->id > 0 && item->id < Item::MAX_ITEMS) ? Item::items[item->id] : NULL;
			const bool byData = kind && kind->isStackedByData();
			ItemInstance* held = NULL;
			Inventory* inv = player->inventory;
			ItemInstance* sel = inv ? inv->getSelected() : NULL;
			if (sel && !sel->isNull() && sel->count > 0 && sel->id == item->id && (!byData || sel->getAuxValue() == item->getAuxValue()))
				held = sel;
			// (or in their off hand)
			if (!held && player->hasOffhand() && player->offhand.id == item->id && (!byData || player->offhand.getAuxValue() == item->getAuxValue()))
				held = &player->offhand;
			for (int i = 0; inv && !held && i < inv->getContainerSize(); ++i) {
				ItemInstance* it = inv->getItem(i);
				if (it && !it->isNull() && it->count > 0 && it->id == item->id && (!byData || it->getAuxValue() == item->getAuxValue()))
					held = it;
			}
			if (held) {
				item = held;
			} else if (!player->abilities.instabuild) {
				// they haven't got it: don't place it, and put back the block
				// their game already showed there
				int px = x, py = y, pz = z;
				switch (packet->face) {
					case 0: --py; break; case 1: ++py; break;
					case 2: --pz; break; case 3: ++pz; break;
					case 4: --px; break; case 5: ++px; break;
				}
				UpdateBlockPacket fix(px, py, pz, level->getTile(px, py, pz), level->getData(px, py, pz));
				raknetInstance->send(player->owner, fix);
				return;
			}
		}

		if(packet->face == 255) {
            // Special case: x,y,z means direction-of-action
            player->aimDirection.set(packet->x / 32768.0f, packet->y / 32768.0f, packet->z / 32768.0f);
			minecraft->gameMode->useItem(player, level, item);
		}
		else {
			minecraft->gameMode->useItemOn(player, level, item, packet->x, packet->y, packet->z, packet->face,
				Vec3(packet->clickX + packet->x, packet->clickY + packet->y, packet->clickZ + packet->z));
		}
		
		//LOGW("Use Item not working! Out of synch?\n");

		// Don't have to redistribute (ugg.. this will mess up), cause tileUpdated is sent
		//redistributePacket(packet, source);
	}
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, EntityEventPacket* packet) {
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	if (Entity* e = level->getEntity(packet->entityId))
		e->handleEntityEvent(packet->eventId);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, PlayerActionPacket* packet)
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;
	LOGI("PlayerActionPacket\n");
	Entity* entity = level->getEntity(packet->entityId);
	if (entity && entity->isPlayer()) {
		Player* player = (Player*) entity;
		if(packet->action == PlayerActionPacket::RELEASE_USE_ITEM) {
			minecraft->gameMode->releaseUsingItem(player);
			return;
		}
		else if(packet->action == PlayerActionPacket::STOP_SLEEPING) {
			player->stopSleepInBed(true, true, true);
		}
	}
}

void ServerSideNetworkHandler::handle( const RakNet::RakNetGUID& source, RespawnPacket* packet )
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	// Apply respawn to the player that sent the packet (authoritative owner lookup).
	for (unsigned int i = 0; i < level->players.size(); ++i) {
		Player* p = level->players[i];
		if (p->owner != source)
			continue;

		p->moveTo(packet->x, packet->y, packet->z, p->yRot, p->xRot);
		p->reset();
		p->health = Player::MAX_HEALTH;
		p->invulnerableTime = 0;
		p->foodData.setHunger(20);
		p->foodData.setSaturation(20.0f);
		p->resetPos(true);

		SetHealthPacket hp(p->health);
		raknetInstance->send(source, hp);
		SetFoodDataPacket fp(p->foodData.getHunger(), p->foodData.getSaturation());
		raknetInstance->send(source, fp);

		redistributePacket(packet, source);

		// died in the nether or the end: home to the overworld
		if (hasSeparateDimensions() && p->level->dimension->id != Dimension::NORMAL)
			transferPlayer(p, Dimension::NORMAL, TRAVEL_HOME);
		return;
	}

	redistributePacket(packet, source);
}

void ServerSideNetworkHandler::handle( const RakNet::RakNetGUID& source, SendInventoryPacket* packet )
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	Entity* entity = level->getEntity(packet->entityId);
	if (entity && entity->isPlayer()) {
		Player* p = (Player*)entity;
		p->inventory->replace(packet->items, packet->numItems);

		// replace() calls clearInventory(), which resets every hotbar link to
		// unmapped (see ClientSideNetworkHandler::handle(SendInventoryPacket*)
		// for the same issue on the client side). Left as-is, the item is still
		// physically in storage but no longer reachable from any hotbar slot —
		// and since we persist this inventory to disk right below, that broken
		// mapping becomes what the player sees the next time they log in
		// (looking like their first hotbar slot, and potentially others, got
		// cleared). Re-wire each non-empty slot back into the hotbar, exactly
		// like the client does after receiving a restore of its own.
		{
			Inventory* inv = p->inventory;
			const int base = inv->getNumLinkedSlots();
			for (int i = 0; i < packet->numItems && (base + i) < inv->getContainerSize(); ++i) {
				if (!packet->items[i].isNull())
					inv->linkEmptySlot(base + i);
			}
		}

		if (packet->hasOffhandData) p->offhand = packet->offhand;
		if ((packet->extra & SendInventoryPacket::ExtraDrop) != 0) {
			p->offhand = ItemInstance();   // (their game drops it itself)
			p->inventory->dropAll(false);
            //@todo @armor : Drop armor
		}
		// Persist immediately so this inventory state survives a crash or fast disconnect
		// before the next movement-triggered autosave fires.
		if (level->getLevelStorage())
			level->getLevelStorage()->saveServerPlayer(p);
	}
}

void ServerSideNetworkHandler::handle( const RakNet::RakNetGUID& source, DropItemPacket* packet )
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	Entity* entity = level->getEntity(packet->entityId);
	if (entity && entity->isPlayer()) {
		Player* p = (Player*)entity;
		p->drop(new ItemInstance(packet->item), packet->dropType != 0);
	}
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, ChatPacket* packet)
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level || !packet)
		return;

	Player* player = findPlayer(level, &source);
	if (!player && !level->isClientSide && level->players.size() == 1) {
		player = level->players[0];
	}
	if (!player)
		return;

	const std::string message = packet->message;
	if (message.empty())
		return;

	if (message[0] == '/') {
		// (the permission check is in handleChatCommand: the host always,
		// anyone else if they're an operator)
		const bool isLocalChatSource = raknetInstance->isMyLocalGuid(source) || (player->owner == rakPeer->GetMyGUID());
		handleChatCommand(player, message.substr(1), isLocalChatSource && player == (Player*)minecraft->player);
		return;
	}

	broadcastChatMessage("<" + player->name + "> " + message);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, ContainerClosePacket* packet) {
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	Player* p = findPlayer(level, &source);
	if (!p) return;

	if (p != minecraft->player)
		static_cast<ServerPlayer*>(p)->doCloseContainer();
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, ContainerSetSlotPacket* packet) {
	Level* level = levelFor(source);   // (the dimension the sender is in)
	if (!level) return;

	Player* p = findPlayer(level, &source);
	if (!p) return;

	if (p->containerMenu == NULL) {
		LOGW("User has no container!\n");
		return;
	}
	if (p->containerMenu->containerId != packet->containerId)
	{
		LOGW("Wrong container id: %d vs %d\n", p->containerMenu->containerId, packet->containerId);
		return;
	}
	
	if (ContainerType::FURNACE == p->containerMenu->containerType) {
		//LOGI("Server:Setting slot %d: %s\n", packet->slot, packet->item.toString().c_str());
		p->containerMenu->setSlot(packet->slot, &packet->item);
		//p->containerMenu->setSlot(packet->slot, packet->item.isNull()? NULL : &packet->item);
	}
	if (ContainerType::CONTAINER == p->containerMenu->containerType) {
		//LOGI("Server:Setting slot %d: %s\n", packet->slot, packet->item.toString().c_str());
		p->containerMenu->setSlot(packet->slot, &packet->item);
		//p->containerMenu->setSlot(packet->slot, packet->item.isNull()? NULL : &packet->item);
	}
}

void ServerSideNetworkHandler::handle( const RakNet::RakNetGUID& source, SetHealthPacket* packet )
{
	Level* level = levelFor(source);   // (the dimension the sender is in)
	for (unsigned int i = 0; i < level->players.size(); ++i) {
		Player* p = level->players[i];
		if (p->owner == source) {
			if (packet->health <= -32) {
				int diff = packet->health - SetHealthPacket::HEALTH_MODIFY_OFFSET;
				if (diff > 0) p->hurt(NULL, diff);
				else if (diff < 0) p->heal(-diff);
			}
			break;
		}
	}
}

void ServerSideNetworkHandler::handle( const RakNet::RakNetGUID& source, SignUpdatePacket* packet ) {
	Level* level = levelFor(source);   // (the dimension the sender is in)
	redistributePacket(packet, source);
	if (!level)
		return;

	TileEntity* te = level->getTileEntity(packet->x, packet->y, packet->z);
	if (TileEntity::isType(te, TileEntityType::Sign)) {
		SignTileEntity* ste = (SignTileEntity*) te;
		if (ste->isEditable()) {
			for (int i = 0; i < SignTileEntity::NUM_LINES; i++) {
				ste->messages[i] = packet->lines[i];
			}
			//ste->setChanged();
		}
	}
}

void ServerSideNetworkHandler::allowIncomingConnections( bool doAllow )
{
	if (doAllow) {
		raknetInstance->announceServer(minecraft->options.username);
	} else {
		raknetInstance->announceServer("");
	}
	_allowIncoming = doAllow;
}

Player* ServerSideNetworkHandler::popPendingPlayer( const RakNet::RakNetGUID& source )
{
	if (!level) {
		LOGE("Could not add player since Level is NULL!\n");
		return NULL;
	}

	for (unsigned int i = 0; i < _pendingPlayers.size(); ++i) {
		Player* p = _pendingPlayers[i];
		if (p->owner == source) {
			_pendingPlayers.erase(_pendingPlayers.begin() + i);
			return p;
		}
	}
	return NULL;
}

void ServerSideNetworkHandler::levelEvent( Player* source, int type, int x, int y, int z, int data )
{
	levelEvent(level, source, type, x, y, z, data);
}

void ServerSideNetworkHandler::levelEvent(Level* from, Player* source, int type, int x, int y, int z, int data)
{
	NetScope scope(scopeOf(from));
	LevelEventPacket packet(type, x, y, z, data);
	redistributePacket(&packet, source? source->owner : rakPeer->GetMyGUID());
}

void ServerSideNetworkHandler::tileEvent( int x, int y, int z, int b0, int b1 )
{
	tileEvent(level, x, y, z, b0, b1);
}

void ServerSideNetworkHandler::tileEvent(Level* from, int x, int y, int z, int b0, int b1)
{
	NetScope scope(scopeOf(from));
	TileEventPacket packet(x, y, z, b0, b1);
	raknetInstance->send(packet);
}

Player* ServerSideNetworkHandler::getPlayer( const RakNet::RakNetGUID& source ) {
	std::vector<Level*> levels = allLevels();
	for (unsigned int l = 0; l < levels.size(); ++l)
		for (unsigned int i = 0; i < levels[l]->players.size(); ++i)
			if (source == levels[l]->players[i]->owner) return levels[l]->players[i];
	return NULL;
}

//
// Dimensions
//
bool ServerSideNetworkHandler::hasSeparateDimensions() const
{
#ifdef STANDALONE_SERVER
	return true;
#else
	return false;   // a hosted game swaps its one level over (see hostChangedDimension)
#endif
}

std::vector<Level*> ServerSideNetworkHandler::allLevels()
{
	std::vector<Level*> levels;
	if (level) levels.push_back(level);
	if (_netherLevel) levels.push_back(_netherLevel);
	if (_endLevel) levels.push_back(_endLevel);
	return levels;
}

int ServerSideNetworkHandler::totalPlayerCount()
{
	int n = 0;
	std::vector<Level*> levels = allLevels();
	for (unsigned int l = 0; l < levels.size(); ++l)
		n += (int)levels[l]->players.size();
	return n;
}

int ServerSideNetworkHandler::scopeOf(Level* from)
{
	if (!hasSeparateDimensions() || !from) return NetScope::ALL;
	return from->dimension->id;
}

Level* ServerSideNetworkHandler::levelFor(const RakNet::RakNetGUID& source)
{
	if (!level) return NULL;
	Player* player = getPlayer(source);
	return (player && player->level) ? player->level : level;
}

int ServerSideNetworkHandler::packetScope(const RakNet::RakNetGUID& source)
{
	if (!hasSeparateDimensions() || !level) return NetScope::ALL;
	Player* player = getPlayer(source);
	return player ? scopeOf(player->level) : NetScope::ALL;
}

void ServerSideNetworkHandler::getClientsIn(int dimension, std::vector<RakNet::RakNetGUID>& out)
{
	const RakNet::RakNetGUID me = rakPeer->GetMyGUID();
	std::vector<Level*> levels = allLevels();
	for (unsigned int l = 0; l < levels.size(); ++l) {
		if (levels[l]->dimension->id != dimension) continue;
		for (unsigned int i = 0; i < levels[l]->players.size(); ++i) {
			Player* p = levels[l]->players[i];
			// (a player on the way to another level already points at it)
			if (p->owner != me && p->level == levels[l])
				out.push_back(p->owner);
		}
	}
}

void ServerSideNetworkHandler::sendToScope(RakNet::BitStream* bitStream, PacketPriority priority, PacketReliability reliability, const RakNet::RakNetGUID& except)
{
	if (!hasSeparateDimensions() || NetScope::current() == NetScope::ALL) {
		rakPeer->Send(bitStream, priority, reliability, 0, except, true);
		return;
	}
	std::vector<RakNet::RakNetGUID> clients;
	getClientsIn(NetScope::current(), clients);
	for (unsigned int i = 0; i < clients.size(); ++i)
		if (clients[i] != except)
			rakPeer->Send(bitStream, priority, reliability, 0, clients[i], false);
}

Level* ServerSideNetworkHandler::getDimensionLevel(int dimension, bool create)
{
	if (dimension == Dimension::NORMAL || !hasSeparateDimensions()) return level;
	Level** slot = (dimension == Dimension::NETHER) ? &_netherLevel : (dimension == Dimension::END) ? &_endLevel : NULL;
	if (!slot || !level) return NULL;
	if (*slot || !create) return *slot;

	LevelStorage* storage = level->getLevelStorage() ? level->getLevelStorage()->openAnother() : NULL;
	if (!storage) return NULL;

	LOGI("Creating the level for dimension %d\n", dimension);
	LevelData dimensionData = *level->getLevelData();
	dimensionData.setDimension(dimension);
	Level* created = new ServerLevel(storage, dimensionData.getLevelName(),
		LevelSettings(level->getSeed(), dimensionData.getGameType(), dimensionData.getWorldType()),
		SharedConstants::GeneratorVersion, DimensionFactory::createDefaultDimension(&dimensionData));
	created->writesLevelData = false;   // level.dat is the overworld's
	*created->getLevelData() = dimensionData;
	created->raknetInstance = raknetInstance;
	created->difficulty = level->difficulty;
	created->setTime(level->getTime());
	{
		NetScope scope(dimension);
		created->loadEntities();
	}
	DimensionListener* listener = new DimensionListener(this, created);
	_dimensionListeners.push_back(listener);
	created->addListener(listener);
	*slot = created;
	return created;
}

void ServerSideNetworkHandler::tick()
{
	if (!level) return;
#ifdef STANDALONE_SERVER
	checkAccountSessions();
#endif
	if (!hasSeparateDimensions()) return;

	// the overworld was ticked by Minecraft::tick; now the others
	Level* others[2] = { _netherLevel, _endLevel };
	for (int i = 0; i < 2; ++i) {
		Level* l = others[i];
		if (!l) continue;
		NetScope scope(l->dimension->id);
		l->setTime(level->getTime());
		l->difficulty = level->difficulty;
		l->tickEntities();
		l->tick();
	}

	std::vector<Level*> levels = allLevels();
	for (unsigned int i = 0; i < levels.size(); ++i)
		tickPortals(levels[i]);
}

// Like Minecraft::tickPortal, for every remote player on a dedicated server.
void ServerSideNetworkHandler::tickPortals(Level* from)
{
	if (!Tile::portalTile) return;
	const int endPortal = Tile::endPortal ? Tile::endPortal->id : -1;
	const RakNet::RakNetGUID me = rakPeer->GetMyGUID();

	// (copy: travelling changes the list)
	PlayerList players = from->players;
	for (unsigned int i = 0; i < players.size(); ++i) {
		Player* p = players[i];
		if (p->owner == me || p->removed || p->level != from) continue;

		bool inPortal = false, inEndPortal = false;
		const AABB& bb = p->bb;
		for (int x = Mth::floor(bb.x0 + 0.001f); x <= Mth::floor(bb.x1 - 0.001f); ++x)
			for (int y = Mth::floor(bb.y0 + 0.001f); y <= Mth::floor(bb.y1 - 0.001f); ++y)
				for (int z = Mth::floor(bb.z0 + 0.001f); z <= Mth::floor(bb.z1 - 0.001f); ++z) {
					int t = from->getTile(x, y, z);
					if (t == Tile::portalTile->id) inPortal = true;
					else if (t == endPortal) inEndPortal = true;
				}
		// nether portals don't work in the end
		if (from->dimension->id == Dimension::END) inPortal = false;

		PortalState& state = _portalByEntityId[p->entityId];
		if (inEndPortal) {
			// end portals take you straight away
			if (state.cooldown) continue;
			state.ticks = 0;
			state.cooldown = true;
			if (from->dimension->id == Dimension::END)
				transferPlayer(p, Dimension::NORMAL, TRAVEL_HOME);
			else
				transferPlayer(p, Dimension::END, TRAVEL_END_PORTAL);
			continue;
		}
		if (!inPortal) {
			state.ticks = 0;
			state.cooldown = false;
			continue;
		}
		if (state.cooldown) continue;

		// 4 seconds in survival like Java, half a second in creative
		const int needed = p->abilities.instabuild ? 10 : 80;
		if (++state.ticks >= needed) {
			state.ticks = 0;
			state.cooldown = true;
			transferPlayer(p, from->dimension->id == Dimension::NETHER ? Dimension::NORMAL : Dimension::NETHER, TRAVEL_NETHER_PORTAL);
		}
	}
}

void ServerSideNetworkHandler::transferPlayer(Player* player, int dimension, TravelMode mode)
{
	Level* from = player->level;
	Level* to = getDimensionLevel(dimension, true);
	if (!from || !to || to == from || player->owner == rakPeer->GetMyGUID()) return;
	LOGI("%s is going to dimension %d\n", player->name.c_str(), dimension);

	// where they come out (building portals and platforms as needed, which
	// the players already over there get to see)
	float x = player->x, y = player->y - player->heightOffset, z = player->z;
	float yRot = player->yRot;
	{
		NetScope scope(scopeOf(to));
		switch (mode) {
			case TRAVEL_NETHER_PORTAL:
				DimensionTravel::netherPortalExit(to, from->dimension->id, player->x, player->z, x, y, z);
				break;
			case TRAVEL_END_PORTAL:
				DimensionTravel::endArrival(to, x, y, z);
				yRot = -90;   // facing the island
				break;
			case TRAVEL_HOME:
				DimensionTravel::homeSpot(to, player, x, y, z);
				break;
			case TRAVEL_KEEP_POSITION:
				break;
		}
	}

	// whatever they had open stays behind
	if (player != minecraft->player && player->containerMenu)
		static_cast<ServerPlayer*>(player)->closeContainer();

	// out of the old level: the players there see them go (but they don't:
	// they already point at the new level, so getClientsIn leaves them out)
	player->level = to;
	{
		NetScope scope(scopeOf(from));
		from->detachPlayer(player);
	}

	player->dimension = dimension;
	player->removed = false;
	player->Player::teleportTo(x, y, z);   // (just the move: the client hears of it from ChangeDimensionPacket)
	player->yRot = player->yRotO = yRot;
	if (player != minecraft->player)
		static_cast<ServerPlayer*>(player)->teleported = true;   // (the move check starts over from here)

	// tell their client first, so all that follows lands in the new level
	RakNet::BitStream bitStream;
	ChangeDimensionPacket(dimension, x, y, z, yRot, player->xRot).write(&bitStream);
	rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, player->owner, false);
	if (player != minecraft->player) sendWeatherTo(player->owner);

	{
		NetScope scope(scopeOf(to));
		to->addEntity(player);
		sendLevelContents(player, to);

		// and the players already there see them arrive
		bitStream.Reset();
		AddPlayerPacket(player).write(&bitStream);
		sendToScope(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, player->owner);
		if (player->getArmorTypeHash()) {
			bitStream.Reset();
			PlayerArmorEquipmentPacket(player).write(&bitStream);
			sendToScope(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, player->owner);
		}
	}

	PortalState& state = _portalByEntityId[player->entityId];
	state.ticks = 0;
	state.cooldown = true;   // (until they step out of the portal they arrive in)

	if (to->getLevelStorage())
		to->getLevelStorage()->saveServerPlayer(player);
}

void ServerSideNetworkHandler::sendLevelContents(Player* player, Level* in)
{
	RakNet::BitStream bitStream;
	const RakNet::RakNetGUID& target = player->owner;

	for (unsigned int i = 0; i < in->players.size(); ++i) {
		Player* other = in->players[i];
		if (other == player) continue;
		bitStream.Reset();
		AddPlayerPacket(other).write(&bitStream);
		rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, target, false);
		if (other->getArmorTypeHash()) {
			bitStream.Reset();
			PlayerArmorEquipmentPacket(other).write(&bitStream);
			rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, target, false);
		}
	}

	for (unsigned int i = 0; i < in->entities.size(); ++i) {
		Entity* e = in->entities[i];
		if (e->removed || e->isPlayer()) continue;
		if (Packet* packet = getAddPacketFromEntity(e)) {
			bitStream.Reset();
			packet->write(&bitStream);
			rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, target, false);
			delete packet;
		}
	}
	// (tile entities follow once the client has its chunks: onReady_RequestedChunks)
}

// The host (singleplayer, or a LAN game hosted from the client) went through
// a portal: its one level is the new dimension now, so everyone else comes too.
void ServerSideNetworkHandler::hostChangedDimension()
{
	if (!level || !minecraft->player) return;
	Player* host = minecraft->player;
	const RakNet::RakNetGUID me = rakPeer->GetMyGUID();
	const int dimension = level->dimension->id;

	PlayerList players = level->players;
	for (unsigned int i = 0; i < players.size(); ++i) {
		Player* p = players[i];
		if (p == host || p->owner == me) continue;
		p->dimension = dimension;
		p->teleportTo(host->x, host->y - host->heightOffset, host->z);

		RakNet::BitStream bitStream;
		ChangeDimensionPacket(dimension, host->x, host->y - host->heightOffset, host->z, p->yRot, p->xRot).write(&bitStream);
		rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, p->owner, false);
		sendLevelContents(p, level);
	}
}

void ServerSideNetworkHandler::onShutdown()
{
	Level* others[2] = { _netherLevel, _endLevel };
	for (int i = 0; i < 2; ++i) {
		Level* l = others[i];
		if (!l) continue;
		if (LevelStorage* storage = l->getLevelStorage())
			for (unsigned int j = 0; j < l->players.size(); ++j)
				storage->saveServerPlayer(l->players[j]);
		if (ChunkSource* cs = l->getChunkSource()) cs->saveAll(false);
		l->saveGame();
	}
	std::vector<Level*> levels = allLevels();
	for (unsigned int l = 0; l < levels.size(); ++l)
		for (unsigned int j = 0; j < levels[l]->players.size(); ++j)
			releaseAccountSession(levels[l]->players[j]);
}

//
// One session per account
//
Player* ServerSideNetworkHandler::findPlayerByAccount(const std::string& name, const std::string& uuid, bool pending)
{
	const std::string wantedName = lowerString(name);
	std::vector<Player*> candidates;
	std::vector<Level*> levels = allLevels();
	for (unsigned int l = 0; l < levels.size(); ++l)
		candidates.insert(candidates.end(), levels[l]->players.begin(), levels[l]->players.end());
	if (pending)
		candidates.insert(candidates.end(), _pendingPlayers.begin(), _pendingPlayers.end());

	for (unsigned int i = 0; i < candidates.size(); ++i) {
		Player* p = candidates[i];
		if (p == minecraft->player) continue;
		if (!uuid.empty() && !p->uuid.empty() ? p->uuid == uuid : lowerString(p->name) == wantedName)
			return p;
	}
	return NULL;
}

void ServerSideNetworkHandler::kickPlayer(Player* player, int loginStatus)
{
	const RakNet::RakNetGUID guid = player->owner;

	// tell them why (the client shows it as soon as it arrives)
	RakNet::BitStream bitStream;
	LoginStatusPacket(loginStatus).write(&bitStream);
	rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, guid, false);

	// out of the game, saved (closing a connection ourselves doesn't report it back)
	onDisconnect(guid);
	rakPeer->CloseConnection(guid, true, 0, LOW_PRIORITY);
}

void ServerSideNetworkHandler::releaseAccountSession(Player* player)
{
#ifdef STANDALONE_SERVER
	if (!player || player->uuid.empty()) return;
	std::map<std::string, std::string>::iterator it = _accountSessions.find(player->uuid);
	if (it == _accountSessions.end()) return;
	AccountAuth::releaseSession(minecraft->accountsDbPath, it->first, it->second);
	_accountSessions.erase(it);
#endif
}

// Every few seconds: has anyone here logged in on another server since?
void ServerSideNetworkHandler::checkAccountSessions()
{
#ifdef STANDALONE_SERVER
	if (_accountSessions.empty() || minecraft->accountsDbPath.empty()) return;
	const unsigned int nowMs = RakNet::GetTimeMS();
	if (nowMs - _lastSessionCheckMs < 3000) return;
	_lastSessionCheckMs = nowMs;

	std::vector<std::string> taken = AccountAuth::findTakenOverSessions(minecraft->accountsDbPath, _accountSessions);
	for (unsigned int i = 0; i < taken.size(); ++i) {
		_accountSessions.erase(taken[i]);   // (theirs now: leave the row alone)
		if (Player* p = findPlayerByAccount("", taken[i], true)) {
			LOGI("%s logged in on another server: kicking\n", p->name.c_str());
			kickPlayer(p, LoginStatus::Kicked_LoggedInElsewhere);
		}
	}
#endif
}

// A client asking for its achievements and statistics, or telling us it
// opened its inventory (the one achievement only it can see)
void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, AchievementsPacket* packet)
{
	Player* player = getPlayer(source);
	if (!player) return;
	if (packet->bits == Achievements::REQUEST) {
		AchievementsPacket reply(player->achievements, player->stats);
		raknetInstance->send(source, reply);
	} else if (packet->bits == (uint64_t)Achievements::indexOf(Achievements::CLIENT_ACHIEVEMENT)) {
		Achievements::award(player, (int)packet->bits);
	}
}

// The overworld's weather, to one player (on joining, on changing dimension)
void ServerSideNetworkHandler::sendWeatherTo(const RakNet::RakNetGUID& guid)
{
	std::vector<Level*> levels = allLevels();
	for (unsigned int l = 0; l < levels.size(); ++l) {
		if (!levels[l]->hasWeather()) continue;
		LevelData* d = levels[l]->getLevelData();
		WeatherPacket packet(d->raining, d->thundering);
		raknetInstance->send(guid, packet);
		return;
	}
}
