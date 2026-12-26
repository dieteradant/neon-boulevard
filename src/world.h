// Static world: geometry builder, collision, ray casting, navigation, baked light.
#pragma once
#include "core.h"
#include "textures.h"

enum Mat : int { M_NORMAL = 0, M_FACADE = 1, M_WET = 2, M_POLISH = 3, M_GLOSS = 4, M_FLICKER = 5, M_PORTRAIT = 6, M_WATER = 7 };

struct Vert {
    vec3 p, n; vec2 uv; vec3 lm;  // lm = lightmap u, v, page; page < 0 means the colour already holds the light
    float col[4];                 // rgb tint or light, a = extra emission
    float tex, mat;
};
struct Quad {
    vec3 p[4]; vec2 uv[4]; vec3 n, tint{1, 1, 1};
    int tex = 0, mat = 0; float emit = 0, dens = 4; bool shadow = true, lit = true;
    int lx = 0, ly = 0, lw = 0, lh = 0, page = 0;
    bool hidden = false;             // blocks light, bullets and feet, but is not drawn: a finer model stands in its place
    vec3 vn[4]; bool round = false;  // corner normals, for curved bodywork
};
struct Light { vec3 p, c; float r; float size; };

enum DoorKind { DK_HINGE, DK_AUTO, DK_SLIDE, DK_SECRET, DK_LOCKED };
enum Key { KEY_NONE = 0, KEY_BLUE = 1, KEY_RED = 2 };
struct DoorDef { AABB box; char axis; DoorKind kind; int key; int tex; vec3 tint; };
enum CarKind { CAR_SEDAN, CAR_TAXI, CAR_POLICE, CAR_PICKUP, CAR_VAN, CAR_SPORT, CAR_WAGON, CAR_KINDS };
struct CarDef { vec3 pos; float yaw; int kind; vec3 coat; bool lights; };
struct GlassDef { AABB box; };
enum PropType { P_BARREL, P_HYDRANT, P_VENDING, P_VENDING2, P_ARCADE, P_TOILET, P_TV, P_PUMP, P_CRATE, P_CRACKWALL, P_TRASH, P_PC, P_JUKEBOX, P_PHONE, P_CURTAIN };
struct PropDef { PropType type; vec3 pos; float yaw; int var; };
enum EnemyType { E_GRUNT, E_BRUTE, E_WATCHER, E_CRAWLER, E_BOSS, E_TYPES };
struct SpawnDef { EnemyType type; vec3 pos; float yaw; int group; };
enum PickType { K_HEALTH, K_MEDKIT, K_MEGA, K_ARMOR, K_PISTOL_AMMO, K_SHELLS, K_BULLETS, K_ROCKETS, K_PIPES, K_CELLS, K_SHOTGUN, K_CHAINGUN, K_RPG, K_SHRINKER, K_JETPACK, K_BLUE, K_RED, K_TYPES };
struct PickDef { PickType type; vec3 pos; };
struct GuestDef { vec3 pos; float yaw; int look, act; };  // people.h
struct SecretDef { AABB box; const char* name; };
struct LiftDef { AABB cab; std::vector<float> stops; int key; };
enum Loop { L_CLUB, L_ARCADE, L_FIRE, L_HUM, L_NEON, L_CINEMA, L_COUNT };
struct SoundDef { vec3 pos; Loop snd; float radius, vol; };
struct AnimLight { vec3 pos, col; float r; int mode; };  // 0 fire, 1 disco, 2 cinema, 3 flicker
struct FireDef { vec3 pos; float size; };

struct RayHit { float t; int quad; vec3 n; };
struct MoveResult { bool wall = false, ground = false, ceil = false; float stepped = 0; };

struct NavNode { float y; int16_t x, z; int nb[8]; };

