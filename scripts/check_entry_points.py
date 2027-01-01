#!/usr/bin/env python3
"""Checks an ESP8266 firmware for functions whose entry address holds data.

daylight-v18 shipped with one such function: the linker option --wrap left the
symbol of the hook pointing at a literal, four bytes before its code. Every call
jumped into data and the device restarted forever. The build reported nothing
and no browser test can see it, so this check looks at the finished image.

    check_entry_points.py <symbols> <firmware.bin> [--require-hook]

<symbols> is the output of "xtensa-lx106-elf-nm -n -C firmware.elf".
Exit code 1 if an entry address holds an address instead of an instruction.
With --require-hook it also fails unless AsyncWebServer::begin() refers to
hyperk_daylight_server_begin, the hook scripts/daylight_server_hook.py adds.
"""
import bisect
import struct
import sys

HOOK = "hyperk_daylight_server_begin"
BEGIN = "AsyncWebServer::begin()"
NOT_FUNCTIONS = {"_stext"}   # start marker of the fast memory, holds the vector base


def segments(image):
    """Code segments of the application as (address, bytes)."""
    found = []
    for start in (0x1000, 0):          # behind the boot loader, or a bare application
        if start >= len(image) or image[start] != 0xE9:
            continue
        count = image[start + 1]
        at = start + 8
        segs = []
        for _ in range(count):
            if at + 8 > len(image):
                break
            address, size = struct.unpack_from("<II", image, at)
            segs.append((address, image[at + 8:at + 8 + size]))
            at += 8 + size
        if any(0x40200000 <= a < 0x40300000 for a, _ in segs):
            found = [(a, b) for a, b in segs if a >= 0x40100000]
            break
    return found


def is_address(word):
    return (0x40200000 <= word < 0x40300000 or 0x40100000 <= word < 0x40110000
            or 0x3FFE8000 <= word < 0x40000000)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    require_hook = "--require-hook" in sys.argv
    symbols = []
    for line in open(args[0], encoding="utf-8", errors="replace"):
        parts = line.rstrip("\n").split(" ", 2)
        if len(parts) == 3 and parts[1] in "tTwW":
            symbols.append((int(parts[0], 16), parts[2]))
    symbols.sort()
    addresses = [a for a, _ in symbols]
    segs = segments(open(args[1], "rb").read())
    if not segs or not symbols:
        sys.exit("check_entry_points: no code segment or no symbols found, cannot check")

    def read(address, length):
        for base, data in segs:
            if base <= address and address + length <= base + len(data):
                return data[address - base:address - base + length]
        return None

    bad = []
    checked = 0
    for address, name in symbols:
        raw = read(address, 4)
        if raw is None or name in NOT_FUNCTIONS:
            continue
        checked += 1
        word = struct.unpack("<I", raw)[0]
        if is_address(word):
            bad.append("%s at 0x%08x starts with 0x%08x" % (name, address, word))

    print("check_entry_points: %d functions checked" % checked)
    for line in bad:
        print("  DATA AT ENTRY: " + line)

    hook_ok = True
    if require_hook:
        hook = [a for a, n in symbols if n == HOOK]
        begin = [a for a, n in symbols if n == BEGIN]
        hook_ok = False
        if hook and begin:
            start = begin[0]
            end = addresses[bisect.bisect_right(addresses, start)]
            body = read(start, end - start) or b""
            for i in range(len(body) - 2):
                pc = start + i
                b0, b1, b2 = body[i], body[i + 1], body[i + 2]
                if b0 & 0x0F == 0x01:                                  # l32r
                    literal = ((pc + 3) & ~3) + (((b1 | b2 << 8) - 0x10000) << 2)
                    raw = read(literal, 4)
                    if raw and struct.unpack("<I", raw)[0] == hook[0]:
                        hook_ok = True
                if b0 & 0x3F == 0x05:                                  # call0
                    offset = (b0 | b1 << 8 | b2 << 16) >> 6
                    if offset & 0x20000:
                        offset -= 0x40000
                    if (pc & ~3) + 4 + (offset << 2) == hook[0]:
                        hook_ok = True
        print("check_entry_points: hook %s" % ("is called from " + BEGIN if hook_ok else "NOT FOUND in " + BEGIN))

    if bad or not hook_ok:
        sys.exit(1)
    print("check_entry_points: ok")


if __name__ == "__main__":
    main()
