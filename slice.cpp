/*
 * slice.cpp  -  Mouse blade, hit test, fruit halves, score and combo
 * Author: Amgalan
 */
#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

#include <cmath>
#include <vector>

#include "slice.h"
#include "fruit.h"
#include "effects.h"

std::vector<SliceEvent> sliceEvents;
int scoreMultiplier = 1;

struct TrailPt { float x, y, age; };
struct Piece   { Fruit f; int side; };

static std::vector<BladeSeg> pendingSegs;   // collected by the mouse callbacks
static std::vector<BladeSeg> frameSegs;     // the ones used in this frame
static std::vector<TrailPt>  trail;
static std::vector<Piece>    pieces;

static bool  bladeDown = false;
static float lastX = 0.0f, lastY = 0.0f;
static int   score = 0;
static int   swipeCount = 0;
static float swipeTimer = 0.0f;
static bool  fruitSlicing = true;
static int   bladeStyle = 0;

static const float TRAIL_LIFE = 0.28f;
static const float PI = 3.14159265f;

void initSlice() { resetSlice(); }

void resetSlice()
{
    pendingSegs.clear(); frameSegs.clear(); trail.clear(); pieces.clear();
    sliceEvents.clear();
    score = 0; swipeCount = 0; swipeTimer = 0.0f;
}

// ------------------------------------------------------------------
// Mouse
// ------------------------------------------------------------------
void sliceMouseDown(float x, float y)
{
    bladeDown = true;
    lastX = x; lastY = y;
    swipeCount = 0;
    TrailPt t = { x, y, 0.0f };
    trail.push_back(t);
    BladeSeg s = { x, y, x, y };      // a click is a very short cut
    pendingSegs.push_back(s);
}

void sliceMouseMove(float x, float y)
{
    if (!bladeDown) return;
    float dx = x - lastX, dy = y - lastY;
    if (dx * dx + dy * dy < 0.0004f) return;   // ignore tiny moves
    BladeSeg s = { lastX, lastY, x, y };
    pendingSegs.push_back(s);
    TrailPt t = { x, y, 0.0f };
    trail.push_back(t);
    lastX = x; lastY = y;
}

void sliceMouseUp()
{
    bladeDown = false;
    swipeCount = 0;
}

bool isBladeDown() { return bladeDown; }
void setFruitSlicingEnabled(bool on) { fruitSlicing = on; }

// ------------------------------------------------------------------
// Hit test: distance from the circle centre to the segment <= radius
// ------------------------------------------------------------------
bool segmentHitsCircle(float x0, float y0, float x1, float y1, float cx, float cy, float r)
{
    float dx = x1 - x0, dy = y1 - y0;
    float len2 = dx * dx + dy * dy;
    float t = 0.0f;
    if (len2 > 1e-8f)
    {
        t = ((cx - x0) * dx + (cy - y0) * dy) / len2;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
    }
    float px = x0 + t * dx - cx;
    float py = y0 + t * dy - cy;
    return px * px + py * py <= r * r;
}

bool bladeHitsCircle(float cx, float cy, float r)
{
    for (size_t i = 0; i < frameSegs.size(); i++)
        if (segmentHitsCircle(frameSegs[i].x0, frameSegs[i].y0, frameSegs[i].x1, frameSegs[i].y1, cx, cy, r))
            return true;
    return false;
}

const std::vector<BladeSeg>& getBladeSegments() { return frameSegs; }

// ------------------------------------------------------------------
// Cutting one fruit: two halves fly apart, perpendicular to the blade
// ------------------------------------------------------------------
static void cutFruit(Fruit& f, const BladeSeg& s)
{
    float bladeAng = atan2f(s.y1 - s.y0, s.x1 - s.x0) * 180.0f / PI;
    if (s.x1 == s.x0 && s.y1 == s.y0) bladeAng = 90.0f;   // plain click: vertical cut

    f.sliced = true;
    f.alive  = false;

    swipeCount++;
    swipeTimer = 0.4f;
    int pts = swipeCount * scoreMultiplier;   // 1st fruit 1 point, 2nd 2 points, ...
    addScore(pts);

    // the cut plane of drawFruitHalf is the local y axis, so turn the fruit
    // until this axis is parallel to the blade
    float a = bladeAng - 90.0f;
    float nx = cosf(a * PI / 180.0f), ny = sinf(a * PI / 180.0f);   // local +x direction

    for (int side = 0; side < 2; side++)
    {
        Piece p;
        p.f = f;
        p.f.angle  = a;
        p.f.sliced = true;
        p.f.alive  = true;
        float dir = (side == 1) ? 1.0f : -1.0f;
        p.f.vx = f.vx * 0.6f + dir * nx * 2.6f;
        p.f.vy = f.vy * 0.6f + dir * ny * 2.6f;
        p.f.spin = dir * frand(60.0f, 160.0f);
        p.side = side;
        pieces.push_back(p);
    }

    SliceEvent e = { f.x, f.y, f.type, bladeAng, swipeCount, pts };
    sliceEvents.push_back(e);
}

