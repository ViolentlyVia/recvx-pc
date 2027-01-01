/* PC port: the look of the menus, drawn with the game's own font and polygons (see pc_ui.h). */
#include "../../include/ps2/veronica/prog/ps2_NaDraw.h"
#include "../../include/ps2/veronica/prog/message.h"
#include "../../include/ps2/veronica/prog/main.h"
#include "../include/pc_ui.h"

extern float FontScaleX, FontScaleY, FontScaleCR;
extern int pcWide2DUnclipped;
float pcVideoWideScale(void);
void bhDispFontEx(NJS_POINT2* pos, int code, unsigned int argb, float pri);   /* no prototype in message.h */
const char* pcOptPrompt(const char* action);

float pcUiSide(void)
{
    return (320.0f / pcVideoWideScale()) - 320.0f;
}

unsigned int pcUiFade(unsigned int argb, float rate)
{
    rate = (rate < 0.0f) ? 0.0f : (rate > 1.0f) ? 1.0f : rate;

    return (argb & 0xFFFFFF) | ((unsigned int)((argb >> 24) * rate) << 24);
}

/* ------------------------------------------------------------------------------------------- */
/* shapes */

/* c00 top left, c01 bottom left, c10 top right, c11 bottom right */
void pcUiQuad(float x0, float y0, float x1, float y1, float z, unsigned int c00, unsigned int c01,
              unsigned int c10, unsigned int c11)
{
    NJS_POLYGON_VTX p[4];

    p[0].x = p[1].x = x0;
    p[2].x = p[3].x = x1;
    p[0].y = p[2].y = y0;
    p[1].y = p[3].y = y1;
    p[0].z = p[1].z = p[2].z = p[3].z = z;
    p[0].col = c00;
    p[1].col = c01;
    p[2].col = c10;
    p[3].col = c11;

    pcWide2DUnclipped = 1;   /* shapes may go on into the side areas */
    njDrawPolygon(p, 4, 1);
    pcWide2DUnclipped = 0;
}

void pcUiRect(float x0, float y0, float x1, float y1, float z, unsigned int color)
{
    pcUiQuad(x0, y0, x1, y1, z, color, color, color, color);
}

/* from one color to another, to the right or down */
void pcUiShade(float x0, float y0, float x1, float y1, float z, unsigned int from, unsigned int to, int down)
{
    pcUiQuad(x0, y0, x1, y1, z, from, down ? to : from, down ? from : to, to);
}

void pcUiFrame(float x0, float y0, float x1, float y1, float z, unsigned int color)
{
    pcUiRect(x0, y0, x1, y0 + 1.0f, z, color);
    pcUiRect(x0, y1 - 1.0f, x1, y1, z, color);
    pcUiRect(x0, y0 + 1.0f, x0 + 1.0f, y1 - 1.0f, z, color);
    pcUiRect(x1 - 1.0f, y0 + 1.0f, x1, y1 - 1.0f, z, color);
}

/* an arrow head pointing left (dir -1) or right (1), its tip at x */
void pcUiArrow(float x, float y, int dir, float z, unsigned int color)
{
    NJS_POLYGON_VTX p[4];

    p[0].x = x;
    p[1].x = p[2].x = p[3].x = x - (6.0f * dir);
    p[0].y = y;
    p[1].y = y - 4.5f;
    p[2].y = p[3].y = y + 4.5f;
    p[0].z = p[1].z = p[2].z = p[3].z = z;
    p[0].col = p[1].col = p[2].col = p[3].col = color;

    njDrawPolygon(p, 4, 1);
}

/* ------------------------------------------------------------------------------------------- */
/* text */

/* where a letter starts in its cell of the font and how wide it is, from '!' on: the game's own
 * widths (FontSz) are coarse, which spaces a word unevenly. A texture pack's letters are measured
 * when they are loaded (gs_replace.c) */
