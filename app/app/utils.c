#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <ctype.h>
#include "netlist.h"

int my_popen(void** but, size_t* sz, int argc, ...);

char* error_string(void* data, size_t sz)
{
    if(sz >= 5 && !memcmp(((char*)data) + sz - 5, ". ok\n", 5))
    {
        free(data);
        return 0;
    }
    char* text = realloc(data, sz + 1);
    if(!text)
    {
        /* Keep reporting an error, but never write through NULL. */
        free(data);
        return strdup("out of memory");
    }
    text[sz] = 0;
    return text;
}

int errcmp(const char* err, const char* needle)
{
    size_t sz1 = strlen(err);
    size_t sz2 = strlen(needle);
    return !(sz2 <= sz1 && !strcmp(err + sz1 - sz2, needle));
}

/* Copies src[0, n) into dst without the blanks around it, truncated to fit. */
static void copy_trimmed(char* dst, size_t dsz, const char* src, size_t n)
{
    while(n && *src == ' ')
    {
        src++;
        n--;
    }
    while(n && src[n - 1] == ' ')
        n--;
    if(n >= dsz)
    {
        n = dsz - 1;
        while(n && (src[n] & 0xc0) == 0x80) /* not inside a UTF-8 character */
            n--;
    }
    memcpy(dst, src, n);
    dst[n] = 0;
}

static int contains(const char* s, size_t n, const char* word)
{
    size_t w = strlen(word);
    for(size_t i = 0; i + w <= n; i++)
        if(!memcmp(s + i, word, w))
            return 1;
    return 0;
}

/* Network line: " * [id]  name  capacity: 1/5, ...", with ' ' instead of
   '*' when this console is offline in the network. */
static int is_network_line(const char* l, size_t n)
{
    return n >= 5 && l[0] == ' ' && l[2] == ' ' && l[3] == '[' && memchr(l + 4, ']', n - 4);
}

/* Member line: "     * 090-123-456  nickname  25.1.2.3 ...". The client id
   tells it apart from the notes hamachid prints under a network ("Member
   limit exceeded..."), which are indented too. */
static int is_peer_line(const char* l, size_t n)
{
    if(n < 18 || memcmp(l, "     ", 5) || l[6] != ' ')
        return 0;
    for(int i = 0; i < 11; i++)
        if((i == 3 || i == 7) ? l[7 + i] != '-' : !isdigit((unsigned char)l[7 + i]))
            return 0;
    return 1;
}

static void parse_network(const char* l, size_t n, struct hm_network* net)
{
    const char* close = memchr(l + 4, ']', n - 4);
    const char* rest = close + 1;
    size_t rest_n = (size_t)(l + n - rest);
    size_t name_n = rest_n;
    for(size_t i = 0; i + 11 <= rest_n; i++)
        if(!memcmp(rest + i, "  capacity:", 11))
        {
            name_n = i;
            break;
        }
    net->online = (l[1] == '*');
    copy_trimmed(net->id, sizeof(net->id), l + 4, (size_t)(close - (l + 4)));
    copy_trimmed(net->name, sizeof(net->name), rest, name_n);
    if(!net->name[0])
        memcpy(net->name, net->id, sizeof(net->name));
}

/* Columns of a member line, from hamachid's format: "     %c %-12.12s"
   (status, client id), "  %-25.25s" (nickname), "  %-16.16s" (VPN IPv4),
   then optional fields, among them the link type. */
static void parse_peer(const char* l, size_t n, struct hm_peer* p)
{
    static const char* const links[] = {"direct", "via relay", "via server"};
    p->status = l[5];
    copy_trimmed(p->id, sizeof(p->id), l + 7, 11);
    if(n > 21)
        copy_trimmed(p->nick, sizeof(p->nick), l + 21, (n < 46 ? n : 46) - 21);
    if(n > 48 && isdigit((unsigned char)l[48]))
    {
        size_t e = 48;
        while(e < n && e < 64 && l[e] != ' ')
            e++;
        copy_trimmed(p->ip, sizeof(p->ip), l + 48, e - 48);
    }
    for(size_t i = 0; n > 64 && i < sizeof(links) / sizeof(links[0]); i++)
        if(contains(l + 64, n - 64, links[i]))
        {
            strcpy(p->link, links[i]);
            break;
        }
}

