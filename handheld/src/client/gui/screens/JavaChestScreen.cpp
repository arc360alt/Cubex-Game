#include "JavaChestScreen.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../../world/level/Level.h"
#include "../../../world/inventory/ContainerMenu.h"
#include "../../../world/level/tile/entity/ChestTileEntity.h"
#include "../../../network/RakNetInstance.h"
#include "../../../network/packet/ContainerSetSlotPacket.h"
#include "../../../network/packet/ContainerClosePacket.h"

JavaChestScreen::JavaChestScreen(ChestTileEntity* chest)
:	JavaContainerScreen(0),
	chest(chest),
	menu(new ContainerMenu(chest, chest->runningId)),   // (opens the lid)
	rows(chest->getContainerSize() > 27 ? 6 : 3),
	containerClosed(false)
{
	// Java's chest panel: 17px of title, the rows, then the inventory
	panelH = 114 + rows * 18;
}

JavaChestScreen::~JavaChestScreen()
{
	delete menu;   // (closes the lid)
	if (chest->clientSideOnly)
		delete chest;   // a double chest's or a server's chest's copy
}

void JavaChestScreen::init()
{
	// (the server's slot updates come to the player's open menu; online,
	// its id is filled in right after)
	minecraft->player->containerMenu = menu;

	const int size = chest->getContainerSize();
	for (int i = 0; i < size && i < rows * 9; ++i)
		addSlot(Slot::CONTAINER, i, 8 + (i % 9) * 18, 18 + (i / 9) * 18);
	// (Java's: the inventory starts 13px under the chest's last row)
	addInventorySlots(rows * 18 + 31 - 84);
	JavaContainerScreen::init();
}

void JavaChestScreen::tick()
{
	JavaContainerScreen::tick();
	if (!minecraft->player->isAlive() || minecraft->player->removed)
		minecraft->setScreen(NULL);
}

void JavaChestScreen::removed()
{
	JavaContainerScreen::removed();
	if (containerClosed) return;
	containerClosed = true;
	// Close the chest (unless the server already has)
	Player* player = minecraft->player;
	if (player && player->containerMenu == menu) {
		if (minecraft->level && minecraft->level->isClientSide) {
			ContainerClosePacket packet(menu->containerId);
			minecraft->raknetInstance->send(packet);
		}
		player->containerMenu = NULL;   // (what Player::closeContainer does)
	}
}

ItemInstance JavaChestScreen::containerGet(int index) const
{
	ItemInstance* item = chest->getItem(index);
	return item ? *item : ItemInstance();
}

void JavaChestScreen::containerSet(int index, const ItemInstance& item)
{
	ItemInstance copy(item);
	chest->setItem(index, &copy);
	if (minecraft->level && minecraft->level->isClientSide) {
		ContainerSetSlotPacket p(menu->containerId, index, copy);
		minecraft->raknetInstance->send(p);
	}
}

// Java's chest shift-click: out of the chest into the inventory (from the
// hotbar's right-hand end back); from the inventory into the chest.
void JavaChestScreen::quickMove(int slot)
{
	const Slot& s = slots[slot];
	ItemInstance item = get(slot);
	if (isEmpty(item)) return;
	if (s.kind == Slot::CONTAINER) {
		moveInto(item, inventoryOrder(true, true));
	} else {
		std::vector<int> order;
		for (size_t i = 0; i < slots.size(); ++i)
			if (slots[i].kind == Slot::CONTAINER) order.push_back((int)i);
		moveInto(item, order);
	}
	set(slot, item);
}

void JavaChestScreen::renderPanelExtras(int mx, int my)
{
	drawLabel(rows > 3 ? "Large Chest" : "Chest", left + 8, top + 6);
	drawLabel("Inventory", left + 8, top + panelH - 96 + 2);
}
