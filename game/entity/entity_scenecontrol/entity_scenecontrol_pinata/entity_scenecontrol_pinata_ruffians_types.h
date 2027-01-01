#pragma once

// entity_scenecontrol_pinata_ruffians, native: the pinata ruffians scene controller's structures. The controller keeps
// the ruffians that visit the garden (a linked list of nodes), the ones waiting to come (another), the helpers they
// trap and the appear table; the garden keeps a small workspace pointing back at the controller, with the runtime the
// garden saves. Names follow the stage 1 serialisers and the beta's types; the struct names of the workspace and the
// node are the ones the native actor module's pending header already uses for them.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::entity {

struct entitySceneControlPinataRuffiansInst_s;

// The ruffian tags the controller keeps settings for, in the order of its per tag tables: 391, 392, 390, 393 and
// Professor Pester (403).
inline constexpr uint32_t kRuffianTagSlots = 5;

// The hit counts the shovel chances cover (1 to 6).
inline constexpr uint32_t kRuffianHitCounts = 6;

// The ruffian minion numbers the activity chances cover (1 to 4).
inline constexpr uint32_t kRuffianMinionNumbers = 4;

// entitySceneControlPinataRuffiansInstRuntime_s: what the garden saves of the ruffians (24 bytes in retail, as its
// serialiser gives it; the beta's had 28).
struct entitySceneControlPinataRuffiansInstRuntime_s {
  float daysTilNextPossibleRuffianMinionVisit;  // +0x00 the random visits' countdown
  int32_t currentBestRuffian;                   // +0x04 supportPinataTag_e of the best ruffian that came, 1 for none
  uint32_t hasJustLoaded;                       // +0x08
  uint32_t professorIsActive;                   // +0x0C Professor Pester is in the garden
  uint32_t waitingForCutscene;                  // +0x10 a first appear line plays
  uint32_t cutsceneHandle;                      // +0x14 its game event (an alert), cleared by a read
};

// entitySceneControlPinataRuffiansWorkspace_s in the beta: the garden's ruffians (+19368 of the garden, 28 bytes in
// retail): the controller and the runtime.
struct entitySceneControlPinataRuffianLists_s {
  Ptr<entitySceneControlPinataRuffiansInst_s> ruffiansControllerInst;  // +0x00
  entitySceneControlPinataRuffiansInstRuntime_s runtime;               // +0x04
};

// entitySceneControlPinataRuffiansTrampleAvatar_s: an avatar a ruffian trampled (the 12 byte blocks of a node's
// trampled list).
struct entitySceneControlPinataRuffiansTrampleAvatar_s {
  Ptr<avatar::avatarInst_s> avatar;
  float expireTimer;
  uint32_t hasAttemptedSmash;
};

// A ruffian's kind (its node's type).
inline constexpr int32_t kRuffianKindRandom = 1;        // a random visitor
inline constexpr int32_t kRuffianKindFreeingHelper = 2; // comes to free a trapped helper
inline constexpr int32_t kRuffianKindFirstAppear = 3;   // the first visit of a ruffian

// entitySceneControlPinataRuffiansNode_s in the beta: a ruffian of the lists (116 bytes,
// entitySceneControlPinataRuffiansNode_Serialise). Its listNode links it into the controller's list.
struct entitySceneControlPinataRuffianNode_s {
  ds::dsLinkedListNode_s listNode;                  // +0x00
  Ptr<avatar::avatarInst_s> actor;                  // +0x08
  uint16_t uniqueId;                                // +0x0C
  uint8_t unknown_0E[2];
  int32_t type;                                     // +0x10 the kind, kRuffianKind*
  int32_t tag;                                      // +0x14 supportPinataTag_e
  Ptr<avatar::avatarInst_s> targetHelper;           // +0x18 the trapped helper a freeing ruffian goes to
  ds::dsList2_s trampleAvatarsList;                 // +0x1C of entitySceneControlPinataRuffiansTrampleAvatar_s
  float wanderInGardenTime;                         // +0x30
  float waitToEnterTime;                            // +0x34
  float tryToEnterTime;                             // +0x38
  int32_t numActivitiesToPerform;                   // +0x3C
  uint32_t isEnteringGarden;                        // +0x40
  uint32_t canBeBribed;                             // +0x44
  uint32_t hasBeenBribedEnoughToLeave;              // +0x48
  int32_t currentBehaviourState;                    // +0x4C
  int32_t previousBehaviourState;                   // +0x50
  ml::mlVec scareWp;                                // +0x54 where it was scared from
  uint32_t hasBeenIntoScared;                       // +0x60
  uint32_t isGoingToCauseMischief;                  // +0x64
  uint32_t floatIconProperties;                     // +0x68 the juice properties of its float icon
  uint32_t hasBeenWhacked;                          // +0x6C
  uint32_t controllerIsNull;                        // +0x70 no fight held it when last checked
};

