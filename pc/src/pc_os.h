/* PC port: thin OS layer (kept free of game headers so windows.h never meets them). */
#pragma once

void* pcOsFiberFromThread(void);
void* pcOsFiberCreate(unsigned int stack_size, void (*entry)(void*), void* arg);
void  pcOsFiberSwitch(void* fiber);
void  pcOsFiberDelete(void* fiber);

double pcOsTime(void);          /* seconds, monotonic */
void   pcOsSleep(double seconds);

void pcOsOpenConsole(void);
void pcOsPreferFastGpu(void);        /* laptops with two GPUs: before the window is made */
void pcOsSetWindowIcon(void* hwnd);
int  pcOsLaunch(const char* exe_path);    /* start another program (no waiting); 0 on failure */  /* the exe's icon (pc/res/recvx.ico) on a window */          /* a console window for stdout (RECVX_CONSOLE=1) */
/* a helper program without a window, one at a time: argv ends with NULL, its output goes to a file;
 * it is stopped when the game ends. pcOsRunResult: -1 while it runs, then its exit code */
int  pcOsRun(const char* const* argv, const char* out_path);   /* 0 on failure */
int  pcOsRunResult(void);
void pcOsRunStop(void);
void pcOsRestart(const char* name, const char* value);   /* quits and starts recvx again, with this environment variable */
void pcOsInstallDiagnostics(void);   /* crash handler + hang watchdog (stack traces to the log) */
void pcOsHeartbeat(void);            /* call once per presented frame */

void* pcOsAllocScratchpad(void);    /* 16 KB at 0x70000000 (the same block every call), or NULL */
