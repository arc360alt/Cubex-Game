#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaTradeScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaTradeScreen_H__

// Trading with a villager: what it offers, one row each (what you give ->
// what you get, and a Trade button that's on when you can pay), how many
// emeralds you've got, and what a thing is when you point at it.

#include "JavaScreen.h"
#include "../components/Button.h"
#include "../../../world/entity/animal/Villager.h"
#include <vector>

class JavaTradeScreen : public JavaScreen
{
public:
	JavaTradeScreen(Villager* villager);
	virtual ~JavaTradeScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	void tick();
	bool isPauseScreen() { return false; }
	bool handleBackEvent(bool isDown);

protected:
	void buttonClicked(Button* button);

private:
	void drawItem(const ItemInstance& item, int x, int y);
	void refresh();
	int villagerId;
	std::vector<TradeOffer> offers;
	std::vector<Button*> tradeButtons;
	Button* bDone;
	int panelX, panelY, panelW, panelH;
	std::string title;
	std::string hover;
	int hoverX, hoverY;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaTradeScreen_H__*/
