#!/usr/bin/env python3
"""Item 121: raid-loss audit of existing aitest results.

usage: raid_audit.py OUT.jsonl RESULTS_DIR [RESULTS_DIR ...]

Resumable: appends rows to OUT.jsonl and the games read to OUT.jsonl.done, and stops after AUDIT_SECONDS (default 150),
so it can run in steps; run it again until it reports 0 left. Results in docs/plans/raid-audit-121.md.

For every team of every game (one jsonl per game): mines and builders lost (cumulative counters mines_lost,
builders_lost) at turns 50, 100, 150 and at the end, mines owned at those turns, losses_value, and the outcome
(final asset share of the game, best assets, not eliminated). Writes one row per team-game.
"""
import glob
import json
import os
import sys

CHECK_TURNS = (50, 100, 150)


def game_rows(path):
    teams = {}
    finals = {}
    with open(path) as f:
        for line in f:
            if '"turn"' not in line:
                continue
            try:
                r = json.loads(line)
            except ValueError:
                continue
            t = r.get("team")
            if t is None:
                continue
            if r.get("final"):
                finals[t] = r
                continue
            teams.setdefault(t, []).append(r)
    if not finals:
        return []
    total_assets = sum(max(0, f.get("asset_value", 0)) for f in finals.values()) or 1
    best = max(f.get("asset_value", 0) for f in finals.values())
    rows = []
    for t, fin in finals.items():
        recs = sorted(teams.get(t, []), key=lambda r: r["turn"])
        row = {
            "game": os.path.basename(path)[:-6],
            "dir": os.path.basename(os.path.dirname(path)),
            "team": t,
            "teams": len(finals),
            "label": fin.get("label", ""),
            "last_turn": fin.get("turn", 0),
            "asset_share": max(0, fin.get("asset_value", 0)) / total_assets,
            "best": fin.get("asset_value", 0) == best,
            "eliminated": fin.get("eliminated", 0),
            "mines_lost_end": fin.get("mines_lost", 0),
            "builders_lost_end": fin.get("builders_lost", 0),
            "losses_value_end": fin.get("losses_value", 0),
            "first_hit_turn": fin.get("first_hit_turn", 0),
        }
        for ct in CHECK_TURNS:
            before = [r for r in recs if r["turn"] <= ct]
            last = before[-1] if before else None
            row["mines_lost_%d" % ct] = last.get("mines_lost", 0) if last else None
            row["builders_lost_%d" % ct] = last.get("builders_lost", 0) if last else None
            row["losses_value_%d" % ct] = last.get("losses_value", 0) if last else None
            row["mines_%d" % ct] = last.get("mines", 0) if last else None
            row["builders_%d" % ct] = last.get("builders", 0) if last else None
            row["reached_%d" % ct] = bool(recs) and recs[-1]["turn"] >= ct
        rows.append(row)
    return rows


def main():
    """resumable: appends rows to OUT.jsonl, the done files to OUT.done, stops after AUDIT_SECONDS (default 150)"""
    import time
    out = sys.argv[1]
    limit = float(os.environ.get("AUDIT_SECONDS", "150"))
    start = time.time()
    done = set()
    if os.path.exists(out + ".done"):
        done = set(open(out + ".done").read().split("\n"))
    count = 0
    remaining = 0
    with open(out, "a") as rows_file, open(out + ".done", "a") as done_file:
        for d in sys.argv[2:]:
            for path in sorted(glob.glob(os.path.join(d, "**", "*.jsonl"), recursive=True)):
                if "/crashes/" in path or path.endswith(".partial.jsonl") or "failures" in path or path in done:
                    continue
                if time.time() - start > limit:
                    remaining += 1
                    continue
                try:
                    for row in game_rows(path):
                        rows_file.write(json.dumps(row) + "\n")
                except OSError:
                    pass
                done_file.write(path + "\n")
                count += 1
    print(count, "games read,", remaining, "left")


if __name__ == "__main__":
    main()
