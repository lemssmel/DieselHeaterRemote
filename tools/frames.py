#!/usr/bin/env python3
"""Räknar hela 33-bitarsramar i inspelningar från rtl_433, per fil och kod.

Användning: python3 tools/frames.py private/recordings/*.cu8
"""
import collections
import json
import subprocess
import sys

DECODER = "n=heater,m=OOK_PWM,s=256,l=747,r=7186,g=751,t=196,y=0"

for path in sys.argv[1:]:
    result = subprocess.run(["rtl_433", "-r", path, "-R", "0", "-X", DECODER, "-F", "json"],
                            capture_output=True, text=True)
    if result.returncode:
        sys.exit(f"{path}: rtl_433 misslyckades\n{result.stderr}")
    frames = collections.Counter()
    for line in result.stdout.splitlines():
        for row in json.loads(line).get("rows", []) if line.startswith("{") else []:
            if row["len"] == 33:
                frames[row["data"]] += 1
    print(path.rsplit("/", 1)[-1], ", ".join(f"{code}: {n}" for code, n in frames.items()) or "inga hela ramar")