typedef float INK[2];
extern INK pcFontInkHd[94];
extern int pcFontInkHdKnown;
extern float pcFontInkHdDrop;
static INK font_ink_sd[94] = {
    { 4, 4 }, { 2, 10 }, { 1, 26 }, { 3, 22 }, { 3, 23 }, { 3, 22 }, { 2, 5 }, { 4, 7 }, { 3, 7 }, { 2, 24 },
    { 3, 15 }, { 2, 5 }, { 2, 16 }, { 2, 5 }, { 3, 22 }, { 3, 13 }, { 6, 7 }, { 3, 13 }, { 5, 11 }, { 3, 13 },
    { 5, 11 }, { 4, 12 }, { 4, 12 }, { 3, 13 }, { 4, 12 }, { 4, 5 }, { 4, 5 }, { 11, 8 }, { 6, 16 }, { 1, 25 },
    { 4, 12 }, { 2, 25 }, { 2, 19 }, { 2, 19 }, { 3, 17 }, { 2, 19 }, { 3, 17 }, { 4, 15 }, { 2, 19 }, { 3, 19 },
    { 3, 9 }, { 2, 13 }, { 2, 21 }, { 2, 16 }, { 2, 23 }, { 3, 20 }, { 2, 19 }, { 2, 17 }, { 2, 19 }, { 2, 18 },
    { 2, 15 }, { 2, 16 }, { 2, 19 }, { 2, 18 }, { 1, 26 }, { 2, 19 }, { 2, 19 }, { 2, 15 }, { 2, 10 }, { 8, 13 },
    { 2, 10 }, { 11, 6 }, { 2, 16 }, { 0, 14 }, { 1, 13 }, { 2, 12 }, { 1, 9 }, { 1, 13 }, { 1, 12 }, { 3, 10 },
    { 1, 15 }, { 1, 15 }, { 1, 7 }, { 2, 8 }, { 1, 15 }, { 1, 7 }, { 1, 21 }, { 1, 15 }, { 1, 13 }, { 2, 12 },
    { 1, 12 }, { 2, 10 }, { 3, 9 }, { 1, 9 }, { 1, 15 }, { 1, 13 }, { 1, 18 }, { 1, 13 }, { 2, 13 }, { 1, 11 },
    { 7, 14 }, { 5, 17 }, { 4, 20 }, { 4, 22 }
};
#define FONT_INK   (pcFontInkHdKnown ? pcFontInkHd : font_ink_sd)
#define TEXT_SPACE 3.4f   /* between two letters */

static float advance(unsigned char c, float size)
{
    if ((c <= ' ') || (c > '~'))
    {
        return (8.0f + TEXT_SPACE) * size;
    }

    return (FONT_INK[c - '!'][1] + TEXT_SPACE) * size;
}

float pcUiTextWidth(float size, const char* s)
{
    float w = -TEXT_SPACE * size;

    for (; *s != 0; s++)
    {
        w += advance((unsigned char)*s, size);
    }

    return (w < 0.0f) ? 0.0f : w;
}

/* plain ASCII in the game's font, letter by letter; x is the left or right end, or the middle.
 * The font sets its own texture list: set the screen's again before drawing its pictures. */
void pcUiText(float x, float y, float size, const char* s, unsigned int argb, int align)
{
    float scale_x = FontScaleX, scale_y = FontScaleY, scale_cr = FontScaleCR;
    NJS_POINT2 pos;

    if ((argb >> 24) == 0)
    {
        return;
    }

    if (align != UI_ALIGN_LEFT)
    {
        x -= pcUiTextWidth(size, s) * ((align == UI_ALIGN_CENTER) ? 0.5f : 1.0f);
    }

    bhFontScaleSet(size, size, 1.0f);
    pcWide2DUnclipped = 1;

    for (; *s != 0; s++)
    {
        unsigned char c = (unsigned char)*s;

        if ((c > ' ') && (c <= '~'))
        {
            pos.x = x - (FONT_INK[c - '!'][0] * size);
            pos.y = y - (pcFontInkHdKnown ? pcFontInkHdDrop * size : 0.0f);

            bhDispFontEx(&pos, c - 0x20, argb, -1.0f);
        }

        x += advance(c, size);
    }

    pcWide2DUnclipped = 0;
    bhFontScaleSet(scale_x, scale_y, scale_cr);
}

/* ------------------------------------------------------------------------------------------- */
/* parts of a page */

void pcUiDarken(unsigned int color)
{
    float side = pcUiSide();

    pcUiRect(-side - 2.0f, -2.0f, 642.0f + side, 482.0f, UI_Z_SHADE, color);
}

void pcUiTitle(const char* title)
{
    pcUiRect(UI_LEFT, 32.0f, UI_LEFT + 4.0f, 54.0f, UI_Z_MARK, UI_RED);
    pcUiText(UI_LEFT + 14.0f, 31.0f, 1.05f, title, UI_WHITE, UI_ALIGN_LEFT);
}

