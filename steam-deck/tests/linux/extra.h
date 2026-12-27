// What only the tests ask of Windows (put before each of them with -include)
#pragma once
#include <windows.h>
#include <time.h>
#include <unistd.h>
#include <string>
inline DWORD GetTempPathA(DWORD n, char* p) { const char* t = getenv("TMX_TMP"); return (DWORD)snprintf(p, n, "%s/", t ? t : "/tmp"); }
inline UINT GetTempFileNameA(const char* d, const char* pre, UINT, char* p) { snprintf(p, MAX_PATH, "%s/%sXXXXXX", d, pre); int f = mkstemp(p); if (f < 0) return 0; close(f); return 1; }
inline std::wstring wide_of(const char* p) { std::wstring w((size_t)MultiByteToWideChar(CP_UTF8, 0, p, -1, nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, p, -1, w.data(), (int)w.size()); w.resize(wcslen(w.c_str())); return w; }
// "Another program holds the file": Linux has no such lock. What can really happen here is a file that cannot be read and a folder that cannot be changed (a card that is failing or read-only), so that is what the tests get for a handle that does not share
#include <map>
#include <mutex>
#include <sys/stat.h>
struct HeldFile { std::string file, folder; mode_t a, b; }; inline std::map<HANDLE, HeldFile> held_files; inline std::mutex held_lock;
inline HANDLE file_for_test(const char* p, DWORD a, DWORD s, SECURITY_ATTRIBUTES* x, DWORD how, DWORD f, HANDLE t) {
    HANDLE h = CreateFileW(wide_of(p).c_str(), a, s, x, how, f, t); if (h == INVALID_HANDLE_VALUE || s & FILE_SHARE_DELETE || a != GENERIC_READ) return h; HeldFile k; k.file = p; k.folder = k.file.substr(0, k.file.rfind('/')); if (k.file.find("TROPHIES") == std::string::npos) k.folder = k.folder.substr(0, k.folder.rfind('/'));
    struct stat q; stat(p, &q); k.a = q.st_mode & 07777; stat(k.folder.c_str(), &q); k.b = q.st_mode & 07777; if (!(s & FILE_SHARE_READ)) chmod(p, 0); chmod(k.folder.c_str(), 0555); std::lock_guard l(held_lock); held_files[h] = k; return h;
}
inline HANDLE file_for_test(LPCWSTR p, DWORD a, DWORD s, SECURITY_ATTRIBUTES* x, DWORD how, DWORD f, HANDLE t) { return CreateFileW(p, a, s, x, how, f, t); }
#define CreateFileW file_for_test
#ifndef IO_REPARSE_TAG_SYMLINK
#define IO_REPARSE_TAG_SYMLINK 0xA000000CL
#define IO_REPARSE_TAG_MOUNT_POINT 0xA0000003L
#endif
inline BOOL close_held(HANDLE h) { { std::lock_guard l(held_lock); auto i = held_files.find(h); if (i != held_files.end()) { chmod(i->second.folder.c_str(), i->second.b); chmod(i->second.file.c_str(), i->second.a); held_files.erase(i); } } return CloseHandle(h); }
#define CloseHandle close_held
inline BOOL SetFileAttributesW(const char* p, DWORD a) { return SetFileAttributesW(wide_of(p).c_str(), a); }
inline FILE* _popen(const char* p, const char*) { std::string s = p; std::replace(s.begin(), s.end(), '\\', '/'); return popen(s.c_str(), "re"); }
inline int _pclose(FILE* f) { int r = pclose(f); return r < 0 ? r : r >> 8 & 255; }
#define MAKEWPARAM(a, b) ((WPARAM)(DWORD)MAKELONG(a, b))
#define WA_CLICKACTIVE 2
#define DUPLICATE_SAME_ACCESS 2
#pragma pack(push, 2)
struct BITMAPFILEHEADER { WORD bfType; DWORD bfSize; WORD bfReserved1, bfReserved2; DWORD bfOffBits; };
#pragma pack(pop)
DWORD SuspendThread(HANDLE); DWORD wake_suspended(HANDLE); BOOL DuplicateHandle(HANDLE, HANDLE, HANDLE, HANDLE*, DWORD, BOOL, DWORD);
#define ResumeThread wake_suspended
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
inline FILE* fopen_either(const char* p, const char* how) { std::string s = p; std::replace(s.begin(), s.end(), '\\', '/'); return fopen(s == "nul" ? "/dev/null" : s.c_str(), how); }
#define fopen fopen_either
// video.cpp asks what the process holds
#include <dirent.h>
struct PROCESS_MEMORY_COUNTERS { DWORD cb; SIZE_T WorkingSetSize, PagefileUsage, PrivateUsage; }; using PROCESS_MEMORY_COUNTERS_EX = PROCESS_MEMORY_COUNTERS;
inline BOOL GetProcessHandleCount(HANDLE, DWORD* n) { *n = 0; if (DIR* d = opendir("/proc/self/fd")) { while (readdir(d)) ++*n; closedir(d); } return 1; }
inline BOOL K32GetProcessMemoryInfo(HANDLE, PROCESS_MEMORY_COUNTERS* c, DWORD) { FILE* f = fopen("/proc/self/statm", "r"); unsigned long a = 0, b = 0, s = 0; if (f) { if (fscanf(f, "%lu %lu %lu", &a, &b, &s) != 3) b = s = 0; fclose(f); } c->WorkingSetSize = b * 4096; c->PagefileUsage = c->PrivateUsage = (b - s) * 4096; return 1; }
