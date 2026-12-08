#include "JavaInventoryScreen.h"
#include "../Font.h"
#include "../Gui.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../renderer/gles.h"
#include "../../renderer/Textures.h"
#include "../../renderer/entity/ItemRenderer.h"
#include "../../renderer/entity/EntityRenderDispatcher.h"
#include "../../../platform/time.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../platform/input/Mouse.h"
#include "../../../world/entity/player/Inventory.h"
#include "../../../network/RakNetInstance.h"
#include "../../../network/packet/SendInventoryPacket.h"
#include "../../../util/Mth.h"
#include "../../../world/inventory/CraftingContainer.h"
#include "../../../world/item/ArmorItem.h"
#include "../../../world/item/Item.h"
#include "../../../world/item/crafting/Recipes.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

// Java's container colours
static const int PANEL_BG    = (int)0xffc6c6c6;
static const int PANEL_LIGHT = (int)0xffffffff;
static const int PANEL_DARK  = (int)0xff555555;
static const int OUTLINE     = (int)0xff000000;
static const int SLOT_BG     = (int)0xff8b8b8b;
static const int SLOT_DARK   = (int)0xff373737;
static const int LABEL       = (int)0xff404040;
static const int HIGHLIGHT   = (int)0x80ffffff;

static const int PANEL_W = 176, PANEL_H = 166;
static const int DOUBLE_CLICK_MS = 250;

static bool empty(const ItemInstance& item) {
	return item.isNull() || item.count <= 0 || item.id <= 0;
}

bool JavaContainerScreen::isEmpty(const ItemInstance& item) { return empty(item); }

static bool canStack(const ItemInstance& a, const ItemInstance& b) {
	return !empty(a) && !empty(b) && ItemInstance::isStackable(&a, &b);
}

// Java's numbering -> our storage slot: the hotbar (0-8) lives in the
// storage slots Inventory::pinHotbar() gave it, the rest (9-35) where they are.
static int storageSlot(int javaIndex) {
	return javaIndex < 9 ? Inventory::HOTBAR_STORAGE_START + javaIndex : javaIndex;
}

JavaContainerScreen::JavaContainerScreen(int gridSize)
:	panelW(PANEL_W), panelH(PANEL_H),
	gridSize(gridSize),
	pixelScale(1), left(0), top(0),
	dragging(false), dragRight(false), dragStart(-1),
	lastClickSlot(-1), lastClickTime(0),
	closed(false)
{
	for (int i = 0; i < 36; ++i) invSlots[i] = -1;
}

JavaContainerScreen::~JavaContainerScreen()
{
}

void JavaContainerScreen::init()
{
	// The hotbar gets storage slots of its own while we're open (see Inventory.h)
	minecraft->player->inventory->pinHotbar();
	updateResult();
}

void JavaContainerScreen::setupPositions()
{
	// A whole number of screen pixels per panel pixel (the panel is drawn at
	// Java's own 176x166 and scaled up, like Java's GUI scale), as big as fits
	// but no bigger than the game's GUI scale.
	const int devW = minecraft->width, devH = minecraft->height;
	int k = Mth::Min(devW / panelW, devH / panelH);
	k = Mth::Min(k, Mth::Max(1, (int)(Gui::GuiScale + 0.5f)));
	pixelScale = Mth::Max(1, k);
	left = (devW / pixelScale - panelW) / 2;
	top = (devH / pixelScale - panelH) / 2;
}

//
// Slots
//
void JavaContainerScreen::addSlot(Slot::Kind kind, int index, int x, int y)
{
	Slot s;
	s.kind = kind;
	s.index = index;
	s.x = x;
	s.y = y;
	s.big = false;
	if (kind == Slot::INVENTORY) invSlots[index] = (int)slots.size();
	slots.push_back(s);
}

void JavaContainerScreen::clearSlots()
{
	slots.clear();
	for (int i = 0; i < 36; ++i) invSlots[i] = -1;
}

void JavaContainerScreen::addInventorySlots(int dy)
{
	for (int r = 0; r < 3; ++r)
		for (int c = 0; c < 9; ++c)
			addSlot(Slot::INVENTORY, 9 + r * 9 + c, 8 + c * 18, 84 + dy + r * 18);
	for (int c = 0; c < 9; ++c)
		addSlot(Slot::INVENTORY, c, 8 + c * 18, 142 + dy);
}

