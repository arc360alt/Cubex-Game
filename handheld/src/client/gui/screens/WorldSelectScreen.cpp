#include "WorldSelectScreen.h"
#include "ProgressScreen.h"
#include "ScreenChooser.h"
#include "SimpleChooseLevelScreen.h"
#include "touch/TouchSelectWorldScreen.h"   // (TouchDeleteWorldScreen: "are you sure?")
#include "../Gui.h"
#include "../../Minecraft.h"
#include "../../renderer/gles.h"
#include "../../renderer/Tesselator.h"
#include "../../renderer/Textures.h"
#include "../../../world/level/LevelSettings.h"
#include "../../../platform/time.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../platform/input/Mouse.h"
#include "../../../util/StringUtils.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <sstream>

static const int WHITE = 0xffffffff;
static const int GRAY = 0xff808080;
static const int HINT = 0xff707070;

static std::string lowercase(std::string s) {
	for (size_t i = 0; i < s.size(); ++i) s[i] = (char)std::tolower((unsigned char)s[i]);
	return s;
}

// "12/7/26, 3:45 PM", like Java Edition's list
static std::string formatLastPlayed(int lastPlayed) {
	if (lastPlayed <= 0) return "never played";
	time_t t = (time_t)lastPlayed;
	struct tm* lt = localtime(&t);
	if (!lt) return "";
	int hour = lt->tm_hour % 12;
	if (hour == 0) hour = 12;
	char buf[64];
	snprintf(buf, sizeof(buf), "%d/%d/%02d, %d:%02d %s", lt->tm_mon + 1, lt->tm_mday, lt->tm_year % 100,
		hour, lt->tm_min, lt->tm_hour < 12 ? "AM" : "PM");
	return buf;
}

// Keep a line of text inside maxWidth, ending it with "..." if it had to be cut.
static std::string fitText(Font* font, const std::string& s, int maxWidth) {
	if (font->width(s) <= maxWidth) return s;
	std::string out = s;
	while (!out.empty() && font->width(out + "...") > maxWidth)
		out.erase(out.size() - 1);
	return out + "...";
}

//
// The world list
//
WorldSelectScreen::WorldSelectScreen()
:	bPlay(0), bCreate(0), bEdit(0), bDelete(0), bRecreate(0), bCancel(0),
	tbSearch(0),
	selected(-1),
	scroll(0),
	draggingScrollbar(false),
	dragStartY(0),
	dragStartScroll(0),
	lastClickRow(-1),
	lastClickTime(0),
	started(false)
{
}

WorldSelectScreen::~WorldSelectScreen()
{
	delete bPlay;
	delete bCreate;
	delete bEdit;
	delete bDelete;
	delete bRecreate;
	delete bCancel;
	delete tbSearch;
}

void WorldSelectScreen::init()
{
	bPlay     = new Button(1, "Play Selected World");
	bCreate   = new Button(2, "Create New World");
	bEdit     = new Button(3, "Edit");
	bDelete   = new Button(4, "Delete");
	bRecreate = new Button(5, "Re-Create");
	bCancel   = new Button(6, "Cancel");
	buttons.push_back(bPlay);
	buttons.push_back(bCreate);
	buttons.push_back(bEdit);
	buttons.push_back(bDelete);
	buttons.push_back(bRecreate);
	buttons.push_back(bCancel);

	tbSearch = new TextBox(10, "");
	tbSearch->h = 20;
	tbSearch->setFocus(minecraft);   // (type straight away to search, like Java)

	loadLevels();
	applyFilter();
	if (!filtered.empty()) select(0);
	updateButtons();
}

