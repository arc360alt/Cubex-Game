#include "JavaAchievementsScreen.h"
#include "JavaPauseScreen.h"
#include "../Font.h"
#include "../Gui.h"
#include "../components/Button.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../renderer/gles.h"
#include "../../renderer/Textures.h"
#include "../../renderer/entity/ItemRenderer.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../platform/input/Mouse.h"
#include "../../../util/Mth.h"
#include "../../../world/achievement/Achievements.h"
#include "../../../world/item/ItemInstance.h"
#include "../../../world/level/tile/Tile.h"
#include <cstdio>
#include <vector>

static const int CELL = 24;    // map pixels between achievements
static const int FRAME = 26;   // an achievement's frame

static const char* TAB_NAMES[Achievements::NUM_TABS] = { "Overworld", "Nether", "The End" };

int JavaAchievementsScreen::lastTab = 0;

JavaAchievementsScreen::JavaAchievementsScreen()
:	bDone(NULL), tab(lastTab),
	panelX(0), panelY(0), panelW(256), panelH(202),
	mapX(0), mapY(0), mapW(0), mapH(0),
	viewX(0), viewY(0), dragging(false), lastXm(0), lastYm(0), ticks(0)
{
}

JavaAchievementsScreen::~JavaAchievementsScreen()
{
	delete bDone;
}

void JavaAchievementsScreen::init()
{
	bDone = new Button(1, "Done");
	buttons.push_back(bDone);
	tabButtons.push_back(bDone);
}

void JavaAchievementsScreen::setupPositions()
{
	// Old Java's window was 256x202; smaller if the screen is
	panelW = Mth::Min(256, width - 8);
	panelH = Mth::Min(202, height - 6);
	panelX = (width - panelW) / 2;
	panelY = (height - panelH) / 2;
	// title + tabs on top, Done at the bottom, the map between
	mapX = panelX + 8;
	mapY = panelY + 30;
	mapW = panelW - 16;
	mapH = panelH - 30 - 28;

	bDone->width = 80;
	bDone->height = 20;
	bDone->x = panelX + panelW - 8 - 80;
	bDone->y = panelY + panelH - 24;

	setTab(tab);
}

void JavaAchievementsScreen::setTab(int t)
{
	tab = lastTab = t;
	// Start on the tab's first achievement, a little in from the left
	const std::vector<Achievement>& all = Achievements::all();
	int minY = 0, maxY = 0;
	for (size_t i = 0; i < all.size(); ++i) {
		if (all[i].tab != tab) continue;
		minY = Mth::Min(minY, all[i].y);
		maxY = Mth::Max(maxY, all[i].y);
	}
	viewX = -(float)CELL;
	viewY = ((minY + maxY) * CELL + FRAME) / 2.0f - mapH / 2.0f;
	clampView();
}

void JavaAchievementsScreen::clampView()
{
	const std::vector<Achievement>& all = Achievements::all();
	int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
	bool any = false;
	for (size_t i = 0; i < all.size(); ++i) {
		if (all[i].tab != tab) continue;
		const int x = all[i].x * CELL, y = all[i].y * CELL;
		if (!any) { x0 = x1 = x; y0 = y1 = y; any = true; }
		x0 = Mth::Min(x0, x); y0 = Mth::Min(y0, y);
		x1 = Mth::Max(x1, x); y1 = Mth::Max(y1, y);
	}
	// (keep the achievements in view, with a cell of room round them)
	const float loX = (float)(x0 - CELL), hiX = (float)(x1 + FRAME + CELL - mapW);
	const float loY = (float)(y0 - CELL), hiY = (float)(y1 + FRAME + CELL - mapH);
	viewX = hiX < loX ? (loX + hiX) / 2 : Mth::Max(loX, Mth::Min(hiX, viewX));
	viewY = hiY < loY ? (loY + hiY) / 2 : Mth::Max(loY, Mth::Min(hiY, viewY));
}

