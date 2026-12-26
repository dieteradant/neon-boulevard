// Simulation: player, enemies, weapons, doors, lift, props, effects. Rendering glue lives in view.cpp and hud.cpp.
#pragma once
#include "audio.h"
#include "models.h"

struct Input {
    float dyaw = 0, dpitch = 0; bool fwd = false, back = false, left = false, right = false, jump = false, crouch = false, walk = false, fire = false, alt = false;
    bool use = false, kick = false, jet = false, reload = false;  // true only on the frame of the press
    int slot = -1, wheel = 0;
};
struct WeaponInfo { const char* name; int max, start; const char* unit; };
extern const WeaponInfo WEAPONS[W_COUNT];
struct EnemyInfo { const char* name; float hp, r, h, speed, see; };
extern const EnemyInfo ENEMIES[E_TYPES];

struct Player {
    vec3 pos, vel; float yaw = 0, pitch = 0, hp = 100, armor = 0; int ammo[W_COUNT] = {0, 48, 0, 0, 0, 0, 0}, clip = 12; bool has[W_COUNT] = {true, true}; int keys = 0;
    float fuel = 0; bool jet = false, ground = false, crouched = false; float height = 1.75f, eye = 1.6f, stepOff = 0, bob = 0, bobAmp = 0, landDip = 0, air = 0, stepT = 0;
    Weapon cur = W_PISTOL, want = W_PISTOL; float raise = 0, cool = 0, sinceFire = 9, reload = 0, kick = 9, spin = 0, spinV = 0, press = 9; float shake = 0, hurtFlash = 0, pickFlash = 0, roll = 0, dead = 0, invuln = 0; vec3 hurtDir; bool fireHeld = false, altHeld = false; bool pumped = true;
    vec3 eyePos() const { return pos + vec3{0, eye + stepOff - landDip, 0}; }
};
enum EState { ES_SLEEP, ES_CHASE, ES_WINDUP, ES_ATTACK, ES_PAIN, ES_DEAD };
struct Enemy {
    EnemyType type; vec3 pos, vel; float yaw = 0, hp = 1, maxHp = 1; EState st = ES_SLEEP; float t = 0, cool = 1, think = 0, walk = 0, move = 0, attack = 0, pain = 0, flash = 0, scale = 1, shrink = 0, seen = 99, strafe = 0, strafeT = 0, phase = 0, aim = 0, stuck = 0; int shots = 0, mode = 0; bool los = false, ground = false, gone = false, settled = false, counted = true;
    Gait gait; Rag rag; vec3 hitAt, hitPush;  // how it stands, how it fell, where it was last hit and how hard
    AABB box() const; vec3 center() const; EnemyPose pose(float time) const;
};
enum ProjKind { PJ_LASER, PJ_PLASMA, PJ_ROCKET, PJ_PIPE, PJ_SHRINK };
constexpr float PLAYER_R = 0.29f;  // must stay below the 0.30 clearance used by World::buildNav
struct Proj { ProjKind kind; vec3 p, v; float life, dmg, rad; bool mine; int owner; float rot = 0, spin = 0; bool rest = false, dead = false; };
struct Part { vec3 p, v; float life, max, size, grow, grav, rot, spin; vec3 c; float a; int kind; bool add, hit; float seed; };
struct Gib { vec3 p, v, rot, rv, size; int tex; vec3 tint; float life; bool rest = false; int bounce = 0; };
struct Decal { vec3 p, n; float size, rot, life; int tex; vec3 tint; };
struct Tracer { vec3 a, b, c; float life, w; };
struct Flash { vec3 p, c; float r, life, max; };
struct Door { DoorDef d; float open = 0, target = 0, hold = 0, swing = 1; bool unlocked = false; int lift = -1, stop = 0; };
struct Pane { AABB box; bool broken = false; float wobble = 0; };
struct Prop { PropDef d; AABB box; float hp = 10; bool broken = false; float t = 0, fuse = -1; int uses = 0; };
struct Pick { PickDef d; bool taken = false, dropped = false; vec3 v; };
struct Lift { LiftDef d; float y = 0; int at = 0, to = 0; float wait = 0; bool moving = false; };
struct Guest { float fear = 0, duck = 0; };  // seconds left on the floor, and how far down
struct Stats { int kills = 0, total = 0, secrets = 0, shots = 0, hits = 0; float time = 0; };

