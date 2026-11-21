#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "graphics.h"
#include "gui.h"
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/ImeDialog.h>
#include <orbis/libkernel.h>

//std::stringstream debugLogStream;

Scene2D* scene;
FT_Face face;
static int curFrame = 0;
static int userID = -1;
static int padHandle = -1;

/* Sizes for a TV seen from the couch, on a 1920x1080 frame: one font for
   all text, rows of ROW_H, and what matters inside the 90 % title-safe
   area, the smallest display area the PS4 can be set to.

   The right stick zooms: the text is FONT_PX or a smaller size of
   kZoomPx. Sizes are written for FONT_PX and scaled by Z(), except the
   safe area, which belongs to the TV. */
#define FONT_PX 36
static const int kZoomPx[] = {30, 33, FONT_PX};
static int fontPx = FONT_PX;

/* n pixels at FONT_PX, at the current text size. */
static int Z(int n)
{
    return (n * fontPx + FONT_PX / 2) / FONT_PX;
}

#define SAFE_X 96         /* left and right margins */
#define SAFE_Y 54         /* top and bottom margins */
#define TITLE_H Z(120)    /* title bar */
#define TITLE_BASE Z(90)  /* baseline of the text in the title bar */
#define ROW_H Z(64)       /* list rows, buttons, text fields */
#define ROW_BASE Z(42)    /* baseline of the text in a row */

static void flip()
{
    scene->SubmitFlip(curFrame);
    scene->FrameWait(curFrame);
    scene->FrameBufferSwap();
    curFrame++;
}

static const char kTitle[] = "LogMeIn Hamachi (unofficial)";

static void drawSkeleton()
{
    Color blue = {128, 128, 255};
    Color white = {255, 255, 255};
    /* Title bar, then the white background. */
    scene->DrawRectangle(0, 0, 1920, TITLE_H, blue);
    scene->DrawRectangle(0, TITLE_H, 1920, 1080 - TITLE_H, white);
    scene->DrawText((char*)kTitle, face, SAFE_X, TITLE_BASE, blue, white);
}

static void drawExclamationMark()
{
    Color red = {255, 0, 0};
    Color black = {0, 0, 0};
    // triangle
    for(int i = 250; i < 500; i++)
        for(int j = 835; j < 1085; j++)
            if(j >= 1085 - i / 2 && j <= 835 + i / 2)
                scene->DrawPixel(j, i, red);
    for(int i = 325; i < 475; i++)
        for(int j = 955; j < 965; j++)
            if(i < 465 || i >= 470)
                scene->DrawPixel(j, i, black);
}

static void drawMessage(const char* message, int y = 530)
{
    Color white = {255, 255, 255};
    Color black = {0, 0, 0};
    int w, h;
    scene->GetTextDimensions((char*)message, face, w, h);
    scene->DrawText((char*)message, face, 960 - w / 2, y, white, black);
}

/* Draws, at the current text size, the pixels of a w x h box (sizes at
   FONT_PX) for which inside(i, j) holds, i and j being coordinates at
   FONT_PX: the button glyphs keep their shape at every size. */
template<class Inside>
static void drawScaled(int x, int y, int w, int h, Color c, Inside inside)
{
    for(int j = 0; j < Z(h); j++)
        for(int i = 0; i < Z(w); i++)
            if(inside((2 * i + 1) * FONT_PX / (2 * fontPx), (2 * j + 1) * FONT_PX / (2 * fontPx)))
                scene->DrawPixel(x + i, y + j, c);
}

static void drawCircle(int x, int y)
{
    Color red = {255, 0, 0};
    drawScaled(x, y, 50, 50, red, [](int i, int j)
    {
        int d = (i - 25) * (i - 25) + (j - 25) * (j - 25);
        return d >= 12 * 12 && d <= 15 * 15;
    });
}

static void drawTriangle(int x, int y)
{
    Color green = {0, 255, 0};
    drawScaled(x, y, 50, 50, green, [](int i, int j)
    {
        return j >= 12 && j <= 37 && i >= 25 - (j - 9) * 5 / 6 && i < 25 + (j - 9) * 5 / 6
            && (j >= 35 || i <= 27 - (j - 12) * 5 / 6 || i >= 23 + (j - 12) * 5 / 6);
    });
}

static void drawSquare(int x, int y)
{
    Color purple = {255, 64, 255};
    drawScaled(x, y, 50, 50, purple, [](int i, int j)
    {
        bool across = i >= 10 && i < 40, down = j >= 10 && j < 40;
        return (across && ((j >= 10 && j < 14) || (j > 36 && j <= 40)))
            || (down && ((i >= 10 && i < 14) || (i > 36 && i <= 40)));
    });
}

static void drawCross(int x, int y)
{
    Color blue = {90, 140, 255};
    drawScaled(x, y, 50, 50, blue, [](int i, int j)
    {
        return j >= 13 && j <= 37 && (abs(i - j) <= 2 || abs(i - (50 - j)) <= 2);
    });
}

static const Color kWhite = {255, 255, 255};
static const Color kBlack = {0, 0, 0};
static const Color kTitleBlue = {128, 128, 255};
static const Color kMuted = {140, 140, 140};
static const Color kHeaderBg = {236, 238, 244};
/* The item under the cursor is marked by a blue frame on a light blue
   tint; the other items keep their normal look. */
static const Color kFocus = {50, 110, 230};
static const Color kFocusTint = {232, 240, 255};
static const Color kFrame = {185, 185, 195};

/* Box of a selectable item. Returns the colour inside it, the background
   of its text. */
static Color drawItemBox(int x, int y, int w, int h, bool focused, Color bg)
{
    int t = focused ? 3 : 1;
    Color inside = focused ? kFocusTint : bg;
    scene->DrawRectangle(x, y, w, h, focused ? kFocus : kFrame);
    scene->DrawRectangle(x + t, y + t, w - 2 * t, h - 2 * t, inside);
    return inside;
}

static int textWidth(const char* s)
{
    int w, h;
    scene->GetTextDimensions((char*)s, face, w, h);
    return w;
}

/* Space on each side of the name in a key cap, and between a key cap and
   its label. */
#define KEYCAP_PAD Z(12)
#define KEYHINT_SPACE Z(12)

/* Button name in a dark rounded cap (OPTIONS...). Returns its width. */
static int drawKeyCap(int x, int top, const char* label)
{
    Color cap = {70, 70, 70};
    int w = textWidth(label) + 2 * KEYCAP_PAD;
    scene->DrawRectangle(x + 3, top, w - 6, Z(40), cap);
    scene->DrawRectangle(x, top + 3, w, Z(40) - 6, cap);
    scene->DrawText((char*)label, face, x + KEYCAP_PAD, top + Z(31), cap, kWhite);
    return w;
}

/* A hint under a menu: a glyph (50x50 box), then a label. Returns the x
   where the next hint starts. */
