// Sculpted bodies: solids blended into one skin, meshed once at start-up, bent by bones on the graphics card.
#pragma once
#include "core.h"
#include <functional>
#include "textures.h"

constexpr int MAX_BONES = 24, LODS = 5;
// Which level of detail to draw at a distance, for a body with the given finest grid step: triangles stay a few pixels wide.
inline int lodFor(float dist, float cell) { const float r = dist * 0.0065f / cell; return r < 1.9f ? 0 : r < 4 ? 1 : r < 8 ? 2 : r < 20 ? 3 : 4; }
struct SkinVert { vec3 p, n; float ao; vec3 paint; float tex, scale; uint8_t bone[4], weight[4]; };
struct SculptMesh {
    std::vector<SkinVert> v; std::vector<uint32_t> ix;
    int first[LODS] = {}, count[LODS] = {};          // levels of detail, finest first
    int bones = 0; mat4 inv[MAX_BONES];              // from the rest pose back to each bone's own frame
};
// One body to draw this frame. bone[i] places bone i in the world.
struct Actor { int mesh = 0, lod = 0; mat4 bone[MAX_BONES]; vec3 amb[6]; vec2 oct; vec3 tint{1, 1, 1};
    int car = -1; vec3 coat, amb2[6]; vec2 ends; float lamps = 0; vec3 burnP; float burn = 0; };  // cars: first drawing, paint, light at the tail, z of nose and tail, how bright the lamps are

float noise3(vec3 p, uint32_t seed = 0);             // 0..1
float fbm3(vec3 p, int octaves, uint32_t seed = 0);  // 0..1
// Cloth: rounded ridges with tight creases between them, running across dir. 0..1
float cloth3(vec3 p, vec3 dir, float freq, uint32_t seed);
mat4 rigidInverse(const mat4& m);

class Sculptor {
public:
    enum Kind : uint8_t { CONE, ELL, BOX };
    struct Shape { Kind kind; bool cut; int bone; float k; mat4 inv; vec3 a, b, q; float r0, r1, mn; vec3 mid; float rad = 1e6f; };  // mid, rad: a ball around it
    struct Spot { vec3 p, n; float ao, cav; };       // cav: below 0 in creases, above 0 on edges
    struct Part {
        int tex; float scale, cell, soft; std::vector<Shape> s; const Sculptor* owner;
        std::function<float(vec3)> shape;            // a formula used in place of the solids, which then only give the bounds
        std::function<float(vec3)> bump;             // metres added outwards
        std::function<vec3(const Spot&)> paint;      // tint on top of the material
        // Everything is placed in the frame of a bone. k is the width of the blend with what came before.
        Part& cone(int bone, vec3 a, vec3 b, float r0, float r1, float k = 0.02f, vec3 squash = {1, 1, 1});
        Part& ell(int bone, vec3 c, vec3 r, float k = 0.02f, vec3 rot = {0, 0, 0});
        Part& box(int bone, vec3 c, vec3 half, float round, float k = 0.004f, vec3 rot = {0, 0, 0});
        Part& carve() { s.back().cut = true; return *this; }
        vec3 lo, hi;                                 // bounds of the solids
        void measure();
        float widest = 0;                            // largest blend width
        float away(vec3 p) const;                    // distance to those bounds
        float within(vec3 p, float reach) const;     // dist(p) where that is below reach, else something above it
        float dist(vec3 p, const std::vector<int>* only = nullptr) const;  // without the bump
        float full(vec3 p, const std::vector<int>* only = nullptr) const;
    };
    std::vector<mat4> rest; std::vector<Part> parts;
    explicit Sculptor(const mat4* bones, int n) : rest(bones, bones + n) { parts.reserve(24); }
    // cell: grid step of the finest level. scale: texture repeats per metre. soft: how widely joints bend.
    Part& part(int tex, float scale, float cell, float soft = 0.05f);
    float field(vec3 p, float reach = 1e3f) const;  // nearest surface of any part, no more than reach
    SculptMesh build();
private:
    void mesh(const Part& pt, float cell, SculptMesh& out) const;
};

// Strands growing out of everything made of one material: hair, bristles, stubble. Real ones, so only near the eye.
struct Fur {
    int tex; float perM2, len, width, lift;          // how many on a square metre, metres, half the width in metres, 0 lies flat .. 1 stands up
    float curl = 0, coil = 0, mess = 0.16f, root = 0.55f, tip = 1.25f, stray = 2, rise = -0.0006f; int segs = 2; uint32_t seed = 1;  // rise: how far above the skin they start. curl: bends back to the skin. coil: turns on itself. mess: how far they stray, and stray: how far at most away from the skin. root, tip: shade
    std::function<vec3(vec3 p, vec3 n)> flow;        // which way they lie
    std::function<vec3(vec3 p, vec3 n)> out;         // which way is out, where the skin itself is too bumpy to tell
    std::function<float(const SkinVert&)> keep;      // 0..1, how thickly they grow here
};
void grow(SculptMesh& m, const Fur& f);

enum Body : int { B_GRUNT, B_BRUTE, B_WATCHER, B_CRAWLER, B_BOSS, B_TRIGGER_R, B_WRAP_R, B_WRAP_L, B_CUP_L, B_BOOT, B_LAUNCHER, B_ROTARY, B_PUMPGUN, B_SLIDE, B_SHRINK, B_GUEST, B_COUNT = B_GUEST + 8 };  // eight townspeople, people.h
const std::vector<SculptMesh>& bodies();  // built on first use
