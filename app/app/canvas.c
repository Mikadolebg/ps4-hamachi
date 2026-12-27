#include "canvas.h"

#include <math.h>
#include <stddef.h>

/* Over-operator with coverage cov (0 to 255) applied to the colour's
   alpha. An opaque destination stays opaque; the colours of the others are
   already multiplied by their alpha, as this leaves them. */
static inline void blend(uint32_t* d, color_t c, unsigned cov)
{
    unsigned a = ((c >> 24) * cov + 127) / 255;
    if(a == 0)
        return;
    if(a == 255)
    {
        *d = c | 0xff000000u;
        return;
    }
    unsigned ia = 255 - a;
    uint32_t t = *d;
    unsigned r = (((c >> 16) & 255) * a + ((t >> 16) & 255) * ia + 127) / 255;
    unsigned g = (((c >> 8) & 255) * a + ((t >> 8) & 255) * ia + 127) / 255;
    unsigned b = ((c & 255) * a + (t & 255) * ia + 127) / 255;
    a += ((t >> 24) * ia + 127) / 255;
    *d = a << 24 | r << 16 | g << 8 | b;
}

/* Where the shapes are sampled for pixel p of a row or a column: its
   centre, or the centre of its square in pixel art. */
static inline float sample(const struct canvas* c, int p)
{
    if(c->grain > 1)
        return (p / c->grain) * c->grain + c->grain / 2.0f;
    return p + 0.5f;
}

/* A length or a position on the grid of squares; as it is when smooth. */
static inline float snap(const struct canvas* c, float v)
{
    return c->grain > 1 ? floorf(v / c->grain + 0.5f) * c->grain : v;
}

/* d: signed distance from the sample to the edge, negative inside. A
   one-pixel ramp across the edge; none in pixel art. */
static inline unsigned coverage(const struct canvas* c, float d)
{
    if(c->grain > 1)
        return d < 0.0f ? 255 : 0;
    float cov = 0.5f - d;
    if(cov <= 0.0f)
        return 0;
    if(cov >= 1.0f)
        return 255;
    return (unsigned)(cov * 255.0f + 0.5f);
}

static inline int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

struct bounds
{
    int x0, y0, x1, y1;
};

/* The pixels a shape may touch: a margin of one pixel, or of one square. */
static struct bounds clip(const struct canvas* c, float x, float y, float w, float h)
{
    int m = c->grain > 1 ? c->grain : 1;
    struct bounds b;
    b.x0 = clampi((int)floorf(x) - m, 0, c->w);
    b.y0 = clampi((int)floorf(y) - m, 0, c->h);
    b.x1 = clampi((int)ceilf(x + w) + m, 0, c->w);
    b.y1 = clampi((int)ceilf(y + h) + m, 0, c->h);
    return b;
}

static inline uint32_t* row_of(const struct canvas* c, int y)
{
    return c->px + (size_t)y * c->stride;
}

/* a to b, t out of 256. */
static inline color_t mix(color_t a, color_t b, unsigned t)
{
    unsigned u = 256 - t;
    unsigned r = (((a >> 16) & 255) * u + ((b >> 16) & 255) * t) >> 8;
    unsigned g = (((a >> 8) & 255) * u + ((b >> 8) & 255) * t) >> 8;
    unsigned l = ((a & 255) * u + (b & 255) * t) >> 8;
    return 0xff000000u | r << 16 | g << 8 | l;
}

/* ------------------------------------------------------------------ */
/* Rectangles                                                          */

/* Ordered dithering, in 16ths of a level. */
static const unsigned char kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

