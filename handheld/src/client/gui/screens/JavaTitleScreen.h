#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaTitleScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaTitleScreen_H__

// The title screen on PC builds, laid out like Java Edition's: the logo and
// its splash, Singleplayer / Multiplayer, Options... / Quit Game, the version
// in the bottom-left corner and the copyright in the bottom-right.
// Phones and tablets keep Touch::StartMenuScreen.

#include "JavaScreen.h"
#include "../components/Button.h"

class JavaTitleScreen : public JavaScreen
{
public:
	JavaTitleScreen();
	virtual ~JavaTitleScreen();

	void init();
	void setupPositions();
	void tick();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);
	bool isInGameScreen() { return false; }

protected:
	void buttonClicked(Button* button);
	void keyPressed(int key);

private:
	void updateLicense();
	void logoRect(float& x0, float& y0, float& w, float& h);

	Button* bSingleplayer;
	Button* bMultiplayer;
	Button* bOptions;
	Button* bQuit;
	std::string version;
	std::string copyright;
	std::string splash;
	int splashIndex;   // (Up arrow steps through them: an easter egg)
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaTitleScreen_H__*/
