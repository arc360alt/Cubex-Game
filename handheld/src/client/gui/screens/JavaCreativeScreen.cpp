#include "JavaCreativeScreen.h"
#include "../../../world/item/SpawnEggItem.h"
#include "../Font.h"
#include "../Gui.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../renderer/gles.h"
#include "../../../platform/time.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../platform/input/Mouse.h"
#include "../../../util/Mth.h"
#include "../../../world/entity/player/Inventory.h"
#include "../../../world/item/Item.h"
#include "../../../world/item/ItemCategory.h"
#include "../../../world/item/ItemInstance.h"
#include "../../../world/item/DyePowderItem.h"
#include "../../../world/level/tile/Tile.h"
#include "../../../world/level/tile/StoneSlabTile.h"
#include "../../../world/level/tile/QuartzBlockTile.h"
#include <algorithm>
#include <cctype>
#include <set>

// Java's creative inventory: 195x136, tabs 28x32 sticking out 28 above and below
static const int PANEL_W = 195, PANEL_H = 136;
static const int TAB_W = 28, TAB_H = 32;
static const int COLS = 9, ROWS = 5;
static const int SCROLL_X = 175, SCROLL_Y = 18, SCROLL_H = 112, THUMB_H = 15;

static const int PANEL_BG    = (int)0xffc6c6c6;
static const int TAB_BG      = (int)0xffa9a9a9;
static const int LIGHT       = (int)0xffffffff;
static const int DARK        = (int)0xff555555;
static const int OUTLINE     = (int)0xff000000;
static const int SLOT_BG     = (int)0xff8b8b8b;
static const int SLOT_DARK   = (int)0xff373737;

int JavaCreativeScreen::lastTab = 0;

static std::string lower(const std::string& s)
{
	std::string out = s;
	for (size_t i = 0; i < out.size(); ++i) out[i] = (char)std::tolower((unsigned char)out[i]);
	return out;
}

JavaCreativeScreen::JavaCreativeScreen()
:	JavaContainerScreen(0),
	tab(0), scrollRow(0), draggingScroll(false)
{
	panelW = PANEL_W;
	panelH = PANEL_H;
}

JavaCreativeScreen::~JavaCreativeScreen()
{
}

//
// The items
//
void JavaCreativeScreen::buildCatalog()
{
	catalog.clear();
	catalogCategory.clear();

	// (the same list as the touch creative screen: blocks with several
	// kinds are listed once per kind)
	std::set<int> expandVariants;
	expandVariants.insert(Tile::cloth->id);
	expandVariants.insert(Tile::sapling->id);
	expandVariants.insert(Tile::treeTrunk->id);
	expandVariants.insert(((Tile*)Tile::leaves)->id);
	expandVariants.insert(Tile::sandStone->id);
	expandVariants.insert(Tile::stoneBrickSmooth->id);
	expandVariants.insert(Tile::quartzBlock->id);
	expandVariants.insert(Tile::stoneSlabHalf->id);

	std::vector<ItemInstance> items;
	for (int id = 1; id < Tile::NUM_BLOCK_TYPES; ++id) {
		Tile* tile = Tile::tiles[id];
		if (!tile || tile->category < 0) continue;
		if (expandVariants.find(tile->id) != expandVariants.end()) continue;
		items.push_back(ItemInstance(tile));
	}
	for (int d = 0; d < 3; ++d) {
		items.push_back(ItemInstance(Tile::treeTrunk, 1, d));
		items.push_back(ItemInstance(Tile::sandStone, 1, d));
		items.push_back(ItemInstance(Tile::stoneBrickSmooth, 1, d));
		items.push_back(ItemInstance(Tile::quartzBlock, 1, d));
	}
	for (int d = 0; d <= StoneSlabTile::BIRCH_SLAB; ++d)
		items.push_back(ItemInstance(Tile::stoneSlabHalf, 1, d));
	for (int d = 0; d < 3; ++d) {
		items.push_back(ItemInstance(Tile::sapling, 1, d));
		items.push_back(ItemInstance((Tile*)Tile::leaves, 1, d));
	}
	for (int d = 0; d < 16; ++d)
		items.push_back(ItemInstance(Tile::cloth, 1, d));

	for (int id = 256; id < Item::MAX_ITEMS; ++id) {
		Item* item = Item::items[id];
		if (!item || item->category < 0) continue;
		if (item == Item::dye_powder) continue;
		items.push_back(ItemInstance(item));
	}
	for (int d = 0; d < 16; ++d)
		items.push_back(ItemInstance(Item::dye_powder, 1, d));
	// a spawn egg for every mob (Miscellaneous)
	for (size_t e = 0; e < SpawnEggItem::eggTypes().size(); ++e)
		items.push_back(ItemInstance(Item::spawnEgg, 1, SpawnEggItem::eggTypes()[e]));

	for (size_t i = 0; i < items.size(); ++i) {
		ItemInstance it = items[i];
		if (isEmpty(it)) continue;
		it.count = 1;
		int cat = 0;
		if (it.id < 256 && Tile::tiles[it.id]) cat = Tile::tiles[it.id]->category;
		else if (Item::items[it.id]) cat = Item::items[it.id]->category;
		catalog.push_back(it);
		catalogCategory.push_back(cat < 0 ? 0 : cat);
	}
}

