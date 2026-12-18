#include "HumanoidMobRenderer.h"
#include "EntityRenderDispatcher.h"
#include "../ItemInHandRenderer.h"
#include "../TileRenderer.h"
#include "../../model/HumanoidModel.h"
#include "../../../world/level/tile/Tile.h"
#include "../../../world/entity/player/Player.h"
#include "../../../world/entity/player/Inventory.h"
#include "../../../world/item/ItemInstance.h"
#include "../../../world/item/Item.h"
#include "../../../world/item/BowItem.h"

HumanoidMobRenderer::HumanoidMobRenderer(HumanoidModel* humanoidModel, float shadow)
:	super(humanoidModel, shadow),
	humanoidModel(humanoidModel)
{
}

void HumanoidMobRenderer::renderHand() {
	humanoidModel->attackTime = 0;
	humanoidModel->setupAnim(0, 0, 0, 0, 0, 1 / 16.0f);

	glEnableClientState2(GL_VERTEX_ARRAY);
	glEnableClientState2(GL_TEXTURE_COORD_ARRAY);
	humanoidModel->arm0.render(1 / 16.0f);

	// Render the sleeve overlay (arm0Overlay) with alpha blending.
	// Only visible on 64x64 skins; skipped automatically via the visible flag.
	ModelPart& overlay = humanoidModel->arm0Overlay;
	ModelPart& base    = humanoidModel->arm0;
	if (overlay.visible) {
		overlay.x    = base.x;    overlay.y    = base.y;    overlay.z    = base.z;
		overlay.xRot = base.xRot; overlay.yRot = base.yRot; overlay.zRot = base.zRot;
		glEnable2(GL_BLEND);
		glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		overlay.render(1 / 16.0f);
		glDisable2(GL_BLEND);
	}

	glDisableClientState2(GL_VERTEX_ARRAY);
	glDisableClientState2(GL_TEXTURE_COORD_ARRAY);
}

void HumanoidMobRenderer::syncSkinIs64(bool is64) {
	humanoidModel->setSkinIs64(is64);
}

void HumanoidMobRenderer::additionalRendering(Mob* mob, float a) {
	// the right hand's item, then (a player's) the off hand's in the left
	for (int hand = 0; hand < 2; ++hand) {
	ItemInstance* item = mob->getCarriedItem();
	if (hand == 1) {
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
		item = (mob->isPlayer() && ((Player*)mob)->hasOffhand()) ? &((Player*)mob)->offhand : NULL;
#else
		item = NULL;
#endif
	}
	if (item != NULL && item->count > 0) {
		glPushMatrix2();
		if (hand == 0) {
			humanoidModel->arm0.translateTo(1 / 16.0f);
			glTranslatef2(-1.0f / 16.0f, 7.0f / 16.0f, 1.0f / 16.0f);
		} else {
			humanoidModel->arm1.translateTo(1 / 16.0f);
			glTranslatef2(1.0f / 16.0f, 7.0f / 16.0f, 1.0f / 16.0f);
		}

		if (item->id < 256 && TileRenderer::canRender(Tile::tiles[item->id]->getRenderShape())) {
			float s = 8.0f / 16.0f;
			glTranslatef2(0.0f, 3.0f / 16.0f, -5 / 16.0f);
			s *= 0.75f;
			glRotatef2(20.0f, 1.0f, 0.0f, 0.0f);
			glRotatef2(45.0f, 0.0f, 1.0f, 0.0f);
			glScalef2(s, -s, s);
		} else if (item->id == Item::bow->id) {
			const float s = 10.0f / 16.0f;
			glTranslatef2(0 / 16.0f, 2 / 16.0f, 5 / 16.0f);
			glRotatef2(-20, 0, 1, 0);
			glScalef2(s, -s, s);
			glRotatef2(-100, 1, 0, 0);
			glRotatef2(45, 0, 1, 0);
		} else if (Item::items[item->id]->isHandEquipped()) {
			float s = 10.0f / 16.0f;
			glTranslatef2(0.0f, 3.0f / 16.0f, 0.0f);
			glScalef2(s, -s, s);
			glRotatef2(-100.0f, 1.0f, 0.0f, 0.0f);
			glRotatef2(45.0f, 0.0f, 1.0f, 0.0f);
		} else {
			float s = 6 / 16.0f;
			glTranslatef2(+4 / 16.0f, +3 / 16.0f, -3 / 16.0f);
			glScalef2(s, s, s);
			glRotatef2(60.0f, 0.0f, 0.0f, 1.0f);
			glRotatef2(-90.0f, 1.0f, 0.0f, 0.0f);
			glRotatef2(20.0f, 0.0f, 0.0f, 1.0f);
		}
		entityRenderDispatcher->itemInHandRenderer->renderItem(mob, item);
		glPopMatrix2();
	}
	}
}

void HumanoidMobRenderer::render( Entity* mob_, float x, float y, float z, float rot, float a ) {
	Mob* mob = (Mob*)mob_;
	ItemInstance* carriedItem = mob->getCarriedItem();
	if(carriedItem != NULL)
		humanoidModel->holdingRightHand = true;

	humanoidModel->sneaking = mob->isSneaking();

	super::render(mob_, x, y, z, rot, a);
	humanoidModel->holdingRightHand = false;
}
