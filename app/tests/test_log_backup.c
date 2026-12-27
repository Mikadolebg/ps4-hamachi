/* The logs saved for a developer (log_backup.c), with the console's
   directories in /tmp/hamachi-test-logs. A drive is a mount point: a link
   to /dev/shm stands for one.
     gcc -g -O1 -Wall -Wextra -fsanitize=address,undefined \
         -I app/app -o /tmp/tlb app/tests/test_log_backup.c && setarch -R /tmp/tlb */
#define ROOT      "/tmp/hamachi-test-logs"
#define LOGS_HOME ROOT "/home/"
#define LOGS_DATA ROOT "/data/"
#define LOGS_MNT  ROOT "/mnt"

#include "../app/log_backup.c"

#include <stdlib.h>

#define CHECK(c) \
    do \
    { \
        if(!(c)) \
        { \
            printf("FAILED line %d: %s\n", __LINE__, #c); \
            exit(1); \
        } \
    } while(0)

static int g_copy_fails;

/* The one of daemon_start.c, without its care for a full disk. */
int copy_file(const char* tgt, const char* src)
{
    if(g_copy_fails)
        return 1;
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "cp '%s' '%s'", src, tgt);
    return system(cmd);
}

static void sh(const char* cmd)
{
    CHECK(system(cmd) == 0);
}

static int exists(const char* path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

int main(void)
{
    sh("rm -rf " ROOT " /dev/shm/" LOGS_FOLDER "; mkdir -p " LOGS_HOME "var/lib/logmein-hamachi " LOGS_DATA " " LOGS_MNT "/usb0");
    CHECK(!strcmp(save_logs(LOGS_ON_PS4), "There is no log yet"));
    CHECK(!strcmp(save_logs(LOGS_ON_USB), "No USB drive found")); /* a directory is not a drive */

    sh("echo app > " LOGS_HOME "daemon.log; echo traffic > " TRAFFIC_FILE "; echo secret > " LOGS_HOME "net_passwords");
    CHECK(save_logs(LOGS_ON_PS4) == NULL);
    CHECK(exists(LOGS_DATA LOGS_FOLDER "/daemon.log.txt") && !exists(LOGS_DATA LOGS_FOLDER "/h2-engine.log.txt"));
    CHECK(!exists(LOGS_DATA LOGS_FOLDER "/tun.pcap")); /* not recorded: an old one is left out */

    CHECK(!traffic_recorded());
    traffic_record(1);
    traffic_record(1);
    CHECK(traffic_recorded());
    sh("echo engine > " LOGS_HOME "var/lib/logmein-hamachi/h2-engine.log; ln -s /dev/shm " LOGS_MNT "/usb3");
    CHECK(save_logs(LOGS_ON_USB) == NULL);
    sh("cd /dev/shm/" LOGS_FOLDER " && grep -q engine h2-engine.log.txt && grep -q app daemon.log.txt && grep -q traffic tun.pcap"
       " && test $(ls | wc -l) = 3"); /* and never the passwords */
    traffic_record(0);
    traffic_record(0);
    CHECK(!traffic_recorded());

    sh("echo newer > " LOGS_HOME "daemon.log");
    CHECK(save_logs(LOGS_ON_PS4) == NULL);
    sh("grep -q newer " LOGS_DATA LOGS_FOLDER "/daemon.log.txt");
    g_copy_fails = 1;
    CHECK(strstr(save_logs(LOGS_ON_PS4), "h2-engine.log.txt could not be written"));
    sh("rm -rf " LOGS_DATA);
    CHECK(strstr(save_logs(LOGS_ON_PS4), "folder could not be created"));
    sh("rm -rf " ROOT " /dev/shm/" LOGS_FOLDER);
    puts("test_log_backup: OK");
    return 0;
}
