#pragma once

// entity strategy, native (stage 2): the structures of a pinata animal's strategy (stage 1
// game/entity/entity_strategy and the offsets its files name): the strategy instance with the running state of every
// strategy the animal can follow, the selectors that pick the next strategy from the tables of strategies, and the
// parts the strategies share (moves, directed commands, eating, smashing and the rest).
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments and unknown_NN padding for what is not pinned yet (NN the guest offset). The layout comes from
// entityStrategyPinataAnimalInst_Serialise (824B6060) and the serialisers of the parts; the names are those the save
// gives them. entityStrategyPinataAnimalInst_s is 7096 bytes on the guest (entityStrategyPinataAnimal_meGetSize,
// 824B3C30), its parameters 1096.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/actor/actor_strategy_types.h"
#include "game/asset/asset_types.h"
#include "game/entity/entity_load_unit_types.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::astar {

struct aStarNodeList_s;

}  // namespace detip::native::astar

namespace detip::native::scene {

struct scenePinataFoodSource_s;
struct sceneLookAt_s;

}  // namespace detip::native::scene

namespace detip::native::fx {

struct effectPinataVampire;

}  // namespace detip::native::fx

namespace detip::native::pinataactor {

struct pinataactorSpeechPhrase_s;

}  // namespace detip::native::pinataactor

namespace detip::native::ui {

// uiXuiClassSpeechBubbleParams_s (16 bytes on the guest, uiXuiClassSpeechBubbleParams_Serialise): a speech bubble's
// optional settings. Laid out here as bytes until the ui module has it; it holds no pointers.
struct uiXuiClassSpeechBubbleParams_s {
  uint8_t unknown_00[16];
};

}  // namespace detip::native::ui

