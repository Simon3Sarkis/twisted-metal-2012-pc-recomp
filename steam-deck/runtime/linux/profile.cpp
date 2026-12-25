// TMX_PROFILE=file;thread;from;seconds     where one thread of the port works (its name's beginning; seconds since the start): once a millisecond a signal asks it for its place and the way there. No rights are needed for that.
// The file: lines of addresses inside the program, separated by spaces, the innermost first; deck-native/prof.py names them
#include "host.h"
#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <dlfcn.h>
#include <string>
#include <sys/prctl.h>
#include <sys/uio.h>
#include <thread>
#include <ucontext.h>
#include <vector>
namespace {
constexpr int DEEP = 12; struct Sample { unsigned long long at[DEEP]; }; std::vector<Sample> samples; std::atomic<size_t> count; std::atomic<bool> busy;
void look(int, siginfo_t*, void* context) {
    int e = errno; size_t n = count.load(); if (n < samples.size()) { auto& r = ((ucontext_t*)context)->uc_mcontext.gregs; Sample& s = samples[n]; s = {}; s.at[0] = (unsigned long long)r[REG_RIP]; unsigned long long bp = (unsigned long long)r[REG_RBP], f[2];
        for (int i = 1; i < DEEP; i++) { iovec a{ f, 16 }, b{ (void*)bp, 16 }; if (process_vm_readv(getpid(), &a, 1, &b, 1, 0) != 16 || !f[1]) break; s.at[i] = f[1]; if (f[0] <= bp) break; bp = f[0]; } count = n + 1; }
    busy = false; errno = e;
}
void run(std::string file, std::string name, double from, double seconds) {
    prctl(PR_SET_NAME, "profile"); long long start = tmx::host::clock_now(); auto until = [&](double t) { long long end = start + (long long)(t * 1e9); timespec x{ (time_t)(end / 1000000000), (long)(end % 1000000000) }; while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &x, nullptr) == EINTR) {} };
    samples.resize((size_t)(seconds * 1000)); struct sigaction a{}; a.sa_sigaction = look; a.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART; sigaction(SIGPROF, &a, nullptr); until(from); int id = 0;
    if (DIR* d = opendir("/proc/self/task")) { while (dirent* e = readdir(d)) { char p[64], c[32]{}; snprintf(p, sizeof p, "/proc/self/task/%.20s/comm", e->d_name); if (FILE* f = fopen(p, "r")) { if (!fgets(c, sizeof c, f)) c[0] = 0; fclose(f); } if (!id && !strncmp(c, name.c_str(), name.size())) id = atoi(e->d_name); } closedir(d); }
    if (!id) { fprintf(stderr, "profile: no thread %s\n", name.c_str()); return; } for (int i = 0; i < (int)(seconds * 1000); i++) { until(from + i / 1000.0); if (!busy.exchange(true)) if (syscall(SYS_tgkill, getpid(), id, SIGPROF)) break; } until(from + seconds + .1);
    Dl_info me{}; dladdr((void*)&run, &me); unsigned long long base = (unsigned long long)me.dli_fbase; if (FILE* f = fopen(file.c_str(), "w")) { for (size_t i = 0; i < count; i++) { for (auto x : samples[i].at) if (x) fprintf(f, "%llx ", x - base); fputc('\n', f); } fclose(f); }
    if (FILE* f = fopen((file + ".maps").c_str(), "w")) { if (FILE* m = fopen("/proc/self/maps", "r")) { char l[512]; while (fgets(l, sizeof l, m)) { unsigned long long x, y; char r[8], n[300] = ""; if (sscanf(l, "%llx-%llx %7s %*s %*s %*s %299[^\n]", &x, &y, r, n) >= 3 && r[2] == 'x') fprintf(f, "%llx %llx %s\n", x - base, y - base, n); } fclose(m); } fclose(f); }      // whose the other addresses are
}
struct Start { Start() { const char* e = getenv("TMX_PROFILE"); if (!e) return; std::string s = e, p[4]; int i = 0; for (char c : s) if (c == ';' && i < 3) i++; else p[i] += c; std::thread(run, p[0], p[1], atof(p[2].c_str()), atof(p[3].c_str())).detach(); } } start;
}
