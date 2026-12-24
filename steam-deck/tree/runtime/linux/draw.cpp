// Text and small pictures in memory: the few functions of Windows' GDI that player.cpp draws its questions with. The letters are those of the port's own menu (Inter), cut by ImGui's copy of stb_truetype
#include "host.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <rex/ui/fonts_inter.h>
#include <vector>
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <imstb_truetype.h>
namespace {
struct Obj { char kind; virtual ~Obj() {} explicit Obj(char k) : kind(k) {} }; struct Bitmap : Obj { int w, h; std::vector<uint32_t> px; Bitmap(int a, int b) : Obj('b'), w(a), h(b), px((size_t)a * b) {} };
struct Glyph { int x, y, w, h; float step; std::vector<unsigned char> a; }; struct Font : Obj { int height; bool bold; stbtt_fontinfo f{}; float scale = 0; int up = 0, line = 0; std::map<wchar_t, Glyph> glyphs; Font() : Obj('f') {} };
struct Dc { Bitmap* map = nullptr; Font* font = nullptr; COLORREF colour = 0xFFFFFF; }; std::mutex lock;
std::string unpacked(const char* s) {                                 // ImGui's form of a font in the source: base 85, then stb's packing (the format is described at stb_decompress in imgui_draw.cpp)
    std::string in; auto digit = [](char c) { return (uint32_t)(c >= '\\' ? c - 36 : c - 35); }; for (size_t n = strlen(s); n >= 5; n -= 5, s += 5) { uint32_t v = 0; for (int k = 4; k >= 0; k--) v = v * 85 + digit(s[k]); for (int k = 0; k < 4; k++) in += (char)(v >> (k * 8)); }
    auto b = [&](size_t i) { return i < in.size() ? (uint32_t)(unsigned char)in[i] : 0u; }; auto n2 = [&](size_t i) { return b(i) << 8 | b(i + 1); }; auto n3 = [&](size_t i) { return b(i) << 16 | n2(i + 1); }; if (in.size() < 16 || (n2(0) << 16 | n2(2)) != 0x57BC0000) return {}; size_t size = n2(8) << 16 | n2(10); std::string o; o.reserve(size);
    auto lit = [&](size_t i, size_t n) { o.append(in, i, n); }; auto back = [&](size_t far, size_t n) { if (far > o.size()) { size = ~(size_t)0; return; } for (size_t p = o.size() - far; n--; p++) o += o[p]; };
    for (size_t i = 16; i < in.size() && o.size() < size && size != ~(size_t)0;) {
        uint32_t c = b(i); if (c >= 0x80) { back(b(i + 1) + 1, c - 0x80 + 1); i += 2; } else if (c >= 0x40) { back(n2(i) - 0x4000 + 1, b(i + 2) + 1); i += 3; } else if (c >= 0x20) { lit(i + 1, c - 0x20 + 1); i += 1 + c - 0x20 + 1; }
        else if (c >= 0x18) { back(n3(i) - 0x180000 + 1, b(i + 3) + 1); i += 4; } else if (c >= 0x10) { back(n3(i) - 0x100000 + 1, n2(i + 3) + 1); i += 5; } else if (c >= 8) { size_t n = n2(i) - 0x800 + 1; lit(i + 2, n); i += 2 + n; } else if (c == 7) { size_t n = n2(i + 1) + 1; lit(i + 3, n); i += 3 + n; }
        else if (c == 6) { back(n3(i + 1) + 1, b(i + 4) + 1); i += 5; } else if (c == 4) { back(n3(i + 1) + 1, n2(i + 4) + 1); i += 6; } else break;
    }
    return o.size() == size ? o : std::string();
}
const std::string& file(bool bold) { static const std::string f[2] = { unpacked(rex::ui::GetInterRegularCompressedBase85()), unpacked(rex::ui::GetInterSemiBoldCompressedBase85()) }; return f[bold]; }
Font& font_of(Dc* d) { static Font* plain = (Font*)CreateFontW(-16, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, L""); return d->font ? *d->font : *plain; }
const Glyph& glyph(Font& f, wchar_t c) { auto i = f.glyphs.find(c); if (i != f.glyphs.end()) return i->second; Glyph g{}; int step, left; int n = stbtt_FindGlyphIndex(&f.f, (int)c); stbtt_GetGlyphHMetrics(&f.f, n, &step, &left); g.step = std::round((float)step * f.scale); if (unsigned char* p = stbtt_GetGlyphBitmap(&f.f, 0, f.scale, n, &g.w, &g.h, &g.x, &g.y)) { g.a.assign(p, p + g.w * g.h); stbtt_FreeBitmap(p, nullptr); } return f.glyphs.emplace(c, std::move(g)).first->second; }
int width(Font& f, const std::wstring& s) { float x = 0; for (wchar_t c : s) if (c != L'\r') x += glyph(f, c).step; return (int)std::ceil(x); }
}
HDC CreateCompatibleDC(HDC) { return (HDC)new Dc; }
BOOL DeleteDC(HDC d) { delete (Dc*)d; return TRUE; }
HDC GetDC(HWND) { return (HDC)new Dc; }
int ReleaseDC(HWND, HDC d) { delete (Dc*)d; return 1; }
HBITMAP CreateDIBSection(HDC, const BITMAPINFO* i, UINT, void** bits, HANDLE, DWORD) { int w = i->bmiHeader.biWidth, h = std::abs(i->bmiHeader.biHeight); if (w <= 0 || !h || i->bmiHeader.biBitCount != 32) return nullptr; auto* b = new Bitmap(w, h); *bits = b->px.data(); return (HBITMAP)(Obj*)b; }
HBITMAP CreateBitmap(int w, int h, UINT, UINT, const void*) { return (HBITMAP)(Obj*)new Bitmap(w, h); }
bool tmx_bitmap(HBITMAP h, int& w, int& t, const uint32_t*& px) { auto* b = (Bitmap*)(Obj*)h; if (!b || b->kind != 'b') return false; w = b->w; t = b->h; px = b->px.data(); return true; }
HGDIOBJ SelectObject(HDC h, HGDIOBJ o) { auto* d = (Dc*)h; auto* n = (Obj*)o; if (!n) return nullptr; HGDIOBJ was; if (n->kind == 'b') { was = (HGDIOBJ)(Obj*)d->map; d->map = (Bitmap*)n; } else { was = (HGDIOBJ)(Obj*)d->font; d->font = (Font*)n; } return was; }
BOOL DeleteObject(HGDIOBJ o) { delete (Obj*)o; return TRUE; }
COLORREF SetTextColor(HDC h, COLORREF c) { std::swap(((Dc*)h)->colour, c); return c; }
int SetBkMode(HDC, int) { return OPAQUE; }
BOOL GdiFlush() { return TRUE; }
HFONT CreateFontW(int height, int, int, int, int weight, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR) {
    auto* f = new Font; f->height = std::max(1, std::abs(height)); f->bold = weight >= FW_SEMIBOLD; auto& d = file(f->bold); auto* p = (const unsigned char*)d.data(); if (d.empty() || !stbtt_InitFont(&f->f, p, stbtt_GetFontOffsetForIndex(p, 0))) { delete f; return nullptr; }
    f->scale = height < 0 ? stbtt_ScaleForMappingEmToPixels(&f->f, (float)f->height) : stbtt_ScaleForPixelHeight(&f->f, (float)f->height); int a, b, gap; stbtt_GetFontVMetrics(&f->f, &a, &b, &gap); f->up = (int)std::ceil((float)a * f->scale); f->line = f->up + (int)std::ceil((float)-b * f->scale); return (HFONT)(Obj*)f;
}
BOOL GetTextExtentPoint32W(HDC h, LPCWSTR s, int n, LPSIZE z) { std::lock_guard l(lock); Font& f = font_of((Dc*)h); *z = { width(f, std::wstring(s, (size_t)n)), f.line }; return TRUE; }
int DrawTextW(HDC h, LPCWSTR text, int n, LPRECT r, UINT how) {
    std::lock_guard l(lock); auto* d = (Dc*)h; Font& f = font_of(d); std::wstring all(text, n < 0 ? wcslen(text) : (size_t)n); int room = r->right - r->left; std::vector<std::wstring> lines(1);
    if (how & DT_SINGLELINE) { for (wchar_t c : all) lines[0] += c == L'\n' ? L' ' : c; } else for (size_t i = 0; i < all.size();) {   // at spaces; a word that is too long for a line stays whole, unless DT_EDITCONTROL cuts it
        if (all[i] == L'\r') { i++; continue; } if (all[i] == L'\n') { lines.emplace_back(); i++; continue; } size_t e = i; while (e < all.size() && all[e] == L' ') e++; while (e < all.size() && all[e] != L' ' && all[e] != L'\r' && all[e] != L'\n') e++; std::wstring word = all.substr(i, e - i); auto& now = lines.back();
        if (how & DT_WORDBREAK && !now.empty() && width(f, now + word) > room) { lines.emplace_back(); word.erase(0, word.find_first_not_of(L' ') == std::wstring::npos ? word.size() : word.find_first_not_of(L' ')); } if (how & DT_WORDBREAK && how & DT_EDITCONTROL) while (word.size() > 1 && width(f, lines.back() + word) > room) { size_t k = word.size() - 1; while (k > 1 && width(f, lines.back() + word.substr(0, k)) > room) k--; lines.back() += word.substr(0, k); word.erase(0, k); lines.emplace_back(); } lines.back() += word; i = e; }
    if (how & DT_END_ELLIPSIS) for (auto& s : lines) if (width(f, s) > room) { while (!s.empty() && width(f, s + L"\x2026") > room) s.pop_back(); s += L'\x2026'; }
    int most = 0; for (auto& s : lines) most = std::max(most, width(f, s)); int tall = f.line * (int)lines.size(); if (how & DT_CALCRECT) { r->right = r->left + most; r->bottom = r->top + tall; return tall; } if (!d->map) return 0; int y = r->top; if (how & DT_SINGLELINE) { if (how & DT_VCENTER) y += (r->bottom - r->top - tall) / 2; else if (how & DT_BOTTOM) y = r->bottom - tall; }
    int cx0 = std::max(0, r->left), cx1 = std::min(d->map->w, r->right), cy0 = std::max(0, r->top), cy1 = std::min(d->map->h, r->bottom); uint32_t cr = d->colour & 255, cg = d->colour >> 8 & 255, cb = d->colour >> 16 & 255;
    for (auto& s : lines) { float x = (float)r->left; int w = width(f, s); if (how & DT_CENTER) x += (float)((room - w) / 2); else if (how & DT_RIGHT) x += (float)(room - w);
        for (wchar_t c : s) { auto& g = glyph(f, c); for (int j = 0; j < g.h; j++) { int py = y + f.up + g.y + j; if (py < cy0 || py >= cy1) continue; for (int i = 0; i < g.w; i++) { int px = (int)x + g.x + i; uint32_t a = g.a[(size_t)(j * g.w + i)]; if (px < cx0 || px >= cx1 || !a) continue; uint32_t& t = d->map->px[(size_t)py * d->map->w + px]; auto mix = [&](uint32_t to, int sh) { uint32_t o = t >> sh & 255; return (uint32_t)((int)o + ((int)to - (int)o) * (int)a / 255); }; t = mix(cr, 16) << 16 | mix(cg, 8) << 8 | mix(cb, 0); } } x += g.step; } y += f.line; }
    return tall;
}
