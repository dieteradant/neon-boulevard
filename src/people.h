// The people of Fairview: club guests, a DJ, staff behind the counters.
#pragma once
#include "bodies.h"

enum GuestLook : int { G_FLANNEL, G_DENIM, G_TRACK, G_KNIT, G_DJ, G_BAR, G_DOOR, G_CLERK, GUESTS };
enum GuestAct : int { ACT_STEP, ACT_PUMP, ACT_HANDSUP, ACT_SWAY, ACT_DJ, ACT_SERVE, ACT_GUARD, ACT_IDLE };
struct GuestPose { int look = 0, act = 0; mat4 base; float time = 0, phase = 0, duck = 0; };  // duck: 0 on their feet, 1 on the floor with the hands over the head
SculptMesh guestBody(int look);
void poseGuest(const GuestPose& p, mat4* bone);
void drawGuest(Frame& f, const GuestPose& p, int lod);  // light comes from f.solid
