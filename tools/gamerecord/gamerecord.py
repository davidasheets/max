#!/usr/bin/env python3
"""Reads the game records of M.A.X. Port (files *.maxrec, see docs/game-record.md): what every team built, bought,
researched and lost, turn by turn, and how the player's choices differ from those of the computer players.

usage: gamerecord.py list [FOLDER]
       gamerecord.py show    [FILE] [--team N] [--turns A-B] [--all-moves]
       gamerecord.py compare [FILE ...] [--at 10,20,30,...]
       gamerecord.py unit    [FILE] ID
       gamerecord.py turn    [FILE] N [--team N]
       gamerecord.py saves   [FILE] [--turn N] [--out SAVE]

FILE is a record; without one the newest record of the player's games is taken, and "-2" is the one before it.

  list     the records of a folder: map, turns, teams
  show     one team (the human player when the game has one): the start, everything it did in the order of the turns,
           and how it builds
  compare  a column for each team of the game or games: when the first of each building came, what each team had at some
           turns, how it built, what it paid for
  unit     the life of one unit
  turn     everything that happened in one turn in its order: ways, shots, jobs, and the research at its end
  saves    the saves that belong to the record; with --turn unpacks one, for the game or for a test game ("load")
"""
import argparse
import collections
import glob
import json
import math
import os
import re
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPTS = os.path.join(HERE, "..", "..", "src", "assets", "scripts")

ATTRIBUTES = ["attack", "shots", "range", "armor", "hits", "speed", "scan", "cost", "ammo", "move and fire", "fuel",
              "storage", "attack radius", "agent"]
TOPICS = ["attack", "shots", "range", "armor", "hits", "speed", "scan", "cost"]
STRATEGIES = ["Random", "Defensive", "Missiles", "Air", "Sea", "Scout Horde", "Tank Horde", "Fast Attack",
              "Combined Arms", "Espionage", "Fortress", "Evolved Random", "Vanguard", "Apex", "Sovereign", "Builder",
              "Creeper"]
CLANS = ["random", "The Chosen", "Crimson Path", "Von Griffin", "Ayer's Hand", "Musashi", "Sacred Eights",
         "7 Knights", "Axis Inc."]
TEAMS = ["Red", "Green", "Blue", "Gray", "Yellow", "Orange", "Purple", "Indigo"]

BUILDERS = {"CONSTRCT", "ENGINEER"}
MINES = {"MININGST", "SMLMINE"}
FACTORIES = {"SHIPYARD", "LIGHTPLT", "LANDPLT", "AIRPLT", "TRAINHAL"}
TURRETS = {"GUNTURRT", "ANTIAIR", "ARTYTRRT", "ANTIMSSL"}
ARMY = {"SCOUT", "TANK", "ARTILLRY", "ROCKTLCH", "MISSLLCH", "SP_FLAK", "COMMANDO", "INFANTRY", "FASTBOAT", "CORVETTE",
        "BATTLSHP", "SUBMARNE", "MSSLBOAT", "FIGHTER", "BOMBER", "JUGGRNT", "ALNTANK", "ALNASGUN", "ALNPLANE"}
SMALL = {"CNCT_4W", "ROAD", "BLOCK", "LANDMINE", "SEAMINE"}
RUBBLE = {"SMLRUBLE", "LRGRUBLE"}

# the material a full builder carries is not in the record, the largest load seen stands for it
MODE_AUTO = 0x08 | 0x10 | 0x20 | 0x40 | 0x80 | 0x100
MODE_DISABLED = 0x04
# the steps of a way, "a" is north and on clockwise
DIRECTIONS = ["north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"]
STEPS = dict(zip("abcdefgh", [(0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1)]))
TICKS_PER_SECOND = 24
LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"

GROUPS = [("mines", MINES), ("builders", BUILDERS), ("constructors", {"CONSTRCT"}), ("engineers", {"ENGINEER"}),
          ("factories", FACTORIES), ("turrets", TURRETS), ("radars", {"RADAR"}), ("army", ARMY),
          ("surveyors", {"SURVEYOR"}), ("research centers", {"RESEARCH"})]


def default_folders():
    """where the game keeps the records: its preferences folder on Windows (also seen from WSL) and Linux, and the
    folders of portable copies of the game (with a file .portable) next to the source folder"""
    result = [os.path.join(os.environ.get("XDG_DATA_HOME") or os.path.expanduser("~/.local/share"), "max-port")]
    if os.environ.get("APPDATA"):
        result.append(os.path.join(os.environ["APPDATA"], "M.A.X. Port"))
    result += glob.glob("/mnt/c/Users/*/AppData/Roaming/M.A.X. Port")
    result += [os.path.dirname(p) for p in glob.glob(os.path.join(HERE, "..", "..", "..", "*", ".portable"))]
    return [os.path.join(p, "game_records") for p in result]


def find_records(folder=None):
    files = []
    for path in [folder] if folder else default_folders():
        try:
            files += [os.path.join(path, name) for name in os.listdir(path) if name.endswith(".maxrec")]
        except OSError:
            pass
    return sorted(files, key=lambda p: (os.path.getmtime(p), p))


