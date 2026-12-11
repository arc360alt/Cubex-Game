#include "DeathScreen.h"
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
#include "JavaPauseScreen.h"
#endif
#include "ScreenChooser.h"
#include "../components/Button.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../../platform/time.h"
#include <cstdio>

static const int WAIT_TICKS = 30;

DeathScreen::DeathScreen()
:	bRespawn(0),
	bTitle(0),
	_hasChosen(false),
	_tick(0)
{
}

DeathScreen::~DeathScreen()
{
	delete bRespawn;
	delete bTitle;
}

void DeathScreen::init()
{
	if (minecraft->useTouchscreen()) {
		bRespawn = new Touch::TButton(1, "Respawn!");
		bTitle = new Touch::TButton(2, "Main menu");
	} else {
		// (PC: Java's wording)
		bRespawn = new Button(1, "Respawn");
		bTitle = new Button(2, "Title Screen");
	}
	buttons.push_back(bRespawn);
	buttons.push_back(bTitle);

	tabButtons.push_back(bRespawn);
	tabButtons.push_back(bTitle);
}

void DeathScreen::setupPositions()
{
	if (!minecraft->useTouchscreen()) {
		// Java: two 200-wide buttons under each other, a quarter down + 72
		const int w = 200 < width - 20 ? 200 : width - 20;
		int y = height / 4 + 72;
		if (y + 44 > height - 4) y = height - 48;
		bRespawn->width = bTitle->width = w;
		bRespawn->height = bTitle->height = 20;
		bRespawn->x = bTitle->x = (width - w) / 2;
		bRespawn->y = y;
		bTitle->y = y + 24;
		return;
	}
	bRespawn->width = bTitle->width = width / 4;

	bRespawn->y = bTitle->y = height / 2;
	bRespawn->x = width/2 - bRespawn->width - 10;
	bTitle->x = width/2 + 10;

	LOGI("xyz: %d, %d (%d, %d)\n", bTitle->x, bTitle->y, width, height);
}

void DeathScreen::tick() {
	++_tick;
}

void DeathScreen::render( int xm, int ym, float a )
{
	fillGradient(0, 0, width, height, 0x60500000, 0xa0803030);

	glPushMatrix2();
	glScalef2(2, 2, 2);
	const int titleY = minecraft->useTouchscreen() ? height / 8 : (bRespawn->y - 50) / 2;
	drawCenteredString(font, "You died!", width / 2 / 2, titleY, 0xffffff);
	glPopMatrix2();
	if (!minecraft->useTouchscreen() && minecraft->player) {
		// "Score: " and the number in yellow, as Java
		char num[16];
		sprintf(num, "%d", minecraft->player->score);
		const std::string label = "Score: ";
		const int w = font->width(label) + font->width(num);
		const int x = width / 2 - w / 2, y = bRespawn->y - 24;
		font->drawShadow(label, (float)x, (float)y, 0xffffffff);
		font->drawShadow(num, (float)(x + font->width(label)), (float)y, 0xffffff55);
	}

	if (_tick >= WAIT_TICKS)
		Screen::render(xm, ym, a);
}

void DeathScreen::buttonClicked( Button* button )
{
	if (_tick < WAIT_TICKS) return;

	if (button == bRespawn) {
		//RespawnPacket packet();
		//minecraft->raknetInstance->send(packet);

		minecraft->player->respawn();
		//minecraft->raknetInstance->send();
		minecraft->setScreen(NULL);
	}

	if (button == bTitle) {
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
		JavaSavingScreen::leave(minecraft);
#else
		minecraft->leaveGame();
#endif
	}
}
