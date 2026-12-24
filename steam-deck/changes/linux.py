"""The few places in the common sources that Linux needs: python linux.py PROJECT [--write]. Every place must be there exactly once, else nothing is written; a second run changes nothing.
On Windows nothing changes: u64 is the same type there (unsigned long long), 0l is a LONG, and what stands between #ifdef _WIN32 and #else is the old text.
The Linux side itself is runtime/linux (new files, which the Windows build never sees)."""
import sys
from pathlib import Path
P = Path(sys.argv[1])
U = 'using u32 = uint32_t; using u64 = uint64_t; using s32 = int32_t;'; V = 'using u32 = uint32_t; using u64 = unsigned long long; using s32 = int32_t;'
E = [('runtime/include/tmx/ppu.h', 'using u64 = uint64_t;', 'using u64 = unsigned long long;'), ('runtime/include/tmx/ppu.h', 'using s64 = int64_t;', 'using s64 = long long;'),
 ('runtime/src/gpu.h', U, V), ('runtime/src/passes.h', U, V), ('runtime/src/surfaces.cpp', 'using s64 = int64_t;', 'using s64 = long long;'),
 ('runtime/src/player.cpp', 'std::max(r.left, 0l), std::max(r.top, 0l)', 'std::max(r.left, (LONG)0), std::max(r.top, (LONG)0)'),
 ('runtime/src/shaders.cpp', 'static u64 mix(u64 x, u64 y) { u64 high, low', 'static u64 mix(u64 x, u64 y) { unsigned long long high; u64 low'),
 ('runtime/src/surfaces.cpp', 'timeline, &v) == VK_SUCCESS && !never_sent(v)', 'timeline, (uint64_t*)&v) == VK_SUCCESS && !never_sent(v)'), ('runtime/src/surfaces.cpp', 'must(vkGetSemaphoreCounterValue(device.device, timeline, &v), "asking', 'must(vkGetSemaphoreCounterValue(device.device, timeline, (uint64_t*)&v), "asking'), ('runtime/src/surfaces.cpp', 'w.pValues = &n; VkResult r = vkWaitSemaphores', 'w.pValues = (const uint64_t*)&n; VkResult r = vkWaitSemaphores'),
 # sound: the device
 ('runtime/src/audio.cpp', '#include <audioclient.h>\n#include <avrt.h>\n#include <initguid.h>\n#include <mmdeviceapi.h>\n#pragma comment(lib, "avrt.lib")\n#pragma comment(lib, "ole32.lib")\n', '#ifdef _WIN32\n#include <audioclient.h>\n#include <avrt.h>\n#include <initguid.h>\n#include <mmdeviceapi.h>\n#pragma comment(lib, "avrt.lib")\n#pragma comment(lib, "ole32.lib")\n#endif\n'),
 ('runtime/src/audio.cpp', "// ---- the PC's sound device: WASAPI, shared, woken by its events\n", "#ifdef _WIN32\n// ---- the PC's sound device: WASAPI, shared, woken by its events\n"),
 ('runtime/src/audio.cpp', 'at the latest after a second\n}\nstatic bool wanted()', 'at the latest after a second\n}\n#else\n#include "../linux/sound_device.inl"\n#endif\nstatic bool wanted()'),
 ('runtime/src/audio.cpp', 'u32 sound_channels() {\n', '#ifndef _WIN32\nu32 sound_channels() { static const u32 count = [] { u32 n = wanted() ? device_channels() : 0; return n >= 8 ? 8u : n >= 6 ? 6u : 2u; }(); return count; }\n#else\nu32 sound_channels() {\n'),
 ('runtime/src/audio.cpp', "because the caller's use of COM is not ours to set\n}\n", "because the caller's use of COM is not ours to set\n}\n#endif\n"),
 # films: the decoder
 ('runtime/src/video.cpp', '#include <initguid.h>\n#include <mfapi.h>\n#include <mferror.h>\n#include <mftransform.h>\n#include <codecapi.h>\n#include <wmcodecdsp.h>\n#include <wrl/client.h>\n#include <algorithm>\n#pragma comment(lib, "ole32.lib")\n', '#include <algorithm>\n#ifdef _WIN32\n#include <initguid.h>\n#include <mfapi.h>\n#include <mferror.h>\n#include <mftransform.h>\n#include <codecapi.h>\n#include <wmcodecdsp.h>\n#include <wrl/client.h>\n#pragma comment(lib, "ole32.lib")\n#endif\n'),
 ('runtime/src/video.cpp', 'using Microsoft::WRL::ComPtr;\n', '#ifdef _WIN32\nusing Microsoft::WRL::ComPtr;\n#endif\n'),
 ('runtime/src/video.cpp', "// ---- Windows' decoder\n", "#ifdef _WIN32\n// ---- Windows' decoder\n"),
 ('runtime/src/video.cpp', 't->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0); }\n};\n}\n', 't->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0); }\n};\n}\n#else\n#include "../linux/movie_decoder.inl"\n#endif\n'),
 # the menu over the game: pictures in files, memory of the graphics card, numbers
 ('launcher/src/raster.h', 'using u64 = uint64_t;', 'using u64 = unsigned long long;'), ('launcher/src/raster.h', 'using s64 = int64_t;', 'using s64 = long long;'),
 ('launcher/src/raster.cpp', '#include <wincodec.h>\n#pragma comment(lib, "windowscodecs.lib")\n#pragma comment(lib, "ole32.lib")\n', '#ifdef _WIN32\n#include <wincodec.h>\n#pragma comment(lib, "windowscodecs.lib")\n#pragma comment(lib, "ole32.lib")\n#endif\n'),
 ('launcher/src/raster.cpp', "// ---- files, through Windows' own picture codecs\n", "#ifdef _WIN32\n// ---- files, through Windows' own picture codecs\n"),
 ('launcher/src/raster.cpp', '(BYTE*)out.px.data()));\n}\nPicture scaled(', '(BYTE*)out.px.data()));\n}\n#else\n#include "../../runtime/linux/pictures.inl"\n#endif\nPicture scaled('),
 ('launcher/src/pc_settings.cpp', '#include <dxgi.h>\n#pragma comment(lib, "dxgi.lib")\n', '#ifdef _WIN32\n#include <dxgi.h>\n#pragma comment(lib, "dxgi.lib")\n#else\nint tmx_graphics_memory();                                           // runtime/linux/window.cpp\n#endif\n'),
 ('launcher/src/pc_settings.cpp', '        IDXGIFactory1* f = nullptr;', '#ifndef _WIN32\n        p.graphics_memory = tmx_graphics_memory(); return p; }(); return pc;\n#else\n        IDXGIFactory1* f = nullptr;'),
 ('launcher/src/pc_settings.cpp', 'a->Release(); } f->Release(); } return p; }(); return pc;\n}\n', 'a->Release(); } f->Release(); } return p; }(); return pc;\n#endif\n}\n'),
 ('launcher/overlay/connect.cpp', 'std::max(c.bottom, 600L)', 'std::max(c.bottom, (LONG)600)'),
 ('launcher/overlay/overlay.cpp', 'std::max(c.bottom, 600L)', 'std::max(c.bottom, (LONG)600)'),
 ('launcher/shared/ui/overlay/fps_overlay.cpp', '#pragma comment(lib, "dxgi.lib")\n#include <algorithm>', '#ifdef _WIN32\n#pragma comment(lib, "dxgi.lib")\n#endif\n#include <algorithm>'),
 ('launcher/shared/ui/overlay/fps_overlay.cpp', '#include <dxgi1_4.h>\n', '#ifdef _WIN32\n#include <dxgi1_4.h>\n#endif\n'),
 ('launcher/shared/ui/overlay/fps_overlay.cpp', '    nvml_.Unload();\n    for (auto& a : adapters_) {\n      a.adapter->Release();\n    }\n    adapters_.clear();\n  }\n\n  Sample Read() {\n', '#ifndef _WIN32\n  }\n#include "../../../../runtime/linux/sensors.inl"\n#else\n    nvml_.Unload();\n    for (auto& a : adapters_) {\n      a.adapter->Release();\n    }\n    adapters_.clear();\n  }\n\n  Sample Read() {\n'),
 ('launcher/shared/ui/overlay/fps_overlay.cpp', '      s.cpu_watts = watts;\n    }\n    return s;\n  }\n', '      s.cpu_watts = watts;\n    }\n    return s;\n  }\n#endif\n'),
 ('launcher/shared/ui/overlay/fps_overlay.cpp', '  struct Adapter {\n    IDXGIAdapter3* adapter;', '#ifdef _WIN32\n  struct Adapter {\n    IDXGIAdapter3* adapter;'),
 ('launcher/shared/ui/overlay/fps_overlay.cpp', '  HwInfo hwinfo_;\n', '  HwInfo hwinfo_;\n#endif\n'),
 # the game's messages in UTF-16: wchar_t has 4 bytes on Linux
 ('runtime/src/dialogs.cpp', 'std::string narrow16(const std::u16string& s) { int n = WideCharToMultiByte(CP_UTF8, 0, (const wchar_t*)s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr); std::string r(n, 0); WideCharToMultiByte(CP_UTF8, 0, (const wchar_t*)s.data(), (int)s.size(), r.data(), n, nullptr, nullptr); return r; }', 'std::string narrow16(const std::u16string& t) { std::wstring s(t.begin(), t.end()); int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr); std::string r(n, 0); WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), r.data(), n, nullptr, nullptr); return r; }'),
 # the test of the crash report: a failure inside the system's own library
 ('tests/system/failures.cpp', '    if (how == "windows") { auto f = ', '#ifndef _WIN32\n#define SYSTEM_LIBRARY "libc.so.6+"\n    if (how == "windows") { void* (*volatile f)(void*, int, size_t) = memset; f((void*)0x10, 1, 100); }\n#else\n#define SYSTEM_LIBRARY "ntdll.dll+"\n    if (how == "windows") { auto f = '),
 ('tests/system/failures.cpp', '"RtlFillMemory"); f((void*)0x10, 100, 1); }\n', '"RtlFillMemory"); f((void*)0x10, 100, 1); }\n#endif\n'),
 ('tests/system/failures.cpp', '{ "C0000005 at ntdll.dll+", "; came from ntdll.dll+", " < exe+" }', '{ "C0000005 at " SYSTEM_LIBRARY, "; came from " SYSTEM_LIBRARY, " < exe+" }'),
 # failures: how a program is told of them has nothing in common
 ('runtime/src/failure.cpp', '#include "rt.h"\n', '#include "rt.h"\n#ifdef _WIN32                                                          // Linux: runtime/linux/failure.cpp\n'),
 ('runtime/src/failure.cpp', 'void failures_start() { AddVectoredExceptionHandler(1, crash); }\n}\n', 'void failures_start() { AddVectoredExceptionHandler(1, crash); }\n}\n#endif\n')]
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