def find_record(name):
    if name and not re.fullmatch(r"-\d+", name):
        return name
    files = find_records()
    back = int(name[1:]) if name else 1
    if len(files) < back:
        sys.exit("no such record in %s" % " or ".join(default_folders()))
    return files[-back]


def unit_names():
    """the English names of the unit types by their resource names, from the files of the game"""
    try:
        with open(os.path.join(SCRIPTS, "units.json"), encoding="utf-8") as f:
            units = json.load(f)["units"]
        with open(os.path.join(SCRIPTS, "language.json"), encoding="utf-8") as f:
            texts = json.load(f)["language"]
    except (OSError, ValueError, KeyError):
        return {}
    result = {}
    for key, unit in units.items():
        text = texts.get(str(unit.get("singular_name", ""))[2:])
        if text:
            result[key] = text["en-US"]
    result["SMLMINE"] = "Small Mining Station"
    return result


class Turn:
    """the state at the end of a turn and what happened in it"""

    def __init__(self, number, units, teams, line):
        self.number = number
        self.units = units
        self.teams = teams
        self.hits = line.get("hit", [])
        self.upgrades = line.get("up", [])
        # enemy units that left the sight of a team in the turn: (team, unit) and the last place
        self.sightings = {(row[0], row[1]): (row[2], row[3]) for row in line.get("saw", [])}
        # by team the cells seen in the turn but neither at the end of the turn before nor at its end (Sight.of_runs)
        self.passed = {row[0]: row[1] for row in line.get("pass", [])}
        # what happened, in its order: [kind, tick, values...], see docs/game-record.md
        self.acts = line.get("act", [])
        # by team all cells it surveyed until then
        self.surveyed = {}
        self.before = None


class Sight:
    """What a team sees, as a bit for every cell of the map. A unit sees every cell not farther away than its
    scan range, so the area follows from the places of the units."""

    def __init__(self, width, height):
        self.size = (width, height)
        self.circles = {}

    def circle(self, x, y, scan):
        key = (x, y, scan)
        if key not in self.circles:
            width, height = self.size
            result = 0
            for row in range(max(0, y - scan), min(height, y + scan + 1)):
                half = math.isqrt(scan * scan - (row - y) ** 2)
                first, last = max(0, x - half), min(width - 1, x + half)
                result |= ((1 << (last - first + 1)) - 1) << (row * width + first)
            self.circles[key] = result
        return self.circles[key]

    def of_units(self, units):
        result = 0
        for unit in units:
            if unit.get("c", 0):
                result |= self.circle(unit.get("x", 0), unit.get("y", 0), unit["c"])
        return result

    @staticmethod
    def numbers(text):
        """the numbers in a text, five bits a letter"""
        count = shift = 0
        for letter in text:
            value = LETTERS.index(letter)
            count |= (value % 32) << shift
            shift += 5
            if value < 32:
                yield count
                count = shift = 0

    @staticmethod
    def of_runs(text):
        """the cells of a part "pass" or "svy": in turn how many are not marked and marked"""
        result = cell = 0
        marked = False
        for count in Sight.numbers(text):
            if marked:
                result |= ((1 << count) - 1) << cell
            cell += count
            marked = not marked
        return result

    @staticmethod
    def of_amounts(text):
        """{cell: amount} of a part of "ore": in turn how many cells have nothing and the amount in the next one"""
        result = {}
        cell = 0
        numbers = Sight.numbers(text)
        for empty, amount in zip(numbers, numbers):
            cell += empty
            result[cell] = amount
            cell += 1
        return result

    def share(self, cells):
        return 100.0 * cells.bit_count() / (self.size[0] * self.size[1])