void canvas_gradient(struct canvas* c, color_t top, color_t bottom)
{
    int last = c->h > 1 ? c->h - 1 : 1;
    for(int y = 0; y < c->h; y++)
    {
        uint32_t cell[4] = {0};
        for(int x = 0; x < 4; x++)
        {
            cell[x] = 0xff000000u;
            for(int shift = 0; shift <= 16; shift += 8)
            {
                int a = (int)((top >> shift) & 255), b = (int)((bottom >> shift) & 255);
                cell[x] |= (uint32_t)(((a * (last - y) + b * y) * 16 / last + kBayer[y & 3][x]) >> 4) << shift;
            }
        }
        uint32_t* row = row_of(c, y);
        for(int x = 0; x < c->w; x++)
            row[x] = cell[x & 3];
    }
}

/* Between which two of the n pixels of a small row or column the large
   pixel p falls, and how far from the first, in parts of a pixel. */
#define PARTS (2 * CANVAS_ENLARGE)
static int between(int p, int n, int* second)
{
    int at = 2 * p + 1 - CANVAS_ENLARGE; /* centre to centre */
    int last = (n - 1) * PARTS;
    at = clampi(at, 0, last);
    *second = at < last ? at / PARTS + 1 : n - 1;
    return at;
}

void canvas_enlarge(struct canvas* c, const struct canvas* src)
{
    for(int y = 0; y < c->h; y++)
    {
        int y1, at_y = between(y, src->h, &y1), fy = at_y % PARTS;
        const uint32_t *a = row_of(src, at_y / PARTS), *b = row_of(src, y1);
        uint32_t* row = row_of(c, y);
        for(int x = 0; x < c->w; x++)
        {
            int x1, at_x = between(x, src->w, &x1), fx = at_x % PARTS, x0 = at_x / PARTS;
            unsigned w11 = (unsigned)(fx * fy), w01 = (unsigned)(fx * (PARTS - fy)), w10 = (unsigned)((PARTS - fx) * fy);
            unsigned w00 = PARTS * PARTS - w11 - w01 - w10, dither = kBayer[y & 3][x & 3] * (PARTS * PARTS / 16u);
            uint32_t out = 0xff000000u;
            for(int shift = 0; shift <= 16; shift += 8)
            {
                unsigned v = ((a[x0] >> shift) & 255) * w00 + ((a[x1] >> shift) & 255) * w01
                             + ((b[x0] >> shift) & 255) * w10 + ((b[x1] >> shift) & 255) * w11;
                out |= (v + dither) / (PARTS * PARTS) << shift;
            }
            row[x] = out;
        }
    }
}

void canvas_rect(struct canvas* c, int x, int y, int w, int h, color_t col)
{
    int x0 = clampi(x, 0, c->w), x1 = clampi(x + w, 0, c->w);
    int y0 = clampi(y, 0, c->h), y1 = clampi(y + h, 0, c->h);
    for(int py = y0; py < y1; py++)
    {
        uint32_t* row = row_of(c, py);
        for(int px = x0; px < x1; px++)
            blend(&row[px], col, 255);
    }
}

/* Signed distance from (px, py) to the box, whose half sizes are hw and hh
   around (cx, cy). */
struct shape
{
    float cx, cy, hw, hh, r;
    enum corner corner;
};

static inline float distance(const struct shape* s, float px, float py)
{
    float qx = fabsf(px - s->cx) - s->hw, qy = fabsf(py - s->cy) - s->hh;
    float side = qx > qy ? qx : qy;
    if(s->corner == CORNER_CUT)
    {
        float cut = (qx + qy + s->r) * 0.70710678f;
        return cut > side ? cut : side;
    }
    qx += s->r;
    qy += s->r;
    if(qx <= 0.0f || qy <= 0.0f)
        return side;
    return sqrtf(qx * qx + qy * qy) - s->r;
}

static struct box snap_box(const struct canvas* c, const struct box* b)
{
    float x = snap(c, b->x), y = snap(c, b->y);
    return (struct box){x, y, snap(c, b->x + b->w) - x, snap(c, b->y + b->h) - y, b->r, b->corner};
}

