#!/usr/bin/env python3
"""Demo data only (screenshots): prepends 7 days of plausible temperature history to the
history files the dev server's daemon has written, one row every 10 minutes.
usage: seed_history.py <var dir>"""
import math, os, random, sys

hist = os.path.join(sys.argv[1], "history")
random.seed(7)
for name in sorted(os.listdir(hist)):
    if not name.endswith(".csv"):
        continue
    path = os.path.join(hist, name)
    rows = [l.rstrip("\n") for l in open(path) if l.strip()]
    if not rows:
        continue
    last = rows[0].split(",")
    t0, base = int(last[0]), int(last[1] or 35)
    phase = random.uniform(0, math.pi)
    seeded = []
    for i in range(7 * 144, 0, -1):
        t = t0 - i * 600
        day = math.sin(2 * math.pi * (t % 86400) / 86400 + phase)
        temp = round(base - 2 + 2.5 * day + random.uniform(-0.6, 0.6))
        seeded.append(",".join([str(t), str(temp)] + last[2:]))
    with open(path, "w") as f:
        f.write("\n".join(seeded + rows) + "\n")
