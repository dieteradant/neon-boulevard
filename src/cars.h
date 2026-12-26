// Parked cars: a sculpted body, and four drawings (right, left, ends, top) that say what is paint, glass, bright metal or lamp.
#pragma once
#include "img.h"
#include "sculpt.h"
#include "world.h"

constexpr int CAR_SHAPES = 5, CAR_VIEWS = 4, CAR_LAYERS = CAR_KINDS * CAR_VIEWS;
constexpr float CAR_SPAN = 5.2f, CAR_WIDE = 2.2f;     // metres covered by the drawings along and across
// A CarDef of kind CAR_KINDS is a rubbish bag: same drawing path, no drawings, `coat` is its size.
int carShape(int kind);
float carTall(int kind);                               // metres covered upwards
struct CarCab { float front, rear, belt, roof, plateF, plateR, wide, half; };  // feet of the windscreen and rear window, window line, heights of the number plates
CarCab carCab(int kind);
const std::vector<SculptMesh>& carBodies();            // built on first use, one per shape and the bag last
void paintCar(int layer, Img& m);                      // kind * CAR_VIEWS + view
