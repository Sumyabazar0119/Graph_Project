/*
 * fruit.h  -  Fruit models + throwing fruit from the bottom of the screen
 * Author: Sumiyabazar
 *
 * World coordinates: the game area is a rectangle in the z = 0 plane.
 * Default size is x in [-8, 8], y in [-6, 6] (change with setFruitWorld).
 * Units are "world units", time is in seconds.
 */
#ifndef FRUIT_H
#define FRUIT_H

#include <vector>

enum FruitType { APPLE, ORANGE, WATERMELON, LEMON, FRUIT_TYPE_COUNT };

struct Fruit
{
    int   type;        // APPLE, ORANGE, WATERMELON or LEMON
    float x, y, z;     // position (centre of the fruit)
    float vx, vy;      // velocity (units per second)
    float angle, spin; // rotation angle (degrees) and spin speed (degrees per second)
    float radius;      // size, also used for the hit test
    bool  sliced;      // true after the blade cut it
    bool  alive;       // false = remove it from the list
};

// All fruits that are currently on screen.
extern std::vector<Fruit> fruits;

// Gravity (world units / s^2). Positive number, it pulls down.
extern float FRUIT_GRAVITY;

// --- setup ---
void setFruitWorld(float left, float right, float bottom, float top); // visible area
void initFruits();   // call once at start (seeds random numbers)
void resetFruits();  // remove all fruits and reset difficulty (for "new game")

// --- spawning / moving ---
void spawnFruit();                 // throw one random fruit from below the screen
void spawnFruitOfType(int type);   // same, but choose the type
void updateFruits(float dt);       // move fruits, remove dead ones
void updateFruitSpawner(float dt); // automatic spawning, gets harder over time

// --- drawing ---
void drawFruit(const Fruit& f);              // whole fruit
void drawFruitHalf(const Fruit& f, int side); // side 0 = left half, 1 = right half
void drawAllFruits();                        // draws every fruit that is not sliced

// --- difficulty ---
float getFruitDifficulty();          // 0.0 (easy) .. 1.0 (hardest)
void  setFruitDifficulty(float d);   // set it by hand (also sets the game time)
float getSpawnInterval();            // seconds between two waves
int   getMaxFruitsPerWave();         // how many fruits one wave can have
extern float DIFFICULTY_RAMP_TIME;   // seconds until difficulty reaches 1.0

// Fruits that fell down without being sliced (useful for lives / game over).
int getMissedFruitCount();

#endif
