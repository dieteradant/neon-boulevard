// Enemies, projectiles, doors, lift, props and particles: everything that moves on its own.
#include "game.h"
static AABB grow(const AABB& b, float x, float y, float z) { return {b.lo - vec3{x, y, z}, b.hi + vec3{x, y, z}}; }
static float yawTo(vec3 d) { return std::atan2(-d.x, -d.z); }

vec3 Game::pathDir(const Enemy& e, float& remain) {
    remain = 1e9f; int n = w.navAt(e.pos, e.type == E_WATCHER ? 4.5f : 1.3f); if (n < 0) return {};
    remain = w.navDist[size_t(n)]; if (remain > 1e8f) { float b = 1e9f; int bi = -1; for (int j : w.nav[size_t(n)].nb) if (j >= 0 && w.navDist[size_t(j)] < b) { b = w.navDist[size_t(j)]; bi = j; } if (bi < 0) return {}; n = bi; remain = b; }
    int c = n; for (int s = 0; s < 3; s++) { int bi = c; float b = w.navDist[size_t(c)]; for (int j : w.nav[size_t(c)].nb) if (j >= 0 && w.navDist[size_t(j)] < b - 1e-3f) { b = w.navDist[size_t(j)]; bi = j; } if (bi == c) break; c = bi; if (s == 1 && std::fabs(w.navPos(c).y - e.pos.y) > 0.3f) break; }
    vec3 d = w.navPos(c) - e.pos; if (c == n && d.x * d.x + d.z * d.z < 0.04f) return {}; return d;
}
void Game::enemyFire(int i) {
    scare(foes[size_t(i)].pos, 22); Enemy& e = foes[size_t(i)]; vec3 f = dirFromAngles(e.yaw, 0), r{-f.z, 0, f.x}, target = pl.pos + vec3{0, pl.height * 0.62f, 0};
    auto aim = [&](vec3 from, float s) { return spread(normalize(target - from), s); };
    auto pellets = [&](vec3 m, int n, float s, float dmg, vec3 col) { for (int k = 0; k < n; k++) { vec3 d = aim(m, s); int g = 0; vec3 o = m; while (g++ < 3) { Trace t = trace(o, d, 70, TR_ALL, i); if (k % 2 == 0 && g == 1) tracers.push_back({m, t.p, col, 0.05f, 0.012f}); if (t.kind == H_GLASS) { breakGlass(t.idx, d); o = t.p + d * 0.05f; continue; } if (t.kind == H_PLAYER) damagePlayer(dmg * (1 - 0.5f * sat(t.t / 30)), e.pos); else if (t.kind == H_PROP) { damageProp(t.idx, dmg, false, d); puff(t.p, t.n, T_METAL); } else if (t.kind == H_WORLD || t.kind == H_DOOR) { puff(t.p, t.n, t.tex); if (t.kind == H_WORLD) decal(t.p, t.n, 0.036f, T_BULLETHOLE, rubble(t.tex)); } break; } } };
    e.attack = 1; e.gait.kick = 1;
    switch (e.type) {
    case E_GRUNT: { vec3 m = e.pos + vec3{0, 1.28f, 0} + f * 0.75f + r * 0.27f; projs.push_back({PJ_LASER, m, aim(m, 0.035f) * 27, 3, 7, 0, false, i}); au.playAt(SN_LASER, m, 0.7f, vis.range(0.92f, 1.1f), 45); flash(m, {4, 0.7f, 0.4f}, 5, 0.09f); break; }
    case E_BRUTE: { vec3 m = e.pos + vec3{0, 1.3f, 0} + f * 0.95f + r * 0.36f; pellets(m, 7, 0.075f, 4.2f, {3, 1.8f, 0.7f}); au.playAt(SN_SHOTGUN, m, 0.9f, vis.range(0.8f, 0.9f), 60); flash(m, {5, 3, 1.2f}, 8, 0.09f); break; }
    case E_WATCHER: { vec3 m = e.center() + f * 0.5f; projs.push_back({PJ_PLASMA, m, aim(m, 0.02f) * 14, 5, 15, 1.4f, false, i}); au.playAt(SN_PLASMA, m, 0.8f, vis.range(0.92f, 1.1f), 45); flash(m, {0.6f, 2, 5}, 6, 0.12f); break; }
    case E_CRAWLER: if (length(pl.pos - e.pos) < 1.75f) { damagePlayer(8, e.pos); au.playAt(SN_BITE, e.pos, 0.9f, vis.range(0.9f, 1.15f)); } break;
    case E_BOSS: if (e.mode == 0) { vec3 m = e.pos + vec3{0, 3.0f, 0} + f * 2.1f - r * 1.0f; pellets(m, 1, 0.045f, 5.5f, {3, 1.8f, 0.6f}); tracers.push_back({m, m + aim(m, 0.05f) * 30, {3, 1.8f, 0.6f}, 0.05f, 0.03f}); au.playAt(SN_CHAINGUN, m, 1, vis.range(0.7f, 0.76f), 90); flash(m, {5, 3, 1}, 11, 0.06f); }
        else if (e.mode == 1) { vec3 m = e.pos + vec3{0, 3.0f, 0} + f * 2.0f + r * 1.0f; projs.push_back({PJ_ROCKET, m, aim(m, 0.025f) * 17, 7, 42, 4.0f, false, i}); au.playAt(SN_RPG, m, 1.2f, 0.75f, 90); flash(m, {6, 3, 1}, 12, 0.12f); }
        else { shake(e.pos, 1.3f); dust(e.pos + vec3{0, 0.3f, 0}, 1.5f); au.playAt(SN_EXPLODE, e.pos, 0.8f, 0.6f, 60); vec3 d = pl.pos - e.pos; float l = length(d); if (l < 6.5f && pl.ground) { damagePlayer(26 * (1 - l / 9), e.pos); pl.vel += normalize(d) * 9 + vec3{0, 6, 0}; pl.ground = false; } }
        break;
    default: break;
    }
}
void Game::enemyTick(int i, float dt) {
    Enemy& e = foes[size_t(i)]; const EnemyInfo& D = ENEMIES[e.type]; if (e.gone) return;
    e.t += dt; e.flash = std::max(0.f, e.flash - dt * 3); e.pain = std::max(0.f, e.pain - dt * 2.2f); e.attack = std::max(0.f, e.attack - dt * 4); float r = std::min(0.34f, D.r) * e.scale + 0.02f, h = D.h * e.scale; if (e.type == E_BOSS) r = 0.85f; bool fly = e.type == E_WATCHER;
    if (e.st == ES_DEAD) {
        if (e.rag.on) {
            const unsigned ev = ragTick(w, e.rag, e.type, dt); const vec3 hip = (e.rag.p[R_HIP_R] + e.rag.p[R_HIP_L]) * 0.5f, chest = e.rag.p[R_FRONT]; e.pos = {hip.x, std::min(hip.y, e.pos.y + 0.05f), hip.z}; e.ground = true;
            if ((ev & RAG_THUD) && e.t > 0.12f && e.cool > -90) { e.cool = -99; au.playAt(SN_LAND, chest, e.type == E_BOSS ? 1.4f : 0.7f, e.type == E_BOSS ? 0.45f : e.type == E_BRUTE ? 0.62f : 0.8f, 40); if (e.type == E_BOSS) shake(chest, 1.1f); else blood(chest, {0, 0.4f, 0}, 5); }
            if (e.type != E_BOSS) { if (e.t > 0.9f && !e.settled) { e.settled = true; RayHit h; if (w.raycast(chest + vec3{0, 0.25f, 0}, {0, -1, 0}, 1.6f, h)) decal(chest + vec3{0, 0.27f - h.t, 0}, {0, 1, 0}, D.r * 2.4f, T_BLOOD); } return; }
        } else {
        e.vel.y -= 16 * dt; e.vel.x *= std::exp(-dt * 4); e.vel.z *= std::exp(-dt * 4); MoveResult m = w.move(e.pos, r, std::min(0.4f, h), e.vel * dt, 0.3f, false); if (m.ground) { if (!e.ground && fly) { au.playAt(SN_SPLAT, e.pos, 0.6f, 0.8f); } e.ground = true; e.vel.y = 0; }
        }
        if (e.type == E_BOSS) { if (vis.f() < dt * 7 && e.t < 4.5f) { vec3 c = e.pos + vec3{vis.range(-1, 1), vis.range(0.5f, 3.5f), vis.range(-1, 1)}; burst(c, 0.55f); flash(c, {10, 5, 2}, 14, 0.2f); shake(c, 0.6f); au.playAt(SN_EXPLODE, c, 0.8f, vis.range(0.8f, 1.2f), 90); blood(c, vis.dir(), 14); } }
        else if (e.t > 0.5f && !e.settled) { e.settled = true; decal(e.pos + vec3{0, 0.02f, 0}, {0, 1, 0}, D.r * 2.4f, T_BLOOD); }
        return;
    }
    vec3 c = e.center(), to = pl.eyePos() - vec3{0, 0.25f, 0} - c; float dist = length(to); bool alive = pl.hp > 0; e.think -= dt;
    if (e.think <= 0) { e.think = e.st == ES_SLEEP ? 0.22f : 0.12f; e.los = alive && dist < 75 && visible(c, pl.eyePos()); if (e.st == ES_SLEEP && e.los && dist < D.see) { float facing = dot(normalize(vec3{to.x, 0, to.z}), dirFromAngles(e.yaw, 0)); if (facing > -0.1f || dist < 6) wake(i); } }
    if (e.st == ES_SLEEP) { if (!e.settled) { if (!fly) { e.vel.y = -6; MoveResult m = w.move(e.pos, r, h, {0, -6 * dt, 0}, 0.3f, false); if (m.ground) { e.settled = true; e.ground = true; e.vel = {}; gaitTick(w, e.gait, e.type, e.pos, e.yaw, {}, e.scale, true, dt); } } else e.settled = true; } return; }
    e.seen = e.los ? 0 : e.seen + dt; e.cool -= dt; bool small = e.scale < 0.7f;
    if (e.shrink > 0) { e.shrink -= dt; e.scale = approach(e.scale, 0.24f, dt * 2.2f); } else if (e.scale < 1) { e.scale = std::min(1.f, e.scale + dt * 1.2f); }
    vec3 wish; float sp = D.speed * (skill == 3 ? 1.15f : skill == 0 ? 0.9f : 1), remain = 1e9f, face = e.yaw; vec3 flat = normalize(vec3{to.x, 0, to.z}); if (e.los) face = yawTo(to);
    if (small) { vec3 a = flat * -1.f; if (e.t > 0.4f) { e.t = 0; e.strafe = rng.range(-1.2f, 1.2f); } float cs = std::cos(e.strafe), sn = std::sin(e.strafe); wish = vec3{a.x * cs - a.z * sn, 0, a.x * sn + a.z * cs} * 2.6f; face = yawTo(wish); e.st = ES_CHASE; e.shots = 0; }
    else switch (e.st) {
    case ES_CHASE: {
        vec3 pd = pathDir(e, remain); float keep = e.type == E_GRUNT ? 7.f : e.type == E_BRUTE ? 4.f : fly ? 7.5f : e.type == E_BOSS ? 7.f : 0.6f; e.strafeT -= dt; if (e.strafeT <= 0) { e.strafeT = rng.range(0.7f, 1.8f); e.strafe = rng.f() < 0.5f ? -1.f : 1.f; }
        if (!alive) { wish = {}; break; }
        if (e.los && dist < keep) wish = vec3{-flat.z, 0, flat.x} * (e.strafe * 0.7f) - flat * (dist < keep * 0.6f && e.type != E_CRAWLER ? 0.6f : 0.f);
        else if (fly && e.los) wish = flat + vec3{-flat.z, 0, flat.x} * (e.strafe * 0.5f);
        else { pd.y = 0; wish = normalize(pd); if (length(pd) < 0.01f && e.los) wish = flat; if (e.los && e.type == E_GRUNT && dist < 18) wish = normalize(wish + vec3{-flat.z, 0, flat.x} * (e.strafe * 0.8f)); }
        if (length(wish) > 0.05f && !e.los) face = yawTo(wish);
        wish = wish * sp;
        if (e.los && e.cool <= 0 && alive) {
            float range = e.type == E_CRAWLER ? 1.55f : e.type == E_BRUTE ? 15.f : e.type == E_BOSS ? 65.f : 32.f;
            if (e.type == E_CRAWLER && dist < 5.2f && dist > 2.2f && e.ground && rng.f() < dt * 2.2f) { e.vel = flat * 8.5f + vec3{0, to.y > 0.6f ? 6.8f : 4.2f, 0}; e.ground = false; au.playAt(SN_CRAWL_SEE, e.pos, 0.7f, 1.3f); }
            if (dist < range) { e.st = ES_WINDUP; e.t = 0; if (e.type == E_BOSS) { e.mode = dist < 6 ? 2 : rng.f() < 0.5f ? 0 : 1; e.shots = e.mode == 0 ? 18 : e.mode == 1 ? (e.hp < e.maxHp * 0.5f ? 4 : 2) : 1; } else e.shots = e.type == E_GRUNT ? rng.irange(2, 4) : 1; }
        }
        break; }
    case ES_WINDUP: { float W = e.type == E_GRUNT ? 0.38f : e.type == E_BRUTE ? 0.55f : fly ? 0.55f : e.type == E_CRAWLER ? 0.16f : e.mode == 2 ? 0.45f : 0.6f; W *= skill == 3 ? 0.85f : 1; e.attack = std::max(e.attack, 0.6f * sat(e.t / W)); if (e.t > W) { e.st = ES_ATTACK; e.t = 9; } break; }
    case ES_ATTACK: { float gap = e.type == E_GRUNT ? 0.15f : e.type == E_BOSS ? (e.mode == 0 ? 0.075f : 0.42f) : 0.3f; if (e.t >= gap) { if (e.shots > 0) { e.t = 0; e.shots--; enemyFire(i); if (pl.hp <= 0) e.shots = 0; } else { e.st = ES_CHASE; e.t = 0; float k = skill == 3 ? 0.8f : skill == 0 ? 1.5f : 1; e.cool = k * (e.type == E_CRAWLER ? 0.6f : e.type == E_BOSS ? rng.range(0.7f, 1.3f) : e.type == E_BRUTE ? rng.range(1.2f, 2.1f) : rng.range(1.0f, 2.2f)); } } if (e.type == E_BOSS && e.mode == 0) wish = flat * (sp * 0.5f); break; }
    case ES_PAIN: if (e.t > (e.type == E_BRUTE ? 0.3f : 0.42f)) { e.st = ES_CHASE; e.t = 0; } break;
    default: break;
    }
    float dy = wrapAngle(face - e.yaw), turn = (e.type == E_BOSS ? 2.6f : 7.5f) * dt; e.yaw = wrapAngle(e.yaw + clampv(dy, -turn, turn)); e.aim = lerp(e.aim, e.los ? std::asin(clampv(to.y / std::max(0.1f, dist), -1.f, 1.f)) : 0, 1 - std::exp(-dt * 6));
    for (size_t j = 0; j < foes.size(); j++) { if (int(j) == i) continue; const Enemy& o = foes[j]; if (o.gone || o.st == ES_DEAD || o.st == ES_SLEEP) continue; vec3 q = e.pos - o.pos; if (std::fabs(q.y) > 1.6f) continue; float m = D.r * e.scale + ENEMIES[o.type].r * o.scale + 0.1f, l2 = q.x * q.x + q.z * q.z; if (l2 < m * m) { float l = std::sqrt(l2) + 1e-3f; wish += vec3{q.x / l, 0, q.z / l} * ((m - l) * 9); } }
    { vec3 q = e.pos - pl.pos; float m = D.r * e.scale + 0.36f, l2 = q.x * q.x + q.z * q.z; if (!small && alive && l2 < m * m && std::fabs(q.y) < 1.8f) { float l = std::sqrt(l2) + 1e-3f; wish += vec3{q.x / l, 0, q.z / l} * 3.5f; } }
    float k = 1 - std::exp(-dt * (e.ground || fly ? 9.f : 1.2f)); e.vel.x = lerp(e.vel.x, wish.x, k); e.vel.z = lerp(e.vel.z, wish.z, k);
    if (fly) { float ty = pl.pos.y + 1.2f + 0.7f * std::sin(time * 0.9f + e.phase); int n = w.navAt(e.pos, 5); if (!e.los && n >= 0) ty = w.navPos(n).y + 0.9f; e.vel.y = lerp(e.vel.y, clampv((ty - e.pos.y) * 2.5f, -4.f, 4.f), 1 - std::exp(-dt * 4)); if (small) e.vel.y = -2; } else e.vel.y -= 18 * dt;
    vec3 old = e.pos; MoveResult m = w.move(e.pos, r, h, e.vel * dt, fly ? 0.0f : 0.56f, e.ground && !fly && e.vel.y <= 0); e.ground = m.ground; if (m.ground && !fly) e.vel.y = 0; if (m.ceil) e.vel.y = std::min(0.f, e.vel.y);
    vec3 mv = e.pos - old; mv.y = 0; float real = length(mv) / std::max(dt, 1e-4f); e.move = lerp(e.move, sat(real / D.speed), 1 - std::exp(-dt * 10)); e.walk += real * dt * 3;
    const unsigned steps = gaitTick(w, e.gait, e.type, e.pos, e.yaw, mv / std::max(dt, 1e-4f), e.scale, e.ground, dt); e.gait.hurt = lerp(e.gait.hurt, e.pain, 1 - std::exp(-dt * 24)); e.gait.raise = approach(e.gait.raise, !small && (e.los || e.attack > 0.1f || e.st == ES_WINDUP || e.st == ES_ATTACK) ? 1.f : 0.f, dt * (e.los ? 4.5f : 1.6f));
    if (steps && !small && (e.type == E_GRUNT || e.type == E_BRUTE) && real > 1.2f) au.playAt(steps & 1 ? SN_STEP1 : SN_STEP2, e.pos, e.type == E_BRUTE ? 0.55f : 0.34f, e.type == E_BRUTE ? 0.62f : 0.82f, 22);
    if (m.wall && !small && !fly && length(wish) > 1) { AABB reach = grow(e.box(), 0.18f, -0.1f, 0.18f); for (size_t g = 0; g < panes.size(); g++) if (!panes[g].broken && reach.overlaps(panes[g].box)) breakGlass(int(g), normalize(wish)); }  // straight through the window
    if (m.wall && length(wish) > 1) { e.stuck += dt; if (e.stuck > 0.5f) { e.stuck = 0; e.strafe = -e.strafe; e.strafeT = 0.8f; if (!fly && e.ground) { vec3 s{-flat.z, 0, flat.x}; e.vel += s * (e.strafe * 3); } } } else e.stuck = 0;
    if (e.type == E_BOSS) { if (steps) { shake(e.pos, 0.35f); au.playAt(SN_LAND, e.pos, 1, 0.55f, 60); } AABB q = w.helipad; e.pos.x = clampv(e.pos.x, q.lo.x - 3, q.hi.x + 9); e.pos.z = clampv(e.pos.z, q.lo.z - 11, q.hi.z); for (size_t g = 0; g < props.size(); g++) if (!props[g].broken && grow(e.box(), 0.3f, 0, 0.3f).overlaps(props[g].box)) damageProp(int(g), 999, false, flat); }
}

