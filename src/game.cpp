#include "game.h"

const WeaponInfo WEAPONS[W_COUNT] = {{"STEEL TOE", 0, 0, ""}, {"NINE", 200, 48, "9MM"}, {"PUMP GUN", 50, 0, "SHELLS"}, {"CHAINGUN", 300, 0, "BELT"}, {"ROCKET TUBE", 30, 0, "ROCKETS"}, {"PIPE BOMBS", 20, 0, "PIPES"}, {"SHRINK RAY", 24, 0, "CELLS"}};
const EnemyInfo ENEMIES[E_TYPES] = {{"LIZARD GRUNT", 40, 0.36f, 1.85f, 3.9f, 42}, {"BOAR SERGEANT", 115, 0.5f, 2.15f, 3.0f, 36}, {"WATCHER", 60, 0.42f, 1.05f, 4.2f, 42}, {"CRAWLER", 14, 0.36f, 0.62f, 6.4f, 26}, {"THE LANDLORD", 1500, 1.0f, 4.3f, 2.9f, 70}};
static const vec3 GORE{0.052f, 0.0046f, 0.0034f};
static const float SKILL_DMG[4] = {0.45f, 0.75f, 1.0f, 1.15f}, SKILL_HP[4] = {0.8f, 1, 1, 1.1f};

AABB Enemy::box() const { const EnemyInfo& e = ENEMIES[type]; float r = e.r * scale, h = e.h * scale; vec3 lo{pos.x - r, pos.y, pos.z - r}; if (type == E_WATCHER) { lo.y += 0.1f * scale; h = 1.0f * scale; } return {lo, {pos.x + r, lo.y + h, pos.z + r}}; }
vec3 Enemy::center() const { const EnemyInfo& e = ENEMIES[type]; return pos + vec3{0, (type == E_WATCHER ? 0.55f : e.h * 0.62f) * scale, 0}; }
static AABB grow(const AABB& b, float x, float y, float z) { return {b.lo - vec3{x, y, z}, b.hi + vec3{x, y, z}}; }
static vec3 closest(const AABB& b, vec3 p) { return vmin(vmax(p, b.lo), b.hi); }
static bool isGlassDoor(const Door& d) { return d.d.tex == T_DOOR_GLASS; }

// ================================================================ set-up
void Game::start(int sk) {
    static_cast<State&>(*this) = State(); skill = sk; won = false; slow = 1; msgT = capT = capCool = bigT = 0; prompt.clear();
    guests.resize(w.guests.size());
    pl.pos = w.start; pl.yaw = w.startYaw; if (skill == 0) { pl.armor = 50; pl.ammo[W_PISTOL] = 96; }
    for (auto& d : w.doors) { Door q; q.d = d; for (size_t i = 0; i < w.lifts.size(); i++) for (size_t s = 0; s < w.lifts[i].stops.size(); s++) { AABB c = w.lifts[i].cab; float h = c.hi.y - c.lo.y; c.lo.y = w.lifts[i].stops[s]; c.hi.y = c.lo.y + h; if (d.kind == DK_SLIDE && grow(c, 0.6f, 0.2f, 0.6f).overlaps(d.box)) { q.lift = int(i); q.stop = int(s); } } q.unlocked = d.key == 0; doors.push_back(q); }
    for (auto& g : w.glass) panes.push_back({g.box});
    static const float HP[] = {18, 40, 70, 70, 50, 30, 6, 60, 22, 1e9f, 15, 6, 60, 45, 10};
    for (auto& p : w.props) { Prop q; q.d = p; q.box = propBox(p); q.hp = HP[p.type]; props.push_back(q); }
    for (auto& p : w.picks) { Pick q; q.d = p; picks.push_back(q); }
    for (auto& l : w.lifts) { Lift q; q.d = l; q.y = l.stops[0]; lifts.push_back(q); }
    secretFound.assign(w.secrets.size(), 0); seen.assign(80 * 60, 0); spawned.assign(4, 0);
    rebuildDyn(); spawnGroup(0); stats.total = 0; int k = 0; for (auto& s : w.spawns) if (skill || s.type == E_BOSS || k++ % 3) stats.total++;
    say("Whoever parked that saucer on my view is getting towed.", true); message("VICE BOULEVARD", "Find the BLUE card: Galaxy cinema, projection booth"); save();
}
void Game::addFoe(const SpawnDef& s, bool fx) {
    Enemy e; e.type = s.type; e.pos = s.pos; e.yaw = s.yaw; e.maxHp = e.hp = ENEMIES[s.type].hp * SKILL_HP[skill]; e.phase = rng.range(0, 10); e.think = rng.f() * 0.3f; e.cool = rng.range(0.4f, 1.4f); foes.push_back(e);
    if (fx) { vec3 c = e.center(); for (int i = 0; i < 26; i++) { vec3 d = vis.dir(); part(c + d * 0.4f, d * vis.range(1, 5), vis.range(0.3f, 0.8f), 0.12f, 0.2f, 0, {0.3f, 1.2f, 0.5f}, 1, 0, true); } part(c, {}, 0.5f, 0.3f, 5, 0, {0.3f, 1.4f, 0.5f}, 0.8f, 3, true); flash(c, {1, 6, 2}, 9, 0.5f); wake(int(foes.size()) - 1); }
}
void Game::spawnGroup(int g) {
    if (spawned[size_t(g)]) return;
    spawned[size_t(g)] = 1; int k = 0;
    for (auto& s : w.spawns) { bool skip = skill == 0 && s.type != E_BOSS && (k++ % 3) == 0; if (s.group == g && !skip) addFoe(s, g > 0); }
}
void Game::say(const std::string& s, bool force) { if (!force && (capCool > 0 || quiet)) return; caption = s; capT = 2.2f + s.size() * 0.045f; capCool = 9; }
void Game::message(const std::string& m, const std::string& s) { msg = m; sub = s; msgT = s.empty() ? 2.6f : 5.5f; }
const Enemy* Game::boss() const { for (auto& e : foes) if (e.type == E_BOSS && !e.gone) return &e; return nullptr; }
const char* Game::objective() const {
    if (!(pl.keys & KEY_BLUE)) return "Find the BLUE card: Galaxy cinema, projection booth";
    if (!(pl.keys & KEY_RED)) return "Find the RED card: metro control room, past the train";
    if (pl.pos.y < 25) return "Ride the Meridian Tower lift and take back the roof";
    return "Evict the Landlord";
}

// ================================================================ queries
void Game::rebuildDyn() {
    w.dyn.clear();
    for (auto& d : doors) if (d.open < (d.d.kind == DK_HINGE ? 0.35f : 0.65f)) w.dyn.push_back(d.d.kind == DK_HINGE ? d.d.box : grow(d.d.box, 0.02f, 0, 0.02f));
    for (auto& g : panes) if (!g.broken) w.dyn.push_back(g.box);
    for (auto& p : props) if (!p.broken || p.d.type == P_TOILET || p.d.type == P_VENDING || p.d.type == P_VENDING2 || p.d.type == P_ARCADE || p.d.type == P_JUKEBOX || p.d.type == P_PHONE) if (p.d.type != P_CURTAIN) w.dyn.push_back(p.box);
    for (auto& l : lifts) { AABB c = l.d.cab; w.dyn.push_back({{c.lo.x, l.y - 0.14f, c.lo.z}, {c.hi.x, l.y, c.hi.z}}); w.dyn.push_back({{c.lo.x, l.y + 2.62f, c.lo.z}, {c.hi.x, l.y + 2.72f, c.hi.z}}); }
}
Trace Game::trace(vec3 o, vec3 d, float maxT, int mask, int ignore) const {
    Trace r; r.t = maxT; RayHit h; vec3 n;
    if (w.raycast(o, d, maxT, h)) { r.t = h.t; r.kind = H_WORLD; r.n = h.n; r.tex = w.quads[size_t(h.quad)].tex; r.idx = h.quad; }
    auto test = [&](const AABB& b, HitKind k, int i, int tex) { float t = rayAABB(o, d, b, r.t, &n); if (t >= 0 && t < r.t) { r.t = t; r.kind = k; r.idx = i; r.n = n; r.tex = tex; } };
    for (size_t i = 0; i < doors.size(); i++) if (doors[i].open < 0.5f) test(doors[i].d.box, H_DOOR, int(i), doors[i].d.tex);
    if (mask & TR_GLASS) for (size_t i = 0; i < panes.size(); i++) if (!panes[i].broken) test(panes[i].box, H_GLASS, int(i), T_GLASS);
    if (mask & TR_PROP) for (size_t i = 0; i < props.size(); i++) if (!props[i].broken) test(props[i].box, H_PROP, int(i), T_METAL);
    if (mask & TR_ENEMY) for (size_t i = 0; i < foes.size(); i++) if (int(i) != ignore && !foes[i].gone && foes[i].st != ES_DEAD) test(foes[i].box(), H_ENEMY, int(i), T_FLESH);
    if (mask & TR_PLAYER) test({pl.pos - vec3{0.35f, 0, 0.35f}, pl.pos + vec3{0.35f, pl.height, 0.35f}}, H_PLAYER, 0, T_FLESH);
    for (size_t i = 0; i < lifts.size(); i++) { AABB c = lifts[i].d.cab; test({{c.lo.x, lifts[i].y - 0.14f, c.lo.z}, {c.hi.x, lifts[i].y, c.hi.z}}, H_LIFT, int(i), T_METAL); }
    r.p = o + d * r.t; return r;
}
bool Game::visible(vec3 a, vec3 b) const {
    vec3 d = b - a; float l = length(d); if (l < 0.05f) return true;
    d = d / l; for (auto& q : doors) if (q.open < 0.5f && !isGlassDoor(q)) if (rayAABB(a, d, q.d.box, l) >= 0) return false;
    for (auto& p : props) if (!p.broken && (p.d.type == P_CRACKWALL || p.d.type == P_VENDING || p.d.type == P_VENDING2)) if (rayAABB(a, d, p.box, l) >= 0) return false;
    return !w.occluded(a, d, l - 0.02f);
}
vec3 Game::spread(vec3 d, float s) { vec3 u = normalize(std::fabs(d.y) > 0.95f ? cross(d, vec3{1, 0, 0}) : cross(d, vec3{0, 1, 0})), v = cross(u, d); float a = rng.range(0, 2 * PI), r = s * std::sqrt(rng.f()); return normalize(d + u * (r * std::cos(a)) + v * (r * std::sin(a))); }

