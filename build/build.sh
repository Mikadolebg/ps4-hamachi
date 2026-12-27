#!/usr/bin/env bash
# Builds THIS copy of ps4-hamachi. Linux or WSL; on Windows use build.bat.
# Documentation: build/README.md.
#
#   build/build.sh            build app/eboot.bin and pkg/*.pkg
#   build/build.sh --debug    same, loader built with -DDEBUG_PRINTS
#   build/build.sh analyze    gcc -fanalyzer on tun/ and ldr/
#
# Whatever is missing is fetched automatically, once. After the first
# build, the compiled toolchain is saved in build/toolchain/ (again
# automatically, and again whenever it changes), so that any copy of this
# folder builds offline.
set -euo pipefail

BUILD_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$BUILD_DIR")"
. "$BUILD_DIR/pins.env"
TOOLCHAIN="$BUILD_DIR/toolchain"
NP="$TOOLCHAIN/nix-portable-$NIX_PORTABLE_VERSION"
STORE_EXPORT="$TOOLCHAIN/nix-store.export"
STORE_PATHS="$TOOLCHAIN/nix-store.paths"
STORE_DRVS="$TOOLCHAIN/nix-store.drvs"   # what the saved toolchain was made for
# Derived, safe to delete: unpacked nixpkgs and the compiled copy of ROOT.
CACHE="${PS4HAMACHI_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/ps4-hamachi}"
NIXPKGS="$CACHE/nixpkgs-$NIXPKGS_REV"
WORK="$CACHE/work/$(printf '%s' "$ROOT" | sha256sum | cut -c1-12)"
# The package under its content ID, as PkgTool names it, and the name it is
# given in pkg/.
PKG=IV0000-BREW00179_00-LOGMEINHAMACHI00.pkg
NAME=Hamachi.pkg

die()
{
    echo "build: $*" >&2
    exit 1
}

need_tools()
{
    local tool
    for tool in "$@"; do
        command -v "$tool" >/dev/null 2>&1 || die "missing tool '$tool' (install it in this Linux/WSL system)"
    done
}

# local_or_fetch URL FILE SHA256: keeps FILE if it is there with the right
# checksum, otherwise downloads it. Never keeps a file with a wrong checksum.
local_or_fetch()
{
    local url=$1 file=$2 sum=$3
    if [ -f "$file" ]; then
        echo "$sum  $file" | sha256sum -c --status && return 0
        echo "== $file does not match build/pins.env: downloading it again"
    fi
    need_tools curl
    echo "== download $url"
    mkdir -p "$(dirname "$file")"
    curl -fL --retry 3 -o "$file.part" "$url" || die "download failed: $url"
    if ! echo "$sum  $file.part" | sha256sum -c --status; then
        rm -f "$file.part"
        die "checksum mismatch for $url (expected $sum)"
    fi
    mv -f "$file.part" "$file"
}

check_sources()
{
    [ -f "$ROOT/app/app/libjbc/jailbreak.c" ] || die "app/app/libjbc/ is missing"
    [ -f "$ROOT/freebsd-headers/sys/param.h" ] || die "freebsd-headers/ does not contain the PS4 headers"
    # A Windows copy of upstream's tree turns its 14 symlinks into one-line
    # text files ("sys/stdint.h") that break every #include.
    [ "$(wc -c < "$ROOT/freebsd-headers/stdint.h")" -gt 100 ] \
        || die "freebsd-headers/stdint.h is a symlink placeholder, not a header"
}

# The non-free LogMeIn files: the only inputs that are not committed.
fetch_logmein_files()
{
    local_or_fetch "$HAMACHI_TGZ_URL" "$ROOT/blobs/hamachi.tgz" "$HAMACHI_TGZ_SHA256"
    local_or_fetch "$HAMACHI_ICON_URL" "$ROOT/pkg/sce_sys/icon0.png" "$HAMACHI_ICON_SHA256"
}

