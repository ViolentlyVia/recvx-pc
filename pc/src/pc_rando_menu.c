/* PC port: RANDOM GAME on the title screen. The page (rows, values, texts) and what it does; adv.c
 * draws it and passes the buttons on.
 *
 * The randomizer is its own program, cvx-rando-cli next to recvx (rando/src/Cvx.Rando.Cli). "play"
 * makes a new seed in the rando folder and makes it the active one in recvx.ini (mod=, saves=).
 * The game's file tables are read once at startup, so the game then starts itself again with
 * RECVX_NEWGAME=1, which goes through the title screen straight into a new game. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#endif

#include <SDL.h>

#include "pc_platform.h"
#include "pc_os.h"
#include "pc_rando_menu.h"

#ifdef _WIN32
#define TOOL_NAME "cvx-rando-cli.exe"
#else
#define TOOL_NAME "cvx-rando-cli"
#endif

int pcIniGet(const char* key, char* out, int size);
void pcIniSet(const char* key, const char* value);
int pcRandoActive(void);
const char* pcCdDataDir(void);

/* the settings, with BioRand's ranges and defaults (RandoSettings.cs, MainWindow.xaml) */
#define KINDS 12
#define WEAPONS 13

enum {
    V_ITEMS, V_AMMO, V_HEALTH, V_INK, V_POWDER, V_AMOUNT,
    V_START, V_WEAPON1, V_WEAPON2, V_PACK,
    V_ENEMIES, V_DIFFICULTY, V_NUMBER, V_ROOMS, V_SAVEROOMS,
    V_DOORS, V_MUSIC, V_NPCS,
    V_KIND, V_ALLOW = V_KIND + KINDS, V_COUNT = V_ALLOW + WEAPONS
};

static const char* const mode_items[] = { "Shuffled", "New mix" };
static const char* const mode_random[] = { "Original", "Random" };
static const char* const mode_shuffled[] = { "Original", "Shuffled" };
static const char* const mode_enemies[] = { "Original", "Random", "Random places" };
static const char* const mode_doors[] = { "Original", "Short run", "Full run" };
static const char* const mode_weapon[] = { "None", "Any kind", "Sidearm", "Primary", "Powerful" };
static const char* const mode_hard[] = { "Easy", "Normal", "Hard", "Very hard" };
static const char* const mode_yes[] = { "No", "Yes" };
static const char* const mode_on[] = { "Off", "On" };

/* names: a choice between them; none: a slider from 0 to max */
static const struct { const char* key; int max; int normal; const char* const* names; } values[V_ALLOW] = {
    { "items", 1, 0, mode_items }, { "ammo", 31, 16, NULL }, { "health", 31, 10, NULL }, { "ink", 31, 3, NULL },
    { "powder", 31, 2, NULL }, { "amount", 15, 7, NULL },
    { "start", 1, 0, mode_random }, { "weapon1", 4, 2, mode_weapon }, { "weapon2", 4, 1, mode_weapon }, { "pack", 1, 0, mode_yes },
    { "enemies", 2, 0, mode_enemies }, { "hard", 3, 1, NULL }, { "number", 15, 2, NULL }, { "rooms", 7, 5, NULL }, { "saverooms", 1, 0, mode_yes },
    { "doors", 2, 0, mode_doors }, { "music", 1, 0, mode_shuffled }, { "npcs", 1, 0, mode_shuffled },
    /* the enemies: enemies.json's kinds, in its order; the untested ones start at none */
    { "zombie", 7, 4, NULL }, { "bat", 7, 4, NULL }, { "dog", 7, 4, NULL }, { "widow", 7, 4, NULL }, { "bander", 7, 4, NULL },
    { "hunter", 7, 4, NULL }, { "sweeper", 7, 4, NULL }, { "moth", 7, 0, NULL }, { "spotter", 7, 0, NULL },
    { "albinoid", 7, 0, NULL }, { "anatomist", 7, 0, NULL }, { "tyrant", 7, 0, NULL },
};

/* names as in enemies.json, colours as in the app's enemy bar */
static const struct { const char* name; unsigned int color; } kinds[KINDS] = {
    { "Zombie", 0xFF9A9A9A }, { "Bat", 0xFF5A3C78 }, { "Zombie Dog", 0xFF8B4513 }, { "Black Widow", 0xFF3E3E3E },
    { "Bandersnatch", 0xFF6B8E23 }, { "Hunter", 0xFF2E8B57 }, { "Sweeper", 0xFFB22222 }, { "Moth", 0xFFC8B432 },
    { "Spotter", 0xFF4682B4 }, { "Albinoid", 0xFFE6E6FA }, { "Anatomist", 0xFFA0522D }, { "Tyrant", 0xFF4B0082 },
};

static const unsigned int mix_color[4] = { 0xFFC8A032, 0xFF4E9A46, 0xFF8A8A9A, 0xFFB0503C };   /* ammo, health, ink, gunpowder */

/* item ids (items.json) */
static const struct { int id; const char* name; } weapons[WEAPONS] = {
    { 8, "Combat Knife" }, { 9, "Handgun" }, { 5, "Glock 17" }, { 142, "M1 P" }, { 4, "Shotgun" }, { 7, "Bow Gun" },
    { 34, "Sub Machine Gun" }, { 2, "Assault Rifle" }, { 3, "Sniper Rifle" }, { 6, "Grenade Launcher" }, { 32, "Magnum" },
    { 11, "Linear Launcher" }, { 1, "Rocket Launcher" },
};

