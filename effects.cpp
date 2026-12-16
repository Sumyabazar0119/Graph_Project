/*
 * effects.cpp  -  Particles, splats, popups, background themes, text
 * Author: Dalaidorj
 */
#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>

#include "effects.h"
#include "fruit.h"

static const float PI = 3.14159265f;

// ------------------------------------------------------------------
// Helpers
// ------------------------------------------------------------------
float clamp01(float t)           { return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float smoothstep01(float t)      { t = clamp01(t); return t * t * (3.0f - 2.0f * t); }
float easeOutCubic(float t)      { t = clamp01(t); float u = 1.0f - t; return 1.0f - u * u * u; }
float easeOutBack(float t)
{
    t = clamp01(t);
    const float c1 = 1.70158f, c3 = c1 + 1.0f;
    float u = t - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}
float frand(float a, float b)    { return a + (b - a) * (rand() / (float)RAND_MAX); }

void hsvToRgb(float h, float s, float v, float* rgb)
{
    h = h - floorf(h);
    float k = h * 6.0f;
    int   i = (int)k;
    float f = k - i;
    float p = v * (1.0f - s), q = v * (1.0f - s * f), t = v * (1.0f - s * (1.0f - f));
    switch (i % 6)
    {
        case 0: rgb[0] = v; rgb[1] = t; rgb[2] = p; break;
        case 1: rgb[0] = q; rgb[1] = v; rgb[2] = p; break;
        case 2: rgb[0] = p; rgb[1] = v; rgb[2] = t; break;
        case 3: rgb[0] = p; rgb[1] = q; rgb[2] = v; break;
        case 4: rgb[0] = t; rgb[1] = p; rgb[2] = v; break;
        default: rgb[0] = v; rgb[1] = p; rgb[2] = q; break;
    }
}

void fillCircle(float x, float y, float r, int segs)
{
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x, y);
    for (int i = 0; i <= segs; i++)
    {
        float a = 2.0f * PI * i / segs;
        glVertex2f(x + r * cosf(a), y + r * sinf(a));
    }
    glEnd();
}

// 2D drawing state: no depth, no lights, no texture, normal alpha blending
static void begin2D()
{
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_1D);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// ------------------------------------------------------------------
// Text (GLUT stroke font, so the size can be anything)
// ------------------------------------------------------------------
float textWidth(const char* s, float height)
{
    float w = 0.0f;
    for (; *s; s++) w += (float)glutStrokeWidth(GLUT_STROKE_ROMAN, *s);
    return w * height / 119.05f;
}

void drawText(const char* s, float x, float y, float height,
              float r, float g, float b, float a, int align)
{
    float sc = height / 119.05f;
    float w  = textWidth(s, height);
    if (align == 1) x -= w * 0.5f;
    if (align == 2) x -= w;

    glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    begin2D();
    glEnable(GL_LINE_SMOOTH);

    for (int pass = 0; pass < 2; pass++)
    {
        float off = (pass == 0) ? height * 0.05f : 0.0f;
        if (pass == 0) { glColor4f(0.0f, 0.0f, 0.0f, a * 0.55f); glLineWidth(2.0f + height * 7.0f); }
        else           { glColor4f(r, g, b, a);                  glLineWidth(1.0f + height * 4.5f); }
        glPushMatrix();
            glTranslatef(x + off, y - off - height * 0.36f, 0.0f);
            glScalef(sc, sc, 1.0f);
            for (const char* c = s; *c; c++) glutStrokeCharacter(GLUT_STROKE_ROMAN, *c);
        glPopMatrix();
    }
    glPopAttrib();
}

// ------------------------------------------------------------------
// Particles (juice drops, explosion sparks)
// ------------------------------------------------------------------
struct Particle { float x, y, vx, vy, life, maxLife, r, g, b, size, grav; };
static std::vector<Particle> particles;

