/*
 * game.cpp  -  Game state, bombs, power-ups, HUD, menu / game over screens
 * Author: Dalaidorj
 */
#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <vector>
#include <algorithm>

#include "game.h"
#include "fruit.h"
#include "slice.h"
#include "effects.h"

static const float PI = 3.14159265f;

// ------------------------------------------------------------------
// Things that are not fruits: bombs and power-ups
// ------------------------------------------------------------------
enum ItemKind { ITEM_BOMB, ITEM_SLOW, ITEM_DOUBLE };

struct Item
{
    int   kind;
    float x, y, vx, vy;
    float angle, spin, radius;
    float age;
    bool  alive;
};
static std::vector<Item> items;

// ------------------------------------------------------------------
// State
// ------------------------------------------------------------------
static int   state      = STATE_MENU;
static int   lives      = 3;
static int   missedBase = 0;
static int   bestScore  = 0;
static bool  paused     = false;
static bool  newBest    = false;
static const char* overReason = "";

static float slowTimer   = 0.0f;   // real seconds left
static float doubleTimer = 0.0f;
static float bombTimer   = 6.0f;
static float powerTimer  = 14.0f;
static float menuClock   = 0.0f;   // for the title tween
static float overClock   = 0.0f;
static int   shownScore  = 0;
static float scorePop    = 1.0f;   // 0..1, a pop animation of the score text

static const float SLOW_FACTOR = 0.45f;
static const float BUTTON_X = 0.0f, BUTTON_Y = -1.6f, BUTTON_R = 1.5f;

int gameGetState() { return state; }

// ------------------------------------------------------------------
// Throwing bombs / power-ups: same idea as the fruits (parabola)
// ------------------------------------------------------------------
static void throwItem(int kind)
{
    Item it;
    it.kind   = kind;
    it.radius = (kind == ITEM_BOMB) ? 0.75f : 0.70f;
    it.x  = frand(WORLD_LEFT + 2.5f, WORLD_RIGHT - 2.5f);
    it.y  = WORLD_BOTTOM - it.radius;
    float peak = WORLD_BOTTOM + frand(0.55f, 0.8f) * (WORLD_TOP - WORLD_BOTTOM);
    it.vy = sqrtf(2.0f * FRUIT_GRAVITY * (peak - it.y));
    float tPeak = it.vy / FRUIT_GRAVITY;
    it.vx = (frand(-2.0f, 2.0f) - it.x) / (2.0f * tPeak);
    it.angle = 0.0f;
    it.spin  = frand(-120.0f, 120.0f);
    it.age   = 0.0f;
    it.alive = true;
    items.push_back(it);
}

static void updateItems(float dt)
{
    for (size_t i = 0; i < items.size(); i++)
    {
        Item& it = items[i];
        it.vy   -= FRUIT_GRAVITY * dt;
        it.x    += it.vx * dt;
        it.y    += it.vy * dt;
        it.angle += it.spin * dt;
        it.age  += dt;
        if (it.vy < 0.0f && it.y < WORLD_BOTTOM - it.radius * 2.0f) it.alive = false; // a bomb that falls is fine
    }
    for (size_t i = 0; i < items.size();)
    {
        if (!items[i].alive) items.erase(items.begin() + i);
        else i++;
    }
}

// ------------------------------------------------------------------
// Game flow
// ------------------------------------------------------------------
void gameStart()
{
    resetFruits();
    resetSlice();
    resetEffects();
    items.clear();
    state       = STATE_PLAYING;
    lives       = 3;
    missedBase  = getMissedFruitCount();
    slowTimer   = doubleTimer = 0.0f;
    scoreMultiplier = 1;
    bombTimer   = 7.0f;
    powerTimer  = 15.0f;
    shownScore  = 0;
    scorePop    = 1.0f;
    newBest     = false;
    paused      = false;
    setFruitSlicingEnabled(true);
}

