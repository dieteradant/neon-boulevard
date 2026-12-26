// How bodies carry themselves: feet that stay where they are put, and bodies that fall.
#pragma once
#include "world.h"

struct Foot {
    vec3 at, from;                                       // under the ankle, in the world; where the current step began
    float yaw = 0, yawFrom = 0, u = 1, pitch = 0;        // u runs 0..1 through a step and is 1 while the foot stands; pitch is positive with the toes up
};
struct Gait {
    Foot foot[8]; bool ready = false, moving = false;
    float phase = 0, duty = 0.6f;                        // steps are counted in cycles; duty is the part of a cycle that a foot stands
    float walk = 0, run = 0, fw = 1, hipYaw = 0, y = 0, dip = 0;  // 0 standing .. 1 moving, 0 .. 1 of top speed, 1 forward .. -1 backward, hips towards the way, smoothed floor, how far a long step pulls the hips down
    float raise = 0, kick = 0, hurt = 0;                 // gun up, recoil, pain
    vec3 vel, lean, sway, swayV;                         // velocity and lean in the body's own frame; knocked about by hits, as a rotation
};
// Moves the feet along. Returns a bit for every foot that touched down.
unsigned gaitTick(const World& w, Gait& g, EnemyType type, vec3 pos, float yaw, vec3 vel, float scale, bool ground, float dt);
void gaitHit(Gait& g, vec3 arm, vec3 push);              // both in the body's own frame

enum RagPoint : int { R_HIP_R, R_HIP_L, R_SHO_R, R_SHO_L, R_WAIST, R_FRONT, R_BACK, R_HEAD, R_NOSE, R_ELB_R, R_ELB_L, R_HAND_R, R_HAND_L, R_KNEE_R, R_KNEE_L, R_ANK_R, R_ANK_L, R_TOE_R, R_TOE_L, R_STOCK, R_MUZZLE, R_MAG, RAG_N };
// A dead walker: points held together by the lengths of its bones.
struct Rag {
    bool on = false, rest = false; float t = 0, still = 0, scale = 1, tone = 0, hold = 0, grip = 0, buckle = 0; vec3 p[RAG_N], q[RAG_N]; float keep[8] = {};
};
void ragStart(Rag& r, EnemyType type, const mat4* bone, const mat4& gun, float scale, vec3 vel, vec3 at, vec3 push, uint32_t seed);
enum { RAG_THUD = 1, RAG_CLATTER = 2 };
unsigned ragTick(const World& w, Rag& r, EnemyType type, float dt);
void ragPose(const Rag& r, EnemyType type, mat4* bone, mat4& gun);
