#include "pairwitness.hpp"
#include <algorithm>
#include <atomic>
#include <exception>
#include <thread>
#include <numeric>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>
#include <utility>

namespace pw {
namespace {
using Cost = std::int64_t;
constexpr Cost infinity = std::numeric_limits<Cost>::max() / 4;
struct Arc { int to; Cost cost; bool open; };
using Adj = std::vector<std::vector<int>>;

class Network {
    int source, sink;
    std::vector<Arc> arcs;
    Adj out;
    std::vector<Cost> price;

    void add(int u, int v, Cost cost) {
        out[u].push_back(static_cast<int>(arcs.size()));
        arcs.push_back({v, cost, true});
        out[v].push_back(static_cast<int>(arcs.size()));
        arcs.push_back({u, -cost, false});
    }
    Cost reduced(int u, const Arc& a) const {
        return a.cost + price[u] - price[a.to];
    }
    void flip(int i) {
        arcs[i].open = false;
        arcs[i ^ 1].open = true;
    }

    bool augment() {
        std::vector<Cost> distance(out.size(), infinity);
        std::vector<int> parent(out.size(), -1);
        using Item = std::pair<Cost, int>;
        std::priority_queue<Item, std::vector<Item>, std::greater<>> heap;
        distance[source] = 0;
        heap.emplace(0, source);
        while (!heap.empty()) {
            auto [d, u] = heap.top();
            heap.pop();
            if (distance[u] != d) continue;
            if (u == sink) break;
            for (int i : out[u]) {
                auto a = arcs[i];
                if (!a.open) continue;
                Cost next = d + reduced(u, a);
                if (next < distance[a.to]) {
                    distance[a.to] = next;
                    parent[a.to] = i;
                    heap.emplace(next, a.to);
                }
            }
        }
        if (parent[sink] < 0) return false;
        // Capping every label, including unreachable vertices, preserves
        // feasible prices across the boundary of the settled set.
        for (size_t i = 0; i < price.size(); ++i)
            price[i] += std::min(distance[i], distance[sink]);
        for (int v = sink; v != source; v = arcs[parent[v] ^ 1].to)
            flip(parent[v]);
        return true;
    }

    std::vector<int> components(const Adj& zero) const {
        Adj reverse(out.size());
        for (int u = 0; u <= sink; ++u)
            for (int i : zero[u]) reverse[arcs[i].to].push_back(u);
        std::vector<int> order, label(out.size(), -1);
        std::vector<bool> seen(out.size());
        for (int start = 0; start <= sink; ++start) {
            if (seen[start]) continue;
            seen[start] = true;
            std::vector<std::pair<int, size_t>> stack{{start, 0}};
            while (!stack.empty()) {
                auto& [u, pos] = stack.back();
                if (pos == zero[u].size()) {
                    order.push_back(u);
                    stack.pop_back();
                    continue;
                }
                int v = arcs[zero[u][pos++]].to;
                if (!seen[v]) {
                    seen[v] = true;
                    stack.emplace_back(v, 0);
                }
            }
        }
        for (auto it = order.rbegin(); it != order.rend(); ++it) {
            if (label[*it] >= 0) continue;
            std::vector<int> stack{*it};
            label[*it] = *it;
            while (!stack.empty()) {
                int u = stack.back();
                stack.pop_back();
                for (int v : reverse[u]) {
                    if (label[v] >= 0) continue;
                    label[v] = *it;
                    stack.push_back(v);
                }
            }
        }
        return label;
    }

