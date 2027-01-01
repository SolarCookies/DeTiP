#pragma once

// entity_avatar_pinata_trap, native (stage 2): the structures of the traps and of the toys whose code stage 1 keeps in
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap.cpp (which reaches them by offset).
//
// A trap is 3792 bytes on the guest (the camera target's getSize, 8231FB10, which its table shares), its parameters
// 616: a pinata avatar, then the trap's own part (entityAvatarPinataTrapInst_s, guest +0xEC0 on, TrapOf). A toy is
// 4352 bytes, its parameters 872 (entityAvatarPinataToy_meGetSize, 82374C08): a pinata avatar, then the toy's part
// (entityAvatarPinataToyInst_s, ToyOf) and its own parameters. The toy's train, pod and prop functions are in stage 1
// entity_avatar_pinata_sweet.cpp, which reads the same part; when the sweet's folder goes native the two layouts become
// one header.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments, unknown_NN padding for what is not pinned yet; the names are the ones the serialisers save the fields
// under. The sizes and offsets are checked against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/support/support_pinata_avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::traps {

// trapsManagerTrap_s (stage 1 game/traps_manager.cpp, trapData_Serialise; 84 bytes): a trap of the traps manager's list,
// by the names its serialiser gives the fields. Laid out here while the traps manager has no native version.
struct trapsManagerTrap_s {
  int32_t trapTag;                      // +0x00
  Ptr<avatar::avatarInst_s> avatar;     // +0x04 the trap's avatar
  uint32_t trapTriggered;               // +0x08
  Ptr<avatar::avatarInst_s> crate;      // +0x0C the crate a release makes
  int32_t sceneId;                      // +0x10
  ml::mlVec pos;                        // +0x14
  ml::mlRot_s rot;                      // +0x20
  int32_t baitTag;                      // +0x2C 1 for none
  Ptr<avatar::avatarInst_s> bait;       // +0x30
  float baitLife;                       // +0x34
  int32_t animalTag;                    // +0x38 1 for none
  Ptr<avatar::avatarInst_s> animal;     // +0x3C the animal walking in
  uint32_t animalTrapped;               // +0x40
  uint32_t animalEscape;                // +0x44
  float expiryTimer;                    // +0x48
  uint32_t autoTick;                    // +0x4C an automatic trap, left by its garden
  uint32_t expiryProcessed;             // +0x50
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(trapsManagerTrap_s) == 84 && offsetof(trapsManagerTrap_s, pos) == 20 && offsetof(trapsManagerTrap_s, animal) == 60);
#endif

}  // namespace detip::native::traps

namespace detip::native::entity {

// The trap's modes (entityAvatarPinataTrapInst_s.mode).
inline constexpr int32_t kTrapModeNew = 1;
inline constexpr int32_t kTrapModeSet = 2;
inline constexpr int32_t kTrapModeBaited = 3;
inline constexpr int32_t kTrapModeClosing = 4;
inline constexpr int32_t kTrapModeCaught = 5;
inline constexpr int32_t kTrapModeEscaped = 6;
inline constexpr int32_t kTrapModeCollected = 7;

// entityAvatarPinataTrapInst_s: the trap's own fields, guest +0xEC0 to +0xED0.
struct entityAvatarPinataTrapInst_s {
  int32_t mode;            // +0xEC0
  float timer;             // +0xEC4
  uint32_t animalTrapped;  // +0xEC8 the catch of the trap's last baiting
  uint8_t unknown_ECC[4];  // +0xECC
};

inline entityAvatarPinataTrapInst_s* TrapOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataTrapInst_s>(avatar);
}

// entityAvatarPinataToyTrain_s (entityAvatarPinataToyTrain_Serialise, 82374808: 68 bytes): a toy train's part, held in
// the toy (guest +0xED0, its train pointer pointing there): the paving it is on (not saved), its track cell, its modes
// (trackmode is also the toy's user state every kind keeps at this place), the train found next to it, where it
// started, its speed scale and speed, its turn, the sweet it drops and the tracks its percher has passed.
struct entityAvatarPinataToyTrain_s {
  Ptr<avatar::avatarInst_s> paving;              // +0x00 not saved
  int32_t trackX;                                // +0x04
  int32_t trackZ;                                // +0x08
  int32_t oldtrainmode;                          // +0x0C
  int32_t trainmode;                             // +0x10
  int32_t trackmode;                             // +0x14 0 stopped, 1 moving, 2 and 3 turning right and left, 4 spinning, 5 parked
  Ptr<avatar::avatarInst_s> interactToy;         // +0x18 the train last found next to it
  ml::mlVec storedPrevWp;                        // +0x1C the point its volumes are measured from
  float trainSpeed;                              // +0x28 the speed scale its anims cycle by
  float targetSpeed;                             // +0x2C
  uint32_t nextTurnRight;                        // +0x30
  uint32_t createSweet;                          // +0x34 a sweet is due once the timer runs out
  float sweetCreateTimer;                        // +0x38
  uint8_t unknown_3C[4];                         // +0x3C
  uint8_t numTracksPercherHasPassed;             // +0x40 also the turns a reacting toy has counted
  uint8_t unknown_41[3];                         // +0x41
};

