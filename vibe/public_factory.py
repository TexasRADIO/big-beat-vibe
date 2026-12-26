#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The preset patterns for the public VIBE source: the SONGS shelf left out (Joe, 25 December 2026). Its places are
kept, empty and unnamed, so every other pattern keeps its number (kits, fills and saved sets hold them); the VIBE's
groove control steps past them. Runs the project's own generators on a copy of the data with that shelf blanked.
Usage: python3 vibe/public_factory.py <core folder to write bb_factory.inc and bb_gen.inc into>"""
import pathlib, shutil, subprocess, sys, tempfile
root = pathlib.Path(__file__).resolve().parent.parent; out = pathlib.Path(sys.argv[1])
shelves = [(int(a), b.strip().upper()) for a, b in (l.split(None, 1) for l in (root / "data/factory-shelves.txt").read_text().splitlines() if l.strip())]
i = [n for _, n in shelves].index("SONGS"); first = shelves[i][0]; last = shelves[i + 1][0] - 1
with tempfile.TemporaryDirectory() as t:
    t = pathlib.Path(t)
    shutil.copytree(root / "tools", t / "tools"); shutil.copytree(root / "data", t / "data"); shutil.copytree(root / "core", t / "core")
    p = t / "data/factory-patterns-gm27.txt"; lines = [l for l in p.read_text().splitlines() if l.strip()]
    for g in range(first - 1, last):
        lines[g * 28] = "-"; lines[g * 28 + 1:g * 28 + 28] = ["." * 64] * 27
    p.write_text("\n".join(lines) + "\n")
    # A hidden slot should have neither an assigned fill nor a learned style.
    links = t / "data/factory-fill-links.txt"
    kept = []
    for line in links.read_text().splitlines():
        slot = line.split()[0]
        if slot == "ENDINGS" or not first <= int(slot) <= last:
            kept.append(line)
    links.write_text("\n".join(kept) + "\n")
    subprocess.run([sys.executable, str(t / "tools/gen_factory.py")], check=True, stdout=subprocess.DEVNULL)
    r = subprocess.run([sys.executable, str(t / "tools/gen/gen_tables.py"), str(t / "core/bb_gen.inc")], capture_output=True, text=True); print(r.stderr[-1500:]) if r.returncode else None; r.check_returncode()
    for f in ("bb_factory.inc", "bb_gen.inc"): shutil.copy(t / "core" / f, out / f)
print(f"SONGS left out: patterns {first} to {last} are empty in {out}")
