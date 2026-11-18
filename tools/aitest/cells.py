#!/usr/bin/env python3
"""Per-cell comparisons of experiment games (batch SG-T, E3 and E4).

usage:
  cells.py paired DIR [DIR ...] --base LABEL [--games REGEX] [--exclude REGEX] [--turns 42,100,200] [--fields mines,mined_raw]
      per label other than the base: for each (map, seed, slot) cell the value of the label's team and of the base team
      of the same cell, at the checkpoint turns (the last row at or before the turn when the game ended earlier), and
      the paired mean difference over the cells.
  cells.py score DIR [DIR ...] [--best-raw N] [--round-prefix e4r1_]
      E4: games with ids  e4rN_<name>_<map>_s<seed>_slot<k>. Per name and cell the score
      mean(min(mines42/14,1.5), min(mines100/30,1.5), min(mined_raw200/best_raw,1.5)), the guards (eliminated,
      relative asset value at 200, units_combat at 150 against the Balanced teams of the same game), and the
      comparison of every name with `incumbent`.

A team that is alive when its game ended early (opponents eliminated) keeps its last values for the later turns; a team
that is eliminated has asset_value 0 and mines 0 at the end.
"""
import argparse
import glob
import os
import re
import statistics
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import aggregate  # noqa: E402
import resultversion  # noqa: E402

FIELDS = aggregate.FIELDS


PARTIAL = False  # --partial: also games without a final record (timeouts, crashes), up to their last turn


def load_partial(path):
    import json
    config = {}
    cp = path[:-len(".jsonl")] + ".json"
    if os.path.exists(cp):
        config = json.load(open(cp))
    rows = []
    for line in open(path):
        try:
            row = json.loads(line)
        except ValueError:
            continue
        if not row.get("config"):
            rows.append(row)
    return (config, rows) if rows else None


def load(dirs, games_re="", exclude_re=""):
    """[(gid, config, {team: [rows by turn]})] of the finished games"""
    out = []
    paths = [path for d in dirs for path in sorted(glob.glob(os.path.join(d, "*.jsonl")))
             if os.path.basename(path) != "failures.jsonl"]
    paths, newest_version, left_out = resultversion.keep_newest(paths)
    resultversion.report_left_out(newest_version, left_out)
    for path in paths:
        gid = os.path.basename(path)[:-len(".jsonl")]
        if (games_re and not re.search(games_re, gid)) or (exclude_re and re.search(exclude_re, gid)):
            continue
        loaded = aggregate.load_game(path) or (load_partial(path) if PARTIAL else None)
        if not loaded:
            continue
        config, rows = loaded
        teams = defaultdict(dict)  # team -> turn -> row
        for r in rows:
            r = dict(r)
            r["capacity"] = r["capacity_raw"] + r["capacity_fuel"] + r["capacity_gold"]
            r["turrets"] = r["turrets_gun"] + r["turrets_aa"] + r["turrets_missile"] + r["turrets_artillery"]
            for k in FIELDS:
                r.setdefault(k, 0)
            if not r.get("final"):
                teams[r["team"]][r["turn"]] = r
        out.append((gid, config, teams))
    return out


def at(team_rows, turn):
    """the row at the turn, or the last row before it; None when the team has no row before the turn"""
    if not team_rows:
        return None
    t = max((k for k in team_rows if k <= turn), default=None)
    return team_rows[t] if t is not None else None


def rel_asset(teams, team, turn):
    total = 0
    for rows in teams.values():
        r = at(rows, turn)
        total += r["asset_value"] if r else 0
    r = at(teams[team], turn)
    return (r["asset_value"] * len(teams) / total) if r and total else 0.0


def cell_key(config, team):
    return (str(config.get("world")).split(".")[0], config.get("seed"), team + 1)


def paired(args):
    games = load(args.dirs, args.games, args.exclude)
    turns = [int(x) for x in args.turns.split(",")]
    fields = args.fields.split(",")
    by_label = defaultdict(dict)  # label -> cell -> (teams, team, gid)
    for gid, config, teams in games:
        for team in teams:
            label = [r for r in teams[team].values()][0]["label"]
            by_label[label][cell_key(config, team)] = (teams, team, gid)
    base = by_label.get(args.base, {})
    for label in sorted(by_label):
        if label == args.base:
            continue
        print("\n### %s against %s\n" % (label, args.base))
        print("| field | turn | " + " | ".join("%s/%s/slot%d" % k for k in sorted(set(by_label[label]) & set(base))) +
              " | mean difference |")
        cells = sorted(set(by_label[label]) & set(base))
        print("|---|---|" + "---|" * (len(cells) + 1))
        for f in fields:
            for t in turns:
                cols = []
                diffs = []
                for c in cells:
                    teams, team, _ = by_label[label][c]
                    bteams, bteam, _ = base[c]
                    if f == "rel_asset":
                        a, b = rel_asset(teams, team, t), rel_asset(bteams, bteam, t)
                    else:
                        ra, rb = at(teams[team], t), at(bteams[bteam], t)
                        a, b = (ra[f] if ra else 0), (rb[f] if rb else 0)
                    diffs.append(a - b)
                    cols.append("%s vs %s" % (("%.2f" % a).rstrip("0").rstrip("."), ("%.2f" % b).rstrip("0").rstrip(".")))
                print("| %s | %d | %s | %+.1f (%d) |" % (f, t, " | ".join(cols), statistics.mean(diffs) if diffs else 0,
                                                       len(diffs)))


