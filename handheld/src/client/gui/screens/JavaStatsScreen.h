#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaStatsScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaStatsScreen_H__

// Game Menu > Statistics (PC): the player's general statistics, as Java
// Edition lists them, and how many achievements they've got. The server
// keeps them; online, we ask it for them when this opens.

#include "JavaScreen.h"
#include "../components/Button.h"

class JavaStatsScreen : public JavaScreen
{
public:
	JavaStatsScreen();
	virtual ~JavaStatsScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);

protected:
	void buttonClicked(Button* button);

private:
	void back();
	Button* bDone;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaStatsScreen_H__*/
