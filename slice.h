/*
 * slice.h  -  Mouse blade, hit test, fruit halves, score and combo
 * Author: Amgalan
 */
#ifndef SLICE_H
#define SLICE_H

#include <vector>

// One cut that happened this frame (the game uses it for splash effects)
struct SliceEvent
{
    float x, y;        // where the fruit was
    int   type;        // fruit type
    float bladeAngle;  // direction of the blade in degrees
    int   swipeCount;  // how many fruits this swipe has cut so far (1, 2, 3 ...)
    int   points;      // points that were added
};
extern std::vector<SliceEvent> sliceEvents;

// Piece of the blade path from the last mouse event to the new one
struct BladeSeg { float x0, y0, x1, y1; };

void initSlice();
void resetSlice();                      // score = 0, remove halves, clear trail

// mouse position must be in world coordinates
void sliceMouseDown(float x, float y);
void sliceMouseMove(float x, float y);
void sliceMouseUp();
bool isBladeDown();

// dtReal: real time (trail fades), dtGame: game time (halves fall, slow motion)
void updateSlice(float dtReal, float dtGame);
void setFruitSlicingEnabled(bool on);

// Blade segments of this frame (valid after updateSlice) - used for bombs, buttons...
const std::vector<BladeSeg>& getBladeSegments();
bool segmentHitsCircle(float x0, float y0, float x1, float y1, float cx, float cy, float r);
bool bladeHitsCircle(float cx, float cy, float r);

void drawPieces();   // fruit halves (call with depth test on)
void drawBlade();    // glowing trail

// score
int  getScore();
void addScore(int n);
extern int scoreMultiplier;   // 2 while "double points" is active

// blade look (tween-free option for the user: key C)
void nextBladeStyle();
const char* bladeStyleName();

#endif