struct World {
    std::vector<Quad> quads;
    std::vector<AABB> solids;
    std::vector<uint8_t> solidExact;  // 1 when the box is real geometry (used to hide buried faces)
    std::vector<Light> lights;
    std::vector<DoorDef> doors;
    std::vector<GlassDef> glass;
    std::vector<PropDef> props; std::vector<CarDef> cars;
    std::vector<SpawnDef> spawns; std::vector<GuestDef> guests;
    std::vector<PickDef> picks;
    std::vector<SecretDef> secrets;
    std::vector<LiftDef> lifts;
    std::vector<SoundDef> sounds;
    std::vector<AnimLight> animLights;
    std::vector<FireDef> fires;
    AABB danceFloor{}, helipad{};
    vec3 start{}; float startYaw = 0;
    std::vector<AABB> dyn;  // rebuilt every tick by the game: closed doors, glass, lifts, props

    // --- collision
    void buildCollision();
    bool insideSolid(vec3 p) const;
    bool boxBlocked(const AABB& b) const;
    MoveResult move(vec3& pos, float r, float h, vec3 d, float step, bool snapDown) const;
    void nearSolids(const AABB& b, std::vector<AABB>& out) const;

    // --- ray casting against the triangles that cast shadows
    int shared = 0; int settle(bool move);  // faces lying in one plane flicker through each other: keeps one in front; returns how many pairs there are
    void buildBVH();
    bool raycast(vec3 o, vec3 d, float maxT, RayHit& h) const;
    bool occluded(vec3 o, vec3 d, float maxT) const;

    // --- navigation
    std::vector<NavNode> nav;
    std::vector<int> navHead;             // first node per column, -1 for none
    std::vector<uint8_t> navCount;
    std::vector<float> navDist;           // distance to the player, in metres
    void buildNav(const std::vector<AABB>& extra = {});  // extra: furniture that is not part of solids
    int navAt(vec3 p, float tolerance = 1.3f) const;
    void flood(vec3 from, float maxDist, std::vector<float>& dist, const std::vector<AABB>* blocked = nullptr) const;
    vec3 navPos(int i) const;

    // --- light
    std::vector<std::vector<uint32_t>> pages;     // LM_SIZE^2 texels, RGB9E5
    std::vector<std::vector<uint32_t>> dirPages;  // main light direction in rgb, openness in a
    struct ProbeCell { float c[6][3]; };
    std::vector<ProbeCell> probes; std::vector<uint8_t> probeOk;
    void bake(const TextureData& tex, const std::string& cachePath, const std::function<void(float, const char*)>& progress);
    void ambientAt(vec3 p, vec3 out[6]) const;

private:
    struct Node { vec3 lo; int left; vec3 hi; int count; };
    std::vector<Node> nodes; std::vector<int> order;
    struct FastQuad { vec3 n; float d; vec3 e[4]; float ed[4]; };
    std::vector<FastQuad> fast;
    std::vector<std::vector<int>> cells;
    int cellIndex(float x, float z) const;
};
constexpr int LM_SIZE = 2048;
constexpr float NAV_X0 = -62, NAV_Z0 = -52, NAV_CELL = 0.5f;
constexpr int NAV_NX = 288, NAV_NZ = 206;
constexpr float PR_X0 = -64, PR_Y0 = -9, PR_Z0 = -54, PR_STEP = 2.0f;
constexpr int PR_NX = 74, PR_NY = 26, PR_NZ = 54;

vec3 skyColor(vec3 d);
extern const vec3 SUN_DIR, SUN_COLOR;

// ---------------------------------------------------------------------------------------------
struct Faces { int px, nx, py, ny, pz, nz; };
inline Faces all(int t) { return {t, t, t, t, t, t}; }
inline Faces caps(int side, int top, int bottom) { return {side, side, top, bottom, side, side}; }

struct Style {
    vec3 tint{1, 1, 1}; float scale = 0.25f; int mat = 0; bool solid = true, shadow = true, fit = false, hidden = false; float dens = 4, emit = 0, vy = 0; int skip = 0;
};
enum { SKIP_PX = 1, SKIP_NX = 2, SKIP_PY = 4, SKIP_NY = 8, SKIP_PZ = 16, SKIP_NZ = 32 };

