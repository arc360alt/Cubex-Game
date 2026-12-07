#ifndef NET_MINECRAFT_CLIENT_MODEL__DragonModel_H__
#define NET_MINECRAFT_CLIENT_MODEL__DragonModel_H__

// The ender dragon, built like Java Edition's model so it fits the 256x256
// mob/enderdragon.png: a long body, a neck of five segments, a head with a
// moving jaw, two jointed wings, four legs, and a tail of twelve segments
// that follow the dragon's recent heading and height (EnderDragon::getLatencyPos).

#include "Model.h"
#include "geom/ModelPart.h"
#include "../renderer/gles.h"
#include "../../world/entity/monster/EnderDragon.h"
#include "../../util/Mth.h"
#include <cmath>

class DragonModel: public Model
{
	typedef Model super;
public:
	DragonModel()
	:	a(0)
	{
		texWidth = 256;
		texHeight = 256;
		const float zo = -16;

		head = part();
		head->texOffs(176, 44).addBox(-6, -1, -8 + zo, 12, 5, 16);
		head->texOffs(112, 30).addBox(-8, -8, 6 + zo, 16, 16, 16);
		head->mirror = true;
		head->texOffs(0, 0).addBox(-1 - 4, -12, 12 + zo, 2, 4, 6);
		head->texOffs(112, 0).addBox(-1 - 4, -3, -6 + zo, 2, 2, 4);
		head->mirror = false;
		head->texOffs(0, 0).addBox(-1 + 4, -12, 12 + zo, 2, 4, 6);
		head->texOffs(112, 0).addBox(-1 + 4, -3, -6 + zo, 2, 2, 4);

		jaw = part();
		jaw->setPos(0, 4, 8 + zo);
		jaw->texOffs(176, 65).addBox(-6, 0, -16, 12, 4, 16);
		head->addChild(jaw);

		neck = part();
		neck->texOffs(192, 104).addBox(-5, -5, -5, 10, 10, 10);
		neck->texOffs(48, 0).addBox(-1, -9, -5 + 2, 2, 4, 6);

		body = part();
		body->setPos(0, 4, 8);
		body->texOffs(0, 0).addBox(-12, 0, -16, 24, 24, 64);
		for (int i = 0; i < 3; ++i)
			body->texOffs(220, 53).addBox(-1, -6, -10 + 20 * i, 2, 6, 12);

		wing = part();
		wing->setPos(-12, 5, 2);
		wing->texOffs(112, 88).addBox(-56, -4, -4, 56, 8, 8);
		wing->texOffs(-56, 88).addBox(-56, 0, 2, 56, 0, 56);
		wingTip = part();
		wingTip->setPos(-56, 0, 0);
		wingTip->texOffs(112, 136).addBox(-56, -2, -2, 56, 4, 4);
		wingTip->texOffs(-56, 144).addBox(-56, 0, 2, 56, 0, 56);
		wing->addChild(wingTip);

		frontLeg = part();
		frontLeg->setPos(-12, 20, 2);
		frontLeg->texOffs(112, 104).addBox(-4, -4, -4, 8, 24, 8);
		frontLegTip = part();
		frontLegTip->setPos(0, 20, -1);
		frontLegTip->texOffs(226, 138).addBox(-3, -1, -3, 6, 24, 6);
		frontLeg->addChild(frontLegTip);
		frontFoot = part();
		frontFoot->setPos(0, 23, 0);
		frontFoot->texOffs(144, 104).addBox(-4, 0, -12, 8, 4, 16);
		frontLegTip->addChild(frontFoot);

		rearLeg = part();
		rearLeg->setPos(-16, 16, 42);
		rearLeg->texOffs(0, 0).addBox(-8, -4, -8, 16, 32, 16);
		rearLegTip = part();
		rearLegTip->setPos(0, 32, -4);
		rearLegTip->texOffs(196, 0).addBox(-6, -2, 0, 12, 32, 12);
		rearLeg->addChild(rearLegTip);
		rearFoot = part();
		rearFoot->setPos(0, 31, 4);
		rearFoot->texOffs(112, 0).addBox(-9, 0, -20, 18, 6, 24);
		rearLegTip->addChild(rearFoot);
	}

	~DragonModel() {
		for (unsigned i = 0; i < owned.size(); ++i) delete owned[i];
	}

	void prepareMobModel(Mob* mob, float time, float r, float a) { this->a = a; }

