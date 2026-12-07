#ifndef NET_MINECRAFT_NETWORK__NetScope_H__
#define NET_MINECRAFT_NETWORK__NetScope_H__

// Which dimension the server is working in right now. A dedicated server
// keeps a level per dimension (see ServerSideNetworkHandler), and a packet
// broadcast while one of them is ticking, or while handling a packet from a
// player in it, should only reach the players in that same dimension.
// RakNetInstance::send(Packet&) asks its BroadcastFilter about every client
// whenever the scope is set.
//
//     { NetScope scope(Dimension::NETHER); level->tick(); }

class NetScope
{
public:
	static const int ALL = -1000;   // no particular dimension: reach everyone

	explicit NetScope(int dimension) : _previous(_current) { _current = dimension; }
	~NetScope() { _current = _previous; }

	static int current() { return _current; }

private:
	NetScope(const NetScope&);
	NetScope& operator=(const NetScope&);

	int _previous;
	static int _current;
};

#endif /*NET_MINECRAFT_NETWORK__NetScope_H__*/
