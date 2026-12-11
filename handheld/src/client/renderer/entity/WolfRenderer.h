#ifndef NET_MINECRAFT_CLIENT_RENDERER_ENTITY__WolfRenderer_H__
#define NET_MINECRAFT_CLIENT_RENDERER_ENTITY__WolfRenderer_H__

#include "MobRenderer.h"
#include "../../model/WolfModel.h"
#include "../../model/SquidModel.h"
#include "../../model/VillagerModel.h"
#include "../../../world/entity/animal/Wolf.h"
#include "../../../world/entity/animal/Squid.h"

class WolfRenderer : public MobRenderer
{
	typedef MobRenderer super;
	WolfModel* wolfModel;
public:
	WolfRenderer() : super(wolfModel = new WolfModel(), 0.5f) {}
	void render(Entity* e, float x, float y, float z, float rot, float a) {
		Wolf* w = (Wolf*)e;
		wolfModel->sitting = w->isSitting();
		wolfModel->tame = w->isTame();
		wolfModel->angry = w->isAngry();
		super::render(e, x, y, z, rot, a);
	}
};

class SquidRenderer : public MobRenderer
{
	typedef MobRenderer super;
	SquidModel* squidModel;
public:
	SquidRenderer() : super(squidModel = new SquidModel(), 0.7f) {}
	void render(Entity* e, float x, float y, float z, float rot, float a) {
		Squid* s = (Squid*)e;
		squidModel->tentacleAngle = s->oldTentacleAngle + (s->tentacleAngle - s->oldTentacleAngle) * a;
		super::render(e, x, y, z, rot, a);
	}
};

class VillagerRenderer : public MobRenderer
{
public:
	VillagerRenderer() : MobRenderer(new VillagerModel(), 0.5f) {}
};

#endif /*NET_MINECRAFT_CLIENT_RENDERER_ENTITY__WolfRenderer_H__*/
