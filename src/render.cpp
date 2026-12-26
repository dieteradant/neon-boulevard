#include <cstring>
#include <cstddef>
#include <array>
#include "render.h"
#include "cars.h"
#include <SDL3/SDL.h>
#ifdef __APPLE__
#include <OpenGL/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#endif

#include "shaders.h"

struct vec4f { float x, y, z, w; };
static std::string g_err;
static GLuint compile(GLenum type, const std::string& src) {
    GLuint s = glCreateShader(type); const char* p = src.c_str(); glShaderSource(s, 1, &p, nullptr); glCompileShader(s);
    GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[4096]; glGetShaderInfoLog(s, sizeof log, nullptr, log); g_err += log; }
    return s;
}
static GLuint program(const char* vs, const char* fs, bool sky, const char* define = "") {
    std::string head = std::string("#version 410 core\n") + define, lib = sky ? SKY_FN : "";
    GLuint p = glCreateProgram(), v = compile(GL_VERTEX_SHADER, head + vs), f = compile(GL_FRAGMENT_SHADER, head + lib + fs);
    glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p);
    GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[4096]; glGetProgramInfoLog(p, sizeof log, nullptr, log); g_err += log; }
    glDeleteShader(v); glDeleteShader(f); return p;
}
static GLint U(GLuint p, const char* n) { return glGetUniformLocation(p, n); }
constexpr int SHADE_SIZE = 1024, CUBE_SIZE = 768; constexpr float SHADE_NEAR = 0.12f, CUBE_NEAR = 0.08f;

struct Planes { vec4f p[6]; explicit Planes(const mat4& m) { for (int i = 0; i < 6; i++) { const int r = i >> 1; const float s = i & 1 ? -1.f : 1.f; vec4f q{m.m[3] + s * m.m[r], m.m[7] + s * m.m[4 + r], m.m[11] + s * m.m[8 + r], m.m[15] + s * m.m[12 + r]}; const float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z) + 1e-12f; p[i] = {q.x / l, q.y / l, q.z / l, q.w / l}; } }
    bool box(vec3 lo, vec3 hi) const { for (auto& q : p) if (q.x * (q.x > 0 ? hi.x : lo.x) + q.y * (q.y > 0 ? hi.y : lo.y) + q.z * (q.z > 0 ? hi.z : lo.z) + q.w < 0) return false; return true; }
    bool ball(vec3 c, float r) const { for (auto& q : p) if (q.x * c.x + q.y * c.y + q.z * c.z + q.w < -r) return false; return true; } };
static mat4 lookTo(vec3 p, vec3 f, vec3 up) { f = normalize(f); vec3 r = normalize(cross(f, up)), u = cross(r, f); mat4 m; m.m[0] = r.x; m.m[4] = r.y; m.m[8] = r.z; m.m[1] = u.x; m.m[5] = u.y; m.m[9] = u.z; m.m[2] = -f.x; m.m[6] = -f.y; m.m[10] = -f.z; m.m[12] = -dot(r, p); m.m[13] = -dot(u, p); m.m[14] = dot(f, p); return m; }