static struct shape shape_of(const struct box* b, float inset)
{
    float r = b->r;
    if(r > b->w / 2)
        r = b->w / 2;
    if(r > b->h / 2)
        r = b->h / 2;
    /* An inner cut corner keeps the same thickness as the sides. */
    r -= b->corner == CORNER_CUT ? inset * 0.58578644f : inset;
    struct shape s = {b->x + b->w / 2, b->y + b->h / 2, b->w / 2 - inset, b->h / 2 - inset, r > 0.0f ? r : 0.0f, b->corner};
    return s;
}

/* The columns of row fy that are at least d pixels inside the shape,
   corners left out: *x0 to *x1, empty when there are none. */
static void inside_span(const struct shape* s, float fy, float d, int* x0, int* x1)
{
    float deep = s->hh - fabsf(fy - s->cy);
    float margin = deep > s->r + d ? d : s->r + d;
    *x0 = *x1 = 0;
    if(deep <= d || s->hw <= margin)
        return;
    *x0 = (int)ceilf(s->cx - s->hw + margin);
    *x1 = (int)floorf(s->cx + s->hw - margin);
}

void canvas_box(struct canvas* c, const struct box* asked, color_t col)
{
    struct box snapped = snap_box(c, asked), *box = &snapped;
    if(box->w <= 0.0f || box->h <= 0.0f || !(col >> 24))
        return;
    struct shape s = shape_of(box, 0.0f);
    struct bounds b = clip(c, box->x, box->y, box->w, box->h);
    float margin = c->grain > 1 ? c->grain : 1.0f;
    for(int py = b.y0; py < b.y1; py++)
    {
        uint32_t* row = row_of(c, py);
        float fy = sample(c, py);
        int full0, full1;
        inside_span(&s, fy, margin, &full0, &full1);
        for(int px = b.x0; px < b.x1; px++)
            blend(&row[px], col, px >= full0 && px < full1 ? 255 : coverage(c, distance(&s, sample(c, px), fy)));
    }
}

/* 1 where the frame has a dash: along the side the sample is the nearest
   to, counted from its middle. */
static int in_dash(const struct shape* s, float fx, float fy, float dash)
{
    float x = fabsf(fx - s->cx), y = fabsf(fy - s->cy);
    float along = s->hw - x < s->hh - y ? y : x;
    return ((int)((along + dash / 2) / dash) & 1) == 0;
}

void canvas_box_frame(struct canvas* c, const struct box* asked, float t, color_t col)
{
    canvas_box_dashes(c, asked, t, 0.0f, col);
}

void canvas_box_dashes(struct canvas* c, const struct box* asked, float t, float dash, color_t col)
{
    struct box snapped = snap_box(c, asked), *box = &snapped;
    if(c->grain > 1 && t > 0.0f)
        t = t < c->grain ? c->grain : snap(c, t);
    if(box->w <= 0.0f || box->h <= 0.0f || t <= 0.0f || !(col >> 24))
        return;
    struct shape s = shape_of(box, 0.0f), hole = shape_of(box, t);
    struct bounds b = clip(c, box->x, box->y, box->w, box->h);
    float margin = c->grain > 1 ? c->grain : 1.0f;
    for(int py = b.y0; py < b.y1; py++)
    {
        uint32_t* row = row_of(c, py);
        float fy = sample(c, py);
        int empty0, empty1;
        inside_span(&hole, fy, margin, &empty0, &empty1);
        for(int px = b.x0; px < b.x1; px++)
        {
            if(px >= empty0 && px < empty1)
            {
                px = empty1 - 1;
                continue;
            }
            float fx = sample(c, px);
            int cov = (int)coverage(c, distance(&s, fx, fy)) - (int)coverage(c, distance(&hole, fx, fy));
            if(cov > 0 && (dash <= 0.0f || in_dash(&s, fx, fy, dash)))
                blend(&row[px], col, (unsigned)cov);
        }
    }
}