// The ruffian tags the appear table gives a type chance for, in the order of typeChances. The table's asset names a
// column after each ("type chance 391").
inline constexpr uint32_t kRuffianAppearTypes = 4;
inline constexpr int32_t kRuffianAppearTypeTags[kRuffianAppearTypes] = {391, 392, 390, 393};

// The numbers of ruffians the appear table gives a chance for (1 to 5, numberChances).
inline constexpr uint32_t kRuffianAppearNumbers = 5;

// entitySceneControlPinataRuffiansAppearRecord_s: an entry of the appear table, a record of its asset
// (aid_xlsdata_pinata_ruffians_appear, installed as content/xlsdata/<name>.csv, a column per field: gardenValueFrom,
// gardenValueTo, ruffianChance, "number chance 1" to 5, "type chance <tag>", countdownDays, pesterChance).
struct entitySceneControlPinataRuffiansAppearRecord_s {
  uint32_t gardenValueFrom;                          // +0x00 the player's garden value the entry starts at
  uint32_t gardenValueTo;                            // +0x04 and ends at, 0 for no end
  int32_t ruffianChance;                             // +0x08 percent, the random ruffians' roll
  int32_t numberChances[kRuffianAppearNumbers];      // +0x0C of 1 to 5 ruffians
  int32_t typeChances[kRuffianAppearTypes];          // +0x20 by kRuffianAppearTypeTags; also whether each may make its first visit
  int32_t countdownDays;                             // +0x30 the days before random ruffians may come again
  int32_t pesterChance;                              // +0x34 percent, Professor Pester's roll
};

// entitySceneControlPinataRuffiansAppearTable_s: the open appear table asset, the data assetManOpen gives for it: its
// records in order. (Each 64 byte record of the console's asset ended in two words the controller overwrote with the
// pointers below; they are not kept.)
struct entitySceneControlPinataRuffiansAppearTable_s {
  std::vector<entitySceneControlPinataRuffiansAppearRecord_s> rows;
};

// entitySceneControlPinataRuffiansAppearParams_s (name proposed): an entry of the appear table in the controller's
// list: a copy of its record, pointed at its own chance tables.
struct entitySceneControlPinataRuffiansAppearParams_s {
  entitySceneControlPinataRuffiansAppearRecord_s record;  // +0x00
  Ptr<int32_t> numberChances;                             // +0x38 record.numberChances
  Ptr<int32_t> typeChances;                               // +0x3C record.typeChances
};

// The controller's per tag settings (160 bytes, from the parameters' +532).
struct entitySceneControlPinataRuffiansTagSettings_s {
  int32_t leaveWithoutActivitiesChance[kRuffianTagSlots];  // +0x00 percent
  int32_t bribePrice[kRuffianTagSlots];                    // +0x14
  int32_t numActivities[kRuffianTagSlots];                 // +0x28
  int32_t unknown_3C[15];
  int32_t scareChance[kRuffianTagSlots];                   // +0x78 percent
  int32_t unknown_8C[5];                                   // +0x8C nonzero for a kind that follows up a fight it won
};

// The chances of a ruffian's activities by its minion number (36 bytes each): three words for each kind, the first
// two of each the second and first activity's.
struct entitySceneControlPinataRuffiansActivityChances_s {
  int32_t firstAppear[3];   // kind 3
  int32_t freeingHelper[3]; // kind 2
  int32_t random[3];        // kind 1
};

// entitySceneControlPinataRuffiansInst_s: the controller (848 bytes, its serialiser).
struct entitySceneControlPinataRuffiansInst_s {
  scene::sceneControlObjInst_s base;
  ds::dsList2_s appearTable;                         // +0xA0 of entitySceneControlPinataRuffiansAppearParams_s
  ds::dsList2_s listTrappedHelpers;                  // +0xB4 of Ptr<avatar::avatarInst_s>
  ds::dsLinkedListNode_s listRuffians_sentinel;      // +0xC8 the ruffians in the garden
  ds::dsLinkedListNode_s listRuffiansToBeCreated_sentinel;  // +0xD0 the ones waiting to come
  float appearTime;                                  // +0xD8 the share of the day random visits are decided at
  float minProximityWhenCreating;                    // +0xDC
  float maxProximityWhenCreating;                    // +0xE0
  float durationOfPeacefulWandering;                 // +0xE4
  float durationOfWaitOutsideGarden;                 // +0xE8
  float vandaliseTargetRange;                        // +0xEC
  int32_t maxNumFirstAppearRuffians;                 // +0xF0 waiting, by kind
  int32_t maxNumRandomRuffians;                      // +0xF4
  int32_t maxNumFreeingHelperRuffians;               // +0xF8
  int32_t maxNumFirstAppearRuffiansInGarden;         // +0xFC
  int32_t maxNumRandomRuffiansInGarden;              // +0x100
  int32_t maxNumFreeingHelperRuffiansInGarden;       // +0x104
  entitySceneControlPinataRuffiansTagSettings_s tagSettings;  // +0x108
  int32_t leaveAfterShovelHitChance[kRuffianHitCounts][kRuffianTagSlots];  // +0x1A8 percent
  int32_t laughAfterShovelHitChance[kRuffianHitCounts];                    // +0x220 percent
  entitySceneControlPinataRuffiansActivityChances_s activityChances[kRuffianMinionNumbers];  // +0x238
  uint8_t unknown_2C8[128];
  float coughUpDirtRadius;                           // +0x348
  int32_t numSwordsInGarden;                         // +0x34C scarer props: while any, only Professor Pester comes
};

