#pragma once

// entity_scenecontrol_pinata_mate, native: the pinata mate scene controller's structures (the romance of two animals:
// the flirt, the walk into a home, the mini game and the cut scene), the matings a client keeps for the mini games the
// host started (stage 1 entity_scenecontrol_pinata_mate.h) and the messages the controller answers. Field names come
// from entitySceneControlPinataMateInst_Serialise; the rest are proposed from what stage 1 does with them.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::support {

struct supportPinataStage_s;  // the stage between two actors (stage 1 game/support, 136 bytes)

}  // namespace detip::native::support

namespace detip::native::entity::scenecontrol {

// The controller's modes (entitySceneControlPinataMate_meSetMode's argument), as meInstTick runs them.
inline constexpr uint32_t kMateModeFlirtCam = 0;
inline constexpr uint32_t kMateModeFailed = 9;
inline constexpr uint32_t kMateModeWalkIn = 10;
inline constexpr uint32_t kMateModeMinigame = 14;
inline constexpr uint32_t kMateModeAlert = 16;
inline constexpr uint32_t kMateModeComeOut = 17;
inline constexpr uint32_t kMateModeRestored = 19;
inline constexpr uint32_t kMateModeRemoved = 23;

// The bytes of a stage actor slot (the avatar first).
inline constexpr uint32_t kMateStageSlotBytes = 36;

// _wildcard: the wildcard egg chances of the romance (16 bytes).
struct entitySceneControlPinataMateWildcard_s {
  uint32_t isOpportunityFromMinigame;
  float probabilityOpportunityFromMinigame;
  float probabilityBothParentsWildcards;
  int32_t ownersFixedWildcardId;  // set when the host has no romance of the species yet
};

// _mmg: the mate mini game (8 bytes): its script's asset id.
struct entitySceneControlPinataMateMmg_s {
  uint8_t scriptAid[obj::kAidSize];
};

// entitySceneControlPinataMateInst_s: the mate controller (336 bytes on the guest).
struct entitySceneControlPinataMateInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<support::supportPinataStage_s> stage;         // +0xA0 the two actor slots
  int32_t unknown_A4;                               // +0xA4 -1 once made; a read sets it to -1 again
  int32_t unknown_A8;                               // +0xA8 likewise
  Ptr<void> zedLocator[2];                          // +0xAC
  int32_t walkStates[2];                            // +0xB4 how far each actor got leaving or entering the home
  uint32_t hasStartedSomethingElse[2];              // +0xBC each actor let go already
  float timeOutTime;                                // +0xC4 the walk in's give up timer
  float alertTime;                                  // +0xC8 the trouble alert's timer
  float postMateWaitTime;                           // +0xCC
  uint32_t mode;                                    // +0xD0 kMateMode*
  int32_t homeTag;                                  // +0xD4
  int32_t speciesTag;                               // +0xD8 the first actor's tag
  int32_t disappointId;                             // +0xDC
  uint32_t exclusion;                               // +0xE0
  float preFlirtDelayTimer;                         // +0xE4 the first flirt's timer
  float flirtDelayTimer;                            // +0xE8 the second flirt's timer
  ds::dsList2_s houseBusyList;                      // +0xEC of Ptr<avatar::avatarInst_s>
  Ptr<avatar::avatarInst_s> mateHouse;              // +0x100 the home the two mate in
  float waitTimer;                                  // +0x104 the cuddle timer
  float mateLeaveTimer;                             // +0x108
  int32_t eggDeliveryRef;                           // +0x10C the romance's cut scene
  uint32_t alertHandle;                             // +0x110 an xui scene handle, -1 for none
  uint32_t flirtCamHandle;                          // +0x114 the flirt's fight camera, -1 for none
  uint8_t owner;                                    // +0x118 the session key of the box the romance is for
  uint8_t unknown_119[3];
  uint32_t unknown_11C;                             // +0x11C cleared when made
  uint8_t interruptReason;                          // +0x120
  uint8_t unknown_121[3];
  uint32_t cursorHijacked;                          // +0x124 the garden cursor was hijacked for the flirt cam
  uint32_t mateTunePlaying;                         // +0x128
  entitySceneControlPinataMateWildcard_s _wildcard; // +0x12C
  uint8_t unknown_13C[4];
  entitySceneControlPinataMateMmg_s _mmg;           // +0x140
  uint8_t unknown_148[8];
};

// entitySceneControlPinataMateParams_s: what a mate controller is made from (272 bytes on the guest).
struct entitySceneControlPinataMateParams_s {
  scene::sceneControlObjParams_s base;
  float timeOutTime;                                  // +0xD0
  float alertTime;                                    // +0xD4
  float postMateWaitTime;                             // +0xD8
  float probabilityOpportunityFromMinigame;           // +0xDC
  float probabilityBothParentsWildcards;              // +0xE0
  uint8_t unknown_E4[4];
  uint8_t scriptAid[obj::kAidSize];                   // +0xE8 the generic mini game script
  uint8_t scriptAidArctic[obj::kAidSize];             // +0xF0 for the "zz1" species
  uint8_t scriptAidDesert[obj::kAidSize];             // +0xF8 for the "zz2" species
  Ptr<avatar::avatarInst_s> actors[2];                // +0x100
  uint8_t owner;                                      // +0x108 the box key
  uint8_t unknown_109[7];
};

