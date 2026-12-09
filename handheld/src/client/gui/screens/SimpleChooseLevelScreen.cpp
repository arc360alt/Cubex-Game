#include "SimpleChooseLevelScreen.h"
#include "ProgressScreen.h"
#include "ScreenChooser.h"
#include "../../Minecraft.h"
#include "../../../world/level/LevelSettings.h"
#include "../../../platform/time.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../platform/input/Mouse.h"
#include "../../../util/StringUtils.h"
#include <algorithm>

static const char ILLEGAL_FILE_CHARACTERS[] = {
	'/', '\n', '\r', '\t', '\0', '\f', '`', '?', '*', '\\', '<', '>', '|', '"', ':'
};

#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	#define JAVA_STYLE_UI 1   // desktop: Java Edition buttons (gui/gui.png)
#else
	#define JAVA_STYLE_UI 0   // mobile: touch buttons and header
#endif

static const int LABEL_COLOR = 0xffa0a0a0;
static const int DESC_COLOR  = 0xff808080;

SimpleChooseLevelScreen::SimpleChooseLevelScreen(const std::string& levelName)
:	bTitle(0),
	bBack(0),
	bGameMode(0),
	bWorldType(0),
	bCreate(0),
	bCancel(0),
	tbWorldName(0),
	tbSeed(0),
	hasChosen(false),
	gameType(GameType::Survival),
	worldType(WorldType::Infinite),
	levelName(levelName)
{
}

void SimpleChooseLevelScreen::prefill(const std::string& seedText, int gameType_, int worldType_)
{
	initialSeed = seedText;
	gameType = gameType_;
	worldType = worldType_;
}

// Back to where we came from: the world list (or the start menu for the demo).
void SimpleChooseLevelScreen::goBack()
{
	minecraft->screenChooser.setScreen(levelName == "_DemoLevel" ? SCREEN_STARTMENU : SCREEN_SELECTWORLD);
}

SimpleChooseLevelScreen::~SimpleChooseLevelScreen()
{
	delete bTitle;
	delete bBack;
	delete bGameMode;
	delete bWorldType;
	delete bCreate;
	delete bCancel;
	delete tbWorldName;
	delete tbSeed;
}

void SimpleChooseLevelScreen::init()
{
#if JAVA_STYLE_UI
	const int boxH = 20;
	bGameMode  = new Button(2, "");
	bWorldType = new Button(3, "");
	bCreate    = new Button(4, "Create New World");
	bCancel    = new Button(5, "Cancel");
#else
	const int boxH = 24;
	bTitle     = new Touch::THeader(0, "Create New World");
	bBack      = new Touch::TButton(1, "Back");
	bGameMode  = new Touch::TButton(2, "");
	bWorldType = new Touch::TButton(3, "");
	bCreate    = new Touch::TButton(4, "Create New World");
	bCancel    = new Touch::TButton(5, "Cancel");
#endif
	tbWorldName = new TextBox(10, levelName == "_DemoLevel" ? std::string("New World") : levelName);
	tbWorldName->h = boxH;
	tbSeed = new TextBox(11, initialSeed);
	tbSeed->h = boxH;
	updateToggleLabels();

	if (bTitle) buttons.push_back(bTitle);
	if (bBack) buttons.push_back(bBack);
	buttons.push_back(bGameMode);
	buttons.push_back(bWorldType);
	buttons.push_back(bCreate);
	buttons.push_back(bCancel);
	textBoxes.push_back(tbWorldName);
	textBoxes.push_back(tbSeed);

	tabButtons.push_back(bGameMode);
	tabButtons.push_back(bWorldType);
	tabButtons.push_back(bCreate);
	tabButtons.push_back(bCancel);
	if (bBack) tabButtons.push_back(bBack);

	tbWorldName->setFocus(minecraft);
}

void SimpleChooseLevelScreen::updateToggleLabels()
{
	if (bGameMode)
		bGameMode->msg = std::string("Game Mode: ") + (gameType == GameType::Creative ? "Creative" : "Survival");
	if (bWorldType)
		bWorldType->msg = std::string("World Type: ") + (worldType == WorldType::Old ? "Old" : "Infinite");
}

void SimpleChooseLevelScreen::setupPositions()
{
#if JAVA_STYLE_UI
	const int headerH = 24;   // room for the title drawn in render()
	const int btnH = 20;
#else
	const int headerH = bTitle->height;
	const int btnH = 24;

	bBack->x = 0;
	bBack->y = 0;
	bBack->width = 100;
	bTitle->x = bBack->width;
	bTitle->y = 0;
	bTitle->width = width - bBack->width;
#endif

	// One centred column, Java style
	const int colW = std::min(width - 40, 300);
	const int colX = (width - colW) / 2;
	const int gap = 6;
	const int labelH = 12;
	const int descH = 12;
	const int halfW = (colW - gap) / 2;

	const int contentH = (labelH + tbWorldName->h) + gap
	                   + (labelH + tbSeed->h) + gap * 2
	                   + (btnH + descH) + gap * 2
	                   + btnH;
	int y = headerH + std::max(4, (height - headerH - contentH) / 2);

	y += labelH;
	tbWorldName->x = colX; tbWorldName->y = y; tbWorldName->w = colW;
	y += tbWorldName->h + gap;

	y += labelH;
	tbSeed->x = colX; tbSeed->y = y; tbSeed->w = colW;
	y += tbSeed->h + gap * 2;

	bGameMode->x = colX;              bGameMode->y = y;  bGameMode->width = halfW;  bGameMode->height = btnH;
	bWorldType->x = colX + halfW + gap; bWorldType->y = y; bWorldType->width = halfW; bWorldType->height = btnH;
	y += btnH + descH + gap * 2;

	bCreate->x = colX;              bCreate->y = y;  bCreate->width = halfW;  bCreate->height = btnH;
	bCancel->x = colX + halfW + gap; bCancel->y = y; bCancel->width = halfW;  bCancel->height = btnH;
}