// ================================================================ DynMesh
void DynMesh::setAmbient() {
    vec3 L{0.3f, 0.55f, 0.15f}, d{dot(amb[0] - amb[1], L), dot(amb[2] - amb[3], L), dot(amb[4] - amb[5], L)}; float s = std::fabs(d.x) + std::fabs(d.y) + std::fabs(d.z);
    if (s < 1e-6f) { d = {0, 1, 0}; s = 1; } d = d / s; oct = {d.x, d.y}; if (d.z < 0) oct = {(1 - std::fabs(d.y)) * (d.x >= 0 ? 1.f : -1.f), (1 - std::fabs(d.x)) * (d.y >= 0 ? 1.f : -1.f)};
}
vec3 DynMesh::lit(vec3 n) const {
    vec3 q = n * n;
    return amb[n.x > 0 ? 0 : 1] * q.x + amb[n.y > 0 ? 2 : 3] * q.y + amb[n.z > 0 ? 4 : 5] * q.z;
}
void DynMesh::quad(vec3 a, vec3 b, vec3 c, vec3 d, const vec2 uv[4], int tex, vec3 tint, float emit, float alpha, bool raw) {
    vec3 n = normalize(cross(b - a, c - a) + cross(c - a, d - a)), l = raw ? tint : (lit(n) + vec3{emit, emit, emit}) * tint;
    Vert t[4]; vec3 ps[4] = {a, b, c, d};
    for (int i = 0; i < 4; i++) t[i] = {ps[i], n, uv[i], {oct.x, oct.y, raw ? -2.f : -1.f}, {l.x, l.y, l.z, raw ? alpha : emit}, float(tex), 0};
    v.insert(v.end(), {t[0], t[1], t[2], t[0], t[2], t[3]});
}
void DynMesh::smooth(const vec3 p[4], const vec3 n[4], const vec2 uv[4], int tex, vec3 tint, float emit) {
    Vert t[4]; for (int i = 0; i < 4; i++) { vec3 l = (lit(n[i]) + vec3{emit, emit, emit}) * tint; t[i] = {p[i], n[i], uv[i], {oct.x, oct.y, -1}, {l.x, l.y, l.z, emit}, float(tex), 0}; }
    v.insert(v.end(), {t[0], t[1], t[2], t[0], t[2], t[3]});
}
static const vec2 FIT[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
void DynMesh::quad(vec3 a, vec3 b, vec3 c, vec3 d, int tex, vec3 tint, float emit) { quad(a, b, c, d, FIT, tex, tint, emit); }
void DynMesh::box(const mat4& m, vec3 lo, vec3 hi, int tex, vec3 tint, float emit, vec2 taper, float uvs) { box(m, lo, hi, all(tex), tint, emit, taper, uvs); }
// Skin, cloth and scales are drawn as rounded shapes, metal and plastic as boxes with a narrow bevel that catches the light.
bool softTex(int t) { switch (t) { case T_SCALES: case T_SCALES_PURPLE: case T_FLESH: case T_LEATHER: case T_BONE: case T_GLOVE: case T_SKIN: case T_CAMO: case T_FABRIC: return true; default: return false; } }
void DynMesh::box(const mat4& m, vec3 lo, vec3 hi, Faces f, vec3 tint, float emit, vec2 tp, float uvs) {
    if (detail > 0) { if (softTex(f.pz)) { soft(m, lo, hi, f.pz, tint, emit, tp); return; } if (detail > 1) { bevel(m, lo, hi, f, tint, emit, tp, uvs); return; } }
    vec3 c = (lo + hi) * 0.5f, e = (hi - lo) * 0.5f; vec3 p[8];
    for (int i = 0; i < 8; i++) { bool top = i & 2; p[i] = m.pt({c.x + ((i & 1) ? e.x : -e.x) * (top ? tp.x : 1), top ? hi.y : lo.y, c.z + ((i & 4) ? e.z : -e.z) * (top ? tp.y : 1)}); }
    auto q = [&](int a, int b, int cc, int d, int tex, float w, float h) { if (tex < 0) return; if (uvs > 0) { vec2 uv[4] = {{0, h * uvs}, {w * uvs, h * uvs}, {w * uvs, 0}, {0, 0}}; quad(p[a], p[b], p[cc], p[d], uv, tex, tint, emit); } else quad(p[a], p[b], p[cc], p[d], FIT, tex, tint, emit); };
    vec3 s = hi - lo;
    q(5, 1, 3, 7, f.px, s.z, s.y); q(0, 4, 6, 2, f.nx, s.z, s.y); q(4, 5, 7, 6, f.pz, s.x, s.y); q(1, 0, 2, 3, f.nz, s.x, s.y); q(6, 7, 3, 2, f.py, s.x, s.z); q(0, 1, 5, 4, f.ny, s.x, s.z);
}
// The six faces of a cube: outward axis, then the right and up axes seen from outside.
static const vec3 CF[6][3] = {{{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}}, {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}, {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}};
void DynMesh::soft(const mat4& m, vec3 lo, vec3 hi, int tex, vec3 tint, float emit, vec2 tp) {
    const int n = std::max(2, detail + 1); vec3 c = (lo + hi) * 0.5f, e = (hi - lo) * 0.5f; const float r = 0.78f, k = 1.15f;  // r: how much of each side is curved
    float us = tex == T_SCALES || tex == T_SCALES_PURPLE ? 2.2f : tex == T_GLOVE ? 6.f : tex == T_SKIN || tex == T_FABRIC ? 3.f : 1.3f;
    for (auto& f : CF) {
        vec3 P[36], Nn[36]; vec2 T[36]; int w = n + 1;
        for (int j = 0; j <= n; j++) for (int i = 0; i <= n; i++) {
            float a = std::sin((i / float(n) - 0.5f) * PI), b = std::sin((j / float(n) - 0.5f) * PI); vec3 q = f[0] + f[1] * a + f[2] * b, in{clampv(q.x, -(1 - r), 1 - r), clampv(q.y, -(1 - r), 1 - r), clampv(q.z, -(1 - r), 1 - r)}, d = normalize(q - in), o = in + d * r;
            float t = o.y * 0.5f + 0.5f, tx = lerp(1, tp.x, t), tz = lerp(1, tp.y, t); vec3 l{o.x * e.x * tx * 1.04f, o.y * e.y, o.z * e.z * tz * 1.04f}; P[j * w + i] = m.pt(c + l); Nn[j * w + i] = normalize(m.dir({d.x / std::max(e.x, 1e-4f), d.y / std::max(e.y, 1e-4f), d.z / std::max(e.z, 1e-4f)}));
            T[j * w + i] = {(dot(f[1], l) + c.x * 0.37f) * us * k + 0.31f * c.y, -(dot(f[2], l) + c.y) * us * k};
        }
        for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { int a = j * w + i; vec3 p[4] = {P[a], P[a + 1], P[a + w + 1], P[a + w]}, q[4] = {Nn[a], Nn[a + 1], Nn[a + w + 1], Nn[a + w]}; vec2 uv[4] = {T[a], T[a + 1], T[a + w + 1], T[a + w]}; smooth(p, q, uv, tex, tint, emit); }
    }
}
void DynMesh::lathe(const mat4& m, std::initializer_list<vec3> rings, int tex, vec3 tint, float ex, float ez, float scale, float emit) {
    const int sub = detail >= 3 ? 2 : 1, n = detail >= 3 ? 14 : detail == 2 ? 10 : detail == 1 ? 7 : detail == 0 ? 5 : 4; const vec3* q = rings.begin(); int k = int(rings.size()); vec3 r[40], few[40];
    // far away: every other ring
    if (detail < 1 && k > 4 && k < 40) { int m2 = 0; for (int i = 0; i < k; i++) if (i == 0 || i == k - 1 || (i & 1)) few[m2++] = q[i]; q = few; k = m2; } int c = 0; float mx = 0;
    for (int i = 0; i + 1 < k; i++) for (int j = 0; j < sub && c < 39; j++) { float t = j / float(sub); vec3 a = q[std::max(0, i - 1)], b = q[i], d = q[i + 1], e = q[std::min(k - 1, i + 2)]; r[c] = (b * 2 + (d - a) * t + (a * 2 - b * 5 + d * 4 - e) * (t * t) + (b * 3 - a - d * 3 + e) * (t * t * t)) * 0.5f; r[c].y = std::max(0.f, r[c].y); c++; }
    r[c++] = q[k - 1]; if (r[c - 1].x < r[0].x) std::reverse(r, r + c); for (int i = 0; i < c; i++) mx = std::max(mx, r[i].y);
    const float wrap = std::max(1.f, std::round(2 * PI * mx * (ex + ez) * 0.5f * scale)); vec3 P[2][15], Q[2][15];
    for (int j = 0; j < c; j++) {
        const vec3 &a = r[std::max(0, j - 1)], &b = r[std::min(c - 1, j + 1)]; float sl = (b.y - a.y) / std::max(1e-4f, b.x - a.x);
        for (int i = 0; i <= n; i++) { float t = 2 * PI * i / n, cs = std::cos(t), sn = -std::sin(t); P[j & 1][i] = m.pt({cs * r[j].y * ex, r[j].x, sn * r[j].y * ez + r[j].z}); Q[j & 1][i] = normalize(m.dir({cs / ex, -sl, sn / ez})); }
        if (!j) continue; const int o = (j - 1) & 1, w = j & 1;
        for (int i = 0; i < n; i++) { vec3 p[4] = {P[o][i], P[o][i + 1], P[w][i + 1], P[w][i]}, nr[4] = {Q[o][i], Q[o][i + 1], Q[w][i + 1], Q[w][i]}; float u0 = wrap * i / n, u1 = wrap * (i + 1) / n, v0 = -r[j - 1].x * scale, v1 = -r[j].x * scale; vec2 uv[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}}; smooth(p, nr, uv, tex, tint, emit); }
    }
}
void DynMesh::bevel(const mat4& m, vec3 lo, vec3 hi, Faces f, vec3 tint, float emit, vec2 tp, float uvs) {
    vec3 c = (lo + hi) * 0.5f, e = (hi - lo) * 0.5f; float mn = std::min(e.x, std::min(e.y, e.z)), b = std::min(mn * 0.42f, 0.0045f + mn * 0.10f); const int ft[6] = {f.px, f.nx, f.pz, f.nz, f.py, f.ny};
    auto place = [&](vec3 l) { float t = l.y / std::max(e.y, 1e-5f) * 0.5f + 0.5f; return m.pt({c.x + l.x * lerp(1, tp.x, t), c.y + l.y, c.z + l.z * lerp(1, tp.y, t)}); };
    vec3 nn[6]; for (int i = 0; i < 6; i++) { vec3 n = CF[i][0]; if (i < 4) { float s = i < 2 ? e.x * (1 - tp.x) : e.z * (1 - tp.y); n.y += s / std::max(2 * e.y, 1e-4f); } nn[i] = normalize(m.dir(n)); }
    auto at = [&](int face, float sx, float sy) { const vec3* k = CF[face]; vec3 q = k[0] + k[1] * sx + k[2] * sy; vec3 in{e.x - b, e.y - b, e.z - b}, l{q.x * in.x, q.y * in.y, q.z * in.z}; return place(l + k[0] * b); };
    for (int i = 0; i < 6; i++) {
        if (ft[i] < 0) continue; const vec3* k = CF[i]; float w = 2 * std::fabs(dot(k[1], e)), h = 2 * std::fabs(dot(k[2], e)); vec3 p[4] = {at(i, -1, -1), at(i, 1, -1), at(i, 1, 1), at(i, -1, 1)}, n[4] = {nn[i], nn[i], nn[i], nn[i]}; vec2 uv[4]; float U = uvs > 0 ? w * uvs : 1, V = uvs > 0 ? h * uvs : 1, bu = b / std::max(w, 1e-4f), bv = b / std::max(h, 1e-4f);
        uv[0] = {bu * U, (1 - bv) * V}; uv[1] = {(1 - bu) * U, (1 - bv) * V}; uv[2] = {(1 - bu) * U, bv * V}; uv[3] = {bu * U, bv * V}; smooth(p, n, uv, ft[i], tint, emit);
    }
    auto faceOf = [&](vec3 a) { for (int i = 0; i < 6; i++) if (dot(CF[i][0], a) > 0.9f) return i; return 0; };
    auto edge = [&](int A, int B) {  // strip between two faces
        if (ft[A] < 0 || ft[B] < 0) return; vec3 na = CF[A][0], nb = CF[B][0], ax = cross(na, nb), in{e.x - b, e.y - b, e.z - b}; auto P = [&](vec3 out, float s) { vec3 q = na + nb + ax * s; return place(vec3{q.x * in.x, q.y * in.y, q.z * in.z} + out * b); };
        vec3 p[4] = {P(na, -1), P(na, 1), P(nb, 1), P(nb, -1)}, n[4] = {nn[A], nn[A], nn[B], nn[B]}; vec3 g = cross(p[1] - p[0], p[2] - p[0]); if (dot(g, nn[A] + nn[B]) < 0) { std::swap(p[1], p[3]); std::swap(n[1], n[3]); }
        float L = std::fabs(dot(ax, e)) * 2 * (uvs > 0 ? uvs : 1); vec2 uv[4] = {{0, 0.02f}, {L, 0.02f}, {L, 0.03f}, {0, 0.03f}}; smooth(p, n, uv, ft[A], tint, emit);
    };
    for (int a = 0; a < 6; a++) for (int d = a + 1; d < 6; d++) if (std::fabs(dot(CF[a][0], CF[d][0])) < 0.1f) edge(a, d);
    for (int i = 0; i < 8; i++) {
        vec3 s{i & 1 ? 1.f : -1.f, i & 2 ? 1.f : -1.f, i & 4 ? 1.f : -1.f}, in{e.x - b, e.y - b, e.z - b}, q{s.x * in.x, s.y * in.y, s.z * in.z}; int a = faceOf({s.x, 0, 0}), d = faceOf({0, s.y, 0}), g = faceOf({0, 0, s.z}); if (ft[a] < 0 || ft[d] < 0 || ft[g] < 0) continue;
        vec3 p[4] = {place(q + vec3{s.x * b, 0, 0}), place(q + vec3{0, s.y * b, 0}), place(q + vec3{0, 0, s.z * b}), {}}, n[4] = {nn[a], nn[d], nn[g], {}}; if (s.x * s.y * s.z < 0) { std::swap(p[1], p[2]); std::swap(n[1], n[2]); } p[3] = p[0]; n[3] = n[0]; vec2 uv[4] = {{0.02f, 0.02f}, {0.03f, 0.02f}, {0.03f, 0.03f}, {0.02f, 0.02f}}; smooth(p, n, uv, ft[a], tint, emit);
    }
}
void DynMesh::extrude(const mat4& m, std::initializer_list<vec2> side, float half, float bv, int tex, vec3 tint, float uvs, float worn, float emit) {
    const int n = int(side.size()); if (n < 3 || n > 40) return; const vec2* s = side.begin(); vec2 en[40], in[40]; if (detail < 1) bv = 0;
    for (int i = 0; i < n; i++) { vec2 d = s[(i + 1) % n] - s[i]; float l = std::sqrt(d.x * d.x + d.y * d.y) + 1e-9f; en[i] = {d.y / l, -d.x / l}; }
    for (int i = 0; i < n; i++) { vec2 a = en[(i + n - 1) % n], b = en[i], h = a + b; float k = h.x * h.x + h.y * h.y; h = k > 0.3f ? h * (2 / k) : a; in[i] = s[i] - h * bv; }
    auto P = [&](vec2 q, float x) { return m.pt({x, q.y, -q.x}); }; auto D = [&](vec2 q, float x) { return normalize(m.dir({x, q.y, -q.x})); }; auto uv = [&](vec2 q) { return vec2{0.5f + q.x * uvs, 0.5f - q.y * uvs}; };
    // faces: clip ears off the outline
    int id[40], c = n; for (int i = 0; i < n; i++) id[i] = i; auto turn = [](vec2 a, vec2 b, vec2 q) { return (b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x); }; int guard = 200;
    while (c > 2 && guard--) for (int i = 0; i < c; i++) {
        int ia = id[(i + c - 1) % c], ib = id[i], ic = id[(i + 1) % c]; vec2 a = in[ia], b = in[ib], q = in[ic]; if (turn(a, b, q) <= 0 && c > 3) continue; bool clear = true; for (int j = 0; j < c && clear; j++) { int k = id[j]; if (k == ia || k == ib || k == ic) continue; vec2 t = in[k]; if (turn(a, b, t) > 0 && turn(b, q, t) > 0 && turn(q, a, t) > 0) clear = false; } if (!clear) continue;
        for (float x : {half, -half}) { vec3 nn = D({0, 0}, x > 0 ? 1.f : -1.f); vec3 p[4] = {P(a, x), P(x > 0 ? b : q, x), P(x > 0 ? q : b, x), P(a, x)}, nr[4] = {nn, nn, nn, nn}; vec2 t[4] = {uv(a), uv(x > 0 ? b : q), uv(x > 0 ? q : b), uv(a)}; smooth(p, nr, t, tex, tint, emit); }
        for (int j = i; j + 1 < c; j++) id[j] = id[j + 1]; c--; break;
    }
    float run = 0; for (int i = 0; i < n; i++) {
        int j = (i + 1) % n; vec2 e = en[i], pe = en[(i + n - 1) % n], ne = en[j]; auto soft_ = [](vec2 a, vec2 b) { return a.x * b.x + a.y * b.y > 0.80f ? a + b : b; }; vec2 n0 = soft_(pe, e), n1 = soft_(ne, e); vec2 d = s[j] - s[i]; float l = std::sqrt(d.x * d.x + d.y * d.y), hx = half - bv;
        { vec3 p[4] = {P(s[i], -hx), P(s[j], -hx), P(s[j], hx), P(s[i], hx)}, nr[4] = {D(n0, 0), D(n1, 0), D(n1, 0), D(n0, 0)}; vec2 t[4] = {{run * uvs, 0.5f - hx * uvs}, {(run + l) * uvs, 0.5f - hx * uvs}, {(run + l) * uvs, 0.5f + hx * uvs}, {run * uvs, 0.5f + hx * uvs}}; smooth(p, nr, t, tex, tint, emit); }
        if (bv > 0) for (float x : {1.f, -1.f}) { vec3 p[4] = {P(s[i], hx * x), P(s[j], hx * x), P(in[j], half * x), P(in[i], half * x)}, f = D({0, 0}, x), nr[4] = {D(n0, 0), D(n1, 0), f, f}; vec2 t[4] = {uv(s[i]), uv(s[j]), uv(in[j]), uv(in[i])}; if (x < 0) { std::swap(p[1], p[3]); std::swap(nr[1], nr[3]); std::swap(t[1], t[3]); } smooth(p, nr, t, tex, tint * worn, emit); }
        run += l;
    }
}
void DynMesh::ribbon(const mat4& m, std::initializer_list<vec2> path, float half, float th, int tex, vec3 tint) {
    const vec2* s = path.begin(); const int n = int(path.size()); auto nor = [&](int i) { vec2 a = s[std::max(0, i - 1)], b = s[std::min(n - 1, i + 1)], d = b - a; float l = std::sqrt(d.x * d.x + d.y * d.y) + 1e-9f; return vec2{-d.y / l, d.x / l} * (th * 0.5f); };
    for (int i = 0; i + 1 < n; i++) { vec2 a = nor(i), b = nor(i + 1); extrude(m, {s[i] - a, s[i + 1] - b, s[i + 1] + b, s[i] + a}, half, th * 0.25f, tex, tint); }
}
void DynMesh::cyl(const mat4& m, float r0, float r1, float y0, float y1, int n, int tex, vec3 tint, float emit, bool capped, int capTex) {
    if (capTex < 0) capTex = tex;
    if (detail > 1) n = std::max(n, std::max(r0, r1) > 0.03f ? 20 : 12); else if (detail < 0) n = std::min(n, 5);
    vec3 ct = m.pt({0, y1, 0}), cb = m.pt({0, y0, 0}); float sl = (r0 - r1) / std::max(1e-4f, y1 - y0);
    for (int i = 0; i < n; i++) {
        float a = 2 * PI * i / n, b = 2 * PI * (i + 1) / n, ca = std::cos(a), sa = std::sin(a), cc = std::cos(b), sb = std::sin(b);
        vec3 p[4] = {m.pt({r0 * ca, y0, -r0 * sa}), m.pt({r0 * cc, y0, -r0 * sb}), m.pt({r1 * cc, y1, -r1 * sb}), m.pt({r1 * ca, y1, -r1 * sa})}; vec3 na = normalize(m.dir({ca, sl, -sa})), nb = normalize(m.dir({cc, sl, -sb})), nr[4] = {na, nb, nb, na};
        vec2 uv[4] = {{i / float(n), 1}, {(i + 1) / float(n), 1}, {(i + 1) / float(n), 0}, {i / float(n), 0}}; smooth(p, nr, uv, tex, tint, emit);
        if (capped) { vec2 u[4] = {{0.5f, 0.5f}, {0.5f + 0.5f * ca, 0.5f + 0.5f * sa}, {0.5f + 0.5f * cc, 0.5f + 0.5f * sb}, {0.5f, 0.5f}}; vec2 w[4] = {u[0], u[2], u[1], u[0]}; if (r1 > 1e-3f) quad(ct, p[3], p[2], ct, u, capTex, tint, emit); if (r0 > 1e-3f) quad(cb, p[1], p[0], cb, w, capTex, tint, emit); }
    }
}
void DynMesh::sphere(const mat4& m, float r, int n, int tex, vec3 tint, float emit) {
    if (detail > 1) n = std::max(n, 16); else if (detail < 0) n = std::min(n, 6);
    int h = std::max(3, n / 2);
    auto D = [&](int i, int j) { float a = 2 * PI * i / n, b = PI * j / h; return vec3{std::sin(b) * std::sin(a), std::cos(b), std::sin(b) * std::cos(a)}; };
    // The texture faces -Z once around the front half.
    for (int j = 0; j < h; j++) for (int i = 0; i < n; i++) { vec3 d[4] = {D(i, j + 1), D(i + 1, j + 1), D(i + 1, j), D(i, j)}, p[4], q[4]; vec2 uv[4]; for (int k = 0; k < 4; k++) { p[k] = m.pt(d[k] * r); q[k] = normalize(m.dir(d[k])); uv[k] = {0.5f - d[k].x * 0.5f, 0.5f - d[k].y * 0.5f}; } smooth(p, q, uv, tex, tint, emit); }
}
// The dark under a car: solid between the wheels, soft where it comes out from under the sills.
void DynMesh::under(const mat4& b, float hw, float hl, float s) {
    const int N = 24; const float out[4] = {-0.20f, 0.02f, 0.22f, 0.55f}, al[4] = {1, 0.80f, 0.28f, 0};
    auto at = [&](int ring, int i) { const float a = 2 * PI * (float(i) + 0.5f) / N, c = std::cos(a), n = std::sin(a), r = 0.34f + out[ring]; Vert q{b.pt({(c >= 0 ? 1.f : -1.f) * (hw - 0.34f) + c * r, 0.014f, (n >= 0 ? 1.f : -1.f) * (hl - 0.34f) + n * r}), {0, 1, 0}, {0, 0}, {0, 0, -2}, {0, 0, 0, s * al[ring]}, float(T_SHADOW), 0}; return q; };
    Vert mid = at(0, 0); mid.p = b.pt({0, 0.014f, 0});
    for (int i = 0; i < N; i++) { v.insert(v.end(), {mid, at(0, i), at(0, i + 1)}); for (int k = 0; k < 3; k++) { const Vert p = at(k, i), q = at(k, i + 1), t = at(k + 1, i), u = at(k + 1, i + 1); v.insert(v.end(), {p, t, u, p, u, q}); } }
}
void DynMesh::shadow(vec3 p, float r, float s) {
    for (int i = 0; i < 10; i++) {
        float a = 2 * PI * i / 10, b = 2 * PI * (i + 1) / 10; vec3 q = p + vec3{std::cos(a), 0, -std::sin(a)} * r, t = p + vec3{std::cos(b), 0, -std::sin(b)} * r;
        Vert c{p, {0, 1, 0}, {0, 0}, {0, 0, -2}, {0, 0, 0, s}, float(T_SHADOW), 0}, d = c, e = c; d.p = q; d.col[3] = 0; e.p = t; e.col[3] = 0; v.insert(v.end(), {c, d, e});
    }
}

