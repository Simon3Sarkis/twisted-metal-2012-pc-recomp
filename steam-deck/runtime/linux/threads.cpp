// Threads, this process, processors
#include "host.h"
#include <algorithm>
#include <climits>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/resource.h>
using namespace tmx::host;
namespace {
struct Thread : Handle { LPTHREAD_START_ROUTINE f; void* arg; std::atomic<unsigned> go{ 0 }; std::atomic<int> id{ 0 }; DWORD code = STILL_ACTIVE; int priority = 0; char name[16]{}; jmp_buf out; std::atomic<bool> gone{ false }, named{ false }; Thread() : Handle('t') {} };
thread_local Thread* mine; thread_local int my_id; thread_local DWORD last_error;
void* body(void* p) {
    auto* t = (Thread*)p; mine = t; t->id = my_id = (int)syscall(SYS_gettid); futex_wake(&t->id, INT_MAX); prctl(PR_SET_TIMERSLACK, 2000, 0, 0, 0);   // a wait ends 2 microseconds late at most, not 50
    while (!t->go.load()) futex_wait(&t->go, 0, -1); if (t->priority) SetThreadPriority(GetCurrentThread(), t->priority); thread_begins();
    if (!_setjmp(t->out)) t->code = t->f(t->arg);                     // ExitThread comes back here: what lies above on the stack is translated code and needs no undoing
    thread_ends(); t->gone = true; t->ready.store(1); became_ready(t); CloseHandle(t); return nullptr;
}
}
DWORD GetLastError() { return last_error; }
void SetLastError(DWORD e) { last_error = e; }
int tmx::host::fail(DWORD e) { last_error = e; return 0; }
HANDLE CreateThread(SECURITY_ATTRIBUTES*, SIZE_T stack, LPTHREAD_START_ROUTINE f, LPVOID arg, DWORD flags, DWORD* id) {
    auto* t = new Thread; t->f = f; t->arg = arg; t->users = 2; t->go = flags & CREATE_SUSPENDED ? 0 : 1; if (!stack) stack = 64 << 20;   // as the Windows build's linker says
    pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, stack < 1 << 20 ? 1 << 20 : stack); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_t p; int e = pthread_create(&p, &a, body, t); pthread_attr_destroy(&a);
    if (e) { delete t; fail(error_of(e)); return nullptr; } if (id) { while (!t->id.load()) futex_wait(&t->id, 0, -1); *id = (DWORD)t->id; } return t;
}
DWORD ResumeThread(HANDLE h) { auto* t = (Thread*)of(h); if (!t) return ~0u; DWORD was = !t->go.exchange(1); futex_wake(&t->go, INT_MAX); return was; }
void ExitThread(DWORD code) { if (mine) { mine->code = code; _longjmp(mine->out, 1); } pthread_exit(nullptr); }
void* tmx::host::nameless_start() { return mine && !mine->named ? (void*)mine->f : nullptr; }
HANDLE GetCurrentThread() { return (HANDLE)(intptr_t)-2; }
HANDLE GetCurrentProcess() { return (HANDLE)(intptr_t)-1; }
DWORD GetCurrentThreadId() { if (!my_id) my_id = (int)syscall(SYS_gettid); return (DWORD)my_id; }
DWORD GetCurrentProcessId() { return (DWORD)getpid(); }
DWORD GetThreadId(HANDLE h) { if (h == GetCurrentThread()) return GetCurrentThreadId(); auto* t = (Thread*)of(h); if (!t) return 0; while (!t->id.load()) futex_wait(&t->id, 0, -1); return (DWORD)t->id; }
BOOL GetExitCodeThread(HANDLE h, DWORD* c) { auto* t = (Thread*)of(h); if (!t) return FALSE; *c = t->ready ? t->code : STILL_ACTIVE; return TRUE; }
// The sound engine (SPU5) gets a core for itself where there are only four: it works in bursts, and if one of them ends too late there is a hole in the sound. Everything else, from the program's start on, stays on the other three.
// TMX_SOUND_CORE=0: not
static cpu_set_t allowed();
static cpu_set_t core_of_last() { cpu_set_t s, all = allowed(); CPU_ZERO(&s); int last = -1, a = -1, b = -1; for (int k = 0; k < CPU_SETSIZE; k++) if (CPU_ISSET(k, &all)) last = k; char n[96]; snprintf(n, sizeof n, "/sys/devices/system/cpu/cpu%d/topology/thread_siblings_list", last);
    if (FILE* f = fopen(n, "r")) { char c = 0; if (fscanf(f, "%d%c%d", &a, &c, &b) == 3) { if (c == '-') for (int k = a; k <= b; k++) CPU_SET(k, &s); else { CPU_SET(a, &s); CPU_SET(b, &s); } } fclose(f); } return s; }
