#include "waves.h"

#include <math.h>
#include <string.h>

#define PI 3.14159265358979

#define CELL_H 4
#define CELLS  (WAVES_W / WAVES_CELL)
#define ROWS   (WAVES_H / CELL_H + 1)
/* The columns of the grid, one more than the cells, in groups of 8. */
#define GROUPS (CELLS / 8 + 1)
#define COLS   (GROUPS * 8)

/* 8 numbers of 16 bits. */
typedef uint16_t u16x8 __attribute__((vector_size(16)));
typedef int16_t s16x8 __attribute__((vector_size(16)));
/* The same, wherever they are in memory. */
typedef uint16_t u16x8_any __attribute__((vector_size(16), aligned(2), may_alias));

/* The high half of each product. */
static inline s16x8 mulhi(s16x8 a, s16x8 b)
{
    return (s16x8)__builtin_ia32_pmulhw128(a, b);
}

static inline u16x8 all(int v)
{
    uint16_t u = (uint16_t)v;
    return (u16x8){u, u, u, u, u, u, u, u};
}

static inline s16x8 at_least(s16x8 v, s16x8 least)
{
    s16x8 keep = (s16x8)(v > least);
    return (v & keep) | (least & ~keep);
}

static inline s16x8 at_most(s16x8 v, s16x8 most)
{
    s16x8 keep = (s16x8)(v < most);
    return (v & keep) | (most & ~keep);
}

/* ------------------------------------------------------------------ */
/* Shape                                                               */

/* The upper edge of a wave at x is base + amp * (a sine of turns periods
   over the screen, and a slower one); both slide with time, at speed and
   drift radians a second. Its light rises over the first 16th of depth
   pixels, and fades out as the square of what is left of them. */
struct wave
{
    float base, amp, turns, phase, depth;
    float speed, drift;
};

static const struct wave kWaves[2] = {
    {420, 90, 0.9f, 0.4f, 520, 0.21f, -0.13f},
    {640, 120, 0.7f, 2.6f, 460, -0.16f, 0.11f},
};
#define SLOW_PART 0.35f

/* Heights are in 32nds of a pixel from the middle of the screen, so that
   they and their differences fit in 16 bits. */
#define SUB    32
#define MIDDLE (WAVES_H / 2)

/* The light at each point of the grid, in 65536ths. */
static s16x8 g_light[ROWS][GROUPS];
static int g_peak; /* the most of one wave */

int waves_first_row(void)
{
    int first = WAVES_H;
    for(int i = 0; i < 2; i++)
    {
        int top = (int)(kWaves[i].base - (1.0f + SLOW_PART) * kWaves[i].amp);
        first = top < first ? top : first;
    }
    return first / CELL_H * CELL_H;
}

/* The upper edge of w in each column. */
static void find_edge(const struct wave* w, double seconds, s16x8* edge)
{
    /* Kept small: a float loses the fine moves of a large angle. */
    float slide = (float)fmod(w->speed * seconds, 2 * PI), drift = (float)fmod(w->drift * seconds, 2 * PI);
    for(int i = 0; i < COLS; i++)
    {
        float turn = (float)PI * w->turns * (i * WAVES_CELL) / WAVES_W;
        float y = w->base + w->amp * (sinf(2 * turn + w->phase + slide) + SLOW_PART * sinf(turn + drift));
        edge[i / 8][i % 8] = (int16_t)((y - MIDDLE) * SUB);
    }
}

/* The light of a wave below under its edge, whose depth is end. In 32768ths
   but for the result: d, how far down it is, and what is left. */
static inline s16x8 light_at(s16x8 below, s16x8 end, s16x8 slope, s16x8 peak)
{
    s16x8 d = mulhi(at_most(at_least(below, (s16x8)all(0)), end), slope) << 3;
    s16x8 left = (s16x8)all(32760) - d, rise = at_most(d, (s16x8)all(2047)) << 4;
    s16x8 light = mulhi(mulhi(left, left) << 1, peak) << 1;
    return mulhi(light, rise) << 1;
}