// ================================================================ Ui
void Ui::grad(float x, float y, float rw, float rh, vec3 t, vec3 b, float a, float a2) {
    if (a2 < 0) a2 = a;
    V p[4] = {{x, y, -1, -1, t.x, t.y, t.z, a}, {x + rw, y, -1, -1, t.x, t.y, t.z, a}, {x + rw, y + rh, -1, -1, b.x, b.y, b.z, a2}, {x, y + rh, -1, -1, b.x, b.y, b.z, a2}};
    v.insert(v.end(), {p[0], p[1], p[2], p[0], p[2], p[3]});
}
void Ui::rect(float x, float y, float rw, float rh, vec3 c, float a) { grad(x, y, rw, rh, c, c, a); }
void Ui::line(float x0, float y0, float x1, float y1, float t, vec3 c, float a) {
    float dx = x1 - x0, dy = y1 - y0, l = std::sqrt(dx * dx + dy * dy); if (l < 1e-4f) return; float nx = -dy / l * t / 2, ny = dx / l * t / 2;
    auto P = [&](float x, float y) { return V{x, y, -1, -1, c.x, c.y, c.z, a}; };
    V p[4] = {P(x0 + nx, y0 + ny), P(x1 + nx, y1 + ny), P(x1 - nx, y1 - ny), P(x0 - nx, y0 - ny)}; v.insert(v.end(), {p[0], p[1], p[2], p[0], p[2], p[3]});
}
void Ui::text(const std::string& s, float x, float y, float size, vec3 c, float a) {
    const float k = size * 0.80f / 58, e = 100 / 1024.f;  // the cell is 100 pixels, a capital 58
    for (char ch : s) {
        const int g = ch - 32; if (g > 0 && g < 95) {
            const float u = (g % 10) * e, w = (g / 10) * e, X = x - 14 * k, Y = y + size * 0.90f - 76 * k, q = 100 * k;
            V p[4] = {{X, Y, u, w, c.x, c.y, c.z, a}, {X + q, Y, u + e, w, c.x, c.y, c.z, a}, {X + q, Y + q, u + e, w + e, c.x, c.y, c.z, a}, {X, Y + q, u, w + e, c.x, c.y, c.z, a}};
            v.insert(v.end(), {p[0], p[1], p[2], p[0], p[2], p[3]});
        }
        x += advance(ch, size);
    }
}
void Ui::shadowText(const std::string& s, float x, float y, float size, vec3 c, float a) { float o = std::max(1.5f, size * 0.08f); text(s, x + o, y + o, size, {0, 0, 0}, a * 0.85f); text(s, x, y, size, c, a); }
void Ui::center(const std::string& s, float cx, float y, float size, vec3 c, float a) { shadowText(s, cx - width(s, size) / 2, y, size, c, a); }

