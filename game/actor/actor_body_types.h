#pragma once

// actor body, native (stage 2): an actor's body, the object that moves, animates and collides the actor's avatar, and
// its parameters. Offsets from actorBodyInst_Serialise (821A27A0) and its members' serialisers; the body is 1040 bytes
// on the guest (actorBody_meGetSize, 821A1508), its parameters 632. A pinata's body extends it
// (pinataactor_types.h).
//
// Same conventions as actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the comments and
// unknown_NN padding for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_types.h"
#include "game/anim/anim_event_types.h"
#include "game/anim/anim_types.h"

namespace detip::native::actor {

// _anim: the body's animation settings (32 bytes).
struct actorBodyAnim_s {
  uint32_t keepCycle;
  Ptr<avatar::avatarInst_s> syncAvatar;   // the avatar whose animation the actor's follows
  Ptr<avatar::avatarInst_s> syncAvatar2;
  uint32_t animPostfixSet;
  char animPostfix[16];
};

// position: where the body wants the actor and where it was (24 bytes).
struct actorBodyPosition_s {
  ml::mlVec wanted;
  ml::mlVec previous;
};

// The bytes of an assetId_s (retail asset ids are 8 bytes).
inline constexpr uint32_t kBodyAidSize = 8;

// actorBodyAnimEvent_s: what the body's animation events use (actorBodyAnimEvent_Serialise, 821A1078; 8 bytes).
struct actorBodyAnimEvent_s {
  uint8_t breathEmitterAid[kBodyAidSize];  // assetId_s
};

// _camera: mode, modeOverride and lockToggle (set to 1, 0 and 1 by the constructor).
struct actorBodyCamera_s {
  uint32_t mode;
  uint32_t modeOverride;
  uint32_t lockToggle;
};

// The body's flags: a dsBitArray_s of 70 bits over the 9 bytes after it.
inline constexpr uint32_t kBodyFlagBits = 70;
inline constexpr uint32_t kBodyFlagBytes = 9;

// Body flag ids (actorBodyFlagId_e) the native code names; a flag's bit is bit (id & 7) of byte id >> 3.
inline constexpr uint32_t kBodyFlagIsStanding = 50;
inline constexpr uint32_t kBodyFlagIsTurning = 57;

// actorBodyFlag_s: the body's flags (actorBodyFlag_Serialise, 821A1708; 24 bytes). bitArray.base points at bits.
struct actorBodyFlag_s {
  ds::dsBitArray_s bitArray;
  uint8_t bits[kBodyFlagBytes];
  uint8_t unknown_15[3];
};

// actorBodyFloor_s: the floor under the body (actorBodyFloor_Serialise, 821A1760; 16 bytes).
struct actorBodyFloor_s {
  ml::mlVec lastFloorPosition;
  float slideTimer;
};

// One of the body's hit results and the avatar it hit (92 bytes).
struct actorBodyHitResult_s {
  hit::HitResult_s result;
  Ptr<avatar::avatarInst_s> avatar;
};

inline constexpr uint32_t kBodyHitResults = 3;  // the last is the water test's

// The body's water tests (16 bytes).
struct actorBodyHitWater_s {
  uint32_t enableWaterTests;
  uint32_t isUnderWater;
  float testDist;  // how deep the body must be under the surface
  float hitDist;
};

// How the body pushes others off (16 bytes).
struct actorBodyHitDeflection_s {
  uint8_t mode;  // actorBodyHitDeflectMode_e
  uint8_t backupMode;
  uint8_t defaultDeflectPriority;
  uint8_t unknown_03;
  ml::mlVec delta;
};

// actorBodyHit_s: the body's hits (actorBodyHit_Serialise, 821A1AD8; 356 bytes).
struct actorBodyHit_s {
  uint32_t mode;
  actorBodyHitResult_s hitResults[kBodyHitResults];
  uint8_t unknown_118[0x1C];
  actorBodyHitWater_s water;
  ml::mlVec hitDirection;
  actorBodyHitDeflection_s deflection;
  uint32_t hitResolverDisabled;  // how many times the hit resolver is disabled
};

inline constexpr uint32_t kBodyInputActions = 32;

// actorBodyInput_s: the body's input (actorBodyInput_Serialise, 821A20C8; 144 bytes).
struct actorBodyInput_s {
  uint16_t disableCount;
  uint8_t unknown_02[2];
  float disableTimer;
  uint8_t mainStickTranslationMode;
  uint8_t subStickTranslationMode;
  uint8_t unknown_0A[2];
  uint32_t ignoreThisFrame;
  uint32_t inputActions[kBodyInputActions];
};

inline constexpr uint32_t kBodyLookAtReasons = 4;

// actorBodyLookAt_s: where the body looks (actorBodyLookAt_Serialise, 821A3210; 24 bytes).
struct actorBodyLookAt_s {
  ml::mlVec position;
  uint8_t isValid;
  uint8_t disabled[kBodyLookAtReasons];  // a disable count per reason
  uint8_t unknown_11[3];
  uint32_t disableJointManipulation;
};

// actorBodyMoveAccelerationItem_s: one acceleration (actorBodyMoveAccelerationItem_Serialise, 821A3B40; 8 bytes).
struct actorBodyMoveAccelerationItem_s {
  float accelScale;
  float accelMax;
};

// The body's acceleration: one stacked and the current one (20 bytes).
struct actorBodyMoveAcceleration_s {
  actorBodyMoveAccelerationItem_s stacked;
  actorBodyMoveAccelerationItem_s current;
  uint32_t stackSize;
};

// actorBodyMove_s: the body's movement (actorBodyMove_Serialise, 821A3C30; 100 bytes).
struct actorBodyMove_s {
  Ptr<actorMoveInst_s> controller;
  ml::mlVec wantedVelocity;
  float gravity;
  float terminalVelocity;  // the lowest vertical velocity gravity reaches
  float normalMaxSpeed;
  float maxSpeed;          // the body's top speed; with maxSpeedScalar, the speed of a full footstep
  float maxSpeedScalar;
  actorBodyMoveAcceleration_s acceleration;
  ml::mlRot_s wantedDirection;  // its y is the body's yaw
  ml::mlVec deltaLast;
  uint32_t previousDeltaLastWasZero;
  uint32_t haveMoved;
  ml::mlVec haveMovedFrom;
};

// actorBodyMoveDeltaUnit_s: one sample of a move delta (actorBodyMoveDeltaUnit_Serialise, 821A38B8; 16 bytes).
struct actorBodyMoveDeltaUnit_s {
  ml::mlVec sample;
  uint32_t characteristics;
};

inline constexpr uint32_t kBodyMoveDeltaUnits = 20;

// actorBodyMoveDelta_s: a ring of move delta samples (actorBodyMoveDelta_Serialise, 821A39D0; 328 bytes).
struct actorBodyMoveDelta_s {
  uint32_t index;
  uint32_t looped;
  actorBodyMoveDeltaUnit_s unit[kBodyMoveDeltaUnits];
};

// actorBodyRotationBlendValues_s: one axis's blend values (actorBodyRotationBlendValues_Serialise, 821A4C10; 12 bytes).
struct actorBodyRotationBlendValues_s {
  float min;  // limits
  float max;
  float scaling;
};

inline constexpr uint32_t kBodyRotationAxes = 3;
inline constexpr uint32_t kBodyRotationBlendSets = 2;

// The body's rotation blend (80 bytes): two sets of values per axis, the set in use, whether it is on.
struct actorBodyRotationBlend_s {
  actorBodyRotationBlendValues_s values[kBodyRotationAxes][kBodyRotationBlendSets];
  uint32_t index;
  uint32_t active;
};

// actorBodyRotation_s: the body's rotation (actorBodyRotation_Serialise, 821A4DD8; 92 bytes).
struct actorBodyRotation_s {
  actorBodyRotationBlend_s blend;
  ml::mlRot_s wantedRot;
};

// The bytes of the text fields of a state table entry.
inline constexpr uint32_t kStateIdNameSize = 64;

// actorBodyStateTableEntry_s: one state of a state table asset (actorBodyStateTableEntry_Serialise, 821A5678; 384
// bytes), the beta PDB's names. The native record of a statetable asset (aid_statetable_<name>, installed as
// content/statetable/<name>.json; assets/loaders/statetable.cpp fills it by name): its entries in one block, in
// the asset's order, then an end entry of no stateId (native only: the console's asset was the entries alone, counted
// by its size); the data assetManOpen gives is the first entry.
struct actorBodyStateTableEntry_s {
  char stateId[kStateIdNameSize];         // actorBodyStateIdDb_s: the state's name; the entries are sorted by it
  char stateParamsName[kAidTextSize];     // assetId_s text
  char moveParamsName[kAidTextSize];      // assetId_s text
  char animLabel[kStateIdNameSize];
};

// The entries of a state table record, up to its end entry.
inline uint32_t actorBodyStateTableCountEntries(const actorBodyStateTableEntry_s* entries) {
  uint32_t count = 0;
  while (entries[count].stateId[0] != 0) {
    ++count;
  }
  return count;
}

// actorBodyStateTable_s: a body's state table (actorBodyStateTable_Serialise, 821A55B8; 8 bytes).
struct actorBodyStateTable_s {
  uint32_t numEntries;
  Ptr<actorBodyStateTableEntry_s> entries;  // the asset's data, or null
};

// actorBodyState_s: the body's state (actorBodyState_Serialise, 821A5440; 32 bytes).
struct actorBodyState_s {
  actorBodyStateTable_s table;
  Ptr<actorBodyStateTableEntry_s> current;  // the table entry of the current state
  Ptr<actorStateInst_s> controller;         // the state object, or null
  uint32_t id;                              // actorBodyStateId_e
  uint32_t initialStateId;
  uint32_t defaultStateId;
  uint32_t retainAttackInfo;
};

// The surface the body overrides its own with for a while (4 bytes).
struct actorBodySurfaceOverride_s {
  uint8_t type;
  uint8_t unknown_01;
  uint16_t counter;
};

// actorBodySurface_s: the surface the body is on (actorBodySurface_Serialise, 821A5880; 16 bytes).
struct actorBodySurface_s {
  uint8_t type;
  uint8_t unknown_01[3];
  uint32_t affectedByMask;
  uint32_t tag;  // objTag_e
  actorBodySurfaceOverride_s override;
};

inline constexpr uint32_t kBodyTimers = 4;

// actorBodyTimer_s: the body's timers (actorBodyTimer_Serialise, 821A5AA0; 16 bytes).
struct actorBodyTimer_s {
  float timers[kBodyTimers];
};

// actorBodyInst_s: an actor's body (1040 bytes on the guest).
struct actorBodyInst_s {
  obj::objInst_s __objectInstance;      // +0x000
  Ptr<avatar::avatarInst_s> actor;      // +0x068 the actor the body belongs to
  actorBodyAnim_s _anim;                // +0x06C
  actorBodyPosition_s position;         // +0x08C
  uint8_t unknown_A4[4];                // +0x0A4
  actorBodyAnimEvent_s _animEvent;      // +0x0A8
  actorBodyCamera_s _camera;            // +0x0B0
  actorBodyFlag_s _flag;                // +0x0BC
  actorBodyFloor_s _floor;              // +0x0D4
  actorBodyHit_s _hit;                  // +0x0E4
  actorBodyInput_s _input;              // +0x248
  actorBodyLookAt_s _lookAt;            // +0x2D8
  actorBodyMove_s _move;                // +0x2F0
  actorBodyRotation_s _rotation;        // +0x354
  actorBodyState_s _state;              // +0x3B0
  actorBodySurface_s _surface;          // +0x3D0
  actorBodyTimer_s _timer;              // +0x3E0
  float height;                         // +0x3F0
  float radius;                         // +0x3F4
  float width;                          // +0x3F8
  float sizeVariation;                  // +0x3FC
  uint32_t boundingVolumeMask;          // +0x400
  uint32_t targetVolumeMask;            // +0x404
  uint8_t unknown_408[8];               // +0x408
};

// The bytes of a tag name in the body parameters.
inline constexpr uint32_t kBodyParamsTagSize = 0x43;

// actorBodyParams_s: what a body is made from (_actorBodyInstConstruct, 821A22D0; 624 bytes on the guest).
struct actorBodyParams_s {
  obj::objParams_s params;              // +0x000
  char stateTableAid[kAidTextSize];     // +0x0B8 an aid_ asset id, or none
  uint8_t unknown_138[0x80];            // +0x138
  char stateName[kStateIdNameSize];     // +0x1B8 the first state
  float sizeVariation;                  // +0x1F8
  float height;                         // +0x1FC
  float radius;                         // +0x200
  float width;                          // +0x204 0: the radius
  uint8_t unknown_208[4];               // +0x208
  uint8_t deflectPriority;              // +0x20C
  char surfaceTag[kBodyParamsTagSize];  // +0x20D an objTag_e name, or empty for the actor's tag
  Ptr<avatar::avatarInst_s> actor;      // +0x250
  uint32_t surfaceAffectedBy;           // +0x254
  uint32_t boundingVolumeMask;          // +0x258
  uint32_t waterTests;                  // +0x25C
  float testDist;                       // +0x260
  float hitDist;                        // +0x264
  uint8_t breathEmitterAid[kBodyAidSize];  // +0x268 assetId_s
};

// The classes of the objects a body makes (objDefId_e).
inline constexpr int32_t kDefIdActorState = 9;
inline constexpr int32_t kDefIdActorMove = 10;
inline constexpr int32_t kDefIdEntityMovePinata = 68;  // the pinata move controller, which a body resets in place

// actorMoveInst_s: a move controller, what moves a body after its animation (actorMoveInst_Serialise, 821BD0F8; 112
// bytes on the guest). A derived class's own fields follow.
struct actorMoveInst_s {
  obj::objInst_s __objectInstance;  // +0x00
  Ptr<actorBodyInst_s> body;        // +0x68
  float time;                       // +0x6C how long it has run
};

// actorMoveParams_s: what a move controller is made from (_actorMoveInstConstruct, 821BCDC0; 192 bytes on the guest).
struct actorMoveParams_s {
  obj::objParams_s params;    // +0x00
  Ptr<actorBodyInst_s> body;  // +0xB8
  uint8_t unknown_BC[4];      // +0xBC
};

// actorStateNetSyncCharacteristics_e: what a state's update message carries.
inline constexpr uint32_t kStateSyncStick = 1;
inline constexpr uint32_t kStateSyncSubStick = 2;
inline constexpr uint32_t kStateSyncTriggers = 4;
inline constexpr uint32_t kStateSyncButtons4 = 8;
inline constexpr uint32_t kStateSyncButtonsAll = 16;

// actorStateInst_s: a body state, the object that runs one state of a body (actorStateInst_Serialise, 821BE600; 128
// bytes on the guest). A derived class's own fields follow.
struct actorStateInst_s {
  obj::objInst_s __objectInstance;  // +0x00
  Ptr<actorBodyInst_s> body;        // +0x68
  uint32_t wantedStateId;           // +0x6C
  float time;                       // +0x70 how long the state has run
  uint32_t netSyncCharacteristics;  // +0x74 actorStateNetSyncCharacteristics_e, from the parameters' +0xB8
  uint32_t netSyncUnknown_78;       // +0x78 from the parameters' +0xBC
  uint8_t unknown_7C[4];            // +0x7C
};

// actorStateParams_s: what a body state is made from (_actorStateInstConstruct, 821BE5B0; 200 bytes on the guest).
struct actorStateParams_s {
  obj::objParams_s params;          // +0x00
  uint32_t netSyncCharacteristics;  // +0xB8
  uint32_t netSyncUnknown_BC;       // +0xBC
  Ptr<actorBodyInst_s> body;        // +0xC0
  uint8_t unknown_C4[4];            // +0xC4
};

// actorStateNetSyncUpdateControlsParams_s: the pad controls a state's update carries (32 bytes): what it carries, the
// two sticks, the two triggers and the buttons.
struct actorStateNetSyncUpdateControlsParams_s {
  uint32_t characteristics;  // actorStateNetSyncCharacteristics_e
  ml::mlVec2 stick;
  ml::mlVec2 subStick;
  ml::mlVec2 triggers;
  uint32_t buttons;
};

// actorStateNetSyncUpdateParams_s: a state's update message unpacked (its controls at +12).
struct actorStateNetSyncUpdateParams_s {
  uint8_t unknown_00[12];
  actorStateNetSyncUpdateControlsParams_s controls;
};

// actorNetSyncUpdateParams_s: the update message unpacked (_actorNetSyncUpdateUnpackUpdate, 821BDC38; 88 bytes on the
// guest, _actorNetSyncUpdateGetUpdateParamsSize). The state's own update parameters follow it in the same buffer.
struct actorNetSyncUpdateParams_s {
  obj::gameIdComplete_s gameId;  // the generic head
  uint8_t unknown_06[2];
  uint32_t versionNumber;
  uint32_t hasState;     // +0x0C the state's own update or its controls follow
  ml::mlVec position;    // +0x10
  ml::mlVec velocity;    // +0x1C zero when the state keeps the actor still
  uint32_t stateUpdate;  // +0x28 the state's own update was read: the actor is in the state it names
  uint32_t hasControls;  // +0x2C the pad controls were read
  actorStateNetSyncUpdateControlsParams_s controls;  // +0x30
  uint32_t stateId;      // +0x50 the body state sent
  Ptr<actorStateNetSyncUpdateParams_s> stateParams;  // +0x54 the state's own update parameters, or null
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(actorNetSyncUpdateParams_s) == 88 && offsetof(actorNetSyncUpdateParams_s, controls) == 0x30 && offsetof(actorNetSyncUpdateParams_s, stateParams) == 0x54);
#endif

// The anim event message a body and its actor answer (objMsg_e 11, sent by the avatar's mixer callbacks; the avatar
// module's avatarAnimEventMsg_s, 20 bytes): the stream's cycle, the stream, the event and its phase.
struct actorAnimEventMsg_s {
  obj::objMsg_s head;
  float cycle;
  uint32_t stream;
  Ptr<const anim::animEvent_Common_Structure_s> event;
  uint32_t phase;  // 0 when the event starts
};

// The events of an avatar's event tables the actor files read: the records of the anim events asset
// (game/anim/anim_event_types.h), each read through its type's structure. The views with names proposed below are of
// types no retail event table holds (the loader refuses them), kept for their readers.
using actorAnimEventHead_s = anim::animEventUnit_s;
using actorAnimEventFootDown_s = anim::animEvent_FootDown_Structure_s;  // 6
using actorAnimEventBlend_s = anim::animEvent_Pinata_SetAlphaFade_Structure_s;  // 78

struct actorAnimEventLookAt_s {  // 8
  actorAnimEventHead_s head;
  uint32_t reasons;  // the look at reason bits
};

struct actorAnimEventBoost_s {  // 9 and 10
  actorAnimEventHead_s head;
  float boost;
  float turnDegrees;  // 10 only
};

inline constexpr uint32_t kAnimEventNameSize = 64;

struct actorAnimEventName_s {  // 13 and 58: a body flag name
  actorAnimEventHead_s head;
  char name[kAnimEventNameSize];
  uint32_t useRotation;  // 62: the callout plays at the actor's rotation
};

struct actorAnimEventRange_s {  // 46: a random value between the two
  actorAnimEventHead_s head;
  float low;
  float high;
};

struct actorAnimEventKickedUp_s {  // 40
  actorAnimEventHead_s head;
  uint32_t effect;       // passed on to the surface lookup, which ignores it
  uint16_t locatorType;
  uint8_t unknown_16[2];
  uint32_t kind;         // 0 dust, 1 bits, 2 both
  float chance;
  uint32_t scaled;       // the size scales with the avatar's scaled size
};

// The locator the breath emitter follows (g_actorBodyBreathLocator, 0x82C3AEE8; the avatar's emitters fill it the same
// way): in use, the avatar and the locator type.
struct actorBodyBreathLocator_s {
  uint32_t inUse;
  Ptr<avatar::avatarInst_s> avatar;
  uint16_t type;
  uint8_t unknown_0A[2];
};

static_assert(sizeof(actorBodyFloor_s) == 16 && sizeof(actorBodyHitWater_s) == 16 && sizeof(actorBodyHitDeflection_s) == 16);
static_assert(sizeof(actorBodyInput_s) == 144 && sizeof(actorBodyLookAt_s) == 24 && sizeof(actorBodyMoveAccelerationItem_s) == 8);
static_assert(sizeof(actorBodyMoveDeltaUnit_s) == 16 && sizeof(actorBodyMoveDelta_s) == 328 && sizeof(actorBodyRotation_s) == 92);
static_assert(sizeof(actorBodyStateTableEntry_s) == 384 && sizeof(actorBodySurface_s) == 16 && sizeof(actorBodyTimer_s) == 16);
static_assert(sizeof(actorStateNetSyncUpdateControlsParams_s) == 32 && offsetof(actorStateNetSyncUpdateParams_s, controls) == 12);
static_assert(sizeof(actorAnimEventHead_s) == 16 && offsetof(actorAnimEventName_s, useRotation) == 80 && offsetof(actorAnimEventKickedUp_s, scaled) == 32);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(actorBodyAnim_s) == 32 && sizeof(actorBodyFlag_s) == 24 && sizeof(actorBodyHitResult_s) == 92);
static_assert(sizeof(actorBodyHit_s) == 356 && offsetof(actorBodyHit_s, water) == 0x134 && offsetof(actorBodyHit_s, hitResolverDisabled) == 0x160);
static_assert(sizeof(actorBodyMove_s) == 100 && sizeof(actorBodyState_s) == 32);
static_assert(sizeof(actorBodyInst_s) == 1040 && offsetof(actorBodyInst_s, _hit) == 0xE4 && offsetof(actorBodyInst_s, _move) == 0x2F0);
static_assert(offsetof(actorBodyInst_s, _state) == 0x3B0 && offsetof(actorBodyInst_s, height) == 0x3F0);
static_assert(sizeof(actorMoveInst_s) == 112 && sizeof(actorMoveParams_s) == 192 && sizeof(actorStateInst_s) == 128 && sizeof(actorStateParams_s) == 200);
static_assert(sizeof(actorAnimEventMsg_s) == 20 && sizeof(actorBodyBreathLocator_s) == 12);
static_assert(sizeof(actorBodyParams_s) == 624 && offsetof(actorBodyParams_s, actor) == 0x250 && offsetof(actorBodyParams_s, breathEmitterAid) == 0x268);
#endif

}  // namespace detip::native::actor
