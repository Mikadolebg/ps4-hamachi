# Building PS4 Hamachi

## How to build

Windows (the build runs in WSL, distribution `Debian` by default, or the
one named in `PS4HAMACHI_WSL_DISTRO`):

```bat
build\build.bat
```

Linux or WSL:

```bash
build/build.sh
```

Result: `pkg/IV0000-BREW00179_00-LOGMEINHAMACHI00.pkg` (and
`app/eboot.bin`). Each copy of the project builds its own sources.

Options:

| Windows | Linux / WSL | Effect |
| --- | --- | --- |
| `/debug` | `--debug` | Loader built with `-DDEBUG_PRINTS` (every emulated call traced to the console output and `h2-engine.log`) |
| | `analyze` | gcc `-fanalyzer` on `tun/` and `ldr/` |

Nothing else to do: whatever is missing is downloaded automatically, and
after the first build the compilers are saved automatically in
`build/toolchain/` (about 5 GB) so that the folder then builds offline.

Requirements (Linux/WSL side): `bash`, `rsync`, `tar`, `sha256sum`,
`xargs`, plus `curl` when something has to be downloaded. No root access,
no installation.

## What is in `build/`

| File | Role |
| --- | --- |
| `build.sh` | The build script, the only one |
| `build.bat` | Windows launcher: runs `build.sh` in WSL |
| `shell.nix` | The list of compilers the build needs (see below) |
| `openorbis/` | How to compile the PS4 compiler (OpenOrbis), written by the original author |
| `pins.env` | Exact version and checksum of everything not in the sources |
| `toolchain/` | Local copies: `nix-portable`, the `nixpkgs` archive, the saved compilers. Not in git (large binaries) |

The project Makefiles stay where they are (`Makefile` and one per
directory): `build.sh` only prepares the compilers, then runs `make`.

## Nix, in short

The project needs specific old compilers: the OpenOrbis PS4 compiler,
clang 8, gcc of mid-2023, yasm, mono for PkgTool. Installing them by hand
breaks easily: a newer gcc already broke the build once.

**Nix** is the tool that provides exactly those versions without installing
anything on the system. **nix-portable** is Nix packaged as a single file,
so it does not need to be installed either. **nixpkgs** is the catalogue
Nix reads the compiler recipes from; it is pinned to a 2023 revision.

The first build on a machine compiles these compilers once (10-15 minutes,
~700 MB downloaded) and keeps them in `~/.nix-portable/`. After that, builds
take seconds and use no network. The build also saves them automatically
in `build/toolchain/nix-store.export` (and saves them again if they change),
so that a fresh machine with a copy of the folder does not have to download
or compile them again.

## Internet

Every file is taken from the project folder first. Only what is missing is
downloaded, and every file, local or downloaded, is checked against
`pins.env`:

| File | Downloaded when |
| --- | --- |
| `blobs/hamachi.tgz`, `pkg/sce_sys/icon0.png` (LogMeIn, non-free, not in git) | missing |
| `build/toolchain/nix-portable-*`, `build/toolchain/nixpkgs-*.tar.gz` | missing |
| The compilers | not yet compiled on this machine and not saved in `build/toolchain/` |

Outside the project, the build only keeps data that can be deleted at any
time: `~/.nix-portable/` (the compilers) and `~/.cache/ps4-hamachi/`
(unpacked nixpkgs, and the copy of the project that is compiled: building
directly on a Windows drive is slow and PkgTool fails there).

## Why the compilers are set up like this

- **nixpkgs: last revision of nixos-23.05.** The original author
  (sleirsgoevy, [issue #22](https://github.com/sleirsgoevy/ps4-hamachi/issues/22))
  warned that later nixpkgs changed gcc's default flags and broke the
  build; `clang_8` and `lld_10` do not exist in newer revisions.
- **`openorbis/oosdk_use_github.nix`.** The author's own version fetched
  sources from a local disk; this one fetches the same revisions from
  GitHub. The OpenOrbis toolchain is pinned to `6bdc88a`: at the default
  revision, `ime_dialog.h` declares `wchar_t*` and `app/app/gui.cpp` no
  longer compiles.
- **Unwrapped gcc + `LIBRARY_PATH`** (`shell.nix`): `blobs/Makefile` links
  `cpp.elf` with `-no-pie -Ttext=0x60000000`, which the usual Nix gcc
  wrapper breaks.

## Kernel headers

The PS4 kernel is a **Sony-customized FreeBSD 9**, on every PS4 firmware
(1.00 to 14.02). `tun/` and `ldr/` compile against `freebsd-headers/`,
taken from [jclass/ps4-linux-loader](https://github.com/jclass/ps4-linux-loader/tree/master/freebsd-headers)
at the commit recorded in `pins.env`:

- the FreeBSD headers are those of `sleirsgoevy/ps4jb-payloads`,
  unchanged; jclass adds `ps4-offsets/<firmware>.h` up to 14.02. This
  project does not use them (its kernel offsets are in `tun/tunldr.c` and
  `tun/crt-ps4-*.asm`), but they are a cross-check: `kernel_map`,
  `kmem_alloc`, `copyin` and `printf` match ours for 9.00, 10.50, 13.52 and
  14.00;
- that commit stores upstream's 14 symlinks (`stdint.h` -> `sys/stdint.h`,
  ...) as broken one-line text files: here they are replaced by copies of
  their targets. `build.sh` refuses to build if they become placeholders
  again.

Sony also changed some structure layouts without changing the headers
(`ifnet`'s address mutex at +0x4c0, `ifaddr`'s real pointer at +208: see
`tun/main.c`). When headers and the kernel binary disagree, the kernel
binary is the reference. **Do not replace them with headers of another
FreeBSD version**: wrong structure layouts mean kernel panics.

## Troubleshooting

| Symptom | Fix |
| --- | --- |
| `WSL distribution "Debian" is not available` | Set `PS4HAMACHI_WSL_DISTRO` (`wsl -l` lists them). If even `wsl --status` hangs: `wsl --shutdown` |
| `build: missing tool 'rsync'` (or curl, tar...) | Install it in the Linux/WSL system |
| `build: checksum mismatch for ...` | The file changed upstream: check what changed before touching `pins.env` |
| `$'\r': command not found` | The scripts got CRLF line endings: `git add --renormalize .` then `git checkout -- .` |
| `error: home directory '/homeless-shelter' exists` (first build) | nix-portable quirk while PkgTool builds: run the build again |
| Path too long when copying the project on Windows | `git config --global core.longpaths true`, or a shorter folder |
| Strange build state | Delete `~/.cache/ps4-hamachi/work/` and build again |

## Credits

- Original project: <https://github.com/sleirsgoevy/ps4-hamachi>
- Headers: <https://github.com/jclass/ps4-linux-loader/tree/master/freebsd-headers>,
  originally from <https://github.com/sleirsgoevy/ps4jb-payloads>
- libjbc: <https://github.com/sleirsgoevy/ps4-libjbc>
- OpenOrbis PS4 toolchain: <https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain>
- nix-portable: <https://github.com/DavHau/nix-portable>
- LogMeIn Hamachi: <https://www.vpn.net/>
