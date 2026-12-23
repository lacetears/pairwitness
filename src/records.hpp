#pragma once
#include "pairwitness.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace pw;
using namespace std::chrono;
using std::string;
using std::string_view;
using Invalid = std::invalid_argument;

struct Row {
    string id, currency, reference;
    std::int64_t amount;
    int day;
};
using Rows = std::vector<Row>;

template<class T> T number(string_view text, const char* field) {
    T value{};
    auto [end, error] = std::from_chars(text.data(), text.data()+text.size(), value);
    if (error != std::errc{} || end != text.data()+text.size()) throw Invalid(field);
    return value;
}

int date(string_view s) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-' ||
        s.find_first_not_of("0123456789-") != string_view::npos)
        throw Invalid("invalid date");
    int y = number<int>(s.substr(0,4),"invalid year");
    auto m = number<unsigned>(s.substr(5,2),"invalid month");
    auto d = number<unsigned>(s.substr(8,2),"invalid day");
    year_month_day value{year(y),month(m),day(d)};
    if (y < 1 || !value.ok()) throw Invalid("invalid date");
    return static_cast<int>(sys_days(value).time_since_epoch().count());
}

string token(string_view s) {
    constexpr string_view allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-";
    if (s.empty() || s.size() > 64 || s.find_first_not_of(allowed) != string_view::npos)
        throw Invalid("invalid id or reference");
    return string(s);
}

Row parse(string_view line) {
    std::array<string_view,5> f;
    for (int i = 0; i < 4; ++i) {
        auto pos = line.find(',');
        if (pos == string_view::npos) throw Invalid("expected five fields");
        f[i] = line.substr(0,pos);
        line.remove_prefix(pos+1);
    }
    f[4] = line;
    if (f[1].size() != 3 || f[1].find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ") != string_view::npos)
        throw Invalid("invalid currency");
    return {token(f[0]),string(f[1]),f[4].empty() ? "" : token(f[4]),
            number<std::int64_t>(f[2],"invalid amount_minor"),date(f[3])};
}

Rows read_rows(const string& path, const string& side, int limit) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("cannot open " + side);
    Rows rows;
    std::set<string> ids;
    string line;
    int index = 0;
    try {
        for (;;) {
            line.clear();
            char c;
            while (input.get(c) && c != '\n') {
                if (line.size() >= 512) throw Invalid("line exceeds 512 bytes");
                line += c;
            }
            if (input.bad() || (input.fail() && !input.eof()))
                throw std::runtime_error("cannot read " + side);
            if (input.eof() && line.empty()) break;
            if (!input.eof() && !line.empty() && line.back() == '\r') line.pop_back();
            if (!index) {
                if (line != "id,currency,amount_minor,date,reference") throw Invalid("invalid header");
            } else {
                if (static_cast<int>(rows.size()) >= limit) throw Invalid("over 200000 total rows");
                Row row = parse(line);
                if (!ids.insert(row.id).second) throw Invalid("duplicate id");
                rows.push_back(std::move(row));
            }
            ++index;
        }
        if (!index) throw Invalid("missing header");
    } catch (const Invalid& e) {
        throw Invalid(side + " line " + std::to_string(index+1) + " " + e.what());
    }
    return rows;
}

Graph candidates(const Rows& a, const Rows& b, int window) {
    using DayIndex = std::pair<int,int>;
    std::map<std::pair<string,std::int64_t>,std::vector<DayIndex>> buckets;
    Graph g{static_cast<int>(a.size()),static_cast<int>(b.size()),{}};
    for (int j = 0; j < g.right; ++j)
        buckets[{b[j].currency,b[j].amount}].emplace_back(b[j].day,j);
    for (auto& bucket : buckets) std::sort(bucket.second.begin(),bucket.second.end());
    int comparisons = 0;
    for (int i = 0; i < g.left; ++i) {
        auto& row = a[i];
        auto found = buckets.find({row.currency,row.amount});
        if (found == buckets.end()) continue;
        const auto& bucket = found->second;
        auto it = std::lower_bound(bucket.begin(),bucket.end(),DayIndex{row.day-window,0});
        auto begin = g.edges.size();
        for (; it != bucket.end() && it->first <= row.day+window; ++it) {
            if (++comparisons > 10000000) throw Invalid("over 10000000 window comparisons");
            int j = it->second;
            if (!row.reference.empty() && !b[j].reference.empty() && row.reference != b[j].reference)
                continue;
            if (g.edges.size() == max_edges) throw Invalid("over 500000 candidates");
            g.edges.push_back({i,j,std::abs(row.day - it->first)});
        }
        std::sort(g.edges.begin()+begin,g.edges.end(),[](Edge x, Edge y){ return x.right < y.right; });
    }
    return g;
}

} // namespace
