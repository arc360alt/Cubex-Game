#ifndef NET_MINECRAFT_CLIENT_RENDERER_ENTITY__DragonRenderer_H__
#define NET_MINECRAFT_CLIENT_RENDERER_ENTITY__DragonRenderer_H__

// Draws the ender dragon (DragonModel), turned and tilted by where it was
// heading a few ticks ago so the body swings smoothly through turns.

#include "MobRenderer.h"
#include "../gles.h"
#include "../../model/DragonModel.h"
#include "../../../world/entity/monster/EnderDragon.h"
#include "../../../util/Mth.h"

class DragonRenderer: public MobRenderer
{
	typedef MobRenderer super;
public:
	DragonRenderer()
	:	super(new DragonModel(), 0.5f)
	{}

	void setupRotations(Entity* mob, float bob, float bodyRot, float a) {
		EnderDragon* dragon = (EnderDragon*)mob;
		float p[2], q[2];
		dragon->getLatencyPos(7, a, p);
		float yr = p[0];
		dragon->getLatencyPos(5, a, p);
		dragon->getLatencyPos(10, a, q);
		glRotatef2(-yr, 0, 1, 0);
		glRotatef2((p[1] - q[1]) * 10, 1, 0, 0);
		glTranslatef2(0, 0, 1);
		if (dragon->deathTime > 0) {
			float fall = (dragon->deathTime + a - 1) / 20.0f * 1.6f;
			fall = Mth::sqrt(fall);
			if (fall > 1) fall = 1;
			glRotatef2(fall * getFlipDegrees(dragon), 0, 0, 1);
		}
	}
};

#endif /*NET_MINECRAFT_CLIENT_RENDERER_ENTITY__DragonRenderer_H__*/