	void render(Entity* entity, float time, float r, float bob, float yRot, float xRot, float scale) {
		EnderDragon* dragon = (EnderDragon*)entity;
		glPushMatrix2();

		float ttt = dragon->oFlapTime + (dragon->flapTime - dragon->oFlapTime) * a;
		jaw->xRot = (std::sin(ttt * Mth::PI * 2) + 1) * 0.2f;

		float yy = std::sin(ttt * Mth::PI * 2 - 1) + 1;
		yy = (yy * yy + yy * 2) * 0.05f;

		glTranslatef2(0, yy - 2.0f, -3);
		glRotatef2(yy * 2, 1, 0, 0);

		float start[2], p[2], q[2];
		dragon->getLatencyPos(6, a, start);
		const float rotScale = 1.5f;
		dragon->getLatencyPos(5, a, p);
		dragon->getLatencyPos(10, a, q);
		float rot = wrap(p[0] - q[0]);
		float rot2 = wrap(p[0] + rot / 2);

		// neck
		float yo = 20, zo = -12, ax = 1.5f;
		float roff = ttt * Mth::PI * 2;
		for (int i = 0; i < 5; i++) {
			dragon->getLatencyPos(5 - i, a, p);
			float rr = std::cos(i * 0.45f + roff) * 0.15f;
			neck->yRot = wrap(p[0] - start[0]) * Mth::DEGRAD * rotScale;
			neck->xRot = rr + (p[1] - start[1]) * Mth::DEGRAD * rotScale * 5;
			neck->zRot = -wrap(p[0] - rot2) * Mth::DEGRAD * rotScale;
			neck->y = yo; neck->z = zo; neck->x = ax;
			yo += std::sin(neck->xRot) * 10;
			zo -= std::cos(neck->yRot) * std::cos(neck->xRot) * 10;
			ax -= std::sin(neck->yRot) * std::cos(neck->xRot) * 10;
			neck->render(scale);
		}

		// head
		head->y = yo; head->z = zo; head->x = ax;
		dragon->getLatencyPos(0, a, p);
		head->yRot = wrap(p[0] - start[0]) * Mth::DEGRAD;
		head->zRot = -wrap(p[0] - rot2) * Mth::DEGRAD;
		head->render(scale);

		// body, wings and legs, leaning into turns
		glPushMatrix2();
		glTranslatef2(0, 1, 0);
		glRotatef2(-rot * rotScale, 0, 0, 1);
		glTranslatef2(0, -1, 0);
		body->zRot = 0;
		body->render(scale);

		float flap = ttt * Mth::PI * 2;
		for (int i = 0; i < 2; i++) {
			wing->xRot = 0.125f - std::cos(flap) * 0.2f;
			wing->yRot = 0.25f;
			wing->zRot = (std::sin(flap) + 0.125f) * 0.8f;
			wingTip->zRot = -(std::sin(flap + 2.0f) + 0.5f) * 0.75f;

			rearLeg->xRot = 1.0f + yy * 0.1f;
			rearLegTip->xRot = 0.5f + yy * 0.1f;
			rearFoot->xRot = 0.75f + yy * 0.1f;

			frontLeg->xRot = 1.3f + yy * 0.1f;
			frontLegTip->xRot = -0.5f - yy * 0.1f;
			frontFoot->xRot = 0.75f + yy * 0.1f;
			wing->render(scale);
			frontLeg->render(scale);
			rearLeg->render(scale);
			glScalef2(-1, 1, 1);   // the other side
		}
		glPopMatrix2();

		// tail
		float rrr = 0;
		yo = 10; zo = 60; ax = 0;
		dragon->getLatencyPos(11, a, start);
		for (int i = 0; i < 12; i++) {
			dragon->getLatencyPos(12 + i, a, p);
			rrr += std::sin(i * 0.45f + roff) * 0.05f;
			neck->yRot = (wrap(p[0] - start[0]) * rotScale + 180) * Mth::DEGRAD;
			neck->xRot = rrr + (p[1] - start[1]) * Mth::DEGRAD * rotScale * 5;
			neck->zRot = wrap(p[0] - rot2) * Mth::DEGRAD * rotScale;
			neck->y = yo; neck->z = zo; neck->x = ax;
			yo += std::sin(neck->xRot) * 10;
			zo -= std::cos(neck->yRot) * std::cos(neck->xRot) * 10;
			ax -= std::sin(neck->yRot) * std::cos(neck->xRot) * 10;
			neck->render(scale);
		}
		glPopMatrix2();
	}

private:
	ModelPart* part() {
		ModelPart* p = new ModelPart(0, 0);
		p->setModel(this);
		owned.push_back(p);
		return p;
	}
	static float wrap(float d) {
		while (d >= 180) d -= 360;
		while (d < -180) d += 360;
		return d;
	}

	float a;
	std::vector<ModelPart*> owned;
	ModelPart *head, *jaw, *neck, *body, *wing, *wingTip;
	ModelPart *frontLeg, *frontLegTip, *frontFoot, *rearLeg, *rearLegTip, *rearFoot;
};

#endif /*NET_MINECRAFT_CLIENT_MODEL__DragonModel_H__*/
