#include "Gui.h"
#include "Font.h"
#include "screens/IngameBlockSelectionScreen.h"
#include "../Minecraft.h"
#include "../player/LocalPlayer.h"
#include "../renderer/Tesselator.h"
#include "../renderer/gles.h"
#include "../renderer/TileRenderer.h"
#include "../renderer/LevelRenderer.h"
#include "../renderer/GameRenderer.h"
#include "../renderer/entity/ItemRenderer.h"
#include "../player/input/IInputHolder.h"
#include "../gamemode/GameMode.h"
#include "../gamemode/CreativeMode.h"
#include "../renderer/Textures.h"
#include "../../AppConstants.h"
#include "../../world/entity/player/Inventory.h"
#include "../../world/level/material/Material.h"
#include "../../world/level/chunk/ChunkSource.h"
#include "../../world/item/Item.h"
#include "../../world/item/ItemInstance.h"
#include "../../platform/input/Mouse.h"
#include "../../world/level/Level.h"
#include "../../world/PosTranslator.h"
#include "../../SharedConstants.h"
#include "../../world/level/dimension/Dimension.h"
#include "../../world/entity/monster/EnderDragon.h"
#include "../../world/achievement/Achievements.h"

float Gui::InvGuiScale = 1.0f / 3.0f;
float Gui::GuiScale = 1.0f / Gui::InvGuiScale;
const float Gui::DropTicks = 40.0f;

//#include <android/log.h>

Gui::Gui(Minecraft* minecraft)
:	minecraft(minecraft),
	tickCount(0),
	progress(0),
	overlayMessageTime(0),
	animateOverlayMessageColor(false),
	tbr(1),
	_inventoryNeedsUpdate(true),
	_flashSlotId(-1),
	_flashSlotStartTime(-1),
	_slotFont(NULL),
	_numSlots(4),
	_currentDropTicks(-1),
	_currentDropSlot(-1),
	MAX_MESSAGE_WIDTH(240),
	chatScroll(0),
	toastIndex(-1),
	toastTime(0),
	itemNameOverlayTime(2),
	_feedbackRadius(0),
	_feedbackRadiusInner(0)
{
	glGenBuffers2(1, &_inventoryRc.vboId);
	glGenBuffers2(1, &rcFeedbackInner.vboId);
	glGenBuffers2(1, &rcFeedbackOuter.vboId);
	//Gui::InvGuiScale = 1.0f / (int) (3 * Minecraft::width / 854);
}

Gui::~Gui()
{
	if (_slotFont)
		delete _slotFont;

	glDeleteBuffers(1, &_inventoryRc.vboId);
}

void Gui::render(float a, bool mouseFree, int xMouse, int yMouse) {

	if (!minecraft->level || !minecraft->player)
		return;

	// Always-visible dev watermark (top-centre, like early Java Minecraft)
	{
		const int sw = (int)(minecraft->width * InvGuiScale);
		std::string vstr = std::string("Cubex ") + Common::getGameVersionString();
		int tx = sw / 2 - minecraft->font->width(vstr) / 2;
		Tesselator& t = Tesselator::instance;
		t.beginOverride();
		minecraft->font->drawShadow(vstr, tx, 2, 0xffffff);
		t.endOverrideAndDraw();
	}

	renderBossBar();
	renderToast();

	// F1: hide the HUD (but keep the debug overlay)
	if (minecraft->options.hideGui) {
		if (minecraft->options.renderDebug)
			renderDebugInfo();
		return;
	}

	//minecraft->gameRenderer->setupGuiScreen();
	Font* font = minecraft->font;

	const bool isTouchInterface = minecraft->useTouchscreen();
	const int screenWidth = (int)(minecraft->width * InvGuiScale);
	const int screenHeight = (int)(minecraft->height * InvGuiScale);
	blitOffset = -90;
	renderProgressIndicator(isTouchInterface, screenWidth, screenHeight, a);

	glColor4f2(1, 1, 1, 1);

	// H: 4
    // T: 7
    // L: 6
    // F: 3
	int ySlot = screenHeight - 16 - 3;

	if (minecraft->gameMode->canHurtPlayer()) {
		minecraft->textures->loadAndBindTexture("gui/icons.png");
		Tesselator& t = Tesselator::instance;
		t.beginOverride();
		t.colorABGR(0xffffffff);
		renderHearts();
		renderBubbles();
		t.endOverrideAndDraw();

		// Hunger uses blit() directly so must be outside beginOverride
		minecraft->textures->loadAndBindTexture("gui/icons.png");
		renderHunger();
		glDisable2(GL_DEPTH_TEST);
		renderExperience();
		glEnable2(GL_DEPTH_TEST);
		glColor4f2(1, 1, 1, 1);
	}

	if(minecraft->player->getSleepTimer() > 0) {
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_ALPHA_TEST);

		renderSleepAnimation(screenWidth, screenHeight);

		glEnable(GL_ALPHA_TEST);
		glEnable(GL_DEPTH_TEST);
	}

	renderToolBar(a, ySlot, screenWidth);


	//font->drawShadow(APP_NAME, 2, 2, 0xffffffff);
	//font->drawShadow("This is a demo, not the finished product", 2, 10 + 2, 0xffffffff);
	#ifdef APPLE_DEMO_PROMOTION
		font->drawShadow("Demo version", 2, 0 + 2, 0xffffffff);
	#endif /*APPLE_DEMO_PROMOTION*/
	glEnable(GL_BLEND);
	unsigned int max = 10;
    bool isChatting = false;
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	// (the in-bed screen draws the chat itself, above its chat box)
	const bool chatOnScreen = minecraft->screen && minecraft->player && minecraft->player->isSleeping();
#else
	const bool chatOnScreen = false;
#endif
	if (!chatOnScreen)
		renderChatMessages(screenHeight, max, isChatting, font);
	if (minecraft->isPlayerListVisible())
		renderPlayerList(screenWidth, screenHeight, font);
#if !defined(RPI)
	renderOnSelectItemNameText(screenWidth, font, ySlot);