namespace detip::native::entity {

using ml::mlVec;

struct entityStrategyPinataAnimalInst_s;

// The strategy id that means none (actorStrategyId_e).
inline constexpr int32_t kStrategyIdNone = 1000;

// The number of flags a strategy's flag asset gives (required and forbidden bits).
inline constexpr uint32_t kStrategyFlagCount = 152;

// The strategy slots (docs/re/entity_strategies.md, Descriptors). CanDo and IntendToDo score the strategy (above 0: it
// can be done, it is wanted).
using entityStrategyPinataAnimalScoreFunc = float (*)(entityStrategyPinataAnimalInst_s* strategy);
using entityStrategyPinataAnimalSlotFunc = void (*)(entityStrategyPinataAnimalInst_s* strategy);
using entityStrategyPinataAnimalMessageFunc = void (*)(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);

// A strategy's parameters (its asset aid_misc_pinata_actor_animal_strategyid_<name>, a record of the original's asset
// data that a native loader fills): 152 required flag bits, 152 forbidden flag bits, then from +64 the strategy's own
// parameters. Each strategy file lays out its own record starting with this header (entityStrategyPinataAnimalIdParamsGet
// gives it).
// escapeWaitTimesTable_s: the escape retry delays asset (aid_misc_pinata_actor_animal_strategy_escapewaittimestable,
// "escapewaittimestable"), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): a
// pair of delays a level, the json's levels[i].tightest and .loosest (seconds in the tightest trap and the loosest).
struct escapeWaitTimes_s {
  uint32_t tightest;
  uint32_t loosest;
};
struct escapeWaitTimesTable_s {
  std::vector<escapeWaitTimes_s> levels;
};

// entityStrategyPinataAnimalDirectedPriority_s: the directed priority asset (aid_misc_pinata_actor_animal_strategy_
// directedprioritylist, "directedpriority"), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as
// native records): the directed ids in priority order (the json's records[i].directedId; each record gave the bytes to
// the next on the console), up to the end id.
struct entityStrategyPinataAnimalDirectedPriority_s {
  std::vector<int32_t> ids;
};

struct entityStrategyPinataAnimalIdParams_s {
  uint32_t required[8];   // +0x00
  uint32_t forbidden[8];  // +0x20
};

// entityStrategyPinataSelectorEntry_s (name proposed): one strategy of a selector's table, 356 bytes on the guest. The
// tables are static data (the main table at 82BC11B8 and the sub selectors' tables); the first selector built on a
// table opens each strategy's parameter asset and unpacks its flag bits into required and forbidden.
struct entityStrategyPinataSelectorEntry_s {
  int32_t id;                                             // +0x000 actorStrategyId_e
  float blockTime;                                        // +0x004 how long the strategy stays blocked after it was turned down
  Fn<entityStrategyPinataAnimalScoreFunc> canDo;          // +0x008
  Fn<entityStrategyPinataAnimalScoreFunc> intendToDo;     // +0x00C
  Fn<entityStrategyPinataAnimalSlotFunc> init;            // +0x010
  Fn<entityStrategyPinataAnimalSlotFunc> tick;            // +0x014
  Fn<entityStrategyPinataAnimalMessageFunc> message;      // +0x018
  Fn<entityStrategyPinataAnimalSlotFunc> release;         // +0x01C
  Fn<entityStrategyPinataAnimalSlotFunc> exitInterrupted; // +0x020
  Ptr<const char> name;                                   // +0x024 "Guard", "HelperEnterGarden" and so on
  Ptr<const entityStrategyPinataAnimalIdParams_s> params; // +0x028 the strategy's opened parameter asset
  int32_t allowedForType0;                                // +0x02C nonzero: an actor of tag class 0 may follow it
  int32_t allowedForType2;                                // +0x030 nonzero: an actor of tag class 2 may follow it
  uint8_t required[kStrategyFlagCount];                 // +0x034 one byte per flag
  uint8_t forbidden[kStrategyFlagCount];                  // +0x0CC
};

// entityStrategyPinataSelectorStatic_s (name proposed): a table's static runtime record (0x83DBE26C for the main
// table): the selectors built on it, counted so the last one closes the flag assets.
struct entityStrategyPinataSelectorStatic_s {
  uint32_t selectorCount;
};

// entityStrategyPinataSelectorEntryInst_s: the running state of one strategy of a selector (8 bytes,
// entityStrategyPinataSelectorEntryInst_Serialise).
struct entityStrategyPinataSelectorEntryInst_s {
  float canDoScore;          // +0x00 the strategy's CanDo score while a can do table is built
  float repeatFailedTimer;   // +0x04 the block timer: the strategy is not tried while it is above 0
};

// entityStrategyPinataSelector_s: a selector (36 bytes, entityStrategyPinataSelectorInst_Serialise): a table of
// strategies, their weights for the actor's tag and their running state.
struct entityStrategyPinataSelector_s {
  uint32_t count;                                       // +0x00 the strategies in the table
  Ptr<const uint16_t> weights;                          // +0x04 one per strategy (tableStrategyWeightsGetWeights)
  Ptr<entityStrategyPinataSelectorStatic_s> staticTable;  // +0x08
  Ptr<entityStrategyPinataSelectorEntry_s> table;       // +0x0C count entries
  int32_t staticTableActiveEntryIndex;                  // +0x10 -1 for none
  Ptr<entityStrategyPinataSelectorEntryInst_s> runtime; // +0x14 count entries
  uint32_t totalWeight;                                 // +0x18 the weight of the strategies that can be done
  int32_t priorityNextStrategy;                         // +0x1C tried first by DoSomething, 1000 for none
  uint32_t picked;                                      // +0x20 cleared once DoSomething picked
};

// The descriptor a selector is built from (entityStrategyPinataSelectorConstruct's third argument, on the caller's
// stack in the original).
struct entityStrategyPinataSelectorDesc_s {
  uint32_t count;
  Ptr<const uint16_t> weights;
  Ptr<entityStrategyPinataSelectorStatic_s> staticTable;
  Ptr<entityStrategyPinataSelectorEntry_s> table;
};

// A selector of a group of strategies with the strategy it picked and its runtime entries (the recreation, point to
// point and sub garden selectors; entityStrategyPinataAnimalRecreation_Serialise and the like).
template <uint32_t Count>
struct entityStrategyPinataSubSelector_s {
  entityStrategyPinataSelector_s _selector;                    // +0x00
  int32_t selectedStrategyId;                                  // +0x24
  entityStrategyPinataSelectorEntryInst_s runtimeTable[Count];  // +0x28
};

// entityStrategyPinataAnimalSelectorTargets_s: what a TryToDo is offered (16 bytes): the strategies' IntendToDo take
// it.
struct entityStrategyPinataAnimalSelectorTargets_s {
  Ptr<avatar::avatarInst_s> avatar;                    // +0x00 the target offered
  Ptr<scene::scenePinataFoodSource_s> foodSource;      // +0x04 the food offered
  Ptr<ds::dsHandleUnit_s> handle;                      // +0x08 a group offered (a dsHandleRef)
  int32_t hubIdx;                                      // +0x0C the entry point or hub offered, -1 for none
};

// interruptMask_s: the interrupts as two masks (8 bytes).
struct interruptMask_s {
  uint32_t subMasks[2];
};

// entityStrategyPinataAnimalInterrupt_s: the interrupts of the animal (20 bytes).
struct entityStrategyPinataAnimalInterrupt_s {
  interruptMask_s unhandledInterruptMask;  // +0x00
  uint32_t pendingInterrupt;               // +0x08
  int32_t pendingMethod;                   // +0x0C
  uint32_t wasSleepActive;                 // +0x10
};

// entityStrategyPinataAnimalInstNowNext_s: a target the strategies keep, with when it was set (8 bytes).
struct entityStrategyPinataAnimalInstNowNext_s {
  int32_t when;                       // +0x00
  Ptr<avatar::avatarInst_s> target;   // +0x04
};

// entityStrategyPinataAnimalParent_s: the parent a young animal keeps near (12 bytes).
struct entityStrategyPinataAnimalParent_s {
  float parentAngle;                         // +0x00
  Ptr<avatar::avatarInst_s> currentParent;   // +0x04 0 for none
  uint32_t disableVoidTick;                  // +0x08 the parent is kept even out of range
};

// entityStrategyPinataAnimalEgg_s: the egg the animal guards (8 bytes).
struct entityStrategyPinataAnimalEgg_s {
  Ptr<avatar::avatarInst_s> currentEgg;  // +0x00
  float timer;                           // +0x04
};

// The tables' assets as assetManOpen gives them (the misc kinds "strategy scout attempts", "strategy investigate
// order", "strategy illness" and "strategy aggression investigate"): plain runs of values, so a table's pointer is its
// record's. Eleven aggression levels (0 to 10), ten interest classes in their order, and the illness chances of the
// logical sizes -10 to 10.
inline constexpr uint32_t kStrategyAggressionLevels = 11;
inline constexpr uint32_t kStrategyInterestClasses = 10;
inline constexpr uint32_t kStrategyIllnessSizes = 21;
struct entityStrategyPinataAnimalScoutAttempts_s {
  uint32_t attempts[kStrategyAggressionLevels];
};
struct entityStrategyPinataAnimalInvestigateOrder_s {
  uint32_t order[kStrategyInterestClasses];
};
struct entityStrategyPinataAnimalIllness_s {
  float chances[kStrategyIllnessSizes];
};
struct entityStrategyPinataAnimalAggressionInvestigate_s {
  uint32_t reactions[kStrategyAggressionLevels];
};

// The tables the strategies read, opened from the parameters (16 bytes, saved as its size only).
struct entityStrategyPinataAnimalTable_s {
  Ptr<const uint32_t> aggressionScouts;  // +0x00 a word for each aggression level (the scout ranges)
  Ptr<const uint32_t> interestRanks;     // +0x04 ten classes, ranked by their order
  Ptr<const float> illness;              // +0x08 the chances of a bad sweet by logical size, from size -10
  Ptr<const uint32_t> reactions;         // +0x0C the reactions each aggression level allows
};

// entityStrategyPinataAnimalTalkToPlayer_s: talking to the player (228 bytes).
struct entityStrategyPinataAnimalTalkToPlayer_s {
  int32_t state;                                            // +0x00 1 talking, 2 turning to the camera first
  uint32_t talkInitiated;                                   // +0x04
  char speech[128];                                         // +0x08 an asset id as text
  uint32_t playerMustListen;                                // +0x88
  int32_t nextStrategy;                                     // +0x8C the strategy to go on with, 0 or 1000 for none
  uint32_t stopWaitingEnabled;                              // +0x90
  mlVec oldCameraPos;                                       // +0x94
  int32_t standState;                                       // +0xA0
  ui::uiXuiClassSpeechBubbleParams_s optionalParams;        // +0xA4
  uint32_t optionalParamsSet;                               // +0xB4
  uint32_t saveSpeech;                                      // +0xB8
  int32_t phraseType;                                       // +0xBC
  uint32_t runningForRemote;                                // +0xC0
  mlVec turnToFacePt;                                       // +0xC4
  uint32_t useTurnToFacePt;                                 // +0xD0
  uint32_t skipped;                                         // +0xD4 not saved: message 173 skipped the talk
  uint32_t heldPlayer;                                      // +0xD8 not saved: the talk holds the player's record
  uint32_t releasing;                                       // +0xDC
  uint32_t countedBusy;                                     // +0xE0 not saved: the local player's busy counters were counted up
};

// entityStrategyPinataAnimalTrappedAttract_s (28 bytes).
struct entityStrategyPinataAnimalTrappedAttract_s {
  mlVec exitWp;               // +0x00 the point outside the trap
  float warningTimer;         // +0x0C until the next call for help
  int32_t warningsGiven;      // +0x10
  uint32_t hasCalledRuffian;  // +0x14
  uint32_t couldBeDirected;   // +0x18
};

// entityStrategyPinataAnimalTrappedByGate_s (8 bytes).
struct entityStrategyPinataAnimalTrappedByGate_s {
  float warningTimer;
  int32_t warningsGiven;
};

// entityStrategyPinataAnimalInvestigate_s (20 bytes).
struct entityStrategyPinataAnimalInvestigate_s {
  Ptr<avatar::avatarInst_s> target;  // +0x00 what the animal investigates
  mlVec approachWp;                  // +0x04 where it investigates it from
  float flyApproachTimer;            // +0x10
};

// entityStrategyPinataAnimalReactToNearbyInterest_s (12 bytes).
struct entityStrategyPinataAnimalReactToNearbyInterest_s {
  Ptr<avatar::avatarInst_s> target;            // +0x00
  Ptr<avatar::avatarInst_s> nearbyCandidate;   // +0x04
  float nearbyCandidateAbortTimer;             // +0x08
};

// entityStrategyPinataAnimalInteractWithHelper_s (32 bytes).
struct entityStrategyPinataAnimalInteractWithHelper_s {
  Ptr<avatar::avatarInst_s> helper;     // +0x00
  uint32_t hasHelperTurned;             // +0x04
  uint32_t isHelperWaitingForApproach;  // +0x08
  float flyApproachTimer;               // +0x0C
  float followTimer;                    // +0x10
  int32_t intitialAction;               // +0x14
  int32_t helperReaction;               // +0x18
  int32_t reaction;                     // +0x1C
};

// entityStrategyPinataAnimalHelperInteractWithAnimal_s (24 bytes).
struct entityStrategyPinataAnimalHelperInteractWithAnimal_s {
  Ptr<avatar::avatarInst_s> animalWaiting;      // +0x00
  Ptr<avatar::avatarInst_s> animalInteracting;  // +0x04
  uint32_t hasAnimalApproached;                 // +0x08
  int32_t animalAction;                         // +0x0C
  int32_t helperReaction;                       // +0x10
  int32_t animalReaction;                       // +0x14
};

// entityStrategyPinataAnimalPestSelectBehaviour_s: a pest's harm counters and its selector of pest behaviours (116
// bytes).
struct entityStrategyPinataAnimalPestSelectBehaviour_s {
  int32_t numTimesCoughDone;                                // +0x00
  int32_t numTimesBadBehaviourDone;                         // +0x04
  int32_t numTimesSecondaryBehavioursDone;                  // +0x08
  float leaveTimer;                                         // +0x0C
  entityStrategyPinataSelector_s _selector;                 // +0x10
  int32_t selectedStrategyId;                               // +0x34
  float badBehaviourDelayTime;                              // +0x38
  entityStrategyPinataSelectorEntryInst_s runtimeTable[7];  // +0x3C
};

// entityStrategyPinataAnimalPestTargetItem_s: the candidates a pest goes after (40 bytes).
struct entityStrategyPinataAnimalPestTargetItem_s {
  ds::dsList2_s itemList;                   // +0x00 avatarInst_s* blocks
  int32_t itemIndex;                        // +0x14 the next candidate to try
  Ptr<avatar::avatarInst_s> selectedItem;   // +0x18 the candidate a path was found to
  uint32_t lockedOutInteraction;            // +0x1C
  int32_t numItemsTargeted;                 // +0x20
  int32_t owningStrategy;                   // +0x24 the strategy that built the list, 1000 for none
};

// entityStrategyPinataAnimalPlayCommon_s: the play strategies' state (112 bytes).
struct entityStrategyPinataAnimalPlayCommon_s {
  entityStrategyPinataSelector_s _selector;                 // +0x00
  ds::dsList2_s targetList;                                 // +0x24 avatarInst_s* blocks
  int32_t targetIndex;                                      // +0x38
  entityStrategyPinataSelectorEntryInst_s runtimeTable[3];  // +0x3C
  int32_t selectedStrategyId;                               // +0x54
  Ptr<avatar::avatarInst_s> playmateWanted;                 // +0x58
  Ptr<avatar::avatarInst_s> playmate;                       // +0x5C the play leader
  uint32_t isPlayLeader;                                    // +0x60
  int32_t numTimesDoneAction;                               // +0x64
  int32_t currentPlayAction;                                // +0x68
  int32_t previousPlayAction;                               // +0x6C
};

// entityStrategyPinataAnimalProximity_s (8 bytes).
struct entityStrategyPinataAnimalProximity_s {
  int32_t disabledCount;      // +0x00
  uint8_t proximityTickKey;   // +0x04
  uint8_t unknown_05[3];      // +0x05
};

// entityStrategyPinataAnimalHerd_s (8 bytes).
struct entityStrategyPinataAnimalHerd_s {
  uint32_t isValid;          // +0x00
  Ptr<void> nodeList;        // +0x04 type unpinned
};

// entityStrategyPinataAnimalInvestigateReactionInst_s (12 bytes).
struct entityStrategyPinataAnimalInvestigateReactionInst_s {
  int32_t plantReaction;              // +0x00
  int32_t interest;                   // +0x04
  Ptr<avatar::avatarInst_s> target;   // +0x08
};

// entityStrategyPinataAnimalLookAt_s (28 bytes).
struct entityStrategyPinataAnimalLookAt_s {
  int32_t tagIndex;              // +0x00
  uint32_t isDisabled;           // +0x04
  Ptr<scene::sceneLookAt_s> current;  // +0x08 the point looked at (not saved)
  Ptr<scene::sceneLookAt_s> next;     // +0x0C the point to look at next, taken up by the tick (not saved; decoyReaction)
  float ignorePlayerTimer;       // +0x10
  float watchPlayerTimer;        // +0x14
  float searchLoadBalanceTimer;  // +0x18
};

// entityStrategyPinataAnimalDirectedCommand_s: a command the player gave the animal (32 bytes).
struct entityStrategyPinataAnimalDirectedCommand_s {
  uint32_t isSet;                     // +0x00
  Ptr<avatar::avatarInst_s> target;   // +0x04 the avatar it is about, or null
  mlVec wp;                           // +0x08 used without a target
  int32_t reason;                     // +0x14 the directed id (the callback table's index)
  float expireTimer;                  // +0x18
  int32_t pendingCount;               // +0x1C the times it was issued again
};

// A start or end of path callback of the directed commands: whether it takes the command's target over, for the
// strategy id of its entry.
using entityStrategyPinataAnimalPathCallbackFunc = int32_t (*)(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);

// entityStrategyPinataAnimalDirectedPathCallback_s (name proposed): an entry of the directed path callbacks (16 bytes,
// copied from the table at 82BF7C50, indexed by directed id, by entityStrategyPinataAnimalDirected_meAddRuntimeCallbacks;
// entityStrategyPinataAnimalDirectedFunction_Serialise saves directedId and strategyId).
struct entityStrategyPinataAnimalDirectedPathCallback_s {
  int32_t directedId;                                       // +0x00
  Fn<entityStrategyPinataAnimalPathCallbackFunc> startOfPath;  // +0x04
  Fn<entityStrategyPinataAnimalPathCallbackFunc> endOfPath;    // +0x08
  int32_t strategyId;                                       // +0x0C
};

// The directed commands' state (124 bytes).
struct entityStrategyPinataAnimalDirected_s {
  entityStrategyPinataAnimalDirectedCommand_s wanted;   // +0x00
  entityStrategyPinataAnimalDirectedCommand_s current;  // +0x20
  entityStrategyPinataAnimalDirectedCommand_s pending;  // +0x40
  uint32_t isSecondAttempt;                             // +0x60
  uint32_t wasTargetReached;                            // +0x64 also set while the Directed strategy carries a command out
  ds::dsList2_s pathCallbacks;                          // +0x68 entityStrategyPinataAnimalDirectedPathCallback_s blocks (not saved)
};

// entityStrategyPinataAnimalMoveRequestInst_s: a move another avatar asked of the animal (28 bytes).
struct entityStrategyPinataAnimalMoveRequestInst_s {
  float expireTimer;                  // +0x00
  uint32_t isAccepted;                // +0x04
  Ptr<avatar::avatarInst_s> sender;   // +0x08 the avatar that asked
  mlVec wp;                           // +0x0C where to
  float radius;                       // +0x18
};

// entityStrategyPinataAnimalMoveContext_s: how a move goes (84 bytes; the field order is its serialiser's). The
// strategies build one on the stack for meMoveToPosition and the other move calls.
struct entityStrategyPinataAnimalMoveContext_s {
  Ptr<entityStrategyPinataAnimalInst_s> animalStrategy;  // +0x00
  uint32_t moveMask;                                     // +0x04 entityStrategyPinataAnimalMoveType_e bits
  float urgency;                                         // +0x08
  uint32_t decel;                                        // +0x0C
  uint32_t isPlayerDirected;                             // +0x10
  uint32_t allowClipping;                                // +0x14
  uint32_t ignoreActorOccupancy;                         // +0x18
  float radiusThreshold;                                 // +0x1C
  uint32_t isWillingToCrossBoundaries;                   // +0x20
  uint32_t startMovingQuickly;                           // +0x24
  int32_t forceGardenRegion;                             // +0x28 gardenRegionId_e
  uint32_t finishWhenStationary;                         // +0x2C
  uint32_t ignoreObstructions;                           // +0x30
  uint32_t makeDestinationSafe;                          // +0x34
  uint32_t useFrontPosition;                             // +0x38
  int32_t selectPointGrabFlags;                          // +0x3C
  uint32_t moveCloseWhenFail;                            // +0x40
  uint32_t failIfCantMatchTargetMoveMode;                // +0x44
  uint32_t obeyNoFlyPeriod;                              // +0x48
  uint32_t ignoreCloseEnoughCheck;                       // +0x4C
  uint32_t startFromRun;                                 // +0x50
};

// entityStrategyPinataAnimalExercise_s: an exercise circuit (172 bytes).
struct entityStrategyPinataAnimalExercise_s {
  mlVec exercisePoint[12];                       // +0x00
  int32_t numberOfExercisePoints;                // +0x90
  int32_t destinationPointNumber;                // +0x94
  int32_t circuitDirection;                      // +0x98
  uint32_t isIntendingToClimb;                   // +0x9C
  Ptr<avatar::avatarInst_s> climbLastTargetOwner;  // +0xA0
  float climbLastTargetTimer;                    // +0xA4
  uint32_t wasClimbingUp;                        // +0xA8
};

// entityPinataStrategyAnimalScout_s: scouting a way to a destination (52 bytes).
struct entityPinataStrategyAnimalScout_s {
  int32_t mode;               // +0x00
  int32_t blockageCriteria;   // +0x04
  int32_t attemptsRemaining;  // +0x08
  float urgency;              // +0x0C
  mlVec destinationWp;        // +0x10
  mlVec approachPointWp;      // +0x1C
  mlVec firstBlockedWp;       // +0x28
};

// The stats bundles' load unit in the guest's 472 bytes (game/entity/entity_load_unit_types.h).
using entityStrategyLoadUnit_u = entityLoadUnit_u;

// entityStrategyPinataAnimalSmash_s: smashing a target with projectiles (488 bytes).
struct entityStrategyPinataAnimalSmash_s {
  int32_t mode;                        // +0x00 4 once released
  Ptr<avatar::avatarInst_s> target;    // +0x04
  int32_t attempts;                    // +0x08
  int32_t projectileTag;               // +0x0C
  entityStrategyLoadUnit_u loadUnit;   // +0x10 the projectile's assets
};

// entityStrategyPinataAnimalEatRecentTargets_s: a food source eaten lately (8 bytes, a block of the eat's list).
struct entityStrategyPinataAnimalEatRecentTargets_s {
  Ptr<scene::scenePinataFoodSource_s> foodSource;
  float delayTimer;
};

// entityStrategyPinataAnimalEat_s: eating (76 bytes).
struct entityStrategyPinataAnimalEat_s {
  Ptr<scene::scenePinataFoodSource_s> foodSource;          // +0x00
  Ptr<scene::scenePinataFoodSource_s> intendedFoodSource;  // +0x04
  uint32_t hasOpenedFoodSourceRef;                         // +0x08
  uint32_t hasOpenedIntendedFoodSourceRef;                 // +0x0C
  int32_t requirementsType;                                // +0x10
  int32_t mode;                                            // +0x14
  Ptr<avatar::avatarInst_s> target;                        // +0x18
  uint32_t hasToMoveToTarget;                              // +0x1C
  uint32_t eatingValid;                                    // +0x20
  mlVec originalFoodWp;                                    // +0x24
  uint32_t rememberEating;                                 // +0x30
  ds::dsList2_s recentTargetsList;                         // +0x34 entityStrategyPinataAnimalEatRecentTargets_s blocks
  uint32_t rememberFailedTarget;                           // +0x48
};

// entityStrategyPinataAnimalDrink_s: drinking (28 bytes).
struct entityStrategyPinataAnimalDrink_s {
  Ptr<scene::scenePinataFoodSource_s> foodSource;          // +0x00
  Ptr<scene::scenePinataFoodSource_s> intendedFoodSource;  // +0x04
  int32_t mode;                                            // +0x08
  Ptr<avatar::avatarInst_s> target;                        // +0x0C
  uint32_t hasToMoveToTarget;                              // +0x10
  uint32_t wasDirected;                                    // +0x14
  float splashTimer;                                       // +0x18
};

// entityStrategyPinataAnimalMove_s: the move in progress (200 bytes).
struct entityStrategyPinataAnimalMove_s {
  int32_t originalTargetCategory;                     // +0x00
  uint32_t moveMask;                                  // +0x04
  int32_t destMoveType;                               // +0x08
  entityStrategyPinataAnimalMoveContext_s context;    // +0x0C
  mlVec destPos;                                      // +0x60
  mlVec referenceTargetPos;                           // +0x6C
  float recalcDestThreshold;                          // +0x78
  float landingSuccessDistanceSqr;                    // +0x7C
  float minSafeDistance;                              // +0x80
  float safeDistanceSize;                             // +0x84
  int32_t mode;                                       // +0x88
  uint32_t moveToTargetAvatar;                        // +0x8C
  uint32_t isMovingOffSolidSurface;                   // +0x90
  uint32_t wasJustFlying;                             // +0x94
  uint32_t choseToWalk;                               // +0x98
  uint32_t forceFly;                                  // +0x9C
  uint32_t isWillingToCrossBoundaries;                // +0xA0
  int32_t regionExclusive;                            // +0xA4
  uint32_t finishWhenStationary;                      // +0xA8
  int32_t selectPointGrabFlags;                       // +0xAC
  uint32_t isMovingCloseAfterFail;                    // +0xB0
  mlVec originalDestination;                          // +0xB4
  uint32_t isMovingToFlyingTarget;                    // +0xC0
  uint8_t avoidGrowSlot;                              // +0xC4 the frame (mod 32) the avoid size grows on (not saved)
  uint8_t avoidShrinkSlot;                            // +0xC5 the frame (mod 32) it shrinks on
  uint8_t unknown_C6[2];                              // +0xC6
};

// entityStrategyPinataAnimalBecomeResident_s (108 bytes).
struct entityStrategyPinataAnimalBecomeResident_s {
  float investigateTimer;        // +0x00
  int32_t numCheersToDo;         // +0x04
  uint32_t sentEndGameEvent;     // +0x08
  uint32_t alertHandle;          // +0x0C a xui handle: the residency cutscene's alert (0xEEEEEEEE while not started)
  scene::sceneSfxUnit_s residentTune;  // +0x10 the resident music (not saved)
  uint32_t residentTuneStarted;  // +0x64
  uint32_t sentAlerts;           // +0x68
};

// entityStrategyPinataAnimalEvolve_s (520 bytes).
struct entityStrategyPinataAnimalEvolve_s {
  float timer;                                 // +0x00
  uint32_t sentEndGameEvent;                   // +0x04
  uint32_t alertHandle;                        // +0x08 a xui handle
  int32_t frogNumTimesPoked;                   // +0x0C
  Ptr<avatar::avatarInst_s> bluebottleLantern; // +0x10
  uint32_t bluebottleWatered;                  // +0x14
  int32_t evolveType;                          // +0x18 1 evolve, 2 to 4 the variants, 5 to 13 the garden species
  uint32_t burping;                            // +0x1C
  float burpAnimTimer;                         // +0x20
  uint32_t shouldUpdateAnim;                   // +0x24
  union {
    Ptr<void> unknown_28;                      // +0x28 cleared by a read (as a pointer)
    uint32_t burnEmitter;                      // +0x28 the bluebottle's burn emitter's reference, 0 for none
  };
  uint8_t unknown_2C[4];                       // +0x2C
  entityStrategyLoadUnit_u bundle;             // +0x30 the bundle of the kind the animal evolves into
};

// entityStrategyPinataAnimalIdWaterPlantRef_s: a plant the waterer may water (8 bytes, a block of the water list).
struct entityStrategyPinataAnimalIdWaterPlantRef_s {
  Ptr<avatar::avatarInst_s> plant;
  float distSqrd;
};

// entityStrategyPinataAnimalSharedPersistentData_s (12 bytes).
struct entityStrategyPinataAnimalSharedPersistentData_s {
  uint32_t lawnBorderAlreadySeeded;
  ds::dsLinkedListNode_s lawnBorderSeeds;
};

// The strategies' own state, each written member by member by the instance's serialiser (its "_name" structures).

struct entityStrategyPinataAnimalCursor_s {  // _cursor
  float chaseMeter;
  float timeout;
};

struct entityStrategyPinataAnimalFight_s {  // _fight
  Ptr<avatar::avatarInst_s> wantedTarget;
};

struct entityStrategyPinataAnimalFeedingGround_s {  // _feedingGround
  mlVec destinationWp;
};

struct entityStrategyPinataAnimalSleepingGround_s {  // _sleepingGround
  mlVec destinationWp;
  Ptr<avatar::avatarInst_s> ignoreAvatar;
};

struct entityStrategyPinataAnimalGrowUp_s {  // _growUp
  Ptr<void> scaleSpline;  // type unpinned
  int32_t mode;
  float cocoonBeginTimer;
  float cocoonGrowTimer;
  float cocoonWaitWhileFinished;
  float timerLength;
  float scaleIncrease;
  float previousScale;
};

struct entityStrategyPinataAnimalWander_s {  // _wander
  mlVec destinationWp;
  uint32_t hasRetried;
  float perimeterTimeout;
  uint32_t canCrossReluctant;
  uint32_t canCrossBoundary;
};

struct entityStrategyPinataAnimalExplore_s {  // _explore
  mlVec destinationWp;
};

struct entityStrategyPinataAnimalApproachGarden_s {  // _approachGarden
  int32_t approachMode;
  Ptr<ds::dsHandleUnit_s> handle;  // a dsHandleRef
  mlVec startPoint;
  mlVec finalDestination;
  int32_t lastVisitSlot;
  mlVec lastPos;
  float pathTimer;
  uint32_t unblockAlert;  // a xui handle
};

struct entityStrategyPinataAnimalVisit_s {  // _visit
  uint32_t hasTriedToVisit;
  int32_t decisionNum;
  int32_t level;
  uint16_t eatSweetUniqueId;
  uint8_t unknown_0E[2];
  float investigateTimer;
  float tutorialWaitTimer;
};

struct entityStrategyPinataAnimalVisitInvestigate_s {  // _visitinvestigate
  mlVec targetPos;
};

struct entityStrategyPinataAnimalEscape_s {  // _escape
  float retryTimer;
  mlVec scoutDestinationWp;
  uint32_t hasConsideredObstructions;
  uint32_t hasWaitedBeforeTryingToEscape;
  mlVec exitWp;
  uint32_t isExitWpValid;
  mlVec smashTargetSelectionWp;
  uint32_t hasAlreadySmashed;
};

struct entityStrategyPinataAnimalSick_s {  // _sick
  int32_t unknown_00;  // -1 after a construction from a stream; the Sick strategy keeps its ill alert's handle here (0 for none)
  int32_t approachRetries;  // the Sick strategy's times it was sent back into the garden
  int32_t lastStage;        // not saved: -1 once the Sick strategy starts
};

struct entityStrategyPinataAnimalExit_s {  // _exit
  int32_t exitHub;
  uint32_t useSpecificHub;
  uint32_t doneScouting;
  uint32_t doingSmashing;
  uint32_t hasTriedSick;
  Ptr<ds::dsHandleUnit_s> handle;  // a dsHandleRef
  uint32_t wantToExitFromForest;
  uint32_t flyingToExit;
  float warningTimer;
  float retryLeaveTrapTimer;
  int32_t warningsGiven;
  uint32_t hasCalledRuffian;
  float destructTimer;
  uint32_t retriedTrapped;
  float nonResidentTimer;
  uint32_t checkResidency;
  int32_t smashCount;          // +0x40 the smashes started again during this exit (not saved)
  float cameFromTrapTimer;    // also the time a resident stays for an object (messages 318 and 476)
  uint8_t loadBalanceKey;      // +0x48 a key of load balance context 14 (not saved; messages 44 and 173)
  uint8_t unknown_49[3];
  uint32_t wasForceExitSetOnFirstEverInit;
  uint32_t hasEverInit;
  uint32_t hasTriedReluctantSurfaces;
};

struct entityStrategyPinataAnimalClimb_s {  // _climb
  Ptr<void> prevNode[3];  // type unpinned
  Ptr<avatar::avatarInst_s> lastTree;
};

struct entityStrategyPinataAnimalLookInGarden_s {  // _lookInGarden
  uint32_t doneToday;
};

struct entityStrategyPinataAnimalEnter_s {  // _enter
  uint32_t success;
};

struct entityStrategyPinataAnimalTrample_s {  // _trample
  int32_t enabledMask;
};

struct entityStrategyPinataAnimalSeedLawnBorder_s {  // _seedLawnBorder
  mlVec lastSeededPos;
  Ptr<avatar::avatarInst_s> currentSeed;
};

struct entityStrategyPinataAnimalWaterLawnBorder_s {  // _waterLawnBorder
  Ptr<void> node;  // type unpinned
};

struct entityStrategyPinataAnimalLeaveGiftForSeedos_s {  // _leaveGiftForSeedos
  Ptr<avatar::avatarInst_s> gift;
};

struct entityStrategyPinataAnimalGoShopping_s {  // _goShopping
  Ptr<avatar::avatarInst_s> shoppingBasket;
};

struct entityStrategyPinataAnimalProtectBaby_s {  // _protectBaby
  Ptr<avatar::avatarInst_s> baby;
  Ptr<avatar::avatarInst_s> smashTarget;
};

struct entityStrategyPinataAnimalHarvestVegetables_s {  // _harvestVegetables
  Ptr<void> node;  // type unpinned
};

struct entityStrategyPinataAnimalBabyTrapped_s {  // _babyTrapped
  float retryTimer;
  float happyMeterEventTimer;
};

struct entityStrategyPinataAnimalGoHome_s {  // _goHome
  Ptr<ds::dsList2_s> homeList;         // avatarInst_s* blocks, allocated by the strategy
  Ptr<ds::dsList2_s> nextHomeList;
  Ptr<ds::dsList2_s> visitedHomeList;
  float searchTimer;
  int32_t checkOldIdx;
  Ptr<avatar::avatarInst_s> anyHome;
  mlVec lastDestinationBODGE;
};

struct entityStrategyPinataAnimalGoMining_s {  // _goMining
  float itemProductionTimer;
  float itemDelayTimer;
  uint32_t unknown_08;  // not saved: 0 after a read
  int32_t unknown_0C;   // not saved: -1 after a read
  mlVec mudFlyPos;
  mlVec mudFlyVel;
  Ptr<avatar::avatarInst_s> createdAvatar;
  int32_t createdAvatarTag;
  mlVec createdAvatarPos;
  mlVec createdAvatarScale;
  int32_t miningCue;    // not saved: the digging sound (avatarSfxRequestExecDefault's answer), 0 for none
};

struct entityStrategyPinataAnimalSleep_s {  // _sleep
  uint32_t floating;
  float disturbedTimer;
};

struct entityStrategyPinataAnimalHelperGiveProp_s {  // _helperGiveProp
  Ptr<avatar::avatarInst_s> prop;
};

struct entityStrategyPinataAnimalHelperEnterGarden_s {  // _helperEnterGarden
  uint32_t isWaitingForPath;
  Ptr<avatar::avatarInst_s> contractToCollect;
  int32_t timesTriedToCollectContract;
  float retryContractTimer;
};

struct entityStrategyPinataAnimalHunt_s {  // _hunt
  Ptr<scene::scenePinataFoodSource_s> preyAnimalFoodSource;
};

struct entityStrategyPinataAnimalFightAudience_s {  // _fightAudience
  Ptr<avatar::avatarInst_s> fightAudience;
};

struct entityStrategyPinataAnimalStorkDeliverEgg_s {  // _storkDeliverEgg
  Ptr<avatar::avatarInst_s> egg;
  int32_t houseTag;
  Ptr<ds::dsHandleUnit_s> handle;  // a dsHandleRef
  uint32_t sentHomeProblemPip;
};

struct entityStrategyPinataAnimalWalkFromEgg_s {  // _walkFromEgg
  Ptr<ds::dsHandleUnit_s> handle;  // a dsHandleRef
};

struct entityStrategyPinataAnimalGoSwimming_s {  // _goSwimming
  Ptr<astar::aStarNodeList_s> waterNodes;  // the water nodes near the animal (sceneAStarListGrabNodesWithSurfaceType)
  int32_t countDown;                       // the laps left to swim
};

struct entityStrategyPinataAnimalSeedosInspectPlants_s {  // _seedosInspectPlants
  ds::dsList2_s visitedPlantsList;  // avatarInst_s* blocks
  int32_t numInspectionsLeft;
  Ptr<avatar::avatarInst_s> currentPlant;
};

struct entityStrategyPinataAnimalSeedosWarpToPerimeter_s {  // _seedosWarpToPerimeter
  Ptr<astar::aStarNodeList_s> warpNodeList;
  float timeTilNextNode;
  float interval;
  mlVec destinationInPerimeter;
};

struct entityStrategyPinataAnimalReturnFromParty_s {  // _returnFromParty
  int32_t approachMode;
  float retryTimer;
  float returnTimer;
};

struct entityStrategyPinataAnimalReturnToGarden_s {  // _returnToGarden
  mlVec destinationWp;
  float timeout;
};

struct entityStrategyPinataAnimalSeedosThrowWeeds_s {  // _seedosThrowWeeds
  int32_t numWeedSeeds;
  int32_t weedTag;
};

struct entityStrategyPinataAnimalSeedosThrowSeed_s {  // _seedosThrowSeed
  int32_t seedTag;
};

struct entityStrategyPinataAnimalSeedosWaitForPlayerTalk_s {  // _seedosWaitForPlayerTalk
  int32_t numWaitsLeft;
};

// _reactToSpadeHit and _reactToWateringCan.
struct entityStrategyPinataAnimalReactToTool_s {
  int32_t numberOfTimes[4];  // numberOfTimesHit, numberOfTimesWatered
  uint32_t alertHandle;      // a xui handle
  uint32_t propTaken;
  uint32_t hasSpoken;
  uint32_t hasAppliedCursorLocks;
  uint32_t shouldReleaseCursorLocks;
};

struct entityStrategyPinataAnimalAStarZone_s {  // _aStarZone
  uint32_t isRegistered;
  mlVec wp;
  float radius;
};

struct entityStrategyPinataAnimalHome_s {  // _home
  Ptr<avatar::avatarInst_s> target;
  Ptr<ds::dsHandleUnit_s> handle;  // a dsHandleRef
  uint32_t isFlyApproachingEntryTarget;
  int32_t requiredBeds;
  uint32_t walkToFreeSpaceOnExit;
  uint32_t hasEntered;
  uint32_t canKickEntryTargetUsers;
  uint32_t mustLandAfterExit;
  uint32_t highPriority;
  entityStrategyPinataAnimalAStarZone_s _aStarZone;
};

struct entityStrategyPinataAnimalTrappedBreakout_s {  // _trappedBreakout
  Ptr<avatar::avatarInst_s> smashTarget;
};

struct entityStrategyPinataAnimalWeed_s {  // _weed
  float dx;
  float dz;
  mlVec startingPoint;
  mlVec endOfRowPoint;
  mlVec startOfNextRowPoint;
  mlVec finalEndPoint;
  mlVec firstPoint;
  mlVec secondPoint;
  uint32_t tryNewRowNextTick;
  uint32_t tryStartPointNextTick;
  uint32_t weeding;
  ds::dsList2_s plantsConsidered;  // avatarInst_s* blocks
  ds::dsList2_s plantsToKill;      // avatarInst_s* blocks
  Ptr<avatar::avatarInst_s> plantToKill;
  uint32_t justKillIt;
  uint32_t plantRemoved;
  mlVec lastSearchPoint;
};

struct entityStrategyPinataAnimalWretched_s {  // _wretched
  mlVec vecInsideGarden;
  mlVec vecOutsideGarden;
  float mopeTimer;
  float leaveChance;
  uint32_t leaving;
};

struct entityStrategyPinataAnimalHarvest_s {  // _harvest
  Ptr<avatar::avatarInst_s> itemToCollect;
  uint32_t harvesting;
  mlVec lastSearchPoint;
  float preppingTimer;
};

struct entityStrategyPinataAnimalGuard_s {  // _guard
  Ptr<avatar::avatarInst_s> objectToGuard;
  int32_t currentCorner;
  uint32_t clockwise;
  Ptr<avatar::avatarInst_s> pinataToScare;
  Ptr<avatar::avatarInst_s> pinataScared;
  Ptr<avatar::avatarInst_s> gkToGreet;
  Ptr<avatar::avatarInst_s> gkGreeted;
  uint32_t isGreeter;
  int32_t conversation;
  float searchTimer;
  uint32_t playPatrolAnim;
  float animTimer;
  uint32_t speechStarted;
  Ptr<pinataactor::pinataactorSpeechPhrase_s> speechPhrase;  // not saved: null after a read; the phrase the guard says
};

struct entityStrategyPinataAnimalWater_s {  // _water
  ds::dsList2_s plantList;  // entityStrategyPinataAnimalIdWaterPlantRef_s blocks
  Ptr<avatar::avatarInst_s> plantToWater;
  int32_t numEmptySearches;
};

struct entityStrategyPinataAnimalDoctorCallout_s {  // _doctorCallout
  float dx;
  float dz;
  mlVec endOfRowPoint;
  mlVec startOfNextRowPoint;
  uint32_t callout;
  mlVec lastSearchPoint;
  uint32_t doctorWasDirectedtoPatient;
  uint32_t alertHandle;  // a xui handle
  int32_t alertId;
  int32_t healCost;
  float giveUpOnPatientTimer;
  float cantReachPatientRetryTimer;
  uint32_t complainingAboutPatientAccess;
  mlVec lastPosition;
  float notMovedTimer;
  float notMovedWarningTimer;
  uint32_t notMovedTrackerDisabled;
  uint32_t notMovedDisplayingWarning;
  uint8_t waitingForPlayer;
  uint8_t unknown_69[3];
};

struct entityStrategyPinataAnimalTinker_s {  // _tinker
  uint32_t alertHandle;  // a xui handle
  int32_t alertId;
  int32_t tinkerCost;
  int32_t serviceLevel;
  Ptr<avatar::avatarInst_s> target;
  uint32_t tinkerWasDirectedToTinkerAvatar;
  float giveUpOnTinkerAvatarTimer;
  float cantReachTinkerAvatarRetryTimer;
  float playerHasPickedUpAvatarTimeout;
  uint32_t complainingAboutTinkerAvatarAccess;
  uint32_t effectHandle;  // not saved: -1 after a read (the tinkering effect, -1 for none)
  uint8_t waitingForPlayer;
  uint8_t unknown_2D[3];
};

struct entityStrategyPinataAnimalCollectSickAnimal_s {  // _collectSickAnimal
  Ptr<avatar::avatarInst_s> sickAnimal;
  Ptr<avatar::avatarInst_s> lifeSweet;
  int32_t lifeSweetTag;
  int32_t animalTag;
  mlVec destinationPos;
  mlVec acceleration;
  mlVec lastSweetPos;
  mlVec velocity;
  float delayBeforeCollectingSweets;
  float collectionDistanceSqr;
  float previousDistToDestSqr;
};

struct entityStrategyPinataAnimalDastardosWhacked_s {  // _dastardosApproachSickAnimal and _dastardosReturnHome
  uint32_t isWhacked;
};

struct entityStrategyPinataAnimalDastardosRemovePaintFromDoor_s {  // _dastardosRemovePaintFromDoor
  mlVec doorPosition;
};

struct entityStrategyPinataAnimalDastardosInterupted_s {  // _dastardosInterupted
  Ptr<avatar::avatarInst_s> interuptingActor;
  float interruptedDuration;
  int32_t tag;
};

struct entityStrategyPinataAnimalDastardosRewardPests_s {  // _dastardosRewardPests
  Ptr<avatar::avatarInst_s> pestToBeRewarded;
  uint32_t doSomethingElse;
};

struct entityStrategyPinataAnimalDastardosTalkToRuffians_s {  // _dastardosTalkToRuffians
  mlVec destPos;
  float remainingTalkTime;
};

struct entityStrategyPinataAnimalGroom_s {  // _groom
  Ptr<astar::aStarNodeList_s> waterNodes;  // the grooming surface's nodes near the animal (sceneAStarListGrabNodesWithSurfaceType)
};

struct entityStrategyPinataAnimalTarget_s {  // _pickFight, _specialAbilityAuto and _trampleRuffian
  Ptr<avatar::avatarInst_s> target;
};

struct entityStrategyPinataAnimalRuffianFreeHelper_s {  // _ruffianFreeHelper
  float ruffianLeavingHitSphereRadius;
  float ignoreAvatarSearchRadius;
};

struct entityStrategyPinataAnimalBurning_s {  // _burning
  uint32_t unknown_00;  // not saved: 0 after a read
};

struct entityStrategyPinataAnimalVandalise_s {  // _vandalise
  Ptr<avatar::avatarInst_s> target;
  Ptr<avatar::avatarInst_s> attachedAvatar;
  int32_t totalCoinValue;
  mlVec targetPos;
};

struct entityStrategyPinataAnimalSteal_s {  // _steal
  int32_t sneaksToDo;
  uint32_t startingSneak;
  uint32_t isSmashing;
  float approachDistance;
  ds::dsList2_s sweetsToCollect;  // avatarInst_s* blocks
  ds::dsList2_s sweetsStartPos;   // mlVec blocks
  mlVec mouthPos;
  int32_t suckStartTick;
  char collectSweetEmitterAid[128];  // an asset id as text
  float furthestSweetDistance;
  float ticksToEat;
};

struct entityStrategyPinataAnimalBuild_s {  // _build
  uint32_t waitingForDoorToClose;
};

struct entityStrategyPinataAnimalDastardosGiveOrdersToRuffians_s {  // _dastardosGiveOrdersToRuffians
  mlVec posRuffian;
  mlVec posDedosHouse;
};

struct entityStrategyPinataAnimalBeingGivenMoney_s {  // _beingGivenMoney
  Ptr<avatar::avatarInst_s> coin;
  int32_t amount;
  uint32_t hasSpoken;
  uint32_t alertHandle;  // a xui handle
  uint32_t canTalk;
  uint32_t unknown_14;  // not saved: 0 after a read
  float timeTilCollectCoin;
};

struct entityStrategyPinataAnimalSpecialAbility_s {  // _specialAbility
  Ptr<const void> abilityParams;  // an asset; type unpinned
  Ptr<avatar::avatarInst_s> target;
};

struct entityStrategyPinataAnimalStoredWp_s {  // _getRomanceSweets
  mlVec storedWp;
};

struct entityStrategyPinataAnimalFlyAround_s {  // _flyAround
  uint32_t aborted;
  int32_t flyRegion;
};

struct entityStrategyPinataAnimalHelperAlert_s {  // _helperAlert
  float lastOutOfWorkAlert;
};

struct entityStrategyPinataAnimalExcludedSurfacePanic_s {  // _excludedSurfacePanic
  mlVec reformWp;
};

struct entityStrategyPinataAnimalInPlayerFocus_s {  // _inPlayerFocus
  int32_t previousStrategy;
};

struct entityStrategyPinataAnimalImmobilised_s {  // _immobilised
  Ptr<avatar::avatarInst_s> immobiliser;
};

struct entityStrategyPinataAnimalPestBreakProduce_s {  // _pestBreakProduce
  mlVec targetItemOriginalWp;
};

struct entityStrategyPinataAnimalPestFillInPond_s {  // _pestFillInPond
  int32_t coughUpsRemaining;
  mlVec targetWaterNodeWp;
  Ptr<astar::aStarNodeList_s> waterNodeList;
};

struct entityStrategyPinataAnimalPestRemoveSurface_s {  // _pestRemoveSurface
  int32_t attemptsRemaining;
  mlVec targetNodeWp;
  Ptr<astar::aStarNodeList_s> targetSurfaceNodeList;
};

struct entityStrategyPinataAnimalRoamSubGarden_s {  // _roamSubGarden
  int32_t roamCount;
  uint32_t positionFound;
  mlVec position;
  float baitTimer;
  float baitTimerReset;
  uint32_t baitFound;
  Ptr<avatar::avatarInst_s> bait;
  Ptr<avatar::avatarInst_s> trap;
};

struct entityStrategyPinataAnimalGetCaught_s {  // _getCaught
  float timer;
  mlVec startPos;
  mlVec startScale;
  mlVec endPos;
  mlVec endScale;
  mlVec deltaPos;
  mlVec deltaScale;
};

struct entityStrategyPinataAnimalPerformTrick_s {  // _performTrick
  int32_t trick;
};

struct entityStrategyPinataAnimalUseToyPod_s {  // _useToyPod
  Ptr<avatar::avatarInst_s> pod;
  uint32_t wasDirected;
};

struct entityStrategyPinataAnimalCollectCoins_s {  // _collectCoins
  ds::dsList2_s coinList;  // avatarInst_s* blocks
  Ptr<avatar::avatarInst_s> selectedCoin;
};

struct entityStrategyPinataAnimalTurnAnimalIntoCoins_s {  // _turnAnimalIntoCoins
  Ptr<avatar::avatarInst_s> selectedAnimal;
};

// entityStrategyPinataAnimalInst_s: a pinata animal's strategy (7096 bytes on the guest): the actor strategy, the
// selectors, what a TryToDo is offered, the interrupts and targets, then the state of every strategy the animal can
// follow and the flags the strategies share.
struct entityStrategyPinataAnimalInst_s {
  actor::actorStrategyInst_s _strategy;                                    // +0x0000 (actor +0x68, strategy ids +0x6C to +0x78)
  entityStrategyPinataSelector_s _selector;                                // +0x0080 the main selector
  entityStrategyPinataSelectorEntryInst_s runtimeTable[189];               // +0x00A4
  entityStrategyPinataAnimalSelectorTargets_s _selectorTryToDoTargets;     // +0x068C
  entityStrategyPinataAnimalInterrupt_s _interrupt;                        // +0x069C
  entityStrategyPinataAnimalInstNowNext_s _next;                           // +0x06B0
  entityStrategyPinataAnimalInstNowNext_s _now;                            // +0x06B8
  entityStrategyPinataAnimalInstNowNext_s _prev;                           // +0x06C0
  Ptr<ds::dsHandleUnit_s> targetGroup;                                     // +0x06C8 a dsHandleRef
  Ptr<ds::dsHandleUnit_s> targetHandle;                                    // +0x06CC a dsHandleRef
  entityStrategyPinataAnimalParent_s _parent;                              // +0x06D0
  entityStrategyPinataAnimalEgg_s _egg;                                    // +0x06DC
  Ptr<avatar::avatarInst_s> _controller;                                   // +0x06E4 the controller driving the animal, null for none
  entityStrategyPinataAnimalTable_s _table;                                // +0x06E8
  entityStrategyPinataAnimalTalkToPlayer_s _talkToPlayer;                  // +0x06F8
  entityStrategyPinataAnimalTrappedAttract_s _trappedAttract;              // +0x07DC
  entityStrategyPinataAnimalTrappedByGate_s _trappedByGate;                // +0x07F8
  entityStrategyPinataSubSelector_s<10> _recreation;                       // +0x0800
  entityStrategyPinataSubSelector_s<4> _pointToPoint;                      // +0x0878
  entityStrategyPinataAnimalInvestigate_s _investigate;                    // +0x08C0
  entityStrategyPinataAnimalReactToNearbyInterest_s _reactToNearbyInterest;  // +0x08D4
  entityStrategyPinataAnimalInteractWithHelper_s _interactWithHelper;      // +0x08E0
  entityStrategyPinataAnimalHelperInteractWithAnimal_s _helperInteractWithAnimal;  // +0x0900
  entityStrategyPinataAnimalPestSelectBehaviour_s _pestSelectBehaviour;    // +0x0918
  entityStrategyPinataAnimalPestTargetItem_s _pestTargetItem;              // +0x098C
  entityStrategyPinataAnimalPlayCommon_s _play;                            // +0x09B4
  Ptr<fx::effectPinataVampire> _pestPoisonAnimal;                          // +0x0A24 the vampire effect while the poisoning plays; not saved: null after a read
  entityStrategyPinataSubSelector_s<2> _subGardenSelectBehaviour;          // +0x0A28
  entityStrategyPinataAnimalProximity_s _proximity;                        // +0x0A60
  entityStrategyPinataAnimalHerd_s _herd;                                  // +0x0A68
  entityStrategyPinataAnimalInvestigateReactionInst_s _investigateReaction;  // +0x0A70
  entityStrategyPinataAnimalLookAt_s _lookAt;                              // +0x0A7C
  entityStrategyPinataAnimalCursor_s _cursor;                              // +0x0A98
  entityStrategyPinataAnimalFight_s _fight;                                // +0x0AA0
  entityStrategyPinataAnimalDirected_s _directed;                          // +0x0AA4
  entityStrategyPinataAnimalMoveRequestInst_s _moveRequest;                // +0x0B20
  int32_t selected;                                                        // +0x0B3C
  entityStrategyPinataAnimalFeedingGround_s _feedingGround;                // +0x0B40
  entityStrategyPinataAnimalSleepingGround_s _sleepingGround;              // +0x0B4C
  entityStrategyPinataAnimalGrowUp_s _growUp;                              // +0x0B5C
  entityStrategyPinataAnimalWander_s _wander;                              // +0x0B7C
  entityStrategyPinataAnimalExplore_s _explore;                            // +0x0B98
  entityStrategyPinataAnimalExercise_s _exercise;                          // +0x0BA4
  entityPinataStrategyAnimalScout_s _scout;                                // +0x0C50
  uint8_t unknown_C84[4];                                                  // +0x0C84
  entityStrategyPinataAnimalSmash_s _smash;                                // +0x0C88
  entityStrategyPinataAnimalEat_s _eat;                                    // +0x0E70
  entityStrategyPinataAnimalDrink_s _drink;                                // +0x0EBC
  entityStrategyPinataAnimalApproachGarden_s _approachGarden;              // +0x0ED8
  entityStrategyPinataAnimalVisit_s _visit;                                // +0x0F10
  entityStrategyPinataAnimalVisitInvestigate_s _visitinvestigate;          // +0x0F28
  entityStrategyPinataAnimalEscape_s _escape;                              // +0x0F34
  entityStrategyPinataAnimalMove_s _move;                                  // +0x0F6C
  entityStrategyPinataAnimalSick_s _sick;                                  // +0x1034
  entityStrategyPinataAnimalExit_s _exit;                                  // +0x1040
  entityStrategyPinataAnimalClimb_s _climb;                                // +0x1098
  entityStrategyPinataAnimalLookInGarden_s _lookInGarden;                  // +0x10A8
  entityStrategyPinataAnimalEnter_s _enter;                                // +0x10AC
  entityStrategyPinataAnimalBecomeResident_s _becomeResident;              // +0x10B0
  uint8_t unknown_111C[4];                                                 // +0x111C
  entityStrategyPinataAnimalEvolve_s _evolve;                              // +0x1120
  int32_t subState;                                                        // +0x1328 the current strategy's sub state (every Init sets it)
  int32_t walkMode;                                                        // +0x132C
  int32_t audienceCount;                                                   // +0x1330
  float invitingAudienceTimer;                                             // +0x1334
  mlVec audiencePosition;                                                  // +0x1338
  Ptr<scene::scenePinataFoodSource_s> _selfFoodSource;                     // +0x1344 the food source an animal is for others
  float sleepTimer;                                                        // +0x1348
  float idTimer;                                                           // +0x134C
  uint32_t beingWatered;                                                   // +0x1350
  float generalTimer;                                                      // +0x1354
  float surfaceHappinessTimer;                                             // +0x1358
  entityStrategyPinataAnimalTrample_s _trample;                            // +0x135C
  Ptr<ds::dsHandleUnit_s> handle_1360;                                     // +0x1360 a dsHandleRef
  entityStrategyPinataAnimalSeedLawnBorder_s _seedLawnBorder;              // +0x1364
  entityStrategyPinataAnimalWaterLawnBorder_s _waterLawnBorder;            // +0x1374
  entityStrategyPinataAnimalLeaveGiftForSeedos_s _leaveGiftForSeedos;      // +0x1378
  entityStrategyPinataAnimalGoShopping_s _goShopping;                      // +0x137C
  entityStrategyPinataAnimalProtectBaby_s _protectBaby;                    // +0x1380
  entityStrategyPinataAnimalHarvestVegetables_s _harvestVegetables;        // +0x1388
  entityStrategyPinataAnimalBabyTrapped_s _babyTrapped;                    // +0x138C
  entityStrategyPinataAnimalGoHome_s _goHome;                              // +0x1394
  entityStrategyPinataAnimalGoMining_s _goMining;                          // +0x13B8
  entityStrategyPinataAnimalSleep_s _sleep;                                // +0x1404
  entityStrategyPinataAnimalHelperGiveProp_s _helperGiveProp;              // +0x140C
  entityStrategyPinataAnimalHelperEnterGarden_s _helperEnterGarden;        // +0x1410
  entityStrategyPinataAnimalHunt_s _hunt;                                  // +0x1420
  entityStrategyPinataAnimalFightAudience_s _fightAudience;                // +0x1424
  entityStrategyPinataAnimalStorkDeliverEgg_s _storkDeliverEgg;            // +0x1428
  entityStrategyPinataAnimalWalkFromEgg_s _walkFromEgg;                    // +0x1438
  entityStrategyPinataAnimalGoSwimming_s _goSwimming;                      // +0x143C
  entityStrategyPinataAnimalSeedosInspectPlants_s _seedosInspectPlants;    // +0x1444
  entityStrategyPinataAnimalSeedosWarpToPerimeter_s _seedosWarpToPerimeter;  // +0x1460
  entityStrategyPinataAnimalReturnFromParty_s _returnFromParty;            // +0x1478
  entityStrategyPinataAnimalReturnToGarden_s _returnToGarden;              // +0x1484
  entityStrategyPinataAnimalSeedosThrowWeeds_s _seedosThrowWeeds;          // +0x1494
  entityStrategyPinataAnimalSeedosThrowSeed_s _seedosThrowSeed;            // +0x149C
  entityStrategyPinataAnimalSeedosWaitForPlayerTalk_s _seedosWaitForPlayerTalk;  // +0x14A0
  entityStrategyPinataAnimalReactToTool_s _reactToSpadeHit;                // +0x14A4
  entityStrategyPinataAnimalReactToTool_s _reactToWateringCan;             // +0x14C8
  entityStrategyPinataAnimalHome_s _home;                                  // +0x14EC
  entityStrategyPinataAnimalTrappedBreakout_s _trappedBreakout;            // +0x1524
  entityStrategyPinataAnimalWeed_s _weed;                                  // +0x1528
  entityStrategyPinataAnimalWretched_s _wretched;                          // +0x15C4
  entityStrategyPinataAnimalHarvest_s _harvest;                            // +0x15E8
  entityStrategyPinataAnimalGuard_s _guard;                                // +0x1600
  entityStrategyPinataAnimalWater_s _water;                                // +0x1638
  entityStrategyPinataAnimalDoctorCallout_s _doctorCallout;                // +0x1654
  entityStrategyPinataAnimalTinker_s _tinker;                              // +0x16C0
  entityStrategyPinataAnimalCollectSickAnimal_s _collectSickAnimal;        // +0x16F0
  entityStrategyPinataAnimalDastardosWhacked_s _dastardosApproachSickAnimal;  // +0x173C
  entityStrategyPinataAnimalDastardosWhacked_s _dastardosReturnHome;       // +0x1740
  entityStrategyPinataAnimalDastardosRemovePaintFromDoor_s _dastardosRemovePaintFromDoor;  // +0x1744
  entityStrategyPinataAnimalDastardosInterupted_s _dastardosInterupted;    // +0x1750
  entityStrategyPinataAnimalDastardosRewardPests_s _dastardosRewardPests;  // +0x175C
  entityStrategyPinataAnimalDastardosTalkToRuffians_s _dastardosTalkToRuffians;  // +0x1764
  entityStrategyPinataAnimalGroom_s _groom;                                // +0x1774
  entityStrategyPinataAnimalTarget_s _pickFight;                           // +0x1778
  entityStrategyPinataAnimalRuffianFreeHelper_s _ruffianFreeHelper;        // +0x177C
  entityStrategyPinataAnimalBurning_s _burning;                            // +0x1784
  entityStrategyPinataAnimalVandalise_s _vandalise;                        // +0x1788
  entityStrategyPinataAnimalSteal_s _steal;                                // +0x17A0
  entityStrategyPinataAnimalBuild_s _build;                                // +0x1870
  entityStrategyPinataAnimalDastardosGiveOrdersToRuffians_s _dastardosGiveOrdersToRuffians;  // +0x1874
  entityStrategyPinataAnimalBeingGivenMoney_s _beingGivenMoney;            // +0x188C
  entityStrategyPinataAnimalSpecialAbility_s _specialAbility;              // +0x18A8
  entityStrategyPinataAnimalTarget_s _specialAbilityAuto;                  // +0x18B0
  entityStrategyPinataAnimalStoredWp_s _getRomanceSweets;                  // +0x18B4
  entityStrategyPinataAnimalTarget_s _trampleRuffian;                      // +0x18C0
  entityStrategyPinataAnimalFlyAround_s _flyAround;                        // +0x18C4
  entityStrategyPinataAnimalHelperAlert_s _helperAlert;                    // +0x18CC
  entityStrategyPinataAnimalExcludedSurfacePanic_s _excludedSurfacePanic;  // +0x18D0
  entityStrategyPinataAnimalInPlayerFocus_s _inPlayerFocus;                // +0x18DC
  entityStrategyPinataAnimalImmobilised_s _immobilised;                    // +0x18E0
  entityStrategyPinataAnimalPestBreakProduce_s _pestBreakProduce;          // +0x18E4
  entityStrategyPinataAnimalPestFillInPond_s _pestFillInPond;              // +0x18F0
  entityStrategyPinataAnimalPestRemoveSurface_s _pestRemoveSurface;        // +0x1904
  entityStrategyPinataAnimalRoamSubGarden_s _roamSubGarden;                // +0x1918
  entityStrategyPinataAnimalGetCaught_s _getCaught;                        // +0x1940
  entityStrategyPinataAnimalPerformTrick_s _performTrick;                  // +0x198C
  entityStrategyPinataAnimalUseToyPod_s _useToyPod;                        // +0x1990
  entityStrategyPinataAnimalCollectCoins_s _collectCoins;                  // +0x1998
  entityStrategyPinataAnimalTurnAnimalIntoCoins_s _turnAnimalIntoCoins;    // +0x19B0
  uint8_t unknown_19B4[4];                                                 // +0x19B4
  entityStrategyLoadUnit_u propLoadUnit;                                   // +0x19B8 not saved: the assets of a prop a strategy makes (HelperGiveProp, Seedos)
  union {                                                                  // +0x1B90 not saved
    uint32_t quoteRetryTicks;  // Tinker and the doctor: ticks until the quote is offered again
    uint32_t droppingsMade;    // CoughUpSweet: the droppings made
  };
  entityStrategyPinataAnimalSharedPersistentData_s sharedPersistentData;   // +0x1B94
  uint32_t isUnavailableForInteractionExtra;                               // +0x1BA0
  uint32_t dontSwapTargetHandles;                                          // +0x1BA4 also set once a sub selector picked a strategy
  float restTimer;                                                         // +0x1BA8
  uint32_t isBeingDirectedTo;                                              // +0x1BAC
  uint32_t sceneEnded;                                                     // +0x1BB0
  uint8_t unknown_1BB4[4];                                                 // +0x1BB4
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStrategyPinataAnimalIdParams_s) == 64 && offsetof(entityStrategyPinataSelectorEntry_s, required) == 52);
static_assert(sizeof(entityStrategyPinataSelectorEntry_s) == 356 && sizeof(entityStrategyPinataSelector_s) == 36);
static_assert(sizeof(entityStrategyPinataAnimalTalkToPlayer_s) == 228 && sizeof(entityStrategyPinataAnimalSmash_s) == 488);
static_assert(sizeof(entityStrategyPinataAnimalEat_s) == 76 && sizeof(entityStrategyPinataAnimalMove_s) == 200);
static_assert(sizeof(entityStrategyPinataAnimalEvolve_s) == 520 && sizeof(entityStrategyPinataAnimalBecomeResident_s) == 108);
static_assert(sizeof(entityStrategyPinataAnimalPestSelectBehaviour_s) == 116 && sizeof(entityStrategyPinataAnimalPlayCommon_s) == 112);
static_assert(sizeof(entityStrategyPinataAnimalExercise_s) == 172 && sizeof(entityStrategyPinataAnimalSteal_s) == 208);
static_assert(sizeof(entityStrategyPinataAnimalMoveContext_s) == 84 && sizeof(entityStrategyPinataAnimalDirected_s) == 124);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, _selectorTryToDoTargets) == 1676 && offsetof(entityStrategyPinataAnimalInst_s, _talkToPlayer) == 1784);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, _recreation) == 2048 && offsetof(entityStrategyPinataAnimalInst_s, _pestSelectBehaviour) == 2328);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, _subGardenSelectBehaviour) == 2600 && offsetof(entityStrategyPinataAnimalInst_s, _directed) == 2724);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, _smash) == 3208 && offsetof(entityStrategyPinataAnimalInst_s, _move) == 3948);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, _exit) == 4160 && offsetof(entityStrategyPinataAnimalInst_s, _evolve) == 4384);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, subState) == 4904 && offsetof(entityStrategyPinataAnimalInst_s, _goHome) == 5012);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, _home) == 5356 && offsetof(entityStrategyPinataAnimalInst_s, _guard) == 5632);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, _steal) == 6048 && offsetof(entityStrategyPinataAnimalInst_s, _getCaught) == 6464);
static_assert(offsetof(entityStrategyPinataAnimalInst_s, sharedPersistentData) == 7060 && sizeof(entityStrategyPinataAnimalInst_s) == 7096);
#endif

}  // namespace detip::native::entity
