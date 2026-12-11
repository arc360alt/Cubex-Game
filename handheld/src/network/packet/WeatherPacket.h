#ifndef NET_MINECRAFT_NETWORK_PACKET__WeatherPacket_H__
#define NET_MINECRAFT_NETWORK_PACKET__WeatherPacket_H__

// Server -> client: the overworld's weather (when it changes, and when you
// join), or a lightning strike at x, y, z (for its flash, bolt and thunder).

#include "../Packet.h"

class WeatherPacket : public Packet
{
public:
	enum { STATE, LIGHTNING };
	unsigned char kind;
	bool raining, thundering;
	int x, y, z;

	WeatherPacket() : kind(STATE), raining(false), thundering(false), x(0), y(0), z(0) {}
	WeatherPacket(bool raining, bool thundering) : kind(STATE), raining(raining), thundering(thundering), x(0), y(0), z(0) {}
	WeatherPacket(int x, int y, int z) : kind(LIGHTNING), raining(true), thundering(true), x(x), y(y), z(z) {}

	void write(RakNet::BitStream* bitStream)
	{
		bitStream->Write((RakNet::MessageID)(ID_USER_PACKET_ENUM + PACKET_WEATHER));
		bitStream->Write(kind);
		bitStream->Write((unsigned char)((raining ? 1 : 0) | (thundering ? 2 : 0)));
		if (kind == LIGHTNING) {
			bitStream->Write(x);
			bitStream->Write(y);
			bitStream->Write(z);
		}
	}

	void read(RakNet::BitStream* bitStream)
	{
		unsigned char flags = 0;
		bitStream->Read(kind);
		bitStream->Read(flags);
		raining = (flags & 1) != 0;
		thundering = (flags & 2) != 0;
		if (kind == LIGHTNING) {
			bitStream->Read(x);
			bitStream->Read(y);
			bitStream->Read(z);
		}
	}

	void handle(const RakNet::RakNetGUID& source, NetEventCallback* callback)
	{
		callback->handle(source, (WeatherPacket*)this);
	}
};

#endif /*NET_MINECRAFT_NETWORK_PACKET__WeatherPacket_H__*/
