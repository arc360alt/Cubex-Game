#ifndef NET_MINECRAFT_CLIENT_RENDERER_ENTITY__EndermanRenderer_H__
#define NET_MINECRAFT_CLIENT_RENDERER_ENTITY__EndermanRenderer_H__

// The enderman, and the block it's carrying held out in front of it.

#include "MobRenderer.h"
#include "EntityRenderDispatcher.h"
#include "../ItemInHandRenderer.h"
#include "../gles.h"
#include "../../model/EndermanModel.h"
#include "../../../world/entity/monster/Enderman.h"
#include "../../../world/item/ItemInstance.h"

class EndermanRenderer : public MobRenderer
{
	typedef MobRenderer super;
	EndermanModel* enderModel;
public:
	EndermanRenderer() : super(enderModel = new EndermanModel(), 0.5f) {}

	void render(Entity* e, float x, float y, float z, float rot, float a) {
		Enderman* em = (Enderman*)e;
		enderModel->carrying = em->getCarryTile() > 0;
		enderModel->angry = em->isAngry();
		super::render(e, x, y, z, rot, a);
	}

	void additionalRendering(Mob* mob, float a) {
		Enderman* em = (Enderman*)mob;
		const int tile = em->getCarryTile();
		if (tile <= 0) return;
		ItemInstance item(tile, 1, em->getCarryData());
		glPushMatrix2();
		glTranslatef2(0.0f, 0.6875f - 1.0f, -0.75f);
		glRotatef2(20.0f, 1.0f, 0.0f, 0.0f);
		glRotatef2(45.0f, 0.0f, 1.0f, 0.0f);
		const float s = 0.5f;
		glScalef2(-s, -s, s);
		entityRenderDispatcher->itemInHandRenderer->renderItem(mob, &item);
		glPopMatrix2();
	}
};

#endif /*NET_MINECRAFT_CLIENT_RENDERER_ENTITY__EndermanRenderer_H__*/
