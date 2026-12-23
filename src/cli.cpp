#include "records.hpp"

namespace {
struct Options {
    bool check = false;
    unsigned window = 3, threads = 1;
    std::optional<std::pair<string,string>> witness;
};

Options options(int argc, char** argv) {
    Options o;
    std::set<string> seen;
    for (int i = 3; i < argc; ++i) {
        string key(argv[i]);
        if (!seen.insert(key).second) throw Invalid("duplicate option");
        if (key == "--check") {
            o.check = true;
            continue;
        }
        if (i+1 == argc) throw Invalid("incomplete option");
        if (key == "--days") o.window = number<unsigned>(argv[++i],"invalid window");
        else if (key == "--threads") o.threads = number<unsigned>(argv[++i],"invalid threads");
        else if (key == "--witness" && i+2 < argc) {
            o.witness = {token(argv[i+1]),token(argv[i+2])};
            i += 2;
        } else throw Invalid("unknown or incomplete option");
    }
    if (o.window > 365 || !o.threads || o.threads > 32)
        throw Invalid("days must be 0..365 and threads 1..32");
    if (o.check && (o.witness || seen.contains("--threads")))
        throw Invalid("--check only accepts --days");
    return o;
}

const char* label(Status s) {
    return s == Status::always ? "always" : s == Status::sometimes ? "sometimes" : "never";
}

void check_inputs(const Graph& g) {
    std::vector<bool> left(g.left), right(g.right);
    for (const auto& edge : g.edges) {
        left[edge.left] = true;
        right[edge.right] = true;
    }
    std::cout << R"({"ledger_rows":)" << g.left
              << R"(,"bank_rows":)" << g.right
              << R"(,"candidates":)" << g.edges.size()
              << R"(,"ledger_without_candidate":)" << std::count(left.begin(),left.end(),false)
              << R"(,"bank_without_candidate":)" << std::count(right.begin(),right.end(),false)
              << "}\n" << std::flush;
    if (!std::cout) throw std::runtime_error("cannot write summary");
}

void report(const Rows& a, const Rows& b, const Graph& g, const Result& result,
            std::optional<int> request) {
    auto& out = std::cout;
    std::vector<bool> left(a.size()), right(b.size());
    auto pair = [&](int k) {
        auto e = g.edges[k];
        out << R"({"left":")" << a[e.left].id << R"(","right":")" << b[e.right].id << '"';
    };
    out << R"({"matched":)" << result.matched << R"(,"cost_days":)" << result.cost << R"(,"pairs":[)";
    for (int i = 0; i < static_cast<int>(g.edges.size()); ++i) {
        if (i) out << ',';
        pair(i);
        auto d = result.decisions[i];
        auto e = g.edges[i];
        if (d.selected) left[e.left] = right[e.right] = true;
        out << R"(,"days":)" << e.cost << R"(,"status":")" << label(d.status)
            << R"(","selected":)" << (d.selected ? "true" : "false") << '}';
    }
    auto unmatched = [&](const Rows& rows, const std::vector<bool>& used) {
        bool comma = false;
        for (size_t i = 0; i < rows.size(); ++i) {
            if (used[i]) continue;
            if (comma) out << ',';
            out << '"' << rows[i].id << '"';
            comma = true;
        }
    };
    out << R"(],"unmatched_left":[)";
    unmatched(a,left);
    out << R"(],"unmatched_right":[)";
    unmatched(b,right);
    out << ']';
    if (request) {
        out << R"(,"witness":)";
        pair(*request);
        out << R"(,"status":")" << label(result.decisions[*request].status) << R"(","alternative":)";
        if (!result.alternative) out << "null";
        else {
            out << '[';
            bool comma = false;
            for (int k : *result.alternative) {
                if (comma) out << ',';
                pair(k);
                out << '}';
                comma = true;
            }
            out << ']';
        }
        out << '}';
    }
    out << "}\n" << std::flush;
    if (!out) throw std::runtime_error("cannot write report");
}
} // namespace

int main(int argc, char** argv) {
    constexpr auto usage = "pairwitness LEDGER BANK [--days N] [--check | [--threads N] [--witness LEFT RIGHT]]\n";
    if (argc == 2 && string_view(argv[1]) == "--help") {
        std::cout << usage;
        return 0;
    }
    if (argc < 3) { std::cerr << usage; return 2; }
    try {
        auto o = options(argc,argv);
        auto a = read_rows(argv[1],"ledger",max_vertices);
        auto b = read_rows(argv[2],"bank",max_vertices-static_cast<int>(a.size()));
        auto g = candidates(a,b,static_cast<int>(o.window));
        if (o.check) {
            check_inputs(g);
            return 0;
        }
        std::optional<int> request;
        if (o.witness) {
            for (int k = 0; k < static_cast<int>(g.edges.size()); ++k) {
                auto e = g.edges[k];
                if (a[e.left].id == o.witness->first && b[e.right].id == o.witness->second)
                    request = k;
            }
            if (!request) throw Invalid("witness pair absent or ineligible");
        }
        report(a,b,g,solve(g,request,static_cast<int>(o.threads)),request);
        return 0;
    } catch (const Invalid& e) {
        std::cerr << e.what() << '\n';
        return 2;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
