/* The thread that shows a screen over a moving background (gui_live.c),
   with the display and the system replaced: every frame holds one screen
   and not parts of two, nothing is sent once it is hidden or while the app
   is in the background, and the thread keeps to its share of the time.
     gcc -g -O2 -Wall -Wextra -fsanitize=thread \
         -I app/tests/fake_include -I app/app -o /tmp/tgl app/tests/test_gui_live.c -lm -lpthread && setarch -R /tmp/tgl */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "../app/waves.c"
#undef PI
#include "../app/gui_live.c"

#define CHECK(c) \
    do \
    { \
        if(!(c)) \
        { \
            printf("FAILED line %d: %s\n", __LINE__, #c); \
            exit(1); \
        } \
    } while(0)

#define PIXELS ((size_t)SCREEN_W * SCREEN_H)

/* ---- the system, replaced ---- */
static uint32_t g_display[2][SCREEN_W * SCREEN_H];
static int g_back, g_background, g_frames, g_mixed, g_refused;
static uint32_t g_last; /* the first pixel of the last frame */
const struct theme* gui_theme = &(const struct theme){.bg_top = 0xff0a4ca8, .bg_bottom = 0xff051d52, .mark = 0x2c8cc4ff};
int gui_text_px = 30;
int gui_in_background(void) { return __atomic_load_n(&g_background, __ATOMIC_SEQ_CST); }
void trace_log(const char* fmt, ...) { (void)fmt; }
int scePthreadSetprio(OrbisPthread t, int prio) { (void)t; (void)prio; return 0; }
OrbisPthread scePthreadSelf(void) { return 0; }
int sceKernelUsleep(unsigned int us) { return usleep(us); }
uint64_t sceKernelGetProcessTime(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000;
}
uint32_t* video_buffer(void) { return g_display[g_back]; }
/* A screen here is opaque and of one colour: the frame must be too. */
int video_flip(void)
{
    int refused = __atomic_load_n(&g_refused, __ATOMIC_SEQ_CST);
    if(refused > 0)
    {
        __atomic_store_n(&g_refused, refused - 1, __ATOMIC_SEQ_CST);
        return 0;
    }
    const uint32_t* px = g_display[g_back];
    for(size_t i = 1; i < PIXELS; i += 97)
        if(px[i] != px[0])
            __atomic_fetch_add(&g_mixed, 1, __ATOMIC_SEQ_CST);
    __atomic_store_n(&g_last, px[0], __ATOMIC_SEQ_CST);
    __atomic_fetch_add(&g_frames, 1, __ATOMIC_SEQ_CST);
    g_back ^= 1;
    usleep(2000);
    return 1;
}

static int frames(void) { return __atomic_load_n(&g_frames, __ATOMIC_SEQ_CST); }

/* 1 once the thread has shown n more frames, 0 after 10 seconds: it is slow
   under a sanitizer. */
static int moves(int n)
{
    int before = frames();
    for(int ms = 0; ms < 10000; ms += 20, usleep(20000))
        if(frames() >= before + n)
            return 1;
    return 0;
}

static void show(struct canvas* c, uint32_t col)
{
    for(size_t i = 0; i < PIXELS; i++)
        c->px[i] = col;
    live_show(c);
    CHECK(__atomic_load_n(&g_last, __ATOMIC_SEQ_CST) == col); /* at once */
}

int main(void)
{
    struct canvas c = {malloc(PIXELS * 4), SCREEN_W, SCREEN_H, SCREEN_W, 0};
    CHECK(c.px && !frames());
    live_hide(); /* before anything was shown */
    CHECK(live_available() && live_available());
    for(int i = 0; i < 40; i++)
    {
        show(&c, 0xff000000u | (uint32_t)(i * 0x010305));
        usleep(i % 4 * 9000);
    }
    /* Frames the display refuses: both its buffers still get the new
       screen, from the top. */
    show(&c, 0xffabcdefu);
    __atomic_store_n(&g_refused, 4, __ATOMIC_SEQ_CST);
    CHECK(moves(4));
    CHECK(!__atomic_load_n(&g_mixed, __ATOMIC_SEQ_CST));

    int before = frames();
    usleep(500000);
    CHECK(frames() - before <= 27); /* it does not run as fast as it can */

    live_hide();
    before = frames();
    usleep(200000);
    CHECK(frames() == before);
    show(&c, 0xff123456u);
    CHECK(moves(3)); /* it wakes up */

    __atomic_store_n(&g_background, 1, __ATOMIC_SEQ_CST);
    usleep(300000); /* the frame it was making */
    before = frames();
    usleep(700000);
    CHECK(frames() == before);
    __atomic_store_n(&g_background, 0, __ATOMIC_SEQ_CST);
    CHECK(moves(3) && !__atomic_load_n(&g_mixed, __ATOMIC_SEQ_CST));
    live_hide();
    puts("test_gui_live: OK");
    return 0;
}