static const struct { const char* name; const char* help; int items, start, enemies, difficulty, doors, music, npcs; } presets[] = {
    { "Classic", "Only the items move. A good first run.", 0, 0, 0, 1, 0, 0, 0 },
    { "Standard", "New items, enemies and music.", 1, 1, 1, 1, 0, 1, 0 },
    { "Chaos", "Everything random, doors too. Good luck.", 1, 1, 2, 2, 2, 1, 1 },
};
#define PRESETS ((int)(sizeof(presets) / sizeof(presets[0])))

enum { P_MAIN, P_ITEMS, P_WEAPONS, P_START, P_ENEMIES, P_COUNT };

static const struct { const char* title; int parent; } pages[P_COUNT] = {
    { "RANDOM GAME", -1 }, { "ITEMS", P_MAIN }, { "WEAPONS", P_ITEMS }, { "STARTING ITEMS", P_MAIN }, { "ENEMIES", P_MAIN },
};

enum { R_PRESET, R_VALUE, R_PAGE, R_START, R_SWITCH, R_RESET, R_BACK };

/* the rows of every page, in order; value: a setting, page: where OK goes; gap: space above */
static const struct { signed char page, type, value, to, gap; const char* label; const char* help; } rows[] = {
    { P_MAIN, R_PRESET, -1, -1, 0, "Preset", NULL },
    { P_MAIN, R_VALUE, V_ITEMS, P_ITEMS, 1, "Items...", NULL },
    { P_MAIN, R_VALUE, V_START, P_START, 0, "Starting items...", NULL },
    { P_MAIN, R_VALUE, V_ENEMIES, P_ENEMIES, 0, "Enemies...", NULL },
    { P_MAIN, R_VALUE, V_DOORS, -1, 0, "Doors", NULL },
    { P_MAIN, R_VALUE, V_MUSIC, -1, 0, "Music", NULL },
    { P_MAIN, R_VALUE, V_NPCS, -1, 0, "Characters", NULL },
    { P_MAIN, R_START, -1, -1, 1, "Start random game", "Makes a new seed and starts a new game with it." },
    { P_MAIN, R_SWITCH, -1, -1, 0, NULL, NULL },
    { P_MAIN, R_BACK, -1, -1, 0, "Back", "Back to the title menu." },

    { P_ITEMS, R_VALUE, V_ITEMS, -1, 0, "Items", NULL },
    { P_ITEMS, R_VALUE, V_AMMO, -1, 1, "Ammo", "How much of the new items is ammo." },
    { P_ITEMS, R_VALUE, V_HEALTH, -1, 0, "Health", "How much of the new items is herbs and sprays." },
    { P_ITEMS, R_VALUE, V_INK, -1, 0, "Ink ribbons", "How much of the new items is ink ribbons." },
    { P_ITEMS, R_VALUE, V_POWDER, -1, 0, "Gunpowder", "How much is bow gun powder (needs the Bow Gun)." },
    { P_ITEMS, R_VALUE, V_AMOUNT, -1, 1, "Ammo in a pickup", "100% is the game's own amount." },
    { P_ITEMS, R_PAGE, -1, P_WEAPONS, 0, "Weapons...", "Which weapons can turn up." },
    { P_ITEMS, R_RESET, -1, -1, 1, "Reset", "Puts this page back to the usual values." },
    { P_ITEMS, R_BACK, -1, -1, 0, "Back", "Back to the random game page." },

    { P_WEAPONS, R_VALUE, V_ALLOW + 0, -1, 0, NULL, NULL }, { P_WEAPONS, R_VALUE, V_ALLOW + 1, -1, 0, NULL, NULL },
    { P_WEAPONS, R_VALUE, V_ALLOW + 2, -1, 0, NULL, NULL }, { P_WEAPONS, R_VALUE, V_ALLOW + 3, -1, 0, NULL, NULL },
    { P_WEAPONS, R_VALUE, V_ALLOW + 4, -1, 0, NULL, NULL }, { P_WEAPONS, R_VALUE, V_ALLOW + 5, -1, 0, NULL, NULL },
    { P_WEAPONS, R_VALUE, V_ALLOW + 6, -1, 0, NULL, NULL }, { P_WEAPONS, R_VALUE, V_ALLOW + 7, -1, 0, NULL, NULL },
    { P_WEAPONS, R_VALUE, V_ALLOW + 8, -1, 0, NULL, NULL }, { P_WEAPONS, R_VALUE, V_ALLOW + 9, -1, 0, NULL, NULL },
    { P_WEAPONS, R_VALUE, V_ALLOW + 10, -1, 0, NULL, NULL }, { P_WEAPONS, R_VALUE, V_ALLOW + 11, -1, 0, NULL, NULL },
    { P_WEAPONS, R_VALUE, V_ALLOW + 12, -1, 0, NULL, NULL },
    { P_WEAPONS, R_RESET, -1, -1, 1, "Reset", "Allows every weapon again." },
    { P_WEAPONS, R_BACK, -1, -1, 0, "Back", "Back to the items." },

    { P_START, R_VALUE, V_START, -1, 0, "Starting items", NULL },
    { P_START, R_VALUE, V_WEAPON1, -1, 1, "First weapon", NULL },
    { P_START, R_VALUE, V_WEAPON2, -1, 0, "Second weapon", NULL },
    { P_START, R_VALUE, V_PACK, -1, 1, "Side pack", "Start with the bigger inventory." },
    { P_START, R_RESET, -1, -1, 1, "Reset", "Puts this page back to the usual values." },
    { P_START, R_BACK, -1, -1, 0, "Back", "Back to the random game page." },

    { P_ENEMIES, R_VALUE, V_ENEMIES, -1, 0, "Enemies", NULL },
    { P_ENEMIES, R_VALUE, V_DIFFICULTY, -1, 0, "Difficulty", "How many of the hard ones can share a room." },
    { P_ENEMIES, R_VALUE, V_NUMBER, -1, 1, "Enemies in a room", "The average, with random places." },
    { P_ENEMIES, R_VALUE, V_ROOMS, -1, 0, "Rooms with enemies", "Of the rooms that can have them, with random places." },
    { P_ENEMIES, R_VALUE, V_SAVEROOMS, -1, 0, "In save rooms too", "With random places, no room is safe." },
    { P_ENEMIES, R_VALUE, V_KIND + 0, -1, 1, NULL, NULL }, { P_ENEMIES, R_VALUE, V_KIND + 1, -1, 0, NULL, NULL },
    { P_ENEMIES, R_VALUE, V_KIND + 2, -1, 0, NULL, NULL }, { P_ENEMIES, R_VALUE, V_KIND + 3, -1, 0, NULL, NULL },
    { P_ENEMIES, R_VALUE, V_KIND + 4, -1, 0, NULL, NULL }, { P_ENEMIES, R_VALUE, V_KIND + 5, -1, 0, NULL, NULL },
    { P_ENEMIES, R_VALUE, V_KIND + 6, -1, 0, NULL, NULL }, { P_ENEMIES, R_VALUE, V_KIND + 7, -1, 0, NULL, NULL },
    { P_ENEMIES, R_VALUE, V_KIND + 8, -1, 0, NULL, NULL }, { P_ENEMIES, R_VALUE, V_KIND + 9, -1, 0, NULL, NULL },
    { P_ENEMIES, R_VALUE, V_KIND + 10, -1, 0, NULL, NULL }, { P_ENEMIES, R_VALUE, V_KIND + 11, -1, 0, NULL, NULL },
    { P_ENEMIES, R_RESET, -1, -1, 1, "Reset", "Puts this page back to the usual values." },
    { P_ENEMIES, R_BACK, -1, -1, 0, "Back", "Back to the random game page." },
};
#define ROWS ((int)(sizeof(rows) / sizeof(rows[0])))

