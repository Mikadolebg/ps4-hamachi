/* The moving waves (waves.c) against the plain formula, pixel by pixel in
   floating point: the waves alone, then under a screen drawn with
   canvas.c. Then what a frame costs.
     gcc -g -O2 -Wall -Wextra -fsanitize=address,undefined \
         -I app/app -o /tmp/tw app/tests/test_waves.c -lm && setarch -R /tmp/tw
     gcc -O2 -DTIMED -I app/app -o /tmp/tw app/tests/test_waves.c -lm && /tmp/tw */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "../app/waves.c"
#undef PI
#include "../app/canvas.c"

#define CHECK(c) \
    do \
    { \
        if(!(c)) \
        { \
            printf("FAILED line %d: %s\n", __LINE__, #c); \
            exit(1); \
        } \
    } while(0)

#define PIXELS ((size_t)WAVES_W * WAVES_H)
#define TOP    RGB(0x0a, 0x4c, 0xa8)
#define BOTTOM RGB(0x05, 0x1d, 0x52)
#define MARK   RGBA(0x8c, 0xc4, 0xff, 0x2c)

static double light_of(const struct wave* w, double x, double y, double t)
{
    double turn = 3.14159265358979 * w->turns * x / WAVES_W;
    double top = w->base + w->amp * (sin(2 * turn + w->phase + w->speed * t) + SLOW_PART * sin(turn + w->drift * t));
    double d = (y - top) / w->depth;
    if(d <= 0 || d >= 1)
        return 0;
    return (MARK >> 24) / 255.0 * (d < 0.0625 ? d / 0.0625 : 1) * (1 - d) * (1 - d);
}

/* The largest distance between out and the formula, in levels. */
static double worst(const uint32_t* out, const struct canvas* screen, double t)
{
    double most = 0;
    for(int y = 0; y < WAVES_H; y += 3)
        for(int x = 0; x < WAVES_W; x++)
        {
            uint32_t p = out[(size_t)y * WAVES_W + x], s = screen ? screen->px[(size_t)y * WAVES_W + x] : 0;
            CHECK(p >> 24 == 255);
            double a = light_of(&kWaves[0], x + 0.5, y, t), b = light_of(&kWaves[1], x + 0.5, y, t);
            double k = a + b - a * b;
            for(int c = 0; c <= 16; c += 8)
            {
                double under = (TOP >> c & 255) + ((double)(BOTTOM >> c & 255) - (TOP >> c & 255)) * y / (WAVES_H - 1);
                under += ((MARK >> c & 255) - under) * k;
                double want = (s >> c & 255) + under * (255 - (s >> 24)) / 255;
                double off = fabs((double)(p >> c & 255) - want);
                most = off > most ? off : most;
            }
        }
    return most;
}

static void draw_something(struct canvas* c)
{
    struct box b = {200.5f, 300, 900, 400, 30, CORNER_ROUND};
    memset(c->px, 0, PIXELS * sizeof(*c->px));
    canvas_box_glow(c, &b, 40, RGBA(0, 0, 0, 0x90));
    canvas_box(c, &b, RGBA(0xff, 0xff, 0xff, 0x30));
    canvas_box_frame(c, &b, 3, RGB(0xff, 0x80, 0));
    canvas_circle(c, 1500.3f, 700, 90, RGB(0xff, 0xff, 0xff));
    canvas_rect(c, 0, 500, WAVES_W, 80, RGBA(2, 12, 40, 0xa8));
}

int main(void)
{
    uint32_t *out = malloc(PIXELS * 4), *still = malloc(PIXELS * 4);
    struct canvas screen = {malloc(PIXELS * 4), WAVES_W, WAVES_H, WAVES_W, 0};
    CHECK(out && still && screen.px);
    static struct waves_screen over;
    waves_colors(TOP, BOTTOM, MARK);
    waves_move(0);
    waves_draw(still, NULL, 0, WAVES_H);
#ifdef TIMED
    struct timespec a, b;
    draw_something(&screen);
    waves_screen_set(&over, screen.px);
    for(int with = 0; with < 2; with++)
    {
        clock_gettime(CLOCK_MONOTONIC, &a);
        for(int i = 0; i < 200; i++)
        {
            waves_move(i / 30.0);
            waves_draw(out, with ? &over : NULL, waves_first_row(), WAVES_H);
        }
        clock_gettime(CLOCK_MONOTONIC, &b);
        printf("%s: %.2f ms a frame\n", with ? "under a screen" : "alone", ((b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6) / 200);
    }
    return 0;
#endif
    /* 1 level of rounding and 1 of dithering; a little more where the edge
       of a wave crosses the grid. After a week too. */
    static const double kTimes[] = {0, 1.7, 33.3, 604800.4};
    for(size_t i = 0; i < sizeof(kTimes) / sizeof(kTimes[0]); i++)
    {
        waves_move(kTimes[i]);
        waves_draw(out, NULL, 0, WAVES_H);
        CHECK(worst(out, NULL, kTimes[i]) < 2.5);
        /* What is above the waves never changes. */
        CHECK(waves_first_row() > 0 && !memcmp(out, still, (size_t)waves_first_row() * WAVES_W * 4));
        draw_something(&screen);
        waves_screen_set(&over, screen.px);
        waves_draw(out, &over, 0, WAVES_H);
        CHECK(worst(out, &screen, kTimes[i]) < 3.0);
    }
    /* An opaque image stays opaque, a cleared one takes the colour as it is. */
    uint32_t one = 0xff102030u, none = 0;
    blend(&one, RGBA(0xff, 0, 0, 0x80), 200);
    blend(&none, RGB(1, 2, 3), 255);
    CHECK(one >> 24 == 255 && none == 0xff010203u);
    free(out);
    free(still);
    free(screen.px);
    puts("test_waves: OK");
    return 0;
}
