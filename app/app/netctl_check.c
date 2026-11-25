#include <stdio.h>
#include <string.h>
#include <orbis/NetCtl.h>

void trace_log(const char* fmt, ...);

/* Check of the kernel payload's address hook (tun/main.c) from an ordinary
   process: asks the system for the console's IPv4 address and netmask as
   games do, and traces each new answer in daemon.log until the address is
   the Hamachi one. Called on every pass of the GUI loop; two IPC calls per
   pass until then, nothing after. */
void netctl_check(const char* hamachi_address)
{
    static int initialised, done;
    static char last[96];
    if(done || !hamachi_address[0])
        return;
    if(!initialised)
    {
        initialised = 1;
        int rc = sceNetCtlInit();
        if(rc < 0)
            trace_log("netctl check: sceNetCtlInit = 0x%x", rc);
    }
    OrbisNetCtlInfo ip, mask;
    memset(&ip, 0, sizeof(ip));
    memset(&mask, 0, sizeof(mask));
    int rc_ip = sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS, &ip);
    int rc_mask = sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_NETMASK, &mask);
    ip.ip_address[sizeof(ip.ip_address) - 1] = 0;
    mask.netmask[sizeof(mask.netmask) - 1] = 0;
    char now[sizeof(last)];
    snprintf(now, sizeof(now), "address %s (0x%x), netmask %s (0x%x)", ip.ip_address, rc_ip, mask.netmask,
             rc_mask);
    if(strcmp(now, last))
    {
        memcpy(last, now, sizeof(last));
        trace_log("netctl check: the system gives %s; Hamachi address %s", now, hamachi_address);
    }
    done = !rc_ip && !strcmp(ip.ip_address, hamachi_address);
}
