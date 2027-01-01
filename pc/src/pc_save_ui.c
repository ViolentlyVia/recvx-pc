/* PC port: the save and load screens in the look of pc_ui.c: all 15 slots at once, and the
 * messages in plain words (there are no memory cards here, see pc_mc.c). What the player does is
 * still the game's own code (ps2_SaveScreen.c, ps2_LoadScreen.c); this only draws it. */
#include "../../include/ps2/veronica/prog/types.h"
#include "../../include/ps2/veronica/prog/main.h"
#include "../include/pc_ui.h"

#define SLOTS   15
#define TOP     82.0f
#define STEP    21.0f
#define SIZE    0.56f

enum { M_NONE, M_WAIT, M_TELL, M_ASK };   /* in progress (shown in the help line); until OK; yes or no */

typedef struct {
    int kind;
    const char* text;
} Message;

static const Message load_messages[] = {
    { M_NONE, "" },
    { M_TELL, "The saves folder cannot be used." }, { M_TELL, "The saves folder cannot be used." },
    { M_TELL, "The saves folder cannot be used." }, { M_TELL, "There are no saved games yet." },
    { M_NONE, "" }, { M_TELL, "This slot is empty." }, { M_ASK, "Load this game?" }, { M_WAIT, "Loading..." },
    { M_TELL, "This save is damaged." }, { M_TELL, "The game could not be loaded." }, { M_WAIT, "Looking for saved games..." },
};

static const Message save_messages[] = {
    { M_NONE, "" },
    { M_TELL, "The saves folder cannot be used." }, { M_TELL, "The saves folder cannot be used." },
    { M_WAIT, "Looking for saved games..." }, { M_TELL, "There is not enough disk space to save." },
    { M_ASK, "Create save data?" }, { M_WAIT, "Creating save data..." }, { M_TELL, "Save data could not be created." },
    { M_ASK, "Leave without saving?" }, { M_TELL, "This save is damaged." }, { M_ASK, "Overwrite this save?" },
    { M_ASK, "Save in this slot?" }, { M_WAIT, "Saving..." }, { M_WAIT, "Your game is saved." },
    { M_TELL, "The game could not be saved." }, { M_ASK, "Prepare the saves folder?" }, { M_WAIT, "Preparing the saves folder..." },
    { M_ASK, "Continue without saving?" }, { M_TELL, "The saves folder is ready." },
    { M_TELL, "The saves folder could not be prepared." }, { M_WAIT, "Save data created." },
};

static char slot_text[64];   /* the chosen slot, for the question */

/* one of the game's system messages as plain text (its codes: see pc_text.c) */
static void message(int idx, char* out, int size)
{
    const unsigned short* p = (const unsigned short*)((const char*)sys->mes_sp + sys->mes_sp[idx + 1]);
    int n = 0;

    for (; (*p != 0xFFFF) && (n < size - 1); p++)
    {
        if (*p < 0x5F)
        {
            out[n++] = (char)(*p + 0x20);
        }
        else if (*p == 0xFF01)
        {
            out[n++] = ' ';
        }
        else if ((*p == 0xFF02) || (*p == 0xFF03))
        {
            p++;
        }
    }

    while ((n > 0) && (out[n - 1] == ' '))
    {
        n--;
    }

    out[n] = 0;
}

static int empty(const SELECTFILEINFO* f)
{
    return (f->save_ct == 0) && (f->gm_mode == 0) && (f->ply_id == 0) && (f->saveroom == 0);
}

/* the first n letters of s; returns how many are left of n */
static int typed(float x, float y, const char* s, int n, unsigned int color)
{
    char part[64];
    int len = (int)strlen(s), k = (n < len) ? n : len;

    memcpy(part, s, k);
    part[k] = 0;
    pcUiText(x, y, SIZE, part, color, UI_ALIGN_LEFT);
    return n - k;
}

/* the slots, the chosen one marked. done: how much of it is typed in so far, of 1. band: a question
 * is asked over the middle (its rows are left out, as text is always in front) */
