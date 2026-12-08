#include "TextEditScreen.h"
#include "../../../world/level/tile/entity/SignTileEntity.h"
#include "../../../AppPlatform.h"
#include "../../Minecraft.h"
#include "../../renderer/tileentity/TileEntityRenderDispatcher.h"
#include "../../renderer/Tesselator.h"
#include "../../renderer/Textures.h"
#include "../../renderer/GameRenderer.h"
#include "../components/Button.h"
#include "../../../network/Packet.h"
#include "../../../network/RakNetInstance.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../util/Mth.h"

#if defined(MACOS) || defined(LINUX) || defined(WIN32)
#define JAVA_SIGN_SCREEN 1   // PC: laid out like Java's sign editor
#endif

TextEditScreen::TextEditScreen( SignTileEntity* signEntity )
 : sign(signEntity), isShowingKeyboard(false), frame(0), line(0), btnClose(1, ""), bDone(NULL) {

}
TextEditScreen::~TextEditScreen() {
	delete bDone;
}
void TextEditScreen::init() {
	super::init();
#ifdef JAVA_SIGN_SCREEN
	bDone = new Button(2, "Done");
	buttons.push_back(bDone);
	tabButtons.push_back(bDone);
	return;
#endif
	minecraft->platform()->showKeyboard();
	isShowingKeyboard = true;
	ImageDef def;
	def.name = "gui/spritesheet.png";
	def.x = 0;
	def.y = 1;
	def.width = def.height = 18;
	def.setSrc(IntRectangle(60, 0, 18, 18));
	btnClose.setImageDef(def, true);
	btnClose.scaleWhenPressed = false;
	buttons.push_back(&btnClose);
}

void TextEditScreen::setupPositions() {
#ifdef JAVA_SIGN_SCREEN
	if (bDone) {
		bDone->width = 200;
		bDone->height = 20;
		bDone->x = (width - 200) / 2;
		bDone->y = Mth::Min(height / 4 + 120, height - 26);
	}
	return;
#endif
	btnClose.width = btnClose.height = 19;
	btnClose.x = width - btnClose.width;
	btnClose.y = 0;
}


bool TextEditScreen::handleBackEvent( bool isDown ) {
    sign->setChanged();
	Packet* signUpdatePacket = sign->getUpdatePacket();
	minecraft->raknetInstance->send(signUpdatePacket);
	minecraft->platform()->hideKeyboard();
	minecraft->setScreen(NULL);
	return true;
}

// PC: "Edit sign message:" on top, the sign board in the middle at a
// sensible size (in GUI pixels, so it follows the GUI scale), Done below.
void TextEditScreen::renderJava( int xm, int ym, float a ) {
	renderBackground();
	const int doneY = bDone ? bDone->y : height - 26;
	drawCenteredString(font, "Edit sign message:", width / 2, Mth::Max(4, Mth::Min(40, doneY / 6)), 0xffffffff);

	// The board: 64x32 units, as big as fits between the title and Done
	const int titleBottom = Mth::Max(4, Mth::Min(40, doneY / 6)) + 12;
	float boardW = Mth::Min(160.0f, (float)width - 20.0f);
	const float room = (float)(doneY - 8 - titleBottom);
	if (boardW / 2 > room) boardW = room * 2;
	const float s = boardW / 64.0f;
	const float top = titleBottom + (room - boardW / 2) / 2;

	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glPushMatrix();
	glTranslatef(width / 2.0f, top, 0.0f);
	glScalef2(s, s, 1);

	minecraft->textures->loadAndBindTexture("item/sign.png");
	glColor4f2(1, 1, 1, 1);
	static float minUV[] = {0.03126f, 0.06249f};
	static float maxUV[] = {0.39063f, 0.4374f};
	Tesselator& t = Tesselator::instance;
	t.begin(GL_QUADS);
	t.vertexUV(-32, 0, 0.0f, minUV[0], minUV[1]);
	t.vertexUV(32, 0, 0.0f, maxUV[0], minUV[1]);
	t.vertexUV(32, 32, 0.0f, maxUV[0], maxUV[1]);
	t.vertexUV(-32, 32, 0.0f, minUV[0], maxUV[1]);
	t.draw();

	// The four lines, as on the sign in the world; the one being edited
	// has Java's "> ... <" round it (blinking)
	const float textScale = 8.0f / 11.0f;
	glTranslatef(0, 2, 0);
	glScalef2(textScale, textScale, 1);
	const bool blinkOn = (frame / 6) % 2 == 0;
	for (int i = 0; i < 4; ++i) {
		std::string msg = sign->messages[i];
		if (i == line && blinkOn) msg = "> " + msg + " <";
		font->draw(msg, -(float)font->width(msg) / 2.0f, 10.0f * i, 0xFF000000, false);
	}
	glPopMatrix();
	glEnable(GL_CULL_FACE);

	super::render(xm, ym, a);
}

