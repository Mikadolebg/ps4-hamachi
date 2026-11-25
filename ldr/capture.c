#include <sys/types.h>
#include <sys/uio.h>
#include <fcntl.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include "capture.h"

/* While the file CAPTURE_FLAG exists (created over FTP), each daemon start
   writes the IPv4 packets of the tun interface to CAPTURE_FILE, in pcap
   format (raw IP, read by tshark or Wireshark), up to CAPTURE_MAX bytes.
   Packets the console sends are written as the engine reads them, even
   when the loader replaces one with an ARP request because the member's
   MAC is not known yet. Without the flag, a packet costs one test. */
#define CAPTURE_FLAG PREFIX "/capture"
#define CAPTURE_FILE PREFIX "/tun.pcap"
#define CAPTURE_MAX (16 * 1024 * 1024)
#define PCAP_MAGIC 0xa1b2c3d4u
#define PCAP_SNAPLEN 65535
#define LINKTYPE_RAW 101

struct pcap_header
{
    uint32_t magic;
    uint16_t major, minor;
    int32_t zone;
    uint32_t sigfigs, snaplen, linktype;
};

struct pcap_record
{
    uint32_t sec, usec, caplen, len;
};

static int capture_fd = -1;
static uint64_t capture_size;

void capture_start(void)
{
    static int looked;
    if(looked)
        return;
    looked = 1;
    if(access(CAPTURE_FLAG, F_OK))
        return;
    int fd = open(CAPTURE_FILE, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0666);
    if(fd < 0)
        return;
    struct pcap_header h = {PCAP_MAGIC, 2, 4, 0, 0, PCAP_SNAPLEN, LINKTYPE_RAW};
    if(write(fd, &h, sizeof(h)) != sizeof(h))
    {
        close(fd);
        return;
    }
    capture_size = sizeof(h);
    capture_fd = fd;
}

/* The engine reads and writes the device from different threads: the
   size is counted atomically, and each record is written by one writev
   on an O_APPEND descriptor, so records never interleave. */
void capture_packet(const void* ip, size_t len)
{
    if(capture_fd < 0 || !len || len > PCAP_SNAPLEN)
        return;
    uint64_t size = sizeof(struct pcap_record) + len;
    if(__atomic_add_fetch(&capture_size, size, __ATOMIC_RELAXED) > CAPTURE_MAX)
        return;
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct pcap_record r = {(uint32_t)ts.tv_sec, (uint32_t)(ts.tv_nsec / 1000), (uint32_t)len, (uint32_t)len};
    struct iovec iov[2] = {{&r, sizeof(r)}, {(void*)ip, len}};
    writev(capture_fd, iov, 2);
}
