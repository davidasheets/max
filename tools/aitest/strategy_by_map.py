#!/usr/bin/env python3
"""Strategy by map kind (item 193): how each strategy did on continent, mixed and island maps.

usage: strategy_by_map.py RESULTS_FOLDER [RESULTS_FOLDER ...] [--maps DIR] [--out FILE] [--variants a,b]

Reads the final rows (*.jsonl) and game logs (*.log) of 4-team games. The strategy a team played is taken from its log
line "AI: team N plays clan C with strategy S" (a strategy the map rules out is replaced by another one; those teams are
counted under the strategy they played, followed by the arm name in brackets when the AI picked it). The map kind is the share of all land and
coast squares in the largest 8-connected land region, as in src/aiautostrategy.cpp: continent >= 65%, islands <= 45%,
mixed in between, read from the map files in --maps (default: data/ of AITEST_RUN_ROOT or localtest/run).

Per strategy, map kind and game variant: points share (team points / mean team points of its game, 1.00 = even),
asset share (asset value / mean of its game) and wins (most points, then most assets; even = 1 in 4), with standard
errors. Only results of the current AI version count.
"""
import argparse
import collections
import glob
import json
import os
import re
import statistics
import struct
import sys
from collections import deque

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))

NAMES = ["Auto", "Defensive", "Missiles", "Air", "Sea", "ScoutHorde", "TankHorde", "FastAttack", "CombinedArms",
         "Espionage", "Fortress", "EvolvedAuto", "Vanguard", "Apex", "Sovereign", "Builder", "Creeper"]


def ai_version():
    with open(os.path.join(REPO, "src", "ai_version.hpp")) as f:
        return int(re.search(r"AI_VERSION = (\d+);", f.read()).group(1))


def map_kind(path):
    """continent, mixed or islands, by the share of land in the largest land region"""
    b = open(path, "rb").read()
    if b[:3] not in (b"WRL", b"DMO"):
        return None
    o = 5
    w, h = struct.unpack_from("<hh", b, o)
    o += 4 + w * h
    tiles = struct.unpack_from("<%dh" % (w * h), b, o)
    o += 2 * w * h
    n = struct.unpack_from("<h", b, o)[0]
    o += 2 + n * 64 * 64 + 768
    passable = b[o:o + n]
    land = [passable[t] in (0, 2) for t in tiles]  # 0 land, 1 water, 2 coast, 3 blocked
    seen = [False] * (w * h)
    total = largest = 0
    for i in range(w * h):
        if seen[i] or not land[i]:
            continue
        q = deque([i])
        seen[i] = True
        size = 0
        while q:
            j = q.popleft()
            size += 1
            x, y = j % w, j // w
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < w and 0 <= ny < h:
                        k = ny * w + nx
                        if not seen[k] and land[k]:
                            seen[k] = True
                            q.append(k)
        total += size
        largest = max(largest, size)
    if total == 0 or largest * 100 <= total * 45:
        return "islands"
    return "continent" if largest * 100 >= total * 65 else "mixed"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folders", nargs="+")
    ap.add_argument("--maps")
    ap.add_argument("--out")
    ap.add_argument("--variants", default="standard,rich,poor", help="variant names of the specs (game ids)")
    args = ap.parse_args()

    maps_dir = args.maps
    if not maps_dir:
        root = os.environ.get("AITEST_RUN_ROOT") or os.path.join(REPO, "localtest", "run")
        maps_dir = os.path.join(root, "data")
    kinds = {}
    for p in glob.glob(os.path.join(maps_dir, "*.WRL")) + glob.glob(os.path.join(maps_dir, "*.wrl")):
        kinds[os.path.splitext(os.path.basename(p))[0].upper()] = map_kind(p)
    if not kinds:
        sys.exit("no map files in %s (use --maps)" % maps_dir)

    version = ai_version()
    res = collections.defaultdict(list)
    games = 0
    for folder in args.folders:
        for fn in glob.glob(os.path.join(folder, "*.jsonl")):
            spec = fn[:-6] + ".json"
            log = fn[:-6] + ".log"
            if not os.path.exists(spec) or not os.path.exists(log):
                continue
            g = json.load(open(spec))
            world = str(g.get("world", "")).upper().replace(".WRL", "")
            kind = kinds.get(world)
            rows = [json.loads(l) for l in open(fn) if '"final":1' in l]
            if kind is None or len(rows) != 4 or any(r.get("ai_version") != version for r in rows):
                continue
            played = {}
            for line in open(log, errors="replace"):
                m = re.search(r"AI: team (\d) plays clan \d+ with strategy (\d+)", line)
                if m:
                    played[int(m.group(1))] = (int(m.group(2)), "chosen by the player" in line)
            m = re.search(r"_s\d+_([a-z]+)_", os.path.basename(fn))
            variant = m.group(1) if m and m.group(1) in args.variants.split(",") else ""
            mp = statistics.mean(r["team_points"] for r in rows) or 1
            ma = statistics.mean(r["asset_value"] for r in rows) or 1
            best = max(rows, key=lambda r: (r["team_points"], r["asset_value"]))
            games += 1
            for r in rows:
                s, chosen = played.get(r["team"], (0, False))
                tag = r.get("label", "").split("+")[-1]
                name = NAMES[s] if s < len(NAMES) else str(s)
                if not chosen:
                    name += " (%s)" % tag
                v = (r["team_points"] / mp, r["asset_value"] / ma, 1.0 if r is best else 0.0)
                for k in (kind, "all"):
                    res[(variant, name, k)].append(v)

    def cell(v):
        if len(v) < 2:
            return "-"
        p = [x[0] for x in v]
        a = [x[1] for x in v]
        return "%.2f±%.2f / %.2f±%.2f / %2.0f%% n%d" % (
            statistics.mean(p), statistics.stdev(p) / len(v) ** 0.5, statistics.mean(a),
            statistics.stdev(a) / len(v) ** 0.5, 100 * statistics.mean(x[2] for x in v), len(v))

    out = ["# Strategy by map kind (AI version %d, %d games)" % (version, games), "",
           "points share ± se / asset share ± se / wins (even 25%) n; \"(arm)\": a strategy the AI picked for that arm", ""]
    for variant in sorted({k[0] for k in res}):
        out += ["## %s" % (variant or "games"), "", "| strategy | all | continent | mixed | islands |",
                "|---|---|---|---|---|"]
        names = sorted({k[1] for k in res if k[0] == variant},
                       key=lambda n: -statistics.mean(x[0] + x[1] for x in res[(variant, n, "all")]))
        for n in names:
            out.append("| %s | %s |" % (n, " | ".join(cell(res.get((variant, n, k), []))
                                                       for k in ("all", "continent", "mixed", "islands"))))
        out.append("")
    text = "\n".join(out)
    if args.out:
        open(args.out, "w").write(text)
    print(text)


if __name__ == "__main__":
    main()