struct State {
    bool torch = false;  // the hand lamp
    Player pl; std::vector<Enemy> foes; std::vector<Proj> projs; std::vector<Part> parts; std::vector<Gib> gibs; std::vector<Decal> decals; std::vector<Tracer> tracers; std::vector<Flash> flashes;
    std::vector<Actor> carActors;  // parked cars, lit once
    std::vector<Door> doors; std::vector<Pane> panes; std::vector<Prop> props; std::vector<Pick> picks; std::vector<Lift> lifts; std::vector<Guest> guests; std::vector<uint8_t> secretFound, seen, spawned; Stats stats; float time = 0, floodT = 0, wonT = -1, sinceSave = 0; bool street = false, saveSoon = false; int decalPos = 0;
};
enum HitKind { H_NONE, H_WORLD, H_DOOR, H_GLASS, H_PROP, H_ENEMY, H_PLAYER, H_LIFT };
struct Trace { float t = 0; HitKind kind = H_NONE; int idx = -1; vec3 p, n; int tex = -1; };
enum { TR_ENEMY = 1, TR_PLAYER = 2, TR_GLASS = 4, TR_PROP = 8, TR_ALL = 15 };

class Game : public State {
public:
    World& w; Audio& au; int skill = 1; Rng rng{4242}, vis{977};  /* rng decides fights; vis only how things look and sound, so a new effect never changes a fight */ bool god = false, quiet = false;
    std::string msg, sub, caption, prompt; float msgT = 0, capT = 0, capCool = 0, hitMark = 0, bigT = 0; std::string big; float slow = 1; bool won = false;
    Game(World& w_, Audio& a_) : w(w_), au(a_) {}
    void start(int skill);
    void tick(const Input& in, float dt);
    void save() { sinceSave = 0; saveSoon = false; saved = *this; hasSave = true; hasPrev = false; retries = 0; }  // F5
    // Automatic saves only happen when nobody is fighting you, and never leave you nearly dead.
    void checkpoint() { bool had = hasSave; State old; if (had) old = saved; save(); saved.pl.hp = std::max(saved.pl.hp, 60.f); if (had) { prev = old; hasPrev = true; } }
    bool calm() const { for (auto& e : foes) if (!e.gone && e.st != ES_SLEEP && e.st != ES_DEAD && (e.seen < 5 || length(e.pos - pl.pos) < 14)) return false; return true; }
    void retry() { if (++retries > 3 && hasPrev) { saved = prev; hasPrev = false; retries = 1; } load(); }  // after a death: three goes, then one checkpoint further back
    void load() { if (!hasSave) return; static_cast<State&>(*this) = saved; pl.vel = {}; msg.clear(); caption.clear(); capT = msgT = bigT = 0; slow = 1; won = false; rebuildDyn(); }
    bool hasSave = false, hasPrev = false; int retries = 0;
    const char* objective() const; const Enemy* boss() const;
    void view(Frame& f, float bobScale = 1);       // view.cpp
    void sceneOnly(Frame& f); void pickShades(Frame& f);                      // view.cpp, everything except the first-person hands
    void hud(Ui& ui, bool map);                    // hud.cpp
    void say(const std::string& s, bool force = false); void message(const std::string& m, const std::string& s = "");
    void damagePlayer(float d, vec3 from); void rebuildDyn();
    int useTarget(int& kind, std::string* label) const;   // kind 0 door, 1 prop, 2 lift
    Trace trace(vec3 o, vec3 d, float maxT, int mask, int ignore = -1) const; bool visible(vec3 a, vec3 b) const;
    static vec3 rubble(int tex);
    void hurt(int i, float dmg, vec3 dir, vec3 at, bool blast);
    void give(PickType t); bool wants(PickType t) const;
    friend struct FxViewer;  // --scene fx sets effects off one by one
private:
    State saved, prev;
    void playerTick(const Input& in, float dt); void weaponTick(const Input& in, float dt); void enemyTick(int i, float dt); void projTick(float dt); void worldTick(float dt); void fxTick(float dt); void use();
    void kill(int i, vec3 dir, bool gib); void shot(vec3 dir, float dmg, float range, float maxFall = 1); void kickHit(); void explode(vec3 p, float dmg, float rad, bool mine); void breakGlass(int i, vec3 dir); void breakProp(int i, bool blast); void damageProp(int i, float d, bool blast, vec3 dir);
    void enemyFire(int i); void noise(vec3 p, float r); void scare(vec3 p, float r); void wake(int i); void spawnGroup(int g); void addFoe(const SpawnDef& s, bool effect); void drop(PickType t, vec3 p);
    void puff(vec3 p, vec3 n, int tex); void burst(vec3 p, float s); void dust(vec3 p, float s); void wisp(vec3 p, vec3 v, float a); void blood(vec3 p, vec3 dir, int n); void part(vec3 p, vec3 v, float life, float size, float grow, float grav, vec3 c, float a, int kind, bool add); void gib(vec3 p, vec3 v, vec3 size, int tex, vec3 tint, float life = 12); void decal(vec3 p, vec3 n, float size, int tex, vec3 tint = {1, 1, 1}); void flash(vec3 p, vec3 c, float r, float life); void shake(vec3 p, float a);
    vec3 aimDir() const { return dirFromAngles(pl.yaw, pl.pitch); } vec3 spread(vec3 d, float s); vec3 pathDir(const Enemy& e, float& remain); std::vector<AABB> blockers;
};
