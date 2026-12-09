#ifndef NET_MINECRAFT_CLIENT_MODEL__BlazeModel_H__
#define NET_MINECRAFT_CLIENT_MODEL__BlazeModel_H__

// Blaze: a head with three rings of four rods spinning around it.

#include "Model.h"
#include "geom/ModelPart.h"
#include "../../world/entity/Entity.h"
#include "../../util/Mth.h"

class BlazeModel: public Model
{
	typedef Model super;
public:
	static const int RODS = 12;
	ModelPart head;
	ModelPart rods[RODS];

	BlazeModel()
	:	head(0, 0)
	{
		head.setModel(this);
		head.addBox(-4, -4, -4, 8, 8, 8, 0);
		for (int i = 0; i < RODS; ++i) {
			rods[i] = ModelPart(0, 16);
			rods[i].setModel(this);
			rods[i].addBox(0.0f, 0.0f, 0.0f, 2, 8, 2, 0.0f);
		}
	}

	void render(Entity* entity, float time, float r, float bob, float yRot, float xRot, float scale) {
		setupAnim(time, r, bob, yRot, xRot, scale);
		head.render(scale);
		for (int i = 0; i < RODS; ++i) rods[i].render(scale);
	}

	void setupAnim(float time, float r, float bob, float yRot, float xRot, float scale) {
		float angle = bob * Mth::PI * -0.1f;
		for (int i = 0; i < 4; ++i, angle += 1) {
			rods[i].y = -2 + Mth::cos((i * 2 + bob) * 0.25f);
			rods[i].x = Mth::cos(angle) * 9.0f;
			rods[i].z = Mth::sin(angle) * 9.0f;
		}
		angle = Mth::PI / 4 + bob * Mth::PI * 0.03f;
		for (int i = 4; i < 8; ++i, angle += 1) {
			rods[i].y = 2 + Mth::cos((i * 2 + bob) * 0.25f);
			rods[i].x = Mth::cos(angle) * 7.0f;
			rods[i].z = Mth::sin(angle) * 7.0f;
		}
		angle = 0.47123894f + bob * Mth::PI * -0.05f;
		for (int i = 8; i < 12; ++i, angle += 1) {
			rods[i].y = 11 + Mth::cos((i * 1.5f + bob) * 0.5f);
			rods[i].x = Mth::cos(angle) * 5.0f;
			rods[i].z = Mth::sin(angle) * 5.0f;
		}
		head.yRot = yRot / (180 / Mth::PI);
		head.xRot = xRot / (180 / Mth::PI);
	}
};

#endif /*NET_MINECRAFT_CLIENT_MODEL__BlazeModel_H__*/
