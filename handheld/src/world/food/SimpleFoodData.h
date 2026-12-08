#ifndef NET_MINECRAFT_WORLD_FOOD__SimpleFoodData_H__
#define NET_MINECRAFT_WORLD_FOOD__SimpleFoodData_H__

//package net.minecraft.world.food;

// The player's hunger, working like Java Edition's FoodData:
//
//  - foodLevel (0..20) is the hunger bar. saturation (0..foodLevel) is a hidden
//    buffer that is used up before the bar starts to drop.
//  - Actions add exhaustion (sprinting, jumping, swimming, fighting, getting
//    hurt, breaking blocks, healing). Every 4.0 exhaustion takes away 1
//    saturation, or 1 food once saturation is gone. Walking, sneaking and
//    standing still cost nothing.
//  - With a full bar and saturation left, health comes back fast (1 every
//    half second, paid for with saturation); at 18+ food it comes back
//    slowly (1 every 4 seconds). At 0 food the player starves, how far
//    depending on difficulty.
//
// It only runs where the world is simulated (single player, or the server):
// clients in multiplayer get their numbers from SetFoodDataPacket.

class FoodItem;
class Player;

class SimpleFoodData
{
public:
    static const int MAX_FOOD = 20;
    static const float MAX_SATURATION;
    static const float START_SATURATION;
    static const float EXHAUSTION_DROP;      // exhaustion that costs 1 saturation/food
    static const float MAX_EXHAUSTION;
    static const int SPRINT_LEVEL = 6;       // can't sprint at or below this

    SimpleFoodData();

    // Eat something worth `nutrition` food with the given saturation modifier
    // (saturation gained = nutrition * modifier * 2, never above the food level).
    void eat(int nutrition, float saturationModifier);
    void eat(FoodItem* item);

    void tick(Player* player);
    void addExhaustion(float amount);

    bool needsFood() const { return foodLevel < MAX_FOOD; }
    bool canSprint() const { return foodLevel > SPRINT_LEVEL; }

    // back to a fresh player's values (respawning)
    void reset();

    void setHunger(int hunger);
    void setSaturation(float sat);
    void setExhaustion(float e);
    void setTickTimer(int t) { tickTimer = t; }
    float getSaturation() const { return saturation; }
    float getExhaustion() const { return exhaustion; }
    int getTickTimer() const { return tickTimer; }
    int getHunger() const { return foodLevel; }

private:
    int foodLevel;
    float saturation;
    float exhaustion;
    int tickTimer;
    float healCarry;   // fractions of a health point healed, not yet applied (health is whole points)
};

#endif /*NET_MINECRAFT_WORLD_FOOD__SimpleFoodData_H__*/
