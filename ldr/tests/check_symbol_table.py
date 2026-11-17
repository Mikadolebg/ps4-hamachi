"""Static checks for ldr/lookup.c.

1. symbols[] must be strictly sorted in ASCII byte order: lookup_in() is a
   per-character binary search and silently misses entries otherwise.
2. Optional: with the objdump -R dumps of the closed binaries, every data
   relocation (R_X86_64_COPY, R_X86_64_GLOB_DAT) must resolve to a DATA entry
   (is_fn == 0) of the loader table or of cpp.elf's table. An unresolved COPY
   receives the 0x...deadbeef sentinel; an unresolved GLOB_DAT receives a
   function stub address.

Usage:
    python ldr/tests/check_symbol_table.py [DIR]
DIR must contain hamachid.relocations.txt and cpp.relocations.txt (objdump -R
outputs). cpp.elf's table is read from the repository's blobs/cpp.txt (DIR's
cpp.txt is only a fallback).
"""
from pathlib import Path
import re
import sys

LDR = Path(__file__).resolve().parents[1]
ENTRY = re.compile(r'\{"([^"]+)",\s*[^,]+,\s*([01])\s*[,}]')


def table(path):
    text = path.read_text(encoding="utf-8", errors="replace")
    body = text.split("symbols[] = {", 1)[1].split("};", 1)[0] if "symbols[] = {" in text \
        else text.split("_start[] = {", 1)[1].split("};", 1)[0]
    return [(name, int(kind)) for name, kind in ENTRY.findall(body)]


def check_sorted(entries):
    names = [name.encode() for name, _ in entries]
    errors = [f"order: {a.decode()!r} >= {b.decode()!r}" for a, b in zip(names, names[1:]) if a >= b]
    return errors


def data_relocations(path):
    result = []
    for line in path.read_text(errors="replace").splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[1] in ("R_X86_64_COPY", "R_X86_64_GLOB_DAT"):
            result.append((parts[1], parts[2].split("@")[0]))
    return result


def main():
    native = table(LDR / "lookup.c")
    errors = check_sorted(native)
    print(f"lookup.c: {len(native)} entries, strict ASCII order: {'OK' if not errors else 'FAILED'}")
    blob_table = LDR.parent / "blobs" / "cpp.txt"
    if blob_table.exists():
        blob_errors = check_sorted(table(blob_table))
        print(f"blobs/cpp.txt: strict ASCII order: {'OK' if not blob_errors else 'FAILED'}")
        errors += blob_errors
    if len(sys.argv) > 1:
        dumps = Path(sys.argv[1])
        # Resolve against the table that will be compiled into cpp.elf (the
        # repository's blobs/cpp.txt), not a possibly stale copy next to the dumps.
        cpp = dict(table(blob_table if blob_table.exists() else dumps / "cpp.txt"))
        nat = dict(native)
        for elf in ("hamachid", "cpp"):
            for kind, name in data_relocations(dumps / f"{elf}.relocations.txt"):
                if name == "__gmon_start__":
                    continue  # weak function, 0 on purpose
                providers = [("native", nat)] + ([("cpp", cpp)] if elf == "hamachid" else [])
                found = next(((p, t[name]) for p, t in providers if name in t), None)
                if found is None:
                    errors.append(f"{elf}: {kind} {name} unresolved")
                elif found[1] != 0:
                    errors.append(f"{elf}: {kind} {name} resolved as a FUNCTION by {found[0]}")
                else:
                    print(f"  {elf:8s} {kind:18s} {name:60s} -> data ({found[0]})")
    for error in errors:
        print("FAILED", error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