// A sounding toy's pod (kind 1, at the same place): the animal using it, its flag and its sound (a cue handle).
struct entityAvatarPinataToyPod_s {
  Ptr<avatar::avatarInst_s> user;  // +0x00 set by the animal's use toy pod strategy, cleared when it goes
  uint32_t flag;           // +0x04
  uint32_t sound;          // +0x08
};

// An animated toy's prop (kind 2, at the same place): its anim state (1 and 3 wait for their anim to end).
struct entityAvatarPinataToyProp_s {
  int32_t animState;       // +0x00
};

// The part a toy's kind keeps at guest +0xED0.
union entityAvatarPinataToyData_u {
  entityAvatarPinataToyTrain_s train;
  entityAvatarPinataToyPod_s pod;
  entityAvatarPinataToyProp_s prop;
};

// entityAvatarPinataToyInst_s: the toy's own fields, guest +0xEC0 to +0x1100.
struct entityAvatarPinataToyInst_s {
  int32_t mode;                                        // +0xEC0
  Ptr<entityAvatarPinataToyTrain_s> train;             // +0xEC4 "serialiseTrain"
  Ptr<entityAvatarPinataToyPod_s> pod;                 // +0xEC8 "serialisePod"
  Ptr<entityAvatarPinataToyProp_s> prop;               // +0xECC "serialiseProp"
  entityAvatarPinataToyData_u data;                    // +0xED0
  uint8_t worldFlag;                                   // +0xF14 compared with bit 0 of the scene's tick count
  uint8_t unknown_F15[3];                              // +0xF15
  support::supportPinataAvatarSquashScaleEffect_s squashEffect;  // +0xF18 "squashEffect"
  float timer;                                         // +0x10FC
};

// The characters of an asset name in the toy's params.
inline constexpr uint32_t kToyAssetNameSize = 128;

// The toy's own parameters (guest +0x268 to +0x368): its squash and wobble effects' assets by name (as the bud's).
struct entityAvatarPinataToyParams_s {
  char squashAsset[kToyAssetNameSize];  // +0x268 an aid_ asset name
  char wobbleAsset[kToyAssetNameSize];  // +0x2E8 an aid_ asset name, which no reader reads
};

inline entityAvatarPinataToyInst_s* ToyOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataToyInst_s>(avatar);
}

inline const entityAvatarPinataToyInst_s* ToyOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataToyInst_s>(avatar);
}

// The toy's kinds (its stats' kind): kept in the toys' list (a train), playing a sound (a pod), animated (a prop).
inline constexpr int32_t kToyKindTrain = 0;
inline constexpr int32_t kToyKindPod = 1;
inline constexpr int32_t kToyKindProp = 2;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataTrapInst_s) == 3792 - 0xEC0);
static_assert(sizeof(entityAvatarPinataToyTrain_s) == 68 && offsetof(entityAvatarPinataToyTrain_s, interactToy) == 0x18 && offsetof(entityAvatarPinataToyTrain_s, numTracksPercherHasPassed) == 0x40);
static_assert(sizeof(entityAvatarPinataToyInst_s) == 4352 - 0xEC0 && sizeof(entityAvatarPinataToyParams_s) == 872 - 0x268);
static_assert(offsetof(entityAvatarPinataToyInst_s, data) == 3792 - 0xEC0 && offsetof(entityAvatarPinataToyInst_s, worldFlag) == 3860 - 0xEC0);
static_assert(offsetof(entityAvatarPinataToyInst_s, squashEffect) == 3864 - 0xEC0 && offsetof(entityAvatarPinataToyInst_s, timer) == 4348 - 0xEC0);
#endif

}  // namespace detip::native::entity