class Record:
    NAMES = unit_names()

    def __init__(self, path):
        self.path = path
        self.header = None
        self.turns = []
        # the state the next line changes; after a load it is the one of the save, in the middle of a turn
        self.state = None
        # (turn of the load, last turn that was played before it)
        self.attempts = []
        # turns that are not in the record: it was switched off
        self.missing = []
        self.ended = False
        # by turn the places of the saves in the file that belongs to the record
        self.saves = {}
        # how the game ended, when it was not just left
        self.over = None
        with open(path, encoding="utf-8") as f:
            for number, text in enumerate(f, 1):
                try:
                    line = json.loads(text)
                except ValueError:
                    # the game or the computer stopped in the middle of the last line
                    print("%s: line %d is damaged, skipped" % (path, number), file=sys.stderr)
                    continue
                self.read(line)
        if self.header is None or not self.turns:
            sys.exit("%s: no game record" % path)
        self.types = self.header["units"]
        self.keys = {key: i for i, key in enumerate(self.header["team_keys"])}
        self.start = self.turns[0]
        self.teams = [t["team"] for t in self.header["teams"]]
        self.info = {t["team"]: t for t in self.header["teams"]}
        # a record of before the vision was kept does not know it, and with the whole map open there is none to compare
        self.has_vision = bool(self.header.get("vision")) and not self.header["rules"].get("all_visible")
        self.sight = Sight(*self.header["size"])
        self.has_acts = bool(self.header.get("acts"))
        # {"raw": {cell: amount}, ...}, empty for a record of before it was kept and for a network game
        self.ore = {key: Sight.of_amounts(text) for key, text in self.header.get("ore", {}).items()}
        self.topic_keys = self.header.get("topic_keys", ["centers", "level"])

    def read(self, line):
        if "maxrec" in line:
            if line["maxrec"] != 1:
                sys.exit("%s: format %s, this tool reads format 1" % (self.path, line["maxrec"]))
            self.header = line
            return
        kind = next(iter(line))
        number = line[kind]
        if kind in ("start", "load"):
            if kind == "load":
                # the game goes on from an earlier turn: what was played after it was given up
                last = self.turns[-1].number if self.turns else 0
                self.turns = [t for t in self.turns if t.number < number]
                self.saves = {turn: at for turn, at in self.saves.items() if turn <= number}
                if last >= number:
                    self.attempts.append((number, last))
                elif self.turns and last < number - 1:
                    self.missing.append((last + 1, number - 1))
            before = Turn(0, {}, [], {})
            number -= 1
        else:
            before = self.state
        self.ended = kind == "end"
        self.over = line.get("over")
        units = dict(before.units)
        for row in line.get("new", []):
            units[row[0]] = self.apply(dict(t=0, o=0, x=0, y=0, b=-1, i=-1), row)
        moved = line.get("mv", [])
        for i in range(0, len(moved), 3):
            units[moved[i]] = dict(units[moved[i]], x=moved[i + 1], y=moved[i + 2])
        for row in line.get("chg", []):
            units[row[0]] = self.apply(dict(units[row[0]]), row)
        for unit in line.get("gone", []):
            units.pop(unit, None)
        teams = [dict(t) for t in before.teams]
        for row in line.get("team", []):
            while len(teams) <= row[0]:
                teams.append({})
            for i in range(1, len(row), 2):
                teams[row[0]][row[i]] = row[i + 1]
        if "save" in line:
            self.saves[number] = line["save"]
        self.state = Turn(number, units, teams, line)
        self.state.surveyed = dict(before.surveyed)
        for team, text in line.get("svy", []):
            self.state.surveyed[team] = self.state.surveyed.get(team, 0) | Sight.of_runs(text)
        self.state.before = before if kind != "load" else None
        if kind != "load" or not self.turns:
            self.turns.append(self.state)

    @staticmethod
    def apply(unit, row):
        values = dict(zip(row[1::2], row[2::2]))
        if "q" not in values and "b" in values and len(unit.get("q", [])) > 1:
            # the next one of the queue
            unit["q"] = unit["q"][1:]
        unit.update(values)
        return unit

    def name(self, unit_type):
        key = self.types[unit_type]
        return self.NAMES.get(key, key)

    def key(self, unit):
        return self.types[unit["t"]]

    def value(self, turn, team, key):
        return turn.teams[team].get(self.keys[key], 0) if team < len(turn.teams) else 0

    def topic(self, turn, team, topic, key):
        """"centers", "level" or "turns_left" of a research topic, 0 when the record does not know it"""
        if key not in self.topic_keys:
            return 0
        index = len(self.keys) + topic + self.header["topics"] * self.topic_keys.index(key)
        return turn.teams[team].get(index, 0) if team < len(turn.teams) else 0

    def of_team(self, turn, team):
        return {i: u for i, u in turn.units.items() if u.get("o", 0) == team and self.key(u) not in RUBBLE}

    def count(self, turn, team, keys):
        return sum(1 for u in turn.units.values() if u.get("o", 0) == team and self.key(u) in keys)

    def seen_cells(self, turn, team, in_turn=False):
        """the cells the team sees at the end of the turn, or all that it saw in the turn"""
        cells = self.sight.of_units(self.of_team(turn, team).values())
        if in_turn:
            cells |= Sight.of_runs(turn.passed.get(team, ""))
            if turn.before:
                cells |= self.sight.of_units(self.of_team(turn.before, team).values())
        return cells

    def ore_known(self, turn, team, kind):
        """the share of the deposits of the map that the team surveyed, by amount"""
        cells = turn.surveyed.get(team, 0)
        total = sum(self.ore[kind].values())
        return 100.0 * sum(n for cell, n in self.ore[kind].items() if cells >> cell & 1) / total if total else 0

    def out_of_ammo(self, turn, team):
        return sum(1 for u in self.of_team(turn, team).values() if self.key(u) in ARMY | TURRETS and not u.get("a", 0))

    def in_sight(self, turn, team):
        """the enemy units and buildings that the team sees at the end of the turn"""
        return {i: u for i, u in turn.units.items() if u.get("s", 0) & 1 << team and self.key(u) not in SMALL}

    def exposed(self, turn, team):
        """the units and buildings of the team that an enemy sees at the end of the turn"""
        return {i: u for i, u in self.of_team(turn, team).items() if u.get("s", 0) and self.key(u) not in SMALL}

    def team_name(self, team):
        info = self.info[team]
        if info["kind"] == "human":
            return "%s (you)" % TEAMS[team]
        strategy = info.get("strategy", 0)
        return "%s (%s)" % (TEAMS[team], STRATEGIES[strategy] if strategy < len(STRATEGIES) else strategy)

    def humans(self):
        return [t for t in self.teams if self.info[t]["kind"] == "human"]

    def at(self, number):
        """the state at the end of a turn, None when the team did not get there"""
        for turn in self.turns:
            if turn.number == number:
                return turn
        return None


def place(unit):
    return "%d,%d" % (unit.get("x", 0) + 1, unit.get("y", 0) + 1)


