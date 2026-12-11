#ifndef _MINECRAFT_NETWORK_SERVERSIDENETWORKHANDLER_H_
#define _MINECRAFT_NETWORK_SERVERSIDENETWORKHANDLER_H_


#include "NetEventCallback.h"
#include "RakNetInstance.h"
#include "../raknet/RakNetTypes.h"
#include "../raknet/PacketPriority.h"
#include "../world/level/LevelListener.h"
#include <set>
#include <string>
#include <string>
#include <vector>
#include <map>

class Minecraft;
class Level;
class IRakNetInstance;
class Packet;
class Player;
namespace RakNet { class BitStream; }

// A dedicated server keeps one level per dimension: Minecraft::level is the
// overworld, and the nether and the end are made the first time someone goes
// there. Each player is in exactly one of them, and what happens in a level
// is only sent to the players in it (see NetScope and getClientsIn).
//
// A game hosted from the client has just its one level (the host's): when the
// host changes dimension the level is swapped over and everyone comes along.
class ServerSideNetworkHandler : public NetEventCallback, public LevelListener, public BroadcastFilter
{
public:
	// Operators by account UUID, from the dedicated server's server.properties
	// (ops=...). Lower case. Only logged-in players have a UUID, so these
	// need the server's accounts (accountsdb=) to be on.
	static std::set<std::string> configOperatorUuids;
	static void setConfigOperators(const std::string& list);   // comma/space separated
	// (everyone's chat: also used for achievement announcements)
	void broadcastChatMessage(const std::string& message);
	ServerSideNetworkHandler(Minecraft* minecraft, IRakNetInstance* raknetInstance);
	virtual ~ServerSideNetworkHandler();

	virtual void levelGenerated(Level* level);

	virtual void tileChanged(int x, int y, int z);
	virtual void tileBrightnessChanged(int x, int y, int z) { /* do nothing */ }
	virtual Packet* getAddPacketFromEntity(Entity* entity);
	virtual void entityAdded(Entity* e);
	virtual void entityRemoved(Entity* e);
	virtual void levelEvent(Player* source, int type, int x, int y, int z, int data);
	virtual void tileEvent(int x, int y, int z, int b0, int b1);

	// NetEventCallback
	virtual int packetScope(const RakNet::RakNetGUID& source);
	virtual void tick();
	virtual void hostChangedDimension();
	virtual void onShutdown();

	// BroadcastFilter
	virtual void getClientsIn(int dimension, std::vector<RakNet::RakNetGUID>& out);

	// The same events from the nether and end levels (see DimensionListener)
	void tileChanged(Level* from, int x, int y, int z);
	void entityAdded(Level* from, Entity* e);
	void entityRemoved(Level* from, Entity* e);
	void levelEvent(Level* from, Player* source, int type, int x, int y, int z, int data);
	void tileEvent(Level* from, int x, int y, int z, int b0, int b1);

	virtual void onNewClient(const RakNet::RakNetGUID& clientGuid);
	virtual void onDisconnect(const RakNet::RakNetGUID& guid);

	void onReady_ClientGeneration(const RakNet::RakNetGUID& source);
	void onReady_RequestedChunks(const RakNet::RakNetGUID& source);

	virtual void handle(const RakNet::RakNetGUID& source, LoginPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, ReadyPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, MovePlayerPacket* packet);
	//virtual void handle(const RakNet::RakNetGUID& source, PlaceBlockPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, RemoveBlockPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, PlayerExhaustionPacket* packet);
	//virtual void handle(const RakNet::RakNetGUID& source, ExplodePacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, RequestChunkPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, PlayerEquipmentPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, PlayerArmorEquipmentPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, SetHealthPacket* packet);
	//virtual void handle(const RakNet::RakNetGUID& source, TeleportEntityPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, InteractPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, AnimatePacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, UseItemPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, EntityEventPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, PlayerActionPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, RespawnPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, SendInventoryPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, DropItemPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, ChatPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, ContainerSetSlotPacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, ContainerClosePacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, SignUpdatePacket* packet);
	virtual void handle(const RakNet::RakNetGUID& source, AchievementsPacket* packet);
	void sendWeatherTo(const RakNet::RakNetGUID& guid);

	bool allowsIncomingConnections() { return _allowIncoming; }
	void allowIncomingConnections(bool doAllow);

	Player* popPendingPlayer(const RakNet::RakNetGUID& source);
private:

	void redistributePacket(Packet* packet, const RakNet::RakNetGUID& fromPlayer);
	void displayGameMessage(const std::string& message);
	// isHost: typed by the player whose game this is (singleplayer, or the
	// host of a LAN game): always allowed. Everyone else: operators only.
	bool handleChatCommand(Player* player, const std::string& message, bool isHost);
	bool isOperator(Player* player);
	Player* findPlayerByName(const std::string& name);

	Player* getPlayer(const RakNet::RakNetGUID& source);

	// --- dimensions ---
	bool hasSeparateDimensions() const;
	// The level the player behind `source` is in (the overworld if none yet).
	Level* levelFor(const RakNet::RakNetGUID& source);
	// The level for a dimension; the nether and end are made on first use.
	Level* getDimensionLevel(int dimension, bool create);
	std::vector<Level*> allLevels();
	int totalPlayerCount();
	int scopeOf(Level* level);
	// Send to everyone in the current NetScope (everyone if there's none) except `except`.
	void sendToScope(RakNet::BitStream* bitStream, PacketPriority priority, PacketReliability reliability, const RakNet::RakNetGUID& except);

	enum TravelMode { TRAVEL_NETHER_PORTAL, TRAVEL_END_PORTAL, TRAVEL_HOME, TRAVEL_KEEP_POSITION };
	void transferPlayer(Player* player, int dimension, TravelMode mode);
	// Everyone and everything in `level`, for a player who just arrived there.
	void sendLevelContents(Player* player, Level* level);
	void tickPortals(Level* level);

	// --- one session per account ---
	// Find whoever is already playing as this account (by uuid when there is one).
	Player* findPlayerByAccount(const std::string& name, const std::string& uuid, bool pending);
	void kickPlayer(Player* player, int loginStatus);
	void checkAccountSessions();
	void releaseAccountSession(Player* player);
private:

	Minecraft*					minecraft;
	Level*						level;
	IRakNetInstance*			raknetInstance;
	RakNet::RakPeerInterface*	rakPeer;

	std::vector<Player*> _pendingPlayers;
	bool _allowIncoming;
	std::map<std::string, unsigned int> _lastPlayerSaveMsByGuid;

	// Last server-accepted position per player entityId, used to sanity-check
	// incoming MovePlayerPackets (see handle(MovePlayerPacket*)).
	struct PlayerMoveState {
		float x, y, z;
		unsigned int lastMoveMs;
		PlayerMoveState() : x(0), y(0), z(0), lastMoveMs(0) {}
	};
	std::map<int, PlayerMoveState> _lastMoveStateByEntityId;

	Level* _netherLevel;
	Level* _endLevel;
	std::vector<LevelListener*> _dimensionListeners;

	// players standing in a portal: ticks spent there, and whether they've
	// already been through (cleared when they step out)
	struct PortalState {
		int ticks;
		bool cooldown;
		PortalState() : ticks(0), cooldown(false) {}
	};
	std::map<int, PortalState> _portalByEntityId;

	// account uuid -> this server's session token in the accounts database
	std::map<std::string, std::string> _accountSessions;
	std::string _serverId;
	unsigned int _lastSessionCheckMs;
};

#endif