def best_raw(dirs):
    best = 0
    for gid, config, teams in load(dirs):
        for rows in teams.values():
            r = at(rows, 200)
            if r and r["turn"] >= 190:
                best = max(best, r["mined_raw"])
    return best


def score_of(teams, team, best):
    def v(turn, field):
        r = at(teams[team], turn)
        return r[field] if r else 0
    parts = [min(v(42, "mines") / 14.0, 1.5), min(v(100, "mines") / 30.0, 1.5), min(v(200, "mined_raw") / best, 1.5)]
    return statistics.mean(parts), parts


def score(args):
    best = args.best_raw or best_raw(args.e1_dirs)
    games = load(args.dirs, args.games or "^e4r", args.exclude)
    print("best mined_raw at turn 200 seen in E1: %d (game rows ending before turn 190 do not count)\n" % best)
    res = defaultdict(dict)  # name -> cell -> dict
    for gid, config, teams in games:
        m = re.match(r"e4r(\d+)_(.+)_([a-z0-9]+)_s(\d+)_slot(\d)$", gid)
        if not m:
            continue
        rnd, name, world, seed, slot = m.groups()
        team = int(slot) - 1
        if team not in teams:
            continue
        s, parts = score_of(teams, team, best)
        last = max(teams[team])
        elim = any(r["eliminated"] for r in teams[team].values())
        # last row of the game: eliminated teams have eliminated=1 in their last row
        bal = [t for t in teams if t != team and "Balanced" in [r for r in teams[t].values()][0]["label"]]
        bal_units = [at(teams[t], 150)["units_combat"] for t in bal if at(teams[t], 150)]
        r150 = at(teams[team], 150)
        res[name][(world, slot)] = {
            "score": s, "parts": parts, "elim": elim, "rel200": rel_asset(teams, team, 200), "last": last,
            "units150": r150["units_combat"] if r150 else 0, "bal150": statistics.mean(bal_units) if bal_units else 0,
            "mines": [at(teams[team], t)["mines"] if at(teams[team], t) else 0 for t in (42, 100, 200)],
            "raw": [at(teams[team], t)["mined_raw"] if at(teams[team], t) else 0 for t in (42, 100, 200)],
            "gid": gid}
    inc = res.get("incumbent", {})
    print("| name | cells | mean score | mines 42/100/200 | mined_raw 42/100/200 | rel asset 200 | combat units 150 (Balanced) | eliminated | cells won against incumbent | guards |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    for name in sorted(res, key=lambda n: (n != "incumbent", n)):
        cells = res[name]
        sc = statistics.mean(c["score"] for c in cells.values())
        mm = [statistics.mean(c["mines"][i] for c in cells.values()) for i in range(3)]
        rr = [statistics.mean(c["raw"][i] for c in cells.values()) for i in range(3)]
        rel = statistics.mean(c["rel200"] for c in cells.values())
        u = statistics.mean(c["units150"] for c in cells.values())
        b = statistics.mean(c["bal150"] for c in cells.values())
        el = sum(1 for c in cells.values() if c["elim"])
        wins = sum(1 for k, c in cells.items() if k in inc and c["score"] > inc[k]["score"])
        common = sum(1 for k in cells if k in inc)
        guards = ""
        if name != "incumbent" and inc:
            increl = statistics.mean(inc[k]["rel200"] for k in cells if k in inc) if common else 0
            inc_el = sum(1 for k, c in inc.items() if k in cells and c["elim"])
            ok = [el <= inc_el, rel >= 0.9 * increl, b == 0 or u >= 0.6 * b]
            guards = "elim %s, assets %s, units %s" % tuple("ok" if x else "FAIL" for x in ok)
        print("| %s | %d | %.3f | %.1f / %.1f / %.1f | %.0f / %.0f / %.0f | %.2f | %.0f (%.0f) | %d | %d of %d | %s |" % (
            name, len(cells), sc, *mm, *rr, rel, u, b, el, wins, common, guards))
    print("\nper cell score (mines 42, 100, 200 / mined_raw 200):\n")
    cellkeys = sorted({k for c in res.values() for k in c})
    print("| name | " + " | ".join("%s slot%s" % k for k in cellkeys) + " |")
    print("|---|" + "---|" * len(cellkeys))
    for name in sorted(res, key=lambda n: (n != "incumbent", n)):
        print("| %s | %s |" % (name, " | ".join(
            ("%.2f (%d/%d/%d, raw %d, last turn %d%s)" % (res[name][k]["score"], *res[name][k]["mines"],
                                                           res[name][k]["raw"][2], res[name][k]["last"],
                                                           ", ELIM" if res[name][k]["elim"] else "")
             if k in res[name] else "-") for k in cellkeys)))


def main():
    p = argparse.ArgumentParser()
    p.add_argument("mode", choices=["paired", "score"])
    p.add_argument("dirs", nargs="+")
    p.add_argument("--base", default="Early Economy")
    p.add_argument("--games", default="")
    p.add_argument("--exclude", default="")
    p.add_argument("--turns", default="42,100,200")
    p.add_argument("--fields", default="mines,mined_raw")
    p.add_argument("--best-raw", type=int, default=0)
    p.add_argument("--e1-dirs", nargs="*", default=[os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                                                 "results", "sg1")])
    p.add_argument("--partial", action="store_true", help="include games without a final record")
    args = p.parse_args()
    global PARTIAL
    PARTIAL = args.partial
    (paired if args.mode == "paired" else score)(args)


if __name__ == "__main__":
    main()
