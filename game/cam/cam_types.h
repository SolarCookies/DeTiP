#pragma once

// cam, native (stage 2): the structures of the camera system (stage 1 game/cam/cam_types.h) on host data: virtual
// cameras, the main camera's view, the camera manager, shakes and moves.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr (native_ptr.h),
// so in 32 bit pointer mode the sizes and offsets are the guest's (checked below). The linked list words of a camera, a
// shake and their sentinels are ds::dsLinkedListNode_s: +0 prevPtr, +4 nextPtr. A connected camera is its own node.

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/ml/ml_types.h"
#include "ml/ml_isect.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::cam {

// camVirt_s: a virtual camera. 0x78 bytes in retail: the beta's 0x70 and two words camVirtInit clears.
// The focus callback a camera may keep: the position the audio listener hears from instead of the camera's (the race
// sets its start position, competitionRace2GetStartPos).
using camVirtFocusFunc = void (*)(ml::mlVec* out, void* data);

struct camVirt_s {
  ds::dsLinkedListNode_s node;  // in the camera manager's connected list
  ml::mlVec pos;
  ml::mlRot_s rot;              // the rotation when flags has kCamVirtEuler
  ml::mlQuat quat;              // the rotation otherwise
  float focalLength;            // -1 for the aspect's default
  float nearDist;
  float farDist;
  uint32_t aspectType;          // camVirt_Aspect_e
  char name[33];
  uint8_t flags;
  uint8_t planeIdx;
  uint8_t pad_63[5];
  float screenRatio;            // the camera's aspect over the display's
  float screenDist;
  Fn<camVirtFocusFunc> focusCallback;  // +0x70 null for the camera's own position
  Ptr<void> focusData;                 // +0x74
};

// camVirt_s flags.
inline constexpr uint8_t kCamVirtEuler = 0x1;       // rot is the rotation, quat follows it
inline constexpr uint8_t kCamVirtInherit = 0x2;     // takes the position and rotation of the camera it replaces
inline constexpr uint8_t kCamVirtNoHandOver = 0x4;  // a camera replaced by an inheriting one keeps its own
inline constexpr uint8_t kCamVirtOwnAspect = 0x8;   // keeps its aspectType; others follow the display (3)

// The bytes of camVirt_s.name, its terminator included.
inline constexpr uint32_t kCamVirtNameSize = 33;

// camVirt_Aspect_e.
inline constexpr uint32_t kAspect4x3 = 0;
inline constexpr uint32_t kAspect16x9 = 1;
inline constexpr uint32_t kAspect235 = 2;
inline constexpr uint32_t kAspectViewport = 3;

// camViewport_s: a rectangle in pixels, laid out as ml::mlRectI_s.
struct camViewport_s {
  int32_t x;
  int32_t y;
  int32_t w;
  int32_t h;
};

// camMainWorkspace_s: the main camera's view (the guest's at 0x82C34D48).
struct camMainWorkspace_s {
  ml::mlMtx44 viewMtx;
  ml::mlMtx44 projMtx;
  ml::mlMtx44 visCamToWorldMtx;
  camVirt_s defaultVirtCam;
  uint8_t FullScreenViewport[0x18];  // D3DVIEWPORT9
  Ptr<camVirt_s> virtCam;            // the camera being viewed
  camViewport_s viewport;
  ml::mlFrustum_s clipFrustum;       // frustum3d
  ml::mlVec dirVec;                  // the view direction
  camViewport_s outputViewport;      // viewport fitted to the camera's aspect
  float fovY;                        // degrees
  uint32_t viewportAspect;           // camVirt_Aspect_e of the display
  uint32_t isOrthoCamera;
  uint32_t viewIsDirty;
  uint32_t projIsDirty;
  uint32_t D3DViewportIsDirty;
  uint32_t outputViewportIsDirty;
  uint32_t xuiViewports;  // +0x244 (the IDB's name): set by main, cleared by camMainReset, read by nothing
};

