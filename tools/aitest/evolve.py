#!/usr/bin/env python3
"""Genetic search of AI weights (item 129): rounds of computer-only games in which the teams play with candidate sets of
AI weights, scored by wins, victory points and final assets; the best candidates become the parents of the next round
(copies, crossover and mutation). It looks for weights that win more often than the defaults.

usage: evolve.py SPEC.json [--generations N] [--jobs J] [--binary BIN] [--name NAME] [--resume]
                 [--population N] [--games-per-candidate N] [--top X] [--elite N] [--mutation-chance P]
                 [--min-changes N] [--max-changes N] [--step PERCENT] [--crossover P] [--players N|MIN-MAX]
                 [--repeats N] [--yardstick N] [--turns N] [--maps A,B,..] [--strategy-gene] [--seed N]
(run_evolve.sh / run_evolve.bat build the release game first and call this.) tools/aitest/specs/evolve/default.json is a
documented default spec. Every option below can be written in the spec (keys starting with "_" are notes and ignored)
and the main ones also come on the command line, which wins over the spec.

The search is called NAME (--name, else the spec's "name", else the file name) and keeps everything in
tools/aitest/results/evolve/NAME/: state.json (candidates, their results, the seed and options: a stopped search, Ctrl+C
or a closed window, goes on where it stopped when started again with the same NAME; --resume insists that the state
exists, and the saved options are used, only --generations may be raised), gen_NNN/ (experiment.json, the games'
results, report.md of every round), failures/, best.json, confirm.json and history.csv. To start over use another
--name or delete the folder.

Spec options (all optional):
  start         the starting weight sets, a list; each is one of
                  "Balanced" / "Expansion" ... a preset name (economy presets; a research preset such as "Firepower"
                    sets the research weights),
                  {"economy": {...}, "research": {...}, "strategy": N}  keys with or without the ai_economy_ /
                    ai_research_ prefix; "economy" may also be a preset name or an object with "preset",
                  "path/to/best.json"  a JSON file of that kind (the best.json of an earlier search; relative paths are
                    tried from the current folder, the spec's folder and the repository),
                  {"from_random_runs": {"top": 20, "dirs": "all"}}  the best teams, by the fitness below, of earlier random
                    AI runs: "dirs" is "all" (results/random_* and results/p7_a_random_ai) or a folder or list of
                    folders (relative to tools/aitest/results/ or the current folder). The teams are read with the actual
                    values of their config records, whatever AI version the run had (the values that a version does not
                    have stay at Balanced); a team needs at least its game's final record. Default: ["Balanced"].
                The first round plays the start sets and mutants/children of them until the population is full.
  mutation      {"chance": 0.05, "min_changes": 1, "max_changes": 5, "step": 25, "values": [...]}. A child gets a number
                of changed values drawn with "chance" for each value, kept within min_changes..max_changes. A changed value
                moves up or down by "step" percent of its current value, at least one step of its range, rounded to its
                step and kept in its range; switches (0/1) flip; list values (Build speed, Attack margin, Attack gathering,
                Factory spare, eco-sphere ratio, the strategy) move one level up or down; a value at 0 that means off moves
                to its first non-zero level. "values" lists the keys to search (default all economy and research values);
                the others stay at the start set's values.
  crossover     share of children made from two parents (each searched value from either parent, uniform) before the
                mutation (default 0.5); the others are mutants of one parent.
  players       AI teams per game, a number or [min, max] (drawn per game; default 4).
  population    candidates per round (default 24).   games_per_candidate  setups per candidate and round (default 12).
  generations   rounds (default 10).
  game          the game settings, each a fixed value, a range [min, max] (two numbers), a list to draw from, or
                {"choice": [a, b]} to draw from two numbers, drawn per game: turns (150), start_gold (150), raw_resource,
                fuel_resource, gold_resource (1), alien_derelicts (0), maps (list; GREEN_3, DESERT_6, SNOW_2, CRATER_3),
                opponent (expert), play_mode (simultaneous), timeout (6 x turns, at least 900 seconds). The victory type is
                duration with the limit above the turns (300, or turns + 100 over 200 turns), as make_experiment.py asks;
                "victory_type", "victory_limit" and "rules" can be given too.
  repeats       how many times the same game setup (candidates, players, settings) is played with other seeds (default 1).
  yardstick     Balanced teams in every game (default 1): the fixed reference, so that the fitness does not drift into
                beating this round's field only. The report shows each candidate's result against them.
  top           share of the population kept as parents (default 0.25; a number above 1 is a count).
  elite         how many of the parents go into the next round unchanged and are played again (default all of them).
  fitness       {"win": 1, "points": 1, "assets": 1}: the weights. Per game and team: win = 1 for the team with the most
                victory points at the end (ties broken by the asset value, a tie that remains shares the win), else 0;
                points = the team's points / the mean points of the game's teams (1.0 when the game has no points);
                assets = the team's asset value / the mean asset value of the game. A candidate's fitness is the weighted
                sum of its means over ALL games it played, in any round (the history is kept per candidate id; this
                is what stops a lucky candidate from staying on top), with the standard error of the per-game sum.
                Candidates are ranked by fitness; one with fewer than half of the games a round plans is ranked last.
  strategy_gene false: the strategy stays random (fixed by the game seed). true: the strategy (0 random, 1-10) is one of
                the weights and mutates like a list value.
  seed          the search's own random seed (default: drawn and printed; kept in the state).

A round: every candidate gets games_per_candidate x repeats slots, spread over games of "players" teams of which
"yardstick" are Balanced, the candidates mixed at random so they meet different opponents; the games' settings are drawn
from the ranges and their seeds from the search seed; the team entries carry the candidate id as "tag". run.py plays the
experiment (gen_NNN/experiment.json) and skips games that finished. A failed game (crash, timeout, out of memory) is
left out of the fitness and copied, with its exact experiment entry (entry.json, a list that run.py can play), the failure
reason, the tail of its log and its crash files, to failures/GAME_ID/; a stopped search does not play it again.

Outputs: gen_NNN/report.md (ranking: id, parents, changed values against Balanced, games, win rate, points, assets,
fitness +- SE, result against Balanced; failures; timing), best.json (the best candidate with enough games so far, as
{"economy": {...}, "research": {...}, "strategy": N, "stats": {...}}: a start set, or an arm of a spec), confirm.json (a
versus_first spec of the best 3 against Balanced on other maps, 12 seeds, 150 turns, to confirm the result before it
becomes a preset: python3 tools/aitest/make_experiment.py or aitest.sh run on it) and history.csv (a line per candidate
and round).
"""
import argparse
import csv
import glob
import json
import math
import os
import random
import re
import shutil
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

import random_ai  # noqa: E402
import run  # noqa: E402

