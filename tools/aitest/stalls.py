#!/usr/bin/env python3
"""Stall report of an experiment folder written by run.py (batch SG-T, Part B of docs/plans/batch-sg-tests.md).

usage: stalls.py DIR [DIR ...] [--out PREFIX] [--label TEXT] [--games REGEX] [--exclude REGEX]

Input: the DIR/ID.jsonl metrics and the DIR/ID.log game logs. Output: PREFIX-stalls.md and PREFIX-stalls.csv (default
PREFIX = DIR/ for one folder, so DIR/stalls.md and DIR/stalls.csv). --label limits the report to labels that
contain TEXT, --games / --exclude select games by id (for example to keep the 4 x Early Economy games apart).
power_short is 1 when a mine or factory is switched off by the production manager (eco-spheres are reported apart
in ecospheres_off, the computer switches them off on purpose; games run before this change counted them).
slow_turn is a property of the whole game (turn_ms is the same for all teams).

For every team of every game:
- reason shares: the share of the turns of each phase (1-42, 43-100, 101-175, 176-250) with each `mining:` reason of
  the "AI economy:" log lines (production covers the needs, no known site, ...);
- detectors, each reported as first turn, number of turns and, per label, the share of team-games in which it fired.
  A detector with a minimum length counts the turns of the runs that reach the length, the first turn is the start
  of the first such run: plateau (no new mine for 25 turns while a constructor lives), starved queue (mines_waiting
  3+ for 15 turns), no builder (constructors 0 for 10), no surveyor (surveyors 0 for 10), full storage (stored_raw
  at least 90% of storage_raw for 10 turns; also the sum of mined_raw over those turns, the material lost at most),
  idle builders (builders_idle 2+ for 10), power (power_short 1 for 5), end estimate (turns_left below 25),
  slow turn (turn_ms above 60000; a game killed by the timeout is listed with its last turn);
- the growth rate: mines gained per 10 turns in each phase.
"""
import argparse
import csv
import glob
import json
import os
import re
import statistics
import sys
from collections import defaultdict

import resultversion

PHASES = [(1, 42), (43, 100), (101, 175), (176, 250)]
REASONS = ["production covers the needs", "no known site", "every constructor has enough jobs",
           "too close to the end of the game", "too few mines for a factory", "other building jobs first",
           "maximum mines reached", "mine planned", "other"]
DETECTORS = ["plateau", "starved queue", "no builder", "no surveyor", "full storage", "idle builders", "power",
             "end estimate", "slow turn"]
LOG_RE = re.compile(r"AI economy: team (\d+) turn (\d+): .* mining: (.*)\.\s*$")


def reason_key(text):
    text = text.strip()
    if text.startswith("mine planned"):
        return "mine planned"
    return text if text in REASONS else "other"


def load_jsonl(path):
    """({team: {turn: row}}, {team: label}, final rows {team: row}, config lines)"""
    turns = defaultdict(dict)
    labels = {}
    final = {}
    configs = {}
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                r = json.loads(line)
            except ValueError:
                continue
            if r.get("config"):
                configs[r["team"]] = r
                labels[r["team"]] = r["label"]
                continue
            labels[r["team"]] = r["label"]
            if r.get("final"):
                final[r["team"]] = r
            else:
                turns[r["team"]][r["turn"]] = r
    return turns, labels, final, configs


def runs(flags, minimum):
    """flags: list of (turn, bool) in turn order. -> (first turn, turns in runs of at least `minimum`, run list)"""
    result = []
    start = None
    length = 0
    for turn, flag in flags + [(None, False)]:
        if flag:
            if start is None:
                start = turn
            length += 1
        else:
            if start is not None and length >= minimum:
                result.append((start, length))
            start = None
            length = 0
    if not result:
        return None, 0, []
    return result[0][0], sum(n for _, n in result), result


