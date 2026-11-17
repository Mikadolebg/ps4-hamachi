#!/usr/bin/env bash
# Formal verification of the critical components with CBMC (bounded model
# checking on the real C sources). Run from WSL at the repository root:
#   bash proofs/run_proofs.sh [name]     (re-enters the project nix-shell)
# Each proof prints PROVED or FAILED (with the failing property) and its time.
# Full CBMC logs: /tmp/proofs/<name>.log
set -u
cd "$(dirname "$0")/.." || exit 1

if ! command -v cbmc >/dev/null 2>&1; then
    . build/build.sh   # defines prepare_nix, NP, NIXPKGS
    prepare_nix
    # cbmc and z3 are not part of the saved build toolchain: the first run
    # downloads them.
    exec "$NP" nix-shell -I "nixpkgs=$NIXPKGS" -p cbmc z3 --run "bash proofs/run_proofs.sh ${1:-all}"
fi

CHECKS="--bounds-check --pointer-check --pointer-overflow-check --signed-overflow-check \
        --conversion-check --div-by-zero-check --memory-leak-check --pointer-primitive-check"
LIMIT=${LIMIT:-300}   # seconds per proof (override: LIMIT=120 bash ...)
mkdir -p /tmp/proofs
status=0

prove() { # name file extra-options...   (memory-safety checks + assertions)
    run_cbmc "$1" "$2" $CHECKS "${@:3}"
}

prove_concurrent() { # name file extra-options...   (assertions only: CBMC
    # refuses pointer checks on multi-threaded programs as unsound; the
    # memory safety of these small functions is covered by the ASan tests)
    run_cbmc "$1" "$2" "${@:3}"
}

run_cbmc() { # name file cbmc-options...
    local name=$1 file=$2; shift 2
    local log=/tmp/proofs/$name.log start=$SECONDS
    printf "%-16s started (limit %ss, log %s)\n" "$name" "$LIMIT" "$log"
    timeout "$LIMIT" cbmc "$@" "$file" > "$log" 2>&1
    local rc=$? took=$((SECONDS - start))
    if grep -q "VERIFICATION SUCCESSFUL" "$log"; then
        printf "%-16s PROVED   (%3ss)\n" "$name" "$took"
    elif [ $rc -eq 124 ]; then
        printf "%-16s TIMEOUT  (%ss)\n" "$name" "$LIMIT"; status=1
    elif [ $rc -eq 137 ]; then
        printf "%-16s KILLED   (out of memory, %ss)\n" "$name" "$took"; status=1
    else
        printf "%-16s FAILED   (%3ss)\n" "$name" "$took"; status=1
        grep -E "\*\* [0-9]+ of|FAILURE|error:|unsound" "$log" | head -12
    fi
}

only="${1:-all}"
want() { [ "$only" = all ] || [ "$only" = "$1" ]; }

# list_networks (app/app/utils.c) is covered by app/tests/test_utils.c
# under ASan instead: CBMC's string models run out of memory on it.
want resources && prove resources proofs/resources.c -DSTEPS=3 \
    --malloc-may-fail --malloc-fail-null --unwind 5 --unwinding-assertions
want stop_daemon && prove stop_daemon proofs/stop_daemon.c \
    -I app/tests/fake_include --unwind 40 --unwinding-assertions
# Concurrent proofs: every interleaving, retry loops bounded by --unwind
# (no unwinding assertions: a spin loop is unbounded by nature). A failed
# CAS attempt leaves the state unchanged, so further retries reach no state
# that the bounded run has not already explored.
want linux_mutex && prove_concurrent linux_mutex proofs/linux_mutex.c --unwind 3
want pthread_once && prove_concurrent pthread_once proofs/pthread_once.c --unwind 3
exit $status