void JavaAchievementsScreen::tabRect(int t, int& x0, int& y0, int& x1, int& y1) const
{
	// along the top, right of the title
	const int w = Mth::Min(60, (panelW - 16) / 3 - 2);
	x1 = panelX + panelW - 8 - (Achievements::NUM_TABS - 1 - t) * (w + 2);
	x0 = x1 - w;
	y0 = panelY + 14;
	y1 = mapY;
}

bool JavaAchievementsScreen::insideMap(int x, int y) const
{
	return x >= mapX && y >= mapY && x < mapX + mapW && y < mapY + mapH;
}

int JavaAchievementsScreen::achievementAt(int xm, int ym) const
{
	if (!insideMap(xm, ym)) return -1;
	const std::vector<Achievement>& all = Achievements::all();
	for (size_t i = 0; i < all.size(); ++i) {
		if (all[i].tab != tab) continue;
		const int x = mapX + all[i].x * CELL - (int)viewX, y = mapY + all[i].y * CELL - (int)viewY;
		if (xm >= x && xm < x + FRAME && ym >= y && ym < y + FRAME) return (int)i;
	}
	return -1;
}

void JavaAchievementsScreen::tick()
{
	++ticks;
}

// (back to the game menu it was opened from)
void JavaAchievementsScreen::back()
{
	minecraft->setScreen(new JavaPauseScreen());
}

bool JavaAchievementsScreen::handleBackEvent(bool isDown)
{
	if (!isDown) back();
	return true;
}

void JavaAchievementsScreen::buttonClicked(Button* button)
{
	if (button == bDone) back();
}

void JavaAchievementsScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE) { back(); return; }
	Screen::keyPressed(key);
}

void JavaAchievementsScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT) {
		for (int t = 0; t < Achievements::NUM_TABS; ++t) {
			int x0, y0, x1, y1;
			tabRect(t, x0, y0, x1, y1);
			if (x >= x0 && x < x1 && y >= y0 && y < y1) {
				if (t != tab) setTab(t);
				return;
			}
		}
		if (insideMap(x, y)) {
			dragging = true;
			lastXm = x;
			lastYm = y;
			return;
		}
	}
	Screen::mouseClicked(x, y, buttonNum);
}

void JavaAchievementsScreen::mouseReleased(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT) dragging = false;
	Screen::mouseReleased(x, y, buttonNum);
}

// 0: got it, 1: can be got, 2: not yet (needs another first)
void JavaAchievementsScreen::drawFrame(int x, int y, int state)
{
	const int edge = state == 0 ? (int)0xffd8a830 : (int)0xff000000;
	const int bg   = state == 0 ? (int)0xffc6c6c6 : state == 1 ? (int)0xff8b8b8b : (int)0xff3c3c3c;
	const int lite = state == 0 ? (int)0xffffffff : state == 1 ? (int)0xffb0b0b0 : (int)0xff555555;
	const int dark = state == 0 ? (int)0xff555555 : state == 1 ? (int)0xff505050 : (int)0xff222222;
	fill(x, y, x + FRAME, y + FRAME, edge);
	fill(x + 1, y + 1, x + FRAME - 1, y + FRAME - 1, bg);
	fill(x + 1, y + 1, x + FRAME - 2, y + 2, lite);
	fill(x + 1, y + 1, x + 2, y + FRAME - 2, lite);
	fill(x + 2, y + FRAME - 2, x + FRAME - 1, y + FRAME - 1, dark);
	fill(x + FRAME - 2, y + 2, x + FRAME - 1, y + FRAME - 1, dark);
}