RESULTS = os.path.join(HERE, "results")
STATE_VERSION = 1
ECONOMY_PRESETS = ["Balanced", "Expansion", "Industry", "Turtle", "Large Map", "Fortress", "Early Economy"]
RESEARCH_PRESETS = ["Balanced", "Firepower", "Long range", "Armoured", "Mobile", "Cheap units"]
NUMERIC_GAME_KEYS = ("turns", "start_gold", "raw_resource", "fuel_resource", "gold_resource", "alien_derelicts",
                     "timeout", "victory_limit")
GAME_KEYS = NUMERIC_GAME_KEYS + ("maps", "opponent", "play_mode", "victory_type", "rules")
DEFAULT_MAPS = ["GREEN_3", "DESERT_6", "SNOW_2", "CRATER_3"]
YARDSTICK_TAG = "yardstick"

DEFAULTS = {
    "start": ["Balanced"],
    "mutation": {"chance": 0.05, "min_changes": 1, "max_changes": 5, "step": 25, "values": None},
    "crossover": 0.5,
    "players": 4,
    "population": 24,
    "games_per_candidate": 12,
    "generations": 10,
    "game": {},
    "repeats": 1,
    "yardstick": 1,
    "top": 0.25,
    "elite": None,
    "fitness": {"win": 1.0, "points": 1.0, "assets": 1.0},
    "strategy_gene": False,
    "seed": None,
    "name": None,
}


def die(message):
    print("evolve: %s" % message, file=sys.stderr)
    sys.exit(2)


def strip_notes(value):
    """a spec without its notes (keys that start with _)"""
    if isinstance(value, dict):
        return {k: strip_notes(v) for k, v in value.items() if not str(k).startswith("_")}
    if isinstance(value, list):
        return [strip_notes(v) for v in value]
    return value


# ---------------------------------------------------------------------------------------------------------------------
# the weights: genes, presets, mutation

class Gene:
    """one weight: its key, the levels it can have (sorted) and how it mutates: switch (flip), list (one level up or
    down) or numeric (a percentage of the value, at least one level)"""

    def __init__(self, key, levels, mode, default):
        self.key = key
        self.levels = levels
        self.mode = mode
        self.default = default

    def nearest(self, value):
        return min(range(len(self.levels)), key=lambda i: (abs(self.levels[i] - value), i))

    def snap(self, value):
        return self.levels[self.nearest(value)]


def build_genes():
    """every AI economy value and research weight, from the tables in src/ (random_ai.value_ranges / choices / levels)"""
    genes = []
    for kind, source, prefix in (("economy", "aieconomy.cpp", "ai_economy_"), ("research", "airesearch.cpp", "ai_research_")):
        for key, default, low, high, step in random_ai.value_ranges(source, prefix):
            allowed = random_ai.choices(source, key) if kind == "economy" else None
            if allowed:
                levels, mode = allowed, "list"
            elif key.endswith("_ecosphere_ratio"):
                levels, mode = [0] + list(range(max(2, low + 1), high + 1)), "list"  # 0 by strategy, then 2 and more
            elif key.endswith("_repair_giveup"):
                levels, mode = [0] + list(range(max(2, low + 1), high + 1)), "numeric"  # off, then 2 turns and more
            else:
                count = (high - low) // step + 1
                levels = random_ai.levels(default, low, high, step) if count <= 9 else list(range(low, high + 1, step))
                mode = "switch" if len(levels) == 2 else ("list" if key.endswith("_build_speed") else "numeric")
            genes.append(Gene(key, levels, mode, default))
    return genes


STRATEGY_GENE = Gene("strategy", list(range(11)), "list", 0)


def read_presets():
    """{name: {key: value}} of the economy presets and of the research presets, from the tables in src/"""
    out = {"economy": {}, "research": {}}
    for kind, source, prefix, names in (("economy", "aieconomy.cpp", "ai_economy_", ECONOMY_PRESETS),
                                        ("research", "airesearch.cpp", "ai_research_", RESEARCH_PRESETS)):
        text = open(os.path.join(ROOT, "src", source)).read()
        found = re.search(r"Presets\{\{(.*?)\}\};", text, re.S)
        if not found:
            die("cannot read the presets from src/%s" % source)
        body = re.sub(r"/\*.*?\*/", "", found.group(1), flags=re.S)
        rows = [[int(v) for v in row.split(",") if v.strip()] for row in re.findall(r"\{([-\d,\s]+)\}", body)]
        keys = [r[0] for r in random_ai.value_ranges(source, prefix)]
        if len(rows) != len(names) or any(len(row) != len(keys) for row in rows):
            die("the presets of src/%s do not have the shape evolve.py expects" % source)
        for name, row in zip(names, rows):
            out[kind][name.lower()] = dict(zip(keys, row))
    return out


