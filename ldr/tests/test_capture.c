/* Host tests for ldr/capture.c (Linux/WSL), from the repo root:
     mkdir -p /tmp/tcap && gcc -g -O1 -Wall -pthread -fsanitize=address,undefined \
         -DPREFIX='"/tmp/tcap"' -o /tmp/tcap/t ldr/tests/test_capture.c && setarch -R /tmp/tcap/t
   (setarch -R: on WSL's kernel, ASan loops on DEADLYSIGNAL when the
   address space is randomised.)
   Each case runs in a child process, as each daemon start does. Checks
   that nothing is written without the flag file, that the flag only
   counts at the first capture_start, and that with it the file is a pcap
   of raw IP whose records are the packets as given: whole when two
   threads write at once, and never cut at the size limit. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include "../capture.c"

static int failures;

static void check(int cond, const char* what)
{
    if(!cond)
    {
        printf("FAIL: %s\n", what);
        failures++;
    }
}

/* Packet n: 20 to 1519 bytes, an IPv4 version byte, n on two bytes, then
   n's low byte. */
static size_t packet(int n, unsigned char* buf)
{
    size_t len = 20 + n * 7 % 1500;
    memset(buf, n & 0xff, len);
    buf[0] = 0x45;
    buf[1] = n >> 8;
    buf[2] = n & 0xff;
    return len;
}

struct writer
{
    int first, step, count;
};

static void* write_packets(void* arg)
{
    const struct writer* w = arg;
    unsigned char buf[2048];
    for(int n = w->first; n < w->count; n += w->step)
        capture_packet(buf, packet(n, buf));
    return NULL;
}

static void in_child(void (*run)(void))
{
    pid_t pid = fork();
    if(!pid)
    {
        run();
        _exit(0);
    }
    waitpid(pid, NULL, 0);
}

static void no_flag(void)
{
    unsigned char buf[2048];
    capture_start();
    capture_packet(buf, packet(1, buf));
}

static void flag_after_start(void)
{
    unsigned char buf[2048];
    capture_start();
    fclose(fopen(CAPTURE_FLAG, "w"));
    capture_start();
    capture_packet(buf, packet(1, buf));
}

#define PACKETS 4000

static void two_threads(void)
{
    unsigned char big[PCAP_SNAPLEN + 1];
    capture_start();
    capture_packet(big, 0);
    capture_packet(big, sizeof(big));
    struct writer even = {0, 2, PACKETS}, odd = {1, 2, PACKETS};
    pthread_t a, b;
    pthread_create(&a, NULL, write_packets, &even);
    pthread_create(&b, NULL, write_packets, &odd);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
}

/* About 18 MB offered, more than CAPTURE_MAX. */
static void past_limit(void)
{
    struct writer all = {0, 1, 24000};
    capture_start();
    write_packets(&all);
}

/* Reads the capture back: the number of records, or -1 if the header or a
   record is wrong. seen[n] counts packet n. */
static int read_capture(int* seen, int max)
{
    FILE* f = fopen(CAPTURE_FILE, "rb");
    if(!f)
        return -1;
    struct pcap_header h;
    int records = 0;
    if(fread(&h, sizeof(h), 1, f) != 1 || h.magic != PCAP_MAGIC || h.major != 2 || h.minor != 4
       || h.snaplen != PCAP_SNAPLEN || h.linktype != LINKTYPE_RAW)
        records = -1;
    struct pcap_record r;
    unsigned char buf[2048], want[2048];
    while(records >= 0 && fread(&r, sizeof(r), 1, f) == 1)
    {
        if(r.caplen != r.len || r.len < 20 || r.len > sizeof(buf) || fread(buf, 1, r.len, f) != r.len)
        {
            records = -1;
            break;
        }
        int n = buf[1] << 8 | buf[2];
        if(n >= max || packet(n, want) != r.len || memcmp(want, buf, r.len))
        {
            records = -1;
            break;
        }
        seen[n]++;
        records++;
    }
    fclose(f);
    return records;
}

int main(void)
{
    static int seen[24000];
    struct stat st;

    unlink(CAPTURE_FLAG);
    unlink(CAPTURE_FILE);
    in_child(no_flag);
    check(stat(CAPTURE_FILE, &st) != 0, "no file without the flag");
    in_child(flag_after_start);
    check(stat(CAPTURE_FILE, &st) != 0, "the flag is only looked at once");

    in_child(two_threads);
    int records = read_capture(seen, PACKETS);
    check(records == PACKETS, "every packet of both threads, empty and oversized ones left out");
    int each_once = 1;
    for(int n = 0; n < PACKETS; n++)
        each_once &= seen[n] == 1;
    check(each_once, "each packet exactly once, whole");

    memset(seen, 0, sizeof(seen));
    in_child(past_limit);
    records = read_capture(seen, 24000);
    check(records > 0 && stat(CAPTURE_FILE, &st) == 0 && st.st_size <= CAPTURE_MAX,
          "stops at CAPTURE_MAX with whole records");
    check(records > 0 && seen[0] == 1 && seen[records - 1] == 1 && !seen[records],
          "the first packets are the ones kept");

    unlink(CAPTURE_FLAG);
    unlink(CAPTURE_FILE);
    if(failures)
        return 1;
    puts("test_capture: OK");
    return 0;
}
