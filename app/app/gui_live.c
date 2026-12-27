#include "gui_live.h"

#include <pthread.h>
#include <stdlib.h>

#include <orbis/UserService.h> /* ORBIS_KERNEL_PRIO_FIFO_LOWEST */
#include <orbis/libkernel.h>

#include "gui_parts.h"
#include "video.h"
#include "waves.h"

void trace_log(const char* fmt, ...);

/* After a frame is on screen, the thread sleeps for more than a refresh of
   the display, so that the next one comes two refreshes later at the
   soonest: 30 frames a second. And for CPU_SHARE times what the frame cost:
   the thread never takes more than an eighth of a core, a slow frame makes
   the next ones rarer. */
#define PAUSE_US       18000
#define CPU_SHARE      7
/* While the app is behind another one, it looks at that often. */
#define BACKGROUND_US  500000
#define TRACED_FRAMES  300

/* Held while a frame is made and sent. The rest is under it. */
static pthread_mutex_t g_lock;
static pthread_cond_t g_wake;
static struct waves_screen g_screen; /* what is shown over the background */
static uint32_t* g_pixels;            /* its pixels */
static int g_on;
static int g_whole; /* frames left to draw from the top: the display has two buffers */

/* Only the rows the waves reach change from one frame to the next. Returns
   what it cost, in microseconds, without the wait for the display. */
static unsigned int show_frame(void)
{
    uint64_t start = sceKernelGetProcessTime();
    waves_move(start / 1e6);
    waves_draw(video_buffer(), &g_screen, g_whole ? 0 : waves_first_row(), SCREEN_H);
    unsigned int cost = (unsigned int)(sceKernelGetProcessTime() - start);
    if(video_flip())
        g_whole -= g_whole > 0;
    return cost;
}

/* Tells once in daemon.log what a frame costs on this console. */
static void trace_cost(unsigned int cost)
{
    static unsigned int frames, total;
    if(frames >= TRACED_FRAMES)
        return;
    total += cost;
    if(++frames == TRACED_FRAMES)
        trace_log("gui: a frame of the moving background takes %u us", total / frames);
}

static void* live_main(void* unused)
{
    scePthreadSetprio(scePthreadSelf(), ORBIS_KERNEL_PRIO_FIFO_LOWEST);
    for(;;)
    {
        unsigned int pause = BACKGROUND_US;
        if(!gui_in_background())
        {
            pthread_mutex_lock(&g_lock);
            while(!g_on)
                pthread_cond_wait(&g_wake, &g_lock);
            unsigned int cost = show_frame();
            pthread_mutex_unlock(&g_lock);
            trace_cost(cost);
            pause = cost * CPU_SHARE > PAUSE_US ? cost * CPU_SHARE : PAUSE_US;
        }
        sceKernelUsleep(pause);
    }
    return unused;
}

int live_available(void)
{
    static int state; /* 0: not tried yet, 1: yes, -1: no */
    if(state)
        return state > 0;
    pthread_t thread;
    g_pixels = malloc((size_t)SCREEN_W * SCREEN_H * sizeof(*g_pixels));
    state = g_pixels && !pthread_mutex_init(&g_lock, NULL) && !pthread_cond_init(&g_wake, NULL)
            && !pthread_create(&thread, NULL, live_main, NULL) ? 1 : -1;
    if(state < 0)
    {
        free(g_pixels);
        g_pixels = NULL;
        trace_log("gui: the background cannot move");
    }
    return state > 0;
}

void live_show(struct canvas* c)
{
    pthread_mutex_lock(&g_lock);
    uint32_t* px = g_pixels;
    g_pixels = c->px;
    c->px = px;
    waves_screen_set(&g_screen, g_pixels);
    g_on = 1;
    g_whole = 2;
    waves_colors(gui_theme->bg_top, gui_theme->bg_bottom, gui_theme->mark);
    show_frame();
    pthread_cond_signal(&g_wake);
    pthread_mutex_unlock(&g_lock);
}

void live_hide(void)
{
    if(!g_pixels) /* nothing has moved yet */
        return;
    pthread_mutex_lock(&g_lock);
    g_on = 0;
    pthread_mutex_unlock(&g_lock);
}