# nix-portable and nixpkgs come from build/toolchain/. nixpkgs is unpacked
# once and passed as a local path: given as a URL, Nix would check it again
# online whenever its tarball cache expires.
prepare_nix()
{
    local_or_fetch \
        "https://github.com/DavHau/nix-portable/releases/download/$NIX_PORTABLE_VERSION/nix-portable-x86_64" \
        "$NP" "$NIX_PORTABLE_SHA256"
    chmod +x "$NP"
    local archive="$TOOLCHAIN/nixpkgs-$NIXPKGS_REV.tar.gz"
    local_or_fetch "https://github.com/NixOS/nixpkgs/archive/$NIXPKGS_REV.tar.gz" \
        "$archive" "$NIXPKGS_SHA256"
    if [ ! -f "$NIXPKGS/default.nix" ]; then
        echo "== unpack nixpkgs"
        rm -rf "$NIXPKGS.part"
        mkdir -p "$NIXPKGS.part"
        tar -xzf "$archive" -C "$NIXPKGS.part" --strip-components=1 || die "cannot unpack $archive"
        mv "$NIXPKGS.part" "$NIXPKGS"
    fi
    # A saved toolchain is imported when the Nix store lacks part of it.
    if [ -f "$STORE_EXPORT" ] && [ -f "$STORE_PATHS" ] \
       && ! xargs "$NP" nix-store --check-validity < "$STORE_PATHS" 2>/dev/null; then
        echo "== import the saved toolchain"
        "$NP" nix-store --import < "$STORE_EXPORT" >/dev/null || die "cannot import $STORE_EXPORT"
    fi
}

# Copies ROOT to WORK on the Linux filesystem (building on a Windows drive
# is slow, and PkgTool fails there). Build outputs are excluded: they stay
# in WORK between runs, so builds are incremental.
sync_work()
{
    mkdir -p "$WORK"
    # What git excludes locally (.git/info/exclude) belongs to this copy
    # only and is not a build input: it is not copied either.
    local local_excludes=()
    if [ -f "$ROOT/.git/info/exclude" ]; then
        local_excludes=(--exclude-from="$ROOT/.git/info/exclude")
    fi
    rsync -a --delete \
        "${local_excludes[@]}" \
        --exclude '.git' \
        --exclude '/build/toolchain' \
        --exclude '/.build-flags' \
        --exclude '/ldr/ldr' \
        --exclude '/tun/*.o' \
        --exclude '/tun/blob*.elf' \
        --exclude '/tun/blob*.bin' \
        --exclude '/blobs/hamachid' \
        --exclude '/blobs/cpp.o' \
        --exclude '/blobs/cpp.elf' \
        --exclude '/app/app/x64' \
        --exclude '/app/eboot.bin' \
        --exclude '/pkg/*.pkg' \
        "$ROOT/" "$WORK/"
    # Nix hashes the files it imports from build/ (Makefile.patch...) with
    # their execute bit, and a Windows drive shows every file as executable:
    # without this, a copy on a Windows drive and a Linux clone would
    # evaluate to different toolchains.
    find "$WORK/build" -type f -exec chmod 644 {} +
}

# nix_shell COMMAND: runs COMMAND in WORK with the compilers of shell.nix.
# (nix-portable ignores an exported NIX_PATH: nixpkgs is passed with -I.)
nix_shell()
{
    (cd "$WORK" && "$NP" nix-shell -I "nixpkgs=$NIXPKGS" build/shell.nix --run "$1")
}

prepare()
{
    need_tools rsync sha256sum tar xargs
    echo "== project: $ROOT"
    echo "== build copy: $WORK"
    check_sources
    fetch_logmein_files
    prepare_nix
    sync_work
}

