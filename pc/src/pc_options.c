/* PC port: the settings, in four tabs (DISPLAY, AUDIO, CONTROLS, GAME), drawn by adv.c. Values come
 * from and go to recvx.ini (the same keys recvx-config.exe writes) and take effect at once. Sound
 * output and vibration are the game's own settings, kept in its system save. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "pc_platform.h"
#include "pc_bindings.h"

#ifndef _WIN32
#define _stricmp strcasecmp
#endif

int pcIniGet(const char* key, char* out, int size);
void pcIniSet(const char* key, const char* value);
float pcVideoAspect(void);
int pcVideoMode(void);
void pcVideoSetMode(int mode);
void pcVideoWindowSize(int* w, int* h);
void pcVideoSetWindowSize(int w, int h, int automatic);
int pcVideoPauseUnfocused(void);
void pcVideoSetPauseUnfocused(int on);
int pcVideoSetAspect(int w, int h);
int pcVideoScale(void);
void pcVideoSetScale(int scale);
int pcGsInterpEnabled(void);
void pcGsInterpSetEnabled(int on);
void pcPadReloadBindings(void);
void pcPadCaptureStart(int pad);
int pcPadCaptureResult(char* name, int size);

int pcVideoVsync(void);
void pcVideoSetVsync(int on);
int pcPadPromptKind(void);
int gsReplaceCount(void);
int gsReplaceEnabled(void);
void pcGsSetHdTextures(int on);
int pcAudioVolume(int group);
void pcAudioSetVolume(int group, int percent);
int pcGameMono(void);
void pcGameSetMono(int mono);
int pcGameVibration(void);
void pcGameSetVibration(int on);

enum { TAB_DISPLAY, TAB_AUDIO, TAB_CONTROLS, TAB_GAME, TABS };

/* every setting that is not a key binding */
enum {
    S_MODE, S_RES, S_ASPECT, S_SCALE, S_FPS, S_VSYNC, S_HDTEX, S_MONITOR,
    S_MASTER, S_MUSIC, S_EFFECTS, S_VOICE, S_OUTPUT,
    S_VIBRATION, S_BINDINGS,
    S_DOORS, S_INTRO, S_MOVIES, S_PAUSE, S_SAVE,
    S_RESET
};

typedef struct {
    int id;
    int gap;             /* a little space above */
    const char* label;
    const char* help;
} Setting;

static const Setting display_rows[] = {
    { S_MODE, 0, "Display mode", "Borderless fills the screen and lets you switch windows quickly." },
    { S_RES, 0, "Resolution", "The size of the game's window or screen." },
    { S_ASPECT, 0, "Aspect ratio", "Wide ones show more of each room at the sides." },
    { S_SCALE, 1, "Internal resolution", "Higher is sharper, and more work for the graphics card." },
    { S_HDTEX, 0, "HD textures", "Sharper pictures from your texture pack." },
    { S_FPS, 0, "Frame rate", "60 adds a picture in between, for smoother motion." },
    { S_VSYNC, 0, "Vertical sync", "Stops the picture from tearing. Can add a little delay." },
    { S_MONITOR, 1, "Brightness test", "A test picture to set your screen's brightness with." },
    { S_RESET, 1, "Reset this page", "The display settings as they were at first." },
};

static const Setting audio_rows[] = {
    { S_MASTER, 0, "Master volume", "How loud everything is. Movies follow this one." },
    { S_MUSIC, 1, "Music", "The background music." },
    { S_EFFECTS, 0, "Sound effects", "Steps, shots, doors, enemies and menus." },
    { S_VOICE, 0, "Voices", "What people say in the game's scenes." },
    { S_OUTPUT, 1, "Output", "Mono is for a single speaker." },
    { S_RESET, 1, "Reset this page", "The sound settings as they were at first." },
};

static const Setting control_rows[] = {
    { S_VIBRATION, 0, "Vibration", "The controller shakes when something hits you." },
    { S_BINDINGS, 1, "", "" },
    { S_RESET, 1, "Reset this page", "All keys and buttons as they were at first." },
};

