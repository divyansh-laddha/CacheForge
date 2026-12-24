# CacheForge

CacheForge is a single-threaded C++17 project that compares how FIFO, LRU and LFU eviction affect cache hits. Each cache stores integer keys and string values in memory. Capacity limits the number of entries.

## How eviction works

| Policy | Data structures | What gets evicted? |
| --- | --- | --- |
| [FIFO](include/fifo_cache.hpp) | Hash map and queue | The earliest insertion. Reads and updates preserve insertion order. |
| [LRU](include/lru_cache.hpp) | Doubly linked list and hash map of iterators | The least recently accessed entry. Hits and updates move an entry to the back. |
| [LFU](include/lfu_cache.hpp) | Two hash maps and one list per active frequency | The least frequently accessed entry. The least recently used entry breaks ties. |

With capacity three, insert keys 1, 2 and 3, read 1, then insert 4. FIFO evicts 1 because it arrived first. LRU evicts 2 because the read refreshed 1.

All three implementations expose `get(key)`, `put(key, value)` and `size()`. A miss returns `std::nullopt`. The caller decides whether to insert the missing value. A zero-capacity cache ignores writes.

LFU starts each entry at frequency one. Hits and updates increment the count. The cache tracks the minimum frequency and keeps the oldest key at the front of each frequency list. Counts persist until eviction.

For fixed-size values, lookup and insertion take O(1) time on average and O(n) in the worst case due to hashing. Copying a string takes time proportional to its length. Storage grows with the number of resident entries and the size of their values.

## Build and run

Use a C++17 compiler. The following commands run from the repository root in PowerShell with GCC.

```powershell
g++ -std=c++17 -Wall -Wextra -pedantic -Iinclude src/main.cpp -o cacheforge.exe
.\cacheforge.exe
```

## Run the tests

```powershell
foreach ($test in 'fifo_test','lru_test','lfu_test','stress_test') {
    g++ -std=c++17 -O2 -Wall -Wextra -pedantic -Iinclude "tests/$test.cpp" -o "$test.exe"
    if ($LASTEXITCODE) { throw "Compilation failed for $test" }
    & ".\$test.exe"
    if ($LASTEXITCODE) { throw "Test failed for $test" }
}
```

The [FIFO](tests/fifo_test.cpp), [LRU](tests/lru_test.cpp) and [LFU](tests/lfu_test.cpp) unit tests use assertions. Keep assertions enabled when compiling them.

## Reproducible stress test

The [stress test](tests/stress_test.cpp) generates requests incrementally. Each policy starts empty and processes 100 batches without resetting the cache. Each batch loads 10,000 fresh keys, requests the first 1,000 of those keys, loads 1,000 additional keys, then requests the first 1,000 again. Each miss inserts the requested key. The test checks every hit or miss, each returned value and the capacity limit after each request.

| Policy | Requests | Distinct keys | Capacity | Hits | Misses | Hit rate |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| FIFO | 1,300,000 | 1,100,000 | 10,000 | 100,000 | 1,200,000 | 7.69% |
| LRU | 1,300,000 | 1,100,000 | 10,000 | 200,000 | 1,100,000 | 15.38% |
| LFU | 1,300,000 | 1,100,000 | 10,000 | 10,000 | 1,290,000 | 0.77% |

### Why LFU falls behind

LRU serves both revisits in every batch. FIFO serves only the first. LFU serves both revisits in batch 1, then retains those popular keys even though later batches never request them again.

In batches 2 through 9, LFU serves only the second revisit. Each batch promotes another 1,000 keys. By batch 10, 9,000 old keys have a frequency above one. The remaining 1,000 slots cannot hold the revisited keys through the next 1,000 insertions. Both revisits miss for the rest of the run.

These results were verified on Windows with GCC 14.2.0. They describe this synthetic sequence only. Throughput, concurrent access and peak memory consumption remain unmeasured.