static int chosen[V_COUNT];
static int own[V_COUNT], has_own;  /* the player's own mix, kept while they look at the presets */
static int page, page_row[P_COUNT];/* row: an index into rows */
static int state = RM_CLOSED;
static int yes;
static int asking_switch;          /* the question is about the row R_SWITCH */
static char last_seed[32];         /* the random game to go back to, while the normal one is played */
static int cancelling;
static unsigned int started;       /* SDL ticks */
static char status[256], error[256];

/* ------------------------------------------------------------------------------------------- */

static void in_exe_dir(char* out, int size, const char* name)
{
    char dir[1024];

    pcPlatformExeDir(dir, sizeof(dir));
    snprintf(out, size, "%s/%s", dir, name);
}

/* the title menu has RANDOM GAME: the randomizer is there, and the game's files are extracted
 * (a disc image has no mod folders) */
int pcRandoMenuAvailable(void)
{
    static int known = -1;

    if (known < 0)
    {
        char path[1100];
        FILE* f;

        in_exe_dir(path, sizeof(path), TOOL_NAME);
        f = fopen(path, "rb");
        known = (f != NULL) && (pcCdDataDir() != NULL);

        if (f != NULL)
        {
            fclose(f);
        }

        pcLog("random game: %s", known ? "available" : "not available (" TOOL_NAME " or the data folder is missing)");
    }

    return known;
}

/* 1 once after a restart into a new game; peek leaves it for the title screen to take */
int pcAutoNewGame(int peek)
{
    static int taken;
    const char* e = getenv("RECVX_NEWGAME");

    if (taken || (e == NULL) || (e[0] != '1'))
    {
        return 0;
    }

    taken = !peek;
    return 1;
}

static int normal(int v)
{
    return (v >= V_ALLOW) ? 1 : values[v].normal;
}

static int most(int v)
{
    return (v >= V_ALLOW) ? 1 : values[v].max;
}

static const char* key(int v)
{
    static char k[16];

    if (v < V_ALLOW)
    {
        return values[v].key;
    }

    snprintf(k, sizeof(k), "w%d", weapons[v - V_ALLOW].id);
    return k;
}

static void take_preset(int p, int* out)
{
    int v;

    for (v = 0; v < V_COUNT; v++)
    {
        out[v] = normal(v);
    }

    out[V_ITEMS] = presets[p].items;
    out[V_START] = presets[p].start;
    out[V_ENEMIES] = presets[p].enemies;
    out[V_DIFFICULTY] = presets[p].difficulty;
    out[V_DOORS] = presets[p].doors;
    out[V_MUSIC] = presets[p].music;
    out[V_NPCS] = presets[p].npcs;
}

