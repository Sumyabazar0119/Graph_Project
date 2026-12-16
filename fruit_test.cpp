/*
 * fruit_test.cpp  -  Small test program for fruit.cpp (Sumiyabazar)
 *
 * Only built in the "FruitTest" target of Team_Project.cbp.
 * It does NOT use main.cpp or the other teammates' code.
 *
 * Keys:
 *   SPACE  throw one random fruit
 *   1..4   throw apple / orange / watermelon / lemon
 *   a      auto spawner on/off (difficulty grows over time)
 *   + / -  difficulty up / down
 *   s      cut every fruit on screen (only to test drawFruitHalf)
 *   h      show the four fruits and their halves standing still
 *   r      reset
 *   ESC/q  quit
 */
#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "fruit.h"

static bool autoSpawn = true;
static bool showcase  = false;
static int  lastTime  = 0;
static int  winW = 800, winH = 600;

// Test-only halves: a copy of the fruit + which side to draw.
// (The real slicing is done by Amgalan's code.)
struct TestHalf { Fruit f; int side; };
static std::vector<TestHalf> halves;

static void sliceAllForTest()
{
    for (size_t i = 0; i < fruits.size(); i++)
    {
        Fruit& f = fruits[i];
        if (f.sliced) continue;
        f.sliced = true;
        for (int side = 0; side < 2; side++)
        {
            TestHalf h;
            h.f = f;
            h.side = side;
            h.f.vx += (side == 0 ? -2.5f : 2.5f); // halves fly apart
            h.f.spin = (side == 0 ? 120.0f : -120.0f);
            halves.push_back(h);
        }
        f.alive = false; // whole fruit is replaced by two halves
    }
}

static void updateHalves(float dt)
{
    for (size_t i = 0; i < halves.size(); )
    {
        Fruit& f = halves[i].f;
        f.vy -= FRUIT_GRAVITY * dt;
        f.x += f.vx * dt;
        f.y += f.vy * dt;
        f.angle += f.spin * dt;
        if (f.y < -20.0f) halves.erase(halves.begin() + i);
        else i++;
    }
}

static void resize(int w, int h)
{
    if (h == 0) h = 1;
    winW = w; winH = h;
    float ar = (float)w / (float)h;

    // World is 12 units tall, width depends on window shape.
    float halfW = 6.0f * ar;
    setFruitWorld(-halfW, halfW, -6.0f, 6.0f);

    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(-halfW, halfW, -6.0, 6.0, -10.0, 10.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

static void drawText(float x, float y, const char* s)
{
    glRasterPos2f(x, y);
    for (; *s; s++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, *s);
}

static void drawShowcase()
{
    for (int t = 0; t < FRUIT_TYPE_COUNT; t++)
    {
        Fruit f;
        f.type = t; f.z = 0; f.vx = f.vy = 0; f.spin = 0;
        f.radius = (t == WATERMELON) ? 1.0f : 0.7f;
        f.sliced = false; f.alive = true;
        f.angle = glutGet(GLUT_ELAPSED_TIME) * 0.03f;
        f.x = -6.0f + t * 4.0f;
        f.y = 2.0f;
        drawFruit(f);

        f.angle = 0.0f;
        f.y = -2.5f;
        f.x = -6.6f + t * 4.0f; drawFruitHalf(f, 0);
        f.x = -5.4f + t * 4.0f; drawFruitHalf(f, 1);
    }
}

static void display()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    GLfloat lightPos[] = { 2.0f, 5.0f, 5.0f, 0.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);

    if (showcase)
        drawShowcase();
    else
    {
        drawAllFruits();
        for (size_t i = 0; i < halves.size(); i++)
            drawFruitHalf(halves[i].f, halves[i].side);
    }

    // info text
    glDisable(GL_LIGHTING);
    glColor3f(1, 1, 1);
    char buf[160];
    sprintf(buf, "fruits: %d  missed: %d  difficulty: %.2f  interval: %.2fs  max/wave: %d  auto: %s",
            (int)fruits.size(), getMissedFruitCount(), getFruitDifficulty(),
            getSpawnInterval(), getMaxFruitsPerWave(), autoSpawn ? "on" : "off");
    drawText(-5.8f * winW / winH, 5.5f, buf);
    drawText(-5.8f * winW / winH, 5.0f,
             "SPACE/1-4 throw   a auto   +/- difficulty   s slice   h halves view   r reset");
    glEnable(GL_LIGHTING);

    glutSwapBuffers();
}

static void timer(int)
{
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = (now - lastTime) / 1000.0f;
    lastTime = now;
    if (dt > 0.05f) dt = 0.05f; // avoid big jumps (e.g. window dragged)

    if (autoSpawn) updateFruitSpawner(dt);
    updateFruits(dt);
    updateHalves(dt);

    glutPostRedisplay();
    glutTimerFunc(16, timer, 0); // about 60 fps
}

static void key(unsigned char k, int, int)
{
    switch (k)
    {
        case 27: case 'q': exit(0); break;
        case ' ': spawnFruit(); break;
        case '1': spawnFruitOfType(APPLE); break;
        case '2': spawnFruitOfType(ORANGE); break;
        case '3': spawnFruitOfType(WATERMELON); break;
        case '4': spawnFruitOfType(LEMON); break;
        case 'a': autoSpawn = !autoSpawn; break;
        case '+': case '=': setFruitDifficulty(getFruitDifficulty() + 0.1f); break;
        case '-': setFruitDifficulty(getFruitDifficulty() - 0.1f); break;
        case 's': sliceAllForTest(); break;
        case 'h': showcase = !showcase; break;
        case 'r': resetFruits(); halves.clear(); break;
    }
}

int main(int argc, char* argv[])
{
    glutInit(&argc, argv);
    glutInitWindowSize(winW, winH);
    glutInitDisplayMode(GLUT_RGB | GLUT_DOUBLE | GLUT_DEPTH);
    glutCreateWindow("Fruit test - Sumiyabazar");

    glutReshapeFunc(resize);
    glutDisplayFunc(display);
    glutKeyboardFunc(key);

    glClearColor(0.25f, 0.15f, 0.10f, 1.0f); // wooden-board brown
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_NORMALIZE);

    GLfloat amb[] = { 0.25f, 0.25f, 0.25f, 1.0f };
    GLfloat dif[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    GLfloat spe[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glLightfv(GL_LIGHT0, GL_AMBIENT, amb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
    glLightfv(GL_LIGHT0, GL_SPECULAR, spe);

    initFruits();
    lastTime = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(16, timer, 0);

    glutMainLoop();
    return 0;
}