class Space:
    """the genes, the presets and what the search may change"""

    def __init__(self, strategy_gene, values):
        self.genes = build_genes()
        self.by_key = {g.key: g for g in self.genes}
        self.presets = read_presets()
        self.balanced = {g.key: g.default for g in self.genes}
        self.short = {}
        for key in self.by_key:
            if key.startswith("ai_economy_"):
                self.short[key[len("ai_economy_"):]] = key
            else:
                self.short[key[len("ai_research_"):]] = key
                self.short["research_" + key[len("ai_research_"):]] = key
        self.strategy_gene = strategy_gene
        keys = [g.key for g in self.genes]
        if values:
            keys = [self.full_key(v) for v in values]
        self.search = [self.by_key[k] for k in keys]
        if strategy_gene:
            self.search.append(STRATEGY_GENE)

    def full_key(self, name):
        name = str(name)
        if name in self.by_key:
            return name
        if name in self.short:
            return self.short[name]
        die("unknown AI value %r (use ai_economy_NAME or ai_research_NAME, with or without the prefix)" % name)

    def weights(self, economy=None, research=None, strategy=None, where="start set"):
        """full weights (every value, snapped to its levels) from the pieces of a start set"""
        w = dict(self.balanced)
        if isinstance(economy, str):
            economy = {"preset": economy}
        if isinstance(research, str):
            research = {"preset": research}
        for kind, part in (("economy", economy), ("research", research)):
            if not part:
                continue
            if not isinstance(part, dict):
                die("%s: %s must be a preset name or an object of values" % (where, kind))
            part = dict(part)
            preset = part.pop("preset", None)
            if preset is not None:
                row = self.presets[kind].get(str(preset).lower())
                if row is None:
                    die("%s: unknown %s preset %r" % (where, kind, preset))
                w.update(row)
            for key, value in part.items():
                full = self.full_key(key)
                if (kind == "economy") != full.startswith("ai_economy_"):
                    die("%s: %s is not an %s value" % (where, key, kind))
                w[full] = int(value)
        for key in w:
            w[key] = self.by_key[key].snap(w[key])
        if self.strategy_gene:
            w["strategy"] = STRATEGY_GENE.snap(int(strategy or 0))
        return w

    def start_set(self, entry, spec_dir, where):
        """weights from a preset name, a start set object or a JSON file path"""
        if isinstance(entry, str):
            low = entry.lower()
            if low in self.presets["economy"] or low in self.presets["research"]:
                if low in self.presets["economy"]:
                    return self.weights(economy=entry, where=where)
                return self.weights(research=entry, where=where)
            for base in (os.getcwd(), spec_dir, ROOT):
                path = os.path.join(base, entry)
                if os.path.isfile(path):
                    try:
                        with open(path) as f:
                            return self.start_set(strip_notes(json.load(f)), spec_dir, path)
                    except ValueError as error:
                        die("%s: cannot read %s: %s" % (where, path, error))
            die("%s: %r is neither a preset name nor a file" % (where, entry))
        if isinstance(entry, dict):
            known = {"economy", "research", "strategy", "stats", "candidate", "round", "tag", "clan"}
            odd = [k for k in entry if k not in known]
            if odd:
                die("%s: unknown keys %s (economy, research, strategy)" % (where, ", ".join(odd)))
            return self.weights(entry.get("economy"), entry.get("research"), entry.get("strategy"), where)
        die("%s: a start set is a preset name, an object or a file path" % where)

    def mutate_value(self, gene, value, rng, percent):
        levels = gene.levels
        last = len(levels) - 1
        i = gene.nearest(value)
        if gene.mode == "switch":
            j = 1 - i
        elif levels[i] == 0 and last > 0:
            j = 1  # a value at 0 (off, by strategy, random) moves to its first non-zero level
        else:
            up = rng.random() < 0.5
            if gene.mode == "list":
                j = i + (1 if up else -1)
            else:
                target = value * (1 + percent / 100.0 if up else 1 - percent / 100.0)
                j = gene.nearest(target)
                j = max(j, i + 1) if up else min(j, i - 1)  # at least one level
            if j > last:
                j = i - 1  # at the end of the range: the other way
            elif j < 0:
                j = i + 1
        return levels[max(0, min(last, j))]

    def mutate(self, weights, rng, mutation):
        out = dict(weights)
        genes = self.search
        wanted = sum(1 for _ in genes if rng.random() < mutation["chance"])
        count = min(len(genes), max(mutation["min_changes"], min(wanted, mutation["max_changes"])))
        for gene in rng.sample(genes, count):
            out[gene.key] = self.mutate_value(gene, out[gene.key], rng, mutation["step"])
        return out

    def team_entry(self, weights, tag=None):
        """the autoplay team entry of a weight set: Balanced plus the values that differ from it"""
        economy = {"preset": "Balanced"}
        research = {}
        for gene in self.genes:
            value = weights[gene.key]
            if value != gene.default:
                (economy if gene.key.startswith("ai_economy_") else research)[gene.key] = value
        entry = {"economy": economy}
        if research:
            entry["research"] = research
        if self.strategy_gene and weights.get("strategy"):
            entry["strategy"] = weights["strategy"]
        if tag:
            entry["tag"] = tag
        return entry

    def full_json(self, weights):
        """best.json style: every value with its full key"""
        out = {"economy": {g.key: weights[g.key] for g in self.genes if g.key.startswith("ai_economy_")},
               "research": {g.key: weights[g.key] for g in self.genes if g.key.startswith("ai_research_")}}
        if self.strategy_gene:
            out["strategy"] = weights.get("strategy", 0)
        return out

    def changes(self, weights):
        """the values that differ from Balanced, as text"""
        parts = []
        for gene in self.genes:
            if weights[gene.key] != gene.default:
                name = gene.key[len("ai_economy_"):] if gene.key.startswith("ai_economy_") else \
                    "research_" + gene.key[len("ai_research_"):]
                parts.append("%s=%s" % (name, weights[gene.key]))
        if self.strategy_gene and weights.get("strategy"):
            parts.append("strategy=%s" % weights["strategy"])
        return ", ".join(parts) or "(Balanced)"


def fingerprint(weights):
    return json.dumps(weights, sort_keys=True)


# ---------------------------------------------------------------------------------------------------------------------
# reading results, scoring

def read_metrics(path):
    """({team: config record}, {team: final record}) of a game's metrics file; reads its first and its last lines only"""
    config, final = {}, {}
    try:
        with open(path, "rb") as f:
            for _ in range(64):
                line = f.readline().decode("utf-8", errors="replace")
                if '"config"' not in line:
                    break
                record = json.loads(line)
                config[record["team"]] = record
            f.seek(0, os.SEEK_END)
            size = f.tell()
            tail = 512 * 1024
            f.seek(max(0, size - tail))
            lines = f.read().decode("utf-8", errors="replace").splitlines()
        if size > tail and lines:
            lines = lines[1:]
        for line in lines:
            if '"final":1' in line.replace(" ", ""):
                try:
                    record = json.loads(line)
                except ValueError:
                    continue
                if record.get("final") and "asset_value" in record:
                    final[record["team"]] = record
    except (OSError, ValueError, KeyError):
        pass
    return config, final


def game_scores(final):
    """{team: (win, points, assets)} of a game from the teams' final records"""
    teams = list(final)
    points = {t: float(final[t].get("team_points", 0)) for t in teams}
    assets = {t: float(final[t].get("asset_value", 0)) for t in teams}
    mean_points = sum(points.values()) / len(teams)
    mean_assets = sum(assets.values()) / len(teams)
    best = max((points[t], assets[t]) for t in teams)
    winners = [t for t in teams if (points[t], assets[t]) == best]
    return {t: (1.0 / len(winners) if t in winners else 0.0,
                points[t] / mean_points if mean_points > 0 else 1.0,
                assets[t] / mean_assets if mean_assets > 0 else 1.0) for t in teams}


def mean(values):
    return sum(values) / len(values) if values else 0.0


def standard_error(values):
    if len(values) < 2:
        return 0.0
    m = mean(values)
    return math.sqrt(sum((v - m) ** 2 for v in values) / (len(values) - 1) / len(values))


def candidate_stats(results, fit):
    """the means of a candidate's per-game results, its fitness with the standard error, and the result against the
    Balanced teams of its games"""
    per_game = [fit["win"] * r["win"] + fit["points"] * r["points"] + fit["assets"] * r["assets"] for r in results]
    vs_assets = [r["bal_assets"] for r in results if r.get("bal_assets") is not None]
    vs_points = [r["bal_points"] for r in results if r.get("bal_points") is not None]
    ahead = [r["ahead"] for r in results if r.get("ahead") is not None]
    return {"games": len(results), "win": mean([r["win"] for r in results]),
            "points": mean([r["points"] for r in results]), "assets": mean([r["assets"] for r in results]),
            "fitness": mean(per_game), "se": standard_error(per_game),
            "vs_assets": mean(vs_assets) if vs_assets else None, "vs_points": mean(vs_points) if vs_points else None,
            "ahead": mean(ahead) if ahead else None}


# ---------------------------------------------------------------------------------------------------------------------
# options

def parse_players(text):
    parts = str(text).replace(":", "-").split("-")
    try:
        numbers = [int(p) for p in parts]
    except ValueError:
        die("--players is a number or MIN-MAX")
    return numbers[0] if len(numbers) == 1 else numbers[:2]


