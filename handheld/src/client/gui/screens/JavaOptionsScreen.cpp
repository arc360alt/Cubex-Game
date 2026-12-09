#include "JavaOptionsScreen.h"
#include "OptionsScreen.h"
#include "ScreenChooser.h"
#include "../../renderer/Textures.h"
#include "../../sound/SoundEngine.h"
#include "../../../locale/I18n.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../platform/input/Mouse.h"
#include "../../../util/Mth.h"
#include <algorithm>
#include <sstream>

Screen* createOptionsScreen()
{
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	return new JavaOptionsScreen();
#else
	return new OptionsScreen();
#endif
}

// Leaving the options: back to the pause menu in a game, else the title screen.
static void leaveOptions(Minecraft* minecraft)
{
	minecraft->reloadOptions();
	if (minecraft->level && minecraft->isLevelGenerated())
		minecraft->screenChooser.setScreen(SCREEN_PAUSE);
	else
		minecraft->screenChooser.setScreen(SCREEN_STARTMENU);
}

static void playClick(Minecraft* minecraft)
{
	minecraft->soundEngine->playUI("random.click", 1, 1);
}

//
// OptionWidget
//
OptionWidget::OptionWidget(int id, Minecraft* minecraft, const Options::Option* option)
:	Button(id, ""),
	option(option),
	mc(minecraft),
	kind(TOGGLE),
	pos(0),
	stepValue(0)
{
	width = 150;
	height = 20;
	if (option->isBoolean()) {
		kind = TOGGLE;
	} else if (option->isProgress()) {
		kind = SLIDER_PROGRESS;
	} else if (option == &Options::Option::RENDER_DISTANCE) {
		kind = SLIDER_STEPS;
		steps.push_back(3); steps.push_back(2); steps.push_back(1); steps.push_back(0);   // tiny .. far
	} else if (option == &Options::Option::MAX_FPS) {
		kind = SLIDER_STEPS;
		for (int fps = 10; fps <= 240; fps += 10) steps.push_back(fps);
		steps.push_back(999999);   // unlimited
	} else if (option == &Options::Option::DIFFICULTY) {
		kind = CYCLE;
		for (int i = 0; i <= 3; ++i) steps.push_back(i);
	} else if (option == &Options::Option::GUI_SCALE) {
		kind = SLIDER_STEPS;
		Options::guiScaleSteps(minecraft->width, minecraft->height, steps);
	} else if (option == &Options::Option::GRAPHICS) {
		kind = CYCLE;
		steps.push_back(0); steps.push_back(1);
	} else {
		kind = CYCLE;
		steps.push_back(0); steps.push_back(1);
	}
	refresh();
}

int OptionWidget::nearestStep(int value) const
{
	int best = 0;
	for (size_t i = 1; i < steps.size(); ++i)
		if (std::abs(steps[i] - value) < std::abs(steps[best] - value)) best = (int)i;
	return best;
}

void OptionWidget::refresh()
{
	Options& o = mc->options;
	if (kind == SLIDER_PROGRESS) {
		float lo = o.getProgrssMin(option), hi = o.getProgrssMax(option);
		pos = hi > lo ? (o.getProgressValue(option) - lo) / (hi - lo) : 0;
		pos = Mth::clamp(pos, 0.0f, 1.0f);
	} else if (kind == SLIDER_STEPS) {
		int i = nearestStep(o.getIntValue(option));
		stepValue = steps[i];
		pos = steps.size() > 1 ? (float)i / (float)(steps.size() - 1) : 0;
	}
	msg = I18n::get(option->getCaptionId()) + ": " + valueText();
}

std::string OptionWidget::valueText() const
{
	Options& o = mc->options;
	std::stringstream ss;
	if (kind == TOGGLE) {
		return I18n::get(o.getBooleanValue(option) ? "options.on" : "options.off");
	}
	if (kind == SLIDER_PROGRESS) {
		float lo = o.getProgrssMin(option), hi = o.getProgrssMax(option);
		float value = lo + pos * (hi - lo);
		if (option == &Options::Option::FOV) {
			int deg = (int)(value + 0.5f);
			if (deg == 70) return I18n::get("options.fov.min");
			if (deg >= 110) return I18n::get("options.fov.max");
			ss << deg;
			return ss.str();
		}
		if (option == &Options::Option::SENSITIVITY) {
			if (pos <= 0) return I18n::get("options.sensitivity.min");
			if (pos >= 1) return I18n::get("options.sensitivity.max");
			ss << (int)(pos * 200 + 0.5f) << "%";
			return ss.str();
		}
		if (pos <= 0) return I18n::get("options.off");
		ss << (int)(pos * 100 + 0.5f) << "%";
		return ss.str();
	}
	int value = kind == SLIDER_STEPS ? stepValue : o.getIntValue(option);
	if (option == &Options::Option::RENDER_DISTANCE)
		return I18n::get(Options::RENDER_DISTANCE_NAMES[Mth::clamp(value, 0, 7)]);
	if (option == &Options::Option::DIFFICULTY)
		return I18n::get(Options::DIFFICULTY_NAMES[Mth::clamp(value, 0, 3)]);
	if (option == &Options::Option::GUI_SCALE)
		return Options::guiScaleText(value);
	if (option == &Options::Option::GRAPHICS)
		return I18n::get(value ? "options.graphics.fancy" : "options.graphics.fast");
	if (option == &Options::Option::MAX_FPS) {
		if (value >= 999999) return I18n::get("options.maxFps.unlimited");
		ss << value;
		return ss.str();
	}
	ss << value;
	return ss.str();
}

void OptionWidget::activate()
{
	Options& o = mc->options;
	if (kind == TOGGLE) {
		o.toggle(option, 1);
	} else if (kind == CYCLE) {
		int i = nearestStep(o.getIntValue(option));
		o.set(option, steps[(i + 1) % steps.size()]);
	}
	refresh();
}

