#include "JavaStatsScreen.h"
#include "JavaPauseScreen.h"
#include "../../player/LocalPlayer.h"
#include "../../../world/level/Level.h"
#include "../../../world/achievement/Achievements.h"
#include "../../../network/RakNetInstance.h"
#include "../../../network/packet/AchievementsPacket.h"

JavaStatsScreen::JavaStatsScreen() : bDone(0) {}

JavaStatsScreen::~JavaStatsScreen() { delete bDone; }

void JavaStatsScreen::init()
{
	bDone = new Button(1, "Done");
	buttons.push_back(bDone);
	tabButtons.push_back(bDone);
	// Online: the server has the up-to-date numbers
	if (minecraft->level && minecraft->level->isClientSide && minecraft->raknetInstance) {
		AchievementsPacket packet(Achievements::REQUEST);
		minecraft->raknetInstance->send(packet);
	}
}

void JavaStatsScreen::setupPositions()
{
	bDone->width = 200;
	bDone->height = 20;
	bDone->x = width / 2 - 100;
	bDone->y = height - 28;
}

void JavaStatsScreen::render(int xm, int ym, float a)
{
	renderBackground();
	Font* font = minecraft->font;
	drawCenteredString(font, "Statistics", width / 2, 12, WHITE);
	const int top = 32, bottom = height - 36;
	renderListArea(top, bottom);

	Player* player = minecraft->player;
	if (player) {
		const int left = width / 2 - 110, right = width / 2 + 110;
		int y = top + 8;
		drawString(font, "General", left, y, 0xffffff55);
		y += 14;
		for (int i = 0; i < PlayerStats::NUM; ++i) {
			if (y > bottom - 10) break;
			const std::string v = PlayerStats::format(i, player->stats[i]);
			drawString(font, PlayerStats::name(i), left, y, (i % 2) ? GRAY : WHITE);
			drawString(font, v, right - font->width(v), y, (i % 2) ? GRAY : WHITE);
			y += 11;
		}
		if (y < bottom - 24) {
			y += 8;
			const int total = (int)Achievements::all().size();
			int got = 0;
			for (int i = 0; i < total; ++i) if (Achievements::has(player, i)) ++got;
			char buf[32];
			sprintf(buf, "%d / %d", got, total);
			drawString(font, "Achievements", left, y, 0xffffff55);
			drawString(font, buf, right - font->width(buf), y, WHITE);
		}
	}
	Screen::render(xm, ym, a);
}

void JavaStatsScreen::back()
{
	minecraft->setScreen(new JavaPauseScreen());
}

bool JavaStatsScreen::handleBackEvent(bool isDown)
{
	if (!isDown) back();
	return true;
}

void JavaStatsScreen::buttonClicked(Button* button)
{
	if (button == bDone) back();
}