// ================================================================ projectiles
void Game::projTick(float dt) {
    for (size_t i = 0; i < projs.size(); i++) {
        Proj p = projs[i]; if (p.dead) continue;
        p.life -= dt; p.rot += p.spin * dt; auto put = [&] { projs[i] = p; };
        if (p.kind == PJ_PIPE) {
            if (p.life <= 0) { p.dead = true; put(); explode(p.p + vec3{0, 0.12f, 0}, p.dmg, p.rad, true); continue; }
            if (!p.rest) {
                p.v.y -= 15 * dt; float l = length(p.v) * dt; if (l > 1e-5f) { vec3 d = normalize(p.v); Trace t = trace(p.p, d, l + 0.07f, TR_ENEMY | TR_GLASS | TR_PROP); if (t.kind == H_GLASS && length(p.v) > 5) { breakGlass(t.idx, d); p.p += d * l; p.v *= 0.8f; } else if (t.kind != H_NONE) { p.p = t.p + t.n * 0.075f; float vn = dot(p.v, t.n); p.v = (p.v - t.n * (1.42f * vn)) * 0.68f; p.spin *= 0.6f; if (std::fabs(vn) > 1.2f) au.playAt(SN_RICO, p.p, 0.25f, 0.6f, 20); if (t.n.y > 0.7f && length(p.v) < 1.1f) { p.rest = true; p.v = {}; } } else p.p += p.v * dt; }
            }
            put(); continue;
        }
        if (p.life <= 0) { p.dead = true; put(); if (p.kind == PJ_ROCKET) explode(p.p, p.dmg, p.rad, p.mine); continue; }
        vec3 d = normalize(p.v); float l = length(p.v) * dt; Trace t = trace(p.p, d, l + 0.05f, p.mine ? TR_ENEMY | TR_GLASS | TR_PROP : TR_ALL, p.owner);
        if (t.kind == H_GLASS && p.kind != PJ_ROCKET) { breakGlass(t.idx, d); p.p += d * l; put(); continue; }
        if (t.kind == H_NONE) {
            p.p += p.v * dt; put();
            if (p.kind == PJ_ROCKET) { for (int k = 0; k < 2; k++) part(p.p - d * (0.3f + 0.25f * k), vis.dir() * 0.35f - d * 1.5f, 0.75f, 0.12f, 0.55f, -0.2f, {0.36f, 0.35f, 0.35f}, 0.5f, 1, false); part(p.p - d * 0.42f, -d * 2.f, 0.16f, 0.10f, 0.5f, 0, {0.10f, 0.09f, 0.085f}, 1, FX_FIREBALL, false); part(p.p - d * 0.35f, {}, 0.06f, 0.26f, 0, 0, {3, 1.4f, 0.45f}, 0.7f, FX_GLOW, true); }
            else if (p.kind == PJ_PLASMA) { const int n = std::max(1, int(l / 0.06f)); for (int k = 0; k < n; k++) part(p.p - d * (l * (float(k) + vis.f()) / float(n)), vis.dir() * 0.22f, vis.range(0.10f, 0.26f), 0.055f, 0.05f, 0, {0.26f, 0.95f, 2.3f}, 0.30f, FX_GLOW, true); if (vis.f() < dt * 26) part(p.p, vis.dir() * 2.2f - d * 2.f, vis.range(0.10f, 0.22f), 0.0035f, 0, 0, {1.0f, 2.6f, 5}, 1, FX_SPARK, true); } else if (p.kind == PJ_SHRINK) part(p.p, vis.dir() * 0.9f, 0.4f, 0.09f, 0.25f, 0, {0.4f, 2.6f, 0.8f}, 0.7f, 3, true);
            continue;
        }
        p.dead = true; p.p = t.p; put(); if (p.mine && t.kind == H_ENEMY) stats.hits++;
        switch (p.kind) {
        case PJ_ROCKET: if (t.kind == H_ENEMY) hurt(t.idx, p.mine ? 90 : 20, d, t.p, true); if (t.kind == H_PLAYER) damagePlayer(10, p.p - d * 3); explode(t.p - d * 0.15f, p.dmg, p.rad, p.mine); break;
        case PJ_SHRINK: part(t.p, {}, 0.45f, 0.2f, 4, 0, {0.4f, 3, 0.8f}, 0.9f, 3, true); flash(t.p, {0.8f, 6, 1.8f}, 8, 0.3f); if (t.kind == H_ENEMY) { Enemy& e = foes[size_t(t.idx)]; if (e.type == E_BOSS) hurt(t.idx, 45, d, t.p, false); else { wake(t.idx); e.shrink = 7.5f; e.t = 0; au.playAt(SN_SHRINK, t.p, 0.8f, 1.5f); say("Aww. Fun size."); } } break;
        default: { bool pz = p.kind == PJ_PLASMA; vec3 col = pz ? vec3{0.4f, 1.4f, 3.4f} : vec3{3.4f, 0.5f, 0.3f}; if (t.kind == H_PLAYER) damagePlayer(p.dmg, p.p - d * 4); else { if (t.kind == H_PROP) damageProp(t.idx, p.dmg, false, d); for (int k = 0; k < 7; k++) part(t.p, t.n * vis.range(0.5f, 2.5f) + vis.dir() * 1.6f, vis.range(0.15f, 0.4f), 0.006f, 0, 6, col * 1.5f, 1, FX_SPARK, true); if (t.kind == H_WORLD) puff(t.p, t.n, T_CONCRETE); if (t.kind == H_WORLD) decal(t.p, t.n, pz ? 0.22f : 0.09f, T_SCORCH); if (pz && length(pl.pos + vec3{0, 0.9f, 0} - t.p) < p.rad) damagePlayer(p.dmg * 0.4f, t.p); } part(t.p, {}, 0.16f, pz ? 0.5f : 0.25f, 1.5f, 0, col, 0.9f, 0, true); flash(t.p, col * 1.2f, 5, 0.15f); break; }
        }
    }
    projs.erase(std::remove_if(projs.begin(), projs.end(), [](const Proj& p) { return p.dead; }), projs.end());
}

