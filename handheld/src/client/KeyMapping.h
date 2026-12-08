#ifndef NET_MINECRAFT_CLIENT__KeyMapping_H__
#define NET_MINECRAFT_CLIENT__KeyMapping_H__

//package net.minecraft.client;
#include <string>

class KeyMapping
{
public:
    std::string name;
    int key;            // 0: not bound
    int defaultKey;

	KeyMapping() : key(0), defaultKey(0) {}

    KeyMapping(const std::string& name_, int key_)
	:	name(name_),
		key(key_),
		defaultKey(key_)
    {}
};

#endif /*NET_MINECRAFT_CLIENT__KeyMapping_H__*/
