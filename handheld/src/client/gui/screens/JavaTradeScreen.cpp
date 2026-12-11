#include "JavaTradeScreen.h"
#include "../../renderer/entity/ItemRenderer.h"
#include "../../renderer/Tesselator.h"
#include "../../player/LocalPlayer.h"
#include "../../sound/SoundEngine.h"
#include "../../../world/level/Level.h"
#include "../../../world/item/Item.h"
#include "../../../world/entity/player/Inventory.h"
#include "../../../network/RakNetInstance.h"
#include "../../../network/packet/SendInventoryPacket.h"
#include <cstdio>

static const int ROW_H = 26;

JavaTradeScreen::JavaTradeScreen(Villager* villager)
:	villagerId(villager->entityId), bDone(0),
	panelX(0), panelY(0), panelW(0), panelH(0), hoverX(0), hoverY(0)
{
	offers = villager->getOffers();
	title = villager->getProfessionName();
}

JavaTradeScreen::~JavaTradeScreen()
{
	for (size_t i = 0; i < tradeButtons.size(); ++i) delete tradeButtons[i];
	delete bDone;
}

void JavaTradeScreen::init()
{
	for (size_t i = 0; i < offers.size(); ++i) {
		Button* b = new Button(10 + (int)i, "Trade");
		tradeButtons.push_back(b);
		buttons.push_back(b);
		tabButtons.push_back(b);
	}
	bDone = new Button(1, "Done");
	buttons.push_back(bDone);
	tabButtons.push_back(bDone);
	refresh();
}

void JavaTradeScreen::setupPositions()
{
	panelW = 220;
	panelH = 44 + (int)offers.size() * ROW_H + 40;
	panelX = (width - panelW) / 2;
	panelY = (height - panelH) / 2;
	if (panelY < 4) panelY = 4;
	for (size_t i = 0; i < tradeButtons.size(); ++i) {
		Button* b = tradeButtons[i];
		b->width = 50; b->height = 20;
		b->x = panelX + panelW - 58;
		b->y = panelY + 30 + (int)i * ROW_H + 2;
	}
	bDone->width = 100; bDone->height = 20;
	bDone->x = width / 2 - 50;
	bDone->y = panelY + panelH - 28;
}

void JavaTradeScreen::refresh()
{
	Player* p = minecraft->player;
	for (size_t i = 0; i < tradeButtons.size(); ++i)
		tradeButtons[i]->active = p && Villager::canAfford(p, offers[i]);
}

void JavaTradeScreen::tick()
{
	// walked off, or it's gone
	Entity* v = minecraft->level ? minecraft->level->getEntity(villagerId) : NULL;
	if (!v || !v->isAlive() || !minecraft->player || v->distanceToSqr(minecraft->player) > 8 * 8) {
		minecraft->setScreen(NULL);
		return;
	}
	refresh();
}

void JavaTradeScreen::drawItem(const ItemInstance& item, int x, int y)
{
	if (item.isNull()) return;
	glColor4f2(1, 1, 1, 1);
	ItemRenderer::renderGuiItem(minecraft->font, minecraft->textures, &item, (float)x, (float)y, true);
	if (item.count > 1) {
		char buf[8];
		sprintf(buf, "%d", item.count);
		Tesselator::instance.beginOverride();
		minecraft->font->drawShadow(buf, (float)(x + 17 - minecraft->font->width(buf)), (float)(y + 9), 0xffffffff);
		Tesselator::instance.endOverrideAndDraw();
	}
}

void JavaTradeScreen::render(int xm, int ym, float a)
{
	renderBackground();
	Font* font = minecraft->font;
	// the window
	fill(panelX, panelY, panelX + panelW, panelY + panelH, 0xffc6c6c6);
	fill(panelX, panelY, panelX + panelW, panelY + 1, 0xffffffff);
	fill(panelX, panelY, panelX + 1, panelY + panelH, 0xffffffff);
	fill(panelX, panelY + panelH - 1, panelX + panelW, panelY + panelH, 0xff555555);
	fill(panelX + panelW - 1, panelY, panelX + panelW, panelY + panelH, 0xff555555);
	font->draw(title, (float)(panelX + panelW / 2 - font->width(title) / 2), (float)(panelY + 8), 0xff404040);

	hover = "";
	for (size_t i = 0; i < offers.size(); ++i) {
		const TradeOffer& o = offers[i];
		const int y = panelY + 30 + (int)i * ROW_H;
		fill(panelX + 8, y, panelX + panelW - 64, y + 24, 0xff8b8b8b);
		fill(panelX + 9, y + 1, panelX + panelW - 65, y + 23, 0xff9f9f9f);
		const int x0 = panelX + 14;
		const int slots[3] = { x0, x0 + 24, x0 + 80 };
		const ItemInstance* items[3] = { &o.cost, &o.cost2, &o.result };
		// the arrow
		const int ax = x0 + 50, ay = y + 11;
		fill(ax, ay, ax + 18, ay + 2, 0xff555555);
		for (int k = 0; k < 4; ++k) fill(ax + 14 + k, ay - 3 + k, ax + 15 + k, ay + 5 - k, 0xff555555);
		for (int s = 0; s < 3; ++s) {
			if (items[s]->isNull()) continue;
			fill(slots[s] - 1, y + 3, slots[s] + 17, y + 21, 0xff8b8b8b);
			drawItem(*items[s], slots[s], y + 4);
			if (xm >= slots[s] && xm < slots[s] + 16 && ym >= y + 4 && ym < y + 20) {
				hover = items[s]->getName();
				hoverX = xm; hoverY = ym;
			}
		}
	}

	// emeralds on you
	if (minecraft->player && Item::emeraldGem) {
		int n = 0;
		Inventory* inv = minecraft->player->inventory;
		for (int i = 0; i < inv->getContainerSize(); ++i) {
			ItemInstance* it = inv->getItem(i);
			if (it && it->id == Item::emeraldGem->id) n += it->count;
		}
		char buf[48];
		sprintf(buf, "Your emeralds: %d", n);
		font->draw(buf, (float)(panelX + 10), (float)(panelY + panelH - 40), 0xff404040);
	}

	Screen::render(xm, ym, a);

	if (!hover.empty()) {
		const int w = font->width(hover);
		const int tx = hoverX + 10, ty = hoverY - 12;
		fill(tx - 3, ty - 3, tx + w + 3, ty + 11, 0xf0100010);
		font->drawShadow(hover, (float)tx, (float)ty, 0xffffffff);
	}
}

bool JavaTradeScreen::handleBackEvent(bool isDown)
{
	if (!isDown) minecraft->setScreen(NULL);
	return true;
}

void JavaTradeScreen::buttonClicked(Button* button)
{
	if (button == bDone) {
		minecraft->setScreen(NULL);
		return;
	}
	for (size_t i = 0; i < tradeButtons.size(); ++i) {
		if (button != tradeButtons[i]) continue;
		Player* p = minecraft->player;
		if (!p || !Villager::trade(p, offers[i])) return;
		p->inventory->relinkPinnedHotbar();
		minecraft->gui.inventoryUpdated();
		minecraft->soundEngine->playUI("random.pop", 0.5f, 1.2f);
		// online: the server keeps a copy of our inventory
		if (minecraft->isOnlineClient()) {
			SendInventoryPacket packet(minecraft->player, false);
			minecraft->raknetInstance->send(packet);
		}
		refresh();
		return;
	}
}