void SimpleChooseLevelScreen::render( int xm, int ym, float a )
{
	renderBackground();
	glEnable2(GL_BLEND);

#if JAVA_STYLE_UI
	drawCenteredString(minecraft->font, "Create New World", width / 2, 10, 0xffffffff);
#endif
	drawString(minecraft->font, "World Name", tbWorldName->x, tbWorldName->y - 11, LABEL_COLOR);
	tbWorldName->render(minecraft, xm, ym);

	drawString(minecraft->font, "Seed (leave blank for random)", tbSeed->x, tbSeed->y - 11, LABEL_COLOR);
	tbSeed->render(minecraft, xm, ym);

	const int descY = bGameMode->y + bGameMode->height + 3;
	drawCenteredString(minecraft->font,
		gameType == GameType::Creative ? "Unlimited resources, flying" : "Gather resources, stay alive",
		bGameMode->x + bGameMode->width / 2, descY, DESC_COLOR);
	drawCenteredString(minecraft->font,
		worldType == WorldType::Old ? "Finite 256x256 world" : "Endless world",
		bWorldType->x + bWorldType->width / 2, descY, DESC_COLOR);

	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void SimpleChooseLevelScreen::buttonClicked( Button* button )
{
	if (button == bBack || button == bCancel) {
		goBack();
		return;
	}
	if (button == bGameMode) {
		gameType = (gameType == GameType::Creative) ? GameType::Survival : GameType::Creative;
		updateToggleLabels();
		return;
	}
	if (button == bWorldType) {
		worldType = (worldType == WorldType::Old) ? WorldType::Infinite : WorldType::Old;
		updateToggleLabels();
		return;
	}
	if (button == bCreate)
		createWorld();
}

void SimpleChooseLevelScreen::createWorld()
{
	if (hasChosen) return;

	std::string displayName = Util::stringTrim(tbWorldName ? tbWorldName->text : std::string());
	if (displayName.empty()) displayName = "New World";
	std::string levelId = displayName;
	for (int i = 0; i < (int)(sizeof(ILLEGAL_FILE_CHARACTERS) / sizeof(char)); ++i)
		levelId = Util::stringReplace(levelId, std::string(1, ILLEGAL_FILE_CHARACTERS[i]), "");
	if (levelId.empty()) levelId = "world";
	levelId = getUniqueLevelName(levelId);

	std::string seedText = tbSeed ? Util::stringTrim(tbSeed->text) : std::string();
	int seed = getEpochTimeS();
	if (!seedText.empty()) {
		int tmpSeed;
		if (sscanf(seedText.c_str(), "%d", &tmpSeed) > 0)
			seed = tmpSeed;
		else
			seed = Util::hashCode(seedText);
	}

	if (tbWorldName) tbWorldName->loseFocus(minecraft);
	if (tbSeed) tbSeed->loseFocus(minecraft);

	LevelSettings settings(seed, gameType, worldType);
	minecraft->selectLevel(levelId, displayName, settings);
	minecraft->hostMultiplayer();
	minecraft->setScreen(new ProgressScreen());
	hasChosen = true;
}

void SimpleChooseLevelScreen::focusBox(TextBox* box)
{
	if (tbWorldName && tbWorldName != box) tbWorldName->loseFocus(minecraft);
	if (tbSeed && tbSeed != box) tbSeed->loseFocus(minecraft);
	if (box) box->setFocus(minecraft);
}

void SimpleChooseLevelScreen::keyboardNewChar(char inputChar)
{
	if (inputChar < 32 || inputChar >= 127) return;
	if (tbWorldName && tbWorldName->focused)
		tbWorldName->insertChar(inputChar, 64);
	else if (tbSeed && tbSeed->focused)
		tbSeed->insertChar(inputChar, 32);
}

void SimpleChooseLevelScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE) { // back to the world list, not the start menu
		goBack();
		return;
	}
	bool wFocus = tbWorldName && tbWorldName->focused;
	bool sFocus = tbSeed && tbSeed->focused;

	if (key == 9 && (wFocus || sFocus)) { // Tab: switch between the text boxes
		focusBox(wFocus ? tbSeed : tbWorldName);
		return;
	}
	if (wFocus && tbWorldName->handleEditKey(key)) return;
	if (sFocus && tbSeed->handleEditKey(key)) return;
	if (key == Keyboard::KEY_RETURN && (wFocus || sFocus)) {
		createWorld();
		return;
	}

	Screen::keyPressed(key);
}

void SimpleChooseLevelScreen::mouseClicked(int mx, int my, int btn)
{
	if (btn == MouseAction::ACTION_LEFT) {
		auto inBox = [](TextBox* tb, int x, int y) {
			return tb && x >= tb->x && x < tb->x + tb->w && y >= tb->y && y < tb->y + tb->h;
		};
		if (inBox(tbWorldName, mx, my)) focusBox(tbWorldName);
		else if (inBox(tbSeed, mx, my)) focusBox(tbSeed);
	}
	Screen::mouseClicked(mx, my, btn);
}

bool SimpleChooseLevelScreen::handleBackEvent(bool isDown) {
	if (!isDown)
		goBack();
	return true;
}