def job(unit):
    """what a unit builds, None for nothing"""
    return unit["b"] if unit.get("b", -1) >= 0 else None


def count_text(names):
    counter = collections.Counter(names)
    return ", ".join("%s%s" % ("%d x " % n if n > 1 else "", name) for name, n in counter.items())


class Habits:
    """how a team builds, over all turns of a record"""

    def __init__(self, record, team, last=None):
        self.jobs = {"buildings": collections.Counter(), "units": collections.Counter()}
        self.types = collections.Counter()
        self.first = {}
        self.builder_turns = collections.Counter()
        self.factory_turns = collections.Counter()
        self.job_loads = []
        self.built = collections.Counter()
        self.lost = collections.Counter()
        self.kills = 0
        self.damage = 0
        self.damage_taken = 0
        self.upgrades = collections.Counter()
        # hits of attackers that the team saw when they fired, and of others
        self.hits_seen = collections.Counter()
        # the turn it first saw something of an enemy, and all cells it ever saw
        self.first_contact = None
        self.explored = record.seen_cells(record.start, team) if record.has_vision else 0
        self.turns = 0
        full = collections.Counter()
        for turn in record.turns:
            for unit in record.of_team(turn, team).values():
                if record.key(unit) in BUILDERS:
                    full[record.key(unit)] = max(full[record.key(unit)], unit.get("l", 0))
        before = record.start
        for turn in record.turns[1:]:
            if last is not None and turn.number > last:
                break
            self.turns += 1
            old_units = record.of_team(before, team)
            for i, unit in record.of_team(turn, team).items():
                old = before.units.get(i)
                key = record.key(unit)
                if i not in old_units:
                    self.built[key] += 1
                    self.first.setdefault(key, turn.number)
                target = job(unit)
                if key in BUILDERS:
                    if target is not None:
                        state = "building"
                    elif unit.get("m", 0) & MODE_DISABLED:
                        state = "disabled"
                    elif unit["i"] >= 0:
                        state = "inside a building or transport"
                    elif old and (old.get("x"), old.get("y")) != (unit.get("x"), unit.get("y")):
                        state = "driving"
                    elif unit.get("l", 0) < full[key] / 4:
                        state = "waiting without material"
                    else:
                        state = "waiting with material"
                    self.builder_turns[state] += 1
                elif key in FACTORIES:
                    self.factory_turns["building" if target is not None else
                                       "off" if unit.get("m", 0) & 0x02 else "waiting"] += 1
                if target is not None and (old is None or job(old) != target or
                                           (key in BUILDERS and place(old) != place(unit))):
                    kind = "buildings" if key in BUILDERS else "units"
                    self.types[target] += 1
                    # one square of a road or connector is no choice of a speed
                    if record.types[target] not in SMALL:
                        self.jobs[kind][unit.get("r", 1)] += 1
                    if key in BUILDERS and old and job(old) is None and full[key]:
                        self.job_loads.append(100 * old.get("l", 0) / full[key])
            for hit in turn.hits:
                if hit[2] == team:
                    self.damage += hit[6]
                    self.kills += hit[7]
                if hit[5] == team:
                    self.damage_taken += hit[6]
                    if len(hit) > 8:
                        self.hits_seen[hit[8]] += hit[6]
                    if hit[7]:
                        self.lost[record.types[hit[4]]] += 1
            if record.has_vision:
                self.explored |= record.seen_cells(turn, team, True)
                if self.first_contact is None and (record.in_sight(turn, team) or
                                                   any(t == team for t, _ in turn.sightings)):
                    self.first_contact = turn.number
            for upgrade in turn.upgrades:
                if upgrade[0] == team:
                    self.upgrades[(upgrade[1], upgrade[2])] += 1
            before = turn

    @staticmethod
    def shares(counter):
        total = sum(counter.values())
        return {key: 100.0 * n / total for key, n in counter.items()} if total else {}