enum OpenKind { O_HOLE, O_GLASS, O_HINGE, O_AUTO, O_SLIDE, O_LOCKED, O_WINDOW };
struct Opening { float a, b, y0, y1; OpenKind kind = O_HOLE; int key = 0; int tex = T_DOOR_WOOD; vec3 tint{1, 1, 1}; };
struct Rect { float x0, z0, x1, z1; };

class Builder {
public:
    World& w; Style s;
    explicit Builder(World& w_) : w(w_) {}
    // Local frame: every coordinate passed below is rotated by yaw and moved to origin.
    vec3 origin{0, 0, 0}; float yaw = 0;
    vec3 xf(vec3 p) const { float c = std::cos(yaw), n = std::sin(yaw); return {origin.x + p.x * c + p.z * n, origin.y + p.y, origin.z - p.x * n + p.z * c}; }
    vec3 xd(vec3 p) const { float c = std::cos(yaw), n = std::sin(yaw); return {p.x * c + p.z * n, p.y, -p.x * n + p.z * c}; }

    void quad(vec3 a, vec3 b, vec3 c, vec3 d, int tex, const vec2* uv = nullptr);  // CCW from the front, a = bottom left
    void box(vec3 a, vec3 b, Faces f);
    void box(vec3 a, vec3 b, int tex) { box(a, b, all(tex)); }
    void solid(vec3 a, vec3 b);  // invisible collision
    void cyl(vec3 base, float r0, float r1, float h, int n, int side, int cap, bool collide);
    void slab(float x0, float z0, float x1, float z1, float y0, float y1, Faces f, const std::vector<Rect>& holes = {});
    // axis 'x': runs along x, plane at z=c. axis 'z': runs along z, plane at x=c. neg/pos = texture facing -/+ side.
    void wall(char axis, float c, float a0, float a1, float y0, float y1, float th, int neg, int pos, std::vector<Opening> ops = {}, int trim = T_CONCRETE);
    void stairs(vec3 lowStart, vec3 dir, float width, float rise, float run, int steps, Faces f, float thick = 0.35f);
    void sign(vec3 center, float width, float height, vec3 facing, int tex, float depth = 0.12f, float emit = 0);
    void decal(vec3 center, float width, float depth, float rot, int tex);         // flat on the ground
    // Gas and tubes as they really burn: neon red, argon blue-white, cool fluorescent. No pinks, no violets.
    static vec3 burn(vec3 c) {
        if (c.x > 0.6f && c.y < 0.62f && c.z > 0.45f && c.z < 1.01f && c.y < c.z) return vec3{1, 0.30f, 0.17f} * (0.55f + 0.35f * c.y);
        if (c.x < 0.76f && c.y < 0.45f && c.z > 0.8f && c.x + c.y > 0.5f) return {0.50f, 0.60f, 0.72f};
        if (c.x < 0.4f && c.y > 0.74f && c.z > 0.74f) return {0.46f, 0.64f, 0.68f};
        if (c.x < 0.4f && c.y > 0.9f && c.z < 0.6f) return {0.34f, 0.80f, 0.46f};
        return c;
    }
    void light(vec3 p, vec3 c, float power, float radius, float size = 0.15f) { c = burn(c); w.lights.push_back({xf(p), c * power, radius, size}); }
};

// Saves and restores style and frame.
struct Scope {
    Builder& b; Style s; vec3 o; float y;
    explicit Scope(Builder& b_) : b(b_), s(b_.s), o(b_.origin), y(b_.yaw) {}
    Scope(Builder& b_, vec3 pos, float yaw) : Scope(b_) { vec3 p = b.xf(pos); b.origin = p; b.yaw = y + yaw; }
    ~Scope() { b.s = s; b.origin = o; b.yaw = y; }
};

void buildCity(World& w);