static bool sound_core; static cpu_set_t own_core; static thread_local bool on_own;
void sound_core_start() {                                               // before any other thread: they all inherit it
    const char* e = getenv("TMX_SOUND_CORE"); cpu_set_t all = allowed(); own_core = core_of_last(); if ((e && *e == '0') || CPU_COUNT(&all) != 8 || CPU_COUNT(&own_core) != 2) return;
    for (int k = 0; k < CPU_SETSIZE; k++) if (CPU_ISSET(k, &own_core)) CPU_CLR(k, &all); sound_core = !sched_setaffinity(0, sizeof all, &all);
}
HRESULT SetThreadDescription(HANDLE h, LPCWSTR w) { std::string s = utf8(w); if (s.size() > 15) s.resize(15); if (h == GetCurrentThread()) { if (mine) mine->named = true; pthread_setname_np(pthread_self(), s.c_str()); if (sound_core && s.starts_with("SPU5")) on_own = !sched_setaffinity(0, sizeof own_core, &own_core); return S_OK; } char p[64]; snprintf(p, sizeof p, "/proc/self/task/%u/comm", GetThreadId(h)); if (FILE* f = fopen(p, "w")) { fputs(s.c_str(), f); fclose(f); } return S_OK; }
// Lower is always allowed; back up again or above the others only where the system allows it, and then nothing is lost but the wish
BOOL SetThreadPriority(HANDLE h, int p) { if (h != GetCurrentThread()) { auto* t = (Thread*)of(h); if (!t) return FALSE; t->priority = p; if (!t->go) return TRUE; } int nice = p <= THREAD_PRIORITY_LOWEST ? 10 : p < 0 ? 5 : p >= THREAD_PRIORITY_TIME_CRITICAL ? -15 : p >= THREAD_PRIORITY_HIGHEST ? -10 : p > 0 ? -5 : 0; setpriority(PRIO_PROCESS, (id_t)GetThreadId(h), nice); return TRUE; }
BOOL SetPriorityClass(HANDLE, DWORD c) { if (c == IDLE_PRIORITY_CLASS || c == BELOW_NORMAL_PRIORITY_CLASS) setpriority(PRIO_PROCESS, 0, c == IDLE_PRIORITY_CLASS ? 15 : 5); return TRUE; }
BOOL SetThreadStackGuarantee(ULONG*) { return TRUE; }                 // failure.cpp gives every thread a stack for signals
BOOL SwitchToThread() { sched_yield(); return TRUE; }
void Sleep(DWORD ms) { if (!ms) { sched_yield(); return; } long long end = end_of(ms); if (end < 0) for (;;) pause(); timespec t{ (time_t)(end / 1000000000), (long)(end % 1000000000) }; while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, nullptr) == EINTR) {} }
extern "C" __attribute__((weak)) int __llvm_profile_write_file(void); static void counted() { if (__llvm_profile_write_file) __llvm_profile_write_file(); }   // only in a build that counts (build_linux.py pgo=make)
void ExitProcess(UINT c) { fflush(nullptr); counted(); _exit((int)c); }
BOOL TerminateProcess(HANDLE h, UINT c) { if (h == GetCurrentProcess()) { counted(); _exit((int)c); } return fail(ERROR_INVALID_HANDLE); }
static PHANDLER_ROUTINE on_end; BOOL SetConsoleCtrlHandler(PHANDLER_ROUTINE f, BOOL add) { on_end = add ? f : nullptr; auto s = add ? +[](int n) { if (!on_end || !on_end(n == SIGINT ? CTRL_C_EVENT : CTRL_CLOSE_EVENT)) _exit(130); } : SIG_DFL; signal(SIGINT, s); signal(SIGTERM, s); signal(SIGHUP, s); return TRUE; }

