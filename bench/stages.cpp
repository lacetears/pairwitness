// This executable is linked in place of the CLI entry point for profiling.
// It measures ordinary C++ allocations only and uses a single solver thread.
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>

static std::atomic<unsigned long long> allocations{0};
void* operator new(std::size_t n) {
    ++allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

#include "records.hpp"

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    using Clock = std::chrono::steady_clock;
    auto start = Clock::now();
    auto a = read_rows(argv[1],"ledger",pw::max_vertices);
    auto b = read_rows(argv[2],"bank",pw::max_vertices-static_cast<int>(a.size()));
    auto read = Clock::now();
    auto g = candidates(a,b,3);
    auto indexed = Clock::now();
    auto before = allocations.load();
    auto result = pw::solve(g,0);
    auto count = allocations.load()-before;
    auto solved = Clock::now();
    std::vector<bool> left(a.size()),right(b.size());
    int greedy = 0;
    std::int64_t cost = 0;
    for (const auto& e : g.edges) {
        if (left[e.left] || right[e.right]) continue;
        left[e.left] = right[e.right] = true;
        ++greedy;
        cost += e.cost;
    }
    auto ms = [](auto d) { return std::chrono::duration<double,std::milli>(d).count(); };
    std::cout << ms(read-start) << ' ' << ms(indexed-read) << ' ' << ms(solved-indexed)
              << ' ' << count << ' ' << g.edges.size() << ' ' << result.matched << ' '
              << result.cost << ' ' << greedy << ' ' << cost << ' '
              << (result.alternative ? result.alternative->size() : 0) << '\n';
}
