#include "type.h"

#ifdef __APPLE__
#include <CoreText/CoreText.h>

static const char* const NAMES[F_COUNT] = {"Helvetica-Bold", "Arial-Black", "Impact", "BrushScriptMT", "Futura-Bold", "Futura-CondensedExtraBold", "Copperplate-Bold", "AmericanTypewriter-Bold", "DINAlternate-Bold", "DINCondensed-Bold", "Rockwell-Bold", "ArialNarrow-Bold", "HelveticaNeue-Light", "ArialRoundedMTBold", "Baskerville-Bold", "BodoniSvtyTwoITCTT-Bold", "MarkerFelt-Wide"};

bool letter(const char* s, Face f, float cap, float stretch, float shear, float track, Lettering& o) {
    o = {}; if (!*s || cap < 1) return true;
    CFStringRef name = CFStringCreateWithCString(nullptr, NAMES[f], kCFStringEncodingUTF8);
    CTFontRef probe = CTFontCreateWithName(name, 1000, nullptr); if (!probe) { CFRelease(name); return false; }
    float capEm = float(CTFontGetCapHeight(probe)) / 1000; CFRelease(probe); if (capEm < 0.2f) capEm = 0.7f;
    CGAffineTransform m = CGAffineTransformMake(stretch, 0, shear, 1, 0, 0);
    CTFontRef font = CTFontCreateWithName(name, cap / capEm, &m); CFRelease(name); if (!font) return false;
    double kern = track * cap; CFNumberRef kn = CFNumberCreate(nullptr, kCFNumberDoubleType, &kern); CFStringRef str = CFStringCreateWithCString(nullptr, s, kCFStringEncodingUTF8);
    const void* keys[] = {kCTFontAttributeName, kCTKernAttributeName}; const void* vals[] = {font, kn};
    CFDictionaryRef at = CFDictionaryCreate(nullptr, keys, vals, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef as = CFAttributedStringCreate(nullptr, str, at); CTLineRef line = CTLineCreateWithAttributedString(as);
    o.adv = float(CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr)) - float(kern);
    CGRect r = CTLineGetBoundsWithOptions(line, kCTLineBoundsUseGlyphPathBounds); bool ok = true;
    if (r.size.width > 0 && r.size.height > 0) {
        int x0 = int(std::floor(r.origin.x)) - 2, y0 = int(std::floor(r.origin.y)) - 2, x1 = int(std::ceil(r.origin.x + r.size.width)) + 2, y1 = int(std::ceil(r.origin.y + r.size.height)) + 2;
        o.w = x1 - x0; o.h = y1 - y0; o.left = float(x0); o.base = float(y1); o.a.assign(size_t(o.w) * o.h, 0);
        CGContextRef c = CGBitmapContextCreate(o.a.data(), size_t(o.w), size_t(o.h), 8, size_t(o.w), nullptr, CGBitmapInfo(kCGImageAlphaOnly));
        if (c) { CGContextSetShouldSmoothFonts(c, false); CGContextSetTextPosition(c, -x0, -y0); CTLineDraw(line, c); CGContextRelease(c); } else ok = false;
    }
    CFRelease(line); CFRelease(as); CFRelease(at); CFRelease(str); CFRelease(kn); CFRelease(font);
    return ok;
}
#elif defined(NB_FREETYPE)
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <mutex>

// The first family of each line is what macOS has; the ones after it are the closest free faces.
static const char* const NAMES[F_COUNT] = {"Helvetica,Nimbus Sans,Liberation Sans:bold", "Arial Black,Cantarell:weight=205", "Impact,Nimbus Sans Narrow:bold", "Brush Script MT,Z003", "Futura,URW Gothic:demibold", "Futura Condensed ExtraBold,Nimbus Sans Narrow:bold",
    "Copperplate,C059:bold", "American Typewriter,Nimbus Mono PS:bold", "DIN Alternate,Cantarell:bold", "DIN Condensed,Nimbus Sans Narrow:bold", "Rockwell,URW Bookman:demibold", "Arial Narrow,Nimbus Sans Narrow:bold", "Helvetica Neue,Cantarell:light", "Arial Rounded MT Bold,Cantarell:weight=205",
    "Times New Roman,Nimbus Roman,Liberation Serif:bold", "Bodoni 72,P052:bold", "Marker Felt,Z003"};

static FT_Face openFace(FT_Library lib, Face f) {
    FcPattern* want = FcNameParse(reinterpret_cast<const FcChar8*>(NAMES[f])); FcConfigSubstitute(nullptr, want, FcMatchPattern); FcDefaultSubstitute(want);
    FcResult r; FcPattern* got = FcFontMatch(nullptr, want, &r); FT_Face face = nullptr; FcChar8* file = nullptr; int index = 0;
    if (got && FcPatternGetString(got, FC_FILE, 0, &file) == FcResultMatch) { FcPatternGetInteger(got, FC_INDEX, 0, &index); if (FT_New_Face(lib, reinterpret_cast<const char*>(file), index, &face)) face = nullptr; }
    if (got) FcPatternDestroy(got); FcPatternDestroy(want); return face;
}

