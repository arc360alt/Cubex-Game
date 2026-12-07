#ifndef NET_MINECRAFT_NETWORK_PACKET__ChangeDimensionPacket_H__
#define NET_MINECRAFT_NETWORK_PACKET__ChangeDimensionPacket_H__

// Server -> client: you are now in `dimension`, at (x, y, z). The client
// swaps its level over (generating the new dimension's terrain from the seed,
// like it does for the overworld), drops everyone else it could see, and asks
// for the chunks around its new position; the server follows up with the
// players and entities that are there.

#include "../Packet.h"

class ChangeDimensionPacket : public Packet
{
public:
	int dimension;
	float x, y, z;
	float yRot, xRot;

	ChangeDimensionPacket() : dimension(0), x(0), y(0), z(0), yRot(0), xRot(0) {}

	ChangeDimensionPacket(int dimension, float x, float y, float z, float yRot, float xRot)
	:	dimension(dimension), x(x), y(y), z(z), yRot(yRot), xRot(xRot)
	{}

	void write(RakNet::BitStream* bitStream)
	{
		bitStream->Write((RakNet::MessageID)(ID_USER_PACKET_ENUM + PACKET_CHANGEDIMENSION));
		signed char dim = (signed char)dimension;
		bitStream->Write(dim);
		bitStream->Write(x);
		bitStream->Write(y);
		bitStream->Write(z);
		bitStream->Write(yRot);
		bitStream->Write(xRot);
	}

	void read(RakNet::BitStream* bitStream)
	{
		signed char dim = 0;
		bitStream->Read(dim);
		dimension = dim;
		bitStream->Read(x);
		bitStream->Read(y);
		bitStream->Read(z);
		bitStream->Read(yRot);
		bitStream->Read(xRot);
	}

	void handle(const RakNet::RakNetGUID& source, NetEventCallback* callback)
	{
		callback->handle(source, (ChangeDimensionPacket*)this);
	}
};

#endif /*NET_MINECRAFT_NETWORK_PACKET__ChangeDimensionPacket_H__*/