#endif
	if (minecraft->options.renderDebug)
		renderDebugInfo();

//        glPopMatrix2();
//
//        glEnable(GL_ALPHA_TEST);
    glDisable(GL_BLEND);
	glEnable2(GL_ALPHA_TEST);
}

int Gui::getSlotIdAt(int x, int y) {
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	// Desktop: the hotbar isn't touched (keys and the scroll wheel pick a
	// slot, Q drops). The hidden, grabbed mouse pointer could rest over the
	// hotbar, so left clicks picked that slot and holding one dropped it.
	(void) x; (void) y;
	return -1;
#endif
	int screenWidth = (int)(minecraft->width * InvGuiScale);
	int screenHeight = (int)(minecraft->height * InvGuiScale);
	x = (int)(x * InvGuiScale);
	y = (int)(y * InvGuiScale);

	if (y < (screenHeight - 16 - 3) || y > screenHeight)
		return -1;

	int xBase = 2 + screenWidth / 2 - getNumSlots() * 10;
	int xRel  = (x - xBase);
	if (xRel < 0)
		return -1;

	int slot = xRel / 20;
	return (slot >= 0 && slot < getNumSlots())? slot : -1;
}

bool Gui::isInside(int x, int y) {
	return getSlotIdAt(x, y) != -1;
}

int Gui::getNumSlots() {
	return _numSlots;
}

bool Gui::hasMoreButton() {
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	// PC: a Java-style hotbar, nine item slots and nothing else
	if (!minecraft->useTouchscreen()) return false;
#endif
	return true;
}

int Gui::getNumItemSlots() {
	return hasMoreButton()? _numSlots - 1 : _numSlots;
}

void Gui::flashSlot(int slotId) {
	_flashSlotId = slotId;
	_flashSlotStartTime = getTimeS();
}

void Gui::getSlotPos(int slot, int& posX, int& posY) {
	int screenWidth = (int)(minecraft->width * InvGuiScale);
	int screenHeight = (int)(minecraft->height * InvGuiScale);
	posX = screenWidth / 2 - getNumSlots() * 10 + slot * 20, 
	posY = screenHeight - 22;
}

RectangleArea Gui::getRectangleArea(int extendSide) {
	const int Spacing = 3;
	const float pCenterX   = 2.0f + (float)(minecraft->width / 2);
	const float pHalfWidth = (1.0f + (getNumSlots() * 10 + Spacing)) * Gui::GuiScale;
	const float pHeight    = (22 + Spacing) * Gui::GuiScale;

	if (extendSide < 0)
		return RectangleArea(0, (float)minecraft->height-pHeight, pCenterX+pHalfWidth+2, (float)minecraft->height);
	if (extendSide > 0)
		return RectangleArea(pCenterX-pHalfWidth, (float)minecraft->height-pHeight, (float)minecraft->width, (float)minecraft->height);
	
	return RectangleArea(pCenterX-pHalfWidth, (float)minecraft->height-pHeight, pCenterX+pHalfWidth+2, (float)minecraft->height);
}

void Gui::handleClick(int button, int x, int y) {
	if (button != MouseAction::ACTION_LEFT)	return;

	int slot = getSlotIdAt(x, y);
	if (slot != -1)
	{
		if (hasMoreButton() && slot == (getNumSlots()-1))
		{
			minecraft->screenChooser.setScreen(SCREEN_BLOCKSELECTION);
		}
		else
		{
			minecraft->player->inventory->selectSlot(slot);
			itemNameOverlayTime = 0;
		}
	}
}

void Gui::handleKeyPressed(int key)
{
	if (key == 99)
	{
		if (minecraft->player->inventory->selected > 0)
		{
			minecraft->player->inventory->selected--;
		}
	}
	else if (key == 4)
	{
		if (minecraft->player->inventory->selected < (getNumItemSlots() - 1))
		{
			minecraft->player->inventory->selected++;
		}
	}
	else if (key == 100)
	{
		minecraft->screenChooser.setScreen(SCREEN_BLOCKSELECTION);
	}
}

void Gui::tick() {
	if (toastTime > 0) --toastTime;
	if (overlayMessageTime > 0) overlayMessageTime--;
	tickCount++;
	if(itemNameOverlayTime < 2)
		itemNameOverlayTime += 1.0f / SharedConstants::TicksPerSecond;
	for (unsigned int i = 0; i < guiMessages.size(); i++) {
	    guiMessages.at(i).ticks++;
	}

    if (!minecraft->isCreativeMode())
        tickItemDrop();
}

void Gui::addMessage(const std::string& _string) {
	if (!minecraft->font)
		return;

	// (kept whole: renderChatMessages wraps it to the width there is then)
	GuiMessage message;
	message.message = _string;
	message.ticks = 0;
	guiMessages.insert(guiMessages.begin(), message);
	while (guiMessages.size() > 30) {
		guiMessages.pop_back();
	}
}

void Gui::setNowPlaying(const std::string& string) {
	overlayMessageString = "Now playing: " + string;
	overlayMessageTime = 20 * 3;
	animateOverlayMessageColor = true;
}

void Gui::displayClientMessage(const std::string& messageId) {
	//Language language = Language.getInstance();
	//std::string languageString = language.getElement(messageId);
	addMessage(std::string("Client message: ") + messageId);
}