void canvas_box_glow(struct canvas* c, const struct box* box, float spread, color_t col)
{
    if(box->w <= 0.0f || box->h <= 0.0f || spread <= 0.0f || !(col >> 24))
        return;
    struct shape s = shape_of(box, 0.0f);
    struct bounds b = clip(c, box->x - spread, box->y - spread, box->w + 2 * spread, box->h + 2 * spread);
    for(int py = b.y0; py < b.y1; py++)
    {
        uint32_t* row = row_of(c, py);
        float fy = sample(c, py);
        int empty0, empty1;
        inside_span(&s, fy, 1.0f, &empty0, &empty1);
        for(int px = b.x0; px < b.x1; px++)
        {
            if(px >= empty0 && px < empty1)
            {
                px = empty1 - 1;
                continue;
            }
            float d = distance(&s, sample(c, px), fy);
            float left = 1.0f - (d > 0.0f ? d : 0.0f) / spread;
            if(left <= 0.0f)
                continue;
            unsigned outside = 255 - coverage(c, d);
            blend(&row[px], col, (unsigned)(left * left * (float)outside + 0.5f));
        }
    }
}

/* ------------------------------------------------------------------ */
/* Discs                                                               */

void canvas_circle(struct canvas* c, float cx, float cy, float r, color_t col)
{
    canvas_ring(c, cx, cy, r, 0.0f, col);
}

void canvas_ring(struct canvas* c, float cx, float cy, float r, float t, color_t col)
{
    canvas_arc(c, cx, cy, r, t, 0.0f, 0.0f, 1.0f, col);
}

/* t 0: the whole disc. */
void canvas_arc(struct canvas* c, float cx, float cy, float r, float t, float ox, float oy, float open, color_t col)
{
    cx = snap(c, cx);
    cy = snap(c, cy);
    struct bounds b = clip(c, cx - r, cy - r, 2 * r, 2 * r);
    for(int py = b.y0; py < b.y1; py++)
    {
        uint32_t* row = row_of(c, py);
        float dy = sample(c, py) - cy;
        for(int px = b.x0; px < b.x1; px++)
        {
            float dx = sample(c, px) - cx;
            float d = sqrtf(dx * dx + dy * dy);
            int cov = (int)coverage(c, d - r);
            if(t > 0.0f)
                cov -= (int)coverage(c, d - (r - t));
            if(open < 1.0f)
                cov = cov * (int)coverage(c, dx * ox + dy * oy - open * d) / 255;
            if(cov > 0)
                blend(&row[px], col, (unsigned)cov);
        }
    }
}

void canvas_disc(struct canvas* c, float cx, float cy, float r, color_t from, color_t to, float dx, float dy, float edge)
{
    cx = snap(c, cx);
    cy = snap(c, cy);
    struct bounds b = clip(c, cx - r, cy - r, 2 * r, 2 * r);
    for(int py = b.y0; py < b.y1; py++)
    {
        uint32_t* row = row_of(c, py);
        float y = sample(c, py) - cy;
        for(int px = b.x0; px < b.x1; px++)
        {
            float x = sample(c, px) - cx;
            unsigned cov = coverage(c, sqrtf(x * x + y * y) - r);
            if(!cov)
                continue;
            float t = ((x * dx + y * dy) / r + 1.0f) / (edge + 1.0f);
            blend(&row[px], mix(from, to, t <= 0.0f ? 0 : t >= 1.0f ? 256 : (unsigned)(t * 256.0f)), cov);
        }
    }
}

void canvas_blob(struct canvas* c, float cx, float cy, float r, color_t col)
{
    struct bounds b = clip(c, cx - r, cy - r, 2 * r, 2 * r);
    float k = 1.0f / (r * r);
    for(int py = b.y0; py < b.y1; py++)
    {
        uint32_t* row = row_of(c, py);
        float dy = py + 0.5f - cy;
        for(int px = b.x0; px < b.x1; px++)
        {
            float dx = px + 0.5f - cx, left = 1.0f - (dx * dx + dy * dy) * k;
            if(left > 0.0f)
                blend(&row[px], col, (unsigned)(left * left * 255.0f));
        }
    }
}

