/*
 * fruit.cpp  -  Fruit models + throwing fruit from the bottom of the screen
 * Author: Sumiyabazar
 *
 * Physics (simple projectile motion):
 *     vy = vy - g*dt        gravity slows the fruit going up, then pulls it down
 *     x  = x + vx*dt
 *     y  = y + vy*dt
 * To reach height h we need start speed vy = sqrt(2*g*h)   (from v^2 = 2*g*h).
 */
#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

#include <cstdlib>
#include <cmath>
#include <ctime>
#include <algorithm>

#include "fruit.h"

std::vector<Fruit> fruits;
float FRUIT_GRAVITY = 12.0f;
float DIFFICULTY_RAMP_TIME = 120.0f; // after 2 minutes the game is at max difficulty

// Visible game area (world units)
static float worldLeft = -8.0f, worldRight = 8.0f;
static float worldBottom = -6.0f, worldTop = 6.0f;

// Spawner state
static float gameTime   = 0.0f; // seconds since the game started
static float spawnTimer = 1.0f; // seconds until the next wave
static int   missedFruits = 0;

// One quadric object is enough for all gluSphere / gluCylinder / gluDisk calls
static GLUquadric* quad = 0;

static const int SLICES = 24;
static const int STACKS = 16;

// ------------------------------------------------------------------
// Small helpers
// ------------------------------------------------------------------

// Random float between a and b
static float randRange(float a, float b)
{
    return a + (b - a) * (float)rand() / (float)RAND_MAX;
}

static GLUquadric* getQuadric()
{
    if (quad == 0)
    {
        quad = gluNewQuadric();
        gluQuadricNormals(quad, GLU_SMOOTH); // smooth normals for lighting
    }
    return quad;
}

// Set the material (colour) used for lighting.
// We also call glColor3f, so it still looks right if GL_COLOR_MATERIAL is on.
static void setMaterial(float r, float g, float b, float shininess, float spec)
{
    GLfloat ambient[]  = { r * 0.35f, g * 0.35f, b * 0.35f, 1.0f };
    GLfloat diffuse[]  = { r, g, b, 1.0f };
    GLfloat specular[] = { spec, spec, spec, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT,   ambient);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE,   diffuse);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR,  specular);
    glMaterialf (GL_FRONT_AND_BACK, GL_SHININESS, shininess);
    glColor3f(r, g, b);
}

// Base size of each fruit type (for a world that is 12 units tall)
static float baseRadius(int type)
{
    switch (type)
    {
        case APPLE:      return 0.60f;
        case ORANGE:     return 0.60f;
        case WATERMELON: return 0.95f;
        case LEMON:      return 0.48f;
    }
    return 0.6f;
}

// Lemon is a sphere stretched along x, apple is a bit flat.
// The same scale is used for the body and for the cut face.
static void applyBodyScale(int type)
{
    if (type == LEMON) glScalef(1.35f, 1.0f, 1.0f);
    if (type == APPLE) glScalef(1.0f, 0.92f, 1.0f);
}

// ------------------------------------------------------------------
// Fruit models (outside skin). Model is centred at (0,0,0), size r.
// ------------------------------------------------------------------

static void drawApple(float r)
{
    GLUquadric* q = getQuadric();

    // red body
    setMaterial(0.80f, 0.05f, 0.05f, 60.0f, 0.6f);
    glPushMatrix();
        applyBodyScale(APPLE);
        gluSphere(q, r, SLICES, STACKS);
    glPopMatrix();

    // brown stem: gluCylinder goes along +z, so rotate it to point up (+y)
    setMaterial(0.35f, 0.20f, 0.05f, 5.0f, 0.1f);
    glPushMatrix();
        glTranslatef(0.0f, r * 0.75f, 0.0f);
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
        gluCylinder(q, r * 0.06f, r * 0.04f, r * 0.45f, 8, 1);
    glPopMatrix();

    // green leaf: a very flat sphere next to the stem
    setMaterial(0.15f, 0.60f, 0.10f, 20.0f, 0.2f);
    glPushMatrix();
        glTranslatef(r * 0.22f, r * 1.05f, 0.0f);
        glRotatef(-30.0f, 0.0f, 0.0f, 1.0f);
        glScalef(0.28f, 0.10f, 0.15f);
        gluSphere(q, r, 12, 8);
    glPopMatrix();
}

