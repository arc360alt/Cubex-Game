#ifndef NET_MINECRAFT_CLIENT_RENDERER_TILEENTITY__EndCrystalRenderer_H__
#define NET_MINECRAFT_CLIENT_RENDERER_TILEENTITY__EndCrystalRenderer_H__

// Draws an end crystal block: a small base, and above it a glowing cube
// spinning and bobbing inside two glass cages, each turned at an angle.
// Texture: mob/endercrystal.png (64x32; glass cage at 0,0, core cube at
// 32,0, base at 0,16).

#include "TileEntityRenderer.h"
#include "../gles.h"
#include "../../model/geom/ModelPart.h"
#include "../../../world/level/Level.h"
#include "../../../world/level/tile/entity/TileEntity.h"
#include <cmath>

class EndCrystalRenderer: public TileEntityRenderer
{
public:
	EndCrystalRenderer()
	:	glass(0, 0), cube(32, 0), base(0, 16)
	{
		glass.setTexSize(64, 32);
		cube.setTexSize(64, 32);
		base.setTexSize(64, 32);
		glass.addBox(-4, -4, -4, 8, 8, 8);
		cube.addBox(-4, -4, -4, 8, 8, 8);
		base.addBox(-6, 0, -6, 12, 4, 12);
	}

	void onGraphicsReset() {
		glass.onGraphicsReset();
		cube.onGraphicsReset();
		base.onGraphicsReset();
	}

	void render(TileEntity* te, float x, float y, float z, float a) {
		// each crystal spins a little out of step with the others
		float t = (te->level ? (float)(te->level->getTime() % 72000) : 0.0f) + a + (te->x * 7 + te->z * 13);
		float rot = t * 3.0f;
		float bob = std::sin(t * 0.2f) / 2 + 0.5f;
		bob = bob * bob + bob;

		bindTexture("mob/endercrystal.png");
		glColor4f2(1, 1, 1, 1);   // they glow
		glDisable2(GL_CULL_FACE);
		glEnable2(GL_ALPHA_TEST);

		const float s = 1 / 16.0f;
		const float d = 0.70710677f;
		glPushMatrix2();
		glTranslatef2(x + 0.5f, y, z + 0.5f);
		base.render(s);

		glTranslatef2(0, 0.55f + bob * 0.08f, 0);
		glRotatef2(rot, 0, 1, 0);
		glRotatef2(60, d, 0, d);
		glass.render(s);

		const float inner = 0.875f;
		glScalef2(inner, inner, inner);
		glRotatef2(60, d, 0, d);
		glRotatef2(rot, 0, 1, 0);
		glass.render(s);

		glScalef2(inner, inner, inner);
		glRotatef2(60, d, 0, d);
		glRotatef2(rot, 0, 1, 0);
		cube.render(s);
		glPopMatrix2();

		glEnable2(GL_CULL_FACE);
	}

private:
	ModelPart glass, cube, base;
};

#endif /*NET_MINECRAFT_CLIENT_RENDERER_TILEENTITY__EndCrystalRenderer_H__*/