/* ------------------------------------------------------------------ */
/* Polygons                                                            */

/* 4 x 4 samples per pixel against the polygon's edges; one per square in
   pixel art. */
#define POLY_SAMPLES 4

static int in_polygon(const float* xy, int n, float sign, float fx, float fy)
{
    for(int i = 0; i < n; i++)
    {
        int j = (i + 1) % n;
        float ex = xy[2 * j] - xy[2 * i], ey = xy[2 * j + 1] - xy[2 * i + 1];
        if(((fx - xy[2 * i]) * ey - (fy - xy[2 * i + 1]) * ex) * sign > 0.0f)
            return 0;
    }
    return 1;
}

static unsigned polygon_coverage(const struct canvas* c, const float* xy, int n, float sign, int px, int py)
{
    if(c->grain > 1)
        return in_polygon(xy, n, sign, sample(c, px), sample(c, py)) ? 255 : 0;
    int inside = 0;
    for(int s = 0; s < POLY_SAMPLES * POLY_SAMPLES; s++)
        inside += in_polygon(xy, n, sign, px + (s % POLY_SAMPLES + 0.5f) / POLY_SAMPLES,
                             py + (s / POLY_SAMPLES + 0.5f) / POLY_SAMPLES);
    return (unsigned)(inside * 255 / (POLY_SAMPLES * POLY_SAMPLES));
}

void canvas_polygon(struct canvas* c, const float* xy, int n, color_t col)
{
    if(n < 3)
        return;
    float minx = xy[0], maxx = xy[0], miny = xy[1], maxy = xy[1];
    float area = 0.0f;
    for(int i = 0; i < n; i++)
    {
        float x = xy[2 * i], y = xy[2 * i + 1];
        minx = x < minx ? x : minx;
        maxx = x > maxx ? x : maxx;
        miny = y < miny ? y : miny;
        maxy = y > maxy ? y : maxy;
        int j = (i + 1) % n;
        area += x * xy[2 * j + 1] - xy[2 * j] * y;
    }
    float sign = area < 0.0f ? -1.0f : 1.0f;
    struct bounds b = clip(c, minx, miny, maxx - minx, maxy - miny);
    for(int py = b.y0; py < b.y1; py++)
        for(int px = b.x0; px < b.x1; px++)
        {
            unsigned cov = polygon_coverage(c, xy, n, sign, px, py);
            if(cov)
                blend(row_of(c, py) + px, col, cov);
        }
}

void canvas_line(struct canvas* c, float x0, float y0, float x1, float y1, float t, color_t col)
{
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if(len <= 0.0f)
        return;
    float nx = -dy / len * t / 2, ny = dx / len * t / 2;
    float ux = dx / len * t / 2, uy = dy / len * t / 2;
    float quad[8] = {x0 - ux + nx, y0 - uy + ny, x1 + ux + nx, y1 + uy + ny,
                     x1 + ux - nx, y1 + uy - ny, x0 - ux - nx, y0 - uy - ny};
    canvas_polygon(c, quad, 4, col);
}

void canvas_mask(struct canvas* c, int x, int y, const uint8_t* mask, int w, int h, int pitch, color_t col)
{
    for(int my = 0; my < h; my++)
    {
        int py = y + my;
        if(py < 0 || py >= c->h)
            continue;
        uint32_t* row = row_of(c, py);
        const uint8_t* m = mask + (size_t)my * pitch;
        for(int mx = 0; mx < w; mx++)
        {
            int px = x + mx;
            if(px >= 0 && px < c->w && m[mx])
                blend(&row[px], col, m[mx]);
        }
    }
}
