/* Host tests for app/app/utils.c (Linux/WSL):
     gcc -g -O1 -fsanitize=address,undefined -o /tmp/tu app/tests/test_utils.c && /tmp/tu
   AddressSanitizer reports any leak of the raw command output and any read
   past its end. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../app/utils.c"

static const char* scripted_output;
static size_t scripted_size;

/* Same contract as the app's my_popen(): hands over a malloc'd buffer that
   is not NUL-terminated. Signature as declared by utils.c. */
int my_popen(void** buf, size_t* sz, int argc, ...)
{
    (void)argc;
    *sz = scripted_size;
    *buf = 0;
    if(scripted_size)
    {
        *buf = malloc(scripted_size);
        if(!*buf)
            abort();
        memcpy(*buf, scripted_output, scripted_size);
    }
    return 0;
}

#define CHECK(condition) do { \
    if(!(condition)) { \
        fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while(0)

static struct hm_list* run(const char* output, size_t size)
{
    scripted_output = output;
    scripted_size = size;
    return hm_list_fetch();
}

/* A member line laid out with hamachid's own format strings. */
static void peer_line(char* out, size_t osz, char status, const char* id, const char* nick,
                      const char* ip, const char* link)
{
    int n = snprintf(out, osz, "     %c %-12.12s", status, id);
    if(nick)
        n += snprintf(out + n, osz - n, "  %-25.25s", nick);
    if(ip)
        n += snprintf(out + n, osz - n, "  %-16.16s  alias: %-16.16s  %-40.40s  ", ip, "not set",
                      "2620:9b::190a:40c");
    if(link)
        n += snprintf(out + n, osz - n, "  %-10.10s  %s", link, "192.168.0.10:32976");
    snprintf(out + n, osz - n, "\n");
}

static int test_list_parse(void)
{
    struct hm_list* l;

    l = run("", 0);                                          /* empty answer */
    CHECK(l && l->count == 0);
    hm_list_free(l);

    const char none[] = "You have no networks.\n";
    l = run(none, sizeof(none) - 1);
    CHECK(l && l->count == 0);
    hm_list_free(l);

    const char no_nl[] = " * [111-222-333]";
    l = run(no_nl, sizeof(no_nl) - 1);                       /* no final \n, no name */
    CHECK(l && l->count == 1 && !strcmp(l->nets[0].id, "111-222-333"));
    CHECK(!strcmp(l->nets[0].name, "111-222-333") && l->nets[0].online && l->nets[0].npeers == 0);
    hm_list_free(l);

    const char truncated[] = " * [444-555";
    l = run(truncated, sizeof(truncated) - 1);               /* no ']' */
    CHECK(l && l->count == 0);
    hm_list_free(l);

    char text[4096];
    char line[512];
    int n = snprintf(text, sizeof(text), " * [Ma-Team]  capacity: 5/5, subscription type: Free, owner: hakim\n");
    peer_line(line, sizeof(line), '*', "090-123-456", "PC-Hakim", "25.10.4.12", "direct");
    n += snprintf(text + n, sizeof(text) - n, "%s", line);
    peer_line(line, sizeof(line), '*', "090-123-457", "Lucas PS4", "25.10.4.20", "via relay");
    n += snprintf(text + n, sizeof(text) - n, "%s", line);
    peer_line(line, sizeof(line), 'x', "090-123-458", "Theo", "25.10.4.31", 0);
    n += snprintf(text + n, sizeof(text) - n, "%s", line);
    peer_line(line, sizeof(line), ' ', "090-123-459", "a-nickname-longer-than-25-chars", "25.10.4.40", 0);
    n += snprintf(text + n, sizeof(text) - n, "%s", line);
    peer_line(line, sizeof(line), '?', "090-123-460", 0, 0, 0);
    n += snprintf(text + n, sizeof(text) - n, "%s", line);
    n += snprintf(text + n, sizeof(text) - n, "  Member limit exceeded. Contact network owner.\n"
                                              "       You are approaching your member limit.\n");
    n += snprintf(text + n, sizeof(text) - n, "   [222-333-444]  Friends  capacity: 1/3, subscription type: Free\n");
    peer_line(line, sizeof(line), ' ', "090-555-666", "Sam", "25.88.1.2", 0);
    n += snprintf(text + n, sizeof(text) - n, "%s", line);

    l = run(text, (size_t)n);
    CHECK(l && l->count == 2);
    const struct hm_network* a = &l->nets[0];
    const struct hm_network* b = &l->nets[1];
    CHECK(!strcmp(a->id, "Ma-Team") && !strcmp(a->name, "Ma-Team") && a->online);
    CHECK(a->npeers == 5 && hm_online_peers(a) == 3);        /* the notes are not members */
    CHECK(a->peers[0].status == PEER_CONNECTED && !strcmp(a->peers[0].id, "090-123-456"));
    CHECK(!strcmp(a->peers[0].nick, "PC-Hakim") && !strcmp(a->peers[0].ip, "25.10.4.12"));
    CHECK(!strcmp(a->peers[0].link, "direct"));
    CHECK(!strcmp(a->peers[1].nick, "Lucas PS4") && !strcmp(a->peers[1].link, "via relay"));
    CHECK(a->peers[2].status == PEER_NO_TUNNEL && !a->peers[2].link[0] && !strcmp(a->peers[2].ip, "25.10.4.31"));
    CHECK(a->peers[3].status == PEER_OFFLINE && !strcmp(a->peers[3].nick, "a-nickname-longer-than-25"));
    CHECK(a->peers[4].status == PEER_UNKNOWN && !a->peers[4].nick[0] && !a->peers[4].ip[0]);
    CHECK(!strcmp(b->id, "222-333-444") && !strcmp(b->name, "Friends") && !b->online);
    CHECK(b->npeers == 1 && hm_online_peers(b) == 0 && !strcmp(b->peers[0].nick, "Sam"));
    hm_list_free(l);

    const char orphan[] = "     * 090-123-456  before any network\n * [n1]\n";
    l = run(orphan, sizeof(orphan) - 1);                     /* member line before a network */
    CHECK(l && l->count == 1 && l->nets[0].npeers == 0);
    hm_list_free(l);

    const char embedded_nul[] = " * [x1]\0garbage * [no]\n * [y2]\n";
    l = run(embedded_nul, sizeof(embedded_nul) - 1);         /* early NUL */
    CHECK(l && l->count == 2 && !strcmp(l->nets[0].id, "x1") && !strcmp(l->nets[1].id, "y2"));
    hm_list_free(l);
    return 0;
}

static int test_error_string(void)
{
    const char ok[] = "Logging in .......... ok\n";
    void* buf = malloc(sizeof(ok) - 1);
    memcpy(buf, ok, sizeof(ok) - 1);
    CHECK(error_string(buf, sizeof(ok) - 1) == 0);           /* buffer freed */

    const char bad[] = "Logging in .......... failed";
    buf = malloc(sizeof(bad) - 1);
    memcpy(buf, bad, sizeof(bad) - 1);
    char* err = error_string(buf, sizeof(bad) - 1);
    CHECK(err && !strcmp(err, bad));
    free(err);
    return 0;
}

/* hamachid's status, laid out with its own format strings. */
static int test_identity_parse(void)
{
    const char status[] =
        "  version    : 2.1.0.203\n"
        "  pid        : 1234\n"
        "  status     : logged in\n"
        "  client id  : 090-123-400\n"
        "  address    : 25.1.2.5    2620:9b::1901:205\n"
        "  nickname   : My PS4  \n"
        "  lmi account: -\n";
    struct hm_identity me;
    scripted_output = status;
    scripted_size = sizeof(status) - 1;
    hm_identity_fetch(&me);
    CHECK(!strcmp(me.nick, "My PS4"));                        /* inner space kept */
    CHECK(!strcmp(me.id, "090-123-400"));
    CHECK(!strcmp(me.address, "25.1.2.5"));                  /* IPv6 left out */

    const char offline[] = "  status     : offline\n  nickname   : ";
    hm_identity_parse(offline, sizeof(offline) - 1, &me);     /* not logged in */
    CHECK(!me.id[0] && !me.address[0] && !me.nick[0]);

    char longnick[200];
    memset(longnick, 'n', sizeof(longnick));
    memcpy(longnick, "  nickname   : ", 15);
    hm_identity_parse(longnick, sizeof(longnick), &me);       /* no '\n', too long */
    CHECK(strlen(me.nick) == sizeof(me.nick) - 1);
    for(size_t i = 15; i + 1 < sizeof(longnick); i += 2)
        memcpy(longnick + i, "\xc3\xa9", 2);                  /* two bytes a letter: cut between two */
    hm_identity_parse(longnick, sizeof(longnick), &me);
    CHECK(strlen(me.nick) == sizeof(me.nick) - 2);

    scripted_size = 0;
    hm_identity_fetch(&me);                                   /* empty answer */
    CHECK(!me.id[0]);
    return 0;
}

int main(void)
{
    if(test_list_parse())
        return 1;
    if(test_identity_parse())
        return 1;
    if(test_error_string())
        return 1;
    puts("test_utils: OK");
    return 0;
}
