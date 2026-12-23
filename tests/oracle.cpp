#include "pairwitness.hpp"
#include <algorithm>
#include <climits>
#include <iostream>
#include <random>
#include <stdexcept>
#include <set>
#include <utility>
using namespace pw;

static void require(bool ok) {
    if (!ok) throw std::runtime_error("oracle disagreement");
}

// Enumerate unmatched and every free right vertex, one left row at a time.
// No residual graph, shortest paths or production validation are shared.
struct Oracle {
    const Graph& g;
    std::set<std::vector<int>> best;
    std::pair<int, std::int64_t> score{-1,0};
    explicit Oracle(const Graph& graph) : g(graph) { visit(0, 0, 0, {}); }
    void visit(int row, unsigned used, std::int64_t cost, std::vector<int> ids) {
        if (row == g.left) {
            std::pair<int, std::int64_t> value{static_cast<int>(ids.size()), -cost};
            if (value > score) {
                best.clear();
                score = value;
            }
            std::sort(ids.begin(), ids.end());
            if (value == score) best.insert(ids);
            return;
        }
        visit(row+1, used, cost, ids);
        for (int k = 0; k < static_cast<int>(g.edges.size()); ++k) {
            auto e = g.edges[k];
            if (e.left != row || (used & (1u << e.right))) continue;
            ids.push_back(k);
            visit(row+1, used | (1u << e.right), cost + e.cost, ids);
            ids.pop_back();
        }
    }
};

static void check(const Graph& g) {
    Oracle oracle(g);
    auto result = solve(g);
    require(result.matched == oracle.score.first && result.cost == -oracle.score.second);
    require(result.decisions.size() == g.edges.size() && !result.alternative);
    std::vector<int> chosen;
    for (int k = 0; k < static_cast<int>(g.edges.size()); ++k) {
        size_t count = 0;
        for (auto& ids : oracle.best) count += std::binary_search(ids.begin(), ids.end(), k);
        auto d = result.decisions[k];
        if (d.selected) chosen.push_back(k);
        auto expected = !count ? Status::never :
                        count == oracle.best.size() ? Status::always : Status::sometimes;
        require(d.status == expected);
        if (expected == Status::sometimes) {
            auto alt = solve(g, k);
            require(alt.decisions == result.decisions && alt.alternative &&
                    oracle.best.contains(*alt.alternative));
            auto& ids = *alt.alternative;
            require(std::binary_search(ids.begin(), ids.end(), k) != d.selected);
        }
    }
    require(oracle.best.contains(chosen));
}
int main() {
    check({0,0,{}});
    check({2,2,{{0,0,0},{0,1,1},{1,0,1},{1,1,2}}});
    check({2,2,{{0,0,0},{0,1,INT_MAX},{1,0,INT_MAX}}});
    check({4,4,{{3,1,5},{1,2,5},{2,2,5},{3,0,5}}});
    for (int code = 0; code < 19683; ++code) {
        Graph g{3,3,{}};
        int x = code;
        for (int i = 0; i < 9; ++i, x /= 3)
            if (x % 3) g.edges.push_back({i/3, i%3, x%3 - 1});
        check(g);
    }
    std::mt19937 rng(3029);
    for (int trial = 0; trial < 600; ++trial) {
        Graph g{int(rng()%7),int(rng()%7),{}};
        for (int i = 0; i < g.left; ++i)
            for (int j = 0; j < g.right; ++j)
                if (rng()%3) g.edges.push_back({i,j,int(rng()%6)});
        std::shuffle(g.edges.begin(),g.edges.end(),rng);
        check(g);
    }
    auto invalid = [](Graph g, std::optional<int> k = {}, int threads = 1) {
        try { solve(g, k, threads); }
        catch (const std::invalid_argument&) { return; }
        throw std::runtime_error("expected rejection");
    };
    invalid({-1,2,{}});
    invalid({1,1,{{0,0,-1}}});
    invalid({1,1,{{1,0,0}}});
    invalid({1,1,{{0,0,0},{0,0,1}}});
    invalid({0,0,{}},0);
    invalid({0,0,{}},{},33);
    Graph chain{4096,1,{}};
    for (int i=0; i<4096; ++i) chain.edges.push_back({i,0,1});
    invalid(chain);
    Graph large{10000,10000,{}};
    for (int i=0; i<10000; i+=2)
        for (int u=i; u<i+2; ++u)
            for (int v=i; v<i+2; ++v) large.edges.push_back({u,v,0});
    auto reference = solve(large, 401);
    require(reference.matched == 10000 && reference.cost == 0);
    for (int workers : {2,4,8,32}) {
        auto parallel = solve(large, 401, workers);
        require(parallel.decisions == reference.decisions &&
                parallel.alternative == reference.alternative);
    }
    require(!solve({1,1,{{0,0,1}}},0).alternative);
    std::cout << "Oracle passed: 19683 ternary graphs, 600 randomized graphs and boundary cases\n";
}