// camManWorkspace_s: the connected cameras and the one each view looks through (the guest's at 0x83D28CD8). The game
// builds it for one view.
struct camManWorkspace_s {
  ds::dsLinkedListNode_s connectedListSentinel;  // prevPtr the walk to the last camera, nextPtr the first
  Ptr<camVirt_s> viewedCamera[1];
};

inline constexpr uint32_t kCamManNumViews = 1;

// camShake_s: one camera shake, in the shake workspace's list.
struct camShake_s {
  ds::dsLinkedListNode_s listNode;
  Ptr<void> owner;                // the shake's owner, compared with the viewed scene (see camShakeUpdateCam)
  ml::mlVec source;               // where a local shake comes from
  float radius[2];                // full strength inside the first, none past the second
  float minDelta;                 // the least strength of a local shake that is felt
  float clock;                    // the shake's duration
  float decay;                    // per swing; 1 does not decay
  float max;
  float min;
  float power;
  float sign;                     // the swing's direction, 1 or -1
  float time;
  ml::mlEnvelope_s env[8];
  uint32_t noKeys;                // envelope keys
  uint8_t mode;                   // 1, 2 start a decaying or enveloped shake; 3 decaying, 4 enveloped
  uint8_t dir;                    // the rotation axis (meRotAdd), 3 for the height
  uint8_t local;                  // strength falls off with the distance from source
  uint8_t decayToggle;            // every other swing decays
};

// camShakeWorkspace_s: the shakes (the guest's at 0x82C34BC4).
struct camShakeWorkspace_s {
  ds::dsLinkedListNode_s sentinel;  // prevPtr the walk to the last shake, nextPtr the first
  uint32_t supressCamShake;
};

// camShakeDb_s: an fx camera shake asset (aid_fxcamshake_<name>), the native record the fxcamshake loader
// (assets/loaders/fxcamshake.cpp) fills from content/fxcamshake/<name>.json by the beta PDB's names
// (docs/native_install.md 10.4); camShakeExecAsset reads it.
struct camShakeDb_s {
  int32_t direction;
  float power;
  float decay;
  float radiusInner;
  float radiusOuter;  // a local shake needs it above 0
};

// camMoveShotPoint_s.
struct camMoveShotPoint_s {
  uint32_t flags;
  float t;
  ml::mlVec pos;
  ml::mlVec posFocal;
  ml::mlRot_s rot;
  ml::mlRot_s rotFromMidPoint;
};

// camMoveShotMarkers_s.
struct camMoveShotMarkers_s {
  uint8_t destination[0x24];
  float t;
};

// camMoveShot_s.
struct camMoveShot_s {
  uint32_t flags;
  camMoveShotMarkers_s markers[3];
  uint32_t move;  // camMoveType_e
  float time;
};

// camMoveInst_s: a camera moving through shots.
struct camMoveInst_s {
  camVirt_s camera;
  uint32_t camValue;
  uint32_t flags;
  uint32_t state;  // camMoveState_e
  uint32_t move;   // camMoveType_e
  float moveTimeLeft;
  camMoveShotPoint_s from;
  camMoveShotPoint_s to[3];
  camMoveShotPoint_s current;
  float radius;
  ml::mlVec midWayPoint;
  int32_t totalShots;
  Ptr<camMoveShot_s> shots;  // [totalShots]
  uint32_t currentShot;
};

static_assert(sizeof(camViewport_s) == 0x10 && sizeof(camShakeDb_s) == 0x14 && sizeof(camMoveShotPoint_s) == 0x38 && sizeof(camMoveShotMarkers_s) == 0x28 && sizeof(camMoveShot_s) == 0x84);

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/cam/cam_types.h).
static_assert(sizeof(camVirt_s) == 0x78 && sizeof(camMainWorkspace_s) == 0x248 && sizeof(camManWorkspace_s) == 0x0C);
static_assert(sizeof(camShake_s) == 0x88 && sizeof(camShakeWorkspace_s) == 0x0C && sizeof(camMoveInst_s) == 0x1C0);
#endif

}  // namespace detip::native::cam
