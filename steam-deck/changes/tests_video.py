"""python tests_video.py PROJECT [--write]     tests/system/video.cpp on Linux too: there the second decoder is the ffmpeg program, which gets the access units as a file. Windows as before"""
import sys
from pathlib import Path
P = Path(sys.argv[1])
E = [
 ('tests/system/video.cpp', "#include <psapi.h>\n#include <initguid.h>\n", "#ifdef _WIN32\n#include <psapi.h>\n#include <initguid.h>\n"),
 ('tests/system/video.cpp', "using Microsoft::WRL::ComPtr; using Bytes = std::vector<u8>;\n", "using Microsoft::WRL::ComPtr;\n#endif\nusing Bytes = std::vector<u8>;\n"),
 ('tests/system/video.cpp', "static std::vector<std::pair<LONGLONG, Bytes>> reference(const std::vector<Bytes>& in) {  // planar output, no low latency, real times\n",
"""#ifndef _WIN32
static std::vector<std::pair<LONGLONG, Bytes>> reference(const std::vector<Bytes>& in) {
    const std::string at = place("movie.h264"), out = place("movie.yuv"); FILE* f = fopen(at.c_str(), "wb"); CHECK(f); for (auto& u : in) fwrite(u.data(), 1, u.size(), f); fclose(f); FILE* run = popen(("ffmpeg -nostdin -loglevel error -y -f h264 -i '" + at + "' -fps_mode passthrough -pix_fmt yuv420p -f rawvideo '" + out + "'").c_str(), "r"); CHECK(run && !pclose(run));
    std::vector<std::pair<LONGLONG, Bytes>> r; f = fopen(out.c_str(), "rb"); CHECK(f); for (Bytes b(1280 * 720 * 3 / 2); f && fread(b.data(), 1, b.size(), f) == b.size();) r.push_back({ (LONGLONG)r.size() * 10000000 / 24, b }); if (f) fclose(f); return r;
}
#else
static std::vector<std::pair<LONGLONG, Bytes>> reference(const std::vector<Bytes>& in) {  // planar output, no low latency, real times
"""),
 ('tests/system/video.cpp', "// ---- the game's side: what its callback at 7ACEC0 does, with a note of everything\n", "#endif\n// ---- the game's side: what its callback at 7ACEC0 does, with a note of everything\n"),
]
text, bad = {}, 0
for f, a, b in E:
    raw = (P / f).read_bytes().decode('utf8') if f not in text else text[f]; nl = '\r\n' if '\r\n' in raw else '\n'; a, b = a.replace('\n', nl), b.replace('\n', nl)
    if raw.count(b) == 1: text[f] = raw; continue
    if raw.count(a) != 1: print('NOT FOUND ONCE', raw.count(a), f, a[:70]); bad += 1; continue
    text[f] = raw.replace(a, b)
if bad: sys.exit('nothing written')
todo = [f for f, t in text.items() if (P / f).read_bytes() != t.encode('utf8')]
if '--write' in sys.argv:
    for f in todo: (P / f).write_bytes(text[f].encode('utf8'))
print(len(todo), 'files', 'written' if '--write' in sys.argv else 'to write', *todo)
