// The true names of the files on the disc (disc_names.txt), and what to do where another program has changed them.
// An image that a PC program makes out of a folder has two lists of names: the first one cut (31 letters, sometimes capitals, a number at the end), the true ones only in the second (Joliet, cut at 64). Up to 1.0.3 only the first was read:
// 9,676 of the 10,506 names can be hit, all of the long ones are, and the game does not find these sounds and voices (GitHub issue 3 shows it: 103 files "not there").
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>
namespace tmx::ui {
struct DiscFile { std::string path; uint64_t bytes = 0; uint32_t sum = 0; bool summed = false; };      // sum: CRC-32 of its first and its last 64 KB; only where another file of its folder has the same length
const std::vector<DiscFile>& disc_files();                              // every file of the disc but the system software's
uint32_t ends_sum(const void* first, size_t a, const void* last, size_t b);
// have: path and length of what is there. sum(i): ends_sum of the i-th, only asked where names and length leave a choice. Gives what has another name than on the disc: which one, and the true name. absent: what is not there under any name
std::vector<std::pair<size_t, std::string>> true_names(const std::vector<DiscFile>& have, const std::function<uint32_t(size_t)>& sum, std::vector<const DiscFile*>* absent = nullptr);
}
