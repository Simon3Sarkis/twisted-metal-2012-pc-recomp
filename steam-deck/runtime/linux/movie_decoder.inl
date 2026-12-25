// The movies' H.264 decoder on Linux, included by video.cpp: libavcodec (FFmpeg, LGPL), loaded at run time. Used are only its functions and the first fields of two of its structures, whose places have not changed since version 57
#include <dlfcn.h>
#include <unistd.h>
namespace {
struct AvPacket { void* buffer; s64 pts, dts; u8* data; int size; }; struct AvFrame { u8* data[8]; int linesize[8]; u8** extended; int width, height, samples, format; int more[4]; s64 pts; };   // pts lies at 136 with and without the field key_frame
static_assert(offsetof(AvPacket, data) == 24 && offsetof(AvFrame, width) == 104 && offsetof(AvFrame, format) == 116 && offsetof(AvFrame, pts) == 136);
struct Av { void *(*find)(int), *(*context)(void*), *(*packet)(), *(*frame)(); int (*open)(void*, void*, void**), (*room)(void*, int), (*send)(void*, void*), (*receive)(void*, void*), (*option)(void*, const char*, const char*, int); void (*flush)(void*), (*unref)(void*), (*free_context)(void**), (*free_packet)(void**), (*free_frame)(void**); unsigned (*version)(); };
const Av& av() {
    static const Av a = [] {
        Av x{}; std::string own = "."; char b[4096]; if (ssize_t n = readlink("/proc/self/exe", b, sizeof b); n > 0) { own.assign(b, (size_t)n); own.resize(own.rfind('/')); } void* m = nullptr;
        for (const char* v : { ".so.62", ".so.61", ".so.60", ".so.59", ".so.58", ".so" }) for (auto& d : { own + "/", std::string() }) if (!m) m = dlopen((d + "libavcodec" + v).c_str(), RTLD_NOW | RTLD_LOCAL);
        bool all = m != nullptr; auto get = [&](auto& f, const char* n) { f = m ? (std::remove_reference_t<decltype(f)>)dlsym(m, n) : nullptr; all &= f != nullptr; };
        get(x.find, "avcodec_find_decoder"); get(x.context, "avcodec_alloc_context3"); get(x.packet, "av_packet_alloc"); get(x.frame, "av_frame_alloc"); get(x.open, "avcodec_open2"); get(x.room, "av_new_packet"); get(x.send, "avcodec_send_packet"); get(x.receive, "avcodec_receive_frame"); get(x.option, "av_opt_set");
        get(x.flush, "avcodec_flush_buffers"); get(x.unref, "av_packet_unref"); get(x.free_context, "avcodec_free_context"); get(x.free_packet, "av_packet_free"); get(x.free_frame, "av_frame_free"); get(x.version, "avcodec_version"); if (!all) stop("libavcodec, which plays the movies, is missing%s%s", m ? " functions" : ": ", m ? "" : dlerror());
        unsigned v = x.version(); log("movie: libavcodec %u.%u.%u", v >> 16, v >> 8 & 255, v & 255); return x; }(); return a;
}
struct Coder {
    void *c = nullptr, *p = nullptr, *f = nullptr; s64 count = 0; std::map<s64, Unit> inside; u32 width = 0, height = 0;
    void open() { auto& a = av(); void* h264 = a.find(27); if (!h264) stop("libavcodec has no H.264 decoder, which plays the movies"); c = a.context(h264); a.option(c, "flags", "+low_delay", 0); a.option(c, "threads", "1", 0); p = a.packet(); f = a.frame(); if (!c || !p || !f || a.open(c, h264, nullptr) < 0) stop("the H.264 decoder of libavcodec does not start"); }
    ~Coder() { if (c) { av().free_context(&c); av().free_packet(&p); av().free_frame(&f); } }
    bool collect(std::vector<Picture>& to) {                          // false = the stream is damaged
        for (;;) {
            int r = av().receive(c, f); if (r == -11 || r == -541478725) return true; if (r < 0) return false; auto& x = *(AvFrame*)f; if (x.format != 0 && x.format != 12) stop("the movie decoder returned pictures in format %d", x.format);   // YUV 4:2:0, 12: with the full range
            auto u = inside.find(x.pts); if (u == inside.end()) stop("the movie decoder returned a picture with an unknown time"); if (width != (u32)x.width || height != (u32)x.height) log("movie: %d x %d", x.width, x.height); width = (u32)x.width; height = (u32)x.height;
            Picture o{ u->second, width, height, x.format == 12, {}, {} }; inside.erase(u); u32 half = (width + 1) / 2, rows = (height + 1) / 2; o.luma.resize((size_t)width * height); o.chroma.resize((size_t)half * 2 * rows);
            for (u32 y = 0; y < height; y++) memcpy(&o.luma[(size_t)y * width], x.data[0] + (ptrdiff_t)y * x.linesize[0], width); for (u32 y = 0; y < rows; y++) { u8* d = &o.chroma[(size_t)y * half * 2]; const u8 *a = x.data[1] + (ptrdiff_t)y * x.linesize[1], *b = x.data[2] + (ptrdiff_t)y * x.linesize[2]; for (u32 i = 0; i < half; i++) { d[i * 2] = a[i]; d[i * 2 + 1] = b[i]; } }
            to.push_back(std::move(o));
        }
    }
    bool feed(const std::vector<u8>& data, const Unit& unit, std::vector<Picture>& to) {
        if (av().room(p, (int)data.size()) < 0) stop("no memory for a movie"); auto& x = *(AvPacket*)p; memcpy(x.data, data.data(), data.size()); x.pts = x.dts = count; inside[count++] = unit; inside.erase(count - 100); int r; while ((r = av().send(c, p)) == -11) { size_t had = to.size(); if (!collect(to) || to.size() == had) { av().unref(p); return false; } } av().unref(p); return r >= 0 && collect(to);
    }
    void drain(std::vector<Picture>& to) { av().send(c, nullptr); collect(to); av().flush(c); inside.clear(); }
    void flush() { av().flush(c); inside.clear(); }
};
}