void JavaContainerScreen::addGridSlots(int x, int y, int resultX, int resultY)
{
	for (int r = 0; r < gridSize; ++r)
		for (int c = 0; c < gridSize; ++c)
			addSlot(Slot::CRAFT, r * gridSize + c, x + c * 18, y + r * 18);
	addSlot(Slot::RESULT, 0, resultX, resultY);
	slots.back().big = gridSize == 3;   // (the table's is the big one)
}

ItemInstance JavaContainerScreen::get(int slot) const
{
	const Slot& s = slots[slot];
	switch (s.kind) {
	case Slot::INVENTORY: {
		ItemInstance* item = minecraft->player->inventory->getItem(storageSlot(s.index));
		return (item && !empty(*item)) ? *item : ItemInstance();
	}
	case Slot::ARMOR: {
		ItemInstance* item = minecraft->player->getArmor(s.index);
		return (item && !empty(*item)) ? *item : ItemInstance();
	}
	case Slot::CRAFT:
		return grid[s.index];
	case Slot::RESULT:
		return result;
	case Slot::CONTAINER: {
		const ItemInstance item = containerGet(s.index);
		return empty(item) ? ItemInstance() : item;
	}
	case Slot::CATALOG: {
		const ItemInstance item = catalogGet(s.index);
		return empty(item) ? ItemInstance() : item;
	}
	case Slot::TRASH:
		break;
	}
	return ItemInstance();
}

void JavaContainerScreen::set(int slot, const ItemInstance& item)
{
	const Slot& s = slots[slot];
	const bool none = empty(item);
	switch (s.kind) {
	case Slot::INVENTORY: {
		Inventory* inv = minecraft->player->inventory;
		const int st = storageSlot(s.index);
		if (none) {
			if (inv->getItem(st)) inv->clearSlot(st);
		} else {
			ItemInstance copy(item);
			inv->setItem(st, &copy);
		}
		inv->relinkPinnedHotbar();   // (clearSlot() unlinks an emptied slot)
		break;
	}
	case Slot::ARMOR:
		minecraft->player->setArmor(s.index, none ? NULL : &item);
		break;
	case Slot::CRAFT:
		grid[s.index] = none ? ItemInstance() : item;
		updateResult();
		break;
	case Slot::CONTAINER:
		containerSet(s.index, none ? ItemInstance() : item);
		break;
	case Slot::RESULT:
	case Slot::CATALOG:
	case Slot::TRASH:
		break;
	}
}

bool JavaContainerScreen::mayPlace(int slot, const ItemInstance& item) const
{
	const Slot& s = slots[slot];
	if (s.kind == Slot::RESULT || s.kind == Slot::CATALOG || s.kind == Slot::TRASH) return false;
	if (s.kind == Slot::CONTAINER) return containerMayPlace(s.index, item);
	if (s.kind == Slot::ARMOR)
		return ItemInstance::isArmorItem(&item) && ((ArmorItem*)item.getItem())->slot == s.index;
	return true;
}

int JavaContainerScreen::maxStack(int slot, const ItemInstance& item) const
{
	return slots[slot].kind == Slot::ARMOR ? 1 : item.getMaxStackSize();
}

int JavaContainerScreen::slotAt(int px, int py) const
{
	for (size_t i = 0; i < slots.size(); ++i) {
		const int x = left + slots[i].x, y = top + slots[i].y;
		if (px >= x - 1 && px < x + 17 && py >= y - 1 && py < y + 17)
			return (int)i;
	}
	return -1;
}

void JavaContainerScreen::mousePanel(int& px, int& py) const
{
	px = Mouse::getX() / pixelScale;
	py = Mouse::getY() / pixelScale;
}

//
// Crafting
//
void JavaContainerScreen::updateResult()
{
	if (gridSize <= 0) { result = ItemInstance(); return; }
	CraftingContainer container(gridSize, gridSize);
	for (int i = 0; i < gridSize * gridSize; ++i)
		container.setItem(i, grid[i]);
	result = Recipes::getInstance()->getItemFor(&container);
	if (empty(result)) result = ItemInstance();
}

// One of everything in the grid used up (what's left of a bucket stays).
void JavaContainerScreen::consumeGrid()
{
	for (int i = 0; i < gridSize * gridSize; ++i) {
		if (empty(grid[i])) continue;
		Item* item = Item::items[grid[i].id];
		Item* remains = (item && item->hasCraftingRemainingItem()) ? item->getCraftingRemainingItem() : NULL;
		if (--grid[i].count <= 0) grid[i] = ItemInstance();
		if (remains) {
			ItemInstance r(remains);
			if (empty(grid[i])) grid[i] = r;
			else returnToInventory(r);
		}
	}
	updateResult();
}