void OptionWidget::dragTo(int mx, bool commit)
{
	float p = (float)(mx - (x + 4)) / (float)(width - 8);
	p = Mth::clamp(p, 0.0f, 1.0f);
	Options& o = mc->options;
	if (kind == SLIDER_PROGRESS) {
		pos = p;
		float lo = o.getProgrssMin(option), hi = o.getProgrssMax(option);
		float value = lo + pos * (hi - lo);
		if (option == &Options::Option::FOV) value = (float)(int)(value + 0.5f);   // whole degrees
		if (Mth::abs(o.getProgressValue(option) - value) > 0.0001f)
			o.set(option, value);
		refresh();
	} else if (kind == SLIDER_STEPS) {
		int i = (int)(p * (steps.size() - 1) + 0.5f);
		stepValue = steps[i];
		pos = (float)i / (float)(steps.size() - 1);
		// (render distance rebuilds the world, and GUI scale resizes the slider
		//  under the mouse: those only on letting go)
		if (commit || (option != &Options::Option::RENDER_DISTANCE && option != &Options::Option::GUI_SCALE))
			if (o.getIntValue(option) != stepValue) o.set(option, stepValue);
		msg = I18n::get(option->getCaptionId()) + ": " + valueText();
	}
}

void OptionWidget::render(Minecraft* minecraft, int xm, int ym)
{
	if (!visible) return;
	if (!isSlider()) {
		Button::render(minecraft, xm, ym);
		return;
	}
	// Java's slider: the dark button as the track, a narrow button as the handle
	minecraft->textures->loadAndBindTexture("gui/gui.png");
	glColor4f2(1, 1, 1, 1);
	blit(x, y, 0, 46, width / 2, height, 0, 20);
	blit(x + width / 2, y, 200 - width / 2, 46, width / 2, height, 0, 20);
	const bool hover = isInside(xm, ym);
	const int hv = 46 + (hover ? 2 : 1) * 20;
	const int hx = x + (int)(pos * (width - 8));
	blit(hx, y, 0, hv, 4, height, 0, 20);
	blit(hx + 4, y, 196, hv, 4, height, 0, 20);
	drawCenteredString(minecraft->font, msg, x + width / 2, y + (height - 8) / 2, hover ? 0xffffa0 : 0xe0e0e0);
}

//
// JavaOptionsBase
//
JavaOptionsBase::JavaOptionsBase()
:	dragging(0), clipTop(-100000), clipBottom(100000)
{
}

JavaOptionsBase::~JavaOptionsBase()
{
	for (size_t i = 0; i < widgets.size(); ++i) delete widgets[i];
}

OptionWidget* JavaOptionsBase::addWidget(const Options::Option* option)
{
	OptionWidget* w = new OptionWidget(100 + (int)widgets.size(), minecraft, option);
	widgets.push_back(w);
	return w;
}

OptionWidget* JavaOptionsBase::widgetAt(int x, int y)
{
	if (y < clipTop || y >= clipBottom) return NULL;
	for (size_t i = 0; i < widgets.size(); ++i) {
		OptionWidget* w = widgets[i];
		if (w->visible && w->active && w->isInside(x, y)) return w;
	}
	return NULL;
}

void JavaOptionsBase::renderWidgets(int xm, int ym)
{
	if (dragging) {
		if (Mouse::isButtonDown(MouseAction::ACTION_LEFT)) {
			dragging->dragTo(xm, false);
		} else {
			dragging->dragTo(xm, true);
			dragging = NULL;
		}
	}
	const bool inArea = ym >= clipTop && ym < clipBottom;
	for (size_t i = 0; i < widgets.size(); ++i)
		widgets[i]->render(minecraft, inArea ? xm : -1000, inArea ? ym : -1000);
}

void JavaOptionsBase::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT) {
		if (OptionWidget* w = widgetAt(x, y)) {
			playClick(minecraft);
			if (w->isSlider()) {
				dragging = w;
				w->dragTo(x, false);
			} else {
				w->activate();
			}
			return;
		}
	}
	Screen::mouseClicked(x, y, buttonNum);
}

void JavaOptionsBase::mouseReleased(int x, int y, int buttonNum)
{
	if (dragging && buttonNum == MouseAction::ACTION_LEFT) {
		dragging->dragTo(x, true);
		dragging = NULL;
	}
	Screen::mouseReleased(x, y, buttonNum);
}

//
// The main Options screen
//
JavaOptionsScreen::JavaOptionsScreen()
:	wFov(0), bAccount(0), bSound(0), bVideo(0), bControls(0), bGame(0), bDone(0)
{
}

JavaOptionsScreen::~JavaOptionsScreen()
{
	delete bAccount;
	delete bSound;
	delete bVideo;
	delete bControls;
	delete bGame;
	delete bDone;
}

void JavaOptionsScreen::init()
{
	wFov = addWidget(&Options::Option::FOV);
	bAccount  = new Button(1, "Account & Skin...");
	bSound    = new Button(2, "Music & Sounds...");
	bVideo    = new Button(3, "Video Settings...");
	bControls = new Button(4, "Controls...");
	bGame     = new Button(5, "Game Settings...");
	bDone     = new Button(6, "Done");
	buttons.push_back(bAccount);
	buttons.push_back(bSound);
	buttons.push_back(bVideo);
	buttons.push_back(bControls);
	buttons.push_back(bGame);
	buttons.push_back(bDone);
}