void Gui::renderVignette(float br, int w, int h) {
	br = 1 - br;
	if (br < 0) br = 0;
	if (br > 1) br = 1;
	tbr += (br - tbr) * 0.01f;

	glDisable(GL_DEPTH_TEST);
	glDepthMask(false);
	glBlendFunc2(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
	glColor4f2(tbr, tbr, tbr, 1);
	minecraft->textures->loadAndBindTexture("misc/vignette.png");

	Tesselator& t = Tesselator::instance;
	t.begin();
	t.vertexUV(0, (float)h, -90, 0, 1);
	t.vertexUV((float)w, (float)h, -90, 1, 1);
	t.vertexUV((float)w, 0, -90, 1, 0);
	t.vertexUV(0, 0, -90, 0, 0);
	t.draw();
	glDepthMask(true);
	glEnable(GL_DEPTH_TEST);
	glColor4f2(1, 1, 1, 1);
	glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Gui::renderSlot(int slot, int x, int y, float a) {
	ItemInstance* item = minecraft->player->inventory->getItem(slot);
	if (!item) {
		//LOGW("Warning: item @ Gui::renderSlot is NULL\n");
		return;
	}

	const bool fancy = true;
	ItemRenderer::renderGuiItem(minecraft->font, minecraft->textures, item, (float)x, (float)y, fancy);
}

void Gui::renderSlotText( const ItemInstance* item, float x, float y, bool hasFinite, bool shadow )
{
	//if (!item || item->getItem()->getMaxStackSize() <= 1) {
	if (item->count <= 1) {
		return;
	}

	int c = item->count;

	char buffer[4] = {0,0,0,0};
	if (hasFinite)
		itemCountItoa(buffer, c);
	else
		buffer[0] = (char)157;

	//LOGI("slot: %d - %s\n", slot, buffer);
	if (shadow)
		minecraft->font->drawShadow(buffer, x, y, item->count>0?0xffcccccc:0x60cccccc);
	else
		minecraft->font->draw(buffer, x, y, item->count>0?0xffcccccc:0x60cccccc);
}

void Gui::inventoryUpdated() {
	_inventoryNeedsUpdate = true;
}

void Gui::onGraphicsReset() {
    inventoryUpdated();
}

void Gui::texturesLoaded( Textures* textures ) {
	//_slotFont = new Font(&minecraft->options, "gui/gui_blocks.png", textures, 0, 504, 10, 1, '0');
}

void Gui::onConfigChanged( const Config& c ) {
	Tesselator& t = Tesselator::instance;
	t.begin();

	//
	// Create outer feedback circle
	//
#ifdef ANDROID
	const float mm = 12;
#else
	const float mm = 12;
#endif
	const float maxRadius = minecraft->pixelCalcUi.millimetersToPixels(mm);
	const float radius = Mth::Min(80.0f/2, maxRadius);
	//LOGI("radius, maxradius: %f, %f\n", radius, maxRadius);
	const float radiusInner = radius * 0.95f;
	_feedbackRadius = radius;
	_feedbackRadiusInner = radiusInner;

	const int steps = 24;
	const float fstep = Mth::TWO_PI / steps;
	for (int i = 0; i < steps; ++i) {
		float a = i * fstep;;
		float b = a + fstep;

		float aCos = Mth::cos(a);
		float bCos = Mth::cos(b);
		float aSin = Mth::sin(a);
		float bSin = Mth::sin(b);
		float x00 = radius * aCos;
		float x01 = radiusInner * aCos;
		float x10 = radius * bCos;
		float x11 = radiusInner * bCos;
		float y00 = radius * aSin;
		float y01 = radiusInner * aSin;
		float y10 = radius * bSin;
		float y11 = radiusInner * bSin;

		t.vertexUV(x01, y01, 0, 0, 1);
		t.vertexUV(x11, y11, 0, 1, 1);
		t.vertexUV(x10, y10, 0, 1, 0);
		t.vertexUV(x00, y00, 0, 0, 0);
	}
	rcFeedbackOuter = t.end(true, rcFeedbackOuter.vboId);

	//
	// Create the inner feedback ring
	//
	t.begin(GL_TRIANGLE_FAN);
	t.vertex(0, 0, 0);
	for (int i = 0; i < steps + 1; ++i) {
		float a = -i * fstep;
		float xx = radiusInner * Mth::cos(a);
		float yy = radiusInner * Mth::sin(a);
		t.vertex(xx, yy, 0);
		//LOGI("x,y: %f, %f\n", xx, yy);
	}
	rcFeedbackInner = t.end(true, rcFeedbackInner.vboId);

	if (c.minecraft->useTouchscreen()) {
		// I'll bump this up to 6.
		int num = 6; // without "..." dots
		if (!c.minecraft->options.isJoyTouchArea && c.width > 480) {
			while (num < Inventory::MAX_SELECTION_SIZE - 1) {
				int x0, x1, y;
				getSlotPos(0, x0, y);
				getSlotPos(num, x1, y);
				int width = x1 - x0;
				float leftoverPixels = c.width - c.guiScale*width;
				if (c.pixelCalc.pixelsToMillimeters(leftoverPixels) < 80)
					break;
				num++;
			}
		}
		_numSlots = num;
#if defined(__APPLE__)
		_numSlots = Mth::Min(7, _numSlots);
#endif
	} else {
		_numSlots = Inventory::MAX_SELECTION_SIZE; // Xperia Play
	}
	MAX_MESSAGE_WIDTH = c.guiWidth;
}

float Gui::floorAlignToScreenPixel(float v) {
	return (int)(v * Gui::GuiScale) * Gui::InvGuiScale;
}

int Gui::itemCountItoa( char* buffer, int count )
{
	if (count < 0)
		return 0;

	if (count < 10) { // 1 digit
		buffer[0] = '0' + count;
		buffer[1] = 0;
		return 1;
	} else if (count < 100) { // 2 digits
		int digit = count/10;
		buffer[0] = '0' + digit;
		buffer[1] = '0' + count - digit*10;
		buffer[2] = 0;
	} else { // 3 digits -> "99+"
		buffer[0] = buffer[1] = '9';
		buffer[2] = '+';
		buffer[3] = 0;
		return 3;
	}
	return 2;
}

void Gui::tickItemDrop()
{
	// Handle item drop
	static bool isCurrentlyActive = false;
	isCurrentlyActive = false;
	if (Mouse::isButtonDown(MouseAction::ACTION_LEFT)) {
		int slot = getSlotIdAt(Mouse::getX(), Mouse::getY());
		if (slot >= 0 && slot < getNumItemSlots()) {
			if (slot != _currentDropSlot) {
				_currentDropTicks = 0;
				_currentDropSlot = slot;
			}
			isCurrentlyActive = true;
			if ((_currentDropTicks += 1.0f) >= DropTicks) {
				minecraft->player->inventory->dropSlot(slot, false);
				minecraft->level->playSound(minecraft->player, "random.pop", 0.3f, 1);
				isCurrentlyActive = false;
			}
		}
	}
	if (!isCurrentlyActive) {
		_currentDropSlot = -1;
		_currentDropTicks = -1;
	}
}

void Gui::postError( int errCode )
{
	static std::set<int> posted;
	if (posted.find(errCode) != posted.end())
		return;

	posted.insert(errCode);

	std::stringstream s;
	s << "Something went wrong! (errcode " << errCode << ")\n";
	addMessage(s.str());
}

void Gui::setScissorRect( const IntRectangle& bbox )
{
	GLuint x = (GLuint)(GuiScale * bbox.x);
	GLuint y = minecraft->height - (GLuint)(GuiScale * (bbox.y + bbox.h));
	GLuint w = (GLuint)(GuiScale * bbox.w);
	GLuint h = (GLuint)(GuiScale * bbox.h);
	glScissor(x, y, w, h);
}

float Gui::cubeSmoothStep(float percentage, float min, float max) {
	//percentage = percentage * percentage;
	//return (min * percentage) + (max * (1 - percentage));
	return (percentage) * (percentage) * (3 - 2 * (percentage));
}

void Gui::renderProgressIndicator( const bool isTouchInterface, const int screenWidth, const int screenHeight, float a ) {
	ItemInstance* currentItem = minecraft->player->inventory->getSelected();
	bool bowEquipped = currentItem != NULL ? currentItem->getItem() == Item::bow : false;
	bool itemInUse = currentItem != NULL ? currentItem->getItem() == minecraft->player->getUseItem()->getItem() : false;
	if (!isTouchInterface || minecraft->options.isJoyTouchArea || (bowEquipped && itemInUse)) {
		minecraft->textures->loadAndBindTexture("gui/icons.png");
		glEnable(GL_BLEND);
		glBlendFunc2(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_COLOR);
		blit(screenWidth/2 - 8, screenHeight/2 - 8, 0, 0, 16, 16);
		glDisable(GL_BLEND);
	} else if(!bowEquipped) {
		const float tprogress = minecraft->gameMode->destroyProgress;
		const float alpha = Mth::clamp(minecraft->inputHolder->alpha, 0.0f, 1.0f);

		const float radius = _feedbackRadius;
		const float radiusInner = _feedbackRadiusInner;
		if (radius <= 0) return; // not yet configured

		const int steps = 24;
		const float fstep = Mth::TWO_PI / steps;

		if (tprogress <= 0 && minecraft->inputHolder->alpha >= 0) {
			glDisable2(GL_TEXTURE_2D);
			glEnable2(GL_BLEND);
			glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			if (minecraft->hitResult.isHit())
				glColor4f2(1, 1, 1, 0.8f * alpha);
			else
				glColor4f2(1, 1, 1, Mth::Min(0.4f, alpha*0.4f));

			const float x = InvGuiScale * minecraft->inputHolder->mousex;
			const float y = InvGuiScale * minecraft->inputHolder->mousey;
			glTranslatef2(x, y, 0);
			{
				Tesselator& t = Tesselator::instance;
				t.begin();
				for (int i = 0; i < steps; ++i) {
					float a0 = i * fstep;
					float a1 = a0 + fstep;
					float c0 = Mth::cos(a0), s0 = Mth::sin(a0);
					float c1 = Mth::cos(a1), s1 = Mth::sin(a1);
					t.vertexUV(radiusInner*c0, radiusInner*s0, 0, 0, 1);
					t.vertexUV(radiusInner*c1, radiusInner*s1, 0, 1, 1);
					t.vertexUV(radius*c1, radius*s1, 0, 1, 0);
					t.vertexUV(radius*c0, radius*s0, 0, 0, 0);
				}
				t.draw();
			}
			glTranslatef2(-x, -y, 0);

			glEnable2(GL_TEXTURE_2D);
			glDisable(GL_BLEND);
		} else if (tprogress > 0) {
			const float oProgress = minecraft->gameMode->oDestroyProgress;
			const float progress = 0.5f * (oProgress + (tprogress - oProgress) * a);

			glDisable2(GL_TEXTURE_2D);
			glColor4f2(1, 1, 1, 0.8f * alpha);
			glEnable(GL_BLEND);
			glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

			const float x = InvGuiScale * minecraft->inputHolder->mousex;
			const float y = InvGuiScale * minecraft->inputHolder->mousey;
			glPushMatrix2();
			glTranslatef2(x, y, 0);
			{
				Tesselator& t = Tesselator::instance;
				// Outer ring
				t.begin();
				for (int i = 0; i < steps; ++i) {
					float a0 = i * fstep;
					float a1 = a0 + fstep;
					float c0 = Mth::cos(a0), s0 = Mth::sin(a0);
					float c1 = Mth::cos(a1), s1 = Mth::sin(a1);
					t.vertexUV(radiusInner*c0, radiusInner*s0, 0, 0, 1);
					t.vertexUV(radiusInner*c1, radiusInner*s1, 0, 1, 1);
					t.vertexUV(radius*c1, radius*s1, 0, 1, 0);
					t.vertexUV(radius*c0, radius*s0, 0, 0, 0);
				}
				t.draw();
			}
			glScalef2(0.5f + progress, 0.5f + progress, 1);
			glColor4f2(1, 1, 1, 1);
			glBlendFunc2(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_COLOR);
			{
				Tesselator& t = Tesselator::instance;
				// Inner disc as explicit triangles (no GL_TRIANGLE_FAN)
				t.begin();
				for (int i = 0; i < steps; ++i) {
					float a0 = -i * fstep;
					float a1 = -(i + 1) * fstep;
					float c0 = Mth::cos(a0), s0 = Mth::sin(a0);
					float c1 = Mth::cos(a1), s1 = Mth::sin(a1);
					// Two triangles forming a "pizza slice" from center
					t.vertexUV(0, 0, 0, 0, 0);
					t.vertexUV(radiusInner*c0, radiusInner*s0, 0, 0, 0);
					t.vertexUV(radiusInner*c1, radiusInner*s1, 0, 0, 0);
					t.vertexUV(0, 0, 0, 0, 0);  // degenerate quad, 4th vertex = center
				}
				t.draw();
			}
			glPopMatrix2();

			glDisable(GL_BLEND);
			glEnable2(GL_TEXTURE_2D);
		}
	}
}

// PC: the hearts, armour, hunger and air sit over the hotbar, as in Java
// (hearts and armour on the left, hunger and air on the right, the
// experience bar between them and the hotbar). Phones keep them up top.
static bool javaHud()
{
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	return true;
#else
	return false;
#endif
}

void Gui::hudArea(int& left, int& right, int& rowY) {
	int xBase, yBase;
	getSlotPos(0, xBase, yBase);
	left = xBase;
	right = xBase + getNumSlots() * 20 + 2;
	rowY = yBase - 17;   // (the experience bar's under it)
}

// The experience bar over the hotbar, and the level over that (PC)
void Gui::renderExperience() {
	if (!javaHud()) return;
	Player* p = minecraft->player;
	int left, right, rowY;
	hudArea(left, right, rowY);
	const int y = rowY + 10;
	const int w = right - left;
	fill(left, y, right, y + 5, 0xff000000);
	fill(left + 1, y + 1, right - 1, y + 4, 0xff2a3a10);
	const int filled = (int)((w - 2) * p->experienceProgress);
	if (filled > 0) {
		fill(left + 1, y + 1, left + 1 + filled, y + 4, 0xff7ee020);
		fill(left + 1, y + 1, left + 1 + filled, y + 2, 0xffb8ff60);
	}
	if (p->experienceLevel > 0) {
		char buf[16];
		sprintf(buf, "%d", p->experienceLevel);
		Font* font = minecraft->font;
		const int tx = (left + right) / 2 - font->width(buf) / 2, ty = y - 8;
		font->draw(buf, (float)tx + 1, (float)ty, 0xff000000);
		font->draw(buf, (float)tx - 1, (float)ty, 0xff000000);
		font->draw(buf, (float)tx, (float)ty + 1, 0xff000000);
		font->draw(buf, (float)tx, (float)ty - 1, 0xff000000);
		font->draw(buf, (float)tx, (float)ty, 0xff80ff20);
	}
}

void Gui::renderHearts() {
	bool blink = (minecraft->player->invulnerableTime / 3) % 2 == 1;
	if (minecraft->player->invulnerableTime < 10) blink = false;
	int h = minecraft->player->health;
	int oh = minecraft->player->lastHealth;
	random.setSeed(tickCount * 312871);

	int xx = 2;//screenWidth / 2 - getNumSlots() * 10;
	int rowY = 2, armorX = xx + 80 + 4, armorY = 2;
	if (javaHud()) {
		int right;
		hudArea(xx, right, rowY);
		armorX = xx;
		armorY = rowY - 10;
	}

	int armor = minecraft->player->getArmorValue();
	for (int i = 0; i < Player::MAX_HEALTH / 2; i++) {
		int yo = rowY;
		int ip2 = i + i + 1;

		if (armor > 0) {
		    int xo = armorX + i * 8;
		    int yo = armorY;
		    if (ip2 < armor) blit(xo, yo, 16 + 2 * 9, 9 * 1, 9, 9);
		    else if (ip2 == armor) blit(xo, yo, 16 + 4 * 9, 9 * 1, 9, 9);
		    else if (ip2 > armor) blit(xo, yo, 16 + 0 * 9, 9 * 1, 9, 9);
		}

		int bg = 0;
		if (blink) bg = 1;
		int xo = xx + i * 8;
		if (h <= 4) {
			yo = yo + random.nextInt(2) - 1;
		}
		blit(xo, yo, 16 + bg * 9, 9 * 0, 9, 9);
		if (blink) {
			if (ip2 < oh) blit(xo, yo, 16 + 6 * 9, 9 * 0, 9, 9);
			else if (ip2 == oh) blit(xo, yo, 16 + 7 * 9, 9 * 0, 9, 9);
		}
		if (ip2 < h) blit(xo, yo, 16 + 4 * 9, 9 * 0, 9, 9);
		else if (ip2 == h) blit(xo, yo, 16 + 5 * 9, 9 * 0, 9, 9);
	}
}

void Gui::renderBubbles() {
	if (minecraft->player->isUnderLiquid(Material::water)) {
		int yo = 12;
		int left = 0, right = 0, rowY = 0;
		if (javaHud()) { hudArea(left, right, rowY); yo = rowY - 10; }
		int count = (int) std::ceil((minecraft->player->airSupply - 2) * 10.0f / Player::TOTAL_AIR_SUPPLY);
		int extra = (int) std::ceil((minecraft->player->airSupply) * 10.0f / Player::TOTAL_AIR_SUPPLY) - count;
		for (int i = 0; i < count + extra; i++) {
			int xo = javaHud() ? right - (i + 1) * 8 - 1 : i * 8 + 2;
			if (i < count) blit(xo, yo, 16, 9 * 2, 9, 9);
			else blit(xo, yo, 16 + 9, 9 * 2, 9, 9);
		}
	}
}

void Gui::renderHunger() {
    int hunger = minecraft->player->foodData.getHunger();
    // Like Java Edition, the bar shakes once saturation has run out (food
    // will start dropping), faster the emptier it is.
    bool shake = minecraft->player->foodData.getSaturation() <= 0
        && !minecraft->player->abilities.instabuild;
    int screenWidth = (int)(minecraft->width * InvGuiScale);

    // (same row as the hearts)
    // Right-anchor: start from right edge of screen area, go left
    int rightEdge = screenWidth - 2;
    int rowY = 2;
    if (javaHud()) {
        int left;
        hudArea(left, rightEdge, rowY);
        rightEdge -= 1;
    }

    for (int i = 0; i < 10; i++) {
        int xo = rightEdge - (i + 1) * 8;
        int yo = rowY;
        if (shake && tickCount % (hunger * 3 + 1) == 0)
            yo += random.nextInt(3) - 1;

        // Empty background - paint at (0,18) in your atlas
        blit(xo, yo, 0, 18, 9, 9);

        // i = 0 is the rightmost shank: the bar empties from the left, like Java
        int hungerValue = i * 2;
		if (hungerValue + 2 <= hunger) {
			blit(xo, yo, 0, 48, 9, 9);  // full
		} else if (hungerValue + 1 <= hunger) {
			blit(xo, yo, 8, 48, 9, 9);  // half
		}
    }
}

static OffsetPosTranslator posTranslator;
void Gui::onLevelGenerated() {
	if (Level* level = minecraft->level) {
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
		// Java-style: real X/Z, and Y as Java counts it (the world's bottom
		// is -64, sea level 63, deepslate from 0 down)
		(void) level;
		posTranslator = OffsetPosTranslator(0.0f, (float)-LEVEL_Y_OFFSET, 0.0f);
#else
		Pos p = level->getSharedSpawnPos();
		posTranslator = OffsetPosTranslator((float)-p.x, (float)-p.y, (float)-p.z);
#endif
	}
}

// The ender dragon's health, under the version line, while you're in the End
// within 400 blocks of it.
void Gui::showAchievementToast(int index) {
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	if (index < 0 || index >= (int)Achievements::all().size()) return;
	toastIndex = index;
	toastTime = 100;
#endif
}

// Slides in from the top right, stays, slides back out
void Gui::renderToast() {
	if (toastTime <= 0 || toastIndex < 0) return;
	const Achievement& ac = Achievements::all()[toastIndex];
	Font* font = minecraft->font;
	const int sw = (int)(minecraft->width * InvGuiScale);
	const int w = 160, h = 32;
	const int age = 100 - toastTime;
	int slide = 0;
	if (age < 10) slide = (10 - age) * (h + 2) / 10;
	else if (toastTime < 10) slide = (10 - toastTime) * (h + 2) / 10;
	const int x = sw - w, y = -slide;
	glDisable2(GL_DEPTH_TEST);
	fill(x, y, x + w, y + h, 0xff202020);
	fill(x, y + h - 1, x + w, y + h, 0xff555555);
	fill(x, y, x + 1, y + h, 0xff555555);
	Tesselator& t = Tesselator::instance;
	t.beginOverride();
	font->draw("Achievement get!", x + 30, y + 7, 0xffffff00);
	font->draw(ac.name, x + 30, y + 18, 0xffffffff);
	t.endOverrideAndDraw();
	ItemInstance icon(ac.iconId, 1, ac.iconAux);
	glColor4f2(1, 1, 1, 1);
	ItemRenderer::renderGuiItem(font, minecraft->textures, &icon, (float)(x + 8), (float)(y + 8), true);
	glEnable2(GL_DEPTH_TEST);
	glColor4f2(1, 1, 1, 1);
}

void Gui::renderBossBar() {
	Level* level = minecraft->level;
	Player* player = minecraft->player;
	if (!level->dimension || level->dimension->id != Dimension::END) return;

	EnderDragon* dragon = NULL;
	for (unsigned i = 0; i < level->entities.size(); ++i) {
		Entity* e = level->entities[i];
		if (e->removed || e->getEntityTypeId() != MobTypes::EnderDragon) continue;
		if (e->distanceToSqr(player) > 400.0f * 400.0f) continue;
		dragon = (EnderDragon*)e;
		break;
	}
	if (!dragon) return;

	const int sw = (int)(minecraft->width * InvGuiScale);
	const int barW = 182, barH = 5;
	const int x0 = sw / 2 - barW / 2, y0 = 23;
	float frac = (float)dragon->health / (float)dragon->getMaxHealth();
	if (frac < 0) frac = 0;
	if (frac > 1) frac = 1;

	const std::string name = "Ender Dragon";
	Tesselator& t = Tesselator::instance;
	t.beginOverride();
	minecraft->font->drawShadow(name, sw / 2 - minecraft->font->width(name) / 2, 12, 0xffffff);
	t.endOverrideAndDraw();

	fill(x0 - 1, y0 - 1, x0 + barW + 1, y0 + barH + 1, 0xff000000);     // outline
	fill(x0, y0, x0 + barW, y0 + barH, 0xff3a1040);                     // empty part
	int filled = (int)(barW * frac + 0.5f);
	if (filled > 0) {
		fill(x0, y0, x0 + filled, y0 + barH, 0xffd21ed2);               // health
		fill(x0, y0, x0 + filled, y0 + 1, 0xfff070f0);                  // highlight
	}
	// notches every tenth, like Java's segmented bar
	for (int i = 1; i < 10; ++i)
		fill(x0 + barW * i / 10, y0 + 1, x0 + barW * i / 10 + 1, y0 + barH, 0x60000000);
	glColor4f2(1, 1, 1, 1);
}

void Gui::renderDebugInfo() {
	if (!minecraft->player)
		return;

	static char buf[256];
	float xx = minecraft->player->x;
	float yy = minecraft->player->y - minecraft->player->heightOffset;
	float zz = minecraft->player->z;
	posTranslator.to(xx, yy, zz);

	std::vector<std::string> lines;
	lines.reserve(8);
	lines.push_back(std::string("Cubex ") + Common::getGameVersionString());

	// Queried once and cached - glGetString(GL_VERSION) never changes for
	// the life of the GL context, and this runs every frame renderDebug is on.
	static std::string glVersionLine;
	if (glVersionLine.empty()) {
		const char* glVersion = (const char*) glGetString(GL_VERSION);
		glVersionLine = std::string("OpenGL: ") + (glVersion ? glVersion : "unknown");
	}
	lines.push_back(glVersionLine);

	sprintf(buf, "FPS: %d", minecraft->fps);
	lines.push_back(buf);

	sprintf(buf, "XYZ: %.2f / %.2f / %.2f", xx, yy, zz);
	lines.push_back(buf);

	int bx = Mth::floor(xx);
	int by = Mth::floor(yy);
	int bz = Mth::floor(zz);
	int cx = bx >> 4;
	int cz = bz >> 4;
	sprintf(buf, "Block: %d %d %d   Chunk: %d %d", bx, by, bz, cx, cz);
	lines.push_back(buf);

	if (minecraft->cameraTargetPlayer) {
		sprintf(buf, "Facing yaw/pitch: %.1f / %.1f", minecraft->cameraTargetPlayer->yRot, minecraft->cameraTargetPlayer->xRot);
		lines.push_back(buf);
	}

	if (minecraft->levelRenderer) {
		std::string s = minecraft->levelRenderer->gatherStats1();
		if (!s.empty() && s[s.size()-1] == '\n')
			s.erase(s.size()-1);
		lines.push_back(s);
	}

	if (minecraft->level && minecraft->level->getChunkSource()) {
		lines.push_back(minecraft->level->getChunkSource()->gatherStats());
	}

	Tesselator& t = Tesselator::instance;
	t.beginOverride();
	for (size_t i = 0; i < lines.size(); ++i)
		minecraft->font->drawShadow(lines[i], 2, 2 + (int)i * 12, 0xffffff);
	t.endOverrideAndDraw();
}

void Gui::renderSleepAnimation( const int screenWidth, const int screenHeight ) {
	int timer = minecraft->player->getSleepTimer();
	float amount = (float) timer / (float) Player::SLEEP_DURATION;
	if (amount > 1) {
		// waking up
		amount = 1.0f - ((float) (timer - Player::SLEEP_DURATION) / (float) Player::WAKE_UP_DURATION);
	}

	int color = (int) (220.0f * amount) << 24 | (0x101020);
	fill(0, 0, screenWidth, screenHeight, color);
}

void Gui::renderOnSelectItemNameText( const int screenWidth, Font* font, int ySlot ) {
	if(itemNameOverlayTime < 1.0f) {
		ItemInstance* item = minecraft->player->inventory->getSelected();
		if(item != NULL) {
			float x = float(screenWidth / 2 - font->width(item->getName()) / 2);
			float y = float(ySlot - 22);
			// (over the hearts and armour, when they're by the hotbar)
			if (javaHud() && minecraft->gameMode->canHurtPlayer()) y = float(ySlot - 44);
			int alpha = 255;
			if(itemNameOverlayTime > 0.75) {
				float time = 0.25f - (itemNameOverlayTime - 0.75f);
				float percentage = cubeSmoothStep(time *  4, 0.0f, 1.0f);
				alpha = int(percentage * 255);
			}
			if(alpha != 0)
				font->drawShadow(item->getName(), x, y, 0x00ffffff + (alpha << 24));
		}
	}
}

void Gui::renderChatMessages( const int screenHeight, unsigned int max, bool isChatting, Font* font ) {
	//        if (minecraft.screen instanceof ChatScreen) {
	//            max = 20;
	//            isChatting = true;
	//        }
	//
	//        glEnable(GL_BLEND);
	//        glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	//        glDisable(GL_ALPHA_TEST);
	//
	//        glPushMatrix2();
	//        glTranslatef2(0, screenHeight - 48, 0);
	//        // glScalef2(1.0f / ssc.scale, 1.0f / ssc.scale, 1);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	int baseY = screenHeight - 48;
	// Java's chat is 320 wide; less if the screen is narrower. Long messages
	// wrap (at spaces where they can) onto the lines above.
	const int screenW = (int)(minecraft->width * InvGuiScale);
	const int wrapW = Mth::Max(40, Mth::Min(320, screenW - 8));
	// (scrolled back: the newest lines are skipped)
	int skip = isChatting ? chatScroll : 0;
	unsigned int line = 0;   // lines drawn so far, from the bottom
	for (unsigned int i = 0; i < guiMessages.size() && line < max; i++) {
		if (guiMessages.at(i).ticks < 20 * 10 || isChatting) {
			float t = guiMessages.at(i).ticks / (20 * 10.0f);
			t = 1 - t;
			t = t * 10;
			if (t < 0) t = 0;
			if (t > 1) t = 1;
			t = t * t;
			int alpha = (int) (255 * t);
			if (isChatting) alpha = 255;

			// split into lines that fit
			std::vector<std::string> lines;
			std::string rest = guiMessages.at(i).message;
			while (!rest.empty()) {
				if (font->width(rest) <= wrapW) { lines.push_back(rest); break; }
				size_t fit = 1;
				while (fit < rest.size() && font->width(rest.substr(0, fit + 1)) <= wrapW) ++fit;
				size_t cut = rest.rfind(' ', fit);
				if (cut == std::string::npos || cut == 0) cut = fit;   // (one long word)
				lines.push_back(rest.substr(0, cut));
				rest = rest.substr(cut);
				while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
			}

			if (alpha > 0) {
				const float x = 2;
				// (the message's last line lowest)
				for (int l = (int)lines.size() - 1; l >= 0 && line < max; --l, ++line) {
					if (skip > 0) { --skip; --line; continue; }
					const float y = (float)(baseY - (int)line * 9);
					this->fill(x, y - 1, x + wrapW + 4, y + 8, (alpha / 2) << 24);
					glEnable(GL_BLEND);
					font->drawShadow(lines[l], x + 1, y, 0xffffff + (alpha << 24));
				}
			}
		}
	}
}

void Gui::renderPlayerList(const int screenWidth, const int screenHeight, Font* font) {
	if (!minecraft->level)
		return;

	const PlayerList& players = minecraft->level->players;
	if (players.empty())
		return;

	int maxWidth = font->width("Players Online");
	for (unsigned int i = 0; i < players.size(); ++i) {
		const int nameWidth = font->width(players[i]->name);
		if (nameWidth > maxWidth)
			maxWidth = nameWidth;
	}

	const int boxWidth = maxWidth + 16;
	const int boxHeight = 14 + (int)players.size() * 10;
	const int left = screenWidth / 2 - boxWidth / 2;
	const int top = 8;
	fill(left, top, left + boxWidth, top + boxHeight, 0xa0000000);
	font->drawShadow("Players Online", (float)(screenWidth / 2 - font->width("Players Online") / 2), (float)(top + 4), 0xffffffff);
	for (unsigned int i = 0; i < players.size(); ++i) {
		const unsigned int color = players[i] == minecraft->player ? 0xfff6d36b : 0xffffffff;
		font->drawShadow(players[i]->name, (float)(screenWidth / 2 - font->width(players[i]->name) / 2), (float)(top + 16 + i * 10), color);
	}
}

void Gui::renderToolBar( float a, int ySlot, const int screenWidth ) {
	glColor4f2(1, 1, 1, .5);
	minecraft->textures->loadAndBindTexture("gui/gui.png");

	Inventory* inventory = minecraft->player->inventory;

	int xBase, yBase;
	getSlotPos(0, xBase, yBase);
	const float baseItemX = (float)xBase + 3;
	const int slotsWidth = 20 * getNumSlots();
	// Left + right side of the selection bar
	blit(xBase, yBase, 0, 0, slotsWidth, 22);
	blit(xBase + slotsWidth, yBase, 180, 0, 2, 22);

	if (_currentDropSlot >= 0 && inventory->getItem(_currentDropSlot)) {
		int x = xBase + 3 +  _currentDropSlot * 20;
		int color = 0x8000ff00;
		int yy = (int)(17.0f * (_currentDropTicks + a) / DropTicks);

		if (_currentDropTicks >= 3) {
			glColor4f2(0, 1, 0, 0.5f);
		}
		fill(x, ySlot+16-yy, x+16, ySlot+16, color);
	}
	blit(xBase-1 + 20*inventory->selected, yBase - 1, 0, 22, 24, 22);
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	// the off hand's slot, left of the hotbar (only while it holds something)
	const bool showOffhand = minecraft->player->hasOffhand();
	const int offX = xBase - 29;
	if (showOffhand) {
		blit(offX, yBase, 0, 0, 21, 22);
		blit(offX + 21, yBase, 180, 0, 2, 22);
	}
#endif
	glColor4f2(1, 1, 1, 1);

	// Flash a slot background
	if (_flashSlotId >= 0) {
		const float since = getTimeS() - _flashSlotStartTime;
		if (since > 0.2f) _flashSlotId = -1;
		else {
			int x = screenWidth / 2 - getNumSlots() * 10 + _flashSlotId * 20 + 2;
			int color = 0xffffff + (((int)(/*0x80 * since +*/ 0x51 - 0x50 * Mth::cos(10 * 6.28f * since))) << 24);
			//LOGI("Color: %.8x\n", color);
			fill(x, ySlot, x+16, ySlot+16, color);
		}
	}
	glColor4f2(1, 1, 1, 1);

	//static Stopwatch w;
	//w.start();

	Tesselator& t = Tesselator::instance;
	t.beginOverride();

	float x = baseItemX;
	for (int i = 0; i < getNumItemSlots(); i++) {
		renderSlot(i, (int)x, ySlot, a);
		x += 20;
	}
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	if (showOffhand)
		ItemRenderer::renderGuiItem(minecraft->font, minecraft->textures, &minecraft->player->offhand, (float)(offX + 3), (float)ySlot, true);
#endif
	_inventoryNeedsUpdate = false;
	//_inventoryRc = t.end(_inventoryRc.vboId);

	//drawArrayVTC(_inventoryRc.vboId, _inventoryRc.vertexCount);

	//renderSlotWatch.stop();
	//renderSlotWatch.printEvery(100, "Render slots:");

	//int x = screenWidth / 2 + getNumSlots() * 10 + (getNumSlots()-1) * 20 + 2;
	if (hasMoreButton())
		blit(screenWidth / 2 + 10 * getNumSlots() - 20 + 4, ySlot + 6, 242, 252, 14, 4, 14, 4);

	minecraft->textures->loadAndBindTexture("gui/gui_blocks.png");
	t.endOverrideAndDraw();

	// Render damaged items (@todo: investigate if it's faster by drawing in same batch)
	glDisable2(GL_DEPTH_TEST);
	glDisable2(GL_TEXTURE_2D);
	t.beginOverride();
	x = baseItemX;
	for (int i = 0; i < getNumItemSlots(); i++) {
		ItemRenderer::renderGuiItemDecorations(minecraft->player->inventory->getItem(i), x, (float)ySlot);
		x += 20;
	}
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	if (showOffhand)
		ItemRenderer::renderGuiItemDecorations(&minecraft->player->offhand, (float)(offX + 3), (float)ySlot);
#endif
	t.endOverrideAndDraw();
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_TEXTURE_2D);

	//w.stop();
	//w.printEvery(100, "gui-slots");

	// Draw count
	//Tesselator& t = Tesselator::instance
	minecraft->textures->loadAndBindTexture("font/default8.png");
	glPushMatrix2();
	glScalef2(InvGuiScale + InvGuiScale, InvGuiScale + InvGuiScale, 1);
	const float k = 0.5f * GuiScale;

	if (minecraft->gameMode->isSurvivalType()) {
		x = baseItemX;
		for (int i = 0; i < getNumItemSlots(); i++) {
			ItemInstance* item = minecraft->player->inventory->getItem(i);
			if (item && item->count >= 0)
				renderSlotText(item, k*x, k*ySlot + 1, true, true);
			x += 20;
		}
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
		if (showOffhand)
			renderSlotText(&minecraft->player->offhand, k*(offX + 3), k*ySlot + 1, true, true);
#endif
	}
	glPopMatrix2();
}
