// "Prepare shaders again" on Linux (runtime/linux/shaders_anew.cpp), without the game: a small program that plays its parts. Everything lies in a folder made for the test. bash tests/linux/shaders_anew_test.sh [--mutants]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
namespace fs = std::filesystem; namespace tmx::host { void shaders_anew(int, char**); }
int main(int n, char** v) {
    auto life = [&](const std::string& s) { std::ofstream(getenv("LIFE"), std::ios::app) << s << "\n"; }; tmx::host::shaders_anew(n, v);      // may start this program anew
    for (int i = 1; i < n; i++) if (!strcmp(v[i], "--build_shaders=true")) {      // the step: makes three files, slowly if asked
        life("step log=" + std::string(getenv("TMX_LOG"))); const char* seen = nullptr; for (int k = 1; k < n; k++) if (!strncmp(v[k], "--shader_build_progress_file=", 29)) seen = v[k] + 29; for (int k = 1; k <= 3; k++) { if (getenv("SLOW")) usleep(400000); std::ofstream(seen) << k << " 3\n1\n"; std::ofstream(fs::path(getenv("TMX_SHADER_STORE")) / ("new" + std::to_string(k))) << "x"; } _exit(0); }
    int open_ = 0, store = 0, old = 0; for (auto& f : fs::directory_iterator("/proc/self/fd")) open_++; for (auto& f : fs::directory_iterator(getenv("TMX_SHADER_STORE"))) if (f.is_regular_file() && !f.is_symlink()) store++, old += f.path().filename().string().starts_with("old");
    life("start pid=" + std::to_string(getpid()) + " args=" + (n > 1 ? v[1] : "") + " log=" + getenv("TMX_LOG") + " files=" + std::to_string(store) + " old=" + std::to_string(old) + " open=" + std::to_string(open_)); _exit(0);
}