bool letter(const char* s, Face f, float cap, float stretch, float shear, float track, Lettering& o) {
    o = {}; if (!*s || cap < 1) return true;
    static std::mutex gate; std::lock_guard<std::mutex> hold(gate); static FT_Library lib = nullptr; static FT_Face faces[F_COUNT] = {}; static bool tried[F_COUNT] = {};
    if (!lib && (!FcInit() || FT_Init_FreeType(&lib))) { lib = nullptr; return false; }
    if (!tried[f]) { tried[f] = true; faces[f] = openFace(lib, f); } FT_Face face = faces[f]; if (!face || !FT_IS_SCALABLE(face)) return false;
    float capEm = 0.7f; if (!FT_Load_Char(face, 'H', FT_LOAD_NO_SCALE) && face->glyph->metrics.height > 0) capEm = float(face->glyph->metrics.height) / face->units_per_EM;
    FT_Set_Char_Size(face, 0, FT_F26Dot6(cap / capEm * 64), 72, 72); FT_Matrix m = {FT_Fixed(stretch * 65536), FT_Fixed(shear * 65536), 0, 65536}; FT_Set_Transform(face, &m, nullptr);
    struct Glyph { int x, top, w, h; std::vector<uint8_t> a; }; std::vector<Glyph> all; float pen = 0; const float kern = track * cap; FT_UInt before = 0; int x0 = 1 << 30, x1 = -(1 << 30), y0 = 1 << 30, y1 = -(1 << 30);
    for (const uint8_t* p = reinterpret_cast<const uint8_t*>(s); *p;) {
        uint32_t c = *p++; int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0; if (more) c &= 0x3Fu >> more; while (more-- > 0 && (*p & 0xC0) == 0x80) c = c << 6 | (*p++ & 0x3Fu);
        FT_UInt g = FT_Get_Char_Index(face, c); FT_Vector k = {0, 0}; if (before && g && !FT_Get_Kerning(face, before, g, FT_KERNING_UNFITTED, &k)) pen += k.x / 64.f * stretch; before = g;
        if (FT_Load_Glyph(face, g, FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP)) continue; FT_GlyphSlot q = face->glyph; const float adv = q->advance.x / 64.f, whole = std::floor(pen);
        FT_Outline_Translate(&q->outline, FT_Pos((pen - whole) * 64), 0);
        if (!FT_Render_Glyph(q, FT_RENDER_MODE_NORMAL) && q->bitmap.width && q->bitmap.rows) {
            Glyph u{int(whole) + q->bitmap_left, q->bitmap_top, int(q->bitmap.width), int(q->bitmap.rows), {}}; u.a.resize(size_t(u.w) * u.h); for (int y = 0; y < u.h; y++) std::copy_n(q->bitmap.buffer + y * q->bitmap.pitch, u.w, &u.a[size_t(y) * u.w]);
            x0 = std::min(x0, u.x); x1 = std::max(x1, u.x + u.w); y1 = std::max(y1, u.top); y0 = std::min(y0, u.top - u.h); all.push_back(std::move(u));
        }
        pen += adv + kern;
    }
    o.adv = pen - kern; if (all.empty()) return true;
    x0 -= 2; y0 -= 2; x1 += 2; y1 += 2; o.w = x1 - x0; o.h = y1 - y0; o.left = float(x0); o.base = float(y1); o.a.assign(size_t(o.w) * o.h, 0);
    for (auto& u : all) for (int y = 0; y < u.h; y++) for (int x = 0; x < u.w; x++) { uint8_t& d = o.a[size_t(y1 - u.top + y) * o.w + (u.x - x0 + x)]; d = uint8_t(std::min(255, d + u.a[size_t(y) * u.w + x])); }
    return true;
}
#else
bool letter(const char*, Face, float, float, float, float, Lettering&) { return false; }
#endif

// Felzenszwalb and Huttenlocher's distance transform, one row at a time.
static void sweep(const float* f, float* d, int n, int step, std::vector<int>& v, std::vector<float>& z, std::vector<float>& in) {
    for (int i = 0; i < n; i++) in[size_t(i)] = f[i * step];
    int k = 0; v[0] = 0; z[0] = -1e20f; z[1] = 1e20f;
    for (int q = 1; q < n; q++) {
        auto meet = [&](int p) { return ((in[size_t(q)] + float(q) * q) - (in[size_t(p)] + float(p) * p)) / (2.f * (q - p)); };
        float s = meet(v[size_t(k)]); while (k > 0 && s <= z[size_t(k)]) { k--; s = meet(v[size_t(k)]); }
        k++; v[size_t(k)] = q; z[size_t(k)] = s; z[size_t(k) + 1] = 1e20f;
    }
    k = 0; for (int q = 0; q < n; q++) { while (z[size_t(k) + 1] < q) k++; float e = float(q - v[size_t(k)]); d[q * step] = e * e + in[size_t(v[size_t(k)])]; }
}
std::vector<float> outlineDistance(const std::vector<uint8_t>& a, int w, int h) {
    size_t n = a.size(); std::vector<float> in(n), out(n), r(n); int m = std::max(w, h) + 2; std::vector<int> v(static_cast<size_t>(m)); std::vector<float> z(size_t(m) + 1), t(static_cast<size_t>(m));
    for (size_t i = 0; i < n; i++) { float c = a[i] / 255.f, o = std::max(0.f, 0.5f - c), p = std::max(0.f, c - 0.5f); out[i] = c <= 0 ? 1e12f : c >= 1 ? 0.f : o * o; in[i] = c >= 1 ? 1e12f : c <= 0 ? 0.f : p * p; }
    for (auto* f : {&out, &in}) { for (int x = 0; x < w; x++) sweep(f->data() + x, f->data() + x, h, w, v, z, t); for (int y = 0; y < h; y++) sweep(f->data() + size_t(y) * w, f->data() + size_t(y) * w, w, 1, v, z, t); }
    for (size_t i = 0; i < n; i++) r[i] = std::sqrt(out[i]) - std::sqrt(in[i]);
    return r;
}
