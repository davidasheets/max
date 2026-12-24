#!/usr/bin/env python3
"""Screening: which of many settings make a computer player stronger, all tested at once in the same games.

A spec whose "random_ai" object has "settings" (make_experiment.py calls generate(), plan_report.py the reports):

  "random_ai": {"setups": 128, "seed": 2701, "share": 0.4,
                "base": {"profile": "builder", "switches": {"counter_build": 1}},
                "variants": {"std_150": {"raw_resource": 1, ..., "start_gold": 150}, ...},
                "settings": {"switches.army_plants": [0, 1], "economy.factory_spare": [6, 0, 10],
                             "research.range": [250, 175], "phases": ["profile", false]}}

Every team is the base team with a random mix of the settings: each setting has, with the chance "share", one of its other
levels instead of its first one (the first level is the one the base plays with). A setup is a map, a map seed (resources,
start sites, clans) and as many mixes as there are teams. It is played once per seat, the mixes move on by one seat from
game to game, so every mix plays from every seat. The start site decides most of a single game; this takes it out, and the
error is less than half of that of as many games on setups of their own.

The report: per mix the mean over its games of rel (asset value / mean of the game), of alive (% not eliminated) and of won
(% with the most assets), compared with the other mixes of its setup. One regression over all mixes gives every level's
effect with the other settings held fixed; the errors are clustered by setup. Only complete setups count.

usage: screening.py RESULTS_DIR [RESULTS_DIR ...] [--ai-version N] [--out REPORT.md]
"""
import argparse
import glob
import json
import math
import os
import random
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUTCOMES = ("rel", "alive", "won")
# the rule for a level that counts, fixed before the games are played (docs/plans/ai-screening.md)
POOLED_Z, HALF_Z, PAIR_Z = 3.0, 1.5, 4.0


# ---- the games


def draw_mixes(options, count, teams):
    """the mixes of every setup, {setting: level}, and the map seed of the setup"""
    rng = random.Random(int(options.get("seed", 1)))
    share = float(options.get("share", 0.4))
    out = []
    for _ in range(count):
        mixes = [{key: rng.choice(levels[1:]) if rng.random() < share else levels[0]
                  for key, levels in options["settings"].items()} for _ in range(teams)]
        out.append((rng.randint(1, 99999999), mixes))
    return out


def team_entry(base, mix, settings, tag):
    """the team of the game file: the base with the levels of the mix that differ from it"""
    team = json.loads(json.dumps(base))
    for key, level in mix.items():
        if level == settings[key][0]:
            continue
        part, _, name = key.partition(".")
        if name:
            team.setdefault(part, {})[name] = level
        else:
            team[part] = level
    team["tag"] = tag
    return team


