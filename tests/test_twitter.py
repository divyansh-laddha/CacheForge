"""Test conversion and the published reports without fetching external data."""
import csv
import json
import tempfile
import unittest
from pathlib import Path

from scripts.twitter import CAPACITIES, ROOT, SAMPLES, convert


class TwitterTests(unittest.TestCase):
    def test_stable_time_order_and_read_filter(self):
        lines = [
            b"2,a,1,0,1,get,0\n",
            b"1,b,1,4,1,set,4\n",
            b"1,b,1,4,1,gets,0\n",
            b"1,c,1,4,1,get,0\n",
            b"2,b,1,0,1,delete,0\n",
            b"3,a,1,4,2,get,0\n",
        ]
        with tempfile.TemporaryDirectory() as tmp:
            trace = Path(tmp) / "keys"
            stats = convert(lines, trace)
            self.assertEqual(trace.read_bytes(), b"1\n2\n0\n0\n")
            self.assertEqual(stats["reads"], 4)
            self.assertEqual(stats["distinct_keys"], 3)
            self.assertEqual(stats["records"], 6)
            self.assertEqual(stats["first_read_second"], 1)
            self.assertEqual(stats["last_read_second"], 3)

    def test_reject_invalid_input(self):
        for data in ([], [b"bad row"], [b"1,a,1,0,1,delete,0"]):
            with self.assertRaises(ValueError):
                convert(data, None)

    def test_published_report(self):
        folder = ROOT / "results"
        metadata = json.loads((folder / "twitter.json").read_text())["clusters"]
        csv_text = (folder / "twitter.csv").read_text()
        script = (ROOT / "dashboard/twitter.js").read_text().strip()
        self.assertEqual(json.loads(script.split(" = ", 1)[1][:-1]), csv_text)
        rows = list(csv.DictReader(csv_text.splitlines()))
        expected = {(f"twitter{c}", k, p) for c in SAMPLES for k in CAPACITIES
                    for p in ("FIFO", "LRU", "LFU", "Aged LFU")}
        for row in rows:
            expected.remove((row["workload"], int(row["capacity"]), row["policy"]))
            stats = metadata[row["workload"][-3:]]
            reads = stats["operations"]["get"] + stats["operations"]["gets"]
            self.assertEqual(int(row["requests"]), reads)
            self.assertEqual(int(row["hits"]) + int(row["misses"]), reads)
            self.assertLessEqual(int(row["hits"]), int(row["optimal_hits"]))
            self.assertLessEqual(int(row["optimal_hits"]), reads - stats["distinct_keys"])
            self.assertAlmostEqual(float(row["hit_pct"]), 100 * int(row["hits"]) / reads, places=4)
        self.assertFalse(expected)


if __name__ == "__main__":
    unittest.main()
