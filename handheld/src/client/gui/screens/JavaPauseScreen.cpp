#include "JavaPauseScreen.h"
#include "JavaOptionsScreen.h"
#include "JavaAchievementsScreen.h"
#include "JavaStatsScreen.h"
#include "../../../network/RakNetInstance.h"
#include "../../../network/ServerSideNetworkHandler.h"
#include "../../../util/Mth.h"

JavaPauseScreen::JavaPauseScreen()
:	bBack(0), bAchievements(0), bStats(0), bOptions(0), bSide(0), bQuit(0)
{
}

JavaPauseScreen::~JavaPauseScreen()
{
	delete bBack;
	delete bAchievements;
	delete bStats;
	delete bOptions;
	delete bSide;
	delete bQuit;
}

bool JavaPauseScreen::isHost() const
{
	return minecraft->raknetInstance && minecraft->raknetInstance->isServer() && minecraft->netCallback;
}

bool JavaPauseScreen::isGuest() const
{
	return minecraft->raknetInstance && !minecraft->raknetInstance->isServer();
}

void JavaPauseScreen::init()
{
	bBack    = new Button(1, "Back to Game");
	bAchievements = new Button(5, "Achievements");
	bStats   = new Button(6, "Statistics");
	bOptions = new Button(2, "Options...");
	bSide    = new Button(3, "Open to LAN");
	bQuit    = new Button(4, isGuest() ? "Disconnect" : "Save and Quit to Title");

	buttons.push_back(bBack);
	buttons.push_back(bAchievements);
	buttons.push_back(bStats);
	buttons.push_back(bOptions);
	buttons.push_back(bSide);
	buttons.push_back(bQuit);

#if defined(APPLE_DEMO_PROMOTION) || defined(RPI) || defined(DEMO_MODE)
	bSide->active = false;
#endif
	if (isGuest()) {
		bSide->msg = "Copy Map";
	} else if (isHost()) {
		updateLanText();
	} else {
		bSide->active = false;   // (no network at all)
	}

	for (unsigned int i = 0; i < buttons.size(); ++i)
		tabButtons.push_back(buttons[i]);
}

void JavaPauseScreen::updateLanText()
{
	if (!isHost()) return;
	ServerSideNetworkHandler* ss = (ServerSideNetworkHandler*)minecraft->netCallback;
	bSide->msg = ss->allowsIncomingConnections() ? "Close to LAN" : "Open to LAN";
}

void JavaPauseScreen::setupPositions()
{
	// Java: the title at 40, the buttons from a quarter of the way down,
	// 24 apart, with a gap before the last one. Squeezed on short windows.
	const bool small = height < 200;
	const int step = small ? 22 : 24;
	const int bw = Mth::Min(204, width - 20);
	const int half = (bw - 4) / 2;
	const int left = width / 2 - bw / 2;

	int y = height / 4 + 8;
	const int total = step * 3 + (small ? 4 : 24) + 20;
	if (y < 36) y = 36;
	if (y + total > height - 8) y = Mth::Max(28, height - 8 - total);

	bBack->x = left;               bBack->y = y;                 bBack->width = bw;      bBack->height = 20;
	bAchievements->x = left;       bAchievements->y = y + step;  bAchievements->width = half; bAchievements->height = 20;
	bStats->x = left + bw - half;  bStats->y = y + step;         bStats->width = half;   bStats->height = 20;
	bOptions->x = left;            bOptions->y = y + step * 2;   bOptions->width = half; bOptions->height = 20;
	bSide->x = left + bw - half;   bSide->y = y + step * 2;      bSide->width = half;    bSide->height = 20;
	bQuit->x = left;               bQuit->y = y + step * 3 + (small ? 4 : 24); bQuit->width = bw; bQuit->height = 20;
}

void JavaPauseScreen::render(int xm, int ym, float a)
{
	renderBackground();
	const int titleY = Mth::Min(40, bBack->y - 20);
	drawCenteredString(minecraft->font, "Game Menu", width / 2, titleY, WHITE);
	Screen::render(xm, ym, a);
}

void JavaPauseScreen::buttonClicked(Button* button)
{
	if (button == bBack) {
		minecraft->setScreen(NULL);
	} else if (button == bAchievements) {
		minecraft->setScreen(new JavaAchievementsScreen());
	} else if (button == bStats) {
		minecraft->setScreen(new JavaStatsScreen());
	} else if (button == bOptions) {
		minecraft->setScreen(createOptionsScreen());   // (comes back here when closed)
	} else if (button == bSide) {
		if (isGuest()) {
			minecraft->leaveGame(true);
		} else if (isHost()) {
			ServerSideNetworkHandler* ss = (ServerSideNetworkHandler*)minecraft->netCallback;
			ss->allowIncomingConnections(!ss->allowsIncomingConnections());
			updateLanText();
		}
	} else if (button == bQuit) {
		bQuit->active = false;
		JavaSavingScreen::leave(minecraft);
	}
}

void JavaSavingScreen::leave(Minecraft* mc)
{
	const bool guest = mc->raknetInstance && !mc->raknetInstance->isServer();
	if (guest || !mc->level) mc->leaveGame();
	else mc->setScreen(new JavaSavingScreen());
}

void JavaSavingScreen::render(int xm, int ym, float a)
{
	// the world/HUD pass can leave texturing or blending off, which drew the
	// dirt as a flat grey quad
	glEnable2(GL_TEXTURE_2D);
	glDisable2(GL_BLEND);
	glDisable2(GL_DEPTH_TEST);
	renderDirtBackground(0);
	drawCenteredString(minecraft->font, "Saving level...", width / 2, height / 2 - 4, WHITE);
	++rendered;
}

void JavaSavingScreen::tick()
{
	if (rendered >= 2) {
		rendered = -1000;
		minecraft->leaveGame();
	}
}
