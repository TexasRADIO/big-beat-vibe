#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build a reproducible Hub ZIP from the SDK build of the exported tree.
Usage: python3 vibe/hub_pack.py build/big-beat.zip staging/big-beat.zip
Leaves the SDK archive untouched. Does not upload anything.
"""
import argparse
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo


def uleb(data, pos):
    value = 0
    for shift in range(0, 35, 7):
        if pos >= len(data):
            raise ValueError("Truncated section length")
        byte = data[pos]
        value |= (byte & 127) << shift
        pos += 1
        if byte < 128:
            return value, pos
    raise ValueError("Invalid section length")


def without_debug(data):
    if data[:8] != b"\0asm\1\0\0\0":
        raise ValueError("Expected WebAssembly 1")
    out = bytearray(data[:8])
    pos = 8
    while pos < len(data):
        size, body = uleb(data, pos + 1)
        end = body + size
        if end > len(data):
            raise ValueError("Truncated WebAssembly section")
        if data[pos] == 0:
            n, start = uleb(data, body)
            if start + n > end:
                raise ValueError("Truncated custom section name")
            if data[start:start+n].startswith(b".debug_"):
                pos = end
                continue
        out.extend(data[pos:end])
        pos = end
    return bytes(out)


def pack(source, target):
    with ZipFile(source) as z:
        names = z.namelist()
        expected = {"big-beat.wasm", "big-beat.json", "big-beat.png", "big-beat.editor/index.html"}
        if len(names) != len(set(names)) or set(names) - {"big-beat.editor/"} != expected:
            raise ValueError("Unexpected SDK package contents. Review the asset list.")
        files = {name: z.read(name) for name in expected}
    files["big-beat.wasm"] = without_debug(files["big-beat.wasm"])
    with ZipFile(target, "x") as z:
        for name in sorted(files):
            info = ZipInfo(name)
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            z.writestr(info, files[name], compress_type=ZIP_DEFLATED, compresslevel=9)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("target", type=Path)
    args = cli.parse_args()
    pack(args.source, args.target)
