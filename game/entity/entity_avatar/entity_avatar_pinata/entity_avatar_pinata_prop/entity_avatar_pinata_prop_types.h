#pragma once

// entity_avatar_pinata_prop, native (stage 2): the garden props (lamps, wards, weather controllers, wishing wells,
// gramophones and the rest; stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop.cpp and its
// net sync). A prop is 3968 bytes on the guest, its parameters 960 (entityAvatarPinataProp_meGetSize, 82356B80): a
// pinata avatar, then the prop's own part (entityAvatarPinataPropInst_s, guest +0xEC0 on), found with PropOf.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr for addresses, guest offsets in the comments,
// the names the prop's _Serialise saves the fields under. Sizes and offsets are checked in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_sweet_types.h"
#include "ml/ml_types.h"

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::entity {

// The prop's fx handles (the "fx" structure, 12 bytes): its own particle fx and its two locator emitters, slot handles,
// -1 for none (none after a read).
struct entityAvatarPinataPropFx_s {
  int32_t prop;      // +0xEFC
  int32_t locator;   // +0xF00
  int32_t locator2;  // +0xF04
};

// The vibrating prop's movement (the "perimeterStone" structure, 48 bytes): its shake spline and its move spline (168
// bytes each, glMemAlloc'd from the parameters: 40 keys, the length at +160 and the size at +164), the rise of the
// move, where it rests ("initialWp") and how far it moves ("dir"), the rise step and the shake's directions.
struct entityAvatarPinataPropPerimeterStone_s {
  Ptr<float> vibration;     // +0xF08
  float moveRise;           // +0xF0C from the parameters' +784
  Ptr<float> moveSpline;    // +0xF10
  ml::mlVec initialWp;      // +0xF14 the rest position
  ml::mlVec dir;            // +0xF20 the x and z the move goes
  float riseStep;           // +0xF2C the stats' +864: what it rises or sinks a tick
  int32_t vibrateX;         // +0xF30 1: the x offset goes with the spline, else against it
  int32_t vibrateZ;         // +0xF34
};

// The wishing well (the "wishingWell" structure, 48 bytes): its params asset, the money thrown in and the money its
// bonus gives, its timers, whether the coin sound has played, its sample bonus tag and the items it chose.
struct entityAvatarPinataPropWishingWell_s {
  Ptr<support::supportPinataWishingWellParams_s> params;  // +0xF38 an opened asset (class 798)
  int32_t coinInput;                                      // +0xF3C the money thrown in
  int32_t coinOutput;                                     // +0xF40 the money the bonus gives
  float waitTimer;                                        // +0xF44 the used well's time
  float randomSpeechTimer;                                // +0xF48 a quiet NaN when the well is made
  uint32_t playedCoinReactionSfx;                         // +0xF4C
  int32_t sampleBonusItemTag;                             // +0xF50
  ds::dsList2_s bonusItems;                               // +0xF54 support::supportPinataWishingWellItem_s, 480 bytes each
};

// The disco lamp's sweep along the garden's paving grid (the "discoControl", 148 bytes, glMemAlloc'd): the 32 slabs of
// the line it lights, the line (-1 for none), whether it runs along x, which way, the time to the next line and
// whether it sweeps.
inline constexpr uint32_t kPropDiscoSlabs = 32;

struct entityAvatarPinataPropDisco_s {
  Ptr<avatar::avatarInst_s> slabs[kPropDiscoSlabs];  // +0x00
  int32_t scanLine;                                  // +0x80
  uint32_t inXDirection;                             // +0x84
  uint32_t reversed;                                 // +0x88
  float timer;                                       // +0x8C
  uint32_t on;                                       // +0x90
};

// entityAvatarPinataPropInst_s: the prop's own fields, guest +0xEC0 to +0xF80.
struct entityAvatarPinataPropInst_s {
  int32_t mode;                                  // +0xEC0 kPropMode*
  int32_t wantedMode;                            // +0xEC4 the action it takes
  int32_t axis;                                  // +0xEC8
  int32_t avatarCalloutId;                       // +0xECC
  Ptr<avatar::avatarInst_s> baseAvatar;          // +0xED0
  float health;                                  // +0xED4 also its ward's strength
  ds::dsList2_s avatarStack;                     // +0xED8 the avatars standing on it, the last on top
  float pickupHeight;                            // +0xEEC
  uint32_t baseAvatarChanged;                    // +0xEF0
  uint32_t areGlobalEffectsActive;               // +0xEF4
  float timer;                                   // +0xEF8 the mode's time
  entityAvatarPinataPropFx_s fx;                 // +0xEFC
  entityAvatarPinataPropPerimeterStone_s perimeterStone;  // +0xF08
  entityAvatarPinataPropWishingWell_s wishingWell;        // +0xF38
  uint8_t order;                                 // +0xF68 the order the garden gave it, 1 to 127
  uint8_t unknown_F69[3];                        // +0xF69
  int32_t fxRetryWait;                           // +0xF6C 50 when a locator emitter could not start; 0 after a read
  uint32_t particlesOn;                          // +0xF70 its locator emitters should run
  Ptr<entityAvatarPinataPropDisco_s> discoControl;  // +0xF74 the disco lamp's (class 767)
  Ptr<gl::glModelTexOverride_s> lightsOverride;  // +0xF78 its lights texture's override
  Ptr<void> lightsTexture;                       // +0xF7C the lights texture, an opened asset
};

// entityAvatarPinataPropInst_s.mode.
inline constexpr int32_t kPropModeRising = 1;
inline constexpr int32_t kPropModeDisappearing = 4;
inline constexpr int32_t kPropModeDigging = 6;
inline constexpr int32_t kPropModeLanding = 8;
inline constexpr int32_t kPropModeLanded = 9;
inline constexpr int32_t kPropModeTurningOn = 10;
inline constexpr int32_t kPropModeTurningOff = 11;
inline constexpr int32_t kPropModeOn = 12;
inline constexpr int32_t kPropModeOff = 13;
inline constexpr int32_t kPropModeWishingWellUsed = 14;

// The prop classes (their pinata tags) with their own behaviour.
inline constexpr int32_t kPropTagGramophone = 732;
inline constexpr int32_t kPropTagVibrating = 733;
inline constexpr int32_t kPropTagChallenge = 734;
inline constexpr int32_t kPropTagScarer = 757;      // scares the ruffians
inline constexpr int32_t kPropTagDiscoLamp = 767;
inline constexpr int32_t kPropTagWishingWell = 798;
inline constexpr int32_t kPropTagAmbientTune = 848;

// entityAvatarPinataPropParams_s: the prop's own parameters, guest +0x268 to +0x3C0: the vibrating prop's two splines
// and the move's rise.
inline constexpr uint32_t kPropSplineFloats = 42;
inline constexpr uint32_t kPropSplineSize = kPropSplineFloats * sizeof(float);

struct entityAvatarPinataPropParams_s {
  float vibration[kPropSplineFloats];   // +0x268
  float moveRise;                       // +0x310
  float moveSpline[kPropSplineFloats];  // +0x314
  uint8_t unknown_3BC[4];               // +0x3BC
};

// The wishing well's params asset as the prop reads it (the same record as support::supportPinataWishingWellParams_s,
// overlaid): the bonus rows' money ranges pick the coin sound, the time the well stays used and its cue names.
inline constexpr uint32_t kPropWellCueSize = 128;

struct entityAvatarPinataPropWellCues_s {
  uint8_t unknown_000[1056];
  support::supportPinataWishingWellRow_s rows[support::kWishingWellRows];  // +0x420
  float usedTime;                                                          // +0x4E8
  uint8_t unknown_4EC[16];
  char throwCue[kPropWellCueSize];   // +0x4FC
  char smallCue[kPropWellCueSize];   // +0x57C
  char mediumCue[kPropWellCueSize];  // +0x5FC
  char largeCue[kPropWellCueSize];   // +0x67C
  uint8_t unknown_6FC[kPropWellCueSize];
  char loopCue[kPropWellCueSize];    // +0x77C
};

static_assert(offsetof(entityAvatarPinataPropWellCues_s, rows) == 1056 && offsetof(entityAvatarPinataPropWellCues_s, usedTime) == 1256 && offsetof(entityAvatarPinataPropWellCues_s, throwCue) == 1276);
static_assert(offsetof(entityAvatarPinataPropWellCues_s, largeCue) == 1660 && offsetof(entityAvatarPinataPropWellCues_s, loopCue) == 1916);

// The prop's create params (the guest's unpacked bytes, which hold no pointers, so they are the same in both pointer
// modes; the sweet's 324 byte size): the scene state, the tag, the mode, the particles flag and the lamp's sweep.
struct entityAvatarPinataPropCreateParams_s {
  uint8_t unknown_000[28];
  int32_t sceneState;      // +0x01C
  uint8_t unknown_020[24];
  int32_t tag;             // +0x038
  uint8_t unknown_03C[244];
  int32_t mode;            // +0x130
  uint32_t particlesOn;    // +0x134
  uint32_t discoOn;        // +0x138
  int32_t discoScanLine;   // +0x13C
  float discoTimer;        // +0x140
};

static_assert(sizeof(entityAvatarPinataPropCreateParams_s) == 324 && offsetof(entityAvatarPinataPropCreateParams_s, mode) == 304);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataPropInst_s) == 3968 - 0xEC0 && sizeof(entityAvatarPinataPropParams_s) == 960 - 0x268);
static_assert(offsetof(entityAvatarPinataPropInst_s, avatarStack) == 3800 - 0xEC0 && offsetof(entityAvatarPinataPropInst_s, fx) == 3836 - 0xEC0);
static_assert(offsetof(entityAvatarPinataPropInst_s, perimeterStone) == 3848 - 0xEC0 && offsetof(entityAvatarPinataPropInst_s, wishingWell) == 3896 - 0xEC0);
static_assert(offsetof(entityAvatarPinataPropInst_s, order) == 3944 - 0xEC0 && offsetof(entityAvatarPinataPropInst_s, discoControl) == 3956 - 0xEC0);
static_assert(sizeof(entityAvatarPinataPropPerimeterStone_s) == 48 && sizeof(entityAvatarPinataPropWishingWell_s) == 48 && sizeof(entityAvatarPinataPropDisco_s) == 148);
#endif

// The prop's own part of an avatar and of its parameters.
inline entityAvatarPinataPropInst_s* PropOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataPropInst_s>(avatar);
}

inline const entityAvatarPinataPropInst_s* PropOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataPropInst_s>(avatar);
}

inline const entityAvatarPinataPropParams_s* PropParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataPropParams_s>(params);
}

// The prop's stats (its juice's stats unit's data), null without a unit.
inline const stats::statsAvatarProp_s* PropStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarProp_s>(unit->common.get()) : nullptr;
}

// The wishing well's params as its cues.
inline const entityAvatarPinataPropWellCues_s* PropWellCues(const avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const entityAvatarPinataPropWellCues_s*>(PropOf(avatar)->wishingWell.params.get());
}

}  // namespace detip::native::entity
