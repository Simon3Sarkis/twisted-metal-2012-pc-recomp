#include "disc_names.h"
#include "resources.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <windows.h>
namespace tmx::ui {
static std::string lowered(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
const std::vector<DiscFile>& disc_files() {
    static const std::vector<DiscFile> all = [] {
        std::vector<DiscFile> v; HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(ID_DISC_NAMES), RT_RCDATA); const char* p = r ? (const char*)LockResource(LoadResource(nullptr, r)) : nullptr; if (!p) return v; const std::string s(p, SizeofResource(nullptr, r)); std::string folder;
        for (size_t a = 0; a < s.size();) {
            const size_t b = std::min(s.find('\n', a), s.size()); std::string l = s.substr(a, b - a); a = b + 1; if (!l.empty() && l.back() == '\r') l.pop_back(); if (l.empty()) continue; if (l[0] == '/') { folder = l.size() > 1 ? l.substr(1) + "/" : ""; continue; }
            const size_t x = l.find(' '), y = l.rfind('|'); if (x == l.npos) continue; DiscFile f; f.bytes = strtoull(l.c_str(), nullptr, 10); if (y != l.npos) f.sum = (uint32_t)strtoul(l.c_str() + y + 1, nullptr, 16), f.summed = true; f.path = folder + l.substr(x + 1, y == l.npos ? y : y - x - 1); v.push_back(std::move(f));
        } return v; }(); return all;
}
uint32_t ends_sum(const void* first, size_t a, const void* last, size_t b) {
    static const auto table = [] { std::array<uint32_t, 256> t{}; for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; t[i] = c; } return t; }(); uint32_t c = ~0u; auto add = [&](const void* p, size_t n) { for (auto* q = (const uint8_t*)p; n--; q++) c = table[(c ^ *q) & 255] ^ c >> 8; }; add(first, a); add(last, b); return ~c;
}
// Same folder and same length to the byte, always. Then: what is left of the name is its beginning, but for a number of up to three digits at its end; if there is a choice the contents decide. Or: at least the first letters are the same, and the contents
std::vector<std::pair<size_t, std::string>> true_names(const std::vector<DiscFile>& have, const std::function<uint32_t(size_t)>& sum, std::vector<const DiscFile*>* absent) {
    auto folder = [](const std::string& p) { return lowered(p.substr(0, p.rfind('/') + 1)); }; auto letters = [](const std::string& p) { std::string n = lowered(p.substr(p.rfind('/') + 1)), o; if (const size_t d = n.rfind('.'); d != n.npos && d) n.resize(d); for (char c : n) if (isalnum((unsigned char)c)) o += c; return o; };
    std::vector<std::pair<size_t, std::string>> r; std::map<std::string, size_t> there; for (size_t i = 0; i < have.size(); i++) there.emplace(lowered(have[i].path), i); std::vector<const DiscFile*> gone; std::vector<char> right(have.size());
    for (auto& w : disc_files()) if (auto i = there.find(lowered(w.path)); i == there.end()) gone.push_back(&w); else { right[i->second] = 1; if (have[i->second].path != w.path) r.push_back({ i->second, w.path }); } if (gone.empty()) return r;      // large and small letters: only the look here, but not on Linux
    std::multimap<std::pair<std::string, uint64_t>, size_t> free; for (size_t i = 0; i < have.size(); i++) if (!right[i] && have[i].bytes) free.insert({ { folder(have[i].path), have[i].bytes }, i });
    struct Pair { bool cut; size_t alike, want, i; }; std::vector<Pair> all; std::vector<int> of_want(gone.size()), of_have(have.size());
    for (size_t k = 0; k < gone.size(); k++) for (auto [a, b] = free.equal_range({ folder(gone[k]->path), gone[k]->bytes }); a != b; ++a) { const std::string x = letters(gone[k]->path), y = letters(have[a->second].path); size_t n = 0; while (n < x.size() && n < y.size() && x[n] == y[n]) n++; const bool cut = n && n >= std::min<size_t>(6, y.size()) && y.size() - n <= 3 && std::all_of(y.begin() + (ptrdiff_t)n, y.end(), [](char c) { return c >= '0' && c <= '9'; }); if (cut || n >= 6) all.push_back({ cut, n, k, a->second }), of_want[k] += cut, of_have[a->second] += cut; }
    std::stable_sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.cut != b.cut ? a.cut : a.alike > b.alike; }); std::vector<char> done(gone.size()), used(have.size()); std::map<size_t, uint32_t> sums; auto sum_of = [&](size_t i) { auto [a, fresh] = sums.try_emplace(i); if (fresh) a->second = sum(i); return a->second; };
    for (auto& p : all) { if (done[p.want] || used[p.i]) continue; const DiscFile& w = *gone[p.want]; if (w.summed && (!p.cut || of_want[p.want] > 1 || of_have[p.i] > 1) && sum_of(p.i) != w.sum) continue; done[p.want] = used[p.i] = 1; r.push_back({ p.i, w.path }); }
    if (absent) for (size_t k = 0; k < gone.size(); k++) if (!done[k]) absent->push_back(gone[k]); return r;
}
}
