#!/usr/bin/env python3
"""tools/check_payload.py against made-up payloads, and the real one: it has to start on every firmware it says it does."""
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from check_payload import FIRMWARE, missing, number  # noqa: E402

results = []


def check(name, ok, detail=""):
    results.append(bool(ok))
    print(f"  {'PASS' if ok else 'FAIL'}  {name}" + (f"  -- {detail}" if not ok else ""))


def made(versions, flags=5, opcode=b"\x81\xfb"):
    code = b"\x90" * 7 + b"".join(opcode + struct.pack("<I", number(v)) + b"\x74\x10" for v in versions)
    head = b"\x7fELF" + bytes(28) + struct.pack("<Q", 64) + bytes(14) + struct.pack("<HH", 56, 1) + bytes(6)
    return head + struct.pack("<IIQQQQQQ", 1, flags, 120, 0, 0, len(code), len(code), 4096) + code


check("a version is written as the kernel has it", number("14.42") == 0x14420000 and number("9.05") == 0x09050000)
check("all of them", missing(made(FIRMWARE)) == [] and missing(made(FIRMWARE, opcode=b"\x3d")) == [])
check("as 1.1.0 was", missing(made(FIRMWARE[:-2])) == ["14.40", "14.42"], missing(made(FIRMWARE[:-2])))
check("a number that isn't compared doesn't count", missing(made(FIRMWARE, opcode=b"\xc7\x03")) == FIRMWARE)
check("nor one outside the code", missing(made(FIRMWARE, flags=6)) == FIRMWARE)
lacks = missing((ROOT / "src" / "rdr2-ps5-port.elf").read_bytes())
check("the payload starts on all of them", not lacks, lacks)
check("the launcher names the newest", f"firmware up to {FIRMWARE[-1]}." in (ROOT / "launcher" / "ui.cpp").read_text())
print(f"{sum(results)}/{len(results)} checks passed")
sys.exit(not all(results))