static void drawOrange(float r)
{
    GLUquadric* q = getQuadric();

    setMaterial(1.00f, 0.50f, 0.00f, 30.0f, 0.3f);
    gluSphere(q, r, SLICES, STACKS);

    // small dark green spot on top where the stem was
    setMaterial(0.20f, 0.35f, 0.05f, 5.0f, 0.1f);
    glPushMatrix();
        glTranslatef(0.0f, r * 0.97f, 0.0f);
        glScalef(1.0f, 0.4f, 1.0f);
        gluSphere(q, r * 0.10f, 8, 6);
    glPopMatrix();
}

static void drawWatermelon(float r)
{
    GLUquadric* q = getQuadric();

    // light green body
    setMaterial(0.25f, 0.65f, 0.20f, 40.0f, 0.4f);
    gluSphere(q, r, SLICES, STACKS);

    // dark stripes: thin sphere slices (squashed in x), a little bigger than
    // the body, rotated around the y axis like the lines on a globe
    setMaterial(0.05f, 0.30f, 0.05f, 40.0f, 0.4f);
    const int STRIPES = 8;
    for (int i = 0; i < STRIPES; i++)
    {
        glPushMatrix();
            glRotatef(i * 360.0f / STRIPES, 0.0f, 1.0f, 0.0f);
            glScalef(0.30f, 1.0f, 1.0f);
            gluSphere(q, r * 1.03f, SLICES, STACKS);
        glPopMatrix();
    }
}

static void drawLemon(float r)
{
    GLUquadric* q = getQuadric();

    setMaterial(1.00f, 0.90f, 0.10f, 50.0f, 0.5f);
    glPushMatrix();
        applyBodyScale(LEMON);
        gluSphere(q, r, SLICES, STACKS);
    glPopMatrix();

    // two small pointy tips at both ends
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
            glTranslatef(s * r * 1.32f, 0.0f, 0.0f);
            glScalef(1.6f, 1.0f, 1.0f);
            gluSphere(q, r * 0.14f, 10, 6);
        glPopMatrix();
    }
}

static void drawFruitModel(int type, float r)
{
    switch (type)
    {
        case APPLE:      drawApple(r);      break;
        case ORANGE:     drawOrange(r);     break;
        case WATERMELON: drawWatermelon(r); break;
        case LEMON:      drawLemon(r);      break;
    }
}

// ------------------------------------------------------------------
// Inside of a cut fruit: a flat round face drawn with gluDisk.
// gluDisk lies in the z = 0 plane and faces +z.
// ------------------------------------------------------------------

// Orange / lemon inside: wedges (segments) in two shades + white skin ring
static void drawCitrusFace(float r, float skinR, float skinG, float skinB,
                           float r1, float g1, float b1)
{
    GLUquadric* q = getQuadric();
    const int SEGMENTS = 10;
    float step = 360.0f / SEGMENTS;
    for (int i = 0; i < SEGMENTS; i++)
    {
        float k = (i % 2 == 0) ? 1.0f : 0.85f; // every second wedge a bit darker
        setMaterial(r1 * k, g1 * k, b1 * k, 10.0f, 0.1f);
        gluPartialDisk(q, r * 0.08f, r * 0.84f, 4, 1, i * step + 2.0f, step - 4.0f);
    }
    setMaterial(1.0f, 0.97f, 0.90f, 10.0f, 0.1f); // white centre and white pith
    gluDisk(q, 0.0f, r * 0.08f, 12, 1);
    gluDisk(q, r * 0.84f, r * 0.92f, SLICES, 1);
    setMaterial(skinR, skinG, skinB, 10.0f, 0.1f); // skin
    gluDisk(q, r * 0.92f, r, SLICES, 1);
}

