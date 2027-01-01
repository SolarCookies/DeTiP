#pragma once

// cursor camera, native (stage 2): the structures of the main cursor's camera (stage 1 game/cursor/cursor_camera.cpp):
// the camera itself (132 bytes on the guest, made by the cursor's scene begin in cursor_inst), the limits record it
// copies from its limits asset, and the cursor camera's parameters asset the cursor opens by name.
//
// Names follow the cursor's own: the camera's distance (+32), height (+36), yaw (+40) and pitch (+88). The camera
// avatar's pincam body takes each under another name (game/entity/entity_pincam_types.h): the distance is its
// wantedPitch (+0x6A4), the height its wantedDistance (+0x6A0) and the pitch its heightRange (+0x69C), and the
// limits go to its pitch, yaw and distance limits in the same crossed way. The code here writes each to the body field
// at the offset the original stores to.

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::cursor {

// cursorCameraLimits_s: the camera's limits (40 bytes from camera +52), also the native record of the limits asset
// (aid_misc_pinata_cursor_camera_limits_*, the json's fields of the same names), copied in whole: the
// distance's least, default and most, the yaw's, the height's, and the pitch. The pitch is the asset's default at
// first; from then on it is the camera's current pitch (cursorCameraSetTargetInfo keeps the pitch it is given here).
struct cursorCameraLimits_s {
  float distanceMin;      // +0x00 (camera +52)
  float distanceDefault;  // +0x04 (camera +56) cursor_inst copies it back to the distance
  float distanceMax;      // +0x08 (camera +60)
  float yawMin;           // +0x0C (camera +64)
  float yawDefault;       // +0x10 (camera +68)
  float yawMax;           // +0x14 (camera +72)
  float heightMin;        // +0x18 (camera +76)
  float heightDefault;    // +0x1C (camera +80) cursor_inst copies it back to the height
  float heightMax;        // +0x20 (camera +84) also the depth the camera avatar is first put at
  float pitch;            // +0x24 (camera +88)
};

// cursorCamera_s: the main cursor's camera: the camera avatar (its subject, a pincam actor), its cursor, whether the
// controls are of the free type, the target avatar it watches (tag 1044) and the avatar it follows (the cursor's
// attached avatar, or the target), whether it follows a cursor (cursorCameraFollowCursor), a value of the parameters,
// the distance, height and yaw it holds, the parameters' tend scale and rate, its limits, and the aim height a house
// block saves.
struct cursorCamera_s {
  Ptr<avatar::avatarInst_s> avatar;   // +0x00 the camera avatar
  Ptr<cursorInst_s> cursor;           // +0x04
  int32_t free;                       // +0x08 1 in the free control type (cursorInstSetControlType)
  Ptr<avatar::avatarInst_s> target;   // +0x0C the target avatar
  Ptr<avatar::avatarInst_s> follow;   // +0x10 what it follows
  int32_t followingCursor;            // +0x14 told to follow a cursor
  float paramsValue;                  // +0x18 the parameters' +264, kept by cursor_inst
  float unknown_1C;                   // +0x1C cleared by cursor_inst
  float distance;                     // +0x20
  float height;                       // +0x24 also read as the zoom
  float yaw;                          // +0x28 degrees, 0 to 360
  float tendScale;                    // +0x2C the parameters' +256, handed to the body's tendScale
  float tendRate;                     // +0x30 the parameters' +260, handed to the body's tendRate
  cursorCameraLimits_s limits;        // +0x34
  uint8_t unknown_5C[32];             // +0x5C
  float heightSaved;                  // +0x7C the aim height a house block saved
  uint8_t unknown_80[4];              // +0x80
};

// cursorCameraParamsRecord_s: the cursor camera's parameters asset (cursorParams_s.cameraAid names it:
// aid_misc_pinata_cursor_camera_default, aid_misc_pinata_misc_cameranew), the data assetManOpen gives for it
// (docs/native_install.md 10.4, Misc as native records), the json's fields of the same names: the aid of the camera
// avatar's stats (handed to supportActorCreateFromStatsTag), the aid of the limits asset (its record
// cursorCameraLimits_s, which is also the camera's copy), the tend scale and rate, and a value the cursor keeps at
// camera +24. The texts took 128 bytes on the console.
struct cursorCameraParamsRecord_s {
  std::string avatarAid;
  std::string limitsAid;
  float tendScale;
  float tendRate;
  float paramsValue;
};

static_assert(sizeof(cursorCameraLimits_s) == 40);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorCamera_s) == 132 && offsetof(cursorCamera_s, target) == 12 && offsetof(cursorCamera_s, followingCursor) == 20);
static_assert(offsetof(cursorCamera_s, paramsValue) == 24 && offsetof(cursorCamera_s, distance) == 32 && offsetof(cursorCamera_s, yaw) == 40);
static_assert(offsetof(cursorCamera_s, tendScale) == 44 && offsetof(cursorCamera_s, limits) == 52 && offsetof(cursorCamera_s, limits.distanceDefault) == 56);
static_assert(offsetof(cursorCamera_s, limits.heightDefault) == 80 && offsetof(cursorCamera_s, limits.pitch) == 88 && offsetof(cursorCamera_s, heightSaved) == 124);
#endif

}  // namespace detip::native::cursor
