// Skeletons and sculpted bodies for the creatures and for the player's hands.
#pragma once
#include "models.h"
#include "sculpt.h"

// Bones shared by everything that walks on two legs. Right is +x, forward is -z.
enum Bone : int { PELVIS, CHEST, NECK, HEAD, JAW, THIGH_R, SHIN_R, FOOT_R, THIGH_L, SHIN_L, FOOT_L, ARM_R, FORE_R, HAND_R, ARM_L, FORE_L, HAND_L, WALKER_BONES };
struct Frame_ {
    float thigh, shin, ankle, hipW, waist, shoulderW, shoulderY, neckY, neckZ, neck, arm, fore, lean, hand;  // metres
    vec3 aimAt, readyAt, gripL;  // gun placement in front of the shoulders, and the front hand on the gun
};
extern const Frame_ GRUNT, BRUTE, BOSS;
// Fills bone[] and returns where the gun is.
mat4 poseWalker(const Frame_& f, const EnemyPose& p, mat4* bone);
void poseCrawler(const EnemyPose& p, mat4* bone);  // body, abdomen, two fangs, then upper and lower part of eight legs
constexpr int CRAWLER_BONES = 20;
void poseWatcher(const EnemyPose& p, mat4* bone);  // shell, upper and lower lid, then three tendrils of four bones
constexpr int WATCHER_BONES = 15;
mat4 foreFrame(vec3 wrist, vec3 elbow, vec3 up);   // forearm bone: starts at the wrist, +z towards the elbow
extern const vec3 WRIST[3];                        // wrist inside the hand's frame, by HandPose
enum HandPose : int { HP_TRIGGER, HP_WRAP, HP_CUP };
SculptMesh launcherBody(); SculptMesh rotaryBody(); SculptMesh pumpGunBody(); SculptMesh pumpGunSlide(); SculptMesh shrinkBody();  // the long weapons as the player holds them
mat4 mirrorX(const mat4& m);                       // the same frame seen in a mirror at x = 0