#define HINT_BASE Z(38)  /* baseline of a hint's label, below the top of its glyph */
#define HINT_GAP Z(48)   /* between two hints */
enum Glyph { GLYPH_CROSS, GLYPH_CIRCLE, GLYPH_TRIANGLE, GLYPH_SQUARE };

static int drawGlyph(Glyph g, int x, int y)
{
    switch(g)
    {
    case GLYPH_CROSS: drawCross(x, y); return Z(50);
    case GLYPH_CIRCLE: drawCircle(x, y); return Z(50);
    case GLYPH_TRIANGLE: drawTriangle(x, y); return Z(50);
    case GLYPH_SQUARE: drawSquare(x, y); return Z(50);
    }
    return 0;
}

static int drawHint(int x, int y, Glyph g, const char* label, Color bg)
{
    x += drawGlyph(g, x, y);
    scene->DrawText((char*)label, face, x + Z(6), y + HINT_BASE, bg, kBlack);
    return x + Z(6) + textWidth(label) + HINT_GAP;
}

/* A stick press (R3): a round key. Returns its width. */
static int drawRoundKey(int x, int cy, const char* label)
{
    Color cap = {70, 70, 70};
    int r = Z(28);
    for(int dy = -r; dy <= r; dy++)
        for(int dx = -r; dx <= r; dx++)
            if(dx * dx + dy * dy <= r * r)
                scene->DrawPixel(x + r + dx, cy + dy, cap);
    scene->DrawText((char*)label, face, x + r - textWidth(label) / 2, cy + Z(13), cap, kWhite);
    return 2 * r;
}

/* An arrow of the d-pad, pointing left (dir -1) or right (dir 1) from
   its tip. */
static void drawArrow(int tipX, int cy, int dir)
{
    for(int i = 0; i <= Z(7); i++)
        scene->DrawRectangle(tipX - dir * i, cy - i, 1, 2 * i + 1, kWhite);
}

/* The d-pad's Left and Right, or Right alone, in a key cap. Returns its
   width. */
static int drawArrowsKey(int x, int top, bool both)
{
    Color cap = {70, 70, 70};
    int w = both ? Z(64) : Z(40);
    scene->DrawRectangle(x + 3, top, w - 6, Z(40), cap);
    scene->DrawRectangle(x, top + 3, w, Z(40) - 6, cap);
    if(both)
    {
        drawArrow(x + Z(12), top + Z(20), -1);
        drawArrow(x + w - 1 - Z(12), top + Z(20), 1);
    }
    else
        drawArrow(x + (w + Z(7)) / 2, top + Z(20), 1);
    return w;
}

/* The right stick pushed up or down: a round key, R between two arrows.
   Returns its width. */
static int drawStickKey(int x, int cy)
{
    int w = drawRoundKey(x, cy, "R");
    int cx = x + w / 2;
    for(int i = 0; i <= Z(5); i++)
    {
        scene->DrawRectangle(cx - i, cy - Z(24) + i, 2 * i + 1, 1, kWhite);
        scene->DrawRectangle(cx - i, cy + Z(24) - i, 2 * i + 1, 1, kWhite);
    }
    return w;
}

/* A hint of the footer: the key, then what it does. The key is a glyph, a
   key cap, a round key (a stick press), the d-pad's arrows or the right
   stick; HINT_NONE leaves the place empty. */
enum HintKey { HINT_NONE, HINT_GLYPH, HINT_CAP, HINT_ROUND, HINT_ARROWS, HINT_RIGHT, HINT_STICK };

struct Hint
{
    HintKey kind;
    const char* key; /* HINT_CAP, HINT_ROUND */
    const char* label;
    Glyph glyph;     /* HINT_GLYPH */
};

/* Where the label of a hint starts: the width of its key (as drawn by
   drawFooterHint) and the space after it. */
static int hintLabelX(const Hint& h)
{
    switch(h.kind)
    {
    case HINT_GLYPH: return Z(50) + Z(6);
    case HINT_CAP: return textWidth(h.key) + 2 * KEYCAP_PAD + KEYHINT_SPACE;
    case HINT_ROUND:
    case HINT_STICK: return 2 * Z(28) + KEYHINT_SPACE;
    case HINT_ARROWS: return Z(64) + KEYHINT_SPACE;
    case HINT_RIGHT: return Z(40) + KEYHINT_SPACE;
    case HINT_NONE: break;
    }
    return 0;
}

static int hintWidth(const Hint& h)
{
    return h.kind == HINT_NONE ? 0 : hintLabelX(h) + textWidth(h.label);
}

static void drawFooterHint(const Hint& h, int x, int y)
{
    switch(h.kind)
    {
    case HINT_NONE: return;
    case HINT_GLYPH: drawGlyph(h.glyph, x, y); break;
    case HINT_CAP: drawKeyCap(x, y + Z(5), h.key); break;
    case HINT_ROUND: drawRoundKey(x, y + Z(25), h.key); break;
    case HINT_STICK: drawStickKey(x, y + Z(25)); break;
    case HINT_ARROWS: drawArrowsKey(x, y + Z(5), true); break;
    case HINT_RIGHT: drawArrowsKey(x, y + Z(5), false); break;
    }
    scene->DrawText((char*)h.label, face, x + hintLabelX(h), y + HINT_BASE, kWhite, kBlack);
}

/* Footer of the network screen: two rows of hints on a grid whose columns
   span the safe area, so that the hints line up and stay in place when
   the selection changes. The first row acts on the list, the second on
   the app. */
#define FOOTER_TOP (1080 - SAFE_Y - 2 * ROW_H - Z(12))
#define FOOTER_COLS 5

/* What is selected on the network screen. */
enum Toolbox { TOOLBOX_EMPTY, TOOLBOX_NETWORK, TOOLBOX_MEMBER, TOOLBOX_COUNT };