// ================================================================ effects
void Game::part(vec3 p, vec3 v, float life, float size, float gr, float grav, vec3 c, float a, int kind, bool add) { if (parts.size() > 2600) return; parts.push_back({p, v, life, life, size, gr, grav, vis.range(0, 2 * PI), vis.range(-2, 2), c, a, kind, add, kind == FX_SPARK || kind == FX_DROP || kind == FX_CHIP || kind == FX_SHARD, vis.f()}); }
void Game::gib(vec3 p, vec3 v, vec3 s, int tex, vec3 tint, float life) { if (gibs.size() > 220) gibs.erase(gibs.begin(), gibs.begin() + 20); gibs.push_back({p, v, {vis.range(0, 6), vis.range(0, 6), 0}, {vis.range(-12, 12), vis.range(-12, 12), vis.range(-6, 6)}, s, tex, tint, life}); }
void Game::decal(vec3 p, vec3 n, float size, int tex, vec3 tint) { Decal d{p + n * 0.008f, n, size, vis.range(0, 2 * PI), 90, tex, tint}; if (decals.size() < 260) decals.push_back(d); else { decals[size_t(decalPos)] = d; decalPos = (decalPos + 1) % 260; } }
void Game::flash(vec3 p, vec3 c, float r, float life) { flashes.push_back({p, c, r, life, life}); }
void Game::shake(vec3 p, float a) { float d = length(p - pl.pos); pl.shake = std::min(1.6f, pl.shake + a * sat(1 - d / 26)); }
vec3 Game::rubble(int tex) {  // how pale a wall breaks, for the holes in it
    switch (tex) { case T_BRICK_RED: case T_FAC_BRICK: case T_BRICK_DARK: return {0.92f, 0.58f, 0.46f}; case T_WOOD_PLANK: case T_WOOD_PANEL: case T_WOOD_DARK: case T_DOOR_WOOD: case T_CRATE: return {0.72f, 0.47f, 0.27f}; case T_CONCRETE: case T_CINDER: case T_STONE: case T_CONCRETE_PANEL: case T_SIDEWALK: return {0.78f, 0.76f, 0.72f}; case T_ASPHALT: case T_MARBLE_DARK: case T_ROOF_TAR: case T_PLASTIC_BLACK: return {0.36f, 0.36f, 0.37f}; case T_METAL: case T_METAL_DARK: case T_CHROME: case T_CORRUGATED: case T_DIAMOND: case T_GUNMETAL: case T_TRAIN: case T_SHUTTER: case T_DOOR_METAL: return {0.50f, 0.50f, 0.52f}; default: return {1, 0.97f, 0.92f}; }
}
void Game::puff(vec3 p, vec3 n, int tex) {
    bool metal = tex == T_METAL || tex == T_METAL_DARK || tex == T_CHROME || tex == T_CORRUGATED || tex == T_DIAMOND || tex == T_GUNMETAL || tex == T_ELEV_DOOR || tex == T_DOOR_METAL || tex == T_TRAIN || tex == T_CAR_FRONT || tex == T_CAR_REAR;
    const bool wood = tex == T_WOOD_PLANK || tex == T_WOOD_PANEL || tex == T_WOOD_DARK, brick = tex == T_BRICK_RED || tex == T_FAC_BRICK || tex == T_BRICK_DARK, pale = tex == T_PLASTER || tex == T_CEILING || tex == T_TILE_WHITE || tex == T_TILE_SUBWAY || tex == T_WALLPAPER || tex == T_WALLPAPER2;
    const vec3 c = metal ? vec3{0.24f, 0.24f, 0.25f} : wood ? vec3{0.24f, 0.155f, 0.085f} : brick ? vec3{0.215f, 0.145f, 0.118f} : pale ? vec3{0.48f, 0.46f, 0.42f} : vec3{0.30f, 0.285f, 0.265f};
    for (int i = 0; i < (metal ? 12 : 3); i++) part(p, n * vis.range(1, 5) + vis.dir() * vis.range(0.5f, 3.2f), vis.range(0.10f, 0.40f), vis.range(0.0028f, 0.0048f), 0, 9, {5, 2.7f, 0.9f}, 1, FX_SPARK, true);
    if (!metal) for (int i = 0; i < 9; i++) part(p + n * 0.02f, n * vis.range(0.8f, 3.6f) + vis.dir() * vis.range(0.3f, 1.4f), vis.range(0.5f, 1.0f), vis.range(0.004f, 0.015f), 0, 11, c * vis.range(0.5f, 1.0f), 1, FX_CHIP, false);
    if (!metal) for (int i = 0; i < 2; i++) part(p + n * (0.03f + 0.09f * i), n * (0.3f + 0.9f * i), vis.range(0.20f, 0.30f), 0.06f, 2.3f - 0.8f * i, 0, c, 1, FX_SPRAY, false);  // grit thrown out of the hole, then a thin veil that drifts off
    for (int i = 0; i < (metal ? 1 : 3); i++) part(p + n * 0.06f, n * vis.range(0.4f, 1.9f) + vis.dir() * 0.45f, vis.range(0.55f, 1.25f), 0.08f, 0.40f, -0.06f, c, metal ? 0.35f : 1.0f, FX_HAZE, false);
    if (vis.f() < 0.25f) au.playAt(SN_RICO, p, 0.35f, vis.range(0.8f, 1.3f), 25);
}
void Game::blood(vec3 p, vec3 dir, int n) {
    const float s = clampv(n / 12.f, 0.6f, 1.6f);
    for (int i = 0; i < 2; i++) part(p + dir * (0.05f + 0.09f * i), dir * vis.range(0.6f, 1.6f), vis.range(0.20f, 0.30f), vis.range(0.06f, 0.10f) * s, 1.15f * s, 2, GORE, 0.95f, FX_SPLASH, false);
    for (int i = 0; i < n * 2; i++) part(p, dir * vis.range(0.5f, 4) + vis.dir() * vis.range(0.4f, 2.6f) + vec3{0, 1, 0}, vis.range(0.4f, 1.1f), vis.range(0.0025f, 0.0085f), 0, 11, GORE, 1, FX_DROP, false);
    for (int i = 0; i < 3; i++) part(p, dir * vis.range(0.5f, 1.5f) + vis.dir() * 0.4f, vis.range(0.35f, 0.6f), 0.08f, 0.55f, 1.0f, GORE * 1.1f, 0.50f, FX_HAZE, false);
    RayHit h; vec3 d = normalize(dir + vis.dir() * 0.4f + vec3{0, -0.35f, 0}); if (w.raycast(p, d, 3.2f, h)) decal(p + d * h.t, h.n, vis.range(0.18f, 0.42f), T_BLOOD);
}
// Fire that boils out and turns to soot, the smoke it leaves, sparks and splinters.
void Game::burst(vec3 p, float s) {
    part(p, {}, 0.10f, 1.2f * s, 9, 0, {3, 1.7f, 0.7f}, 0.7f, FX_GLOW, true);
    for (int i = 0; i < 13; i++) { vec3 d = vis.dir(); d.y = d.y * 0.65f + 0.30f; part(p + d * (0.30f * s), d * (vis.range(2.0f, 7.0f) * s), vis.range(0.50f, 1.0f), vis.range(0.32f, 0.55f) * s, vis.range(2.0f, 3.6f) * s, -1.3f, {0.085f, 0.078f, 0.072f}, 1, FX_FIREBALL, false); }
    for (int i = 0; i < 9; i++) { vec3 d = vis.dir(); d.y = std::fabs(d.y); part(p + d * (0.55f * s), d * vis.range(0.7f, 2.4f), vis.range(2.4f, 4.6f), vis.range(0.50f, 0.85f) * s, 0.62f, -0.50f, {0.115f, 0.108f, 0.102f}, 0.80f, FX_SMOKE, false); }
    for (int i = 0; i < 38; i++) { vec3 d = vis.dir(); d.y = d.y * 0.8f + 0.2f; part(p, d * vis.range(4, 17), vis.range(0.4f, 1.4f), vis.range(0.006f, 0.014f), 0, 11, {6, 3.1f, 0.95f}, 1, FX_SPARK, true); }
    for (int i = 0; i < 16; i++) { vec3 d = vis.dir(); d.y = std::fabs(d.y) + 0.2f; part(p, d * vis.range(3, 10), vis.range(0.9f, 1.8f), vis.range(0.012f, 0.045f), 0, 14, vec3{0.075f, 0.070f, 0.065f} * vis.range(0.5f, 1.5f), 1, FX_CHIP, false); }
}
// Dust driven along the ground.
void Game::dust(vec3 p, float s) {
    RayHit h; if (!w.raycast(p + vec3{0, 0.1f, 0}, {0, -1, 0}, 1.6f, h)) return; const vec3 g = p + vec3{0, 0.1f - h.t, 0};
    for (int i = 0; i < 16; i++) { const float a = (float(i) + vis.f()) * 2 * PI / 16; const vec3 d{std::cos(a), 0.10f, std::sin(a)}; part(g + d * (0.35f * s) + vec3{0, 0.15f, 0}, d * (vis.range(3.5f, 7.5f) * s), vis.range(0.8f, 1.6f), vis.range(0.22f, 0.36f) * s, 0.75f, -0.10f, {0.20f, 0.185f, 0.165f}, 0.55f, FX_HAZE, false); }
}
void Game::wisp(vec3 p, vec3 v, float a) { part(p, v + vis.dir() * 0.12f, vis.range(0.6f, 1.1f), 0.035f, 0.26f, -0.5f, {0.34f, 0.33f, 0.32f}, a, FX_SMOKE, false); }
void Game::explode(vec3 p, float dmg, float rad, bool mine) {
    au.playAt(SN_EXPLODE, p, 1.2f, vis.range(0.85f, 1.12f), 90); flash(p, {14, 7.5f, 2.6f}, rad * 2.6f, 0.45f); shake(p, 1.1f);
    burst(p, clampv(rad / 4.6f, 0.6f, 1.6f)); dust(p, clampv(rad / 4.6f, 0.6f, 1.6f));
    static const vec3 D6[6] = {{0, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}}; RayHit h; for (auto& d : D6) if (w.raycast(p, d, rad * 0.4f, h)) decal(p + d * h.t, h.n, rad * 0.42f * (1 - h.t / rad), T_SCORCH);
    for (size_t i = 0; i < foes.size(); i++) { Enemy& e = foes[i]; if (e.gone || e.st == ES_DEAD) continue; vec3 c = closest(e.box(), p); float d = length(c - p); if (d > rad || (d > 0.6f && !visible(p, e.center()))) continue; float k = 1 - d / rad; hurt(int(i), dmg * (0.25f + 0.75f * k), normalize(e.center() - p), e.center(), true); }
    { vec3 c = pl.pos + vec3{0, 0.9f, 0}; float d = std::max(0.f, length(c - p) - 0.5f); if (d < rad && visible(p, c)) { float k = 1 - d / rad; pl.vel += normalize(c - p + vec3{0, 0.4f, 0}) * (11 * k); pl.ground = false; damagePlayer(dmg * k * (mine ? 0.38f : 0.5f), p); } }
    for (size_t i = 0; i < panes.size(); i++) if (!panes[i].broken && length(closest(panes[i].box, p) - p) < rad * 1.15f) breakGlass(int(i), normalize(panes[i].box.center() - p));
    for (size_t i = 0; i < props.size(); i++) if (!props[i].broken && length(closest(props[i].box, p) - p) < rad * 0.8f) damageProp(int(i), dmg, true, normalize(props[i].box.center() - p));
    noise(p, 40);
}
void Game::breakGlass(int i, vec3 dir) {
    Pane& g = panes[size_t(i)]; if (g.broken) return; g.broken = true; au.playAt(SN_GLASS, g.box.center(), 1, vis.range(0.85f, 1.15f), 45); vec3 s = g.box.hi - g.box.lo; int n = clampv(int(s.y * std::max(s.x, s.z) * 14), 14, 60);
    for (int k = 0; k < n; k++) { vec3 p = g.box.lo + s * vec3{vis.f(), vis.f(), vis.f()}; part(p, dir * vis.range(0.4f, 3.5f) + vis.dir() * 1.1f, vis.range(0.5f, 1.2f), vis.range(0.008f, 0.040f), 0, 12, vec3{0.75f, 0.9f, 1.0f} * vis.range(0.6f, 1.6f), 1, FX_SHARD, false); }
}
void Game::damageProp(int i, float d, bool blast, vec3 dir) {
    Prop& p = props[size_t(i)]; if (p.broken) return; p.t = 0.15f; if (p.d.type == P_CRACKWALL) { if (blast) breakProp(i, true); else puff(p.box.center() - dir * 0.4f, -dir, T_CONCRETE); return; }
    p.hp -= d; if (p.hp <= 0 && p.fuse < 0) { if (p.d.type == P_BARREL || p.d.type == P_PUMP) p.fuse = blast ? rng.range(0.08f, 0.25f) : 0.02f; else breakProp(i, blast); }
}
void Game::breakProp(int i, bool) {
    { Prop& p = props[size_t(i)]; if (p.broken) return; p.broken = true; }
    const PropType t = props[size_t(i)].d.type; const AABB box = props[size_t(i)].box; const vec3 c = box.center(), base = props[size_t(i)].d.pos;
    auto chunks = [&](int n, int tex, vec3 tint, float s) { for (int k = 0; k < n; k++) { vec3 q = box.lo + (box.hi - box.lo) * vec3{vis.f(), vis.f(), vis.f()}; gib(q, vis.dir() * vis.range(1, 4) + vec3{0, 2.5f, 0}, {s * vis.range(0.5f, 1.5f), s * vis.range(0.3f, 0.8f), s * vis.range(0.5f, 1.2f)}, tex, tint, 14); } };
    auto sparks = [&](int n) { for (int k = 0; k < n; k++) part(c, vis.dir() * vis.range(1, 6), vis.range(0.3f, 0.8f), 0.006f, 0, 9, {2.6f, 3.4f, 5}, 1, FX_SPARK, true); part(c, {}, 0.6f, 0.4f, 0.7f, -1, {0.2f, 0.2f, 0.2f}, 0.6f, 1, false); flash(c, {2, 3, 5}, 5, 0.2f); };
    switch (t) {
    case P_BARREL: chunks(6, T_BARREL, {1, 1, 1}, 0.16f); explode(c, 95, 4.6f, true); break;
    case P_PUMP: chunks(12, T_PAINT, {0.9f, 0.3f, 0.05f}, 0.2f); explode(c, 150, 7.5f, true); part(c, {0, 2, 0}, 2.5f, 1.5f, 2, -2, {0.1f, 0.09f, 0.09f}, 0.7f, 1, false); say("Unleaded. My favourite."); break;
    case P_HYDRANT: chunks(3, T_PAINT, {0.75f, 0.1f, 0.06f}, 0.12f); au.playAt(SN_SPRAY, c, 1, 1, 30); break;
    case P_TOILET: chunks(7, T_PAINT, {0.93f, 0.93f, 0.9f}, 0.1f); au.playAt(SN_CRATE, c, 0.8f, 1.6f, 25); break;
    case P_TV: case P_PC: case P_ARCADE: sparks(22); chunks(5, T_PLASTIC_BLACK, {1.4f, 1.4f, 1.4f}, 0.08f); au.playAt(SN_GLASS, c, 0.8f, 1.3f, 30); if (t == P_ARCADE) say("Insert coin to un-shoot."); break;
    case P_VENDING: case P_VENDING2: sparks(18); au.playAt(SN_GLASS, c, 0.9f, 0.8f, 30); for (int k = 0; k < 2; k++) { vec3 fw = dirFromAngles(props[size_t(i)].d.yaw, 0); drop(K_HEALTH, base + fw * (0.7f + 0.3f * k) + vec3{0, 0.05f, 0}); } break;
    case P_JUKEBOX: sparks(30); chunks(6, T_CHROME, {1, 0.8f, 0.5f}, 0.1f); au.playAt(SN_GLASS, c, 1, 0.7f, 30); au.musicOn = false; say("Everybody's a critic."); break;
    case P_PHONE: sparks(10); chunks(4, T_PLASTIC_BLACK, {1.5f, 1.5f, 1.5f}, 0.08f); au.playAt(SN_CRATE, c, 0.8f, 1.2f, 25); break;
    case P_CRATE: { chunks(12, T_CRATE, {1, 1, 1}, 0.2f); au.playAt(SN_CRATE, c, 1, 1, 30); float r = rng.f(); vec3 q = base + vec3{0, 0.05f, 0}; if (r < 0.22f) drop(K_HEALTH, q); else if (r < 0.4f) drop(K_PISTOL_AMMO, q); else if (r < 0.55f) drop(K_SHELLS, q); else if (r < 0.68f) drop(K_BULLETS, q); break; }
    case P_TRASH: chunks(8, T_PAPER, {0.9f, 0.9f, 0.85f}, 0.1f); chunks(3, T_CORRUGATED, {0.4f, 0.55f, 0.45f}, 0.2f); au.playAt(SN_CRATE, c, 0.7f, 1.4f, 25); break;
    case P_CRACKWALL: chunks(26, T_CINDER, {0.9f, 0.9f, 0.9f}, 0.22f); for (int k = 0; k < 10; k++) part(c + vis.dir() * 0.7f, vis.dir() * 1.2f, 2.2f, 0.7f, 0.8f, -0.1f, {0.42f, 0.4f, 0.38f}, 0.6f, 1, false); say("Renovation. No permit.", true); break;
    default: break;
    }
}
void Game::drop(PickType t, vec3 p) { Pick q; q.d = {t, p}; q.dropped = true; q.v = {rng.range(-1, 1), 2.4f, rng.range(-1, 1)}; picks.push_back(q); }