void JavaContainerScreen::takeResult(bool all)
{
	if (empty(result)) return;
	if (!all) {
		if (empty(carried)) carried = result;
		else if (canStack(carried, result) && carried.count + result.count <= carried.getMaxStackSize())
			carried.count += result.count;
		else return;
		consumeGrid();
		return;
	}

	// shift-click: craft as many as fit, into the hotbar first (from the right)
	const std::vector<int> order = inventoryOrder(true, true);
	for (int n = 0; n < 64 && !empty(result); ++n) {
		ItemInstance made = result;
		// only if all of it fits
		int room = 0;
		for (size_t i = 0; i < order.size(); ++i) {
			ItemInstance in = get(order[i]);
			if (empty(in)) room += made.getMaxStackSize();
			else if (canStack(in, made)) room += Mth::Max(0, in.getMaxStackSize() - in.count);
		}
		if (room < made.count) break;
		const ItemInstance was = made;
		moveInto(made, order);
		consumeGrid();
		// (stop if what the grid makes changes, as Java does)
		if (empty(result) || result.id != was.id || result.getAuxValue() != was.getAuxValue()) break;
	}
}

//
// Moving items about
//
std::vector<int> JavaContainerScreen::inventoryOrder(bool mainFirst, bool reverse) const
{
	std::vector<int> out;
	if (mainFirst) {
		for (int i = 9; i < 36; ++i) out.push_back(invSlots[i]);
		for (int i = 0; i < 9; ++i) out.push_back(invSlots[i]);
	} else {
		for (int i = 0; i < 36; ++i) out.push_back(invSlots[i]);
	}
	if (reverse) std::reverse(out.begin(), out.end());
	// (a screen showing only part of the inventory hasn't got the rest)
	out.erase(std::remove(out.begin(), out.end(), -1), out.end());
	return out;
}

// Java's moveItemStackTo: top up the stacks it goes with, then empty slots.
bool JavaContainerScreen::moveInto(ItemInstance& item, const std::vector<int>& order)
{
	if (empty(item)) return true;
	if (item.isStackable()) {
		for (size_t i = 0; i < order.size() && item.count > 0; ++i) {
			ItemInstance in = get(order[i]);
			if (!canStack(in, item) || !mayPlace(order[i], item)) continue;
			const int n = Mth::Min(item.count, maxStack(order[i], in) - in.count);
			if (n <= 0) continue;
			in.count += n;
			item.count -= n;
			set(order[i], in);
		}
	}
	for (size_t i = 0; i < order.size() && item.count > 0; ++i) {
		if (!empty(get(order[i])) || !mayPlace(order[i], item)) continue;
		ItemInstance put = item;
		put.count = Mth::Min(item.count, maxStack(order[i], item));
		item.count -= put.count;
		set(order[i], put);
	}
	if (item.count <= 0) {
		item = ItemInstance();
		return true;
	}
	return false;
}

bool JavaContainerScreen::returnToInventory(ItemInstance& item)
{
	if (moveInto(item, inventoryOrder(false, false))) return true;
	minecraft->player->drop(new ItemInstance(item), false);
	item = ItemInstance();
	return false;
}

void JavaContainerScreen::quickMove(int slot)
{
	const Slot& s = slots[slot];
	if (s.kind == Slot::RESULT) {
		takeResult(true);
		return;
	}
	ItemInstance item = get(slot);
	if (empty(item)) return;
	if (s.kind == Slot::INVENTORY) {
		// main inventory <-> hotbar
		std::vector<int> order;
		const int from = s.index >= 9 ? 0 : 9, to = s.index >= 9 ? 9 : 36;
		for (int i = from; i < to; ++i) if (invSlots[i] >= 0) order.push_back(invSlots[i]);
		moveInto(item, order);
	} else {
		moveInto(item, inventoryOrder(true, false));
	}
	set(slot, item);
}