def detect(series, last_turn):
    """series: list of rows in turn order (one team). -> {detector: (first, turns, extra)}"""
    out = {}
    alive = [r for r in series if not r["eliminated"]]

    # plateau: no new mine for 25 turns while at least one constructor lives
    best = 0
    last_new = alive[0]["turn"] if alive else 0
    flagged = []
    for r in alive:
        if r["mines"] > best:
            best = r["mines"]
            last_new = r["turn"]
        if r["turn"] - last_new >= 25 and r.get("constructors", 0) >= 1:
            flagged.append(r["turn"])
    out["plateau"] = (flagged[0] if flagged else None, len(flagged), "")

    def run_detector(name, cond, minimum, extra=None):
        first, count, found = runs([(r["turn"], cond(r)) for r in alive], minimum)
        text = ""
        if extra and found:
            text = extra(found)
        out[name] = (first, count, text)

    run_detector("starved queue", lambda r: r.get("mines_waiting", 0) >= 3, 15)
    run_detector("no builder", lambda r: r.get("constructors", 1) == 0, 10)
    run_detector("no surveyor", lambda r: r["surveyors"] == 0, 10)

    def lost(found):
        spans = [(s, s + n) for s, n in found]
        total = sum(r.get("mined_raw", 0) for r in alive if any(a <= r["turn"] < b for a, b in spans))
        return "mined %d" % total

    run_detector("full storage",
                 lambda r: r.get("storage_raw", 0) > 0 and r["stored_raw"] * 10 >= 9 * r["storage_raw"], 10, lost)
    run_detector("idle builders", lambda r: r.get("builders_idle", 0) >= 2, 10)
    run_detector("power", lambda r: r.get("power_short", 0) == 1, 5)
    run_detector("end estimate", lambda r: r.get("turns_left", 1000) < 25, 1)
    run_detector("slow turn", lambda r: r.get("turn_ms", 0) > 60000, 1)
    return out