// ================================================================ damage
void Game::damagePlayer(float d, vec3 from) {
    if (pl.hp <= 0 || won || wonT >= 0) return;
    d *= SKILL_DMG[skill]; if (d < 0.5f) return;
    float a = std::min(pl.armor, d * 0.6f); pl.armor -= a; d -= a; if (!god) pl.hp -= d;
    pl.hurtFlash = std::min(1.f, pl.hurtFlash + 0.25f + d * 0.02f); pl.hurtDir = from; pl.shake = std::min(1.5f, pl.shake + d * 0.012f); pl.roll += vis.range(-1, 1) * std::min(0.08f, d * 0.004f);
    if (pl.hp <= 0) { pl.hp = 0; pl.dead = 0.001f; pl.jet = false; au.play(SN_DIE); au.jet(false); message("YOU GOT EVICTED", "Fire to try again from the last checkpoint"); msgT = 1e9f; caption.clear(); capT = 0; } else au.play(SN_HURT, 0.8f, vis.range(0.92f, 1.08f));
}
void Game::wake(int i) {
    Enemy& e = foes[size_t(i)]; if (e.st != ES_SLEEP) return; e.st = ES_CHASE; e.cool = std::max(e.cool, 0.45f); e.t = 0;
    static const Snd S[] = {SN_GRUNT_SEE, SN_BRUTE_SEE, SN_WATCH_SEE, SN_CRAWL_SEE, SN_BOSS_SEE}; au.playAt(S[e.type], e.center(), 1, e.type == E_BOSS ? 1 : vis.range(0.88f, 1.14f), e.type == E_BOSS ? 120 : 45); if (e.type == E_BOSS) { message("THE LANDLORD", "Rent is due"); say("Big guy. Big medical bill.", true); }
}
void Game::scare(vec3 p, float r) {
    bool first = true; for (auto& q : guests) first = first && q.fear <= 0;
    for (size_t i = 0; i < guests.size(); i++) { const vec3 d = w.guests[i].pos - p; if (std::fabs(d.y) > 3.5f || length(d) > r) continue; if (first && length(w.guests[i].pos - pl.pos) < 14) { first = false; say("Everybody down! Show's over."); } guests[i].fear = 11 + 0.9f * float(i % 7); }
}
void Game::noise(vec3 p, float r) { if (r > 9) scare(p, std::min(r, 24.f)); for (size_t i = 0; i < foes.size(); i++) { Enemy& e = foes[i]; if (e.st != ES_SLEEP || e.gone || e.type == E_BOSS) continue; if (length(e.pos - p) > r) continue; int n = w.navAt(e.pos, 3); if (n >= 0 && n < int(w.navDist.size()) && w.navDist[size_t(n)] < r * 1.3f) wake(int(i)); } }
EnemyPose Enemy::pose(float now) const {
    EnemyPose p; p.type = type; p.base = mTranslate(pos) * mRotY(yaw) * mScale({scale, scale, scale}); p.walk = walk; p.move = st == ES_DEAD ? 0 : move; p.aim = aim; p.attack = attack; p.pain = pain; p.time = now + phase; p.flash = flash; p.dead = st == ES_DEAD ? std::max(0.01f, t / (type == E_BOSS ? 1.6f : 0.45f)) : 0; p.gait = &gait; p.rag = rag.on ? &rag : nullptr; return p;
}
void Game::hurt(int i, float dmg, vec3 dir, vec3 at, bool blast) {
    Enemy& e = foes[size_t(i)]; if (e.st == ES_DEAD || e.gone) return;
    if (e.type == E_BOSS && blast) dmg *= 0.8f;
    if (e.scale < 0.6f) dmg *= 5;
    blood(at, dir, blast ? 6 : 5); e.hp -= dmg; e.flash = 0.4f; e.vel += dir * std::min(6.f, dmg * 0.06f) * (e.type == E_BOSS ? 0.05f : e.type == E_BRUTE ? 0.5f : 1); hitMark = 0.16f; wake(i); e.hitAt = at; e.hitPush = dir * std::min(7.f, 1.2f + dmg * 0.055f);
    { const mat4 in = mRotY(-e.yaw); gaitHit(e.gait, in.pt(at - e.pos - vec3{0, ENEMIES[e.type].h * 0.45f, 0}), in.pt(dir) * (std::min(24.f, 6 + dmg * 0.55f) * (e.type == E_BOSS ? 0.05f : e.type == E_BRUTE ? 0.6f : 1.f))); }
    if (e.hp <= 0) { kill(i, dir, blast || e.hp < -28 || e.scale < 0.6f); return; }
    float ch = sat(dmg / (e.type == E_BRUTE ? 60 : e.type == E_BOSS ? 900 : 24)); if (e.st != ES_PAIN && e.pain <= 0 && rng.f() < ch) { e.st = ES_PAIN; e.t = 0; e.pain = 1; static const Snd S[] = {SN_GRUNT_PAIN, SN_BRUTE_PAIN, SN_GRUNT_PAIN, SN_CRAWL_SEE, SN_BOSS_PAIN}; au.playAt(S[e.type], e.center(), 0.9f, vis.range(0.9f, 1.15f), 45); }
}
void Game::kill(int i, vec3 dir, bool gibbed) {
    Enemy& e = foes[size_t(i)]; e.st = ES_DEAD; e.t = 0; e.hp = 0; if (e.counted) stats.kills++;
    static const Snd S[] = {SN_GRUNT_DIE, SN_BRUTE_DIE, SN_WATCH_DIE, SN_CRAWL_DIE, SN_BOSS_DIE}; vec3 c = e.center(); float r = rng.f(); vec3 dp = e.pos + vec3{0, 0.1f, 0};
    if (!gibbed && (e.type == E_GRUNT || e.type == E_BRUTE || e.type == E_BOSS)) { mat4 b[17], gun; const EnemyPose p = [&] { EnemyPose q = e.pose(time); q.dead = 0; return q; }(); gun = enemyBones(p, b); ragStart(e.rag, e.type, b, gun, e.scale, e.vel * 0.8f, e.hitAt, e.hitPush * (e.type == E_BOSS ? 0.12f : e.type == E_BRUTE ? 0.6f : 1.f), uint32_t(i * 7919 + int(e.phase * 1000) + stats.kills)); }
    if (e.type == E_BOSS) { au.playAt(S[4], c, 1.4f, 1, 200); slow = 0.35f; wonT = 0; say("Eviction served.", true); for (size_t k = 0; k < foes.size(); k++) if (int(k) != i && foes[k].st != ES_DEAD && foes[k].st != ES_SLEEP) foes[k].hp = std::min(foes[k].hp, 1.f); return; }
    if (e.scale > 0.6f) { if (e.type == E_GRUNT && r < 0.45f) drop(r < 0.28f ? K_PISTOL_AMMO : K_BULLETS, dp); else if (e.type == E_BRUTE && r < 0.75f) drop(K_SHELLS, dp); else if (e.type == E_WATCHER && r < 0.4f) drop(K_CELLS, dp); else if (r > 0.93f) drop(K_HEALTH, dp); }
    if (gibbed) {
        e.gone = true; au.playAt(SN_SPLAT, c, 1, vis.range(0.85f, 1.2f) * (e.scale < 0.6f ? 1.6f : 1), 40); blood(c, dir, e.scale < 0.6f ? 14 : 24); if (e.scale < 0.6f) { decal(e.pos + vec3{0, 0.02f, 0}, {0, 1, 0}, 0.7f, T_BLOOD); return; }
        int skin = e.type == E_BRUTE || e.type == E_CRAWLER ? T_SCALES_PURPLE : T_SCALES; float s = e.type == E_CRAWLER ? 0.09f : 0.15f; for (int k = 0; k < (e.type == E_CRAWLER ? 6 : 13); k++) gib(c + vis.dir() * 0.35f, dir * vis.range(0, 5) + vis.dir() * vis.range(1, 5) + vec3{0, 3.4f, 0}, {s * vis.range(0.5f, 1.3f), s * vis.range(0.5f, 1.2f), s * vis.range(0.6f, 1.7f)}, k % 3 == 0 ? int(T_FLESH) : k % 4 == 1 ? int(T_ARMOR) : skin, {1, 1, 1}); if (e.type == E_WATCHER) gib(c, dir * 3 + vec3{0, 4, 0}, {0.26f, 0.26f, 0.26f}, T_EYE, {1, 1, 1});
    } else au.playAt(S[e.type], c, 1, vis.range(0.88f, 1.12f), 45);
    static const char* L[] = {"Return to sender.", "That's a late fee.", "Be kind. Rewind.", "No refunds.", "Have a nice day.", "Thank you for shopping.", "Page me never.", "Lizard? More like doormat.", "This neighbourhood just went up in value.", "Tell your mothership I said hi.", "And stay out of my zip code."};
    if (vis.f() < 0.3f) say(L[vis.irange(0, 10)]);
}