/* the preset the settings are, or -1 */
static int current_preset(void)
{
    int p, v[V_COUNT];

    for (p = 0; p < PRESETS; p++)
    {
        take_preset(p, v);

        if (memcmp(chosen, v, sizeof(chosen)) == 0)
        {
            return p;
        }
    }

    return -1;
}

static void keep_own(void)
{
    if (current_preset() < 0)
    {
        memcpy(own, chosen, sizeof(own));
        has_own = 1;
    }
}

/* random_game=<key>:<value> ..., only what differs from the usual values */
static void load_settings(void)
{
    char text[1200];
    char* p;
    int v;

    take_preset(1, chosen);

    if (pcIniGet("random_game", text, sizeof(text)) && (strchr(text, ':') != NULL))
    {
        for (v = 0; v < V_COUNT; v++)
        {
            chosen[v] = normal(v);
        }

        for (p = strtok(text, " "); p != NULL; p = strtok(NULL, " "))
        {
            char* colon = strchr(p, ':');
            int n;

            if (colon == NULL)
            {
                continue;
            }

            *colon = 0;
            n = atoi(colon + 1);

            for (v = 0; v < V_COUNT; v++)
            {
                if ((strcmp(p, key(v)) == 0) && (n >= 0) && (n <= most(v)))
                {
                    chosen[v] = n;
                }
            }
        }
    }

    keep_own();
}

static void save_settings(void)
{
    char text[1200];
    int v, n;

    n = snprintf(text, sizeof(text), "items:%d", chosen[V_ITEMS]);

    for (v = V_ITEMS + 1; v < V_COUNT; v++)
    {
        if (chosen[v] != normal(v))
        {
            n += snprintf(text + n, sizeof(text) - n, " %s:%d", key(v), chosen[v]);
        }
    }

    pcIniSet("random_game", text);
}

static int has_random_saves(void)
{
    char spec[1100];
    struct _finddata_t fd;
    intptr_t h;
    int found = 0;

    in_exe_dir(spec, sizeof(spec), "saves_rando/*");

    if ((h = _findfirst(spec, &fd)) == -1)
    {
        return 0;
    }

    do
    {
        found |= (strcmp(fd.name, ".") != 0) && (strcmp(fd.name, "..") != 0);
    } while (_findnext(h, &fd) == 0);

    _findclose(h);
    return found;
}

/* ------------------------------------------------------------------------------------------- */

static void fail(const char* text)
{
    snprintf(error, sizeof(error), "%s", text);
    pcLog("random game: failed: %s", text);
    state = RM_FAILED;
}

static const char* args[80];
static int arg_count;

static void arg(const char* a)
{
    if (arg_count < (int)(sizeof(args) / sizeof(args[0])) - 1)
    {
        args[arg_count++] = a;
        args[arg_count] = NULL;
    }
}

static void arg_number(const char* name, int n)
{
    static char text[16][12];
    static int next;
    char* t = text[next++ % 16];

    snprintf(t, sizeof(text[0]), "%d", n);
    arg(name);
    arg(t);
}

/* the settings as options of the randomizer (Cli.cs, ReadSettings) */
static void setting_args(void)
{
    static const char* const weapon[] = { "none", "random", "sidearm", "primary", "powerful" };
    static char allowed[128], ratios[256];
    int i, n, differs;

    arg("--mode");
    arg(chosen[V_ITEMS] ? "custom" : "shuffle");
    arg_number("--ammo-quantity", chosen[V_AMOUNT] + 1);

    if (chosen[V_ITEMS])
    {
        arg_number("--ratio-ammo", chosen[V_AMMO]);
        arg_number("--ratio-health", chosen[V_HEALTH]);
        arg_number("--ratio-ink", chosen[V_INK]);
        arg_number("--ratio-gunpowder", chosen[V_POWDER]);

        for (i = 0, n = 0, differs = 0, allowed[0] = 0; i < WEAPONS; i++)
        {
            if (chosen[V_ALLOW + i])
            {
                n += snprintf(allowed + n, sizeof(allowed) - n, "%s%d", (n > 0) ? "," : "", weapons[i].id);
            }
            else
            {
                differs = 1;
            }
        }

        if (differs)
        {
            arg("--weapons");
            arg(allowed);
        }
    }

    if (chosen[V_START])
    {
        arg("--inventory");
        arg("--start-weapon1");
        arg(weapon[chosen[V_WEAPON1]]);
        arg("--start-weapon2");
        arg(weapon[chosen[V_WEAPON2]]);
    }

    if (chosen[V_PACK])
    {
        arg("--side-pack");
    }

    if (chosen[V_ENEMIES])
    {
        arg("--enemies");
        arg_number("--enemy-difficulty", chosen[V_DIFFICULTY]);

        for (i = 0, n = 0, differs = 0; i < KINDS; i++)
        {
            n += snprintf(ratios + n, sizeof(ratios) - n, "%s%s=%d", (n > 0) ? "," : "", kinds[i].name, chosen[V_KIND + i]);
            differs |= (chosen[V_KIND + i] != normal(V_KIND + i));
        }

        if (differs)   /* else the difficulty's own mix, as in the app */
        {
            arg("--enemy-ratios");
            arg(ratios);
        }
    }

    if (chosen[V_ENEMIES] == 2)
    {
        arg("--enemy-placements");
        arg_number("--enemy-quantity", chosen[V_NUMBER]);
        arg_number("--enemy-rooms", chosen[V_ROOMS]);

        if (chosen[V_SAVEROOMS])
        {
            arg("--enemies-in-save-rooms");
        }
    }

    if (chosen[V_DOORS])
    {
        arg("--doors");
        arg_number("--segments", (chosen[V_DOORS] == 1) ? 2 : 4);
        arg_number("--segment-size", (chosen[V_DOORS] == 1) ? 4 : 8);
    }

    if (chosen[V_MUSIC])
    {
        arg("--music");
    }

    if (chosen[V_NPCS])
    {
        arg("--npcs");
    }
}

