#ifndef _MINECRAFT_NETWORK_RAKNETINSTANCE_H_
#define _MINECRAFT_NETWORK_RAKNETINSTANCE_H_

#include <vector>
#include <string>
#include "../raknet/RakNetTypes.h"
#include "../raknet/RakString.h"

namespace RakNet
{
	class RakPeerInterface;
}

class Packet;
class NetEventCallback;

// Lets a server decide who a broadcast reaches (see NetScope): asked for the
// clients in a dimension whenever a packet is broadcast with a scope set.
class BroadcastFilter
{
public:
	virtual ~BroadcastFilter() {}
	virtual void getClientsIn(int dimension, std::vector<RakNet::RakNetGUID>& out) = 0;
};

typedef struct PingedCompatibleServer
{
	RakNet::RakString name;
	RakNet::SystemAddress address;
	RakNet::TimeMS lastSeenTime;
	unsigned short latencyMs;
	bool isSpecial;
	int players, maxPlayers;   // -1: the server didn't say
} PingedCompatibleServer;
typedef std::vector<PingedCompatibleServer> ServerList;

class IRakNetInstance
{
public:
    virtual ~IRakNetInstance() {}
    
	virtual bool host(const std::string& localName, int port, int maxConnections = 4) { return false; }
	virtual bool connect(const char* host, int port) { return false; }
	virtual void setIsLoggedIn(bool status) {}

	virtual void pingForHosts(int port) {}
	virtual void stopPingForHosts() {}
	// Ask one server (by address or host name) how it is: it answers like a
	// LAN game does, and shows up in getServerList() with its latency.
	virtual void pingServer(const char* host, int port) {}
	virtual const ServerList& getServerList() { static ServerList l; return l; }
	virtual void clearServerList() {}
    
	virtual void disconnect() {}
    
	virtual void announceServer(const std::string& localName) {}
    
	virtual RakNet::RakPeerInterface* getPeer() { return NULL; }
	virtual bool isMyLocalGuid(const RakNet::RakNetGUID& guid) { return true; }
    
	virtual void runEvents(NetEventCallback* callback) {}
    
	virtual void send(Packet& packet) {}
	virtual void send(const RakNet::RakNetGUID& guid, Packet& packet) {}
    
	// @attn: Those delete the packet
	virtual void send(Packet* packet) {}
	virtual void send(const RakNet::RakNetGUID& guid, Packet* packet) {}
    
	virtual bool isServer() { return true; }
	virtual void setBroadcastFilter(BroadcastFilter* filter) {}
    virtual bool isProbablyBroken() { return false; }
	virtual void resetIsBroken() {}
};

class RakNetInstance: public IRakNetInstance
{
public:

	RakNetInstance();
	virtual ~RakNetInstance();

	bool host(const std::string& localName, int port, int maxConnections = 4);
	bool connect(const char* host, int port);
	void setIsLoggedIn(bool status);

	void pingForHosts(int basePort);
	void stopPingForHosts();
	void pingServer(const char* host, int port);
	const ServerList& getServerList();
	void clearServerList();

	void disconnect();

	void announceServer(const std::string& localName);
	// What the server list shows for us instead of our name (server.properties'
	// motd=), and whether a player plays on this machine (counts as one)
	static std::string motd;
	static bool hostPlays;

	RakNet::RakPeerInterface* getPeer();
	bool isMyLocalGuid(const RakNet::RakNetGUID& guid);

	void runEvents(NetEventCallback* callback);

	void send(Packet& packet);
	void send(const RakNet::RakNetGUID& guid, Packet& packet);

	// @attn: Those delete the packet
	void send(Packet* packet);
	void send(const RakNet::RakNetGUID& guid, Packet* packet);

	bool isServer() { return _isServer; }
	void setBroadcastFilter(BroadcastFilter* filter) { _broadcastFilter = filter; }
    bool isProbablyBroken();
	void resetIsBroken();

#ifdef _DEBUG
	const char* getPacketName(int packetId);
#else
	const char* getPacketName(int packetId) { return ""; }
#endif

private:
	int handleUnconnectedPong(const RakNet::RakString& data, RakNet::TimeMS sendPingTime, const RakNet::Packet*, const char* appid, bool insertAtBeginning);

	RakNet::RakPeerInterface*	rakPeer;
	RakNet::RakNetGUID			serverGuid;

	ServerList		availableServers;
	std::string		announcedName;
	RakNet::TimeMS	lastAnnounce;
	bool			isPingingForServers;
	int				pingPort;
	RakNet::TimeMS	lastPingTime;

	bool _isServer;
	bool _isLoggedIn;
	BroadcastFilter* _broadcastFilter;
};

#endif /*_MINECRAFT_NETWORK_RAKNETINSTANCE_H_*/
