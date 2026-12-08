#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaCreativeScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaCreativeScreen_H__

// The creative inventory on PC builds, laid out and clicked like Java
// Edition's: tabs of items along the top and bottom (Building Blocks,
// Decoration, Redstone, Miscellaneous, Search; Tools, Food & Armor) with a
// scrolling grid and your hotbar under it, and a Survival Inventory tab with
// your armor, the whole inventory and a slot that deletes things.
//   Click an item to take one (shift: a stack), click again for more (right:
//   fewer); click the grid holding something to get rid of it. 1-9 over an
//   item puts a stack in that hotbar slot.
// Phones and tablets keep Touch::CreativeInventoryScreen.

#include "JavaInventoryScreen.h"
#include <string>
#include <vector>

class JavaCreativeScreen : public JavaContainerScreen
{
public:
	JavaCreativeScreen();
	virtual ~JavaCreativeScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	bool handleScroll(int dy);

protected:
	void mouseClicked(int x, int y, int buttonNum);
	void mouseReleased(int x, int y, int buttonNum);
	void keyPressed(int key);
	void keyboardNewChar(char c);

	void renderPanelBack(int mx, int my);
	void renderPanelExtras(int mx, int my);
	void quickMove(int slot);
	bool insidePanel(int px, int py) const;

	ItemInstance catalogGet(int index) const;
	bool customClick(int slot, bool right, bool shift);
	bool customKey(int slot, int key);

private:
	enum TabKind { ITEMS, MISC, SEARCH, INVENTORY };
	struct Tab {
		std::string name;
		TabKind kind;
		int categories;   // ITEMS: ItemCategory bits
		bool bottom;
		int column;       // 0-4 from the left, 5: the right-hand end
		ItemInstance icon;
	};

	void buildCatalog();
	void setTab(int t);
	void filter();
	int maxScroll() const;
	void scrollTo(int row);
	void scrollFromMouse(int py);
	int tabAt(int px, int py) const;
	void tabRect(int t, int& x0, int& y0, int& x1, int& y1) const;
	void drawTab(int t, bool selected);
	bool hasGrid() const { return tabs[tab].kind != INVENTORY; }

	std::vector<Tab> tabs;
	std::vector<ItemInstance> catalog;
	std::vector<int> catalogCategory;
	std::vector<int> shown;   // the current tab's items (indices into catalog)
	int tab;
	int scrollRow;
	bool draggingScroll;
	std::string search;

	static int lastTab;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaCreativeScreen_H__*/
