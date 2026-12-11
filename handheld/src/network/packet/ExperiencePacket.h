#ifndef NET_MINECRAFT_NETWORK_PACKET__ExperiencePacket_H__
#define NET_MINECRAFT_NETWORK_PACKET__ExperiencePacket_H__

// Server -> client: your experience (level, how far into the next, total).

#include "../Packet.h"

class ExperiencePacket : public Packet
{
public:
	int level;
	float progress;
	int total;

	ExperiencePacket() : level(0), progress(0), total(0) {}
	ExperiencePacket(int level, float progress, int total) : level(level), progress(progress), total(total) {}

	void write(RakNet::BitStream* bitStream)
	{
		bitStream->Write((RakNet::MessageID)(ID_USER_PACKET_ENUM + PACKET_EXPERIENCE));
		bitStream->Write(level);
		bitStream->Write(progress);
		bitStream->Write(total);
	}

	void read(RakNet::BitStream* bitStream)
	{
		bitStream->Read(level);
		bitStream->Read(progress);
		bitStream->Read(total);
	}

	void handle(const RakNet::RakNetGUID& source, NetEventCallback* callback)
	{
		callback->handle(source, (ExperiencePacket*)this);
	}
};

#endif /*NET_MINECRAFT_NETWORK_PACKET__ExperiencePacket_H__*/
