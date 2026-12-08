#ifndef NET_MINECRAFT_NETWORK_PACKET__AchievementsPacket_H__
#define NET_MINECRAFT_NETWORK_PACKET__AchievementsPacket_H__

// Server -> client: the achievements the player has unlocked (one bit each,
// in Achievements::all()'s order), sent when they join and on every unlock,
// so their achievements screen is right. (The server's the one that keeps
// and saves them.)

#include "../Packet.h"
#include <stdint.h>

class AchievementsPacket : public Packet
{
public:
	uint64_t bits;

	AchievementsPacket() : bits(0) {}
	AchievementsPacket(uint64_t bits) : bits(bits) {}

	void write(RakNet::BitStream* bitStream)
	{
		bitStream->Write((RakNet::MessageID)(ID_USER_PACKET_ENUM + PACKET_ACHIEVEMENTS));
		bitStream->Write((uint32_t)(bits & 0xffffffffu));
		bitStream->Write((uint32_t)(bits >> 32));
	}

	void read(RakNet::BitStream* bitStream)
	{
		uint32_t lo = 0, hi = 0;
		bitStream->Read(lo);
		bitStream->Read(hi);
		bits = ((uint64_t)hi << 32) | lo;
	}

	void handle(const RakNet::RakNetGUID& source, NetEventCallback* callback)
	{
		callback->handle(source, (AchievementsPacket*)this);
	}
};

#endif /*NET_MINECRAFT_NETWORK_PACKET__AchievementsPacket_H__*/