void waves_move(double seconds)
{
    s16x8 edge[2][GROUPS], end[2], slope[2], peak = (s16x8)all(g_peak);
    for(int i = 0; i < 2; i++)
    {
        find_edge(&kWaves[i], seconds, edge[i]);
        end[i] = (s16x8)all((int)(kWaves[i].depth * SUB));
        slope[i] = (s16x8)all((int)(32760.0f / 8 * 65536 / (kWaves[i].depth * SUB)));
    }
    for(int row = waves_first_row() / CELL_H; row < ROWS; row++)
    {
        s16x8 y = (s16x8)all((row * CELL_H - MIDDLE) * SUB);
        for(int i = 0; i < GROUPS; i++)
        {
            s16x8 a = light_at(y - edge[0][i], end[0], slope[0], peak);
            s16x8 b = light_at(y - edge[1][i], end[1], slope[1], peak);
            g_light[row][i] = a + b - mulhi(a, b);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Colours                                                             */

static color_t g_top, g_bottom, g_mark;

void waves_colors(color_t top, color_t bottom, color_t mark)
{
    g_top = top;
    g_bottom = bottom;
    g_mark = mark;
    g_peak = (int)((mark >> 24) * 65536 / 255);
}

/* The light changes so little from one pixel to the next that two
   neighbours have the same: 8 numbers colour the 16 pixels of a cell. */

/* What a row needs to colour its light, for one of the three channels: the
   gradient there, dithered, in 64ths of a level, and how far mark is from
   it. */
struct channel
{
    s16x8 base, reach;
};

static struct channel row_channel(int y, int shift)
{
    static const unsigned char kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    int top = (int)((g_top >> shift) & 255), bottom = (int)((g_bottom >> shift) & 255);
    int level = (top * (WAVES_H - 1 - y) + bottom * y) * 64 / (WAVES_H - 1);
    const unsigned char* d = kBayer[y & 3];
    s16x8 dither = {d[0], d[1], d[2], d[3], d[0], d[1], d[2], d[3]};
    struct channel ch;
    ch.base = (s16x8)all(level) + dither * 4;
    ch.reach = (s16x8)all((int)((g_mark >> shift) & 255) * 64 - level);
    return ch;
}

static inline u16x8 colour(const struct channel* ch, s16x8 light)
{
    return (u16x8)((ch->base + mulhi(ch->reach, light)) >> 6);
}

/* v * a / 255, rounded; v and a up to 255. */
static inline u16x8 scale(u16x8 v, u16x8 a)
{
    u16x8 t = v * a + all(128);
    return (t + (t >> 8)) >> 8;
}

/* The light of row y at each column of the grid. */
static void row_light(int y, s16x8* light)
{
    const s16x8 *a = g_light[y / CELL_H], *b = y % CELL_H ? a + GROUPS : a;
    const s16x8* near = y % CELL_H == 1 ? a : b;
    for(int i = 0; i < GROUPS; i++)
    {
        /* The middle of a and b, then the middle of it and the nearest. */
        u16x8 middle = ((u16x8)a[i] + (u16x8)b[i]) >> 1;
        light[i] = (s16x8)(y % CELL_H == 2 ? middle : (middle + (u16x8)near[i]) >> 1);
    }
}

/* The colours of the pixels, two of each. */
struct pixels
{
    u16x8 r, g, b;
};

/* 8 pixels at out, from their three colours. */
static inline void put(uint32_t* out, u16x8 r, u16x8 g, u16x8 b)
{
    u16x8 gb = b | g << 8, ar = r | all(0xff00);
    ((u16x8_any*)out)[0] = __builtin_shufflevector(gb, ar, 0, 8, 1, 9, 2, 10, 3, 11);
    ((u16x8_any*)out)[1] = __builtin_shufflevector(gb, ar, 4, 12, 5, 13, 6, 14, 7, 15);
}

/* The same, under those of over. */
static inline void put_under(uint32_t* out, const uint32_t* over, u16x8 r, u16x8 g, u16x8 b)
{
    u16x8 lo = ((const u16x8_any*)over)[0], hi = ((const u16x8_any*)over)[1];
    u16x8 gb = __builtin_shufflevector(lo, hi, 0, 2, 4, 6, 8, 10, 12, 14);
    u16x8 ar = __builtin_shufflevector(lo, hi, 1, 3, 5, 7, 9, 11, 13, 15);
    u16x8 left = all(255) - (ar >> 8);
    put(out, (ar & all(255)) + scale(r, left), (gb >> 8) + scale(g, left), (gb & all(255)) + scale(b, left));
}

#define FIRST_HALF(v)  __builtin_shufflevector(v, v, 0, 0, 1, 1, 2, 2, 3, 3)
#define SECOND_HALF(v) __builtin_shufflevector(v, v, 4, 4, 5, 5, 6, 6, 7, 7)

static inline void put_cell(uint32_t* out, const struct pixels* p)
{
    u16x8 gb = p->b | p->g << 8, ar = p->r | all(0xff00);
    u16x8 lo = __builtin_shufflevector(gb, ar, 0, 8, 1, 9, 2, 10, 3, 11);
    u16x8 hi = __builtin_shufflevector(gb, ar, 4, 12, 5, 13, 6, 14, 7, 15);
    ((u16x8_any*)out)[0] = __builtin_shufflevector(lo, lo, 0, 1, 0, 1, 2, 3, 2, 3);
    ((u16x8_any*)out)[1] = __builtin_shufflevector(lo, lo, 4, 5, 4, 5, 6, 7, 6, 7);
    ((u16x8_any*)out)[2] = __builtin_shufflevector(hi, hi, 0, 1, 0, 1, 2, 3, 2, 3);
    ((u16x8_any*)out)[3] = __builtin_shufflevector(hi, hi, 4, 5, 4, 5, 6, 7, 6, 7);
}

static void draw_row(uint32_t* out, const uint32_t* over, const uint32_t* drawn, int y)
{
    /* The middle of each pair of a cell, in 32nds of its width. */
    static const s16x8 kAlong = {2048, 3 * 2048, 5 * 2048, 7 * 2048, 9 * 2048, 11 * 2048, 13 * 2048, 15 * 2048};
    s16x8 groups[GROUPS];
    int16_t light[COLS];
    const struct channel red = row_channel(y, 16), green = row_channel(y, 8), blue = row_channel(y, 0);
    const struct pixels unlit = {(u16x8)(red.base >> 6), (u16x8)(green.base >> 6), (u16x8)(blue.base >> 6)};
    row_light(y, groups);
    memcpy(light, groups, sizeof(light));
    for(int i = 0; i < CELLS; i++, out += WAVES_CELL)
    {
        struct pixels p = unlit;
        if(light[i] | light[i + 1])
        {
            s16x8 k = (s16x8)all(light[i]) + mulhi((s16x8)all(2 * (light[i + 1] - light[i])), kAlong);
            p = (struct pixels){colour(&red, k), colour(&green, k), colour(&blue, k)};
        }
        if(!drawn || !(drawn[i / 32] >> (i % 32) & 1))
        {
            put_cell(out, &p);
            continue;
        }
        const uint32_t* screen = over + i * WAVES_CELL;
        put_under(out, screen, FIRST_HALF(p.r), FIRST_HALF(p.g), FIRST_HALF(p.b));
        put_under(out + 8, screen + 8, SECOND_HALF(p.r), SECOND_HALF(p.g), SECOND_HALF(p.b));
    }
}

void waves_draw(uint32_t* out, const struct waves_screen* s, int y0, int y1)
{
    for(int y = y0; y < y1; y++)
    {
        size_t row = (size_t)y * WAVES_W;
        draw_row(out + row, s ? s->px + row : NULL, s ? s->drawn[y] : NULL, y);
    }
}

void waves_screen_set(struct waves_screen* s, const uint32_t* px)
{
    s->px = px;
    memset(s->drawn, 0, sizeof(s->drawn));
    for(int y = 0; y < WAVES_H; y++)
        for(int i = 0; i < CELLS; i++, px += WAVES_CELL)
        {
            uint32_t any = 0;
            for(int x = 0; x < WAVES_CELL; x++)
                any |= px[x];
            if(any)
                s->drawn[y][i / 32] |= 1u << (i % 32);
        }
}
