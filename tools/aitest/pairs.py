#!/usr/bin/env python3
"""Paired analysis of the B4 games (a variant against Balanced, slots swapped): per variant and map the mean difference
(variant minus Balanced) of the relative asset value, capacity, mines and factories at the end of the games, and the
number of games in which a team was eliminated (then the asset difference says who won a fight, not the economy).

usage: pairs.py results/b4.csv > results/b4_pairs.md
"""
import collections
import csv
import statistics as st
import sys

rows = [r for r in csv.DictReader(open(sys.argv[1])) if r["checkpoint"] == "final"]
games = collections.defaultdict(dict)
for r in rows:
    games[r["game"]][r["slot"]] = r
res = collections.defaultdict(lambda: collections.defaultdict(list))
for gid, t in games.items():
    if len(t) < 2:
        continue
    parts = gid.split("_")
    key = ("_".join(parts[1:-3]), parts[-3])
    vslot = "1" if gid.endswith("_a") else "2"
    v, b = t[vslot], t["2" if vslot == "1" else "1"]
    res[key]["rel"].append(float(v["rel_asset"]) - float(b["rel_asset"]))
    res[key]["cap"].append(int(v["capacity"]) - int(b["capacity"]))
    res[key]["mines"].append(int(v["mines"]) - int(b["mines"]))
    res[key]["fac"].append(int(v["factories"]) - int(b["factories"]))
    res[key]["elim"].append(int(v["eliminated"]) + int(b["eliminated"]))
print("| variant | map | games | rel asset diff | capacity diff | mines diff | factories diff | games with an eliminated team |")
print("|---|---|---|---|---|---|---|---|")
for (vn, w), m in sorted(res.items()):
    print("| %s | %s | %d | %+.2f | %+.0f | %+.1f | %+.1f | %d |" % (vn, w, len(m["rel"]), st.mean(m["rel"]),
          st.mean(m["cap"]), st.mean(m["mines"]), st.mean(m["fac"]), sum(1 for e in m["elim"] if e)))