void JavaOptionsScreen::setupPositions()
{
	// Java's layout: two columns of 150, 10 apart
	const int colW = Mth::Min(150, (width - 30) / 2);
	const int left = width / 2 - colW - 5, right = width / 2 + 5;
	const bool small = height < 220;
	const int step = small ? 22 : 24;
	int y = small ? 22 : height / 6 - 12 + 20;

	wFov->x = left; wFov->y = y; wFov->width = colW;
	bAccount->x = right; bAccount->y = y; bAccount->width = colW; bAccount->height = 20;
	y += step + (small ? 6 : 24);

	Button* grid[] = { bSound, bVideo, bControls, bGame };
	for (int i = 0; i < 4; ++i) {
		grid[i]->x = (i % 2 == 0) ? left : right;
		grid[i]->y = y + (i / 2) * step;
		grid[i]->width = colW;
		grid[i]->height = 20;
	}

	bDone->width = Mth::Min(200, width - 20);
	bDone->height = 20;
	bDone->x = width / 2 - bDone->width / 2;
	bDone->y = height - 27;
}

void JavaOptionsScreen::render(int xm, int ym, float a)
{
	renderBackground();
	glEnable2(GL_BLEND);
	drawCenteredString(minecraft->font, "Options", width / 2, height < 220 ? 7 : 15, WHITE);
	renderWidgets(xm, ym);
	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void JavaOptionsScreen::buttonClicked(Button* button)
{
	std::vector<const Options::Option*> list;
	if (button == bAccount) {
		minecraft->setScreen(new JavaAccountScreen());
	} else if (button == bSound) {
		list.push_back(&Options::Option::MUSIC);
		list.push_back(&Options::Option::SOUND);
		minecraft->setScreen(new JavaOptionListScreen("Music & Sound Options", list));
	} else if (button == bVideo) {
		list.push_back(&Options::Option::GRAPHICS);
		list.push_back(&Options::Option::RENDER_DISTANCE);
		list.push_back(&Options::Option::AMBIENT_OCCLUSION);
		list.push_back(&Options::Option::MAX_FPS);
		list.push_back(&Options::Option::VSYNC);
		list.push_back(&Options::Option::VIEW_BOBBING);
		list.push_back(&Options::Option::GUI_SCALE);
		list.push_back(&Options::Option::FOV);
		minecraft->setScreen(new JavaOptionListScreen("Video Settings", list));
	} else if (button == bControls) {
		minecraft->setScreen(new JavaControlsScreen());

	} else if (button == bGame) {
		list.push_back(&Options::Option::DIFFICULTY);
		list.push_back(&Options::Option::THIRD_PERSON);
		list.push_back(&Options::Option::HIDE_GUI);
		list.push_back(&Options::Option::SERVER_VISIBLE);
		minecraft->setScreen(new JavaOptionListScreen("Game Settings", list));
	} else if (button == bDone) {
		done();
	}
}

void JavaOptionsScreen::done()
{
	leaveOptions(minecraft);
}

void JavaOptionsScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE) done();
}

bool JavaOptionsScreen::handleBackEvent(bool isDown)
{
	if (!isDown) done();
	return true;
}

//
// A list of options
//
static const int ROW_H = 25;

JavaOptionListScreen::JavaOptionListScreen(const std::string& title, const std::vector<const Options::Option*>& options, bool backToControls)
:	title(title), optionList(options), bDone(0), scroll(0), backToControls(backToControls)
{
}

JavaOptionListScreen::~JavaOptionListScreen()
{
	delete bDone;
}

void JavaOptionListScreen::init()
{
	for (size_t i = 0; i < optionList.size(); ++i)
		addWidget(optionList[i]);
	bDone = new Button(1, "Done");
	buttons.push_back(bDone);
}

int JavaOptionListScreen::contentHeight() const
{
	return (int)((widgets.size() + 1) / 2) * ROW_H + 8;
}

void JavaOptionListScreen::clampScroll()
{
	int maxScroll = contentHeight() - (clipBottom - clipTop);
	if (scroll > maxScroll) scroll = (float)maxScroll;
	if (scroll < 0) scroll = 0;
}

void JavaOptionListScreen::setupPositions()
{
	clipTop = height < 220 ? 22 : 32;
	clipBottom = height - 32;
	bDone->width = Mth::Min(200, width - 20);
	bDone->height = 20;
	bDone->x = width / 2 - bDone->width / 2;
	bDone->y = height - 26;
	for (size_t i = 0; i < widgets.size(); ++i)
		widgets[i]->width = Mth::Min(150, (width - 30) / 2);
	clampScroll();
}

void JavaOptionListScreen::render(int xm, int ym, float a)
{
	renderBackground();
	glEnable2(GL_BLEND);

	if (ym >= clipTop && ym < clipBottom) {
		float s = Mouse::consumeScrollY();
		if (s != 0) { scroll -= s * Mouse::SCROLL_PIXELS_PER_UNIT; clampScroll(); }
	}

	// lay the widgets out in two columns, scrolled
	const int colW = widgets.empty() ? 150 : widgets[0]->width;
	for (size_t i = 0; i < widgets.size(); ++i) {
		OptionWidget* w = widgets[i];
		w->x = (i % 2 == 0) ? width / 2 - colW - 5 : width / 2 + 5;
		w->y = clipTop + 4 + (int)(i / 2) * ROW_H - (int)scroll;
		w->visible = w->y + w->height > clipTop && w->y < clipBottom;
	}

	renderListArea(clipTop, clipBottom);
	beginClip(clipTop, clipBottom);
	renderWidgets(xm, ym);
	endClip();
	renderScrollbar(width / 2 + colW + 10, clipTop, clipBottom, contentHeight(), scroll);

	drawCenteredString(minecraft->font, title, width / 2, height < 220 ? 7 : 12, WHITE);
	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void JavaOptionListScreen::done()
{
	if (backToControls) { minecraft->setScreen(new JavaControlsScreen()); return; }
	minecraft->setScreen(new JavaOptionsScreen());
}

void JavaOptionListScreen::buttonClicked(Button* button)
{
	if (button == bDone) done();
}

void JavaOptionListScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE) done();
}