static void gameOver(const char* reason, float ex, float ey, bool explode)
{
    state = STATE_GAMEOVER;
    overReason = reason;
    overClock = 0.0f;
    if (getScore() > bestScore) { bestScore = getScore(); newBest = (bestScore > 0); }
    slowTimer = doubleTimer = 0.0f;
    scoreMultiplier = 1;
    setFruitSlicingEnabled(false);
    if (explode)
    {
        spawnExplosion(ex, ey);
        float dark[3] = { 0.05f, 0.05f, 0.05f };
        addSplat(ex, ey, dark, 1.6f);
        screenFlash(1.0f, 0.9f, 0.6f, 0.9f);
        startShake(0.5f);
    }
}

void gameInit()
{
    srand((unsigned)time(NULL));
    initFruits();
    setFruitWorld(WORLD_LEFT, WORLD_RIGHT, WORLD_BOTTOM, WORLD_TOP);
    initSlice();
    initEffects();
    updateBackground(0.0f);

    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    glDepthFunc(GL_LEQUAL);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    state = STATE_MENU;
    items.clear();
    setFruitSlicingEnabled(true);
}

void gameSetupProjection()
{
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(WORLD_LEFT, WORLD_RIGHT, WORLD_BOTTOM, WORLD_TOP, -20.0, 20.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

// ------------------------------------------------------------------
// Update
// ------------------------------------------------------------------
static void handleSliceEvents()
{
    for (size_t i = 0; i < sliceEvents.size(); i++)
    {
        const SliceEvent& e = sliceEvents[i];
        float c[3];
        juiceColor(e.type, c);
        spawnSplash(e.x, e.y, c, 22, 6.5f);
        addSplat(e.x, e.y, c, frand(0.9f, 1.4f));
        addSliceFlash(e.x, e.y, e.bladeAngle, 1.6f);

        if (state == STATE_PLAYING && e.swipeCount >= 2)
        {
            char buf[32];
            sprintf(buf, "COMBO x%d", e.swipeCount);
            float gold[3] = { 1.0f, 0.85f, 0.2f };
            addPopup(buf, e.x, e.y + 1.0f, gold, 0.75f);
        }
    }
}

static void handleItemHits()
{
    for (size_t i = 0; i < items.size(); i++)
    {
        Item& it = items[i];
        if (!it.alive || !bladeHitsCircle(it.x, it.y, it.radius * 1.1f)) continue;
        it.alive = false;

        if (it.kind == ITEM_BOMB)
        {
            gameOver("You hit a bomb!", it.x, it.y, true);
            return;
        }
        float rgb[3];
        if (it.kind == ITEM_SLOW)
        {
            slowTimer = 5.0f;
            rgb[0] = 0.4f; rgb[1] = 0.85f; rgb[2] = 1.0f;
            addPopup("SLOW MOTION", it.x, it.y + 0.6f, rgb, 0.7f);
        }
        else
        {
            doubleTimer = 6.0f;
            rgb[0] = 1.0f; rgb[1] = 0.8f; rgb[2] = 0.15f;
            addPopup("DOUBLE POINTS", it.x, it.y + 0.6f, rgb, 0.7f);
        }
        spawnSplash(it.x, it.y, rgb, 26, 7.0f);
        addSliceFlash(it.x, it.y, 45.0f, 1.2f);
    }
}

static bool bladeHitsButton()
{
    return bladeHitsCircle(BUTTON_X, BUTTON_Y, BUTTON_R);
}

void gameUpdate(float dtReal)
{
    if (dtReal > 0.05f) dtReal = 0.05f;
    menuClock += dtReal;
    updateBackground(dtReal);

    float scale = (slowTimer > 0.0f) ? SLOW_FACTOR : 1.0f;
    if (paused) scale = 0.0f;
    float dt = dtReal * scale;

    if (state != STATE_GAMEOVER) updateFruitSpawner(dt);
    updateFruits(dt);
    updateItems(dt);

    // random bombs and power-ups, only while playing
    if (state == STATE_PLAYING && !paused)
    {
        float d = getFruitDifficulty();
        bombTimer -= dt;
        if (bombTimer <= 0.0f)
        {
            throwItem(ITEM_BOMB);
            if (d > 0.6f && rand() % 3 == 0) throwItem(ITEM_BOMB);
            bombTimer = frand(3.5f, 6.0f) * (1.0f - 0.4f * d);
        }
        powerTimer -= dt;
        if (powerTimer <= 0.0f)
        {
            throwItem(rand() % 2 == 0 ? ITEM_SLOW : ITEM_DOUBLE);
            powerTimer = frand(16.0f, 24.0f);
        }
        if (slowTimer > 0.0f)   slowTimer   -= dtReal;
        if (doubleTimer > 0.0f) doubleTimer -= dtReal;
        scoreMultiplier = (doubleTimer > 0.0f) ? 2 : 1;
    }

    updateSlice(dtReal, dt);
    handleSliceEvents();

    if (state == STATE_PLAYING)
    {
        handleItemHits();
        if (state == STATE_PLAYING)
        {
            lives = 3 - (getMissedFruitCount() - missedBase);
            if (lives <= 0) { lives = 0; gameOver("3 fruits missed", 0.0f, 0.0f, false); }
        }
    }
    else if (state == STATE_MENU)
    {
        if (bladeHitsButton()) { float c[3] = { 1.0f, 0.5f, 0.1f }; spawnSplash(BUTTON_X, BUTTON_Y, c, 30, 8.0f); gameStart(); }
    }
    else
    {
        overClock += dtReal;
        if (overClock > 0.6f && bladeHitsButton()) gameStart();   // short delay: no accidental restart
    }

    // score pop animation
    if (getScore() != shownScore) { shownScore = getScore(); scorePop = 0.0f; }
    if (scorePop < 1.0f) scorePop = std::min(1.0f, scorePop + dtReal / 0.35f);

    // fuse sparks of bombs
    for (size_t i = 0; i < items.size(); i++)
        if (items[i].kind == ITEM_BOMB && rand() % 3 == 0)
        {
            float a = items[i].angle * PI / 180.0f;
            float fx = items[i].x + (-sinf(a)) * items[i].radius * 1.55f;
            float fy = items[i].y + ( cosf(a)) * items[i].radius * 1.55f;
            float c[3] = { 1.0f, frand(0.6f, 0.9f), 0.1f };
            spawnSplash(fx, fy, c, 1, 2.0f);
        }

    updateEffects(dt);
}

// ------------------------------------------------------------------
// Drawing the items (2D shapes)
// ------------------------------------------------------------------
static void drawBomb(const Item& it)
{
    float r = it.radius;
    float pulse = 0.5f + 0.5f * sinf(it.age * 9.0f);

    glPushMatrix();
    glTranslatef(it.x, it.y, 0.0f);

    glColor4f(1.0f, 0.1f, 0.05f, 0.12f + 0.18f * pulse);       // red warning glow
    fillCircle(0.0f, 0.0f, r * (1.35f + 0.15f * pulse), 32);

    glRotatef(it.angle, 0.0f, 0.0f, 1.0f);
    glColor4f(0.04f, 0.03f, 0.03f, 1.0f); fillCircle(0.0f, 0.0f, r * 1.1f, 32);   // outline
    glColor4f(0.20f, 0.20f, 0.26f, 1.0f); fillCircle(0.0f, 0.0f, r, 32);
    glColor4f(0.11f, 0.11f, 0.15f, 1.0f); fillCircle(r * 0.18f, -r * 0.2f, r * 0.8f, 32);  // shade
    glColor4f(1.0f, 1.0f, 1.0f, 0.9f);    fillCircle(-r * 0.38f, r * 0.4f, r * 0.14f, 14); // highlight

    // red X mark
    glLineWidth(4.0f);
    glColor4f(0.9f, 0.1f, 0.1f, 1.0f);
    glBegin(GL_LINES);
        glVertex2f(-r * 0.28f, -r * 0.45f); glVertex2f(r * 0.28f, -r * 0.05f);
        glVertex2f(-r * 0.28f, -r * 0.05f); glVertex2f(r * 0.28f, -r * 0.45f);
    glEnd();

    // cap and fuse
    glColor4f(0.04f, 0.03f, 0.03f, 1.0f);
    glBegin(GL_QUADS);
        glVertex2f(-r * 0.22f, r * 0.92f); glVertex2f(r * 0.22f, r * 0.92f);
        glVertex2f(r * 0.22f, r * 1.25f);  glVertex2f(-r * 0.22f, r * 1.25f);
    glEnd();
    glLineWidth(3.0f);
    glColor4f(0.75f, 0.6f, 0.35f, 1.0f);
    glBegin(GL_LINE_STRIP);
        glVertex2f(0.0f, r * 1.25f); glVertex2f(r * 0.12f, r * 1.4f); glVertex2f(-r * 0.05f, r * 1.55f);
    glEnd();
    float flick = 0.7f + 0.3f * sinf(it.age * 40.0f);
    glColor4f(1.0f, 0.85f, 0.2f, 1.0f); fillCircle(-r * 0.05f, r * 1.55f, r * 0.17f * flick, 12);
    glColor4f(1.0f, 1.0f, 0.9f, 1.0f);  fillCircle(-r * 0.05f, r * 1.55f, r * 0.08f * flick, 10);
    glPopMatrix();
}

static void drawPower(const Item& it)
{
    float r = it.radius;
    bool slow = (it.kind == ITEM_SLOW);
    float c[3] = { slow ? 0.30f : 1.00f, slow ? 0.75f : 0.78f, slow ? 1.00f : 0.10f };

    glPushMatrix();
    glTranslatef(it.x, it.y, 0.0f);
    glColor4f(c[0], c[1], c[2], 0.25f); fillCircle(0.0f, 0.0f, r * 1.4f, 32);
    glColor4f(0.04f, 0.04f, 0.06f, 1.0f); fillCircle(0.0f, 0.0f, r * 1.08f, 32);
    glColor4f(c[0], c[1], c[2], 1.0f);   fillCircle(0.0f, 0.0f, r, 32);
    glColor4f(1.0f, 1.0f, 1.0f, 0.55f);  fillCircle(-r * 0.35f, r * 0.38f, r * 0.2f, 14);

    if (slow)    // snowflake
    {
        glLineWidth(3.0f);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glBegin(GL_LINES);
        for (int i = 0; i < 3; i++)
        {
            float a = i * PI / 3.0f + it.angle * PI / 180.0f * 0.3f;
            glVertex2f(-cosf(a) * r * 0.6f, -sinf(a) * r * 0.6f);
            glVertex2f( cosf(a) * r * 0.6f,  sinf(a) * r * 0.6f);
        }
        glEnd();
    }
    else
    {
        drawText("x2", 0.0f, 0.0f, r * 0.9f, 0.25f, 0.12f, 0.0f, 1.0f, 1);
    }
    // orbiting dots
    for (int i = 0; i < 3; i++)
    {
        float a = it.age * 3.0f + i * 2.0944f;
        glColor4f(1.0f, 1.0f, 1.0f, 0.9f);
        fillCircle(cosf(a) * r * 1.25f, sinf(a) * r * 1.25f, r * 0.08f, 8);
    }
    glPopMatrix();
}

static void drawItems()
{
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_1D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (size_t i = 0; i < items.size(); i++)
    {
        if (items[i].kind == ITEM_BOMB) drawBomb(items[i]);
        else                            drawPower(items[i]);
    }
    glPopAttrib();
}

// ------------------------------------------------------------------
// HUD and screens
// ------------------------------------------------------------------
static void drawButton(const char* label)
{
    float pulse = 1.0f + 0.05f * sinf(menuClock * 4.0f);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_1D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    float R = BUTTON_R * pulse;
    glColor4f(1.0f, 1.0f, 1.0f, 0.25f); fillCircle(BUTTON_X, BUTTON_Y, R * 1.2f, 40);
    glColor4f(0.05f, 0.03f, 0.03f, 1.0f); fillCircle(BUTTON_X, BUTTON_Y, R * 1.06f, 40);
    glBegin(GL_TRIANGLE_FAN);                       // lighter in the middle
        glColor4f(1.0f, 0.75f, 0.25f, 1.0f); glVertex2f(BUTTON_X - R * 0.2f, BUTTON_Y + R * 0.25f);
        glColor4f(0.95f, 0.30f, 0.08f, 1.0f);
        for (int i = 0; i <= 40; i++)
            glVertex2f(BUTTON_X + R * cosf(2 * PI * i / 40), BUTTON_Y + R * sinf(2 * PI * i / 40));
    glEnd();
    glPopAttrib();
    drawText(label, BUTTON_X, BUTTON_Y, 0.62f, 1.0f, 1.0f, 1.0f, 1.0f, 1);
}

static void drawLives()
{
    int missed = 3 - lives;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_1D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (int i = 0; i < 3; i++)
    {
        float cx = WORLD_RIGHT - 0.9f - i * 0.95f, cy = WORLD_TOP - 0.8f;
        bool lost = (i >= 3 - missed);
        glLineWidth(lost ? 7.0f : 5.0f);
        if (lost) glColor4f(0.95f, 0.15f, 0.12f, 1.0f); else glColor4f(0.0f, 0.0f, 0.0f, 0.45f);
        glBegin(GL_LINES);
            glVertex2f(cx - 0.28f, cy - 0.28f); glVertex2f(cx + 0.28f, cy + 0.28f);
            glVertex2f(cx - 0.28f, cy + 0.28f); glVertex2f(cx + 0.28f, cy - 0.28f);
        glEnd();
    }
    glPopAttrib();
}

static void drawHud()
{
    char buf[64];
    float pop = 1.0f + 0.45f * (1.0f - easeOutCubic(scorePop));
    sprintf(buf, "%d", getScore());
    drawText("SCORE", WORLD_LEFT + 0.4f, WORLD_TOP - 0.55f, 0.4f, 1.0f, 1.0f, 1.0f, 0.9f, 0);
    drawText(buf, WORLD_LEFT + 0.4f, WORLD_TOP - 1.25f, 0.85f * pop, 1.0f, 0.9f, 0.3f, 1.0f, 0);
    sprintf(buf, "BEST %d", bestScore);
    drawText(buf, WORLD_LEFT + 0.4f, WORLD_TOP - 2.0f, 0.38f, 1.0f, 1.0f, 1.0f, 0.8f, 0);
    drawLives();

    float y = WORLD_TOP - 0.6f;
    if (slowTimer > 0.0f)
    {
        sprintf(buf, "SLOW %.1fs", slowTimer);
        drawText(buf, 0.0f, y, 0.45f, 0.5f, 0.9f, 1.0f, 1.0f, 1); y -= 0.6f;
    }
    if (doubleTimer > 0.0f)
    {
        sprintf(buf, "x2 %.1fs", doubleTimer);
        drawText(buf, 0.0f, y, 0.45f, 1.0f, 0.85f, 0.2f, 1.0f, 1);
    }
}

static void dimScreen(float a)
{
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_1D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, a);
    glBegin(GL_QUADS);
        glVertex2f(WORLD_LEFT, WORLD_BOTTOM); glVertex2f(WORLD_RIGHT, WORLD_BOTTOM);
        glVertex2f(WORLD_RIGHT, WORLD_TOP);   glVertex2f(WORLD_LEFT, WORLD_TOP);
    glEnd();
    glPopAttrib();
}

static void drawMenu()
{
    // title drops in and bounces (tween), then floats a little
    float t = easeOutBack(menuClock / 0.9f);
    float y = 3.1f + (1.0f - t) * 5.0f + 0.08f * sinf(menuClock * 2.0f);
    drawText("FRUIT", 0.0f, y + 0.9f, 1.5f, 1.0f, 0.35f, 0.15f, 1.0f, 1);
    drawText("NINJA", 0.0f, y - 0.7f, 1.5f, 1.0f, 0.9f, 0.25f, 1.0f, 1);
    drawText("Slice the START circle to play", 0.0f, 0.55f, 0.42f, 1.0f, 1.0f, 1.0f, 0.95f, 1);

    drawButton("START");

    char buf[96];
    sprintf(buf, "B: background (%s)    C: blade (%s)    P: pause", backgroundName(), bladeStyleName());
    drawText(buf, 0.0f, WORLD_BOTTOM + 0.55f, 0.3f, 1.0f, 1.0f, 1.0f, 0.9f, 1);
}

static void drawGameOver()
{
    dimScreen(0.55f * easeOutCubic(overClock / 0.4f));
    float t = easeOutBack(overClock / 0.6f);
    char buf[64];
    drawText("GAME OVER", 0.0f, 3.7f, 1.3f * t, 1.0f, 0.25f, 0.2f, 1.0f, 1);
    drawText(overReason, 0.0f, 2.6f, 0.4f, 1.0f, 1.0f, 1.0f, 0.9f, 1);
    sprintf(buf, "SCORE %d", getScore());
    drawText(buf, 0.0f, 1.55f, 0.75f, 1.0f, 0.9f, 0.3f, 1.0f, 1);
    if (newBest) drawText("NEW BEST!", 0.0f, 0.65f, 0.5f * (1.0f + 0.08f * sinf(overClock * 8.0f)), 0.4f, 1.0f, 0.5f, 1.0f, 1);
    else { sprintf(buf, "BEST %d", bestScore); drawText(buf, 0.0f, 0.65f, 0.4f, 1.0f, 1.0f, 1.0f, 0.85f, 1); }
    drawButton("AGAIN");
}

// ------------------------------------------------------------------
// Render
// ------------------------------------------------------------------
void gameRender()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    float sx, sy;
    getShake(&sx, &sy);
    glTranslatef(sx, sy, 0.0f);

    drawBackground();
    drawSplats();
    drawItems();

    glEnable(GL_DEPTH_TEST);
    drawAllFruits();
    drawPieces();
    glDisable(GL_DEPTH_TEST);

    drawFlashes();
    drawParticles();
    drawPopups();

    if (state == STATE_PLAYING) drawHud();
    if (state == STATE_MENU)    drawMenu();
    if (state == STATE_GAMEOVER) drawGameOver();
    if (paused) { dimScreen(0.4f); drawText("PAUSED", 0.0f, 0.0f, 1.2f, 1.0f, 1.0f, 1.0f, 1.0f, 1); }

    drawBlade();
    drawScreenFlash();
}

// ------------------------------------------------------------------
// Input
// ------------------------------------------------------------------
void gameMouseDown(float x, float y) { if (!paused) sliceMouseDown(x, y); }
void gameMouseMove(float x, float y) { if (!paused) sliceMouseMove(x, y); }
void gameMouseUp()                   { sliceMouseUp(); }

void gameKey(unsigned char key)
{
    switch (key)
    {
        case 'b': case 'B': nextBackground(); break;
        case 'c': case 'C': nextBladeStyle(); break;
        case 'p': case 'P': if (state == STATE_PLAYING) paused = !paused; break;
        case 'r': case 'R': gameStart(); break;
        case ' ': case 13:  if (state != STATE_PLAYING) gameStart(); break;
    }
}
