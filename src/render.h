// OpenGL 4.1 renderer: baked and dynamic light on relief materials, wet-road reflections, contact shadows, haze, film finish, 2D overlay.
#pragma once
#include <initializer_list>
#include "sculpt.h"
#include "world.h"

bool softTex(int t);  // skin, cloth, scales: drawn rounded
struct DynMesh {
    std::vector<Vert> v; vec3 amb[6]; vec2 oct{0, 1};  // oct: main light direction, octahedral
    int detail = 0;  // -1 far away, 0 plain boxes, 1+ rounded limbs, 2+ bevelled metal as well
    void clear() { v.clear(); }
    void ambient(const World& w, vec3 p) { w.ambientAt(p, amb); setAmbient(); }
    void flat(vec3 c) { for (auto& a : amb) a = c; oct = {0, 1}; }
    void setAmbient();  // call after changing amb by hand
    vec3 lit(vec3 n) const;
    void smooth(const vec3 p[4], const vec3 n[4], const vec2 uv[4], int tex, vec3 tint, float emit);
    // Solid of revolution along +Y: rings of {height, radius, offset along z}. ex, ez squash the cross-section, scale = texture repeats per metre.
    void lathe(const mat4& m, std::initializer_list<vec3> rings, int tex, vec3 tint = {1, 1, 1}, float ex = 1, float ez = 1, float scale = 2, float emit = 0);
    void soft(const mat4& m, vec3 lo, vec3 hi, int tex, vec3 tint, float emit, vec2 taper);
    void bevel(const mat4& m, vec3 lo, vec3 hi, Faces f, vec3 tint, float emit, vec2 taper, float uvs);
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, const vec2 uv[4], int tex, vec3 tint, float emit = 0, float alpha = 1, bool raw = false);
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, int tex, vec3 tint, float emit = 0);
    // taper scales the top face in x and z. uvs 0 fits the texture to each face, otherwise texels repeat per metre.
    void box(const mat4& m, vec3 lo, vec3 hi, int tex, vec3 tint = {1, 1, 1}, float emit = 0, vec2 taper = {1, 1}, float uvs = 0);
    void box(const mat4& m, vec3 lo, vec3 hi, Faces f, vec3 tint = {1, 1, 1}, float emit = 0, vec2 taper = {1, 1}, float uvs = 0);
    void cyl(const mat4& m, float r0, float r1, float y0, float y1, int n, int tex, vec3 tint = {1, 1, 1}, float emit = 0, bool capped = true, int capTex = -1);
    void sphere(const mat4& m, float r, int n, int tex, vec3 tint = {1, 1, 1}, float emit = 0);
    // A side profile (x forwards, y up, anticlockwise) given a thickness of 2 * half, with bevelled and slightly worn edges.
    void extrude(const mat4& m, std::initializer_list<vec2> side, float half, float bevel, int tex, vec3 tint = {1, 1, 1}, float uvs = 2.4f, float worn = 1.5f, float emit = 0);
    // A flat bar bent along a path in the same plane.
    void ribbon(const mat4& m, std::initializer_list<vec2> path, float half, float thick, int tex, vec3 tint = {1, 1, 1});
    void under(const mat4& b, float hw, float hl, float strength);  // the dark below a parked car
    void shadow(vec3 p, float r, float strength);  // blended blob, for the blend mesh
};
enum Fx : int { FX_GLOW, FX_SMOKE, FX_SPARK, FX_RING, FX_FLAME, FX_DROP, FX_SPLASH, FX_FIREBALL, FX_SHARD, FX_CHIP, FX_BOLT, FX_TRACER, FX_ORB, FX_SPRAY, FX_HAZE };
struct Sprite { vec3 p; float size; float col[4]; float rot; float kind; vec3 dir{}; float age = 0, seed = 0; };  // dir: half of a streak, from its middle to its head. age: 0 new .. 1 gone
struct DLight { vec3 p; float r; vec3 c; };
struct Shade { vec3 p; float r; vec3 c; float size, weight; vec3 aim; float fov; };  // a baked lamp that throws the shadows of moving things: a cone around them
constexpr int SHADES = 4;

struct Ui {
    struct V { float x, y, u, v, r, g, b, a; };
    std::vector<V> v; float w = 1280, h = 720;
    void clear() { v.clear(); }
    void rect(float x, float y, float rw, float rh, vec3 c, float a = 1);
    void grad(float x, float y, float rw, float rh, vec3 top, vec3 bottom, float a = 1, float a2 = -1);
    void line(float x0, float y0, float x1, float y1, float t, vec3 c, float a = 1);
    void text(const std::string& s, float x, float y, float size, vec3 c, float a = 1);
    void shadowText(const std::string& s, float x, float y, float size, vec3 c, float a = 1);
    void center(const std::string& s, float cx, float y, float size, vec3 c, float a = 1);
    static float advance(char c, float size);
    static float width(const std::string& s, float size) { float x = 0; for (char c : s) x += advance(c, size); return x; }
};