bool JavaOptionListScreen::handleBackEvent(bool isDown)
{
	if (!isDown) done();
	return true;
}

//
// Account & Skin
//
#include "../components/TextBox.h"
#include "../../BackendClient.h"
#include "../../User.h"
#include "../../player/LocalPlayer.h"
#include "../../renderer/Tesselator.h"
#include "../../renderer/TextureData.h"
#include "../../../AppPlatform.h"
#include <cstdio>
#include <cstring>
#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#endif

// One UV region of a texture, drawn as a quad
static void drawTextureRegion(Textures* textures, TextureId texId, float dx, float dy, float dw, float dh,
                              float u0, float v0, float u1, float v1)
{
	textures->bind(texId);
	glEnable2(GL_TEXTURE_2D);
	glEnable2(GL_BLEND);
	glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f2(1, 1, 1, 1);
	Tesselator& t = Tesselator::instance;
	t.begin();
	t.color(1.0f, 1.0f, 1.0f, 1.0f);
	t.vertexUV(dx,      dy + dh, 0, u0, v1);
	t.vertexUV(dx + dw, dy + dh, 0, u1, v1);
	t.vertexUV(dx + dw, dy,      0, u1, v0);
	t.vertexUV(dx,      dy,      0, u0, v0);
	t.draw();
}

JavaAccountScreen::JavaAccountScreen()
:	tbUser(0), tbPass(0), tbNewName(0),
	bLogin(0), bRegister(0), bChangeName(0), bUploadSkin(0), bLogout(0), bDone(0),
	capesFetched(false), capeTop(0)
{
}

JavaAccountScreen::~JavaAccountScreen()
{
	delete tbUser; delete tbPass; delete tbNewName;
	delete bLogin; delete bRegister; delete bChangeName; delete bUploadSkin; delete bLogout; delete bDone;
}

bool JavaAccountScreen::loggedIn() const
{
	return !minecraft->options.accountToken.empty();
}

void JavaAccountScreen::init()
{
	tbUser = new TextBox(1, "");
	tbUser->text = minecraft->options.username;
	tbPass = new TextBox(2, "");
	tbPass->password = true;
	tbNewName = new TextBox(3, "");
	tbUser->h = tbPass->h = tbNewName->h = 20;

	bLogin      = new Button(1, "Log In");
	bRegister   = new Button(2, "Register");
	bChangeName = new Button(3, "Change");
	bUploadSkin = new Button(4, "Upload Skin...");
	bLogout     = new Button(5, "Log Out");
	bDone       = new Button(6, "Done");
	buttons.push_back(bLogin);
	buttons.push_back(bRegister);
	buttons.push_back(bChangeName);
	buttons.push_back(bUploadSkin);
	buttons.push_back(bLogout);
	buttons.push_back(bDone);
	refresh();
}

void JavaAccountScreen::refresh()
{
	const bool in = loggedIn();
	bLogin->visible = bRegister->visible = !in;
	bChangeName->visible = bUploadSkin->visible = bLogout->visible = in;
	tbUser->loseFocus(minecraft);
	tbPass->loseFocus(minecraft);
	tbNewName->loseFocus(minecraft);
	focus(in ? tbNewName : (tbUser->text.empty() ? tbUser : tbPass));

	if (!in) {
		capesFetched = false;   // (fetched again at the next login)
		capes.clear();
		capePaths.clear();
		return;
	}
	if (minecraft->options.accountUuid.empty()) {
		// (accounts from before uuids: asking the server backfills it)
		std::string uuid;
		std::string name = BackendClient::verifyToken(minecraft->options.backendUrl, minecraft->options.accountToken, uuid);
		if (!name.empty() && !uuid.empty()) {
			minecraft->options.accountUuid = uuid;
			minecraft->options.save();
		}
	}
	if (!capesFetched) {
		capesFetched = true;
		capes = BackendClient::listCapes(minecraft->options.backendUrl);
		capePaths.clear();
		for (size_t i = 0; i < capes.size(); ++i)
			capePaths.push_back(BackendClient::resolveCapeTexturePath(minecraft->options.backendUrl, capes[i]));
		// the account's actual cape (it may have been picked elsewhere)
		std::string serverCape = BackendClient::getPlayerCape(minecraft->options.backendUrl, minecraft->options.accountUsername);
		if (serverCape != minecraft->options.capeName) {
			minecraft->options.capeName = serverCape;
			minecraft->options.save();
			if (minecraft->player)
				minecraft->player->setCapeTexture(BackendClient::resolveCapeTexturePath(minecraft->options.backendUrl, serverCape));
		}
	}
}