// A plain left/right click on a slot (Java's "pickup").
void JavaContainerScreen::clickSlot(int slot, bool right)
{
	if (slots[slot].kind == Slot::RESULT) {
		takeResult(false);
		return;
	}
	ItemInstance in = get(slot);
	if (empty(carried)) {
		if (empty(in)) return;
		const int take = right ? (in.count + 1) / 2 : in.count;
		carried = in;
		carried.count = take;
		in.count -= take;
		set(slot, in);
	} else if (empty(in)) {
		if (!mayPlace(slot, carried)) return;
		ItemInstance put = carried;
		put.count = Mth::Min(right ? 1 : carried.count, maxStack(slot, carried));
		carried.count -= put.count;
		set(slot, put);
	} else if (canStack(in, carried)) {
		if (!mayPlace(slot, carried)) {
			// an output (the furnace's): take what fits in your hand
			const int n = Mth::Min(in.count, carried.getMaxStackSize() - carried.count);
			if (n <= 0) return;
			carried.count += n;
			in.count -= n;
			set(slot, in);
			return;
		}
		const int n = Mth::Min(right ? 1 : carried.count, maxStack(slot, in) - in.count);
		if (n <= 0) return;
		in.count += n;
		carried.count -= n;
		set(slot, in);
	} else if (mayPlace(slot, carried) && carried.count <= maxStack(slot, carried)) {
		set(slot, carried);   // swap
		carried = in;
	}
	if (carried.count <= 0) carried = ItemInstance();
}

// Double-click: gather the same item from everywhere (partial stacks first).
void JavaContainerScreen::collectToCarried()
{
	if (empty(carried) || !carried.isStackable()) return;
	const int max = carried.getMaxStackSize();
	for (int pass = 0; pass < 2; ++pass) {
		for (size_t i = 0; i < slots.size() && carried.count < max; ++i) {
			const Slot::Kind k = slots[i].kind;
			if (k == Slot::RESULT || k == Slot::CATALOG || k == Slot::TRASH) continue;
			if (k == Slot::CONTAINER && !mayPlace((int)i, carried)) continue;   // (outputs)
			ItemInstance in = get((int)i);
			if (!canStack(in, carried)) continue;
			if (pass == 0 && in.count >= in.getMaxStackSize()) continue;
			const int n = Mth::Min(max - carried.count, in.count);
			in.count -= n;
			carried.count += n;
			set((int)i, in);
		}
	}
}

void JavaContainerScreen::dropCarried(bool wholeStack)
{
	if (empty(carried)) return;
	ItemInstance d = carried;
	if (!wholeStack) d.count = 1;
	carried.count -= d.count;
	if (carried.count <= 0) carried = ItemInstance();
	minecraft->player->drop(new ItemInstance(d), false);
}

void JavaContainerScreen::dropFromSlot(int slot, bool wholeStack)
{
	if (slots[slot].kind == Slot::RESULT || slots[slot].kind == Slot::CATALOG || slots[slot].kind == Slot::TRASH) return;
	ItemInstance in = get(slot);
	if (empty(in)) return;
	ItemInstance d = in;
	if (!wholeStack) d.count = 1;
	in.count -= d.count;
	set(slot, in);
	minecraft->player->drop(new ItemInstance(d), false);
}

void JavaContainerScreen::swapWithHotbar(int slot, int hotbar)
{
	const int target = invSlots[hotbar];
	if (slot == target || target < 0) return;
	if (slots[slot].kind == Slot::CATALOG || slots[slot].kind == Slot::TRASH) return;
	if (slots[slot].kind == Slot::RESULT) {
		// craft straight into an empty hotbar slot
		if (!empty(get(target)) || empty(result)) return;
		set(target, result);
		consumeGrid();
		return;
	}
	ItemInstance a = get(slot), b = get(target);
	if (!empty(b) && (!mayPlace(slot, b) || b.count > maxStack(slot, b))) return;
	set(slot, b);
	set(target, a);
}

void JavaContainerScreen::afterChange()
{
	minecraft->gui.inventoryUpdated();
}

