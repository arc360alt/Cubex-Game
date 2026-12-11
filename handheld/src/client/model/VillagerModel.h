#ifndef NET_MINECRAFT_CLIENT_MODEL__VillagerModel_H__
#define NET_MINECRAFT_CLIENT_MODEL__VillagerModel_H__

// A villager: a head with a little nose, a long robe, arms at its sides
// and short legs under the robe. (64x64 texture: head 0,0; nose 32,0;
// robe 0,16; arm 28,16; leg 40,16)

#include "Model.h"
#include "geom/ModelPart.h"
#include "../../util/Mth.h"

class VillagerModel : public Model
{
public:
	ModelPart head, nose, robe, arm0, arm1, leg0, leg1;

	VillagerModel() {
		texWidth = 64;
		texHeight = 64;
		head = ModelPart(0, 0);   head.setModel(this); head.addBox(-4, -8, -4, 8, 8, 8, 0);  head.setPos(0, 0, 0);
		nose = ModelPart(32, 0);  nose.setModel(this); nose.addBox(-1, -4, -6, 2, 3, 2, 0); nose.setPos(0, 0, 0);
		robe = ModelPart(0, 16);  robe.setModel(this); robe.addBox(-4, 0, -3, 8, 18, 6, 0); robe.setPos(0, 0, 0);
		arm0 = ModelPart(28, 16); arm0.setModel(this); arm0.addBox(-2, -1, -1.5f, 3, 12, 3, 0); arm0.setPos(-5, 2, 0);
		arm1 = ModelPart(28, 16); arm1.setModel(this); arm1.mirror = true; arm1.addBox(-1, -1, -1.5f, 3, 12, 3, 0); arm1.setPos(5, 2, 0);
		leg0 = ModelPart(40, 16); leg0.setModel(this); leg0.addBox(-1.5f, 0, -1.5f, 3, 6, 3, 0); leg0.setPos(-2, 18, 0);
		leg1 = ModelPart(40, 16); leg1.setModel(this); leg1.mirror = true; leg1.addBox(-1.5f, 0, -1.5f, 3, 6, 3, 0); leg1.setPos(2, 18, 0);
	}

	void render(Entity* e, float time, float r, float bob, float yRot, float xRot, float scale) {
		setupAnim(time, r, bob, yRot, xRot, scale);
		head.render(scale); nose.render(scale); robe.render(scale);
		arm0.render(scale); arm1.render(scale); leg0.render(scale); leg1.render(scale);
	}

	void setupAnim(float time, float r, float bob, float yRot, float xRot, float scale) {
		head.yRot = nose.yRot = yRot / (180 / Mth::PI);
		head.xRot = nose.xRot = xRot / (180 / Mth::PI);
		const float swing = Mth::cos(time * 0.6662f) * 1.0f * r;
		leg0.xRot = swing;
		leg1.xRot = -swing;
		arm0.xRot = -swing * 0.6f;
		arm1.xRot = swing * 0.6f;
		arm0.zRot = Mth::cos(bob * 0.09f) * 0.03f + 0.03f;
		arm1.zRot = -arm0.zRot;
	}
};

#endif /*NET_MINECRAFT_CLIENT_MODEL__VillagerModel_H__*/