static const Setting game_rows[] = {
    { S_DOORS, 0, "Skip doors", "Press OK while a door opens to go straight through." },
    { S_INTRO, 0, "Skip the intro", "Start at the title screen." },
    { S_MOVIES, 0, "HD movies", "Play the upscaled movies, if you have made them." },
    { S_PAUSE, 0, "Pause when inactive", "The game waits while you use another window." },
    { S_SAVE, 1, "Save anywhere", "For testing: the save key works without a typewriter." },
    { S_RESET, 1, "Reset this page", "These settings as they were at first." },
};

static const struct { const char* name; const Setting* rows; int count; } tabs[TABS] = {
#define TAB_ROWS(r) r, (int)(sizeof(r) / sizeof(r[0]))
    { "DISPLAY", TAB_ROWS(display_rows) }, { "AUDIO", TAB_ROWS(audio_rows) },
    { "CONTROLS", TAB_ROWS(control_rows) }, { "GAME", TAB_ROWS(game_rows) },
};

/* ------------------------------------------------------------------------------------------- */
/* DISPLAY */

static const struct { int w, h; const char* label; } aspects[] = {
    { 4, 3, "4:3 (original)" }, { 16, 9, "16:9" }, { 16, 10, "16:10" }, { 21, 9, "21:9" }, { 32, 9, "32:9" },
};
#define NASPECTS ((int)(sizeof(aspects) / sizeof(aspects[0])))

static const char* mode_labels[3] = { "Windowed", "Fullscreen", "Borderless" };

#define MAX_RES 64
static struct { int w, h; } res[MAX_RES];   /* res[0]: automatic (960 pixels high) */
static int nres;

static void add_res(int w, int h)
{
    int i;

    for (i = 1; i < nres; i++)
    {
        if ((res[i].w == w) && (res[i].h == h))
        {
            return;
        }
    }

    if (nres < MAX_RES)
    {
        res[nres].w = w;
        res[nres].h = h;
        nres++;
    }
}

static int cmp_res(const void* a, const void* b)
{
    const int* x = (const int*)a;
    const int* y = (const int*)b;

    return (x[0] != y[0]) ? (x[0] - y[0]) : (x[1] - y[1]);
}

/* the monitor's modes and the current size, smallest first */
static void list_resolutions(void)
{
    int i, n = SDL_GetNumDisplayModes(0), w, h;

    nres = 1;

    for (i = 0; i < n; i++)
    {
        SDL_DisplayMode m;

        if ((SDL_GetDisplayMode(0, i, &m) == 0) && (m.w >= 640) && (m.h >= 480))
        {
            add_res(m.w, m.h);
        }
    }

    pcVideoWindowSize(&w, &h);
    add_res(w, h);
    qsort(&res[1], nres - 1, sizeof(res[0]), cmp_res);
}

static int current_res(void)
{
    char v[32];
    int i, w, h;

    if (!pcIniGet("window", v, sizeof(v)))
    {
        return 0;
    }

    pcVideoWindowSize(&w, &h);

    for (i = 1; i < nres; i++)
    {
        if ((res[i].w == w) && (res[i].h == h))
        {
            return i;
        }
    }

    return 0;
}

static int current_aspect(void)
{
    float a = pcVideoAspect();
    int i, best = 0;

    for (i = 0; i < NASPECTS; i++)
    {
        float d = a - (float)aspects[i].w / aspects[i].h, e = a - (float)aspects[best].w / aspects[best].h;

        if (((d < 0) ? -d : d) < ((e < 0) ? -e : e))
        {
            best = i;
        }
    }

    return best;
}

static int wrap(int v, int dir, int n)
{
    return (v + dir + n) % n;
}

/* settings that are only a 0 or 1 in recvx.ini, read where they are used */
typedef struct { int id; const char* key; int normal; } Flag;

static const Flag flags[] = {
    { S_DOORS, "skip_doors", 0 }, { S_INTRO, "skip_intro", 0 }, { S_MOVIES, "movies_hd", 1 }, { S_SAVE, "debug_save", 0 },
};
#define NFLAGS ((int)(sizeof(flags) / sizeof(flags[0])))

static int flag_on[S_RESET];    /* by setting, read when a page opens */

static const Flag* flag_of(int id)
{
    int i;

    for (i = 0; (i < NFLAGS - 1) && (flags[i].id != id); i++)
    {
    }

    return &flags[i];
}

