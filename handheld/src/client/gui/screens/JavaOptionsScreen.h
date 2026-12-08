#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaOptionsScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaOptionsScreen_H__

// The options menus on PC builds, laid out like Java Edition's: a main
// "Options" screen (FOV, the account, and a button per group of settings),
// and a two-column list of "Name: Value" buttons and sliders for each group
// (Music & Sounds, Video Settings, Controls, Game Settings).
// Phones and tablets keep OptionsScreen; createOptionsScreen() picks.

#include "JavaScreen.h"
#include "../components/Button.h"
#include "../../Options.h"
#include "../../../util/Mth.h"
#include <vector>

class TextBox;

// The options screen for this build (the Java-style one on PC).
Screen* createOptionsScreen();

// One option as a Java-style widget: a button that cycles the value
// ("Graphics: Fancy"), or a slider with the value written on it ("FOV: 70").
class OptionWidget : public Button
{
public:
	OptionWidget(int id, Minecraft* minecraft, const Options::Option* option);

	bool isSlider() const { return kind == SLIDER_PROGRESS || kind == SLIDER_STEPS; }
	void refresh();                       // read the value back from the options
	void activate();                      // (buttons) step to the next value
	void dragTo(int mx, bool commit);     // (sliders) set from the mouse position
	void render(Minecraft* minecraft, int xm, int ym);

	const Options::Option* option;

private:
	enum Kind { TOGGLE, CYCLE, SLIDER_PROGRESS, SLIDER_STEPS };
	std::string valueText() const;
	int nearestStep(int value) const;

	Minecraft* mc;
	Kind kind;
	std::vector<int> steps;
	float pos;      // slider position, 0..1
	int stepValue;  // the value at pos, for step sliders
};

// What the option screens share: their widgets, and dragging a slider.
class JavaOptionsBase : public JavaScreen
{
public:
	JavaOptionsBase();
	virtual ~JavaOptionsBase();

protected:
	OptionWidget* addWidget(const Options::Option* option);
	OptionWidget* widgetAt(int x, int y);
	void renderWidgets(int xm, int ym);
	void mouseClicked(int x, int y, int buttonNum);
	void mouseReleased(int x, int y, int buttonNum);

	std::vector<OptionWidget*> widgets;
	OptionWidget* dragging;
	int clipTop, clipBottom;   // widgets only count inside these (scrolling lists)
};

class JavaOptionsScreen : public JavaOptionsBase
{
public:
	JavaOptionsScreen();
	virtual ~JavaOptionsScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);

protected:
	void buttonClicked(Button* button);
	void keyPressed(int key);

private:
	void done();

	OptionWidget* wFov;
	Button* bAccount;
	Button* bSound;
	Button* bVideo;
	Button* bControls;
	Button* bGame;
	Button* bDone;
};

// One group of settings as a scrolling two-column list, with Done underneath.
class JavaOptionListScreen : public JavaOptionsBase
{
public:
	// backToControls: Done goes back to Controls (Mouse Settings) rather than Options
	JavaOptionListScreen(const std::string& title, const std::vector<const Options::Option*>& options, bool backToControls = false);
	virtual ~JavaOptionListScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);

protected:
	void buttonClicked(Button* button);
	void keyPressed(int key);

private:
	void done();
	int contentHeight() const;
	void clampScroll();

	std::string title;
	std::vector<const Options::Option*> optionList;
	Button* bDone;
	float scroll;
	bool backToControls;
};

// Controls: every key, by category, as Java's: click one and press the key
// you want (Escape: none); keys used twice show in red. Mouse Settings...
// has sensitivity, invert and auto-jump.
class JavaControlsScreen : public JavaScreen
{
public:
	JavaControlsScreen();
	virtual ~JavaControlsScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);

	static std::string keyName(int key);

protected:
	void buttonClicked(Button* button);
	void mouseClicked(int x, int y, int buttonNum);
	void keyPressed(int key);

private:
	struct Row { const char* header; int binding; };   // binding -1: a header
	void done();
	int rowTop(int row) const;
	int rowWidth() const { return Mth::Min(300, width - 30); }
	int contentHeight() const { return (int)rows.size() * 20 + 4; }
	void clampScroll();
	bool conflicts(int binding) const;

	std::vector<Options::KeyBinding> bindings;
	std::vector<Row> rows;
	int selecting;   // the binding waiting for a key, or -1
	float scroll;
	int listTop, listBottom;

	Button* bMouse;
	Button* bReset;
	Button* bDone;
	Button* bKey;      // (drawn for each row)
	Button* bRowReset;
};

// Account & Skin: log in or register; once logged in, change your name,
// upload a skin, pick a cape (the same backend calls as the touch options'
// Account tab).
class JavaAccountScreen : public JavaScreen
{
public:
	JavaAccountScreen();
	virtual ~JavaAccountScreen();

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
	bool loggedIn() const;
	void refresh();             // after logging in or out: who's shown, the capes
	void done();
	void focus(TextBox* box);
	std::vector<TextBox*> visibleBoxes() const;
	void capeRect(int index, int& x, int& y, int& w, int& h) const;   // -1: "none"
	void setCape(const std::string& name);
	bool pickPng(std::string& path);

	TextBox* tbUser;
	TextBox* tbPass;
	TextBox* tbNewName;
	Button* bLogin;
	Button* bRegister;
	Button* bChangeName;
	Button* bUploadSkin;
	Button* bLogout;
	Button* bDone;

	std::vector<std::string> capes;
	std::vector<std::string> capePaths;
	bool capesFetched;
	std::string status;
	// where the UUID line is (it copies itself when clicked); false: not shown
	bool uuidRect(int& x0, int& y0, int& x1, int& y1);
	int capeTop;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaOptionsScreen_H__*/