//
// Input
//
void JavaContainerScreen::mouseClicked(int x, int y, int buttonNum)
{
	const bool right = buttonNum == MouseAction::ACTION_RIGHT;
	if (!right && buttonNum != MouseAction::ACTION_LEFT) return;
	if (dragging) return;

	int px, py;
	mousePanel(px, py);
	const int slot = slotAt(px, py);
	if (slot < 0) {
		// outside the panel: throw what you're holding (right: just one)
		if (!insidePanel(px, py)) dropCarried(!right);
		lastClickSlot = -1;
		return;
	}

	const int now = getTimeMs();
	const bool doubleClick = !right && slot == lastClickSlot && now - lastClickTime < DOUBLE_CLICK_MS;
	lastClickSlot = slot;
	lastClickTime = now;

	if (customClick(slot, right, Keyboard::isKeyDown(Keyboard::KEY_LSHIFT))) {
		lastClickSlot = -1;
		afterChange();
		return;
	}

	if (doubleClick && !empty(carried) && slots[slot].kind != Slot::RESULT) {
		collectToCarried();
		lastClickSlot = -1;
	} else if (Keyboard::isKeyDown(Keyboard::KEY_LSHIFT)) {
		quickMove(slot);
	} else if (!empty(carried) && slots[slot].kind != Slot::RESULT) {
		// might be the start of a drag to spread the stack; we'll see on release
		dragging = true;
		dragRight = right;
		dragStart = slot;
		dragSlots.clear();
		dragSlots.push_back(slot);
		return;
	} else {
		clickSlot(slot, right);
	}
	afterChange();
}

void JavaContainerScreen::mouseReleased(int x, int y, int buttonNum)
{
	if (!dragging) return;
	if ((buttonNum == MouseAction::ACTION_RIGHT) != dragRight) return;
	dragging = false;

	if (dragSlots.size() <= 1) {
		clickSlot(dragStart, dragRight);
		afterChange();
		return;
	}

	// Spread: left drag shares the stack out evenly, right drag puts one in each
	std::vector<int> valid;
	for (size_t i = 0; i < dragSlots.size(); ++i) {
		const ItemInstance in = get(dragSlots[i]);
		if (mayPlace(dragSlots[i], carried) && (empty(in) || canStack(in, carried)))
			valid.push_back(dragSlots[i]);
	}
	if (valid.empty()) return;
	const int per = dragRight ? 1 : Mth::Max(1, carried.count / (int)valid.size());
	for (size_t i = 0; i < valid.size() && !empty(carried); ++i) {
		ItemInstance in = get(valid[i]);
		const int have = empty(in) ? 0 : in.count;
		const int n = Mth::Min(Mth::Min(per, carried.count), maxStack(valid[i], carried) - have);
		if (n <= 0) continue;
		ItemInstance put = carried;
		put.count = have + n;
		carried.count -= n;
		set(valid[i], put);
	}
	if (carried.count <= 0) carried = ItemInstance();
	afterChange();
}

void JavaContainerScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE || key == minecraft->options.keyBuild.key) {
		minecraft->setScreen(NULL);
		return;
	}
	if (!empty(carried) || dragging) return;
	int px, py;
	mousePanel(px, py);
	const int slot = slotAt(px, py);
	if (slot < 0) return;
	if (customKey(slot, key)) { afterChange(); return; }
	const int hotbar = minecraft->options.hotbarSlotForKey(key);
	if (hotbar >= 0) swapWithHotbar(slot, hotbar);
	else if (key == minecraft->options.keyDrop.key) dropFromSlot(slot, Keyboard::isKeyDown(Keyboard::KEY_LSHIFT));
	else return;
	afterChange();
}

bool JavaContainerScreen::handleBackEvent(bool isDown)
{
	if (!isDown) minecraft->setScreen(NULL);
	return true;
}

void JavaContainerScreen::tick()
{
	// (picking something up while we're open can relink the hotbar)
	if (minecraft->player) minecraft->player->inventory->relinkPinnedHotbar();
}

// Closing: what's in your hand and in the grid goes back into the inventory
// (or on the ground if it's full), as in Java.
void JavaContainerScreen::removed()
{
	if (closed || !minecraft->player) return;
	closed = true;
	dragging = false;
	if (!empty(carried)) returnToInventory(carried);
	carried = ItemInstance();
	for (int i = 0; i < gridSize * gridSize; ++i) {
		if (!empty(grid[i])) returnToInventory(grid[i]);
		grid[i] = ItemInstance();
	}
	result = ItemInstance();
	minecraft->player->inventory->relinkPinnedHotbar();
	minecraft->gui.inventoryUpdated();

	// Online: tell the server now rather than at the next sync
	if (minecraft->isOnlineClient()) {
		SendInventoryPacket packet(minecraft->player, false);
		minecraft->raknetInstance->send(packet);
	}
}

