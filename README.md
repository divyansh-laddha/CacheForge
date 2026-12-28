# CacheForge

CacheForge is a C++17 cache simulator and benchmark dashboard. Replay the same request stream through four eviction policies, vary capacity and compare the results with Belady’s offline optimum.

![CacheForge comparing four policies on Twitter cluster 17](dashboard/preview.png)

## Quick start

Open [dashboard/index.html](dashboard/index.html) in a browser for a recorded local run. Select a workload, click a capacity on the curve, or switch metrics. The dashboard can also import CSV results from the executable.

In VS Code on Windows, open the repository folder, choose **Terminal → Run Task**, then **CacheForge: Demo** or **CacheForge: Dashboard**. Both tasks build the executable first. The tasks use GCC on PATH. The live dashboard also requires Node.js 18 or later.

From PowerShell, run the following commands in the project root.

```powershell
g++ -std=c++17 -pthread -O2 -Wall -Wextra -pedantic -Iinclude src/main.cpp -o cacheforge.exe
.\cacheforge.exe demo
node dashboard/server.mjs
```

Visit [127.0.0.1:4173](http://127.0.0.1:4173/) and select **Run benchmark** to generate a new synthetic run. The local server runs the C++ executable for all four synthetic workloads at seven capacities. Stop it with Ctrl+C. No package installation is required for the server.

## Twitter production trace replay

The dashboard opens on a recorded replay of two March 2020 samples. Switch between **Cluster 17** and **Cluster 52** in the workload menu. The complete [40 benchmark rows](results/twitter.csv) and [trace metadata](results/twitter.json) are available offline.

| Sample | Source records | GET and GETS requests | Unique read keys | Read time range |
| --- | ---: | ---: | ---: | ---: |
| Cluster 17 | 1,000,000 | 996,770 | 99,997 | 0–1,384 s |
| Cluster 52 | 1,000,000 | 921,543 | 246,291 | 0–58 s |

### Results at 4,096 entries

| Policy | Cluster 17 hit rate | Cluster 17 ns/req | Cluster 52 hit rate | Cluster 52 ns/req |
| --- | ---: | ---: | ---: | ---: |
| FIFO | 55.19% | 118.5 | 46.16% | 110.5 |
| LRU | 60.73% | 125.5 | 48.97% | 141.5 |
| LFU | **63.67%** | 216.2 | 35.76% | 218.9 |
| Aged LFU | 63.40% | 248.6 | **50.67%** | 257.1 |
| Belady offline bound | 76.73% | — | 62.93% | — |

LFU led on cluster 17 at every tested capacity, while aged LFU led on cluster 52. At 4,096 slots, aging produced 137,413 additional hits on cluster 52 and 2,666 fewer on cluster 17. On cluster 52 it also took 38.2 ns more per request than standard LFU in this run. The timings measure the cache loop alone and exclude any cost of fetching missed objects.

### Reproduce the Twitter run

Build the executable first. With Python 3.9+ and its standard library, run the following commands from the repository root, or choose **CacheForge: Twitter benchmark** in VS Code on Windows.

```powershell
python scripts/twitter.py --binary ./cacheforge.exe
python -m unittest discover -s tests -p "test_twitter.py"
```

The [importer](scripts/twitter.py) downloads about 82 MB once, verifies both SHA-256 digests, and keeps the raw and converted files under the ignored `build/twitter/` directory. Use `--prepare-only` to stop after conversion. A full run replaces the CSV, JSON and dashboard report. Refresh the dashboard to see the results. The seed field is a placeholder of zero for recorded traces.

The importer keeps all GET and GETS requests, including reads with zero value size. It orders requests by timestamp in seconds, preserves file order within each second, and assigns a distinct integer to each anonymized key within its cluster. Each cluster starts cold and runs separately at 256, 1,024, 4,096, 16,384 and 65,536 entries. Each result uses three repetitions on Windows with GCC 14.2 and `-O2`. Counts are per replay. Timing is the median of the three mean times.

These are simulated hit rates on two real request streams. The replay omits writes, invalidations, object sizes, TTLs, client identity and elapsed time between requests. Every miss inserts one equal-sized entry. The results describe these samples only and do not estimate Twitter's live cache performance.

**Attribution** — Twitter, [Anonymized Cache Request Traces from Twitter Production](https://github.com/twitter/cache-trace/tree/1c503676d6972d4394a360e09162149a6c00f516/samples/2020Mar), samples `cluster017` and `cluster052`, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Filtering, key remapping, ordering and aggregation are described above. See also [Yang, Yue and Vinayak, OSDI 2020](https://www.usenix.org/conference/osdi20/presentation/yang).

## Reproduce an experiment

```powershell
.\cacheforge.exe bench --workload shifting --requests 100000 --seed 42 --capacities 128,256,512 --repeats 3 --out results.csv
.\cacheforge.exe bench --trace examples/anomaly.txt --capacities 3,4
.\cacheforge.exe concurrent --policy lru --threads 4 --requests 100000 --capacity 256
.\cacheforge.exe memory --policy lfu --capacity 100000
.\cacheforge.exe --help
```

The [example trace](examples/anomaly.txt) demonstrates Belady’s anomaly. FIFO incurs nine misses with three slots and ten with four. Custom traces contain whitespace-separated integer keys. A trace file takes precedence over generated requests. Use a separate output path. Each export replaces its destination.

| Workload | Request distribution |
| --- | --- |
| `uniform` | Uniform draws over 4,096 keys |
| `hotspot` | 90% of draws target a fixed set of 128 keys, with the remainder distributed across all 4,096 |
| `shifting` | The hotspot moves to a new group of 128 keys in each of eight phases |
| `scan` | Each block of 1,024 requests mixes 768 draws from 128 keys with 256 new scan keys |

### Recorded results

The included [report](dashboard/sample.js) was produced on Windows with GCC 14.2, C++17 and `-O2`. It covers four workloads, seven capacities from 32 to 2,048 entries and four online policies. The following rows use the shifting workload at capacity 256 with 100,000 requests, seed 42 and three repetitions.

| Policy | Hits | Misses | Hit rate | Mean time per request |
| --- | ---: | ---: | ---: | ---: |
| LRU | 89,761 | 10,239 | 89.761% | 36.3 ns |
| Aged LFU | 89,150 | 10,850 | 89.150% | 84.0 ns |
| FIFO | 82,765 | 17,235 | 82.765% | 58.3 ns |
| LFU | 21,935 | 78,065 | 21.935% | 176.4 ns |
| Belady (offline) | 91,766 | 8,234 | 91.766% | — |

Standard LFU retained keys that had been popular in earlier phases. Aging recovered 67,215 hits on this trace. LRU still served 611 more hits and took less time per request. Changing to a stable hotspot or a different capacity changes the trade-off.

Each policy starts empty on every repetition. Every miss inserts a fixed string value. The timer includes lookups, updates and insertions. It excludes trace generation, initial construction, destruction, the offline calculation and file output. The table reports the median of run-level averages. Throughput is its reciprocal. Hardware, compiler flags, system load and policy execution order can affect timing. The synthetic results do not predict application latency.

## Architecture

```mermaid
flowchart LR
    CLI[CLI] --> Trace[Seeded generator or trace file]
    Trace --> Online[FIFO / LRU / LFU / Aged LFU]
    Trace --> Offline[Belady solver]
    Online --> Results[CSV report]
    Offline --> Results
    Results --> UI[Dashboard]
    UI -->|Local run| CLI
    Workers[Concurrent workers] --> Shared[Mutex wrapper]
    Shared --> Online
    Online --> Expiry[Optional TTL queue]
```

- [Ordered cache](include/ordered_cache.hpp) uses a hash map of list iterators. FIFO keeps insertion order. LRU moves hits and updates to the back. Both can remove a timed entry from the middle.
- [LFU](include/lfu_cache.hpp) stores one recency list per frequency. Insertions start at one. Hits and updates increment frequency. The oldest member of the lowest-frequency bucket is evicted. Aged LFU halves counts every four times capacity in successful reads and writes, rounds down to a minimum of one and restores recency across merged buckets.
- [Expiry queue](include/expiry_queue.hpp) uses a min-heap and a map of current deadlines. Reads preserve deadlines. Writes replace them. An untimed write cancels the old deadline. A nonpositive duration deletes the key. The next operation removes expired entries before eviction. Idle caches retain expired storage until accessed.
- [Offline solver](include/replay.hpp) indexes future requests in reverse, then evicts the resident key with the farthest next use. The bound assumes equal-sized entries, mandatory admission and no expiration.
- [Shared cache](include/shared_cache.hpp) serializes each operation with a mutex. Its `access` method combines lookup and insertion in one critical section. Worker scheduling can change request order and hit counts.
- [Diagnostics](include/diagnostics.hpp) measures a process high-water mark before and after filling the cache with 64-byte values. Run each policy in a fresh process. The measurement includes the runtime and allocator.

### API and costs

```cpp
#include "lru_cache.hpp"
#include <chrono>

int main() {
    using namespace std::chrono_literals;
    LruCache cache(2);
    cache.put(1, "A", 10s);
    cache.put(2, "B", 3s);
    auto result = cache.get(1); // std::optional<std::string>
}
```

All four cache types support `get`, `put` and `size`. A miss returns `std::nullopt`. Capacity counts entries. Zero capacity disables storage. The core classes are single-threaded. Use the shared wrapper for concurrent access.

With fixed-size values and no timers, FIFO, LRU and standard LFU use O(C) space for capacity C and average O(1) operations. Hash collisions can lead to O(C) operations. String copies scale with value length. Aging costs O(C log C) per rebuild. Scheduling and popping a timer take amortized O(log C) time. One operation may process multiple deadlines. Expiration of the last key in the minimum LFU bucket may require a scan of the active frequencies. The offline solver uses O(N) auxiliary space and O(N log(C+1)) expected time for N requests.

## Tests and build

The Windows shortcut **CacheForge: Test** runs [six C++ test programs](scripts/test.ps1) using GCC. CMake 3.16+ provides the full suite, including CLI checks.

```sh
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --config Release --parallel 3
ctest --test-dir build/release -C Release --output-on-failure
```

For a clean MinGW build, add `-G "MinGW Makefiles"` to the configure command. To launch the dashboard with a CMake executable, pass its path as the first server argument, for example `node dashboard/server.mjs build/release/cacheforge.exe` on Windows or `node dashboard/server.mjs build/release/cacheforge` on Linux.

- [TTL tests](tests/ttl_test.cpp) advance a simulated clock and check exact deadlines, overwrites, eviction, stale timers and simultaneous expiry.
- [Experiment tests](tests/experiment_test.cpp) compare the offline solver with exhaustive victim selection for all 2,187 length-seven traces over three keys at capacities zero through three. They also exercise aging and concurrent access.
- [Stress tests](tests/stress_test.cpp) check every request and capacity bound across 100 changing batches. FIFO, LRU and LFU recorded 100,000, 200,000 and 10,000 hits respectively over 1.3 million requests per policy. This workload differs from the dashboard traces.
- [CI](.github/workflows/ci.yml) configures GCC and MSVC builds on Ubuntu and Windows runners, runs CTest and checks the dashboard scripts.

## Scope

CacheForge studies replacement policies in memory with synthetic traces and recorded reads. The benchmark excludes TTL and database I/O. Persistent storage, distributed coordination and production network serving are outside this project's scope.