void TextEditScreen::render( int xm, int ym, float a ) {
#ifdef JAVA_SIGN_SCREEN
	renderJava(xm, ym, a);
	return;
#endif
	glDepthMask(GL_FALSE);
	renderBackground();
	glPushMatrix();
	glDepthMask(GL_TRUE);
	glDisable(GL_CULL_FACE);
	glLoadIdentity();
	Tesselator& t = Tesselator::instance;

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrthof(0.0f, (float)minecraft->width, (float)minecraft->height, 0,  -1, 1);
	glMatrixMode(GL_MODELVIEW);
	
	minecraft->textures->loadAndBindTexture("item/sign.png");
    glColor4f2(1, 1, 1, 1);

	static float minUV[] = {0.03126f, 0.06249f};
    static float maxUV[] = {0.39063f, 0.4374f};
	float scale = ((minecraft->height / 2) / 32) * 0.9f;
	
	glTranslatef(minecraft->width / 2.0f, 5.0f, 0.0f);
	glScalef2(scale,scale,1);
	t.begin(GL_QUADS);
	t.vertexUV(-32, 0, 0.0f,minUV[0],minUV[1]);
	t.vertexUV(32,  0, 0.0f, maxUV[0], minUV[1]);
	t.vertexUV(32, 0 + 32, 0.0f, maxUV[0], maxUV[1]);
	t.vertexUV(-32, 0 + 32, 0.0f, minUV[0], maxUV[1]);
	t.draw();
	
	sign->selectedLine = line;
	float textScale = 8.0f / 11.0f;
	
	glTranslatef(0, 2 ,0);
	glScalef2(textScale, textScale, 1);
	for(int i = 0; i < 4; ++i) {
		//drawCenteredString(font, sign->messages[a], 32.0f, 10 * a, 0xFF000000);
		std::string msg = sign->messages[i];
		if (i == sign->selectedLine && msg.length() < 14) {
			std::string s = "> " + msg + " <";
			font->draw(s, -(float)font->width(s) / 2.0f, 10.0f * i, 0xFF000000, false);
		} else {
			font->draw(msg, -(float)font->width(msg) / 2.0f, 10.0f * i, 0xFF000000, false);
		}
	}
	sign->selectedLine  = -1;
	//font->draw("Hej", minecraft->width / 2, 100, 0xFFFFFFFF, false);
	
	glPopMatrix();
	glEnable(GL_CULL_FACE);
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);

	//glEnable(GL_DEPTH_TEST);
	super::render(xm, ym, a);
}

void TextEditScreen::lostFocus() {

}

void TextEditScreen::tick() {
	frame++;
}

void TextEditScreen::keyPressed( int eventKey ) {
	LOGW("Key pressed! [%d]", eventKey);
	if(eventKey == Keyboard::KEY_BACKSPACE) {
		if(sign->messages[line].length() > 0) {
			sign->messages[line].erase(sign->messages[line].size() - 1, 1);
		} else {
            line--;
            if(line < 0) {
                line = 3;
            }
        }
	} else if(eventKey == Keyboard::KEY_RETURN)  {
		line = (line + 1) % 4;
#ifdef JAVA_SIGN_SCREEN
	} else if(eventKey == Keyboard::KEY_DOWN) {
		line = (line + 1) % 4;
	} else if(eventKey == Keyboard::KEY_UP) {
		line = (line + 3) % 4;
	} else if(eventKey == Keyboard::KEY_ESCAPE) {
		handleBackEvent(true);   // (saves the sign, as Done does)
#endif
	} else {
		super::keyPressed(eventKey);
	}
}

void TextEditScreen::keyboardNewChar( char inputChar ) {
	std::string fullstring = sign->messages[line] + inputChar;
	if(fullstring.length() < 16) {
		sign->messages[line] = fullstring;
		//LOGW("Line text updated: %s\n", fullstring.c_str());
	}
}

void TextEditScreen::buttonClicked( Button* button ) {
	if(button == &btnClose || (bDone && button == bDone))
		handleBackEvent(true);
}
