#include "font.h"

#include <stdlib.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "font_pixel.h"
#include "text.h"

#ifdef __FreeBSD__ /* the console's target */
/* The OpenOrbis copy of freetype.h leaves these out (its proto-include.h
   declares them along with Sony's internal structures): the standard
   FreeType prototypes. */
FT_Error FT_Init_FreeType(FT_Library* alibrary);
FT_Error FT_New_Face(FT_Library library, const char* path, FT_Long face_index, FT_Face* aface);
FT_UInt FT_Get_Char_Index(FT_Face face, FT_ULong charcode);
FT_Error FT_Load_Glyph(FT_Face face, FT_UInt glyph_index, FT_Int32 load_flags);
#endif

/* Unhinted outlines. The console's FreeType keeps its hinting modules
   (pshinter, autofit) in libSceFreeTypeHinter, which the FreeType module
   loaded here does not bring; at these sizes, unhinted text reads as well
   on a television. */
#define LOAD_FLAGS (FT_LOAD_RENDER | FT_LOAD_NO_HINTING)

/* Open addressing; flushed when three quarters full. A screen of text uses
   a few hundred glyphs per size. */
#define CACHE_SIZE 4096

#define ELLIPSIS   0x2026
#define MIDDLE_DOT 0xb7

struct glyph
{
    uint32_t cp;
    uint16_t px;
    uint8_t style;
    uint8_t used;
    int16_t left, top; /* bitmap position from the pen, top above the baseline */
    uint16_t w, h;
    int16_t advance;
    uint8_t* bits;
};

static FT_Library g_lib;
static FT_Face g_face[FACE_COUNT];
static int g_face_px[FACE_COUNT];
static unsigned char g_style[FONT_STYLES] = {FACE_REGULAR, FACE_MEDIUM, FACE_MEDIUM};
static struct glyph g_cache[CACHE_SIZE];
static size_t g_cached;

int font_init(void)
{
    return FT_Init_FreeType(&g_lib);
}

int font_add(int face, const char* path)
{
    if(face < 0 || face >= FACE_COUNT || !g_lib)
        return -1;
    FT_Face f;
    int rc = FT_New_Face(g_lib, path, 0, &f);
    if(rc != 0)
        return rc;
    g_face[face] = f;
    return 0;
}

/* The sizes that make capitals look as high as those of the console's
   font, in percent of the size asked for. */
static int face_size(int face, int px)
{
    static const unsigned char kPercent[FACE_COUNT] = {
        [FACE_SERIF] = 108, [FACE_SERIF_BOLD] = 108, [FACE_MONO] = 92, [FACE_MONO_BOLD] = 92, [FACE_NARROW_BOLD] = 108,
    };
    return kPercent[face] ? (px * kPercent[face] + 50) / 100 : px;
}

static void flush_cache(void)
{
    for(size_t i = 0; i < CACHE_SIZE; i++)
    {
        free(g_cache[i].bits);
        g_cache[i].bits = NULL;
        g_cache[i].used = 0;
    }
    g_cached = 0;
}

void font_use(const unsigned char faces[FONT_STYLES])
{
    if(!memcmp(g_style, faces, sizeof(g_style)))
        return;
    memcpy(g_style, faces, sizeof(g_style));
    flush_cache();
}

/* The face holding cp for style, and its glyph index there; the console's
   regular face and index 0 (its "missing" glyph) when none has it. */
static int face_for(int style, uint32_t cp, FT_UInt* index)
{
    int light = style == FONT_REGULAR;
    const int chain[] = {g_style[style], light ? FACE_REGULAR : FACE_MEDIUM, FACE_REGULAR,
                         light ? FACE_ARABIC : FACE_ARABIC_MEDIUM, FACE_ARABIC, FACE_JAPANESE, FACE_CHINESE, FACE_KOREAN};
    for(size_t i = 0; i < sizeof(chain) / sizeof(chain[0]); i++)
        if(g_face[chain[i]] && (*index = FT_Get_Char_Index(g_face[chain[i]], cp)) != 0)
            return chain[i];
    *index = 0;
    return FACE_REGULAR;
}

/* The narrow face is the one of FACE_SANS_BOLD, drawn less wide. */
#define NARROW_PERCENT 82

static int set_size(int face, int px)
{
    if(g_face_px[face] == px)
        return 0;
    FT_UInt width = face == FACE_NARROW_BOLD ? (FT_UInt)(px * NARROW_PERCENT / 100) : (FT_UInt)px;
    if(FT_Set_Pixel_Sizes(g_face[face], width, (FT_UInt)px) != 0)
        return -1;
    g_face_px[face] = px;
    return 0;
}

/* The rows of cp in the pixel face, NULL when it has none. The two marks
   of the app's own texts beyond ASCII are there too. */
static const unsigned char* pixel_rows(uint32_t cp)
{
    static const unsigned char kDot[PIXEL_ROWS] = {0, 0, 0, 0x0c, 0x0c}, kEllipsis[PIXEL_ROWS] = {0, 0, 0, 0, 0, 0, 0x15};
    if(cp == MIDDLE_DOT)
        return kDot;
    if(cp == ELLIPSIS)
        return kEllipsis;
    return cp >= PIXEL_FIRST && cp <= PIXEL_LAST ? kPixelFont[cp - PIXEL_FIRST] : NULL;
}

/* A glyph of the pixel face, each of its squares side pixels wide. A glyph
   is as wide as what it holds; digits all have the same width. */
