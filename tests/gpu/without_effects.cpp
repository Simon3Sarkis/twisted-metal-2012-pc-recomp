// The test of rsx.cpp has no surfaces of its own, so the picture effects (post_game.cpp) stay out of it: every copy goes the ordinary way. They have their own tests: effects_a.py, effects_b.py
#include "post_game.h"
namespace tmx::rt::gpu { bool post_copy(const Blit&) { return false; } void post_stop() {} }
