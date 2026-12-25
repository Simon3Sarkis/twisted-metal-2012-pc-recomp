// SuspendThread for one thread at a time: only the test "overtakeslow" stops a thread from outside
#include "../../runtime/linux/host.h"
#include <atomic>
#include <string>
#include <vector>
#include <signal.h>
#include <sys/syscall.h>
#include <unistd.h>
using namespace tmx::host; static std::atomic<unsigned> held; static int thread;
static void hold(int) { int e = errno; while (held.load()) futex_wait(&held, 1, -1); errno = e; }
BOOL DuplicateHandle(HANDLE, HANDLE, HANDLE, HANDLE* out, DWORD, BOOL, DWORD) { thread = (int)GetCurrentThreadId(); struct sigaction a{}; a.sa_handler = hold; a.sa_flags = SA_RESTART; sigaction(SIGUSR2, &a, nullptr); *out = (HANDLE)&thread; return TRUE; }
DWORD SuspendThread(HANDLE) { held = 1; syscall(SYS_tgkill, getpid(), thread, SIGUSR2); return 0; }
DWORD wake_suspended(HANDLE) { held = 0; futex_wake(&held, 1); return 1; }
namespace tmx::rt { void failures_start(); }
static struct Report { Report() { if (getenv("TMX_REPORT")) tmx::rt::failures_start(); } } report;      // systest.sh: a crash names its place instead of leaving a dump
// the command lines of cmd.exe that the tests prepare their folders with: rmdir /s /q A 2>nul & mkdir B C & echo x> FILE. Only inside build/
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
extern "C" int system(const char* line) {
    std::istringstream all(line); std::string part; while (std::getline(all, part, '&')) {
        std::istringstream words(part); std::string what, w; words >> what; std::vector<std::string> to; while (words >> w) if (w[0] != '/' && w != "2>nul") { std::replace(w.begin(), w.end(), '\\', '/'); to.push_back(w); }
        for (auto& t : to) { std::error_code e; if (what != "echo" && t.rfind("build/", 0) != 0) { printf("  a command outside of build/: %s\n", line); return 1; } if (what == "rmdir") std::filesystem::remove_all(t, e); else if (what == "mkdir") std::filesystem::create_directories(t, e); else if (what == "echo" && t != "x>") { std::ofstream(t) << "x\r\n"; } }
    } return 0;
}
