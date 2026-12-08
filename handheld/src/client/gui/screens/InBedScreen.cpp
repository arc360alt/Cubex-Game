#include "InBedScreen.h"
#include "ScreenChooser.h"
#include "../components/Button.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../../../platform/time.h"

static const int WAIT_TICKS = 30;

InBedScreen::InBedScreen()
	: bWakeUp(0)
{
}

InBedScreen::~InBedScreen() {
	delete bWakeUp;
}

void InBedScreen::init() {
	if (minecraft->useTouchscreen()) {
		bWakeUp = new Touch::TButton(1, "Leave Bed");
	} else {
		bWakeUp = new Button(1, "Leave Bed");
	}
	buttons.push_back(bWakeUp);

	tabButtons.push_back(bWakeUp);
}

void InBedScreen::setupPositions() {
	bWakeUp->width = width / 2;
	bWakeUp->height = int(height * 0.2f);
	bWakeUp->y = height - int(bWakeUp->height * 1.5);
	bWakeUp->x = width/2 - bWakeUp->width/2;
}

void InBedScreen::render( int xm, int ym, float a ) {
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	Screen::render(xm, ym, a);
	glDisable(GL_BLEND);
}

void InBedScreen::buttonClicked( Button* button ) {
	if (button == bWakeUp) {
		minecraft->player->stopSleepInBed(true, true, true);
		minecraft->setScreen(NULL);
	}
}

//
// PC: Java's in-bed chat
//
#include "../Gui.h"
#include "../Font.h"
#include "../components/TextBox.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../util/Mth.h"

JavaInBedScreen::JavaInBedScreen()
:	bLeave(0)
{
}

JavaInBedScreen::~JavaInBedScreen()
{
	delete bLeave;
}

void JavaInBedScreen::init()
{
	ChatScreen::init();
	bLeave = new Button(1, "Leave Bed");
	buttons.push_back(bLeave);
}

void JavaInBedScreen::setupPositions()
{
	ChatScreen::setupPositions();
	bLeave->width = Mth::Min(200, width - 20);
	bLeave->height = 20;
	bLeave->x = width / 2 - bLeave->width / 2;
	bLeave->y = height - 48;
}

void JavaInBedScreen::render(int xm, int ym, float a)
{
	glEnable2(GL_BLEND);
	glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	minecraft->gui.renderChatMessages(bLeave->y - 4, 20, true, minecraft->font);
	fill(2, height - 24, width - 2, height - 2, 0x80000000);
	if (textBox) textBox->render(minecraft, xm, ym);
	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void JavaInBedScreen::wakeUp()
{
	// (this closes the screen, so nothing of ours is touched after it)
	minecraft->player->stopSleepInBed(true, true, true);
}

bool JavaInBedScreen::handleBackEvent(bool isDown)
{
	if (!isDown) wakeUp();
	return true;
}

void JavaInBedScreen::keyPressed(int eventKey)
{
	if (eventKey == Keyboard::KEY_ESCAPE) { wakeUp(); return; }
	if (eventKey == Keyboard::KEY_RETURN) { sendMessage(false); return; }
	if (textBox) textBox->handleEditKey(eventKey);
}

void JavaInBedScreen::buttonClicked(Button* button)
{
	if (button == bLeave) wakeUp();
}
