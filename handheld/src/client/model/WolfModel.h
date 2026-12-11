#ifndef NET_MINECRAFT_CLIENT_MODEL__WolfModel_H__
#define NET_MINECRAFT_CLIENT_MODEL__WolfModel_H__

// A wolf: head (with snout and ears), a shaggy mane, a body, four legs and
// a tail; it can sit. (64x32 texture: head 0,0; snout 20,0; ear 34,0;
// mane 0,10; body 30,10; leg 54,0; tail 54,10)

#include "Model.h"
#include "geom/ModelPart.h"
#include "../../util/Mth.h"

class WolfModel : public Model
{
public:
	ModelPart head, snout, ear0, ear1, mane, body, leg0, leg1, leg2, leg3, tail;
	bool sitting, tame, angry;

	WolfModel()
	:	head(0, 0), snout(20, 0), ear0(34, 0), ear1(34, 0), mane(0, 10), body(30, 10),
		leg0(54, 0), leg1(54, 0), leg2(54, 0), leg3(54, 0), tail(54, 10),
		sitting(false), tame(false), angry(false)
	{
		ModelPart* parts[] = { &head, &snout, &ear0, &ear1, &mane, &body, &leg0, &leg1, &leg2, &leg3, &tail };
		for (int i = 0; i < 11; ++i) parts[i]->setModel(this);
		head.addBox(-3, -3, -2, 6, 6, 4, 0);
		snout.addBox(-1.5f, 0, -5, 3, 3, 4, 0);
		ear0.addBox(-3, -5, 0, 2, 2, 1, 0);
		ear1.addBox(1, -5, 0, 2, 2, 1, 0);
		mane.addBox(-4, -3, -3, 8, 6, 7, 0);
		body.addBox(-4, -2, -3, 6, 9, 6, 0);
		leg0.addBox(-1, 0, -1, 2, 8, 2, 0);
		leg1.addBox(-1, 0, -1, 2, 8, 2, 0);
		leg2.addBox(-1, 0, -1, 2, 8, 2, 0);
		leg3.addBox(-1, 0, -1, 2, 8, 2, 0);
		tail.addBox(-1, 0, -1, 2, 8, 2, 0);
	}

	void render(Entity* e, float time, float r, float bob, float yRot, float xRot, float scale) {
		setupAnim(time, r, bob, yRot, xRot, scale);
		head.render(scale); snout.render(scale); ear0.render(scale); ear1.render(scale);
		mane.render(scale); body.render(scale);
		leg0.render(scale); leg1.render(scale); leg2.render(scale); leg3.render(scale);
		tail.render(scale);
	}

	void setupAnim(float time, float r, float bob, float yRot, float xRot, float scale) {
		const float PI = Mth::PI;
		if (sitting) {
			mane.setPos(-1, 16, -3);  mane.xRot = PI * 2 / 5;
			body.setPos(0, 18, 0);    body.xRot = PI / 4;
			tail.setPos(-1, 21, 6);
			leg0.setPos(-2.5f, 22, 2); leg0.xRot = PI * 3 / 2;
			leg1.setPos(0.5f, 22, 2);  leg1.xRot = PI * 3 / 2;
			leg2.setPos(-2.49f, 17, -4); leg2.xRot = PI * 1.85f;
			leg3.setPos(0.51f, 17, -4);  leg3.xRot = PI * 1.85f;
		} else {
			const float swing = Mth::cos(time * 0.6662f) * 1.4f * r;
			mane.setPos(-1, 14, -3);  mane.xRot = PI / 2;
			body.setPos(0, 14, 2);    body.xRot = PI / 2;
			tail.setPos(-1, 12, 8);
			leg0.setPos(-2.5f, 16, 7); leg0.xRot = swing;
			leg1.setPos(0.5f, 16, 7);  leg1.xRot = -swing;
			leg2.setPos(-2.5f, 16, -4); leg2.xRot = -swing;
			leg3.setPos(0.5f, 16, -4);  leg3.xRot = swing;
		}
		head.setPos(-1, 13.5f, -7);
		head.yRot = yRot / (180 / PI);
		head.xRot = xRot / (180 / PI);
		ModelPart* onHead[] = { &snout, &ear0, &ear1 };
		for (int i = 0; i < 3; ++i) {
			onHead[i]->setPos(head.x, head.y, head.z);
			onHead[i]->xRot = head.xRot;
			onHead[i]->yRot = head.yRot;
		}
		// the tail: up when angry, wagging when walking, low and relaxed when tame
		tail.xRot = angry ? PI * 0.4f : tame ? PI * 0.3f : PI / 5;
		tail.yRot = sitting ? 0 : Mth::cos(time * 0.6662f) * 1.4f * r * 0.5f;
	}
};

#endif /*NET_MINECRAFT_CLIENT_MODEL__WolfModel_H__*/
