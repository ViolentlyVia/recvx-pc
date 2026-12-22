/* PC port: text drawn with Windows' own font (elsewhere: a built-in one) into bitmaps that the renderer shows
 * (gsRendererPresent): a notice instead of the game picture (the "return to the title screen?"
 * question), and the build number at the bottom of the title screen. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#pragma comment(lib, "gdi32.lib")
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../res/version.h"

#ifndef _WIN32
#define PC_WANT_FONT
#include "pc_linux_assets.h"
#endif

typedef struct {
    unsigned char* rgba;              /* top row first */
    int w, h;
    char text[256];                   /* what it was drawn from */
    int height;
} OverlayImage;

static char notice[256];
static OverlayImage notice_image, build_image;
static int title_frames;              /* presents left that show the build number */

/* shows text (lines separated by \n) until called with NULL */
void pcOverlayNotice(const char* text)
{
    snprintf(notice, sizeof(notice), "%s", (text != NULL) ? text : "");
}

/* the title screen was drawn this frame (DisplayTitleBg): show the build number for the next
 * few presents, so it stays up however often the game draws */
void pcOverlayTitleShown(void)
{
    title_frames = 4;
}

/* draws text centred, with lines line_h pixels apart, into out: white on black, or grey text
 * premultiplied by its coverage (transparent, for blending over the picture) */
#ifdef _WIN32
static int render(OverlayImage* out, const char* text, int line_h, int transparent)
{
    HDC dc = CreateCompatibleDC(NULL);
    HFONT font, old_font;
    HBITMAP bmp, old_bmp;
    BITMAPINFO bi;
    unsigned char* bits;
    RECT rc;
    int w, height, i;

    if (dc == NULL)
    {
        return 0;
    }

    font = CreateFontA(-(line_h * 11 / 20), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    old_font = (HFONT)SelectObject(dc, font);
    SetRect(&rc, 0, 0, 0, 0);
    DrawTextA(dc, text, -1, &rc, DT_CALCRECT | DT_CENTER | DT_NOPREFIX);
    w = rc.right + line_h;
    height = rc.bottom + line_h / 2;

    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -height;   /* top row first */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);

    if (bmp == NULL)
    {
        SelectObject(dc, old_font);
        DeleteObject(font);
        DeleteDC(dc);
        return 0;
    }

    old_bmp = (HBITMAP)SelectObject(dc, bmp);
    rc.left = 0;
    rc.top = 0;
    rc.right = w;
    rc.bottom = height;
    FillRect(dc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(235, 235, 235));
    rc.top = line_h / 4;
    DrawTextA(dc, text, -1, &rc, DT_CENTER | DT_NOPREFIX);
    GdiFlush();

    free(out->rgba);
    out->rgba = malloc(w * height * 4);

    if (out->rgba != NULL)
    {
        unsigned char* image = out->rgba;

        for (i = 0; i < w * height; i++)
        {
            if (transparent)
            {
                /* grey text premultiplied by its coverage (the renderer adds it over the picture,
                 * so black is see-through) */
                unsigned char a = (unsigned char)(bits[i * 4 + 1] * 200 / 235);

                image[i * 4 + 0] = a;
                image[i * 4 + 1] = a;
                image[i * 4 + 2] = a;
                image[i * 4 + 3] = a;
            }
            else
            {
                image[i * 4 + 0] = bits[i * 4 + 2];
                image[i * 4 + 1] = bits[i * 4 + 1];
                image[i * 4 + 2] = bits[i * 4 + 0];
                image[i * 4 + 3] = 255;
            }
        }
    }

    SelectObject(dc, old_bmp);
    DeleteObject(bmp);
    SelectObject(dc, old_font);
    DeleteObject(font);
    DeleteDC(dc);

    out->w = w;
    out->h = height;
    return out->rgba != NULL;
}
#else

/* no GDI outside Windows: the letters come from pc_linux_assets.h, scaled to the size wanted */
static const PcGlyph* glyph_of(char c)
{
    return &pc_font_glyphs[((c >= 32) && (c < 127)) ? c - 32 : '?' - 32];
}

static float line_width(const char* text, float scale)
{
    float w = 0.0f;

    for (; (*text != 0) && (*text != '\n'); text++)
    {
        w += glyph_of(*text)->advance * scale;
    }

    return w;
}

/* coverage (0 to 255) of a glyph at x, y in its own pixels, between its four nearest ones */
static float glyph_at(const PcGlyph* g, float x, float y)
{
    const unsigned char* p = pc_font_pixels + g->offset;
    int x0, y0, i;
    float fx, fy, sum = 0.0f;

    x += 1.0f - 0.5f;   /* kept positive, so the casts round down */
    y += 1.0f - 0.5f;

    if ((x < 0.0f) || (y < 0.0f))
    {
        return 0.0f;
    }

    x0 = (int)x;
    y0 = (int)y;
    fx = x - (float)x0;
    fy = y - (float)y0;

    for (i = 0; i < 4; i++)
    {
        int px = x0 - 1 + (i & 1), py = y0 - 1 + (i >> 1);

        if ((px >= 0) && (py >= 0) && (px < g->w) && (py < g->h))
        {
            sum += (float)p[py * g->w + px] * ((i & 1) ? fx : 1.0f - fx) * ((i >> 1) ? fy : 1.0f - fy);
        }
    }

    return sum;
}