def events(record, team, all_moves=False):
    """(turn, text) of everything the team did"""
    before = record.start
    known = set(record.in_sight(before, team))
    for turn in record.turns[1:]:
        old_units = record.of_team(before, team)
        units = record.of_team(turn, team)
        started, finished, speeds, captured, small = [], [], [], [], []
        for i, unit in units.items():
            old = before.units.get(i)
            key = record.key(unit)
            if i not in old_units:
                if old is not None:
                    captured.append("%s at %s" % (record.name(unit["t"]), place(unit)))
                elif key in SMALL:
                    small.append(record.name(unit["t"]))
                else:
                    finished.append(record.name(unit["t"]) + ("" if key in ARMY else " at " + place(unit)))
            target = job(unit)
            if target is None:
                continue
            is_new = old is None or job(old) != target or (key in BUILDERS and place(old) != place(unit))
            if is_new and record.types[target] in SMALL:
                continue
            if is_new:
                text = "%s x%d" % (record.name(target), unit.get("r", 1))
                if unit.get("n"):
                    # the record counts turns at x1
                    text += " (%d turns)" % -(-unit["n"] // unit.get("r", 1))
                started.append("%s by %s %d at %s" % (text, record.name(unit["t"]), i, place(unit)))
            elif old.get("r", 1) != unit.get("r", 1):
                speeds.append("%s now x%d" % (record.name(target), unit.get("r", 1)))
        if started:
            yield turn.number, "starts   " + "; ".join(started)
        if speeds:
            yield turn.number, "speed    " + "; ".join(speeds)
        if finished:
            yield turn.number, "has      " + count_text(finished)
        if small:
            yield turn.number, "has      " + count_text(small)
        if captured:
            yield turn.number, "captures " + count_text(captured)
        paid = record.value(turn, team, "upgrades_paid") - record.value(before, team, "upgrades_paid")
        own = ["%s %s %d" % (record.name(u[1]), ATTRIBUTES[u[2]], u[3]) for u in turn.upgrades if u[0] == team]
        if own:
            yield turn.number, "upgrades %s%s" % ("; ".join(own), " for %d gold" % paid if paid > 0 else "")
        focus, levels = [], []
        for topic, name in enumerate(TOPICS):
            now, then = (record.topic(t, team, topic, "centers") for t in (turn, before))
            if now != then:
                focus.append("%s %d (was %d)" % (name, now, then))
            now, then = (record.topic(t, team, topic, "level") for t in (turn, before))
            if now != then:
                levels.append("%s %d" % (name, now))
        if focus:
            yield turn.number, "research centers: " + ", ".join(focus)
        if levels:
            yield turn.number, "research level reached: " + ", ".join(levels)
        killed = [record.name(h[4]) for h in turn.hits if h[2] == team and h[7]]
        lost = [record.name(h[4]) for h in turn.hits if h[5] == team and h[7]]
        if killed:
            yield turn.number, "destroys " + count_text(killed)
        if lost:
            yield turn.number, "loses    " + count_text(lost)
        sighted = collections.defaultdict(list)
        in_sight = record.in_sight(turn, team)
        for i in sorted(set(in_sight) | {i for t, i in turn.sightings if t == team}):
            # one that was built and lost in the same turn is not in the record
            unit = turn.units.get(i) or before.units.get(i)
            if unit and i not in known and record.key(unit) not in SMALL and unit.get("o", 0) != team:
                x, y = (unit.get("x", 0), unit.get("y", 0)) if i in in_sight else turn.sightings[(team, i)]
                sighted[unit.get("o", 0)].append("%s at %d,%d" % (record.name(unit["t"]), x + 1, y + 1))
            known.add(i)
        for enemy, names in sorted(sighted.items()):
            yield turn.number, "sights   %s: %s" % (record.team_name(enemy), count_text(names))
        if all_moves:
            moves = ["%s %d to %s" % (record.name(u["t"]), i, place(u)) for i, u in units.items()
                     if i in old_units and place(old_units[i]) != place(u)]
            if moves:
                yield turn.number, "moves    " + "; ".join(moves)
        before = turn


def describe(record):
    header = record.header
    rules = header["rules"]
    levels = ["poor", "medium", "rich"]
    text = lambda key: levels[rules[key]] if 0 <= rules[key] < 3 else rules[key]
    print("%s: map %s, %d x %d, game %s, AI version %d" % (os.path.basename(record.path), header["map"],
                                                          header["size"][0], header["size"][1], header["game"],
                                                          header["ai_version"]))
    print("start gold %d, raw %s, fuel %s, gold %s; turns %d to %d%s" % (
        rules["start_gold"], text("raw_resource"), text("fuel_resource"), text("gold_resource"),
        record.start.number + 1, record.turns[-1].number, "" if record.ended else " (the game goes on)"))
    if record.over:
        places = sorted((p, t) for t, p in enumerate(record.over["places"]) if p)
        print("the game was over: %s%s" % (
            ("you won; " if record.over["won"] else "you lost; ") if record.humans() else "",
            ", ".join("%d. %s" % (p, record.team_name(t)) for p, t in places)))
    for turn, last in record.attempts:
        print("loaded a save of turn %d after playing to turn %d; the turns given up are left out" % (turn, last))
    for first, last in record.missing:
        print("not recorded: turn %s; what happened then is shown in the next turn" % (
            first if first == last else "%d to %d" % (first, last)))


def print_habits(record, team, habits):
    print("\nHow %s builds" % record.team_name(team))
    for kind, counter in habits.jobs.items():
        shares = habits.shares(counter)
        if shares:
            print("  speed of %-10s %s (%d jobs)" % (kind, ", ".join("x%d %.0f%%" % (r, shares[r])
                                                                  for r in sorted(shares)), sum(counter.values())))
    for label, counter in (("builders", habits.builder_turns), ("factories", habits.factory_turns)):
        shares = habits.shares(counter)
        if shares:
            print("  %-19s %s" % (label, ", ".join("%s %.0f%%" % (k, v) for k, v in
                                                   sorted(shares.items(), key=lambda x: -x[1]))))
    if habits.job_loads:
        print("  load at the start of a job: %.0f%% of the largest seen" % (
            sum(habits.job_loads) / len(habits.job_loads)))
    if habits.upgrades:
        print("  upgrades paid: " + ", ".join("%s %s%s" % (record.name(t), ATTRIBUTES[a], " x%d" % n if n > 1 else "")
                                            for (t, a), n in habits.upgrades.most_common()))
    print("  destroyed %d, lost %d" % (habits.kills, sum(habits.lost.values())))
    if record.has_vision:
        last = record.turns[-1]
        print("  sees %.0f%% of the map at the end, saw %.0f%% of it at some time; first enemy seen: %s" % (
            record.sight.share(record.seen_cells(last, team)), record.sight.share(habits.explored),
            "turn %d" % habits.first_contact if habits.first_contact is not None else "none"))
        unseen = habits.shares(habits.hits_seen).get(0, 0)
        if habits.hits_seen:
            print("  hit points lost to attackers it did not see: %.0f%%" % unseen)


def show(args):
    record = Record(find_record(args.file))
    describe(record)
    if args.team is not None:
        teams = [args.team - 1]
        if teams[0] not in record.teams:
            sys.exit("the teams of the game are %s" % ", ".join(str(t + 1) for t in record.teams))
    else:
        teams = record.humans() or record.teams[:1]
    first, last = 0, 10 ** 9
    if args.turns:
        parts = args.turns.split("-")
        first, last = int(parts[0]), int(parts[-1])
    for team in teams:
        clan = record.info[team]["clan"]
        print("\n%s, clan %s" % (record.team_name(team), CLANS[clan] if clan < len(CLANS) else clan))
        units = record.of_team(record.start, team).values()
        print("  start: %s" % count_text(sorted(
            record.name(u["t"]) + (" with %d" % u["l"] if u.get("l") else "") for u in units
            if record.key(u) not in SMALL)))
        bought = ["%s %s %d" % (record.name(u[1]), ATTRIBUTES[u[2]], u[3]) for u in record.start.upgrades
                  if u[0] == team]
        if bought:
            print("  upgrades before the start: " + "; ".join(bought))
        previous = None
        for number, text in events(record, team, args.all_moves):
            if first <= number <= last:
                print("%5s  %s" % (number if number != previous else "", text))
                previous = number
        print_habits(record, team, Habits(record, team))


def compare(args):
    records = [Record(find_record(f)) for f in args.files or [None]]
    columns = [(r, team) for r in records for team in sorted(r.teams, key=lambda t: r.info[t]["kind"] != "human")]
    for record in records:
        describe(record)
        print()
    names = [r.team_name(t) + (" %d" % (records.index(r) + 1) if len(records) > 1 else "") for r, t in columns]
    width = max(12, max(len(name) for name in names) + 2)

    def row(label, values):
        print("  %-34s%s" % (label, "".join(str(v).rjust(width) for v in values)))

    end = max(r.turns[-1].number for r in records)
    at = [int(n) for n in args.at.split(",")] if args.at else [n for n in (10, 20, 30, 50, 75, 100, 150, 200, 300, 400)
                                                              if n <= end]
    row("", names)
    habits = [Habits(r, t) for r, t in columns]

    print("Start")
    for label, keys in GROUPS:
        values = [r.count(r.start, t, keys) for r, t in columns]
        if any(values):
            row(label, values)
    loads = [[u.get("l", 0) for u in r.of_team(r.start, t).values() if r.key(u) in BUILDERS] for r, t in columns]
    row("material per builder", ["%.0f" % (sum(v) / len(v)) if v else "-" for v in loads])

    print("Turn of the first (after the start)")
    keys = [k for k in records[0].types if k not in SMALL and any(k in h.first for h in habits)]
    order = {k: min(h.first.get(k, 10 ** 6) for h in habits) for k in keys}
    for key in sorted(keys, key=lambda k: order[k]):
        row(Record.NAMES.get(key, key), [h.first.get(key, "-") for h in habits])

    for number in at:
        turns = [r.at(number) for r, _ in columns]
        if not any(turns):
            continue
        print("End of turn %d" % number)
        for label, keys in GROUPS:
            values = [r.count(s, t, keys) if s else "-" for (r, t), s in zip(columns, turns)]
            if any(v not in (0, "-") for v in values):
                row(label, values)
        for label, key in (("raw mined per turn", "raw_mined"), ("fuel mined per turn", "fuel_mined"),
                           ("gold mined per turn", "gold_mined"), ("raw in stores", "raw"),
                           ("credits", "credits"), ("gold paid for upgrades", "upgrades_paid"), ("points", "points")):
            row(label, [r.value(s, t, key) if s else "-" for (r, t), s in zip(columns, turns)])
        row("research levels, all topics", [sum(r.topic(s, t, i, "level") for i in range(len(TOPICS))) if s else "-"
                                            for (r, t), s in zip(columns, turns)])

        if all(r.has_vision for r, _ in columns):
            row("map in sight", ["%.0f%%" % r.sight.share(r.seen_cells(s, t)) if s else "-"
                                 for (r, t), s in zip(columns, turns)])
            row("map seen during the turn", ["%.0f%%" % r.sight.share(r.seen_cells(s, t, True)) if s else "-"
                                             for (r, t), s in zip(columns, turns)])
            row("enemy units and buildings in sight", [len(r.in_sight(s, t)) if s else "-"
                                                       for (r, t), s in zip(columns, turns)])
            row("own ones an enemy sees", [len(r.exposed(s, t)) if s else "-"
                                           for (r, t), s in zip(columns, turns)])

        if all(r.ore for r, _ in columns):
            row("map surveyed", ["%.0f%%" % r.sight.share(s.surveyed.get(t, 0)) if s else "-"
                                 for (r, t), s in zip(columns, turns)])
            for kind in ("raw", "fuel", "gold"):
                row("%s deposits surveyed" % kind, ["%.0f%%" % r.ore_known(s, t, kind) if s else "-"
                                                    for (r, t), s in zip(columns, turns)])

        if all(r.has_acts for r, _ in columns):
            row("fighting units out of ammo", [r.out_of_ammo(s, t) if s else "-"
                                               for (r, t), s in zip(columns, turns)])

    print("How they build, whole game")
    for kind in ("buildings", "units"):
        shares = [h.shares(h.jobs[kind]) for h in habits]
        for rate in (1, 2, 4):
            row("%s at x%d" % (kind, rate), ["%.0f%%" % s.get(rate, 0) if s else "-" for s in shares])
    for label, name in (("builders", "builder_turns"), ("factories", "factory_turns")):
        shares = [h.shares(getattr(h, name)) for h in habits]
        for state in sorted({k for s in shares for k in s}, key=lambda k: -max(s.get(k, 0) for s in shares)):
            row("%s %s" % (label, state), ["%.0f%%" % s.get(state, 0) if s else "-" for s in shares])
    row("load at the start of a job", ["%.0f%%" % (sum(h.job_loads) / len(h.job_loads)) if h.job_loads else "-"
                                       for h in habits])
    print("Fights, whole game")
    row("units and buildings destroyed", [h.kills for h in habits])
    row("units and buildings lost", [sum(h.lost.values()) for h in habits])
    row("hit points taken from enemies", [h.damage for h in habits])
    row("hit points lost", [h.damage_taken for h in habits])
    if all(r.has_vision for r, _ in columns):
        row("lost to attackers it did not see", ["%.0f%%" % h.shares(h.hits_seen).get(0, 0) if h.hits_seen else "-"
                                                 for h in habits])
        print("Vision, whole game")
        row("turn of the first enemy seen", [h.first_contact if h.first_contact is not None else "-" for h in habits])
        row("map seen at some time", ["%.0f%%" % r.sight.share(h.explored) for (r, _), h in zip(columns, habits)])
    print("Built, whole game")
    keys = [k for k in records[0].types if any(h.built[k] for h in habits)]
    for key in sorted(keys, key=lambda k: -max(h.built[k] for h in habits)):
        row(Record.NAMES.get(key, key), [h.built[key] or "-" for h in habits])
    print("Upgrades paid (times)")
    paid = collections.Counter()
    for (record, _), habit in zip(columns, habits):
        for (unit_type, attribute), n in habit.upgrades.items():
            paid[(record.types[unit_type], attribute)] += n
    for (key, attribute), _ in paid.most_common():
        row("%s %s" % (Record.NAMES.get(key, key), ATTRIBUTES[attribute]),
            [h.upgrades[(r.types.index(key), attribute)] or "-" for (r, _), h in zip(columns, habits)])


def unit(args):
    record = Record(find_record(args.file))
    describe(record)
    last = None
    for turn in record.turns:
        now = turn.units.get(args.id)
        text = None
        if now != last:
            if now is None:
                print("%5d  gone" % turn.number)
            else:
                text = "%s at %s, %d hits" % (record.name(now["t"]), place(now), now.get("h", 0))
                if record.has_acts:
                    text += ", faces %s" % DIRECTIONS[now.get("d", 0) % 8]
                    if record.key(now) in ARMY | TURRETS:
                        text += ", %d shots of ammo" % now.get("a", 0)
                if now.get("l"):
                    text += ", load %d" % now["l"]
                if job(now) is not None:
                    text += ", builds %s x%d" % (record.name(now["b"]), now.get("r", 1))
                if now.get("m", 0) & MODE_AUTO:
                    text += ", on auto"
                if now["i"] >= 0:
                    text += ", inside unit %d" % now["i"]
                if now.get("s", 0):
                    text += ", seen by " + " and ".join(TEAMS[t] for t in record.teams if now["s"] & 1 << t)
                print("%5d  %s" % (turn.number, text))
        last = now
        for hit in turn.hits:
            if args.id in (hit[0], hit[3]):
                print("%5d  %s hits %s for %d%s" % (turn.number, record.name(hit[1]), record.name(hit[4]), hit[6],
                                                    ", destroyed" if hit[7] else ""))


def way_end(x, y, way):
    for letter in way:
        x, y = x + STEPS[letter][0], y + STEPS[letter][1]
    return x, y


def turn(args):
    record = Record(find_record(args.file))
    describe(record)
    if not record.has_acts:
        sys.exit("the record is of a version that did not keep the order of things")
    now = record.at(args.number)
    if now is None:
        sys.exit("turn %d is not in the record" % args.number)
    before = now.before.units if now.before else {}
    # units that were built and lost within the turn are in none of the two states, but the turn tells their type
    known = {a[2]: {"t": a[3], "o": a[4]} for a in now.acts if a[0] == "n"}
    known.update(before)
    known.update(now.units)
    for hit in now.hits:
        known.setdefault(hit[0], {"t": hit[1], "o": hit[2]})
        known.setdefault(hit[3], {"t": hit[4], "o": hit[5]})

    def label(i):
        u = known.get(i)
        return "%s %s %d" % (TEAMS[u.get("o", 0)], record.name(u["t"]), i) if u else "unit %d" % i

    print("\nTurn %d" % args.number)
    for act in now.acts:
        kind, tick, values = act[0], act[1], act[2:]
        team = known.get(values[0], {}).get("o", 0) if kind in "mfj" else values[2] if kind == "n" else values[0]
        if args.team is not None and team != args.team - 1 and not (
                kind == "f" and known.get(values[1], {}).get("o", 0) == args.team - 1):
            continue
        if kind == "m":
            i, ticks, x, y, way = values
            end = way_end(x, y, way)
            text = "%s appears at %d,%d" % (label(i), x + 1, y + 1) if not way else "%s goes from %d,%d to %d,%d" % (
                label(i), x + 1, y + 1, end[0] + 1, end[1] + 1)
            if args.ways and way:
                text += " by " + way
        elif kind == "f":
            text = "%s hits %s for %d, %s" % (label(values[0]), label(values[1]), values[2],
                                             "%d hits left" % values[3] if values[3] else "destroyed")
        elif kind == "j":
            text = "%s builds %s x%d" % (label(values[0]), record.name(values[1]), values[2])
        elif kind == "n":
            text = "%s is ready at %d,%d" % (label(values[0]), values[3] + 1, values[4] + 1)
        elif kind == "u":
            text = "%s pays for an upgrade of %s" % (TEAMS[values[0]], record.name(values[1]))
        else:
            continue
        print("%8.1f s  %s" % (tick / TICKS_PER_SECOND, text))
    for team in record.teams if args.team is None else [args.team - 1]:
        topics = ["%s level %d, %d centers, %d turns left" % (name, record.topic(now, team, i, "level"),
                                                             record.topic(now, team, i, "centers"),
                                                             record.topic(now, team, i, "turns_left"))
                  for i, name in enumerate(TOPICS) if record.topic(now, team, i, "centers")]
        if topics:
            print("  %s research: %s" % (TEAMS[team], "; ".join(topics)))


def saves(args):
    path = find_record(args.file)
    record = Record(path)
    source = os.path.splitext(path)[0] + ".maxsaves"
    if not record.saves:
        sys.exit("the record has no saves")
    try:
        with open(source, "rb") as f:
            data = f.read()
    except OSError as error:
        sys.exit("the saves cannot be read: %s" % error)
    if args.turn is None:
        print("%s: saves of the start of turn %s" % (source, ", ".join(str(t) for t in sorted(record.saves))))
        return
    if args.turn not in record.saves:
        sys.exit("there is no save of turn %d, only of %s" % (args.turn, ", ".join(map(str, sorted(record.saves)))))
    unpacker = zlib.decompressobj(31)
    save = unpacker.decompress(data[record.saves[args.turn]:])
    if not unpacker.eof:
        sys.exit("the save is damaged")
    out = args.out or "%s_turn%d.dta" % (os.path.splitext(os.path.basename(path))[0], args.turn)
    if os.path.exists(out):
        sys.exit("%s exists already" % out)
    with open(out, "wb") as f:
        f.write(save)
    print("the start of turn %d is in %s" % (args.turn, out))


def list_records(args):
    files = find_records(args.folder)
    if not files:
        sys.exit("no records in %s" % (args.folder or " or ".join(default_folders())))
    for path in files:
        record = Record(path)
        print("%s  %4d turns  %5d KB  %-14s %s" % (path, record.turns[-1].number, os.path.getsize(path) // 1024 + 1,
                                                  record.header["map"],
                                                  ", ".join(record.team_name(t) for t in record.teams)))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    p = commands.add_parser("list")
    p.add_argument("folder", nargs="?")
    p.set_defaults(run=list_records)
    p = commands.add_parser("show")
    p.add_argument("file", nargs="?")
    p.add_argument("--team", type=int, help="1 = Red, 2 = Green, 3 = Blue, 4 = Gray")
    p.add_argument("--turns", help="only these turns, for example 1-40")
    p.add_argument("--all-moves", action="store_true", help="where every unit went, too")
    p.set_defaults(run=show)
    p = commands.add_parser("compare")
    p.add_argument("files", nargs="*")
    p.add_argument("--at", help="the turns to compare the teams at, for example 10,20,40")
    p.set_defaults(run=compare)
    p = commands.add_parser("unit")
    p.add_argument("file", nargs="?")
    p.add_argument("id", type=int)
    p.set_defaults(run=unit)
    p = commands.add_parser("turn")
    p.add_argument("file", nargs="?")
    p.add_argument("number", type=int)
    p.add_argument("--team", type=int, help="1 = Red, 2 = Green, 3 = Blue, 4 = Gray")
    p.add_argument("--ways", action="store_true", help="every step of the ways, a = north, b = northeast and so on")
    p.set_defaults(run=turn)
    p = commands.add_parser("saves")
    p.add_argument("file", nargs="?")
    p.add_argument("--turn", type=int, help="the save to unpack")
    p.add_argument("--out", help="the file to write, default RECORD_turnN.dta in this folder")
    p.set_defaults(run=saves)
    args = parser.parse_args()
    try:
        args.run(args)
    except BrokenPipeError:
        sys.stderr.close()


if __name__ == "__main__":
    main()
