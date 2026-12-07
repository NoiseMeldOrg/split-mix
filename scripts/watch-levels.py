#!/usr/bin/env python3
"""Wait for sound in a running Split Mix, then print the levels and the settings together.

Use it when a person plays a note and you want to know what Split Mix did with it: start this
first, then ask for the note. It reads the meters and the mute, solo and A/B settings at the
same moment, so the two can be compared. (On 2026-12-07 a test went wrong twice: the watch
started after the note, and the settings were read half a minute after the levels.)

Split Mix must run with Settings -> Local control on.

Usage: scripts/watch-levels.py [wait_seconds] [listen_seconds]      (60 and 5 if you give none)
"""
import json, shutil, subprocess, sys, time

ctl = shutil.which("splitmix-ctl") or "/usr/local/bin/splitmix-ctl"
wait_s = float(sys.argv[1]) if len(sys.argv) > 1 else 60
listen_s = float(sys.argv[2]) if len(sys.argv) > 2 else 5

def read(command):
    out = subprocess.run([ctl, command], capture_output=True, text=True, timeout=5).stdout
    try:
        return json.loads(out)
    except json.JSONDecodeError:
        sys.exit("splitmix-ctl gave no answer. Is Split Mix running, with Local control on?\n" + out.strip())

def loudest(meters):
    return {k: max(v["leftDb"], v["rightDb"], v["peakDb"]) for k, v in meters.items() if isinstance(v, dict) and "peakDb" in v}

start = time.time()
heard_at = None
seen = {}
while True:
    now = time.time()
    if heard_at is None and now - start > wait_s:
        print(f"no sound in {wait_s:.0f} s")
        break
    if heard_at is not None and now - heard_at > listen_s:
        break
    levels = loudest(read("meters"))
    if heard_at is None and any(x > -70 for x in levels.values()):
        heard_at = now
        print(f"sound started after {now - start:.1f} s")
    if heard_at is not None:
        state = read("state")
        again = loudest(read("meters"))
        p = {x["id"]: x["text"] for x in state["params"]}
        key = (state["heardSide"], round(state["morph"]), p["clean_mute"], p["amp_mute"], p["room_mute"],
               p["clean_solo"], p["amp_solo"], p["room_solo"], p["amp_on"], p["room_on"], state.get("bypass"))
        best = seen.setdefault(key, {})
        for k in levels:
            best[k] = max(best.get(k, -120.0), levels[k], again.get(k, -120.0))
    time.sleep(0.15)

# One block for each set of settings that was heard. -120 dB means silent.
for key, best in seen.items():
    print("side %s, morph %s%% | mute Clean/Amp/Room %s %s %s | solo %s %s %s | amp on %s, room on %s, bypass %s" % key)
    print("   loudest, in dB:", {k: round(v, 1) for k, v in best.items()})