struct Frame {
    vec3 eye; float yaw = 0, pitch = 0, roll = 0, fov = 78, time = 0;
    DynMesh solid, blend, gun, gunAdd; std::vector<Actor> actors, hands; std::vector<Sprite> alpha, add; std::vector<DLight> lights, glow;  // glow: lamps that light up the haze
    std::vector<Shade> shades; bool hero = false;    // hero: lights[0] throws shadows all round
    bool torch = false; vec3 torchP, torchD; float rain = 1;
    float exposure = 1, haze = 0.0006f, gamma = 1;  // gamma: the brightness setting
    float reflectY = 0; bool reflect = true, retro = false; vec3 flash; float flashA = 0; float desat = 0; float gunFov = 58;
    void clear() { solid.clear(); blend.clear(); gun.clear(); gunAdd.clear(); actors.clear(); hands.clear(); alpha.clear(); add.clear(); lights.clear(); glow.clear(); shades.clear(); hero = false; torch = false; flashA = 0; desat = 0; }
};

class Renderer {
public:
    bool init(std::string& err);
    void uploadTextures(const TextureData& t);
    void uploadWorld(const World& w);
    void uploadBodies(const std::vector<SculptMesh>& b);
    void draw(const Frame& f, const Ui& ui, int outW, int outH, unsigned target = 0);
    void drawUi(const Ui& ui, int outW, int outH, unsigned target, bool clear);
    bool saveBmp(const char* path, int w, int h);  // reads the currently bound target
    unsigned captureTarget(int w, int h);
    unsigned glError();  // first pending OpenGL error, 0 when clean
    void finish();  // waits for the GPU, for timing
    float renderScale = 1.0f;
private:
    unsigned progWorld = 0, progSkin = 0, progSky = 0, progSprite = 0, progDown = 0, progUp = 0, progFinal = 0, progUi = 0, progAir = 0, progBlur = 0, progDepth = 0, progDepthSkin = 0, progResolve = 0, progRain = 0, progSplash = 0;
    unsigned texTiles = 0, texSigns = 0, texPosters = 0, texLM = 0, texLD = 0, texNorm = 0, texHigh = 0, texDetail = 0, texNoise = 0, texFont = 0;
    unsigned vaoWorld = 0, vboWorld = 0, iboWorld = 0, vaoDyn = 0, vboDyn = 0, vaoSprite = 0, vboSprite = 0, vaoUi = 0, vboUi = 0, vaoEmpty = 0;
    std::vector<float> layerInfo;
    int worldIdx = 0, fbW = 0, fbH = 0;
    unsigned fboMs = 0, texMs = 0, rbDep = 0, fboHdr = 0, texHdr = 0, fboRefl = 0, texRefl = 0, rbRefl = 0, fboDep = 0, texDep = 0, fboAir[2] = {0}, texAir[2] = {0}; int airW = 0, airH = 0;
    static constexpr int BLOOM = 6;
    unsigned fboBloom[BLOOM] = {0}, texBloom[BLOOM] = {0}; int bw[BLOOM] = {0}, bh[BLOOM] = {0};
    unsigned capFbo = 0, capTex = 0; int capW = 0, capH = 0;
    void resize(int w, int h);
    struct Skin { unsigned vao = 0, vbo = 0, ibo = 0; int first[LODS], count[LODS], bones; }; std::vector<Skin> skins;
    struct Chunk { vec3 lo, hi; int first, count, fine = 0; }; std::vector<Chunk> chunks, loose;  // the city in blocks, so that each pass draws only what it sees
    unsigned texRain = 0;  // how far down the sky reaches, seen from above
    unsigned texShS = 0, texShD = 0, texCube = 0, fboShade = 0, sampRaw = 0; mat4 shadeVP[SHADES + 1];
    void drawWorld(const mat4& vp, const vec3* eye = nullptr, float reach = 1);
    std::vector<Shade> lit; uint64_t lampOf[SHADES] = {}, shadeKey[SHADES] = {}; void shadowPass(const Frame& f, const mat4& seen); void sendLoose(const Frame& f); void drawLoose(const mat4& vp); void rainMap(); void drawRain(const Frame& f, const mat4& vp, int h);
    void drawDepth(const Frame& f, const mat4& vp, bool world, bool cars, bool moving);
    void drawDyn(const DynMesh& m, bool uploaded = false);
    void drawActors(const std::vector<Actor>& list, const mat4& vp, vec3 eye, int coarser);
};
void fontAtlas(std::vector<uint8_t>& out);  // 1024x1024, 10x10 glyphs, also fills in the advances
extern float UI_ADV[128];

inline float Ui::advance(char c, float size) { return (UI_ADV[c & 127] + 0.05f) * size * 0.80f; }
