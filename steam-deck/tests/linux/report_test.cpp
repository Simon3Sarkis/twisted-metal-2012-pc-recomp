// "Save a report" on Linux: does it find the files of the player's folder, does it say what the machine is, and does it take out whose it is without tearing the Deck's own names apart? bash tests/linux/report_test.sh [--mutants]
#include "../../launcher/src/report.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#undef printf
using namespace tmx::ui; namespace tmx::ui { void know_somebody(Cleaner& c, const std::string& name); }
static int bad = 0; static void right(bool ok, const char* what) { printf("  %s %s\n", ok ? "right:" : "WRONG:", what); bad += !ok; }
static bool has(const std::string& s, const char* w) { return s.find(w) != s.npos; }
int main(int, char** a) {
    const fs::path H = fs::path(a[1]) / "run/media/deck/MYCARD/TwistedMetal"; fs::create_directories(H / "player"); auto put = [&](const char* f, const std::string& t) { std::ofstream(H / f) << t; };
    setenv("USER", "deck", 1); setenv("LOGNAME", "deck", 1); setenv("HOSTNAME", "annas-deck", 1); setenv("HOME", "/home/deck", 1); setenv("TMX_USER", (H / "player").c_str(), 1); setenv("TMX_LOG", (H / "player/log.txt").c_str(), 1); setenv("GAMESCOPE_WAYLAND_DISPLAY", "gamescope-0", 1);
    put("player/log.txt", "0.1 Twisted Metal, PC port 1.0.0 test 2\n0.2 on a Steam Deck, SteamOS\n0.3 read /home/deck/Documents/letter to Berta.txt\n0.4 from " + (H / "data/game").string() + "\n0.5 card at /run/media/deck/MYCARD/films/x.mp4\n0.6 sound: plays on annas-deck\n0.7 deck deck deck\n");
    put("player/log.before.txt", "0.1 Twisted Metal, PC port 1.0.0 test 2\nthe time before\n"); put("player/settings.ini", "[sound]\ndevice = anna's headphones\n"); put("player/output.txt", "started\n"); put("player/log.txt.spu.bin", "part of the game"); put("player/tape.txt", "tape 1 5\n1 = x\n"); put("player/tape_before.txt", "tape 1 6\n");
    auto v = report_parts(H, H); auto part = [&](const char* n) { for (auto& p : v) if (p.file == n) return p.text; return std::string(); }; std::string all; for (auto& p : v) all += p.text; const std::string log = part("log.txt"), about = part("about.txt");
    right(has(log, "PC port 1.0.0 test 2"), "the log of the game is in it"); right(has(part("log_before.txt"), "the time before"), "the log of the time before"); right(!part("settings.ini").empty() && !part("output.txt").empty(), "the settings, and what the start said"); right(has(part("tape.txt"), "tape 1 5") && has(part("tape_before.txt"), "tape 1 6"), "the tapes, which lie beside the log"); right(!has(all, "part of the game"), "nothing of the game's memory");
    right(has(log, "on a Steam Deck, SteamOS") && has(log, "deck deck deck"), "the Deck keeps its name"); right(!has(all, "annas") && !has(all, "Berta") && !has(all, "MYCARD") && !has(all, "headphones"), "no name of a person, a card or a pair of headphones"); right(has(log, "from <game>/data/game"), "the game's own folder is only called the game");
    right(has(about, "Steam Deck version") && has(about, "processor: ") && has(about, " GB, ") && has(about, "kernel ") && has(about, "shown by: Gaming Mode"), "what the machine is"); right(has(about, "version of the port: 1.0.0 test 2"), "which version it is");
    Cleaner c; know_somebody(c, "Steam Deck User"); know_somebody(c, "Berta Deck"); know_somebody(c, "Anna Maria"); right(c.clean("Steam Deck User") == "Steam Deck User" && c.clean("Berta sits at the Deck") == "<name> sits at the Deck" && c.clean("Anna Maria's") == "<name>'s", "names of several words"); printf("%s", getenv("SHOW") ? about.c_str() : "");
    printf("%s\n", bad ? "NOT RIGHT" : "all right"); fflush(stdout); _Exit(bad != 0);
}