void JavaCreativeScreen::filter()
{
	shown.clear();
	const Tab& t = tabs[tab];
	const int known = ItemCategory::Structures | ItemCategory::Tools | ItemCategory::FoodArmor
		| ItemCategory::Decorations | ItemCategory::Mechanisms;
	const std::string needle = lower(search);
	for (size_t i = 0; i < catalog.size(); ++i) {
		const int cat = catalogCategory[i];
		bool in = false;
		switch (t.kind) {
		case ITEMS:     in = (cat & t.categories) != 0; break;
		case MISC:      in = (cat & known) == 0; break;
		case SEARCH:    in = needle.empty() || lower(catalog[i].getName()).find(needle) != std::string::npos; break;
		case INVENTORY: break;
		}
		if (in) shown.push_back((int)i);
	}
	scrollTo(scrollRow);
}

int JavaCreativeScreen::maxScroll() const
{
	const int rows = ((int)shown.size() + COLS - 1) / COLS;
	return Mth::Max(0, rows - ROWS);
}

void JavaCreativeScreen::scrollTo(int row)
{
	scrollRow = Mth::Max(0, Mth::Min(row, maxScroll()));
}

ItemInstance JavaCreativeScreen::catalogGet(int index) const
{
	const int i = scrollRow * COLS + index;
	if (i < 0 || i >= (int)shown.size()) return ItemInstance();
	return catalog[shown[i]];
}

//
// Tabs
//
void JavaCreativeScreen::init()
{
	buildCatalog();

	tabs.clear();
	struct { const char* name; TabKind kind; int cats; bool bottom; int column; } defs[] = {
		{ "Building Blocks",    ITEMS,     ItemCategory::Structures,  false, 0 },
		{ "Decoration Blocks",  ITEMS,     ItemCategory::Decorations, false, 1 },
		{ "Redstone",           ITEMS,     ItemCategory::Mechanisms,  false, 2 },
		{ "Miscellaneous",      MISC,      0,                         false, 3 },
		{ "Search Items",       SEARCH,    0,                         false, 5 },
		{ "Tools",              ITEMS,     ItemCategory::Tools,       true,  0 },
		{ "Food & Armor",       ITEMS,     ItemCategory::FoodArmor,   true,  1 },
		{ "Survival Inventory", INVENTORY, 0,                         true,  5 },
	};
	for (size_t d = 0; d < sizeof(defs) / sizeof(defs[0]); ++d) {
		Tab t;
		t.name = defs[d].name;
		t.kind = defs[d].kind;
		t.categories = defs[d].cats;
		t.bottom = defs[d].bottom;
		t.column = defs[d].column;
		tabs.push_back(t);
		// its icon: the first thing in it
		tab = (int)tabs.size() - 1;
		if (t.kind == ITEMS || t.kind == MISC) {
			filter();
			if (shown.empty()) { tabs.pop_back(); continue; }   // (nothing to show)
			tabs.back().icon = catalog[shown[0]];
		}
	}
	for (size_t i = 0; i < tabs.size(); ++i) {
		if (tabs[i].kind == SEARCH) tabs[i].icon = ItemInstance(Item::compass);
		if (tabs[i].kind == INVENTORY) tabs[i].icon = ItemInstance(Tile::chest);
		if (tabs[i].kind == ITEMS && tabs[i].categories == ItemCategory::Structures) tabs[i].icon = ItemInstance(Tile::redBrick);
		if (tabs[i].kind == ITEMS && tabs[i].categories == ItemCategory::Decorations) tabs[i].icon = ItemInstance(Tile::rose);
		if (tabs[i].kind == ITEMS && tabs[i].categories == ItemCategory::Tools) tabs[i].icon = ItemInstance(Item::pickAxe_iron);
		if (tabs[i].kind == ITEMS && tabs[i].categories == ItemCategory::FoodArmor) tabs[i].icon = ItemInstance(Item::apple);
	}

	JavaContainerScreen::init();   // (gives the hotbar slots of its own)
	setTab(lastTab < (int)tabs.size() ? lastTab : 0);
}

