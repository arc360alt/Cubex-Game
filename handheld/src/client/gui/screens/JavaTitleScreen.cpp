#include "JavaTitleScreen.h"
#include "JavaOptionsScreen.h"
#include "InvalidLicenseScreen.h"
#include "ScreenChooser.h"
#include "SimpleChooseLevelScreen.h"
#include "touch/SplashData.h"
#include "../../renderer/Tesselator.h"
#include "../../renderer/Textures.h"
#include "../../renderer/TextureData.h"
#include "../../../SharedConstants.h"
#include "../../../AppPlatform.h"
#include "../../../LicenseCodes.h"
#include "../../../platform/time.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../util/Mth.h"
#include <cmath>
#include <cstdlib>
#include <ctime>

JavaTitleScreen::JavaTitleScreen()
:	bSingleplayer(0), bMultiplayer(0), bOptions(0), bQuit(0)
{
}

JavaTitleScreen::~JavaTitleScreen()
{
	delete bSingleplayer;
	delete bMultiplayer;
	delete bOptions;
	delete bQuit;
}

void JavaTitleScreen::init()
{
	bSingleplayer = new Button(1, "Singleplayer");
	bMultiplayer  = new Button(2, "Multiplayer");
	bOptions      = new Button(3, "Options...");
	bQuit         = new Button(4, "Quit Game");
	buttons.push_back(bSingleplayer);
	buttons.push_back(bMultiplayer);
	buttons.push_back(bOptions);
	buttons.push_back(bQuit);

	version = "Cubex " + Common::getGameVersionString();
	copyright = "\xffMojang AB";   // (as on the old start menu: \xff is the font's copyright sign)

	std::srand((unsigned)std::time(nullptr));
	splashIndex = std::rand() % (int)SPLASH_TEXTS.size();
	splash = SPLASH_TEXTS[splashIndex];

	updateLicense();
}

// Where the logo goes: centred near the top, at most 256 wide.
void JavaTitleScreen::logoRect(float& x0, float& y0, float& w, float& h)
{
	w = (float)Mth::Min(256, width - 40);
	h = w * 0.172f;   // (fallback if the texture isn't loaded)
	TextureId id = minecraft->textures->loadTexture("gui/title.png");
	if (const TextureData* data = minecraft->textures->getTemporaryTextureData(id))
		if (data->w > 0) h = w * (float)data->h / (float)data->w;
	x0 = (width - w) * 0.5f;
	y0 = height < 240 ? 8.0f : 30.0f;
}

void JavaTitleScreen::setupPositions()
{
	float lx, ly, lw, lh;
	logoRect(lx, ly, lw, lh);

	// Java: the first button at a quarter of the way down plus 48, but
	// always below the logo
	const bool small = height < 240;
	const int step = small ? 22 : 24;
	int y = Mth::Max(height / 4 + 48, (int)(ly + lh) + (small ? 10 : 20));
	if (y + 2 * step + 20 > height - 12) y = height - 12 - 2 * step - 20;

	const int bw = Mth::Min(200, width - 20);
	const int left = width / 2 - bw / 2;
	bSingleplayer->x = left; bSingleplayer->y = y;            bSingleplayer->width = bw; bSingleplayer->height = 20;
	bMultiplayer->x  = left; bMultiplayer->y  = y + step;     bMultiplayer->width  = bw; bMultiplayer->height  = 20;
	const int half = (bw - 4) / 2;
	bOptions->x = left;             bOptions->y = y + step * 2 + (small ? 4 : 12); bOptions->width = half; bOptions->height = 20;
	bQuit->x = left + bw - half;    bQuit->y = bOptions->y;                         bQuit->width = half;    bQuit->height = 20;
}

void JavaTitleScreen::tick()
{
	updateLicense();
}

