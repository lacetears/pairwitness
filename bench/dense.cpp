#include "pairwitness.hpp"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace pw;

static std::vector<Status> repeated(const Graph& g) {
    auto base = solve(g);
    std::vector<Status> labels;
    for (int k = 0; k < static_cast<int>(g.edges.size()); ++k) {
        auto e = g.edges[k];
        bool forbid = base.decisions[k].selected;
        Graph sub{g.left,g.right,{}};
        for (int j = 0; j < static_cast<int>(g.edges.size()); ++j) {
            auto f = g.edges[j];
            if (forbid ? j!=k : f.left!=e.left && f.right!=e.right)
                sub.edges.push_back(f);
        }
        auto r = solve(sub);
        if (!forbid) { ++r.matched; r.cost += e.cost; }
        bool equal = r.matched == base.matched && r.cost == base.cost;
        labels.push_back(equal ? Status::sometimes : forbid ? Status::always : Status::never);
    }
    return labels;
}

int main() {
    Graph g{20,20,{}};
    for (int i = 0; i < 20; ++i)
        for (int j = 0; j < 20; ++j)
            g.edges.push_back({i,j,std::abs(i%5-j%5)});
    auto fast = [&] {
        std::vector<Status> v;
        for (auto d : solve(g).decisions) v.push_back(d.status);
        return v;
    };
    auto expected = repeated(g);
    auto measure = [&](auto fn) {
        std::vector<double> times;
        for (int i = 0; i <= 30; ++i) {
            auto start = std::chrono::steady_clock::now();
            auto labels = fn();
            auto elapsed = std::chrono::steady_clock::now() - start;
            if (labels != expected) throw std::runtime_error("decision mismatch");
            if (i) times.push_back(std::chrono::duration<double,std::micro>(elapsed).count());
        }
        std::sort(times.begin(),times.end());
        std::cout << "median_us=" << (times[14]+times[15])/2
                  << " p95_us=" << times[28] << " max_us=" << times.back() << '\n';
    };
    std::cout << "one solve ";
    measure(fast);
    std::cout << "force/forbid ";
    measure([&] { return repeated(g); });
}