static void drawNetworkListToolbox(Toolbox mode)
{
    const Hint menu = {.kind = HINT_CAP, .key = "OPTIONS", .label = "Menu"};
    const Hint create = {.kind = HINT_GLYPH, .label = "Create network", .glyph = GLYPH_TRIANGLE};
    const Hint join = {.kind = HINT_GLYPH, .label = "Join network", .glyph = GLYPH_SQUARE};
    const Hint list[TOOLBOX_COUNT][FOOTER_COLS] = {
        /* TOOLBOX_EMPTY */
        {{.kind = HINT_GLYPH, .label = "Refresh", .glyph = GLYPH_CROSS}, {}, {}, create, join},
        /* TOOLBOX_NETWORK */
        {{.kind = HINT_GLYPH, .label = "Members", .glyph = GLYPH_CROSS},
         {.kind = HINT_ARROWS, .label = "Fold / unfold"}, menu, create, join},
        /* TOOLBOX_MEMBER */
        {{.kind = HINT_GLYPH, .label = "Back", .glyph = GLYPH_CIRCLE},
         {.kind = HINT_RIGHT, .label = "Next network"}, menu, create, join},
    };
    const Hint app[] = {
        {.kind = HINT_CAP, .key = "R2", .label = "Change nickname"},
        {.kind = HINT_STICK, .label = "Zoom"},
        {.kind = HINT_CAP, .key = "L1", .label = "Restart daemon"},
        {.kind = HINT_CAP, .key = "R1", .label = "Stop daemon"},
        {.kind = HINT_ROUND, .key = "R3", .label = "Logs to USB"},
    };
    const int napp = sizeof(app) / sizeof(app[0]);
    /* Each column is as wide as its widest hint, in any mode. */
    int w[FOOTER_COLS], total = 0;
    for(int c = 0; c < FOOTER_COLS; c++)
    {
        w[c] = c < napp ? hintWidth(app[c]) : 0;
        for(int m = 0; m < TOOLBOX_COUNT; m++)
            if(hintWidth(list[m][c]) > w[c])
                w[c] = hintWidth(list[m][c]);
        total += w[c];
    }
    int gap = (1920 - 2 * SAFE_X - total) / (FOOTER_COLS - 1);
    Color line = {210, 210, 215};
    scene->DrawRectangle(SAFE_X - Z(16), FOOTER_TOP, 1920 - 2 * (SAFE_X - Z(16)), 2, line);
    int y = FOOTER_TOP + Z(14);
    for(int c = 0, x = SAFE_X; c < FOOTER_COLS; x += w[c] + gap, c++)
    {
        drawFooterHint(list[mode][c], x, y);
        if(c < napp)
            drawFooterHint(app[c], x, y + ROW_H);
    }
}

/* Status dot of a network or a member: filled when online, a ring when
   offline. */
static void drawDot(int cx, int cy, Color c, bool filled)
{
    int r = Z(11), ring = Z(8);
    for(int dy = -r; dy <= r; dy++)
        for(int dx = -r; dx <= r; dx++)
        {
            int d = dx * dx + dy * dy;
            if(d <= r * r && (filled || d >= ring * ring))
                scene->DrawPixel(cx + dx, cy + dy, c);
        }
}

struct PeerLook
{
    Color dot;
    Color text; /* darker than the dot, readable on white */
    bool online;
    const char* label;
};

/* Same colours as Hamachi on PC: green direct, blue relayed, yellow while
   the tunnel is being set up, red on error, grey offline. */
static PeerLook peerLook(const struct hm_peer* p)
{
    Color green = {40, 170, 70}, greenText = {30, 135, 55};
    Color blue = {60, 120, 235}, blueText = {40, 95, 200};
    Color yellow = {225, 165, 0}, yellowText = {170, 115, 0};
    Color red = {215, 40, 40}, redText = {190, 30, 30};
    Color grey = {165, 165, 165};
    switch(p->status)
    {
    case PEER_CONNECTED:
        if(!strncmp(p->link, "via ", 4))
            return {blue, blueText, true, "Relayed"};
        return {green, greenText, true, p->link[0] ? "Direct" : "Online"};
    case PEER_NO_TUNNEL: return {yellow, yellowText, true, "Connecting..."};
    case PEER_ERROR: return {red, redText, true, "Error"};
    case PEER_UNKNOWN: return {grey, kMuted, false, "Unknown"};
    default: return {grey, kMuted, false, "Offline"};
    }
}

/* Draws text, cut with "..." when it is wider than maxw pixels. */
static void drawTextFit(const char* s, int x, int y, int maxw, Color bg, Color fg)
{
    char buf[160];
    size_t len = strlen(s);
    size_t n = len < sizeof(buf) - 4 ? len : sizeof(buf) - 4;
    memcpy(buf, s, n);
    buf[n] = 0;
    if(n < len || textWidth(buf) > maxw)
        while(n > 0)
        {
            memcpy(buf + n, "...", 4);
            if(textWidth(buf) <= maxw)
                break;
            n--;
        }
    scene->DrawText(buf, face, x, y, bg, fg);
}

/* The list screen is a column of rows: each network, then its members
   (or a "no members" line). */
#define LIST_TOP (TITLE_H + Z(24))
#define LIST_X (SAFE_X - Z(16))     /* rows span LIST_X to 1920 - LIST_X */
#define LIST_W (1920 - 2 * LIST_X)
#define PEER_X (LIST_X + Z(92))     /* members, under the name of their network */
#define LIST_ROWS ((FOOTER_TOP - Z(12) - LIST_TOP) / ROW_H)

struct Row
{
    int net;
    int peer; /* -1: the network itself, -2: "no other members" */
};

/* Networks whose members are hidden (Left on the network), by id,
   kept between refreshes. */
#define MAX_FOLDED 32
static char folded[MAX_FOLDED][sizeof(((struct hm_network*)0)->id)];
static int nfolded;

static bool isFolded(const struct hm_network* net)
{
    for(int i = 0; i < nfolded; i++)
        if(!strcmp(folded[i], net->id))
            return true;
    return false;
}

static void setFolded(const struct hm_network* net, bool fold)
{
    for(int i = 0; i < nfolded; i++)
        if(!strcmp(folded[i], net->id))
        {
            if(!fold)
                memcpy(folded[i], folded[--nfolded], sizeof(folded[i]));
            return;
        }
    if(fold && nfolded < MAX_FOLDED)
        snprintf(folded[nfolded++], sizeof(folded[0]), "%s", net->id);
}

static int buildRows(const struct hm_list* list, Row* rows)
{
    int n = 0;
    for(int i = 0; i < list->count; i++)
    {
        rows[n++] = {i, -1};
        if(isFolded(&list->nets[i]))
            continue;
        for(int j = 0; j < list->nets[i].npeers; j++)
            rows[n++] = {i, j};
        if(!list->nets[i].npeers)
            rows[n++] = {i, -2};
    }
    return n;
}

/* The next network after cur that has members, going round; cur when no
   other has. */
static int nextWithMembers(const struct hm_list* list, int cur)
{
    for(int i = 1; i < list->count; i++)
    {
        int n = (cur + i) % list->count;
        if(list->nets[n].npeers)
            return n;
    }
    return cur;
}

/* Rows of the list with every network unfolded: enough for buildRows. */
static int rowCount(const struct hm_list* list)
{
    int n = 0;
    for(int i = 0; i < list->count; i++)
        n += 1 + (list->nets[i].npeers ? list->nets[i].npeers : 1);
    return n;
}

/* Before a network: pointing down while its members are shown, right
   while they are folded. */
static void drawFoldMark(int cx, int cy, bool unfolded)
{
    Color c = {80, 80, 90};
    int n = Z(7), h = Z(4);
    for(int i = 0; i <= n; i++)
        if(unfolded)
            scene->DrawRectangle(cx - n + i, cy - h + i, 2 * (n - i) + 1, 1, c);
        else
            scene->DrawRectangle(cx - h + i, cy - n + i, 1, 2 * (n - i) + 1, c);
}