void spawnSplash(float x, float y, const float* rgb, int count, float speed)
{
    for (int i = 0; i < count && particles.size() < 700; i++)
    {
        float ang = frand(0.0f, 2.0f * PI);
        float sp  = frand(0.25f, 1.0f) * speed;
        Particle p;
        p.x = x; p.y = y;
        p.vx = cosf(ang) * sp; p.vy = sinf(ang) * sp + 1.0f;
        p.maxLife = p.life = frand(0.5f, 1.1f);
        p.r = rgb[0]; p.g = rgb[1]; p.b = rgb[2];
        p.size = frand(4.0f, 11.0f);
        p.grav = 12.0f;
        particles.push_back(p);
    }
}

void spawnExplosion(float x, float y)
{
    for (int i = 0; i < 90 && particles.size() < 700; i++)
    {
        float ang = frand(0.0f, 2.0f * PI);
        float sp  = frand(1.0f, 11.0f);
        Particle p;
        p.x = x; p.y = y;
        p.vx = cosf(ang) * sp; p.vy = sinf(ang) * sp;
        p.maxLife = p.life = frand(0.5f, 1.4f);
        float k = frand(0.0f, 1.0f);
        if (k < 0.5f)      { p.r = 1.0f; p.g = frand(0.4f, 0.9f); p.b = 0.1f; }
        else if (k < 0.8f) { p.r = 1.0f; p.g = 1.0f; p.b = 0.6f; }
        else               { p.r = 0.25f; p.g = 0.25f; p.b = 0.25f; }
        p.size = frand(6.0f, 18.0f);
        p.grav = 3.0f;
        particles.push_back(p);
    }
}

static bool particleDead(const Particle& p) { return p.life <= 0.0f; }

