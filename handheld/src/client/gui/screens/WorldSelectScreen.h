#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__WorldSelectScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__WorldSelectScreen_H__

// The world list on PC builds (Windows, Linux, macOS), laid out like Java
// Edition's "Select World" screen: a search box, a scrolling list of worlds
// (icon, name, folder and last played, game mode), and Play Selected World /
// Create New World / Edit / Delete / Re-Create / Cancel underneath.
//
// Phones and tablets keep the old swipe-through list (Touch::SelectWorldScreen);
// ScreenChooser picks between them.

#include "../Screen.h"
#include "../components/Button.h"
#include "../components/TextBox.h"
#include "../../../world/level/storage/LevelStorageSource.h"

class WorldSelectScreen : public Screen
{
public:
	WorldSelectScreen();
	virtual ~WorldSelectScreen();

	void init();
	void setupPositions();
	void tick();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);
	bool isInGameScreen() { return true; }

protected:
	void buttonClicked(Button* button);
	void mouseClicked(int x, int y, int buttonNum);
	void mouseReleased(int x, int y, int buttonNum);
	void keyPressed(int key);
	void keyboardNewChar(char c);

private:
	void loadLevels();
	void applyFilter();
	void select(int filteredIndex);
	void scrollTo(int filteredIndex);
	void clampScroll();
	void playSelected();
	const LevelSummary* selectedLevel() const;
	void updateButtons();

	// Java's layout, squeezed a little when the window is small (the GUI
	// scale can leave as little as ~280x160 to work with)
	bool compact() const { return height < 220; }
	int listTop() const { return compact() ? 38 : 48; }
	int listBottom() const { return height - (compact() ? 50 : 64); }
	int rowWidth() const { return width - 30 < ROW_WIDTH ? width - 30 : ROW_WIDTH; }
	int rowLeft() const { return width / 2 - rowWidth() / 2; }
	int rowRight() const { return width / 2 + rowWidth() / 2; }
	int scrollbarX() const { return rowRight() + 6; }
	int maxScroll() const;
	int rowAt(int x, int y) const;   // filtered index under (x, y), or -1

	static const int ROW_WIDTH = 270;
	static const int ITEM_HEIGHT = 36;

	Button* bPlay;
	Button* bCreate;
	Button* bEdit;
	Button* bDelete;
	Button* bRecreate;
	Button* bCancel;
	TextBox* tbSearch;

	LevelSummaryList levels;     // every world, most recently played first
	std::vector<int> filtered;   // indices into levels matching the search
	int selected;                // index into filtered, or -1
	float scroll;
	bool draggingScrollbar;
	int dragStartY;
	float dragStartScroll;
	int lastClickRow;
	int lastClickTime;
	bool started;
};

// Java Edition's "Edit World", cut down to what we can do: rename it.
class EditWorldScreen : public Screen
{
public:
	EditWorldScreen(const LevelSummary& level);
	virtual ~EditWorldScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);

protected:
	void buttonClicked(Button* button);
	void mouseClicked(int x, int y, int buttonNum);
	void keyPressed(int key);
	void keyboardNewChar(char c);

private:
	void save();
	void back();

	LevelSummary level;
	TextBox* tbName;
	Button* bSave;
	Button* bCancel;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__WorldSelectScreen_H__*/
