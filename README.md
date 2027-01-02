# LogMeIn Hamachi for PS4

**This is not an official product by LogMeIn Inc.** Hamachi and its logo are LogMeIn's.

This is a port of LogMeIn Hamachi virtual LAN client to the PS4. It is done by wrapping the linux binary.

See the whole app in a short film on [the website](https://mikadolebg.github.io/ps4-hamachi-website/).

> [!NOTE]
> This is a beta. Hamachi works on the PS4 and LAN games can be played over it, but its stability still needs work: the version stays below 1.0 until then.

Non-free assets used:
* [Linux client](https://vpn.net/linux) binary

## Screenshots

![Networks and their members, in every connection state](docs/screenshots/overview.png)

<p>
  <img src="docs/screenshots/network-menu.png" alt="Menu of a network" width="49%">
  <img src="docs/screenshots/join-network.png" alt="Joining a network" width="49%">
</p>

L2 and R2 go through the 15 themes. The right stick, up or down, changes the text size. Both choices are kept.

![The network screen in each theme](docs/screenshots/themes.jpg)

## Installing

You need a jailbroken PS4 on one of the [supported firmwares](#supported-firmwares).

1. Download `Hamachi.pkg` from the [latest release](https://github.com/Mikadolebg/ps4-hamachi/releases/latest).
2. Install it with a package installer, such as GoldHEN's, and open Hamachi.

After updating, the app may ask you to restart the PS4: the previous version stays loaded until then. Each time the PS4 is turned on, run the jailbreak before opening Hamachi.

## Playing with friends

1. One player creates a network with *Add a network* and gives its name and password to the others, who join it from a PS4 or a PC.
2. Start Hamachi first, then the game, and play in its LAN mode. A game without a LAN mode cannot be played over Hamachi.

Hamachi goes on in the background when the app is closed. To go back to the PS4's normal network, open the app, press OPTIONS and choose *Stop Hamachi*.

## Supported firmwares

96 firmware versions from 1.05 to 14.04. Each one has a kernel driver built from the kernel offsets of that firmware (`tun/crt-ps4-*.asm`, recovered statically from the kernel binaries; 7.50 and 7.51 use the one of 7.55). On any other version, the app stops before it touches the kernel.

✅ tested on a console with this fork &emsp; ⬜ supported, not tested on a console yet

| Major | Versions |
|---|---|
| 1.xx | ⬜&nbsp;1.05 &ensp; ⬜&nbsp;1.06 &ensp; ⬜&nbsp;1.07 &ensp; ⬜&nbsp;1.50 &ensp; ⬜&nbsp;1.51 &ensp; ⬜&nbsp;1.52 &ensp; ⬜&nbsp;1.60 &ensp; ⬜&nbsp;1.61 &ensp; ⬜&nbsp;1.62 &ensp; ⬜&nbsp;1.70 &ensp; ⬜&nbsp;1.71 &ensp; ⬜&nbsp;1.72 &ensp; ⬜&nbsp;1.74 &ensp; ⬜&nbsp;1.75 &ensp; ⬜&nbsp;1.76 |
| 2.xx | ⬜&nbsp;2.00 &ensp; ⬜&nbsp;2.01 &ensp; ⬜&nbsp;2.02 &ensp; ⬜&nbsp;2.03 &ensp; ⬜&nbsp;2.04 &ensp; ⬜&nbsp;2.50 &ensp; ⬜&nbsp;2.51 &ensp; ⬜&nbsp;2.55 &ensp; ⬜&nbsp;2.57 |
| 3.xx | ⬜&nbsp;3.00 &ensp; ⬜&nbsp;3.10 &ensp; ⬜&nbsp;3.11 &ensp; ⬜&nbsp;3.15 &ensp; ⬜&nbsp;3.50 &ensp; ⬜&nbsp;3.55 &ensp; ⬜&nbsp;3.70 |
| 4.xx | ⬜&nbsp;4.00 &ensp; ⬜&nbsp;4.01 &ensp; ⬜&nbsp;4.05 &ensp; ⬜&nbsp;4.06 &ensp; ⬜&nbsp;4.07 &ensp; ⬜&nbsp;4.50 &ensp; ⬜&nbsp;4.55 &ensp; ⬜&nbsp;4.70 &ensp; ⬜&nbsp;4.71 &ensp; ⬜&nbsp;4.72 &ensp; ⬜&nbsp;4.74 |
| 5.xx | ⬜&nbsp;5.00 &ensp; ⬜&nbsp;5.01 &ensp; ⬜&nbsp;5.03 &ensp; ⬜&nbsp;5.05 &ensp; ⬜&nbsp;5.50 &ensp; ⬜&nbsp;5.53 &ensp; ⬜&nbsp;5.55 &ensp; ⬜&nbsp;5.56 |
| 6.xx | ⬜&nbsp;6.00 &ensp; ⬜&nbsp;6.02 &ensp; ⬜&nbsp;6.20 &ensp; ⬜&nbsp;6.50 &ensp; ⬜&nbsp;6.51 &ensp; ⬜&nbsp;6.70 &ensp; ⬜&nbsp;6.71 &ensp; ⬜&nbsp;6.72 |
| 7.xx | ⬜&nbsp;7.00 &ensp; ⬜&nbsp;7.01 &ensp; ⬜&nbsp;7.02 &ensp; ⬜&nbsp;7.50 &ensp; ⬜&nbsp;7.51 &ensp; ⬜&nbsp;7.55 |
| 8.xx | ⬜&nbsp;8.00 &ensp; ⬜&nbsp;8.01 &ensp; ⬜&nbsp;8.03 &ensp; ⬜&nbsp;8.50 &ensp; ⬜&nbsp;8.52 |
| 9.xx | ⬜&nbsp;9.00 &ensp; ⬜&nbsp;9.03 &ensp; ⬜&nbsp;9.04 &ensp; ⬜&nbsp;9.50 &ensp; ⬜&nbsp;9.51 &ensp; ⬜&nbsp;9.60 |
| 10.xx | ⬜&nbsp;10.00 &ensp; ⬜&nbsp;10.01 &ensp; ✅&nbsp;10.50 &ensp; ⬜&nbsp;10.70 &ensp; ⬜&nbsp;10.71 |
| 11.xx | ⬜&nbsp;11.00 &ensp; ⬜&nbsp;11.02 &ensp; ⬜&nbsp;11.50 &ensp; ⬜&nbsp;11.52 |
| 12.xx | ⬜&nbsp;12.00 &ensp; ⬜&nbsp;12.02 &ensp; ⬜&nbsp;12.50 &ensp; ⬜&nbsp;12.52 |
| 13.xx | ⬜&nbsp;13.00 &ensp; ⬜&nbsp;13.02 &ensp; ⬜&nbsp;13.04 &ensp; ⬜&nbsp;13.50 &ensp; ⬜&nbsp;13.52 |
| 14.xx | ✅&nbsp;14.00 &ensp; ⬜&nbsp;14.02 &ensp; ⬜&nbsp;14.04 |

The firmwares marked ✅ work, but have only been tested briefly: long-term stability has not been tested yet on any firmware.

## Building

Run `build\build.bat` on Windows (through WSL), or `build/build.sh` on Linux. The package is written to the `pkg/` directory. Everything the build needs is in the project folder; only what is missing is downloaded. See [build/README.md](build/README.md).

## Credits

* Original port: [sleirsgoevy/ps4-hamachi](https://github.com/sleirsgoevy/ps4-hamachi)
* PS4 FreeBSD headers (`freebsd-headers/`): [jclass/ps4-linux-loader](https://github.com/jclass/ps4-linux-loader/tree/master/freebsd-headers), originally from [sleirsgoevy/ps4jb-payloads](https://github.com/sleirsgoevy/ps4jb-payloads)
* Jailbreak library: [sleirsgoevy/ps4-libjbc](https://github.com/sleirsgoevy/ps4-libjbc)
* Toolchain: [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)
* Fonts of the themes (`pkg/fonts/`): Caladea, DejaVu Sans Mono, Liberation Sans and Rubik, under the licenses of [LICENSES.txt](pkg/fonts/LICENSES.txt)