void drawParticles()
{
    glPushAttrib(GL_ENABLE_BIT | GL_POINT_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    begin2D();
    glEnable(GL_POINT_SMOOTH);
    for (size_t i = 0; i < particles.size(); i++)
    {
        const Particle& p = particles[i];
        float a = clamp01(p.life / p.maxLife);
        glPointSize(2.0f + p.size * a);
        glBegin(GL_POINTS);
            glColor4f(p.r, p.g, p.b, a);
            glVertex2f(p.x, p.y);
        glEnd();
    }
    glPopAttrib();
}

// ------------------------------------------------------------------
// Splats (juice stains on the background, fade away)
// ------------------------------------------------------------------
struct Splat { float x, y, r, g, b, size, age, seed; };
static std::vector<Splat> splats;
static const float SPLAT_LIFE = 5.0f;

void addSplat(float x, float y, const float* rgb, float size)
{
    Splat s;
    s.x = x; s.y = y; s.r = rgb[0]; s.g = rgb[1]; s.b = rgb[2];
    s.size = size; s.age = 0.0f; s.seed = frand(0.0f, 100.0f);
    splats.push_back(s);
    if (splats.size() > 30) splats.erase(splats.begin());
}

static float hash01(float seed, int i)
{
    float v = sinf(seed * 12.9898f + i * 78.233f) * 43758.5453f;
    return v - floorf(v);
}

void drawSplats()
{
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    begin2D();
    for (size_t k = 0; k < splats.size(); k++)
    {
        const Splat& s = splats[k];
        float grow = easeOutCubic(s.age / 0.15f);          // quick spread, then stays
        float a = 0.65f * clamp01(1.0f - s.age / SPLAT_LIFE);
        glColor4f(s.r, s.g, s.b, a);

        const int N = 14;
        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(s.x, s.y);
        for (int i = 0; i <= N; i++)
        {
            float rr = s.size * grow * (0.6f + 0.4f * hash01(s.seed, i % N));
            float an = 2.0f * PI * i / N;
            glVertex2f(s.x + rr * cosf(an), s.y + rr * sinf(an));
        }
        glEnd();

        for (int j = 0; j < 5; j++)   // small drops around
        {
            float an = hash01(s.seed, 20 + j) * 2.0f * PI;
            float d  = s.size * grow * (1.1f + 0.7f * hash01(s.seed, 30 + j));
            fillCircle(s.x + d * cosf(an), s.y + d * sinf(an),
                       s.size * (0.08f + 0.12f * hash01(s.seed, 40 + j)), 10);
        }
    }
    glPopAttrib();
}

// ------------------------------------------------------------------
// Slice flash (short bright line along the blade direction)
// ------------------------------------------------------------------
struct Flash { float x, y, ang, len, age; };
static std::vector<Flash> flashes;
static const float FLASH_LIFE = 0.22f;

void addSliceFlash(float x, float y, float angleDeg, float length)
{
    Flash f = { x, y, angleDeg, length, 0.0f };
    flashes.push_back(f);
}

void drawFlashes()
{
    glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    begin2D();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glEnable(GL_LINE_SMOOTH);
    for (size_t i = 0; i < flashes.size(); i++)
    {
        const Flash& f = flashes[i];
        float t = f.age / FLASH_LIFE;
        float a = 1.0f - t;
        float len = f.len * (0.6f + 0.6f * easeOutCubic(t * 2.0f));
        float c = cosf(f.ang * PI / 180.0f), s = sinf(f.ang * PI / 180.0f);
        glLineWidth(9.0f * a + 1.0f); glColor4f(1.0f, 1.0f, 1.0f, 0.35f * a);
        glBegin(GL_LINES); glVertex2f(f.x - c * len, f.y - s * len); glVertex2f(f.x + c * len, f.y + s * len); glEnd();
        glLineWidth(3.0f * a + 1.0f); glColor4f(1.0f, 1.0f, 1.0f, a);
        glBegin(GL_LINES); glVertex2f(f.x - c * len, f.y - s * len); glVertex2f(f.x + c * len, f.y + s * len); glEnd();
    }
    glPopAttrib();
}

// ------------------------------------------------------------------
// Popups ("COMBO x3" ...): pop in with easeOutBack, float up, fade out
// ------------------------------------------------------------------
struct Popup { std::string text; float x, y, r, g, b, size, age, life; };
static std::vector<Popup> popups;

void addPopup(const char* text, float x, float y, const float* rgb, float size)
{
    Popup p;
    p.text = text; p.x = x; p.y = y; p.r = rgb[0]; p.g = rgb[1]; p.b = rgb[2];
    p.size = size; p.age = 0.0f; p.life = 1.1f;
    popups.push_back(p);
}

void drawPopups()
{
    for (size_t i = 0; i < popups.size(); i++)
    {
        const Popup& p = popups[i];
        float pop = easeOutBack(p.age / 0.3f);
        float a   = clamp01((p.life - p.age) / 0.3f);
        float yy  = p.y + p.age * 0.8f;
        // keep the text inside the screen
        float w = textWidth(p.text.c_str(), p.size * pop);
        float xx = p.x;
        if (xx - w * 0.5f < WORLD_LEFT + 0.3f)  xx = WORLD_LEFT + 0.3f + w * 0.5f;
        if (xx + w * 0.5f > WORLD_RIGHT - 0.3f) xx = WORLD_RIGHT - 0.3f - w * 0.5f;
        drawText(p.text.c_str(), xx, yy, p.size * pop, p.r, p.g, p.b, a, 1);
    }
}

// ------------------------------------------------------------------
// Screen flash + shake (bomb)
// ------------------------------------------------------------------
static float flashA = 0.0f, flashR = 1.0f, flashG = 1.0f, flashB = 1.0f;
static float shakeLeft = 0.0f, shakeTotal = 0.01f;

void screenFlash(float r, float g, float b, float a) { flashR = r; flashG = g; flashB = b; flashA = a; }
void startShake(float seconds)                       { shakeLeft = shakeTotal = seconds; }

void getShake(float* dx, float* dy)
{
    float amp = 0.35f * clamp01(shakeLeft / shakeTotal);
    *dx = (shakeLeft > 0.0f) ? frand(-amp, amp) : 0.0f;
    *dy = (shakeLeft > 0.0f) ? frand(-amp, amp) : 0.0f;
}

void drawScreenFlash()
{
    if (flashA <= 0.01f) return;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    begin2D();
    glColor4f(flashR, flashG, flashB, flashA);
    glBegin(GL_QUADS);
        glVertex2f(WORLD_LEFT - 1, WORLD_BOTTOM - 1); glVertex2f(WORLD_RIGHT + 1, WORLD_BOTTOM - 1);
        glVertex2f(WORLD_RIGHT + 1, WORLD_TOP + 1);   glVertex2f(WORLD_LEFT - 1, WORLD_TOP + 1);
    glEnd();
    glPopAttrib();
}

void juiceColor(int type, float* rgb)
{
    static const float C[4][3] = {
        { 0.95f, 0.15f, 0.12f },  // apple
        { 1.00f, 0.55f, 0.08f },  // orange
        { 0.95f, 0.20f, 0.35f },  // watermelon (red inside)
        { 1.00f, 0.90f, 0.20f }   // lemon
    };
    int t = (type >= 0 && type < FRUIT_TYPE_COUNT) ? type : 0;
    rgb[0] = C[t][0]; rgb[1] = C[t][1]; rgb[2] = C[t][2];
}

// ------------------------------------------------------------------
// Update
// ------------------------------------------------------------------
void initEffects()
{
    resetEffects();
}

void resetEffects()
{
    particles.clear(); splats.clear(); flashes.clear(); popups.clear();
    flashA = 0.0f; shakeLeft = 0.0f;
}

void updateEffects(float dt)
{
    for (size_t i = 0; i < particles.size(); i++)
    {
        Particle& p = particles[i];
        p.vy -= p.grav * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.life -= dt;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(), particleDead), particles.end());

    for (size_t i = 0; i < splats.size(); i++)  splats[i].age += dt;
    for (size_t i = 0; i < flashes.size(); i++) flashes[i].age += dt;
    for (size_t i = 0; i < popups.size(); i++)  popups[i].age += dt;

    for (size_t i = 0; i < splats.size();)  { if (splats[i].age  > SPLAT_LIFE) splats.erase(splats.begin() + i);   else i++; }
    for (size_t i = 0; i < flashes.size();) { if (flashes[i].age > FLASH_LIFE) flashes.erase(flashes.begin() + i); else i++; }
    for (size_t i = 0; i < popups.size();)  { if (popups[i].age  > popups[i].life) popups.erase(popups.begin() + i); else i++; }

    flashA -= dt * 1.6f;
    if (flashA < 0.0f) flashA = 0.0f;
    shakeLeft -= dt;
    if (shakeLeft < 0.0f) shakeLeft = 0.0f;
}

