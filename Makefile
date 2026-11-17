.PHONY: app blobs ldr pkg tun

all: pkg

ldr:
	$(MAKE) -C ldr

tun:
	$(MAKE) -C tun

blobs:
	$(MAKE) -C blobs

app: tun ldr
	$(MAKE) -C app

pkg: app blobs
	$(MAKE) -C pkg

clean:
	$(MAKE) -C ldr clean
	$(MAKE) -C tun clean
	$(MAKE) -C blobs clean
	$(MAKE) -C app clean
	$(MAKE) -C pkg clean