void JavaCreativeScreen::setTab(int t)
{
	tab = t;
	lastTab = t;
	draggingScroll = false;
	clearSlots();
	if (tabs[t].kind == INVENTORY) {
		// Java's layout: armor either side of you, the inventory, the hotbar
		for (int i = 0; i < 4; ++i)
			addSlot(Slot::ARMOR, i, 54 + (i / 2) * 54, 6 + (i % 2) * 27);
		for (int r = 0; r < 3; ++r)
			for (int c = 0; c < 9; ++c)
				addSlot(Slot::INVENTORY, 9 + r * 9 + c, 9 + c * 18, 54 + r * 18);
		addSlot(Slot::TRASH, 0, 173, 112);
	} else {
		for (int r = 0; r < ROWS; ++r)
			for (int c = 0; c < COLS; ++c)
				addSlot(Slot::CATALOG, r * COLS + c, 9 + c * 18, 18 + r * 18);
	}
	for (int c = 0; c < 9; ++c)
		addSlot(Slot::INVENTORY, c, 9 + c * 18, 112);
	scrollRow = 0;
	filter();
}

void JavaCreativeScreen::tabRect(int t, int& x0, int& y0, int& x1, int& y1) const
{
	const Tab& tb = tabs[t];
	x0 = left + (tb.column == 5 ? PANEL_W - TAB_W : tb.column * (TAB_W + 1));
	x1 = x0 + TAB_W;
	y0 = tb.bottom ? top + PANEL_H - 4 : top - TAB_H + 4;
	y1 = y0 + TAB_H;
}

int JavaCreativeScreen::tabAt(int px, int py) const
{
	for (size_t t = 0; t < tabs.size(); ++t) {
		int x0, y0, x1, y1;
		tabRect((int)t, x0, y0, x1, y1);
		// (only the part that sticks out)
		if (tabs[t].bottom) y0 = top + PANEL_H;
		else y1 = top;
		if (px >= x0 && px < x1 && py >= y0 && py < y1) return (int)t;
	}
	return -1;
}

