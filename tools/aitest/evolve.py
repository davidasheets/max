#!/usr/bin/env python3
"""Genetic search of AI weights (item 129): rounds of computer-only games in which the teams play with candidate sets of
AI weights, scored by wins, victory points and final assets; the best candidates become the parents of the next round
(copies, crossover and mutation). It looks for weights that win more often than the defaults.

usage: evolve.py SPEC.json [--generations N] [--jobs J] [--binary BIN] [--name NAME] [--resume]
                 [--population N] [--games-per-candidate N] [--top X] [--elite N] [--mutation-chance P]
                 [--min-changes N] [--max-changes N] [--step PERCENT] [--jump P] [--crossover P] [--players N|MIN-MAX]
                 [--repeats N] [--yardstick N] [--turns N] [--maps A,B,..] [--strategy-gene] [--seed N]
                 [--rank-by lower|mean] [--lower-k K] [--until-stable N] [--min-improvement X]
                 [--confirm [--confirm-seeds N] [--confirm-turns N]]
       evolve.py --ablation NAME                      (writes results/evolve/NAME/ablation.json of a finished search)
(run_evolve.sh / run_evolve.bat build the release game first and call this.) tools/aitest/specs/evolve/default.json is a
documented default spec. Every option below can be written in the spec (keys starting with "_" are notes and ignored)
and the main ones also come on the command line, which wins over the spec.

The search is called NAME (--name, else the spec's "name", else the file name) and keeps everything in
tools/aitest/results/evolve/NAME/: state.json (candidates, their results, the seed and options: a stopped search, Ctrl+C
or a closed window, goes on where it stopped when started again with the same NAME; --resume insists that the state
exists, and the saved options are used, only --generations may be raised), gen_NNN/ (experiment.json, the games'
results, report.md of every round), failures/, best.json, confirm.json, ablation.json and history.csv. To start over use another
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
                    have stay at Balanced); a team needs at least its game's final record,
                  {"from_search": {"name": "start1", "top": 8}}  the top candidates of an earlier search (its folder name
                    in results/evolve/, or {"path": "path/to/state.json"}; a plain string is either), by this search's
                    ranking key and with at least the games a round of that search planned: their weights only, the
                    results are not carried over (another AI version may play differently), so any AI version works.
                    The round 1 report names the source. Default start: ["Balanced"].
                The first round plays the start sets and mutants/children of them until the population is full.
  mutation      {"chance": 0.05, "min_changes": 1, "max_changes": 5, "step": 25, "jump": 0.3, "values": [...]}. A child
                gets a number of changed values drawn with "chance" for each value, kept within min_changes..max_changes.
                A changed range value jumps, with the chance "jump" (default 0.3), to a random other level of its level
                list (the grid the random AI runs used: a value at 0 then reaches 12 or 25, not only 1); otherwise it
                moves up or down by "step" percent of its current value, at least one step of its range, rounded to its
                step and kept in its range; switches (0/1) flip; list values (Build speed, Attack margin, Attack gathering,
                Factory spare, eco-sphere ratio, the strategy) move one level up or down; a value at 0 that means off moves
                to its first non-zero level. "values" lists the keys to search (default all economy and research values);
                the others stay at the start set's values.
  crossover     share of children made from two parents (each searched value from either parent, uniform) before the
                mutation (default 0.5); the others are mutants of one parent.
  players       AI teams per game, a number or [min, max] (drawn per game; default 4).
  population    candidates per round (default 24).   games_per_candidate  setups per candidate and round (default 16).
  generations   rounds (default 10; 100 when until_stable is on and the spec gives none: then it is only the cap).
  rank_by       "shrunk" (default for new searches), "lower" or "mean": what ranks the candidates (choice of the parents and elites,
                best.json, confirm.json). shrunk = grand + (fitness - grand) x tau2 / (tau2 + sigma2 / games), the
                empirical Bayes estimate: sigma2 the variance of one game's fitness, tau2 the real spread between the
                candidates, grand the mean of all; a candidate with few games is pulled towards the average, so a lucky
                one is not ranked first, without punishing a new candidate for having few games as the lower edge does.
                lower = fitness - lower_k x SE (lower_k, default 1.0); a candidate with fewer than 2 games has no SE and
                gets the typical SE of the ranked candidates (their median), not 0. A search started before this option
                goes on ranking by the mean.
  win_by        "points" (default): the team with the most victory points wins a game (ties by assets); "combined": the
                team with the highest relative points + relative assets wins, so points and assets count the same in
                the win as well.
  until_stable  N rounds (default 0 = off, then "generations" rounds): the search goes on until the best candidate's key
                (among candidates with at least the planned games) has not improved by more than min_improvement (default
                0.02) for N rounds in a row, or "generations" is reached. The reason it stopped is printed and written to
                state.json and the last report.md.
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
                Candidates are ranked by the key above (rank_by); one with fewer than half of the games a round plans is
                ranked last.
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
fitness +- SE, lower edge, result against Balanced; failures; timing; why the search stopped), best.json (the best
candidate with enough games so far, as {"economy": {...}, "research": {...}, "strategy": N, "stats": {...}}: a start set,
or an arm of a spec), confirm.json (a versus_first spec of the best 3 against Balanced on other maps, 12 seeds, 150
turns, to confirm the result before it becomes a preset: aitest.sh run on it, or --confirm), ablation.json and
history.csv (a line per candidate and round).

"vs Balanced" is the mean difference, over the candidate's games, between its relative assets (relative points) and the
mean of the Balanced teams' in the same game (0 = as good as Balanced), and the share of games in which it was ahead of
every Balanced team. (A ratio of assets exploded when the Balanced teams were nearly wiped out.) Results played before
this change have no such differences and count only for the fitness.

ablation.json (written when the search ends, or with --ablation NAME) is a versus_first spec whose base arm "best" is
the best candidate (by the key) and whose other arms "back_VALUE" are the best candidate with ONE changed value put back
to Balanced (an arm per changed value), 4 teams, the first 4 of the search's maps, 6 seeds. make_experiment.py is run on it to check it
and the game count is printed (arms x maps x 6 seeds x 4 slots; put fewer "seeds" or "maps" in the file for fewer
games). Play it with aitest.sh run: an arm clearly below the base in "vs base" is a value that carries the result, one
around 0 is a hitchhiker that came along.

--confirm: when the search ends, make the experiment from confirm.json, play it with run.py (the same binary and jobs) and
write its plan report (plan_report.py on a folder with the spec) to confirm_report.md; without it the command is printed.
--confirm-seeds and --confirm-turns (default 12 and 150) change the spec, e.g. for a quick check. At the start of every
round the estimated time is printed: games x the mean game time of the last round (25 s when unknown) / jobs.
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
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

import random_ai  # noqa: E402
import run  # noqa: E402
from status import format_eta  # noqa: E402

RESULTS = os.path.join(HERE, "results")
STATE_VERSION = 1
ECONOMY_PRESETS = ["Balanced", "Expansion", "Industry", "Turtle", "Large Map", "Fortress", "Early Economy"]
RESEARCH_PRESETS = ["Balanced", "Firepower", "Long range", "Armoured", "Mobile", "Cheap units"]
NUMERIC_GAME_KEYS = ("turns", "start_gold", "raw_resource", "fuel_resource", "gold_resource", "alien_derelicts",
                     "timeout", "victory_limit")
GAME_KEYS = NUMERIC_GAME_KEYS + ("maps", "opponent", "play_mode", "victory_type", "rules")
DEFAULT_MAPS = ["GREEN_3", "DESERT_6", "SNOW_2", "CRATER_3"]
YARDSTICK_TAG = "yardstick"
UNTIL_STABLE_CAP = 100  # generations when until_stable is on and the spec gives none
CONFIRM_SEEDS = 12
CONFIRM_TURNS = 150
ABLATION_SEEDS = 6
SECONDS_PER_GAME = 25.0  # the time estimate when no round has finished yet
# what the options are for a search that was started before they existed (its state.json has none of them): its old
# behaviour, not the defaults of new searches
OLD_STATE_OPTIONS = {"rank_by": "mean", "win_by": "points", "lower_k": 1.0, "until_stable": 0, "min_improvement": 0.02,
                     "stable_by": "key", "paired_crn": False, "normalize_fitness": False, "parsimony": 0.0,
                     "hall_of_fame": 0, "regimes": None, "phase_genes": False, "switch_genes": False,
                     "team_clan": None, "team_loadout": None}

DEFAULTS = {
    "start": ["Balanced"],
    "mutation": {"chance": 0.05, "min_changes": 1, "max_changes": 5, "step": 25, "jump": 0.3, "revert": None, "values": None},
    "crossover": 0.5,
    "players": 4,
    "population": 24,
    "games_per_candidate": 16,
    "generations": 10,
    "rank_by": "shrunk",
    "win_by": "points",
    "lower_k": 1.0,
    "until_stable": 0,
    "min_improvement": 0.02,
    "stable_by": "yardstick",
    "paired_crn": False,
    "normalize_fitness": False,
    "parsimony": 0.0,
    "hall_of_fame": 0,
    "regimes": None,
    "phase_genes": False,
    "switch_genes": False,
    "team_clan": None,
    "team_loadout": None,
    "game": {},
    "repeats": 1,
    "yardstick": 1,
    "top": 0.25,
    "elite": None,
    "fitness": {"win": 1.0, "points": 1.0, "assets": 1.0, "combat": 0.0},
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

SWITCH_GENES = [
    Gene("switch_smart_strategy", [0, 1], "switch", 0),
    Gene("switch_counter_build", [0, 1], "switch", 0),
]

PHASE_GENES = [
    Gene("phase_early_until", [20, 30, 35, 45, 60], "list", 35),
    Gene("phase_mid_until", [60, 75, 90, 110], "list", 75),
]
for _p in ("early", "mid", "late"):
    PHASE_GENES += [
        Gene("phase_%s_build_speed" % _p, [-1, 0, 1, 2, 3, 4, 5, 6, 7], "list", -1),
        Gene("phase_%s_mines_per_factory" % _p, [-1, 0, 1, 2, 3], "list", -1),
        Gene("phase_%s_factory_spare" % _p, [-1, 0, 4, 8, 12, 16], "list", -1),
        Gene("phase_%s_points_chase" % _p, [-1, 0, 1], "list", -1),
        Gene("phase_%s_ecospheres_early" % _p, [-1, 0, 1], "list", -1),
    ]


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

    def __init__(self, strategy_gene, values, phase_genes=False, switch_genes=False):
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
        self.phase_genes = bool(phase_genes)
        self.switch_genes = bool(switch_genes)
        keys = [g.key for g in self.genes]
        if values:
            keys = [self.full_key(v) for v in values]
        self.search = [self.by_key[k] for k in keys]
        if strategy_gene:
            self.search.append(STRATEGY_GENE)
        if self.switch_genes:
            self.search.extend(SWITCH_GENES)
        if self.phase_genes:
            self.search.extend(PHASE_GENES)
        self.extra_by_key = {g.key: g for g in ([STRATEGY_GENE] + SWITCH_GENES + PHASE_GENES)}

    def full_key(self, name):
        name = str(name)
        if name in self.by_key:
            return name
        if name in self.short:
            return self.short[name]
        die("unknown AI value %r (use ai_economy_NAME or ai_research_NAME, with or without the prefix)" % name)

    def weights(self, economy=None, research=None, strategy=None, where="start set", switches=None, phases=None):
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
        if self.switch_genes:
            sw = switches if isinstance(switches, dict) else {}
            for g in SWITCH_GENES:
                short = g.key[len("switch_"):]
                raw = sw.get(short, sw.get(g.key, g.default))
                w[g.key] = g.snap(int(raw))
        if self.phase_genes:
            ph = phases if isinstance(phases, dict) else {}
            for g in PHASE_GENES:
                val = g.default
                if g.key in ph:
                    val = ph[g.key]
                elif g.key == "phase_early_until" and "early_until" in ph:
                    val = ph["early_until"]
                elif g.key == "phase_mid_until" and "mid_until" in ph:
                    val = ph["mid_until"]
                else:
                    for p in ("early", "mid", "late"):
                        pref = "phase_%s_" % p
                        if g.key.startswith(pref) and isinstance(ph.get(p), dict):
                            short = g.key[len(pref):]
                            if short in ph[p]:
                                val = ph[p][short]
                w[g.key] = g.snap(int(val))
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
            known = {"economy", "research", "strategy", "switches", "phases", "stats", "candidate", "round", "tag", "clan"}
            odd = [k for k in entry if k not in known]
            if odd:
                die("%s: unknown keys %s (economy, research, strategy, switches, phases)" % (where, ", ".join(odd)))
            return self.weights(entry.get("economy"), entry.get("research"), entry.get("strategy"), where,
                                switches=entry.get("switches"), phases=entry.get("phases"))
        die("%s: a start set is a preset name, an object or a file path" % where)

    def mutate_value(self, gene, value, rng, percent, jump=0.0):
        levels = gene.levels
        last = len(levels) - 1
        i = gene.nearest(value)
        if gene.mode == "switch":
            j = 1 - i
        elif jump > 0 and last > 0 and rng.random() < jump:
            j = rng.choice([k for k in range(last + 1) if k != i])  # a bigger step: any other level of the grid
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
        revert = float(mutation.get("revert") or 0.0)
        for gene in rng.sample(genes, count):
            cur = out.get(gene.key, gene.default)
            if revert > 0 and cur != gene.default and rng.random() < revert:
                out[gene.key] = gene.default
            else:
                out[gene.key] = self.mutate_value(gene, cur, rng, mutation["step"], float(mutation.get("jump", 0.0)))
        return out

    def num_changed(self, weights):
        """number of searched genes differing from their default (for L0 parsimony penalty)"""
        return sum(1 for g in self.search if weights.get(g.key, g.default) != g.default)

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
        if self.switch_genes:
            switches = {}
            for g in SWITCH_GENES:
                if weights.get(g.key, g.default):
                    switches[g.key[len("switch_"):]] = int(weights[g.key])
            if switches:
                entry["switches"] = switches
        if self.phase_genes:
            phases = {"early_until": int(weights.get("phase_early_until", 35)),
                      "mid_until": int(weights.get("phase_mid_until", 75))}
            any_phase = False
            for p in ("early", "mid", "late"):
                p_obj = {}
                prefix = "phase_%s_" % p
                for g in PHASE_GENES:
                    if g.key.startswith(prefix) and not g.key.endswith("_until"):
                        val = int(weights.get(g.key, -1))
                        if val >= 0:
                            p_obj[g.key[len(prefix):]] = val
                            any_phase = True
                if p_obj:
                    phases[p] = p_obj
            if any_phase:
                entry["phases"] = phases
        if tag:
            entry["tag"] = tag
        return entry

    def full_json(self, weights):
        """best.json style: every value with its full key"""
        out = {"economy": {g.key: weights[g.key] for g in self.genes if g.key.startswith("ai_economy_")},
               "research": {g.key: weights[g.key] for g in self.genes if g.key.startswith("ai_research_")}}
        if self.strategy_gene:
            out["strategy"] = weights.get("strategy", 0)
        if self.switch_genes:
            out["switches"] = {g.key[len("switch_"):]: weights.get(g.key, g.default) for g in SWITCH_GENES}
        if self.phase_genes:
            out["phases"] = {g.key: weights.get(g.key, g.default) for g in PHASE_GENES}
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
        if self.switch_genes:
            for g in SWITCH_GENES:
                if weights.get(g.key, g.default) != g.default:
                    parts.append("%s=%s" % (g.key, weights[g.key]))
        if self.phase_genes:
            for g in PHASE_GENES:
                if weights.get(g.key, g.default) != g.default:
                    parts.append("%s=%s" % (g.key, weights[g.key]))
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


def game_scores(final, win_by="points"):
    """{team: (win, points, assets, combat)} of a game from the teams' final records. The winner is the team with the most
    victory points (ties by assets), or with win_by "combined" the team with the highest relative points + relative
    assets (points and assets weigh the same). combat is smoothed kills_value / losses_value capped at 3.0."""
    teams = list(final)
    points = {t: float(final[t].get("team_points", 0)) for t in teams}
    assets = {t: float(final[t].get("asset_value", 0)) for t in teams}
    combat = {t: min(3.0, float(final[t].get("kills_value", 0)) / max(50.0, float(final[t].get("losses_value", 0))))
              for t in teams}
    mean_points = sum(points.values()) / len(teams)
    mean_assets = sum(assets.values()) / len(teams)
    rel_points = {t: points[t] / mean_points if mean_points > 0 else 1.0 for t in teams}
    rel_assets = {t: assets[t] / mean_assets if mean_assets > 0 else 1.0 for t in teams}
    if win_by == "combined":
        order = {t: (round(rel_points[t] + rel_assets[t], 9), assets[t]) for t in teams}
    else:
        order = {t: (points[t], assets[t]) for t in teams}
    best = max(order.values())
    winners = [t for t in teams if order[t] == best]
    return {t: (1.0 / len(winners) if t in winners else 0.0, rel_points[t], rel_assets[t], combat[t]) for t in teams}


def mean(values):
    return sum(values) / len(values) if values else 0.0


def standard_error(values):
    if len(values) < 2:
        return 0.0
    m = mean(values)
    return math.sqrt(sum((v - m) ** 2 for v in values) / (len(values) - 1) / len(values))


def median(values):
    values = sorted(values)
    if not values:
        return 0.0
    middle = len(values) // 2
    return values[middle] if len(values) % 2 else (values[middle - 1] + values[middle]) / 2.0


def add_edges(opts, stats_list):
    """adds "lower" (fitness - lower_k x SE) and "key" (what ranks: the lower edge or, with rank_by mean, the fitness) to
    each stats dict. A candidate with fewer than 2 games has no SE: it gets the typical SE of the list (the median SE of
    the candidates with 2 or more games), not 0, so that one lucky game does not rank it first."""
    typical = median([s["se"] for s in stats_list if s["games"] >= 2])
    k = float(opts.get("lower_k", 1.0))
    for s in stats_list:
        s["lower"] = s["fitness"] - k * (s["se"] if s["games"] >= 2 else typical)
    # "shrunk" (empirical Bayes): every candidate's mean is pulled towards the mean of all candidates, the more the fewer
    # games it has: shrunk = grand + (mean - grand) x tau2 / (tau2 + sigma2 / games), sigma2 the variance of one game's
    # fitness (pooled over the candidates), tau2 the true spread between candidates (the spread of the means less the
    # part the game noise explains). A lucky candidate with few games is not ranked first, and a good new one is not
    # held back as much as by the lower edge, which also punishes it for having few games.
    known = [s for s in stats_list if s.get("units", s["games"]) >= 2]
    sigma2 = mean([s["se"] ** 2 * s.get("units", s["games"]) for s in known]) if known else 0.0
    if len(known) >= 3:
        grand = sum(s["fitness"] * s.get("units", s["games"]) for s in known) / sum(s.get("units", s["games"]) for s in known)
        spread = sum((s["fitness"] - grand) ** 2 for s in known) / (len(known) - 1)
        tau2 = max(spread - mean([sigma2 / s.get("units", s["games"]) for s in known]), 0.05 * spread, 1e-6)
    else:
        grand, tau2 = (mean([s["fitness"] for s in stats_list]) if stats_list else 0.0), 0.0
    for s in stats_list:
        u = s.get("units", s["games"])
        if u == 0 or tau2 <= 0.0:
            s["shrunk"] = s["fitness"] if tau2 <= 0.0 and u else grand
        else:
            s["shrunk"] = grand + (s["fitness"] - grand) * tau2 / (tau2 + sigma2 / u)
        by = opts.get("rank_by", "mean")
        s["key"] = s["lower"] if by == "lower" else s["shrunk"] if by == "shrunk" else s["fitness"]
    return stats_list


def candidate_stats(results, fit, opts=None):
    """the means of a candidate's per-game results, its fitness with the standard error, and the result against the
    Balanced teams of its games. With paired_crn, fitness and SE are computed over paired-world (cand - opp) diffs
    so map/seed/clan variance cancels out; with normalize_fitness, components are scaled by fixed reference SDs."""
    w_win = float(fit.get("win", 1.0))
    w_pts = float(fit.get("points", 1.0))
    w_ast = float(fit.get("assets", 1.0))
    w_cmb = float(fit.get("combat", 0.0))
    norm = bool(opts and opts.get("normalize_fitness"))
    paired = bool(opts and opts.get("paired_crn"))
    s_win, s_pts, s_ast, s_cmb = (0.35, 0.40, 0.30, 0.25) if norm else (1.0, 1.0, 1.0, 1.0)

    if paired and results and any(r.get("pair_key") for r in results):
        by_pair = {}
        for r in results:
            pk = r.get("pair_key") or r["game"]
            by_pair.setdefault(pk, []).append(r)
        per_unit = []
        for rs in by_pair.values():
            dw = mean([r["win"] - r.get("opp_win", 0.0) for r in rs])
            dp = mean([r["points"] - r.get("opp_points", 1.0) for r in rs])
            da = mean([r["assets"] - r.get("opp_assets", 1.0) for r in rs])
            dc = mean([r.get("combat", 1.0) - r.get("opp_combat", 1.0) for r in rs])
            per_unit.append(w_win * (dw / s_win) + w_pts * (dp / s_pts) + w_ast * (da / s_ast) + w_cmb * (dc / s_cmb))
    else:
        per_unit = [w_win * (r["win"] / s_win) + w_pts * (r["points"] / s_pts) +
                    w_ast * (r["assets"] / s_ast) + w_cmb * (r.get("combat", 1.0) / s_cmb) for r in results]

    vs_assets = [r["bal_assets_diff"] for r in results if r.get("bal_assets_diff") is not None]
    vs_points = [r["bal_points_diff"] for r in results if r.get("bal_points_diff") is not None]
    ahead = [r["ahead"] for r in results if r.get("ahead") is not None]
    vs_score = [r["bal_assets_diff"] + r["bal_points_diff"] for r in results
                if r.get("bal_assets_diff") is not None and r.get("bal_points_diff") is not None]
    return {"vs_score": mean(vs_score) if vs_score else None,
            "vs_score_se": standard_error(vs_score) if len(vs_score) >= 2 else None, "games": len(results),
            "units": len(per_unit),
            "win": mean([r["win"] for r in results]),
            "points": mean([r["points"] for r in results]), "assets": mean([r["assets"] for r in results]),
            "combat": mean([r.get("combat", 1.0) for r in results]),
            "fitness": mean(per_unit), "se": standard_error(per_unit),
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
                "repeats": args.repeats, "yardstick": args.yardstick, "seed": args.seed, "rank_by": args.rank_by,
                "lower_k": args.lower_k, "win_by": args.win_by, "until_stable": args.until_stable, "min_improvement": args.min_improvement,
                "stable_by": args.stable_by, "parsimony": args.parsimony, "hall_of_fame": args.hall_of_fame}
    for key, value in override.items():
        if value is not None:
            opts[key] = value
    for flag, key in ((args.paired_crn, "paired_crn"), (args.normalize_fitness, "normalize_fitness"),
                      (args.phase_genes, "phase_genes"), (args.switch_genes, "switch_genes")):
        if flag:
            opts[key] = True
    opts["parsimony"] = float(opts.get("parsimony", 0.0))
    opts["hall_of_fame"] = int(opts.get("hall_of_fame", 0))
    if opts["mutation"].get("revert") is None:
        opts["mutation"]["revert"] = 0.25 if opts["parsimony"] > 0 else 0.0
    for key, value in (("chance", args.mutation_chance), ("min_changes", args.min_changes),
                       ("max_changes", args.max_changes), ("step", args.step), ("jump", args.jump)):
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
    if opts["rank_by"] not in ("lower", "mean", "shrunk"):
        die("rank_by is \"shrunk\" (the mean pulled towards the mean of all candidates the more the fewer games it has), "
            "\"lower\" (fitness - lower_k x SE) or \"mean\"")
    if opts.get("win_by", "points") not in ("points", "combined"):
        die("win_by is \"points\" (the most victory points wins) or \"combined\" (the highest relative points + assets)")
    opts["lower_k"] = float(opts["lower_k"])
    opts["min_improvement"] = float(opts["min_improvement"])
    opts["until_stable"] = int(opts["until_stable"])
    if opts.get("stable_by", "yardstick") not in ("yardstick", "key"):
        die("stable_by is \"yardstick\" (the best margin over the Balanced teams) or \"key\" (the best ranking key)")
    if opts["lower_k"] < 0 or opts["min_improvement"] < 0 or opts["until_stable"] < 0:
        die("lower_k, min_improvement and until_stable must be 0 or more")
    if opts["until_stable"] and "generations" not in spec and args.generations is None:
        opts["generations"] = UNTIL_STABLE_CAP  # with until_stable, generations is only a cap
    opts["yardstick"] = int(opts["yardstick"])
    if opts["population"] < 2:
        die("population must be 2 or more")
    mutation = opts["mutation"]
    if not 0 <= float(mutation["chance"]) <= 1:
        die("mutation chance is from 0 to 1")
    if int(mutation["min_changes"]) > int(mutation["max_changes"]) or int(mutation["min_changes"]) < 0:
        die("mutation min_changes must be 0 or more and not above max_changes")
    if not 0 <= float(mutation["jump"]) <= 1:
        die("mutation jump is a chance from 0 to 1")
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
    if opts.get("team_clan") is not None:
        opts["team_clan"] = int(opts["team_clan"])
    if opts.get("team_loadout") is not None:
        spec_dir = os.path.dirname(os.path.abspath(args.spec)) if getattr(args, "spec", None) else None
        opts["team_loadout"] = resolve_loadout(opts["team_loadout"], spec_dir)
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
    # a run folder that was deleted after extract_runs.py is read from its extract (results/extracts/NAME.jsonl.gz)
    extracts_dir = os.path.join(RESULTS, "extracts")
    if dirs == "all":
        names = {os.path.basename(d) for d in glob.glob(os.path.join(RESULTS, "random_*")) +
                 glob.glob(os.path.join(RESULTS, "p7_a_random_ai")) if os.path.isdir(d)}
        names |= {os.path.basename(p)[:-len(".jsonl.gz")] for p in glob.glob(os.path.join(extracts_dir, "random_*.jsonl.gz")) +
                  glob.glob(os.path.join(extracts_dir, "p7_a_random_ai.jsonl.gz"))}
        dirs = []
        for name in sorted(names):
            folder = os.path.join(RESULTS, name)
            dirs.append(folder if os.path.isdir(folder) else os.path.join(extracts_dir, name + ".jsonl.gz"))
    else:
        found = []
        for d in ([dirs] if isinstance(dirs, str) else list(dirs)):
            for base in (RESULTS, os.getcwd()):
                path = os.path.join(base, d)
                if os.path.isdir(path):
                    found.append(path)
                    break
            else:
                extract = os.path.join(extracts_dir, os.path.basename(os.path.normpath(d)) + ".jsonl.gz")
                if os.path.isfile(extract):
                    found.append(extract)
                else:
                    die("%s: the random run folder %r does not exist (nor its extract)" % (where, d))
        dirs = found
    teams, games, versions = [], 0, {}

    def games_of(folder):
        if folder.endswith(".jsonl.gz"):
            import extract_runs
            for _, _, config, _, final in extract_runs.iter_games(folder):
                yield config, final
            return
        for path in sorted(glob.glob(os.path.join(folder, "*.jsonl"))):
            if not path.endswith("failures.jsonl"):
                yield read_metrics(path)

    for folder in dirs:
        for records, final in games_of(folder):
            if len(final) < 2 or any(t not in records for t in final):
                continue
            games += 1
            scores = game_scores(final, config.get("win_by", "points"))
            for team, (win, points, assets) in scores.items():
                record = records[team]
                version = final[team].get("ai_version", "none")
                value = fit["win"] * win + fit["points"] * points + fit["assets"] * assets
                economy = {k: v for k, v in record.get("economy", {}).items() if "ai_economy_" + k in space.by_key}
                research = {k: v for k, v in record.get("research", {}).items() if "ai_research_" + k in space.by_key}
                weights = space.weights(economy, research, record.get("strategy"), where)
                teams.append((value, weights, version, os.path.basename(folder).replace(".jsonl.gz", "")))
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


def find_search_state(config, spec_dir, where):
    """the state.json path of a from_search entry: a search name (results/evolve/NAME/), or a path of a state.json or of
    the folder that holds it"""
    if isinstance(config, str):
        config = {"name": config} if re.fullmatch(r"[A-Za-z0-9_.-]+", config) and \
            os.path.isfile(os.path.join(RESULTS, "evolve", config, "state.json")) else {"path": config}
    if not isinstance(config, dict) or not ({"name", "path"} & set(config)):
        die("%s: from_search is {\"name\": SEARCH, \"top\": N} or {\"path\": \"path/to/state.json\", \"top\": N}" % where)
    odd = [k for k in config if k not in ("name", "path", "top")]
    if odd:
        die("%s: unknown keys in from_search: %s (name, path, top)" % (where, ", ".join(odd)))
    if "name" in config:
        path = os.path.join(RESULTS, "evolve", str(config["name"]), "state.json")
        if not os.path.isfile(path):
            die("%s: there is no search %s (%s)" % (where, config["name"], path))
        return path
    for base in (os.getcwd(), spec_dir, ROOT):
        path = os.path.join(base, str(config["path"]))
        if os.path.isdir(path):
            path = os.path.join(path, "state.json")
        if os.path.isfile(path):
            return path
    die("%s: cannot find the state file %s" % (where, config["path"]))


def import_from_search(space, config, opts, spec_dir, where):
    """([(weights, origin)], note): the top candidates of an earlier search by the ranking key (this search's rank_by and
    lower_k; the fitness weights, the games a round planned and the results are the earlier search's own), with at least
    the games a round of that search planned. Only their weights are taken, the results are not carried over (another AI
    version may play differently)."""
    top = int(config.get("top", 8)) if isinstance(config, dict) else 8
    path = find_search_state(config, spec_dir, where)
    try:
        with open(path) as f:
            old = json.load(f)
        old_opts = old["options"]
        candidates = old["candidates"]
    except (OSError, ValueError, KeyError) as error:
        die("%s: cannot read the search state %s: %s" % (where, path, error))
    fit = {k: float(v) for k, v in dict(DEFAULTS["fitness"], **old_opts.get("fitness", {})).items()}
    planned = int(old_opts.get("games_per_candidate", 12)) * int(old_opts.get("repeats", 1))
    scored = [(cid, candidate_stats(c["results"], fit)) for cid, c in candidates.items() if c.get("results")]
    add_edges(opts, [stats for _, stats in scored])
    for need in (planned, planned / 2.0):
        pool = [(cid, stats) for cid, stats in scored if stats["games"] >= need]
        if pool:
            break
    else:
        die("%s: no candidate of search %s has %.0f games or more" % (where, old.get("name", path), planned / 2.0))
    pool.sort(key=lambda p: (-p[1]["key"], p[0]))
    picked, seen = [], set()
    name = old.get("name", os.path.basename(os.path.dirname(path)))
    for cid, stats in pool:
        weights = candidates[cid]["weights"]
        economy = {k: v for k, v in weights.items() if k.startswith("ai_economy_") and k in space.by_key}
        research = {k: v for k, v in weights.items() if k.startswith("ai_research_") and k in space.by_key}
        switches = {k: v for k, v in weights.items() if k.startswith("switch_")}
        phases = {k: v for k, v in weights.items() if k.startswith("phase_")}
        mapped = space.weights(economy, research, weights.get("strategy"), where, switches=switches, phases=phases)
        fp = fingerprint(mapped)
        if fp in seen:
            continue
        seen.add(fp)
        picked.append((mapped, "search %s %s (%.3f +- %.3f, lower %.3f, %d games)" % (
            name, cid, stats["fitness"], stats["se"], stats["lower"], stats["games"])))
        if len(picked) >= top:
            break
    note = ("seeded with the top %d candidates of search %s (AI version %s, %d rounds, ranked by %s, at least %.0f games), "
            "weights only; results not carried over" % (len(picked), name, old.get("ai_version", "?"), old.get("round", 0),
                                                        opts.get("rank_by", "mean"), need))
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
        elif isinstance(entry, dict) and "from_search" in entry:
            picked, note = import_from_search(space, entry["from_search"], opts, spec_dir, where)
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


def resolve_loadout(value, spec_dir=None):
    if value is None or isinstance(value, dict):
        return value
    if not isinstance(value, str):
        die("team_loadout must be a loadout JSON object or file path")
    bases = [os.getcwd(), HERE, ROOT]
    if spec_dir:
        bases.insert(1, spec_dir)
    for base in bases:
        path = os.path.join(base, value)
        if os.path.isfile(path):
            try:
                with open(path) as f:
                    data = json.load(f)
            except (OSError, ValueError) as error:
                die("cannot read team_loadout %s: %s" % (path, error))
            if not isinstance(data, dict) or "units" not in data:
                die("team_loadout %s must be a loadout JSON object with 'units'" % path)
            return data
    die("team_loadout file not found: %s" % value)


def apply_team_defaults(entry, opts):
    out = dict(entry)
    if opts.get("team_clan") is not None and "clan" not in out:
        out["clan"] = int(opts["team_clan"])
    if opts.get("team_loadout") is not None and "loadout" not in out:
        out["loadout"] = opts["team_loadout"]
    return out


def build_round(space, opts, candidates, round_no, rng, hof=None):
    """the experiment (list of game entries) of a round"""
    players = opts["players"]
    low, high = (players, players) if isinstance(players, int) else (min(players), max(players))
    yardstick = apply_team_defaults({"economy": "Balanced", "tag": YARDSTICK_TAG}, opts)

    if opts.get("paired_crn"):
        # Paired Common Random Numbers (CRN) mirror evaluation: every candidate plays the exact same
        # (world, seed, opponent) pairs with swapped seats so map/spawn/clan variance cancels out.
        pairs = max(1, opts["games_per_candidate"] // 2)
        regimes = opts.get("regimes") or [{}]
        hof_list = list(hof or [])
        hof_cap = int(opts.get("hall_of_fame", 0))
        worlds = []
        for w_idx in range(pairs):
            reg = dict(opts["game"])
            r_spec = dict(regimes[w_idx % len(regimes)])
            r_players = r_spec.pop("players", None)
            r_spec.pop("name", None)
            reg.update(r_spec)
            settings = draw_game(reg, rng)
            if r_players is not None:
                p_lo, p_hi = (r_players, r_players) if isinstance(r_players, int) else (min(r_players), max(r_players))
                count = rng.randint(p_lo, p_hi)
            else:
                count = rng.randint(low, high)
            seed = rng.randint(1, 99999999)
            if hof_cap > 0 and hof_list and (w_idx % 2 == 1):
                opp_weights = hof_list[(w_idx // 2) % len(hof_list)]
                opp_entry = apply_team_defaults(space.team_entry(opp_weights, "hof"), opts)
            else:
                opp_entry = dict(yardstick)
            worlds.append((w_idx, settings, count, seed, opp_entry))

        games = []
        for cid in candidates:
            cand_entry = apply_team_defaults(space.team_entry(candidates[cid]["weights"], cid), opts)
            for w_idx, settings, count, seed, opp_entry in worlds:
                for swap in (0, 1):
                    teams = []
                    for slot in range(count):
                        is_cand = (slot % 2 == 0) if swap == 0 else (slot % 2 == 1)
                        teams.append(dict(cand_entry) if is_cand else dict(opp_entry))
                    entry = {"id": "g%03d_%s_w%02d_p%d" % (round_no, cid, w_idx, swap),
                             "seed": seed, "teams": teams}
                    entry.update(settings)
                    games.append(entry)
        rng.shuffle(games)
        return games

    pool = [cid for cid in candidates for _ in range(opts["games_per_candidate"])]
    rng.shuffle(pool)
    setups = []
    while pool:
        count = rng.randint(low, high)
        slots = count - opts["yardstick"]
        picked = []
        for _ in range(min(slots, len(pool))):
            # a candidate meets other candidates, not itself, unless the pool has nothing else left
            index = next((i for i, cid in enumerate(pool) if cid not in picked), 0)
            picked.append(pool.pop(index))
        teams = [apply_team_defaults(space.team_entry(candidates[cid]["weights"], cid), opts) for cid in picked]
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
        scores = game_scores(final, opts.get("win_by", "points"))
        tags = [t.get("tag") for t in entry["teams"]]
        yard = [t for t, tag in enumerate(tags) if tag == YARDSTICK_TAG]
        pair_key = re.sub(r"_p[01]$", "", entry["id"]) if opts.get("paired_crn") else None
        for slot, tag in enumerate(tags):
            candidate = state["candidates"].get(tag)
            if candidate is None or any(r["game"] == entry["id"] and r["slot"] == slot for r in candidate["results"]):
                continue
            win, points, assets, combat = scores[slot]
            result = {"gen": state["round"], "game": entry["id"], "slot": slot, "win": win, "points": points,
                      "assets": assets, "combat": combat, "bal_assets_diff": None, "bal_points_diff": None,
                      "ahead": None}
            if pair_key is not None:
                opps = [t for t, ttag in enumerate(tags) if ttag != tag]
                if opps:
                    result["pair_key"] = pair_key
                    result["opp_win"] = mean([scores[t][0] for t in opps])
                    result["opp_points"] = mean([scores[t][1] for t in opps])
                    result["opp_assets"] = mean([scores[t][2] for t in opps])
                    result["opp_combat"] = mean([scores[t][3] for t in opps])
            if yard:
                # the candidate's relative assets / points minus the mean of the Balanced teams' in the same game (a
                # ratio explodes when the Balanced teams are nearly wiped out; the difference cannot)
                result["bal_assets_diff"] = assets - mean([scores[t][2] for t in yard])
                result["bal_points_diff"] = points - mean([scores[t][1] for t in yard])
                mine = (float(final[slot].get("team_points", 0)), float(final[slot]["asset_value"]))
                best = max((float(final[t].get("team_points", 0)), float(final[t]["asset_value"])) for t in yard)
                result["ahead"] = 1.0 if mine > best else 0.0
            candidate["results"].append(result)
    return missing


def rank(state, opts, ids, space=None):
    """ids sorted best first: by the ranking key (the lower edge fitness - lower_k x SE, shrunk, or mean)
    minus parsimony * changed_genes, over every game played; candidates with too few games last"""
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    planned = opts["games_per_candidate"] * opts["repeats"]
    all_stats = add_edges(opts, [candidate_stats(state["candidates"][cid]["results"], fit, opts) for cid in ids])
    parsimony = float(opts.get("parsimony", 0.0))
    if parsimony > 0 and space is not None:
        for cid, stats in zip(ids, all_stats):
            changed = space.num_changed(state["candidates"][cid]["weights"])
            stats["changed"] = changed
            stats["key"] -= parsimony * changed
    keyed = []
    for cid, stats in zip(ids, all_stats):
        thin = stats["games"] < planned / 2.0
        keyed.append((thin, -stats["key"] if stats["games"] else 0.0, cid, stats))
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


def vs_text(stats):
    """the result against the Balanced teams of the candidate's games, as text"""
    if stats["vs_assets"] is None:
        return ""
    return "assets %+.2f, points %+.2f, ahead %s" % (stats["vs_assets"], stats["vs_points"] or 0.0, pct(stats["ahead"]))


def write_report(root, space, opts, state, round_no, ranking, parents, elites, failed, games, timing):
    """gen_NNN/report.md"""
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    planned = opts["games_per_candidate"] * opts["repeats"]
    by = opts.get("rank_by", "mean")
    lines = ["# Search %s, round %d of %s\n" % (state["name"], round_no, "up to %d" % opts["generations"]
                                                if opts.get("until_stable") else opts["generations"]),
             "Fitness = %g x win rate + %g x points + %g x assets (means over every game of the candidate, in any round; "
             "SE of the per-game sum). win = %s, points and assets "
             "relative to the game's mean. lower = fitness - %g x SE (a candidate with fewer than 2 games gets the "
             "typical SE of the round). shrunk = the fitness pulled towards the mean of all candidates, the more the fewer games a candidate has (empirical Bayes). Ranked by %s. A candidate with fewer than %.1f games (half of the %d a round "
             "plans) is ranked last (marked *). vs Balanced: the candidate's relative assets and relative points minus "
             "the mean of the Balanced teams' in the same game (mean differences, 0 = as good as Balanced), and the "
             "share of its games in which it was ahead of every Balanced team.\n" % (
                 fit["win"], fit["points"], fit["assets"],
                 "the highest relative points + relative assets of the game" if opts.get("win_by") == "combined"
                 else "the most victory points at the end (ties by assets)", float(opts.get("lower_k", 1.0)),
                 {"lower": "the lower edge (lower)", "shrunk": "the shrunk fitness (shrunk)"}.get(by, "the fitness (mean)"),
                 planned / 2.0, planned),
             "%d candidates, %d games planned, search seed %d, AI version %s.\n" % (
                 len(ranking), len(games), opts["seed"], state["ai_version"])]
    if round_no == 1 and state.get("seeding"):
        lines += ["Seeding: " + "; ".join(state["seeding"]) + "\n"]
    lines += ["| # | id | parents | changed against Balanced | games | round games | win | points | assets | fitness +- SE | lower | shrunk | vs Balanced | next |",
              "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
    for place, (cid, stats, thin) in enumerate(ranking, 1):
        candidate = state["candidates"][cid]
        this_round = [r for r in candidate["results"] if r["gen"] == round_no]
        role = "elite" if cid in elites else ("parent" if cid in parents else "")
        vs = vs_text(stats)
        lines.append("| %d | %s%s | %s | %s | %d | %d | %s | %.2f | %.2f | %.3f +- %.3f | %.3f | %.3f | %s | %s |" % (
            place, cid, "*" if thin else "", ", ".join(candidate["parents"]) or candidate["origin"],
            space.changes(candidate["weights"]), stats["games"], len(this_round), pct(stats["win"]),
            stats["points"], stats["assets"], stats["fitness"], stats["se"], stats["lower"], stats["shrunk"], vs, role))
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
    """the best candidates over the whole search by the ranking key that have enough games (a full round if any has, else
    half a round)"""
    planned = opts["games_per_candidate"] * opts["repeats"]
    scored = search_stats(state, opts)
    for need in (planned, planned / 2.0):
        pool = [(s, cid) for s, cid in scored if s["games"] >= need]
        if pool:
            pool.sort(key=lambda p: (-p[0]["key"], p[1]))
            return pool[:count]
    return []


def search_stats(state, opts):
    """[(stats, id)] of every candidate that has played, with the lower edges (the typical SE is the one of the whole search)"""
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    ids = [cid for cid, c in state["candidates"].items() if c["results"]]
    use_yard_only = bool(opts.get("paired_crn") and int(opts.get("hall_of_fame", 0)) > 0)
    def _res(cid):
        rs = state["candidates"][cid]["results"]
        if use_yard_only:
            yr = [r for r in rs if r.get("bal_assets_diff") is not None]
            if yr:
                return yr
        return rs
    stats = add_edges(opts, [candidate_stats(_res(cid), fit, opts) for cid in ids])
    return list(zip(stats, ids))


def best_key(state, opts):
    """the ranking key of the best candidate that has at least the planned games (None when none has): what until_stable watches"""
    planned = opts["games_per_candidate"] * opts["repeats"]
    keys = [s["key"] for s, _ in search_stats(state, opts) if s["games"] >= planned]
    return max(keys) if keys else None


def best_yardstick(state, opts):
    """the best margin over the Balanced teams (relative assets + relative points, less one SE) of the candidates that
    have at least the planned games (None when none has): what until_stable watches with stable_by yardstick"""
    planned = opts["games_per_candidate"] * opts["repeats"]
    values = [s["vs_score"] - s["vs_score_se"] for s, _ in search_stats(state, opts)
              if s["games"] >= planned and s.get("vs_score") is not None and s.get("vs_score_se") is not None]
    return max(values) if values else None


def stable_rounds(state, opts):
    """(rounds in a row without an improvement of the best key by more than min_improvement, the key it is measured from)"""
    reference, stale = None, 0
    for number in sorted(int(r) for r in state["rounds"]):
        field = "best_yardstick" if opts.get("stable_by", "key") == "yardstick" else "best_key"
        value = state["rounds"][str(number)].get(field)
        if value is None:
            continue
        if reference is None or value > reference + float(opts.get("min_improvement", 0.02)):
            reference, stale = value, 0
        else:
            stale += 1
    return stale, reference


def fixed_game_settings(game):
    """the game settings of a spec as fixed values (confirm.json, ablation.json): opponent, resources, mode, rules"""
    out = {"opponent": fixed_setting(game.get("opponent", "expert"), "opponent"),
           "start_gold": fixed_setting(game.get("start_gold", 150), "start_gold"),
           "raw_resource": fixed_setting(game.get("raw_resource", 1), "raw_resource"),
           "fuel_resource": fixed_setting(game.get("fuel_resource", 1), "fuel_resource"),
           "gold_resource": fixed_setting(game.get("gold_resource", 1), "gold_resource"),
           "alien_derelicts": fixed_setting(game.get("alien_derelicts", 0), "alien_derelicts"),
           "play_mode": fixed_setting(game.get("play_mode", "simultaneous"), "play_mode")}
    if "rules" in game:
        out["rules"] = game["rules"]
    return out


def stop_reason(state, opts):
    """why the search has no next round, or "" when it goes on: the generations cap, or until_stable rounds in a row
    without an improvement of the best key by more than min_improvement"""
    stable = int(opts.get("until_stable", 0))
    if stable:
        stale, reference = stable_rounds(state, opts)
        if stale >= stable:
            what = "margin over the Balanced teams (relative assets + points, less one SE)" \
                if opts.get("stable_by", "key") == "yardstick" else \
                {"lower": "lower edge", "shrunk": "shrunk fitness"}.get(opts.get("rank_by"), "fitness")
            return "stable: the best %s has not improved by more than %g for %d rounds in a row (%.3f at the last " \
                   "improvement)" % (what, float(opts.get("min_improvement", 0.02)), stale, reference)
    if state["round"] >= opts["generations"]:
        return "reached the generations limit of %d rounds%s" % (
            opts["generations"], " before %d stable rounds" % stable if stable else "")
    return ""


def add_stop_to_report(root, round_no, reason):
    """the stop reason at the end of the last round's report.md (replaced when the search is started again)"""
    path = os.path.join(root, "gen_%03d" % round_no, "report.md")
    try:
        with open(path) as f:
            text = f.read()
    except OSError:
        return
    text = text.split("\n## Why the search stopped")[0].rstrip("\n")
    with open(path, "w") as f:
        f.write(text + "\n\n## Why the search stopped\n\n%s.\n" % reason)


def write_best(root, space, opts, state, confirm_seeds=CONFIRM_SEEDS, confirm_turns=CONFIRM_TURNS):
    best = eligible_best(state, opts, 3)
    if not best:
        return
    stats, cid = best[0]
    out = space.full_json(state["candidates"][cid]["weights"])
    out["candidate"] = cid
    out["round"] = state["round"]
    out["rank_by"] = opts.get("rank_by", "mean")
    out["stats"] = {k: (round(v, 4) if isinstance(v, float) else v) for k, v in stats.items()}
    with open(os.path.join(root, "best.json"), "w") as f:
        json.dump(out, f, indent=2)
    # confirm.json: the best 3 against Balanced on other maps, 12 seeds (confirm_seeds), 150 turns
    game = opts["game"]
    used = game.get("maps", DEFAULT_MAPS)
    used = [used] if isinstance(used, str) else used
    planets = ["%s_%d" % (kind, n) for kind in ("SNOW", "CRATER", "GREEN", "DESERT") for n in range(1, 7)]
    others = [p for p in planets if p not in used]
    maps = random.Random(opts["seed"] + 1).sample(others, min(4, len(others)))
    arms = {"Balanced": apply_team_defaults({"economy": "Balanced"}, opts)}
    for _, name in best:
        if state["candidates"][name]["weights"] != space.weights(strategy=state["candidates"][name]["weights"].get("strategy")):
            arms[name] = apply_team_defaults(space.team_entry(state["candidates"][name]["weights"]), opts)
    confirm_game = dict(fixed_game_settings(game),
                        victory_type=fixed_setting(game.get("victory_type", "duration"), "victory_type"),
                        victory_limit=int(fixed_setting(game.get("victory_limit", 300), "victory_limit")),
                        timeout=max(900, 6 * confirm_turns))
    confirm = {"name": "%s_confirm" % state["name"], "turns": confirm_turns, "maps": maps, "seeds": list(range(1, confirm_seeds + 1)),
               "teams": 4, "layout": "versus_first", "game": confirm_game, "arms": arms,
               "_note": "the best candidates of search %s against Balanced on maps the search did not use; play it with "
                        "aitest.sh run before the weights become a preset" % state["name"]}
    with open(os.path.join(root, "confirm.json"), "w") as f:
        json.dump(confirm, f, indent=2)


def gene_name(gene):
    """a value's name as the reports write it"""
    if gene.key.startswith("ai_economy_"):
        return gene.key[len("ai_economy_"):]
    return "research_" + gene.key[len("ai_research_"):] if gene.key.startswith("ai_research_") else gene.key


def write_ablation(root, space, opts, state, candidate=None):
    """ablation.json: a versus_first spec whose base arm is the best candidate and whose other arms are the best candidate
    with ONE changed value put back to Balanced (one arm per changed value), on the search's maps with 12 seeds. It shows
    which values carry the result. make_experiment.py must accept it: it is run on it (into a temporary file) to check
    and print the game count. Returns the spec path, or None."""
    if candidate:
        if candidate not in state["candidates"]:
            print("ablation: the search has no candidate %s" % candidate)
            return None
        cid = candidate
    else:
        best = eligible_best(state, opts, 1)
        if not best:
            print("ablation: no candidate with enough games yet")
            return None
        _, cid = best[0]
    weights = state["candidates"][cid]["weights"]
    genes = [g for g in space.genes if weights[g.key] != g.default]
    if space.strategy_gene and weights.get("strategy"):
        genes.append(STRATEGY_GENE)
    if not genes:
        print("ablation: the best candidate %s is Balanced, nothing to put back" % cid)
        return None
    arms = {"best": apply_team_defaults(space.team_entry(weights), opts)}
    for gene in genes:
        back = dict(weights)
        back[gene.key] = gene.default
        arms["back_" + gene_name(gene)] = apply_team_defaults(space.team_entry(back), opts)
    game = opts["game"]
    maps = game.get("maps", DEFAULT_MAPS)
    # at most 4 maps and 6 seeds: with one arm per changed value the experiment grows fast (an arm plays maps x seeds x
    # 4 slot games); edit the file for more
    maps = ([maps] if isinstance(maps, str) else list(maps))[:4]
    turns = int(fixed_setting(game.get("turns", 150), "turns"))
    limit = int(fixed_setting(game["victory_limit"], "victory_limit")) if "victory_limit" in game else \
        (300 if turns <= 200 else turns + 100)
    timeout = int(fixed_setting(game["timeout"], "timeout")) if "timeout" in game else max(900, 6 * turns)
    settings = dict(fixed_game_settings(game), victory_type=fixed_setting(game.get("victory_type", "duration"), "victory_type"),
                    victory_limit=limit, timeout=timeout)
    spec = {"name": "%s_ablation" % state["name"], "turns": turns, "maps": maps, "seeds": list(range(1, ABLATION_SEEDS + 1)),
            "teams": 4, "layout": "versus_first", "game": settings, "arms": arms,
            "_note": "search %s, best candidate %s: arm 'best' is the base, every other arm is the best candidate with one "
                     "changed value put back to Balanced (%d arms). 'vs base' in the report is that arm minus the best "
                     "candidate: clearly negative = the value carries the result, around 0 = a hitchhiker" % (
                         state["name"], cid, len(genes))}
    path = os.path.join(root, "ablation.json")
    with open(path, "w") as f:
        json.dump(spec, f, indent=2)
    count = check_experiment(path)
    print("ablation: %s, best %s, %d changed values: %d arms x %d maps x %d seeds x 4 slots = %s games" % (
        path, cid, len(genes), len(arms) - 1, len(maps), ABLATION_SEEDS, count if count is not None else "?"))
    print("  play it with: tools/aitest/aitest.sh run %s   (fewer games: put fewer \"seeds\" or \"maps\" in it)" % (
        os.path.relpath(path, ROOT)))
    return path


def check_experiment(spec_path):
    """runs make_experiment.py on a spec into a temporary file; returns its game count (None, with a message, when it
    refuses the spec)"""
    folder = tempfile.mkdtemp(prefix="evolve_check_")
    try:
        done = subprocess.run([sys.executable, os.path.join(HERE, "make_experiment.py"), spec_path, "--out",
                               os.path.join(folder, "experiment.json")], capture_output=True, text=True)
        found = re.search(r": (\d+) games ->", done.stdout)
        if done.returncode != 0 or not found:
            print("make_experiment.py does not accept %s: %s" % (spec_path, (done.stderr or done.stdout).strip()),
                  file=sys.stderr)
            return None
        return int(found.group(1))
    finally:
        shutil.rmtree(folder, ignore_errors=True)


def run_confirm(root, state, args):
    """--confirm: makes the experiment of confirm.json, plays it with run.py (the search's binary and jobs) and writes its
    plan report (plan_report.py on a folder that holds the spec) to confirm_report.md; returns run.py's exit code"""
    spec_path = os.path.join(root, "confirm.json")
    if not os.path.isfile(spec_path):
        print("--confirm: there is no confirm.json (no candidate with enough games)")
        return 1
    with open(spec_path) as f:
        name = json.load(f).get("name") or "%s_confirm" % state["name"]
    made = subprocess.run([sys.executable, os.path.join(HERE, "make_experiment.py"), spec_path], capture_output=True, text=True)
    if made.returncode != 0:
        print("make_experiment.py does not accept confirm.json: %s" % (made.stderr or made.stdout).strip(), file=sys.stderr)
        return 1
    print(made.stdout.strip(), flush=True)
    command = [sys.executable, os.path.join(HERE, "run.py"), os.path.join(HERE, "experiments", name + ".json"),
               "--jobs", str(args.jobs)]
    if args.binary:
        command += ["--binary", args.binary]
    print("confirm: " + " ".join(command[2:]), flush=True)
    code = stream(command, dict(os.environ))
    if Child.stopping or code in (130, 2):
        print("confirm stopped; run it again with: tools/aitest/aitest.sh run %s" % os.path.relpath(spec_path, ROOT))
        return code
    folder = os.path.join(root, "confirm_plan")
    os.makedirs(folder, exist_ok=True)
    shutil.copyfile(spec_path, os.path.join(folder, name + ".json"))
    report = os.path.join(root, "confirm_report.md")
    done = subprocess.run([sys.executable, os.path.join(HERE, "plan_report.py"), folder, "--out", report],
                          capture_output=True, text=True)
    if done.returncode != 0:
        print("plan_report.py failed: %s" % (done.stderr or done.stdout).strip(), file=sys.stderr)
        return code or 1
    print("confirm report: %s" % report)
    with open(report) as f:
        print("\n".join(line for line in f.read().splitlines() if line.startswith("|") or line.startswith("##")), flush=True)
    return code


def write_history(root, space, opts, state):
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    with open(os.path.join(root, "history.csv"), "w", newline="") as f:
        out = csv.writer(f)
        out.writerow(["round", "id", "parents", "origin", "role", "rank", "games_round", "win_round", "points_round",
                      "assets_round", "fitness_round", "games_total", "win_total", "points_total", "assets_total",
                      "fitness_total", "se_total", "lower_total", "vs_balanced_assets_diff", "vs_balanced_points_diff",
                      "ahead_of_balanced", "changes"])
        for number in sorted(int(r) for r in state["rounds"]):
            info = state["rounds"][str(number)]
            if "ranking" not in info:
                continue
            totals = add_edges(opts, [candidate_stats([r for r in state["candidates"][cid]["results"] if r["gen"] <= number],
                                                      fit, opts) for cid in info["ranking"]])
            for place, (cid, total) in enumerate(zip(info["ranking"], totals), 1):
                candidate = state["candidates"][cid]
                now = [r for r in candidate["results"] if r["gen"] == number]
                this = candidate_stats(now, fit, opts)
                role = "elite" if cid in info["elites"] else ("parent" if cid in info["parents"] else "")
                out.writerow([number, cid, " ".join(candidate["parents"]), candidate["origin"], role, place, this["games"],
                              "%.4f" % this["win"], "%.4f" % this["points"], "%.4f" % this["assets"],
                              "%.4f" % this["fitness"], total["games"], "%.4f" % total["win"], "%.4f" % total["points"],
                              "%.4f" % total["assets"], "%.4f" % total["fitness"], "%.4f" % total["se"],
                              "%.4f" % total["lower"],
                              "" if total["vs_assets"] is None else "%.4f" % total["vs_assets"],
                              "" if total["vs_points"] is None else "%.4f" % total["vs_points"],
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


def stream(command, env, timing=None):
    """runs a child process, copies its output, and returns its exit code; signals that stop the search reach it"""
    # item 211: run.py draws its status block in place when this script writes to a terminal
    if sys.stdout.isatty() and "AITEST_TTY" not in env:
        env = dict(env, AITEST_TTY="1", COLUMNS=str(shutil.get_terminal_size((120, 24)).columns))
    Child.process = subprocess.Popen(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                     bufsize=1)
    for line in Child.process.stdout:
        print(line, end="", flush=True)
        # a line can start with the escape sequences that erase the status block
        found = re.search(r"done \S+ in (\d+) s", line)
        if found and timing is not None:
            timing["game_seconds"].append(int(found.group(1)))
    code = Child.process.wait()
    Child.process = None
    return code


def play(root, gendir, games, todo, opts, args, homes, timing, after=None):
    """plays the games of the round that have no result and did not fail before; returns run.py's exit code. after:
    the search's time after this round for run.py's estimate line ({"seconds": s} or {"runs": n})"""
    if not todo:
        return 0
    command = [sys.executable, os.path.join(HERE, "run.py"), os.path.join(gendir, "experiment.json"), "--out", gendir,
               "--jobs", str(args.jobs)]
    if args.binary:
        command += ["--binary", args.binary]
    if len(todo) < len(games):
        command += ["--only", ",".join(todo)]
    env = dict(os.environ, AITEST_HOMES=homes, AITEST_AFTER_LABEL="search" if opts.get("until_stable") else "all rounds")
    for key in ("AITEST_AFTER_SECONDS", "AITEST_AFTER_RUNS"):
        env.pop(key, None)
    if after and "seconds" in after:
        env["AITEST_AFTER_SECONDS"] = "%.0f" % after["seconds"]
    elif after and "runs" in after:
        env["AITEST_AFTER_RUNS"] = "%.2f" % after["runs"]
    print("round %s: %s" % (os.path.basename(gendir), " ".join(command[2:])), flush=True)
    return stream(command, env, timing)


def rounds_after(state, opts, round_no, finished=False):
    """the search's time after round round_no: the mean seconds of the last 5 finished rounds (round_no itself when it
    has finished) times the rounds left (with until_stable the rounds up to the cap: an upper bound), or that many runs
    before a round finished"""
    left = max(0, int(opts["generations"]) - round_no)
    last = round_no if finished else round_no - 1
    done = [state["rounds"][str(n)].get("seconds") for n in range(last, 0, -1)
            if str(n) in state["rounds"] and state["rounds"][str(n)].get("seconds")][:5]
    if done:
        return {"seconds": left * sum(done) / len(done)}
    return {"runs": left}


def default_jobs():
    cores = os.cpu_count() or 2
    return cores - 2 if cores > 3 else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0],
                                     epilog="The options of the spec are described in the docstring of evolve.py and in "
                                            "tools/aitest/README.md.")
    parser.add_argument("spec", nargs="?", help="the spec file (not needed with --ablation)")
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
    parser.add_argument("--paired-crn", action="store_true",
                        help="evaluate every candidate on shared mirrored (world, seed) pairs against yardstick/HoF")
    parser.add_argument("--normalize-fitness", action="store_true",
                        help="scale win/points/assets/combat by fixed reference SDs so points variance does not dominate")
    parser.add_argument("--parsimony", type=float,
                        help="L0 penalty subtracted from ranking key per changed gene (kills hitchhikers)")
    parser.add_argument("--hall-of-fame", type=int,
                        help="number of past round champions kept as paired-CRN opponents alongside Balanced")
    parser.add_argument("--phase-genes", action="store_true",
                        help="evolve Early/Mid/Late game-phase economy thresholds and overrides")
    parser.add_argument("--switch-genes", action="store_true",
                        help="evolve Stage 1 AI switches (smart_strategy, counter_build)")
    parser.add_argument("--seed", type=int)
    parser.add_argument("--rank-by", choices=["shrunk", "lower", "mean"],
                        help="rank by the shrunk fitness (default), the lower edge (fitness - lower-k x SE) or the mean")
    parser.add_argument("--win-by", choices=["points", "combined"],
                        help="the winner of a game: the most victory points, or the highest relative points + assets")
    parser.add_argument("--lower-k", type=float, help="the SE multiple of the lower edge (default 1)")
    parser.add_argument("--stable-by", choices=["yardstick", "key"],
                        help="what until_stable watches: the best margin over the Balanced teams (default; the fitness is "
                             "relative to a field that gets stronger every round) or the best ranking key")
    parser.add_argument("--until-stable", type=int, help="go on until the best lower edge has not improved by more than "
                                                         "min-improvement for N rounds (0 = off); --generations is the cap")
    parser.add_argument("--min-improvement", type=float, help="the improvement that counts for --until-stable (default 0.02)")
    parser.add_argument("--jump", type=float, help="chance that a mutated value jumps to a random level (default 0.3)")
    parser.add_argument("--candidate", help="with --ablation: the candidate id to test (default: the best one), e.g. a "
                                            "candidate that did best in the confirm test")
    parser.add_argument("--ablation", metavar="NAME", help="write results/evolve/NAME/ablation.json (the best candidate "
                                                           "with one changed value put back to Balanced per arm) and exit")
    parser.add_argument("--confirm", action="store_true", help="after the search ends play confirm.json and write its report")
    parser.add_argument("--confirm-seeds", type=int, default=CONFIRM_SEEDS, help="seeds of confirm.json (default 12)")
    parser.add_argument("--confirm-turns", type=int, default=CONFIRM_TURNS, help="turns of confirm.json (default 150)")
    args = parser.parse_args()
    if args.binary:
        args.binary = os.path.abspath(args.binary)
    args.jobs = max(1, args.jobs)

    if args.ablation:
        state_path = os.path.join(RESULTS, "evolve", args.ablation, "state.json")
        try:
            with open(state_path) as f:
                state = json.load(f)
        except (OSError, ValueError) as error:
            die("--ablation: cannot read the state of search %s: %s" % (args.ablation, error))
        for key, value in OLD_STATE_OPTIONS.items():
            state["options"].setdefault(key, value)
        space = Space(state["options"]["strategy_gene"], state["options"]["mutation"].get("values"),
                      state["options"].get("phase_genes", False), state["options"].get("switch_genes", False))
        return 0 if write_ablation(os.path.dirname(state_path), space, state["options"], state, args.candidate) else 1
    if not args.spec:
        parser.error("a spec file is needed (or --ablation NAME)")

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
        # a search from before these options existed keeps its old behaviour (rank by the mean, no stopping rule, no jumps)
        for key, value in OLD_STATE_OPTIONS.items():
            opts.setdefault(key, value)
        opts["mutation"].setdefault("jump", 0.0)
        if args.generations:
            opts["generations"] = args.generations
        if args.until_stable is not None:
            opts["until_stable"] = max(0, args.until_stable)
        if args.stable_by is not None:
            opts["stable_by"] = args.stable_by
        ignored = [flag for flag, value in (("population", args.population), ("games-per-candidate", args.games_per_candidate),
                                            ("top", args.top), ("elite", args.elite), ("mutation-chance", args.mutation_chance),
                                            ("min-changes", args.min_changes), ("max-changes", args.max_changes),
                                            ("step", args.step), ("crossover", args.crossover), ("players", args.players),
                                            ("repeats", args.repeats), ("yardstick", args.yardstick), ("turns", args.turns),
                                            ("maps", args.maps), ("seed", args.seed), ("rank-by", args.rank_by),
                                            ("lower-k", args.lower_k), ("min-improvement", args.min_improvement),
                                            ("jump", args.jump)) if value is not None]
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

    space = Space(opts["strategy_gene"], opts["mutation"].get("values"),
                  opts.get("phase_genes", False), opts.get("switch_genes", False))
    fit = {k: float(v) for k, v in opts["fitness"].items()}
    for sig in (getattr(signal, name) for name in ("SIGINT", "SIGTERM", "SIGHUP") if hasattr(signal, name)):
        signal.signal(sig, on_signal)

    while True:
        round_no = state["round"]
        if state["phase"] == "done":
            reason = stop_reason(state, opts)
            if reason:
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
            games = build_round(space, opts, {c["id"]: c for c in population}, round_no, rng, state.get("hof"))
            with open(os.path.join(gendir, "experiment.json"), "w") as f:
                json.dump(games, f, indent=1)
            state["rounds"][str(round_no)] = {"population": state["population"], "seconds": 0.0, "games": len(games)}
            state["phase"] = "play"
            save_state(state_path, state, rng)
            last = [state["rounds"][str(n)].get("mean_game_seconds") for n in range(round_no - 1, 0, -1)]
            last = next((v for v in last if v), None)
            per_game = last or SECONDS_PER_GAME
            print("round %d of %s: %d candidates, %d games; estimated %.0f min (%d games x %.0f s %s / %d games at once)" % (
                round_no, "up to %d" % opts["generations"] if opts["until_stable"] else opts["generations"],
                len(population), len(games), len(games) * per_game / args.jobs / 60.0, len(games), per_game,
                "mean game time of the last round" if last else "assumed", args.jobs), flush=True)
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
        code = play(root, gendir, games, todo, opts, args, homes, timing, rounds_after(state, opts, round_no))
        elapsed = time.time() - started
        if Child.stopping or code in (130, 2):
            info["seconds"] += elapsed
            save_state(state_path, state, rng)
            print("search %s stopped in round %d; start it again with the same name to go on" % (name, round_no),
                  flush=True)
            sys.exit(2 if code == 2 and not Child.stopping else 130)
        if code != 0 and todo and all(read_valid_game(gendir, g, version) is None for g in games):
            info["seconds"] += elapsed
            save_state(state_path, state, rng)
            die("round %d finished 0 of %d games (run.py exit code %d); check AITEST_RUN_ROOT / binary and try again" % (
                round_no, len(games), code))

        missing = score_round(state, opts, games, gendir, version)
        failed = copy_failures(root, gendir, games, round_no, version, args.binary)
        for gid in missing:
            if gid not in failed:
                failed[gid] = {"id": gid, "reason": "no result (run.py exit code %s)" % code, "seconds": ""}
        failed = {gid: rec for gid, rec in failed.items() if gid in {g["id"] for g in games}}
        info["seconds"] += elapsed
        timing.update(failed=len(failed), finished=len(games) - len(missing), seconds=info["seconds"])
        ranking = rank(state, opts, state["population"], space)
        parents = [cid for cid, _, _ in ranking[:parent_count(opts)]]
        elites = parents[:elite_count(opts)]
        hof_cap = int(opts.get("hall_of_fame", 0))
        if hof_cap > 0 and ranking:
            hof = state.setdefault("hof", [])
            champ_w = state["candidates"][ranking[0][0]]["weights"]
            if all(fingerprint(w) != fingerprint(champ_w) for w in hof):
                hof.append(dict(champ_w))
                if len(hof) > hof_cap:
                    del hof[:-hof_cap]
        info.update(ranking=[cid for cid, _, _ in ranking], parents=parents, elites=elites,
                    failed=sorted(failed), best_key=best_key(state, opts),
                    best_yardstick=best_yardstick(state, opts))
        if timing["game_seconds"]:
            info["mean_game_seconds"] = mean(timing["game_seconds"])
        report = write_report(root, space, opts, state, round_no, ranking, parents, elites, failed, games, timing)
        write_best(root, space, opts, state, args.confirm_seeds, args.confirm_turns)
        write_history(root, space, opts, state)
        state["phase"] = "done"
        save_state(state_path, state, rng)
        print("round %d done: %s" % (round_no, report))
        print("search: %d of %s rounds, %s" % (
            round_no, "up to %d" % opts["generations"] if opts["until_stable"] else opts["generations"],
            format_eta(rounds_after(state, opts, round_no, finished=True).get("seconds", 0.0))), flush=True)
        for place, (cid, stats, thin) in enumerate(ranking[:5], 1):
            print("  %d. %s fitness %.3f +- %.3f, lower %.3f, %d games, win %s%s" % (
                place, cid, stats["fitness"], stats["se"], stats["lower"], stats["games"], pct(stats["win"]),
                ", vs Balanced " + vs_text(stats) if stats["vs_assets"] is not None else ""), flush=True)
        if opts["until_stable"]:
            stale, reference = stable_rounds(state, opts)
            watched = info.get("best_yardstick") if opts.get("stable_by", "key") == "yardstick" else info.get("best_key")
            print("  best %s %s, %d of %d rounds without an improvement of more than %g" % (
                "margin over Balanced" if opts.get("stable_by", "key") == "yardstick" else "key",
                "%.3f" % watched if watched is not None else "none yet", stale,
                opts["until_stable"], float(opts["min_improvement"])), flush=True)
    state["stop_reason"] = reason
    save_state(state_path, state, rng)
    print("search %s stopped after %d rounds: %s" % (name, state["round"], reason))
    print("best.json, confirm.json and history.csv are in %s" % root)
    add_stop_to_report(root, state["round"], reason)
    write_best(root, space, opts, state, args.confirm_seeds, args.confirm_turns)
    write_ablation(root, space, opts, state)
    confirm_path = os.path.join(root, "confirm.json")
    if args.confirm:
        run_confirm(root, state, args)
    elif os.path.isfile(confirm_path):
        print("confirm the best candidates with: tools/aitest/aitest.sh run %s   (or start the search again with --confirm)" % (
            os.path.relpath(confirm_path, ROOT)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
