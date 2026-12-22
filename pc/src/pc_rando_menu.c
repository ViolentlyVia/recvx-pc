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

enum { S_ITEMS, S_START, S_ENEMIES, S_DIFFICULTY, S_DOORS, S_MUSIC, S_NPCS, S_COUNT };

/* what a row shows; its values as options for the randomizer */
static const struct {
    const char* label;
    int count;
    const char* value[4];
    const char* option[4];
    const char* help[4];
} settings[S_COUNT] = {
    { "Items", 2, { "Shuffled", "New mix" }, { "--mode shuffle", "--mode custom" },
      { "The game's own items in new places.", "New items and ammo in every room. It stays beatable." } },
    { "Starting items", 2, { "Original", "Random" }, { "", "--inventory" },
      { "Start with the usual items.", "Start with random weapons and a healing item." } },
    { "Enemies", 3, { "Original", "Random", "Random places" }, { "", "--enemies", "--enemies --enemy-placements" },
      { "Enemies stay as they are.", "Each room's enemies become another kind.",
        "Random kinds, in random places and numbers." } },
    { "Enemy difficulty", 4, { "Easy", "Normal", "Hard", "Very hard" },
      { "--enemy-difficulty 0", "--enemy-difficulty 1", "--enemy-difficulty 2", "--enemy-difficulty 3" },
      { "Which random enemies come up, and how many.", "Which random enemies come up, and how many.",
        "Which random enemies come up, and how many.", "Which random enemies come up, and how many." } },
    { "Doors", 3, { "Original", "Short run", "Full run" },
      { "", "--doors --segments 2 --segment-size 4", "--doors" },
      { "Doors lead where they always did.", "Random doors through about half of the rooms, as Claire.",
        "Random doors through the whole game, as Claire." } },
    { "Music", 2, { "Original", "Shuffled" }, { "", "--music" },
      { "Every room keeps its music.", "The game's tracks swap with others of their kind." } },
    { "Characters", 2, { "Original", "Shuffled" }, { "", "--npcs" },
      { "Everyone looks and sounds as they should.", "Steve, Alfred and the others swap looks and voices." } },
};

static const struct { const char* name; const char* help; int v[S_COUNT]; } presets[] = {
    { "Classic", "Only the items move. A good first run.", { 0, 0, 0, 1, 0, 0, 0 } },
    { "Standard", "New items, enemies and music.", { 1, 1, 1, 1, 0, 1, 0 } },
    { "Chaos", "Everything random, doors too. Good luck.", { 1, 1, 2, 2, 2, 1, 1 } },
};
#define PRESETS ((int)(sizeof(presets) / sizeof(presets[0])))

enum { R_PRESET, R_FIRST, R_START = R_FIRST + S_COUNT, R_SWITCH, R_BACK };

static int chosen[S_COUNT];
static int state = RM_CLOSED;
static int row, yes;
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

static void load_settings(void)
{
    char v[64];
    int i;

    memcpy(chosen, presets[1].v, sizeof(chosen));

    if (pcIniGet("random_game", v, sizeof(v)))
    {
        for (i = 0; (i < S_COUNT) && (v[i] != 0); i++)
        {
            int n = v[i] - '0';

            if ((n >= 0) && (n < settings[i].count))
            {
                chosen[i] = n;
            }
        }
    }
}

static void save_settings(void)
{
    char v[S_COUNT + 1];
    int i;

    for (i = 0; i < S_COUNT; i++)
    {
        v[i] = (char)('0' + chosen[i]);
    }

    v[S_COUNT] = 0;
    pcIniSet("random_game", v);
}