def normalize_options(spec, args):
    """the options of the search: the defaults, the spec, then the command line; validated"""
    unknown = [k for k in spec if k not in DEFAULTS]
    if unknown:
        die("unknown spec keys: %s" % ", ".join(unknown))
    opts = json.loads(json.dumps(DEFAULTS))
    for key, value in spec.items():
        if isinstance(DEFAULTS[key], dict) and isinstance(value, dict):
            odd = [k for k in value if k not in DEFAULTS[key] and key != "game"]
            if odd:
                die("unknown keys in %s: %s" % (key, ", ".join(odd)))
            opts[key].update(value)
        else:
            opts[key] = value
    override = {"population": args.population, "games_per_candidate": args.games_per_candidate,
                "generations": args.generations, "top": args.top, "elite": args.elite, "crossover": args.crossover,
                "repeats": args.repeats, "yardstick": args.yardstick, "seed": args.seed}
    for key, value in override.items():
        if value is not None:
            opts[key] = value
    for key, value in (("chance", args.mutation_chance), ("min_changes", args.min_changes),
                       ("max_changes", args.max_changes), ("step", args.step)):
        if value is not None:
            opts["mutation"][key] = value
    if args.players is not None:
        opts["players"] = parse_players(args.players)
    if args.turns is not None:
        opts["game"]["turns"] = args.turns
    if args.maps:
        opts["game"]["maps"] = [m for m in args.maps.split(",") if m]
    if args.strategy_gene:
        opts["strategy_gene"] = True
    for key in opts["game"]:
        if key not in GAME_KEYS:
            die("unknown game setting %r (%s)" % (key, ", ".join(GAME_KEYS)))
    for key in opts["fitness"]:
        if key not in DEFAULTS["fitness"]:
            die("unknown fitness weight %r (win, points, assets)" % key)
    players = opts["players"]
    low, high = (players, players) if isinstance(players, int) else (min(players), max(players))
    if low < 2 or high > 8:
        die("players must be from 2 to 8")
    if int(opts["yardstick"]) >= low or int(opts["yardstick"]) < 0:
        die("yardstick (%s) must be below the fewest players (%d)" % (opts["yardstick"], low))
    for key in ("population", "games_per_candidate", "generations", "repeats"):
        opts[key] = int(opts[key])
        if opts[key] < 1:
            die("%s must be 1 or more" % key)
    opts["yardstick"] = int(opts["yardstick"])
    if opts["population"] < 2:
        die("population must be 2 or more")
    mutation = opts["mutation"]
    if not 0 <= float(mutation["chance"]) <= 1:
        die("mutation chance is from 0 to 1")
    if int(mutation["min_changes"]) > int(mutation["max_changes"]) or int(mutation["min_changes"]) < 0:
        die("mutation min_changes must be 0 or more and not above max_changes")
    if not 0 <= float(opts["crossover"]) <= 1:
        die("crossover is a share from 0 to 1")
    if float(opts["top"]) <= 0:
        die("top must be above 0")
    if all(float(w) == 0 for w in opts["fitness"].values()):
        die("a fitness weight must be above 0")
    if opts["seed"] is None:
        opts["seed"] = random.SystemRandom().randint(1, 999999)
        print("search seed %d (kept in the state; --seed %d repeats this search)" % (opts["seed"], opts["seed"]))
    opts["seed"] = int(opts["seed"])
    return opts


def parent_count(opts):
    top = float(opts["top"])
    count = int(top) if top > 1 else int(math.ceil(top * opts["population"]))
    return max(1, min(opts["population"], count))


def elite_count(opts):
    parents = parent_count(opts)
    return parents if opts["elite"] is None else max(0, min(parents, int(opts["elite"])))


# ---------------------------------------------------------------------------------------------------------------------
# start sets, including earlier random AI runs

def import_random_runs(space, config, fit, where):
    """(weights, description) of the best teams of earlier random AI runs"""
    top = int(config.get("top", 20))
    dirs = config.get("dirs", "all")
    if dirs == "all":
        dirs = sorted(d for d in glob.glob(os.path.join(RESULTS, "random_*")) + glob.glob(os.path.join(RESULTS, "p7_a_random_ai"))
                      if os.path.isdir(d))
    else:
        found = []
        for d in ([dirs] if isinstance(dirs, str) else list(dirs)):
            for base in (RESULTS, os.getcwd()):
                path = os.path.join(base, d)
                if os.path.isdir(path):
                    found.append(path)
                    break
            else:
                die("%s: the random run folder %r does not exist" % (where, d))
        dirs = found
    teams, games, versions = [], 0, {}
    for folder in dirs:
        for path in sorted(glob.glob(os.path.join(folder, "*.jsonl"))):
            if path.endswith("failures.jsonl"):
                continue
            records, final = read_metrics(path)
            if len(final) < 2 or any(t not in records for t in final):
                continue
            games += 1
            scores = game_scores(final)
            for team, (win, points, assets) in scores.items():
                record = records[team]
                version = final[team].get("ai_version", "none")
                value = fit["win"] * win + fit["points"] * points + fit["assets"] * assets
                economy = {k: v for k, v in record.get("economy", {}).items() if "ai_economy_" + k in space.by_key}
                research = {k: v for k, v in record.get("research", {}).items() if "ai_research_" + k in space.by_key}
                weights = space.weights(economy, research, record.get("strategy"), where)
                teams.append((value, weights, version, os.path.basename(folder)))
    teams.sort(key=lambda t: -t[0])
    picked, seen = [], set()
    for value, weights, version, folder in teams:
        fp = fingerprint(weights)
        if fp in seen:
            continue
        seen.add(fp)
        picked.append((weights, "random run %s (AI version %s), one-game fitness %.2f" % (folder, version, value)))
        versions[version] = versions.get(version, 0) + 1
        if len(picked) >= top:
            break
    note = ("imported %d teams of %d finished games in %d random AI run folders; AI versions of the imported teams: %s "
            "(any version is allowed for seeding; the values a version lacks stay at Balanced)" % (
                len(picked), games, len(dirs), ", ".join("%s x%d" % (k, v) for k, v in sorted(versions.items(), key=str)) or "none"))
    print(note)
    return picked, note


def resolve_start(space, opts, spec_dir, fit):
    """[(weights, origin)] and notes about the seeding"""
    sets, notes = [], []
    for n, entry in enumerate(opts["start"]):
        where = "start[%d]" % n
        if isinstance(entry, dict) and "from_random_runs" in entry:
            picked, note = import_random_runs(space, entry["from_random_runs"], fit, where)
            sets += picked
            notes.append(note)
        else:
            label = entry if isinstance(entry, str) else "start set %d" % (n + 1)
            sets.append((space.start_set(entry, spec_dir, where), "start: %s" % label))
    unique, seen = [], set()
    for weights, origin in sets:
        if fingerprint(weights) not in seen:
            seen.add(fingerprint(weights))
            unique.append((weights, origin))
    return unique, notes


# ---------------------------------------------------------------------------------------------------------------------
# rounds