build()
{
    local extra_cflags=$1
    prepare
    # ldr/Makefile does not depend on the flags: rebuild it when they change.
    if [ "$(cat "$WORK/.build-flags" 2>/dev/null)" != "$extra_cflags" ]; then
        rm -f "$WORK/ldr/ldr"
        printf '%s' "$extra_cflags" > "$WORK/.build-flags"
    fi
    rm -f "$WORK"/pkg/*.pkg # PkgTool fails on a stale package
    EXTRA_CFLAGS="$extra_cflags" nix_shell "make -j$(nproc)"
    cp -f "$WORK/app/eboot.bin" "$ROOT/app/eboot.bin"
    cp -f "$WORK/pkg/$PKG" "$ROOT/pkg/$NAME"
    echo "== OK: $ROOT/pkg/$NAME"
}

# The derivations the build environment is made of: build/shell.nix, plus
# nixpkgs' bashInteractive that nix-shell runs.
toolchain_drvs()
{
    { (cd "$WORK" && "$NP" nix-instantiate -I "nixpkgs=$NIXPKGS" build/shell.nix) \
        && "$NP" nix-instantiate -I "nixpkgs=$NIXPKGS" '<nixpkgs>' -A bashInteractive; } \
        2>/dev/null || die "cannot evaluate build/shell.nix"
}

# Saves into build/toolchain/ everything needed to recreate the build
# environment without network access: the derivations, their sources and
# every output present in the Nix store (--include-outputs skips outputs
# that were never built). Runs when there is no saved toolchain yet or when
# the toolchain changed (shell.nix, openorbis/ or pins.env edited).
save_toolchain_if_needed()
{
    local drvs
    drvs=$(toolchain_drvs)
    if [ -f "$STORE_EXPORT" ] && [ "$(cat "$STORE_DRVS" 2>/dev/null)" = "$drvs" ]; then
        return 0
    fi
    echo "== save the toolchain in build/toolchain/ (first build, or the toolchain changed)"
    # shellcheck disable=SC2086
    "$NP" nix-store -qR --include-outputs $drvs > "$STORE_PATHS.part" \
        || die "cannot list the toolchain"
    echo "== save $(wc -l < "$STORE_PATHS.part") Nix store paths (several GB)"
    # One single export stream (xargs could split it into several).
    # shellcheck disable=SC2046
    "$NP" nix-store --export $(cat "$STORE_PATHS.part") > "$STORE_EXPORT.part" \
        || die "export failed"
    mv -f "$STORE_EXPORT.part" "$STORE_EXPORT"
    mv -f "$STORE_PATHS.part" "$STORE_PATHS"
    printf '%s\n' "$drvs" > "$STORE_DRVS"
    echo "== saved: $STORE_EXPORT ($(du -h "$STORE_EXPORT" | cut -f1))"
}

analyze()
{
    prepare
    # -fanalyzer is a compilation pass: compile (-c -o /dev/null), not
    # -fsyntax-only. Known false positive: ldr/handles.c resource_collect.
    nix_shell '
        for fw in 1050 900; do
            echo "=== -fanalyzer tun/main.c, FW $fw"
            gcc -DPS4 -D_KERNEL -DFIRMWARE=$fw -isystem freebsd-headers -nostdinc -nostdlib \
                -ffreestanding -fPIE -mno-red-zone -fanalyzer -c -o /dev/null tun/main.c 2>&1 \
                | grep -E "warning:|error:" | head -40
        done
        echo "=== -fanalyzer ldr/*.c"
        for f in ldr/*.c; do
            gcc -nostdlib -nostdinc -isystem freebsd-headers -Dmain=ldr_main \
                -DPREFIX="\"/user/home/hamachi\"" -DPAGE_SIZE=16384 \
                -fanalyzer -c -o /dev/null "$f" 2>&1 | grep -E "warning:|error:" | head -25
        done'
}

main()
{
    case "$*" in
        "") build "" ;;
        --debug) build "-DDEBUG_PRINTS" ;;
        analyze) analyze ;;
        *) die "usage: $0 [--debug] | $0 analyze" ;;
    esac
    save_toolchain_if_needed
}

# Sourced (by proofs/run_proofs.sh), this file only defines its functions.
if [ "${BASH_SOURCE[0]}" = "$0" ]; then
    main "$@"
fi