void WorldSelectScreen::setupPositions()
{
	const bool small = compact();
	const int btnH = small ? 18 : 20;

	// search box under the title
	tbSearch->w = std::min(200, width - 20);
	tbSearch->x = width / 2 - tbSearch->w / 2;
	tbSearch->y = small ? 17 : 22;
	tbSearch->h = small ? 16 : 20;

	// two rows of buttons at the bottom, Java's layout: 308 wide, or as much
	// as fits
	const int total = std::min(308, width - 8);
	const int left = width / 2 - total / 2;
	const int wide = (total - 4) / 2;
	const int narrow = (total - 12) / 4;
	const int row2 = height - btnH - 6;
	const int row1 = row2 - btnH - 4;
	struct { Button* b; int x, y, w; } layout[] = {
		{ bPlay,     left,                     row1, wide },
		{ bCreate,   left + total - wide,      row1, wide },
		{ bEdit,     left,                     row2, narrow },
		{ bDelete,   left + (narrow + 4),      row2, narrow },
		{ bRecreate, left + 2 * (narrow + 4),  row2, narrow },
		{ bCancel,   left + total - narrow,    row2, narrow },
	};
	for (size_t i = 0; i < sizeof(layout) / sizeof(layout[0]); ++i) {
		layout[i].b->x = layout[i].x;
		layout[i].b->y = layout[i].y;
		layout[i].b->width = layout[i].w;
		layout[i].b->height = btnH;
	}

	clampScroll();   // (the list may have grown or shrunk with the window)
}

void WorldSelectScreen::loadLevels()
{
	levels.clear();
	LevelSummaryList all;
	minecraft->getLevelSource()->getLevelList(all);
	std::sort(all.begin(), all.end());   // most recently played first
	for (size_t i = 0; i < all.size(); ++i)
		if (all[i].id != LevelStorageSource::TempLevelId)
			levels.push_back(all[i]);
}

void WorldSelectScreen::applyFilter()
{
	// keep the same world selected if it still matches
	std::string keepId;
	if (const LevelSummary* s = selectedLevel()) keepId = s->id;

	std::string query = lowercase(Util::stringTrim(tbSearch ? tbSearch->text : std::string()));
	filtered.clear();
	for (size_t i = 0; i < levels.size(); ++i) {
		if (query.empty()
				|| lowercase(levels[i].name).find(query) != std::string::npos
				|| lowercase(levels[i].id).find(query) != std::string::npos)
			filtered.push_back((int)i);
	}

	selected = -1;
	for (size_t i = 0; i < filtered.size(); ++i)
		if (levels[filtered[i]].id == keepId) selected = (int)i;
	clampScroll();
	updateButtons();
}

const LevelSummary* WorldSelectScreen::selectedLevel() const
{
	if (selected < 0 || selected >= (int)filtered.size()) return NULL;
	return &levels[filtered[selected]];
}

void WorldSelectScreen::updateButtons()
{
	const bool has = selectedLevel() != NULL;
	if (bPlay) bPlay->active = has && !started;
	if (bEdit) bEdit->active = has;
	if (bDelete) bDelete->active = has;
	if (bRecreate) bRecreate->active = has;
}

void WorldSelectScreen::select(int index)
{
	if (index < 0 || index >= (int)filtered.size()) index = -1;
	selected = index;
	if (selected >= 0) scrollTo(selected);
	updateButtons();
}

int WorldSelectScreen::maxScroll() const
{
	int contentH = (int)filtered.size() * ITEM_HEIGHT + 4;
	return std::max(0, contentH - (listBottom() - listTop()));
}

void WorldSelectScreen::clampScroll()
{
	if (scroll > maxScroll()) scroll = (float)maxScroll();
	if (scroll < 0) scroll = 0;
}

void WorldSelectScreen::scrollTo(int index)
{
	const int top = index * ITEM_HEIGHT + 4;
	const int bottom = top + ITEM_HEIGHT;
	const int viewH = listBottom() - listTop();
	if (top - 4 < scroll) scroll = (float)(top - 4);
	if (bottom > scroll + viewH) scroll = (float)(bottom - viewH);
	clampScroll();
}

int WorldSelectScreen::rowAt(int x, int y) const
{
	if (x < rowLeft() || x >= rowRight() || y < listTop() || y >= listBottom()) return -1;
	int local = y - listTop() + (int)scroll - 4;
	if (local < 0) return -1;
	int row = local / ITEM_HEIGHT;
	return row < (int)filtered.size() ? row : -1;
}

void WorldSelectScreen::playSelected()
{
	const LevelSummary* level = selectedLevel();
	if (!level || started) return;
	started = true;
	tbSearch->loseFocus(minecraft);
	minecraft->selectLevel(level->id, level->name, LevelSettings::None());
	minecraft->hostMultiplayer();
	minecraft->setScreen(new ProgressScreen());
}

