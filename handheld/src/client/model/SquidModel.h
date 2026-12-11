#ifndef NET_MINECRAFT_CLIENT_MODEL__SquidModel_H__
#define NET_MINECRAFT_CLIENT_MODEL__SquidModel_H__

// A squid: a tall body with eight tentacles round its bottom.
// (64x32 texture: body 0,0; tentacle 48,0)

#include "Model.h"
#include "geom/ModelPart.h"
#include "../../util/Mth.h"

class SquidModel : public Model
{
public:
	static const int TENTACLES = 8;
	ModelPart body;
	ModelPart tentacles[TENTACLES];
	float tentacleAngle;

	SquidModel() : body(0, 0), tentacleAngle(0) {
		body.setModel(this);
		body.addBox(-6, -8, -6, 12, 16, 12, 0);
		body.y = 8;
		for (int i = 0; i < TENTACLES; ++i) {
			tentacles[i] = ModelPart(48, 0);
			tentacles[i].setModel(this);
			tentacles[i].addBox(-1, 0, -1, 2, 18, 2, 0);
			const float a = i * Mth::PI * 2 / TENTACLES;
			tentacles[i].x = Mth::cos(a) * 5;
			tentacles[i].z = Mth::sin(a) * 5;
			tentacles[i].y = 15;
			tentacles[i].yRot = i * Mth::PI * -2 / TENTACLES + Mth::PI / 2;
		}
	}

	void render(Entity* e, float time, float r, float bob, float yRot, float xRot, float scale) {
		for (int i = 0; i < TENTACLES; ++i) tentacles[i].xRot = tentacleAngle;
		body.render(scale);
		for (int i = 0; i < TENTACLES; ++i) tentacles[i].render(scale);
	}
};

#endif /*NET_MINECRAFT_CLIENT_MODEL__SquidModel_H__*/