//
// Drawing (all in panel pixels: the matrix is scaled in render())
//
void JavaContainerScreen::drawPanel(int x0, int y0, int x1, int y1)
{
	// black outline with clipped corners, white top-left bevel, grey bottom-right
	fill(x0 + 2, y0, x1 - 3, y0 + 1, OUTLINE);
	fill(x0 + 3, y1 - 1, x1 - 2, y1, OUTLINE);
	fill(x0, y0 + 2, x0 + 1, y1 - 3, OUTLINE);
	fill(x1 - 1, y0 + 3, x1, y1 - 2, OUTLINE);
	fill(x0 + 1, y0 + 1, x0 + 2, y0 + 2, OUTLINE);
	fill(x1 - 3, y0 + 1, x1 - 2, y0 + 2, OUTLINE);
	fill(x1 - 2, y0 + 2, x1 - 1, y0 + 3, OUTLINE);
	fill(x0 + 1, y1 - 3, x0 + 2, y1 - 2, OUTLINE);
	fill(x0 + 2, y1 - 2, x0 + 3, y1 - 1, OUTLINE);
	fill(x1 - 2, y1 - 2, x1 - 1, y1 - 1, OUTLINE);

	fill(x0 + 1, y0 + 2, x1 - 1, y1 - 2, PANEL_BG);
	fill(x0 + 2, y0 + 1, x1 - 2, y1 - 1, PANEL_BG);
	fill(x0 + 2, y0 + 1, x1 - 3, y0 + 3, PANEL_LIGHT);
	fill(x0 + 1, y0 + 2, x0 + 3, y1 - 3, PANEL_LIGHT);
	fill(x0 + 3, y1 - 3, x1 - 2, y1 - 1, PANEL_DARK);
	fill(x1 - 3, y0 + 3, x1 - 1, y1 - 2, PANEL_DARK);
}

void JavaContainerScreen::drawSlotFrame(int x, int y, int size)
{
	fill(x, y, x + size, y + size, SLOT_BG);
	fill(x, y, x + size - 1, y + 1, SLOT_DARK);
	fill(x, y, x + 1, y + size - 1, SLOT_DARK);
	fill(x + 1, y + size - 1, x + size, y + size, PANEL_LIGHT);
	fill(x + size - 1, y + 1, x + size, y + size, PANEL_LIGHT);
}

void JavaContainerScreen::drawArrow(int x, int y, int length, int color, int shown)
{
	// pointing right, 15 high; only the first `shown` pixels (a progress bar)
	if (shown < 0) shown = length;
	const int shaft = length - 7;
	fill(x, y + 5, x + Mth::Min(shaft, shown), y + 10, color);
	for (int i = 0; i < 7 && shaft + i < shown; ++i)
		fill(x + shaft + i, y + 1 + i, x + shaft + 1 + i, y + 14 - i, color);
}

void JavaContainerScreen::drawLabel(const std::string& text, int x, int y)
{
	minecraft->font->draw(text, (float)x, (float)y, LABEL);
}

void JavaContainerScreen::renderItem(const ItemInstance& item, int x, int y)
{
	glDisable2(GL_DEPTH_TEST);
	glColor4f2(1, 1, 1, 1);
	ItemRenderer::renderGuiItem(minecraft->font, minecraft->textures, &item, (float)x, (float)y, true);
	glDisable2(GL_TEXTURE_2D);
	ItemRenderer::renderGuiItemDecorations(&item, (float)x, (float)y);
	glEnable2(GL_TEXTURE_2D);
	if (item.count > 1) {
		char buf[16];
		sprintf(buf, "%d", item.count);
		const int w = minecraft->font->width(buf);
		minecraft->font->drawShadow(buf, (float)(x + 17 - w), (float)(y + 9), 0xffffffff);
	}
	glColor4f2(1, 1, 1, 1);
}

void JavaContainerScreen::renderSlot(int slot, bool hovered, bool inDrag)
{
	const Slot& s = slots[slot];
	const int x = left + s.x, y = top + s.y;
	if (s.big) drawSlotFrame(x - 5, y - 5, 26);
	else drawSlotFrame(x - 1, y - 1, 18);

	const ItemInstance item = get(slot);
	if (!empty(item)) {
		renderItem(item, x, y);
	} else if (s.kind == Slot::ARMOR) {
		// the empty helmet/chestplate/leggings/boots outline
		minecraft->textures->loadAndBindTexture("gui/items.png");
		glColor4f2(1, 1, 1, 1);
		blit(x, y, 15 * 16, s.index * 16, 16, 16, 16, 16);
	} else if (s.kind == Slot::TRASH) {
		// a red cross
		for (int i = 0; i < 10; ++i) {
			fill(x + 3 + i, y + 3 + i, x + 5 + i, y + 4 + i, (int)0xffc03030);
			fill(x + 11 - i, y + 3 + i, x + 13 - i, y + 4 + i, (int)0xffc03030);
		}
	}
	if (hovered || inDrag)
		fill(x, y, x + 16, y + 16, HIGHLIGHT);
}