static void read_flags(void)
{
    int i;

    for (i = 0; i < NFLAGS; i++)
    {
        flag_on[flags[i].id] = pcIniGetInt(flags[i].key, flags[i].normal) != 0;
    }
}

static void setting_change(int id, int dir)
{
    switch (id)
    {
    case S_RES:
    {
        int i = wrap(current_res(), dir, nres);

        if (i == 0)
        {
            int h = 960;

            pcVideoSetWindowSize((int)(h * pcVideoAspect() + 0.5f), h, 1);
        }
        else
        {
            pcVideoSetWindowSize(res[i].w, res[i].h, 0);
        }

        break;
    }
    case S_MODE:
        pcVideoSetMode(wrap(pcVideoMode(), dir, 3));
        break;
    case S_ASPECT:
    {
        int i = wrap(current_aspect(), dir, NASPECTS);
        char v[16];

        snprintf(v, sizeof(v), "%d:%d", aspects[i].w, aspects[i].h);
        pcIniSet("aspect", (i == 0) ? NULL : v);
        pcVideoSetAspect(aspects[i].w, aspects[i].h);
        break;
    }
    case S_SCALE:
    {
        int s = wrap(pcVideoScale() - 1, dir, 8) + 1;
        char v[8];

        snprintf(v, sizeof(v), "%d", s);
        pcIniSet("scale", (s == 3) ? NULL : v);
        pcVideoSetScale(s);
        break;
    }
    case S_FPS:
        pcGsInterpSetEnabled(!pcGsInterpEnabled());
        pcIniSet("smooth_motion", pcGsInterpEnabled() ? "1" : NULL);
        break;
    case S_PAUSE:
        pcVideoSetPauseUnfocused(!pcVideoPauseUnfocused());
        break;
    case S_VSYNC:
        pcVideoSetVsync(!pcVideoVsync());
        break;
    case S_HDTEX:
        if (gsReplaceCount() > 0)
        {
            pcGsSetHdTextures(!gsReplaceEnabled());
            pcIniSet("hd_textures_on", gsReplaceEnabled() ? NULL : "0");
        }

        break;
    case S_MASTER:
    case S_MUSIC:
    case S_EFFECTS:
    case S_VOICE:
        pcAudioSetVolume(id - S_MASTER, pcAudioVolume(id - S_MASTER) + (dir * 5));
        break;
    case S_OUTPUT:
        pcGameSetMono(!pcGameMono());
        break;
    case S_VIBRATION:
        if (pcGameVibration() >= 0)
        {
            pcGameSetVibration(!pcGameVibration());
        }

        break;
    case S_DOORS:
    case S_INTRO:
    case S_MOVIES:
    case S_SAVE:
    {
        const Flag* f = flag_of(id);

        pcIniSet(f->key, (flag_on[id] == f->normal) ? (f->normal ? "0" : "1") : NULL);
        flag_on[id] = !flag_on[id];
        break;
    }
    }
}

static const char* setting_value(int id)
{
    static char v[64];

    switch (id)
    {
    case S_RES:
    {
        int i = current_res(), w, h;

        if (i == 0)
        {
            return "Automatic";
        }

        pcVideoWindowSize(&w, &h);
        snprintf(v, sizeof(v), "%d x %d", w, h);
        return v;
    }
    case S_MODE:
        return mode_labels[pcVideoMode()];
    case S_ASPECT:
        return aspects[current_aspect()].label;
    case S_SCALE:
    {
        int s = pcVideoScale();
        int sx = (int)(s * pcVideoAspect() / (4.0f / 3.0f) + 0.5f);   /* as pc_platform.c renders */

        snprintf(v, sizeof(v), "%dx (%d x %d)", s, 640 * sx, 480 * s);
        return v;
    }
    case S_FPS:
        return pcGsInterpEnabled() ? "60 (smooth motion)" : "30 (original)";
    case S_PAUSE:
        return pcVideoPauseUnfocused() ? "On" : "Off";
    case S_VSYNC:
        return pcVideoVsync() ? "On" : "Off";
    case S_HDTEX:
        return (gsReplaceCount() == 0) ? "No pack found" : gsReplaceEnabled() ? "On" : "Off";
    case S_MASTER:
    case S_MUSIC:
    case S_EFFECTS:
    case S_VOICE:
        snprintf(v, sizeof(v), "%d", pcAudioVolume(id - S_MASTER));
        return v;
    case S_OUTPUT:
        return pcGameMono() ? "Mono" : "Stereo";
    case S_VIBRATION:
        return (pcGameVibration() < 0) ? "No controller" : pcGameVibration() ? "On" : "Off";
    case S_DOORS:
    case S_INTRO:
    case S_MOVIES:
    case S_SAVE:
        return flag_on[id] ? "On" : "Off";
    }

    return "";
}