def generate(spec, name):
    options = spec["random_ai"]
    teams = int(spec.get("teams", 4))
    maps = spec["maps"]
    variants = list(options.get("variants", {"": {}}).items())
    games = []
    for i, (seed, mixes) in enumerate(draw_mixes(options, int(options["setups"]), teams)):
        variant, extra = variants[i // len(maps) % len(variants)]
        entries = [team_entry(options["base"], mix, options["settings"], "mix%d" % m) for m, mix in enumerate(mixes)]
        for shift in range(teams):
            games.append(dict(spec.get("game", {}), **extra, id="%s_%04d_%s_r%d" % (name, i, variant or "game", shift),
                              seed=seed, world=maps[i % len(maps)], turns=int(spec.get("turns", 150)),
                              teams=[entries[(seat + shift) % teams] for seat in range(teams)]))
    return games


# ---- the results


def played_level(config, key):
    """the level the game says the team had (None: the game does not say, e.g. a switch the team does not set)"""
    part, _, name = key.partition(".")
    if name:
        return config.get(part, {}).get(name)
    return False if "+no_%s" % part in config.get("label", "") else "profile"


def read_game(path, version):
    config, final = {}, {}
    with open(path) as f:
        for line in f:
            if '"config"' in line:
                record = json.loads(line)
                config[record["team"]] = record
            elif '"final"' in line:
                record = json.loads(line)
                if record.get("final") and record.get("ai_version") == version and "asset_value" in record:
                    final[record["team"]] = record
    return config, final


def load(results_dir, version):
    """(rows, notes, settings): a row per mix of every complete setup, {"cluster", "mix", rel, alive, won}"""
    with open(os.path.join(results_dir, "random_ai_spec.json")) as f:
        spec = json.load(f)
    options, teams = spec["random_ai"], int(spec.get("teams", 4))
    name = os.path.basename(os.path.normpath(results_dir))
    found = {}
    for path in glob.glob(os.path.join(results_dir, "*.jsonl")):
        match = re.search(r"_(\d{4})_[^/\\]*_r(\d+)\.jsonl$", path)
        if match:
            try:
                config, final = read_game(path, version)
            except (OSError, ValueError, KeyError):
                continue
            if len(config) == len(final) == teams:
                found.setdefault(int(match.group(1)), {})[int(match.group(2))] = (config, final)
    rows, wrong, turns = [], [], []
    for i, (_, mixes) in enumerate(draw_mixes(options, int(options["setups"]), teams)):
        games = found.get(i, {})
        if len(games) < teams:
            continue
        sums = [dict.fromkeys(OUTCOMES, 0.0) for _ in mixes]
        for shift, (config, final) in games.items():
            assets = [final[t]["asset_value"] for t in range(teams)]
            total = sum(assets) / teams or 1
            turns.append(final[0].get("turn", 0))
            for seat in range(teams):
                m = (seat + shift) % teams
                sums[m]["rel"] += assets[seat] / total / teams
                sums[m]["alive"] += 100.0 * (not final[seat].get("eliminated", 0)) / teams
                sums[m]["won"] += 100.0 * (assets[seat] == max(assets)) / teams
                for key, level in mixes[m].items():
                    played = played_level(config[seat], key)
                    first = options["settings"][key][0]
                    if played != level and not (played is None and level == first):
                        wrong.append("%s setup %d game %d team %d: %s is %s, not %s" % (
                            name, i, shift, seat, key, played, level))
        rows += [dict(sums[m], cluster=(name, i), mix=mix) for m, mix in enumerate(mixes)]
    played = sum(len(g) for g in found.values())
    notes = "%s: %d of %d games finished, %d of %d setups complete, %d teams with other settings than asked for" % (
        name, played, int(options["setups"]) * teams, len(rows) // teams, int(options["setups"]), len(wrong))
    return rows, notes, options["settings"], wrong


# ---- the regression (plain Python, there is no numpy on the test machine)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def within(rows, values):
    """the values less the mean of their setup"""
    sums = {}
    for row, value in zip(rows, values):
        total = sums.setdefault(row["cluster"], [0.0, 0])
        total[0] += value
        total[1] += 1
    return [value - sums[row["cluster"]][0] / sums[row["cluster"]][1] for row, value in zip(rows, values)]


def partial_out(column, basis):
    for unit in basis:
        factor = dot(column, unit)
        column = [c - factor * u for c, u in zip(column, unit)]
    return column


def orthonormal(columns):
    basis = []
    for column in columns:
        size = dot(column, column)
        rest = partial_out(partial_out(column, basis), basis)
        length = dot(rest, rest)
        if length > 1e-9 * max(size, 1e-12):
            root = math.sqrt(length)
            basis.append([c / root for c in rest])
    return basis


def effect(rows, column, others, residual):
    """(effect, standard error) of a column with the others (an orthonormal basis) held fixed; "residual" is the outcome
    less everything the others explain. None when the games cannot tell them apart."""
    rest = partial_out(column, others)
    size = dot(rest, rest)
    if size < 1e-6 * max(dot(column, column), 1e-12):
        return None
    value = dot(rest, residual) / size
    scores = {}
    for row, x, y in zip(rows, rest, residual):
        scores[row["cluster"]] = scores.get(row["cluster"], 0.0) + x * (y - value * x)
    clusters, count = len(scores), len(rows)
    free = count - clusters - len(others) - 1
    if clusters < 2 or free < 1:
        return None
    scale = clusters / (clusters - 1) * (count - clusters) / free
    return value, math.sqrt(scale * sum(s * s for s in scores.values())) / size


def analyse(rows, settings, pairs=False):
    """{(setting, level): {"n", outcome: (effect, error)}}, and {(level a, level b): (effect, error)} on rel"""
    terms = [(key, level) for key, levels in settings.items() for level in levels[1:]]
    raw = {t: [1.0 if row["mix"][t[0]] == t[1] else 0.0 for row in rows] for t in terms}
    columns = {t: within(rows, raw[t]) for t in terms}
    outcomes = {o: within(rows, [row[o] for row in rows]) for o in OUTCOMES}
    single = {}
    for t in terms:
        others = orthonormal([columns[u] for u in terms if u != t])
        single[t] = {"n": int(sum(raw[t]))}
        for o in OUTCOMES:
            single[t][o] = effect(rows, columns[t], others, partial_out(outcomes[o], others))
    both = {}
    if pairs:
        basis = orthonormal(list(columns.values()))
        residual = partial_out(outcomes["rel"], basis)
        for i, a in enumerate(terms):
            for b in terms[i + 1:]:
                if a[0] != b[0]:
                    product = within(rows, [x * y for x, y in zip(raw[a], raw[b])])
                    both[a, b] = effect(rows, product, basis, residual)
    return single, both


def z_of(pair):
    return pair[0] / pair[1] if pair and pair[1] > 0 else 0.0


def cell(pair, form="%+.3f +- %.3f"):
    return "%s (%+.1f)" % (form % pair, z_of(pair)) if pair else ""


def level_text(term):
    return "`%s` = %s" % (term[0], {False: "off"}.get(term[1], term[1]) if isinstance(term[1], bool) else term[1])


def counts(whole, halves):
    """the level counts: clear over all games, and the same way in every half"""
    sign = 1 if z_of(whole) > 0 else -1
    return abs(z_of(whole)) >= POOLED_Z and all(sign * z_of(h) >= HALF_Z for h in halves)


def report(results_dirs, version, title):
    """the lines of the report over all the folders (the halves of a plan) together"""
    out = ["## %s\n" % title]
    parts, wrong, settings = [], [], None
    for results_dir in results_dirs:
        try:
            rows, notes, part_settings, part_wrong = load(results_dir, version)
        except OSError:
            out.append("- %s: not played yet" % os.path.basename(results_dir))
            continue
        out.append("- " + notes)
        if settings is not None and part_settings != settings:
            sys.exit("the runs screen different settings, they cannot be read together")
        settings = part_settings
        wrong += part_wrong
        parts.append(rows)
    out += ["  - " + line for line in wrong[:10]] + [""]
    rows = [row for part in parts for row in part]
    terms = sum(len(levels) - 1 for levels in (settings or {}).values())
    if len(rows) < 2 * terms:
        return out + ["Too few complete setups for a result yet.\n"]
    whole, pairs = analyse(rows, settings, pairs=True)
    big = [part for part in parts if len(part) >= 2 * terms]
    halves = [analyse(part, settings)[0] for part in big] if len(big) > 1 else []
    order = sorted(whole, key=lambda t: -z_of(whole[t]["rel"]))

    errors = sorted(whole[t]["rel"][1] for t in order if whole[t]["rel"])
    out.append("Effect of each level against the first level of its setting, the other settings held fixed; z = effect / "
               "standard error in brackets. Typical error on rel: %.3f. \"Counts\": z of %.1f or more over all games and "
               "%.1f or more the same way in each half. With %d levels, a z of 2 turns up by chance once or twice.\n" % (
                   errors[len(errors) // 2] if errors else float("nan"), POOLED_Z, HALF_Z, terms))
    if len(halves) < 2:
        out.append("**The halves are not both there yet: no level or pair counts before that.**\n")
    out += ["| Level | instead of | mixes | rel, all games |" + "".join(" half %d: z |" % (i + 1) for i in range(len(halves))) +
            " alive % | won % | Counts |", "|---|---|---|---|" + "---|" * len(halves) + "---|---|---|"]
    for t in order:
        line = whole[t]
        parts_z = [h[t]["rel"] for h in halves]
        verdict = ""
        if len(halves) > 1 and counts(line["rel"], parts_z):
            verdict = "**better**" if line["rel"][0] > 0 else "**worse**"
        out.append("| %s | %s | %d | %s |%s %s | %s | %s |" % (
            level_text(t), settings[t[0]][0], line["n"], cell(line["rel"]),
            "".join(" %+.1f |" % z_of(p) for p in parts_z), cell(line["alive"], "%+.1f +- %.1f"),
            cell(line["won"], "%+.1f +- %.1f"), verdict))

    top = sorted((p for p in pairs if pairs[p]), key=lambda p: -abs(z_of(pairs[p])))[:12]
    out += ["", "### Pairs\n", "What two levels do together beyond the sum of the two, on rel. %d pairs were looked at, so a z "
            "of 3 comes up by chance; only %.0f or more is worth a test of its own.\n" % (len(pairs), PAIR_Z),
            "| Level | with | rel beyond the sum |", "|---|---|---|"]
    out += ["| %s | %s | %s%s |" % (level_text(a), level_text(b), cell(pairs[a, b]),
                                    " **worth a test**" if len(halves) > 1 and abs(z_of(pairs[a, b])) >= PAIR_Z else "") for a, b in top]
    return out + [""]


def main():
    sys.path.insert(0, HERE)
    import run

    parser = argparse.ArgumentParser()
    parser.add_argument("results_dirs", nargs="+")
    parser.add_argument("--ai-version", type=int, default=None)
    parser.add_argument("--out", default=None)
    args = parser.parse_args()
    text = "\n".join(report(args.results_dirs, args.ai_version or run.read_ai_version(), "Screening"))
    if args.out:
        with open(args.out, "w") as f:
            f.write(text + "\n")
    else:
        print(text)


if __name__ == "__main__":
    main()