void JavaContainerScreen::renderTooltip(const std::string& text, int x, int y)
{
	const int w = minecraft->font->width(text);
	const int screenW = minecraft->width / pixelScale;
	if (x + w + 4 > screenW) x = Mth::Max(4, x - 28 - w);
	if (y < 4) y = 4;
	const int h = 8;
	const int bg = (int)0xf0100010, b1 = (int)0x505000ff, b2 = (int)0x5028007f;
	fill(x - 3, y - 4, x + w + 3, y - 3, bg);
	fill(x - 3, y + h + 3, x + w + 3, y + h + 4, bg);
	fill(x - 3, y - 3, x + w + 3, y + h + 3, bg);
	fill(x - 4, y - 3, x - 3, y + h + 3, bg);
	fill(x + w + 3, y - 3, x + w + 4, y + h + 3, bg);
	fillGradient(x - 3, y - 2, x - 2, y + h + 2, b1, b2);
	fillGradient(x + w + 2, y - 2, x + w + 3, y + h + 2, b1, b2);
	fill(x - 3, y - 3, x + w + 3, y - 2, b1);
	fill(x - 3, y + h + 2, x + w + 3, y + h + 3, b2);
	minecraft->font->drawShadow(text, (float)x, (float)y, 0xffffffff);
}

void JavaContainerScreen::render(int xm, int ym, float a)
{
	renderBackground();   // (the world, dimmed)

	int px, py;
	mousePanel(px, py);

	// Dragging a stack: note every slot it passes over that can take some
	if (dragging) {
		const bool down = Mouse::isButtonDown(dragRight ? MouseAction::ACTION_RIGHT : MouseAction::ACTION_LEFT);
		const int s = slotAt(px, py);
		if (s >= 0 && slots[s].kind != Slot::RESULT && slots[s].kind != Slot::CATALOG && slots[s].kind != Slot::TRASH
				&& std::find(dragSlots.begin(), dragSlots.end(), s) == dragSlots.end()
				&& (int)dragSlots.size() < carried.count && mayPlace(s, carried)) {
			const ItemInstance in = get(s);
			if (empty(in) || (canStack(in, carried) && in.count < maxStack(s, in)))
				dragSlots.push_back(s);
		}
		if (!down) mouseReleased(xm, ym, dragRight ? MouseAction::ACTION_RIGHT : MouseAction::ACTION_LEFT);
	}

	glPushMatrix2();
	const float scale = pixelScale * Gui::InvGuiScale;
	glScalef2(scale, scale, 1);
	glDisable2(GL_DEPTH_TEST);
	glEnable2(GL_BLEND);
	glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	renderPanelBack(px, py);
	renderPanelExtras(px, py);

	const int hovered = slotAt(px, py);
	for (size_t i = 0; i < slots.size(); ++i) {
		const bool inDrag = dragging && dragSlots.size() > 1
			&& std::find(dragSlots.begin(), dragSlots.end(), (int)i) != dragSlots.end();
		renderSlot((int)i, (int)i == hovered, inDrag);
	}

	if (!empty(carried)) {
		renderItem(carried, px - 8, py - 8);
	} else if (hovered >= 0) {
		const ItemInstance item = get(hovered);
		if (!empty(item)) renderTooltip(item.getName(), px + 12, py - 12);
	}

	glPopMatrix2();
	glEnable2(GL_DEPTH_TEST);
	glColor4f2(1, 1, 1, 1);
}

void JavaContainerScreen::renderPanelBack(int mx, int my)
{
	drawPanel(left, top, left + panelW, top + panelH);
}

bool JavaContainerScreen::insidePanel(int px, int py) const
{
	return px >= left && py >= top && px < left + panelW && py < top + panelH;
}

//
// The inventory (E)
//
JavaInventoryScreen::JavaInventoryScreen()
:	JavaContainerScreen(2)
{
}

void JavaInventoryScreen::init()
{
	for (int i = 0; i < 4; ++i)
		addSlot(Slot::ARMOR, i, 8, 8 + i * 18);
	addGridSlots(98, 18, 154, 28);
	addInventorySlots();
	JavaContainerScreen::init();
}

