import gzip
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "scripts/convert_banks.py"
POOLS = {"technician": (409, 35), "general": (423, 35), "extra": (599, 50)}


class ConverterTest(unittest.TestCase):
    def convert(self, source, output):
        return subprocess.run(
            [sys.executable, SCRIPT, "--source", source, "--output", output],
            capture_output=True, text=True,
        )

    def test_complete_payload(self):
        with tempfile.TemporaryDirectory() as temp:
            output = Path(temp)
            result = self.convert(ROOT / "data", output)
            self.assertEqual(result.returncode, 0, result.stderr)
            for exam, (count, sections) in POOLS.items():
                bank = output / f"{exam}.json.gz"
                with gzip.open(bank, "rt", encoding="utf-8") as stream:
                    rows = json.load(stream)
                self.assertEqual(len(rows), count)
                self.assertEqual(len({row["s"] for row in rows}), sections)
                self.assertTrue(all(set(row) == {"id", "s", "q", "o", "a"} for row in rows))

            figures = list((output / "figures").glob("*.png"))
            self.assertEqual(len(figures), 14)
            self.assertLessEqual(sum(figure.stat().st_size for figure in figures), 200_000)
            for figure in figures:
                png = figure.read_bytes()
                self.assertLessEqual(len(png), 15_000)
                width, height = struct.unpack_from(">II", png, 16)
                self.assertLessEqual(max(width, height), 300)
                self.assertEqual(png[25], 3, "figure must use a PNG palette")

    def test_invalid_sources_fail(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / "data"
            output = Path(temp) / "out"
            shutil.copytree(ROOT / "data", source)
            tech = source / "technician-2026-2030.json"
            rows = json.loads(tech.read_text(encoding="utf-8"))
            for field, invalid in [
                ("id", ""), ("question", " "), ("answers", ["A", "B", "", "D"]),
                ("correct", True), ("correct", 4), ("correct_letter", "?"),
                ("figure", "missing.png"),
            ]:
                with self.subTest(field=field, invalid=invalid):
                    original = rows[0][field]
                    rows[0][field] = invalid
                    tech.write_text(json.dumps(rows), encoding="utf-8")
                    result = self.convert(source, output)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(field, result.stderr)
                    rows[0][field] = original
            tech.write_text(json.dumps(rows), encoding="utf-8")
            shutil.copyfile(source / "figures/t-1.png", source / "figures/unreferenced.png")
            result = self.convert(source, output)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("unreferenced.png", result.stderr)
            self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main()