static void draw_glyph(unsigned char* cover, int w, int height, const PcGlyph* g, float x, float y, float scale)
{
    int px, py, i;
    int x0 = (int)(x + (float)g->x * scale) - 1, x1 = (int)(x + (float)(g->x + g->w) * scale) + 2;
    int y0 = (int)(y + (float)g->y * scale) - 1, y1 = (int)(y + (float)(g->y + g->h) * scale) + 2;

    for (py = (y0 > 0) ? y0 : 0; (py < y1) && (py < height); py++)
    {
        for (px = (x0 > 0) ? x0 : 0; (px < x1) && (px < w); px++)
        {
            float sum = 0.0f;
            int c;

            /* 4 x 4 samples a pixel: small text stays smooth */
            for (i = 0; i < 16; i++)
            {
                sum += glyph_at(g, ((float)px + ((float)(i & 3) + 0.5f) / 4.0f - x) / scale - (float)g->x,
                                ((float)py + ((float)(i >> 2) + 0.5f) / 4.0f - y) / scale - (float)g->y);
            }

            c = cover[py * w + px] + (int)(sum / 16.0f + 0.5f);
            cover[py * w + px] = (unsigned char)((c > 255) ? 255 : c);
        }
    }
}

static int render(OverlayImage* out, const char* text, int line_h, int transparent)
{
    /* as the Windows text: letters 11/20 of line_h, lines as high as the font */
    float scale = (float)line_h * 11.0f / 20.0f / (float)PC_FONT_EM;
    float step = (float)PC_FONT_HEIGHT * scale, widest = 0.0f, y = (float)(line_h / 4);
    unsigned char* cover;
    const char* s;
    int w, height, i, lines = 0;

    for (s = text; s != NULL; s = strchr(s, '\n'))
    {
        float lw;

        s += (lines > 0);
        lw = line_width(s, scale);
        widest = (lw > widest) ? lw : widest;
        lines++;
    }

    w = (int)widest + 1 + line_h;
    height = (int)(step * (float)lines) + 1 + line_h / 2;
    cover = calloc(w, height);
    free(out->rgba);
    out->rgba = malloc(w * height * 4);

    if ((cover == NULL) || (out->rgba == NULL))
    {
        free(cover);
        free(out->rgba);
        out->rgba = NULL;
        return 0;
    }

    for (s = text; *s != 0; y += step)
    {
        float x = ((float)w - line_width(s, scale)) / 2.0f;

        for (; (*s != 0) && (*s != '\n'); s++)
        {
            draw_glyph(cover, w, height, glyph_of(*s), x, y, scale);
            x += glyph_of(*s)->advance * scale;
        }

        s += (*s == '\n');
    }

    for (i = 0; i < w * height; i++)
    {
        /* transparent: grey premultiplied by its coverage, see the Windows version */
        memset(out->rgba + i * 4, cover[i] * (transparent ? 200 : 235) / 255, 3);
        out->rgba[i * 4 + 3] = transparent ? out->rgba[i * 4] : 255;
    }

    free(cover);
    out->w = w;
    out->h = height;
    return 1;
}
#endif

/* img drawn from text at height, redrawn when either changed */
static const unsigned char* cached(OverlayImage* img, const char* text, int height, int transparent, int* w, int* h)
{
    if ((img->rgba == NULL) || (height != img->height) || (strcmp(img->text, text) != 0))
    {
        if (!render(img, text, height, transparent))
        {
            return NULL;
        }

        img->height = height;
        snprintf(img->text, sizeof(img->text), "%s", text);
    }

    *w = img->w;
    *h = img->h;
    return img->rgba;
}

/* the notice as an RGBA image (top row first) with lines height pixels apart, or NULL when there
 * is none */
const unsigned char* pcOverlayImage(int height, int* w, int* h)
{
    if ((notice[0] == 0) || (height < 8))
    {
        return NULL;
    }

    return cached(&notice_image, notice, height, 0, w, h);
}

/* "build x.y.z" as a transparent RGBA image while the title screen is showing, else NULL */
const unsigned char* pcOverlayBuildImage(int height, int* w, int* h)
{
    if ((title_frames <= 0) || (height < 8))
    {
        return NULL;
    }

    title_frames--;
    return cached(&build_image, "build " RECVX_VERSION_STR, height, 1, w, h);
}
