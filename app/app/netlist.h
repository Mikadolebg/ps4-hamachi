#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Member status: the character hamachid prints in front of each member of
   `hamachi list`. */
#define PEER_CONNECTED '*' /* online, tunnel up */
#define PEER_NO_TUNNEL 'x' /* online, tunnel not up (yet) */
#define PEER_OFFLINE   ' '
#define PEER_ERROR     '!' /* address conflict, unusable address... */
#define PEER_UNKNOWN   '?'

struct hm_peer
{
    char status;
    char id[16];    /* client id, xxx-xxx-xxx */
    char nick[32];
    char ip[24];    /* VPN IPv4 address, empty when not known */
    char link[16];  /* "direct", "via relay", "via server" or empty */
};

struct hm_network
{
    char id[128];   /* what the hamachi commands take */
    char name[128]; /* shown to the user; the id when it has no name */
    int online;     /* this console is online in the network */
    int npeers;
    struct hm_peer* peers;
};

struct hm_list
{
    int count;
    struct hm_network* nets;
    struct hm_peer* peers; /* storage of every member; nets[i].peers points into it */
};

/* Parses the output of `hamachi list` (size bytes, not NUL-terminated).
   Returns NULL when out of memory. */
struct hm_list* hm_list_parse(const char* text, size_t size);
/* Runs `hamachi list` and parses it. NULL only when out of memory. */
struct hm_list* hm_list_fetch(void);
void hm_list_free(struct hm_list* list);
/* Members online in the network (connected, connecting or in error). */
int hm_online_peers(const struct hm_network* net);

/* This console, as `hamachi` without a command shows it. Empty strings
   until the engine has logged in. */
struct hm_identity
{
    char nick[64];
    char id[16];      /* client id, xxx-xxx-xxx */
    char address[24]; /* VPN IPv4 address */
};

/* Parses the status that `hamachi` prints (size bytes, not NUL-terminated).
   Fields it does not find are left empty. */
void hm_identity_parse(const char* text, size_t size, struct hm_identity* me);
/* Runs `hamachi` and parses its status. */
void hm_identity_fetch(struct hm_identity* me);

#ifdef __cplusplus
}
#endif
