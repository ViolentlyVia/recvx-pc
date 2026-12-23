/* PC port: RANDOMIZER on the title screen (pc_rando_menu.c, drawn by adv.c) */
#pragma once

enum { RM_CLOSED, RM_PAGE, RM_CONFIRM, RM_WORKING, RM_FAILED, RM_DONE };       /* pcRmState */
enum { RM_UP, RM_DOWN, RM_LEFT, RM_RIGHT, RM_OK, RM_CANCEL };                   /* pcRmInput */

int pcRandoMenuAvailable(void);
int pcAutoNewGame(int peek);

void pcRmOpen(void);
int pcRmState(void);
const char* pcRmTitle(void);
int pcRmRows(void);
int pcRmRow(void);
int pcRmShown(int r);
int pcRmGap(int r);
const char* pcRmLabel(int r);
const char* pcRmValue(int r);
int pcRmArrows(int r);
int pcRmDimmed(int r);
float pcRmSlider(int r);
unsigned int pcRmColor(int r);
int pcRmBar(int i, float* share, unsigned int* color);
const char* pcRmHelp(void);
const char* pcRmHint(void);
const char* pcRmQuestion(int line);
int pcRmYes(void);
const char* pcRmStatus(void);
int pcRmCanCancel(void);
float pcRmProgress(void);
int pcRmSeconds(void);
int pcRmInput(int button);