static void start_tool(void)
{
    static char tool[1100], dir[1024], out[1100], biorand[1024];
    char line[1200];
    int i, n;

    pcPlatformExeDir(dir, sizeof(dir));
    in_exe_dir(tool, sizeof(tool), TOOL_NAME);
    in_exe_dir(out, sizeof(out), "random_game.log");

    arg_count = 0;
    arg(tool);
    arg("play");
    arg("--game");
    arg(dir);
    arg("--data");
    arg(pcCdDataDir());

    if (pcIniGet("biorand", biorand, sizeof(biorand)) && (biorand[0] != 0))
    {
        arg("--biorand");
        arg(biorand);
    }

    i = arg_count;
    setting_args();

    for (n = 0, line[0] = 0; (i < arg_count) && (n < (int)sizeof(line)); i++)
    {
        n += snprintf(line + n, sizeof(line) - n, " %s", args[i]);
    }

    save_settings();
    snprintf(status, sizeof(status), "Starting...");
    cancelling = 0;
    started = SDL_GetTicks();
    remove(out);

    if (!pcOsRun(args, out))
    {
        fail("The randomizer could not be started.");
        return;
    }

    pcLog("random game: making a seed:%s", line);
    state = RM_WORKING;
}

/* the last whole line the randomizer wrote */
static void read_status(void)
{
    char path[1100], line[256];
    FILE* f;

    in_exe_dir(path, sizeof(path), "random_game.log");

    if ((f = fopen(path, "r")) == NULL)
    {
        return;
    }

    while (fgets(line, sizeof(line), f) != NULL)
    {
        size_t n = strlen(line);

        if ((n > 1) && (line[n - 1] == '\n'))
        {
            line[n - 1] = 0;
            line[strcspn(line, "\r")] = 0;
            snprintf(status, sizeof(status), "%s", line);
        }
    }

    fclose(f);
}

static int committing(void)
{
    return strncmp(status, "Finishing", 9) == 0;
}

/* once a frame while the page is open */
static void poll(void)
{
    static unsigned int last;
    int code;

    if (state != RM_WORKING)
    {
        return;
    }

    if (!cancelling && (SDL_GetTicks() - last >= 100))
    {
        last = SDL_GetTicks();
        read_status();
    }

    if ((code = pcOsRunResult()) < 0)
    {
        return;
    }

    if (code == 0)
    {
        /* also when Cancel came too late: the new seed is the active one by now */
        read_status();
        pcLog("random game: %s", status);
        state = RM_DONE;
        pcOsRestart("RECVX_NEWGAME", "1");
    }
    else if (cancelling)
    {
        pcLog("random game: cancelled");
        state = RM_PAGE;
    }
    else
    {
        read_status();
        fail((strncmp(status, "error: ", 7) == 0) ? status + 7 : "The randomizer stopped. See random_game.log.");
    }
}

/* the seed folder in rando, "" without one (the randomizer keeps only the last) */
static void find_last_seed(void)
{
    char spec[1100];
    struct _finddata_t fd;
    intptr_t h;

    last_seed[0] = 0;
    in_exe_dir(spec, sizeof(spec), "rando/*");

    if (pcRandoActive() || ((h = _findfirst(spec, &fd)) == -1))
    {
        return;
    }

    do
    {
        size_t n = strlen(fd.name);

        if ((n < sizeof(last_seed)) && (strspn(fd.name, "0123456789") == n))
        {
            char name[64];
            FILE* f;

            snprintf(name, sizeof(name), "rando/%s/rando.ini", fd.name);
            in_exe_dir(spec, sizeof(spec), name);

            if ((f = fopen(spec, "rb")) != NULL)
            {
                snprintf(last_seed, sizeof(last_seed), "%s", fd.name);
                fclose(f);
            }
        }
    } while (_findnext(h, &fd) == 0);

    _findclose(h);
}

/* as the randomizer's GameFolder.Play */
static void last_game(void)
{
    char v[1024], mod[64];

    if (!pcIniGet("saves_normal", v, sizeof(v)))
    {
        if (!pcIniGet("saves", v, sizeof(v)) || (v[0] == 0))
        {
            strcpy(v, "*");
        }

        pcIniSet("saves_normal", v);
    }

#ifdef _WIN32
    snprintf(mod, sizeof(mod), "rando\\%s", last_seed);
#else
    snprintf(mod, sizeof(mod), "rando/%s", last_seed);
#endif
    pcIniSet("mod", mod);
    pcIniSet("saves", "saves_rando");
    pcLog("random game: back to seed %s", last_seed);
    state = RM_DONE;
    pcOsRestart("RECVX_NEWGAME", "0");
}

