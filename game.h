/*
 * game.h  -  Game state, bombs, power-ups, HUD, menu / game over screens
 * Author: Dalaidorj
 */
#ifndef GAME_H
#define GAME_H

enum GameState { STATE_MENU, STATE_PLAYING, STATE_GAMEOVER };

void gameInit();                       // call once after the window exists
void gameSetupProjection();            // glOrtho for the game area
void gameUpdate(float dtReal);         // seconds since the last frame
void gameRender();

// mouse position in world coordinates
void gameMouseDown(float x, float y);
void gameMouseMove(float x, float y);
void gameMouseUp();
void gameKey(unsigned char key);

int  gameGetState();
void gameStart();                      // new game (also used by "R")

#endif