// ================================================================ pickups
bool Game::wants(PickType t) const {
    auto am = [&](Weapon k) { return pl.ammo[k] < WEAPONS[k].max; };
    switch (t) { case K_HEALTH: case K_MEDKIT: return pl.hp < 100; case K_ARMOR: return pl.armor < 100; case K_PISTOL_AMMO: return am(W_PISTOL); case K_SHELLS: return am(W_SHOTGUN); case K_BULLETS: return am(W_CHAINGUN); case K_ROCKETS: return am(W_RPG); case K_PIPES: return am(W_PIPE); case K_CELLS: return am(W_SHRINK); case K_SHOTGUN: return !pl.has[W_SHOTGUN] || am(W_SHOTGUN); case K_CHAINGUN: return !pl.has[W_CHAINGUN] || am(W_CHAINGUN); case K_JETPACK: return pl.fuel < 99; default: return true; }
}
void Game::give(PickType t) {
    auto am = [&](Weapon k, int n) { pl.ammo[k] = std::min(WEAPONS[k].max, pl.ammo[k] + n); }; auto gun = [&](Weapon k, int n, const char* l) { bool fresh = !pl.has[k]; pl.has[k] = true; am(k, n); if (fresh) { pl.want = k; au.play(SN_WEAPON); message(WEAPONS[k].name); say(l, true); } else { au.play(SN_PICKUP); message(std::string("+") + std::to_string(n) + " " + WEAPONS[k].unit); } };
    pl.pickFlash = 0.35f; const char* m = nullptr;
    switch (t) {
    case K_HEALTH: pl.hp = std::min(100.f, pl.hp + 10); m = "COLD SODA +10"; break; case K_MEDKIT: pl.hp = std::min(100.f, pl.hp + 30); m = "FIRST AID +30"; break; case K_MEGA: pl.hp = std::min(200.f, pl.hp + 100); au.play(SN_MEGA); message("ATOMIC LUNCH +100"); say("Breakfast of landlords' nightmares.", true); return;
    case K_ARMOR: pl.armor = std::min(100.f, pl.armor + 50); m = "RIOT VEST +50"; break; case K_PISTOL_AMMO: am(W_PISTOL, 24); m = "+24 9MM"; break; case K_SHELLS: am(W_SHOTGUN, 10); m = "+10 SHELLS"; break; case K_BULLETS: am(W_CHAINGUN, 50); m = "+50 BELT"; break; case K_ROCKETS: am(W_RPG, 4); m = "+4 ROCKETS"; break; case K_CELLS: am(W_SHRINK, 5); m = "+5 CELLS"; break;
    case K_PIPES: { bool fresh = !pl.has[W_PIPE]; pl.has[W_PIPE] = true; am(W_PIPE, 5); if (fresh) { au.play(SN_WEAPON); message("PIPE BOMBS", "Fire throws, right mouse sets them off"); say("Some assembly required.", true); return; } m = "+5 PIPE BOMBS"; break; }
    case K_SHOTGUN: gun(W_SHOTGUN, 12, "Twelve gauge. Zero patience."); return; case K_CHAINGUN: gun(W_CHAINGUN, 100, "Bulk discount."); return; case K_RPG: gun(W_RPG, 6, "Special delivery."); return; case K_SHRINKER: gun(W_SHRINK, 8, "Honey, I shrunk the invaders."); return;
    case K_JETPACK: pl.fuel = 100; au.play(SN_WEAPON); message("JETPACK", "J toggles it, Space climbs, Ctrl descends"); say("Traffic? What traffic?", true); return;
    case K_BLUE: pl.keys |= KEY_BLUE; au.play(SN_KEY); message("BLUE KEYCARD", "It opens the metro control room"); say("Rated R for ricochet.", true); spawnGroup(1); saveSoon = true; return;
    case K_RED: pl.keys |= KEY_RED; au.play(SN_KEY); message("RED KEYCARD", "It runs the Meridian Tower lift"); say("Going up.", true); spawnGroup(2); saveSoon = true; return; default: return;
    }
    au.play(SN_PICKUP, 0.9f); message(m);
}

