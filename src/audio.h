// Every sound and the music are synthesised at start-up; the mixer runs in SDL's audio callback.
#pragma once
#include "world.h"
struct SDL_AudioStream;

enum Snd {
    SN_PISTOL, SN_SHOTGUN, SN_CHAINGUN, SN_RPG, SN_EXPLODE, SN_SHRINK, SN_KICK, SN_KICKHIT, SN_RELOAD, SN_PUMP, SN_EMPTY, SN_THROW, SN_BEEP, SN_STEP1, SN_STEP2,
    SN_JUMP, SN_LAND, SN_HURT, SN_DIE, SN_PICKUP, SN_WEAPON, SN_KEY, SN_MEGA, SN_SECRET, SN_DOOR, SN_SLIDE, SN_LOCKED, SN_GLASS, SN_LIFT, SN_DING, SN_LASER, SN_PLASMA,
    SN_GRUNT_SEE, SN_GRUNT_PAIN, SN_GRUNT_DIE, SN_BRUTE_SEE, SN_BRUTE_PAIN, SN_BRUTE_DIE, SN_WATCH_SEE, SN_WATCH_DIE, SN_CRAWL_SEE, SN_CRAWL_DIE, SN_BITE, SN_BOSS_SEE, SN_BOSS_PAIN, SN_BOSS_DIE,
    SN_SPLAT, SN_FLUSH, SN_SODA, SN_COIN, SN_RICO, SN_SPRAY, SN_UI, SN_JUKE, SN_RING, SN_JET, SN_CRATE, SN_COUNT
};
class Audio {
public:
    ~Audio();
    void synth();             // heavy work, safe to run on a worker thread
    bool open();              // starts playback; false when no device exists
    void play(Snd s, float vol = 1, float pitch = 1);
    void playAt(Snd s, vec3 p, float vol = 1, float pitch = 1, float radius = 45);
    void listener(vec3 p, float yaw, const World& w, float dt);  // also fades the looping world sounds
    void jet(bool on);
    float master = 0.8f, musicVol = 0.45f; bool musicOn = true; float duck = 1;
    void mix(float* out, int frames);
    int selfTest();  // prints any sound that is silent, clipped or not a number
    bool mute = false; float peak = 0; double energy = 0; long long mixed = 0;  // levels before the volume control, for --demo
private:
    struct Voice { const std::vector<float>* b = nullptr; double pos = 0; float rate = 1, l = 0, r = 0, tl = 0, tr = 0; bool loop = false, world = false; vec3 p; float vol = 1, radius = 40; };
    std::vector<float> snd[SN_COUNT], loops[L_COUNT], music, city, rainOut, rainIn; Voice voices[56]; std::vector<Voice> loopV; Voice jetV;
    size_t musicPos = 0, cityPos = 0, rainPos = 0; float sky = 0, roofed = 0, skyG = 0, roofG = 0; float musicGain = 0; SDL_AudioStream* stream = nullptr; vec3 lp; float lyaw = 0; float occT = 0; std::vector<float> occ;
    void pan(Voice& v, float extra); void start(Voice v);
};