static void drawNetworkRow(const struct hm_network* net, int y, bool selected)
{
    Color bg = kHeaderBg;
    if(selected)
    {
        bg = drawItemBox(LIST_X, y, LIST_W, ROW_H - Z(6), true, kHeaderBg);
        scene->DrawRectangle(LIST_X, y, Z(8), ROW_H - Z(6), kFocus);
    }
    else
        scene->DrawRectangle(LIST_X, y, LIST_W, ROW_H - Z(6), bg);
    Color green = {40, 170, 70};
    drawFoldMark(LIST_X + Z(30), y + Z(29), !isFolded(net));
    drawDot(LIST_X + Z(62), y + Z(29), net->online ? green : kMuted, net->online);
    char right[48];
    if(!net->online)
        snprintf(right, sizeof(right), "Disconnected");
    else if(net->npeers)
        snprintf(right, sizeof(right), "%d/%d online", hm_online_peers(net), net->npeers);
    else
        snprintf(right, sizeof(right), "Online");
    int rightX = LIST_X + LIST_W - Z(24) - textWidth(right);
    scene->DrawText(right, face, rightX, y + ROW_BASE, bg, net->online ? kBlack : kMuted);
    /* Name, then the id when it differs, in what is left of the row. */
    int room = rightX - Z(40) - PEER_X;
    drawTextFit(net->name, PEER_X, y + ROW_BASE, room, bg, kBlack);
    int used = textWidth(net->name) + Z(14);
    if(strcmp(net->name, net->id) && used + Z(100) < room)
    {
        char id[160];
        snprintf(id, sizeof(id), "(%s)", net->id);
        drawTextFit(id, PEER_X + used, y + ROW_BASE, room - used, bg, kMuted);
    }
}

/* In a network this console is disconnected from, there is no tunnel to
   anyone: members only show whether they are online. */
static void drawPeerRow(const struct hm_peer* p, int y, bool netOnline, bool selected)
{
    PeerLook look = peerLook(p);
    if(!netOnline)
    {
        if(look.online)
            look.label = "Online";
        look.dot = kMuted;
        look.text = kMuted;
        look.online = false;
    }
    Color fg = look.online ? kBlack : kMuted;
    Color bg = selected ? drawItemBox(PEER_X, y, LIST_X + LIST_W - PEER_X, ROW_H - Z(6), true, kWhite) : kWhite;
    drawDot(PEER_X + Z(32), y + Z(29), look.dot, look.online);
    scene->DrawText((char*)(p->nick[0] ? p->nick : p->id), face, PEER_X + Z(64), y + ROW_BASE, bg, fg);
    if(p->ip[0])
        scene->DrawText((char*)p->ip, face, PEER_X + Z(640), y + ROW_BASE, bg, fg);
    scene->DrawText((char*)look.label, face, PEER_X + Z(1000), y + ROW_BASE, bg, look.text);
}

static int scrollTop = 0; /* first row on screen, kept between refreshes */

/* Scrolls so that the selected network and, if they fit, all its members
   are on screen; or, inside the members, the selected one. */
static void followSelection(const Row* rows, int nrows, int cur, int peer)
{
    int head = 0;
    while(head < nrows && !(rows[head].net == cur && rows[head].peer == (peer >= 0 ? peer : -1)))
        head++;
    int end = head;
    while(peer < 0 && end + 1 < nrows && rows[end + 1].net == cur)
        end++;
    if(head < scrollTop)
        scrollTop = head;
    else if(end >= scrollTop + LIST_ROWS)
        scrollTop = (end - LIST_ROWS + 1 < head) ? end - LIST_ROWS + 1 : head;
    if(scrollTop > nrows - LIST_ROWS)
        scrollTop = nrows - LIST_ROWS > 0 ? nrows - LIST_ROWS : 0;
}

static struct hm_identity identity;

extern "C" void gui_set_identity(const struct hm_identity* me)
{
    identity = *me;
}

/* This console at the right of the title bar: nickname, client id and VPN
   address, as the Hamachi client shows them on a PC. */
static void drawIdentity()
{
    if(!identity.id[0])
        return;
    char tail[64];
    snprintf(tail, sizeof(tail), "   %s   %s", identity.id, identity.address);
    int right = 1920 - SAFE_X - textWidth(tail);
    scene->DrawText(tail, face, right, TITLE_BASE, kTitleBlue, kWhite);
    /* The nickname ends where the tail starts, cut before it reaches the
       title. */
    int left = SAFE_X + textWidth(kTitle) + Z(48);
    int w = textWidth(identity.nick);
    if(w > right - left)
        w = right - left;
    drawTextFit(identity.nick, right - w, TITLE_BASE, w, kTitleBlue, kWhite);
}

/* cur: the selected network; peer: its selected member, -1 for the network
   itself. */
static void drawNetworkList(const struct hm_list* list, const Row* rows, int nrows, int cur, int peer)
{
    drawSkeleton();
    drawIdentity();
    for(int r = scrollTop; r < nrows && r < scrollTop + LIST_ROWS; r++)
    {
        int y = LIST_TOP + (r - scrollTop) * ROW_H;
        const struct hm_network* net = &list->nets[rows[r].net];
        if(rows[r].peer == -1)
            drawNetworkRow(net, y, rows[r].net == cur && peer < 0);
        else if(rows[r].peer == -2)
            scene->DrawText((char*)"No other members", face, PEER_X + Z(64), y + ROW_BASE, kWhite, kMuted);
        else
            drawPeerRow(&net->peers[rows[r].peer], y, net->online, rows[r].net == cur && rows[r].peer == peer);
    }
    if(nrows > LIST_ROWS)
    {
        /* Scroll bar along the right edge. */
        Color track = {225, 225, 230};
        Color thumb = {150, 150, 160};
        int h = LIST_ROWS * ROW_H;
        scene->DrawRectangle(LIST_X + LIST_W + 8, LIST_TOP, 6, h, track);
        scene->DrawRectangle(LIST_X + LIST_W + 8, LIST_TOP + h * scrollTop / nrows, 6, h * LIST_ROWS / nrows, thumb);
    }
    drawNetworkListToolbox(peer >= 0 ? TOOLBOX_MEMBER : TOOLBOX_NETWORK);
}


/* The bits of the pad's buttons that the app reads. The pad also reports
   bits of the system's: the PS button (0x10000), and
   SCE_PAD_BUTTON_INTERCEPTED (0x80000000) while the system has the pad
   (its menus, the home screen), when the rest is not the user's input. */