/* Calls fn on each line of text (ended by '\n', a NUL or the end). */
static void for_each_line(const char* text, size_t size, void (*fn)(const char*, size_t, void*), void* ctx)
{
    size_t start = 0;
    for(size_t i = 0; i <= size; i++)
        if(i == size || text[i] == '\n' || text[i] == 0)
        {
            fn(text + start, i - start, ctx);
            start = i + 1;
        }
}

struct parse_state
{
    struct hm_list* list; /* NULL while counting */
    int nnets;
    int npeers;
};

static void parse_line(const char* l, size_t n, void* ctx)
{
    struct parse_state* st = ctx;
    if(is_network_line(l, n))
    {
        if(st->list)
        {
            struct hm_network* net = &st->list->nets[st->nnets];
            parse_network(l, n, net);
            net->peers = st->list->peers + st->npeers;
        }
        st->nnets++;
    }
    else if(st->nnets && is_peer_line(l, n))
    {
        if(st->list)
        {
            struct hm_network* net = &st->list->nets[st->nnets - 1];
            parse_peer(l, n, &net->peers[net->npeers++]);
        }
        st->npeers++;
    }
}

struct hm_list* hm_list_parse(const char* text, size_t size)
{
    struct parse_state st = {0, 0, 0};
    for_each_line(text, size, parse_line, &st);
    struct hm_list* list = calloc(1, sizeof(*list));
    if(!list)
        return 0;
    list->nets = calloc(st.nnets ? st.nnets : 1, sizeof(*list->nets));
    list->peers = calloc(st.npeers ? st.npeers : 1, sizeof(*list->peers));
    if(!list->nets || !list->peers)
    {
        hm_list_free(list);
        return 0;
    }
    list->count = st.nnets;
    st.list = list;
    st.nnets = st.npeers = 0;
    for_each_line(text, size, parse_line, &st);
    return list;
}

struct hm_list* hm_list_fetch(void)
{
    void* raw = 0;
    size_t sz = 0;
    my_popen(&raw, &sz, 2, "hamachi", "list");
    struct hm_list* list = hm_list_parse(raw ? (const char*)raw : "", raw ? sz : 0);
    free(raw);
    return list;
}

void hm_list_free(struct hm_list* list)
{
    if(!list)
        return;
    free(list->nets);
    free(list->peers);
    free(list);
}

int hm_online_peers(const struct hm_network* net)
{
    int n = 0;
    for(int i = 0; i < net->npeers; i++)
        if(net->peers[i].status == PEER_CONNECTED || net->peers[i].status == PEER_NO_TUNNEL
           || net->peers[i].status == PEER_ERROR)
            n++;
    return n;
}

/* Value of the status line "<label> <value>", NULL when l is another line. */
static const char* status_value(const char* l, size_t n, const char* label, size_t* vn)
{
    size_t ln = strlen(label);
    if(n < ln || memcmp(l, label, ln))
        return 0;
    *vn = n - ln;
    return l + ln;
}

/* Lines of hamachid's status: "  client id  : %s", "  address    : "
   followed by the IPv4 and IPv6 addresses, "  nickname   : %s". */
static void parse_identity_line(const char* l, size_t n, void* ctx)
{
    struct hm_identity* me = ctx;
    const char* v;
    size_t vn;
    if((v = status_value(l, n, "  nickname   :", &vn)))
        copy_trimmed(me->nick, sizeof(me->nick), v, vn);
    else if((v = status_value(l, n, "  client id  :", &vn)))
        copy_trimmed(me->id, sizeof(me->id), v, vn);
    else if((v = status_value(l, n, "  address    :", &vn)))
    {
        while(vn && *v == ' ')
        {
            v++;
            vn--;
        }
        const char* end = memchr(v, ' ', vn);
        copy_trimmed(me->address, sizeof(me->address), v, end ? (size_t)(end - v) : vn);
    }
}

void hm_identity_parse(const char* text, size_t size, struct hm_identity* me)
{
    memset(me, 0, sizeof(*me));
    for_each_line(text, size, parse_identity_line, me);
}

void hm_identity_fetch(struct hm_identity* me)
{
    void* raw = 0;
    size_t sz = 0;
    my_popen(&raw, &sz, 1, "hamachi");
    hm_identity_parse(raw ? (const char*)raw : "", raw ? sz : 0, me);
    free(raw);
}
