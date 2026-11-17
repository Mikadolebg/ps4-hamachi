/* Remembers, when the user ticks "Remember password" in the create / join
   form, the password of a network so that it can be shown again: hamachid
   only sends passwords to the server, there is no command to read one back.
   The password is forgotten when the network is left or deleted from the
   app, or created / joined again without the box ticked.

   File: one "<network id>\t<password>\n" line per network, in plain text,
   in the app's private directory. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef NETPASS_FILE
#define NETPASS_FILE "/user/home/hamachi/net_passwords"
#endif
#define NETPASS_TMP NETPASS_FILE ".tmp"
#define NETPASS_MAX_FILE 65536

/* Whole file as a NUL-terminated string ("" if absent), or NULL on error. */
static char* read_all(void)
{
    FILE* f = fopen(NETPASS_FILE, "rb");
    if(!f)
        return calloc(1, 1);
    char* buf = malloc(NETPASS_MAX_FILE + 1);
    size_t n = buf ? fread(buf, 1, NETPASS_MAX_FILE, f) : 0;
    fclose(f);
    if(buf)
        buf[n] = 0;
    return buf;
}

/* Whether LINE (LEN bytes, no newline) is the entry of network NET. */
static int is_entry_of(const char* line, size_t len, const char* net)
{
    size_t netlen = strlen(net);
    return len > netlen && line[netlen] == '\t' && !memcmp(line, net, netlen);
}

/* Rewrites the file without the line of NET, then adds "NET\tPASS" when
   PASS is not NULL. */
static void rewrite(const char* net, const char* pass)
{
    char* old = read_all();
    if(!old)
        return;
    FILE* f = fopen(NETPASS_TMP, "wb");
    if(!f)
    {
        free(old);
        return;
    }
    for(char* line = old; *line;)
    {
        char* end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);
        if(!is_entry_of(line, len, net))
            fprintf(f, "%.*s\n", (int)len, line);
        line += len + (end ? 1 : 0);
    }
    if(pass)
        fprintf(f, "%s\t%s\n", net, pass);
    free(old);
    if(fclose(f) == 0)
        rename(NETPASS_TMP, NETPASS_FILE);
    else
        remove(NETPASS_TMP);
}

static int valid_field(const char* s)
{
    return s && *s && !strpbrk(s, "\t\n");
}

void netpass_set(const char* net, const char* pass)
{
    if(valid_field(net) && valid_field(pass))
        rewrite(net, pass);
}

void netpass_remove(const char* net)
{
    if(valid_field(net))
        rewrite(net, NULL);
}

/* Password saved for NET (to free), or NULL. */
char* netpass_get(const char* net)
{
    if(!valid_field(net))
        return NULL;
    char* all = read_all();
    if(!all)
        return NULL;
    char* ans = NULL;
    size_t netlen = strlen(net);
    for(char* line = all; *line && !ans;)
    {
        char* end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);
        if(is_entry_of(line, len, net))
        {
            size_t plen = len - netlen - 1;
            ans = malloc(plen + 1);
            if(ans)
            {
                memcpy(ans, line + netlen + 1, plen);
                ans[plen] = 0;
            }
        }
        line += len + (end ? 1 : 0);
    }
    free(all);
    return ans;
}
