#ifndef NET_MINECRAFT_CLIENT_RENDERER_ENTITY__ExperienceOrbRenderer_H__
#define NET_MINECRAFT_CLIENT_RENDERER_ENTITY__ExperienceOrbRenderer_H__

// An experience orb: a glowing green-yellow ball (drawn, not textured) that
// pulses; bigger orbs for more experience.

#include "EntityRenderer.h"
#include "EntityRenderDispatcher.h"
#include "../Tesselator.h"
#include "../gles.h"
#include "../../../world/entity/item/ExperienceOrb.h"
#include "../../../util/Mth.h"

class ExperienceOrbRenderer : public EntityRenderer
{
public:
	void render(Entity* e, float x, float y, float z, float rot, float a) {
		ExperienceOrb* orb = (ExperienceOrb*)e;
		const int v = orb->value;
		const float size = v >= 2477 ? 0.4f : v >= 307 ? 0.32f : v >= 37 ? 0.26f : v >= 7 ? 0.2f : 0.15f;
		const float t = (orb->tickCount + a) / 2;
		const float pulse = (Mth::sin(t) + 1) * 0.5f;

		glPushMatrix2();
		glTranslatef2(x, y + 0.1f, z);
		glRotatef2(180 - entityRenderDispatcher->playerRotY, 0, 1, 0);
		glRotatef2(-entityRenderDispatcher->playerRotX, 1, 0, 0);
		glDisable2(GL_TEXTURE_2D);
		glDisable2(GL_LIGHTING);
		glEnable2(GL_BLEND);
		glBlendFunc2(GL_SRC_ALPHA, GL_ONE);
		glDepthMask(GL_FALSE);
		Tesselator& tes = Tesselator::instance;
		tes.begin();
		// a soft halo, then a bright core (octagons)
		for (int layer = 0; layer < 2; ++layer) {
			const float r = layer == 0 ? size * 1.6f : size;
			const float g = layer == 0 ? 0.35f : 0.95f;
			const float cr = 0.5f + pulse * 0.5f, cg = 1.0f, cb = 0.1f + pulse * 0.1f;
			for (int i = 0; i < 8; ++i) {
				const float a0 = i * Mth::PI / 4, a1 = (i + 1) * Mth::PI / 4;
				tes.color(cr, cg, cb, g);
				tes.vertex(0, 0, 0);
				tes.vertex(Mth::cos(a0) * r, Mth::sin(a0) * r, 0);
				tes.color(cr * 0.6f, cg * 0.8f, cb, layer == 0 ? 0.0f : g * 0.6f);
				tes.vertex(Mth::cos(a1) * r, Mth::sin(a1) * r, 0);
				tes.vertex(Mth::cos(a1) * r, Mth::sin(a1) * r, 0);
			}
		}
		tes.draw();
		glDepthMask(GL_TRUE);
		glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glDisable2(GL_BLEND);
		glEnable2(GL_TEXTURE_2D);
		glPopMatrix2();
	}
};

#endif /*NET_MINECRAFT_CLIENT_RENDERER_ENTITY__ExperienceOrbRenderer_H__*/