def draw_setting(value, key, rng):
    if isinstance(value, dict):
        if "choice" not in value:
            die("a game setting object is {\"choice\": [...]}")
        return rng.choice(value["choice"])
    if isinstance(value, list):
        if not value:
            die("the game setting %s has an empty list" % key)
        numbers = all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in value)
        if key in NUMERIC_GAME_KEYS and len(value) == 2 and numbers:
            return rng.randint(int(min(value)), int(max(value)))
        return rng.choice(value)
    return value


def fixed_setting(value, key):
    """a ranged setting as one value (the middle of a range, the first of a list), for confirm.json"""
    if isinstance(value, dict):
        return value["choice"][0]
    if isinstance(value, list):
        numbers = all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in value)
        if key in NUMERIC_GAME_KEYS and len(value) == 2 and numbers:
            return (int(min(value)) + int(max(value))) // 2
        return value[0]
    return value


def draw_game(game, rng):
    """the settings of one game, drawn from the spec's game options"""
    maps = game.get("maps", DEFAULT_MAPS)
    entry = {"world": rng.choice(maps) if isinstance(maps, list) else maps}
    defaults = {"turns": 150, "start_gold": 150, "raw_resource": 1, "fuel_resource": 1, "gold_resource": 1,
                "alien_derelicts": 0, "opponent": "expert", "play_mode": "simultaneous", "victory_type": "duration"}
    for key, default in defaults.items():
        entry[key] = draw_setting(game.get(key, default), key, rng)
    entry["turns"] = int(entry["turns"])
    if "victory_limit" in game:
        entry["victory_limit"] = int(draw_setting(game["victory_limit"], "victory_limit", rng))
    else:
        entry["victory_limit"] = 300 if entry["turns"] <= 200 else entry["turns"] + 100
    if str(entry["victory_type"]).lower() == "duration" and entry["victory_limit"] <= entry["turns"]:
        die("victory_limit %d is not above turns %d (the computer players stop building at the limit)" % (
            entry["victory_limit"], entry["turns"]))
    entry["timeout"] = int(draw_setting(game["timeout"], "timeout", rng)) if "timeout" in game else \
        max(900, 6 * entry["turns"])
    if "rules" in game:
        entry["rules"] = game["rules"]
    return entry


def build_round(space, opts, candidates, round_no, rng):
    """the experiment (list of game entries) of a round"""
    players = opts["players"]
    low, high = (players, players) if isinstance(players, int) else (min(players), max(players))
    pool = [cid for cid in candidates for _ in range(opts["games_per_candidate"])]
    rng.shuffle(pool)
    yardstick = {"economy": "Balanced", "tag": YARDSTICK_TAG}
    setups = []
    while pool:
        count = rng.randint(low, high)
        slots = count - opts["yardstick"]
        picked = []
        for _ in range(min(slots, len(pool))):
            # a candidate meets other candidates, not itself, unless the pool has nothing else left
            index = next((i for i, cid in enumerate(pool) if cid not in picked), 0)
            picked.append(pool.pop(index))
        teams = [space.team_entry(candidates[cid]["weights"], cid) for cid in picked]
        teams += [dict(yardstick) for _ in range(count - len(teams))]
        rng.shuffle(teams)
        setups.append((draw_game(opts["game"], rng), teams))
    games = []
    for number, (settings, teams) in enumerate(setups):
        for repeat in range(opts["repeats"]):
            entry = {"id": "g%03d_%03d%s" % (round_no, number, "_r%d" % repeat if opts["repeats"] > 1 else ""),
                     "seed": rng.randint(1, 99999999), "teams": teams}
            entry.update(settings)
            games.append(entry)
    rng.shuffle(games)
    return games


def breed(space, opts, state, parents, count, round_no, rng, first_origin, first_index=0):
    """new candidates from the parents: crossover of two (share opts.crossover) then mutation"""
    existing = {fingerprint(c["weights"]) for c in state["candidates"].values()}
    population = []
    for _ in range(count):
        for attempt in range(50):
            a = rng.choice(parents)
            sources = [a]
            weights = dict(a["weights"])
            if len(parents) > 1 and rng.random() < float(opts["crossover"]):
                b = rng.choice([p for p in parents if p["id"] != a["id"]])
                sources.append(b)
                for gene in space.search:
                    if rng.random() < 0.5:
                        weights[gene.key] = b["weights"][gene.key]
            weights = space.mutate(weights, rng, opts["mutation"])
            if fingerprint(weights) not in existing:
                break
        existing.add(fingerprint(weights))
        cid = "g%02d_c%02d" % (round_no, first_index + len(population))
        population.append({"id": cid, "gen": round_no, "parents": [s["id"] for s in sources], "weights": weights,
                           "origin": first_origin if len(sources) == 1 else "crossover", "results": []})
    return population


def failure_lines(gendir):
    """the last failures.jsonl record of every failed game of the round"""
    last = {}
    try:
        with open(os.path.join(gendir, "failures.jsonl")) as f:
            for line in f:
                try:
                    record = json.loads(line)
                    last[record["id"]] = record
                except (ValueError, KeyError):
                    pass
    except OSError:
        pass
    return last


def read_valid_game(gendir, entry, version):
    """{team: final record} of a finished game of the current AI version, else None"""
    config, final = read_metrics(os.path.join(gendir, entry["id"] + ".jsonl"))
    teams = range(len(entry["teams"]))
    if not final or any(t not in final or final[t].get("ai_version") != version for t in teams):
        return None
    return final


def score_round(state, opts, games, gendir, version):
    """adds the results of the round's finished games to their candidates; returns the ids of the games without result"""
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    missing = []
    for entry in games:
        final = read_valid_game(gendir, entry, version)
        if final is None:
            missing.append(entry["id"])
            continue
        scores = game_scores(final)
        tags = [t.get("tag") for t in entry["teams"]]
        yard = [t for t, tag in enumerate(tags) if tag == YARDSTICK_TAG]
        for slot, tag in enumerate(tags):
            candidate = state["candidates"].get(tag)
            if candidate is None or any(r["game"] == entry["id"] and r["slot"] == slot for r in candidate["results"]):
                continue
            win, points, assets = scores[slot]
            result = {"gen": state["round"], "game": entry["id"], "slot": slot, "win": win, "points": points,
                      "assets": assets, "bal_assets": None, "bal_points": None, "ahead": None}
            if yard:
                ya = mean([float(final[t]["asset_value"]) for t in yard])
                yp = mean([float(final[t].get("team_points", 0)) for t in yard])
                if ya > 0:
                    result["bal_assets"] = float(final[slot]["asset_value"]) / ya
                if yp > 0:
                    result["bal_points"] = float(final[slot].get("team_points", 0)) / yp
                mine = (float(final[slot].get("team_points", 0)), float(final[slot]["asset_value"]))
                best = max((float(final[t].get("team_points", 0)), float(final[t]["asset_value"])) for t in yard)
                result["ahead"] = 1.0 if mine > best else 0.0
            candidate["results"].append(result)
    return missing


