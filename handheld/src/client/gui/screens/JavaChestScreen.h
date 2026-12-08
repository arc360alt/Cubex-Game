#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaChestScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaChestScreen_H__

// A chest on PC builds, laid out and clicked like Java Edition's: "Chest"
// (3 rows) or "Large Chest" (6 rows) on top, your inventory underneath.
// Phones and tablets keep ChestScreen.

#include "JavaInventoryScreen.h"

class ChestTileEntity;
class ContainerMenu;

class JavaChestScreen : public JavaContainerScreen
{
public:
	JavaChestScreen(ChestTileEntity* chest);
	virtual ~JavaChestScreen();

	void init();
	void tick();
	void removed();

protected:
	void renderPanelExtras(int mx, int my);
	void quickMove(int slot);

	ItemInstance containerGet(int index) const;
	void containerSet(int index, const ItemInstance& item);

private:
	ChestTileEntity* chest;
	ContainerMenu* menu;
	int rows;
	bool containerClosed;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaChestScreen_H__*/
