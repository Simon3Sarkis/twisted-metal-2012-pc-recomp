// Known damage of copies of the disc (files.cpp, kDamage): only a file that is damaged in exactly this way is mended, for every way to read it, at every edge. The files here are empty but for the place in question.
#include "test.h"
#include <winioctl.h>
#include <filesystem>
static const u8 kWrong[16] = { 0x42, 0xC3, 0xBE, 0x7C, 0x33, 0xBE, 0x24, 0xB2, 0x77, 0x33, 0x26, 0xA0, 0x85, 0xC5, 0xD0, 0x58 }, kRight[16] = { 0x5E, 0xB4, 0x39, 0xBA, 0x5C, 0x00, 0x2B, 0x47, 0x4C, 0x97, 0x4B, 0xB9, 0xAF, 0x10, 0xE4, 0x22 }; static const u64 kAt = 0x854DFE0;
static void make(const std::string& name, const u8* b) {
    HANDLE h = CreateFileA(name.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n; CHECK(h != INVALID_HANDLE_VALUE); DeviceIoControl(h, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &n, nullptr); std::vector<u8> d(48, 0x11); memcpy(&d[16], b, 16); LARGE_INTEGER x; x.QuadPart = (s64)kAt - 16; SetFilePointerEx(h, x, nullptr, FILE_BEGIN); CHECK(WriteFile(h, d.data(), 48, &n, nullptr) && n == 48); CloseHandle(h);
}
static void t_damage(Ppu& c) {
    std::string old = paths.disc, dir = place("damage/PS3_GAME/USRDIR/levels"); std::filesystem::create_directories(dir); std::filesystem::create_directories(place("damage/PS3_GAME/USRDIR/mplevels")); paths.disc = dir.substr(0, dir.find("/PS3_GAME")); std::string there = dir + "/park.psarc", other = dir.substr(0, dir.size() - 6) + "mplevels/park.psarc"; u32 fd = mem(4), n = mem(8), b = mem(256), name = str("/dev_bdvd/PS3_GAME/USRDIR/levels/park.psarc");
    auto reads = [&](u32 file, const u8* want, const char* what) {
        CHECK(!L(cellFsOpen, file, 0, fd, 0, 0)); bool fine = true; std::vector<u8> all(48, 0x11); memcpy(&all[16], want, 16);
        for (u32 from = 0; from < 48; from++) for (u32 len : { 1u, 5u, 16u, 48u - from }) { u32 z = std::min(len, 48 - from); for (int way = 0; way < 2; way++) { memset(g + b, 0xEE, 64); if (way) CHECK(!L(cellFsReadWithOffset, rd(fd), kAt - 16 + from, b, z, n)); else { CHECK(!L(cellFsLseek, rd(fd), kAt - 16 + from, 0, n)); CHECK(!L(cellFsRead, rd(fd), b, z, n)); } fine &= ld64(g + n) == z && !memcmp(g + b, &all[from], z) && g[b + z] == 0xEE; } }
        if (!fine) printf("  %s\n", what); CHECK(fine); L(cellFsClose, rd(fd)); };
    make(there, kWrong); reads(name, kRight, "a damaged file"); make(there, kRight); reads(name, kRight, "a whole file"); u8 else_[16]; memcpy(else_, kWrong, 16); else_[7] ^= 1; make(there, else_); reads(name, else_, "a file with other bytes there"); make(other, kWrong); reads(str("/dev_bdvd/PS3_GAME/USRDIR/mplevels/park.psarc"), kWrong, "another file");
    DeleteFileA(there.c_str()); if (HANDLE h = CreateFileA(there.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); h != INVALID_HANDLE_VALUE) CloseHandle(h); CHECK(!L(cellFsOpen, name, 0, fd, 0, 0)); CHECK(!L(cellFsRead, rd(fd), b, 16, n) && ld64(g + n) == 0); L(cellFsClose, rd(fd)); DeleteFileA(there.c_str()); DeleteFileA(other.c_str()); paths.disc = old;     // too short: nothing is there to mend
}
static Test tests[] = { { "damage", t_damage } };
