#include "audio.h"
#include <SDL3/SDL.h>

namespace {
constexpr float SR = 44100;
using Buf = std::vector<float>;
struct Svf { float lo = 0, bp = 0; float step(float in, float fc, float q, int mode) { float f = 2 * std::sin(PI * std::min(fc, SR * 0.22f) / SR); float hi = 0; for (int i = 0; i < 2; i++) { lo += f * bp * 0.5f; hi = in - lo - q * bp; bp += f * hi * 0.5f; } return mode == 0 ? lo : mode == 1 ? bp : hi; } };
Buf make(float sec) { return Buf(size_t(sec * SR), 0.0f); }
float envd(float t, float a, float d) { return t < a ? t / a : std::exp(-(t - a) / d); }
void noise(Buf& b, float at, float dur, float vol, float f0, float f1, float decay, int mode = 0, float q = 1.0f, uint32_t seed = 3, float attack = 0.001f) {
    Rng r(seed); Svf f; size_t s = size_t(at * SR), n = size_t(dur * SR);
    for (size_t i = 0; i < n && s + i < b.size(); i++) { float t = i / SR, k = t / dur; b[s + i] += f.step(r.range(-1, 1), f0 * std::pow(f1 / f0, k), q, mode) * vol * envd(t, attack, decay) * smooth(1.0f, 0.9f, k); }
}
void tone(Buf& b, float at, float dur, float vol, float f0, float f1, float decay, int shape = 0, float attack = 0.002f, float vib = 0, float vibHz = 6) {
    size_t s = size_t(at * SR), n = size_t(dur * SR); double ph = 0;
    for (size_t i = 0; i < n && s + i < b.size(); i++) {
        float t = i / SR, k = t / dur, f = f0 * std::pow(f1 / f0, k) * (1 + vib * std::sin(2 * PI * vibHz * t)); ph += f / SR; float p = float(ph - std::floor(ph));
        float v = shape == 0 ? std::sin(2 * PI * p) : shape == 1 ? (p < 0.5f ? 1.f : -1.f) * 0.6f : shape == 2 ? (2 * p - 1) * 0.7f : (p < 0.5f ? 4 * p - 1 : 3 - 4 * p);
        b[s + i] += v * vol * envd(t, attack, decay) * smooth(1.0f, 0.93f, k);
    }
}
// Creature voice: rough sawtooth through two moving formants.
void voice(Buf& b, float at, float dur, float vol, float f0, float f1, float a0, float a1, float b0, float b1, float rough, uint32_t seed) {
    Rng r(seed); Svf x, y; size_t s = size_t(at * SR), n = size_t(dur * SR); double ph = 0; float jit = 0;
    for (size_t i = 0; i < n && s + i < b.size(); i++) {
        float t = i / SR, k = t / dur; if (i % 90 == 0) jit = r.range(-1, 1); float f = lerp(f0, f1, k) * (1 + rough * 0.25f * jit + 0.05f * std::sin(t * 60)); ph += f / SR; float p = float(ph - std::floor(ph));
        float src = (2 * p - 1) * (1 - rough * 0.4f) + r.range(-1, 1) * rough * 0.6f; src *= 0.7f + 0.3f * std::sin(2 * PI * f0 * 0.27f * t); float e = std::sin(PI * std::pow(k, 0.55f));
        b[s + i] += std::tanh((x.step(src, lerp(a0, a1, k), 0.18f, 1) + 0.7f * y.step(src, lerp(b0, b1, k), 0.2f, 1) + src * 0.12f) * 2.2f) * e * vol;
    }
}
void finish(Buf& b, float peak) { float m = 1e-6f; for (float v : b) m = std::max(m, std::fabs(v)); for (float& v : b) v *= peak / m; }
void shape(Buf& b, float drive) { for (float& v : b) v = std::tanh(v * drive); }

Buf makeSound(int s) {
    Buf b; float pk = 0.8f;
    switch (s) {
    case SN_PISTOL: b = make(0.45f); noise(b, 0, 0.4f, 1.2f, 7000, 500, 0.045f, 0); noise(b, 0, 0.12f, 0.8f, 2500, 1200, 0.02f, 1, 0.5f, 5); tone(b, 0, 0.2f, 1, 240, 60, 0.045f); shape(b, 2.2f); break;
    case SN_SHOTGUN: b = make(0.9f); noise(b, 0, 0.85f, 1.6f, 5200, 180, 0.13f); tone(b, 0, 0.3f, 1.4f, 160, 38, 0.09f); noise(b, 0.0f, 0.1f, 1, 9000, 3000, 0.02f, 2, 1, 9); shape(b, 2.8f); pk = 0.95f; break;
    case SN_CHAINGUN: b = make(0.22f); noise(b, 0, 0.2f, 1.2f, 6000, 700, 0.035f, 0, 1, 11); tone(b, 0, 0.1f, 1, 190, 70, 0.03f); shape(b, 2.5f); pk = 0.7f; break;
    case SN_RPG: b = make(1.1f); noise(b, 0, 1.0f, 1, 900, 3800, 0.4f, 1, 0.7f, 3, 0.01f); tone(b, 0, 0.3f, 1.2f, 130, 45, 0.1f); noise(b, 0, 0.2f, 1, 4000, 500, 0.05f); shape(b, 1.8f); break;
    case SN_EXPLODE: b = make(2.2f); noise(b, 0, 2.1f, 2.2f, 2600, 70, 0.45f, 0, 0.9f, 21); noise(b, 0.02f, 0.4f, 1, 8000, 900, 0.09f, 0, 1, 8); tone(b, 0, 0.9f, 1.8f, 95, 24, 0.28f); noise(b, 0.25f, 1.6f, 0.6f, 700, 200, 0.4f, 1, 0.6f, 31, 0.05f); shape(b, 2.6f); pk = 1; break;
    case SN_SHRINK: b = make(0.6f); tone(b, 0, 0.55f, 0.7f, 1700, 180, 0.3f, 2, 0.01f, 0.12f, 34); tone(b, 0, 0.5f, 0.5f, 2400, 300, 0.25f, 0, 0.01f, 0.2f, 21); break;
    case SN_KICK: b = make(0.25f); noise(b, 0, 0.22f, 1, 500, 2200, 0.09f, 1, 0.8f, 4, 0.03f); pk = 0.4f; break;
    case SN_KICKHIT: b = make(0.3f); tone(b, 0, 0.25f, 1.4f, 170, 50, 0.06f); noise(b, 0, 0.12f, 0.9f, 2200, 400, 0.03f); shape(b, 2); break;
    case SN_RELOAD: b = make(0.75f); for (float t : {0.02f, 0.38f, 0.56f}) { noise(b, t, 0.08f, 1, 5200, 2600, 0.014f, 1, 0.4f, uint32_t(t * 100)); tone(b, t, 0.05f, 0.5f, 900, 500, 0.012f, 1); } pk = 0.45f; break;
    case SN_PUMP: b = make(0.5f); for (float t : {0.0f, 0.17f}) { noise(b, t, 0.16f, 1, 1800, 3200, 0.04f, 1, 0.5f, uint32_t(t * 90 + 2)); noise(b, t + 0.09f, 0.06f, 1.3f, 4200, 2000, 0.012f, 1, 0.4f, 6); } pk = 0.55f; break;
    case SN_EMPTY: b = make(0.1f); noise(b, 0, 0.08f, 1, 4200, 3000, 0.01f, 1, 0.3f); pk = 0.4f; break;
    case SN_THROW: b = make(0.3f); noise(b, 0, 0.28f, 1, 400, 1500, 0.1f, 1, 0.7f, 5, 0.05f); pk = 0.35f; break;
    case SN_BEEP: b = make(0.14f); tone(b, 0, 0.12f, 1, 2100, 2100, 0.1f, 1); pk = 0.35f; break;
    case SN_STEP1: case SN_STEP2: b = make(0.14f); noise(b, 0, 0.12f, 1, s == SN_STEP1 ? 900 : 1150, 250, 0.028f, 0, 0.9f, 40 + s); tone(b, 0, 0.08f, 0.7f, 110, 60, 0.02f); pk = 0.28f; break;
    case SN_JUMP: b = make(0.25f); voice(b, 0, 0.2f, 1, 125, 160, 500, 700, 1200, 1500, 0.35f, 7); pk = 0.3f; break;
    case SN_LAND: b = make(0.25f); tone(b, 0, 0.18f, 1, 105, 42, 0.05f); noise(b, 0, 0.12f, 0.7f, 1000, 250, 0.04f); pk = 0.5f; break;
    case SN_HURT: b = make(0.4f); voice(b, 0, 0.34f, 1, 170, 110, 750, 480, 1400, 1000, 0.45f, 12); pk = 0.6f; break;
    case SN_DIE: b = make(1.5f); voice(b, 0, 1.4f, 1, 190, 60, 800, 320, 1500, 700, 0.5f, 13); pk = 0.8f; break;
    case SN_PICKUP: b = make(0.22f); tone(b, 0, 0.1f, 0.8f, 660, 660, 0.08f, 3); tone(b, 0.07f, 0.14f, 0.8f, 990, 990, 0.09f, 3); pk = 0.4f; break;
    case SN_WEAPON: b = make(0.5f); noise(b, 0, 0.08f, 1, 3000, 1800, 0.02f, 1, 0.4f); tone(b, 0.05f, 0.4f, 0.8f, 220, 440, 0.2f, 2); noise(b, 0.16f, 0.08f, 1, 4200, 2200, 0.02f, 1, 0.4f, 8); pk = 0.5f; break;
    case SN_KEY: b = make(0.8f); { float n[4] = {784, 988, 1175, 1568}; for (int i = 0; i < 4; i++) tone(b, i * 0.09f, 0.4f, 0.6f, n[i], n[i], 0.16f, 3); } pk = 0.5f; break;
    case SN_MEGA: b = make(1.3f); for (int i = 0; i < 9; i++) tone(b, i * 0.07f, 0.6f, 0.5f, 220 * std::pow(2.f, i / 4.f), 220 * std::pow(2.f, i / 4.f), 0.25f, 3); pk = 0.6f; break;
    case SN_SECRET: b = make(1.4f); { float n[5] = {523, 659, 831, 1047, 1319}; for (int i = 0; i < 5; i++) { tone(b, i * 0.13f, 0.8f, 0.5f, n[i], n[i], 0.3f, 0); tone(b, i * 0.13f, 0.8f, 0.2f, n[i] * 2.01f, n[i] * 2.01f, 0.2f, 0); } } pk = 0.55f; break;
    case SN_DOOR: b = make(0.6f); noise(b, 0, 0.06f, 1, 2400, 1200, 0.015f, 1, 0.4f); tone(b, 0.06f, 0.4f, 0.35f, 190, 260, 0.25f, 2, 0.05f, 0.08f, 17); noise(b, 0.42f, 0.14f, 1.1f, 700, 200, 0.04f); pk = 0.4f; break;
    case SN_SLIDE: b = make(0.6f); noise(b, 0, 0.5f, 1, 700, 1900, 0.3f, 1, 0.5f, 7, 0.06f); tone(b, 0, 0.45f, 0.25f, 85, 120, 0.3f, 2, 0.05f); noise(b, 0.46f, 0.1f, 1, 1500, 400, 0.02f); pk = 0.35f; break;
    case SN_LOCKED: b = make(0.4f); for (float t : {0.f, 0.14f}) tone(b, t, 0.11f, 1, 150, 140, 0.1f, 1); pk = 0.45f; break;
    case SN_GLASS: b = make(1.1f); noise(b, 0, 0.25f, 1.2f, 9000, 5000, 0.05f, 2); { Rng r(17); for (int i = 0; i < 46; i++) { float t = std::pow(r.f(), 1.8f) * 0.8f, f = r.range(2200, 8800); tone(b, t, 0.16f, r.range(0.1f, 0.5f), f, f * 0.985f, r.range(0.01f, 0.05f)); } } pk = 0.65f; break;
    case SN_LIFT: b = make(0.8f); tone(b, 0, 0.75f, 0.8f, 60, 95, 0.6f, 2, 0.1f); noise(b, 0, 0.7f, 0.4f, 300, 500, 0.5f, 1, 0.5f, 3, 0.1f); pk = 0.4f; break;
    case SN_DING: b = make(1.4f); for (float m : {1.f, 2.76f, 5.4f}) tone(b, 0, 1.3f, 0.8f / m, 1180 * m, 1180 * m, 0.5f / m); pk = 0.4f; break;
    case SN_LASER: b = make(0.3f); tone(b, 0, 0.26f, 0.9f, 1900, 320, 0.09f, 2); tone(b, 0, 0.2f, 0.6f, 2850, 480, 0.06f, 1); pk = 0.5f; break;
    case SN_PLASMA: b = make(0.55f); tone(b, 0, 0.5f, 0.9f, 300, 760, 0.2f, 2, 0.02f, 0.25f, 28); noise(b, 0, 0.4f, 0.5f, 900, 2600, 0.15f, 1, 0.4f); pk = 0.5f; break;
    case SN_GRUNT_SEE: b = make(0.8f); voice(b, 0, 0.32f, 1, 105, 150, 420, 900, 1100, 1700, 0.55f, 31); voice(b, 0.34f, 0.42f, 1, 140, 78, 850, 350, 1500, 900, 0.6f, 32); break;
    case SN_GRUNT_PAIN: b = make(0.35f); voice(b, 0, 0.32f, 1, 190, 120, 900, 500, 1900, 1200, 0.65f, 33); break;
    case SN_GRUNT_DIE: b = make(1.1f); voice(b, 0, 1.05f, 1, 210, 52, 1000, 260, 2000, 700, 0.7f, 34); break;
    case SN_BRUTE_SEE: b = make(1.1f); voice(b, 0, 1.0f, 1, 62, 84, 300, 640, 900, 1200, 0.6f, 35); break;
    case SN_BRUTE_PAIN: b = make(0.45f); voice(b, 0, 0.42f, 1, 95, 66, 560, 330, 1100, 800, 0.6f, 36); break;
    case SN_BRUTE_DIE: b = make(1.6f); voice(b, 0, 1.5f, 1, 98, 30, 620, 190, 1200, 500, 0.7f, 37); break;
    case SN_WATCH_SEE: b = make(0.9f); tone(b, 0, 0.8f, 0.6f, 330, 520, 0.5f, 2, 0.05f, 0.3f, 13); voice(b, 0, 0.8f, 0.6f, 260, 340, 900, 1500, 2300, 2700, 0.3f, 38); pk = 0.6f; break;
    case SN_WATCH_DIE: b = make(1.0f); tone(b, 0, 0.9f, 0.8f, 700, 70, 0.5f, 2, 0.01f, 0.3f, 23); noise(b, 0, 0.5f, 0.7f, 3000, 300, 0.15f); break;
    case SN_CRAWL_SEE: b = make(0.5f); for (int i = 0; i < 7; i++) noise(b, i * 0.06f, 0.05f, 1, 3800 + i * 200, 2600, 0.012f, 1, 0.25f, 60 + i); pk = 0.5f; break;
    case SN_CRAWL_DIE: b = make(0.5f); voice(b, 0, 0.4f, 1, 520, 160, 1500, 700, 3200, 1500, 0.6f, 40); break;
    case SN_BITE: b = make(0.25f); noise(b, 0, 0.07f, 1, 2600, 900, 0.02f, 1, 0.3f); tone(b, 0.03f, 0.1f, 1, 140, 70, 0.03f); break;
    case SN_BOSS_SEE: b = make(2.4f); voice(b, 0, 2.3f, 1, 44, 70, 240, 620, 700, 1300, 0.65f, 41); voice(b, 0, 2.2f, 0.7f, 66, 105, 340, 760, 900, 1500, 0.6f, 42); shape(b, 1.6f); pk = 1; break;
    case SN_BOSS_PAIN: b = make(0.8f); voice(b, 0, 0.75f, 1, 72, 50, 520, 260, 1000, 700, 0.6f, 43); pk = 0.9f; break;
    case SN_BOSS_DIE: b = make(3.2f); voice(b, 0, 3.1f, 1, 88, 22, 700, 160, 1300, 420, 0.75f, 44); shape(b, 1.6f); pk = 1; break;
    case SN_SPLAT: b = make(0.6f); noise(b, 0, 0.4f, 1.2f, 1500, 200, 0.09f, 0, 0.6f, 51); for (int i = 0; i < 6; i++) tone(b, 0.03f + i * 0.05f, 0.08f, 0.5f, 380 - i * 35.f, 130, 0.025f); break;
    case SN_FLUSH: b = make(2.4f); noise(b, 0, 2.3f, 1, 1400, 350, 0.9f, 1, 0.5f, 52, 0.15f); noise(b, 0.2f, 2.0f, 0.7f, 500, 180, 0.8f, 0, 0.6f, 53, 0.2f); pk = 0.5f; break;
    case SN_SODA: b = make(1.4f); noise(b, 0, 0.1f, 1, 1200, 400, 0.03f); tone(b, 0.1f, 0.12f, 0.8f, 160, 70, 0.04f); noise(b, 0.45f, 0.05f, 1.4f, 5000, 3500, 0.012f, 1, 0.4f); noise(b, 0.5f, 0.8f, 0.7f, 7000, 5500, 0.25f, 2, 1, 55); pk = 0.5f; break;
    case SN_COIN: b = make(0.9f); { float n[6] = {523, 659, 784, 1047, 784, 1319}; for (int i = 0; i < 6; i++) tone(b, i * 0.085f, 0.09f, 0.7f, n[i], n[i], 0.2f, 1); } pk = 0.4f; break;
    case SN_RICO: b = make(0.35f); tone(b, 0, 0.3f, 0.8f, 3300, 1500, 0.08f, 0, 0.001f, 0.05f, 30); noise(b, 0, 0.05f, 1, 5000, 3000, 0.01f); pk = 0.3f; break;
    case SN_SPRAY: b = make(1.8f); noise(b, 0, 1.75f, 1, 2600, 1900, 1.0f, 1, 0.8f, 57, 0.05f); pk = 0.4f; break;
    case SN_UI: b = make(0.08f); tone(b, 0, 0.07f, 1, 520, 780, 0.05f, 1); pk = 0.3f; break;
    case SN_RING: b = make(1.6f); for (float t : {0.f, 0.75f}) for (int i = 0; i < 24; i++) tone(b, t + i * 0.022f, 0.022f, 0.6f, i & 1 ? 1150 : 1420, i & 1 ? 1150 : 1420, 0.05f); pk = 0.4f; break;
    case SN_JET: b = make(1.0f); { Rng r(5); Svf f; for (auto& v : b) v = f.step(r.range(-1, 1), 900, 0.8f, 0); for (size_t i = 0; i < 4410; i++) { float k = i / 4410.f; b[i] = b[i] * k + b[b.size() - 4410 + i] * (1 - k); } b.resize(b.size() - 4410); } pk = 0.4f; break;
    case SN_CRATE: b = make(0.5f); for (int i = 0; i < 6; i++) noise(b, i * 0.028f, 0.12f, 1, 1500 + i * 230, 500, 0.02f, 1, 0.4f, 70 + i); tone(b, 0, 0.12f, 1, 170, 70, 0.04f); pk = 0.6f; break;
    case SN_JUKE: { const float spb = 60 / 168.0f; b = make(spb * 48 + 1); const int prog[12] = {0, 0, 0, 0, 5, 5, 0, 0, 7, 5, 0, 7}; const int walk[4] = {0, 4, 7, 9};
        for (int bar = 0; bar < 12; bar++) for (int q = 0; q < 4; q++) { float t = (bar * 4 + q) * spb, f = 82.4f * std::pow(2.f, (prog[bar] + walk[q]) / 12.f); tone(b, t, spb, 0.8f, f, f, 0.18f, 3); tone(b, t + spb * 0.66f, spb * 0.3f, 0.5f, f, f, 0.1f, 3); noise(b, t, 0.05f, 0.3f, 8000, 7000, 0.02f, 2, 1, bar * 4 + q); noise(b, t + spb * 0.66f, 0.05f, 0.2f, 8000, 7000, 0.015f, 2, 1, bar + q); if (q & 1) { noise(b, t, 0.16f, 0.8f, 3000, 1500, 0.05f, 1, 0.8f, 9); for (int n : {12, 16, 19, 21}) { float g = 82.4f * 2 * std::pow(2.f, (prog[bar] + n) / 12.f); tone(b, t, 0.16f, 0.22f, g, g, 0.07f, 2); } } else tone(b, t, 0.14f, 1, 120, 45, 0.06f);
            if (bar & 1) { int m[4] = {24, 27, 28, 31}; float g = 82.4f * std::pow(2.f, (prog[bar] + m[(q * 3 + bar) % 4]) / 12.f); tone(b, t + spb * 0.33f, 0.2f, 0.35f, g, g * 1.01f, 0.12f, 1); } } pk = 0.6f; break; }
    }
    finish(b, pk); return b;
}
void crossLoop(Buf& b, float sec) { size_t n = size_t(sec * SR); if (b.size() < n * 2) return; for (size_t i = 0; i < n; i++) { float k = i / float(n); b[i] = b[i] * k + b[b.size() - n + i] * (1 - k); } b.resize(b.size() - n); }
Buf makeLoop(int l) {
    Buf b; float pk = 0.5f;
    switch (l) {
    case L_CLUB: { const float spb = 60 / 124.0f; b = make(spb * 32); int bass[16] = {0, 0, 12, 0, 0, 10, 0, 12, 0, 0, 12, 3, 0, 10, 7, 5}; Svf f; double ph = 0; Buf bl(b.size()); size_t st = size_t(spb / 4 * SR);
        for (size_t i = 0; i < b.size(); i++) { size_t s = i / st; int bar = int(s / 16); float t = (i % st) / SR, fr = 55 * std::pow(2.f, (bass[s % 16] + ((bar % 4) == 3 ? 3 : 0)) / 12.f); ph += fr / SR; float p = float(ph - std::floor(ph)); float cut = 260 + 2600 * (0.5f + 0.5f * std::sin(i / float(b.size()) * 2 * PI * 2)) * std::exp(-t * 18); bl[i] = f.step(2 * p - 1, cut, 0.16f, 0) * std::exp(-t * 6); }
        for (size_t i = 0; i < b.size(); i++) b[i] += bl[i] * 0.55f;
        for (int q = 0; q < 32; q++) { float t = q * spb; tone(b, t, 0.3f, 1.7f, 150, 42, 0.11f); noise(b, t + spb / 2, 0.07f, 0.5f, 9000, 8000, 0.03f, 2, 1, q); if (q & 1) noise(b, t, 0.16f, 0.8f, 2600, 1600, 0.05f, 1, 0.8f, q + 40); if (q % 8 == 3 || q % 8 == 6) for (int n : {24, 27, 31, 34}) { float g = 55 * std::pow(2.f, n / 12.f); tone(b, t + spb * 0.25f, 0.22f, 0.26f, g, g, 0.1f, 2); } }
        shape(b, 1.3f); pk = 0.85f; break; }
    case L_ARCADE: { b = make(9); Rng r(9); for (int i = 0; i < 70; i++) { float t = r.range(0, 8.5f), f = 180 * std::pow(2.f, r.irange(0, 30) / 12.f); int k = r.irange(0, 3); if (k == 0) for (int j = 0; j < 5; j++) tone(b, t + j * 0.06f, 0.06f, 0.3f, f * std::pow(2.f, j * 3 / 12.f), f * std::pow(2.f, j * 3 / 12.f), 0.1f, 1); else if (k == 1) tone(b, t, 0.25f, 0.3f, f * 4, f, 0.12f, 1); else if (k == 2) noise(b, t, 0.3f, 0.3f, 2500, 300, 0.1f); else for (int j = 0; j < 3; j++) tone(b, t + j * 0.11f, 0.08f, 0.3f, f * 2, f * 2, 0.1f, 1); } crossLoop(b, 0.3f); break; }
    case L_FIRE: { b = make(5); Rng r(4); Svf f; for (auto& v : b) v = f.step(r.range(-1, 1), 420, 0.7f, 0) * 0.5f; for (int i = 0; i < 150; i++) noise(b, r.range(0, 4.8f), 0.03f, r.range(0.2f, 1.2f), r.range(1500, 5000), 1500, 0.006f, 1, 0.4f, i); crossLoop(b, 0.4f); break; }
    case L_HUM: { b = make(4); Rng r(4); Svf f; float i = 0; for (auto& v : b) { float t = i++ / SR; v = 0.5f * std::sin(2 * PI * 60 * t) + 0.25f * std::sin(2 * PI * 120 * t) + 0.12f * std::sin(2 * PI * 180 * t) + f.step(r.range(-1, 1), 300, 0.8f, 0) * 0.5f; } crossLoop(b, 0.5f); break; }
    case L_NEON: { b = make(2); float i = 0; for (auto& v : b) { float t = i++ / SR; v = std::pow(std::fabs(std::sin(2 * PI * 60 * t)), 9.f) - 0.3f; } break; }
    case L_CINEMA: { b = make(14); Rng r(12); for (int c = 0; c < 4; c++) { float r0[4] = {55, 65.4f, 49, 58.3f}; for (float m : {1.f, 1.5f, 2.f, 2.4f}) tone(b, c * 3.4f, 3.5f, 0.3f, r0[c] * m, r0[c] * m, 2.2f, 2, 0.4f, 0.01f, 5); } for (int i = 0; i < 16; i++) tone(b, r.range(1, 12.5f), 0.25f, 0.45f, 1800, 260, 0.08f, 2); for (int i = 0; i < 4; i++) noise(b, r.range(2, 11.5f), 1.5f, 0.9f, 1500, 90, 0.35f, 0, 0.9f, i); Svf f; for (auto& v : b) v = f.step(v, 1500, 1, 0); crossLoop(b, 0.4f); break; }
    }
    finish(b, pk); return b;
}
// The theme: two-guitar riff in E, bass, drums and a lead. Interleaved stereo.
Buf makeMusic() {
    const float bpm = 138, st = 60 / bpm / 4; const int BARS = 40; const size_t n = size_t(BARS * 16 * st * SR); Buf gl(n), gr(n), bs(n), dr(n), ld(n);
    const int R = 99, H = 98;  // rest, hold
    const int A[32] = {0, R, 0, 0, R, 0, 3, H, 0, R, 0, 0, 5, H, 3, R, 0, R, 0, 0, R, 0, 3, H, 6, H, 5, 3, 0, H, -2, H}, B[32] = {0, H, H, H, 3, H, H, H, 5, H, H, H, 6, H, 5, H, 8, H, H, H, 7, H, H, H, 3, H, H, H, 2, H, H, H}, C[32] = {0, 0, R, 0, 0, R, 0, 0, 1, 1, R, 1, 1, R, 1, 1, 0, 0, R, 0, 0, R, 0, 0, 6, 6, R, 6, 5, R, 3, 3};
    const int L1[32] = {12, H, H, 15, H, H, 19, H, 18, H, 17, H, 15, H, 12, H, 10, H, H, 12, H, H, 15, H, 14, H, H, H, 11, H, H, H}; const char* order = "AAAABBAACCAABBCCLLAA";  // one letter = two bars
    auto guitar = [&](Buf& out, float det, uint32_t seed) {
        Svf cab, pre; Rng r(seed); double p[3] = {0, 0, 0}; int cur = R; size_t on = 0; bool pm = false;
        for (size_t i = 0; i < n; i++) {
            size_t s = size_t(i / (st * SR)); size_t s0 = size_t(s * st * SR); char o = order[(s / 32) % 20]; const int* pat = o == 'B' ? B : o == 'C' ? C : A; int v = pat[s % 32];
            if (i == s0 || i == s0 + 1) { if (v != H && i == s0) { cur = v; on = i; pm = v != R && pat[(s + 1) % 32] != H; } }
            float t = (i - on) / SR, x = 0; if (cur != R) { float f = 82.41f * std::pow(2.f, cur / 12.f) * det; const float m[3] = {1, 1.4983f, 2}; for (int k = 0; k < 3; k++) { p[k] += f * m[k] / SR; x += float(2 * (p[k] - std::floor(p[k])) - 1) * (k == 2 ? 0.5f : 0.8f); } x *= pm ? std::exp(-t * 14) : std::exp(-t * 0.9f); if (t < 0.004f) x += r.range(-1, 1) * 0.6f; }
            x = pre.step(x, pm ? 1500 : 3200, 0.9f, 0); x = std::tanh(x * 7); out[i] = cab.step(x, 3400, 0.75f, 0) * 0.42f;
        }
    };
    guitar(gl, 1.003f, 1); guitar(gr, 0.997f, 2);
    { Svf f; double p = 0; int cur = R; size_t on = 0; for (size_t i = 0; i < n; i++) { size_t s = size_t(i / (st * SR)); char o = order[(s / 32) % 20]; const int* pat = o == 'B' ? B : o == 'C' ? C : A; if (i == size_t(s * st * SR) && pat[s % 32] != H) { cur = pat[s % 32]; on = i; } float x = 0; if (cur != R) { p += 41.2f * std::pow(2.f, cur / 12.f) / SR; x = float(2 * (p - std::floor(p)) - 1) * std::exp(-float(i - on) / SR * 3); } bs[i] = std::tanh(f.step(x, 700, 0.8f, 0) * 2) * 0.5f; } }
    { Svf f; double p = 0; int cur = R; size_t on = 0; for (size_t i = 0; i < n; i++) { size_t s = size_t(i / (st * SR)); char o = order[(s / 32) % 20]; if (i == size_t(s * st * SR)) { int v = o == 'L' ? L1[s % 32] : R; if (v != H) { cur = v; on = i; } } float x = 0; if (cur != R) { float t = (i - on) / SR; p += 164.8f * std::pow(2.f, cur / 12.f) * (1 + 0.012f * std::sin(t * 34) * sat(t * 4)) / SR; float q = float(p - std::floor(p)); x = (2 * q - 1) * std::exp(-t * 1.2f); } ld[i] = f.step(std::tanh(x * 4), 3600, 0.5f, 0) * 0.3f; } }
    for (int s = 0; s < BARS * 16; s++) {
        float t = s * st; int k = s % 16; char o = order[(s / 32) % 20]; bool half = o == 'B'; bool fill = (s / 16) % 8 == 7 && k >= 12;
        bool kick = half ? (k == 0 || k == 6 || k == 10) : (o == 'C' ? k % 2 == 0 : (k == 0 || k == 3 || k == 6 || k == 8 || k == 11)); bool snare = half ? k == 8 : (k == 4 || k == 12);
        if (kick) { tone(dr, t, 0.18f, 1.0f, 170, 46, 0.06f); noise(dr, t, 0.02f, 0.4f, 5000, 3000, 0.005f); } if (snare || fill) { noise(dr, t, 0.2f, 0.8f, 5200, 2600, 0.06f, 1, 0.9f, s + 1); tone(dr, t, 0.1f, 0.6f, 230, 160, 0.04f); }
        if (k % 2 == 0) noise(dr, t, half ? 0.2f : 0.05f, half ? 0.22f : 0.2f, 9500, 8500, half ? 0.08f : 0.018f, 2, 1, s + 7); if (s % 128 == 0) noise(dr, t, 1.6f, 0.55f, 9000, 5000, 0.5f, 2, 1, s + 3);
    }
    Buf out(n * 2); float m = 1e-6f; for (size_t i = 0; i < n; i++) { float c = bs[i] + dr[i] * 0.75f + ld[i]; float d = i > 14000 ? ld[i - 14000] * 0.35f : 0; out[i * 2] = c + gl[i] + gr[i] * 0.25f + d; out[i * 2 + 1] = c + gr[i] + gl[i] * 0.25f - d; m = std::max({m, std::fabs(out[i * 2]), std::fabs(out[i * 2 + 1])}); } for (auto& v : out) v = std::tanh(v / m * 1.9f) * 0.8f;
    return out;
}
Buf makeCity() { Buf b = make(16); Rng r(8); Svf f, g; float i = 0; for (auto& v : b) { float t = i++ / SR; v = f.step(r.range(-1, 1), 260 + 120 * std::sin(t * 0.7f), 0.8f, 0) * 0.8f + g.step(r.range(-1, 1), 900, 0.7f, 1) * 0.05f; } for (int k = 0; k < 2; k++) { float at = 2 + k * 7.3f; for (int j = 0; j < 5; j++) { tone(b, at + j * 0.9f, 0.46f, 0.05f, 620, 900, 1, 3, 0.05f); tone(b, at + j * 0.9f + 0.45f, 0.46f, 0.05f, 900, 620, 1, 3, 0.05f); } } noise(b, 11, 2.5f, 0.8f, 300, 60, 0.6f, 0, 0.8f, 5, 0.05f); crossLoop(b, 0.8f); finish(b, 0.3f); return b; }
// Rain in the open: a bed of hiss with single drops in it. Under a roof: the same, dulled, drumming overhead.
Buf makeRain(bool roof) { Buf b = make(11); Rng r(roof ? 21 : 20); Svf f, g, k; float i = 0; for (auto& v : b) { float t = i++ / SR, n = r.range(-1, 1), gust = 0.85f + 0.15f * std::sin(t * 1.1f) * std::sin(t * 0.37f + 1); v = gust * (roof ? f.step(n, 420, 0.7f, 0) * 0.9f + g.step(n, 190, 0.6f, 0) * 0.8f : f.step(n, 5200, 0.6f, 0) * 0.30f + g.step(n, 1300, 0.6f, 1) * 0.35f + k.step(n, 380, 0.7f, 0) * 0.25f); }
    for (int j = 0; j < (roof ? 420 : 900); j++) noise(b, r.range(0, 10.8f), 0.02f, r.range(0.04f, roof ? 0.35f : 0.22f), roof ? r.range(300, 900) : r.range(1800, 6500), roof ? 260.f : 1500.f, roof ? 0.012f : 0.004f, 1, 0.5f, j); crossLoop(b, 0.8f); finish(b, 0.6f); return b; }
void SDLCALL feed(void* ud, SDL_AudioStream* s, int need, int) { static thread_local std::vector<float> t; int fr = need / 8; if (fr <= 0) return; t.assign(size_t(fr) * 2, 0); ((Audio*)ud)->mix(t.data(), fr); SDL_PutAudioStreamData(s, t.data(), fr * 8); }
}  // namespace

