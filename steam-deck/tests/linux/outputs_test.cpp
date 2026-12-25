// Which sound output on Linux, without a device and without SDL's audio: runtime/linux/sound_devices.inl and sound_device.inl with made-up answers of SDL. The devices come and go, move, refuse to open; looked at is what is open, what the log says and what
// the menu would show. bash tests/linux/outputs_test.sh [--mutants]
#include <SDL3/SDL.h>
#include <cstdarg>
#include <functional>
#include <condition_variable>
#include <algorithm>
#include <array>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "rt.h"
#include "sound.h"
#include "sound_device.h"
#undef printf
#undef vsnprintf
#undef snprintf
using tmx::u32;
namespace fake {
std::mutex m; struct Dev { u32 id; std::string name; int channels; bool opens; }; std::vector<Dev> all; u32 usual = 0, next = 10; struct Open { u32 on; bool follows; SDL_AudioStreamCallback f; int channels; bool runs; }; std::vector<Open*> open_; int opened = 0; std::vector<std::string> said;
const Dev* find(u32 id) { for (auto& d : all) if (d.id == id) return &d; return nullptr; } u32 real(u32 id) { return id == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK ? usual : id; }
u32 plug(const char* n, int c = 2, bool opens = true) { std::lock_guard l(m); all.push_back({ ++next, n, c, opens }); if (!usual) usual = next; return next; }
void pull(u32 id) { std::lock_guard l(m); std::erase_if(all, [&](auto& d) { return d.id == id; }); if (usual == id) usual = all.empty() ? 0 : all[0].id; for (auto* o : open_) if (o->follows) o->on = usual; } void make_usual(u32 id) { std::lock_guard l(m); usual = id; for (auto* o : open_) if (o->follows) o->on = id; }
SDL_AudioDeviceID* list(int* n) { std::lock_guard l(m); auto* p = (SDL_AudioDeviceID*)malloc(4 * all.size() + 4); for (size_t i = 0; i < all.size(); i++) p[i] = all[i].id; *n = (int)all.size(); return p; }
const char* name(SDL_AudioDeviceID id) { std::lock_guard l(m); static thread_local std::string s; auto* d = find(real(id)); if (!d) return nullptr; s = d->name; return s.c_str(); }
bool format(SDL_AudioDeviceID id, SDL_AudioSpec* s, int* n) { std::lock_guard l(m); auto* d = find(real(id)); if (!d) return false; *s = { SDL_AUDIO_F32, d->channels, 48000 }; *n = 512; return true; }
SDL_AudioStream* start(SDL_AudioDeviceID id, const SDL_AudioSpec* s, SDL_AudioStreamCallback f, void*) { std::lock_guard l(m); auto* d = find(real(id)); opened++; if (!d || !d->opens) return nullptr; auto* o = new Open{ d->id, id == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, f, s->channels, false }; open_.push_back(o); return (SDL_AudioStream*)o; }
void end(SDL_AudioStream* s) { std::lock_guard l(m); std::erase(open_, (Open*)s); delete (Open*)s; } SDL_AudioDeviceID device(SDL_AudioStream* s) { std::lock_guard l(m); return ((Open*)s)->on; } bool go(SDL_AudioStream* s) { std::lock_guard l(m); return ((Open*)s)->runs = true; }
std::vector<float> given; bool put(SDL_AudioStream*, const void* p, int n) { given.assign((const float*)p, (const float*)p + n / 4); return true; } bool init(SDL_InitFlags) { return true; } const char* driver() { return "made up"; }
}
#define SDL_GetAudioPlaybackDevices fake::list
#define SDL_GetAudioDeviceName fake::name
#define SDL_GetAudioDeviceFormat fake::format
#define SDL_OpenAudioDeviceStream fake::start
#define SDL_DestroyAudioStream fake::end
#define SDL_GetAudioStreamDevice fake::device
#define SDL_ResumeAudioStreamDevice fake::go
#define SDL_PutAudioStreamData fake::put
#define SDL_InitSubSystem fake::init
#define SDL_GetCurrentAudioDriver fake::driver
#define SDL_GetError() ""
#define SDL_SetHint(...) (void)0
#define SDL_free free
// the few things of the runtime that they need
struct Event_ { std::mutex m; std::condition_variable c; bool on = false; };
#define CreateEventW(...) (HANDLE)new Event_
#define SetEvent(h) [](Event_* e) { { std::lock_guard l(e->m); e->on = true; } e->c.notify_all(); }((Event_*)(h))
#define WaitForSingleObject(h, ms) [](Event_* e, u32 t) { std::unique_lock l(e->m); e->c.wait_for(l, std::chrono::milliseconds(t / 10), [&] { return e->on; }); e->on = false; }((Event_*)(h), ms)      // ten times as fast as in the game
#define SetThreadDescription(...) (void)0
#define GetCurrentThread() 0
namespace tmx::rt { void log(const char* f, ...) { char b[600]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); std::lock_guard l(fake::m); fake::said.push_back(b); } u64 micros() { return 0; } void sound_matrix(u32, u32, float (*)[SOUND_CHANNELS]) {} }
#include "../../runtime/linux/sound_devices.inl"
namespace tmx::rt {
static struct { double level = 0, reserve = 1200; u64 dry = 0; bool waits = false; void patient() { waits = true; } void pull(float* p, u32 n) { for (u32 i = 0; i < n * SOUND_CHANNELS; i++) p[i] = 0.5f; } } bridge; static SoundReport report_{}; static std::mutex report_lock; struct Guard { Guard() { report_lock.lock(); } ~Guard() { report_lock.unlock(); } }; static float loud = 1; static void speak(const float* in, float* out, u32 frames, u32 n, const float (*)[SOUND_CHANNELS]) { for (u32 i = 0; i < frames * n; i++) out[i] = in[i * SOUND_CHANNELS / n] * 0.5f; }      // audio.cpp: night mode, volume, pause; here only "went through it"
#include "../../runtime/linux/sound_device.inl"
}
using namespace tmx::rt; static int bad = 0;
static bool soon(const std::function<bool()>& f, int ms = 700) { for (int i = 0; i < ms / 5; i++) { if (f()) return true; std::this_thread::sleep_for(std::chrono::milliseconds(5)); } return f(); }
static void right(bool ok, const char* what) { printf("  %s %s\n", ok ? "right:" : "WRONG:", what); bad += !ok; }
static bool plays(u32 id, int channels = 0) { std::lock_guard l(fake::m); return fake::open_.size() == 1 && fake::open_[0]->on == id && fake::open_[0]->runs && (!channels || fake::open_[0]->channels == channels); }
static bool said(const char* t) { std::lock_guard l(fake::m); for (auto& s : fake::said) if (s.find(t) != s.npos) return true; return false; } static void quiet() { std::lock_guard l(fake::m); fake::said.clear(); }
int main() {
    setenv("TMX_SOUND_DEVICE", "", 1); std::thread([] { output_main(nullptr); }).detach(); std::this_thread::sleep_for(std::chrono::milliseconds(150)); right(fake::open_.empty() && said("no device"), "without a device: silent, and the log says it"); u32 n = sound_device_changes;
    u32 speaker = fake::plug("Speaker, built in"); right(soon([&] { return plays(speaker, 2); }), "the first device comes: it plays"); right(soon([] { return sound_device_name() == "Speaker, built in"; }), "its name is known"); right(soon([&] { return sound_device_changes != n; }), "the list of the menu is asked for again");
    u32 hdmi = fake::plug("HDMI; [TV]", 6); right(soon([&] { return sound_devices().size() == 2; }) && sound_devices()[1].id == "hdmi   tv" && sound_devices()[1].name == "HDMI; [TV]", "two in the list; settings.ini gets a name without the letters that it cannot hold"); right(plays(speaker), "a new one does not take over by itself");
    sound_device_set("hdmi   tv"); right(soon([&] { return plays(hdmi, 6); }, 60), "chosen: it plays at once, with its six channels"); right(soon([] { return sound_device_name() == "HDMI; [TV]"; }), "and has its name in the menu"); int k = fake::opened; std::this_thread::sleep_for(std::chrono::milliseconds(350)); right(fake::opened == k, "nothing is opened again and again");
    { fake::Open* o = fake::open_[0]; o->f(nullptr, (SDL_AudioStream*)o, 480 * 6 * 4, 480 * 6 * 4); right(fake::given.size() == 480 * 6 && std::all_of(fake::given.begin(), fake::given.end(), [](float x) { return x == 0.25f; }), "what it plays has gone through night mode and volume, in its six channels"); right(bridge.waits && loud == 0, "a longer store, as the Deck needs it; and the new device fades in"); }
    quiet(); fake::pull(hdmi); right(soon([&] { return plays(speaker, 2); }), "unplugged: the usual one goes on"); right(said("is not there"), "the log says so"); hdmi = fake::plug("HDMI; [TV]", 6); right(soon([&] { return plays(hdmi, 6); }), "plugged in again: it is back, under another number");
    sound_device_set("auto"); right(soon([&] { return plays(speaker); }, 60), "back to the system's choice"); u32 head = fake::plug("Headphones"); fake::make_usual(head); right(soon([] { return sound_device_name() == "Headphones"; }) && plays(head), "the system moves on by itself: the menu shows the new name");
    u32 broken = fake::plug("Broken", 2, false); quiet(); sound_device_set("broken"); right(soon([&] { return plays(head) && said("does not open"); }, 90), "one that does not open: the usual one plays, without a gap of a second"); k = fake::opened; std::this_thread::sleep_for(std::chrono::milliseconds(350)); right(fake::opened == k, "it is not tried again and again"); fake::pull(broken);
    std::this_thread::sleep_for(std::chrono::milliseconds(250)); broken = fake::plug("Broken"); right(soon([&] { return plays(broken); }), "plugged in anew: tried again, and now it plays"); u32 a = fake::plug("USB Audio"), b = fake::plug("USB Audio"); auto v = sound_devices(); right(v.size() == 6 && v[4].id == "usb audio" && v[5].id == "usb audio (2)" && v[5].name == "USB Audio (2)", "two with the same name can be told apart");
    sound_device_set("usb audio (2)"); right(soon([&] { return plays(b); }), "the second one plays"); sound_device_set("usb audio"); right(soon([&] { return plays(a); }), "the first one plays"); fake::plug("auto"); right(sound_devices().back().id == "auto (1)", "one that is called like the system's choice gets another name"); right(fake::open_.size() == 1, "never two at the same time");
    printf("%s\n", bad ? "NOT RIGHT" : "all right"); fflush(stdout); _Exit(bad != 0);
}