/* as the randomizer's own "Play normal game": no mod, the player's saves= back */
static void normal_game(void)
{
    char v[1024];

    pcIniSet("mod", NULL);

    if (pcIniGet("saves_normal", v, sizeof(v)))
    {
        pcIniSet("saves", ((v[0] != 0) && (strcmp(v, "*") != 0)) ? v : NULL);
    }

    pcIniSet("saves_normal", NULL);
    pcLog("random game: back to the normal game");
    state = RM_DONE;
    pcOsRestart("RECVX_NEWGAME", "0");
}

/* ------------------------------------------------------------------------------------------- */
/* interface for adv.c (all text is plain ASCII) */

void pcRmOpen(void)
{
    int i;

    load_settings();
    find_last_seed();
    state = RM_PAGE;
    page = P_MAIN;

    for (i = ROWS - 1; i >= 0; i--)
    {
        page_row[rows[i].page] = i;   /* each page's first */
    }
}

int pcRmState(void)
{
    poll();
    return state;
}

const char* pcRmTitle(void)
{
    return pages[page].title;
}

int pcRmRows(void)
{
    return ROWS;
}

int pcRmRow(void)
{
    return page_row[page];
}

/* whether the row is on the open page */
int pcRmShown(int r)
{
    return (rows[r].page == page) && ((rows[r].type != R_SWITCH) || pcRandoActive() || (last_seed[0] != 0));
}

int pcRmGap(int r)
{
    return rows[r].gap;
}

const char* pcRmLabel(int r)
{
    int v = rows[r].value;

    if (rows[r].type == R_SWITCH)
    {
        return pcRandoActive() ? "Return to normal game" : "Return to last random game";
    }

    return (rows[r].label != NULL) ? rows[r].label : (v >= V_ALLOW) ? weapons[v - V_ALLOW].name : kinds[v - V_KIND].name;
}

/* "" for a row that does something */
const char* pcRmValue(int r)
{
    static char text[16];
    int v = rows[r].value, n, sum;

    if (rows[r].type == R_PRESET)
    {
        int p = current_preset();

        return (p < 0) ? "Custom" : presets[p].name;
    }

    if (v < 0)
    {
        return "";
    }

    n = chosen[v];

    if (v >= V_ALLOW)
    {
        return mode_on[n];
    }

    if (values[v].names != NULL)
    {
        return values[v].names[n];
    }

    switch (v)
    {
    case V_AMMO:
    case V_HEALTH:
    case V_INK:
    case V_POWDER:
        /* its share of the mix */
        sum = chosen[V_AMMO] + chosen[V_HEALTH] + chosen[V_INK] + chosen[V_POWDER];
        n = (n * 100 + sum / 2) / sum;
        break;
    case V_AMOUNT:
        n = ((n + 1) * 100 + 4) / 8;
        break;
    case V_ROOMS:
        n = (n * 100 + 3) / 7;
        break;
    case V_DIFFICULTY:
        return mode_hard[n];
    case V_NUMBER:
        snprintf(text, sizeof(text), "%d", n + 1);
        return text;
    default:
        snprintf(text, sizeof(text), "%d", n);
        return (n == 0) ? "None" : text;
    }

    if ((n == 0) && (chosen[v] == 0))
    {
        return "None";
    }

    snprintf(text, sizeof(text), "%d%%", (n > 0) ? n : 1);
    return text;
}

/* where the slider's knob is (0 to 1), or -1 for a row without one */
float pcRmSlider(int r)
{
    int v = rows[r].value;

    return ((v < 0) || (v >= V_ALLOW) || (values[v].names != NULL)) ? -1.0f : (float)chosen[v] / (float)values[v].max;
}

/* which mode a setting belongs to, and the least it needs there to count */
static int needs(int v, int* mode)
{
    *mode = 1;

    if (((v >= V_AMMO) && (v <= V_POWDER)) || (v >= V_ALLOW))
    {
        return V_ITEMS;
    }

    if ((v == V_WEAPON1) || (v == V_WEAPON2))
    {
        return V_START;
    }

    if ((v == V_DIFFICULTY) || ((v >= V_KIND) && (v < V_ALLOW)))
    {
        return V_ENEMIES;
    }

    if ((v == V_NUMBER) || (v == V_ROOMS) || (v == V_SAVEROOMS))
    {
        *mode = 2;
        return V_ENEMIES;
    }

    return -1;
}

/* a setting without effect as things are (changing it switches on what it belongs to) */
int pcRmDimmed(int r)
{
    int mode, v = rows[r].value, on = (v < 0) ? -1 : needs(v, &mode);

    return (on >= 0) && (chosen[on] < mode);
}

/* the bar under the list: how the mix is made up. 0 after the last part */
int pcRmBar(int i, float* share, unsigned int* color)
{
    int first = (page == P_ITEMS) ? V_AMMO : V_KIND, count = (page == P_ITEMS) ? 4 : KINDS, sum = 0, k;

    if (((page != P_ITEMS) && (page != P_ENEMIES)) || (i >= count) ||
        ((page == P_ITEMS) ? !chosen[V_ITEMS] : !chosen[V_ENEMIES]))
    {
        return 0;
    }

    for (k = 0; k < count; k++)
    {
        sum += chosen[first + k];
    }

    *share = (float)chosen[first + i] / (float)sum;
    *color = (page == P_ITEMS) ? mix_color[i] : kinds[i].color;
    return 1;
}