// entitySceneControlPinataRuffiansParams_s: what the controller is made from (840 bytes).
struct entitySceneControlPinataRuffiansParams_s {
  scene::sceneControlObjParams_s base;
  char appearTableAid[128];                          // +0xD0 the appear table asset
  float appearTime;                                  // +0x150 hours
  float minProximityWhenCreating;                    // +0x154
  float maxProximityWhenCreating;                    // +0x158
  uint8_t unknown_15C[4];
  float durationOfPeacefulWandering;                 // +0x160
  uint8_t unknown_164[4];
  float vandaliseTargetRange;                        // +0x168
  int32_t maxNumFirstAppearRuffians;                 // +0x16C
  int32_t maxNumFirstAppearRuffiansInGarden;         // +0x170
  int32_t maxNumRandomRuffians;                      // +0x174
  int32_t maxNumRandomRuffiansInGarden;              // +0x178
  int32_t maxNumFreeingHelperRuffians;               // +0x17C
  int32_t maxNumFreeingHelperRuffiansInGarden;       // +0x180
  entitySceneControlPinataRuffiansActivityChances_s activityChances[kRuffianMinionNumbers];  // +0x184
  entitySceneControlPinataRuffiansTagSettings_s tagSettings;                               // +0x214
  int32_t leaveAfterShovelHitChance[kRuffianHitCounts][kRuffianTagSlots];                  // +0x2B4
  int32_t laughAfterShovelHitChance[kRuffianHitCounts];                                    // +0x32C
  float coughUpDirtRadius;                           // +0x344
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataRuffiansInstRuntime_s) == 24 && sizeof(entitySceneControlPinataRuffianLists_s) == 28);
static_assert(sizeof(entitySceneControlPinataRuffiansTrampleAvatar_s) == 12 && sizeof(entitySceneControlPinataRuffianNode_s) == 116);
static_assert(offsetof(entitySceneControlPinataRuffianNode_s, trampleAvatarsList) == 0x1C && offsetof(entitySceneControlPinataRuffianNode_s, scareWp) == 0x54 && offsetof(entitySceneControlPinataRuffianNode_s, controllerIsNull) == 0x70);
static_assert(sizeof(entitySceneControlPinataRuffiansAppearParams_s) == 64 && offsetof(entitySceneControlPinataRuffiansAppearParams_s, numberChances) == 56);
static_assert(sizeof(entitySceneControlPinataRuffiansInst_s) == 848 && offsetof(entitySceneControlPinataRuffiansInst_s, listRuffians_sentinel) == 200 && offsetof(entitySceneControlPinataRuffiansInst_s, appearTime) == 216);
static_assert(offsetof(entitySceneControlPinataRuffiansInst_s, tagSettings) == 264 && offsetof(entitySceneControlPinataRuffiansInst_s, leaveAfterShovelHitChance) == 424 && offsetof(entitySceneControlPinataRuffiansInst_s, laughAfterShovelHitChance) == 544);
static_assert(offsetof(entitySceneControlPinataRuffiansInst_s, activityChances) == 568 && offsetof(entitySceneControlPinataRuffiansInst_s, coughUpDirtRadius) == 840 && offsetof(entitySceneControlPinataRuffiansInst_s, numSwordsInGarden) == 844);
static_assert(sizeof(entitySceneControlPinataRuffiansParams_s) == 840 && offsetof(entitySceneControlPinataRuffiansParams_s, appearTime) == 336 && offsetof(entitySceneControlPinataRuffiansParams_s, vandaliseTargetRange) == 360);
static_assert(offsetof(entitySceneControlPinataRuffiansParams_s, activityChances) == 388 && offsetof(entitySceneControlPinataRuffiansParams_s, tagSettings) == 532 && offsetof(entitySceneControlPinataRuffiansParams_s, laughAfterShovelHitChance) == 812);
#endif

static_assert(offsetof(entitySceneControlPinataRuffiansTagSettings_s, bribePrice) == 20 && offsetof(entitySceneControlPinataRuffiansTagSettings_s, numActivities) == 40 && offsetof(entitySceneControlPinataRuffiansTagSettings_s, scareChance) == 120);
static_assert(sizeof(entitySceneControlPinataRuffiansTagSettings_s) == 160 && sizeof(entitySceneControlPinataRuffiansActivityChances_s) == 36 && sizeof(entitySceneControlPinataRuffiansAppearRecord_s) == 56);

}  // namespace detip::native::entity
