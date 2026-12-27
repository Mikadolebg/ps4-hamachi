#include "log_backup.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef LOGS_HOME /* changed by app/tests/test_log_backup.c */
#define LOGS_HOME "/user/home/hamachi/"
#define LOGS_DATA "/data/"
#define LOGS_MNT  "/mnt"
#endif

int copy_file(const char* tgt, const char* src); /* daemon_start.c */

/* While this file exists, each start of the engine records the packets of
   the Hamachi network in TRAFFIC_FILE (ldr/capture.c). */
#define TRAFFIC_FLAG LOGS_HOME "capture"
#define TRAFFIC_FILE LOGS_HOME "tun.pcap"

int traffic_recorded(void)
{
    struct stat st;
    return stat(TRAFFIC_FLAG, &st) == 0;
}

void traffic_record(int on)
{
    if(!on)
    {
        unlink(TRAFFIC_FLAG);
        return;
    }
    int fd = open(TRAFFIC_FLAG, O_WRONLY | O_CREAT, 0666);
    if(fd >= 0)
        close(fd);
}

/* A USB drive is the mount point /mnt/usb0 to /mnt/usb7: its number, or
   -1. */
static int find_usb(void)
{
    struct stat mnt, st;
    if(stat(LOGS_MNT, &mnt))
        return -1;
    for(int i = 0; i < 8; i++)
    {
        char path[64];
        snprintf(path, sizeof(path), LOGS_MNT "/usb%d", i);
        if(!stat(path, &st) && st.st_dev != mnt.st_dev)
            return i;
    }
    return -1;
}

/* Copies into dir the logs that exist. NULL, or what went wrong. */
static const char* copy_logs(const char* dir)
{
    static const struct
    {
        const char *from, *to;
    } kLogs[] = {
        {LOGS_HOME "var/lib/logmein-hamachi/h2-engine.log", "h2-engine.log.txt"},
        {LOGS_HOME "daemon.log", "daemon.log.txt"},
        {LOGS_HOME "daemon.log.old", "daemon.log.old.txt"},
        {TRAFFIC_FILE, "tun.pcap"},
    };
    static char error[128];
    struct stat st;
    int copied = 0;
    if(mkdir(dir, 0777) && errno != EEXIST)
    {
        snprintf(error, sizeof(error), "The folder could not be created: %s", strerror(errno));
        return error;
    }
    for(size_t i = 0; i < sizeof(kLogs) / sizeof(kLogs[0]); i++)
    {
        if(stat(kLogs[i].from, &st) || (!strcmp(kLogs[i].from, TRAFFIC_FILE) && !traffic_recorded()))
            continue;
        char path[128];
        snprintf(path, sizeof(path), "%s/%s", dir, kLogs[i].to);
        if(copy_file(path, kLogs[i].from))
        {
            snprintf(error, sizeof(error), "%s could not be written: %s", kLogs[i].to, strerror(errno));
            return error;
        }
        copied++;
    }
    return copied ? NULL : "There is no log yet";
}

const char* save_logs(enum log_place place)
{
    if(place == LOGS_ON_PS4)
        return copy_logs(LOGS_DATA LOGS_FOLDER);
    int usb = find_usb();
    if(usb < 0)
        return "No USB drive found";
    char dir[64];
    snprintf(dir, sizeof(dir), LOGS_MNT "/usb%d/" LOGS_FOLDER, usb);
    return copy_logs(dir);
}
