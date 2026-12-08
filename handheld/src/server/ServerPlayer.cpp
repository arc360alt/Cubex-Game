#include "ServerPlayer.h"

#include "../network/RakNetInstance.h"
#include "../network/packet/ContainerOpenPacket.h"
#include "../network/packet/ContainerClosePacket.h"
#include "../network/packet/ContainerSetDataPacket.h"
#include "../network/packet/ContainerSetSlotPacket.h"
#include "../network/packet/ContainerSetContentPacket.h"
#include "../network/packet/ChatPacket.h"
#include "../network/packet/EntityEventPacket.h"
#include "../network/packet/SetFoodDataPacket.h"
#include "../network/packet/SetHealthPacket.h"
#include "../network/packet/TakeItemEntityPacket.h"
#include "../world/entity/item/ItemEntity.h"
#include "../client/Minecraft.h"
#include "../world/level/tile/entity/FurnaceTileEntity.h"
#include "../world/inventory/FurnaceMenu.h"
#include "../world/inventory/FillingContainer.h"
#include "../world/entity/player/Inventory.h"
#include "../world/inventory/ContainerMenu.h"
#include "../world/entity/EntityEvent.h"
#include "../network/packet/AnimatePacket.h"
#include "../world/level/tile/entity/ChestTileEntity.h"
#include "../network/packet/HurtArmorPacket.h"
#include "../network/packet/MovePlayerPacket.h"

#include <cmath>

ServerPlayer::ServerPlayer( Minecraft* minecraft, Level* level )
:   super(level, minecraft->isCreativeMode()),
	_mc(minecraft),
	_sentHealth(-999),
	_sentHunger(-999),
	_sentSaturation(-999.0f),
	_containerCounter(0),
	teleported(false)
{
	hasFakeInventory = true;
	footSize = 0;
}

ServerPlayer::~ServerPlayer() {
	setContainerMenu(NULL);
}

void ServerPlayer::stopSleepInBed(bool forcefulWakeUp, bool updateLevelList, bool saveRespawnPoint) {
	if(isSleeping()) {
		AnimatePacket packet(AnimatePacket::WAKE_UP, this);
		_mc->raknetInstance->send(owner, packet);
	}
	super::stopSleepInBed(forcefulWakeUp, updateLevelList, saveRespawnPoint);
}


void ServerPlayer::aiStep() {
    updateAttackAnim();
    super::aiStep();
}

void ServerPlayer::tick() {
	super::tick();

	if(!useItem.isNull())
		useItemDuration--;

	//LOGI("Server:tick. Cmenu: %p\n", containerMenu);
	if (containerMenu)
		containerMenu->broadcastChanges();

	if (health != _sentHealth) {
		_sentHealth = health;
		SetHealthPacket packet(health);
		_mc->raknetInstance->send(owner, packet);
	}

	const int hunger = foodData.getHunger();
	const float saturation = foodData.getSaturation();
	if (hunger != _sentHunger || std::fabs(saturation - _sentSaturation) >= 0.1f) {
		_sentHunger = hunger;
		_sentSaturation = saturation;
		SetFoodDataPacket packet(hunger, saturation);
		_mc->raknetInstance->send(owner, packet);
	}
}

void ServerPlayer::take( Entity* e, int orgCount ) {
	// Inventory::add() is a no-op when hasFakeInventory=true, so the server inventory
	// would stay empty and lose items if the client disconnects before its async sync
	// arrives.  Fix: add the picked-up item directly through the FillingContainer base
	// class, bypassing the hasFakeInventory shortcut, so the server is always current.
	if (e->isItemEntity()) {
		ItemInstance taken = static_cast<ItemEntity*>(e)->item;
		taken.count = orgCount;
		inventory->FillingContainer::add(&taken);
	}

	TakeItemEntityPacket packet(e->entityId, entityId);
	_mc->raknetInstance->send(packet);

	super::take(e, orgCount);
}

void ServerPlayer::hurtArmor(int dmg) {
    super::hurtArmor(dmg);
    HurtArmorPacket packet(dmg);
    _mc->raknetInstance->send(owner, packet);
}

void ServerPlayer::openContainer( ChestTileEntity* container) {
	LOGI("Client is opening a container\n");
	nextContainerCounter();
	ContainerOpenPacket packet(_containerCounter, ContainerType::CONTAINER, container->getName(), container->getContainerSize());
	_mc->raknetInstance->send(owner, packet);
	ContainerMenu* menu = new ContainerMenu(container, container->runningId);
	// (a double chest's container was made just for this: it goes with the menu)
	menu->ownsContainer = container->clientSideOnly;
	setContainerMenu(menu);
}

void ServerPlayer::openFurnace( FurnaceTileEntity* furnace ) {
	LOGI("Client is opening a furnace\n");
	nextContainerCounter();
	ContainerOpenPacket packet(_containerCounter, ContainerType::FURNACE, furnace->getName(), furnace->getContainerSize());
	_mc->raknetInstance->send(owner, packet);
	setContainerMenu(new FurnaceMenu(furnace));
}

void ServerPlayer::closeContainer() {
	LOGI("Client is closing a container\n");
	ContainerClosePacket packet(containerMenu->containerId);
	_mc->raknetInstance->send(owner, packet);
	doCloseContainer();
}

void ServerPlayer::doCloseContainer() {
	if (!containerMenu) {
		LOGE("Container is missing @ doCloseContainer!\n");
	}
	setContainerMenu(NULL);
}

bool ServerPlayer::hasResource( int id ) {
	return true;
}

//
// IContainerListener
//
void ServerPlayer::setContainerData( BaseContainerMenu* menu, int id, int value ) {
	ContainerSetDataPacket p(menu->containerId, id, value);
	_mc->raknetInstance->send(owner, p);
	//LOGI("Setting container data for id %d: %d\n", id, value);
}

void ServerPlayer::slotChanged( BaseContainerMenu* menu, int slot, const ItemInstance& item, bool isResultSlot ) {
	if (isResultSlot) return;
	ContainerSetSlotPacket p(menu->containerId, slot, item);
	_mc->raknetInstance->send(owner, p);
	//LOGI("Slot %d changed\n", slot);
}

void ServerPlayer::refreshContainer( BaseContainerMenu* menu, const std::vector<ItemInstance>& items ) {
	ContainerSetContentPacket p(menu->containerId, menu->getItems());
	_mc->raknetInstance->send(owner, p);
	//LOGI("Refreshing container with %d items\n", items.size());
}

void ServerPlayer::nextContainerCounter() {
	if (++_containerCounter >= 100)
		_containerCounter = 0;
}

void ServerPlayer::setContainerMenu( BaseContainerMenu* menu ) {
	if (containerMenu == menu)
		return;

	if (containerMenu)
		delete containerMenu;

	containerMenu = menu;
	if (containerMenu) {
		containerMenu->containerId = _containerCounter;
		containerMenu->setListener(this);
	}
}

void ServerPlayer::completeUsingItem() {
	EntityEventPacket p(entityId, EntityEvent::USE_ITEM_COMPLETE);
	_mc->raknetInstance->send(owner, p);
	super::completeUsingItem();
}

void ServerPlayer::teleportTo(float x, float y, float z) {
	super::teleportTo(x, y, z);
	teleported = true;
	MovePlayerPacket packet(entityId, this->x, this->y - heightOffset, this->z, xRot, yRot);
	_mc->raknetInstance->send(owner, packet);
}

void ServerPlayer::displayClientMessage( const std::string& messageId ) {
	ChatPacket package(messageId);
	_mc->raknetInstance->send(owner, package);
}