/* ------------------------------------------------------------------------------------------- */
/* CONTROLS */

#define MAX_BIND PC_BINDING_COUNT
static int bind_index[MAX_BIND];   /* rows: the bindings shown in recvx-config.exe */
static int nbind;
static int capturing = -1;         /* row being set */
static int capturing_pad;

static void list_bindings(void)
{
    int i;

    nbind = 0;

    for (i = 0; i < PC_BINDING_COUNT; i++)
    {
        if (!pc_binding_defs[i].hidden)
        {
            bind_index[nbind++] = i;
        }
    }
}

/* the bindings as recvx.ini has them: the SDL names, "" for none. Kept here, as they are shown every
 * frame and the file is read for each */
static char bound[PC_BINDING_COUNT][2][48];
static int bound_known;

static const char* binding(int def, int pad)
{
    if (!bound_known)
    {
        int i, k;

        for (i = 0; i < PC_BINDING_COUNT; i++)
        {
            const PcBindingDef* d = &pc_binding_defs[i];

            for (k = 0; k < 2; k++)
            {
                char key[64];

                snprintf(bound[i][k], sizeof(bound[i][k]), "%s", k ? d->pad : d->key);
                snprintf(key, sizeof(key), "%s_%s", k ? "pad" : "key", d->name);
                pcIniGet(key, bound[i][k], sizeof(bound[i][k]));

                if (_stricmp(bound[i][k], "none") == 0)
                {
                    bound[i][k][0] = 0;
                }
            }
        }

        bound_known = 1;
    }

    return bound[def][pad];
}

static void set_binding(int def, int pad, const char* name)
{
    const PcBindingDef* d = &pc_binding_defs[def];
    char key[64];
    const char* deflt = pad ? d->pad : d->key;

    snprintf(key, sizeof(key), "%s_%s", pad ? "pad" : "key", d->name);

    if (_stricmp(name, deflt) == 0)
    {
        pcIniSet(key, NULL);
    }
    else
    {
        pcIniSet(key, (name[0] != 0) ? name : "none");
    }

    bound_known = 0;
}

static const char* pad_label(const char* name)
{
    static const struct { const char* sdl, *label; } names[] = {
        { "a", "A / Cross" }, { "b", "B / Circle" }, { "x", "X / Square" }, { "y", "Y / Triangle" },
        { "back", "Back / Select" }, { "guide", "Guide" }, { "start", "Start" },
        { "leftstick", "Left stick" }, { "rightstick", "Right stick" },
        { "leftshoulder", "Left bumper" }, { "rightshoulder", "Right bumper" },
        { "lefttrigger", "Left trigger" }, { "righttrigger", "Right trigger" },
        { "dpup", "D-pad up" }, { "dpdown", "D-pad down" }, { "dpleft", "D-pad left" }, { "dpright", "D-pad right" },
        { "misc1", "Share" }, { "touchpad", "Touchpad" },
        { "paddle1", "Paddle 1" }, { "paddle2", "Paddle 2" }, { "paddle3", "Paddle 3" }, { "paddle4", "Paddle 4" },
    };
    int i;

    for (i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++)
    {
        if (_stricmp(names[i].sdl, name) == 0)
        {
            return names[i].label;
        }
    }

    return name;
}

static void reset_bindings(void)
{
    int i;
    char key[64];

    for (i = 0; i < PC_BINDING_COUNT; i++)
    {
        snprintf(key, sizeof(key), "key_%s", pc_binding_defs[i].name);
        pcIniSet(key, NULL);
        snprintf(key, sizeof(key), "pad_%s", pc_binding_defs[i].name);
        pcIniSet(key, NULL);
    }

    bound_known = 0;
    pcPadReloadBindings();
}

/* what to call the button or key of an action ("cross", "l1", ...) in the line of buttons, for what
 * the player used last: a key, an Xbox-like controller's button or a PlayStation one's */