def rank(state, opts, ids):
    """ids sorted best first: by fitness over every game played, candidates with too few games last"""
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    planned = opts["games_per_candidate"] * opts["repeats"]
    keyed = []
    for cid in ids:
        stats = candidate_stats(state["candidates"][cid]["results"], fit)
        thin = stats["games"] < planned / 2.0
        keyed.append((thin, -stats["fitness"] if stats["games"] else 0.0, cid, stats))
    keyed.sort(key=lambda k: (k[0], k[1], k[2]))
    return [(cid, stats, thin) for thin, _, cid, stats in keyed]


def copy_failures(root, gendir, games, round_no, version, binary):
    """copies every failed game of the round to failures/GAME_ID/; returns {id: record}"""
    failed = failure_lines(gendir)
    by_id = {g["id"]: g for g in games}
    for gid, record in failed.items():
        if gid not in by_id:
            continue
        target = os.path.join(root, "failures", gid)
        os.makedirs(target, exist_ok=True)
        with open(os.path.join(target, "entry.json"), "w") as f:
            json.dump([by_id[gid]], f, indent=1)
        info = dict(record, round=round_no, replay="python3 tools/aitest/run.py %s --out /tmp/replay_%s --binary %s --jobs 1" % (
            os.path.join(target, "entry.json"), gid, binary or "build/linux-x64-release/max-port"))
        with open(os.path.join(target, "failure.json"), "w") as f:
            json.dump(info, f, indent=1)
        log = run.last_lines(os.path.join(gendir, gid + ".log"), 200)
        with open(os.path.join(target, "log_tail.txt"), "w") as f:
            f.write("\n".join(log) + "\n")
        for path in glob.glob(os.path.join(gendir, "crashes", gid + ".*")):
            os.makedirs(os.path.join(target, "crashes"), exist_ok=True)
            shutil.copyfile(path, os.path.join(target, "crashes", os.path.basename(path)))
    return failed


def pct(value):
    return "" if value is None else "%.0f%%" % (100 * value)


def write_report(root, space, opts, state, round_no, ranking, parents, elites, failed, games, timing):
    """gen_NNN/report.md"""
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    planned = opts["games_per_candidate"] * opts["repeats"]
    lines = ["# Search %s, round %d of %d\n" % (state["name"], round_no, opts["generations"]),
             "Fitness = %g x win rate + %g x points + %g x assets (means over every game of the candidate, in any round; "
             "SE of the per-game sum). win = the most victory points at the end (ties by assets), points and assets "
             "relative to the game's mean. A candidate with fewer than %.1f games (half of the %d a round plans) is "
             "ranked last (marked *). vs Balanced: the candidate's assets / the mean of the Balanced teams of its games, "
             "and the share of its games in which it was ahead of every Balanced team.\n" % (
                 fit["win"], fit["points"], fit["assets"], planned / 2.0, planned),
             "%d candidates, %d games planned, search seed %d, AI version %s.\n" % (
                 len(ranking), len(games), opts["seed"], state["ai_version"])]
    if round_no == 1 and state.get("seeding"):
        lines += ["Seeding: " + "; ".join(state["seeding"]) + "\n"]
    lines += ["| # | id | parents | changed against Balanced | games | round games | win | points | assets | fitness +- SE | vs Balanced | next |",
              "|---|---|---|---|---|---|---|---|---|---|---|---|"]
    for place, (cid, stats, thin) in enumerate(ranking, 1):
        candidate = state["candidates"][cid]
        this_round = [r for r in candidate["results"] if r["gen"] == round_no]
        role = "elite" if cid in elites else ("parent" if cid in parents else "")
        vs = "" if stats["vs_assets"] is None else "%.2f assets, ahead %s" % (stats["vs_assets"], pct(stats["ahead"]))
        lines.append("| %d | %s%s | %s | %s | %d | %d | %s | %.2f | %.2f | %.3f +- %.3f | %s | %s |" % (
            place, cid, "*" if thin else "", ", ".join(candidate["parents"]) or candidate["origin"],
            space.changes(candidate["weights"]), stats["games"], len(this_round), pct(stats["win"]),
            stats["points"], stats["assets"], stats["fitness"], stats["se"], vs, role))
    lines.append("")
    lines.append("## Failures\n")
    if failed:
        lines += ["| game | reason | seconds | candidates | copied to |", "|---|---|---|---|---|"]
        by_id = {g["id"]: g for g in games}
        for gid, record in sorted(failed.items()):
            tags = sorted({t.get("tag") for t in by_id[gid]["teams"]} - {YARDSTICK_TAG}) if gid in by_id else []
            lines.append("| %s | %s | %s | %s | failures/%s/ |" % (gid, record.get("reason", ""), record.get("seconds", ""),
                                                                   " ".join(tags), gid))
        lines.append("\nFailed games are left out of the fitness. entry.json in each folder plays the game again "
                     "(run.py ENTRY --out DIR --binary BIN).\n")
    else:
        lines.append("None.\n")
    lines.append("## Timing\n")
    lines.append("%d of %d games finished in this round, %d failed; %.0f s for the round (this run; %d games at once)%s.\n" % (
        timing["finished"], len(games), timing["failed"], timing["seconds"], timing["jobs"],
        ", mean game %.0f s" % mean(timing["game_seconds"]) if timing["game_seconds"] else ""))
    path = os.path.join(root, "gen_%03d" % round_no, "report.md")
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")
    return path


def eligible_best(state, opts, count=1):
    """the best candidates over the whole search that have enough games (a full round if any has, else half a round)"""
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    planned = opts["games_per_candidate"] * opts["repeats"]
    scored = [(candidate_stats(c["results"], fit), cid) for cid, c in state["candidates"].items() if c["results"]]
    for need in (planned, planned / 2.0):
        pool = [(s, cid) for s, cid in scored if s["games"] >= need]
        if pool:
            pool.sort(key=lambda p: (-p[0]["fitness"], p[1]))
            return pool[:count]
    return []