/* the color of the row's part of the bar, or 0 */
unsigned int pcRmColor(int r)
{
    int v = rows[r].value;

    return ((v >= V_AMMO) && (v <= V_POWDER)) ? mix_color[v - V_AMMO] : ((v >= V_KIND) && (v < V_ALLOW)) ? kinds[v - V_KIND].color : 0;
}

static int usual_kinds(void)
{
    int i;

    for (i = 0; i < KINDS; i++)
    {
        if (chosen[V_KIND + i] != normal(V_KIND + i))
        {
            return 0;
        }
    }

    return 1;
}

const char* pcRmHelp(void)
{
    static const char* const items[] = { "The game's own items in new places.", "New items and ammo in every room. It stays beatable." };
    static const char* const start[] = { "Start with the usual items.", "Start with random weapons and a healing item." };
    static const char* const enemies[] = { "Enemies stay as they are.", "Each room's enemies become another kind.",
                                           "Random kinds, in random places and numbers." };
    static const char* const doors[] = { "Doors lead where they always did.", "Random doors through about half of the rooms, as Claire.",
                                         "Random doors through the whole game, as Claire." };
    static const char* const music[] = { "Every room keeps its music.", "The game's tracks swap with others of their kind." };
    static const char* const npcs[] = { "Everyone looks and sounds as they should.", "Steve, Alfred and the others swap looks and voices." };
    static const char* const weapon[] = { "No weapon here.", "Any kind of weapon, or none.", "A knife or a handgun.",
                                          "A shotgun, rifle, bow gun or machine gun.", "A magnum or a launcher." };
    int r = page_row[page], v = rows[r].value;

    if (rows[r].help != NULL)
    {
        return rows[r].help;
    }

    if (rows[r].type == R_PRESET)
    {
        int p = current_preset();

        return (p < 0) ? "Your own mix." : presets[p].help;
    }

    if (rows[r].type == R_SWITCH)
    {
        return pcRandoActive() ? "Plays the original game again, with your own saves." : "Plays your last random game again, with its saves.";
    }

    switch (v)
    {
    case V_ITEMS:   return items[chosen[v]];
    case V_START:   return start[chosen[v]];
    case V_ENEMIES: return enemies[chosen[v]];
    case V_DOORS:   return doors[chosen[v]];
    case V_MUSIC:   return music[chosen[v]];
    case V_NPCS:    return npcs[chosen[v]];
    case V_WEAPON1:
    case V_WEAPON2: return weapon[chosen[v]];
    }

    if (v >= V_ALLOW)
    {
        return "Whether it can turn up, also as a starting weapon.";
    }

    if (normal(v) == 0)
    {
        return "Not tried in the game much yet: it may misbehave.";
    }

    return usual_kinds() ? "How often it comes. Now the difficulty sets the mix." : "How often it comes, next to the others.";
}

/* what OK does on this row */
const char* pcRmHint(void)
{
    int r = page_row[page];

    return (rows[r].to >= 0) ? ((rows[r].value >= 0) ? "Left / Right: change      OK: more settings      Cancel: back"
                                                     : "OK: open      Cancel: back")
         : ((rows[r].value >= 0) || (rows[r].type == R_PRESET)) ? "Left / Right: change      Cancel: back"
                                                                : "OK: select      Cancel: back";
}

/* the question of RM_CONFIRM: line 0 and 1 */
const char* pcRmQuestion(int line)
{
    if (asking_switch)
    {
        if (line == 0)
        {
            return pcRandoActive() ? "Return to the normal game?" : "Return to your last random game?";
        }

        return pcRandoActive() ? "This random game is kept until you make another." : "Your normal saves are not touched.";
    }

    if (line == 0)
    {
        return "Start a new random game?";
    }

    return has_random_saves() ? "This deletes the saves of your last random game."
                              : "Your normal saves are not touched.";
}

int pcRmYes(void)
{
    return yes;
}

/* what is going on (RM_WORKING), or what went wrong (RM_FAILED) */
const char* pcRmStatus(void)
{
    return (state == RM_FAILED) ? error : (state == RM_DONE) ? "Starting the game..." : cancelling ? "Cancelling..." : status;
}

int pcRmCanCancel(void)
{
    return (state == RM_WORKING) && !cancelling && !committing();
}

/* 0 to 1: the randomizer's steps by the time they take */
float pcRmProgress(void)
{
    static const struct { const char* text; float at, next, seconds; } steps[] = {
        { "Reading", 0.02f, 0.08f, 1.0f }, { "Making the door", 0.08f, 0.2f, 3.0f }, { "Placing", 0.2f, 0.35f, 3.0f },
        { "Patching", 0.35f, 0.4f, 1.0f }, { "Choosing", 0.4f, 0.48f, 2.0f }, { "Shuffling", 0.48f, 0.5f, 1.0f },
        { "Writing enemy", 0.8f, 0.9f, 2.0f }, { "Writing the title", 0.9f, 0.92f, 1.0f },
        { "Writing the NPC", 0.92f, 0.97f, 2.0f }, { "Writing", 0.5f, 0.8f, 6.0f }, { "Finishing", 0.98f, 1.0f, 1.0f },
        { "Seed", 1.0f, 1.0f, 1.0f },
    };
    static int at = -1;
    static unsigned int since;
    int i;

    for (i = 0; i < (int)(sizeof(steps) / sizeof(steps[0])); i++)
    {
        if (strncmp(status, steps[i].text, strlen(steps[i].text)) == 0)
        {
            float t;

            if (i != at)
            {
                at = i;
                since = SDL_GetTicks();
            }

            t = (float)(SDL_GetTicks() - since) / 1000.0f / steps[i].seconds;
            return steps[i].at + (steps[i].next - steps[i].at) * ((t > 1.0f) ? 1.0f : t);
        }
    }

    return 0.0f;
}