const char* pcOptPrompt(const char* action)
{
    static const struct { const char* sdl, *xbox, *ps; } names[] = {
        { "a", "A", "Cross" }, { "b", "B", "Circle" }, { "x", "X", "Square" }, { "y", "Y", "Triangle" },
        { "back", "Back", "Share" }, { "start", "Start", "Options" }, { "leftshoulder", "LB", "L1" },
        { "rightshoulder", "RB", "R1" }, { "lefttrigger", "LT", "L2" }, { "righttrigger", "RT", "R2" },
        { "leftstick", "LS", "L3" }, { "rightstick", "RS", "R3" },
    };
    int kind = pcPadPromptKind(), i, def;
    const char* name;

    for (def = 0; (def < PC_BINDING_COUNT - 1) && (strcmp(pc_binding_defs[def].name, action) != 0); def++)
    {
    }

    name = binding(def, kind != 0);

    for (i = 0; (kind != 0) && (i < (int)(sizeof(names) / sizeof(names[0]))); i++)
    {
        if (_stricmp(names[i].sdl, name) == 0)
        {
            return (kind == 2) ? names[i].ps : names[i].xbox;
        }
    }

    if (_stricmp(name, "Return") == 0)
    {
        return "Enter";
    }

    return (name[0] != 0) ? name : "-";
}

/* ------------------------------------------------------------------------------------------- */
/* interface for adv.c (all text is plain ASCII) */

void pcOptOpen(int tab)
{
    list_resolutions();
    list_bindings();
    read_flags();
    bound_known = 0;
    capturing = -1;
    (void)tab;
}

const char* pcOptTab(int tab)
{
    return ((tab >= 0) && (tab < TABS)) ? tabs[tab].name : NULL;
}

/* the setting of a row, and for a key binding which one (else -1) */
static const Setting* setting(int tab, int row, int* bind)
{
    int i;

    *bind = -1;

    for (i = 0; i < tabs[tab].count; i++)
    {
        int n = (tabs[tab].rows[i].id == S_BINDINGS) ? nbind : 1;

        if (row < n)
        {
            if (tabs[tab].rows[i].id == S_BINDINGS)
            {
                *bind = row;
            }

            return &tabs[tab].rows[i];
        }

        row -= n;
    }

    return &tabs[tab].rows[tabs[tab].count - 1];
}

int pcOptRows(int tab)
{
    return tabs[tab].count + ((tab == TAB_CONTROLS) ? nbind - 1 : 0);
}

int pcOptGap(int tab, int row)
{
    int bind;
    const Setting* s = setting(tab, row, &bind);

    return s->gap && (bind <= 0);
}

const char* pcOptLabel(int tab, int row)
{
    int bind;
    const Setting* s = setting(tab, row, &bind);

    return (bind >= 0) ? pc_binding_defs[bind_index[bind]].label : s->label;
}

/* 1 for a key binding, which has two values: col 0 keyboard, 1 controller */
int pcOptTwoValues(int tab, int row)
{
    int bind;

    setting(tab, row, &bind);
    return bind >= 0;
}

const char* pcOptValue(int tab, int row, int col)
{
    int bind;
    const Setting* s = setting(tab, row, &bind);
    const char* name;

    if (bind < 0)
    {
        return ((s->id == S_RESET) || (s->id == S_MONITOR)) ? "" : setting_value(s->id);
    }

    if ((capturing == bind) && (capturing_pad == col))
    {
        return col ? "Press a button" : "Press a key";
    }

    name = binding(bind_index[bind], col);

    return (name[0] == 0) ? "-" : col ? pad_label(name) : name;
}

/* 0 to 1 for a row with a slider, else -1 */
float pcOptSlider(int tab, int row)
{
    int bind;
    const Setting* s = setting(tab, row, &bind);

    return ((s->id >= S_MASTER) && (s->id <= S_VOICE)) ? pcAudioVolume(s->id - S_MASTER) / 100.0f : -1.0f;
}

int pcOptDimmed(int tab, int row)
{
    int bind;
    const Setting* s = setting(tab, row, &bind);

    return ((s->id == S_HDTEX) && (gsReplaceCount() == 0)) || ((s->id == S_VIBRATION) && (pcGameVibration() < 0));
}

