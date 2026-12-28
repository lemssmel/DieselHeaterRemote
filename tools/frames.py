#!/usr/bin/env python3
"""Avkodar originalkontrollens ramar direkt ur IQ-inspelningar (.cu8, 1 Msps).

Användning: python3 tools/frames.py private/recordings/*.cu8

Visar knappens namn om koden finns i include/heater_codes.hpp, annars OKÄND.
"""
import collections
import pathlib
import re
import sys

import numpy as np

BITS = 33
FRAME_GAP = 1600  # us. Pausen mellan två bitar är högst cirka 750 us.


def known_codes():
    path = pathlib.Path(__file__).resolve().parents[1] / "include/heater_codes.hpp"
    text = path.read_text() if path.exists() else ""
    return {format(int(code, 16) >> 3, f"0{BITS}b"): name
            for name, code in re.findall(r"Code(\w+) = 0x([0-9A-Fa-f]{9})\b", text)}


def pulses(path):
    """Start och slut för varje puls, i us."""
    iq = np.fromfile(path, dtype=np.uint8).astype(np.float32) - 127.5
    level = np.hypot(iq[0::2], iq[1::2][:len(iq[0::2])])
    level = np.convolve(level, np.ones(40) / 40, "same")
    low, high = np.percentile(level, 5), np.percentile(level, 99.5)
    if high < 1.8 * low:
        return []
    on = level > (low + high) / 2
    edges = np.flatnonzero(np.diff(on.astype(np.int8)))
    if on[0]:
        edges = edges[1:]
    return [(a, b) for a, b in zip(edges[0::2], edges[1::2]) if b - a > 100]


def frames(path):
    result, bits, previous = [], "", None
    for start, end in pulses(path):
        if previous is not None and start - previous > FRAME_GAP:
            result.append(bits)
            bits = ""
        width = end - start
        bits += "1" if 150 < width < 450 else "0" if 600 < width < 900 else "?"
        previous = end
    return result + [bits] if bits else result


codes = known_codes()
total = collections.Counter()
for path in sys.argv[1:]:
    count = collections.Counter()
    for bits in frames(path):
        if len(bits) != BITS:
            count["ofullständig"] += 1
        else:
            count["störd" if "?" in bits else codes.get(bits, "OKÄND")] += 1
    total += count
    print(pathlib.Path(path).name, ", ".join(f"{name}: {n}" for name, n in count.items()) or "ingen tydlig signal")
print("Totalt:", ", ".join(f"{name}: {n}" for name, n in total.items()) or "inget")