void JavaCreativeScreen::drawTab(int t, bool selected)
{
	int x0, y0, x1, y1;
	tabRect(t, x0, y0, x1, y1);
	const int bg = selected ? PANEL_BG : TAB_BG;
	if (!tabs[t].bottom) {
		// joined to the panel below: on the selected tab, over its border
		const int yb = selected ? top + 3 : y1;
		fill(x0 + 2, y0, x1 - 2, y0 + 1, OUTLINE);
		fill(x0 + 1, y0 + 1, x0 + 2, y0 + 2, OUTLINE);
		fill(x1 - 2, y0 + 1, x1 - 1, y0 + 2, OUTLINE);
		fill(x0, y0 + 2, x0 + 1, selected ? top + 1 : y1, OUTLINE);
		fill(x1 - 1, y0 + 2, x1, selected ? top + 1 : y1, OUTLINE);
		fill(x0 + 1, y0 + 2, x1 - 1, yb, bg);
		fill(x0 + 2, y0 + 1, x1 - 2, y0 + 2, bg);
		fill(x0 + 2, y0 + 1, x1 - 2, y0 + 3, LIGHT);
		fill(x0 + 1, y0 + 2, x0 + 3, yb, LIGHT);
		fill(x1 - 3, y0 + 3, x1 - 1, selected ? top : yb, DARK);
		if (selected && tabs[t].column != 0) fill(x0 + 1, top + 1, x0 + 3, top + 3, LIGHT);
		renderItem(tabs[t].icon, x0 + 6, y0 + (selected ? 9 : 10));
	} else {
		const int yb = selected ? top + PANEL_H - 3 : y0;
		fill(x0 + 2, y1 - 1, x1 - 2, y1, OUTLINE);
		fill(x0 + 1, y1 - 2, x0 + 2, y1 - 1, OUTLINE);
		fill(x1 - 2, y1 - 2, x1 - 1, y1 - 1, OUTLINE);
		fill(x0, selected ? top + PANEL_H - 1 : y0, x0 + 1, y1 - 2, OUTLINE);
		fill(x1 - 1, selected ? top + PANEL_H - 1 : y0, x1, y1 - 2, OUTLINE);
		fill(x0 + 1, yb, x1 - 1, y1 - 2, bg);
		fill(x0 + 2, y1 - 2, x1 - 2, y1 - 1, bg);
		fill(x0 + 1, yb, x0 + 3, y1 - 3, LIGHT);
		fill(x0 + 3, y1 - 3, x1 - 2, y1 - 1, DARK);
		fill(x1 - 3, yb, x1 - 1, y1 - 2, DARK);
		renderItem(tabs[t].icon, x0 + 6, y0 + (selected ? 7 : 6) + 4);
	}
}

void JavaCreativeScreen::setupPositions()
{
	// as JavaContainerScreen's, with room for the tabs above and below
	const int devW = minecraft->width, devH = minecraft->height;
	const int fullH = PANEL_H + 2 * (TAB_H - 4);
	int k = Mth::Min(devW / PANEL_W, devH / fullH);
	k = Mth::Min(k, Mth::Max(1, (int)(Gui::GuiScale + 0.5f)));
	pixelScale = Mth::Max(1, k);
	left = (devW / pixelScale - PANEL_W) / 2;
	top = (devH / pixelScale - PANEL_H) / 2;
}

bool JavaCreativeScreen::insidePanel(int px, int py) const
{
	return JavaContainerScreen::insidePanel(px, py) || tabAt(px, py) >= 0;
}

//
// Drawing
//
void JavaCreativeScreen::renderPanelBack(int mx, int my)
{
	for (size_t t = 0; t < tabs.size(); ++t)
		if ((int)t != tab) drawTab((int)t, false);
	drawPanel(left, top, left + PANEL_W, top + PANEL_H);
	drawTab(tab, true);
}