/* left / right on a row; 0 when there is nothing to change */
int pcOptChange(int tab, int row, int dir)
{
    int bind;
    const Setting* s = setting(tab, row, &bind);

    if ((bind >= 0) || (s->id == S_RESET) || (s->id == S_MONITOR) || pcOptDimmed(tab, row))
    {
        return 0;
    }

    setting_change(s->id, dir);
    return 1;
}

static void reset_tab(int tab)
{
    int i;

    switch (tab)
    {
    case TAB_DISPLAY:
        pcVideoSetMode(0);
        pcIniSet("aspect", NULL);
        pcVideoSetAspect(4, 3);
        pcVideoSetWindowSize(1280, 960, 1);
        pcIniSet("scale", NULL);
        pcVideoSetScale(3);
        pcGsInterpSetEnabled(0);
        pcIniSet("smooth_motion", NULL);
        pcVideoSetVsync(0);

        if (!gsReplaceEnabled() && (gsReplaceCount() > 0))
        {
            setting_change(S_HDTEX, 1);
        }

        break;
    case TAB_AUDIO:
        for (i = S_MASTER; i <= S_VOICE; i++)
        {
            pcAudioSetVolume(i - S_MASTER, 100);
        }

        pcGameSetMono(0);
        break;
    case TAB_CONTROLS:
        reset_bindings();

        if (pcGameVibration() >= 0)
        {
            pcGameSetVibration(1);
        }

        break;
    case TAB_GAME:
        for (i = 0; i < NFLAGS; i++)
        {
            pcIniSet(flags[i].key, NULL);
        }

        read_flags();
        pcVideoSetPauseUnfocused(1);
        break;
    }
}

/* OK on a row: 0 nothing, 1 done, 2 open the brightness test */
int pcOptActivate(int tab, int row, int col)
{
    int bind;
    const Setting* s = setting(tab, row, &bind);

    if (bind >= 0)
    {
        capturing = bind;
        capturing_pad = col;
        pcPadCaptureStart(col);
        return 1;
    }

    if (s->id == S_RESET)
    {
        reset_tab(tab);
        return 1;
    }

    if (s->id == S_MONITOR)
    {
        return 2;
    }

    /* a slider does not go round: OK does nothing there */
    return (pcOptSlider(tab, row) < 0.0f) && pcOptChange(tab, row, 1);
}

/* 1 while a key or button is being waited for (the page takes no other input then) */
int pcOptBusy(void)
{
    char name[64];
    int r;

    if (capturing < 0)
    {
        return 0;
    }

    r = pcPadCaptureResult(name, sizeof(name));

    if (r == 0)
    {
        return 1;
    }

    if (r > 0)
    {
        set_binding(bind_index[capturing], capturing_pad, name);
        pcPadReloadBindings();
    }

    capturing = -1;
    return 1;   /* this frame's buttons are the ones just pressed */
}

/* what the row means */
const char* pcOptHelp(int tab, int row)
{
    int bind;
    const Setting* s = setting(tab, row, &bind);

    if (capturing >= 0)
    {
        return capturing_pad ? "Press the new button." : "Press the new key.";
    }

    if (bind >= 0)
    {
        return "Choose the keyboard or the controller, then set it.";
    }

    return ((s->id == S_HDTEX) && (gsReplaceCount() == 0)) ? "Set the pack's folder with hd_textures= in recvx.ini." :
           ((s->id == S_VIBRATION) && (pcGameVibration() < 0)) ? "Connect a controller that can shake." : s->help;
}

/* the buttons, at the bottom of the page (pcUiHints in pc_ui.c) */
const char* pcOptHint(int tab, int row)
{
    int bind;
    const Setting* s = setting(tab, row, &bind);

    if (capturing >= 0)
    {
        return "Esc: cancel   Delete: no binding";
    }

    if ((row >= 0) && pcOptDimmed(tab, row))
    {
        return "Tabs: page   Cancel: back";
    }

    return (bind >= 0) ? "Left / Right: column   OK: set   Tabs: page   Cancel: back" :
           ((s->id == S_RESET) || (s->id == S_MONITOR)) ? "OK: select   Tabs: page   Cancel: back" :
                                                          "Left / Right: change   Tabs: page   Cancel: back";
}
