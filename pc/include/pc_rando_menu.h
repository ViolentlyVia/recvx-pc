/* PC port: RANDOM GAME on the title screen (pc_rando_menu.c, drawn by adv.c) */
#pragma once

enum { RM_CLOSED, RM_PAGE, RM_CONFIRM, RM_WORKING, RM_FAILED, RM_DONE };       /* pcRmState */
enum { RM_UP, RM_DOWN, RM_LEFT, RM_RIGHT, RM_OK, RM_CANCEL };                   /* pcRmInput */

int pcRandoMenuAvailable(void);
int pcAutoNewGame(int peek);

void pcRmOpen(void);
int pcRmState(void);
int pcRmRows(void);
int pcRmRow(void);
int pcRmShown(int r);
const char* pcRmLabel(int r);
const char* pcRmValue(int r);
int pcRmDimmed(int r);
const char* pcRmHelp(void);
const char* pcRmQuestion(int line);
int pcRmYes(void);
const char* pcRmStatus(void);
int pcRmCanCancel(void);
float pcRmProgress(void);
int pcRmSeconds(void);
int pcRmInput(int button);
