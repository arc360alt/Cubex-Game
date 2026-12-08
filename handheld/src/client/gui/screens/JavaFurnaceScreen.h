#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaFurnaceScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaFurnaceScreen_H__

// A furnace on PC builds, laid out and clicked like Java Edition's: what
// to smelt on top, the fuel below it, the flame and the progress arrow,
// and what came out on the right; your inventory underneath.
// Phones and tablets keep FurnaceScreen.

#include "JavaInventoryScreen.h"

class FurnaceTileEntity;
class FurnaceMenu;

class JavaFurnaceScreen : public JavaContainerScreen
{
public:
	JavaFurnaceScreen(FurnaceTileEntity* furnace);
	virtual ~JavaFurnaceScreen();

	void init();
	void tick();
	void removed();

protected:
	void renderPanelExtras(int mx, int my);
	void quickMove(int slot);

	ItemInstance containerGet(int index) const;
	void containerSet(int index, const ItemInstance& item);
	bool containerMayPlace(int index, const ItemInstance& item) const;

private:
	void drawFlame(int x, int y, int lit);   // lit: 0..13 rows from the bottom, -1: out

	FurnaceTileEntity* furnace;
	FurnaceMenu* menu;
	bool containerClosed;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaFurnaceScreen_H__*/
