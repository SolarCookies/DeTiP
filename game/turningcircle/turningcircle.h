#pragma once

// turningcircle, native: an actor's turning circles: the radius table by gait and direction, and the radius for an
// animation speed (interpolated over five steps).
//
// The table is a turning circle asset (aid_turningcircle_<name>), the data assetManOpen gives for it: the beta PDB's
// turningCircleInst_s, built by the turningcircle loader (assets/loaders/turningcircle.cpp) from
// content/turningcircle/<name>.json, written by the installer's turningcircle converter (docs/native_install.md 10.4):
// each gait by its name, each member by its name.

#include <cstdint>

namespace detip::native::turningcircle {

// turningCircleRadius_s: one gait's radii: the speed range mapped onto five steps, and the radius at each step.
struct turningCircleRadius_s {
  float animSpeedMin;
  float animSpeedMax;
  float radius[5];
};

// turningCircleInst_s: an actor kind's turning circles, a gait each, which turningCircleGetRadiusData picks from by
// gait and direction.
struct turningCircleInst_s {
  turningCircleRadius_s walk;
  turningCircleRadius_s run;
  turningCircleRadius_s tiptoe;
  turningCircleRadius_s swimslow;
  turningCircleRadius_s swimfast;
};

static_assert(sizeof(turningCircleRadius_s) == 28 && sizeof(turningCircleInst_s) == 140);

turningCircleRadius_s* turningCircleGetRadiusData(turningCircleInst_s* circles, int32_t gait, int32_t direction);
float turningCircleGetRadiusForAnim(const turningCircleRadius_s* data, float speed);

}  // namespace detip::native::turningcircle