// ------------------------------------------------------------------
// Update
// ------------------------------------------------------------------
void updateSlice(float dtReal, float dtGame)
{
    sliceEvents.clear();
    frameSegs = pendingSegs;
    pendingSegs.clear();

    swipeTimer -= dtReal;
    if (swipeTimer <= 0.0f) swipeCount = 0;

    // trail fades with real time
    for (size_t i = 0; i < trail.size(); i++) trail[i].age += dtReal;
    while (!trail.empty() && trail.front().age > TRAIL_LIFE) trail.erase(trail.begin());

    // hit test: every fruit against every blade segment of this frame
    if (fruitSlicing)
    {
        for (size_t i = 0; i < fruits.size(); i++)
        {
            Fruit& f = fruits[i];
            if (!f.alive || f.sliced) continue;
            for (size_t k = 0; k < frameSegs.size(); k++)
            {
                const BladeSeg& s = frameSegs[k];
                if (segmentHitsCircle(s.x0, s.y0, s.x1, s.y1, f.x, f.y, f.radius * 1.05f))
                {
                    cutFruit(f, s);
                    break;
                }
            }
        }
    }

    // halves fall with gravity
    for (size_t i = 0; i < pieces.size(); i++)
    {
        Fruit& f = pieces[i].f;
        f.vy    -= FRUIT_GRAVITY * dtGame;
        f.x     += f.vx * dtGame;
        f.y     += f.vy * dtGame;
        f.angle += f.spin * dtGame;
    }
    for (size_t i = 0; i < pieces.size();)
    {
        if (pieces[i].f.y < WORLD_BOTTOM - 3.0f) pieces.erase(pieces.begin() + i);
        else i++;
    }
}

void drawPieces()
{
    for (size_t i = 0; i < pieces.size(); i++)
        drawFruitHalf(pieces[i].f, pieces[i].side);
}

// ------------------------------------------------------------------
// Score
// ------------------------------------------------------------------
int  getScore()      { return score; }
void addScore(int n) { score += n; }

// ------------------------------------------------------------------
// Blade drawing: a tapered strip, drawn 3 times (wide + faint -> thin + bright)
// ------------------------------------------------------------------
struct BladeStyle { const char* name; float glow[3]; float core[3]; };
static const BladeStyle STYLES[4] = {
    { "Ice",     { 0.20f, 0.75f, 1.00f }, { 0.90f, 1.00f, 1.00f } },
    { "Fire",    { 1.00f, 0.35f, 0.05f }, { 1.00f, 0.95f, 0.55f } },
    { "Gold",    { 1.00f, 0.75f, 0.10f }, { 1.00f, 1.00f, 0.80f } },
    { "Rainbow", { 0.0f, 0.0f, 0.0f },    { 1.00f, 1.00f, 1.00f } }
};

void nextBladeStyle()        { bladeStyle = (bladeStyle + 1) % 4; }
const char* bladeStyleName() { return STYLES[bladeStyle].name; }

void drawBlade()
{
    size_t n = trail.size();
    if (n < 2) return;

    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_1D);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);          // glow adds up

    const float MAXW = 0.22f;
    static const float widthK[3] = { 3.0f, 1.7f, 0.65f };
    static const float alphaK[3] = { 0.18f, 0.38f, 1.00f };

    for (int pass = 0; pass < 3; pass++)
    {
        glBegin(GL_TRIANGLE_STRIP);
        for (size_t i = 0; i < n; i++)
        {
            const TrailPt& p = trail[i];
            const TrailPt& a = trail[i == 0 ? 0 : i - 1];
            const TrailPt& b = trail[i + 1 < n ? i + 1 : n - 1];
            float dx = b.x - a.x, dy = b.y - a.y;
            float l = sqrtf(dx * dx + dy * dy);
            if (l < 1e-6f) { dx = 1.0f; dy = 0.0f; l = 1.0f; }
            float nx = -dy / l, ny = dx / l;

            float life = 1.0f - p.age / TRAIL_LIFE;
            if (life < 0.0f) life = 0.0f;
            float w = MAXW * life * widthK[pass];

            float col[3];
            if (bladeStyle == 3)
            {
                hsvToRgb(0.9f * i / n + glutGet(GLUT_ELAPSED_TIME) * 0.0006f, pass == 2 ? 0.25f : 0.9f, 1.0f, col);
            }
            else
            {
                const float* c = (pass == 2) ? STYLES[bladeStyle].core : STYLES[bladeStyle].glow;
                col[0] = c[0]; col[1] = c[1]; col[2] = c[2];
            }
            glColor4f(col[0], col[1], col[2], alphaK[pass] * life);
            glVertex2f(p.x + nx * w, p.y + ny * w);
            glVertex2f(p.x - nx * w, p.y - ny * w);
        }
        glEnd();
    }
    glPopAttrib();
}