// ================================================================ interaction
int Game::useTarget(int& kind, std::string* label) const {
    vec3 e = pl.eyePos(), f = aimDir(); float best = 0.55f; int id = -1; kind = -1; const char* l = "";
    auto consider = [&](const AABB& b, int k, int i, const char* t, float reach) { vec3 aim = e + f * 1.2f, c = closest(b, aim), d = c - e; float len = length(d); if (len > reach) return; float q = len < 0.3f ? 1 : dot(d / len, f); q += 0.15f * (1 - len / reach); if (q > best) { best = q; id = i; kind = k; l = t; } };
    for (size_t i = 0; i < lifts.size(); i++) { AABB c = lifts[i].d.cab; c.lo.y = lifts[i].y - 0.2f; c.hi.y = lifts[i].y + 2.6f; if (!lifts[i].moving && c.contains(pl.pos + vec3{0, 0.5f, 0})) { kind = 2; if (label) *label = lifts[i].at ? "Ride down" : "Ride up"; return int(i); } }
    for (size_t i = 0; i < doors.size(); i++) { const Door& d = doors[i]; if (d.d.kind == DK_AUTO) continue; if (length(d.d.box.center() - e) > 5) continue; const char* t = d.lift >= 0 ? (lifts[size_t(d.lift)].at == d.stop ? "Open lift" : "Call lift") : d.d.kind == DK_SECRET ? "Search" : d.target > 0.5f ? "Close" : "Open"; if (d.d.kind == DK_SECRET && d.target > 0.5f) continue; consider(d.d.box, 0, int(i), t, 2.3f); }
    for (size_t i = 0; i < props.size(); i++) { const Prop& p = props[i]; const char* t = nullptr; if (length(p.d.pos - pl.pos) > 4) continue; if (p.broken) { if (p.d.type == P_HYDRANT || p.d.type == P_TOILET) t = "Drink"; } else switch (p.d.type) { case P_TOILET: t = "Use"; break; case P_VENDING: case P_VENDING2: t = "Buy soda"; break; case P_ARCADE: t = "Play"; break; case P_JUKEBOX: t = "Jukebox"; break; case P_PHONE: t = "Pick up"; break; case P_TV: t = "Change channel"; break; case P_PC: t = "Read mail"; break; default: break; } if (t) consider(p.box, 1, int(i), t, 2.1f); }
    if (label && id >= 0) *label = l;
    return id;
}
void Game::use() {
    int k; int i = useTarget(k, nullptr); if (i < 0) return;
    if (k == 2) { Lift& l = lifts[size_t(i)]; if (l.d.key && !(pl.keys & l.d.key)) { au.play(SN_LOCKED); message("NEEDS THE RED CARD"); return; } l.to = (l.at + 1) % int(l.d.stops.size()); l.wait = 0.9f; l.moving = true; au.playAt(SN_DING, pl.pos, 0.7f); return; }
    if (k == 0) {
        Door& d = doors[size_t(i)]; vec3 c = d.d.box.center();
        if (d.d.kind == DK_LOCKED) { au.playAt(SN_LOCKED, c, 0.9f); message("NOBODY HOME"); return; }
        if (!d.unlocked) { if (!(pl.keys & d.d.key)) { au.playAt(SN_LOCKED, c); message(d.d.key == KEY_BLUE ? "NEEDS THE BLUE CARD" : "NEEDS THE RED CARD"); return; } d.unlocked = true; au.play(SN_BEEP); message("ACCESS GRANTED"); }
        if (d.lift >= 0) { Lift& l = lifts[size_t(d.lift)]; if (l.at != d.stop && !l.moving) { l.to = d.stop; l.moving = true; l.wait = 0.2f; message("LIFT IS COMING"); } else if (!l.moving) { d.target = 1; d.hold = 5; } return; }
        if (d.d.kind == DK_HINGE) { bool op = d.target < 0.5f; if (op) d.swing = d.d.axis == 'x' ? (pl.pos.z > c.z ? 1.f : -1.f) : (pl.pos.x < c.x ? 1.f : -1.f); d.target = op ? 1.f : 0.f; au.playAt(SN_DOOR, c, 0.8f, op ? 1 : 0.85f); }
        else { d.target = 1; d.hold = d.d.kind == DK_SECRET ? 1e9f : 4; au.playAt(SN_SLIDE, c, 0.9f); } return;
    }
    Prop& p = props[size_t(i)]; vec3 c = p.box.center(); p.uses++;
    if (p.broken) { if (pl.hp < 100) { pl.hp = std::min(100.f, pl.hp + 2); au.playAt(SN_SPRAY, c, 0.4f, 1.3f); } return; }
    static const char* GAME[] = {"High score. Still got it.", "The controller is broken. Definitely.", "One more quarter.", "I'd rather play the real thing.", "Level two is outside."};
    static const char* MAIL[] = {"FWD: FWD: FWD: re: lizards in the lobby.", "You have 1 new mail. It is a chain letter.", "Password is 'password'. Of course it is.", "Printer out of toner. City out of luck."};
    switch (p.d.type) {
    case P_TOILET: au.playAt(SN_FLUSH, c, 0.9f); if (p.uses == 1) { pl.hp = std::min(100.f, std::max(pl.hp, std::min(100.f, pl.hp + 10))); say("Much better.", true); } break;
    case P_VENDING: case P_VENDING2: if (p.uses > 3) { au.playAt(SN_LOCKED, c, 0.8f); message("SOLD OUT"); } else { au.playAt(SN_SODA, c); drop(K_HEALTH, p.d.pos + dirFromAngles(p.d.yaw, 0) * 0.75f + vec3{0, 0.35f, 0}); } break;
    case P_ARCADE: au.playAt(SN_COIN, c); say(GAME[vis.irange(0, 4)], true); break; case P_JUKEBOX: au.musicOn = !au.musicOn; au.playAt(SN_JUKE, c); message(au.musicOn ? "MUSIC ON" : "MUSIC OFF"); break;
    case P_PHONE: au.playAt(SN_RING, c, 0.8f); say(p.uses == 1 ? "Collect call from outer space. Declined." : "Still dead. Like them.", true); break; case P_TV: au.playAt(SN_UI, c, 0.7f); { static const int CH[] = {SC_STATIC, SC_NEWS, SC_LOTTERY, SC_CINEMA, SC_SECURITY}; p.d.var = CH[p.uses % 5]; } break; case P_PC: au.playAt(SN_UI, c, 0.7f, 1.4f); say(MAIL[vis.irange(0, 3)], true); break; default: break;
    }
}

