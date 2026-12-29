#pragma once
/*
  File:     Tab5Page.h

  Purpose:  Simple drawing for full-size pages, in the style of the Home screen.
            Call tab5PageBegin(), then describe the whole page, then tab5PageEnd().
            Do this as often as you like: only changes are sent to the screen.
            Coordinates are pixels, 0..1103 across and 0..719 down.
*/
#include <Arduino.h>

enum PageFont { PF_R28 = 0,   // regular
                PF_R36,
                PF_R40,
                PF_R52,
                PF_B40,   // bold
                PF_B52,
                PF_B96,    // only numbers, and letters of grid names
                PF_B140,   // same
                PF_B270 };   // only numbers
enum PageColor { PC_BLACK = 0,
                 PC_INK,
                 PC_SOFT,
                 PC_LINE,
                 PC_KEY,
                 PC_NUMBER,
                 PC_TRACK,
                 PC_BUTTON,
                 PC_WARN,
                 PC_ALERT };
enum PageAlign { PA_LEFT = 0,
                 PA_CENTER,
                 PA_RIGHT };

bool tab5PageBegin();   // false=not enough memory
int tab5PageText(int font, int color, int x, int y, const char *text, int align = PA_LEFT);   // y=top, returns width
void tab5PageBox(int color, int x, int y, int w, int h, int radius = 14);
void tab5PageFrame(int color, int x, int y, int w, int h, int thick = 4);
void tab5PageLine(int color, int x0, int y0, int x1, int y1, int thick = 4);
void tab5PageRing(int color, int x, int y, int radius, int thick = 5);
void tab5PageDisc(int color, int x, int y, int radius);
void tab5PageTriangle(int color, int x0, int y0, int x1, int y1, int x2, int y2);
void tab5PageTouchArea(int id, int x, int y, int w, int h);   // id must be 1 or more
void tab5PageEnd(bool force);                                 // force=draw even if nothing has changed
const char *tab5SdText(int state);   // "SD IN" and so on, for the top line
int tab5SdColor(int state);
int tab5TakePageTap();                                        // returns id of the area that was tapped, once