void JavaTitleScreen::updateLicense()
{
	int id = minecraft->getLicenseId();
	bool ok = false;
	if (LicenseCodes::isReady(id)) {
		if (LicenseCodes::isOk(id)) {
			ok = true;
		} else {
			bool hasBuyButton = minecraft->platform()->hasBuyButtonWhenInvalidLicense();
			minecraft->setScreen(new InvalidLicenseScreen(id, hasBuyButton));
			return;
		}
	}
	if (bSingleplayer) bSingleplayer->active = ok;
	if (bMultiplayer) bMultiplayer->active = ok;
	if (bOptions) bOptions->active = ok;
}

void JavaTitleScreen::render(int xm, int ym, float a)
{
	renderBackground();
	glEnable2(GL_BLEND);

	// the logo
	float lx, ly, lw, lh;
	logoRect(lx, ly, lw, lh);
	TextureId id = minecraft->textures->loadTexture("gui/title.png");
	if (minecraft->textures->getTemporaryTextureData(id)) {
		minecraft->textures->bind(id);
		glColor4f2(1, 1, 1, 1);
		Tesselator& t = Tesselator::instance;
		t.begin();
		t.vertexUV(lx,      ly + lh, blitOffset, 0, 1);
		t.vertexUV(lx + lw, ly + lh, blitOffset, 1, 1);
		t.vertexUV(lx + lw, ly,      blitOffset, 1, 0);
		t.vertexUV(lx,      ly,      blitOffset, 0, 0);
		t.draw();
	}

	// the splash: yellow, tilted, pulsing, off the logo's bottom-right corner
	if (!splash.empty()) {
		Font* f = minecraft->font;
		float pulse = 1.8f - std::fabs(std::sin((float)(getTimeMs() % 1000) / 1000.0f * Mth::PI * 2) * 0.1f);
		pulse = pulse * 100.0f / (float)(f->width(splash) + 32);
		pulse *= lw / 256.0f;
		glPushMatrix2();
		glTranslatef2(lx + lw * 0.85f, ly + lh * 0.85f, 0.0f);
		glRotatef2(-20.0f, 0.0f, 0.0f, 1.0f);
		glScalef2(pulse, pulse, 1.0f);
		int tw = f->width(splash);
		f->draw(splash, (float)(-tw / 2 + 1), -3.0f, 0xff3f3f00);
		f->draw(splash, (float)(-tw / 2), -4.0f, 0xffffff00);
		glPopMatrix2();
		glColor4f2(1, 1, 1, 1);
	}

	drawString(minecraft->font, version, 2, height - 10, WHITE);
	drawString(minecraft->font, copyright, width - minecraft->font->width(copyright) - 2, height - 10, WHITE);

	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void JavaTitleScreen::buttonClicked(Button* button)
{
	if (button == bSingleplayer) {
#if defined(DEMO_MODE) || defined(APPLE_DEMO_PROMOTION)
		minecraft->setScreen(new SimpleChooseLevelScreen("_DemoLevel"));
#else
		minecraft->screenChooser.setScreen(SCREEN_SELECTWORLD);
#endif
	} else if (button == bMultiplayer) {
		minecraft->screenChooser.setScreen(SCREEN_JOINGAME);   // (it starts looking for LAN games)
	} else if (button == bOptions) {
		minecraft->setScreen(createOptionsScreen());
	} else if (button == bQuit) {
		minecraft->quit();
	}
}

void JavaTitleScreen::keyPressed(int key)
{
	// (Escape does nothing here, like Java: quitting is a button)
	if (key == Keyboard::KEY_ESCAPE) return;
	// Easter egg: Up arrow shows the next splash
	if (key == Keyboard::KEY_UP && !SPLASH_TEXTS.empty()) {
		splashIndex = (splashIndex + 1) % (int)SPLASH_TEXTS.size();
		splash = SPLASH_TEXTS[splashIndex];
	}
}

bool JavaTitleScreen::handleBackEvent(bool isDown)
{
	return true;
}