    void change(int arc, const Adj& zero) {
        int from = arcs[arc].to, target = arcs[arc ^ 1].to;
        std::vector<int> parent(out.size(), -1);
        std::queue<int> frontier;
        frontier.push(from);
        parent[from] = arc;
        while (!frontier.empty() && parent[target] < 0) {
            int u = frontier.front();
            frontier.pop();
            for (int i : zero[u]) {
                int v = arcs[i].to;
                if (parent[v] >= 0) continue;
                parent[v] = i;
                frontier.push(v);
            }
        }
        if (parent[target] < 0) throw std::logic_error("missing return path");
        flip(arc);
        for (int v = target; v != from; v = arcs[parent[v] ^ 1].to)
            flip(parent[v]);
    }

public:
    explicit Network(const Graph& g)
        : source(g.left + g.right), sink(source + 1), out(sink + 1), price(sink + 1) {
        arcs.reserve(2 * (g.edges.size() + source));
        // Candidate k occupies arcs 2*k and 2*k+1.
        for (auto e : g.edges) add(e.left, g.left + e.right, e.cost);
        for (int i = 0; i < g.left; ++i) add(source, i, 0);
        for (int j = 0; j < g.right; ++j) add(g.left + j, sink, 0);
    }

    Result run(const Graph& g, std::optional<int> request) {
        Result result;
        while (augment()) ++result.matched;
        Adj zero(out.size());
        for (int u = 0; u <= sink; ++u) {
            for (int i : out[u]) {
                if (!arcs[i].open) continue;
                Cost c = reduced(u, arcs[i]);
                if (c < 0) throw std::logic_error("negative reduced cost");
                if (!c) zero[u].push_back(i);
            }
        }
        auto label = components(zero);
        int requested_arc = -1;
        for (int k = 0; k < static_cast<int>(g.edges.size()); ++k) {
            bool used = !arcs[2*k].open;
            int i = 2*k + used;
            int u = arcs[i ^ 1].to, v = arcs[i].to;
            bool variable = label[u] == label[v] && reduced(u, arcs[i]) == 0;
            Status status = variable ? Status::sometimes : used ? Status::always : Status::never;
            result.decisions.push_back({status, used});
            if (used) result.cost += g.edges[k].cost;
            if (request == k && variable) requested_arc = i;
        }
        if (requested_arc >= 0) {
            change(requested_arc, zero);
            result.alternative.emplace();
            for (int k = 0; k < static_cast<int>(g.edges.size()); ++k)
                if (!arcs[2*k].open) result.alternative->push_back(k);
        }
        return result;
    }
};

void validate(const Graph& g, std::optional<int> request, int threads) {
    if (g.left < 0 || g.right < 0 || g.left > max_vertices - g.right ||
        g.edges.size() > max_edges) throw std::invalid_argument("graph exceeds batch limits");
    if (threads < 1 || threads > 32) throw std::invalid_argument("threads outside 1..32");
    if (request && (*request < 0 || *request >= static_cast<int>(g.edges.size())))
        throw std::invalid_argument("invalid witness index");
    std::vector<std::pair<int,int>> keys;
    keys.reserve(g.edges.size());
    for (auto e : g.edges) {
        if (e.left < 0 || e.left >= g.left || e.right < 0 || e.right >= g.right || e.cost < 0)
            throw std::invalid_argument("invalid edge endpoint or cost");
        keys.emplace_back(e.left, e.right);
    }
    std::sort(keys.begin(), keys.end());
    if (std::adjacent_find(keys.begin(), keys.end()) != keys.end())
        throw std::invalid_argument("duplicate edge");
}

class Sets {
    std::vector<int> parent, size;
public:
    explicit Sets(int n) : parent(n), size(n,1) {
        std::iota(parent.begin(),parent.end(),0);
    }
    int root(int i) {
        while (parent[i] != i) {
            parent[i] = parent[parent[i]];
            i = parent[i];
        }
        return i;
    }
    void join(int a, int b) {
        a = root(a);
        b = root(b);
        if (a == b) return;
        if (size[a] < size[b]) std::swap(a,b);
        parent[b] = a;
        size[a] += size[b];
        if (size[a] > component_vertices)
            throw std::invalid_argument("component exceeds 4096 vertices");
    }
};

struct Part {
    Graph local{0,0,{}};
    std::vector<int> indices;
    std::optional<int> request;
};

std::vector<Part> partition(const Graph& g, std::optional<int> request) {
    int n = g.left + g.right;
    Sets sets(n);
    for (auto e : g.edges) sets.join(e.left,g.left+e.right);
    std::vector<int> group(n,-1), local(n,-1);
    std::vector<Part> parts;
    for (int k = 0; k < static_cast<int>(g.edges.size()); ++k) {
        auto e = g.edges[k];
        int root = sets.root(e.left);
        if (group[root] < 0) {
            group[root] = static_cast<int>(parts.size());
            parts.emplace_back();
        }
        auto& part = parts[group[root]];
        int& i = local[e.left];
        int& j = local[g.left+e.right];
        if (i < 0) i = part.local.left++;
        if (j < 0) j = part.local.right++;
        if (part.indices.size() == component_edges)
            throw std::invalid_argument("component exceeds 100000 edges");
        if (request == k) part.request = static_cast<int>(part.indices.size());
        part.local.edges.push_back({i,j,e.cost});
        part.indices.push_back(k);
    }
    return parts;
}

void verify(const Graph& g, const Result& result, int request) {
    std::vector<bool> left(g.left), right(g.right);
    Cost cost = 0;
    bool selected = false;
    for (int k : *result.alternative) {
        auto e = g.edges.at(k);
        if (left[e.left] || right[e.right]) throw std::logic_error("reused witness endpoint");
        left[e.left] = right[e.right] = true;
        cost += e.cost;
        selected |= k == request;
    }
    if (cost != result.cost || selected == result.decisions[request].selected ||
        static_cast<int>(result.alternative->size()) != result.matched)
        throw std::logic_error("invalid witness objective or decision");
}
} // namespace

Result solve(const Graph& g, std::optional<int> request, int threads) {
    validate(g, request, threads);
    const auto parts = partition(g, request);
    Result result;
    result.decisions.resize(g.edges.size());
    std::vector<unsigned char> alternate(g.edges.size(),0);
    std::atomic<size_t> next{0};
    int workers = std::min(threads, static_cast<int>(parts.size()));
    std::vector<std::exception_ptr> errors(workers);
    auto worker = [&](int id) {
        try {
            for (;;) {
                size_t pos = next.fetch_add(1, std::memory_order_relaxed);
                if (pos >= parts.size()) break;
                const auto& part = parts[pos];
                const auto& idx = part.indices;
                if (idx.size() == 1) {
                    result.decisions[idx.front()] = {Status::always,true};
                    alternate[idx.front()] = 1;
                    continue;
                }
                auto r = Network(part.local).run(part.local,part.request);
                // Each input edge has exactly one owner. Packed bits would share words.
                for (size_t k = 0; k < idx.size(); ++k) {
                    result.decisions[idx[k]] = r.decisions[k];
                    if (!r.alternative) alternate[idx[k]] = r.decisions[k].selected;
                }
                if (r.alternative)
                    for (int k : *r.alternative) alternate[idx[k]] = 1;
            }
        } catch (...) {
            errors[id] = std::current_exception();
            next.store(parts.size(),std::memory_order_relaxed);
        }
    };
    if (workers) {
        std::vector<std::jthread> pool;
        for (int i = 1; i < workers; ++i) pool.emplace_back(worker,i);
        worker(0);
    }
    for (auto error : errors) if (error) std::rethrow_exception(error);
    if (request && result.decisions[*request].status == Status::sometimes)
        result.alternative.emplace();
    for (int k = 0; k < static_cast<int>(g.edges.size()); ++k) {
        if (result.decisions[k].selected) {
            ++result.matched;
            result.cost += g.edges[k].cost;
        }
        if (result.alternative && alternate[k]) result.alternative->push_back(k);
    }
    if (result.alternative) verify(g,result,*request);
    return result;
}
} // namespace pw
