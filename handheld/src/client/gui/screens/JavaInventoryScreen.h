#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaInventoryScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaInventoryScreen_H__

// The survival inventory and the crafting table on PC builds, laid out and
// clicked like Java Edition's: one panel with your armor, a crafting grid
// (2x2 in the inventory, 3x3 at a table) and its result, the 27 main slots
// and the hotbar; items are picked up and put down with the mouse (left: the
// stack, right: half / one; drag to spread a stack, shift-click to move it
// across, double-click to gather, 1-9 to swap with the hotbar, Q to drop).
// Phones and tablets keep the touch inventory and the recipe-list crafting.

#include "../Screen.h"
#include "../../../world/item/ItemInstance.h"
#include <vector>

class Inventory;

class JavaContainerScreen : public Screen
{
public:
	JavaContainerScreen(int gridSize);   // 2: the inventory, 3: a crafting table, 0: none
	virtual ~JavaContainerScreen();

	void init();
	void setupPositions();
	void tick();
	void render(int xm, int ym, float a);
	void removed();
	bool handleBackEvent(bool isDown);
	bool closeOnPlayerHurt() { return false; }

protected:
	struct Slot {
		// CONTAINER: a slot of what the subclass shows (a furnace's);
		// CATALOG: an endless supply (the creative items); TRASH: deletes
		enum Kind { INVENTORY, ARMOR, CRAFT, RESULT, CONTAINER, CATALOG, TRASH };
		Kind kind;
		int index;  // INVENTORY: Java's numbering (0-8 hotbar, 9-35 the rest);
		            // ARMOR: 0 head .. 3 feet; CRAFT: the grid cell;
		            // CONTAINER / CATALOG: the subclass's numbering
		int x, y;   // the item's top-left corner, in panel pixels
		bool big;   // drawn in the big 26px frame (an output)
	};

	void mouseClicked(int x, int y, int buttonNum);
	void mouseReleased(int x, int y, int buttonNum);
	void keyPressed(int key);

	// What the two screens add to the shared parts
	virtual void renderPanelExtras(int mx, int my) {}     // (panel pixels)
	virtual void renderPanelBack(int mx, int my);         // the panel itself
	virtual void quickMove(int slot);                      // shift-click
	virtual bool insidePanel(int px, int py) const;        // (clicks outside throw)

	// CONTAINER slots: the subclass keeps them
	virtual ItemInstance containerGet(int index) const { return ItemInstance(); }
	virtual void containerSet(int index, const ItemInstance& item) {}
	virtual bool containerMayPlace(int index, const ItemInstance& item) const { return true; }
	// CATALOG slots
	virtual ItemInstance catalogGet(int index) const { return ItemInstance(); }
	// A click (or a 1-9 / Q key) the subclass handles itself: true if it did
	virtual bool customClick(int slot, bool right, bool shift) { return false; }
	virtual bool customKey(int slot, int key) { return false; }

	void addInventorySlots(int dy = 0);   // dy: moved down (a chest's)
	void addGridSlots(int x, int y, int resultX, int resultY);
	void addSlot(Slot::Kind kind, int index, int x, int y);
	void clearSlots();

	// Drawing, in panel pixels
	void drawPanel(int x0, int y0, int x1, int y1);
	void drawSlotFrame(int x, int y, int size);
	void drawArrow(int x, int y, int length, int color = (int)0xff8b8b8b, int shown = -1);
	void drawLabel(const std::string& text, int x, int y);

	// Moving items: Java's order of slots, and filling them
	std::vector<int> inventoryOrder(bool mainFirst, bool reverse) const;
	bool moveInto(ItemInstance& item, const std::vector<int>& order);   // true if all of it went
	bool returnToInventory(ItemInstance& item);                         // or throw it

	ItemInstance get(int slot) const;
	void set(int slot, const ItemInstance& item);
	bool mayPlace(int slot, const ItemInstance& item) const;
	int maxStack(int slot, const ItemInstance& item) const;
	int slotAt(int px, int py) const;
	void mousePanel(int& px, int& py) const;
	void afterChange();
	void renderItem(const ItemInstance& item, int x, int y);
	void renderTooltip(const std::string& text, int x, int y);
	void renderPlayer(int x, int y, int scale, float lookX, float lookY);
	static bool isEmpty(const ItemInstance& item);

	std::vector<Slot> slots;
	int invSlots[36];     // Java inventory index -> slots
	int panelW, panelH;
	int pixelScale;       // screen pixels per panel pixel
	int left, top;        // the panel's position, panel pixels
	ItemInstance carried; // what's on the mouse

private:
	void clickSlot(int slot, bool right);
	void takeResult(bool all);
	void consumeGrid();
	void updateResult();
	void collectToCarried();
	void dropFromSlot(int slot, bool wholeStack);
	void swapWithHotbar(int slot, int hotbar);
	void dropCarried(bool wholeStack);
	void renderSlot(int slot, bool hovered, bool inDrag);

	int gridSize;
	ItemInstance grid[9];
	ItemInstance result;

	// dragging a carried stack across slots to spread it
	bool dragging;
	bool dragRight;
	int dragStart;
	std::vector<int> dragSlots;

	int lastClickSlot;
	int lastClickTime;
	bool closed;
};

// E: armor, the player, a 2x2 crafting grid, the inventory
class JavaInventoryScreen : public JavaContainerScreen
{
public:
	JavaInventoryScreen();
	void init();
protected:
	void renderPanelExtras(int mx, int my);
	void quickMove(int slot);
};

// A crafting table: a 3x3 grid and the inventory
class JavaCraftingScreen : public JavaContainerScreen
{
public:
	JavaCraftingScreen();
	void init();
protected:
	void renderPanelExtras(int mx, int my);
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaInventoryScreen_H__*/
