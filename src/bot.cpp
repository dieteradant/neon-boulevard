#include "bot.h"
static AABB grow(const AABB& b, float x, float y, float z) { return {b.lo - vec3{x, y, z}, b.hi + vec3{x, y, z}}; }

Input Bot::step(Game& g, float dt) {
    Input in; Player& p = g.pl; World& w = g.w; if (p.hp <= 0) return in;
    useCd -= dt; refield -= dt; wig -= dt; pickT -= dt; bool roof = p.pos.y > 25; const Enemy* boss = g.boss();
    vec3 want = goal; auto pos = [&](PickType t) { for (auto& q : g.picks) if (q.d.type == t && !q.taken) return q.d.pos; return p.pos; };
    if (!(p.keys & KEY_BLUE)) { want = pos(K_BLUE); status = "blue"; } else if (!(p.keys & KEY_RED)) { want = pos(K_RED); status = "red"; } else if (!roof) { AABB c = g.lifts[0].d.cab; want = {c.center().x, c.lo.y, c.center().z}; status = "lift"; } else if (boss) { want = boss->pos; status = "boss"; }
    if (pickT <= 0) { pickT = 0.5f; pickGoal = -1; float best = 1e9f; for (size_t i = 0; i < g.picks.size(); i++) { auto& q = g.picks[i]; if (q.taken || !g.wants(q.d.type) || std::find(skip.begin(), skip.end(), int(i)) != skip.end()) continue; if (q.d.type == K_JETPACK) continue; int n = w.navAt(q.d.pos, 1.2f); if (n < 0) continue; float d = w.navDist[size_t(n)], lim = 9; if (q.d.type >= K_SHOTGUN && q.d.type <= K_SHRINKER && !p.has[q.d.type - K_SHOTGUN + W_SHOTGUN]) lim = 60; else if (p.hp < 50 && (q.d.type == K_HEALTH || q.d.type == K_MEDKIT || q.d.type == K_MEGA)) lim = 60; else if (roof && p.ammo[W_RPG] < 3 && q.d.type == K_ROCKETS) lim = 60; if (d < lim && d < best) { best = d; pickGoal = int(i); } } }
    if (pickGoal >= 0 && !g.picks[size_t(pickGoal)].taken) { want = g.picks[size_t(pickGoal)].d.pos; status += "+pick"; }
    if (refield <= 0 || length(want - goal) > 1.5f) { goal = want; refield = 1; std::vector<AABB> bl; for (auto& d : g.doors) if (d.d.kind == DK_LOCKED || d.d.kind == DK_SECRET || (d.d.key && !(p.keys & d.d.key))) bl.push_back(grow(d.d.box, 0.3f, 0, 0.3f)); for (auto& q : g.props) if (q.d.type == P_CRACKWALL && !q.broken) bl.push_back(grow(q.box, 0.1f, 0, 0.2f)); w.flood(goal, 400, field, &bl); }
    // --- target
    int tgt = -1; float bd = 38; vec3 eye = p.eyePos(); for (size_t i = 0; i < g.foes.size(); i++) { const Enemy& e = g.foes[i]; if (e.gone || e.st == ES_DEAD) continue; float d = length(e.center() - eye); if (d < bd * (e.type == E_BOSS ? 1.5f : 1) && g.visible(eye, e.center()) && g.trace(eye, (e.center() - eye) / d, d, 0, -1).t > d - 0.6f) { bd = d; tgt = int(i); } }
    vec3 move; int n = w.navAt(p.pos, 1.0f); float rem = n >= 0 ? field[size_t(n)] : 1e9f;
    if (n >= 0) { int c = n; for (int s = 0; s < 2; s++) { int bi = c; float b = field[size_t(c)]; for (int j : w.nav[size_t(c)].nb) if (j >= 0 && field[size_t(j)] < b - 1e-3f) { b = field[size_t(j)]; bi = j; } if (bi == c) break; c = bi; } vec3 q = w.navPos(c) - p.pos; q.y = 0; move = c == n ? vec3{want.x - p.pos.x, 0, want.z - p.pos.z} : q; }
    if (roof && !g.lifts.empty()) { AABB c = g.lifts[0].d.cab; if (p.pos.x > c.lo.x - 0.1f && p.pos.x < c.hi.x + 0.1f && p.pos.z < c.hi.z - 0.15f && p.pos.z > c.lo.z - 0.1f) move = {(c.center().x - p.pos.x) * 0.8f, 0, 1}; }
    { char t[200]; vec3 a = n >= 0 ? w.navPos(n) : vec3{}; std::snprintf(t, sizeof t, "at %.2f %.2f %.2f node %d (%.2f %.2f %.2f) left %.1f move %.2f %.2f", p.pos.x, p.pos.y, p.pos.z, n, a.x, a.y, a.z, rem, move.x, move.z); note = t; }
    if (rem < 0.8f) move = {want.x - p.pos.x, 0, want.z - p.pos.z};
    // caught in a corner, the nearest way point may lie behind a wall: walk back to the best one in plain sight
    esc -= dt; if (stuck > 0.9f && esc <= 0) { float best = 1e9f; for (size_t i = 0; i < w.nav.size(); i++) { const vec3 q = w.navPos(int(i)), d = q - p.pos; const float l = std::sqrt(d.x * d.x + d.z * d.z); if (std::fabs(d.y) > 1.6f || l > 3 || l < 0.35f || field[i] + l * 0.5f >= best) continue; if (!g.visible(p.pos + vec3{0, 0.35f, 0}, q + vec3{0, 0.35f, 0}) || !g.visible(p.eyePos(), q + vec3{0, 1.5f, 0})) continue; const float sc = field[i] + l * 0.5f + rng.range(0, 3); if (sc >= best) continue; best = sc; escTo = q; } if (best < 1e8f) esc = 1.6f; }
    if (esc > 0) { move = {escTo.x - p.pos.x, 0, escTo.z - p.pos.z}; if (length(move) < 0.25f) esc = 0; }
    move = length(move) > 0.12f ? normalize(move) : vec3{};
    float ty = p.yaw, tp = 0;
    if (tgt >= 0) { const Enemy& e = g.foes[size_t(tgt)]; char t[160]; const vec3 c = e.center(); std::snprintf(t, sizeof t, "  aiming at type %d state %d hp %.0f at %.2f %.2f %.2f, %.1f m, scale %.2f", int(e.type), int(e.st), e.hp, c.x, c.y, c.z, bd, e.scale); note += t; }
    if (tgt >= 0) {
        const Enemy& e = g.foes[size_t(tgt)]; vec3 d = e.center() + e.vel * (bd / 90) - eye; ty = std::atan2(-d.x, -d.z); tp = std::asin(clampv(d.y / length(d), -1.f, 1.f)); float err = std::fabs(wrapAngle(ty - p.yaw)) + std::fabs(tp - p.pitch); int best = W_BOOT;
        if (e.type == E_BOSS && p.ammo[W_RPG] > 0 && bd > 6) best = W_RPG; else if (bd < 11 && p.ammo[W_SHOTGUN] > 0) best = W_SHOTGUN; else if (p.ammo[W_CHAINGUN] > 0) best = W_CHAINGUN; else if (p.ammo[W_PISTOL] > 0) best = W_PISTOL; else if (p.ammo[W_SHOTGUN] > 0) best = W_SHOTGUN; else if (p.ammo[W_RPG] > 0 && bd > 6) best = W_RPG;
        if (p.want != best) in.slot = best; in.fire = err < 0.08f + 0.35f / bd; if (e.scale < 0.6f || best == W_BOOT) move = normalize(vec3{e.pos.x - p.pos.x, 0, e.pos.z - p.pos.z}); if (bd < 1.8f) in.kick = true;
        if (wig <= 0) { wig = rng.range(0.4f, 1.1f); side = -side; } if (bd < 14 && best != W_BOOT) { vec3 f = normalize(vec3{d.x, 0, d.z}); move = vec3{-f.z, 0, f.x} * float(side) + (bd < 5 ? -f : f * 0.2f); }
    } else if (length(move) > 0.1f) ty = std::atan2(-move.x, -move.z);
    in.dyaw = clampv(wrapAngle(ty - p.yaw), -9 * dt, 9 * dt); in.dpitch = clampv(tp - p.pitch, -7 * dt, 7 * dt);
    vec3 f = dirFromAngles(p.yaw, 0), r{-f.z, 0, f.x}; float a = dot(move, f), b = dot(move, r); in.fwd = a > 0.38f; in.back = a < -0.38f; in.right = b > 0.38f; in.left = b < -0.38f; if (rem < 3 && tgt < 0) in.walk = true;
    int k; int u = g.useTarget(k, nullptr); if (u >= 0 && useCd <= 0) { if (k == 0) { const Door& d = g.doors[size_t(u)]; if (d.target < 0.5f && d.d.kind != DK_SECRET && d.d.kind != DK_LOCKED && !(d.lift >= 0 && roof)) { in.use = true; useCd = 1; } } else if (k == 2 && (p.keys & KEY_RED) && !roof && pickGoal < 0) { in.use = true; useCd = 3; } }
    float moved = length(p.pos - last); last = p.pos; if (length(move) > 0.3f && moved < 1.2f * dt) stuck += dt; else stuck = std::max(0.f, stuck - dt * 2); if (stuck > 0.45f) in.kick = true; if (stuck > 0.7f) in.jump = std::fmod(stuck, 0.5f) < 0.1f; if (stuck > 1.6f) { bool l = std::fmod(stuck, 1.4f) < 0.7f; in.left = l; in.right = !l; if (stuck > 5 && pickGoal >= 0) { skip.push_back(pickGoal); pickGoal = -1; stuck = 0; } } if (stuck > 9) { stuck = 0; }
    return in;
}
