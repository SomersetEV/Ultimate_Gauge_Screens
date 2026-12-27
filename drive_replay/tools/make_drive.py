"""Turn a SavvyCAN CSV of a ZombieVerter + Leaf inverter drive into src/drive_data.h.

    python tools/make_drive.py "<log.csv>" --start 24 --end 345

Times are seconds from the log's start. Uses the logged motor rpm (0x1DA), motor and
inverter temperature (0x55A), battery current and voltage (0x1DB) and SOC (0x355).
"""
import argparse, os, statistics as st

ap = argparse.ArgumentParser()
ap.add_argument("log")
ap.add_argument("--start", type=float, default=0)
ap.add_argument("--end", type=float, default=1e9)
ap.add_argument("--stops", action="store_true", help="only list the standstills, to pick start and end")
a = ap.parse_args()
STEP = 0.05

def signed(v, bits):
    return v - (1 << bits) if v >> (bits - 1) else v

rows = []
for line in open(a.log, errors="ignore"):
    p = line.split(",")
    try:
        rows.append((int(p[0]) / 1e6, int(p[1], 16), [int(x, 16) for x in p[6:14] if x.strip()]))
    except (ValueError, IndexError):
        continue
# SavvyCAN can put a few frames from the previous capture first: keep what follows the last step back
cut = max([i for i in range(1, len(rows)) if rows[i][0] < rows[i - 1][0] - 1], default=0)
rows = rows[cut:]
t0 = rows[0][0]

bins, cur = {}, {}
for t, i, d in rows:
    b = bins.setdefault(int((t - t0) / STEP), {"rpm": [], "amps": [], "volts": []})
    if i == 0x1DA and len(d) >= 6:
        v = signed((d[4] << 7) | (d[5] >> 1), 15)
        if abs(v) < 15000:              # 0x3FFF is the inverter's "not valid"
            b["rpm"].append(v)
    elif i == 0x1DB and len(d) >= 4:
        b["amps"].append(signed((d[0] << 3) | (d[1] >> 5), 11) * 0.5)   # negative = discharging
        b["volts"].append(((d[2] << 2) | (d[3] >> 6)) * 0.5)
    elif i == 0x55A and len(d) >= 3:
        b["motor"], b["inv"] = round((d[1] - 32) / 1.8), round((d[2] - 32) / 1.8)
    elif i == 0x355 and len(d) >= 2:
        b["soc"] = d[0] | d[1] << 8

out, cur, gaps = [], {}, 0
for n in range(max(bins) + 1):
    b = bins.get(n, {})
    gaps += not b.get("rpm")
    for k in ("rpm", "amps", "volts"):
        if b.get(k):
            cur[k] = st.mean(b[k])
    for k in ("motor", "inv", "soc"):
        if k in b:
            cur[k] = b[k]
    if len(cur) == 6:
        out.append((n * STEP, dict(cur)))

if a.stops:
    s = None
    for t, c in out + [(0, {"rpm": 999})]:
        if abs(c["rpm"]) < 5:
            s = s if s is not None else t
            last = t
        elif s is not None:
            print(f"standstill {s:.2f} to {last:.2f}")
            s = None
    raise SystemExit

out = [(t, c) for t, c in out if a.start <= t <= a.end]
# Gear: reverse for a backwards run that really gets going, not for rolling back a little
rpm = [c["rpm"] for _, c in out]
gear, n = [1] * len(out), 0
while n < len(out):
    if rpm[n] < -5:
        m = n
        while m < len(out) and rpm[m] < -5:
            m += 1
        if min(rpm[n:m]) < -60:
            gear[n:m] = [-1] * (m - n)
        n = m
    n += 1

with open(os.path.join(os.path.dirname(__file__), "..", "src", "drive_data.h"), "w", newline="\n") as f:
    f.write(f"// Made by tools/make_drive.py from {os.path.basename(a.log)}, {out[0][0]:.2f} to {out[-1][0]:.2f} s\n#pragma once\n#include <stdint.h>\n\n")
    f.write(f"#define DRIVE_STEP_MS {int(STEP * 1000)}\n")
    f.write("struct Sample { int16_t rpm, deciamps, decivolts; int8_t inv_c, motor_c, soc, gear; };\n\nstatic const Sample DRIVE[] = {\n")
    for (t, c), g in zip(out, gear):
        f.write("{%d,%d,%d,%d,%d,%d,%d},\n" % (round(c["rpm"]), round(c["amps"] * 10), round(c["volts"] * 10), c["inv"], c["motor"], c["soc"], g))
    f.write("};\n")
R = [c["rpm"] for _, c in out]; A = [c["amps"] for _, c in out]
print(f"{len(out)} samples, {len(out)*STEP:.0f} s, {gaps} empty steps in the log; rpm {min(R):.0f}..{max(R):.0f}, "
      f"amps {min(A):.0f}..{max(A):.0f}, in reverse {gear.count(-1)*STEP:.1f} s, "
      f"motor revolutions {sum(abs(r) for r in R)*STEP/60:.0f}")