def write_best(root, space, opts, state):
    best = eligible_best(state, opts, 3)
    if not best:
        return
    stats, cid = best[0]
    out = space.full_json(state["candidates"][cid]["weights"])
    out["candidate"] = cid
    out["round"] = state["round"]
    out["stats"] = {k: (round(v, 4) if isinstance(v, float) else v) for k, v in stats.items()}
    with open(os.path.join(root, "best.json"), "w") as f:
        json.dump(out, f, indent=2)
    # confirm.json: the best 3 against Balanced on other maps, 12 seeds, 150 turns
    game = opts["game"]
    used = game.get("maps", DEFAULT_MAPS)
    used = [used] if isinstance(used, str) else used
    planets = ["%s_%d" % (kind, n) for kind in ("SNOW", "CRATER", "GREEN", "DESERT") for n in range(1, 7)]
    others = [p for p in planets if p not in used]
    maps = random.Random(opts["seed"] + 1).sample(others, min(4, len(others)))
    arms = {"Balanced": {"economy": "Balanced"}}
    for _, name in best:
        if state["candidates"][name]["weights"] != space.weights(strategy=state["candidates"][name]["weights"].get("strategy")):
            arms[name] = space.team_entry(state["candidates"][name]["weights"])
    confirm_game = {"opponent": fixed_setting(game.get("opponent", "expert"), "opponent"),
                    "start_gold": fixed_setting(game.get("start_gold", 150), "start_gold"),
                    "raw_resource": fixed_setting(game.get("raw_resource", 1), "raw_resource"),
                    "fuel_resource": fixed_setting(game.get("fuel_resource", 1), "fuel_resource"),
                    "gold_resource": fixed_setting(game.get("gold_resource", 1), "gold_resource"),
                    "alien_derelicts": fixed_setting(game.get("alien_derelicts", 0), "alien_derelicts"),
                    "play_mode": fixed_setting(game.get("play_mode", "simultaneous"), "play_mode"),
                    "victory_type": "duration", "victory_limit": 300, "timeout": 900}
    if "rules" in game:
        confirm_game["rules"] = game["rules"]
    confirm = {"name": "%s_confirm" % state["name"], "turns": 150, "maps": maps, "seeds": list(range(1, 13)),
               "teams": 4, "layout": "versus_first", "game": confirm_game, "arms": arms,
               "_note": "the best candidates of search %s against Balanced on maps the search did not use; play it with "
                        "aitest.sh run before the weights become a preset" % state["name"]}
    with open(os.path.join(root, "confirm.json"), "w") as f:
        json.dump(confirm, f, indent=2)


def write_history(root, space, opts, state):
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    with open(os.path.join(root, "history.csv"), "w", newline="") as f:
        out = csv.writer(f)
        out.writerow(["round", "id", "parents", "origin", "role", "rank", "games_round", "win_round", "points_round",
                      "assets_round", "fitness_round", "games_total", "win_total", "points_total", "assets_total",
                      "fitness_total", "se_total", "vs_balanced_assets", "ahead_of_balanced", "changes"])
        for number in sorted(int(r) for r in state["rounds"]):
            info = state["rounds"][str(number)]
            if "ranking" not in info:
                continue
            for place, cid in enumerate(info["ranking"], 1):
                candidate = state["candidates"][cid]
                upto = [r for r in candidate["results"] if r["gen"] <= number]
                now = [r for r in candidate["results"] if r["gen"] == number]
                total, this = candidate_stats(upto, fit), candidate_stats(now, fit)
                role = "elite" if cid in info["elites"] else ("parent" if cid in info["parents"] else "")
                out.writerow([number, cid, " ".join(candidate["parents"]), candidate["origin"], role, place, this["games"],
                              "%.4f" % this["win"], "%.4f" % this["points"], "%.4f" % this["assets"],
                              "%.4f" % this["fitness"], total["games"], "%.4f" % total["win"], "%.4f" % total["points"],
                              "%.4f" % total["assets"], "%.4f" % total["fitness"], "%.4f" % total["se"],
                              "" if total["vs_assets"] is None else "%.4f" % total["vs_assets"],
                              "" if total["ahead"] is None else "%.4f" % total["ahead"], space.changes(candidate["weights"])])


# ---------------------------------------------------------------------------------------------------------------------
# state and process handling

def save_state(path, state, rng):
    state["rng"] = [rng.getstate()[0], list(rng.getstate()[1]), rng.getstate()[2]]
    with open(path + ".tmp", "w") as f:
        json.dump(state, f)
    os.replace(path + ".tmp", path)


def load_rng(state):
    rng = random.Random()
    version, internal, gauss = state["rng"]
    rng.setstate((version, tuple(internal), gauss))
    return rng


class Child:
    """the run.py process of a round; signals that stop the search are passed to it, so its games stop too"""
    process = None
    stopping = False


def on_signal(signum, frame):
    Child.stopping = True
    if Child.process is not None and Child.process.poll() is None:
        try:
            Child.process.send_signal(signal.SIGTERM)
        except OSError:
            pass


def play(root, gendir, games, todo, opts, args, homes, timing):
    """plays the games of the round that have no result and did not fail before; returns run.py's exit code"""
    if not todo:
        return 0
    command = [sys.executable, os.path.join(HERE, "run.py"), os.path.join(gendir, "experiment.json"), "--out", gendir,
               "--jobs", str(args.jobs)]
    if args.binary:
        command += ["--binary", args.binary]
    if len(todo) < len(games):
        command += ["--only", ",".join(todo)]
    env = dict(os.environ, AITEST_HOMES=homes)
    print("round %s: %s" % (os.path.basename(gendir), " ".join(command[2:])), flush=True)
    Child.process = subprocess.Popen(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                     bufsize=1)
    for line in Child.process.stdout:
        print(line, end="", flush=True)
        found = re.match(r"done \S+ in (\d+) s", line)
        if found:
            timing["game_seconds"].append(int(found.group(1)))
    code = Child.process.wait()
    Child.process = None
    return code


