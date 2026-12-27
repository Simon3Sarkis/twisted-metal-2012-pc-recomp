#include "skin.h"
#include "art.h"
#include "pointer.h"
#include "resources.h"
#include <algorithm>
#include <cmath>
namespace tmx::ui {
using rex::ui::setup::Skin;
namespace {
constexpr float PAD = 18;                                              // art.cpp: around the sheet, for its shadow and torn rim
void lay(Picture& on, const Picture& p, int x0, int y0, float shown = 1, float light = 1) {      // p over what is there. shown: how much of it, light: brighter or darker
    for (int y = std::max(0, -y0); y < p.height && y + y0 < on.height; y++) { const u32* a = p.row(y); u32* b = on.row(y + y0); for (int x = std::max(0, -x0); x < p.width && x + x0 < on.width; x++) {
        const u32 s = a[x]; const float k = 1 - (s >> 24) / 255.f * shown; u32 r = 0; for (int c = 0; c < 32; c += 8) { const float add = (s >> c & 255) * shown * (c == 24 ? 1 : light); r |= (u32)std::min(255.f, add + (b[x + x0] >> c & 255) * k + .5f) << c; } b[x + x0] = r; } }
}
std::vector<uint32_t> paint_part(Skin::Part part, int w, int h, float s, float top, float bottom, float margin) {
    Picture p(w, h); auto px = [&](float v) { return (int)std::lround(v * s); };
    switch (part) {
    case Skin::kGround: {
        p = paint(Art::backdrop, w, h, s, 1); if (bottom <= top) break; const int x = px(margin - PAD), wide = w - 2 * x, high = px(bottom - top + 2 * PAD); lay(p, paint(Art::panel, wide, high, s, 3), x, px(top - PAD)); break; }
    case Skin::kButton: lay(p, paint(Art::bar_dark, w, h, s, 5), 0, 0); break;
    case Skin::kButtonLit: lay(p, paint(Art::bar_red, w, h, s, 5), 0, 0, 1, .8f); break;
    case Skin::kButtonDown: lay(p, paint(Art::bar_red, w, h, s, 5), 0, 0, 1, .55f); break;
    case Skin::kMain: lay(p, paint(Art::bar_red, w, h, s, 7), 0, 0); break;
    case Skin::kMainLit: lay(p, paint(Art::bar_red, w, h, s, 7), 0, 0, 1, 1.25f); break;
    case Skin::kMainDown: lay(p, paint(Art::bar_red, w, h, s, 7), 0, 0, 1, .7f); break;
    case Skin::kMainOff: lay(p, paint(Art::bar_red, w, h, s, 7), 0, 0, 1, .42f); break;
    case Skin::kTrack: lay(p, paint(Art::field, w, h, s, 9), 0, 0); break;
    case Skin::kBar: lay(p, paint(Art::bar_red, w, h, s * .6f, 11), 0, 0); break;
    }
    return std::move(p.px);
}
}
std::shared_ptr<const Skin> skin_now() {
    static const std::shared_ptr<const Skin> one = [] {
        auto k = std::make_shared<Skin>(); k->reach = 5; k->width = 700; k->margin = 44; k->above = 30; k->below = 30; k->capitals = true; const std::string f = resource(ID_FONT_TITLE); k->font.assign(f.begin(), f.end()); k->font_size = 1.06f;
        k->text = 0xE8E0D6; k->text2 = 0xAEA398; k->off = 0x7A716A; k->head = 0xFCF7F0; k->head2 = 0xC9BEB2; k->link = 0xF0644C; k->line = 0x4A3F39; k->button = 0xE8E0D6; k->main = 0xFFF6EE; k->success = 0x94C25C; k->caution = 0xEDAD3D; k->error = 0xFF7357;
        k->paint = [margin = k->margin](Skin::Part part, int w, int h, float scale, float top, float bottom) { return paint_part(part, w, h, scale, top, bottom, margin); }; return std::shared_ptr<const Skin>(std::move(k)); }(); return one;
}
}
