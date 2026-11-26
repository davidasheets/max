#!/usr/bin/env python3
"""Same game, same result: compares the copies of games played more than once ("repeat" in the spec, ids ending in
_rep2, _rep3 ...) turn by turn. A computer-only game with the same seed must play out the same every time; a difference
is randomness in the game or the AI that the seed does not fix (noisier tests, and in network games possibly a desync).

usage: same_result.py RESULTS_DIR [RESULTS_DIR ...]   (e.g. tools/aitest/results/p5_g_same)

For every game with copies it prints "same" or the first turn, team and value that differ (all values of the per-turn
records except the times). Exit status 1 when a copy differs.
"""
import glob
import json
import os
import re
import sys

# the times of a turn differ from run to run
IGNORED = {"wall_ms", "turn_ms"}


def records(path):
    """the per-turn records of a game, keyed by (turn, team, final)"""
    out = {}
    with open(path) as f:
        for line in f:
            if '"turn"' not in line:
                continue
            try:
                record = json.loads(line)
            except ValueError:
                continue
            out[(record.get("turn"), record.get("team"), bool(record.get("final")))] = record
    return out


def first_difference(a, b):
    """None when the same, else (turn, team, key, value a, value b)"""
    for key in sorted(set(a) | set(b), key=lambda k: (k[0] or 0, k[2], k[1] or 0)):
        if key not in a or key not in b:
            return key[0], key[1], "record", "present" if key in a else "missing", "present" if key in b else "missing"
        ra, rb = a[key], b[key]
        for field in sorted(set(ra) | set(rb)):
            if field in IGNORED:
                continue
            if ra.get(field) != rb.get(field):
                return key[0], key[1], field, ra.get(field), rb.get(field)
    return None


def compare(results_dir):
    copies = {}
    for path in sorted(glob.glob(os.path.join(results_dir, "*.jsonl"))):
        name = os.path.basename(path)[:-len(".jsonl")]
        match = re.match(r"(.*)_rep(\d+)$", name)
        if match:
            copies.setdefault(match.group(1), []).append(path)
    same = differ = 0
    lines = []
    for game, paths in sorted(copies.items()):
        first = os.path.join(results_dir, game + ".jsonl")
        if not os.path.exists(first):
            continue
        base = records(first)
        for path in paths:
            other = records(path)
            if not base or not other:
                continue
            turns = min(max(k[0] or 0 for k in base), max(k[0] or 0 for k in other))
            diff = first_difference(base, other)
            label = os.path.basename(path)[:-len(".jsonl")]
            if diff is None:
                same += 1
                lines.append("same    %s (%d turns)" % (label, turns))
            else:
                differ += 1
                turn, team, field, va, vb = diff
                lines.append("DIFFERS %s: turn %s team %s %s: %s / %s" % (label, turn, team, field, str(va)[:60],
                                                                          str(vb)[:60]))
    return same, differ, lines


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    any_differ = False
    for results_dir in sys.argv[1:]:
        same, differ, lines = compare(results_dir)
        print("%s: %d copies the same, %d differ" % (os.path.basename(os.path.normpath(results_dir)), same, differ))
        for line in lines:
            print("  " + line)
        any_differ = any_differ or differ > 0
    sys.exit(1 if any_differ else 0)


if __name__ == "__main__":
    main()