#define PAD_APP_BUTTONS (ORBIS_PAD_BUTTON_L3 | ORBIS_PAD_BUTTON_R3 | ORBIS_PAD_BUTTON_OPTIONS \
    | ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_RIGHT | ORBIS_PAD_BUTTON_DOWN | ORBIS_PAD_BUTTON_LEFT \
    | ORBIS_PAD_BUTTON_L2 | ORBIS_PAD_BUTTON_R2 | ORBIS_PAD_BUTTON_L1 | ORBIS_PAD_BUTTON_R1 \
    | ORBIS_PAD_BUTTON_TRIANGLE | ORBIS_PAD_BUTTON_CIRCLE | ORBIS_PAD_BUTTON_CROSS | ORBIS_PAD_BUTTON_SQUARE \
    | ORBIS_PAD_BUTTON_TOUCH_PAD)
#define PAD_BUTTON_INTERCEPTED 0x80000000u

/* The right stick pushed up, down or right: keys of its own, on bits
   above those of the buttons. */
#define PAD_RSTICK_UP    0x1000000
#define PAD_RSTICK_DOWN  0x2000000
#define PAD_RSTICK_RIGHT 0x4000000
static_assert(!(PAD_APP_BUTTONS & (PAD_RSTICK_UP | PAD_RSTICK_DOWN | PAD_RSTICK_RIGHT)),
              "stick keys on bits of buttons");

/* The sticks as keys, past a deflection of 50 from the neutral position
   (128), in the one direction a stick is pushed the most: a push to the
   right that drifts up stays Right. The left stick acts as the d-pad (UP,
   DOWN, LEFT or RIGHT), the right one gives PAD_RSTICK_UP, PAD_RSTICK_DOWN
   or PAD_RSTICK_RIGHT. */
static unsigned int sticksAsKeys(const OrbisPadData& data)
{
    unsigned int b = 0;
    int x = (int)data.leftStick.x - 128;
    int y = (int)data.leftStick.y - 128;
    if(abs(x) > abs(y))
    {
        if(x < -50) b |= ORBIS_PAD_BUTTON_LEFT;
        if(x >  50) b |= ORBIS_PAD_BUTTON_RIGHT;
    }
    else
    {
        if(y < -50) b |= ORBIS_PAD_BUTTON_UP;
        if(y >  50) b |= ORBIS_PAD_BUTTON_DOWN;
    }
    int rx = (int)data.rightStick.x - 128;
    int ry = (int)data.rightStick.y - 128;
    if(abs(rx) > abs(ry))
    {
        if(rx > 50) b |= PAD_RSTICK_RIGHT;
    }
    else
    {
        if(ry < -50) b |= PAD_RSTICK_UP;
        if(ry >  50) b |= PAD_RSTICK_DOWN;
    }
    return b;
}

#define PAD_POLL_MS 16

/* The keys held now: the app's buttons and the sticks. None while the
   system has the pad, or if the pad cannot be read. */
static unsigned int readKeys()
{
    OrbisPadData data;
    if(scePadReadState(padHandle, &data) < 0 || (data.buttons & PAD_BUTTON_INTERCEPTED))
        return 0;
    return (data.buttons & PAD_APP_BUTTONS) | sticksAsKeys(data);
}

/* Waits for the keys to be released, then for a new press, polling at
   about 60 Hz so that a menu does not keep a CPU core busy. With
   timeout_ms != 0, returns 0 if nothing was pressed within that time. */
static unsigned int pollPadFor(unsigned int timeout_ms)
{
    unsigned int keys;
    while(readKeys())
        sceKernelUsleep(PAD_POLL_MS * 1000);
    unsigned int waited_ms = 0;
    while(!(keys = readKeys()))
    {
        if(timeout_ms && waited_ms >= timeout_ms)
            return 0;
        sceKernelUsleep(PAD_POLL_MS * 1000);
        waited_ms += PAD_POLL_MS;
    }
    return keys;
}

static unsigned int pollPad()
{
    return pollPadFor(0);
}

/* Text field spanning x = margin..1920-margin. */
static void drawField(int y, int margin, bool focused, const char* text)
{
    Color bg = drawItemBox(margin, y, 1920 - 2 * margin, ROW_H - Z(4), focused, kWhite);
    scene->DrawText((char*)text, face, margin + Z(16), y + ROW_BASE, bg, kBlack);
}

static void drawLoginFormText(const char* title)
{
    Color white = {255, 255, 255};
    Color black = {0, 0, 0};
    drawSkeleton();
    scene->DrawText((char*)title, face, SAFE_X, TITLE_H + Z(64), white, black);
    scene->DrawText((char*)"Network name:", face, SAFE_X, TITLE_H + Z(144), white, black);
    scene->DrawText((char*)"Password:", face, SAFE_X, TITLE_H + Z(304), white, black);
}

/* Login form fields, top to bottom. */
enum { FIELD_NAME, FIELD_PASSWORD, FIELD_REMEMBER, FIELD_SUBMIT, FIELD_COUNT };

static void drawCheckbox(int y, bool focused, bool checked, const char* label)
{
    Color bg = drawItemBox(SAFE_X, y, 1920 - 2 * SAFE_X, ROW_H - Z(4), focused, kWhite);
    int bx = SAFE_X + Z(16), by = y + Z(12), s = Z(36), m = Z(9);
    scene->DrawRectangle(bx, by, s, s, kBlack);
    scene->DrawRectangle(bx + 3, by + 3, s - 6, s - 6, kWhite);
    if(checked)
        scene->DrawRectangle(bx + m, by + m, s - 2 * m, s - 2 * m, kFocus);
    scene->DrawText((char*)label, face, SAFE_X + Z(68), y + ROW_BASE, bg, kBlack);
}

static void drawLoginForm(const int* ys, const int* margins, char** ptrs, int idx, bool remember)
{
    drawLoginFormText(ptrs[FIELD_SUBMIT]);
    for(int i = 0; i < FIELD_COUNT; i++)
    {
        if(i == FIELD_REMEMBER)
        {
            drawCheckbox(ys[i], i == idx, remember,
                         "Remember password (stored in plain text, can be shown again)");
            continue;
        }
        drawField(ys[i], margins[i], i == idx, ptrs[i]);
    }
}

static void drawError(const char* message, bool ild = false)
{
    drawSkeleton();
    drawExclamationMark();
    drawMessage(message, 590);
    if(!ild)
        drawMessage("Press R3 to dump logs", 680);
}

void showErrorDialog(const char* message, bool ild = false);
void gui_show_notification(const char* message);
extern "C" const char* dump_logs(void);

static void doDumpLogs()
{
    const char* err = dump_logs();
    if(!err)
        gui_show_notification("Logs have been dumped to USB");
    else
        showErrorDialog(err, true);
}

