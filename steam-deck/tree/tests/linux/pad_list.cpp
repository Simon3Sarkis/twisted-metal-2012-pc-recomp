// What SDL offers of every controller: buttons, sticks, triggers, motion, vibration, and what they say now. pad_list [SECONDS]: then every change for so long
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
int main(int n, char** a) {
    if (!SDL_Init(SDL_INIT_GAMEPAD)) return printf("SDL: %s\n", SDL_GetError()), 1; int count = 0; for (int i = 0; i < 20; i++) { SDL_PumpEvents(); SDL_Delay(50); } SDL_JoystickID* all = SDL_GetGamepads(&count); printf("%d controllers\n", count); SDL_Gamepad* g[8]{};
    for (int i = 0; i < count && i < 8; i++) {
        g[i] = SDL_OpenGamepad(all[i]); if (!g[i]) { printf("%d cannot be opened: %s\n", i, SDL_GetError()); continue; } int have = 0, lack = 0; char* m = SDL_GetGamepadMapping(g[i]);
        printf("%d: %s, %04X:%04X, type %s, connected by %d\n  mapping %s\n  buttons:", i, SDL_GetGamepadName(g[i]), SDL_GetGamepadVendor(g[i]), SDL_GetGamepadProduct(g[i]), SDL_GetGamepadStringForType(SDL_GetGamepadType(g[i])), (int)SDL_GetGamepadConnectionState(g[i]), m ? m : "none");
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++) if (SDL_GamepadHasButton(g[i], (SDL_GamepadButton)b)) { printf(" %s%s", SDL_GetGamepadStringForButton((SDL_GamepadButton)b), SDL_GetGamepadButton(g[i], (SDL_GamepadButton)b) ? "(PRESSED)" : ""); have++; } else lack++;
        printf(" (%d, %d not there)\n  axes:", have, lack); for (int x = 0; x < SDL_GAMEPAD_AXIS_COUNT; x++) if (SDL_GamepadHasAxis(g[i], (SDL_GamepadAxis)x)) printf(" %s %d", SDL_GetGamepadStringForAxis((SDL_GamepadAxis)x), SDL_GetGamepadAxis(g[i], (SDL_GamepadAxis)x));
        SDL_PropertiesID p = SDL_GetGamepadProperties(g[i]); printf("\n  gyroscope %d, acceleration %d, vibration %d, touchpads %d\n", SDL_GamepadHasSensor(g[i], SDL_SENSOR_GYRO), SDL_GamepadHasSensor(g[i], SDL_SENSOR_ACCEL), SDL_GetBooleanProperty(p, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false), SDL_GetNumGamepadTouchpads(g[i]));
    }
    fflush(stdout); if (n > 1) for (Uint64 end = SDL_GetTicks() + (Uint64)atoi(a[1]) * 1000; SDL_GetTicks() < end;) { SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) printf("pressed %s\n", SDL_GetGamepadStringForButton((SDL_GamepadButton)e.gbutton.button)); else if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && abs(e.gaxis.value) > 16000) printf("%s %d\n", SDL_GetGamepadStringForAxis((SDL_GamepadAxis)e.gaxis.axis), e.gaxis.value); SDL_Delay(5); }
    SDL_free(all); SDL_Quit(); return 0;
}