int pcRmSeconds(void)
{
    return (int)((SDL_GetTicks() - started) / 1000);
}

/* the sum of a group whose last one must not go to nothing */
static int group_sum(int first, int count)
{
    int sum = 0;

    while (count-- > 0)
    {
        sum += chosen[first + count];
    }

    return sum;
}

/* returns 0 when nothing changed */
static int change(int dir)
{
    int r = page_row[page], v = rows[r].value, on, mode, before, n;

    if (rows[r].type == R_PRESET)
    {
        int count = PRESETS + has_own, p = current_preset();

        p = ((p < 0) ? PRESETS : p) + dir;
        p = (p + count) % count;

        if (p == PRESETS)
        {
            memcpy(chosen, own, sizeof(chosen));
        }
        else
        {
            take_preset(p, chosen);
        }

        return 1;
    }

    before = chosen[v];
    n = before + dir;

    if (pcRmSlider(r) >= 0.0f)
    {
        n = (n < 0) ? 0 : (n > most(v)) ? most(v) : n;   /* a slider stops at its ends, a choice goes round */
    }
    else
    {
        n = (n + most(v) + 1) % (most(v) + 1);
    }

    chosen[v] = n;

    /* a mix of nothing can't be made (gunpowder alone may be nothing too) */
    if ((group_sum(V_AMMO, 3) == 0) || (group_sum(V_KIND, KINDS) == 0) || (group_sum(V_ALLOW, WEAPONS) == 0))
    {
        chosen[v] = before;
    }

    if (chosen[v] == before)
    {
        return 0;
    }

    if (((on = needs(v, &mode)) >= 0) && (chosen[on] < mode))
    {
        chosen[on] = mode;
    }

    keep_own();
    return 1;
}

/* the open page's settings to their usual values; its mode stays */
static void reset_page(void)
{
    int i;

    for (i = 0; i < ROWS; i++)
    {
        int v = rows[i].value;

        if ((rows[i].page == page) && (v >= 0) && (v != V_ITEMS) && (v != V_START) && (v != V_ENEMIES))
        {
            chosen[v] = normal(v);
        }
    }

    keep_own();
}

/* a button; returns the system sound for it (CallSystemSe), or -1 */
int pcRmInput(int button)
{
    int dir = (button == RM_LEFT) ? -1 : (button == RM_RIGHT) ? 1 : 0;
    int r = page_row[page];

    switch (state)
    {
    case RM_PAGE:
        if ((button == RM_CANCEL) || ((button == RM_OK) && (rows[r].type == R_BACK)))
        {
            if (page == P_MAIN)
            {
                save_settings();
                state = RM_CLOSED;
            }
            else
            {
                page = pages[page].parent;
            }

            return 0;
        }

        if ((button == RM_UP) || (button == RM_DOWN))
        {
            do
            {
                r = (r + ((button == RM_UP) ? ROWS - 1 : 1)) % ROWS;
            } while (!pcRmShown(r));

            page_row[page] = r;
            return 2;
        }

        if (button == RM_OK)
        {
            if (rows[r].to >= 0)
            {
                page = rows[r].to;
                return 3;
            }

            if (rows[r].type == R_RESET)
            {
                reset_page();
                return 3;
            }

            if ((rows[r].type == R_START) || (rows[r].type == R_SWITCH))
            {
                asking_switch = (rows[r].type == R_SWITCH);
                yes = asking_switch || !has_random_saves();
                state = RM_CONFIRM;
                return 3;
            }

            /* a slider has no "next" */
            return ((pcRmSlider(r) < 0.0f) && change(1)) ? 2 : -1;
        }

        if ((dir != 0) && ((rows[r].value >= 0) || (rows[r].type == R_PRESET)))
        {
            return change(dir) ? 2 : -1;
        }

        break;
    case RM_CONFIRM:
        if ((button == RM_CANCEL) || ((button == RM_OK) && !yes))
        {
            state = RM_PAGE;
            return 0;
        }

        if (dir != 0)
        {
            yes = !yes;
            return 2;
        }

        if (button == RM_OK)
        {
            if (asking_switch)
            {
                if (pcRandoActive())
                {
                    normal_game();
                }
                else
                {
                    last_game();
                }
            }
            else
            {
                start_tool();
            }

            return 3;
        }

        break;
    case RM_WORKING:
        if ((button == RM_CANCEL) && pcRmCanCancel())
        {
            cancelling = 1;
            pcOsRunStop();
            return 0;
        }

        break;
    case RM_FAILED:
        if ((button == RM_OK) || (button == RM_CANCEL))
        {
            state = RM_PAGE;
            return 0;
        }

        break;
    }

    return -1;
}
