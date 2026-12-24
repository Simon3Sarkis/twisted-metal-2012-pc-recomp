// PC SETTINGS and EXIT GAME in the game's pause menu, which stops the match as always. The menu is a window with tabs over a form of rows. For each page object of the game two more tabs, one form and
// lines of text under it are made of the game's own parts, in a store of their own that is used again when the game makes the page anew. The rows only show what the book says: while this form is open the
// game's tabs do not hear the buttons, this file does. All addresses belong to version 1.06; game_menus.cpp compares them first.
#include "menu_inner.h"
#include "menu_texts.h"
namespace tmx::rt::menus::inner {
using std::string;
namespace {
constexpr int kTabs = 172, kBox = 128, kRows = 12, kHints = 2, kLetters = 80, kLong = 160, kMostTabs = 24; struct Row { u32 row, label, value; bool bare; };        // bare: nothing to choose, so no << and >>
struct Pause { u32 page = 0, tabs = 0, table = 0, store = 0, lists = 0, texts = 0, form = 0, box = 0, hints[kHints]{}, hint_text[kHints]{}; Row rows[kRows]{}; int first_tab = 0, top = 0, count = -1, room = kRows, showing = -1, x = 0, y = 0, w = 0, row_height = 0, title_height = 0, arrow = 0; bool open = false; } pauses[12];
int next_one; double click_used = -10, deaf_until = -10; u32 names[2], empty;
void put(u32 at, const string& s, int letters) { auto v = big(s); size_t n = std::min(v.size() - 18, (size_t)(letters - 1) * 2); memset(g + at, 0, (size_t)letters * 2); memcpy(g + at, v.data(), n); }
void words_of(u32 widget, u32 text) { st32(g + widget + 28, 0); st32(g + widget + 36, text); st16(g + widget + 32, 0xFFFF); }
std::vector<string> wrapped(const string& s, size_t width, size_t lines) { std::vector<string> v; string l; for (size_t a = 0; a < s.size();) { size_t e = std::min(s.find(' ', a), s.size()); string w = s.substr(a, e - a); a = e + 1; if (w.empty()) continue; if (!l.empty() && letters(l) + 1 + letters(w) > width && v.size() + 1 < lines) { v.push_back(l); l.clear(); } l += (l.empty() ? "" : " ") + w; } v.push_back(l); return v; }
Pause* of(u32 p) { u32 t = rd(p + kTabs); for (auto& s : pauses) if (s.page == p && s.tabs == t && t && rd(t + 16) == s.table) return &s; return nullptr; }
int tab_now(const Pause& s) { return (s8)ld8(g + s.tabs + 74); }
u32 row_table;                                                        // the game lays its lines out again at any time and then gives << and >> their boxes back (+96: their width). Ours have a table of their own for that
NATIVE(row_layout) { u32 row = (u32)c.r[3]; g_code[(0x5FE380 - g_code_begin) / 4](c, m); for (auto& s : pauses) for (auto& r : s.rows) if (r.row == row && r.bare) st16(g + row + 96, 0); return c.r[3]; }
Pause* make(Ppu& c, u32 p) {                                          // as the game makes them (f_4DF264, f_5D35FC)
    if (Pause* s = of(p)) return s; u32 tabs = rd(p + kTabs), list = tabs ? rd(tabs + 8) : 0, whole = rd(p + kBox); if (!list || !whole) return nullptr; int n = ld8(g + list + 32); if (n < 1 || n + 2 > kMostTabs) return nullptr;
    Pause* s = nullptr; for (auto& x : pauses) if (x.page == p) s = &x; if (!s) { s = &pauses[next_one]; next_one = (next_one + 1) % (int)std::size(pauses); }
    constexpr u32 kTexts = 2 * (kLetters + kHints * kLong + kRows * 2 * kLetters); Pause fresh; fresh.store = s->store ? s->store : stack_of(0x8000, "pause menu"); fresh.lists = s->lists ? s->lists : library_memory.take(kMostTabs * (12 + 4 + 4) + 64, 16); fresh.texts = s->texts ? s->texts : library_memory.take(kTexts, 16); *s = fresh; if (!s->store || !s->lists || !s->texts) return nullptr;
    st32(g + s->store + 4, rd(s->store)); st32(g + s->store + 8, rd(s->store)); memset(g + s->texts, 0, kTexts); u32 at = s->texts + 2 * kLetters; for (auto& h : s->hint_text) { h = at; at += 2 * kLong; } for (auto& r : s->rows) { r.label = at; at += 2 * kLetters; r.value = at; at += 2 * kLetters; }
    if (!empty) { empty = library_memory.take(16, 16); memset(g + empty, 0, 16); for (int i = 0; i < 2; i++) { names[i] = library_memory.take(64, 16); put(names[i], tr(i ? "Exit Game" : "PC Settings"), 32); } }
    u32 f = make_factory(s->lists + kMostTabs * 20 + 16, s->store, rd(p + 12), rd(p + 72)), note = plain("menus"); auto memory = [&](u32 size) { return (u32)run(c, 0x4ED728, { s->store, size, 16, note, 1 }); };
    u32 widgets[2][2]; for (auto& w : widgets) { w[0] = memory(44); w[1] = memory(44); if (!w[0] || !w[1]) return nullptr; run(c, 0x5F9914, { w[0] }); run(c, 0x5CE164, { w[0], 32, 1 }); run(c, 0x5CE164, { w[0], 128, 1 }); run(c, 0x601C54, { w[1], 0, 0, 0, 0 }); }
    s->form = (u32)run(c, 0x5E93F8, { f, kRows }); if (!s->form) return nullptr; words_of(rd(s->form + 52), s->texts); method(c, s->form, 4, { 3 });
    for (auto& r : s->rows) { r.row = (u32)run(c, 0x5FDD10, { f, 3, r.label, 0 }); if (!r.row) return nullptr; if (!row_table) { row_table = library_memory.take(64, 16); memcpy(g + row_table, g + 0xD09C38, 60); st32(g + row_table + 44, native_descriptor(row_layout)); } st32(g + r.row, row_table); run(c, 0x5FDF00, { r.row, empty }); run(c, 0x5FDF00, { r.row, r.value }); run(c, 0x5FDF00, { r.row, empty }); run(c, 0x5F1DB8, { rd(r.row + 64), 1 }); }
    s->box = (u32)run(c, 0x5E6348, { f, kHints }); if (!s->box) return nullptr; for (int i = 0; i < kHints; i++) { s->hints[i] = (u32)run(c, 0x5F7F54, { f, 0, 0, s->hint_text[i] }); run(c, 0x5E696C, { s->box, s->hints[i] }); run(c, 0x5CE164, { s->hints[i], 8 | 1 | 2, 1 }); }       // shown, and bright like the values
    int have = ld8(g + whole + 28); if (have >= ld8(g + whole + 29)) { u32 more = memory((u32)(have + 1) * 4); if (!more) return nullptr; memcpy(g + more, g + rd(whole + 24), (size_t)have * 4); st32(g + whole + 24, more); st8(g + whole + 29, have + 1); } run(c, 0x5D8BEC, { whole, s->box });
    // from here on the game's own part is changed: its tables are as long as its tabs, longer ones take their place
    u32 to = s->lists; memcpy(g + to, g + rd(tabs + 16), (size_t)n * 12); for (int i = 0; i < 2; i++) { u32 e = to + (u32)(n + i) * 12; st32(g + e, widgets[i][0]); st32(g + e + 4, widgets[i][1]); st32(g + e + 8, 0); } st32(g + tabs + 16, s->table = to); to += kMostTabs * 12;
    for (u32 field : { 28u, 60u, 64u, 68u, 72u }) { u32 from = rd(list + field), size = field == 28 ? 4 : 1; if (from) { memcpy(g + to, g + from, (size_t)n * size); st32(g + list + field, to); } to += kMostTabs * size; } st8(g + list + 33, n + 2);
    for (int i = 0; i < 2; i++) { run(c, 0x5D4324, { tabs, s->form + 4, 0 }); run(c, 0x5D4DE0, { tabs, (u64)(n + i), names[i], names[i] }); } s->page = p; s->tabs = tabs; s->first_tab = n; log("menus: PC SETTINGS and EXIT GAME are in the pause menu"); return s;
}
struct Area { float x, y, w, h; }; Area inside(Ppu& c, u32 tabs) { run(c, 0x5D4EF8, { tabs, values }); float w = (float)(s16)ld16(g + values + 4), h = (float)(s16)ld16(g + values + 6); return { (float)(s32)rd(tabs + 28), (float)((s32)rd(tabs + 32) + (s32)rd(tabs + 24)) - h, w, h }; }      // under the tabs, on the screen
bool measure(Ppu& c, Pause& s) {                                      // where the form stands: sizes as in f_4E03A0, but the title stays where it is when the number of rows changes
    Area a = inside(c, s.tabs); if (a.w < 100 || a.h < 100) return false; bool large = (u32)run(c, 0x6C0660, {}) != 0; s.row_height = large ? 33 : 25; s.title_height = large ? 38 : 30; int line = s.row_height;
    s.room = std::clamp((int)(a.h - s.title_height - line * kHints - 20) / s.row_height, 3, kRows); s.w = (int)a.w * 3 / 4; s.x = ((int)a.w - s.w) / 2; s.y = 10; st8(g + s.box + 132, line - 3); run(c, 0x108B40, { s.box + 32 }); run(c, 0x108B70, { s.box + 44 });
    for (int i = 0; i < kHints; i++) { st16(g + s.hints[i] + 8, (u16)(int)(a.x + a.w / 2)); st16(g + s.hints[i] + 10, (u16)((int)(a.y + a.h) - line * (kHints - i) - 4)); } return true;
}
void draw(Ppu& c, Pause& s) {                                         // what the book says now
    const View& v = book->view(); if (!measure(c, s)) return; int n = (int)v.lines.size(); s.top = std::clamp(s.top, std::max(0, v.focus - s.room + 1), v.focus); s.top = std::clamp(s.top, 0, std::max(0, n - s.room)); int now = std::min(n - s.top, s.room); put(s.texts, v.title, kLetters); words_of(rd(s.form + 52), s.texts);
    if (now != s.count) { log("menus: pause menu, page %s, %d lines", v.title.c_str(), n); for (auto& r : s.rows) r.bare = false; method(c, s.form, 32); method(c, s.form, 8, { (u64)(s.w / 2) }); for (int i = 0; i < now; i++) method(c, s.form, 36, { s.rows[i].row }); method(c, s.form, 44, { (u64)s.x, (u64)s.y, (u64)s.w, (u64)(s.title_height + 2 + now * s.row_height), (u64)s.row_height, (u64)s.title_height, 0 }); s.count = now; if (now) s.arrow = ld16(g + s.rows[0].row + 96); }
    for (int i = 0; i < now; i++) { const Line& l = v.lines[(size_t)(s.top + i)]; const Row& r = s.rows[i]; put(r.label, l.label, kLetters); put(r.value, brief(l.value), kLetters); words_of(rd(r.row + 40), r.label); words_of(rd(rd(r.row + 68) + 4), r.value); u32 list = rd(r.row + 64); for (int k : { 0, 2 }) run(c, 0x5CE164, { run(c, 0x5D8C24, { list + 4, (u64)k }), 4, !l.chooses }); run(c, 0x5F1DB8, { list, 1 });
        for (u32 k : { 0u, 1u }) { u32 arrow = rd(r.row + (k ? 76 : 72)); words_of(arrow, l.chooses ? r.row + (k ? 80 : 88) : empty); run(c, 0x5CE164, { arrow, 256 | 8 | 1, l.chooses }); } }       // << and >> with their boxes, only where there is something to choose
    run(c, 0x5CE1B4, { s.form + 4, 1, s.open }); st16(g + s.form + 100, 0); run(c, 0x5E9B0C, { s.form, (u64)(v.focus - s.top), 1 }); for (int i = 0; i < now; i++) { s.rows[i].bare = !v.lines[(size_t)(s.top + i)].chooses; st16(g + s.rows[i].row + 96, s.rows[i].bare ? 0 : (u16)s.arrow); }
    u32 bar = rd(s.form + 92); c.f[1] = n > now ? (double)s.top / (n - now) : 0; run(c, 0x5E74A0, { bar }); c.f[1] = n > now ? (double)now / n : 1; run(c, 0x5E7438, { bar });
    auto h = wrapped(v.hint, 110, kHints); for (int i = 0; i < kHints; i++) { put(s.hint_text[i], i < (int)h.size() ? h[(size_t)i] : "", kLong); words_of(s.hints[i], s.hint_text[i]); }
}
void hush(Pause& s) { for (int i = 0; i < kHints; i++) { put(s.hint_text[i], "", kLong); words_of(s.hints[i], s.hint_text[i]); } }
void hear(u32 tabs, bool x) { st8(g + tabs + 75, x ? 255 : 0); }
void leave(Ppu& c, Pause& s) { s.open = false; if (book->capturing()) input::capture(false); run(c, 0x5D435C, { s.tabs, 0 }); hear(s.tabs, true); s.showing = -1; }
void after(Ppu& c, Pause& s, Did d) {
    switch (d) { case Did::NOTHING: return; case Did::MOVED: case Did::CHANGED: sound(c, MOVE); break; case Did::OPENED: sound(c, SELECT); s.top = 0; s.count = -1; break; case Did::WENT_BACK: sound(c, BACK); s.top = 0; s.count = -1; break; case Did::LEFT: sound(c, BACK); leave(c, s); return; } draw(c, s);
}
// ---- the pointer: over a tab and over the rows of any form of this menu, ours or the game's. true: the button that comes has been used
bool more(Ppu& c, Pause& s, const Area& a, float x, bool in) {        // a click on << or >>: the next tab that does not fit
    u32 list = rd(s.tabs + 8), table = rd(s.tabs + 16); int n = ld8(g + list + 32), first = (s16)ld16(g + s.tabs + 40), last = (s16)ld16(g + s.tabs + 42); auto left = [&](int i) { return a.x + ld16(g + rd(table + (u32)i * 12 + 4) + 20); }; if (first < 0 || last >= n || last < first) return true; int way = x > left(last) + ld16(g + rd(table + (u32)last * 12 + 4) + 24) ? 1 : x < left(first) ? -1 : 0, to = way > 0 ? last + 1 : first - 1;
    while (way && to >= 0 && to < n && (run(c, 0x5CE198, { rd(table + (u32)to * 12 + 4), 4 }) & 1)) to += way; if (!way || to < 0 || to >= n) return true; if (in) { if (s.open) leave(c, s); else run(c, 0x5D435C, { s.tabs, 0 }); } run(c, 0x5D43DC, { s.tabs, (u64)to }); sound(c, MOVE); return true;
}
bool point(Ppu& c, Pause& s) {
    Look at = look(); double pressed; { std::lock_guard l(pointer.lock); pressed = pointer.pressed; } bool click = at.clicked && pressed != click_used; if (at.x < 0 || (!at.moved && !click)) return false; if (click) click_used = pressed;
    float x = at.x, y = at.y; Area a = inside(c, s.tabs); bool in = ld8(g + s.tabs + 73) != 0; int cur = tab_now(s); u32 list = rd(s.tabs + 8); static const bool tell = getenv("TMX_MENU_HANDS") != nullptr; if (tell && click) log("menus: pause menu, a click at %.0f, %.0f; under the tabs %.0f, %.0f, %.0f x %.0f; tab %d of %d, %d to %d shown%s", x, y, a.x, a.y, a.w, a.h, cur, ld8(g + list + 32), (s16)ld16(g + s.tabs + 40), (s16)ld16(g + s.tabs + 42), in ? ", in its form" : "");
    if (y < a.y) { if (!click) return false; if (y >= (float)(s32)rd(s.tabs + 32)) for (int i = 0; i < ld8(g + list + 32); i++) { u32 w = rd(rd(s.tabs + 16) + (u32)i * 12 + 4); if (i < (s16)ld16(g + s.tabs + 40) || i > (s16)ld16(g + s.tabs + 42) || (u32)run(c, 0x5CE198, { w, 4 })) continue; float left = a.x + ld16(g + w + 20); if (x < left || x > left + ld16(g + w + 24)) continue; if (i == cur && !in) return false; if (in) { if (s.open) leave(c, s); else run(c, 0x5D435C, { s.tabs, 0 }); } if (i != cur) run(c, 0x5D43DC, { s.tabs, (u64)i }); sound(c, MOVE); return true; } return more(c, s, a, x, in); }
    u32 content = (u32)run(c, 0x5D8C24, { list + 4, (u64)cur }), form = content ? content - 4 : 0; if (!in || !form || rd(form) != 0xD09B38) return false; float top = a.y + (s16)ld16(g + form + 18) + ld16(g + form + 26) + ld8(g + form + 34), left = a.x + (s16)ld16(g + form + 16), wide = ld16(g + form + 20), high = ld16(g + form + 24); int rows = std::min((int)ld16(g + form + 14), (int)ld16(g + form + 96)), i = high > 0 ? (int)floorf((y - top) / high) : -1;
    bool over = i >= 0 && i < rows && x >= left && x <= left + wide; if (!over) return click && s.open; if (s.open) { after(c, s, book->point(s.top + i)); if (!click) return false; auto& l = book->view().lines[(size_t)book->view().focus]; if (l.chooses && x > left + wide / 2) after(c, s, book->press(x < left + wide * 3 / 4 ? Press::LEFT : Press::RIGHT)); else if (!l.chooses) after(c, s, book->press(Press::OK)); return true; }
    if ((s32)rd(form + 88) != i) { run(c, 0x5E9B0C, { form, (u64)i, 1 }); sound(c, MOVE); } if (!click) return false; u32 row = rd(rd(form + 84) + (u32)(ld16(g + form + 100) + i) * 4), choices = row && rd(row) == 0xD09C38 ? rd(row + 64) : 0; if (choices && x > left + wide / 2) { int n = ld8(g + choices + 32), k = (s8)ld8(g + choices + 48); if (n > 1) { run(c, 0x5F1DB8, { choices, (u64)((k + (x < left + wide * 3 / 4 ? n - 1 : 1)) % n) }); sound(c, MOVE); } } return true;
}
void frame(Ppu& c, Pause& s) {
    input::pointing(); double now = seconds(); if (deaf_until > 0 && now > deaf_until) { deaf_until = -10; hear(s.tabs, !s.open); } if (point(c, s)) { deaf_until = now + 0.35; hear(s.tabs, false); }
    int mine = tab_now(s) - s.first_tab; bool in = ld8(g + s.tabs + 73) != 0; if (mine < 0) { if (s.showing >= 0) { s.showing = -1; hush(s); } return; }
    if (!in) { if (s.showing != mine) { s.showing = mine; s.open = false; s.top = 0; s.count = -1; if (mine) book->open_exit(true); else book->open(true); draw(c, s); } return; }
    if (!s.open) { s.open = true; hear(s.tabs, false); draw(c, s); return; } if (!(run(c, 0x5CE198, { s.form + 4, 1 }) & 1)) draw(c, s); if (book->tick(now)) { s.count = -1; draw(c, s); }
    u32 pads = rd(s.page + 12) + 180, mask = (u32)method(c, s.page, 72); static const struct { u32 code; Press p; } keys[] = { { 13, Press::UP }, { 14, Press::DOWN }, { 11, Press::LEFT }, { 12, Press::RIGHT }, { 10, Press::DEFAULTS } };
    static Steps steps; for (auto& k : keys) if (steps(c, pads, k.code, mask)) { after(c, s, book->press(k.p)); if (!s.open) return; }
}
u64 enter(Ppu& c, u8* m, int kind) { u32 p = (u32)c.r[3]; { Frame f(c); if (Pause* s = make(c, p)) { if (s->open) leave(c, *s); hear(s->tabs, true); s->showing = -1; hush(*s); look(); } } return original(c, m, kFirstPauseHook + kind * 4); }
u64 ok(Ppu& c, u8* m, int kind) { u32 p = (u32)c.r[3]; { Frame f(c); if (Pause* s = of(p)) { if (deaf_until > 0) return 0; if (point(c, *s)) { deaf_until = seconds() + 0.35; hear(s->tabs, false); return 0; } if (tab_now(*s) >= s->first_tab) { if (s->open && !book->capturing()) after(c, *s, book->press(Press::OK)); return 0; } } } return original(c, m, kFirstPauseHook + kind * 4 + 1); }
u64 back(Ppu& c, u8* m, int kind) { u32 p = (u32)c.r[3]; { Frame f(c); if (Pause* s = of(p)) if (s->open) { if (!book->capturing()) after(c, *s, book->press(Press::BACK)); return 0; } } return original(c, m, kFirstPauseHook + kind * 4 + 2); }
u64 each(Ppu& c, u8* m, int kind) { u32 p = (u32)c.r[3]; { Frame f(c); if (Pause* s = of(p)) if (on_top(c, p)) frame(c, *s); } return original(c, m, kFirstPauseHook + kind * 4 + 3); }
}
#define KIND(n) NATIVE(pause_enter_##n) { return enter(c, m, n); } NATIVE(pause_ok_##n) { return ok(c, m, n); } NATIVE(pause_back_##n) { return back(c, m, n); } NATIVE(pause_frame_##n) { return each(c, m, n); }
KIND(0) KIND(1) KIND(2)
}