void WorldSelectScreen::tick()
{
}

void WorldSelectScreen::render(int xm, int ym, float a)
{
	renderBackground();
	glEnable2(GL_BLEND);

	const int top = listTop(), bottom = listBottom();
	const int left = rowLeft(), right = rowRight();

	// mouse wheel over the list
	if (ym >= top && ym < bottom) {
		float s = Mouse::consumeScrollY();
		if (s != 0) {
			scroll -= s * (ITEM_HEIGHT / 2);
			clampScroll();
		}
	}
	// dragging the scrollbar
	if (draggingScrollbar) {
		if (!Mouse::isButtonDown(MouseAction::ACTION_LEFT)) {
			draggingScrollbar = false;
		} else {
			const int viewH = bottom - top;
			const int contentH = (int)filtered.size() * ITEM_HEIGHT + 4;
			const int thumbH = std::max(32, viewH * viewH / std::max(contentH, 1));
			const int track = viewH - thumbH;
			if (track > 0) scroll = dragStartScroll + (float)(ym - dragStartY) * maxScroll() / track;
			clampScroll();
		}
	}

	// the list area: darker, with a line above and below like Java
	fill(0, top, width, bottom, 0x60000000);
	fill(0, top - 1, width, top, 0xff000000);
	fill(0, top, width, top + 1, 0x40ffffff);
	fill(0, bottom - 1, width, bottom, 0xff000000);
	fill(0, bottom, width, bottom + 1, 0x40ffffff);

	// the worlds, clipped to the list area
	const float scale = Gui::GuiScale;
	glEnable2(GL_SCISSOR_TEST);
	glScissor(0, (GLint)(minecraft->height - scale * bottom), (GLsizei)(scale * width), (GLsizei)(scale * (bottom - top)));

	Font* font = minecraft->font;
	const int hoverRow = draggingScrollbar ? -1 : rowAt(xm, ym);
	for (int i = 0; i < (int)filtered.size(); ++i) {
		const int y = top + 4 + i * ITEM_HEIGHT - (int)scroll;
		if (y + ITEM_HEIGHT < top || y > bottom) continue;
		const LevelSummary& level = levels[filtered[i]];

		// selection outline: white when the list has focus, grey otherwise
		if (i == selected) {
			const int outline = tbSearch->focused ? GRAY : WHITE;
			fill(left - 2, y - 2, right + 2, y + ITEM_HEIGHT - 2, outline);
			fill(left - 1, y - 1, right + 1, y + ITEM_HEIGHT - 3, 0xff000000);
		}

		// icon
		const int ix = left + 1, iy = y + 1;
		minecraft->textures->loadAndBindTexture("gui/default_world.png");
		glColor4f2(1, 1, 1, 1);
		Tesselator& t = Tesselator::instance;
		t.begin();
		t.vertexUV((float)ix,        (float)iy,        blitOffset, 0.125f, 0.0f);
		t.vertexUV((float)ix,        (float)(iy + 32), blitOffset, 0.125f, 1.0f);
		t.vertexUV((float)(ix + 32), (float)(iy + 32), blitOffset, 0.875f, 1.0f);
		t.vertexUV((float)(ix + 32), (float)iy,        blitOffset, 0.875f, 0.0f);
		t.draw();

		// hovering the icon: a play arrow over a dimmed icon, like Java
		if (i == hoverRow && xm >= ix && xm < ix + 32) {
			fill(ix, iy, ix + 32, iy + 32, 0xa0909090);
			for (int r = 0; r < 14; ++r) {
				int half = r < 7 ? r : 13 - r;
				fill(ix + 11, iy + 9 + r, ix + 12 + half, iy + 10 + r, WHITE);
			}
		}

		// text
		const int tx = ix + 35;
		const int textW = right - tx - 3;
		std::string name = level.name.empty() ? std::string("World") : level.name;
		font->draw(fitText(font, name, textW), (float)tx, (float)(y + 1), WHITE);
		font->draw(fitText(font, level.id + " (" + formatLastPlayed(level.lastPlayed) + ")", textW),
			(float)tx, (float)(y + 12), GRAY);
		std::string mode = level.gameType == GameType::Creative ? "Creative Mode" : "Survival Mode";
		font->draw(fitText(font, mode, textW), (float)tx, (float)(y + 23), GRAY);
	}
	glDisable2(GL_SCISSOR_TEST);

	if (filtered.empty()) {
		const char* msg = levels.empty() ? "No worlds yet: create one!" : "No worlds match your search";
		drawCenteredString(font, msg, width / 2, (top + bottom) / 2 - 4, GRAY);
	}

	// scrollbar
	if (maxScroll() > 0) {
		const int viewH = bottom - top;
		const int contentH = (int)filtered.size() * ITEM_HEIGHT + 4;
		const int thumbH = std::max(32, viewH * viewH / std::max(contentH, 1));
		const int thumbY = top + (int)((viewH - thumbH) * scroll / maxScroll());
		const int sx = scrollbarX();
		fill(sx, top, sx + 6, bottom, 0xff000000);
		fill(sx, thumbY, sx + 6, thumbY + thumbH, 0xff808080);
		fill(sx, thumbY, sx + 5, thumbY + thumbH - 1, 0xffc0c0c0);
	}

	// title and search box
	drawCenteredString(font, "Select World", width / 2, compact() ? 5 : 8, WHITE);
	tbSearch->render(minecraft, xm, ym);
	if (tbSearch->text.empty()) {
		// (after the cursor when it's there)
		int hx = tbSearch->x + 2 + (tbSearch->focused ? font->width("_") + 1 : 0);
		font->draw("Search...", (float)hx, (float)(tbSearch->y + (tbSearch->h - 8) / 2), HINT);
	}

	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void WorldSelectScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT) {
		// search box
		if (x >= tbSearch->x && x < tbSearch->x + tbSearch->w && y >= tbSearch->y && y < tbSearch->y + tbSearch->h)
			tbSearch->setFocus(minecraft);
		else if (y >= listTop() && y < listBottom())
			tbSearch->loseFocus(minecraft);

		// scrollbar
		const int sx = scrollbarX();
		if (maxScroll() > 0 && x >= sx && x < sx + 6 && y >= listTop() && y < listBottom()) {
			draggingScrollbar = true;
			dragStartY = y;
			dragStartScroll = scroll;
			return;
		}

		// a world: click to select, double-click (or click its icon) to play
		int row = rowAt(x, y);
		if (row >= 0) {
			const int now = getTimeMs();
			const bool onIcon = x < rowLeft() + 33;
			const bool doubleClick = row == lastClickRow && now - lastClickTime < 250;
			select(row);
			lastClickRow = row;
			lastClickTime = now;
			if (doubleClick || onIcon) playSelected();
			return;
		}
	}
	Screen::mouseClicked(x, y, buttonNum);
}

