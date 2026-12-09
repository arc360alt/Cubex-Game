#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__DemoChooseLevelScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__DemoChooseLevelScreen_H__

#include "ChooseLevelScreen.h"
#include "../components/Button.h"
#include "../components/TextBox.h"

// "Create New World": world name, seed, game mode and world type on one
// screen, like Java Edition.
class SimpleChooseLevelScreen: public ChooseLevelScreen
{
public:
	SimpleChooseLevelScreen(const std::string& levelName);

	virtual ~SimpleChooseLevelScreen();

	// "Re-Create" from the world list: start from an existing world's settings.
	void prefill(const std::string& seedText, int gameType, int worldType);

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	void buttonClicked(Button* button);
	void keyboardNewChar(char inputChar);
	void keyPressed(int key);
	bool handleBackEvent(bool isDown);

private:
	// Desktop uses the Java-style buttons and a plain title (bTitle and bBack
	// stay null); mobile keeps the touch header and buttons.
	Button* bTitle;
	Button* bBack;
	Button* bGameMode;  // toggles Survival / Creative
	Button* bWorldType; // toggles Infinite / Old
	Button* bCreate;
	Button* bCancel;
	TextBox* tbWorldName;
	TextBox* tbSeed;

	bool hasChosen;
	int gameType;
	int worldType;

	std::string levelName;
	std::string initialSeed;

	void updateToggleLabels();
	void createWorld();
	void focusBox(TextBox* box);
	void goBack();

	void mouseClicked(int x, int y, int button) override;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__DemoChooseLevelScreen_H__*/