// ================================================================ doors, lift, props
void Game::worldTick(float dt) {
    for (auto& q : guests) { q.fear = std::max(0.f, q.fear - dt); q.duck = approach(q.duck, q.fear > 0 ? 1.f : 0.f, dt * (q.fear > 0 ? 2.6f : 0.8f)); }
    for (auto& d : doors) {
        vec3 c = d.d.box.center(); auto near = [&](vec3 p, float r) { vec3 q = p - c; return std::fabs(p.y - d.d.box.lo.y) < 1.6f && q.x * q.x + q.z * q.z < r * r; };
        auto anyone = [&](float r) { if (near(pl.pos, r)) return true; for (auto& e : foes) if (!e.gone && e.st != ES_SLEEP && e.st != ES_DEAD && near(e.pos, r)) return true; return false; };
        float was = d.target;
        if (d.d.kind == DK_AUTO) d.target = anyone(3.1f) ? 1.f : 0.f;
        else if (d.lift >= 0) { Lift& l = lifts[size_t(d.lift)]; bool here = l.at == d.stop && !l.moving; if (!here) d.target = 0; else if (d.unlocked) { if (near(pl.pos, 2.6f)) d.target = 1; else d.target = 0; } }
        else if (d.d.kind == DK_SLIDE && d.unlocked) { if (anyone(2.8f)) { d.target = 1; d.hold = 1.5f; } else { d.hold -= dt; if (d.hold <= 0) d.target = 0; } }
        else if (d.d.kind == DK_HINGE && d.target < 0.5f) { for (auto& e : foes) if (!e.gone && (e.st == ES_CHASE || e.st == ES_WINDUP) && e.move < 0.7f && near(e.pos, 1.35f)) { d.swing = d.d.axis == 'x' ? (e.pos.z > c.z ? 1.f : -1.f) : (e.pos.x < c.x ? 1.f : -1.f); d.target = 1; au.playAt(SN_DOOR, c, 0.8f); break; } }
        if (was != d.target && d.d.kind != DK_HINGE && d.d.kind != DK_SECRET && length(c - pl.pos) < 30) au.playAt(SN_SLIDE, c, 0.45f, d.d.kind == DK_AUTO ? 1.25f : 1);
        // Never shut on somebody.
        if (d.target < 0.5f && d.open > 0.3f && d.lift < 0) { AABB b = grow(d.d.box, 0.36f, 0, 0.36f); vec3 q = pl.pos + vec3{0, 0.5f, 0}; if (b.contains(q)) { if (d.d.kind == DK_HINGE) d.target = 1; else continue; } }
        d.open = approach(d.open, d.target, dt * (d.d.kind == DK_HINGE ? 3.2f : d.d.kind == DK_SECRET ? 0.7f : 2.2f));
    }
    for (auto& l : lifts) if (l.moving) {
        l.wait -= dt; AABB c = l.d.cab; bool in = pl.pos.x > c.lo.x - 0.2f && pl.pos.x < c.hi.x + 0.2f && pl.pos.z > c.lo.z - 0.2f && pl.pos.z < c.hi.z + 0.45f && std::fabs(pl.pos.y - l.y) < 1.5f; if (in) { pl.pos.x = clampv(pl.pos.x, c.lo.x + 0.36f, c.hi.x - 0.36f); pl.pos.z = clampv(pl.pos.z, c.lo.z + 0.36f, c.hi.z - 0.4f); }
        if (l.wait > 0) continue;
        if (l.wait > -dt * 1.5f) au.playAt(SN_LIFT, {c.center().x, l.y + 1, c.center().z}, 0.8f);
        float goal = l.d.stops[size_t(l.to)], from = l.d.stops[size_t(l.at)], total = std::max(0.1f, std::fabs(goal - from)), done = std::fabs(l.y - from), v = std::min(6.5f, std::min(0.4f + done * 1.6f, 0.4f + (total - done) * 1.6f)), ny = approach(l.y, goal, v * dt); if (in) { pl.pos.y += ny - l.y; pl.ground = true; pl.vel.y = 0; } l.y = ny; if (l.y == goal) { l.at = l.to; l.moving = false; au.playAt(SN_DING, {c.center().x, l.y + 2, c.center().z}); if (l.at == 1 && in) saveSoon = true; }
    }
    for (size_t i = 0; i < props.size(); i++) {
        Prop& p = props[i]; p.t = std::max(0.f, p.t - dt); if (p.fuse >= 0 && !p.broken) { p.fuse -= dt; if (p.fuse < 0) { breakProp(int(i), true); continue; } }
        if (p.broken && (p.d.type == P_HYDRANT || p.d.type == P_TOILET) && length(p.d.pos - pl.pos) < 45) { bool hy = p.d.type == P_HYDRANT; float n = hy ? 110.f : 26.f; if (vis.f() < std::fmod(n * dt, 1.f) || n * dt >= 1) for (int k = 0; k < std::max(1, int(n * dt)); k++) part(p.d.pos + vec3{0, hy ? 0.2f : 0.3f, 0}, {vis.range(-0.7f, 0.7f), (hy ? 9.5f : 4.2f) * vis.range(0.85f, 1.05f), vis.range(-0.7f, 0.7f)}, hy ? 1.7f : 0.9f, 0.018f, 0.030f, 9.8f, {0.34f, 0.38f, 0.42f}, 0.5f, FX_DROP, false); }
    }
    for (auto& q : picks) if (q.dropped && !q.taken && length(q.v) > 0) { q.v.y -= 14 * dt; vec3 pos = q.d.pos; MoveResult m = w.move(pos, 0.12f, 0.3f, q.v * dt, 0, false); q.d.pos = pos; if (m.ground) q.v = {}; if (m.wall) q.v.x = q.v.z = 0; }
    // music thins out where nothing is hunting you
    bool hot = false; for (auto& e : foes) if (!e.gone && e.st != ES_SLEEP && e.st != ES_DEAD && e.seen < 6) { hot = true; break; } au.duck = approach(au.duck, hot ? 1.f : 0.62f, dt * 0.4f);
}
void Game::fxTick(float dt) {
    if (const vec3 c{48, 0.15f, -15}; length(c - pl.pos) < 34) {  // the plaza fountain spills from bowl to bowl. Its own dice, so that it never changes a fight
        static Rng q(77); static float due = 0; due = std::min(due + dt * 210, 12.f);
        for (; due >= 1; due -= 1) { const float k = q.f(), a = q.range(0, 2 * PI), r = k < 0.30f ? 0.02f : k < 0.52f ? 0.55f : 1.15f, y = k < 0.30f ? 2.03f : k < 0.52f ? 1.79f : 1.125f, up = k < 0.30f ? q.range(2.3f, 2.9f) : 0.f, out = k < 0.30f ? q.range(0.05f, 0.35f) : q.range(0.18f, 0.42f); if (parts.size() > 1500) continue; const float life = k < 0.30f ? 0.62f : k < 0.52f ? 0.36f : 0.40f; parts.push_back({c + vec3{std::cos(a) * r, y, std::sin(a) * r}, {std::cos(a) * out, up, std::sin(a) * out}, life, life, q.range(0.006f, 0.014f), 0.012f, 9.8f, 0, 0, {0.30f, 0.37f, 0.40f}, 0.42f, FX_DROP, false, false, q.f()}); }
    }
    for (auto& p : parts) {
        p.life -= dt; p.v.y -= p.grav * dt; vec3 np = p.p + p.v * dt;
        if (p.hit && p.v.y < 0 && p.seed < (p.kind == FX_CHIP ? 0.6f : 0.25f)) { RayHit h; float l = length(p.v) * dt; if (l > 1e-4f && w.raycast(p.p, normalize(p.v), l, h)) { if (p.kind == FX_DROP) { if (p.a > 0.9f && p.seed < 0.10f) decal(p.p + normalize(p.v) * h.t, h.n, p.size * vis.range(7.f, 13.f), T_BLOOD); p.life = 0; } else { p.v = {p.v.x * 0.35f, std::fabs(p.v.y) * 0.25f, p.v.z * 0.35f}; p.spin *= 0.5f; } np = p.p; } }
        p.p = np; p.size += p.grow * dt; p.rot += p.spin * dt; if (p.kind == FX_SMOKE || p.kind == FX_HAZE) p.v *= std::exp(-dt * 2.6f); else if (p.kind == FX_SPRAY) p.grow *= std::exp(-dt * 6.5f); else if (p.kind == FX_FIREBALL) { p.v *= std::exp(-dt * 4.2f); p.grow *= std::exp(-dt * 3.6f); } else if (p.kind == FX_SPARK) p.v *= std::exp(-dt * 0.9f); else if (p.kind == FX_SPLASH) p.grow *= std::exp(-dt * 6.f);
    }
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Part& p) { return p.life <= 0; }), parts.end());
    for (auto& g : gibs) { g.life -= dt; if (g.rest) continue; g.v.y -= 15 * dt; float l = length(g.v) * dt; RayHit h; vec3 d = normalize(g.v); if (l > 1e-5f && w.raycast(g.p, d, l + g.size.y * 0.5f, h)) { g.p = g.p + d * std::max(0.f, h.t - g.size.y * 0.5f); float vn = dot(g.v, h.n); g.v = (g.v - h.n * (1.35f * vn)) * 0.6f; g.rv = g.rv * 0.5f; if (g.tex == T_FLESH && g.bounce == 0 && std::fabs(vn) > 2) decal(g.p + d * (g.size.y * 0.5f), h.n, 0.3f, T_BLOOD); if (g.tex == T_CHROME && g.bounce == 0 && g.size.x < 0.02f) au.playAt(SN_RICO, g.p, 0.06f, 2.2f, 8); g.bounce++; if ((h.n.y > 0.6f && length(g.v) < 1) || g.bounce > 8) { g.rest = true; g.rot = {0, g.rot.y, 0}; } } else g.p += g.v * dt; g.rot += g.rv * dt; }
    gibs.erase(std::remove_if(gibs.begin(), gibs.end(), [](const Gib& g) { return g.life <= 0; }), gibs.end());
    for (auto& t : tracers) t.life -= dt; tracers.erase(std::remove_if(tracers.begin(), tracers.end(), [](const Tracer& t) { return t.life <= 0; }), tracers.end());
    for (auto& f : flashes) f.life -= dt; flashes.erase(std::remove_if(flashes.begin(), flashes.end(), [](const Flash& f) { return f.life <= 0; }), flashes.end());
    hitMark = std::max(0.f, hitMark - dt); msgT = std::max(0.f, msgT - dt); capT = std::max(0.f, capT - dt); capCool = std::max(0.f, capCool - dt);
}
void Game::tick(const Input& in, float dt) {
    if (wonT >= 0) { wonT += dt; slow = wonT < 2.2f ? 0.35f : std::min(1.f, slow + dt); if (wonT > 7.5f) won = true; }
    dt *= slow; time += dt; if (!won && pl.hp > 0 && wonT < 0) stats.time += dt;
    floodT -= dt; if (floodT <= 0 && pl.hp > 0) { floodT = 0.22f; blockers.clear(); for (auto& d : doors) if (d.d.kind == DK_LOCKED || ((d.d.kind == DK_SECRET || !d.unlocked || d.lift >= 0) && d.open < 0.5f)) blockers.push_back(grow(d.d.box, 0.3f, 0, 0.3f)); for (auto& q : props) if (q.d.type == P_CRACKWALL && !q.broken) blockers.push_back(grow(q.box, 0.1f, 0, 0.2f)); w.flood(pl.pos, 70, w.navDist, &blockers); }
    // checkpoints: on the way down to the street, after a card or a lift ride, and now and then, but only in a quiet moment
    sinceSave += dt; if (!street && pl.pos.y < 5) street = saveSoon = true;
    if ((saveSoon || (sinceSave > 30 && pl.hp > 35)) && pl.hp > 0 && pl.ground && wonT < 0) { if (calm()) { checkpoint(); if (msgT <= 0) message("CHECKPOINT"); } else if (!saveSoon) sinceSave = 28; }
    rebuildDyn(); playerTick(in, dt); weaponTick(in, dt); for (size_t i = 0; i < foes.size(); i++) enemyTick(int(i), dt);
    projTick(dt); worldTick(dt); fxTick(dt); int k; prompt.clear(); if (pl.hp > 0) useTarget(k, &prompt);
    if (pl.hp > 0) { bool c = pl.pos.x > w.helipad.lo.x - 4 && pl.pos.x < w.helipad.hi.x + 12 && pl.pos.z > w.helipad.lo.z - 12 && pl.pos.z < w.helipad.hi.z + 2 && pl.pos.y > w.helipad.lo.y - 1; if (c) for (size_t i = 0; i < foes.size(); i++) if (foes[i].type == E_BOSS && foes[i].st == ES_SLEEP) wake(int(i)); }
}
