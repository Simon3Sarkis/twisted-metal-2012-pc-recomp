// The sound device on Linux, included by audio.cpp: SDL 3 finds PipeWire, PulseAudio or ALSA by itself at run time and moves along when another device becomes the usual one. SDL's thread asks for samples just before they are needed
#include <SDL3/SDL.h>
std::atomic<bool> sound_quiet; static float loud = 1;                  // the menu over the game is open: fades out within 20 ms, and in again
static struct Device { u32 channels = 0, rate = 0; std::vector<std::array<float, SOUND_CHANNELS>> gain; std::vector<float> frames, mixed; } device;
static bool device_format(SDL_AudioSpec& s, int& frames) { static const bool on = SDL_InitSubSystem(SDL_INIT_AUDIO); return on && SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &s, &frames); }
static u32 device_channels() { SDL_AudioSpec s{}; int n = 0; return device_format(s, n) ? (u32)s.channels : 0; }
static void SDLCALL device_asks(void*, SDL_AudioStream* to, int bytes, int) {
    u32 n = device.channels, want = ((u32)std::max(bytes, 0) + n * 4 - 1) / (n * 4); if (!want) return; device.frames.resize(want * SOUND_CHANNELS); device.mixed.resize(want * n); bridge.pull(device.frames.data(), want); float* out = device.mixed.data(); const float* in = device.frames.data();
    for (u32 i = 0; i < want; i++, in += SOUND_CHANNELS, loud = std::clamp(loud + (sound_quiet ? -1.0f : 1.0f) / 960, 0.0f, 1.0f)) for (u32 c = 0; c < n; c++) { float x = 0; for (u32 k = 0; k < SOUND_CHANNELS; k++) x += in[k] * device.gain[c][k]; *out++ = std::clamp(x * loud, -1.0f, 1.0f); }
    SDL_PutAudioStreamData(to, device.mixed.data(), (int)(want * n * 4));
}
static DWORD WINAPI output_main(void*) {
    SetThreadDescription(GetCurrentThread(), L"sound output"); SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512"); SDL_SetHint(SDL_HINT_APP_NAME, "Twisted Metal"); SDL_AudioStream* stream = nullptr; bool told = false;
    for (;; Sleep(1000)) {                                            // without a device: once a second. With one SDL looks after everything
        if (stream) continue; SDL_AudioSpec s{}; int frames = 0; if (!device_format(s, frames)) { if (!told) log("sound: no device (%s)", SDL_GetError()); told = true; continue; }
        u32 n = s.channels >= 1 && s.channels <= 8 ? (u32)s.channels : 2; u32 mask = n == 8 ? 0x63F : n == 6 ? 0x60F : n == 7 ? 0x70F : 0; device.channels = n; device.rate = (u32)s.freq; device.gain.assign(n, {}); sound_matrix(n, mask, (float(*)[SOUND_CHANNELS])device.gain.data());   // SDL's order: six are front, centre, low, side; seven have one behind
        SDL_AudioSpec own{ SDL_AUDIO_F32, (int)n, (int)SOUND_RATE }; stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &own, device_asks, nullptr); if (!stream) { if (!told) log("sound: the device does not open (%s)", SDL_GetError()); told = true; continue; }
        SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(stream), &s, &frames); { Guard g_; report_.device = true; report_.opened++; report_.channels = n; report_.rate = device.rate; report_.period = (u32)frames; report_.queued = (u32)frames; }
        log("sound: %s, %u channels, %u Hz, period %d samples, about %.0f ms from the game's block to the device's end", SDL_GetCurrentAudioDriver(), n, device.rate, frames, (SOUND_BLOCK + SoundBridge::AFTER + 2.0 * frames) * 1000 / SOUND_RATE); SDL_ResumeAudioStreamDevice(stream);
    }
}
