"""Integration tests for direct-mode roster selection. Pass check_core.py's common paths."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
SERVER = HERE.parents[1]


def roster(seed, slots=(), minors=12):
    spec = {
        "map": {"script": "Assets/Maps/Pangaea.lua", "size": "WORLDSIZE_SMALL"},
        "difficulty": "HANDICAP_DEITY", "majors": 6, "cityStates": minors,
        "seeds": {"map": seed, "sync": 796338}, "slots": slots,
    }
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "roster.json"
        path.write_text(json.dumps(spec), encoding="utf-8")
        proc = subprocess.run([sys.executable, "-B", SERVER / "check_core.py", *sys.argv[1:],
                               "--spec", path, "--steps", "1", "--check", HERE / "roster.lua"],
                              capture_output=True, text=True)
    if proc.returncode:
        raise AssertionError(proc.stdout + proc.stderr)
    result = json.loads(proc.stdout)
    fields = dict(line.split("=", 1) for line in result["checks"] if "=" in line)
    return {name: fields[name].split(",") if fields[name] else [] for name in ("majors", "leaders", "teams", "minors")}


class Roster(unittest.TestCase):
    def test_random(self):
        first = roster(618261)
        self.assertEqual(len(first["majors"]), 6)
        self.assertEqual(len(first["minors"]), 12)
        self.assertEqual(first, roster(618261))
        self.assertEqual(first, roster(618261, minors=-1))
        other = roster(726123)
        self.assertNotEqual(first["majors"], other["majors"])
        self.assertNotEqual(set(first["minors"]), set(other["minors"]))

    def test_explicit_and_no_minors(self):
        players = [{"slot": 0, "civ": "CIVILIZATION_EGYPT"},
                   {"slot": 1, "civ": "random"},
                   {"slot": 5, "civ": "CIVILIZATION_CHINA", "team": 1}]
        result = roster(618261, players, minors=0)
        self.assertEqual(result["majors"][0], "CIVILIZATION_EGYPT")
        self.assertEqual(result["majors"][5], "CIVILIZATION_CHINA")
        self.assertEqual(result["teams"][5], "1")
        self.assertEqual(result["minors"], [])


if __name__ == "__main__":
    unittest.main(argv=sys.argv[:1], verbosity=2)
