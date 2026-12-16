/*
 * effects.h  -  Particles, splats, popups, background themes, text, tween helpers
 * Author: Dalaidorj
 */
#ifndef EFFECTS_H
#define EFFECTS_H

// Game area (same numbers as setFruitWorld)
#define WORLD_LEFT   -8.0f
#define WORLD_RIGHT   8.0f
#define WORLD_BOTTOM -6.0f
#define WORLD_TOP     6.0f

// --- small math / tween helpers ---
float clamp01(float t);
float lerpf(float a, float b, float t);
float smoothstep01(float t);
float easeOutCubic(float t);
float easeOutBack(float t);          // goes a bit over 1.0 and comes back (pop)
float frand(float a, float b);
void  hsvToRgb(float h, float s, float v, float* rgb); // h in 0..1

// --- drawing helpers ---
void  fillCircle(float x, float y, float r, int segs = 28);
// align: 0 = left, 1 = centre, 2 = right. y is the middle of the letters.
void  drawText(const char* s, float x, float y, float height,
               float r, float g, float b, float a = 1.0f, int align = 0);
float textWidth(const char* s, float height);

// --- life cycle ---
void initEffects();
void resetEffects();
void updateEffects(float dt);        // dt = game time (slow motion changes it)

// --- effects ---
void spawnSplash(float x, float y, const float* rgb, int count, float speed);
void spawnExplosion(float x, float y);
void addSplat(float x, float y, const float* rgb, float size);
void addSliceFlash(float x, float y, float angleDeg, float length);
void addPopup(const char* text, float x, float y, const float* rgb, float size);
void screenFlash(float r, float g, float b, float a);
void startShake(float seconds);
void getShake(float* dx, float* dy);
void juiceColor(int fruitType, float* rgb);

void drawSplats();
void drawFlashes();
void drawParticles();
void drawPopups();
void drawScreenFlash();

// --- background (tween between themes) ---
void updateBackground(float realDt);
void nextBackground();
const char* backgroundName();
void drawBackground();

#endif