// What it is: the name, then the description (wrapped), then whether
// it's been got or what it needs
void JavaAchievementsScreen::drawTooltip(int index, int x, int y)
{
	const std::vector<Achievement>& all = Achievements::all();
	const Achievement& a = all[index];
	Player* player = minecraft->player;
	const bool got = Achievements::has(player, index);
	const bool can = Achievements::available(player, index);

	std::vector<std::string> lines;
	std::vector<int> colors;
	lines.push_back(a.name);
	colors.push_back(got ? (int)0xffffffff : can ? (int)0xffffff80 : (int)0xff808080);

	const int wrap = Mth::Max(100, Mth::Min(150, width - 20));
	std::string line, word;
	const std::string text = can || got ? a.description : "Requires '" + all[a.parent].name + "'";
	for (size_t i = 0; i <= text.size(); ++i) {
		if (i == text.size() || text[i] == ' ') {
			const std::string tryLine = line.empty() ? word : line + " " + word;
			if (!line.empty() && font->width(tryLine) > wrap) { lines.push_back(line); colors.push_back((int)0xffa0a0a0); line = word; }
			else line = tryLine;
			word.clear();
		} else word += text[i];
	}
	if (!line.empty()) { lines.push_back(line); colors.push_back(can || got ? (int)0xffa0a0a0 : (int)0xffc04040); }
	if (got) { lines.push_back("Taken!"); colors.push_back((int)0xff9090ff); }

	int w = 0;
	for (size_t i = 0; i < lines.size(); ++i) w = Mth::Max(w, font->width(lines[i]));
	const int h = (int)lines.size() * 10 - 2;
	x += 12; y -= 4;
	if (x + w + 4 > width) x = Mth::Max(4, x - 24 - w);
	if (y + h + 4 > height) y = height - h - 4;
	if (y < 4) y = 4;
	fill(x - 3, y - 3, x + w + 3, y + h + 3, (int)0xf0100010);
	fill(x - 3, y - 3, x + w + 3, y - 2, (int)0x505000ff);
	fill(x - 3, y + h + 2, x + w + 3, y + h + 3, (int)0x5028007f);
	for (size_t i = 0; i < lines.size(); ++i)
		font->drawShadow(lines[i], (float)x, (float)(y + i * 10), colors[i]);
}