static void drawCutFace(int type, float r)
{
    GLUquadric* q = getQuadric();

    switch (type)
    {
        case APPLE:
            setMaterial(1.0f, 0.95f, 0.75f, 10.0f, 0.1f); // cream flesh
            gluDisk(q, 0.0f, r * 0.95f, SLICES, 1);
            setMaterial(0.80f, 0.05f, 0.05f, 10.0f, 0.1f); // red skin ring
            gluDisk(q, r * 0.95f, r, SLICES, 1);
            setMaterial(0.35f, 0.20f, 0.05f, 10.0f, 0.1f); // brown seeds
            for (int i = 0; i < 4; i++)
            {
                glPushMatrix();
                    glRotatef(45.0f + i * 90.0f, 0.0f, 0.0f, 1.0f);
                    glTranslatef(r * 0.18f, 0.0f, 0.0f);
                    glScalef(1.8f, 1.0f, 0.4f);
                    gluSphere(q, r * 0.05f, 8, 4);
                glPopMatrix();
            }
            break;

        case ORANGE:
            drawCitrusFace(r, 1.0f, 0.5f, 0.0f, 1.0f, 0.65f, 0.15f);
            break;

        case LEMON:
            drawCitrusFace(r, 1.0f, 0.9f, 0.1f, 1.0f, 0.95f, 0.55f);
            break;

        case WATERMELON:
            setMaterial(0.95f, 0.20f, 0.25f, 10.0f, 0.1f); // red flesh
            gluDisk(q, 0.0f, r * 0.82f, SLICES, 1);
            setMaterial(0.90f, 1.00f, 0.80f, 10.0f, 0.1f); // white-green rind
            gluDisk(q, r * 0.82f, r * 0.90f, SLICES, 1);
            setMaterial(0.05f, 0.30f, 0.05f, 10.0f, 0.1f); // dark green skin
            gluDisk(q, r * 0.90f, r, SLICES, 1);
            setMaterial(0.05f, 0.05f, 0.05f, 30.0f, 0.4f); // black seeds
            for (int i = 0; i < 7; i++)
            {
                glPushMatrix();
                    glRotatef(i * 360.0f / 7.0f, 0.0f, 0.0f, 1.0f);
                    glTranslatef(r * 0.50f, 0.0f, 0.0f);
                    glScalef(1.8f, 1.0f, 0.4f);
                    gluSphere(q, r * 0.05f, 8, 4);
                glPopMatrix();
            }
            break;
    }
}

// ------------------------------------------------------------------
// Public drawing functions
// ------------------------------------------------------------------

void drawFruit(const Fruit& f)
{
    // save lighting/material state so we do not change other people's drawing
    glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT);
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);          // keeps normals correct after glScalef
    glDisable(GL_COLOR_MATERIAL);    // so that glMaterialfv is really used

    glPushMatrix();
        glTranslatef(f.x, f.y, f.z);
        glRotatef(f.angle, 0.0f, 0.0f, 1.0f); // spin around the axis facing the camera
        glRotatef(20.0f, 1.0f, 0.0f, 0.0f);    // small tilt so it looks 3D
        drawFruitModel(f.type, f.radius);
    glPopMatrix();

    glPopAttrib();
}

// side 0 = left half (x <= 0 in fruit space), side 1 = right half (x >= 0).
// The slicing code can make two copies of the fruit, give them different
// vx / spin, and call drawFruitHalf(copyA, 0) and drawFruitHalf(copyB, 1).
void drawFruitHalf(const Fruit& f, int side)
{
    glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT | GL_TRANSFORM_BIT);
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);
    glDisable(GL_COLOR_MATERIAL);

    glPushMatrix();
        glTranslatef(f.x, f.y, f.z);
        glRotatef(f.angle, 0.0f, 0.0f, 1.0f);
        // turn the half a little toward the camera so we can see the inside
        glRotatef(side == 0 ? -40.0f : 40.0f, 0.0f, 1.0f, 0.0f);

        // 1) skin: draw the whole model, but a clip plane cuts away one half.
        //    OpenGL keeps the points where a*x + b*y + c*z + d >= 0.
        GLdouble plane[4] = { side == 0 ? -1.0 : 1.0, 0.0, 0.0, 0.0 };
        glClipPlane(GL_CLIP_PLANE0, plane);
        glEnable(GL_CLIP_PLANE0);
        drawFruitModel(f.type, f.radius);
        glDisable(GL_CLIP_PLANE0);

        // 2) flat inside face on the cut (x = 0 plane), facing out of the half.
        //    Use the same scale as the body (lemon is long, apple is flat),
        //    then turn gluDisk (faces +z) to face +x (left half) or -x (right half).
        applyBodyScale(f.type);
        glRotatef(side == 0 ? 90.0f : -90.0f, 0.0f, 1.0f, 0.0f);
        drawCutFace(f.type, f.radius);
    glPopMatrix();

    glPopAttrib();
}

void drawAllFruits()
{
    for (size_t i = 0; i < fruits.size(); i++)
        if (fruits[i].alive && !fruits[i].sliced)
            drawFruit(fruits[i]);
}

// ------------------------------------------------------------------
// Setup
// ------------------------------------------------------------------

void setFruitWorld(float left, float right, float bottom, float top)
{
    worldLeft = left;   worldRight = right;
    worldBottom = bottom; worldTop = top;
}

void initFruits()
{
    srand((unsigned)time(0));
    resetFruits();
}