static float key_width(const char* name)
{
    float w = pcUiTextWidth(0.46f, name) + 10.0f;

    return (w < 17.0f) ? 17.0f : w;
}

/* a button or key: its name in a small box; returns where it ends */
static float key(float x, float y, const char* name, float rate)
{
    float w = key_width(name);

    pcUiRect(x, y, x + w, y + 16.0f, UI_Z_BOX, pcUiFade(0xB0282522, rate));
    pcUiFrame(x, y, x + w, y + 16.0f, UI_Z_MARK, pcUiFade(0xB0B0A890, rate));
    pcUiText(x + (w * 0.5f), y + 2.8f, 0.46f, name, pcUiFade(UI_WHITE, rate), UI_ALIGN_CENTER);
    return x + w;
}

static float key_arrows(float x, float y, float rate)
{
    pcUiRect(x, y, x + 28.0f, y + 16.0f, UI_Z_BOX, pcUiFade(0xB0282522, rate));
    pcUiFrame(x, y, x + 28.0f, y + 16.0f, UI_Z_MARK, pcUiFade(0xB0B0A890, rate));
    pcUiArrow(x + 5.0f, y + 8.0f, -1, UI_Z_TOP, pcUiFade(UI_WHITE, rate));
    pcUiArrow(x + 23.0f, y + 8.0f, 1, UI_Z_TOP, pcUiFade(UI_WHITE, rate));
    return x + 28.0f;
}

/* "OK: select   Cancel: back": each key as the button or key the player really has for it.
 * Entries are two or more spaces apart. "Left / Right" and "Tabs" are drawn as such. */
void pcUiHints(float x, float y, const char* hint, float rate)
{
    while (*hint != 0)
    {
        char name[48], what[64];
        int n = 0;

        while (*hint == ' ')
        {
            hint++;
        }

        while ((*hint != 0) && (*hint != ':') && (n < (int)sizeof(name) - 1))
        {
            name[n++] = *hint++;
        }

        name[n] = 0;
        n = 0;
        hint += (*hint == ':');
        hint += (*hint == ' ');

        while ((*hint != 0) && !((hint[0] == ' ') && ((hint[1] == ' ') || (hint[1] == 0))) && (n < (int)sizeof(what) - 1))
        {
            what[n++] = *hint++;
        }

        what[n] = 0;

        while (*hint == ' ')
        {
            hint++;
        }

        if (name[0] == 0)
        {
            break;
        }

        if (strcmp(name, "Left / Right") == 0)
        {
            x = key_arrows(x, y, rate);
        }
        else if (strcmp(name, "Tabs") == 0)
        {
            x = key(x, y, pcOptPrompt("l1"), rate);
            x = key(x + 3.0f, y, pcOptPrompt("r1"), rate);
        }
        else
        {
            x = key(x, y, (strcmp(name, "OK") == 0) ? pcOptPrompt("cross") : (strcmp(name, "Cancel") == 0) ?
                    pcOptPrompt("circle") : (strcmp(name, "Start") == 0) ? pcOptPrompt("start") : name, rate);
        }

        if ((what[0] >= 'a') && (what[0] <= 'z'))
        {
            what[0] -= 'a' - 'A';
        }

        pcUiText(x + 6.0f, y + 2.0f, 0.5f, what, pcUiFade(UI_TEXT, rate), UI_ALIGN_LEFT);
        x += 6.0f + pcUiTextWidth(0.5f, what) + 18.0f;
    }
}

void pcUiFoot(const char* help, const char* hint)
{
    pcUiShade(UI_LEFT, 412.0f, UI_RIGHT, 413.0f, UI_Z_MARK, UI_LINE, UI_LINE & 0xFFFFFF, 0);
    pcUiText(UI_LEFT, 420.0f, 0.56f, help, UI_TEXT, UI_ALIGN_LEFT);
    pcUiHints(UI_LEFT, 444.0f, hint, 1.0f);
}

/* behind the chosen row: a red edge, and a red that fades out to the right */
void pcUiRowMark(float x0, float x1, float y, float h, float rate)
{
    pcUiShade(x0, y, x1, y + h, UI_Z_BOX, pcUiFade(0xC0701414, rate), 0x00701414, 0);
    pcUiRect(x0, y, x0 + 3.0f, y + h, UI_Z_TOP, pcUiFade(UI_RED, rate));
}

