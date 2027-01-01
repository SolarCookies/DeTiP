#pragma once

// pinataactor, native (stage 2): the pinata actor, an actor with a pinata's juice, speech, accessories and garden
// state, and its body (stage 1 game/pinataactor/pinataactor_types.h and the offsets the stage 1 pinataactor files name).
// A pinata actor is 4464 bytes on the guest (pinataactor meGetSize, 825055C0), its parameters 1288; its body 1480
// (pinataactorBody meGetSize, 82500F80).
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the
// comments and unknown_NN padding for what is not pinned yet. As the actor's own part follows the avatar's, the pinata
// actor's own part (pinataactorInst_s, guest +0xAA0 on) follows the actor's: PinataActorOf (pinataactor_support.h)
// finds it. The body is whole: an actorBodyInst_s and the pinata body's own fields.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "ml/ml_types.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/asset/asset_types.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinataactor/pinataactor_types_pending.h"

namespace detip::native::pinataactor {

struct pinataactorSpeechbankInst_s;

// statsAvatarAccessory_Bonus_e: the accessory bonuses an actor sums.
inline constexpr uint32_t kBonusCount = 9;
inline constexpr uint32_t kBonusImmortality = 6;  // a flag: any accessory with it makes the actor immortal

// The bytes of the talk to player data and of the accessory workspace (pinataactorInst_Serialise).
inline constexpr uint32_t kTalkToPlayerDataSize = 180;

// pinataactorAccessories_s (name proposed): the accessories an actor wears (16 bytes).
struct pinataactorAccessories_s {
  Ptr<avatar::avatarInst_s> actor;
  int32_t tag;  // the actor's tag, set by the actor's constructor
  Ptr<ds::dsList_s> list;  // pinataactorAccessory_s blocks
  uint8_t unknown_0C[4];
};

// The events whose requirement counts the actor keeps (664 to 677).
inline constexpr uint32_t kRequirementEventFirst = 664;
inline constexpr uint32_t kRequirementEventCount = 14;

// The stats bundles' load unit, which the guest holds in place in its 472 bytes. The native unit is smaller in 32 bit
// pointer mode, so the guest's room is kept around it.
inline constexpr uint32_t kGuestLoadUnitSize = 472;

union pinataactorLoadUnit_u {
  asset::assetDbPackageManagerLoadUnit_s unit;
  uint8_t guestBytes[kGuestLoadUnitSize];
};

// pinataactorInst_s: a pinata actor's own fields, guest +0xAA0 to +0x1170, after its actor part (offsets from
// pinataactorInst_Serialise, 82508638, and the pinataactor files).
struct pinataactorInst_s {
  pinatajuice::pinatajuiceInst_s juice;                  // +0xAA0 the avatar's juice pointer (+120) points here
  uint32_t stateTransitionGoalPending;                   // +0xDE8 the tick adds the state transition goal
  uint8_t unknown_DEC[8];                                // +0xDEC
  int32_t stateTransitionGoal;                           // +0xDF4 supportPinataActorStateTransition_e the goal is named after
  Ptr<pinataactorSpeechbankInst_s> speechbank;           // +0xDF8 a helper's, else null
  int32_t accessoryBonuses[kBonusCount];                 // +0xDFC by statsAvatarAccessory_Bonus_e
  ds::dsLinkedListNode_s mateReqsMetSentinel;            // +0xE20
  ds::dsLinkedListNode_s resideReqsSentinel;             // +0xE28
  uint32_t canMate;                                      // +0xE30
  uint32_t canEvolveType;                                // +0xE34
  uint32_t isOccupyingVirtualSpace;                      // +0xE38
  float resColBlendTimer;                                // +0xE3C rises while the pinata is not held; the model's light scalar
  float sickColBlendTimer;                               // +0xE40 rises while the juice's health is under 0.5
  float variantColBlendTimer;                            // +0xE44 rises for a variant
  float desiredLightScalar;                              // +0xE48 the tint's target
  float lightScalar;                                     // +0xE4C the tint
  uint32_t usingLightScalar;                             // +0xE50 the tint is moving
  float angryAmount;                                     // +0xE54 the hurt colour's blend
  uint32_t shouldGeneratorSaveDetails;                   // +0xE58 the garden stores its memories when it leaves
  Ptr<scene::scenePinataTrigger_s> trigger;              // +0xE5C
  Ptr<scene::scenePinataTriggerAvatar_s> triggerActivator;  // +0xE60 an avatar trigger
  support::supportPinataTalkToPlayerData_s talkToPlayerData;  // +0xE64
  ds::dsList2_s ignoreList;                              // +0xF18 avatars (4 byte blocks)
  uint32_t rampageHits;                                  // +0xF2C
  uint8_t requirementEventCounts[kRequirementEventCount];  // +0xF30 per event from 664: the requirement sets that need it
  uint8_t tickSlot;                                      // +0xF3E 1 to 127, from the scene's counter at +19
  uint8_t mateTick;                                      // +0xF3F 1 to 127, from the scene's counter at +11
  uint8_t unknown_F40[8];                                // +0xF40
  pinataactorLoadUnit_u loadUnit;                        // +0xF48 the stats bundles
  pinataactorAccessories_s accessoryWorkspace;           // +0x1120
  uint8_t unknown_1130[4];                               // +0x1130
  live::liveSupportStringVerify_s stringVerify;          // +0x1134 a rename's check
};

// pinataactorParams_s: a pinata actor's own parameters, guest +0x3E8 to +0x508, after its actor parameters.
struct pinataactorParams_s {
  char strategyAid[actor::kAidTextSize];          // +0x3E8 an aid of the strategy to use, when it is one
  pinatajuice::pinatajuiceCreateParams_s juice;   // +0x468 what the juice is made from
  uint8_t unknown_488[0x80];                      // +0x488
};

// The pinata actor's body, pinataactorBodyInst_s, and its parameters are in pinataactor_body_types.h.

// The pinata classes (objDefId_e) and the pinata actor's class table, which is the actor's.
inline constexpr int32_t kDefIdPinataActor = 19;
inline constexpr int32_t kDefIdPinataActorBody = 20;
inline constexpr int32_t kDefIdPinataActorStrategy = 21;

using pinataactorFunc_s = actor::actorFunc_s;

// The pinata body's flag bytes the actor files read, by their offset into pinataactorBodyInst_s.flags (the guest's
// body offset less 0x410). The two feelings' bytes come from the entity flag table (0x82BD4B08, its words at +1120 and
// +2240).
inline constexpr uint32_t kBodyFlagSick = 8;            // +0x418
inline constexpr uint32_t kBodyFlagNoFeeling3 = 68;     // +0x454 set once the juice has no feeling 3
inline constexpr uint32_t kBodyFlagTalkPending = 71;    // +0x457
inline constexpr uint32_t kBodyFlagFading = 73;         // +0x459 a colour fade moved this tick
inline constexpr uint32_t kBodyFlagWantResident = 80;   // +0x460 the pinata wants to live in the garden
inline constexpr uint32_t kBodyFlagHungry = 82;         // +0x462
inline constexpr uint32_t kBodyFlag1155 = 115;          // +0x483 (in focus, or being paid, in other files)
inline constexpr uint32_t kBodyFlagFeelingRandy = 125;  // +0x48D
inline constexpr uint32_t kBodyFlagNotifyGarden = 143;  // +0x49F the garden is told of the juice when the actor leaves
inline constexpr uint32_t kBodyFlagFeeling14 = 146;     // +0x4A2
inline constexpr uint32_t kBodyFlagInFight = 147;       // +0x4A3

// The messages the pinata actor reads that carry more than plain words (names proposed). Every other message the
// handler reads is a run of words after its id (pinataactorMsgWords_s).
struct pinataactorMsgWords_s {
  obj::objMsg_s head;
  uint32_t arg[7];  // the words at +4 to +28
};

// 160 (an avatar removed), 189, 317, 318 and 595: an avatar.
struct pinataactorMsgAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

// 323 and 324: a gate that moved or changed, as the actor reads the scene's trigger messages (scenePinataMsgTrigger_s,
// game/scene/scene_pinata_astar_types.h): the trigger (+4), the trigger's avatar, here the gate (+8), and the avatar that
// set it off (+12). Natively the fields are pointers, so the layout must be the sender's own.
struct pinataactorMsgGate_s {
  obj::objMsg_s head;
  Ptr<void> trigger;
  Ptr<avatar::avatarInst_s> gate;
  Ptr<avatar::avatarInst_s> activator;
};

// 124: a live message of the actor's copy on another box, its bit offset and its id.
struct pinataactorMsgLive_s {
  obj::objMsg_s head;
  Ptr<live::liveMsg_s> msg;
  uint32_t offset;  // the bit the message's data starts at
  const void* sender;  // the address of the box that sent it
  uint16_t liveId;  // gameLiveMessageId
  uint8_t unknown_12[2];
};

// 48: the aid of the actor's stats asset, filled in.
struct pinataactorMsgBundleAidHash_s {
  obj::objMsg_s head;
  uint32_t unknown_04;
  uint8_t aid[obj::kAidSize];
};

// 295: an ability used: its id (the first word of what the ability points at), answered, and the amount.
struct pinataactorMsgAbilityUse_s {
  obj::objMsg_s head;
  Ptr<const int32_t> ability;
  Ptr<avatar::avatarInst_s> trigger;
  uint32_t answered;
  uint32_t unknown_10;
  uint32_t amount;
};

// 475: the fight ability, filled in (a byte at +4).
struct pinataactorMsgFightAbility_s {
  obj::objMsg_s head;
  uint8_t fightAbility;
  uint8_t unknown_05[3];
};

// 547: a pinata that wants to live in the garden answers with itself.
struct pinataactorMsgResidentPinata_s {
  obj::objMsg_s head;
  uint32_t found;
  Ptr<avatar::avatarInst_s> actor;
};

// 446, sent: a float answer (above 0 raises the angry amount).
struct pinataactorMsgFloat_s {
  obj::objMsg_s head;
  float value;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(pinataactorAccessories_s) == 16 && sizeof(pinataactorMsgLive_s) == 20 && sizeof(pinataactorMsgAbilityUse_s) == 24);
static_assert(sizeof(pinataactorInst_s) == 0x1170 - 0xAA0 && offsetof(pinataactorInst_s, speechbank) == 0xDF8 - 0xAA0);
static_assert(offsetof(pinataactorInst_s, mateReqsMetSentinel) == 0xE20 - 0xAA0 && offsetof(pinataactorInst_s, talkToPlayerData) == 0xE64 - 0xAA0);
static_assert(offsetof(pinataactorInst_s, ignoreList) == 0xF18 - 0xAA0 && offsetof(pinataactorInst_s, mateTick) == 0xF3F - 0xAA0);
static_assert(offsetof(pinataactorInst_s, loadUnit) == 0xF48 - 0xAA0 && offsetof(pinataactorInst_s, accessoryWorkspace) == 0x1120 - 0xAA0);
static_assert(offsetof(pinataactorInst_s, stringVerify) == 0x1134 - 0xAA0);
static_assert(sizeof(pinataactorParams_s) == 0x508 - 0x3E8 && offsetof(pinataactorParams_s, juice) == 0x468 - 0x3E8);
#endif

// pinataactorCountFollowingBabies_s: the babies counter's data (three words on the original's stack): 1, the count so far
// and the parent's juice.
struct pinataactorCountFollowingBabies_s {
  uint32_t one;
  int32_t count;
  Ptr<void> juice;
};

}  // namespace detip::native::pinataactor
