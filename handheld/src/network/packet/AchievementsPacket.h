#ifndef NET_MINECRAFT_NETWORK_PACKET__AchievementsPacket_H__
#define NET_MINECRAFT_NETWORK_PACKET__AchievementsPacket_H__

// Server -> client: the achievements the player has unlocked (one bit each,
// in Achievements::all()'s order) and their statistics, sent when they join,
// on every unlock and when asked, so their screens are right. (The server's
// the one that keeps and saves them.)
// Client -> server: bits = Achievements::REQUEST (send me mine), or the
// index of Achievements::CLIENT_ACHIEVEMENT (I opened my inventory).

#include "../Packet.h"
#include "../../world/achievement/Achievements.h"
#include <stdint.h>

class AchievementsPacket : public Packet
{
public:
	uint64_t bits;
	int stats[PlayerStats::NUM];

	AchievementsPacket() : bits(0) { for (int i = 0; i < PlayerStats::NUM; ++i) stats[i] = 0; }
	AchievementsPacket(uint64_t bits, const int* from = NULL) : bits(bits) {
		for (int i = 0; i < PlayerStats::NUM; ++i) stats[i] = from ? from[i] : 0;
	}

	void write(RakNet::BitStream* bitStream)
	{
		bitStream->Write((RakNet::MessageID)(ID_USER_PACKET_ENUM + PACKET_ACHIEVEMENTS));
		bitStream->Write((uint32_t)(bits & 0xffffffffu));
		bitStream->Write((uint32_t)(bits >> 32));
		bitStream->Write((unsigned char)PlayerStats::NUM);
		for (int i = 0; i < PlayerStats::NUM; ++i) bitStream->Write((int32_t)stats[i]);
	}

	void read(RakNet::BitStream* bitStream)
	{
		uint32_t lo = 0, hi = 0;
		bitStream->Read(lo);
		bitStream->Read(hi);
		bits = ((uint64_t)hi << 32) | lo;
		unsigned char n = 0;
		bitStream->Read(n);
		for (int i = 0; i < n; ++i) {
			int32_t v = 0;
			bitStream->Read(v);
			if (i < PlayerStats::NUM) stats[i] = v;
		}
	}

	void handle(const RakNet::RakNetGUID& source, NetEventCallback* callback)
	{
		callback->handle(source, (AchievementsPacket*)this);
	}
};

#endif /*NET_MINECRAFT_NETWORK_PACKET__AchievementsPacket_H__*/