void JavaAccountScreen::setupPositions()
{
	const int w = Mth::Min(200, width - 20);
	const int x = width / 2 - w / 2;
	const int half = (w - 4) / 2;
	const bool small = height < 220;
	int y = small ? 22 : 40;

	if (!loggedIn()) {
		tbUser->x = x; tbUser->y = y + 11; tbUser->w = w;
		tbPass->x = x; tbPass->y = y + (small ? 44 : 48); tbPass->w = w;
		y += small ? 70 : 76;
		bLogin->x = x;               bLogin->y = y;    bLogin->width = half;    bLogin->height = 20;
		bRegister->x = x + w - half; bRegister->y = y; bRegister->width = half; bRegister->height = 20;
	} else {
		// the controls, with your skin's face beside them
		const int face = 44;
		const int cw = Mth::Min(200, width - 28 - face);
		const int cx = width / 2 - (cw + 8 + face) / 2;
		const int ch = (cw - 4) / 2;
		y += small ? 20 : 26;   // "Logged in as" and the uuid
		if (!small) y += 10;    // ("New Username" above the box)
		const int bw = 60;
		tbNewName->x = cx; tbNewName->y = y; tbNewName->w = cw - bw - 4;
		bChangeName->x = cx + cw - bw; bChangeName->y = y; bChangeName->width = bw; bChangeName->height = 20;
		y += 24;
		bUploadSkin->x = cx;           bUploadSkin->y = y; bUploadSkin->width = ch; bUploadSkin->height = 20;
		bLogout->x = cx + cw - ch;     bLogout->y = y;     bLogout->width = ch;     bLogout->height = 20;
		capeTop = y + (small ? 25 : 30);
	}

	bDone->width = Mth::Min(200, width - 20);
	bDone->height = 20;
	bDone->x = width / 2 - bDone->width / 2;
	bDone->y = height - 27;
}

// The cape boxes: a centred row (wrapping) under "Cape"; -1 is "none"
void JavaAccountScreen::capeRect(int index, int& x, int& y, int& w, int& h) const
{
	const bool small = height < 220;
	w = small ? 13 : 16; h = small ? 20 : 24;
	const int gap = 4, n = (int)capes.size() + 1;
	const int maxW = Mth::Min(200, width - 20);
	int perRow = Mth::Max(1, (maxW + gap) / (w + gap));
	const int slot = index + 1;
	const int row = slot / perRow, col = slot % perRow;
	const int inRow = Mth::Min(perRow, n - row * perRow);
	const int rowW = inRow * (w + gap) - gap;
	x = width / 2 - rowW / 2 + col * (w + gap);
	y = capeTop + 10 + row * (h + gap);
}