void JavaCreativeScreen::renderPanelExtras(int mx, int my)
{
	const Tab& t = tabs[tab];
	if (t.kind == INVENTORY) {
		// the black box you stand in, between your armor
		const int bx0 = left + 73, by0 = top + 6, bx1 = left + 105, by1 = top + 49;
		fill(bx0, by0, bx1, by1, OUTLINE);
		fill(bx0, by0, bx1 - 1, by0 + 1, SLOT_DARK);
		fill(bx0, by0, bx0 + 1, by1 - 1, SLOT_DARK);
		fill(bx0 + 1, by1 - 1, bx1, by1, LIGHT);
		fill(bx1 - 1, by0 + 1, bx1, by1, LIGHT);
		const int px = left + 89, py = top + 45;
		glPushMatrix2();
		renderPlayer(px, py, 18, (float)(px - mx), (float)(py - 30 - my));
		glPopMatrix2();
		return;
	}

	drawLabel(t.name, left + 8, top + 6);

	if (t.kind == SEARCH) {
		const int x0 = left + 80, y0 = top + 4, x1 = left + 170, y1 = top + 16;
		fill(x0, y0, x1, y1, (int)0xffa0a0a0);
		fill(x0 + 1, y0 + 1, x1 - 1, y1 - 1, OUTLINE);
		std::string text = search;
		const bool blink = (getTimeMs() / 300) % 2 == 0;
		while (!text.empty() && minecraft->font->width(text + "_") > x1 - x0 - 4)
			text.erase(0, 1);   // (show the end of a long search)
		minecraft->font->drawShadow(text + (blink ? "_" : ""), (float)(x0 + 2), (float)(y0 + 2), (int)0xffffffff);
	}

	// the scrollbar
	const int sx = left + SCROLL_X, sy = top + SCROLL_Y;
	fill(sx - 1, sy - 1, sx + 13, sy + SCROLL_H + 1, SLOT_BG);
	fill(sx - 1, sy - 1, sx + 12, sy, SLOT_DARK);
	fill(sx - 1, sy - 1, sx, sy + SCROLL_H, SLOT_DARK);
	fill(sx, sy + SCROLL_H, sx + 13, sy + SCROLL_H + 1, LIGHT);
	fill(sx + 12, sy, sx + 13, sy + SCROLL_H + 1, LIGHT);
	const int ms = maxScroll();
	const int ty = sy + (ms > 0 ? (SCROLL_H - THUMB_H) * scrollRow / ms : 0);
	const bool on = ms > 0;
	fill(sx, ty, sx + 12, ty + THUMB_H, OUTLINE);
	fill(sx + 1, ty + 1, sx + 11, ty + THUMB_H - 1, on ? PANEL_BG : (int)0xff9a9a9a);
	fill(sx + 1, ty + 1, sx + 10, ty + 2, on ? LIGHT : (int)0xffbdbdbd);
	fill(sx + 1, ty + 1, sx + 2, ty + THUMB_H - 2, on ? LIGHT : (int)0xffbdbdbd);
	fill(sx + 2, ty + THUMB_H - 2, sx + 11, ty + THUMB_H - 1, on ? DARK : (int)0xff6e6e6e);
	fill(sx + 10, ty + 2, sx + 11, ty + THUMB_H - 1, on ? DARK : (int)0xff6e6e6e);
}

void JavaCreativeScreen::render(int xm, int ym, float a)
{
	if (draggingScroll) {
		if (Mouse::isButtonDown(MouseAction::ACTION_LEFT)) {
			int px, py;
			mousePanel(px, py);
			scrollFromMouse(py);
		} else {
			draggingScroll = false;
		}
	}

	JavaContainerScreen::render(xm, ym, a);

	// the name of the tab under the mouse
	int px, py;
	mousePanel(px, py);
	const int t = tabAt(px, py);
	if (t >= 0 && isEmpty(carried)) {
		glPushMatrix2();
		const float scale = pixelScale * Gui::InvGuiScale;
		glScalef2(scale, scale, 1);
		glDisable2(GL_DEPTH_TEST);
		glEnable2(GL_BLEND);
		glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		renderTooltip(tabs[t].name, px + 12, py - 12);
		glPopMatrix2();
		glEnable2(GL_DEPTH_TEST);
		glColor4f2(1, 1, 1, 1);
	}
}

//
// Input
//
void JavaCreativeScreen::scrollFromMouse(int py)
{
	const int ms = maxScroll();
	if (ms <= 0) return;
	const float f = (float)(py - (top + SCROLL_Y) - THUMB_H / 2) / (float)(SCROLL_H - THUMB_H);
	scrollTo((int)(f * ms + 0.5f));
}

bool JavaCreativeScreen::handleScroll(int dy)
{
	if (hasGrid() && dy != 0) scrollTo(scrollRow + (dy > 0 ? -1 : 1));
	return true;   // (the hotbar stays put while we're open)
}