void Audio::synth() { parallelFor(SN_COUNT + L_COUNT + 4, 1, [&](int i) { if (i >= SN_COUNT + L_COUNT + 2) { if (i & 1) rainOut = makeRain(false); else rainIn = makeRain(true); } else if (i < 2) { if (i) city = makeCity(); else music = makeMusic(); } else if (i < SN_COUNT + 2) snd[i - 2] = makeSound(i - 2); else loops[i - 2 - SN_COUNT] = makeLoop(i - 2 - SN_COUNT); }); }
bool Audio::open() {
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, int(SR)}; stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, this);
    if (!stream) return false;
    SDL_ResumeAudioStreamDevice(stream); return true;
}
Audio::~Audio() { if (stream) SDL_DestroyAudioStream(stream); }
void Audio::pan(Voice& v, float extra) {
    vec3 d = v.p - lp; float dist = length(d), g = sat(1 - dist / v.radius); g = g * g * v.vol * extra; vec3 r{std::cos(lyaw), 0, -std::sin(lyaw)}; float p = dist > 0.5f ? dot(d, r) / dist : 0; p *= 0.75f;
    v.tl = g * std::sqrt(0.5f * (1 - p)) * 1.3f; v.tr = g * std::sqrt(0.5f * (1 + p)) * 1.3f;
}
void Audio::start(Voice v) { if (!stream) return; SDL_LockAudioStream(stream); Voice* best = &voices[0]; for (auto& o : voices) { if (!o.b) { best = &o; break; } if (o.pos > best->pos) best = &o; } v.l = v.tl; v.r = v.tr; *best = v; SDL_UnlockAudioStream(stream); }
void Audio::play(Snd s, float vol, float pitch) { Voice v; v.b = &snd[s]; v.rate = pitch; v.tl = v.tr = vol; start(v); }
void Audio::playAt(Snd s, vec3 p, float vol, float pitch, float radius) { Voice v; v.b = &snd[s]; v.rate = pitch; v.world = true; v.p = p; v.vol = vol; v.radius = radius; pan(v, 1); if (v.tl + v.tr < 0.004f) return; start(v); }
void Audio::jet(bool on) { if (!stream) return; SDL_LockAudioStream(stream); jetV.b = &snd[SN_JET]; jetV.loop = true; jetV.tl = jetV.tr = on ? 0.6f : 0; SDL_UnlockAudioStream(stream); }
void Audio::listener(vec3 p, float yaw, const World& w, float dt) {
    lp = p; lyaw = yaw; if (!stream) return;
    occT -= dt; bool ray = occT <= 0; if (ray) occT = 0.2f;
    if (occ.size() != w.sounds.size()) occ.assign(w.sounds.size(), 1);
    if (ray) for (size_t i = 0; i < w.sounds.size(); i++) { vec3 d = w.sounds[i].pos - p; float l = length(d); if (l < w.sounds[i].radius) occ[i] = l > 1 && w.occluded(p, d / l, l - 0.3f) ? 0.35f : 1; }
    if (ray) { float n = 0; for (int i = 0; i < 9; i++) { float a = i * 0.785f; vec3 d = i == 8 ? vec3{0, 1, 0} : normalize(vec3{std::cos(a), 0.75f, std::sin(a)}); n += w.occluded(p, d, 70) ? 0.f : i == 8 ? 3.f : 1.f; } sky = n / 11; roofed = p.y < -2 ? 0.f : 1 - sky; }
    SDL_LockAudioStream(stream);
    if (loopV.size() != w.sounds.size()) { loopV.clear(); for (auto& s : w.sounds) { Voice v; v.b = &loops[s.snd]; v.loop = true; v.p = s.pos; v.radius = s.radius; v.vol = s.vol; v.pos = double(hash2(int(s.pos.x), int(s.pos.z)) % 40000); loopV.push_back(v); } }
    for (size_t i = 0; i < loopV.size(); i++) pan(loopV[i], occ[i]);
    for (auto& v : voices) if (v.b && v.world) pan(v, 1);
    SDL_UnlockAudioStream(stream);
}
void Audio::mix(float* out, int frames) {
    auto run = [&](Voice& v) {
        if (!v.b || v.b->size() < 2) return; const auto& b = *v.b; if (v.loop && v.l + v.r + v.tl + v.tr < 1e-4f) { v.pos += frames * v.rate; while (v.pos >= b.size() - 1) v.pos -= double(b.size() - 1); return; }
        for (int i = 0; i < frames; i++) {
            size_t k = size_t(v.pos); if (k + 1 >= b.size()) { if (v.loop) { v.pos -= double(b.size() - 1); k = size_t(v.pos); } else { v.b = nullptr; return; } }
            float f = float(v.pos - k), s = b[k] + (b[k + 1] - b[k]) * f; v.l += (v.tl - v.l) * 0.002f; v.r += (v.tr - v.r) * 0.002f; out[i * 2] += s * v.l; out[i * 2 + 1] += s * v.r; v.pos += v.rate;
        }
    };
    for (auto& v : voices) run(v);
    for (auto& v : loopV) run(v);
    run(jetV);
    for (int i = 0; i < frames; i++) {
        float t = musicOn ? musicVol * duck : 0; musicGain += (t - musicGain) * 0.0002f;
        if (!music.empty() && musicGain > 0.001f) { out[i * 2] += music[musicPos] * musicGain; out[i * 2 + 1] += music[musicPos + 1] * musicGain; musicPos += 2; if (musicPos + 1 >= music.size()) musicPos = 0; }
        if (!city.empty()) { float c = city[cityPos++] * 0.35f; if (cityPos >= city.size()) cityPos = 0; out[i * 2] += c; out[i * 2 + 1] += c; }
        if (!rainOut.empty() && !rainIn.empty()) { skyG += (sky * 0.34f - skyG) * 0.00008f; roofG += (roofed * 0.20f - roofG) * 0.00008f; const size_t a = rainPos, n1 = rainOut.size(), n2 = rainIn.size(); rainPos++; out[i * 2] += rainOut[a % n1] * skyG + rainIn[a % n2] * roofG; out[i * 2 + 1] += rainOut[(a + n1 / 2) % n1] * skyG + rainIn[(a + n2 / 3) % n2] * roofG; }
        for (int k = 0; k < 2; k++) { float& x = out[i * 2 + k]; peak = std::max(peak, std::fabs(x)); energy += double(x) * x; x = std::tanh(x * (mute ? 0 : master)); }
        mixed++;
    }
}

int Audio::selfTest() {
    int bad = 0; auto look = [&](const char* kind, int i, const std::vector<float>& b) { float m = 0; size_t nan = 0, first = 0; for (size_t k = 0; k < b.size(); k++) { if (!std::isfinite(b[k])) { if (!nan++) first = k; } else m = std::max(m, std::fabs(b[k])); } if (nan || m < 0.02f || m > 1.01f) { bad++; std::printf("  BAD SOUND %s %d: %zu samples, %zu not finite (first %zu), peak %.3f\n", kind, i, b.size(), nan, first, m); } };
    for (int i = 0; i < SN_COUNT; i++) look("effect", i, snd[i]); for (int i = 0; i < L_COUNT; i++) look("loop", i, loops[i]); look("music", 0, music); look("city", 0, city); look("rain", 0, rainOut); look("rain", 1, rainIn); return bad;
}