// ================================================================ player
void Game::playerTick(const Input& in, float dt) {
    Player& p = pl; if (p.hp > 0) { p.yaw = wrapAngle(p.yaw + in.dyaw); p.pitch = clampv(p.pitch + in.dpitch, -1.5f, 1.5f); }
    bool alive = p.hp > 0; if (!alive) p.dead += dt;
    if (alive && in.use) use();
    if (alive && in.jet) { if (p.fuel > 0) { p.jet = !p.jet; message(p.jet ? "JETPACK ON" : "JETPACK OFF"); if (p.jet && p.ground) p.vel.y = 3; } else message("NO JETPACK FUEL"); }
    if (p.jet) { p.fuel -= dt * 3.2f; if (p.fuel <= 0) { p.fuel = 0; p.jet = false; message("OUT OF FUEL"); } }
    au.jet(p.jet && alive);
    bool wantC = alive && in.crouch && !p.jet; if (wantC) p.crouched = true; else if (p.crouched) { AABB b{{p.pos.x - PLAYER_R, p.pos.y + 0.05f, p.pos.z - PLAYER_R}, {p.pos.x + PLAYER_R, p.pos.y + 1.76f, p.pos.z + PLAYER_R}}; if (!w.boxBlocked(b)) p.crouched = false; }
    p.height = p.crouched ? 1.05f : 1.75f; p.eye = approach(p.eye, alive ? (p.crouched ? 0.92f : 1.6f) : 0.28f, dt * (alive ? 6 : 3)); p.stepOff = lerp(p.stepOff, 0, 1 - std::exp(-dt * 14)); p.landDip = lerp(p.landDip, 0, 1 - std::exp(-dt * 9));
    vec3 f = dirFromAngles(p.yaw, 0), r{-f.z, 0, f.x}, wish; if (alive) { if (in.fwd) wish += f; if (in.back) wish -= f; if (in.right) wish += r; if (in.left) wish -= r; } wish = normalize(wish); float speed = p.crouched ? 3.0f : in.walk ? 4.0f : 7.6f; if (p.jet) speed = 9; wish *= speed;
    float k = 1 - std::exp(-dt * (p.ground ? 13.f : p.jet ? 5.f : 3.2f)); if (p.ground || p.jet || length(wish) > 0.1f) { p.vel.x = lerp(p.vel.x, wish.x, k); p.vel.z = lerp(p.vel.z, wish.z, k); }
    if (p.jet) { float t = in.jump ? 5.5f : in.crouch ? -5.5f : 0; p.vel.y = lerp(p.vel.y, t, 1 - std::exp(-dt * 5)); if (p.pos.y > 48 && p.vel.y > 0) p.vel.y = 0; if (vis.f() < dt * 60) { vec3 q = p.pos + vec3{0, 0.8f, 0} - f * 0.35f; part(q, {vis.range(-0.5f, 0.5f), -5, vis.range(-0.5f, 0.5f)}, 0.25f, 0.14f, 0.3f, 0, {3, 1.4f, 0.4f}, 0.7f, 0, true); } }
    else { p.vel.y -= 18.5f * dt; if (alive && in.jump && p.ground) { p.vel.y = 6.7f; p.ground = false; p.air = 0.2f; au.play(SN_JUMP, 0.5f, vis.range(0.95f, 1.05f)); } }
    float fall = p.vel.y; bool was = p.ground; vec3 old = p.pos; MoveResult m = w.move(p.pos, PLAYER_R, p.height, p.vel * dt, 0.56f, was && p.vel.y <= 0 && !p.jet);
    for (auto& q : w.guests) { vec3 d = p.pos - q.pos; if (std::fabs(d.y) > 1.6f) continue; d.y = 0; const float l = length(d), r = 0.50f; if (l < r) w.move(p.pos, PLAYER_R, p.height, (l > 0.01f ? d / l : vec3{1, 0, 0}) * std::min(r - l, dt * 5), 0.56f, was); }  // guests are in the way, but give
    p.pos.x = clampv(p.pos.x, -62.4f, 81.3f); p.pos.z = clampv(p.pos.z, -51.4f, 48.9f); p.stepOff = clampv(p.stepOff - m.stepped, -0.6f, 0.6f); p.ground = m.ground; if (m.ceil && p.vel.y > 0) p.vel.y = 0;
    if (m.wall && dt > 0) { p.vel.x = (p.pos.x - old.x) / dt; p.vel.z = (p.pos.z - old.z) / dt; }
    if (m.ground) { if (!was) { if (fall < -5) { p.landDip = std::min(0.35f, -fall * 0.018f); au.play(SN_LAND, sat(-fall / 14)); noise(p.pos, 8); } if (fall < -13.5f) damagePlayer((-fall - 13.5f) * 5.5f / std::max(0.4f, SKILL_DMG[skill]), p.pos); } p.vel.y = 0; p.air = 0; } else p.air += dt;
    if (p.pos.y < -20) { p.pos = w.start; p.vel = {}; }
    float sp = std::sqrt(p.vel.x * p.vel.x + p.vel.z * p.vel.z); p.bobAmp = lerp(p.bobAmp, p.ground ? sat(sp / 7.6f) : 0, 1 - std::exp(-dt * 8)); p.bob += dt * (4 + sp * 1.05f) * (p.ground && sp > 0.5f ? 1 : 0); p.stepT += p.ground ? sp * dt : 0; if (p.stepT > 2.7f) { p.stepT = 0; au.play(vis.f() < 0.5f ? SN_STEP1 : SN_STEP2, p.crouched ? 0.12f : 0.3f, vis.range(0.9f, 1.1f)); }
    p.roll = lerp(p.roll, alive ? -dot(p.vel, r) * 0.0022f : 0.9f, 1 - std::exp(-dt * 7)); p.shake = std::max(0.f, p.shake - dt * 2.4f); p.hurtFlash = std::max(0.f, p.hurtFlash - dt * 1.9f); p.pickFlash = std::max(0.f, p.pickFlash - dt * 1.6f); if (p.hp > 100 && alive) p.hp = std::max(100.f, p.hp - dt * 0.6f);
    if (!alive) return;
    // stomp anything shrunken
    for (size_t i = 0; i < foes.size(); i++) { Enemy& e = foes[i]; if (e.gone || e.st == ES_DEAD || e.scale > 0.5f) continue; vec3 d = e.pos - p.pos; if (d.x * d.x + d.z * d.z < 0.5f && std::fabs(d.y) < 0.8f) { hurt(int(i), 999, {0, -1, 0}, e.center(), false); say("Squish."); } }
    for (auto& q : picks) { if (q.taken) continue; vec3 d = q.d.pos - p.pos; if (d.x * d.x + d.z * d.z < 0.95f && d.y > -1.2f && d.y < 1.7f && wants(q.d.type)) { PickType t = q.d.type; q.taken = true; give(t); break; } }
    for (size_t i = 0; i < w.secrets.size(); i++) if (!secretFound[i] && w.secrets[i].box.contains(p.pos + vec3{0, 0.4f, 0})) { secretFound[i] = 1; stats.secrets++; au.play(SN_SECRET); message("A SECRET PLACE", w.secrets[i].name); }
    int cx = clampv(int((p.pos.x + 64) / 2), 0, 79), cz = clampv(int((p.pos.z + 54) / 2), 0, 59); for (int z = -7; z <= 7; z++) for (int x = -7; x <= 7; x++) { int a = cx + x, b = cz + z; if (a >= 0 && b >= 0 && a < 80 && b < 60 && x * x + z * z < 50) seen[size_t(b * 80 + a)] = 1; }
}