void JavaAccountScreen::render(int xm, int ym, float a)
{
	renderBackground();
	glEnable2(GL_BLEND);
	Font* font = minecraft->font;
	const bool small = height < 220;
	drawCenteredString(font, "Account & Skin", width / 2, small ? 7 : 15, WHITE);

	int statusY, uuidY = -1;
	if (!loggedIn()) {
		drawString(font, "Username", tbUser->x, tbUser->y - 10, GRAY);
		drawString(font, "Password", tbPass->x, tbPass->y - 10, GRAY);
		tbUser->render(minecraft, xm, ym);
		tbPass->render(minecraft, xm, ym);
		statusY = bLogin->y + 28;
	} else {
		const int top = tbNewName->y - (small ? 20 : 36);
		drawCenteredString(font, "Logged in as " + minecraft->options.accountUsername, width / 2, top, 0xff80ff80);
		const std::string uuid = minecraft->options.accountUuid.empty() ? std::string("(fetching...)") : minecraft->options.accountUuid;
		uuidY = top + 10;
		// (lights up under the mouse: a click copies it)
		int ux0, uy0, ux1, uy1;
		const bool overUuid = uuidRect(ux0, uy0, ux1, uy1) && xm >= ux0 && xm < ux1 && ym >= uy0 && ym < uy1;
		drawCenteredString(font, fitText(font, "UUID: " + uuid, width - 20), width / 2, uuidY, overUuid ? (int)0xffffff80 : DARK_GRAY);
		if (!small) drawString(font, "New Username", tbNewName->x, tbNewName->y - 10, GRAY);
		tbNewName->render(minecraft, xm, ym);

		// your skin's face, beside the buttons
		const int px = bChangeName->x + bChangeName->width + 8, py = tbNewName->y, size = 44;
		{
			fill(px - 1, py - 1, px + size + 1, py + size + 1, 0xff000000);
			const std::string& skin = minecraft->options.skinPath;
			TextureId id = minecraft->textures->loadTexture(skin.empty() ? "mob/char.png" : skin, skin.empty());
			if (Textures::isTextureIdValid(id)) {
				float tw = 64, th = 32;
				if (const TextureData* td = minecraft->textures->getTemporaryTextureData(id)) { tw = (float)td->w; th = (float)td->h; }
				drawTextureRegion(minecraft->textures, id, (float)px, (float)py, (float)size, (float)size, 8 / tw, 8 / th, 16 / tw, 16 / th);
				drawTextureRegion(minecraft->textures, id, (float)px, (float)py, (float)size, (float)size, 40 / tw, 8 / th, 48 / tw, 16 / th);
			}
		}

		// capes
		drawCenteredString(font, "Cape", width / 2, capeTop, GRAY);
		int x, y, w, h;
		for (int i = -1; i < (int)capes.size(); ++i) {
			capeRect(i, x, y, w, h);
			const bool selected = i < 0 ? minecraft->options.capeName.empty() : minecraft->options.capeName == capes[i];
			const bool hover = xm >= x && xm < x + w && ym >= y && ym < y + h;
			fill(x - 1, y - 1, x + w + 1, y + h + 1, selected ? (int)0xffffffff : hover ? (int)0xffa0a0a0 : (int)0xff555555);
			fill(x, y, x + w, y + h, 0xff000000);
			if (i < 0) {
				drawCenteredString(font, "x", x + w / 2, y + h / 2 - 4, GRAY);
			} else if (i < (int)capePaths.size() && !capePaths[i].empty()) {
				TextureId id = minecraft->textures->loadTexture(capePaths[i], false);
				if (Textures::isTextureIdValid(id)) {
					float tw = 64, th = 32;
					if (const TextureData* td = minecraft->textures->getTemporaryTextureData(id)) { tw = (float)td->w; th = (float)td->h; }
					drawTextureRegion(minecraft->textures, id, (float)x, (float)y, (float)w, (float)h, 1 / tw, 1 / th, 11 / tw, 17 / th);
				}
			}
		}
		capeRect((int)capes.size() - 1, x, y, w, h);
		statusY = y + h + 6;
	}
	if (!status.empty()) {
		// under everything, or (no room) over the uuid line
		if (statusY < bDone->y - 9) drawCenteredString(font, status, width / 2, statusY, 0xffffaa55);
		else if (uuidY >= 0) {
			fill(0, uuidY - 1, width, uuidY + 9, 0xc0000000);
			drawCenteredString(font, status, width / 2, uuidY, 0xffffaa55);
		}
	}

	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

bool JavaAccountScreen::pickPng(std::string& path)
{
	FILE* f = popen("zenity --file-selection --file-filter='PNG files | *.png' 2>/dev/null", "r");
	if (!f) { status = "Could not open a file picker."; return false; }
	char buf[512] = {0};
	bool picked = false;
	if (fgets(buf, sizeof(buf), f)) {
		int len = (int)strlen(buf);
		if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = 0;
		picked = buf[0] != 0;
	}
	pclose(f);
	if (picked) path = buf;
	return picked;
}

void JavaAccountScreen::buttonClicked(Button* button)
{
	Options& o = minecraft->options;
	if (button == bLogin || button == bRegister) {
		const std::string user = tbUser->text, pass = tbPass->text;
		if (user.empty() || pass.empty()) { status = "Enter a username and password."; return; }
		std::string uuid;
		const std::string token = button == bLogin
			? BackendClient::login(o.backendUrl, user, pass, uuid)
			: BackendClient::registerUser(o.backendUrl, user, pass, uuid);
		if (token.empty()) {
			status = button == bLogin ? "Login failed." : "Couldn't register (is the name taken?)";
			return;
		}
		o.accountToken = token;
		o.accountUsername = user;
		o.accountUuid = uuid;
		o.username = user;
		o.save();
		if (minecraft->user) minecraft->user->name = user;
		tbPass->text = "";
		status = button == bLogin ? "Logged in!" : "Registered!";
		refresh();
		setupPositions();
	} else if (button == bLogout) {
		o.accountToken = "";
		o.accountUsername = "";
		o.accountUuid = "";
		o.save();
		status = "Logged out.";
		refresh();
		setupPositions();
	} else if (button == bChangeName) {
		const std::string name = tbNewName->text;
		if (name.empty()) { status = "Enter a new username."; return; }
		const std::string result = BackendClient::changeUsername(o.backendUrl, o.accountToken, name);
		if (result.empty()) { status = "Couldn't change it (is the name taken?)"; return; }
		o.accountUsername = result;
		o.username = result;
		o.save();
		if (minecraft->user) minecraft->user->name = result;
		tbNewName->text = "";
		status = "Username changed to " + result;
	} else if (button == bUploadSkin) {
		std::string path;
		if (!pickPng(path)) return;
		if (!BackendClient::uploadSkin(o.backendUrl, o.accountToken, path)) { status = "Upload failed."; return; }
		o.skinPath = path;
		o.save();
		if (minecraft->player) {
			TextureData td = minecraft->platform()->loadTexture(path, false);
			if (td.data) {
				minecraft->textures->assignTexture(path, td);
				delete[] td.data;
			}
			minecraft->player->setSkinTexture(path);
		}
		status = "Skin uploaded!";
	} else if (button == bDone) {
		done();
	}
}

void JavaAccountScreen::setCape(const std::string& name)
{
	std::string result;
	if (!BackendClient::setCape(minecraft->options.backendUrl, minecraft->options.accountToken, name, result)) {
		status = "Couldn't set the cape.";
		return;
	}
	minecraft->options.capeName = result;
	minecraft->options.save();
	if (minecraft->player)
		minecraft->player->setCapeTexture(BackendClient::resolveCapeTexturePath(minecraft->options.backendUrl, result));
	status = result.empty() ? "Cape removed." : "Cape set to " + result;
}

std::vector<TextBox*> JavaAccountScreen::visibleBoxes() const
{
	std::vector<TextBox*> out;
	if (loggedIn()) out.push_back(tbNewName);
	else { out.push_back(tbUser); out.push_back(tbPass); }
	return out;
}

void JavaAccountScreen::focus(TextBox* box)
{
	TextBox* all[] = { tbUser, tbPass, tbNewName };
	for (int i = 0; i < 3; ++i)
		if (all[i] != box && all[i]->focused) all[i]->loseFocus(minecraft);
	if (box && !box->focused) box->setFocus(minecraft);
}

bool JavaAccountScreen::uuidRect(int& x0, int& y0, int& x1, int& y1)
{
	if (!loggedIn() || minecraft->options.accountUuid.empty()) return false;
	const bool small = height < 220;
	const int top = tbNewName->y - (small ? 20 : 36);
	const int w = minecraft->font->width(fitText(minecraft->font, "UUID: " + minecraft->options.accountUuid, width - 20));
	x0 = width / 2 - w / 2 - 2; x1 = width / 2 + w / 2 + 2;
	y0 = top + 9; y1 = top + 19;
	return true;
}

void JavaAccountScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT) {
		// your UUID: copied, for server.properties' ops= and the like
		int ux0, uy0, ux1, uy1;
		if (uuidRect(ux0, uy0, ux1, uy1) && x >= ux0 && x < ux1 && y >= uy0 && y < uy1) {
			playClick(minecraft);
			status = minecraft->platform()->setClipboardText(minecraft->options.accountUuid)
				? "UUID copied to the clipboard" : "Couldn't copy the UUID";
			return;
		}
		std::vector<TextBox*> boxes = visibleBoxes();
		for (size_t i = 0; i < boxes.size(); ++i) {
			TextBox* b = boxes[i];
			if (x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h) focus(b);
		}
		if (loggedIn()) {
			for (int i = -1; i < (int)capes.size(); ++i) {
				int cx, cy, cw, ch;
				capeRect(i, cx, cy, cw, ch);
				if (x >= cx && x < cx + cw && y >= cy && y < cy + ch) {
					playClick(minecraft);
					setCape(i < 0 ? std::string() : capes[i]);
					return;
				}
			}
		}
	}
	Screen::mouseClicked(x, y, buttonNum);
}

void JavaAccountScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE) { done(); return; }
	std::vector<TextBox*> boxes = visibleBoxes();
	if (key == 9 && boxes.size() > 1) {   // Tab: the next box
		focus(boxes[0]->focused ? boxes[1] : boxes[0]);
		return;
	}
	if (key == Keyboard::KEY_RETURN) {
		buttonClicked(loggedIn() ? bChangeName : bLogin);
		return;
	}
	for (size_t i = 0; i < boxes.size(); ++i)
		if (boxes[i]->focused && boxes[i]->handleEditKey(key)) return;
}

void JavaAccountScreen::keyboardNewChar(char c)
{
	if (c < 32 || c >= 127) return;
	std::vector<TextBox*> boxes = visibleBoxes();
	for (size_t i = 0; i < boxes.size(); ++i)
		if (boxes[i]->focused) boxes[i]->insertChar(c, boxes[i] == tbPass ? 64 : 25);
}

void JavaAccountScreen::done()
{
	focus(NULL);
	minecraft->setScreen(new JavaOptionsScreen());
}

bool JavaAccountScreen::handleBackEvent(bool isDown)
{
	if (!isDown) done();
	return true;
}

//
// Controls
//
std::string JavaControlsScreen::keyName(int key)
{
	if (key == 0) return "NONE";
	if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) return std::string(1, (char)key);
	if (key >= Keyboard::KEY_F1 && key <= Keyboard::KEY_F12) {
		char buf[8];
		sprintf(buf, "F%d", key - Keyboard::KEY_F1 + 1);
		return buf;
	}
	switch (key) {
	case Keyboard::KEY_SPACE:      return "Space";
	case Keyboard::KEY_LSHIFT:     return "Left Shift";
	case Keyboard::KEY_RSHIFT:     return "Right Shift";
	case Keyboard::KEY_LCTRL:      return "Left Control";
	case Keyboard::KEY_RCTRL:      return "Right Control";
	case Keyboard::KEY_LALT:       return "Left Alt";
	case Keyboard::KEY_RALT:       return "Right Alt";
	case Keyboard::KEY_TAB:        return "Tab";
	case Keyboard::KEY_RETURN:     return "Enter";
	case Keyboard::KEY_BACKSPACE:  return "Backspace";
	case Keyboard::KEY_CAPSLOCK:   return "Caps Lock";
	case Keyboard::KEY_UP:         return "Up";
	case Keyboard::KEY_DOWN:       return "Down";
	case Keyboard::KEY_LEFT:       return "Left";
	case Keyboard::KEY_RIGHT:      return "Right";
	case Keyboard::KEY_HOME:       return "Home";
	case Keyboard::KEY_END:        return "End";
	case Keyboard::KEY_INSERT:     return "Insert";
	case Keyboard::KEY_DELETE:     return "Delete";
	case Keyboard::KEY_PAGEUP:     return "Page Up";
	case Keyboard::KEY_PAGEDOWN:   return "Page Down";
	case Keyboard::KEY_SEMICOLON:  return ";";
	case Keyboard::KEY_EQUALS:     return "=";
	case Keyboard::KEY_COMMA:      return ",";
	case Keyboard::KEY_MINUS:      return "-";
	case Keyboard::KEY_PERIOD:     return ".";
	case Keyboard::KEY_SLASH:      return "/";
	case Keyboard::KEY_GRAVE:      return "`";
	case Keyboard::KEY_LBRACKET:   return "[";
	case Keyboard::KEY_BACKSLASH:  return "\\";
	case Keyboard::KEY_RBRACKET:   return "]";
	case Keyboard::KEY_APOSTROPHE: return "'";
	}
	char buf[16];
	sprintf(buf, "Key %d", key);
	return buf;
}

JavaControlsScreen::JavaControlsScreen()
:	selecting(-1), scroll(0), listTop(0), listBottom(0),
	bMouse(0), bReset(0), bDone(0), bKey(0), bRowReset(0)
{
}

JavaControlsScreen::~JavaControlsScreen()
{
	delete bMouse; delete bReset; delete bDone; delete bKey; delete bRowReset;
}

void JavaControlsScreen::init()
{
	bindings = minecraft->options.keyBindings();
	rows.clear();
	const char* category = "";
	for (size_t i = 0; i < bindings.size(); ++i) {
		if (strcmp(bindings[i].category, category) != 0) {
			category = bindings[i].category;
			Row h = { category, -1 };
			rows.push_back(h);
		}
		Row r = { NULL, (int)i };
		rows.push_back(r);
	}

	bMouse = new Button(1, "Mouse Settings...");
	bReset = new Button(2, "Reset Keys");
	bDone  = new Button(3, "Done");
	bKey = new Button(10, "");
	bRowReset = new Button(11, "Reset");
	buttons.push_back(bMouse);
	buttons.push_back(bReset);
	buttons.push_back(bDone);
}

void JavaControlsScreen::setupPositions()
{
	const bool small = height < 220;
	bMouse->width = 150; bMouse->height = 20;
	bMouse->x = width / 2 - 75;
	bMouse->y = small ? 18 : 30;
	listTop = bMouse->y + 24;
	listBottom = height - 32;

	const int half = Mth::Min(150, (width - 30) / 2);
	bReset->x = width / 2 - half - 5; bReset->y = height - 27; bReset->width = half; bReset->height = 20;
	bDone->x = width / 2 + 5;         bDone->y = height - 27;  bDone->width = half;  bDone->height = 20;
	bKey->width = 75; bKey->height = 20;
	bRowReset->width = 50; bRowReset->height = 20;
	clampScroll();
}