def default_jobs():
    cores = os.cpu_count() or 2
    return cores - 2 if cores > 3 else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0],
                                     epilog="The options of the spec are described in the docstring of evolve.py and in "
                                            "tools/aitest/README.md.")
    parser.add_argument("spec")
    parser.add_argument("--generations", type=int)
    parser.add_argument("--jobs", type=int, default=default_jobs())
    parser.add_argument("--binary", default=None)
    parser.add_argument("--name")
    parser.add_argument("--resume", action="store_true", help="go on with an existing search (the default when its state exists)")
    parser.add_argument("--population", type=int)
    parser.add_argument("--games-per-candidate", type=int)
    parser.add_argument("--top", type=float, help="share of the population kept as parents (above 1: a count)")
    parser.add_argument("--elite", type=int, help="parents played again unchanged (default: all parents)")
    parser.add_argument("--mutation-chance", type=float)
    parser.add_argument("--min-changes", type=int)
    parser.add_argument("--max-changes", type=int)
    parser.add_argument("--step", type=float, help="mutation step in percent of the value")
    parser.add_argument("--crossover", type=float)
    parser.add_argument("--players", help="AI teams per game: N or MIN-MAX")
    parser.add_argument("--repeats", type=int)
    parser.add_argument("--yardstick", type=int)
    parser.add_argument("--turns", type=int, help="turns per game (over the spec's game.turns)")
    parser.add_argument("--maps", help="comma separated maps (over the spec's game.maps)")
    parser.add_argument("--strategy-gene", action="store_true")
    parser.add_argument("--seed", type=int)
    args = parser.parse_args()
    if args.binary:
        args.binary = os.path.abspath(args.binary)
    args.jobs = max(1, args.jobs)

    spec_path = os.path.abspath(args.spec)
    try:
        with open(spec_path) as f:
            spec = strip_notes(json.load(f))
    except (OSError, ValueError) as error:
        die("cannot read the spec %s: %s" % (args.spec, error))
    name = args.name or spec.get("name") or os.path.splitext(os.path.basename(spec_path))[0]
    if not re.fullmatch(r"[A-Za-z0-9_.-]+", name):
        die("the name %r may only have letters, digits and _ . -" % name)
    root = os.path.join(RESULTS, "evolve", name)
    state_path = os.path.join(root, "state.json")
    version = run.read_ai_version()
    homes_base = os.environ.get("AITEST_HOMES") or os.path.join(os.path.expanduser("~"), ".cache", "max-aitest")
    homes = os.path.join(homes_base, "evolve_" + name)

    resumed = os.path.exists(state_path)
    if args.resume and not resumed:
        die("--resume: there is no search %s (%s)" % (name, state_path))
    if resumed:
        with open(state_path) as f:
            state = json.load(f)
        if state.get("version") != STATE_VERSION:
            die("the state of %s has another format" % name)
        opts = state["options"]
        if args.generations:
            opts["generations"] = args.generations
        ignored = [flag for flag, value in (("population", args.population), ("games-per-candidate", args.games_per_candidate),
                                            ("top", args.top), ("elite", args.elite), ("mutation-chance", args.mutation_chance),
                                            ("min-changes", args.min_changes), ("max-changes", args.max_changes),
                                            ("step", args.step), ("crossover", args.crossover), ("players", args.players),
                                            ("repeats", args.repeats), ("yardstick", args.yardstick), ("turns", args.turns),
                                            ("maps", args.maps), ("seed", args.seed)) if value is not None]
        if ignored:
            print("continuing search %s with its saved options; ignored: --%s (use another --name to start a new search)" % (
                name, ", --".join(ignored)))
        rng = load_rng(state)
        print("continuing search %s at round %d (%s), seed %d" % (name, state["round"], state["phase"], opts["seed"]))
    else:
        opts = normalize_options(spec, args)
        rng = random.Random(opts["seed"])
        state = {"version": STATE_VERSION, "name": name, "options": opts, "ai_version": version, "round": 0,
                 "phase": "done", "candidates": {}, "population": [], "rounds": {}, "seeding": [], "started": time.time()}
        os.makedirs(root, exist_ok=True)
    if state["ai_version"] != version:
        die("this search was played with AI version %s, src/ai_version.hpp has %s; start a new search" % (
            state["ai_version"], version))

    space = Space(opts["strategy_gene"], opts["mutation"].get("values"))
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    for sig in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
        signal.signal(sig, on_signal)

    while True:
        round_no = state["round"]
        if state["phase"] == "done":
            if round_no >= opts["generations"]:
                break
            round_no += 1
            if round_no == 1:
                sets, notes = resolve_start(space, opts, os.path.dirname(spec_path), fit)
                state["seeding"] = notes
                if len(sets) > opts["population"]:
                    print("evolve: %d start sets but a population of %d: the first %d are used" % (
                        len(sets), opts["population"], opts["population"]))
                    sets = sets[:opts["population"]]
                population = []
                for weights, origin in sets:
                    population.append({"id": "g01_c%02d" % len(population), "gen": 1, "parents": [], "weights": weights,
                                       "origin": origin, "results": []})
                state["candidates"].update({c["id"]: c for c in population})
                parents = list(population)
                population += breed(space, opts, state, parents, opts["population"] - len(population), 1, rng, "mutant",
                                    len(population))
                state["candidates"].update({c["id"]: c for c in population})
            else:
                previous = state["rounds"][str(round_no - 1)]
                parents = [state["candidates"][c] for c in previous["parents"]]
                elites = previous["elites"]
                children = breed(space, opts, state, parents, opts["population"] - len(elites), round_no, rng, "mutant")
                state["candidates"].update({c["id"]: c for c in children})
                population = [state["candidates"][c] for c in elites] + children
            state["round"] = round_no
            state["population"] = [c["id"] for c in population]
            gendir = os.path.join(root, "gen_%03d" % round_no)
            os.makedirs(gendir, exist_ok=True)
            games = build_round(space, opts, {c["id"]: c for c in population}, round_no, rng)
            with open(os.path.join(gendir, "experiment.json"), "w") as f:
                json.dump(games, f, indent=1)
            state["rounds"][str(round_no)] = {"population": state["population"], "seconds": 0.0, "games": len(games)}
            state["phase"] = "play"
            save_state(state_path, state, rng)
            print("round %d of %d: %d candidates, %d games" % (round_no, opts["generations"], len(population), len(games)),
                  flush=True)
        gendir = os.path.join(root, "gen_%03d" % round_no)
        with open(os.path.join(gendir, "experiment.json")) as f:
            games = json.load(f)
        info = state["rounds"][str(round_no)]
        timing = {"game_seconds": [], "jobs": args.jobs, "failed": 0, "finished": 0, "seconds": 0.0}
        started = time.time()

        # games without a result that did not fail before are played; failed ones stay as they are
        failed_before = failure_lines(gendir)
        todo = [g["id"] for g in games
                if read_valid_game(gendir, g, version) is None and g["id"] not in failed_before]
        code = play(root, gendir, games, todo, opts, args, homes, timing)
        elapsed = time.time() - started
        if Child.stopping or code in (130, 2):
            info["seconds"] += elapsed
            save_state(state_path, state, rng)
            print("search %s stopped in round %d; start it again with the same name to go on" % (name, round_no),
                  flush=True)
            sys.exit(2 if code == 2 and not Child.stopping else 130)

        missing = score_round(state, opts, games, gendir, version)
        failed = copy_failures(root, gendir, games, round_no, version, args.binary)
        for gid in missing:
            if gid not in failed:
                failed[gid] = {"id": gid, "reason": "no result (run.py exit code %s)" % code, "seconds": ""}
        failed = {gid: rec for gid, rec in failed.items() if gid in {g["id"] for g in games}}
        info["seconds"] += elapsed
        timing.update(failed=len(failed), finished=len(games) - len(missing), seconds=info["seconds"])
        ranking = rank(state, opts, state["population"])
        parents = [cid for cid, _, _ in ranking[:parent_count(opts)]]
        elites = parents[:elite_count(opts)]
        info.update(ranking=[cid for cid, _, _ in ranking], parents=parents, elites=elites,
                    failed=sorted(failed))
        report = write_report(root, space, opts, state, round_no, ranking, parents, elites, failed, games, timing)
        write_best(root, space, opts, state)
        write_history(root, space, opts, state)
        state["phase"] = "done"
        save_state(state_path, state, rng)
        print("round %d done: %s" % (round_no, report))
        for place, (cid, stats, thin) in enumerate(ranking[:5], 1):
            print("  %d. %s fitness %.3f +- %.3f, %d games, win %s" % (place, cid, stats["fitness"], stats["se"],
                                                                      stats["games"], pct(stats["win"])), flush=True)
    print("search %s finished %d rounds; best.json, confirm.json and history.csv are in %s" % (
        name, opts["generations"], root))
    return 0


if __name__ == "__main__":
    sys.exit(main())
