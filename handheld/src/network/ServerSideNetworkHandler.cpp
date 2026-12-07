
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
	level(NULL)
{
	allowIncomingConnections(false);
	rakPeer = raknetInstance->getPeer();
}

ServerSideNetworkHandler::~ServerSideNetworkHandler()
{
	if (level) {
		level->removeListener(this);
	}

	for (unsigned int i = 0; i < _pendingPlayers.size(); ++i)
		delete _pendingPlayers[i];
}

void ServerSideNetworkHandler::tileChanged(int x, int y, int z)
{
	//LOGI("tileChanged(%d, %d, %d)\n", x, y, z);

	// broadcast change event
	UpdateBlockPacket packet(x, y, z, level->getTile(x, y, z), level->getData(x, y, z));
	RakNet::BitStream bitStream;
	packet.write(&bitStream);
	rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, RakNet::UNASSIGNED_SYSTEM_ADDRESS, true);
}

Packet* ServerSideNetworkHandler::getAddPacketFromEntity( Entity* entity ) {
	if (entity->isMob() && !entity->isPlayer()) { //@fix: This code is duplicated. See if it can be unified.
		if (minecraft->player) {
			// I guess this should always be true, but it crashed somewhere in this
			// function once and I only see this one as a potential problem
			return new AddMobPacket((Mob*)entity);
		}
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
	rakPeer->Send(&bitStream, packet->priority, packet->reliability, 0, fromPlayer, true);
}

void ServerSideNetworkHandler::displayGameMessage(const std::string& message)
{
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
#ifndef STANDALONE_SERVER
	minecraft->gui.addMessage(message);
#endif
	ChatPacket packet(message, false);
	raknetInstance->send(packet);
}

bool ServerSideNetworkHandler::isOperator(Player* player)
{
	return player && level && level->getLevelStorage() && level->getLevelStorage()->isOperator(player->name);
}

Player* ServerSideNetworkHandler::findPlayerByName(const std::string& name)
{
	if (!level)
		return NULL;
	const std::string wanted = lowerString(name);
	for (unsigned int i = 0; i < level->players.size(); ++i) {
		Player* player = level->players[i];
		if (lowerString(player->name) == wanted)
			return player;
	}
	return NULL;
}

bool ServerSideNetworkHandler::handleChatCommand(Player* player, const std::string& message)
{
	std::vector<std::string> args = splitWords(message);
	if (args.empty())
		return true;

	const std::string command = lowerString(args[0]);
	LevelStorage* storage = level ? level->getLevelStorage() : NULL;
	const bool isSinglePlayerSession = level && !level->isClientSide && level->players.size() <= 1;
	const bool noOperatorsConfigured = storage && !storage->hasOperators();
	const bool playerIsOperator = isOperator(player);
	const bool canBootstrapOps = (command == "op") && noOperatorsConfigured;

	if (command == "help") {
		player->displayClientMessage("Commands: /help, /list, /op, /deop, /say, /time set, /tp, /setspawn, /gamemode, /findnearestvillage, /findneareststronghold, /findnearestfortress");
		return true;
	}

	if (command == "list") {
		std::stringstream names;
		names << "Players: ";
		for (unsigned int i = 0; i < level->players.size(); ++i) {
			if (i)
				names << ", ";
			names << level->players[i]->name;
		}
		player->displayClientMessage(names.str());
		return true;
	}

	if (!isSinglePlayerSession && !playerIsOperator && !canBootstrapOps) {
		player->displayClientMessage("You are not opped.");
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
		level->setTime(value);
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

	if (command == "findneareststronghold" || command == "findnearestfortress") {
		bool fortress = command == "findnearestfortress";
		const char* what = fortress ? "fortress" : "stronghold";
		ChunkSource* chunkSource = level->getChunkSource();
		int sx = 0, sy = 0, sz = 0;
		const int searchRadius = fortress ? 5000 : 100000;
		if (!chunkSource || !chunkSource->findNearestStructure(
				fortress ? ChunkSource::STRUCTURE_FORTRESS : ChunkSource::STRUCTURE_STRONGHOLD,
				(int)player->x, (int)player->z, searchRadius, sx, sy, sz)) {
			player->displayClientMessage(fortress ? "No fortress found (fortresses are in the nether)."
			                                      : "No stronghold found (strongholds are in infinite overworlds).");
			return true;
		}
		const float ddx = (float)sx - player->x, ddz = (float)sz - player->z;
		const int distance = (int)std::sqrt(ddx * ddx + ddz * ddz);
		std::stringstream msg;
		msg << "Nearest " << what << ": " << sx << " " << (sy + 1) << " " << sz << " (" << distance << " blocks away)";
		player->displayClientMessage(msg.str());
		return true;
	}

	if (command == "findnearestvillage") {
		ChunkSource* chunkSource = level->getChunkSource();
		int vx = 0, vy = 0, vz = 0;
		const int searchRadius = 10000;
		if (!chunkSource || !chunkSource->findNearestVillage((int)player->x, (int)player->z, searchRadius, vx, vy, vz)) {
			player->displayClientMessage("No village found within 10000 blocks.");
			return true;
		}
		const float ddx = (float)vx - player->x, ddz = (float)vz - player->z;
		const int distance = (int)std::sqrt(ddx * ddx + ddz * ddz);
		std::stringstream msg;
		msg << "Nearest village: " << vx << " " << (vy + 1) << " " << vz << " (" << distance << " blocks away)";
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
			target->moveTo(destination->x, destination->y, destination->z, target->yRot, target->xRot);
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
			target->moveTo((float)x + 0.5f, (float)y, (float)z + 0.5f, target->yRot, target->xRot);
			return true;
		}
		player->displayClientMessage("Usage: /tp <player> <target> or /tp [player] <x> <y> <z>");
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

	const PlayerList& players = level->players;
	for (unsigned int i = 0; i < players.size(); i++)
	{
		Player* player = players[i];

		if (player->owner == guid)
		{
			std::string message = player->name;
			message += " disconnected from the game";
			displayGameMessage(message);

			// Save the player's state (health, food, inventory, position)
			level->getLevelStorage()->saveServerPlayer(player);

			//RemoveEntityPacket packet(player->entityId);
			//raknetInstance->send(packet);
			player->reallyRemoveIfPlayer = true;
			level->removeEntity(player);
			//level->removePlayer(player);

			_lastMoveStateByEntityId.erase(player->entityId);
			_lastPlayerSaveMsByGuid.erase(guid.ToString());

			LOGI("&e@disc: %p", player);

			break;
		}
	}
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, LoginPacket* packet)
{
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
			if (findPlayerByName(authenticatedName) != NULL)
				loginStatus = LoginStatus::Failed_AlreadyConnected;
		} else {
			loginStatus = LoginStatus::Failed_NotAuthenticated;
		}
	}
#endif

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

	// broadcast the new player to all other players
	bitStream.Reset();
	AddPlayerPacket(newPlayer).write(&bitStream);
	rakPeer->Send(&bitStream, HIGH_PRIORITY, RELIABLE_ORDERED, 0, source, true);
}

