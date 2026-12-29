#!/usr/bin/env python3
"""Check who a quest is said to be given by, with made-up actors (no game data)."""

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from gen_quests import giver_name

NAMES = {"Singer_001_Name": "Singer", "Baker_Name": " The\tBaker ", "Blank_Name": " "}
GROUPS = {"Singer_007": "Singer_001", "Singer_008": "Singer_007", "Baker": "Singer_001", "Blank": "Baker",
          "Loop_A": "Loop_B", "Loop_B": "Loop_A", "Sign": ""}


class GiverTests(unittest.TestCase):
    def test_names(self):
        for actor, name in (("Singer_001", "Singer"), ("Singer_007", "Singer"), ("Singer_008", "Singer"),
                            ("Baker", "The Baker"), ("Blank", "The Baker"), ("Loop_A", ""), ("Sign", ""),
                            ("Unknown", ""), ("", "")):
            with self.subTest(actor=actor):
                self.assertEqual(giver_name(actor, NAMES, GROUPS), name)


if __name__ == "__main__":
    unittest.main()
