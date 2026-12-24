// The program's start on Linux: main() of the port runs on a thread with the stack that the Windows build gives its first thread
#include "host.h"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <link.h>
#include <sys/mman.h>
int tmx_main(int, char**);
static struct { int n; char** v; } arguments;
// The program's code in pages of 2 MB: more than 100 MB of translated code, of which every thread uses many small pieces, does not fit into the processor's list of 4 KB pages, and every miss there costs time.
// The kernel gives such pages to plain memory only, so the code is copied there and the copy takes its place, at the same addresses. TMX_PAGES=0: not
static void code_in_large_pages() {
    if (const char* e = getenv("TMX_PAGES"); e && !strcmp(e, "0")) return; constexpr size_t BIG = 2 << 20; struct Range { size_t from, to; } code{};
    dl_iterate_phdr([](dl_phdr_info* i, size_t, void* to) { for (int k = 0; k < i->dlpi_phnum; k++) if (auto& p = i->dlpi_phdr[k]; p.p_type == PT_LOAD && p.p_flags & PF_X) *(Range*)to = { i->dlpi_addr + p.p_vaddr, i->dlpi_addr + p.p_vaddr + p.p_filesz }; return 1; }, &code);   // the first one is the program
    size_t from = (code.from + BIG - 1) & ~(BIG - 1), to = code.to & ~(BIG - 1); if (from >= to) return; size_t n = to - from;
    char* all = (char*)mmap(nullptr, n + BIG, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); if (all == MAP_FAILED) return; char* x = (char*)(((size_t)all + BIG - 1) & ~(BIG - 1));
    if (x > all) munmap(all, (size_t)(x - all)); if (size_t rest = BIG - (size_t)(x - all)) munmap(x + n, rest);
    if (madvise(x, n, MADV_HUGEPAGE) || (memcpy(x, (void*)from, n), mprotect(x, n, PROT_READ | PROT_EXEC)) || mremap(x, n, n, MREMAP_MAYMOVE | MREMAP_FIXED, (void*)from) == MAP_FAILED) { fprintf(stderr, "code stays in small pages: %s\n", strerror(errno)); munmap(x, n); }
}
int main(int n, char** v) { code_in_large_pages(); arguments = { n, v }; HANDLE t = CreateThread(nullptr, 64 << 20, [](void*) -> DWORD { return (DWORD)tmx_main(arguments.n, arguments.v); }, nullptr, 0, nullptr); if (!t) { fprintf(stderr, "no thread: %s\n", strerror(errno)); return 5; } WaitForSingleObject(t, INFINITE); DWORD c = 0; GetExitCodeThread(t, &c); fflush(nullptr); _exit((int)c); }