// ================================================================ player weapons
void Game::shot(vec3 dir, float dmg, float range, float headMul) {
    vec3 o = pl.eyePos(); int guard = 0; stats.shots++;
    while (guard++ < 4) {
        Trace t = trace(o, dir, range, TR_ENEMY | TR_GLASS | TR_PROP); if (t.kind == H_NONE) return;
        if (t.kind == H_GLASS) { breakGlass(t.idx, dir); o = t.p + dir * 0.05f; continue; }
        if (t.kind == H_ENEMY) { Enemy& e = foes[size_t(t.idx)]; AABB b = e.box(); bool head = e.type != E_WATCHER && t.p.y > b.hi.y - (b.hi.y - b.lo.y) * 0.17f; stats.hits++; hurt(t.idx, dmg * (head ? headMul : 1), dir, t.p, false); return; }
        if (t.kind == H_PROP) { damageProp(t.idx, dmg, false, dir); puff(t.p, t.n, props[size_t(t.idx)].d.type == P_CRATE ? T_WOOD_PLANK : T_METAL); return; }
        if (t.kind == H_DOOR && isGlassDoor(doors[size_t(t.idx)])) { puff(t.p, t.n, T_METAL); return; }
        puff(t.p, t.n, t.tex); if (t.kind == H_WORLD && t.tex != T_CHAINLINK) decal(t.p, t.n, 0.036f + dmg * 0.0009f, T_BULLETHOLE, rubble(t.tex)); return;
    }
}
void Game::kickHit() {
    vec3 o = pl.eyePos() - vec3{0, 0.25f, 0}, d = aimDir(); Trace best; best.t = 99; for (float a : {0.f, -0.25f, 0.25f}) for (float b : {0.f, -0.35f}) { Trace t = trace(o, dirFromAngles(pl.yaw + a, pl.pitch + b), 2.1f, TR_ENEMY | TR_GLASS | TR_PROP); if (t.kind == H_NONE) continue; float q = t.kind == H_ENEMY ? t.t - 5 : t.t + std::fabs(a) + std::fabs(b); if (q < best.t) { best = t; best.t = q; } }
    if (best.kind == H_NONE) return;
    au.play(SN_KICKHIT, 0.9f, vis.range(0.9f, 1.1f)); pl.shake = std::min(1.f, pl.shake + 0.25f);
    if (best.kind == H_ENEMY) { Enemy& e = foes[size_t(best.idx)]; if (e.type != E_BOSS) e.vel += d * 6 + vec3{0, 1.5f, 0}; hurt(best.idx, 28, d, best.p, false); }
    else if (best.kind == H_GLASS) breakGlass(best.idx, d); else if (best.kind == H_PROP) damageProp(best.idx, 26, false, d);
    else if (best.kind == H_DOOR) { Door& q = doors[size_t(best.idx)]; if (q.d.kind == DK_HINGE && q.target < 0.5f) { q.swing = q.d.axis == 'x' ? (pl.pos.z > q.d.box.center().z ? 1.f : -1.f) : (pl.pos.x < q.d.box.center().x ? 1.f : -1.f); q.target = 1; q.open = 0.4f; au.playAt(SN_DOOR, best.p, 1, 1.3f); } }
}
void Game::weaponTick(const Input& in, float dt) {
    Player& p = pl; bool alive = p.hp > 0; p.cool -= dt; p.sinceFire += dt; p.kick += dt; p.press += dt; bool pressed = in.fire && !p.fireHeld, altP = in.alt && !p.altHeld; p.fireHeld = in.fire; p.altHeld = in.alt;
    auto usable = [&](int k) { return k == W_BOOT || (p.has[k] && (p.ammo[k] > 0 || (k == W_PIPE && std::any_of(projs.begin(), projs.end(), [](const Proj& q) { return q.kind == PJ_PIPE; })))); };
    if (in.slot >= 0 && in.slot < W_COUNT && p.has[in.slot]) { if (usable(in.slot)) p.want = Weapon(in.slot); else { au.play(SN_EMPTY, 0.6f); message("NO AMMO"); } }
    if (in.wheel) { int k = p.want; for (int i = 0; i < W_COUNT; i++) { k = (k + (in.wheel > 0 ? 1 : W_COUNT - 1)) % W_COUNT; if (usable(k)) break; } p.want = Weapon(k); }
    if (p.want != p.cur) { p.raise -= dt * 6; if (p.raise <= 0) { p.raise = 0; p.cur = p.want; p.reload = 0; p.cool = 0.1f; p.sinceFire = 9; p.pumped = true; } } else p.raise = std::min(1.f, p.raise + dt * 4.5f);
    if (alive && in.kick && p.kick > 0.45f) { p.kick = 0; au.play(SN_KICK, 0.8f, vis.range(0.95f, 1.05f)); } if (p.kick - dt < 0.13f && p.kick >= 0.13f) kickHit();
    p.spinV = approach(p.spinV, p.cur == W_CHAINGUN && in.fire && alive && p.ammo[W_CHAINGUN] > 0 ? 34.f : 0.f, dt * 60); p.spin += p.spinV * dt;
    if (p.cur == W_PISTOL) { if (p.reload > 0) { p.reload -= dt; if (p.reload <= 0) { p.reload = 0; p.clip = std::min(12, p.ammo[W_PISTOL]); } } else if (alive && ((p.clip <= 0 && p.ammo[W_PISTOL] > 0 && p.sinceFire > 0.12f) || (in.reload && p.clip < 12 && p.ammo[W_PISTOL] > p.clip))) { p.reload = 0.95f; au.play(SN_RELOAD, 0.8f); } }
    if (p.cur == W_SHOTGUN && !p.pumped && p.sinceFire > 0.32f) { p.pumped = true; au.play(SN_PUMP, 0.8f); vec3 r{std::cos(p.yaw), 0, -std::sin(p.yaw)}; gib(p.eyePos() + aimDir() * 0.45f + r * 0.2f - vec3{0, 0.12f, 0}, r * 2.4f + vec3{0, 1.8f, 0} + p.vel, {0.012f, 0.012f, 0.034f}, T_PAINT, {0.9f, 0.12f, 0.08f}, 8); }
    if (!alive || p.raise < 0.95f || p.want != p.cur || p.cool > 0 || p.reload > 0) return;
    vec3 e = p.eyePos(), d = aimDir(), r{std::cos(p.yaw), 0, -std::sin(p.yaw)}, u = cross(r, d); auto muzzle = [&](float fw) { vec3 m = e + r * 0.14f - u * 0.12f; Trace t = trace(m, d, fw + 0.15f, 0); return m + d * std::min(fw, std::max(0.f, t.t - 0.15f)); }; auto aimed = [&](vec3 from) { Trace t = trace(e, d, 200, TR_ENEMY | TR_GLASS | TR_PROP); return t.t < 2 ? d : normalize(t.p - from); };
    auto fired = [&](float cd, float light) { p.cool = cd; p.sinceFire = 0; if (light > 0) flash(e + d * 0.9f, vec3{5, 3.2f, 1.4f} * light, 10, 0.07f); noise(p.pos, 34); }; auto brass = [&](vec3 s, vec3 tint) { gib(e + d * 0.42f + r * 0.16f - u * 0.1f, r * vis.range(1.6f, 2.8f) + u * vis.range(1.4f, 2.2f) + p.vel, s, T_CHROME, tint, 6); };
    auto empty = [&] { if (!pressed) return; au.play(SN_EMPTY, 0.7f); static const Weapon ORDER[] = {W_CHAINGUN, W_SHOTGUN, W_PISTOL, W_RPG, W_SHRINK, W_BOOT}; for (Weapon k : ORDER) if (usable(k)) { p.want = k; break; } };
    float mv = std::sqrt(p.vel.x * p.vel.x + p.vel.z * p.vel.z) / 7.6f;
    switch (p.cur) {
    case W_BOOT: if (in.fire && p.kick > 0.45f) { p.kick = 0; au.play(SN_KICK, 0.8f, vis.range(0.95f, 1.05f)); } break;
    case W_PISTOL: if (!in.fire) break; if (p.ammo[W_PISTOL] <= 0) { empty(); break; } if (p.clip <= 0) break; p.clip--; p.ammo[W_PISTOL]--; shot(spread(d, 0.004f + mv * 0.008f), 12, 160, 2.2f); au.play(SN_PISTOL, 0.8f, vis.range(0.96f, 1.05f)); fired(pressed ? 0.14f : 0.2f, 1); wisp(muzzle(0.72f), d * 0.7f, 0.16f); brass({0.006f, 0.006f, 0.013f}, {1, 0.75f, 0.3f}); p.pitch += 0.005f; break;
    case W_SHOTGUN: if (!in.fire) break; if (p.ammo[W_SHOTGUN] <= 0) { empty(); break; } p.ammo[W_SHOTGUN]--; { int s = stats.shots; for (int i = 0; i < 9; i++) shot(spread(d, 0.055f), 9.5f, 90, 1.5f); stats.shots = s + 1; } au.play(SN_SHOTGUN, 1, vis.range(0.96f, 1.04f)); fired(0.86f, 1.8f); for (int i = 0; i < 4; i++) wisp(muzzle(0.95f + 0.12f * i), d * vis.range(0.6f, 2.0f), 0.24f); p.pumped = false; p.pitch += 0.022f; p.shake = std::min(1.f, p.shake + 0.3f); break;
    case W_CHAINGUN: if (!in.fire) break; if (p.ammo[W_CHAINGUN] <= 0) { empty(); break; } if (p.spinV < 16) break; p.ammo[W_CHAINGUN]--; { vec3 q = spread(d, 0.02f + mv * 0.012f); shot(q, 10, 160, 1.6f); if (p.ammo[W_CHAINGUN] % 2 == 0) { Trace t = trace(e, q, 120, TR_ENEMY); vec3 a = muzzle(0.9f); if (length(t.p - a) > 3) tracers.push_back({a, t.p, {3, 2, 0.8f}, 0.04f, 0.012f}); } } au.play(SN_CHAINGUN, 0.75f, vis.range(0.94f, 1.06f)); fired(0.075f, 1.1f); if (p.ammo[W_CHAINGUN] % 2) wisp(muzzle(0.95f), d * 0.9f, 0.14f); brass({0.006f, 0.006f, 0.018f}, {1, 0.75f, 0.3f}); p.pitch += rng.range(-0.001f, 0.004f); p.yaw += rng.range(-0.002f, 0.002f); break;
    case W_RPG: if (!in.fire) break; if (p.ammo[W_RPG] <= 0) { empty(); break; } p.ammo[W_RPG]--; stats.shots++; { vec3 m = muzzle(0.8f); Proj q{PJ_ROCKET, m, aimed(m) * 30, 6, 85, 4.8f, true, -1}; projs.push_back(q); } au.play(SN_RPG); fired(0.8f, 1.5f); p.pitch += 0.018f; for (int i = 0; i < 8; i++) part(e - d * 0.4f + r * 0.25f, -d * vis.range(2, 5) + vis.dir() * 0.7f, 0.7f, 0.2f, 1.2f, -0.4f, {0.4f, 0.4f, 0.4f}, 0.4f, 1, false); break;
    case W_PIPE:
        if (altP) { bool any = false; int n = 0; for (auto& q : projs) if (q.kind == PJ_PIPE) { any = true; q.life = std::min(q.life, 0.02f + 0.09f * n++); } p.press = 0; p.cool = 0.25f; au.play(any ? SN_BEEP : SN_EMPTY, 0.8f); break; }
        if (!pressed) break; if (p.ammo[W_PIPE] <= 0) { empty(); break; } p.ammo[W_PIPE]--; stats.shots++; { vec3 m = muzzle(0.5f); Proj q{PJ_PIPE, m, d * 13 + vec3{0, 3.2f, 0} + p.vel * 0.7f, 1e9f, 125, 5.4f, true, -1}; q.spin = 14; projs.push_back(q); } au.play(SN_THROW, 0.8f); p.cool = 0.5f; p.sinceFire = 0; break;
    case W_SHRINK: if (!in.fire) break; if (p.ammo[W_SHRINK] <= 0) { empty(); break; } p.ammo[W_SHRINK]--; stats.shots++; { vec3 m = muzzle(0.6f); projs.push_back({PJ_SHRINK, m, aimed(m) * 34, 4, 0, 0, true, -1}); } au.play(SN_SHRINK, 0.9f); p.cool = 0.62f; p.sinceFire = 0; flash(e + d, {0.8f, 5, 1.6f}, 9, 0.12f); noise(p.pos, 18); break;
    default: break;
    }
}
