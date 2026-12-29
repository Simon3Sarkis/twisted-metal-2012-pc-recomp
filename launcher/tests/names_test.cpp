// The names in a disc image and of a copy, for names_test.py.   names_test image IMAGE | copy IMAGE TO | mend FOLDER | rule FILE      rule: lines "TRUE PATH<tab>NAME IT HAS HERE" for every file of the disc: is each one found again?
#include "../src/prepare.h"
#include "../src/disc_names.h"
#include <cstdio>
#include <fstream>
#include <windows.h>
using namespace tmx::ui; struct Quiet : setup::StepContext { void Progress(double) override {} void Detail(std::string) override {} bool Cancelled() const override { return false; } };
int wmain(int n, wchar_t** a) {
    const std::wstring what = n > 2 ? a[1] : L"";
    if (what == L"image") { Image i; if (!i.open(a[2])) { printf("NOT OPEN %s\n", i.error.c_str()); return 1; } for (auto& f : i.files) printf("%llu %s\n", (unsigned long long)f.bytes, f.path.c_str()); printf("ABSENT %zu\n", i.absent.size()); return 0; }
    if (what == L"copy" && n > 3) { Quiet q; FileList l; const std::string e = copy_image(a[2], a[3], q, &l); if (!e.empty()) { printf("%s\n", e.c_str()); return 1; } for (auto& [k, f] : l.files) printf("%s %s\n", f.hash.c_str(), k.c_str()); return 0; }
    if (what == L"mend") { std::vector<std::string> none; for (auto& [x, y] : mend_names(a[2], &none)) printf("%s -> %s\n", x.c_str(), y.c_str()); printf("ABSENT %zu\n", none.size()); return 0; }
    if (what == L"list") {                                             // the list that Repair goes by, with folders in other letters than on the drive: nothing may be missing
        Quiet q; FileList l; if (const std::string e = l.add("disc/", a[2], false, q); !e.empty()) { printf("%s\n", e.c_str()); return 1; } FileList::Files other; for (auto& [k, f] : l.files) { std::string u = k; for (size_t i = 5; i < u.rfind('/'); i++) u[i] = (char)toupper((unsigned char)u[i]); other[u] = f; } l.files.swap(other); const auto bad = l.wrong(a[2], a[2], false); printf("%zu files, %zu wrong\n", l.files.size(), bad.size()); return l.files.empty() || !bad.empty();
    }
    if (what == L"rule") {
        std::map<std::string, const DiscFile*> by; for (auto& f : disc_files()) by[f.path] = &f; std::vector<DiscFile> have; std::vector<const DiscFile*> is; std::ifstream f(a[2], std::ios::binary); for (std::string l; std::getline(f, l);) { const size_t t = l.find('\t'); auto* w = by.at(l.substr(0, t)); have.push_back({ l.substr(t + 1), w->bytes }); is.push_back(w); }
        size_t asked = 0, wrong = 0, twins = 0; std::vector<const DiscFile*> none; std::vector<std::string> now; for (auto& h : have) now.push_back(h.path); for (auto& [i, to] : true_names(have, [&](size_t i) { asked++; return is[i]->summed ? is[i]->sum : 1; }, &none)) now[i] = to;
        for (size_t i = 0; i < now.size(); i++) if (now[i] != is[i]->path) { auto* o = by.count(now[i]) ? by[now[i]] : nullptr; if (o && o->summed && o->sum == is[i]->sum && o->bytes == is[i]->bytes) twins++; else if (wrong++ < 5) printf("%s is taken for %s\n", is[i]->path.c_str(), now[i].c_str()); }
        printf("%zu files, %zu wrong, %zu not there, %zu looked into, %zu with a twin's name (the same contents)\n", have.size(), wrong, none.size(), asked, twins); return wrong || !none.empty();
    } return 2;
}
