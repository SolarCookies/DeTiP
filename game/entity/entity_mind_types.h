#pragma once

// entity mind, native (stage 2): the entity mind classes (stage 1 game/entity/entity_mind and the offsets its files
// name): the basic pinata mind (class 71, an actor mind with no fields of its own), the animal mind built on it (class
// 69, 504 bytes on the guest) and the pad control mind (class 73, 408 bytes). Offsets come from
// entityMindPinataAnimalInst_Serialise and the serialisers of its parts; the pincam mind is in entity_pincam_types.h.
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments (from the start of the mind) and unknown_NN padding for what is not pinned yet. Each mind is whole: it
// starts with the actor mind (game/actor/actor_mind_types.h).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::astar {

struct aStarNodeList_s;  // the A* nodes a list holds (game/astar/astar_types.h)

}  // namespace detip::native::astar

namespace detip::native::imap {

struct imapInst_s;                    // an influence map (game/imap/imap_types.h)
struct imapCombineInfluenceWeight_s;  // one term of a weighted sum of maps

}  // namespace detip::native::imap

namespace detip::native::scene {

struct scenePinataFenceGatesUnit_s;  // a gate of the garden's fence (game/scene/scene_pinata_target_types.h)

}  // namespace detip::native::scene

namespace detip::native::entity {

// The entity mind classes' ids in the class table (objDefId_e).
inline constexpr int32_t kDefIdEntityMindPinataAnimal = 69;
inline constexpr int32_t kDefIdEntityMindPinataAnimalIMapCellFormat = 70;
inline constexpr int32_t kDefIdEntityMindPinataBasic = 71;
inline constexpr int32_t kDefIdEntityMindPincam = 72;
inline constexpr int32_t kDefIdEntityMindPadControl = 73;

// The basic pinata mind is an actor mind with its own table only (entityMindPinataBasicClassFuncInit, 8239BD28); it
// has the actor mind's size.
using entityMindPinataBasicInst_s = actor::actorMindInst_s;

// An avatar the animal's paths ignore for a tick (the blocks of its path ignore list; 8 bytes on the guest): the
// avatar, and how many times its nodes' extra cost was raised.
struct entityMindPinataAnimalPathIgnoreEntry_s {
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t extraCostCount;
};

// The animal mind's path ignore list (saved as an empty structure; 24 bytes): the avatars its paths may go through.
struct entityMindPinataAnimalPathIgnore_s {
  ds::dsList2_s list;                // +0x108 entityMindPinataAnimalPathIgnoreEntry_s blocks, on the box that owns the actor
  uint32_t treatIgnoredAsExtraCost;  // +0x11C the ignored avatars cost extra rather than nothing (also "break through")
};

struct entityMindPinataAnimalSfxDatabase_s;

// The animal mind's sound effects (saved as a sub structure; 12 bytes).
struct entityMindPinataAnimalSfx_s {
  Ptr<const entityMindPinataAnimalSfxDatabase_s> data;  // +0x128 an open asset's data
  int32_t numSounds;     // +0x12C
  float timer;           // +0x130
};

// entityMindPinataAnimalSfxDatabase_s: the animal's sound asset (entityMindPinataAnimalSfxDatabase_Serialise; 400
// bytes). A raw record of the sound asset: the native loader fills it from the installed json.
inline constexpr uint32_t kAnimalSfxCues = 3;
inline constexpr uint32_t kAnimalSfxCueSize = 128;

struct entityMindPinataAnimalSfxDatabase_s {
  float initialTimeMin;
  float initialTimeMax;
  float repeatTimeMin;
  float repeatTimeMax;
  char cues[kAnimalSfxCues][kAnimalSfxCueSize];
};

// The animal mind's eyesight (saved as a sub structure; 8 bytes).
struct entityMindPinataAnimalEyesight_s {
  float range;
  float rangeSqr;
};

struct entityMindPinataAnimalInst_s;

// entityMindPinataAnimalIMapAStarOverlay_s: the animal mind's A* overlay (52 bytes; entity_mind_pinata_animal_imap
// _astaroverlay): its influence map summed into a results map, and the A* nodes under the cells about a threshold,
// which its paths treat as costing extra.
struct entityMindPinataAnimalIMapAStarOverlay_s {
  Ptr<entityMindPinataAnimalInst_s> mindAnimal;        // +0x00 (mind +0x154)
  Ptr<imap::imapInst_s> overlayMap;                    // +0x04 the weighted sum, made by each calculate
  ds::dsList2_s extraCostCellList;                     // +0x08 imap::imapCoord_s blocks about the threshold
  Ptr<astar::aStarNodeList_s> extraCostNodeList;       // +0x1C (mind +0x170) the A* nodes under those cells
  float extraCostScale;                                // +0x20 (mind +0x174)
  Ptr<imap::imapCombineInfluenceWeight_s> influenceWeightArray;  // +0x24 combineParams, freed by the mind's destruct
  uint8_t influenceWeightArrayLength;                  // +0x28
  uint8_t unknown_29[3];                               // +0x29
  float threshold;                                     // +0x2C analysisParams
  uint32_t analysisFlags;                              // +0x30 analysisParams: imapAnalysisFindAboutThreshold's flags
};

// The animal mind's influence map settings (saved as a sub structure; 72 bytes). The serialiser saves the four
// settings only; the map's handle and the A* overlay are set up again on the scene insert.
struct entityMindPinataAnimalIMap_s {
  uint32_t mapHandle;                 // +0x140 the influence map's handle in the imap system, -1 for none (not saved)
  float aStarNodesPerCellSide;        // +0x144 16 times it is the map's cell side
  float propagationCutoffValue;       // +0x148
  float falloffFood;                  // +0x14C falloffConstants.food
  float falloffFriendFoe;             // +0x150 falloffConstants.friendFoe
  entityMindPinataAnimalIMapAStarOverlay_s aStarOverlay;  // +0x154
};

// A contact of the stuck test (the blocks of its persistent contact list; entity_mind_pinata_animal_stuck).
struct entityMindPinataAnimalStuckContact_s {
  int32_t status;
  Ptr<avatar::avatarInst_s> avatar;
  float validTimer;
  float decayTimer;
  uint32_t wasContactThisTick;
};

// entityMindPinataAnimalStuckInst_s: the animal mind's stuck test (entityMindPinataAnimalStuckInst_Serialise; 32
// bytes).
struct entityMindPinataAnimalStuckInst_s {
  int32_t mode;                               // +0x188
  float failTimer;                            // +0x18C
  Ptr<avatar::avatarInst_s> waitingForAvatar;  // +0x190
  ds::dsList2_s persistentContacts;           // +0x194 entityMindPinataAnimalStuckContact_s blocks
};

// The animal mind's trapped test (saved as a sub structure; 24 bytes). The node lists are made again on a read.
struct entityMindPinataAnimalTrapped_s {
  Ptr<astar::aStarNodeList_s> trapNodes;       // +0x1B0
  Ptr<astar::aStarNodeList_s> overcrowdNodes;  // +0x1B4
  uint32_t isOvercrowded;                      // +0x1B8
  uint8_t loadBalanceKey;                      // +0x1BC 1 to 127 (load balance context 1): the scene ticks the test runs on
  uint8_t unknown_1BD[3];                      // +0x1BD
  int32_t enabledRefCount;                     // +0x1C0 zero: the test is off
  int32_t trapCountDown;                       // +0x1C4
};

// entityMindPinataAnimalGateInst_s: a gate the animal uses (entityMindPinataAnimalGateInst_Serialise; 24 bytes), the
// blocks of its gate list.
struct entityMindPinataAnimalGateInst_s {
  Ptr<avatar::avatarInst_s> gate;  // the gate fence avatar
  int32_t state;
  uint32_t inUse;
  uint32_t isSub;
  float blockTimer;
  uint32_t blockKnown;
};

// The animal mind's gates (saved as a sub structure; 28 bytes).
struct entityMindPinataAnimalGates_s {
  ds::dsList2_s gateList;          // +0x1D4 entityMindPinataAnimalGateInst_s blocks
  uint32_t mustPushOpenScript;     // +0x1E8
  uint32_t mustPushCloseScript;    // +0x1EC
};

// entityMindPinataAnimalInst_s: the animal mind (504 bytes on the guest; entityMindPinataAnimal meGetSize, 82394670).
struct entityMindPinataAnimalInst_s {
  actor::actorMindInst_s mind;                      // +0x000 (264 bytes)
  entityMindPinataAnimalPathIgnore_s _pathIgnore;   // +0x108
  float alertDistanceMin;                           // +0x120
  float alertDistanceMax;                           // +0x124
  entityMindPinataAnimalSfx_s _sfx;                 // +0x128
  int32_t pickupOk;                                 // +0x134 pickup.ok
  entityMindPinataAnimalEyesight_s _eyesight;       // +0x138
  entityMindPinataAnimalIMap_s _imap;               // +0x140
  entityMindPinataAnimalStuckInst_s _stuck;         // +0x188
  uint32_t willCrossReluctantSurfaces;              // +0x1A8
  uint8_t previousSurface;                          // +0x1AC the surface type it was on
  uint8_t unknown_1AD[3];                           // +0x1AD
  entityMindPinataAnimalTrapped_s _trapped;         // +0x1B0
  Ptr<avatar::avatarInst_s> memoryHome;             // +0x1C8 the home the mind remembers
  Ptr<avatar::avatarInst_s> targetAvatar;           // +0x1CC
  uint8_t loadBalanceKey;                           // +0x1D0 1 to 127 (the scene's load balance context 17)
  uint8_t unknown_1D1[3];                           // +0x1D1
  entityMindPinataAnimalGates_s _gates;             // +0x1D4
  uint8_t unknown_1F0[8];                           // +0x1F0
};

// entityMindPinataAnimalParams_s: what an animal mind is made from (488 bytes on the guest;
// _entityMindPinataAnimalInstConstruct): the actor mind's parameters, the alert distances, the sound database's asset
// id name and the influence map settings.
struct entityMindPinataAnimalParams_s {
  actor::actorMindParams_s mind;      // +0x000 (336 bytes)
  float alertDistanceMin;             // +0x150
  float alertDistanceMax;             // +0x154
  char sfxDatabaseAid[actor::kAidTextSize];  // +0x158 an aid_ asset id, or none
  float aStarNodesPerCellSide;        // +0x1D8
  float propagationCutoffValue;       // +0x1DC
  float falloffFood;                  // +0x1E0
  float falloffFriendFoe;             // +0x1E4
};

// entityMindPadControlInst_s: the pad control mind (408 bytes on the guest; entityMindPadControl meGetSize,
// 8238F750). Its goal's state follows the actor mind; the fields the goals name are kept, the rest not pinned yet.
struct entityMindPadControlInst_s {
  actor::actorMindInst_s mind;  // +0x000 (264 bytes)
  uint8_t unknown_108[124];     // +0x108
  float unknown_184;            // +0x184 -0.3 once the interactive goal (39) is under way; nothing else names it
  float unknown_188;            // +0x188 1.5 likewise
  uint32_t unknown_18C;         // +0x18C cleared likewise
  uint32_t unknown_190;         // +0x190 cleared likewise
  uint8_t unknown_194[4];       // +0x194
};

// A mind as the entity mind it is.
inline entityMindPinataAnimalInst_s* EntityAnimalMindOf(actor::actorMindInst_s* mind) {
  return reinterpret_cast<entityMindPinataAnimalInst_s*>(mind);
}

inline const entityMindPinataAnimalInst_s* EntityAnimalMindOf(const actor::actorMindInst_s* mind) {
  return reinterpret_cast<const entityMindPinataAnimalInst_s*>(mind);
}

inline entityMindPadControlInst_s* EntityPadControlMindOf(actor::actorMindInst_s* mind) {
  return reinterpret_cast<entityMindPadControlInst_s*>(mind);
}

static_assert(sizeof(entityMindPinataAnimalSfxDatabase_s) == 400 && sizeof(entityMindPinataAnimalEyesight_s) == 8);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityMindPinataAnimalPathIgnore_s) == 24 && sizeof(entityMindPinataAnimalSfx_s) == 12 && sizeof(entityMindPinataAnimalIMap_s) == 72);
static_assert(sizeof(entityMindPinataAnimalIMapAStarOverlay_s) == 52 && offsetof(entityMindPinataAnimalIMapAStarOverlay_s, extraCostNodeList) == 0x1C && offsetof(entityMindPinataAnimalIMapAStarOverlay_s, analysisFlags) == 0x30);
static_assert(offsetof(entityMindPinataAnimalParams_s, sfxDatabaseAid) == 0x158 && offsetof(entityMindPinataAnimalParams_s, aStarNodesPerCellSide) == 0x1D8);
static_assert(sizeof(entityMindPinataAnimalStuckContact_s) == 20 && sizeof(entityMindPinataAnimalStuckInst_s) == 32 && sizeof(entityMindPinataAnimalTrapped_s) == 24);
static_assert(sizeof(entityMindPinataAnimalGateInst_s) == 24 && sizeof(entityMindPinataAnimalGates_s) == 28);
static_assert(sizeof(entityMindPinataAnimalInst_s) == 504 && offsetof(entityMindPinataAnimalInst_s, _imap) == 0x140 && offsetof(entityMindPinataAnimalInst_s, _stuck) == 0x188);
static_assert(offsetof(entityMindPinataAnimalInst_s, _trapped) == 0x1B0 && offsetof(entityMindPinataAnimalInst_s, loadBalanceKey) == 0x1D0 && offsetof(entityMindPinataAnimalInst_s, _gates) == 0x1D4);
static_assert(sizeof(entityMindPinataAnimalParams_s) == 488);
static_assert(sizeof(entityMindPadControlInst_s) == 408 && offsetof(entityMindPadControlInst_s, unknown_184) == 0x184);
#endif

}  // namespace detip::native::entity
