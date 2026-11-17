# LogMeIn Hamachi for PS4

**This is not an official product by LogMeIn Inc.**

This is a port of LogMeIn Hamachi virtual LAN client to the PS4. It is done by wrapping the linux binary.
Supported firmwares: 5.05, 6.72, 7.02, 7.50-7.55, 9.00.

Non-free assets used:
* [Linux client](https://vpn.net/linux) binary
* [Hamachi icon](https://vpn.net/Content/Images/hamachi-small.png)

## Building

Run `build\build.bat` on Windows (through WSL), or `build/build.sh` on Linux. The package is written to the `pkg/` directory. Everything the build needs is in the project folder; only what is missing is downloaded. See [build/README.md](build/README.md).

## Credits

* Original port: [sleirsgoevy/ps4-hamachi](https://github.com/sleirsgoevy/ps4-hamachi)
* PS4 FreeBSD headers (`freebsd-headers/`): [jclass/ps4-linux-loader](https://github.com/jclass/ps4-linux-loader/tree/master/freebsd-headers), originally from [sleirsgoevy/ps4jb-payloads](https://github.com/sleirsgoevy/ps4jb-payloads)
* Jailbreak library: [sleirsgoevy/ps4-libjbc](https://github.com/sleirsgoevy/ps4-libjbc)
* Toolchain: [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)
