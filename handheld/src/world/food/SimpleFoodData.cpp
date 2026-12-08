#include "SimpleFoodData.h"
#include "FoodConstants.h"
#include "../item/FoodItem.h"
#include "../entity/player/Player.h"
#include "../level/Level.h"
#include "../Difficulty.h"
#include "../../util/Mth.h"

const float SimpleFoodData::MAX_SATURATION = 20.0f;
const float SimpleFoodData::START_SATURATION = 5.0f;
const float SimpleFoodData::EXHAUSTION_DROP = 4.0f;
const float SimpleFoodData::MAX_EXHAUSTION = 40.0f;

SimpleFoodData::SimpleFoodData()
:	foodLevel(MAX_FOOD),
	saturation(START_SATURATION),
	exhaustion(0),
	tickTimer(0),
	healCarry(0)
{
}

void SimpleFoodData::reset() {
	foodLevel = MAX_FOOD;
	saturation = START_SATURATION;
	exhaustion = 0;
	tickTimer = 0;
	healCarry = 0;
}

void SimpleFoodData::eat(int nutrition, float saturationModifier) {
	foodLevel = Mth::Min(nutrition + foodLevel, MAX_FOOD);
	saturation = Mth::Min(saturation + (float)nutrition * saturationModifier * 2.0f, (float)foodLevel);
}

void SimpleFoodData::eat(FoodItem* item) {
	eat(item->getNutrition(), item->getSaturationModifier());
}

void SimpleFoodData::addExhaustion(float amount) {
	exhaustion = Mth::Min(exhaustion + amount, MAX_EXHAUSTION);
}

void SimpleFoodData::tick(Player* player) {
	// creative players don't get hungry
	if (player->abilities.invulnerable || player->abilities.instabuild) {
		foodLevel = MAX_FOOD;
		exhaustion = 0;
		tickTimer = 0;
		return;
	}

	const int difficulty = player->level->difficulty;

	// exhaustion -> saturation -> food
	if (exhaustion > EXHAUSTION_DROP) {
		exhaustion -= EXHAUSTION_DROP;
		if (saturation > 0) {
			saturation = Mth::Max(saturation - 1.0f, 0.0f);
		} else if (difficulty != Difficulty::PEACEFUL) {
			foodLevel = Mth::Max(foodLevel - 1, 0);
		}
	}

	// Peaceful: health and food both refill on their own
	// (1 health a second, 1 food every half second).
	if (difficulty == Difficulty::PEACEFUL) {
		if (player->isHurt() && player->tickCount % 20 == 0)
			player->heal(1);
		if (needsFood() && player->tickCount % 10 == 0)
			foodLevel++;
	}

	const bool hurt = player->isHurt();
	if (saturation > 0 && hurt && foodLevel >= MAX_FOOD) {
		// full bar with saturation to spare: fast healing, paid for with saturation
		if (++tickTimer >= 10) {
			float f = Mth::Min(saturation, 6.0f);
			healCarry += f / 6.0f;
			addExhaustion(f);
			tickTimer = 0;
		}
	} else if (foodLevel >= FoodConstants::HEAL_LEVEL && hurt) {
		// 18+ food: slow healing
		if (++tickTimer >= FoodConstants::HEALTH_TICK_COUNT) {
			healCarry += 1.0f;
			addExhaustion(6.0f);
			tickTimer = 0;
		}
	} else if (foodLevel <= 0) {
		// starving: easy stops at 5 hearts, normal at half a heart, hard kills
		if (++tickTimer >= FoodConstants::HEALTH_TICK_COUNT) {
			if (player->health > 10 || difficulty == Difficulty::HARD
					|| (player->health > 1 && difficulty == Difficulty::NORMAL))
				player->starve(1);
			tickTimer = 0;
		}
	} else {
		tickTimer = 0;
	}

	if (healCarry >= 1.0f) {
		int whole = (int)healCarry;
		healCarry -= whole;
		if (hurt) player->heal(whole);
	}
	if (!player->isHurt()) healCarry = 0;
}

void SimpleFoodData::setHunger(int hunger) {
	foodLevel = Mth::Min(Mth::Max(hunger, 0), MAX_FOOD);
}

void SimpleFoodData::setSaturation(float sat) {
	saturation = Mth::Min(Mth::Max(sat, 0.0f), MAX_SATURATION);
}

void SimpleFoodData::setExhaustion(float e) {
	exhaustion = Mth::Min(Mth::Max(e, 0.0f), MAX_EXHAUSTION);
}