void JavaInventoryScreen::quickMove(int slot)
{
	// armor from the inventory goes on, if that armor slot is free
	if (slots[slot].kind == Slot::INVENTORY) {
		const ItemInstance item = get(slot);
		if (ItemInstance::isArmorItem(&item)) {
			for (size_t i = 0; i < slots.size(); ++i) {
				if (slots[i].kind == Slot::ARMOR && mayPlace((int)i, item) && empty(get((int)i))) {
					ItemInstance one = item, rest = item;
					one.count = 1;
					rest.count -= 1;
					set((int)i, one);
					set(slot, rest);
					return;
				}
			}
		}
	}
	JavaContainerScreen::quickMove(slot);
}

void JavaInventoryScreen::renderPanelExtras(int mx, int my)
{
	// the black box you stand in
	const int bx0 = left + 25, by0 = top + 7, bx1 = left + 77, by1 = top + 79;
	fill(bx0, by0, bx1, by1, OUTLINE);
	fill(bx0, by0, bx1 - 1, by0 + 1, SLOT_DARK);
	fill(bx0, by0, bx0 + 1, by1 - 1, SLOT_DARK);
	fill(bx0 + 1, by1 - 1, bx1, by1, PANEL_LIGHT);
	fill(bx1 - 1, by0 + 1, bx1, by1, PANEL_LIGHT);

	drawLabel("Crafting", left + 97, top + 6);
	drawArrow(left + 135, top + 27, 16);

	const int px = left + 51, py = top + 75;
	renderPlayer(px, py, 30, (float)(px - mx), (float)(py - 50 - my));
}

// You, looking at the mouse (Java's InventoryScreen.renderEntityInInventory)
void JavaContainerScreen::renderPlayer(int x, int y, int scale, float lookX, float lookY)
{
	Player* player = minecraft->player;

	glClear(GL_DEPTH_BUFFER_BIT);
	glEnable2(GL_DEPTH_TEST);
	glPushMatrix();
	glTranslatef((float)x, (float)y, -200);
	glScalef((float)-scale, (float)scale, (float)scale);
	glRotatef(180, 0, 0, 1);

	const float yaw = Mth::atan(lookX / 40.0f) * 20.0f;
	const float pitch = Mth::atan(lookY / 40.0f) * -20.0f;
	glRotatef(pitch, 1, 0, 0);

	const float oBody = player->yBodyRot, oBodyO = player->yBodyRotO;
	const float oYaw = player->yRot, oYawO = player->yRotO;
	const float oPitch = player->xRot, oPitchO = player->xRotO;
	const float oWalkPos = player->walkAnimPos;
	const float oWalkSpeed = player->walkAnimSpeed, oWalkSpeedO = player->walkAnimSpeedO;

	player->yBodyRot = player->yBodyRotO = yaw;
	player->yRot = player->yRotO = yaw + yaw;
	player->xRot = player->xRotO = pitch;
	player->walkAnimPos = 0;
	player->walkAnimSpeed = player->walkAnimSpeedO = 0;   // standing still
	glTranslatef(0, player->heightOffset, 0);

	EntityRenderDispatcher* rd = EntityRenderDispatcher::getInstance();
	const float oRotY = rd->playerRotY;
	rd->playerRotY = 180;
	rd->render(player, 0, 0, 0, 0, 1);
	rd->playerRotY = oRotY;

	player->yBodyRot = oBody; player->yBodyRotO = oBodyO;
	player->yRot = oYaw; player->yRotO = oYawO;
	player->xRot = oPitch; player->xRotO = oPitchO;
	player->walkAnimPos = oWalkPos;
	player->walkAnimSpeed = oWalkSpeed; player->walkAnimSpeedO = oWalkSpeedO;

	glPopMatrix();
	glDisable2(GL_DEPTH_TEST);
	glEnable2(GL_BLEND);
	glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f2(1, 1, 1, 1);
}

//
// A crafting table
//
JavaCraftingScreen::JavaCraftingScreen()
:	JavaContainerScreen(3)
{
}

void JavaCraftingScreen::init()
{
	addGridSlots(30, 17, 124, 35);
	addInventorySlots();
	JavaContainerScreen::init();
}

void JavaCraftingScreen::renderPanelExtras(int mx, int my)
{
	drawLabel("Crafting", left + 29, top + 6);
	drawLabel("Inventory", left + 8, top + 72);
	drawArrow(left + 90, top + 35, 22);
}