void showErrorDialog(const char* message, bool ild)
{
    for(;;)
    {
        drawError(message, ild);
        /* Below the message and the "Press R3" hint (y=650), so that a
           message of several lines stays readable. */
        Color bg = drawItemBox(660, 760, 600, ROW_H - Z(4), true, kWhite);
        scene->DrawText((char*)"OK", face, 960 - textWidth("OK") / 2, 760 + ROW_BASE, bg, kBlack);
        flip();
        unsigned int keys = pollPad();
        if(!ild && (keys & ORBIS_PAD_BUTTON_R3))
            doDumpLogs();
        if((keys & ORBIS_PAD_BUTTON_CROSS))
            return;
    }
}

void convertFromAscii(char* ptr, size_t sz)
{
    size_t l = strlen(ptr);
    unsigned char* p = (unsigned char*)ptr + l;
    uint16_t* q = (uint16_t*)ptr + l;
    char* end = (char*)q;
    *q = *p;
    for(size_t i = 0; i < l; i++)
        *--q = *--p;
    memset(end, 0, ptr+sz-end);
}

void convertToAscii(char* ptr)
{
    const uint16_t* src = (const uint16_t*)ptr;
    unsigned char* dst = (unsigned char*)ptr;
    while((*dst++ = *src++));
}

/* Edits *text (malloc'd, ASCII) on the system keyboard, shown at posy. The
   buffer grows to what the keyboard writes into. False when the keyboard
   is cancelled or the buffer cannot grow. */
static bool imeEdit(char** text, uint32_t maxLength, float posy)
{
    char* buf = (char*)realloc(*text, 4096);
    if(!buf)
        return false;
    *text = buf;
    convertFromAscii(buf, 4096);
    OrbisImeDialogSetting ime_params = {
        .userId = (uint32_t)userID,
        .type = ORBIS_TYPE_BASIC_LATIN,
        .maxTextLength = maxLength,
        .inputTextBuffer = (uint16_t*)buf,
        .posy = posy,
    };
    sceImeDialogInit(&ime_params, 0);
    while(sceImeDialogGetStatus() != 2)
        sceKernelUsleep(100000);
    OrbisDialogResult res;
    memset(&res, 0, sizeof(res));
    sceImeDialogGetResult(&res);
    sceImeDialogForceClose();
    convertToAscii(buf);
    return res.endstatus == ORBIS_DIALOG_OK;
}

extern "C" void gui_preinit(void)
{
    scene = new Scene2D(1920, 1080, 4);
    scene->InitFreeType();
    scene->InitFont(&face, "/app0/font.ttf", FONT_PX);
}

/* The text size chosen with the right stick, in pixels, kept across
   launches. */
#define ZOOM_FILE "/user/home/hamachi/zoom"

static void setTextSize(int px)
{
    fontPx = px;
    FT_Set_Pixel_Sizes(face, 0, px);
}

/* Read once the app has left the sandbox, where /user/home is out of
   reach: before that, the text keeps FONT_PX. */
static void loadTextSize()
{
    int fd = open(ZOOM_FILE, O_RDONLY);
    if(fd < 0)
        return;
    int px = 0;
    if(read(fd, &px, sizeof(px)) == (ssize_t)sizeof(px))
        for(int z : kZoomPx)
            if(z == px)
                setTextSize(px);
    close(fd);
}

/* One size up (dir 1) or down (dir -1) in kZoomPx, saved at once. */
static void zoomStep(int dir)
{
    const int n = sizeof(kZoomPx) / sizeof(kZoomPx[0]);
    int i = 0;
    while(i < n - 1 && kZoomPx[i] != fontPx)
        i++;
    if(i + dir < 0 || i + dir >= n)
        return;
    setTextSize(kZoomPx[i + dir]);
    int fd = open(ZOOM_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if(fd < 0)
        return;
    write(fd, &fontPx, sizeof(fontPx));
    close(fd);
}

extern "C" void trace_log(const char* fmt, ...);

extern "C" void gui_init(void)
{
    /* Nothing can be drawn without it: at least leave a trace. */
    if(!scene->Init(1920*1080*4*2, 2))
        trace_log("gui: video init failed, nothing can be drawn");
    scene->SetActiveFrameBuffer(0);
    scene->FrameBufferClear();
    OrbisUserServiceInitializeParams param;
    param.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&param);
    sceUserServiceGetInitialUser(&userID);
    scePadInit();
    padHandle = scePadOpen(userID, 0, 0, 0);
    loadTextSize();
}

extern "C" void gui_show_error_screen(const char* message)
{
    for(;;)
    {
        drawError(message);
        flip();
        unsigned int keys = pollPad();
        if((keys & ORBIS_PAD_BUTTON_R3))
            doDumpLogs();
    }
}

extern "C" void gui_show_error_dialog(const char* message)
{
    return showErrorDialog(message);
}

extern "C" void gui_show_notification(const char* message)
{
    for(;;)
    {
        drawSkeleton();
        drawMessage(message);
        /* Below the message, which may span several lines (same placement
           as showErrorDialog). */
        Color bg = drawItemBox(660, 760, 600, ROW_H - Z(4), true, kWhite);
        scene->DrawText((char*)"OK", face, 960 - textWidth("OK") / 2, 760 + ROW_BASE, bg, kBlack);
        flip();
        unsigned int keys = pollPad();
        if((keys & ORBIS_PAD_BUTTON_CROSS))
            return;
    }
}

extern "C" void gui_show_status_message(const char* message)
{
    drawSkeleton();
    drawMessage(message);
    flip();
}

extern "C" char* netpass_get(const char* net);

/* The password saved for the network, if any. */
static void showSavedPassword(const struct hm_network* net)
{
    char* pass = netpass_get(net->id);
    size_t len = strlen(net->name) + (pass ? strlen(pass) : 0) + 256;
    char* msg = (char*)malloc(len);
    if(msg)
    {
        if(pass)
            snprintf(msg, len, "Network: %s\n\nPassword: %s", net->name, pass);
        else
            snprintf(msg, len, "No password saved for %s.\n\n"
                               "Passwords are remembered when a network is created\n"
                               "or joined from this app.", net->name);
        gui_show_notification(msg);
        free(msg);
    }
    free(pass);
}

/* Options of the selected network, over the dimmed list. Up/Down choose,
   Cross validates, Circle (or OPTIONS) goes back. Returns the chosen
   action, or 0 when the menu is closed. */
