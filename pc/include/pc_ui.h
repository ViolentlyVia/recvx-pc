/* PC port: the look of the menus (pc_ui.c): the title menu, the settings, the randomizer's pages
 * and the save and load screens are all drawn with these. Coordinates are the game's 640 x 480. */
#pragma once

#define UI_LEFT      52.0f
#define UI_RIGHT     588.0f
#define UI_ROW       25.0f        /* from one row to the next */

#define UI_WHITE     0xFFF2EEE6
#define UI_TEXT      0xD8C4BFB4
#define UI_DIM       0x90B0ACA2
#define UI_OFF       0x50A0A0A0
#define UI_RED       0xFFC01C1C
#define UI_LINE      0x60B0A890

/* layers: higher is nearer; text is always in front */
#define UI_Z_SHADE   0.50f
#define UI_Z_BOX     0.60f
#define UI_Z_MARK    0.62f
#define UI_Z_TOP     0.64f

enum { UI_ALIGN_LEFT, UI_ALIGN_RIGHT, UI_ALIGN_CENTER };

float pcUiSide(void);             /* how far the picture goes on left and right of the 4:3 middle */
unsigned int pcUiFade(unsigned int argb, float rate);

void pcUiRect(float x0, float y0, float x1, float y1, float z, unsigned int color);
void pcUiQuad(float x0, float y0, float x1, float y1, float z, unsigned int c00, unsigned int c01,
              unsigned int c10, unsigned int c11);
void pcUiShade(float x0, float y0, float x1, float y1, float z, unsigned int from, unsigned int to, int down);
void pcUiFrame(float x0, float y0, float x1, float y1, float z, unsigned int color);
void pcUiArrow(float x, float y, int dir, float z, unsigned int color);

float pcUiTextWidth(float size, const char* s);
void pcUiText(float x, float y, float size, const char* s, unsigned int argb, int align);

void pcUiDarken(unsigned int color);                       /* over the whole picture */
void pcUiTitle(const char* title);                         /* a page's name */
void pcUiFoot(const char* help, const char* hint);         /* what the row means, and the buttons */
void pcUiHints(float x, float y, const char* hint, float rate);
void pcUiRowMark(float x0, float x1, float y, float h, float rate);   /* behind the chosen row */
void pcUiRow(float y, const char* label, const char* value, int chosen, int dimmed);
void pcUiSlider(float y, float at, int chosen, int dimmed);
void pcUiScrollBar(float y, float h, float from, float seen);
void pcUiDialog(const char* line1, const char* line2, int yes_no, int no_chosen);
