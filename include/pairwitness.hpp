#pragma once
#include <cstdint>
#include <optional>
#include <vector>

namespace pw {
inline constexpr int max_vertices = 200000, max_edges = 500000;
inline constexpr int component_vertices = 4096, component_edges = 100000;

struct Edge { int left, right, cost; };
struct Graph {
    int left, right;
    std::vector<Edge> edges;
};
enum class Status { never, sometimes, always };
struct Decision {
    Status status = Status::never;
    bool selected = false;
    bool operator==(const Decision&) const = default;
};
struct Result {
    int matched = 0;
    std::int64_t cost = 0;
    std::vector<Decision> decisions;
    std::optional<std::vector<int>> alternative;
};

// Costs are nonnegative. A witness request refers to the input edge position.
Result solve(const Graph&, std::optional<int> witness = {}, int threads = 1);
}
