// Everything that moves: posed bodies, plus machinery assembled every frame from profiles, boxes and cylinders.
#pragma once
#include "motion.h"
#include "render.h"

enum Weapon { W_BOOT, W_PISTOL, W_SHOTGUN, W_CHAINGUN, W_RPG, W_PIPE, W_SHRINK, W_COUNT };
struct EnemyPose { EnemyType type; mat4 base; float walk = 0, move = 0, aim = 0, attack = 0, pain = 0, dead = 0, time = 0, flash = 0; const Gait* gait = nullptr; const Rag* rag = nullptr; };
mat4 enemyBones(const EnemyPose& p, mat4* bone);  // for those on two legs; returns the gun
void drawEnemy(Frame& f, const EnemyPose& p, int lod);  // light comes from f.solid
struct GunPose { float slide = 0, pump = 0, spin = 0, reload = 0, glow = 1; bool loaded = true, held = false;  // held: the sculpted body is drawn as well, so leave out what it replaces
     };
// The grip of the weapon sits at the origin of base, barrel along -z.
void drawWeapon(DynMesh& m, const mat4& base, Weapon w, const GunPose& p);
// The player's own hands on that weapon; cam is the camera's frame.
void drawHands(Frame& f, const mat4& base, Weapon w, const GunPose& p, const mat4& cam);
void drawBody(Frame& f, const mat4& base, Body mesh);
void drawDetonator(Frame& f, const mat4& base, float press, bool armed, const mat4& cam);
void drawBoot(Frame& f, const mat4& base);
void drawPickup(DynMesh& m, PickType t, vec3 p, float time);
void drawProp(DynMesh& m, PropType t, const mat4& base, int var, bool broken);
AABB propBox(const PropDef& d);
