"""Verify, convert and replay the two public Twitter March 2020 cache samples."""
import argparse
import csv
import hashlib
import io
import json
from collections import Counter, defaultdict
from pathlib import Path
import subprocess
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
CACHE = ROOT / "build" / "twitter"
REVISION = "1c503676d6972d4394a360e09162149a6c00f516"
BASE = f"https://raw.githubusercontent.com/twitter/cache-trace/{REVISION}/samples/2020Mar"
SAMPLES = {
    "017": (37468997, "a7f0377b9e35af8ed72fb74df79408cae85700138e289f277d63e9bacc771ae1"),
    "052": (44110178, "f3f47903f0aad7a83260f5df63910c694da94ec7eee91bbde98cc34d46dabfe6"),
}
CAPACITIES = (256, 1024, 4096, 16384, 65536)


def fetch(cluster):
    """Use a local copy when available. Only accept the pinned bytes."""
    size, digest = SAMPLES[cluster]
    path = CACHE / f"cluster{cluster}"
    if not path.exists():
        print(f"Downloading {path.name}", flush=True)
        with urllib.request.urlopen(f"{BASE}/{path.name}", timeout=120) as response:
            content = response.read(size + 1)
    else:
        content = path.read_bytes()
    if len(content) != size or hashlib.sha256(content).hexdigest() != digest:
        raise ValueError(f"Source verification failed for {path}")
    if not path.exists():
        path.write_bytes(content)
    return path


def convert(lines, target):
    # The official samples use integer seconds, with a few timestamp inversions.
    # Bucketing preserves input order among reads within the same second.
    by_second = defaultdict(list)
    operations = Counter()
    ids = {}
    for number, line in enumerate(lines, start=1):
        fields = line.rstrip(b"\r\n").split(b",")
        if len(fields) != 7 or not fields[0].isdigit() or not fields[1]:
            raise ValueError(f"Malformed source record {number}")
        timestamp, key, _, _, _, op, _ = fields
        operations[op.decode("ascii")] += 1
        if op in (b"get", b"gets"):
            by_second[int(timestamp)].append(ids.setdefault(key, len(ids)))
    if not ids:
        raise ValueError("Source has no reads")
    with target.open("w", encoding="ascii", newline="\n") as out:
        for second in sorted(by_second):
            out.writelines(f"{key}\n" for key in by_second[second])
    return dict(operations=dict(operations), records=sum(operations.values()),
                reads=operations["get"] + operations["gets"], distinct_keys=len(ids),
                first_read_second=min(by_second), last_read_second=max(by_second),
                trace_sha256=hashlib.sha256(target.read_bytes()).hexdigest())


def replay(binary, trace, cluster, stats):
    result = subprocess.run([str(binary), "bench", "--trace", str(trace), "--capacities",
                             ",".join(map(str, CAPACITIES)), "--seed", "0", "--repeats", "3"],
                            capture_output=True, text=True, check=True)
    rows = list(csv.DictReader(io.StringIO(result.stdout)))
    expected = {(cap, policy) for cap in CAPACITIES for policy in ("FIFO","LRU","LFU","Aged LFU")}
    for row in rows:
        cap = int(row["capacity"])
        expected.remove((cap, row["policy"]))
        hits, misses = int(row["hits"]), int(row["misses"])
        if (int(row["requests"]) != stats["reads"] or hits + misses != stats["reads"]
                or not 0 <= hits <= int(row["optimal_hits"]) <= stats["reads"] - stats["distinct_keys"]
                or int(row["evictions"]) != max(0, misses - cap)):
            raise ValueError(f"Inconsistent result for {cluster}")
        row["workload"] = f"twitter{cluster}"
    if expected:
        raise ValueError("Incomplete report")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, help="Path to the compiled CacheForge executable")
    parser.add_argument("--prepare-only", action="store_true", help="Only generate local integer traces")
    args = parser.parse_args()
    if not args.prepare_only and not (args.binary and args.binary.is_file()):
        parser.error("Supply --binary with a compiled CacheForge executable")
    CACHE.mkdir(parents=True, exist_ok=True)
    metadata, results = {}, []
    for cluster in SAMPLES:
        trace = CACHE / f"{cluster}.txt"
        with fetch(cluster).open("rb") as source:
            stats = convert(source, trace)
        metadata[cluster] = stats
        print(cluster, stats, flush=True)
        if not args.prepare_only:
            results.extend(replay(args.binary.resolve(), trace, cluster, stats))
    if args.prepare_only:
        return

    report = io.StringIO()
    writer = csv.DictWriter(report, fieldnames=list(results[0]), lineterminator="\n")
    writer.writeheader()
    writer.writerows(results)
    target = ROOT / "results"
    target.mkdir(exist_ok=True)
    (target / "twitter.csv").write_bytes(report.getvalue().encode("ascii"))
    (target / "twitter.json").write_text(json.dumps({"revision": REVISION, "clusters": metadata},
                                                    indent=2) + "\n", encoding="ascii")
    # An embedded copy allows the dashboard to open directly from disk.
    (ROOT / "dashboard/twitter.js").write_text("window.twitterReport = " +
        json.dumps(report.getvalue()) + ";\n", encoding="ascii")
    print("Saved results/twitter.csv, results/twitter.json and dashboard/twitter.js")


if __name__ == "__main__":
    main()
