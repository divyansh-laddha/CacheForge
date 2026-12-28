#include "benchmark.hpp"
#include "diagnostics.hpp"
#include "demo.hpp"
#include <filesystem>
#include <sstream>

template<class Cache>
void diagnose(bool memory, std::size_t capacity, const std::string& workload,
              unsigned count, unsigned seed, unsigned threads) {
    if (memory) profile<Cache>(capacity);
    else concurrent_run<Cache>(generate(workload, count, seed), capacity, threads);
}

void help() {
    std::cout << R"(CacheForge | C++17 cache experiments
  cacheforge demo
  cacheforge bench [--workload all|hotspot|shifting|uniform|scan] [--requests 100000]
                   [--capacities 32,64,128,256,512,1024,2048] [--seed 42]
                   [--repeats 3] [--trace FILE] [--out FILE]
  cacheforge concurrent [--policy lru|fifo|lfu|aged] [--threads 4] [--capacity 256]
                        [--requests 100000] [--workload hotspot] [--seed 42]
  cacheforge memory [--policy lru|fifo|lfu|aged] [--capacity 100000]
)";
}

unsigned number(const std::string& text, unsigned max, bool zero = false) {
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("Expected an unsigned integer");
    auto value = std::stoull(text);
    if ((!value && !zero) || value > max) throw std::out_of_range("Option out of range");
    return static_cast<unsigned>(value);
}

std::vector<unsigned> parse_capacities(const std::string& text) {
    std::istringstream input(text);
    std::vector<unsigned> caps;
    for (std::string s; std::getline(input,s,',');) caps.push_back(number(s, 1'000'000));
    if (caps.empty() || text.back() == ',' || caps.size() > 32)
        throw std::invalid_argument("Supply 1 to 32 capacities");
    std::sort(caps.begin(), caps.end());
    caps.erase(std::unique(caps.begin(), caps.end()), caps.end());
    return caps;
}

int main(int argc, char** argv) try {
    const std::string cmd = argc < 2 ? "demo" : argv[1];
    if (cmd == "--help") { help(); return 0; }
    if (cmd == "demo" && argc <= 2) { demo(); return 0; }
    const bool bench = cmd == "bench", memory = cmd == "memory";
    if (!bench && !memory && cmd != "concurrent") { help(); return 1; }

    std::string workload = bench ? "all" : "hotspot", policy = "lru", path, output;
    unsigned count = 100000, seed = 42, threads = 4, capacity = memory ? 100000 : 256;
    int repeats = 3;
    std::vector<unsigned> capacities{32,64,128,256,512,1024,2048};
    for (int i = 2; i < argc; i += 2) {
        const std::string arg = argv[i];
        if (i+1 >= argc) throw std::invalid_argument("Missing value for " + arg);
        const std::string val = argv[i+1];
        if (!memory && arg == "--workload") workload = val;
        else if (!memory && arg == "--requests") count = number(val, 5'000'000);
        else if (!memory && arg == "--seed") seed = number(val, 4294967295U, true);
        else if (bench && arg == "--trace") path = val;
        else if (bench && arg == "--out") output = val;
        else if (bench && arg == "--capacities") capacities = parse_capacities(val);
        else if (bench && arg == "--repeats") repeats = number(val, 15);
        else if (!bench && arg == "--capacity") capacity = number(val, 1'000'000);
        else if (!bench && arg == "--policy") policy = val;
        else if (cmd == "concurrent" && arg == "--threads") threads = number(val, 64);
        else throw std::invalid_argument("Unknown option " + arg);
    }
    if (!bench) {
        auto run = diagnose<LruCache>;
        if (policy == "fifo") run = diagnose<FifoCache>;
        else if (policy == "lfu") run = diagnose<LfuCache>;
        else if (policy == "aged") run = diagnose<AgedLfuCache>;
        else if (policy != "lru") throw std::invalid_argument("Unknown policy");
        run(memory, capacity, workload, count, seed, threads);
        return 0;
    }
    if (!(repeats % 2)) throw std::invalid_argument("Use an odd repeat count for the median");
    if (!path.empty() && std::filesystem::exists(output) && std::filesystem::equivalent(path, output))
        throw std::invalid_argument("Choose a different output file from the input trace");
    std::ostringstream csv;
    csv << "workload,seed,requests,capacity,policy,hits,misses,evictions,hit_pct,mean_ns,req_s,optimal_hits,repeats\n";
    std::vector<std::string> names{workload};
    if (!path.empty()) names = {"custom"};
    else if (workload == "all") names = {"hotspot", "shifting", "uniform", "scan"};
    for (const auto& name : names) {
        const auto trace = path.empty() ? generate(name, count, seed) : load_trace(path);
        for (auto cap : capacities) compare(csv, name, trace, cap, seed, repeats);
    }
    if (output.empty()) std::cout << csv.str();
    else {
        std::ofstream file(output);
        file << csv.str();
        file.close();
        if (!file) throw std::runtime_error("Cannot write CSV");
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << "CacheForge: " << e.what() << '\n';
    return 1;
}
