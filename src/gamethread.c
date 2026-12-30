#include <SDL.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "gamethread.h"

static SDL_Thread *th;
static SDL_sem *sem_job, *sem_go, *sem_back;
static volatile gt_job_fn job;
static volatile int running, aborting, frames, max_frames_cfg = 3000;
static void (*tick_fn)(void);

static int thread_main(void *arg) {
    (void)arg;
    for (;;) {
        gt_job_fn j;
        SDL_SemWait(sem_job);
        SDL_SemWait(sem_go);                 /* the job starts on the first gt_step */
        j = job;
        if (j) j();
        running = 0; job = NULL;
        SDL_SemPost(sem_back);               /* job finished */
    }
    return 0;
}

void gt_init(void (*frame_tick)(void), int max_frames) {
    tick_fn = frame_tick; if (max_frames > 0) max_frames_cfg = max_frames * 6;
    sem_job = SDL_CreateSemaphore(0); sem_go = SDL_CreateSemaphore(0); sem_back = SDL_CreateSemaphore(0);
    th = SDL_CreateThreadWithStackSize(thread_main, "game", 8 * 1024 * 1024, NULL);
}
void gt_set_max(int m) { if (m > 0) max_frames_cfg = m * 6; }      /* the limits were written for about 18 pumps a second; the game now pumps once per 10 ms tick */
int gt_start(gt_job_fn fn) {
    if (running) return 1;
    aborting = 0; frames = 0; job = fn; running = 1;
    SDL_SemPost(sem_job);
    return 0;
}
int gt_running(void) { return running; }
int gt_frames(void) { return frames; }
void gt_abort(void) { if (running) aborting = 1; }
int gt_aborting(void) { return aborting; }

/* A script that never calls the pump (a tight loop waiting for something we do not provide) cannot be unwound: give it a few
   seconds, then abandon the thread (terminated on Windows) and start a fresh one. */
static void respawn(void) {
    running = 0; job = NULL; aborting = 0;
    sem_job = SDL_CreateSemaphore(0); sem_go = SDL_CreateSemaphore(0); sem_back = SDL_CreateSemaphore(0);
    th = SDL_CreateThreadWithStackSize(thread_main, "game", 8 * 1024 * 1024, NULL);
}
int gt_step(void) {
    if (!running) return 0;
    if (++frames > max_frames_cfg && !aborting) {                       /* watchdog: a script waiting for something we do not provide */
        aborting = 1;
#ifdef _WIN32
        { HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, (DWORD)SDL_GetThreadID(th));
          if (h) { CONTEXT c; SuspendThread(h); c.ContextFlags = CONTEXT_CONTROL; if (GetThreadContext(h, &c)) { unsigned long *sp = (unsigned long*)c.Esp; int i, n = 0; printf("watchdog: game thread stack, code addresses:"); for (i = 0; i < 2000 && n < 16; i++) if (sp[i] >= 0x401000 && sp[i] < 0x700000) { printf(" %lx", sp[i]); n++; } printf("\n"); } ResumeThread(h); CloseHandle(h); } }
#endif
    }
    SDL_SemPost(sem_go);
    if (SDL_SemWaitTimeout(sem_back, 4000) != 0) {
        aborting = 1;
        if (SDL_SemWaitTimeout(sem_back, 3000) != 0) {
#ifdef _WIN32
            HANDLE h = OpenThread(THREAD_TERMINATE | THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, (DWORD)SDL_GetThreadID(th));
            if (h) {
                CONTEXT c; SuspendThread(h); c.ContextFlags = CONTEXT_CONTROL; if (GetThreadContext(h, &c)) printf("game thread stuck at eip %08lx\n", (unsigned long)c.Eip);
                TerminateThread(h, 1); CloseHandle(h);
            }
#endif
            SDL_DetachThread(th); respawn(); return 0;
        }
    }
    return running;
}
void gt_pump(void) {
    if (tick_fn) tick_fn();
    SDL_SemPost(sem_back);
    SDL_SemWait(sem_go);
}
