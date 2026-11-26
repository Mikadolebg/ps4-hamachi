"""Build check of a kernel payload (tun/Makefile). tunldr copies the payload
to an address of its own without relocating it, so no word of its data
(.rodata, .data) may hold an address inside the payload's link range: a
pointer in initialised data must be set at run time instead. Names each
such word and exits 1.
usage: check_payload.py blob-ps4-FW.elf"""
import struct
import sys

SHF_ALLOC = 2


def main(path):
    d = open(path, "rb").read()
    shoff, = struct.unpack_from("<Q", d, 0x28)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 0x3a)
    hdrs = [struct.unpack_from("<IIQQQQIIQQ", d, shoff + i * shentsize) for i in range(shnum)]
    names = hdrs[shstrndx][4]

    def name(h):
        return d[names + h[0]:d.index(b"\0", names + h[0])].decode()

    alloc = [h for h in hdrs if h[2] & SHF_ALLOC]
    lo = min(h[3] for h in alloc)
    hi = max(h[3] + h[5] for h in alloc)
    bad = 0
    for h in hdrs:
        if name(h) not in (".rodata", ".data"):
            continue
        addr, off, size = h[3], h[4], h[5]
        for a in range((addr + 7) & ~7, addr + size - 7, 8):
            v, = struct.unpack_from("<Q", d, off + a - addr)
            if lo <= v < hi:
                print("%s: %s 0x%x holds the link address 0x%x" % (path, name(h), a, v))
                bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
