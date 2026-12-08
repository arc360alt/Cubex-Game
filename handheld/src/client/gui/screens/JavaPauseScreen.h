#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaPauseScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaPauseScreen_H__

// The pause menu on PC builds, laid out like Java Edition's "Game Menu":
// Back to Game, Options... beside Open to LAN (or Copy Map when you're a
// guest on someone else's world), and Save and Quit to Title / Disconnect.
// Phones and tablets keep PauseScreen.

#include "JavaScreen.h"
#include "../components/Button.h"

class JavaPauseScreen : public JavaScreen
{
public:
	JavaPauseScreen();
	virtual ~JavaPauseScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);

protected:
	void buttonClicked(Button* button);

private:
	void updateLanText();
	bool isHost() const;
	bool isGuest() const;

	Button* bBack;
	Button* bAchievements;
	Button* bOptions;
	Button* bSide;    // Open to LAN (host) / Copy Map (guest)
	Button* bQuit;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaPauseScreen_H__*/