void resetFruits()
{
    fruits.clear();
    gameTime = 0.0f;
    spawnTimer = 1.0f;
    missedFruits = 0;
}

// ------------------------------------------------------------------
// Spawning
// ------------------------------------------------------------------

void spawnFruitOfType(int type)
{
    float W = worldRight - worldLeft;
    float H = worldTop - worldBottom;

    Fruit f;
    f.type   = type;
    f.radius = baseRadius(type) * (H / 12.0f) * randRange(0.9f, 1.1f);
    f.sliced = false;
    f.alive  = true;

    // start just below the bottom edge at a random x (not too close to the sides)
    f.x = randRange(worldLeft + 0.15f * W, worldRight - 0.15f * W);
    f.y = worldBottom - f.radius;
    f.z = 0.0f;

    // highest point: 60% .. 85% of the screen height
    float peakY = worldBottom + randRange(0.60f, 0.85f) * H;
    float h = peakY - f.y;
    f.vy = sqrtf(2.0f * FRUIT_GRAVITY * h);

    // time to reach the top is vy / g. Choose vx so the fruit moves
    // toward (a point near) the centre during that time.
    float tPeak = f.vy / FRUIT_GRAVITY;
    float targetX = (worldLeft + worldRight) * 0.5f + randRange(-0.15f, 0.15f) * W;
    f.vx = (targetX - f.x) / tPeak * randRange(0.5f, 1.0f);

    // it falls back down after about 2*tPeak; keep that landing point on screen
    float landX = f.x + f.vx * 2.0f * tPeak;
    float maxX = worldRight - 0.1f * W, minX = worldLeft + 0.1f * W;
    if (landX > maxX) f.vx = (maxX - f.x) / (2.0f * tPeak);
    if (landX < minX) f.vx = (minX - f.x) / (2.0f * tPeak);

    // random rotation
    f.angle = randRange(0.0f, 360.0f);
    f.spin  = randRange(60.0f, 240.0f) * (rand() % 2 == 0 ? 1.0f : -1.0f);

    fruits.push_back(f);
}

void spawnFruit()
{
    spawnFruitOfType(rand() % FRUIT_TYPE_COUNT);
}

// ------------------------------------------------------------------
// Update
// ------------------------------------------------------------------

static bool isDead(const Fruit& f) { return !f.alive; }

void updateFruits(float dt)
{
    for (size_t i = 0; i < fruits.size(); i++)
    {
        Fruit& f = fruits[i];
        if (!f.alive) continue;

        f.vy    -= FRUIT_GRAVITY * dt; // gravity
        f.x     += f.vx * dt;
        f.y     += f.vy * dt;
        f.angle += f.spin * dt;

        // falling down and fully below the screen -> dead
        if (f.vy < 0.0f && f.y + f.radius * 1.5f < worldBottom)
        {
            f.alive = false;
            if (!f.sliced) missedFruits++;
        }
    }

    // remove dead fruits safely (erase-remove idiom, no invalid iterators)
    fruits.erase(std::remove_if(fruits.begin(), fruits.end(), isDead), fruits.end());
}

// ------------------------------------------------------------------
// Difficulty: grows from 0 to 1 during DIFFICULTY_RAMP_TIME seconds.
// Harder = shorter time between waves and more fruits per wave.
// ------------------------------------------------------------------

float getFruitDifficulty()
{
    float d = gameTime / DIFFICULTY_RAMP_TIME;
    return d > 1.0f ? 1.0f : d;
}

void setFruitDifficulty(float d)
{
    if (d < 0.0f) d = 0.0f;
    if (d > 1.0f) d = 1.0f;
    gameTime = d * DIFFICULTY_RAMP_TIME;
}

float getSpawnInterval()
{
    return 2.2f - 1.4f * getFruitDifficulty(); // 2.2 s (easy) .. 0.8 s (hard)
}

int getMaxFruitsPerWave()
{
    return 1 + (int)(getFruitDifficulty() * 4.0f); // 1 (easy) .. 5 (hard)
}

void updateFruitSpawner(float dt)
{
    gameTime   += dt;
    spawnTimer -= dt;
    if (spawnTimer <= 0.0f)
    {
        int count = 1 + rand() % getMaxFruitsPerWave();
        for (int i = 0; i < count; i++)
            spawnFruit();
        spawnTimer = getSpawnInterval() * randRange(0.8f, 1.2f);
    }
}

int getMissedFruitCount()
{
    return missedFruits;
}