void JavaControlsScreen::clampScroll()
{
	const int maxScroll = Mth::Max(0, contentHeight() - (listBottom - listTop));
	if (scroll > maxScroll) scroll = (float)maxScroll;
	if (scroll < 0) scroll = 0;
}

int JavaControlsScreen::rowTop(int row) const
{
	return listTop + 2 + row * 20 - (int)scroll;
}

bool JavaControlsScreen::conflicts(int binding) const
{
	const int key = bindings[binding].mapping->key;
	if (key == 0) return false;
	for (size_t i = 0; i < bindings.size(); ++i)
		if ((int)i != binding && bindings[i].mapping->key == key) return true;
	return false;
}

void JavaControlsScreen::render(int xm, int ym, float a)
{
	renderBackground();
	glEnable2(GL_BLEND);
	Font* font = minecraft->font;

	if (ym >= listTop && ym < listBottom) {
		float s = Mouse::consumeScrollY();
		if (s != 0) { scroll -= s * Mouse::SCROLL_PIXELS_PER_UNIT; clampScroll(); }
	}

	drawCenteredString(font, "Controls", width / 2, height < 220 ? 7 : 15, WHITE);
	renderListArea(listTop, listBottom);

	beginClip(listTop, listBottom);
	const bool mouseInList = ym >= listTop && ym < listBottom;
	const int rw = rowWidth(), x0 = width / 2 - rw / 2;
	for (size_t r = 0; r < rows.size(); ++r) {
		const int y = rowTop((int)r);
		if (y + 20 < listTop || y > listBottom) continue;
		if (rows[r].binding < 0) {
			drawCenteredString(font, rows[r].header, width / 2, y + 6, (int)0xffffff55);
			continue;
		}
		const int b = rows[r].binding;
		KeyMapping* m = bindings[b].mapping;
		drawString(font, bindings[b].label, x0, y + 6, WHITE);

		bKey->x = x0 + rw - 50 - 4 - bKey->width; bKey->y = y;
		bKey->msg = "";
		bKey->render(minecraft, mouseInList ? xm : -1, mouseInList ? ym : -1);
		std::string text = keyName(m->key);
		int color = WHITE;
		if (b == selecting) { text = "> " + text + " <"; color = (int)0xffffff55; }
		else if (conflicts(b)) color = (int)0xffff5555;
		drawCenteredString(font, text, bKey->x + bKey->width / 2, y + 6, color);

		bRowReset->x = x0 + rw - bRowReset->width; bRowReset->y = y;
		bRowReset->active = m->key != m->defaultKey;
		bRowReset->render(minecraft, mouseInList ? xm : -1, mouseInList ? ym : -1);
	}
	endClip();
	renderScrollbar(x0 + rw + 6 < width - 6 ? x0 + rw + 6 : width - 6, listTop, listBottom, contentHeight(), scroll);

	bool anyChanged = false;
	for (size_t i = 0; i < bindings.size(); ++i)
		if (bindings[i].mapping->key != bindings[i].mapping->defaultKey) anyChanged = true;
	bReset->active = anyChanged;

	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void JavaControlsScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (selecting >= 0) {   // (clicking elsewhere cancels)
		selecting = -1;
		return;
	}
	if (buttonNum == MouseAction::ACTION_LEFT && y >= listTop && y < listBottom) {
		const int rw = rowWidth(), x0 = width / 2 - rw / 2;
		for (size_t r = 0; r < rows.size(); ++r) {
			if (rows[r].binding < 0) continue;
			const int ry = rowTop((int)r);
			if (y < ry || y >= ry + 20) continue;
			KeyMapping* m = bindings[rows[r].binding].mapping;
			const int keyX = x0 + rw - 50 - 4 - 75;
			if (x >= keyX && x < keyX + 75) {
				playClick(minecraft);
				selecting = rows[r].binding;
			} else if (x >= x0 + rw - 50 && x < x0 + rw && m->key != m->defaultKey) {
				playClick(minecraft);
				m->key = m->defaultKey;
				minecraft->options.save();
			}
			return;
		}
		return;
	}
	Screen::mouseClicked(x, y, buttonNum);
}

void JavaControlsScreen::keyPressed(int key)
{
	if (selecting >= 0) {
		// the new key (Escape: none)
		bindings[selecting].mapping->key = key == Keyboard::KEY_ESCAPE ? 0 : key;
		selecting = -1;
		minecraft->options.save();
		return;
	}
	if (key == Keyboard::KEY_ESCAPE) done();
}

void JavaControlsScreen::buttonClicked(Button* button)
{
	if (button == bMouse) {
		std::vector<const Options::Option*> list;
		list.push_back(&Options::Option::SENSITIVITY);
		list.push_back(&Options::Option::INVERT_MOUSE);
		list.push_back(&Options::Option::AUTO_JUMP);
		minecraft->setScreen(new JavaOptionListScreen("Mouse Settings", list, true));
	} else if (button == bReset) {
		for (size_t i = 0; i < bindings.size(); ++i)
			bindings[i].mapping->key = bindings[i].mapping->defaultKey;
		minecraft->options.save();
	} else if (button == bDone) {
		done();
	}
}

void JavaControlsScreen::done()
{
	minecraft->options.save();
	minecraft->setScreen(new JavaOptionsScreen());
}

bool JavaControlsScreen::handleBackEvent(bool isDown)
{
	if (!isDown) {
		if (selecting >= 0) selecting = -1;
		else done();
	}
	return true;
}
