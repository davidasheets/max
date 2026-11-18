"""AI version of result files (the ai_version of their records, see src/ai_version.hpp), shared by the analysis scripts:
games of an older AI version are left out, so that an experiment that was only partly played again never mixes
versions."""
import json
import sys


def file_version(path):
    """ai_version of the records of a metrics file; -1 when they have none (a result of before the AI version)"""
    try:
        with open(path) as f:
            for line in f:
                if '"ai_version"' not in line:
                    continue
                try:
                    return int(json.loads(line).get("ai_version", -1))
                except (ValueError, TypeError, AttributeError):
                    return -1
    except OSError:
        pass
    return -1


def keep_newest(paths):
    """(paths of the games with the newest AI version found, newest version, number of games left out)"""
    versions = {path: file_version(path) for path in paths}
    if not versions:
        return [], -1, 0
    newest = max(versions.values())
    kept = [path for path in paths if versions[path] == newest]
    return kept, newest, len(paths) - len(kept)


def note(newest, left_out):
    """one line for the report; empty when nothing was left out"""
    if not left_out:
        return ""
    return "%d games left out because their AI version is older than %d (the newest found)." % (left_out, newest)


def report_left_out(newest, left_out):
    if left_out:
        print(note(newest, left_out), file=sys.stderr)