// entitySceneControlPinataMating_s: a mating a client keeps for a mini game the host started (40 bytes, a block of
// the garden's matings list).
struct entitySceneControlPinataMating_s {
  obj::gameIdComplete_s controller;  // +0 the mate controller's game id
  obj::gameIdComplete_s first;       // +6 the first actor's
  obj::gameIdComplete_s second;      // +12 the second actor's
  uint8_t unknown_12[2];
  int32_t load;                      // +20 -1 once the cut scene alert came; the house interior's load points at it
  uint32_t pending;                  // +24 the mini game waits to be launched here
  uint8_t unknown_1C[4];
  uint8_t scriptAid[obj::kAidSize];  // +32 the mini game script's asset id
};

// The messages the mate controller answers (objMsg_e, retail numbering) and their payloads.
inline constexpr uint32_t kMateMsgBoxLeft = 128;
inline constexpr uint32_t kMateMsgAvatarReplaced = 159;
inline constexpr uint32_t kMateMsgAvatarRemoved = 160;
inline constexpr uint32_t kMateMsgSceneBegin = 163;
inline constexpr uint32_t kMateMsgSceneEnd = 167;
inline constexpr uint32_t kMateMsgMinigameWon = 169;
inline constexpr uint32_t kMateMsgMinigameFailed = 171;
inline constexpr uint32_t kMateMsgRestored = 173;
inline constexpr uint32_t kMateMsgAvatarRemoved316 = 316;
inline constexpr uint32_t kMateMsgAvatarRemoved317 = 317;
inline constexpr uint32_t kMateMsgAvatarRemoved321 = 321;
inline constexpr uint32_t kMateMsgIsInRomance = 534;
inline constexpr uint32_t kMateMsgGetHome = 536;
inline constexpr uint32_t kMateMsgIsHomeInRomance = 643;
inline constexpr uint32_t kMateMsgGetBoxKey = 685;
inline constexpr uint32_t kMateMsgRestore707 = 707;
inline constexpr uint32_t kMateMsgRestore708 = 708;
inline constexpr uint32_t kMateMsgNetResult = 715;

// 128: a box left.
struct entitySceneControlPinataMateMsgBox_s {
  obj::objMsg_s header;
  uint8_t key;    // +4
  uint8_t clear;  // +5
};

// 159: an avatar replaced by another.
struct entitySceneControlPinataMateMsgReplaced_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> oldAvatar;
  Ptr<avatar::avatarInst_s> newAvatar;
};

// 160, 316, 317, 321 (an avatar removed) and 536 (the home asked for): an avatar.
struct entitySceneControlPinataMateMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

// 534 and 643: whether an avatar is in the romance, answered in `answer`.
struct entitySceneControlPinataMateMsgQuery_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t answer;
};

// 685: the box key asked for.
struct entitySceneControlPinataMateMsgBoxKey_s {
  obj::objMsg_s header;
  uint8_t key;
};

// 169 (the mini game won) and 715 (the result from the net).
struct entitySceneControlPinataMateMsgResult_s {
  obj::objMsg_s header;
  uint32_t success;
  uint32_t a;
  uint32_t b;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataMateInst_s) == 336 && offsetof(entitySceneControlPinataMateInst_s, stage) == 0xA0 && offsetof(entitySceneControlPinataMateInst_s, walkStates) == 180);
static_assert(offsetof(entitySceneControlPinataMateInst_s, mode) == 208 && offsetof(entitySceneControlPinataMateInst_s, houseBusyList) == 236 && offsetof(entitySceneControlPinataMateInst_s, mateHouse) == 256);
static_assert(offsetof(entitySceneControlPinataMateInst_s, owner) == 280 && offsetof(entitySceneControlPinataMateInst_s, cursorHijacked) == 292 && offsetof(entitySceneControlPinataMateInst_s, _wildcard) == 300 && offsetof(entitySceneControlPinataMateInst_s, _mmg) == 320);
static_assert(sizeof(entitySceneControlPinataMateParams_s) == 272 && offsetof(entitySceneControlPinataMateParams_s, scriptAid) == 232 && offsetof(entitySceneControlPinataMateParams_s, actors) == 256 && offsetof(entitySceneControlPinataMateParams_s, owner) == 264);
#endif
static_assert(sizeof(entitySceneControlPinataMating_s) == 40 && offsetof(entitySceneControlPinataMating_s, load) == 20 && offsetof(entitySceneControlPinataMating_s, scriptAid) == 32);

}  // namespace detip::native::entity::scenecontrol