/* the preset the settings are, or -1 */
static int current_preset(void)
{
    int i;

    for (i = 0; i < PRESETS; i++)
    {
        if (memcmp(chosen, presets[i].v, sizeof(chosen)) == 0)
        {
            return i;
        }
    }

    return -1;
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

static void start_tool(void)
{
    static char options[S_COUNT][64];
    static char tool[1100], dir[1024], out[1100], biorand[1024];
    const char* argv[48];
    int n = 0, i;

    pcPlatformExeDir(dir, sizeof(dir));
    in_exe_dir(tool, sizeof(tool), TOOL_NAME);
    in_exe_dir(out, sizeof(out), "random_game.log");

    argv[n++] = tool;
    argv[n++] = "play";
    argv[n++] = "--game";
    argv[n++] = dir;
    argv[n++] = "--data";
    argv[n++] = pcCdDataDir();

    if (pcIniGet("biorand", biorand, sizeof(biorand)) && (biorand[0] != 0))
    {
        argv[n++] = "--biorand";
        argv[n++] = biorand;
    }

    for (i = 0; i < S_COUNT; i++)
    {
        char* p;

        snprintf(options[i], sizeof(options[i]), "%s", settings[i].option[chosen[i]]);

        for (p = strtok(options[i], " "); p != NULL; p = strtok(NULL, " "))
        {
            argv[n++] = p;
        }
    }

    argv[n] = NULL;
    save_settings();
    snprintf(status, sizeof(status), "Starting...");
    cancelling = 0;
    started = SDL_GetTicks();
    remove(out);

    if (!pcOsRun(argv, out))
    {
        fail("The randomizer could not be started.");
        return;
    }

    pcLog("random game: making a seed (settings in random_game=, output in random_game.log)");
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
    load_settings();
    find_last_seed();
    state = RM_PAGE;
    row = R_PRESET;
}

int pcRmState(void)
{
    poll();
    return state;
}

int pcRmRows(void)
{
    return R_BACK + 1;
}

int pcRmRow(void)
{
    return row;
}

static int row_shown(int r)
{
    return (r != R_SWITCH) || pcRandoActive() || (last_seed[0] != 0);
}

int pcRmShown(int r)
{
    return row_shown(r);
}

const char* pcRmLabel(int r)
{
    switch (r)
    {
    case R_PRESET: return "Preset";
    case R_START:  return "Start random game";
    case R_SWITCH: return pcRandoActive() ? "Return to normal game" : "Return to last random game";
    case R_BACK:   return "Back";
    }

    return settings[r - R_FIRST].label;
}

/* "" for a row that does something */
const char* pcRmValue(int r)
{
    if (r == R_PRESET)
    {
        int p = current_preset();

        return (p < 0) ? "Custom" : presets[p].name;
    }

    return (r >= R_START) ? "" : settings[r - R_FIRST].value[chosen[r - R_FIRST]];
}

/* the difficulty is about random enemies only */
int pcRmDimmed(int r)
{
    return (r == R_FIRST + S_DIFFICULTY) && (chosen[S_ENEMIES] == 0);
}

const char* pcRmHelp(void)
{
    if (row == R_PRESET)
    {
        int p = current_preset();

        return (p < 0) ? "Your own mix of the settings below." : presets[p].help;
    }

    switch (row)
    {
    case R_START:  return "Makes a new seed and starts a new game with it.";
    case R_SWITCH: return pcRandoActive() ? "Plays the original game again, with your own saves."
                                           : "Plays your last random game again, with its saves.";
    case R_BACK:   return "Back to the title menu.";
    }

    return settings[row - R_FIRST].help[chosen[row - R_FIRST]];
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

static void change(int dir)
{
    if (row == R_PRESET)
    {
        int p = current_preset();

        p = (p < 0) ? ((dir > 0) ? 0 : PRESETS - 1) : (p + dir + PRESETS) % PRESETS;
        memcpy(chosen, presets[p].v, sizeof(chosen));
    }
    else
    {
        int s = row - R_FIRST;

        chosen[s] = (chosen[s] + dir + settings[s].count) % settings[s].count;
    }
}

/* a button; returns the system sound for it (CallSystemSe), or -1 */
int pcRmInput(int button)
{
    int dir = (button == RM_LEFT) ? -1 : (button == RM_RIGHT) ? 1 : 0;

    switch (state)
    {
    case RM_PAGE:
        if ((button == RM_CANCEL) || ((button == RM_OK) && (row == R_BACK)))
        {
            save_settings();
            state = RM_CLOSED;
            return 0;
        }

        if ((button == RM_UP) || (button == RM_DOWN))
        {
            do
            {
                row = (row + ((button == RM_UP) ? R_BACK : 1)) % (R_BACK + 1);
            } while (!row_shown(row));

            return 2;
        }

        if (button == RM_OK)
        {
            if (row < R_START)
            {
                change(1);
                return 2;
            }

            asking_switch = (row == R_SWITCH);
            yes = asking_switch || !has_random_saves();
            state = RM_CONFIRM;
            return 3;
        }

        if ((dir != 0) && (row < R_START))
        {
            change(dir);
            return 2;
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