// ================================================================ Renderer
bool Renderer::init(std::string& err) {
    g_err.clear();
    progWorld = program(WORLD_VS, WORLD_FS, true, ("#define POSTER0 " + std::to_string(int(S_POSTER1)) + ".\n#define GLASSTEX " + std::to_string(int(T_GLASS)) + ".\n#define GRAVELTEX " + std::to_string(int(T_ROOF_GRAVEL)) + ".\n#define LAYERS " + std::to_string(int(T_COUNT)) + "\n").c_str()); progSkin = program(SKIN_VS, WORLD_FS, true, ("#define SKIN\n#define PLATETEX " + std::to_string(int(S_PLATES) - SIGN_BASE) + ".\n#define LAYERS " + std::to_string(int(T_COUNT)) + "\n#define GRIMETEX " + std::to_string(int(T_PLASTER)) + ".\n#define HAIRTEX " + std::to_string(int(T_HAIR)) + ".\n#define HUMANTEX " + std::to_string(int(T_HUMAN)) + ".\n#define GLOWTEX " + std::to_string(int(T_GLOW)) + ".\n#define CAR_SPAN " + std::to_string(CAR_SPAN) + "\n#define CAR_WIDE " + std::to_string(CAR_WIDE) + "\n").c_str()); progSky = program(SKY_VS, SKY_FS, true); progSprite = program(SPRITE_VS, SPRITE_FS, true);
    progDown = program(POST_VS, DOWN_FS, false); progResolve = program(POST_VS, RESOLVE_FS, false); progUp = program(POST_VS, UP_FS, false); progFinal = program(POST_VS, FINAL_FS, false); progAir = program(POST_VS, AIR_FS, false); progBlur = program(POST_VS, BLUR_FS, false); progUi = program(UI_VS, UI_FS, false);
    progDepth = program(DEPTH_VS, DEPTH_FS, false); progDepthSkin = program(DEPTH_SKIN_VS, "void main(){}", false); progRain = program(RAIN_VS, RAIN_FS, false); progSplash = program(SPLASH_VS, SPLASH_FS, false);
    if (!g_err.empty()) { err = g_err; return false; }
    glGenVertexArrays(1, &vaoWorld); glGenBuffers(1, &vboWorld); glGenBuffers(1, &iboWorld);
    glGenVertexArrays(1, &vaoDyn); glGenBuffers(1, &vboDyn); glGenVertexArrays(1, &vaoSprite); glGenBuffers(1, &vboSprite); glGenVertexArrays(1, &vaoUi); glGenBuffers(1, &vboUi); glGenVertexArrays(1, &vaoEmpty);
    auto attr = [](int i, int n, int stride, size_t off) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, n, GL_FLOAT, GL_FALSE, stride, (void*)off); };
    for (int k = 0; k < 2; k++) {
        glBindVertexArray(k ? vaoDyn : vaoWorld); glBindBuffer(GL_ARRAY_BUFFER, k ? vboDyn : vboWorld); int s = sizeof(Vert);
        attr(0, 3, s, offsetof(Vert, p)); attr(1, 3, s, offsetof(Vert, n)); attr(2, 2, s, offsetof(Vert, uv)); attr(3, 3, s, offsetof(Vert, lm)); attr(4, 4, s, offsetof(Vert, col)); attr(5, 2, s, offsetof(Vert, tex));
        if (!k) glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, iboWorld);
    }
    glBindVertexArray(vaoSprite); glBindBuffer(GL_ARRAY_BUFFER, vboSprite); attr(0, 3, 52, 0); attr(1, 2, 52, 12); attr(2, 4, 52, 20); attr(3, 1, 52, 36); attr(4, 3, 52, 40);
    glBindVertexArray(vaoUi); glBindBuffer(GL_ARRAY_BUFFER, vboUi); attr(0, 4, 32, 0); attr(1, 4, 32, 16);
    glBindVertexArray(0);
    // Shadow maps: one stack for the building, one for what moves, and a cube around the brightest flash.
    glGenFramebuffers(1, &fboShade); glGenSamplers(1, &sampRaw); for (GLenum k : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glSamplerParameteri(sampRaw, k, GL_NEAREST); glSamplerParameteri(sampRaw, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glSamplerParameteri(sampRaw, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); glSamplerParameteri(sampRaw, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    auto cmp = [](GLenum t) { for (GLenum k : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(t, k, GL_LINEAR); for (GLenum k : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R}) glTexParameteri(t, k, GL_CLAMP_TO_EDGE); glTexParameteri(t, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glTexParameteri(t, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL); };
    for (int k = 0; k < 2; k++) { unsigned& t = k ? texShD : texShS; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D_ARRAY, t); glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT32F, SHADE_SIZE, SHADE_SIZE, SHADES + 1, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr); cmp(GL_TEXTURE_2D_ARRAY); }
    glGenTextures(1, &texCube); glBindTexture(GL_TEXTURE_CUBE_MAP, texCube); for (int i = 0; i < 6; i++) glTexImage2D(GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i), 0, GL_DEPTH_COMPONENT32F, CUBE_SIZE, CUBE_SIZE, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr); cmp(GL_TEXTURE_CUBE_MAP);
    std::vector<uint8_t> font; fontAtlas(font);
    glGenTextures(1, &texFont); glBindTexture(GL_TEXTURE_2D, texFont); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 1024, 1024, 0, GL_RED, GL_UNSIGNED_BYTE, font.data()); glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return true;
}
void Renderer::uploadTextures(const TextureData& t) {
    auto up = [](GLuint& id, int w, int h, int n, const uint8_t* d, bool rep, bool srgb = true) {
        glGenTextures(1, &id); glBindTexture(GL_TEXTURE_2D_ARRAY, id);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, w, h, n, 0, GL_RGBA, GL_UNSIGNED_BYTE, d); glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        int wrap = rep ? GL_REPEAT : GL_CLAMP_TO_EDGE; glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, wrap); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, wrap);
        glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE /* anisotropy */, 8.0f);
    };
    up(texTiles, TILE_SIZE, TILE_SIZE, T_COUNT, t.tiles.data(), true); up(texSigns, SIGN_W, SIGN_H, int(t.signs.size() / (size_t(SIGN_W) * SIGN_H * 4)), t.signs.data(), false); up(texPosters, POSTER_W, POSTER_H, POSTERS, t.posters.data(), false); up(texNorm, TILE_SIZE, TILE_SIZE, T_COUNT, t.norm.data(), true, false);
    up(texDetail, TEX_SIZE, TEX_SIZE, DETAILS, t.detail.data(), true, false); layerInfo = t.layer;
    glGenTextures(1, &texHigh); glBindTexture(GL_TEXTURE_2D_ARRAY, texHigh); glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R8, TILE_SIZE, TILE_SIZE, T_COUNT, 0, GL_RED, GL_UNSIGNED_BYTE, t.high.data()); glGenerateMipmap(GL_TEXTURE_2D_ARRAY); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    for (GLuint P : {progWorld, progSkin}) { glUseProgram(P); glUniform2fv(U(P, "uLay"), T_COUNT, layerInfo.data()); glUniform1i(U(P, "uHigh"), 12); glUniform1i(U(P, "uDet"), 13); }
    glGenTextures(1, &texNoise); glBindTexture(GL_TEXTURE_2D, texNoise); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, TEX_SIZE, TEX_SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, t.noise.data()); glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameterf(GL_TEXTURE_2D, 0x84FE, 8.0f);
    while (glGetError()) {}
}
void Renderer::uploadWorld(const World& w) {
    std::vector<Vert> v; std::vector<uint32_t> ix; v.reserve(w.quads.size() * 4); ix.reserve(w.quads.size() * 6);
    std::vector<std::pair<int, const Quad*>> order; order.reserve(w.quads.size());
    for (auto& q : w.quads) if (!q.hidden) { vec3 c = (q.p[0] + q.p[2]) * 0.5f; int x = int(std::floor((c.x + 200) / 14)), y = c.y < -1 ? 0 : c.y < 5 ? 1 : c.y < 14 ? 2 : 3, z = int(std::floor((c.z + 200) / 14));
        float edge = 0; for (int i = 0; i < 4; i++) edge = std::max(edge, length(q.p[(i + 1) & 3] - q.p[i])); const int fine = q.emit > 0 || q.tex == T_LED ? 0 : edge < 0.05f ? 2 : edge < 0.11f ? 1 : 0;  // crumbs that shrink below a pixel or two far away
        order.push_back({((x * 64 + z) * 4 + y) * 3 + fine, &q}); }
    std::stable_sort(order.begin(), order.end(), [](auto& a, auto& b) { return a.first < b.first; }); chunks.clear(); for (auto& k : shadeKey) k = 0; int last = -1;
    for (auto& [key, qp] : order) { const Quad& q = *qp;
        if (key != last) { last = key; chunks.push_back({q.p[0], q.p[0], int(ix.size()), 0, key % 3}); } Chunk& ch = chunks.back(); ch.count += 6; for (auto& p : q.p) { ch.lo = vmin(ch.lo, p); ch.hi = vmax(ch.hi, p); }
        uint32_t b = uint32_t(v.size()); float x0 = (q.lx + 0.5f) / LM_SIZE, y0 = (q.ly + 0.5f) / LM_SIZE, x1 = (q.lx + q.lw - 0.5f) / LM_SIZE, y1 = (q.ly + q.lh - 0.5f) / LM_SIZE;
        float lu[4] = {x0, x1, x1, x0}, lv[4] = {y0, y0, y1, y1};
        for (int i = 0; i < 4; i++) v.push_back({q.p[i], q.round ? q.vn[i] : q.n, q.uv[i], {lu[i], lv[i], float(q.page)}, {q.tint.x, q.tint.y, q.tint.z, q.emit}, float(q.tex), float(q.mat)});
        ix.insert(ix.end(), {b, b + 1, b + 2, b, b + 2, b + 3});
    }
    worldIdx = int(ix.size());
    glBindVertexArray(vaoWorld); glBindBuffer(GL_ARRAY_BUFFER, vboWorld); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vert), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, iboWorld); glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * 4, ix.data(), GL_STATIC_DRAW); glBindVertexArray(0);
    auto atlas = [&](GLuint& id, const std::vector<std::vector<uint32_t>>& pages, GLint fmt, GLenum layout, GLenum type) {
        if (!id) glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D_ARRAY, id); glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, fmt, LM_SIZE, LM_SIZE, int(pages.size()), 0, layout, type, nullptr);
        for (size_t i = 0; i < pages.size(); i++) glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, int(i), LM_SIZE, LM_SIZE, 1, layout, type, pages[i].data());
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    rainMap();
    atlas(texLM, w.pages, GL_RGB9_E5, GL_RGB, GL_UNSIGNED_INT_5_9_9_9_REV); atlas(texLD, w.dirPages, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
}
// Bodies on the graphics card: the same as SkinVert in 40 bytes instead of 56.
struct TightVert { vec3 p; int16_t n[4]; uint16_t paint[4], tm[2]; uint8_t bone[4], weight[4]; };
static uint16_t half(float f) { uint32_t u; std::memcpy(&u, &f, 4); const uint32_t s = (u >> 16) & 0x8000; const int e = int((u >> 23) & 255) - 112; if (e <= 0) return uint16_t(s); if (e >= 31) return uint16_t(s | 0x7BFF); return uint16_t(std::min(s | uint32_t(e) << 10 | ((u >> 13) & 1023), s | 0x7BFFu) + (((u >> 12) & 1) && ((uint32_t(e) << 10 | ((u >> 13) & 1023)) < 0x7BFF))); }
void Renderer::uploadBodies(const std::vector<SculptMesh>& b) {
    static_assert(sizeof(TightVert) == 40);
    for (auto& m : b) {
        std::vector<TightVert> t(m.v.size()); parallelFor(int(t.size()), 4096, [&](int i) { const SkinVert& a = m.v[size_t(i)]; TightVert& o = t[size_t(i)]; o.p = a.p; const vec3 n = normalize(a.n); for (int k = 0; k < 3; k++) o.n[k] = int16_t(clampv(n[k], -1.f, 1.f) * 32767); o.n[3] = 0; o.paint[0] = half(a.ao); for (int k = 0; k < 3; k++) o.paint[k + 1] = half(a.paint[k]); o.tm[0] = half(a.tex); o.tm[1] = half(a.scale); std::memcpy(o.bone, a.bone, 4); std::memcpy(o.weight, a.weight, 4); });
        Skin s; glGenVertexArrays(1, &s.vao); glGenBuffers(1, &s.vbo); glGenBuffers(1, &s.ibo); glBindVertexArray(s.vao); const int st = sizeof(TightVert);
        glBindBuffer(GL_ARRAY_BUFFER, s.vbo); glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(t.size() * sizeof(TightVert)), t.data(), GL_STATIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, s.ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(m.ix.size() * 4), m.ix.data(), GL_STATIC_DRAW);
        auto attr = [&](GLuint i, int n, GLenum ty, bool norm, size_t off) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, n, ty, norm, st, (void*)off); };
        attr(0, 3, GL_FLOAT, false, offsetof(TightVert, p)); attr(1, 3, GL_SHORT, true, offsetof(TightVert, n)); attr(2, 4, GL_HALF_FLOAT, false, offsetof(TightVert, paint)); attr(3, 2, GL_HALF_FLOAT, false, offsetof(TightVert, tm)); attr(4, 4, GL_UNSIGNED_BYTE, false, offsetof(TightVert, bone)); attr(5, 4, GL_UNSIGNED_BYTE, true, offsetof(TightVert, weight));
        for (int i = 0; i < LODS; i++) { s.first[i] = m.first[i]; s.count[i] = m.count[i]; } s.bones = m.bones; skins.push_back(s);
    }
    glBindVertexArray(0);
}
// Expects the skin program to be set up for this pass.
void Renderer::drawActors(const std::vector<Actor>& list, const mat4& vp, vec3 eye, int coarser) {
    glUniformMatrix4fv(U(progSkin, "uVP"), 1, GL_FALSE, vp.m); const GLint ub = U(progSkin, "uB"), ua = U(progSkin, "uAmb"), uo = U(progSkin, "uOct"), ut = U(progSkin, "uTint"), u2 = U(progSkin, "uAmb2"), ue = U(progSkin, "uEnds"), uc = U(progSkin, "uCar"), uk = U(progSkin, "uCoat"), uy = U(progSkin, "uCarEye"), ucb = U(progSkin, "uCab"), upl = U(progSkin, "uPlate");
    const GLint uf = U(progSkin, "uBurn");
    for (auto& a : list) { glUniform4f(uf, a.burnP.x, a.burnP.y, a.burnP.z, a.burn); const Skin& s = skins[size_t(a.mesh)]; const int l = std::min(LODS - 1, a.lod + coarser); glUniformMatrix4fv(ub, s.bones, GL_FALSE, a.bone[0].m); glUniform3fv(ua, 6, &a.amb[0].x); glUniform2f(uo, a.oct.x, a.oct.y); glUniform3f(ut, a.tint.x, a.tint.y, a.tint.z); glUniform1f(uc, float(a.car)); if (a.car >= 0) { glUniform3fv(u2, 6, &a.amb2[0].x); glUniform2f(ue, a.ends.x, a.ends.y); glUniform4f(uk, a.coat.x, a.coat.y, a.coat.z, a.lamps); const CarCab c = carCab((a.car - SIGN_COUNT) / CAR_VIEWS); const vec3 e = rigidInverse(a.bone[0]).pt(eye); glUniform3f(uy, e.x, e.y, e.z); glUniform4f(ucb, c.front, c.rear, c.belt, c.roof); glUniform4f(upl, c.plateF, c.plateR, c.half, c.wide); } else glUniform2f(ue, 1e6f, 1e6f + 1); glBindVertexArray(s.vao); glDrawElements(GL_TRIANGLES, s.count[l], GL_UNSIGNED_INT, (void*)(size_t(s.first[l]) * 4)); }
}
// Small parts are left out where they are too far from the eye to be seen; a lamp (no eye) leaves out only the smallest.
void Renderer::drawWorld(const mat4& vp, const vec3* eye, float reach) {
    const Planes pl(vp); static std::vector<GLsizei> n; static std::vector<const void*> at; n.clear(); at.clear();
    static const float SEEN[3] = {1e9f, 42, 18};
    for (auto& c : chunks) if (c.fine && (eye ? length(vmax(vmax(c.lo - *eye, *eye - c.hi), vec3{0, 0, 0})) > SEEN[c.fine] * reach : c.fine > 1)) continue; else if (pl.box(c.lo, c.hi)) { const void* o = (void*)(size_t(c.first) * 4); if (!n.empty() && (const char*)at.back() + size_t(n.back()) * 4 == (const char*)o) n.back() += c.count; else { n.push_back(c.count); at.push_back(o); } }
    glBindVertexArray(vaoWorld); if (!n.empty()) glMultiDrawElements(GL_TRIANGLES, n.data(), GL_UNSIGNED_INT, at.data(), GLsizei(n.size()));
}
// Everything that stops light, seen from a lamp.
void Renderer::drawDepth(const Frame& f, const mat4& vp, bool world, bool cars, bool moving) {
    glUseProgram(progDepth); glUniformMatrix4fv(U(progDepth, "uVP"), 1, GL_FALSE, vp.m); glUniform1i(U(progDepth, "uTiles"), 0);
    if (world) drawWorld(vp);
    if (moving) drawLoose(vp);
    if (f.actors.empty()) return;
    const Planes pl(vp); glUseProgram(progDepthSkin); glUniformMatrix4fv(U(progDepthSkin, "uVP"), 1, GL_FALSE, vp.m); const GLint ub = U(progDepthSkin, "uB");
    for (auto& a : f.actors) { if (a.car >= 0 ? !cars : !moving) continue; if (!pl.ball(a.bone[0].pt({0, 0.4f, 0}), 3.4f)) continue; const Skin& s = skins[size_t(a.mesh)]; const int l = std::min(LODS - 1, a.car >= 0 ? 3 : a.lod + 3); glUniformMatrix4fv(ub, s.bones, GL_FALSE, a.bone[0].m); glBindVertexArray(s.vao); glDrawElements(GL_TRIANGLES, s.count[l], GL_UNSIGNED_INT, (void*)(size_t(s.first[l]) * 4)); }
}
// Loose things come one after the other, so any run of neighbouring triangles is a small lump: each view draws only the lumps it can see.
void Renderer::sendLoose(const Frame& f) {
    loose.clear(); if (f.solid.v.empty()) return; const auto& v = f.solid.v;
    glBindVertexArray(vaoDyn); glBindBuffer(GL_ARRAY_BUFFER, vboDyn); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vert), v.data(), GL_STREAM_DRAW);
    for (size_t i = 0; i < v.size(); i += 384) { Chunk c{v[i].p, v[i].p, int(i), int(std::min<size_t>(384, v.size() - i))}; for (int k = 1; k < c.count; k++) { const vec3 p = v[i + size_t(k)].p; c.lo = vmin(c.lo, p); c.hi = vmax(c.hi, p); } loose.push_back(c); }
}
void Renderer::drawLoose(const mat4& vp) {
    const Planes pl(vp); static std::vector<GLint> at; static std::vector<GLsizei> n; at.clear(); n.clear();
    for (auto& c : loose) if (pl.box(c.lo, c.hi)) { if (!at.empty() && at.back() + n.back() == c.first) n.back() += c.count; else { at.push_back(c.first); n.push_back(c.count); } }
    glBindVertexArray(vaoDyn); if (!n.empty()) glMultiDrawArrays(GL_TRIANGLES, at.data(), n.data(), GLsizei(n.size()));
}
void Renderer::shadowPass(const Frame& f, const mat4& seen) {
    glBindFramebuffer(GL_FRAMEBUFFER, fboShade); glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE); glViewport(0, 0, SHADE_SIZE, SHADE_SIZE); glDisable(GL_CULL_FACE); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.6f, 4); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, texTiles);
    auto layer = [&](unsigned tex, int i) { glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, tex, 0, i); glClear(GL_DEPTH_BUFFER_BIT); };
    // Lamps, walls and parked cars stay where they are, so that half of each shadow map is kept until one of them changes. A lamp holds on to its slot while it is in use.
    auto mix = [](uint64_t h, const float* v, int n) { for (int i = 0; i < n; i++) { uint32_t b; std::memcpy(&b, v + i, 4); h = (h ^ b) * 1099511628211ull; } return h; };
    auto lampKey = [&](const Shade& s) { return mix(mix(mix(14695981039346656037ull, &s.p.x, 3), &s.aim.x, 3), std::array<float, 2>{s.r, s.fov}.data(), 2); };
    const size_t ns = std::min<size_t>(SHADES, f.shades.size()); lit.assign(ns, Shade{}); std::vector<int> from(ns, -1); std::vector<bool> put(ns, false);
    for (size_t i = 0; i < ns; i++) for (size_t k = 0; k < ns; k++) if (from[k] < 0 && !put[i] && lampKey(f.shades[i]) == lampOf[k]) { from[k] = int(i); put[i] = true; }
    for (size_t i = 0; i < ns; i++) if (!put[i]) for (size_t k = 0; k < ns; k++) if (from[k] < 0) { from[k] = int(i); break; }
    for (size_t k = 0; k < ns; k++) { lit[k] = f.shades[size_t(from[k])]; lampOf[k] = lampKey(lit[k]); }
    for (size_t i = 0; i < ns; i++) { const Shade& s = lit[i]; shadeVP[i] = mPerspective(s.fov, 1, SHADE_NEAR, s.r) * lookTo(s.p, s.aim, std::fabs(s.aim.y) > 0.9f ? vec3{1, 0, 0} : vec3{0, 1, 0}); uint64_t key = lampOf[i]; const Planes cone(shadeVP[i]); for (auto& a : f.actors) if (a.car >= 0 && cone.ball(a.bone[0].pt({0, 0.4f, 0}), 3.4f)) key = mix(key, a.bone[0].m, 16) + uint64_t(a.mesh);
        if (key != shadeKey[i]) { shadeKey[i] = key; layer(texShS, int(i)); drawDepth(f, shadeVP[i], true, true, false); } layer(texShD, int(i)); drawDepth(f, shadeVP[i], false, false, true); }
    if (f.torch) { shadeVP[SHADES] = mPerspective(64 * DEG, 1, SHADE_NEAR, 32) * lookTo(f.torchP, f.torchD, {0, 1, 0}); layer(texShS, SHADES); drawDepth(f, shadeVP[SHADES], true, true, true); }
    if (f.hero && !f.lights.empty()) {
        glViewport(0, 0, CUBE_SIZE, CUBE_SIZE); const DLight& l = f.lights[0]; const mat4 pr = mPerspective(90 * DEG, 1, CUBE_NEAR, l.r); const vec3 F[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}, UP[6] = {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0}};
        const Planes view(seen);
        for (int i = 0; i < 6; i++) { glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i), texCube, 0); glClear(GL_DEPTH_BUFFER_BIT);
            vec3 lo = l.p, hi = l.p; const vec3 side = cross(F[i], UP[i]); for (float a : {-1.f, 1.f}) for (float b : {-1.f, 1.f}) { const vec3 q = l.p + (F[i] + side * a + UP[i] * b) * l.r; lo = vmin(lo, q); hi = vmax(hi, q); } if (!view.box(lo, hi)) continue;  // that way nothing is on screen
            drawDepth(f, pr * lookTo(l.p, F[i], UP[i]), true, true, true); }
    }
    glDisable(GL_POLYGON_OFFSET_FILL); glEnable(GL_CULL_FACE);
}
// The roofs of the city from straight above: what is below them stays dry.
void Renderer::rainMap() {
    const int R = 2048; if (!texRain) glGenTextures(1, &texRain); glBindTexture(GL_TEXTURE_2D, texRain); glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, R, R, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr); for (GLenum k : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, k, GL_NEAREST); for (GLenum k : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, k, GL_CLAMP_TO_EDGE);
    mat4 m; std::memset(m.m, 0, sizeof m.m); m.m[0] = 2 / 160.f; m.m[12] = -10 * 2 / 160.f; m.m[9] = 2 / 160.f; m.m[6] = -2 / 92.f; m.m[14] = 160 / 92.f - 1; m.m[15] = 1;  // x -70..90, z -80..80, y 80 down to -12
    glBindFramebuffer(GL_FRAMEBUFFER, fboShade); glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, texRain, 0); glViewport(0, 0, R, R); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE); glDisable(GL_CULL_FACE); glClear(GL_DEPTH_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, texTiles); glUseProgram(progDepth); glUniformMatrix4fv(U(progDepth, "uVP"), 1, GL_FALSE, m.m); glUniform1i(U(progDepth, "uTiles"), 0); drawWorld(m); glEnable(GL_CULL_FACE); glBindVertexArray(0);
}
// Falling drops and the little crowns where they land. Everything is worked out on the graphics chip from the time.
void Renderer::drawRain(const Frame& f, const mat4& vp, int h) {
    if (f.rain <= 0) return; std::vector<float> gp, gc; const int n = std::min<int>(24, int(f.glow.size())); for (int i = 0; i < n; i++) { auto& l = f.glow[size_t(i)]; gp.insert(gp.end(), {l.p.x, l.p.y, l.p.z, l.r}); gc.insert(gc.end(), {l.c.x, l.c.y, l.c.z}); }
    glBindVertexArray(vaoEmpty); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, texRain);
    for (GLuint P : {progRain, progSplash}) { glUseProgram(P); glUniformMatrix4fv(U(P, "uVP"), 1, GL_FALSE, vp.m); glUniform3f(U(P, "uEye"), f.eye.x, f.eye.y, f.eye.z); glUniform1f(U(P, "uTime"), f.time); glUniform1f(U(P, "uPix"), 1.f / float(h)); glUniform1i(U(P, "uRain"), 0); glUniform1i(U(P, "uNG"), n); glUniform4f(U(P, "uTP"), f.torchP.x, f.torchP.y, f.torchP.z, f.torch ? 1.f : 0.f); glUniform3f(U(P, "uTD"), f.torchD.x, f.torchD.y, f.torchD.z); if (f.hero && !f.lights.empty()) { const DLight& l = f.lights[0]; glUniform4f(U(P, "uHP"), l.p.x, l.p.y, l.p.z, l.r); glUniform3f(U(P, "uHC"), l.c.x, l.c.y, l.c.z); } else glUniform4f(U(P, "uHP"), 0, 0, 0, 0); if (n) { glUniform4fv(U(P, "uGP"), n, gp.data()); glUniform3fv(U(P, "uGC"), n, gc.data()); } glDrawArrays(GL_TRIANGLES, 0, 6 * int((P == progRain ? 15000 : 4200) * f.rain)); }
}
static void colorTex(GLuint& t, GLuint& f, int w, int h) {
    if (!t) glGenTextures(1, &t);
    if (!f) glGenFramebuffers(1, &f);
    glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
}
void Renderer::resize(int w, int h) {
    if (w == fbW && h == fbH) return;
    fbW = w; fbH = h;
    if (!fboMs) { glGenFramebuffers(1, &fboMs); glGenTextures(1, &texMs); glGenRenderbuffers(1, &rbDep); glGenRenderbuffers(1, &rbRefl); }
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, texMs); glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, 4, GL_RGBA16F, w, h, GL_TRUE);
    glBindRenderbuffer(GL_RENDERBUFFER, rbDep); glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT32F, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, fboMs);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, texMs, 0); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rbDep);
    colorTex(texHdr, fboHdr, w, h);
    if (!texDep) { glGenTextures(1, &texDep); glGenFramebuffers(1, &fboDep); }
    glBindTexture(GL_TEXTURE_2D, texDep); glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, w, h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    for (GLenum k : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, k, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, fboDep); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, texDep, 0); glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
    airW = std::max(1, w / 2); airH = std::max(1, h / 2); for (int i = 0; i < 2; i++) colorTex(texAir[i], fboAir[i], airW, airH);
    int rw = std::max(1, w / 2), rh = std::max(1, h / 2); colorTex(texRefl, fboRefl, rw, rh); glBindTexture(GL_TEXTURE_2D, texRefl); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glGenerateMipmap(GL_TEXTURE_2D);
    glBindRenderbuffer(GL_RENDERBUFFER, rbRefl); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT32F, rw, rh);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rbRefl);
    int x = w, y = h; for (int i = 0; i < BLOOM; i++) { x = std::max(1, x / 2); y = std::max(1, y / 2); bw[i] = x; bh[i] = y; colorTex(texBloom[i], fboBloom[i], x, y); }
}
void Renderer::drawDyn(const DynMesh& m, bool uploaded) {
    if (m.v.empty()) return;
    glBindVertexArray(vaoDyn); glBindBuffer(GL_ARRAY_BUFFER, vboDyn); if (!uploaded) glBufferData(GL_ARRAY_BUFFER, m.v.size() * sizeof(Vert), m.v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, int(m.v.size()));
}
void Renderer::draw(const Frame& f, const Ui& ui, int outW, int outH, unsigned target) {
    int w, h;
    if (f.retro) { h = 240; w = std::max(1, 240 * outW / std::max(1, outH)); } else { w = std::max(1, int(outW * renderScale)); h = std::max(1, int(outH * renderScale)); }
    resize(w, h);
    float aspect = w / float(h), fy = 2 * std::atan(std::tan(f.fov * DEG / 2) * (9.f / 16.f)) ;
    const float ZN = 0.06f, ZF = 700;
    mat4 proj = mPerspective(fy, aspect, ZN, ZF), view = mView(f.eye, f.yaw, f.pitch, f.roll), vp = proj * view;
    auto skyPass = [&](const mat4& v, bool mirror) {
        glUseProgram(progSky); float t = std::tan(fy / 2);
        vec3 r{v.m[0], v.m[4], v.m[8]}, u{v.m[1], v.m[5], v.m[9]}, b{-v.m[2], -v.m[6], -v.m[10]}; r *= t * aspect; u *= t; (void)mirror;
        glUniform3f(U(progSky, "uRight"), r.x, r.y, r.z); glUniform3f(U(progSky, "uUp"), u.x, u.y, u.z); glUniform3f(U(progSky, "uFwd"), b.x, b.y, b.z);
        glUniform3f(U(progSky, "uSun"), SUN_DIR.x, SUN_DIR.y, SUN_DIR.z); glUniform1f(U(progSky, "uTime"), f.time);
        glDepthMask(GL_FALSE); glDepthFunc(GL_LEQUAL); glDisable(GL_CULL_FACE); glBindVertexArray(vaoEmpty); glDrawArrays(GL_TRIANGLES, 0, 3); glEnable(GL_CULL_FACE); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE);
    };
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE); glDisable(GL_BLEND); sendLoose(f); shadowPass(f, vp);
    auto shadeUniforms = [&](GLuint P) {
        const int n = int(lit.size()); std::vector<float> p, c, k; for (auto& s : lit) { p.insert(p.end(), {s.p.x, s.p.y, s.p.z, s.r}); c.insert(c.end(), {s.c.x, s.c.y, s.c.z}); k.insert(k.end(), {std::tan(s.fov / 2), s.size, SHADE_NEAR, s.weight}); }
        glUniform1i(U(P, "uShS"), 8); glUniform1i(U(P, "uShD"), 9); glUniform1i(U(P, "uShR"), 10); glUniform1i(U(P, "uCube"), 11); glUniform1i(U(P, "uShN"), n); glUniform1i(U(P, "uHero"), f.hero ? 0 : -1); glUniform1i(U(P, "uTorch"), f.torch ? 1 : 0); glUniformMatrix4fv(U(P, "uShVP"), SHADES + 1, GL_FALSE, shadeVP[0].m);
        if (n) { glUniform4fv(U(P, "uShP"), n, p.data()); glUniform3fv(U(P, "uShC"), n, c.data()); glUniform4fv(U(P, "uShK"), n, k.data()); }
        if (f.torch) { glUniform3f(U(P, "uTorchP"), f.torchP.x, f.torchP.y, f.torchP.z); }
        if (f.hero) glUniform2f(U(P, "uCubeNF"), CUBE_NEAR, f.lights[0].r);
        glActiveTexture(GL_TEXTURE14); glBindTexture(GL_TEXTURE_2D, texRain); glUniform1i(U(P, "uRain"), 14); glUniform1f(U(P, "uWet"), f.rain > 0 ? 1.f : 0.f); glActiveTexture(GL_TEXTURE12); glBindTexture(GL_TEXTURE_2D_ARRAY, texHigh); glActiveTexture(GL_TEXTURE13); glBindTexture(GL_TEXTURE_2D_ARRAY, texDetail); glActiveTexture(GL_TEXTURE8); glBindTexture(GL_TEXTURE_2D_ARRAY, texShS); glActiveTexture(GL_TEXTURE9); glBindTexture(GL_TEXTURE_2D_ARRAY, texShD); glActiveTexture(GL_TEXTURE10); glBindTexture(GL_TEXTURE_2D_ARRAY, texShD); glBindSampler(10, sampRaw); glActiveTexture(GL_TEXTURE11); glBindTexture(GL_TEXTURE_CUBE_MAP, texCube); glActiveTexture(GL_TEXTURE0);
    };
    auto worldPass = [&](const mat4& m, vec3 eye, vec4f clip, int rw, int rh, bool refl) {
        for (GLuint P : {progSkin, progWorld}) {
            glUseProgram(P);
            glUniformMatrix4fv(U(P, "uVP"), 1, GL_FALSE, m.m); glUniform4f(U(P, "uClip"), clip.x, clip.y, clip.z, clip.w);
            glUniform1i(U(P, "uTiles"), 0); glUniform1i(U(P, "uSigns"), 1); glUniform1i(U(P, "uLM"), 2); glUniform1i(U(P, "uRefl"), 3); glUniform1i(U(P, "uNorm"), 4); glUniform1i(U(P, "uLD"), 5); glUniform1i(U(P, "uNoise"), 6); glUniform1i(U(P, "uPosters"), 7); glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D_ARRAY, texPosters);
            glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D_ARRAY, texNorm); glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D_ARRAY, texLD); glActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, texNoise);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, texTiles); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D_ARRAY, texSigns);
            glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D_ARRAY, texLM); glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, refl ? texFont : texRefl); glActiveTexture(GL_TEXTURE0);
            glUniform3f(U(P, "uEye"), eye.x, eye.y, eye.z); glUniform2f(U(P, "uRes"), float(rw), float(rh)); glUniform1f(U(P, "uTime"), f.time);
            glUniform3f(U(P, "uSun"), SUN_DIR.x, SUN_DIR.y, SUN_DIR.z); glUniform1f(U(P, "uReflY"), f.reflectY); glUniform1i(U(P, "uReflOn"), (!refl && f.reflect) ? 1 : 0);
            glUniform1i(U(P, "uBlend"), 0); glUniform1i(U(P, "uGun"), 0); glUniform1i(U(P, "uLite"), refl ? 1 : 0);
            int n = std::min<int>(24, int(f.lights.size())); std::vector<float> lp, lc;
            for (int i = 0; i < n; i++) { auto& l = f.lights[i]; lp.insert(lp.end(), {l.p.x, l.p.y, l.p.z, l.r}); lc.insert(lc.end(), {l.c.x, l.c.y, l.c.z}); }
            glUniform1i(U(P, "uNL"), n); if (n) { glUniform4fv(U(P, "uLP"), n, lp.data()); glUniform3fv(U(P, "uLC"), n, lc.data()); }
            shadeUniforms(P); if (refl) { glUniform1i(U(P, "uShN"), 0); glUniform1f(U(P, "uWet"), 0); }  // the mirror image in a puddle needs no fine relief
        }
        drawWorld(m, &eye, refl ? 0.4f : 1.f);
        drawLoose(m);
        if (!f.actors.empty()) { glUseProgram(progSkin); drawActors(f.actors, m, eye, refl ? 2 : 0); }
    };
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glDisable(GL_BLEND); glFrontFace(GL_CCW);

    if (f.reflect) {
        mat4 mir; mir.m[5] = -1; mir.m[13] = 2 * f.reflectY;
        mat4 rv = view * mir; int rw = std::max(1, w / 2), rh = std::max(1, h / 2);
        glBindFramebuffer(GL_FRAMEBUFFER, fboRefl); glViewport(0, 0, rw, rh); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_CLIP_DISTANCE0); glFrontFace(GL_CW);
        worldPass(proj * rv, {f.eye.x, 2 * f.reflectY - f.eye.y, f.eye.z}, {0, 1, 0, -f.reflectY - 0.02f}, rw, rh, true);
        glDisable(GL_CLIP_DISTANCE0); glFrontFace(GL_CCW);
        skyPass(rv, true);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, texRefl); glGenerateMipmap(GL_TEXTURE_2D);  // the road blurs it
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fboMs); glViewport(0, 0, w, h); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    { // depth first, so that every pixel is shaded once: the surface shader can cut holes, which keeps the chip from dropping hidden walls by itself
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1, 1); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, texTiles);
        glUseProgram(progDepth); glUniformMatrix4fv(U(progDepth, "uVP"), 1, GL_FALSE, vp.m); glUniform1i(U(progDepth, "uTiles"), 0); drawWorld(vp, &f.eye); drawLoose(vp);
        glDisable(GL_POLYGON_OFFSET_FILL); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glDepthFunc(GL_LEQUAL);
    }
    worldPass(vp, f.eye, {0, 0, 0, 1}, w, h, false); glDepthFunc(GL_LESS);
    skyPass(view, false);

    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);  // alpha marks the weapon, see FINAL_FS
    if (!f.blend.v.empty()) { glUseProgram(progWorld); glUniform1i(U(progWorld, "uBlend"), 1); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1, -1); drawDyn(f.blend); glDisable(GL_POLYGON_OFFSET_FILL); }
    vec3 right{view.m[0], view.m[4], view.m[8]}, up{view.m[1], view.m[5], view.m[9]};
    // Colours leave the shader multiplied by their cover, so fire can glow and hide what is behind it at once.
    const float pix = 2 * std::tan(f.fov * DEG * 0.5f) / float(h);
    auto sprites = [&](std::vector<Sprite> list, bool light) {
        if (list.empty()) return;
        if (!light) std::sort(list.begin(), list.end(), [&](const Sprite& a, const Sprite& b) { const vec3 u = a.p - f.eye, v = b.p - f.eye; return dot(u, u) > dot(v, v); });
        std::vector<float> d; d.reserve(list.size() * 78);
        for (auto& s : list) {
            float c = std::cos(s.rot) * s.size, n = std::sin(s.rot) * s.size, fade = 1; vec3 a = right * c + up * n, b = up * c - right * n; if (s.kind == FX_FLAME) { a = right * (s.size * s.rot); b = {0, s.size, 0}; }
            if (dot(s.dir, s.dir) > 0) { const vec3 to = s.p - f.eye, x = cross(s.dir, to); const float l = length(x), least = length(to) * pix * 0.8f, wide = std::max(s.size, least); fade = s.size / wide; a = l > 1e-6f ? x * (wide / l) : right * wide; b = s.dir; }  // thin streaks keep a pixel's width and pale instead
            const float K[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
            for (auto& k : K) { vec3 p = s.p + a * k[0] + b * k[1]; d.insert(d.end(), {p.x, p.y, p.z, k[0], k[1], s.col[0], s.col[1], s.col[2], s.col[3] * fade, s.kind, s.age, s.seed, s.rot}); }
        }
        glUseProgram(progSprite); glUniformMatrix4fv(U(progSprite, "uVP"), 1, GL_FALSE, vp.m); glUniform1f(U(progSprite, "uTime"), f.time); glUniform1f(U(progSprite, "uSoft"), 1); glUniform1f(U(progSprite, "uLight"), light ? 1.f : 0.f); glUniform2f(U(progSprite, "uNF"), ZN, ZF); glUniform1i(U(progSprite, "uDep"), 0); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, texDep);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glBindVertexArray(vaoSprite); glBindBuffer(GL_ARRAY_BUFFER, vboSprite); glBufferData(GL_ARRAY_BUFFER, d.size() * 4, d.data(), GL_STREAM_DRAW); glDrawArrays(GL_TRIANGLES, 0, int(d.size() / 13));
    };
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fboMs); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fboDep); glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_DEPTH_BUFFER_BIT, GL_NEAREST); glBindFramebuffer(GL_FRAMEBUFFER, fboMs);
    sprites(f.alpha, false); glBlendFunc(GL_SRC_ALPHA, GL_ONE); drawRain(f, vp, h); sprites(f.add, true);
    glDisable(GL_BLEND); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (!f.gun.v.empty() || !f.hands.empty()) {
        glClear(GL_DEPTH_BUFFER_BIT); mat4 gp = mPerspective(f.gunFov * DEG, aspect, 0.02f, 20) * view;
        glUseProgram(progWorld); glUniformMatrix4fv(U(progWorld, "uVP"), 1, GL_FALSE, gp.m); glUniform1i(U(progWorld, "uBlend"), 0); glUniform1i(U(progWorld, "uGun"), 1); drawDyn(f.gun);
        glUseProgram(progSkin); glUniform1i(U(progSkin, "uGun"), 1); drawActors(f.hands, gp, f.eye, 0);
        if (!f.gunAdd.v.empty()) { glUseProgram(progWorld); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE); drawDyn(f.gunAdd); glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_CULL_FACE); }
    }
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glBindVertexArray(vaoEmpty); glActiveTexture(GL_TEXTURE0);
    // The four samples of an edge are averaged as the eye will see them, not as raw light: one bright lamp sample no longer drowns the other three.
    glBindFramebuffer(GL_FRAMEBUFFER, fboHdr); glViewport(0, 0, w, h); glUseProgram(progResolve); glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, texMs); glUniform1i(U(progResolve, "uMs"), 0); glUniform1f(U(progResolve, "uExposure"), f.exposure); glDrawArrays(GL_TRIANGLES, 0, 3); glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    {   // contact shadows and lamp haze at half size, then a blur that respects edges
        float t = std::tan(fy / 2); vec3 r{view.m[0], view.m[4], view.m[8]}, u{view.m[1], view.m[5], view.m[9]}, b{-view.m[2], -view.m[6], -view.m[10]}; r *= t * aspect; u *= t;
        glBindFramebuffer(GL_FRAMEBUFFER, fboAir[0]); glViewport(0, 0, airW, airH); glUseProgram(progAir); glBindTexture(GL_TEXTURE_2D, texDep); glUniform1i(U(progAir, "uDep"), 0);
        glUniform2f(U(progAir, "uTan"), t * aspect, t); glUniform2f(U(progAir, "uNF"), ZN, ZF); glUniform2f(U(progAir, "uPx"), 1.0f / w, 1.0f / h); glUniform1f(U(progAir, "uAir"), f.haze);
        glUniform3f(U(progAir, "uRight"), r.x, r.y, r.z); glUniform3f(U(progAir, "uUp"), u.x, u.y, u.z); glUniform3f(U(progAir, "uFwd"), b.x, b.y, b.z); glUniform3f(U(progAir, "uEye"), f.eye.x, f.eye.y, f.eye.z);
        int n = std::min<int>(32, int(f.glow.size())); std::vector<float> gp, gc; for (int i = 0; i < n; i++) { auto& l = f.glow[i]; gp.insert(gp.end(), {l.p.x, l.p.y, l.p.z, l.r}); gc.insert(gc.end(), {l.c.x, l.c.y, l.c.z}); }
        glUniform1i(U(progAir, "uNG"), n); glUniform4f(U(progAir, "uTP"), f.torchP.x, f.torchP.y, f.torchP.z, f.torch ? 1.f : 0.f); glUniform3f(U(progAir, "uTD"), f.torchD.x, f.torchD.y, f.torchD.z); if (n) { glUniform4fv(U(progAir, "uGP"), n, gp.data()); glUniform3fv(U(progAir, "uGC"), n, gc.data()); } glDrawArrays(GL_TRIANGLES, 0, 3);
        glUseProgram(progBlur); glUniform1i(U(progBlur, "uSrc"), 0); glUniform1i(U(progBlur, "uDep"), 1); glUniform2f(U(progBlur, "uNF"), ZN, ZF); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, texDep); glActiveTexture(GL_TEXTURE0);
        for (int i = 0; i < 2; i++) { glBindFramebuffer(GL_FRAMEBUFFER, fboAir[1 - i]); glBindTexture(GL_TEXTURE_2D, texAir[i]); glUniform2f(U(progBlur, "uDir"), i ? 0 : 1.0f / airW, i ? 1.0f / airH : 0); glDrawArrays(GL_TRIANGLES, 0, 3); }
    }
    glUseProgram(progDown); glUniform1i(U(progDown, "uSrc"), 0);
    for (int i = 0; i < BLOOM; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, fboBloom[i]); glViewport(0, 0, bw[i], bh[i]); glBindTexture(GL_TEXTURE_2D, i ? texBloom[i - 1] : texHdr);
        glUniform2f(U(progDown, "uPx"), 1.0f / (i ? bw[i - 1] : w), 1.0f / (i ? bh[i - 1] : h)); glUniform1i(U(progDown, "uFirst"), i == 0); glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glUseProgram(progUp); glUniform1i(U(progUp, "uSrc"), 0); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
    for (int i = BLOOM - 2; i >= 0; i--) {
        glBindFramebuffer(GL_FRAMEBUFFER, fboBloom[i]); glViewport(0, 0, bw[i], bh[i]); glBindTexture(GL_TEXTURE_2D, texBloom[i + 1]);
        glUniform2f(U(progUp, "uPx"), 1.0f / bw[i + 1], 1.0f / bh[i + 1]); glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, target); glViewport(0, 0, outW, outH); glUseProgram(progFinal);
    glUniform1i(U(progFinal, "uHdr"), 0); glUniform1i(U(progFinal, "uBloom"), 1); glUniform4f(U(progFinal, "uFlash"), f.flash.x, f.flash.y, f.flash.z, f.flashA);
    glUniform1f(U(progFinal, "uDesat"), f.desat); glUniform1f(U(progFinal, "uTime"), f.time); glUniform1i(U(progFinal, "uRetro"), f.retro); glUniform1f(U(progFinal, "uSharp"), w < outW ? 0.45f + 0.9f * (1 - w / float(outW)) : 0.f); glUniform2f(U(progFinal, "uSrcRes"), float(w), float(h)); glUniform1f(U(progFinal, "uExposure"), f.exposure); glUniform1f(U(progFinal, "uGamma"), f.gamma); glUniform1i(U(progFinal, "uAirTex"), 2); glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, texAir[0]);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, texBloom[0]); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, texHdr); glDrawArrays(GL_TRIANGLES, 0, 3);
    drawUi(ui, outW, outH, target, false);
}
void Renderer::drawUi(const Ui& ui, int outW, int outH, unsigned target, bool clear) {
    glBindFramebuffer(GL_FRAMEBUFFER, target); glViewport(0, 0, outW, outH);
    if (clear) { glClearColor(0.01f, 0.01f, 0.03f, 1); glClear(GL_COLOR_BUFFER_BIT); }
    if (ui.v.empty()) return;
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(progUi); glUniform2f(U(progUi, "uRes"), ui.w, ui.h); glUniform1i(U(progUi, "uFont"), 0); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, texFont);
    glBindVertexArray(vaoUi); glBindBuffer(GL_ARRAY_BUFFER, vboUi); glBufferData(GL_ARRAY_BUFFER, ui.v.size() * sizeof(Ui::V), ui.v.data(), GL_STREAM_DRAW); glDrawArrays(GL_TRIANGLES, 0, int(ui.v.size()));
    glDisable(GL_BLEND);
}
unsigned Renderer::captureTarget(int w, int h) {
    if (capW == w && capH == h) return capFbo;
    capW = w; capH = h;
    if (!capFbo) { glGenFramebuffers(1, &capFbo); glGenTextures(1, &capTex); }
    glBindTexture(GL_TEXTURE_2D, capTex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glBindFramebuffer(GL_FRAMEBUFFER, capFbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, capTex, 0);
    return capFbo;
}
bool Renderer::saveBmp(const char* path, int w, int h) {
    std::vector<uint8_t> px(size_t(w) * h * 4), fl(px.size()); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < h; y++) std::memcpy(&fl[size_t(h - 1 - y) * w * 4], &px[size_t(y) * w * 4], size_t(w) * 4);
    for (size_t i = 3; i < fl.size(); i += 4) fl[i] = 255;
    SDL_Surface* s = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, fl.data(), w * 4); if (!s) return false;
    bool ok = SDL_SaveBMP(s, path); SDL_DestroySurface(s); return ok;
}

void Renderer::finish() { glFinish(); }
unsigned Renderer::glError() { return glGetError(); }
