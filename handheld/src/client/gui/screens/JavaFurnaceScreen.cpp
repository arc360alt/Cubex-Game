#include "JavaFurnaceScreen.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../../world/level/Level.h"
#include "../../../world/inventory/FurnaceMenu.h"
#include "../../../world/item/crafting/FurnaceRecipes.h"
#include "../../../world/level/tile/entity/FurnaceTileEntity.h"
#include "../../../network/RakNetInstance.h"
#include "../../../network/packet/ContainerSetSlotPacket.h"
#include "../../../network/packet/ContainerClosePacket.h"

JavaFurnaceScreen::JavaFurnaceScreen(FurnaceTileEntity* furnace)
:	JavaContainerScreen(0),
	furnace(furnace),
	menu(new FurnaceMenu(furnace)),
	containerClosed(false)
{
}

JavaFurnaceScreen::~JavaFurnaceScreen()
{
	delete menu;
	if (furnace->clientSideOnly)
		delete furnace;
}

void JavaFurnaceScreen::init()
{
	// (as BaseContainerScreen: the server's slot and progress updates come
	// to the player's open menu; online, its id is filled in right after)
	minecraft->player->containerMenu = menu;

	addSlot(Slot::CONTAINER, FurnaceTileEntity::SLOT_INGREDIENT, 56, 17);
	addSlot(Slot::CONTAINER, FurnaceTileEntity::SLOT_FUEL, 56, 53);
	addSlot(Slot::CONTAINER, FurnaceTileEntity::SLOT_RESULT, 116, 35);
	slots.back().big = true;
	addInventorySlots();
	JavaContainerScreen::init();
}

void JavaFurnaceScreen::tick()
{
	JavaContainerScreen::tick();
	if (!minecraft->player->isAlive() || minecraft->player->removed)
		minecraft->setScreen(NULL);
}

void JavaFurnaceScreen::removed()
{
	JavaContainerScreen::removed();
	if (containerClosed) return;
	containerClosed = true;
	// Close the furnace (unless it's already been closed, e.g. by the server)
	Player* player = minecraft->player;
	if (player && player->containerMenu == menu) {
		if (minecraft->level && minecraft->level->isClientSide) {
			ContainerClosePacket packet(menu->containerId);
			minecraft->raknetInstance->send(packet);
		}
		player->containerMenu = NULL;   // (what Player::closeContainer does)
	}
}

ItemInstance JavaFurnaceScreen::containerGet(int index) const
{
	ItemInstance* item = furnace->getItem(index);
	return item ? *item : ItemInstance();
}

void JavaFurnaceScreen::containerSet(int index, const ItemInstance& item)
{
	ItemInstance copy(item);
	furnace->setItem(index, &copy);
	if (minecraft->level && minecraft->level->isClientSide) {
		ContainerSetSlotPacket p(menu->containerId, index, copy);
		minecraft->raknetInstance->send(p);
	}
}

bool JavaFurnaceScreen::containerMayPlace(int index, const ItemInstance& item) const
{
	if (index == FurnaceTileEntity::SLOT_INGREDIENT) return true;   // (as Java: anything goes on top)
	if (index == FurnaceTileEntity::SLOT_FUEL) return FurnaceTileEntity::getBurnDuration(item) > 0;
	return false;   // the output
}

// Java's furnace shift-click: out of the furnace into the inventory (the
// output fills the hotbar from the right first); from the inventory,
// something that smelts goes on top, fuel goes below, the rest moves
// between the main inventory and the hotbar.
void JavaFurnaceScreen::quickMove(int slot)
{
	const Slot& s = slots[slot];
	ItemInstance item = get(slot);
	if (isEmpty(item)) return;
	if (s.kind == Slot::CONTAINER) {
		moveInto(item, inventoryOrder(true, s.index == FurnaceTileEntity::SLOT_RESULT));
		set(slot, item);
		return;
	}
	if (s.kind == Slot::INVENTORY) {
		std::vector<int> order;
		for (size_t i = 0; i < slots.size(); ++i) {
			if (slots[i].kind != Slot::CONTAINER) continue;
			if (slots[i].index == FurnaceTileEntity::SLOT_INGREDIENT && !FurnaceRecipes::getInstance()->getResult(item.id).isNull())
				order.push_back((int)i);
			else if (slots[i].index == FurnaceTileEntity::SLOT_FUEL && FurnaceTileEntity::getBurnDuration(item) > 0)
				order.push_back((int)i);
		}
		if (!order.empty()) {
			moveInto(item, order);
			set(slot, item);
			if (isEmpty(item)) return;
		}
	}
	JavaContainerScreen::quickMove(slot);
}

// A 14x14 flame: o the edge, y the middle
static const char* FLAME[14] = {
	"......o.......",
	".....oo.......",
	".....oyo......",
	"....oyyo...o..",
	"..o.oyyo..oo..",
	"..oooyyyo.oyo.",
	".ooyyyyyoooyo.",
	".oyyyyyyyoyyo.",
	"ooyyyyyyyyyyoo",
	"oyyyyyyyyyyyyo",
	"oyyyyyyyyyyyyo",
	"oyyyyyyyyyyyyo",
	".oyyyyyyyyyyo.",
	"..oooooooooo..",
};

void JavaFurnaceScreen::drawFlame(int x, int y, int lit)
{
	for (int r = 0; r < 14; ++r) {
		const bool burning = lit >= 0 && r >= 13 - lit;
		for (int c = 0; c < 14; ++c) {
			const char p = FLAME[r][c];
			if (p == '.') continue;
			int col;
			if (!burning) col = (int)0xff8b8b8b;
			else if (p == 'o') col = (int)0xffe05a10;
			else col = r < 9 ? (int)0xfff8a020 : (int)0xfffde050;
			// (runs of the same colour in one fill)
			int end = c + 1;
			while (end < 14 && FLAME[r][end] == p) ++end;
			fill(x + c, y + r, x + end, y + r + 1, col);
			c = end - 1;
		}
	}
}

void JavaFurnaceScreen::renderPanelExtras(int mx, int my)
{
	const std::string title = "Furnace";
	drawLabel(title, left + (panelW - minecraft->font->width(title)) / 2, top + 6);
	drawLabel("Inventory", left + 8, top + 72);

	drawFlame(left + 56, top + 36, furnace->isLit() ? furnace->getLitProgress(13) : -1);
	drawArrow(left + 79, top + 34, 24);
	const int done = furnace->getBurnProgress(24);
	if (done > 0) drawArrow(left + 79, top + 34, 24, (int)0xffffffff, done + 1);
}