//
// Messages to be sent after client has finished applying changes
//
void ServerSideNetworkHandler::onReady_RequestedChunks(const RakNet::RakNetGUID& source)
{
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
		MovePlayerPacket correction(entity->entityId, moveState.x, moveState.y, moveState.z, entity->yRot, entity->xRot);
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
	}
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, RequestChunkPacket* packet)
{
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
#ifndef STANDALONE_SERVER
	allowIncomingConnections(minecraft->options.serverVisible);
#else
	allowIncomingConnections(true);
#endif
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, PlayerEquipmentPacket* packet)
{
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
    if (!level) return;

    Player* player = getPlayer(source);
    if (!player) return;
    if (rakPeer->GetMyGUID() == player->owner) return;

    packet->fillIn(player);
    redistributePacket(packet, source);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, InteractPacket* packet) {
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
	if (!level) return;

	if (Entity* e = level->getEntity(packet->entityId))
		e->handleEntityEvent(packet->eventId);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, PlayerActionPacket* packet)
{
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
		break;
	}

	redistributePacket(packet, source);
}

void ServerSideNetworkHandler::handle( const RakNet::RakNetGUID& source, SendInventoryPacket* packet )
{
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

		if ((packet->extra & SendInventoryPacket::ExtraDrop) != 0) {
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
	if (!level) return;

	Entity* entity = level->getEntity(packet->entityId);
	if (entity && entity->isPlayer()) {
		Player* p = (Player*)entity;
		p->drop(new ItemInstance(packet->item), packet->dropType != 0);
	}
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, ChatPacket* packet)
{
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
		const bool isSinglePlayerSession = !level->isClientSide && level->players.size() <= 1;
		const bool isLocalChatSource = raknetInstance->isMyLocalGuid(source) || (player->owner == rakPeer->GetMyGUID());

		if (isSinglePlayerSession && isLocalChatSource) {
			handleChatCommand(player, message.substr(1));
		} else {
			player->displayClientMessage("Commands via chat are only available in singleplayer.");
		}
		return;
	}

	broadcastChatMessage("<" + player->name + "> " + message);
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, ContainerClosePacket* packet) {
	if (!level) return;

	Player* p = findPlayer(level, &source);
	if (!p) return;

	if (p != minecraft->player)
		static_cast<ServerPlayer*>(p)->doCloseContainer();
}

void ServerSideNetworkHandler::handle(const RakNet::RakNetGUID& source, ContainerSetSlotPacket* packet) {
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
	LevelEventPacket packet(type, x, y, z, data);
	redistributePacket(&packet, source? source->owner : rakPeer->GetMyGUID());
}

void ServerSideNetworkHandler::tileEvent( int x, int y, int z, int b0, int b1 )
{
	TileEventPacket packet(x, y, z, b0, b1);
	raknetInstance->send(packet);
}

Player* ServerSideNetworkHandler::getPlayer( const RakNet::RakNetGUID& source ) {
    for (unsigned int i = 0; i < level->players.size(); ++i)
        if (source == level->players[i]->owner) return level->players[i];
    return NULL;
}