def mines_at(series, turn):
    best = None
    for r in series:
        if r["turn"] <= turn:
            best = r["mines"]
    return best


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("dirs", nargs="+")
    parser.add_argument("--out", default=None)
    parser.add_argument("--label", default="")
    parser.add_argument("--games", default="", help="only games whose id matches this regular expression")
    parser.add_argument("--exclude", default="", help="skip games whose id matches this regular expression")
    args = parser.parse_args()

    prefix = args.out or (os.path.join(args.dirs[0], "") if len(args.dirs) == 1 else "stalls-")
    rows = []  # per team-game
    killed = []
    all_paths = [path for d in args.dirs for path in glob.glob(os.path.join(d, "*.jsonl"))
                 if os.path.basename(path) != "failures.jsonl"]
    kept_paths, newest_version, left_out = resultversion.keep_newest(all_paths)
    kept_paths = set(kept_paths)
    version_note = resultversion.note(newest_version, left_out)
    resultversion.report_left_out(newest_version, left_out)
    for d in args.dirs:
        failed = {}
        fpath = os.path.join(d, "failures.jsonl")
        if os.path.exists(fpath):
            for line in open(fpath):
                try:
                    e = json.loads(line)
                    failed[e["id"]] = e["reason"]
                except ValueError:
                    pass
        for path in sorted(glob.glob(os.path.join(d, "*.jsonl"))):
            if path not in kept_paths:
                continue
            gid = os.path.basename(path)[:-len(".jsonl")]
            if (args.games and not re.search(args.games, gid)) or (args.exclude and re.search(args.exclude, gid)):
                continue
            turns, labels, final, configs = load_jsonl(path)
            if not turns:
                continue
            complete = bool(final)
            log_path = path[:-len(".jsonl")] + ".log"
            shares = defaultdict(lambda: defaultdict(lambda: defaultdict(int)))  # team -> phase -> reason -> n
            if os.path.exists(log_path):
                with open(log_path, errors="replace") as f:
                    for line in f:
                        m = LOG_RE.search(line)
                        if m:
                            team, turn = int(m.group(1)) - 1, int(m.group(2))
                            for i, (a, b) in enumerate(PHASES):
                                if a <= turn <= b:
                                    shares[team][i][reason_key(m.group(3))] += 1
            if not complete:
                last = max(max(t) for t in turns.values())
                killed.append((gid, failed.get(gid, "no final record"), last))
            for team in sorted(turns):
                label = labels.get(team, "?")
                if args.label and args.label not in label:
                    continue
                series = [turns[team][t] for t in sorted(turns[team])]
                if team in final:
                    series.append(final[team])
                last_turn = series[-1]["turn"]
                det = detect(series, last_turn)
                growth = []
                bounds = [0] + [b for _, b in PHASES]
                for i in range(len(PHASES)):
                    a, b = bounds[i], bounds[i + 1]
                    if last_turn >= b:
                        ma, mb = (mines_at(series, a) if a > 0 else 0), mines_at(series, b)
                        growth.append((mb - (ma or 0)) * 10.0 / (b - a) if mb is not None else None)
                    else:
                        growth.append(None)
                rows.append({"game": gid, "team": team + 1, "label": label, "complete": complete,
                             "last_turn": last_turn, "det": det, "growth": growth,
                             "shares": {i: dict(shares[team][i]) for i in range(len(PHASES))}})

    if not rows:
        print("no games", file=sys.stderr)
        return 1

    with open(prefix + "stalls.csv", "w", newline="") as f:
        w = csv.writer(f)
        head = ["game", "team", "label", "complete", "last_turn"]
        for name in DETECTORS:
            head += [name + " first", name + " turns", name + " note"]
        head += ["growth %d-%d" % p for p in PHASES]
        for i, p in enumerate(PHASES):
            head += ["share %s %d-%d" % (r, p[0], p[1]) for r in REASONS]
        w.writerow(head)
        for r in rows:
            line = [r["game"], r["team"], r["label"], int(r["complete"]), r["last_turn"]]
            for name in DETECTORS:
                first, count, note = r["det"][name]
                line += ["" if first is None else first, count, note]
            line += ["" if g is None else "%.2f" % g for g in r["growth"]]
            for i in range(len(PHASES)):
                total = sum(r["shares"][i].values())
                line += ["%.3f" % (r["shares"][i].get(x, 0) / total) if total else "" for x in REASONS]
            w.writerow(line)

    by_label = defaultdict(list)
    for r in rows:
        by_label[r["label"]].append(r)
    out = ["# Stall report\n", "%d team-games in %d labels.\n" % (len(rows), len(by_label))]

    out.append("## Growth rate: mines gained per 10 turns (mean over team-games)\n")
    out.append("| label | n | " + " | ".join("turns %d-%d" % p for p in PHASES) + " |")
    out.append("|---|---|" + "---|" * len(PHASES))
    for label in sorted(by_label):
        cells = []
        for i in range(len(PHASES)):
            v = [r["growth"][i] for r in by_label[label] if r["growth"][i] is not None]
            cells.append("%.2f (n=%d)" % (statistics.mean(v), len(v)) if v else "-")
        out.append("| %s | %d | %s |" % (label, len(by_label[label]), " | ".join(cells)))

    out.append("\n## Reasons why no mine was planned: share of the logged turns of the phase\n")
    for i, p in enumerate(PHASES):
        out.append("\n### Turns %d-%d\n" % p)
        out.append("| label | log turns | " + " | ".join(REASONS) + " |")
        out.append("|---|---|" + "---|" * len(REASONS))
        for label in sorted(by_label):
            pooled = defaultdict(int)
            for r in by_label[label]:
                for k, n in r["shares"][i].items():
                    pooled[k] += n
            total = sum(pooled.values())
            if total:
                out.append("| %s | %d | %s |" % (label, total, " | ".join(
                    "%.0f%%" % (100.0 * pooled.get(x, 0) / total) for x in REASONS)))

    out.append("\n## Detectors per label\n")
    out.append("Cell: share of team-games in which it fired; median first turn; mean turns when it fired. "
               "Full storage also gives the material mined in those turns (mean over the team-games where it fired).\n")
    out.append("| label | n | " + " | ".join(DETECTORS) + " |")
    out.append("|---|---|" + "---|" * len(DETECTORS))
    for label in sorted(by_label):
        cells = []
        for name in DETECTORS:
            fired = [r for r in by_label[label] if r["det"][name][0] is not None]
            if not fired:
                cells.append("0%")
                continue
            share = 100.0 * len(fired) / len(by_label[label])
            first = statistics.median(r["det"][name][0] for r in fired)
            count = statistics.mean(r["det"][name][1] for r in fired)
            text = "%.0f%%, t%d, %.0f turns" % (share, first, count)
            if name == "full storage":
                vals = [int(r["det"][name][2].split()[1]) for r in fired if r["det"][name][2]]
                if vals:
                    text += ", lost at most %.0f" % statistics.mean(vals)
            cells.append(text)
        out.append("| %s | %d | %s |" % (label, len(by_label[label]), " | ".join(cells)))

    out.append("\n## Games killed or without a final record\n")
    if killed:
        out.append("| game | reason | last turn |")
        out.append("|---|---|---|")
        for gid, reason, last in killed:
            out.append("| %s | %s | %d |" % (gid, reason, last))
    else:
        out.append("None.")

    if version_note:
        out.append("\n" + version_note)
    with open(prefix + "stalls.md", "w") as f:
        f.write("\n".join(out) + "\n")
    print("wrote %sstalls.md and %sstalls.csv (%d team-games)" % (prefix, prefix, len(rows)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
