# One payload per firmware: crt-ps4-<fw>.asm, and its branch in tunldr.c.
FIRMWARES = 105 106 107 150 151 152 160 161 162 170 171 172 174 175 176 200 \
	201 202 203 204 250 251 255 257 300 310 311 315 350 355 370 400 401 405 406 \
	407 450 455 470 471 472 474 500 501 503 505 550 553 555 556 600 602 620 650 \
	651 670 671 672 700 701 702 755 800 801 803 850 852 900 903 904 950 951 960 \
	1000 1001 1050 1070 1071 1100 1102 1150 1152 1200 1202 1250 1252 1300 1302 \
	1304 1350 1352 1400 1402 1404

all: tunldr.o

crt.o: crt.asm
	yasm -f elf64 crt.asm

crt-ps4-%.o: crt-ps4-%.asm
	yasm -f elf64 crt-ps4-$*.asm

blob.elf: main.c crt.o
	gcc -D_KERNEL -isystem ../freebsd-headers -nostdinc -nostdlib -static crt.o main.c -o blob.elf -ffreestanding -fPIE -mno-red-zone -g

blob.bin: blob.elf
	objcopy blob.elf --only-section .text --only-section .data --only-section .bss --only-section .rodata -O binary blob.bin

# -mgeneral-regs-only: the kernel does not save the FPU and SSE registers
# around its own code, they still hold the interrupted program's values.
blob-ps4-%.elf: main.c tun_ioctl.h crt-ps4-%.o
	gcc -DPS4 -D_KERNEL -DFIRMWARE=$* -isystem ../freebsd-headers -nostdinc -nostdlib -static crt-ps4-$*.o main.c -o blob-ps4-$*.elf -ffreestanding -fPIE -mno-red-zone -mgeneral-regs-only -g

# Included by main.c.
$(foreach fw,$(FIRMWARES),blob-ps4-$(fw).elf): netctl_ip.h
$(foreach fw,$(FIRMWARES),blob-ps4-$(fw).elf): lan_view.h
$(foreach fw,$(FIRMWARES),blob-ps4-$(fw).elf): mcast.h
$(foreach fw,$(FIRMWARES),blob-ps4-$(fw).elf): tun_build.h
blob.elf tunldr.o: tun_build.h

# The build of the driver: the first 8 hex digits of the SHA-256 of its
# sources. The payload answers it on /dev/tunctl and tunldr carries it, so
# that the app tells a driver loaded at boot by another version.
tun_build.h: main.c tun_ioctl.h netctl_ip.h lan_view.h mcast.h $(sort $(wildcard crt-ps4-*.asm))
	printf '#define TUN_BUILD 0x%su\n' "$$(cat $^ | sha256sum | cut -c1-8)" > $@

clean: clean-build
clean-build:
	rm -f tun_build.h

# tunldr copies a payload without relocating it: check_payload.py refuses
# one whose data holds its own link addresses.
$(foreach fw,$(FIRMWARES),blob-ps4-$(fw).bin): check_payload.py

blob-ps4-%.bin: blob-ps4-%.elf
	python3 check_payload.py blob-ps4-$*.elf
	objcopy blob-ps4-$*.elf --only-section .text --only-section .data --only-section .bss --only-section .rodata -O binary blob-ps4-$*.bin

tunldr.o: tunldr.c $(foreach fw,$(FIRMWARES),blob-ps4-$(fw).bin blob-ps4-$(fw).elf)
	gcc tunldr.c -ffreestanding -c -o tunldr.o -fPIE

clean:
	rm -f crt.o crt-ps4-*.o blob.elf blob.bin blob-ps4-*.elf blob-ps4-*.bin tunldr.o
