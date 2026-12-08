#ifndef NET_MINECRAFT_NETWORK_PACKET__PlayerExhaustionPacket_H__
#define NET_MINECRAFT_NETWORK_PACKET__PlayerExhaustionPacket_H__

// Client -> server: hunger exhaustion from the player's own movement since the
// last one (sprinting, jumping, swimming). Only the client knows how it moved
// (the server just gets positions), so it adds this up and sends it about once
// a second. The server adds it to the player's food data; everything else that
// makes you hungry (fighting, getting hurt, breaking blocks, healing) happens
// on the server already.

#include "../Packet.h"

class PlayerExhaustionPacket : public Packet
{
public:
	float amount;

	PlayerExhaustionPacket() : amount(0) {}
	PlayerExhaustionPacket(float amount) : amount(amount) {}

	void write(RakNet::BitStream* bitStream)
	{
		bitStream->Write((RakNet::MessageID)(ID_USER_PACKET_ENUM + PACKET_PLAYEREXHAUSTION));
		bitStream->Write(amount);
	}

	void read(RakNet::BitStream* bitStream)
	{
		bitStream->Read(amount);
	}

	void handle(const RakNet::RakNetGUID& source, NetEventCallback* callback)
	{
		callback->handle(source, (PlayerExhaustionPacket*)this);
	}
};

#endif /*NET_MINECRAFT_NETWORK_PACKET__PlayerExhaustionPacket_H__*/
