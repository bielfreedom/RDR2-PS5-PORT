#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 theghostonline
"""Checks that a payload starts on every firmware below: check_payload.py <payload.elf>

The payload SDK's start code compares the console's firmware with each version it knows, and ends before main()
on any other, without a word: 1.1.0 did that on 14.40 and 14.42. Every version is one compare instruction with
its number, so this looks for those. SDK v0.50 stops at 14.22. The firmware is in launcher/ui.cpp too."""
import struct
import sys

FIRMWARE = """5.50 6.02 6.50 7.20 7.40 7.61 8.40 8.60 9.00 9.05 9.20 9.40 9.60 10.01 10.20 10.40 10.60 11.00 11.40 11.60
              12.00 12.02 12.20 12.40 12.60 12.70 13.00 13.20 13.40 13.42 13.60 14.00 14.10 14.20 14.22 14.23 14.40
              14.42""".split()


def number(version):
    """'14.23' -> 0x14230000, as the kernel has it"""
    major, minor = version.split(".")
    return int(major, 16) << 24 | int(minor, 16) << 16


def code_of(elf):
    """the parts of the file that are run"""
    if elf[:4] != b"\x7fELF":
        sys.exit("check_payload.py: not an ELF file")
    at, (size, count) = struct.unpack_from("<Q", elf, 32)[0], struct.unpack_from("<HH", elf, 54)
    out = []
    for i in range(count):
        kind, flags, start, _, _, length = struct.unpack_from("<IIQQQQ", elf, at + i * size)
        if kind == 1 and flags & 1:
            out.append(elf[start:start + length])
    return out


def compares(code, value):
    """cmp eax, value (3d), or cmp with another register (81 /7)"""
    wanted, at = struct.pack("<I", value), -1
    while (at := code.find(wanted, at + 1)) >= 0:
        if at >= 1 and code[at - 1] == 0x3D or at >= 2 and code[at - 2] == 0x81 and code[at - 1] >> 3 == 0x1F:
            return True
    return False


def missing(elf):
    parts = code_of(elf)
    return [v for v in FIRMWARE if not any(compares(code, number(v)) for code in parts)]


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        lacks = missing(f.read())
    if lacks:
        sys.exit(f"{sys.argv[1]} won't start on firmware {', '.join(lacks)}: build it with a newer payload SDK (see Dockerfile)")
    print(f"starts on every firmware up to {FIRMWARE[-1]}")