// ==== processors. An "Id" is the logical processor's number
static cpu_set_t allowed() { cpu_set_t s; CPU_ZERO(&s); sched_getaffinity(getpid(), sizeof s, &s); return s; }
DWORD GetActiveProcessorCount(WORD) { long n = sysconf(_SC_NPROCESSORS_ONLN); return n > 0 ? (DWORD)n : 1; }
BOOL GetProcessAffinityMask(HANDLE, PDWORD_PTR own, PDWORD_PTR all) { cpu_set_t s = allowed(); *own = *all = 0; for (int i = 0; i < 64; i++) if (CPU_ISSET(i, &s)) *own |= 1ull << i; DWORD n = std::min<DWORD>(GetActiveProcessorCount(0), 64); *all = n == 64 ? ~0ull : (1ull << n) - 1; return TRUE; }
BOOL GetProcessDefaultCpuSets(HANDLE, PULONG, ULONG, PULONG n) { *n = 0; return TRUE; }
BOOL SetThreadSelectedCpuSets(HANDLE h, const ULONG* id, ULONG n) { if (on_own && h == GetCurrentThread()) return TRUE; cpu_set_t s; CPU_ZERO(&s); if (!n) s = allowed(); for (ULONG i = 0; i < n; i++) CPU_SET(id[i], &s); if (sched_setaffinity((pid_t)GetThreadId(h), sizeof s, &s)) return fail(error_of(errno)); return TRUE; }
static long number_in(int cpu, const char* what) { char p[128]; snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/%s", cpu, what); long v = -1; if (FILE* f = fopen(p, "r")) { if (fscanf(f, "%ld", &v) != 1) v = -1; fclose(f); } return v; }
static bool in_list(const char* file, int cpu) { bool r = false; if (FILE* f = fopen(file, "r")) { int a, b; char c; while (!r && fscanf(f, "%d", &a) == 1) { b = a; c = (char)fgetc(f); if (c == '-') { if (fscanf(f, "%d", &b) != 1) break; c = (char)fgetc(f); } r = cpu >= a && cpu <= b; if (c != ',') break; } fclose(f); } return r; }      // "0-3,8": the kernel's own word on which processors of an Intel chip are the small ones
BOOL GetSystemCpuSetInformation(PSYSTEM_CPU_SET_INFORMATION to, ULONG size, PULONG need, HANDLE, ULONG) {
    int n = (int)GetActiveProcessorCount(0); *need = (ULONG)(n * sizeof *to); if (!to || size < *need) return fail(122); long best = 0; for (int i = 0; i < n; i++) best = std::max(best, number_in(i, "cpufreq/cpuinfo_max_freq"));
    for (int i = 0; i < n; i++) { auto& x = to[i]; x = {}; x.Size = sizeof x; x.Type = CpuSetInformation; auto& c = x.CpuSet; c.Id = (DWORD)i; c.LogicalProcessorIndex = (BYTE)i; long core = number_in(i, "topology/core_id"), package = number_in(i, "topology/physical_package_id"), cache = number_in(i, "cache/index3/id"), f = number_in(i, "cpufreq/cpuinfo_max_freq"); c.CoreIndex = (BYTE)(core < 0 ? i : core + 64 * std::max(package, 0l)); c.LastLevelCacheIndex = (BYTE)std::max(cache, 0l); c.EfficiencyClass = in_list("/sys/devices/cpu_atom/cpus", i) || (f > 0 && f < best * 8 / 10) ? 0 : 1; }
    return TRUE;
}
