// The mouse turns the camera round the car: how far, and what that does to the camera's place. Only arithmetic; camera.cpp and tests/camera use it.
// A count of the mouse is an angle, at every frame rate, and nothing springs back under the hand. Once the mouse has rested for a while and the car drives, the camera goes smoothly behind it again; while the car stands it stays where it was put.
#pragma once
#include "camera.h"
#include <numbers>
namespace tmx::camera {
constexpr float kCount = 0.05f * std::numbers::pi_v<float> / 180;        // radians for one count at 100 percent: a full turn is 7200 counts, 23 cm at 800 a DPI, as in our other games
constexpr float kLow = -0.35f, kHigh = 1.2f;                              // how far the camera may stand below and above what it looks at, as an angle
constexpr double kRests = 1.5; constexpr float kReturn = 0.45f, kDrives = 20;   // seconds without a move; how long the way back takes (time constant); units a second (a car drives up to about 210)
struct Turn {
    float yaw = 0, pitch = 0; double moved = -99, at = -1;
    void add(float right, float down, double now) { if (!right && !down) return; moved = now; yaw = std::remainder(yaw - right * kCount, 2 * std::numbers::pi_v<float>); pitch = std::clamp(pitch + down * kCount, -2.f, 2.f); }
    void settle(float speed, double now) { const float dt = at < 0 ? 0 : (float)std::clamp(now - at, 0., .1); at = now; if (now - moved < kRests || speed < kDrives) return; const float left = std::exp(-dt / kReturn); yaw *= left; pitch *= left; if (std::fabs(yaw) + std::fabs(pitch) < 0.0005f) yaw = pitch = 0; }
    bool on() const { return yaw || pitch; }
    // middle: of the car. A camera outside turns round it and goes on looking at it; one that sits in or on the car turns its head. Up and down is limited by the angle that comes out, and what is over the limit is forgotten, so the way back begins at once
    void apply(P& eye, P& look, P middle, bool inside) {
        const float c = std::cos(yaw), s = std::sin(yaw); auto turned = [&](P p, P o) { const P d = p - o; return P{ o.x + d.x * c - d.y * s, o.y + d.x * s + d.y * c, p.z }; }; const P o = inside ? eye : middle; eye = turned(eye, o); look = turned(look, o);
        const P d = eye - look; const float flat = std::sqrt(d.x * d.x + d.y * d.y), far_ = std::sqrt(dot(d, d)); if (flat < 0.01f || !pitch) return; const float was = std::atan2(d.z, flat), low = std::min(inside ? -1.2f : kLow, was), high = std::max(kHigh, was), is = std::clamp(was + pitch, low, high); pitch = is - was;
        const P way{ d.x / flat * std::cos(is) * far_, d.y / flat * std::cos(is) * far_, std::sin(is) * far_ }; if (inside) look = eye - way; else eye = look + way;
    }
};
}