void WorldSelectScreen::mouseReleased(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT) draggingScrollbar = false;
	Screen::mouseReleased(x, y, buttonNum);
}

void WorldSelectScreen::buttonClicked(Button* button)
{
	const LevelSummary* level = selectedLevel();
	if (button == bPlay) {
		playSelected();
	} else if (button == bCreate) {
		tbSearch->loseFocus(minecraft);
		minecraft->setScreen(new SimpleChooseLevelScreen("world"));
	} else if (button == bEdit && level) {
		tbSearch->loseFocus(minecraft);
		minecraft->setScreen(new EditWorldScreen(*level));
	} else if (button == bDelete && level) {
		tbSearch->loseFocus(minecraft);
		minecraft->setScreen(new Touch::TouchDeleteWorldScreen(*level));
	} else if (button == bRecreate && level) {
		// a new world with the same seed, game mode and world type
		tbSearch->loseFocus(minecraft);
		SimpleChooseLevelScreen* s = new SimpleChooseLevelScreen(level->name + " (Copy)");
		std::stringstream seed;
		seed << level->seed;
		s->prefill(seed.str(), level->gameType, level->worldType);
		minecraft->setScreen(s);
	} else if (button == bCancel) {
		handleBackEvent(false);
	}
}

void WorldSelectScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE) {
		handleBackEvent(false);
		return;
	}
	if (key == Keyboard::KEY_UP) {
		select(selected <= 0 ? 0 : selected - 1);
		return;
	}
	if (key == Keyboard::KEY_DOWN) {
		select(selected < 0 ? 0 : std::min(selected + 1, (int)filtered.size() - 1));
		return;
	}
	if (key == Keyboard::KEY_RETURN) {
		playSelected();
		return;
	}
	if (tbSearch->focused) {
		std::string before = tbSearch->text;
		if (tbSearch->handleEditKey(key)) {
			if (tbSearch->text != before) applyFilter();
			return;
		}
	}
}