static void list(const SELECTFILEWINDOW* w, int saving, float done, int band)
{
    int chosen = w->slDispTopNumber + w->sCursol, i;

    pcUiTitle(saving ? "SAVE GAME" : "LOAD GAME");

    pcUiText(UI_LEFT + 14.0f, TOP - 18.0f, 0.42f, "SLOT", UI_DIM, UI_ALIGN_LEFT);
    pcUiText(UI_LEFT + 74.0f, TOP - 18.0f, 0.42f, "PLAYER", UI_DIM, UI_ALIGN_LEFT);
    pcUiText(UI_LEFT + 204.0f, TOP - 18.0f, 0.42f, "SAVES", UI_DIM, UI_ALIGN_LEFT);
    pcUiText(UI_LEFT + 284.0f, TOP - 18.0f, 0.42f, "PLACE", UI_DIM, UI_ALIGN_LEFT);

    for (i = 0; i < SLOTS; i++)
    {
        const SELECTFILEINFO* f = &w->pRecordTop[i];
        float y = TOP + (STEP * i);
        unsigned int c = (i == chosen) ? UI_WHITE : UI_TEXT;
        char number[8], saves[8], name[32], place[40];
        int n = 1000;

        if (empty(f))
        {
            strcpy(name, "Empty");
            saves[0] = place[0] = 0;
            c = (i == chosen) ? UI_TEXT : UI_OFF;
        }
        else
        {
            message(208 + f->ply_id, name, sizeof(name));
            message(215 + f->saveroom, place, sizeof(place));
            sprintf(saves, "%d", f->save_ct % 100);

            /* as the original: green and red for the other difficulties */
            c = (f->gm_mode == 1) ? ((i == chosen) ? 0xFF70E070 : 0xD860B060) :
                (f->gm_mode == 2) ? ((i == chosen) ? 0xFFF07060 : 0xD8C05848) : c;
        }

        if (i == chosen)
        {
            if (empty(f))
            {
                sprintf(slot_text, "Slot %d", i + 1);
            }
            else
            {
                sprintf(slot_text, "Slot %d:  %.12s, %.24s", i + 1, name, place);
            }

            if (done < 1.0f)
            {
                n = (int)((strlen(name) + strlen(saves) + strlen(place)) * done);
            }
        }

        if (band && (y > 158.0f) && (y < 306.0f))
        {
            continue;
        }

        if (i == chosen)
        {
            pcUiRowMark(UI_LEFT, UI_RIGHT, y - 3.5f, STEP - 1.0f, 1.0f);
        }

        sprintf(number, "%d", i + 1);
        pcUiText(UI_LEFT + 38.0f, y, SIZE, number, c, UI_ALIGN_RIGHT);

        n = typed(UI_LEFT + 74.0f, y, name, n, c);
        n = typed(UI_LEFT + 204.0f, y, saves, n, c);
        typed(UI_LEFT + 284.0f, y, place, n, c);
    }
}

/* the whole screen over the game's typewriter. id: the game's message number (cMesFlag), 100 none;
 * show_list: the slots are in sight; choice: 1 is NO */
void pcSaveScreenDraw(const SELECTFILEWINDOW* w, int saving, int id, int show_list, int choice)
{
    int count = saving ? (int)(sizeof(save_messages) / sizeof(save_messages[0]))
                       : (int)(sizeof(load_messages) / sizeof(load_messages[0]));
    const Message* m = ((id >= 0) && (id < count)) ? &(saving ? save_messages : load_messages)[id] : &load_messages[0];
    int typing = (w->ulFileState == 1) && (w->slDispWriteMesMax > 0);
    int band = (m->kind == M_TELL) || (m->kind == M_ASK);

    /* leaving the screen: nothing more to show */
    if (!show_list && (m->kind == M_NONE))
    {
        return;
    }

    pcUiDarken(0x98050404);

    if (show_list || (m->kind == M_ASK))
    {
        list(w, saving, typing ? (float)w->slDispWriteMes / w->slDispWriteMesMax : 1.0f, band);
    }

    else
    {
        pcUiTitle(saving ? "SAVE GAME" : "LOAD GAME");
    }

    if (band)
    {
        pcUiDialog(m->text, ((m->kind == M_ASK) && show_list) ? slot_text : "", m->kind == M_ASK, choice);
        pcUiFoot("", (m->kind == M_ASK) ? "OK: select   Cancel: back" : (m->kind == M_TELL) ? "OK: back" : "");
    }
    else if ((m->kind == M_WAIT) || typing)
    {
        pcUiFoot(typing ? "Saving..." : m->text, "");
    }
    else
    {
        pcUiFoot(saving ? "Choose a slot for your game." : "Choose a game to go on with.",
                 saving ? "OK: save here   Cancel: back" : "OK: load   Cancel: back");
    }
}