static int networkMenu(const struct hm_list* list, const Row* rows, int nrows, int cur, int peer)
{
    enum { SHOW_PASSWORD = -1 };
    const struct hm_network* net = &list->nets[cur];
    const struct
    {
        const char* label;
        int action;
    } items[] = {
        {net->online ? "Disconnect" : "Connect", GUI_TOGGLE_ONLINE},
        {"Show password", SHOW_PASSWORD},
        {"Leave network", GUI_LEAVE},
    };
    const int nitems = sizeof(items) / sizeof(items[0]);
    /* Top and bottom on row boundaries, so that no row of the list shows
       half cut around the panel. */
    const int pw = Z(960), px = 960 - pw / 2, py = LIST_TOP + 2 * ROW_H, ph = 7 * ROW_H;
    Color dusk = {20, 20, 35};
    Color red = {200, 30, 30};
    int sel = 0;
    for(;;)
    {
        scene->SetTint(dusk, 55);
        drawNetworkList(list, rows, nrows, cur, peer);
        scene->SetTint(dusk, 0);
        scene->DrawRectangle(px, py, pw, ph, kTitleBlue);
        scene->DrawRectangle(px + 3, py + Z(80), pw - 6, ph - Z(80) - 3, kWhite);
        drawTextFit(net->name, px + Z(32), py + Z(54), pw - Z(64), kTitleBlue, kWhite);
        for(int i = 0; i < nitems; i++)
        {
            int y = py + Z(104) + i * Z(76);
            Color bg = drawItemBox(px + Z(32), y, pw - Z(64), ROW_H - Z(4), i == sel, kWhite);
            scene->DrawText((char*)items[i].label, face, px + Z(56), y + ROW_BASE, bg, items[i].action == GUI_LEAVE ? red : kBlack);
        }
        int x = drawHint(px + Z(32), py + ph - Z(66), GLYPH_CROSS, "Select", kWhite);
        drawHint(x, py + ph - Z(66), GLYPH_CIRCLE, "Back", kWhite);
        flip();
        unsigned int keys = pollPad();
        if((keys & ORBIS_PAD_BUTTON_UP))
        {
            if(sel > 0)
                sel--;
        }
        else if((keys & ORBIS_PAD_BUTTON_DOWN))
        {
            if(sel < nitems - 1)
                sel++;
        }
        else if((keys & ORBIS_PAD_BUTTON_CROSS))
        {
            /* Showing the password comes back to this menu. */
            if(items[sel].action == SHOW_PASSWORD)
            {
                showSavedPassword(net);
                continue;
            }
            return items[sel].action;
        }
        else if((keys & (ORBIS_PAD_BUTTON_CIRCLE | ORBIS_PAD_BUTTON_OPTIONS)))
            return 0;
    }
}

/* Keys that act the same with or without networks. Returns the action, or
   0 for any other key. R3 (dump the logs) and the right stick (zoom) act
   without leaving the screen. */
static int listCommonKey(unsigned int keys)
{
    if((keys & ORBIS_PAD_BUTTON_TRIANGLE))
        return GUI_CREATE;
    if((keys & ORBIS_PAD_BUTTON_SQUARE))
        return GUI_JOIN;
    if((keys & ORBIS_PAD_BUTTON_L1))
        return GUI_RESTART_DAEMON;
    if((keys & ORBIS_PAD_BUTTON_R1))
        return GUI_STOP_DAEMON;
    if((keys & ORBIS_PAD_BUTTON_R2))
        return GUI_SET_NICK;
    if((keys & ORBIS_PAD_BUTTON_R3))
        doDumpLogs();
    if((keys & (PAD_RSTICK_UP | PAD_RSTICK_DOWN)))
        zoomStep((keys & PAD_RSTICK_UP) ? 1 : -1);
    return 0;
}

/* The caller fetches the list when GUI_REFRESH is returned, so that the
   member states stay current and the networks show up once a restarted
   engine has re-synced its memberships. A fetch is not free: it runs the
   hamachi CLI in this process, and the daemon saves its configuration
   after each command. So the list is fetched every 3 s while the app is
   in use, every 30 s after a minute without a key press, and not at all
   while the app is in the background (a game has the focus); it is
   fetched at once when the app comes back. */
#define REFRESH_ACTIVE_MS 3000
#define REFRESH_IDLE_MS 30000
#define IDLE_AFTER_MS 60000
#define BACKGROUND_CHECK_MS 1000

/* SceSystemServiceStatus: int eventNum, then bool isSystemUiOverlaid,
   bool isInBackgroundExecution, ... */
extern "C" int sceSystemServiceGetStatus(void* status);

/* A key press shows that the app has the focus: if the status said
   otherwise at that moment, it is not trusted any more. */
static bool backgroundStatusTrusted = true;

static bool appInBackground()
{
    if(!backgroundStatusTrusted)
        return false;
    unsigned char status[256];
    memset(status, 0, sizeof(status));
    return sceSystemServiceGetStatus(status) == 0 && status[5];
}

static unsigned int idleMs; /* since the last key press */

/* A key press, or 0 when the list is due to be fetched again. */
static unsigned int waitKeyOrRefresh()
{
    bool wasInBackground = false;
    for(;;)
    {
        bool background = appInBackground();
        unsigned int wait = background ? BACKGROUND_CHECK_MS
                          : idleMs >= IDLE_AFTER_MS ? REFRESH_IDLE_MS : REFRESH_ACTIVE_MS;
        if(wasInBackground && !background)
        {
            idleMs = 0; /* back in front: show the current state now */
            return 0;
        }
        wasInBackground = background;
        unsigned int keys = pollPadFor(wait);
        if(keys)
        {
            if(appInBackground())
                backgroundStatusTrusted = false;
            idleMs = 0;
            return keys;
        }
        if(idleMs < IDLE_AFTER_MS)
            idleMs += wait;
        if(!background && !appInBackground())
            return 0;
    }
}

/* Selected member, kept between refreshes: its network and client id;
   empty while a network itself is selected. */
static char peerNet[sizeof(((struct hm_network*)0)->id)];
static char peerId[sizeof(((struct hm_peer*)0)->id)];

static void rememberPeer(const struct hm_network* net, int peer)
{
    snprintf(peerNet, sizeof(peerNet), "%s", peer >= 0 ? net->id : "");
    snprintf(peerId, sizeof(peerId), "%s", peer >= 0 ? net->peers[peer].id : "");
}

/* Index of the remembered member in net, -1 if it is not there (other
   network, member gone, network folded). */
static int selectedPeer(const struct hm_network* net)
{
    if(!peerId[0] || strcmp(peerNet, net->id) || isFolded(net))
        return -1;
    for(int i = 0; i < net->npeers; i++)
        if(!strcmp(net->peers[i].id, peerId))
            return i;
    return -1;
}

