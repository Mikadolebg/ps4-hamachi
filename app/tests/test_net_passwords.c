/* Host test for app/app/net_passwords.c:
     gcc -g -O1 -fsanitize=address,undefined -DNETPASS_FILE='"/tmp/tnp"' \
         -o /tmp/tnp_test app/tests/test_net_passwords.c && /tmp/tnp_test */
#include "../app/net_passwords.c"
#include <assert.h>
#include <stdio.h>

static void expect(const char* net, const char* want)
{
    char* got = netpass_get(net);
    if(!want)
        assert(got == NULL);
    else
        assert(got && !strcmp(got, want));
    free(got);
}

int main(void)
{
    remove(NETPASS_FILE);
    expect("lan", NULL);                 /* no file yet */

    netpass_set("lan", "secret");
    netpass_set("lan2", "other");
    expect("lan", "secret");
    expect("lan2", "other");
    expect("la", NULL);                  /* prefix of a name is not a match */

    netpass_set("lan", "changed");       /* replaced, not duplicated */
    expect("lan", "changed");
    expect("lan2", "other");

    netpass_set("bad\tname", "x");       /* separators are refused */
    netpass_set("ok", "bad\npass");
    netpass_set("empty", "");
    expect("bad\tname", NULL);
    expect("ok", NULL);
    expect("empty", NULL);

    netpass_remove("lan");
    expect("lan", NULL);
    expect("lan2", "other");
    netpass_remove("missing");           /* no-op */
    expect("lan2", "other");

    remove(NETPASS_FILE);
    puts("test_net_passwords: OK");
    return 0;
}