void JavaCreativeScreen::mouseClicked(int x, int y, int buttonNum)
{
	int px, py;
	mousePanel(px, py);

	const int t = tabAt(px, py);
	if (t >= 0) {
		if (buttonNum == MouseAction::ACTION_LEFT && t != tab) setTab(t);   // (what you hold comes along)
		return;
	}

	if (hasGrid() && buttonNum == MouseAction::ACTION_LEFT
			&& px >= left + SCROLL_X && px < left + SCROLL_X + 12
			&& py >= top + SCROLL_Y && py < top + SCROLL_Y + SCROLL_H) {
		draggingScroll = true;
		scrollFromMouse(py);
		return;
	}

	if (tabs[tab].kind == SEARCH && px >= left + 80 && px < left + 170 && py >= top + 4 && py < top + 16) {
		if (buttonNum == MouseAction::ACTION_RIGHT) { search.clear(); filter(); }   // (right-click clears, as Java)
		return;
	}

	JavaContainerScreen::mouseClicked(x, y, buttonNum);
}

void JavaCreativeScreen::mouseReleased(int x, int y, int buttonNum)
{
	if (draggingScroll && buttonNum == MouseAction::ACTION_LEFT) {
		draggingScroll = false;
		return;
	}
	JavaContainerScreen::mouseReleased(x, y, buttonNum);
}

void JavaCreativeScreen::keyPressed(int key)
{
	if (tabs[tab].kind == SEARCH) {
		// typing goes into the search (letters come through keyboardNewChar)
		if (key == Keyboard::KEY_ESCAPE) {
			minecraft->setScreen(NULL);
		} else if (key == Keyboard::KEY_BACKSPACE && !search.empty()) {
			search.erase(search.size() - 1);
			filter();
		}
		return;
	}
	JavaContainerScreen::keyPressed(key);
}

void JavaCreativeScreen::keyboardNewChar(char c)
{
	if (tabs[tab].kind != SEARCH) return;
	if (c < 32 || c >= 127 || search.size() >= 50) return;
	search += c;
	scrollRow = 0;
	filter();
}

// Shift-click: between the inventory and the hotbar on the inventory tab;
// in an item tab, shift-clicking the hotbar throws that stack away (Java).
void JavaCreativeScreen::quickMove(int slot)
{
	if (slots[slot].kind == Slot::INVENTORY && hasGrid()) {
		set(slot, ItemInstance());
		return;
	}
	JavaContainerScreen::quickMove(slot);
}

bool JavaCreativeScreen::customClick(int slot, bool right, bool shift)
{
	const Slot& s = slots[slot];
	if (s.kind == Slot::CATALOG) {
		const ItemInstance item = get(slot);
		const bool same = !isEmpty(carried) && !isEmpty(item)
			&& carried.id == item.id && carried.getAuxValue() == item.getAuxValue();
		if (same) {
			if (!right) {
				if (shift) carried.count = carried.getMaxStackSize();
				else if (carried.count < carried.getMaxStackSize()) carried.count++;
			} else if (--carried.count <= 0) {
				carried = ItemInstance();
			}
		} else if (!isEmpty(item) && isEmpty(carried)) {
			carried = item;
			carried.count = shift ? item.getMaxStackSize() : 1;
		} else {
			carried = ItemInstance();   // (dropped back into the catalog: gone)
		}
		return true;
	}
	if (s.kind == Slot::TRASH) {
		if (shift && isEmpty(carried)) {
			// shift-click the bin: empty the whole inventory
			for (size_t i = 0; i < slots.size(); ++i)
				if (slots[i].kind == Slot::INVENTORY || slots[i].kind == Slot::ARMOR)
					set((int)i, ItemInstance());
		}
		carried = ItemInstance();
		return true;
	}
	return false;
}

bool JavaCreativeScreen::customKey(int slot, int key)
{
	const Slot& s = slots[slot];
	if (s.kind == Slot::CATALOG) {
		// 1-9: a stack of it into that hotbar slot
		const ItemInstance item = get(slot);
		const int hotbar = minecraft->options.hotbarSlotForKey(key);
		if (hotbar >= 0 && !isEmpty(item) && invSlots[hotbar] >= 0) {
			ItemInstance stack = item;
			stack.count = item.getMaxStackSize();
			set(invSlots[hotbar], stack);
		}
		return true;
	}
	return s.kind == Slot::TRASH;
}
