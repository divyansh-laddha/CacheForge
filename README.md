# CacheForge

CacheForge is a single-threaded C++17 project that compares how FIFO and LRU eviction affect cache hits. Both caches store integer keys and string values in memory. Capacity limits the number of entries.

## How eviction works

| Policy | Data structures | What gets evicted? |
| --- | --- | --- |
| [FIFO](include/fifo_cache.hpp) | Hash map and queue | The earliest insertion. Reads and updates preserve insertion order. |
| [LRU](include/lru_cache.hpp) | Doubly linked list and hash map of iterators | The least recently accessed entry. Hits and updates move an entry to the back. |

With capacity three, insert keys 1, 2 and 3, read 1, then insert 4. FIFO evicts 1 because it arrived first. LRU evicts 2 because the read refreshed 1.

Both implementations expose `get(key)`, `put(key, value)` and `size()`. A miss returns `std::nullopt`. The caller decides whether to insert the missing value. A zero-capacity cache ignores writes.

For fixed-size values, lookup and insertion take O(1) time on average and O(n) in the worst case due to hashing. Copying a string takes time proportional to its length. Storage grows with the number of resident entries and the size of their values.

## Build and run

Use a C++17 compiler. The following commands run from the repository root in PowerShell with GCC.

```powershell
g++ -std=c++17 -Wall -Wextra -pedantic -Iinclude src/main.cpp -o cacheforge.exe
.\cacheforge.exe
```

## Run the tests

```powershell
foreach ($test in 'fifo_test','lru_test','stress_test') {
    g++ -std=c++17 -O2 -Wall -Wextra -pedantic -Iinclude "tests/$test.cpp" -o "$test.exe"
    if ($LASTEXITCODE) { throw "Compilation failed for $test" }
    & ".\$test.exe"
    if ($LASTEXITCODE) { throw "Test failed for $test" }
}
```

The [FIFO](tests/fifo_test.cpp) and [LRU](tests/lru_test.cpp) unit tests use assertions. Keep assertions enabled when compiling them.

## Reproducible stress test

The [stress test](tests/stress_test.cpp) generates requests incrementally. Each policy starts empty and processes the same 100 batches. Each batch loads 10,000 fresh keys, reads the oldest 1,000, inserts 1,000 new keys, then reads the same 1,000 keys again. The test checks every hit or miss, each returned value and the capacity limit after each request.

| Policy | Requests | Distinct keys | Capacity | Hits | Misses | Hit rate |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| FIFO | 1,300,000 | 1,100,000 | 10,000 | 100,000 | 1,200,000 | 7.69% |
| LRU | 1,300,000 | 1,100,000 | 10,000 | 200,000 | 1,100,000 | 15.38% |

These results were verified on Windows with GCC 14.2.0. This synthetic workload deliberately rewards recent access. LRU retains the 1,000 revisited keys through each batch's insertions. FIFO evicts them. The results apply to this sequence only. Throughput, concurrent access and peak memory consumption remain unmeasured.
