#ifndef NET_MINECRAFT_CLIENT_MODEL__EndermanModel_H__
#define NET_MINECRAFT_CLIENT_MODEL__EndermanModel_H__

// The enderman: a head, a thin body, and very long thin arms and legs.
// (64x32 texture: head at 0,0; body at 32,16; limbs at 56,0)

#include "Model.h"
#include "geom/ModelPart.h"
#include "../../util/Mth.h"

class EndermanModel : public Model
{
public:
	ModelPart head, body, arm0, arm1, leg0, leg1;
	bool carrying, angry;

	EndermanModel()
	:	head(0, 0), body(32, 16), arm0(56, 0), arm1(56, 0), leg0(56, 0), leg1(56, 0),
		carrying(false), angry(false)
	{
		head.setModel(this);
		head.addBox(-4, -8, -4, 8, 8, 8, 0);
		head.setPos(0, -14, 0);
		body.setModel(this);
		body.addBox(-4, 0, -2, 8, 12, 4, 0);
		body.setPos(0, -14, 0);
		arm0.setModel(this);
		arm0.addBox(-1, -2, -1, 2, 30, 2, 0);
		arm0.setPos(-5, -12, 0);
		arm1.setModel(this);
		arm1.mirror = true;
		arm1.addBox(-1, -2, -1, 2, 30, 2, 0);
		arm1.setPos(5, -12, 0);
		leg0.setModel(this);
		leg0.addBox(-1, 0, -1, 2, 30, 2, 0);
		leg0.setPos(-2, -2, 0);
		leg1.setModel(this);
		leg1.mirror = true;
		leg1.addBox(-1, 0, -1, 2, 30, 2, 0);
		leg1.setPos(2, -2, 0);
	}

	void render(Entity* e, float time, float r, float bob, float yRot, float xRot, float scale) {
		setupAnim(time, r, bob, yRot, xRot, scale);
		head.render(scale);
		body.render(scale);
		arm0.render(scale);
		arm1.render(scale);
		leg0.render(scale);
		leg1.render(scale);
	}

	void setupAnim(float time, float r, float bob, float yRot, float xRot, float scale) {
		head.yRot = yRot / (180 / Mth::PI);
		head.xRot = xRot / (180 / Mth::PI);
		head.y = angry ? -19 : -14;   // (its head lifts when it's angry)
		// long limbs: a small, slow swing
		const float swing = Mth::cos(time * 0.6662f) * 0.8f * r;
		leg0.xRot = swing * 0.5f;
		leg1.xRot = -swing * 0.5f;
		arm0.xRot = -swing * 0.5f;
		arm1.xRot = swing * 0.5f;
		arm0.zRot = 0.05f;
		arm1.zRot = -0.05f;
		if (carrying) {
			arm0.xRot = arm1.xRot = -0.5f;
			arm0.zRot = 0.05f;
			arm1.zRot = -0.05f;
		}
		if (attackTime > 0) {
			const float a = Mth::sin(attackTime * Mth::PI);
			arm0.xRot -= a * 1.2f;
			arm1.xRot -= a * 1.2f;
		}
	}
};

#endif /*NET_MINECRAFT_CLIENT_MODEL__EndermanModel_H__*/
