#pragma once
// Shared by Tab5.cpp and Tab5Home.cpp only
static const int SCREEN_W  = 1280;
static const int SCREEN_H  = 720;
static const int BUTTONS_X = 1104;   // left edge of the button column

void tab5Lock();   // the screen may also be drawn by the background task
void tab5Unlock();
extern bool tab5Night;
extern bool tab5ImageVisible;        // true=older screens, false=Home
extern bool tab5ButtonsReady;        // buttons respond only after they were drawn
void tab5ClearAroundImage();         // black margins, and mark the whole image as changed
void tab5PageTouched(int x, int y);   // remember which button of the page was tapped
void tab5HomeInvalidate();           // screen contents were lost, eg, after rotation