// ------------------------------------------------------------------
// Background themes. Changing the theme is a tween: colours and
// decorations blend smoothly during about 1.2 seconds.
// ------------------------------------------------------------------
struct Theme { const char* name; float top[3]; float bottom[3]; };
static const Theme THEMES[3] = {
    { "Dojo",   { 0.62f, 0.43f, 0.25f }, { 0.30f, 0.17f, 0.09f } },
    { "Night",  { 0.04f, 0.06f, 0.20f }, { 0.12f, 0.16f, 0.38f } },
    { "Sunset", { 0.98f, 0.55f, 0.25f }, { 0.45f, 0.15f, 0.40f } }
};

static int   bgFrom = 0, bgTo = 0;
static float bgT = 1.0f;
static float bgClock = 0.0f;

struct Star { float x, y, phase, size; };
static std::vector<Star> stars;

void updateBackground(float realDt)
{
    bgClock += realDt;
    if (bgT < 1.0f) bgT = std::min(1.0f, bgT + realDt / 1.2f);
    if (stars.empty())
        for (int i = 0; i < 70; i++)
        {
            Star s = { frand(WORLD_LEFT, WORLD_RIGHT), frand(WORLD_BOTTOM + 1, WORLD_TOP),
                       frand(0.0f, 6.28f), frand(1.5f, 4.0f) };
            stars.push_back(s);
        }
}

void nextBackground()
{
    bgFrom = bgTo;
    bgTo   = (bgTo + 1) % 3;
    bgT    = 0.0f;
}

const char* backgroundName() { return THEMES[bgTo].name; }

