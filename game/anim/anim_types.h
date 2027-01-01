#pragma once

// anim, native (stage 2): the structures of the game's animation layer (stage 1 game/anim/anim_types.h) on host
// data: controllers, mixers, events, joint maps, poses and tables.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr and every
// callback field an Fn handle (native_ptr.h), so in 32 bit pointer mode the sizes and offsets are the guest's (checked
// below). The game's opaque animState_s is the anim library's animState (the guest's outputBuffer and blendShapes are
// its skeleton's pose and blend shape buffers), so it is that struct here.
//
// The event type table is compiled in constant data, not a guest structure the game builds: it is never in the native
// arena and no Ptr points at it, so its names stay host strings.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/ds/ds_types.h"
#include "lib/anim/anim_types.h"
#include "core/native_ptr.h"

namespace detip::native::avatar {

struct avatarInst_s;  // the avatar the mixer balances its rebuilds for

}  // namespace detip::native::avatar

namespace detip::native::anim {

struct animPose_s;
struct animTableEntry_s;

// animState: the R1Engine's playback state, as the game sees it.
using animState_s = animState;

// animCtrlState_s: one animation playing: its asset and the anim library's state.
struct animCtrlState_s {
  uint8_t animAid[8];  // assetId_s
  animState_s header;
};

// animSwitch_s: which switch each custom channel drives.
struct animSwitch_s {
  int32_t channelToSwitchId[16];
  uint32_t enabled;
};

// animCtrl_s: an animation controller, an animation and the one it tweens from.
struct animCtrl_s {
  animCtrlState_s state;
  animCtrlState_s tweenState;
  uint8_t unknown_200[4];
  animSwitch_s anSwitch;
  Ptr<animPose_s> currentPoseBuffer;  // the model pose the matrices were last built into
  Ptr<uint8_t> cacheWorkspace;        // freed with the controller
  uint32_t cacheWorkspaceSize;
  float lastCycle;                // the position the last update ended at
  float tweenTime;                // left of the tween from tweenState
  float tweenDuration;
  float updateSecs;               // the last update's step, 0 while paused
  uint32_t updateCount;
  float updateTime;
  uint32_t pausedTicks;
  uint8_t validOutput;            // the state has been decompressed
  uint8_t paused;
  uint8_t unknown_272[6];
};

// animEvent_Common_Structure_s: the head of every event of an event table; the events are the records of the anim
// events asset (anim_event_types.h), one after another up to one of type 0. On the console each was as long as its
// type's entry in the event type table says.
struct animEvent_Common_Structure_s {
  float cycle;
  float cycleEnd;
  uint16_t eventId;
  uint16_t flags;
};

// One entry of the event type table, by event id. Stage 1 leaves the first word unknown; the table (0x82BF61D0)
// shows it is the type's name. Host constant data (see the top), so its name is a host pointer.
struct animEventType_s {
  const char* name;
  uint32_t flags;  // or'ed with the event's own flags; only ids below kAnimEventTypes have them
  uint32_t size;   // the event's size, the step to the next one
};

inline constexpr uint32_t kAnimEventTypes = 99;
inline constexpr uint16_t kAnimEventAnimation = 61;  // the event animEventIsAnimationEventPresent looks for

// animEvent flags (the event's own or its type's).
inline constexpr uint32_t kAnimEventFlagCycle = 0x1;  // checked when its cycle is passed
inline constexpr uint32_t kAnimEventFlagRange = 0x4;  // checked while the position is inside cycle..cycleEnd

// A mixer's event callbacks: (event, owner, position, userData, reason) for each event a stream passes, and (event,
// owner, position, userData) for each event a flush passes.
using animEventCallback = void (*)(const animEvent_Common_Structure_s* event, uint32_t owner, float position, void* userData, uint32_t reason);
using animFlushCallback = void (*)(const animEvent_Common_Structure_s* event, uint32_t owner, float position, void* userData);

// animJointMap_s (animJointMapCallbacks_s): three lists in step, one entry per mapped joint, sorted by joint index and
// ended by 0xFFFF.
struct animJointMap_s {
  Ptr<ds::dsList_s> indices;    // of uint16_t joint indices
  Ptr<ds::dsList_s> callbacks;  // of callbacks (skeleton::skeletonJointCallbackHandle)
  Ptr<ds::dsList_s> userdata;   // of their user data
};

// animJointTweak_s, the part animJointTweakRelease reads.
struct animJointTweak_s {
  Ptr<animJointMap_s> jointMap;
  uint32_t maskTransform;  // bit 0 while the tweak is mapped
  uint32_t idJoint;        // the low 16 bits are the joint index
};

// animMixerStreamUnit_s: one stream of a mixer.
struct animMixerStreamUnit_s {
  Ptr<animCtrl_s> anCtrl;
  Ptr<animEvent_Common_Structure_s> events;  // the event table, or null
  uint32_t eventsShared;                     // the table is the caller's; 0 when the stream opened it from an aid
  uint32_t terminateMode;                    // animMixerStreamTerminateMode_e
  uint32_t blendMode;                        // animMixerStreamBlendMode_e
  float blendValue;                          // the fade's progress, 0..1
  int32_t fadeDir;                           // 0 none, 1 in, 2 out, 3 out and free at 0
  float fadeTime;
  float blendInfluence;
  Ptr<const animTableEntry_s> dataPtr;
};

// animMixerStreamBlendMode_e.
inline constexpr uint32_t kBlendModeBlend = 32;
inline constexpr uint32_t kBlendModeConcat = 33;
inline constexpr uint32_t kBlendModeOverlayAnimated = 34;

// animMixerStreamTerminateMode_e: the value meUpdateStream fades a finished stream out for.
inline constexpr uint32_t kTerminateFadeOutAtEnd = 65;

// animMixer_s: animation streams blended into one final state, followed in the same allocation by its stream units.
struct animMixer_s {
  Fn<animEventCallback> eventCallback;          // called for each event a stream passes
  Fn<animFlushCallback> flushCallback;          // called for each event a flush passes
  Ptr<void> eventUserData;
  animState_s finalState;
  skeleton::skeletonMoveData moveData;
  Ptr<animState_s> finalStatePtr;               // finalState, or the only stream's state
  Ptr<skeleton::skeletonMoveData> moveDataPtr;  // moveData, or the only stream's
  Ptr<animMixerStreamUnit_s> streamUnits;       // [numStreams], just past the mixer
  uint32_t dirty;
  uint32_t noBuild;                          // the last update did not blend, so there is nothing to build
  uint32_t remapBlendShapes;
  uint16_t numStreams;
  uint16_t finalStateBufferJoints;
  uint16_t finalStateBufferBlendShapes;
  uint8_t unknown_14E[2];
  float blendThreshold;                      // the cycle change below which a blend is skipped
  float progressThreshold;                   // blendThreshold as a share of the shortest stream
  float accumulativeCycleDelta;              // the cycle change since the last blend
  uint32_t blendThresholdIsDirty;
  uint32_t updateCount;
  uint32_t updateSincePausedCount;
  uint32_t pausedCount;                      // set while every stream is paused or at its end
  uint32_t checkLoadBalance;                 // loadBalance
  uint8_t checkLoadBalanceKey;               // loadBalance: the frame slot (of 64) the mixer rebuilds on
  uint8_t unknown_171[3];
  Ptr<avatar::avatarInst_s> checkLoadBalanceOwner;  // loadBalance
};

// animPose_s: a model pose, its joint matrices following the header.
struct animPose_s {
  uint16_t numExtendedJoints;
  uint16_t numJoints;
  uint32_t valid;
  uint32_t noMtxBuffer;  // the pose has no matrices
  uint8_t unknown_0C[4];
};
static_assert(sizeof(animPose_s) == 0x10);

// animTableEntry_s: one animation of an anim table, at run time.
struct animTableEntry_s {
  char label[64];
  uint8_t animName[8];        // assetId_s
  uint8_t eventTableName[8];  // assetId_s
  float animDuration;
  float cycleStart;
  float tweenTime;
  float fadeTime;
  int8_t playMode;
  int8_t terminateMode;
  int8_t blendMode;
  int8_t stream;
  uint8_t unknown_64[4];
};
static_assert(sizeof(animTableEntry_s) == 0x68);

// animTableAlias_s.
struct animTableAlias_s {
  char label[64];
  char aliasedTo[64];
};

// animTable_s: a runtime table (built from an anim table asset by meBuildTable): its entries and aliases, sorted by
// label.
struct animTable_s {
  int32_t numEntries;
  Ptr<animTableEntry_s> entries;
  int32_t numAliases;
  Ptr<animTableAlias_s> aliases;
};

// An anim table asset (aid_animtable_<name>), the data assetManOpen gives for it: the beta PDB's animTable_s and
// animTableEntry_s, which the retail asset still has (its runtime tables took the names, with 8 byte aids). Built by
// the animtable loader (assets/loaders/animtable.cpp) from content/animtable/<name>.json, written by the
// installer's animtable converter (docs/native_install.md 10.4): the json's "entries" and "aliases" in order, each
// member by its name. The entries are sorted by label, as the asset has them.

// animTableAssetEntry_s: the beta's animTableEntry_s, an entry naming its animation and event table by text (an aid's
// name, or a template the species fills in: "aid_anim_pinata_actor_animal_%s_charge").
struct animTableAssetEntry_s {
  char label[64];
  char animName[128];        // assetId_s
  char eventTableName[128];  // assetId_s
  float animDuration;
  float cycleStart;
  float tweenTime;
  float fadeTime;
  int8_t playMode;
  int8_t terminateMode;
  int8_t blendMode;
  int8_t stream;
};

// animTableAsset_s: the beta's animTable_s, its entries and aliases (no retail table has an alias).
struct animTableAsset_s {
  std::vector<animTableAssetEntry_s> entries;
  std::vector<animTableAlias_s> aliases;
};

// animMixerStreamParams_s, the fields the game sets and animMixerStartStream reads.
struct animMixerStreamParams_s {
  uint8_t eventTableAid[8];               // assetId_s
  float duration;                         // negative to play backwards
  float influence;                        // -10 for the blend mode's default
  uint32_t blendMode;
  float fadeTime;
  float startCycle;                       // -1 keeps the position, -2 is random
  uint32_t playMode;
  uint32_t terminateMode;
  float tweenTime;
  Ptr<const animBase> anim;               // an animation of the caller's own to play instead of an asset, or null
  Ptr<animEvent_Common_Structure_s> events;  // an event table of the caller's, or null
  Ptr<const animTableEntry_s> dataPtr;
};

// The blend shape buffer animBlendShapeAlloc makes for n shapes: three arrays of n entries in one allocation, as on the
// guest (three arrays of n words there, and in 32 bit pointer mode here): the pointers the anim library writes each
// weight through (what a skeleton's blendShapeBuffer points at), the weights themselves (where those pointers point),
// and the model weights each one is copied to (null for a shape the model does not have).
struct animBlendShapeBuffer_s {
  Ptr<float>* weightPtrs;
  float* weights;
  Ptr<float>* modelWeights;
};

// The bytes of the weight pointer array and of the weights array of a buffer for n shapes (the model weights follow
// the weights, the pointer arrays' alignment kept).
constexpr uint32_t BlendShapePtrBytes(uint32_t n) {
  return n * static_cast<uint32_t>(sizeof(Ptr<float>));
}

constexpr uint32_t BlendShapeWeightBytes(uint32_t n) {
  const uint32_t align = static_cast<uint32_t>(alignof(Ptr<float>));
  return (n * static_cast<uint32_t>(sizeof(float)) + align - 1) / align * align;
}

// The bytes of a whole buffer for n shapes: 12 per shape in 32 bit pointer mode, as on the guest.
constexpr uint32_t BlendShapeBufferBytes(uint32_t n) {
  return BlendShapePtrBytes(n) * 2 + BlendShapeWeightBytes(n);
}

// The three arrays of the buffer for n shapes that starts at buffer.
inline animBlendShapeBuffer_s BlendShapeArrays(Ptr<float>* buffer, uint32_t n) {
  uint8_t* const bytes = reinterpret_cast<uint8_t*>(buffer);
  return {buffer, reinterpret_cast<float*>(bytes + BlendShapePtrBytes(n)), reinterpret_cast<Ptr<float>*>(bytes + BlendShapePtrBytes(n) + BlendShapeWeightBytes(n))};
}

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 game/anim/anim_types.h).
static_assert(sizeof(animState_s) == 0xF8 && sizeof(animCtrlState_s) == 0x100 && sizeof(animSwitch_s) == 0x44 && sizeof(animCtrl_s) == 0x278);
static_assert(sizeof(animEvent_Common_Structure_s) == 0x0C && sizeof(animJointMap_s) == 0x0C && sizeof(animJointTweak_s) == 0x0C);
static_assert(sizeof(animMixerStreamUnit_s) == 0x28 && sizeof(animMixer_s) == 0x178 && offsetof(animMixer_s, streamUnits) == 0x138);
static_assert(sizeof(animTableAlias_s) == 0x80 && sizeof(animTable_s) == 0x10 && sizeof(animMixerStreamParams_s) == 0x34);
static_assert(offsetof(animCtrl_s, currentPoseBuffer) == 0x248 && offsetof(animMixerStreamParams_s, events) == 0x2C);
static_assert(BlendShapeBufferBytes(1) == 12);
#endif

}  // namespace detip::native::anim