extern "C" void gui_show_network_list(const struct hm_list* list, int* cur_net, int* action)
{
    *action = 0;
    if(!list->count)
    {
        while(!*action)
        {
            drawSkeleton();
            drawIdentity();
            drawMessage("You're not in any networks");
            drawNetworkListToolbox(TOOLBOX_EMPTY);
            flip();
            unsigned int keys = waitKeyOrRefresh();
            if(!keys || (keys & ORBIS_PAD_BUTTON_CROSS))
                *action = GUI_REFRESH;
            else
                *action = listCommonKey(keys);
        }
        return;
    }
    if(*cur_net >= list->count)
        *cur_net = list->count - 1;
    Row* rows = (Row*)malloc(sizeof(Row) * rowCount(list));
    if(!rows)
    {
        sceKernelUsleep(REFRESH_ACTIVE_MS * 1000);
        *action = GUI_REFRESH;
        return;
    }
    int nrows = buildRows(list, rows);
    const struct hm_network* net = &list->nets[*cur_net];
    int peer = selectedPeer(net);
    while(!*action)
    {
        followSelection(rows, nrows, *cur_net, peer);
        drawNetworkList(list, rows, nrows, *cur_net, peer);
        flip();
        unsigned int keys = waitKeyOrRefresh();
        if(!keys)
            *action = GUI_REFRESH;
        else if((keys & ORBIS_PAD_BUTTON_UP))
        {
            /* Among the members, Up and Down go round. */
            if(peer >= 0)
                peer = (peer + net->npeers - 1) % net->npeers;
            else if(*cur_net > 0)
                net = &list->nets[--*cur_net];
        }
        else if((keys & ORBIS_PAD_BUTTON_DOWN))
        {
            if(peer >= 0)
                peer = (peer + 1) % net->npeers;
            else if(*cur_net + 1 < list->count)
                net = &list->nets[++*cur_net];
        }
        else if(peer >= 0 && (keys & (ORBIS_PAD_BUTTON_RIGHT | PAD_RSTICK_RIGHT)))
        {
            /* Among the members, Right goes to those of the next network
               that has some, going round, and unfolds it. */
            int next = nextWithMembers(list, *cur_net);
            if(next != *cur_net)
            {
                *cur_net = next;
                net = &list->nets[next];
                if(isFolded(net))
                {
                    setFolded(net, false);
                    nrows = buildRows(list, rows);
                }
                peer = 0;
            }
        }
        else if((keys & (ORBIS_PAD_BUTTON_CROSS | ORBIS_PAD_BUTTON_RIGHT | PAD_RSTICK_RIGHT)))
        {
            /* As in a tree view: Right unfolds the network, then goes into
               its members; Cross goes straight into them. The right stick
               pushed right acts as Right. */
            if(peer >= 0)
                ;
            else if(isFolded(net))
            {
                setFolded(net, false);
                nrows = buildRows(list, rows);
                if((keys & ORBIS_PAD_BUTTON_CROSS) && net->npeers)
                    peer = 0;
            }
            else if(net->npeers)
                peer = 0;
        }
        else if((keys & ORBIS_PAD_BUTTON_LEFT))
        {
            /* Left goes back to the network, then folds it. */
            if(peer >= 0)
                peer = -1;
            else if(!isFolded(net))
            {
                setFolded(net, true);
                nrows = buildRows(list, rows);
            }
        }
        else if((keys & ORBIS_PAD_BUTTON_CIRCLE))
            peer = -1;
        else if((keys & ORBIS_PAD_BUTTON_OPTIONS))
            *action = networkMenu(list, rows, nrows, *cur_net, peer);
        else
            *action = listCommonKey(keys);
    }
    rememberPeer(net, peer);
    free(rows);
}

extern "C" int gui_show_question(const char* msg)
{
    int choice = 0;
    for(;;)
    {
        drawSkeleton();
        drawMessage(msg);
        Color cancelBg = drawItemBox(420, 620, 520, ROW_H - Z(4), choice == 0, kWhite);
        Color okBg = drawItemBox(980, 620, 520, ROW_H - Z(4), choice == 1, kWhite);
        scene->DrawText((char*)"Cancel", face, 680 - textWidth("Cancel") / 2, 620 + ROW_BASE, cancelBg, kBlack);
        scene->DrawText((char*)"OK", face, 1240 - textWidth("OK") / 2, 620 + ROW_BASE, okBg, kBlack);
        flip();
        unsigned int keys = pollPad();
        if((keys & ORBIS_PAD_BUTTON_RIGHT))
            choice = 1;
        else if((keys & ORBIS_PAD_BUTTON_LEFT))
            choice = 0;
        else if((keys & ORBIS_PAD_BUTTON_CIRCLE))
            return 0;
        else if((keys & ORBIS_PAD_BUTTON_CROSS))
            return choice;
    }
}

/* Create / join form. *remember tells whether the user ticked "Remember
   password". Cross on a text field opens the keyboard and, once the text
   is validated, moves to the next field; it stops on the checkbox, where
   Cross toggles it, and the submit button sends the form. */
extern "C" void gui_login(const char* form_name, char** login, char** password, int* remember)
{
    char* ptrs[FIELD_COUNT] = {(char*)malloc(1), (char*)malloc(1), 0, (char*)form_name};
    ptrs[FIELD_NAME][0] = ptrs[FIELD_PASSWORD][0] = 0;
    const int ys[FIELD_COUNT] = {TITLE_H + Z(168), TITLE_H + Z(328), TITLE_H + Z(424), TITLE_H + Z(520)};
    const int margins[FIELD_COUNT] = {SAFE_X, SAFE_X, SAFE_X, 660};
    int idx = FIELD_NAME;
    bool checked = false;
    for(;;)
    {
        drawLoginForm(ys, margins, ptrs, idx, checked);
        flip();
        unsigned int pad = pollPad();
        if((pad & ORBIS_PAD_BUTTON_UP))
        {
            if(idx > 0)
                idx--;
        }
        else if((pad & ORBIS_PAD_BUTTON_DOWN))
        {
            if(idx < FIELD_COUNT - 1)
                idx++;
        }
        else if((pad & ORBIS_PAD_BUTTON_CIRCLE))
        {
            free(ptrs[FIELD_NAME]);
            free(ptrs[FIELD_PASSWORD]);
            *login = *password = 0;
            *remember = 0;
            return;
        }
        else if((pad & ORBIS_PAD_BUTTON_CROSS))
        {
            if(idx == FIELD_SUBMIT)
            {
                *login = ptrs[FIELD_NAME];
                *password = ptrs[FIELD_PASSWORD];
                *remember = checked;
                return;
            }
            if(idx == FIELD_REMEMBER)
            {
                checked = !checked;
                continue;
            }
            /* Text fields: keyboard, then on to the next field until the
               checkbox is reached. */
            while(idx == FIELD_NAME || idx == FIELD_PASSWORD)
            {
                if(!imeEdit(&ptrs[idx], 2047, (float)ys[idx]))
                    break;
                idx++;
                drawLoginForm(ys, margins, ptrs, idx, checked);
                flip();
            }
        }
    }
}

extern "C" char* gui_ask_text(const char* title, const char* initial, int max_len)
{
    char* text = strdup(initial ? initial : "");
    if(!text)
        return 0;
    drawSkeleton();
    scene->DrawText((char*)title, face, SAFE_X, TITLE_H + Z(64), kWhite, kBlack);
    flip();
    if(!imeEdit(&text, max_len, TITLE_H + Z(168)) || !text[0])
    {
        free(text);
        return 0;
    }
    return text;
}