void WorldSelectScreen::keyboardNewChar(char c)
{
	if (c < 32 || c >= 127) return;
	if (!tbSearch->focused) tbSearch->setFocus(minecraft);   // start typing to search
	tbSearch->insertChar(c, 64);
	applyFilter();
}

bool WorldSelectScreen::handleBackEvent(bool isDown)
{
	if (!isDown) {
		tbSearch->loseFocus(minecraft);
		minecraft->cancelLocateMultiplayer();
		minecraft->screenChooser.setScreen(SCREEN_STARTMENU);
	}
	return true;
}

//
// Edit World (rename)
//
EditWorldScreen::EditWorldScreen(const LevelSummary& level)
:	level(level), tbName(0), bSave(0), bCancel(0)
{
}

EditWorldScreen::~EditWorldScreen()
{
	delete tbName;
	delete bSave;
	delete bCancel;
}

void EditWorldScreen::init()
{
	tbName = new TextBox(1, level.name);
	tbName->h = 20;
	tbName->setFocus(minecraft);
	bSave = new Button(2, "Save");
	bCancel = new Button(3, "Cancel");
	buttons.push_back(bSave);
	buttons.push_back(bCancel);
}

void EditWorldScreen::setupPositions()
{
	const int top = std::max(30, height / 4);
	tbName->x = width / 2 - 100; tbName->y = top + 20; tbName->w = 200;
	bSave->x = width / 2 - 100;  bSave->y = top + 56;  bSave->width = 98;  bSave->height = 20;
	bCancel->x = width / 2 + 2;  bCancel->y = top + 56; bCancel->width = 98; bCancel->height = 20;
}

void EditWorldScreen::render(int xm, int ym, float a)
{
	renderBackground();
	glEnable2(GL_BLEND);
	drawCenteredString(minecraft->font, "Edit World", width / 2, 15, WHITE);
	drawString(minecraft->font, "World Name", tbName->x, tbName->y - 11, 0xffa0a0a0);
	tbName->render(minecraft, xm, ym);
	bSave->active = !Util::stringTrim(tbName->text).empty();
	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void EditWorldScreen::save()
{
	std::string name = Util::stringTrim(tbName->text);
	if (name.empty()) return;
	tbName->loseFocus(minecraft);
	if (name != level.name)
		minecraft->getLevelSource()->renameLevel(level.id, name);
	minecraft->screenChooser.setScreen(SCREEN_SELECTWORLD);
}

void EditWorldScreen::back()
{
	tbName->loseFocus(minecraft);
	minecraft->screenChooser.setScreen(SCREEN_SELECTWORLD);
}

void EditWorldScreen::buttonClicked(Button* button)
{
	if (button == bSave) save();
	else if (button == bCancel) back();
}

void EditWorldScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT
			&& x >= tbName->x && x < tbName->x + tbName->w && y >= tbName->y && y < tbName->y + tbName->h)
		tbName->setFocus(minecraft);
	Screen::mouseClicked(x, y, buttonNum);
}

void EditWorldScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE) { back(); return; }
	if (key == Keyboard::KEY_RETURN) { save(); return; }
	if (tbName->focused && tbName->handleEditKey(key)) return;
}

void EditWorldScreen::keyboardNewChar(char c)
{
	if (c < 32 || c >= 127) return;
	if (tbName->focused) tbName->insertChar(c, 64);
}

bool EditWorldScreen::handleBackEvent(bool isDown)
{
	if (!isDown) back();
	return true;
}