void JavaAchievementsScreen::render(int xm, int ym, float a)
{
	if (dragging) {
		viewX -= (float)(xm - lastXm);
		viewY -= (float)(ym - lastYm);
		lastXm = xm; lastYm = ym;
		clampView();
	}
	renderBackground();

	// The window
	fill(panelX, panelY, panelX + panelW, panelY + panelH, (int)0xff000000);
	fill(panelX + 1, panelY + 1, panelX + panelW - 1, panelY + panelH - 1, (int)0xffc6c6c6);
	fill(panelX + 1, panelY + 1, panelX + panelW - 2, panelY + 2, (int)0xffffffff);
	fill(panelX + 1, panelY + 1, panelX + 2, panelY + panelH - 2, (int)0xffffffff);
	fill(panelX + 2, panelY + panelH - 2, panelX + panelW - 1, panelY + panelH - 1, (int)0xff555555);
	fill(panelX + panelW - 2, panelY + 2, panelX + panelW - 1, panelY + panelH - 1, (int)0xff555555);

	// "Achievements" and how many you've got
	Player* player = minecraft->player;
	const std::vector<Achievement>& all = Achievements::all();
	int got = 0;
	for (size_t i = 0; i < all.size(); ++i) if (Achievements::has(player, (int)i)) ++got;
	char count[32];
	sprintf(count, "%d/%d", got, (int)all.size());
	font->draw("Achievements", (float)(panelX + 8), (float)(panelY + 5), (int)0xff404040, false);
	font->draw(count, (float)(panelX + 8), (float)(panelY + panelH - 17), (int)0xff404040, false);

	// The tabs
	for (int t = 0; t < Achievements::NUM_TABS; ++t) {
		int x0, y0, x1, y1;
		tabRect(t, x0, y0, x1, y1);
		const bool sel = t == tab;
		const bool hov = xm >= x0 && xm < x1 && ym >= y0 && ym < y1;
		fill(x0, y0, x1, y1, (int)0xff000000);
		fill(x0 + 1, y0 + 1, x1 - 1, y1, sel ? (int)0xffc6c6c6 : hov ? (int)0xffa8a8b8 : (int)0xff8b8b8b);
		fill(x0 + 1, y0 + 1, x1 - 1, y0 + 2, (int)0xffffffff);
		std::string name = TAB_NAMES[t];
		while (font->width(name) > x1 - x0 - 4 && name.size() > 1) name.erase(name.size() - 1);
		font->draw(name, (float)((x0 + x1 - font->width(name)) / 2), (float)(y0 + 4), sel ? (int)0xff202020 : (int)0xff404040, false);
	}

	// The map, clipped to its box
	fill(mapX - 1, mapY - 1, mapX + mapW + 1, mapY + mapH + 1, (int)0xff000000);
	const float gs = Gui::GuiScale;
	glEnable2(GL_SCISSOR_TEST);
	glScissor((int)(mapX * gs), (int)(minecraft->height - (mapY + mapH) * gs), (int)(mapW * gs), (int)(mapH * gs));

	// the dimension's ground, darkened, scrolling with the map
	Tile* ground = tab == Achievements::NETHER ? Tile::netherrack : tab == Achievements::END ? Tile::endStone : Tile::dirt;
	const int tex = ground->getTexture(0);
	minecraft->textures->loadAndBindTexture("terrain.png");
	glColor4f2(0.45f, 0.45f, 0.45f, 1);
	const int ox = Mth::floor(viewX / 16.0f) * 16, oy = Mth::floor(viewY / 16.0f) * 16;
	for (int ty = oy; ty < viewY + mapH; ty += 16)
		for (int tx = ox; tx < viewX + mapW; tx += 16)
			blit(mapX + tx - (int)viewX, mapY + ty - (int)viewY, (tex % 16) * 16, (tex / 16) * 16, 16, 16);
	glColor4f2(1, 1, 1, 1);

	// the lines to what each needs: grey once got, green if it can be got
	const bool blink = (ticks / 10) % 2 == 0;
	for (size_t i = 0; i < all.size(); ++i) {
		const Achievement& ac = all[i];
		if (ac.tab != tab || ac.parent < 0 || all[ac.parent].tab != tab) continue;
		const Achievement& p = all[ac.parent];
		const int cx = mapX + ac.x * CELL - (int)viewX + FRAME / 2, cy = mapY + ac.y * CELL - (int)viewY + FRAME / 2;
		const int px = mapX + p.x * CELL - (int)viewX + FRAME / 2,  py = mapY + p.y * CELL - (int)viewY + FRAME / 2;
		const bool gotIt = Achievements::has(player, (int)i);
		const bool can = Achievements::available(player, (int)i);
		const int col = gotIt ? (int)0xffa0a0a0 : can ? (blink ? (int)0xff00ff00 : (int)0xff00a000) : (int)0xff000000;
		fill(Mth::Min(cx, px), cy, Mth::Max(cx, px) + 1, cy + 1, col);
		fill(px, Mth::Min(cy, py), px + 1, Mth::Max(cy, py) + 1, col);
	}

	// the achievements
	for (size_t i = 0; i < all.size(); ++i) {
		const Achievement& ac = all[i];
		if (ac.tab != tab) continue;
		const int x = mapX + ac.x * CELL - (int)viewX, y = mapY + ac.y * CELL - (int)viewY;
		if (x + FRAME < mapX || y + FRAME < mapY || x > mapX + mapW || y > mapY + mapH) continue;
		const int state = Achievements::has(player, (int)i) ? 0 : Achievements::available(player, (int)i) ? 1 : 2;
		drawFrame(x, y, state);
		ItemInstance icon(ac.iconId, 1, ac.iconAux);
		glDisable2(GL_DEPTH_TEST);
		glColor4f2(1, 1, 1, 1);
		ItemRenderer::renderGuiItem(font, minecraft->textures, &icon, (float)(x + 5), (float)(y + 5), true);
		glColor4f2(1, 1, 1, 1);
		if (state != 0) {
			glEnable2(GL_BLEND);
			glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			fill(x + 2, y + 2, x + FRAME - 2, y + FRAME - 2, state == 1 ? (int)0x50000000 : (int)0xb0000000);
		}
	}
	glDisable2(GL_SCISSOR_TEST);

	Screen::render(xm, ym, a);

	if (!dragging) {
		const int hovered = achievementAt(xm, ym);
		if (hovered >= 0) {
			glEnable2(GL_BLEND);
			drawTooltip(hovered, xm, ym);
		}
	}
}
