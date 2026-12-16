/*
 * Fruit Ninja - semester project (Computer Graphics, MUST)
 *
 *   fruit.cpp / fruit.h      Sumiyabazar  fruit models, throwing, difficulty
 *   slice.cpp / slice.h      Amgalan      blade, hit test, halves, score, combo
 *   game.cpp / game.h        Dalaidorj    bombs, power-ups, HUD, game states
 *   effects.cpp / effects.h  Dalaidorj    particles, splats, text, backgrounds
 *
 * This file only creates the window and passes events to the game.
 *
 * Controls: hold the left mouse button and swipe.
 *   B  change background    C  change blade    P  pause    R  restart    ESC  quit
 */
#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

#include <cstdlib>

#include "game.h"
#include "effects.h"

static int winW = 960, winH = 720;
static int vpX = 0, vpY = 0, vpW = 960, vpH = 720;   // game viewport (keeps 4:3)
static int lastTime = 0;

static void reshape(int w, int h)
{
    winW = w; winH = (h > 0) ? h : 1;
    float want = (WORLD_RIGHT - WORLD_LEFT) / (WORLD_TOP - WORLD_BOTTOM);
    vpW = winW; vpH = (int)(winW / want);
    if (vpH > winH) { vpH = winH; vpW = (int)(winH * want); }
    vpX = (winW - vpW) / 2;
    vpY = (winH - vpH) / 2;
    glViewport(vpX, vpY, vpW, vpH);
    gameSetupProjection();
}

// window pixels -> world coordinates
static void toWorld(int px, int py, float* wx, float* wy)
{
    float u = (px - vpX) / (float)vpW;
    float v = 1.0f - (py - (winH - vpY - vpH)) / (float)vpH;
    *wx = WORLD_LEFT   + u * (WORLD_RIGHT - WORLD_LEFT);
    *wy = WORLD_BOTTOM + v * (WORLD_TOP - WORLD_BOTTOM);
}

static void display()
{
    gameRender();
    glutSwapBuffers();
}

static void idle()
{
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = (now - lastTime) / 1000.0f;
    lastTime = now;
    gameUpdate(dt);
    glutPostRedisplay();
}

static void mouse(int button, int st, int x, int y)
{
    if (button != GLUT_LEFT_BUTTON) return;
    float wx, wy;
    toWorld(x, y, &wx, &wy);
    if (st == GLUT_DOWN) gameMouseDown(wx, wy);
    else                 gameMouseUp();
}

static void motion(int x, int y)
{
    float wx, wy;
    toWorld(x, y, &wx, &wy);
    gameMouseMove(wx, wy);
}

static void keyboard(unsigned char key, int, int)
{
    if (key == 27 || key == 'q' || key == 'Q') exit(0);
    gameKey(key);
}

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(winW, winH);
    glutCreateWindow("Fruit Ninja");

    gameInit();

    glutReshapeFunc(reshape);
    glutDisplayFunc(display);
    glutIdleFunc(idle);
    glutMouseFunc(mouse);
    glutMotionFunc(motion);
    glutKeyboardFunc(keyboard);

    lastTime = glutGet(GLUT_ELAPSED_TIME);
    glutMainLoop();
    return 0;
}
