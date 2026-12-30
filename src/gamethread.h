/* Game-logic thread, advanced in lock step with the display (portable: SDL threads and semaphores).
   The original game is cooperative: scripts and transitions are loops that call a "pump" (FUN_004073f0) once per
   frame. We run such a script on its own thread; every pump call parks the thread and hands control back to the
   front end, which draws one frame and then lets the script run to its next pump. */
#ifndef GAMETHREAD_H
#define GAMETHREAD_H

typedef void (*gt_job_fn)(void);

void gt_set_max(int max_frames);                          /* watchdog for the next job(s): frames before it is aborted */
void gt_init(void (*frame_tick)(void), int max_frames);   /* frame_tick runs on the game thread before each hand-over */
int  gt_start(gt_job_fn job);       /* queue a job; 0 = started, 1 = a job is still running */
int  gt_running(void);              /* 1 while a job has not finished */
int  gt_step(void);                 /* main thread: run the job to its next pump; returns 1 while still running */
void gt_pump(void);                 /* game thread: called by the pump; parks until the next gt_step */
void gt_abort(void);                /* main thread: ask the running job to stop at its next pump */
int  gt_aborting(void);             /* game thread: true when the job should unwind */
int  gt_frames(void);               /* frames run by the current job */

#endif