static void decor(int theme, float a)
{
    if (a <= 0.01f) return;
    if (theme == 0)                       // Dojo: planks, beam, pale sun
    {
        glColor4f(1.0f, 0.85f, 0.6f, 0.10f * a);
        fillCircle(4.6f, 2.6f, 2.6f, 48);
        glLineWidth(2.0f);
        glColor4f(0.0f, 0.0f, 0.0f, 0.18f * a);
        glBegin(GL_LINES);
        for (float x = WORLD_LEFT; x <= WORLD_RIGHT; x += 2.0f)
        { glVertex2f(x, WORLD_BOTTOM); glVertex2f(x, WORLD_TOP); }
        glEnd();
        glColor4f(0.0f, 0.0f, 0.0f, 0.28f * a);
        glBegin(GL_QUADS);
            glVertex2f(WORLD_LEFT, WORLD_BOTTOM); glVertex2f(WORLD_RIGHT, WORLD_BOTTOM);
            glVertex2f(WORLD_RIGHT, WORLD_BOTTOM + 0.9f); glVertex2f(WORLD_LEFT, WORLD_BOTTOM + 0.9f);
        glEnd();
    }
    else if (theme == 1)                  // Night: stars + moon
    {
        for (size_t i = 0; i < stars.size(); i++)
        {
            float tw = 0.5f + 0.5f * sinf(bgClock * 2.0f + stars[i].phase);
            glPointSize(stars[i].size);
            glEnable(GL_POINT_SMOOTH);
            glBegin(GL_POINTS);
                glColor4f(1.0f, 1.0f, 0.9f, (0.35f + 0.55f * tw) * a);
                glVertex2f(stars[i].x, stars[i].y);
            glEnd();
        }
        glColor4f(1.0f, 1.0f, 0.85f, 0.08f * a); fillCircle(-4.8f, 3.4f, 2.0f, 48);
        glColor4f(1.0f, 1.0f, 0.85f, 0.12f * a); fillCircle(-4.8f, 3.4f, 1.5f, 48);
        glColor4f(0.97f, 0.96f, 0.82f, 0.95f * a); fillCircle(-4.8f, 3.4f, 1.1f, 48);
    }
    else                                  // Sunset: big sun on the horizon + cloud bars
    {
        glColor4f(1.0f, 0.9f, 0.4f, 0.10f * a); fillCircle(0.0f, -3.0f, 5.2f, 64);
        glColor4f(1.0f, 0.9f, 0.4f, 0.16f * a); fillCircle(0.0f, -3.0f, 4.0f, 64);
        glColor4f(1.0f, 0.95f, 0.55f, 0.85f * a); fillCircle(0.0f, -3.0f, 2.8f, 64);
        glColor4f(0.30f, 0.08f, 0.30f, 0.45f * a);
        float drift = fmodf(bgClock * 0.25f, 4.0f);
        for (int i = 0; i < 3; i++)
        {
            float cx = -6.0f + i * 5.0f + drift, cy = 2.2f + (i % 2) * 1.5f;
            glBegin(GL_QUADS);
                glVertex2f(cx - 1.6f, cy - 0.12f); glVertex2f(cx + 1.6f, cy - 0.12f);
                glVertex2f(cx + 1.6f, cy + 0.12f); glVertex2f(cx - 1.6f, cy + 0.12f);
            glEnd();
        }
    }
}

void drawBackground()
{
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_POINT_BIT | GL_LINE_BIT);
    begin2D();

    float t = smoothstep01(bgT);
    float top[3], bot[3];
    for (int i = 0; i < 3; i++)
    {
        top[i] = lerpf(THEMES[bgFrom].top[i],    THEMES[bgTo].top[i],    t);
        bot[i] = lerpf(THEMES[bgFrom].bottom[i], THEMES[bgTo].bottom[i], t);
    }
    glBegin(GL_QUADS);
        glColor3fv(bot); glVertex2f(WORLD_LEFT - 1, WORLD_BOTTOM - 1); glVertex2f(WORLD_RIGHT + 1, WORLD_BOTTOM - 1);
        glColor3fv(top); glVertex2f(WORLD_RIGHT + 1, WORLD_TOP + 1);   glVertex2f(WORLD_LEFT - 1, WORLD_TOP + 1);
    glEnd();

    if (bgT < 1.0f) decor(bgFrom, 1.0f - t);
    decor(bgTo, t);
    glPopAttrib();
}
