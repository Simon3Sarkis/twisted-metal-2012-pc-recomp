// The first half of the picture effects on the graphics card: light and smoke (14), blur by distance (17), motion blur (24), smoke, exposure and bright part (13), edges; and all passes in their order. See passes.h; each shader says what it does.
#include "passes.h"
#include "post_a_shaders.h"
namespace tmx::rt::gpu::post {
#define CODE(n) std::span<const u32>(k_post_##n##_comp)
std::span<const std::span<const u32>> codes_a() { static const std::span<const u32> all[] = { CODE(light), CODE(soft_down), CODE(soft_blur), CODE(soft_mix), CODE(tiles), CODE(motion), CODE(tone), CODE(bright), CODE(marks), CODE(edges_find), CODE(edges_blend), CODE(smooth_find), CODE(smooth) }; return all; }
// The picture a pass starts from when the ones before it are switched off
static Pic soft(const Options& o) { return o.distance_blur ? SOFT : LIGHT; }
static Pic moved(const Options& o) { return o.motion_blur ? MOVED : soft(o); }
void light_and_smoke(Frame& f) { run(f, CODE(light), { COLOUR, SUN, DEPTH, OCCLUSION, SMOKE }, { LIGHT, HAZE }); stamp(f, "light, smoke"); }
void distance_blur(Frame& f) {
    run(f, CODE(soft_down), { LIGHT, VELOCITY }, { A0 }); run(f, CODE(soft_blur), { A0 }, { A1 }, Push(1.0f, 0.0f, 0.0f)); run(f, CODE(soft_blur), { A1 }, { A2 }, Push(0.0f, 1.0f, 1.0f)); run(f, CODE(soft_mix), { LIGHT, VELOCITY, A2 }, { SOFT }); stamp(f, "distance blur");
}
void motion_blur(Frame& f) {
    if (f.block.size.z == 1) { const u32 across = ((u32)f.block.size.x + 63) / 64; run(f, CODE(tiles), { VELOCITY, A3 }, { A5 }, across, (u32)f.block.size.y, Push(0)); run(f, CODE(tiles), { VELOCITY, A5 }, { A3 }, across, ((u32)f.block.size.y + 87) / 88, Push(1)); } run(f, CODE(motion), { soft(f.options), VELOCITY, A3 }, { MOVED }); stamp(f, "motion blur");
}
void tone(Frame& f) { run(f, CODE(tone), { moved(f.options), HAZE }, { TONED }); run(f, CODE(bright), { moved(f.options), HAZE }, { BRIGHT }, Push(), false); stamp(f, "exposure, bright part"); }
// The columns first, then the rows, both with the marks of the picture as it was
void edges(Frame& f) {
    if (f.options.edges == 2) { run(f, CODE(smooth_find), { FINAL }, { A3 }); run(f, CODE(smooth), { FINAL, A3 }, { SMOOTH }); stamp(f, "edges"); return; }
    run(f, CODE(marks), { FINAL }, { A3 }); for (s32 rows = 0; rows < 2; rows++) { run(f, CODE(edges_find), { A3 }, { A5 }, Push(rows)); run(f, CODE(edges_blend), { rows ? A4 : FINAL, A5 }, { rows ? SMOOTH : A4 }, Push(rows)); } stamp(f, "edges");
}
// Everything in the game's order; what is switched off is left out
Pic all(Frame& f) {
    const Options& o = f.options; half_depth(f); occlusion(f); light_and_smoke(f); if (o.distance_blur || o.motion_blur) velocity(f); if (o.distance_blur) distance_blur(f); if (o.motion_blur) motion_blur(f); tone(f); glow(f); final_colours(f);
    if (!o.edges) return FINAL; edges(f); return SMOOTH;
}
}