/* a row of a page, its value (if any) between arrows when it is the chosen one */
void pcUiRow(float y, const char* label, const char* value, int chosen, int dimmed)
{
    unsigned int c = dimmed ? UI_OFF : chosen ? UI_WHITE : UI_TEXT;

    if (chosen)
    {
        pcUiRowMark(UI_LEFT, UI_RIGHT, y - 4.0f, UI_ROW - 2.0f, dimmed ? 0.5f : 1.0f);

        if ((value[0] != 0) && !dimmed)
        {
            pcUiArrow(UI_RIGHT - 30.0f - pcUiTextWidth(0.64f, value), y + 7.5f, -1, UI_Z_TOP, UI_WHITE);
            pcUiArrow(UI_RIGHT - 6.0f, y + 7.5f, 1, UI_Z_TOP, UI_WHITE);
        }
    }

    pcUiText(UI_LEFT + 14.0f, y, 0.64f, label, c, UI_ALIGN_LEFT);

    if (value[0] != 0)
    {
        pcUiText(UI_RIGHT - 20.0f, y, 0.64f, value, c, UI_ALIGN_RIGHT);
    }
}

/* at: 0 to 1 */
void pcUiSlider(float y, float at, int chosen, int dimmed)
{
    float x0 = 330.0f, x1 = 500.0f, x = x0 + ((x1 - x0) * at), rate = dimmed ? 0.35f : 1.0f;

    pcUiRect(x0, y + 6.5f, x1, y + 8.5f, UI_Z_MARK, pcUiFade(0xFF4A463E, rate));
    pcUiRect(x0, y + 6.0f, x, y + 9.0f, UI_Z_TOP, pcUiFade(chosen ? UI_RED : 0xFF8A3030, rate));
    pcUiRect(x - 2.5f, y + 1.0f, x + 2.5f, y + 14.0f, UI_Z_TOP + 0.01f, pcUiFade(chosen ? UI_WHITE : 0xFF9A958A, rate));
}

/* from: the part above, seen: the part shown, of 1; none when all is shown */
void pcUiScrollBar(float y, float h, float from, float seen)
{
    if (seen < 1.0f)
    {
        pcUiRect(UI_RIGHT + 8.0f, y, UI_RIGHT + 10.0f, y + h, UI_Z_MARK, 0x80504C44);
        pcUiRect(UI_RIGHT + 7.5f, y + (from * h), UI_RIGHT + 10.5f, y + ((from + seen) * h), UI_Z_TOP, 0xFFB0A890);
    }
}

/* a question or a message in the middle of the picture, over what is there */
void pcUiDialog(const char* line1, const char* line2, int yes_no, int no_chosen)
{
    static const char* const names[2] = { "YES", "NO" };
    float side = pcUiSide(), x;
    int i;

    /* in front of a page's shapes; its text is moved out of the way by the page itself */
    pcUiRect(-side - 2.0f, 176.0f, 642.0f + side, 304.0f, UI_Z_TOP + 0.02f, 0xF0080706);
    pcUiRect(-side - 2.0f, 176.0f, 642.0f + side, 177.5f, UI_Z_TOP + 0.03f, UI_RED);
    pcUiRect(-side - 2.0f, 302.5f, 642.0f + side, 304.0f, UI_Z_TOP + 0.03f, UI_RED);

    pcUiText(320.0f, (line2[0] != 0) ? 194.0f : yes_no ? 206.0f : 231.0f, 0.8f, line1, UI_WHITE, UI_ALIGN_CENTER);
    pcUiText(320.0f, 222.0f, 0.56f, line2, UI_TEXT, UI_ALIGN_CENTER);

    for (i = 0; yes_no && (i < 2); i++)
    {
        int chosen = (i == (no_chosen != 0));

        x = 262.0f + (116.0f * i);

        if (chosen)
        {
            pcUiRect(x - 42.0f, 254.0f, x + 42.0f, 280.0f, UI_Z_TOP + 0.04f, 0xE0701414);
            pcUiRect(x - 42.0f, 278.0f, x + 42.0f, 280.0f, UI_Z_TOP + 0.05f, UI_RED);
        }

        pcUiText(x, 258.5f, 0.7f, names[i], chosen ? UI_WHITE : UI_DIM, UI_ALIGN_CENTER);
    }
}
