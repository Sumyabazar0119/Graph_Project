/*
 * fruit.cpp  -  Fruit models + throwing fruit from the bottom of the screen
 * Author: Sumiyabazar
 *
 * Style: CARTOON (toon shading).
 *   1) black outline: the model is drawn a bit bigger in black, only its back faces
 *   2) 3 flat colour bands: normal . light is used as a 1D texture coordinate
 *   3) one white highlight spot on the whole fruit
 * OpenGL lighting is switched off for the fruits, so the look does not depend on
 * the lights of the other teammates.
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


// ------------------------------------------------------------------
// Cartoon (toon) helpers
// ------------------------------------------------------------------

static const float OUTLINE = 0.09f;   // outline thickness (part of the fruit radius)
static bool   gOutline = false;       // true while the black outline pass is drawn
static float  gFruitR  = 1.0f;        // radius of the fruit that is drawn now
static GLuint toonTex  = 0;           // 1D texture with 3 brightness bands

// Light direction in EYE space (up, left, toward the viewer)
static const float LX = -0.45f, LY = 0.55f, LZ = 0.70f;

// 1D texture: texture coordinate s = max(0, normal . light)
//   s > 0.72 -> bright, s > 0.38 -> middle, else dark
static void ensureToonTexture()
{
    if (toonTex != 0) return;

    const int N = 256;
    unsigned char data[N * 3];
    for (int i = 0; i < N; i++)
    {
        float s = (i + 0.5f) / N;
        float v = (s > 0.72f) ? 1.00f : (s > 0.38f ? 0.78f : 0.55f);
        data[i * 3 + 0] = data[i * 3 + 1] = data[i * 3 + 2] = (unsigned char)(v * 255.0f);
    }
    glGenTextures(1, &toonTex);
    glBindTexture(GL_TEXTURE_1D, toonTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_1D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); // hard edges between bands
    glTexParameteri(GL_TEXTURE_1D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_1D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexImage1D(GL_TEXTURE_1D, 0, 3, N, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
}

// Own sphere: every vertex gets a texture coordinate from the light.
// The normal is turned into eye space with the inverse transpose of the
// modelview matrix (so rotation and glScalef are handled correctly).
static void toonSphere(float r, int slices, int stacks)
{
    GLfloat m[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, m);

    float A[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            A[i][j] = m[j * 4 + i];

    float det = A[0][0] * (A[1][1] * A[2][2] - A[1][2] * A[2][1])
              - A[0][1] * (A[1][0] * A[2][2] - A[1][2] * A[2][0])
              + A[0][2] * (A[1][0] * A[2][1] - A[1][1] * A[2][0]);
    if (fabsf(det) < 1e-8f) det = 1e-8f;
    float d = 1.0f / det;

    float inv[3][3];
    inv[0][0] =  (A[1][1] * A[2][2] - A[1][2] * A[2][1]) * d;
    inv[0][1] = -(A[0][1] * A[2][2] - A[0][2] * A[2][1]) * d;
    inv[0][2] =  (A[0][1] * A[1][2] - A[0][2] * A[1][1]) * d;
    inv[1][0] = -(A[1][0] * A[2][2] - A[1][2] * A[2][0]) * d;
    inv[1][1] =  (A[0][0] * A[2][2] - A[0][2] * A[2][0]) * d;
    inv[1][2] = -(A[0][0] * A[1][2] - A[0][2] * A[1][0]) * d;
    inv[2][0] =  (A[1][0] * A[2][1] - A[1][1] * A[2][0]) * d;
    inv[2][1] = -(A[0][0] * A[2][1] - A[0][1] * A[2][0]) * d;
    inv[2][2] =  (A[0][0] * A[1][1] - A[0][1] * A[1][0]) * d;

    float ll = sqrtf(LX * LX + LY * LY + LZ * LZ);
    float lx = LX / ll, ly = LY / ll, lz = LZ / ll;

    for (int i = 0; i < stacks; i++)
    {
        glBegin(GL_QUAD_STRIP);
        for (int j = 0; j <= slices; j++)
        {
            float th = 6.2831853f * j / slices;
            for (int k = 0; k < 2; k++)
            {
                float ph = 3.1415927f * (i + k) / stacks;
                float nx = sinf(ph) * cosf(th);
                float ny = cosf(ph);
                float nz = sinf(ph) * sinf(th);

                // normal in eye space
                float ex = inv[0][0] * nx + inv[1][0] * ny + inv[2][0] * nz;
                float ey = inv[0][1] * nx + inv[1][1] * ny + inv[2][1] * nz;
                float ez = inv[0][2] * nx + inv[1][2] * ny + inv[2][2] * nz;
                float el = sqrtf(ex * ex + ey * ey + ez * ez);
                float s = (el > 0.0f) ? (ex * lx + ey * ly + ez * lz) / el : 0.0f;
                if (s < 0.0f) s = 0.0f;
                if (s > 1.0f) s = 1.0f;

                glTexCoord1f(s);
                glNormal3f(nx, ny, nz);
                glVertex3f(r * nx, r * ny, r * nz);
            }
        }
        glEnd();
    }
}

// Sphere for the colour pass (toon) or for the outline pass (plain gluSphere)
static void sphRaw(float r, int slices, int stacks)
{
    if (gOutline) gluSphere(getQuadric(), r, slices, stacks);
    else          toonSphere(r, slices, stacks);
}

// Main body sphere: a bit bigger in the outline pass
static void sph(float r, int slices, int stacks)
{
    sphRaw(r + (gOutline ? gFruitR * OUTLINE : 0.0f), slices, stacks);
}

// Set the material (colour) used for lighting.
// We also call glColor3f, so it still looks right if GL_COLOR_MATERIAL is on.
static void setMaterial(float r, float g, float b, float shininess, float spec)
{
    if (gOutline) { glColor3f(0.10f, 0.06f, 0.04f); return; } // outline pass: black only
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
    setMaterial(0.95f, 0.12f, 0.10f, 60.0f, 0.6f);
    glPushMatrix();
        applyBodyScale(APPLE);
        sph(r, SLICES, STACKS);
    glPopMatrix();

    // brown stem: gluCylinder goes along +z, so rotate it to point up (+y)
    float g = gOutline ? r * 0.05f : 0.0f;
    setMaterial(0.40f, 0.22f, 0.06f, 5.0f, 0.1f);
    glPushMatrix();
        glTranslatef(0.0f, r * 0.75f, 0.0f);
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
        glTexCoord1f(0.9f);                           // flat colour for the stem
        gluCylinder(q, r * 0.06f + g, r * 0.04f + g, r * 0.45f + g, 8, 1);
    glPopMatrix();

    // green leaf: a very flat sphere next to the stem (bigger in the outline pass)
    setMaterial(0.20f, 0.75f, 0.15f, 20.0f, 0.2f);
    glPushMatrix();
        glTranslatef(r * 0.22f, r * 1.05f, 0.0f);
        glRotatef(-30.0f, 0.0f, 0.0f, 1.0f);
        if (gOutline) glScalef(0.28f * 1.3f, 0.10f * 2.4f, 0.15f * 1.5f);
        else          glScalef(0.28f, 0.10f, 0.15f);
        sphRaw(r, 12, 8);
    glPopMatrix();
}

static void drawOrange(float r)
{
    setMaterial(1.00f, 0.55f, 0.05f, 30.0f, 0.3f);
    sph(r, SLICES, STACKS);

    // small dark green spot on top where the stem was
    if (!gOutline)
    {
        setMaterial(0.25f, 0.50f, 0.10f, 5.0f, 0.1f);
        glPushMatrix();
            glTranslatef(0.0f, r * 0.97f, 0.0f);
            glScalef(1.0f, 0.4f, 1.0f);
            sphRaw(r * 0.10f, 8, 6);
        glPopMatrix();
    }
}

static void drawWatermelon(float r)
{
    // light green body
    setMaterial(0.30f, 0.78f, 0.25f, 40.0f, 0.4f);
    sph(r, SLICES, STACKS);

    // dark stripes: thin sphere slices (squashed in x), a little bigger than
    // the body, rotated around the y axis like the lines on a globe
    if (!gOutline)
    {
        setMaterial(0.08f, 0.42f, 0.14f, 40.0f, 0.4f);
        const int STRIPES = 8;
        for (int i = 0; i < STRIPES; i++)
        {
            glPushMatrix();
                glRotatef(i * 360.0f / STRIPES, 0.0f, 1.0f, 0.0f);
                glScalef(0.30f, 1.0f, 1.0f);
                sphRaw(r * 1.03f, SLICES, STACKS);
            glPopMatrix();
        }
    }
}

static void drawLemon(float r)
{
    setMaterial(1.00f, 0.92f, 0.15f, 50.0f, 0.5f);
    glPushMatrix();
        applyBodyScale(LEMON);
        sph(r, SLICES, STACKS);
    glPopMatrix();

    // two small pointy tips at both ends
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
            glTranslatef(s * r * 1.32f, 0.0f, 0.0f);
            glScalef(1.6f, 1.0f, 1.0f);
            sphRaw(gOutline ? r * 0.24f : r * 0.14f, 10, 6);
        glPopMatrix();
    }
}

static void drawFruitModel(int type, float r)
{
    gFruitR = r;
    switch (type)
    {
        case APPLE:      drawApple(r);      break;
        case ORANGE:     drawOrange(r);     break;
        case WATERMELON: drawWatermelon(r); break;
        case LEMON:      drawLemon(r);      break;
    }
}

// Cartoon look = black outline pass + 3-band colour pass.
// Call it with the model matrix already set (translate, rotate ...).
static void drawFruitToon(int type, float r)
{
    // 1) outline: draw only the BACK faces, bigger, in black
    gOutline = true;
    glDisable(GL_TEXTURE_1D);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);
    drawFruitModel(type, r);

    // 2) colour: texture = 3 brightness bands, multiplied by the fruit colour
    gOutline = false;
    glDisable(GL_CULL_FACE);
    ensureToonTexture();
    glEnable(GL_TEXTURE_1D);
    glBindTexture(GL_TEXTURE_1D, toonTex);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    drawFruitModel(type, r);
    glDisable(GL_TEXTURE_1D);
}

// White highlight spot (always up-left, facing the camera)
static void drawHighlight(float r)
{
    glColor3f(1.0f, 1.0f, 1.0f);
    glPushMatrix();
        glTranslatef(-r * 0.38f, r * 0.40f, r * 1.02f);
        glRotatef(35.0f, 0.0f, 0.0f, 1.0f);
        glScalef(1.0f, 0.55f, 1.0f);
        gluDisk(getQuadric(), 0.0f, r * 0.15f, 16, 1);
    glPopMatrix();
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
    // save the state so we do not change other people's drawing
    glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT | GL_POLYGON_BIT | GL_TEXTURE_BIT);
    glDisable(GL_LIGHTING);          // toon look does not use OpenGL lights
    glEnable(GL_NORMALIZE);          // keeps normals correct after glScalef

    glPushMatrix();
        glTranslatef(f.x, f.y, f.z);
        glPushMatrix();
            glRotatef(f.angle, 0.0f, 0.0f, 1.0f); // spin around the axis facing the camera
            glRotatef(20.0f, 1.0f, 0.0f, 0.0f);    // small tilt so it looks 3D
            drawFruitToon(f.type, f.radius);
        glPopMatrix();
        drawHighlight(f.radius);
    glPopMatrix();

    glPopAttrib();
}

// side 0 = left half (x <= 0 in fruit space), side 1 = right half (x >= 0).
// The slicing code can make two copies of the fruit, give them different
// vx / spin, and call drawFruitHalf(copyA, 0) and drawFruitHalf(copyB, 1).
void drawFruitHalf(const Fruit& f, int side)
{
    glPushAttrib(GL_ENABLE_BIT | GL_LIGHTING_BIT | GL_CURRENT_BIT | GL_TRANSFORM_BIT
                 | GL_POLYGON_BIT | GL_TEXTURE_BIT);
    glDisable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);

    glPushMatrix();
        glTranslatef(f.x, f.y, f.z);
        glRotatef(f.angle, 0.0f, 0.0f, 1.0f);
        // turn the half a little toward the camera so we can see the inside
        glRotatef(side == 0 ? -40.0f : 40.0f, 0.0f, 1.0f, 0.0f);

        // 1) skin (outline + colour): a clip plane cuts away one half.
        //    OpenGL keeps the points where a*x + b*y + c*z + d >= 0.
        GLdouble plane[4] = { side == 0 ? -1.0 : 1.0, 0.0, 0.0, 0.0 };
        glClipPlane(GL_CLIP_PLANE0, plane);
        glEnable(GL_CLIP_PLANE0);
        drawFruitToon(f.type, f.radius);
        glDisable(GL_CLIP_PLANE0);

        // 2) flat inside face on the cut (x = 0 plane), facing out of the half.
        //    Same scale as the body (lemon is long, apple is flat), then turn
        //    gluDisk (faces +z) to face +x (left half) or -x (right half).
        glDisable(GL_CULL_FACE);
        applyBodyScale(f.type);
        glRotatef(side == 0 ? 90.0f : -90.0f, 0.0f, 1.0f, 0.0f);

        // black ring behind the cut face = outline of the inside
        glColor3f(0.10f, 0.06f, 0.04f);
        glPushMatrix();
            glTranslatef(0.0f, 0.0f, -f.radius * 0.02f);
            gluDisk(getQuadric(), 0.0f, f.radius * (1.0f + OUTLINE), SLICES, 1);
        glPopMatrix();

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
