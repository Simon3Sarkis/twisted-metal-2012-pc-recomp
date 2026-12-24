#include "sources.h"
#include <algorithm>
#include <cstring>
#include <windows.h>
#include <bcrypt.h>
#include <shlobj.h>
#pragma comment(lib, "bcrypt.lib")
namespace tmx::ui {
const char* const kTitleId = "BCUS98106"; const char *const kSha1Eboot = "cab01190660ca4548e071bfb01e5a658bfd1bd54", *const kSha1Update = "72d1c071a6d1a833c6692a8754cfb1aefefb4afb", *const kSha1Libsre = "c2f5d2dbf1c58eadcc3367dc34b28f80c4251a67", *const kSha1Libspurs = "4a0ac9ab98ce95595f5314f6ed0b426295c97698", *const kSha1Config = "a43574de23fa2ef5fa966f271efb5c3eeb0b9355";
std::string utf8(const fs::path& p) { auto u = p.u8string(); return { u.begin(), u.end() }; }
static bool slurp(const fs::path& p, std::string& o, size_t most = 1 << 20) { HANDLE h = CreateFileW(far_name(p).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false; o.resize(most); DWORD n = 0; bool ok = ReadFile(h, o.data(), (DWORD)most, &n, nullptr); o.resize(n); CloseHandle(h); return ok; }
static uint64_t size_of(const fs::path& p) { std::error_code e; auto n = fs::file_size(far_name(p), e); return e ? 0 : n; }
static bool is_file(const fs::path& p) { std::error_code e; return fs::is_regular_file(far_name(p), e); } static bool is_dir(const fs::path& p) { std::error_code e; return fs::is_directory(far_name(p), e); }
static uint32_t le(const void* p, int n) { uint32_t v = 0; memcpy(&v, p, n); return v; }
std::map<std::string, std::string> read_sfo(const std::string& b) {
    std::map<std::string, std::string> r; if (b.size() < 20 || memcmp(b.data(), "\0PSF", 4)) return r; uint32_t keys = le(&b[8], 4), data = le(&b[12], 4), n = le(&b[16], 4);
    for (uint32_t i = 0; i < n && 20 + 16 * (size_t)i + 16 <= b.size(); i++) { const char* e = &b[20 + 16 * i]; uint64_t k = (uint64_t)keys + le(e, 2), v = (uint64_t)data + le(e + 12, 4), len = le(e + 4, 4); if (k >= b.size() || v + len > b.size()) continue; std::string name(b.c_str() + k, strnlen(&b[k], b.size() - k)); r[name] = le(e + 2, 2) == 0x404 && len == 4 ? std::to_string(le(&b[v], 4)) : std::string(&b[v], strnlen(&b[v], len)); } return r;
}
std::string sha1_of(const fs::path& p, const std::function<bool(uint64_t)>& step, uint64_t without) {
    HANDLE h = CreateFileW(far_name(p).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr); if (h == INVALID_HANDLE_VALUE) return {}; BCRYPT_HASH_HANDLE x = nullptr; if (BCryptCreateHash(BCRYPT_SHA1_ALG_HANDLE, &x, nullptr, 0, nullptr, 0, 0)) { CloseHandle(h); return {}; }
    LARGE_INTEGER size{}; GetFileSizeEx(h, &size); const uint64_t last = without ? std::max<int64_t>(0, size.QuadPart - (int64_t)without) : UINT64_MAX;
    std::vector<uint8_t> b(1 << 20); bool ok = true; uint64_t at = 0; for (;;) { DWORD n = 0; if (!ReadFile(h, b.data(), (DWORD)std::min<uint64_t>(b.size(), last - at), &n, nullptr)) { ok = false; break; } if (!n) break; BCryptHashData(x, b.data(), n, 0); at += n; if (step && !step(at)) { ok = false; break; } } uint8_t d[20]; BCryptFinishHash(x, d, 20, 0); BCryptDestroyHash(x); CloseHandle(h); std::string s; char t[3]; for (uint8_t v : d) { snprintf(t, 3, "%02x", v); s += t; } return ok ? s : std::string();
}
// ---- disc images
Image::~Image() { if (handle) CloseHandle(handle); }
bool Image::raw(uint64_t at, void* to, size_t n) { while (n) { OVERLAPPED o{}; o.Offset = (DWORD)at; o.OffsetHigh = (DWORD)(at >> 32); DWORD got = 0, want = (DWORD)std::min<size_t>(n, 1 << 26); if (!ReadFile(handle, to, want, &got, &o) || !got) return false; at += got; n -= got; to = (char*)to + got; } return true; }
bool Image::folder(uint32_t sector, uint32_t bytes, const std::string& path, int depth) {
    if (depth > 12 || bytes > 64 << 20) return false; std::vector<uint8_t> d(bytes); if (!raw((uint64_t)sector * 2048, d.data(), bytes)) return false;
    for (size_t at = 0; at + 33 < d.size();) {
        uint8_t len = d[at]; if (!len) { at = (at / 2048 + 1) * 2048; continue; } if (len < 34 || at + len > d.size()) return false; const uint8_t* e = &d[at]; at += len; uint32_t where = le(e + 2, 4), size = le(e + 10, 4); uint8_t flags = e[25], n = e[32]; if (33 + n > len) return false; if (n == 1 && e[33] <= 1) continue;
        std::string name((const char*)e + 33, n); if (size_t c = name.find(';'); c != name.npos) name.resize(c); if (!name.empty() && name.back() == '.' && !(flags & 2)) name.pop_back(); std::string full = path + name; if (name.find_first_of("/\\:") != name.npos || name == "..") return false;
        if (flags & 2) { if (head && full != "PS3_GAME") continue; if (!folder(where, size, full + "/", depth + 1)) return false; continue; } if (full.compare(0, 11, "PS3_UPDATE/")) end = std::max(end, (uint64_t)where * 2048 + size); if (!files.empty() && files.back().path == full) { files.back().pieces.push_back({ (uint64_t)where * 2048, size }); files.back().bytes += size; } else files.push_back({ full, size, { { (uint64_t)where * 2048, size } } });
    } return true;
}
bool Image::open(const fs::path& p, bool only_head) {
    files.clear(); head = only_head; end = 0; if (handle) CloseHandle(handle); handle = CreateFileW(far_name(p).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (handle == INVALID_HANDLE_VALUE) { handle = nullptr; error = "The disc image cannot be opened."; return false; }
    uint8_t v[2048]; if (!raw(16 * 2048, v, 2048) || memcmp(v + 1, "CD001", 5) || v[0] != 1) { error = "This file is not a disc image."; return false; } if (!folder(le(v + 156 + 2, 4), le(v + 156 + 10, 4), "", 0)) { error = "The disc image is damaged: its list of files cannot be read."; return false; } return true;
}
const Image::File* Image::find(const std::string& p) const { for (auto& f : files) if (!_stricmp(f.path.c_str(), p.c_str())) return &f; return nullptr; }
bool Image::read(const File& f, uint64_t at, void* to, size_t n) { for (auto& p : f.pieces) { if (at >= p.bytes) { at -= p.bytes; continue; } size_t k = (size_t)std::min<uint64_t>(n, p.bytes - at); if (!raw(p.at + at, to, k)) return false; to = (char*)to + k; n -= k; at = 0; if (!n) return true; } return !n; }
// ---- the disc
static const char kTooLong[] = "The names of the folders above it are too long for Windows. Move it nearer to the beginning of the drive, for example to D:\\Games.";
static std::string which(std::map<std::string, std::string>& s) { return s["TITLE_ID"] + (s["TITLE"].empty() ? "" : " (" + s["TITLE"] + ")"); }
static bool about_disc(std::map<std::string, std::string> s, Found& f) {
    if (s.empty()) { f.message = f.image ? "This disc image is encrypted, so nothing in it can be read. Use a decrypted image, or a folder made from your disc." : "PS3_GAME\\PARAM.SFO cannot be read: the copy is not complete."; return false; } std::string id = s["TITLE_ID"];
    if (id != kTitleId) { f.id = id; bool tm = s["TITLE"].find("Twisted Metal") != std::string::npos || s["TITLE"].find("TWISTED METAL") != std::string::npos; f.message = (tm ? "This is another edition of Twisted Metal: " : "This is another game: ") + which(s) + ". The port is made from the edition for the USA, BCUS98106, and works only with that one."; return false; } f.id = id; return true;
}
static const struct { const char* path; uint64_t bytes; } kSome[] = { { "PS3_GAME/USRDIR/EBOOT.BIN", 16309120 }, { "PS3_GAME/USRDIR/audio/globals/weapons.bnk", 9869579 }, { "PS3_GAME/USRDIR/audio/globals/global.bnk", 3053440 }, { "PS3_GAME/USRDIR/tmxconfig.sdat", 22080 }, { "PS3_GAME/TROPDIR/NPWR00295_00/TROPHY.TRP", 4793392 } };      // files that are always there; every one of the disc's 10,506 is looked at when it is copied
// PS3_DISC.SFB can be read even on an encrypted disc: "BCUS-98106" stands in it
static std::string sfb_id(Image& i) { auto* f = i.find("PS3_DISC.SFB"); std::string b(0x230, 0); if (!f || f->bytes < b.size() || !i.read(*f, 0, b.data(), b.size()) || b.compare(0, 4, ".SFB")) return {}; std::string v(b.c_str() + 0x220, strnlen(b.c_str() + 0x220, 16)); std::erase(v, '-'); return v.size() == 9 ? v : std::string(); }
Found check_disc(const fs::path& p) {
    Found f; std::error_code e; if (p.empty()) return f; if (is_file(p)) {
        auto x = utf8(p.extension()); std::transform(x.begin(), x.end(), x.begin(), ::tolower); if (x == ".sfb" || x == ".sfo" || x == ".bin") { fs::path q = p.parent_path(); for (int i = 0; i < 3 && !q.empty(); i++, q = q.parent_path()) if (is_dir(q / "PS3_GAME")) return check_disc(q); }
        if (x == ".pkg") { f.message = "This is a package, not the disc. Choose the disc image or the folder with PS3_GAME."; return f; } f.image = true; Image i; if (!i.open(p)) { f.message = i.error; return f; } auto* s = i.find("PS3_GAME/PARAM.SFO"); if (!s) { f.message = "This disc image is not a PlayStation 3 disc: it has no PS3_GAME folder."; return f; }
        std::string b((size_t)std::min<uint64_t>(s->bytes, 1 << 16), 0); if (!i.read(*s, 0, b.data(), b.size())) { f.message = "The disc image ends too early: it is not complete."; return f; } if (!about_disc(read_sfo(b), f)) { if (f.id.empty()) f.id = sfb_id(i); return f; } if (size_of(p) < i.end) { f.message = "The disc image ends too early: it is not complete."; return f; }
        for (auto& k : kSome) { auto* q = i.find(k.path); if (!q || q->bytes != k.bytes) { f.message = std::string(k.path) + (q ? " has another size than on the disc" : " is missing") + ": the disc image is damaged or not complete."; return f; } } auto* q = i.find(kSome[0].path); char m[4] = {}; if (!i.read(*q, 0, m, 4) || memcmp(m, "SCE\0", 4)) { f.message = "This disc image is encrypted. Use a decrypted image, or a folder made from your disc."; return f; }
        for (auto& k : i.files) if (k.path.compare(0, 11, "PS3_UPDATE/")) f.bytes += k.bytes; f.at = p; f.ok = true; f.message = "Twisted Metal, US edition (BCUS98106): a disc image."; return f;
    }
    if (!is_dir(p)) { f.message = "This folder is not there any more."; return f; } fs::path r = p; std::string n = utf8(r.filename()); if (is_dir(r / "PS3_GAME")) {} else if (!_stricmp(n.c_str(), "PS3_GAME")) r = r.parent_path(); else if (!_stricmp(n.c_str(), "USRDIR") && !_stricmp(utf8(r.parent_path().filename()).c_str(), "PS3_GAME")) r = r.parent_path().parent_path();
    else { fs::path one; int found = 0; for (auto i = fs::directory_iterator(r, fs::directory_options::skip_permission_denied, e); !e && i != fs::directory_iterator(); i.increment(e)) if (std::error_code w; i->is_directory(w) && is_dir(i->path() / "PS3_GAME")) { std::string b; slurp(i->path() / "PS3_GAME/PARAM.SFO", b); if (read_sfo(b)["TITLE_ID"] == kTitleId) one = i->path(), found++; } if (found != 1) { f.message = is_file(r / "PARAM.SFO") && is_dir(r / "USRDIR") ? "This is an installed update or game, not a copy of the disc. Choose the folder that holds PS3_GAME." : "There is no PS3_GAME folder in it. Choose the folder that a copy of the disc was made into."; return f; } r = one; }
    std::string b; if (!slurp(r / "PS3_GAME/PARAM.SFO", b)) b.clear(); if (!about_disc(read_sfo(b), f)) return f; if (too_long(r, kLongestInDisc)) { f.message = kTooLong; return f; } for (auto& k : kSome) if (uint64_t s = size_of(r / k.path); s != k.bytes) { f.message = std::string(k.path) + (is_file(r / k.path) ? " has another size than on the disc" : " is missing") + ": the copy is damaged or not complete. Copy the disc again."; return f; }
    f.at = r; f.ok = true; f.message = "Twisted Metal, US edition (BCUS98106): a folder."; return f;
}
// ---- the update, installed (a folder with PARAM.SFO) or still in its packages (packages.cpp)
static bool ends_in(const fs::path& p, const char* x) { return !_stricmp(utf8(p.extension()).c_str(), x); }
static std::string listed(const std::vector<std::string>& v) { std::string s; for (size_t i = 0; i < v.size(); i++) s += (!i ? "" : i + 1 < v.size() ? ", " : " and ") + short_version(v[i]); return s; }
static Found check_packages(const fs::path& p) {                      // empty message: there are none of ours
    Found f; auto all = packages_in(p); Steps s = steps_of(all); if (s.use.empty()) { if (!all.empty()) f.id = all[0].title, f.message = all[0].title == kTitleId ? "The packages here are not the update of the game." : all.size() > 1 ? "The packages here belong to other games, for example " + all[0].title + "." : "The package here belongs to another game: " + all[0].title + "."; return f; } f.id = kTitleId;
    if (!s.cut.empty()) f.message = s.cut; else if (!s.missing.empty()) f.message = "The update is not complete: " + listed(s.missing) + (s.missing.size() > 1 ? " are missing. " : " is missing. ") + "All five packages are needed, one after the other: 1.01, 1.02, 1.04, 1.05 and 1.06."; else { f.ok = true; f.at = p; f.packages = s.use; for (auto& x : s.use) f.bytes += x.bytes; f.message = "Version 1.06, in its five packages. Your RPCS3 unpacks them during the installation."; } return f;
}
Found check_update(const fs::path& p) {
    Found f; if (p.empty()) return f; if (is_file(p)) { Package k; if (!ends_in(p, ".pkg")) return check_update(p.parent_path()); if (!read_package(p, k)) { f.message = utf8(p.filename()) + " is not a package of the PlayStation 3, or it is damaged."; return f; } if (k.title != kTitleId) { f.id = k.title; f.message = "This package belongs to another game: " + k.title + "."; return f; } return check_update(p.parent_path()); }
    std::vector<fs::path> places{ p, p / kTitleId, p / "game" / kTitleId, p / "dev_hdd0/game" / kTitleId }; if (is_file(p / "rpcs3.exe")) places.push_back(rpcs3_drive(p / "rpcs3.exe", "/dev_hdd0/") / "game" / kTitleId); if (!_stricmp(utf8(p.filename()).c_str(), "USRDIR")) places.push_back(p.parent_path()); Found wrong;
    for (auto& d : places) {
        std::string b; if (!slurp(d / "PARAM.SFO", b)) continue; auto s = read_sfo(b); if (s["TITLE_ID"] != kTitleId) { if (d == p && wrong.message.empty()) { wrong.id = s["TITLE_ID"]; wrong.message = "This belongs to another game: " + which(s) + "."; } continue; } f.id = kTitleId; if (s["APP_VER"] != "01.06") { f.message = "This is version " + short_version(s["APP_VER"]) + ". The port needs 1.06, the last update."; f.help = "Let RPCS3 install it (right click on the game, Check for Game Updates)."; wrong = f; f = {}; continue; }
        if (!is_file(d / "USRDIR/EBOOT.BIN") || !is_file(d / "USRDIR/globals/globals.psarc") || size_of(d / "USRDIR/globals/globals.psarc") != 18315335) { f.message = "Update 1.06 is not complete: files are missing in USRDIR. Install it again."; wrong = f; f = {}; continue; }
        std::error_code e, x; for (auto i = fs::recursive_directory_iterator(d, fs::directory_options::skip_permission_denied, e); !e && i != fs::recursive_directory_iterator(); i.increment(e)) if (i->is_regular_file(x)) f.bytes += i->file_size(x); if (e) { f = {}; f.id = kTitleId; f.message = "Update 1.06 cannot be read to the end. Is it on a drive that was taken away?"; return f; } f.at = d; f.ok = true; f.message = "Version 1.06, installed."; return f;
    }
    f = check_packages(p); if (f.ok || wrong.message.empty()) { if (f.message.empty()) f.message = "Update 1.06 of BCUS98106 is not in this folder. Choose RPCS3's folder, or the folder BCUS98106 in dev_hdd0\\game."; return f; } return wrong;
}
// ---- what decrypts
const char* rpcs3_help(bool there) {
    return there ? "The port takes two libraries from the system software. It is free and is installed only once: get version 4.92 from playstation.com, then in RPCS3 choose File, Install Firmware."
                 : "Your copy of the game is encrypted, and this port has no keys. RPCS3 decrypts it on your PC, only once. It is free: get it from rpcs3.net, then install the PS3 system software 4.92 in it (free from playstation.com; in RPCS3: File, Install Firmware).";
}
fs::path rpcs3_drive(const fs::path& exe, const char* device) {       // RPCS3 keeps it in config/vfs.yml, "$(EmulatorDir)" is its own folder
    fs::path root = exe.parent_path(); std::string name(device + 1, strlen(device) - 2), t; if (!slurp(root / "config/vfs.yml", t)) slurp(root / "vfs.yml", t); std::string key = std::string(device) + ":"; size_t a = t.find("\n" + key); if (a != t.npos) a++; else if (!t.compare(0, key.size(), key)) a = 0; if (a == t.npos) return root / name;
    size_t b = t.find('\n', a); std::string v = t.substr(a + key.size(), b == t.npos ? b : b - a - key.size()); auto trim = [&](const char* s) { size_t x = v.find_first_not_of(s), y = v.find_last_not_of(s); v = x == v.npos ? "" : v.substr(x, y - x + 1); }; trim(" \t\r"); trim("\"'"); const std::string own = "$(EmulatorDir)"; if (size_t i = v.find(own); i != v.npos) return root / fs::u8path(v.substr(i + own.size())); return v.empty() ? root / name : fs::u8path(v);
}
fs::path rpcs3_game(const fs::path& exe) {                            // lines of games.yml: "BCUS98106: D:/Games/Twisted Metal/"
    std::string t, key = std::string(kTitleId) + ":"; for (const char* n : { "config/games.yml", "games.yml" }) if (slurp(exe.parent_path() / n, t)) break; for (size_t a = 0; a < t.size();) { size_t b = std::min(t.find('\n', a), t.size()); std::string l = t.substr(a, b - a); a = b + 1; if (l.compare(0, key.size(), key)) continue; l.erase(0, key.size()); size_t x = l.find_first_not_of(" \t\"'"), y = l.find_last_not_of(" \t\r\"'"); if (x == l.npos) return {}; fs::path at = fs::u8path(l.substr(x, y - x + 1)).lexically_normal(); return at.has_filename() || at == at.root_path() ? at : at.parent_path(); } return {};
}
fs::path find_rpcs3(const std::vector<fs::path>& beside) {
    fs::path any; auto look = [&](const fs::path& d) -> fs::path { fs::path x = d / "rpcs3.exe"; if (!is_file(x)) return {}; if (check_decryption(x, nullptr).ok) return x; if (any.empty()) any = x; return {}; };      // one with the right system software is preferred
    for (fs::path p : beside) for (int i = 0; i < 6 && !p.empty(); i++) { if (auto r = look(p); !r.empty()) return r; for (const char* n : { "rpcs3", "RPCS3" }) if (auto r = look(p / n); !r.empty()) return r; if (p == p.root_path()) break; p = p.parent_path(); }
    if (getenv("TMX_LOOK_ONLY_HERE")) return any;                     // tests: not what else is on this PC
    std::vector<fs::path> places; auto known = [&](REFKNOWNFOLDERID id) { PWSTR w = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &w))) places.push_back(w); CoTaskMemFree(w); }; known(FOLDERID_Desktop); known(FOLDERID_Documents); known(FOLDERID_Downloads); known(FOLDERID_ProgramFiles); known(FOLDERID_LocalAppData); known(FOLDERID_Profile); wchar_t d[] = L"A:\\"; DWORD drives = GetLogicalDrives(); for (int i = 0; i < 26; i++) { d[0] = L'A' + i; if (drives >> i & 1 && GetDriveTypeW(d) == DRIVE_FIXED) places.push_back(d); }
    std::error_code e; for (auto& p : places) for (const char* n : { "", "rpcs3", "Emulators", "Emulators/rpcs3", "Emulator", "Emulator/rpcs3", "Emulation/rpcs3", "Games/rpcs3" }) if (auto r = look(p / n); !r.empty()) return r;
    for (auto& p : places) for (auto i = fs::directory_iterator(p, fs::directory_options::skip_permission_denied, e); !e && i != fs::directory_iterator(); i.increment(e)) if (std::error_code w; utf8(i->path().filename()).size() < 80 && !_strnicmp(utf8(i->path().filename()).c_str(), "rpcs3", 5) && i->is_directory(w)) if (auto r = look(i->path()); !r.empty()) return r; 
    return any;
}
Found check_decryption(const fs::path& p, Decrypted* out) {
    Found f; if (p.empty()) return f; Decrypted d; fs::path dir = is_file(p) ? p.parent_path() : p, exe = is_file(p) && !_stricmp(utf8(p.filename()).c_str(), "rpcs3.exe") ? p : is_dir(p) && is_file(p / "rpcs3.exe") ? p / "rpcs3.exe" : fs::path();
    if (!exe.empty()) {
        d.rpcs3 = exe; d.firmware = rpcs3_drive(exe, "/dev_flash/"); std::string v; if (!is_file(d.firmware / "sys/external/libsre.sprx") || !is_file(d.firmware / "sys/external/libspurs_jq.sprx")) { f.at = exe; f.message = "RPCS3 has no PS3 system software yet."; f.help = rpcs3_help(true); return f; }
        slurp(d.firmware / "vsh/etc/version.txt", v); size_t a = v.find("release:"); v = a == v.npos ? "" : v.substr(a + 8, 5); if (v != "04.92") { f.message = "RPCS3 has PS3 system software " + (v.size() < 5 ? std::string("of an unknown version") : v.substr(v[0] == '0')) + ". The port needs 4.92."; f.at = exe; f.help = rpcs3_help(true); return f; }
        f.at = exe; f.ok = true; f.message = "It decrypts the game's program, once. Nothing in it is changed."; if (out) *out = d; return f;
    }
    auto pick = [&](std::initializer_list<const char*> names, const char* sha, fs::path& to, const char* what) { for (const char* n : names) if (is_file(dir / n)) { std::string s = sha1_of(dir / n); if (s == sha) { to = dir / n; return true; } f.message = std::string(n) + (s.empty() ? " cannot be read." : std::string(" is not the decrypted ") + what + " this port needs."); return false; } f.message = std::string(*names.begin()) + " is missing in this folder. Choose rpcs3.exe, or a folder with EBOOT.elf, libsre.prx, libspurs_jq.prx and tmxconfig.sdat.unedat."; return false; };
    if (!pick({ "EBOOT.elf", "EBOOT.ELF" }, kSha1Eboot, d.eboot, "program of version 1.06") || !pick({ "libsre.prx" }, kSha1Libsre, d.libsre, "library of system software 4.92") || !pick({ "libspurs_jq.prx" }, kSha1Libspurs, d.libspurs, "library of system software 4.92") || !pick({ "tmxconfig.sdat.unedat", "tmxconfig.sdat.edat" }, kSha1Config, d.config, "file from the disc")) return f;
    f.at = dir; f.ok = true; f.message = "The files are decrypted already."; if (out) *out = d; return f;
}
}