static void render_pixels(struct glyph* g, const unsigned char* rows, int side)
{
    unsigned used = 0;
    for(int y = 0; y < PIXEL_ROWS; y++)
        used |= rows[y];
    if(g->cp >= '0' && g->cp <= '9')
        used = (1u << PIXEL_COLS) - 1;
    if(!used)
    {
        g->advance = (int16_t)(4 * side);
        return;
    }
    int right = 0, width = PIXEL_COLS;
    while(!(used >> right & 1))
        right++;
    while(!(used >> (width - 1) & 1))
        width--;
    width -= right;
    g->advance = (int16_t)((width + 1) * side);
    g->bits = malloc((size_t)(width * side) * (PIXEL_ROWS * side));
    if(!g->bits)
        return;
    g->w = (uint16_t)(width * side);
    g->h = (uint16_t)(PIXEL_ROWS * side);
    g->top = (int16_t)(PIXEL_BASELINE * side);
    for(int y = 0; y < g->h; y++)
        for(int x = 0; x < g->w; x++)
            g->bits[y * g->w + x] = rows[y / side] >> (right + width - 1 - x / side) & 1 ? 255 : 0;
}

static void render(struct glyph* g, int style, int px, uint32_t cp)
{
    const unsigned char* rows = g_style[style] == FACE_PIXEL ? pixel_rows(cp) : NULL;
    if(rows)
    {
        int side = (px + PIXEL_EM / 2) / PIXEL_EM;
        render_pixels(g, rows, side > 0 ? side : 1);
        return;
    }
    FT_UInt index;
    int face = face_for(style, cp, &index);
    if(set_size(face, face_size(face, px)) != 0 || FT_Load_Glyph(g_face[face], index, LOAD_FLAGS) != 0)
        return;
    FT_GlyphSlot s = g_face[face]->glyph;
    g->advance = (int16_t)((s->advance.x + 32) >> 6);
    g->left = (int16_t)s->bitmap_left;
    g->top = (int16_t)s->bitmap_top;
    if(s->bitmap.pixel_mode != FT_PIXEL_MODE_GRAY || !s->bitmap.width || !s->bitmap.rows || !s->bitmap.buffer)
        return;
    g->w = (uint16_t)s->bitmap.width;
    g->h = (uint16_t)s->bitmap.rows;
    g->bits = malloc((size_t)g->w * g->h);
    if(!g->bits)
    {
        g->w = g->h = 0;
        return;
    }
    for(unsigned y = 0; y < g->h; y++)
        memcpy(g->bits + (size_t)y * g->w, s->bitmap.buffer + (ptrdiff_t)y * s->bitmap.pitch, g->w);
}

static const struct glyph* glyph(int style, int px, uint32_t cp)
{
    if(g_cached >= CACHE_SIZE * 3 / 4)
        flush_cache();
    size_t h = ((size_t)cp * 2654435761u ^ (size_t)px * 40503u ^ (size_t)style * 977u) & (CACHE_SIZE - 1);
    for(;; h = (h + 1) & (CACHE_SIZE - 1))
    {
        struct glyph* g = &g_cache[h];
        if(!g->used)
        {
            memset(g, 0, sizeof(*g));
            g->used = 1;
            g->cp = cp;
            g->px = (uint16_t)px;
            g->style = (uint8_t)style;
            g_cached++;
            render(g, style, px, cp);
            return g;
        }
        if(g->cp == cp && g->px == px && g->style == style)
            return g;
    }
}

static int width_of(int style, int px, const uint32_t* cps, size_t n)
{
    int w = 0;
    for(size_t i = 0; i < n; i++)
        w += glyph(style, px, cps[i])->advance;
    return w;
}

/* The first n code points of logical, then the ellipsis when cut, as
   drawn: into line, their count. */
static size_t lay_out(const uint32_t* logical, size_t n, int cut, uint32_t* line)
{
    memcpy(line, logical, n * sizeof(*line));
    if(cut)
        line[n++] = ELLIPSIS;
    return text_visual(line, n);
}

int font_width(int style, int px, const char* utf8)
{
    if(!g_face[FACE_REGULAR])
        return 0;
    /* As much of the text as font_draw_fit draws. */
    uint32_t line[TEXT_MAX];
    size_t n = text_visual(line, text_decode(utf8, line, TEXT_MAX - 1));
    return width_of(style, px, line, n);
}

int font_draw(struct canvas* c, int style, int px, int x, int y, const char* utf8, color_t col)
{
    return font_draw_fit(c, style, px, x, y, 0, utf8, col);
}

static void draw_glyph(struct canvas* c, const struct glyph* g, int x, int y, color_t col)
{
    if(g->bits)
        canvas_mask(c, x + g->left, y - g->top, g->bits, g->w, g->h, g->w, col);
}

int font_draw_fit(struct canvas* c, int style, int px, int x, int y, int max_w, const char* utf8, color_t col)
{
    if(!g_face[FACE_REGULAR])
        return 0;
    uint32_t logical[TEXT_MAX], line[TEXT_MAX];
    size_t n = text_decode(utf8, logical, TEXT_MAX - 1);
    size_t len = lay_out(logical, n, 0, line);
    if(max_w > 0 && width_of(style, px, line, len) > max_w)
    {
        /* The longest beginning that fits with the ellipsis, cut in the
           order the text reads: kept fits, kept + 1 does not. */
        size_t kept = 0, over = n;
        while(over - kept > 1)
        {
            size_t mid = (kept + over) / 2;
            if(width_of(style, px, line, lay_out(logical, mid, 1, line)) <= max_w)
                kept = mid;
            else
                over = mid;
        }
        while(kept > 0 && logical[kept - 1] == ' ')
            kept--;
        len = lay_out(logical, kept, 1, line);
    }
    int pen = 0;
    for(size_t i = 0; i < len; i++)
    {
        const struct glyph* g = glyph(style, px, line[i]);
        draw_glyph(c, g, x + pen, y, col);
        pen += g->advance;
    }
    return pen;
}
