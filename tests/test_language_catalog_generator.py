#!/usr/bin/env python3
"""Check errors in contributor-supplied catalogs without game data."""

import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import gen_language_catalog as generator


class CatalogTests(unittest.TestCase):
    def test_bad_catalogs(self):
        english = ROOT / "locales/en.json"
        russian = ROOT / "locales/ru.json"
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / russian.name
            doc = json.loads(russian.read_text(encoding="utf-8"))
            doc["messages"]["resource.missing"] = "{wrong}"
            path.write_text(json.dumps(doc), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "different parameters"):
                generator.generate([english, path])
            del doc["messages"]["resource.missing"]
            path.write_text(json.dumps(doc), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "missing"):
                generator.generate([english, path])
            path.write_bytes(b"\xff")
            with self.assertRaisesRegex(ValueError, "decode"):
                generator.generate([english, path])
            path.write_text('{"language": {}, "language": {}}', encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "duplicate JSON member"):
                generator.generate([english, path])


if __name__ == "__main__":
    unittest.main()
