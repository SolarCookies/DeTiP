#pragma once

// bif, the built in flora, native (stage 2): the structures of stage 1 game/bif/bif_types.h on host data, with the
// part classes stage 1 reaches by offset (the groups, branches, buds, heads, produce points, perch paths, vegetable
// boosts and vegetables, their parameters and state blocks) and the spec parser named here.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr and every guest
// function pointer an Fn (native_ptr.h), so in 32 bit pointer mode the sizes and offsets are the guest's (checked
// below). The part classes start with the obj module's headers (obj::objInst_s, objParams_s and objFunc_s). Names
// follow the beta PDB and the serialisers where they have them; the others are proposed from what the code does.
//
// Asset records: a plant's growth description is the bifspecpinata loader's record (dbBifSpecItem_s and the structs
// before it, with the head's times bifPartHeadStats_s), filled by name from the installed json. The colour
// displacement, lifespan and watermeter specs are record structs too (bifColourDispSpec_s, bifWatermeterSpec_s): the
// lifespan's spec is the stats records' own (game/stats/stats_types.h), and the colour displacement and watermeter
// specs are made from theirs.

#include <cstddef>
#include <cstdint>

#include "game/anim/anim_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;     // an object in the world: a plant, a bud, a flower head

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbLocatorUnit_s;  // a locator of a model
struct dbModel_s;       // a model asset

}  // namespace detip::native::db

namespace detip::native::game {

struct gameIdPatchupTask_s;  // a task that finds an object again by its game id once it exists

}  // namespace detip::native::game

namespace detip::native::scene {

struct scenePinataFoodSource_s;  // a food source of the pinata garden

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream

}  // namespace detip::native::serialise

namespace detip::native::support {

struct supportPinataAvatarProducePoint_s;  // a produce point's producer (game/support/support_pinata_avatar_types.h)
struct supportPinataBifJournalData_s;      // the bif journal a done spec walk adds its parts to

}  // namespace detip::native::support

namespace detip::native::bif {

// The bytes of an assetId_s.
inline constexpr uint32_t kAidSize = 8;

// bifAnim_s: one animation a part plays on its owner's mixer (bifAnim_Serialise, 822B1918, gives it 144 bytes).
struct bifAnim_s {
  char ownerAvatarName[48];
  char animAidStem[48];
  uint8_t animationAid[kAidSize];       // assetId_s
  uint8_t animationEventAid[kAidSize];  // assetId_s
  Ptr<anim::animMixer_s> mixer;         // the owner's mixer
  uint32_t animStreamId;                // the stream it plays on
  float animCycleDurationScale;
  ml::mlVec2 animCycleDurationVariation;  // the random start offset range, in cycles
  uint32_t blendMode;
  uint32_t startAnimsOnDemand;
  uint32_t useRandomVariation;
};

// bifAnimState_s: what bifAnimStateDump saves of an anim for a net sync or a restore. The state blocks copy 48 bytes
// of it; the dump never writes the last word.
struct bifAnimState_s {
  uint8_t animationAid[kAidSize];       // assetId_s
  uint8_t animationEventAid[kAidSize];  // assetId_s
  float position;
  float speedAsDuration;
  uint32_t started;
  uint32_t paused;
  uint32_t forced;  // dumped with the force flag: restored started and unpaused
  uint32_t useRandomVariation;
  uint32_t unknown_28;  // always cleared
  uint32_t unknown_2C;  // never written by the dump
};

// bifColourDispReason_s: a displacement target of the owner's model (its low byte) and the seconds a blend to it takes.
struct bifColourDispReason_s {
  uint32_t displacement;
  float blendTime;
};

// bifColourDispSpec_s: a colour displacement's spec, an asset record (a flower head's stats at +840 has one): the six
// reasons and the blend time of a change the watermeter makes (52 bytes).
struct bifColourDispSpec_s {
  bifColourDispReason_s reasons[6];
  float watermeterBlendTime;
};

// bifColourDisp_s: a part's colour displacement between two targets of its model (bifColourDispCreate allocates 68
// bytes and copies the spec to +0x10).
struct bifColourDisp_s {
  Ptr<avatar::avatarInst_s> owner;  // the owning avatar
  float blendTimer;                 // seconds of the blend left (tested as a word for nonzero)
  uint32_t originReason;
  uint32_t targetReason;
  bifColourDispSpec_s spec;  // reasons and watermeterBlendTime
};

// bifLifespanSpec_s: a lifespan's spec, the lifespan record of a plant's, tree's or vegetable's stats
// (stats::bifLifespanStats_s, game/stats/stats_types.h), which the lifespan points at: the time from mature to old age
// (oldAgeTime) and the time a part lasts on an excluded surface (excludedSurfaceTime).
using bifLifespanSpec_s = stats::bifLifespanStats_s;

// bifLifespan_s: a part's age and the timers of the stages it goes through (bifLifespan_Serialise, 822B2BF8, gives it
// 52 bytes).
struct bifLifespan_s {
  Ptr<avatar::avatarInst_s> owner;  // the owning avatar
  float growthTime;
  float bestPossibleGrowthTime;
  float standardGrowthTime;
  float timeUntilOldAge;
  float timeUntilDieing;
  float timeUntilDead;
  float excludedSurfaceTime;
  float deadTimerDuration;
  int32_t mode;  // kLifespan*
  int32_t prevMode;
  Ptr<const bifLifespanSpec_s> spec;
  uint32_t cheatFlags;  // kNeverAges
};

// The lifespan's modes.
inline constexpr int32_t kLifespanGrowing = 1;
inline constexpr int32_t kLifespanMature = 2;
inline constexpr int32_t kLifespanOld = 3;
inline constexpr int32_t kLifespanDieing = 4;
inline constexpr int32_t kLifespanExcludedSurface = 5;

// The cheat flag that stops a part ageing.
inline constexpr uint32_t kNeverAges = 0x80000000u;

// bifFactory_s: the part factory (bifFactory_Serialise, 822B2440, gives it 12 bytes).
struct bifFactory_s {
  uint32_t nextUid;
  uint32_t partsInExistanceCount;
  Ptr<serialise::serialiseStream_s> stream;  // the stream parts are read from while a garden loads
};

// bifWatermeterSpec_s: a watermeter's spec, an asset record (52 bytes): the starting level, the out rate, the amount a
// watering adds, the level draining stops at, the levels the adding and draining change at, and their factors.
struct bifWatermeterSpec_s {
  float startLevel;  // stage 1's unknown_08
  float outRate;     // stage 1's unknown_0C
  float waterPerDose;
  float minLevel;
  float levels[7];    // the thresholds (the colour displacement compares minLevel and these)
  int32_t lowFactor;  // a dose below levels[0] counts this many times
  int32_t midFactor;  // a dose below levels[1]
};

// bifCatalystItems_s: a plant's catalyst items, an asset record (4 bytes; the stats' miscAid,
// aid_misc_pinata_avatar_bif_<plant>, the misc kind "plant catalysts"): the catalyst kinds the plant takes, a bit each.
// meGetCatalystItemCount reads it into the plant's catalystMask; the journal and the avatar viewer show it as the
// plant's catalyst requirements.
struct bifCatalystItems_s {
  uint32_t catalystMask;
};

static_assert(sizeof(bifCatalystItems_s) == 4);

// bifWatermeter_s: how much water a plant has (bifWatermeter_Serialise, 822BEC50, gives it 72 bytes).
struct bifWatermeter_s {
  float level;
  float prevLevel;
  bifWatermeterSpec_s spec;
  float waterAddedThisTickCount;
  float waterOutRate;
  Ptr<avatar::avatarInst_s> owner;  // the owning avatar
};

// bifPartInst_s: what every plant part instance starts with (bifPartInst_Serialise, 822BD010, gives it 152 bytes;
// bifPart_meGetSize reports the same).
struct bifPartInst_s {
  obj::objInst_s inst;
  ds::dsLinkedListNode_s childLink;  // its link in its group's child list (stage 1's unknown_68)
  ds::dsLinkedListNode_s groupLink;  // its link in a spec's group list (stage 1's unknown_70)
  Ptr<bifPartInst_s> parent;         // the part group it hangs from
  Ptr<avatar::avatarInst_s> owner;   // the plant's avatar
  uint32_t uid;                      // given by the factory
  int32_t growthStage;
  float progress;
  uint32_t isFullyGrown;
  uint32_t isStunted;
  uint32_t hasChanged;
};

// bifPartParams_s: a part's parameters (bifPart_meGetSize reports 192 bytes).
struct bifPartParams_s {
  obj::objParams_s params;
  Ptr<avatar::avatarInst_s> owner;
  int32_t growthStage;
};

// bifPartState_s: what a part's StateDump allocates (24 bytes): its size, its tag and its growth. The derived parts'
// blocks start with it.
struct bifPartState_s {
  uint32_t size;
  uint32_t tag;  // objTag_e
  uint32_t uid;
  uint32_t isFullyGrown;
  uint32_t isStunted;
  float progress;
};

// What a part class's own table slots are.
using bifPartTickFunc = void (*)(bifPartInst_s* part);
using bifPartGetFirstChildFunc = bifPartInst_s* (*)(bifPartInst_s* group, uint32_t list);
using bifPartGetNextChildFunc = bifPartInst_s* (*)(bifPartInst_s* group, bifPartInst_s* child);
using bifPartAddChildFunc = void (*)(bifPartInst_s* group, bifPartInst_s* child, uint32_t list);
using bifPartRemoveChildFunc = void (*)(bifPartInst_s* child);
using bifPartStateRestoreFunc = void (*)(bifPartInst_s* part, const bifPartState_s* state);
using bifPartStateDumpFunc = bifPartState_s* (*)(bifPartInst_s* part);
using bifPartCalculateProgressFunc = float (*)(bifPartInst_s* part);
using bifPartTickChildrenFunc = void (*)(bifPartInst_s* group);

// bifPartFunc_s: a part class's function table (bifPartClassFuncInit, 822BCC80): the obj slots, then the part's own.
struct bifPartFunc_s {
  obj::objFunc_s __objFunc;
  Fn<bifPartTickFunc> tick;
  Fn<bifPartGetFirstChildFunc> getFirstChild;
  Fn<bifPartGetNextChildFunc> getNextChild;
  Fn<bifPartAddChildFunc> addChild;
  Fn<bifPartRemoveChildFunc> removeChild;
  Fn<bifPartStateRestoreFunc> stateRestore;
  Fn<bifPartStateDumpFunc> stateDump;
  Fn<bifPartCalculateProgressFunc> calculateProgress;
};

// bifPartGroupFunc_s: a part group class's function table (bifPartGroupClassFuncInit, 822B78B8): the part's, then the
// group's tick of its children.
struct bifPartGroupFunc_s {
  bifPartFunc_s __bifPartFunc;
  Fn<bifPartTickChildrenFunc> tickChildren;
};

// The part messages (objMsg_s ids) every part answers or sends.
inline constexpr uint32_t kMsgPartIsFullyGrown = 384;
inline constexpr uint32_t kMsgPartIsStunted = 385;
inline constexpr uint32_t kMsgPartFullyGrown = 386;
inline constexpr uint32_t kMsgPartStunted = 387;
inline constexpr uint32_t kMsgPartFindByUid = 428;

// bifMsgWord_u: a word of a bif message, an integer or a float by the message.
union bifMsgWord_u {
  uint32_t u;
  int32_t i;
  float f;
};

// bifMsg_s: the messages the plant parts pass among themselves and to their owner, as far as they hold numbers: the
// answer or the sender's uid (+4), the pass flag a child clears to stop an echo (+8), a growth stage (+12) and the
// message's own words from +16. The messages that carry an address have their own structs below.
struct bifMsg_s {
  obj::objMsg_s header;
  bifMsgWord_u value;
  uint32_t pass;
  bifMsgWord_u growthStage;
  bifMsgWord_u arg[6];
};

// bifMsgReply_s: a message whose answer is an address (+4): the factory (462), a branch's anim (433), a head's food
// source (269), the avatar removed (160).
template <typename T>
struct bifMsgReply_s {
  obj::objMsg_s header;
  Ptr<T> reply;
};

// bifMsgFindByUid_s (428): the part of a uid (+16) answers with itself (+20).
struct bifMsgFindByUid_s {
  obj::objMsg_s header;
  uint32_t value;
  uint32_t pass;
  uint32_t growthStage;
  uint32_t uid;
  Ptr<bifPartInst_s> part;
};

// bifMsgFindByAid_s (382): the branch playing an aid (+16) answers with itself (+24).
struct bifMsgFindByAid_s {
  obj::objMsg_s header;
  uint32_t value;
  uint32_t pass;
  uint32_t growthStage;
  uint8_t aid[kAidSize];
  Ptr<bifPartInst_s> branch;
};

// bifMsgFindByVertexPath_s (383): the branch of a vertex path uid (+16) answers with itself (+20).
struct bifMsgFindByVertexPath_s {
  obj::objMsg_s header;
  uint32_t value;
  uint32_t pass;
  uint32_t growthStage;
  int32_t vertexPathBifUID;
  Ptr<bifPartInst_s> branch;
};

// bifMsgCatalyst_s (398): a catalyst for a growth stage (+28) in a scene (+24), with a mask (+32) a part sets when it
// takes it.
struct bifMsgCatalyst_s {
  obj::objMsg_s header;
  uint32_t value;
  uint32_t pass;
  uint32_t growthStage;
  uint8_t unknown_10[8];
  Ptr<app::appScene_s> scene;
  int32_t stage;
  uint32_t mask;
};

// bifMsgFoodSource_s (424): a food source eaten (+16), passed on to the parts while pass stays set.
struct bifMsgFoodSource_s {
  obj::objMsg_s header;
  uint32_t value;
  uint32_t pass;
  uint32_t growthStage;
  Ptr<scene::scenePinataFoodSource_s> foodSource;
};

// bifMsgPlayAnim_s (410): the aid a head plays (+16).
struct bifMsgPlayAnim_s {
  obj::objMsg_s header;
  uint32_t value;
  uint32_t pass;
  uint32_t growthStage;
  Ptr<const uint8_t> aid;
};

// bifMsgAttacked_s (455): the impact (supportPinataMsgImpact_s) as a plant's parts read it: what hit, where from and the
// projectile (pointers the parts do not read, which natively take 8 bytes each, so they are not the routing words of
// the other bif messages), the attack (+16, 9 drops seeds and marks +20), its flags (+24) and the attacker (+32).
struct bifMsgAttacked_s {
  obj::objMsg_s header;
  Ptr<void> from;
  Ptr<const void> pos;
  Ptr<void> part;
  int32_t attack;
  uint32_t taken;
  uint32_t flags;
  uint8_t unknown_1C[4];
  Ptr<obj::objInst_s> attacker;
};

// bifMsgProducer_s (426, 427): a produce point of a uid (+16) and an item put in its producer, or its producer
// answered (+20).
struct bifMsgProducer_s {
  obj::objMsg_s header;
  uint32_t value;
  uint32_t pass;
  uint32_t growthStage;
  uint32_t uid;
  Ptr<void> item;
};

// bifMsgLocator_s (396): a bud's locator id, or the index a section parent gives a branch: the halfword at +4.
struct bifMsgLocator_s {
  obj::objMsg_s header;
  uint16_t locatorId;
  uint8_t unknown_06[2];
};

// bifMsgAction_s (11): an action done to the plant (+12): its type is the halfword at +8 of it.
struct bifMsgActionData_s {
  uint8_t unknown_00[8];
  uint16_t type;
};

struct bifMsgAction_s {
  obj::objMsg_s header;
  uint8_t unknown_04[8];
  Ptr<const bifMsgActionData_s> action;
};

// bifPartGroupInst_s: a part with children (bifPartGroup_meGetSize reports 192 bytes): five child lists.
inline constexpr uint32_t kChildLists = 5;

struct bifPartGroupInst_s {
  bifPartInst_s __bifPart;
  ds::dsLinkedListNode_s children[kChildLists];  // the list heads: nextPtr is the first child's link
};

// bifPartGroupBranchExtremity_s: a branch's extremity, the joint at its tip that checks what it grows into (its
// serialiser, 822B3608, gives it 28 bytes).
struct bifPartGroupBranchExtremity_s {
  Ptr<avatar::avatarInst_s> parentAvatar;
  int16_t jointRef;
  uint8_t unknown_06[2];
  uint32_t jointId;  // the bone of jointRef in the model, 255 for none
  Ptr<const db::dbModel_s> databaseModel;
  uint32_t checkDiggableSurfaceHits;
  uint32_t isBlocked;
  uint32_t stuntingMask;  // the collision kinds it tests
};

// bifPartGroupBranchEmitter_s: a branch's water effect (its serialiser, 822B3218, gives it 32 bytes).
struct bifPartGroupBranchEmitter_s {
  uint8_t effectAid[kAidSize];      // assetId_s
  Ptr<avatar::avatarInst_s> avatar;  // its scene holds the effect
  uint16_t count;                   // 0 for no effect
  uint8_t unknown_0E[2];
  int32_t handle;    // the effect's emitter slot, -1 for none
  float rateDry;     // the release rate at no water
  float rateWet;     // and at full water
  float rate;        // the rate set, -1 for none yet
};

// bifPartGroupBranchInst_s: a branch (bifPartGroupBranch_meGetSize reports 552 bytes).
struct bifPartGroupBranchInst_s {
  bifPartGroupInst_s __bifPartGroup;
  bifAnim_s anim;
  uint8_t afterHiddenAid[kAidSize];  // the anim played once the hidden mode (7) ends; 0 for none
  int32_t prevMode;
  int32_t mode;
  int32_t wantedMode;
  int32_t modeLastTick;
  char idDescriptor[48];  // the variant part of the anim's aid
  int32_t progressStage;
  float progressToCatchUpTo;
  uint32_t receivedCatalyst;
  bifPartGroupBranchExtremity_s extremity;
  float extremityTimer;
  float extremityTickInterval;
  uint32_t checkDiggableSurfaceHits;
  uint8_t unknown_1CC[4];
  bifPartGroupBranchEmitter_s emitter;
  int32_t vertexPathBifUID;
  float growSpeed;          // the anim speed while it grows
  float hiddenSpeed;        // the anim speed of the hidden anim
  uint32_t stopWhenGrown;   // the anim stops once grown, its progress left at -1
  uint32_t keepAnimOnClient;  // a client keeps the anim playing once grown
  float progressStart;
  float progressFinish;
  uint32_t needsCatalyst;   // the branch only grows on a catalyst
  int32_t ownersValue;      // added to the owner's value once grown
  uint32_t shouldExposePerchPath;
  uint32_t shouldIgnoreProgressUpdate;
  uint32_t visibleMsgReceived;
  uint8_t unknown_220[8];
};

// The branch's modes.
inline constexpr int32_t kBranchModeStart = 1;
inline constexpr int32_t kBranchModeGrowing = 2;
inline constexpr int32_t kBranchModeCatchUp = 3;
inline constexpr int32_t kBranchModeWilting = 4;
inline constexpr int32_t kBranchModePaused = 5;
inline constexpr int32_t kBranchModeWaiting = 6;
inline constexpr int32_t kBranchModeHidden = 7;
inline constexpr int32_t kBranchModeGrown = 8;
inline constexpr int32_t kBranchModeGrownCatchUp = 9;
inline constexpr int32_t kBranchModeStunted = 10;
inline constexpr int32_t kBranchModeSetCycle = 11;

// bifAnimParams_s: the anim parameters meMakeBifAnimParams fills at +192 of a part's parameters (40 bytes).
struct bifAnimParams_s {
  Ptr<const char> ownerAvatarName;
  Ptr<const char> animAidStem;
  Ptr<const uint8_t> animationAid;
  Ptr<const uint8_t> animationEventAid;
  Ptr<anim::animMixer_s> mixer;
  uint32_t animStreamId;
  float animSpeed;
  ml::mlVec2 animCycleDurationVariation;
  uint32_t startAnimsOnDemand;
};

// bifPartGroupBranchParams_s: a branch's parameters (312 bytes).
struct bifPartGroupBranchParams_s {
  bifPartParams_s __bifPart;
  bifAnimParams_s anim;
  Ptr<const uint8_t> afterHiddenAid;
  int16_t jointRef;
  uint8_t unknown_EE[2];
  uint32_t deeperThanAllowed;  // the parent stack is deeper than the description allows
  float unknown_F4;
  float unknown_F8;
  float extremityTickInterval;
  uint32_t checkDiggableSurfaceHits;
  uint8_t unknown_104[4];
  uint8_t effectAid[kAidSize];
  uint16_t effectCount;
  uint8_t unknown_112[2];
  float rateDry;
  float rateWet;
  int32_t vertexPathBifUID;
  float growSpeed;
  uint8_t unknown_124[4];
  uint32_t stopWhenGrown;
  uint32_t keepAnimOnClient;
  uint32_t needsCatalyst;
  int32_t ownersValue;
};

// bifPartGroupBranchState_s: a branch's state block (104 bytes).
struct bifPartGroupBranchState_s {
  bifPartState_s common;
  bifAnimState_s anim;
  int32_t mode;
  uint32_t progressStage;  // its low byte
  uint8_t unknown_50[4];
  float progressToCatchUpTo;
  float extremityTimer;
  uint32_t isFullyGrown;
  uint8_t unknown_60[8];
};

// bifPartGroupBudInst_s: a bud (bifPartGroupBud_meGetSize reports 248 bytes).
struct bifPartGroupBudInst_s {
  bifPartGroupInst_s __bifPartGroup;
  int32_t tag;  // the bud avatar's tag
  int32_t mode;
  int32_t prevMode;
  Ptr<const db::dbLocatorUnit_s> locator;  // the owner's locator it grows at
  uint16_t locatorId;
  uint8_t unknown_D2[2];
  Ptr<avatar::avatarInst_s> budAvatar;
  Ptr<game::gameIdPatchupTask_s> patchupTask;
  uint32_t awaitsCatalyst;  // the bud only grows on a catalyst
  uint32_t receivedCatalyst;
  float budData;            // a float the bud avatar takes
  float parentAnimCycleProgress;
  Ptr<app::appScene_s> scene;
  uint32_t catalystMask;    // the catalysts it takes, 0 for any
  uint8_t unknown_F4[4];
};

// The bud's modes.
inline constexpr int32_t kBudModeStart = 1;
inline constexpr int32_t kBudModeGrowing = 2;
inline constexpr int32_t kBudModeNoAvatar = 3;
inline constexpr int32_t kBudModeUnhappy = 4;
inline constexpr int32_t kBudModeOpen = 5;
inline constexpr int32_t kBudModeOpenB = 6;

// bifPartGroupBudParams_s: a bud's parameters (216 bytes).
struct bifPartGroupBudParams_s {
  bifPartParams_s __bifPart;
  uint16_t locatorId;
  uint8_t unknown_C2[2];
  int32_t tag;
  uint32_t awaitsCatalyst;
  float budData;
  uint32_t catalystMask;
  uint8_t unknown_D4[4];
};

// bifPartGroupBudState_s: a bud's state block (36 bytes).
struct bifPartGroupBudState_s {
  bifPartState_s common;
  int32_t mode;
  obj::gameIdComplete_s avatarId;  // the bud avatar's id, 0 for none
  uint8_t unknown_22[2];
};

// bifPartHeadAnims_s: a head's anims, an aid and its event aid each (80 bytes, from its spec item).
struct bifPartHeadAnimPair_s {
  uint8_t animationAid[kAidSize];
  uint8_t animationEventAid[kAidSize];
};

struct bifPartHeadAnims_s {
  bifPartHeadAnimPair_s bud;
  bifPartHeadAnimPair_s opening;
  bifPartHeadAnimPair_s closing;
  bifPartHeadAnimPair_s start;
  bifPartHeadAnimPair_s fifth;  // played by message 380
};

// bifPartHeadStats_s: a head's times (its template's headStats, copied into the head): how long its bud takes to open,
// the delays of its flower opening and closing, the share they vary by, and the hours its flower is closed.
struct bifPartHeadStatsFlowerClosedPeriod_s {
  float start;   // hours
  float finish;  // hours
};

struct bifPartHeadStats_s {
  float budOpenDuration;
  float flowerOpenDelay;
  float flowerClosedDelay;
  float stateTimerVariation;
  bifPartHeadStatsFlowerClosedPeriod_s flowerClosedPeriod;
};

// bifPartHeadInst_s: a flower head (bifPartHead_meGetSize reports 488 bytes).
struct bifPartHeadInst_s {
  bifPartInst_s __bifPart;
  uint32_t forceOpen;  // an open head stays open through the closed hours
  uint8_t unknown_9C[4];
  bifAnim_s anim;
  bifPartHeadAnims_s anims;
  int32_t animMode;  // which anim plays: 0 bud, 1 opening, 2 closing, 3 start, 4 fifth
  int32_t mode;      // kHeadMode*
  int32_t prevMode;  // the mode an inedible head goes back to
  float budOpenTimer;
  float flowerOpenTimer;
  float flowerClosedTimer;
  uint32_t useJointPosition;  // 0: the food source sits at a joint, else at a locator
  uint16_t joint;
  uint16_t locatorId;
  Ptr<scene::scenePinataFoodSource_s> foodSource;
  uint16_t flowerLocator;  // the owner's locator id the flower head comes off at
  uint16_t seedLocator;    // the locator id its seeds drop towards (and its perch's)
  uint8_t flowerAid[kAidSize];
  Ptr<bifPartInst_s> branch;  // the branch the head grew on
  bifPartHeadStats_s headStats;
  uint32_t modelSwitches;
  int32_t seedTag;    // the seeds' tag, and the first pinata it attracts
  int32_t flowerTag;  // the flower head avatar's tag, and the second
  int32_t perchIdx;   // the owner's perch the head enables, -1 for none
  float willFallIfAttackedTimer;
  uint8_t unknown_1E0[8];
};

// The head's modes.
inline constexpr int32_t kHeadModeStart = 1;
inline constexpr int32_t kHeadModeDropped = 2;
inline constexpr int32_t kHeadModeBud = 3;
inline constexpr int32_t kHeadModeUnhappy = 4;
inline constexpr int32_t kHeadModeWaitToOpen = 5;
inline constexpr int32_t kHeadModeOpening = 6;
inline constexpr int32_t kHeadModeOpen = 7;
inline constexpr int32_t kHeadModeWaitToClose = 8;
inline constexpr int32_t kHeadModeClosed = 9;
inline constexpr int32_t kHeadModeFifth = 10;
inline constexpr int32_t kHeadModeSetCycle = 11;
inline constexpr int32_t kHeadModeInedible = 12;
inline constexpr int32_t kHeadModeReopen = 13;

// bifPartHeadParams_s: a head's parameters (352 bytes).
struct bifPartHeadParams_s {
  bifPartParams_s __bifPart;
  bifAnimParams_s anim;
  bifPartHeadAnims_s anims;
  int16_t joint;
  uint8_t unknown_13A[2];
  uint32_t useJointPosition;
  uint16_t locatorId;
  uint16_t flowerLocator;
  uint16_t seedLocator;
  uint8_t unknown_146[2];
  Ptr<const uint8_t> flowerAid;
  Ptr<const bifPartHeadStats_s> headStats;  // the template's
  int32_t seedTag;
  int32_t flowerTag;
  uint32_t modelSwitches;
  uint8_t unknown_15C[4];
};

// bifPartHeadState_s: a head's state block (128 bytes).
struct bifPartHeadState_s {
  bifPartState_s common;
  bifAnimState_s anim;
  int32_t mode;
  int32_t prevMode;
  float timers[3];
  uint8_t unknown_5C[4];
  uint32_t foodSourceEdible;  // stage 1's foodSourceDisabled: the food source's edible flag (0x200000) was set
  uint32_t perchEnabled;      // stage 1's requirementMet: the head's perch of the owner was not disabled
  uint8_t animationAid[kAidSize];
  uint8_t animationEventAid[kAidSize];
  float willFallIfAttackedTimer;
  uint8_t unknown_7C[4];
};

// bifPartPerchPathInst_s: a perch path between two of the plant's locators (176 bytes).
struct bifPartPerchPathInst_s {
  bifPartInst_s __bifPart;
  uint32_t kind;
  int32_t start;
  int32_t end;
  uint32_t noStart;  // start is -1
  uint32_t noEnd;
  uint8_t unknown_AC[4];
};

// bifPartPerchPathParams_s: a perch path's parameters (208 bytes).
struct bifPartPerchPathParams_s {
  bifPartParams_s __bifPart;
  uint32_t kind;
  int32_t start;
  int32_t end;
  uint8_t unknown_CC[4];
};

// bifPartProdPointInst_s: a produce point (168 bytes): its mode, the time until it is mature, its producer and the
// value it adds to its owner.
struct bifPartProdPointInst_s {
  bifPartInst_s __bifPart;
  int32_t mode;
  float immaturityTimer;
  Ptr<support::supportPinataAvatarProducePoint_s> producer;
  int32_t value;
};

// The produce point's modes.
inline constexpr int32_t kProdPointModeImmature = 1;
inline constexpr int32_t kProdPointModeMature = 2;
inline constexpr int32_t kProdPointModeHappy = 3;
inline constexpr int32_t kProdPointModeUnhappy = 4;
inline constexpr int32_t kProdPointModeStunted = 5;
inline constexpr int32_t kProdPointModeSpent = 6;
inline constexpr int32_t kProdPointModeRemoved = 7;

// bifPartProdPointParams_s: a produce point's parameters (216 bytes).
struct bifPartProdPointParams_s {
  bifPartParams_s __bifPart;
  uint16_t locatorId;
  uint8_t unknown_C2[2];
  float immaturityTime;
  float timeB;
  float timeA;
  uint32_t kind;  // what the producer grows
  int32_t value;
};

// bifPartProdPointState_s: a produce point's state block: the part's, the mode and timer, then the producer's own
// state (10 bytes an item and ten more in all).
struct bifPartProdPointState_s {
  bifPartState_s common;
  int32_t mode;
  float immaturityTimer;
  uint8_t unknown_20[4];
  uint8_t producer[4];  // supportPinataAvatarProducePointStateDump's bytes, to the block's end
};

// bifPartVegBoostInst_s: a vegetable boost (320 bytes): the anim, the mature anim's aids, the catalyst mask and the
// mode.
struct bifPartVegBoostInst_s {
  bifPartInst_s __bifPart;
  bifAnim_s anim;
  uint8_t matureAnimAid[kAidSize];
  uint8_t matureAnimEventAid[kAidSize];
  uint32_t catalystMask;
  int32_t mode;
};

// The vegetable boost's modes.
inline constexpr int32_t kVegBoostModeGrowing = 1;
inline constexpr int32_t kVegBoostModeBoosted = 2;
inline constexpr int32_t kVegBoostModeDone = 3;

// bifPartVegBoostParams_s: a vegetable boost's parameters (256 bytes).
struct bifPartVegBoostParams_s {
  bifPartParams_s __bifPart;
  bifAnimParams_s anim;
  uint8_t unknown_E8[8];
  Ptr<const uint8_t> matureAnimAid;
  Ptr<const uint8_t> matureAnimEventAid;
  uint32_t catalystMask;
  uint8_t unknown_FC[4];
};

// bifPartVegetableInst_s: a vegetable (168 bytes): its mode, the locators it grows between, its model switch and the
// tag of the vegetable it grows.
struct bifPartVegetableInst_s {
  bifPartInst_s __bifPart;
  int32_t mode;
  uint16_t locatorFrom;
  uint16_t locatorTo;
  uint32_t modelSwitch;
  int32_t tag;
};

// The vegetable's modes.
inline constexpr int32_t kVegetableModeGrowing = 1;
inline constexpr int32_t kVegetableModeStunted = 2;
inline constexpr int32_t kVegetableModeFullyGrown = 3;

// bifPartVegetableParams_s: a vegetable's parameters (208 bytes).
struct bifPartVegetableParams_s {
  bifPartParams_s __bifPart;
  uint16_t locatorFrom;
  uint16_t locatorTo;
  int32_t tag;
  uint32_t modelSwitch;
  uint8_t unknown_CC[4];
};

// bifPartFruitPointParams_s: a fruit point's parameters, a produce point's as the spec handler fills them.
using bifPartFruitPointParams_s = bifPartProdPointParams_s;

// The bif spec, the native record of a bifspecpinata asset (aid_bifspecpinata_<name>): a plant's or tree's growth
// description, installed as content/bifspecpinata/<name>.json by the installer's bifspecpinata converter
// (install/converters/bifspecpinata.cpp) and filled by name by its loader (assets/loaders/
// bifspecpinata.cpp; docs/native_install.md 10.4, Bifspecpinata). Every name is the beta PDB's (dbBifSpecItem_e,
// dbBifSpecItem_<item>_Structure_s); the retail items hold an asset as its 8 byte aid and a tag as its number where the
// beta held their names, and the members the retail data has and the beta lacks are named after what reads them.
//
// A spec is its items in one block, each one dbBifSpecItem_s (its itemEnum and a union of its item's structure), the
// Null item last; the data assetManOpen gives is the first item and the next item is the next record
// (dbBifSpecItemNext). On the console each item was its structure with a sizeOf word after the itemEnum, which the
// readers stepped by; the record has no sizeOf. A template is an item of its own, which the parts after it take their
// fields from, or an item's ownTemplate (with useOwnTemplate set), laid out as the template item, common part and all.

// dbBifSpecItem_e: an item's kind, the index of the item handlers (0x820E8D68) and the catalyst handlers (0x820E8D18).
// The beta's dbBifSpecItem_MAX was 18; retail added the vegetables (18 and 19, names proposed after their handlers).
enum dbBifSpecItem_e : uint32_t {
  dbBifSpecItem_Null = 0,
  dbBifSpecItem_ChildSectionBegin = 1,
  dbBifSpecItem_ChildSectionEnd = 2,
  dbBifSpecItem_BranchTemplate = 3,
  dbBifSpecItem_Branch = 4,
  dbBifSpecItem_FruitPointTemplate = 5,
  dbBifSpecItem_FruitPoint = 6,
  dbBifSpecItem_Head = 7,
  dbBifSpecItem_HeadTemplate = 8,
  dbBifSpecItem_PerchPath = 9,
  dbBifSpecItem_HeaderSectionBegin = 10,
  dbBifSpecItem_HeaderSectionEnd = 11,
  dbBifSpecItem_MainSectionBegin = 12,
  dbBifSpecItem_MainSectionEnd = 13,
  dbBifSpecItem_VegBoostTemplate = 14,
  dbBifSpecItem_VegBoost = 15,
  dbBifSpecItem_BudTemplate = 16,
  dbBifSpecItem_Bud = 17,
  dbBifSpecItem_VegetableTemplate = 18,
  dbBifSpecItem_Vegetable = 19,
  dbBifSpecItem_MAX = 20,
};

// The item kinds by name, as the installed json and the loader name them (the enum's names without "dbBifSpecItem_").
inline constexpr const char* kBifSpecItemNames[dbBifSpecItem_MAX] = {
    "Null", "ChildSectionBegin", "ChildSectionEnd", "BranchTemplate", "Branch", "FruitPointTemplate", "FruitPoint", "Head", "HeadTemplate", "PerchPath",
    "HeaderSectionBegin", "HeaderSectionEnd", "MainSectionBegin", "MainSectionEnd", "VegBoostTemplate", "VegBoost", "BudTemplate", "Bud", "VegetableTemplate", "Vegetable",
};

// dbBifSpecItem_Common_Structure_s: what every item starts with (the beta's sizeOf after it is gone, see above).
struct dbBifSpecItem_Common_Structure_s {
  dbBifSpecItem_e itemEnum;
};

// dbBifSpec_AnimSettings_s: a part's anim speeds. Retail dropped the beta's reverseCycleDurationScale.
struct dbBifSpec_AnimSettings_s {
  float cycleDurationScale;           // the anim's speed
  ml::mlVec2 cycleDurationVariation;  // the share it varies by, min and max
  float spurtCycleDurationScale;      // a branch's speed until its growth spurt (message 413 says it is past it)
  float fruitBranchCycleDurationScale;  // a branch's speed when its anim's asset is a fruit's
};

// dbBifSpecItem_ChildSectionBegin_Structure_s: the parts up to its section's end are children of the part before it,
// in its child list childStage (from 1).
struct dbBifSpecItem_ChildSectionBegin_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  int32_t childStage;
};

// dbBifSpecItem_BranchTemplate_Structure_s::waterDropFx: the emitter a watered branch drops water with.
struct dbBifSpecItem_BranchTemplateWaterDropFx_s {
  int32_t useBudLocators;  // the section parent tells the branch its emitter count (message 396)
  uint8_t emitterFxAid[kAidSize];
  float emitterRateMin;  // the rate while dry
  float emitterRateMax;  // the rate while wet
};

// dbBifSpecItem_BranchTemplate_Structure_s: what a branch takes unless it has its own.
struct dbBifSpecItem_BranchTemplate_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  float stuntingProbability;
  float minStuntCycle;
  int32_t stuntingImmunityDepth;  // a branch deeper in the parent stack than this may be stunted
  dbBifSpec_AnimSettings_s animSettings;
  dbBifSpecItem_BranchTemplateWaterDropFx_s waterDropFx;
  float extremityTickInterval;
  int32_t startAnimsOnDemand;
};

// dbBifSpecItem_Branch_Structure_s: a branch part, the section parent of the parts after it.
struct dbBifSpecItem_Branch_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  uint8_t anim[kAidSize];
  uint8_t animEvent[kAidSize];
  uint8_t preGrowthAnim[kAidSize];  // played first (without events), the main anim after it; 0 for none
  int16_t extremityJoint;
  int32_t checkDiggableSurfaceHits;
  int32_t requiresCatalyst;  // the branch grows only on a catalyst; a done walk: the journal's group
  int32_t growthStage;       // its group list too, -1 for none; a done walk: the journal's index
  int32_t value;             // added to the owner's value once grown
  int32_t vertexPathBifUID;
  int32_t stopAnimAtEnd;
  int32_t keepAnimOnClient;  // retail only (name proposed): a client keeps the anim playing once grown
  int32_t useOwnTemplate;
  dbBifSpecItem_BranchTemplate_Structure_s ownTemplate;
};

// dbBifSpecItem_FruitPointTemplate_Structure_s: what a fruit point takes unless it has its own.
struct dbBifSpecItem_FruitPointTemplate_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  int32_t typeDb;  // the produce's tag (the beta's tag name)
  float immatureDuration;
  ml::mlVec2 immatureDurationVariation;  // a random time in [x, y) added
  float productionTimeEach;
  float pausedDuration;
  ml::mlVec2 pausedDurationVariation;  // a random time in [x, y) added
};

// dbBifSpecItem_FruitPoint_Structure_s: a fruit point part.
struct dbBifSpecItem_FruitPoint_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  uint16_t fruitLocator;
  int32_t growthStage;
  int32_t value;
  int32_t useOwnTemplate;
  dbBifSpecItem_FruitPointTemplate_Structure_s ownTemplate;
};

// bifPartHeadAnim_e: a head's anims, the index of its headAnims and the anim mode it plays them in.
enum bifPartHeadAnim_e : uint32_t {
  bifPartHeadAnim_BudOpen = 0,
  bifPartHeadAnim_FlowerOpen = 1,
  bifPartHeadAnim_FlowerClose = 2,
  bifPartHeadAnim_FlowerClosed = 3,
  bifPartHeadAnim_FlowerWilt = 4,
  bifPartHeadAnim_MAX = 5,
};

// The head anims by name, as the installed json names them (the enum's names without "bifPartHeadAnim_").
inline constexpr const char* kBifPartHeadAnimNames[bifPartHeadAnim_MAX] = {"BudOpen", "FlowerOpen", "FlowerClose", "FlowerClosed", "FlowerWilt"};

// bifPartHeadStatsHeadAnims_s: a head's anims, an aid and its event aid each.
struct bifPartHeadStatsHeadAnimAsset_s {
  uint8_t headAnimAid[kAidSize];
  uint8_t headAnimEventAid[kAidSize];
};

struct bifPartHeadStatsHeadAnims_s {
  bifPartHeadStatsHeadAnimAsset_s names[bifPartHeadAnim_MAX];
};

// dbBifSpecItem_HeadTemplate_Structure_s: what a head takes unless it has its own.
struct dbBifSpecItem_HeadTemplate_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  dbBifSpec_AnimSettings_s animSettings;
  int32_t startAnimsOnDemand;
  int32_t seedTypeDb;        // the seed's tag (the beta's tag name)
  int32_t flowerHeadTypeDb;  // the flower head's tag (the beta's tag name)
  bifPartHeadStats_s headStats;
};

// dbBifSpecItem_Head_Structure_s: a flower head part.
struct dbBifSpecItem_Head_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  uint8_t attachedBranchAnimAid[kAidSize];
  int16_t foodSourceJoint;
  int32_t useLocator;
  uint16_t foodSourceLocator;
  uint16_t positionalLocator;
  uint16_t dirLocator;
  bifPartHeadStatsHeadAnims_s headAnims;
  int32_t growthStage;  // its group list too
  int32_t useOwnTemplate;
  dbBifSpecItem_HeadTemplate_Structure_s ownTemplate;
  int32_t switchId;
};

// dbBifSpecItem_PerchPath_Structure_s: a perch path the owner is told of (message 630), from one path to another.
struct dbBifSpecItem_PerchPath_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  int32_t pathID;
  int32_t destBifID;
};

// dbBifSpecItem_VegBoostTemplate_Structure_s: what a vegetable boost takes unless it has its own.
struct dbBifSpecItem_VegBoostTemplate_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  dbBifSpec_AnimSettings_s animSettings;
  int32_t startAnimsOnDemand;
};

// dbBifSpecItem_VegBoost_Structure_s: a vegetable boost part. Retail dropped the beta's catalystMask.
struct dbBifSpecItem_VegBoost_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  uint8_t boostAnimAid[kAidSize];
  uint8_t boostAnimEventAid[kAidSize];
  uint8_t matureAnimAid[kAidSize];
  uint8_t matureAnimEventAid[kAidSize];
  int32_t useOwnTemplate;
  dbBifSpecItem_VegBoostTemplate_Structure_s ownTemplate;
};

// dbBifSpecItem_BudTemplate_Structure_s: what a bud takes unless it has its own.
struct dbBifSpecItem_BudTemplate_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  int32_t avatarTagDb;  // the bud avatar's tag (the beta's tag name)
  float animCycleDurationScale;
};

// dbBifSpecItem_Bud_Structure_s: a bud group part, the section parent of the parts after it. Retail placed growthStage
// before catalystMask (the beta had them the other way round).
struct dbBifSpecItem_Bud_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  uint16_t locator;
  int32_t requiresCatalyst;  // the bud waits for a catalyst; a done walk: the journal's group
  int32_t growthStage;       // its group list too, -1 for none; a done walk: the journal's index
  uint32_t catalystMask;     // the catalyst it waits for
  int32_t useOwnTemplate;
  dbBifSpecItem_BudTemplate_Structure_s ownTemplate;
};

// dbBifSpecItem_VegetableTemplate_Structure_s (retail only, names proposed): what a vegetable takes unless it has its
// own.
struct dbBifSpecItem_VegetableTemplate_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  int32_t typeDb;  // the vegetable's tag
};

// dbBifSpecItem_Vegetable_Structure_s (retail only, names proposed after the head's): a vegetable part between two
// locators.
struct dbBifSpecItem_Vegetable_Structure_s {
  dbBifSpecItem_Common_Structure_s common;
  uint16_t locatorFrom;
  uint16_t locatorTo;
  int32_t switchId;
  int32_t useOwnTemplate;
  dbBifSpecItem_VegetableTemplate_Structure_s ownTemplate;
};

// dbBifSpecItem_s: one item, its common part and its kind's structure (the member its itemEnum names; the section
// items and Null have none but the common part).
struct dbBifSpecItem_s {
  union {
    dbBifSpecItem_Common_Structure_s common;
    dbBifSpecItem_ChildSectionBegin_Structure_s childSectionBegin;
    dbBifSpecItem_BranchTemplate_Structure_s branchTemplate;
    dbBifSpecItem_Branch_Structure_s branch;
    dbBifSpecItem_FruitPointTemplate_Structure_s fruitPointTemplate;
    dbBifSpecItem_FruitPoint_Structure_s fruitPoint;
    dbBifSpecItem_Head_Structure_s head;
    dbBifSpecItem_HeadTemplate_Structure_s headTemplate;
    dbBifSpecItem_PerchPath_Structure_s perchPath;
    dbBifSpecItem_VegBoostTemplate_Structure_s vegBoostTemplate;
    dbBifSpecItem_VegBoost_Structure_s vegBoost;
    dbBifSpecItem_BudTemplate_Structure_s budTemplate;
    dbBifSpecItem_Bud_Structure_s bud;
    dbBifSpecItem_VegetableTemplate_Structure_s vegetableTemplate;
    dbBifSpecItem_Vegetable_Structure_s vegetable;
  };
};

// The item after item: the next record.
inline const dbBifSpecItem_s* dbBifSpecItemNext(const dbBifSpecItem_s* item) {
  return item + 1;
}

// bifSpecParentNode_s: a parent on the spec parser's stack (16 bytes): its links, the part and the child list the
// section's parts go in.
struct bifSpecParentNode_s {
  ds::dsLinkedListNode_s link;
  Ptr<bifPartInst_s> part;
  uint32_t list;
};

// bifSpecAnimCounter_s: the owner's mixer and the next of its streams a part's anim takes.
struct bifSpecAnimCounter_s {
  Ptr<anim::animMixer_s> mixer;
  uint32_t nextStream;
};

// bifSpecInstCollaborationEntry_s: what CreateBifCollaboration hands back of each group list (16 bytes).
struct bifSpecInstCollaborationEntry_s {
  ds::dsLinkedListNode_s list;
  uint8_t unknown_08[4];
  uint32_t unknown_0C;  // cleared
};

// bifSpecInst_s: the spec parser's state. Its link heads the stack of parents the child sections open (nextPtr is the
// top).
struct bifSpecInst_s {
  ds::dsLinkedListNode_s parents;
  uint8_t unknown_08[8];
  int32_t itemsHandled;
  Ptr<bifPartInst_s> sectionParent;  // the part a child section makes its parent
  Ptr<bifFactory_s> factory;
  Ptr<bifSpecAnimCounter_s> animCounter;
  Ptr<avatar::avatarInst_s> owner;
  Ptr<const char> animAidStem;  // the stem every part's anim aid starts with
  Ptr<ds::dsLinkedListNode_s> groupLists;  // a list head per group, a part joins at its groupLink
  uint32_t journalGroup;
  uint32_t journalIndex;
  Ptr<const dbBifSpecItem_BranchTemplate_Structure_s> branchTemplate;
  Ptr<const dbBifSpecItem_FruitPointTemplate_Structure_s> fruitPointTemplate;
  Ptr<const dbBifSpecItem_HeadTemplate_Structure_s> headTemplate;
  Ptr<const dbBifSpecItem_VegBoostTemplate_Structure_s> vegBoostTemplate;
  Ptr<const dbBifSpecItem_BudTemplate_Structure_s> budTemplate;
  Ptr<const dbBifSpecItem_VegetableTemplate_Structure_s> vegetableTemplate;
};

// An item handler (spec, item, done): done is null while a plant is made, or the journal a done walk fills.
using bifSpecItemHandlerFunc = void (*)(bifSpecInst_s* spec, const dbBifSpecItem_s* item, support::supportPinataBifJournalData_s* done);

// The item handler table the spec parser reads items with (the word at 0x82BDA61C), by item type: the normal table
// (0x820E8D68) unless meEatTagProduce swapped in its collecting one.
const bifSpecItemHandlerFunc*& bifSpecGetItemHandlerTable();
const bifSpecItemHandlerFunc* bifSpecGetNormalItemHandlers();

// A catalyst handler (spec, item, stage, catalyst, count): 1 with the stage the item grows at for the catalyst, else
// 0, counting the items that take catalysts.
using bifSpecCatalystHandlerFunc = int32_t (*)(bifSpecInst_s* spec, const dbBifSpecItem_s* item, int32_t* stage, const uint32_t* catalyst, uint32_t* count);

// bifPartVegBoostJournalEntry_s: the entry a done walk adds to the journal's list for a vegetable boost (20 bytes).
struct bifPartVegBoostJournalEntry_s {
  uint8_t animationAid[kAidSize];
  uint32_t animStreamId;
  uint32_t journalIndex;
  uint32_t isVegBoost;
};

static_assert(sizeof(bifAnimState_s) == 0x30 && sizeof(bifColourDispReason_s) == 0x8 && sizeof(bifColourDispSpec_s) == 0x34);
static_assert(sizeof(bifLifespanSpec_s) == 0x18 && sizeof(bifWatermeterSpec_s) == 0x34 && sizeof(bifPartState_s) == 0x18);
static_assert(sizeof(bifMsgWord_u) == 4 && sizeof(bifMsg_s) == 0x28 && sizeof(bifPartHeadAnims_s) == 0x50 && sizeof(bifPartHeadStats_s) == 0x18);
static_assert(sizeof(bifPartVegBoostJournalEntry_s) == 0x14);

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 game/bif and the offsets its files read).
static_assert(sizeof(bifAnim_s) == 0x90 && offsetof(bifAnim_s, mixer) == 0x70 && offsetof(bifAnim_s, blendMode) == 0x84);
static_assert(sizeof(bifColourDisp_s) == 0x44 && sizeof(bifLifespan_s) == 0x34 && sizeof(bifFactory_s) == 0xC && sizeof(bifWatermeter_s) == 0x48);
static_assert(sizeof(bifPartInst_s) == 0x98 && offsetof(bifPartInst_s, parent) == 0x78 && offsetof(bifPartInst_s, isStunted) == 0x90);
static_assert(sizeof(bifPartParams_s) == 0xC0 && sizeof(bifPartFunc_s) == 0xC4 && sizeof(bifPartGroupFunc_s) == 0xC8);
static_assert(sizeof(bifMsgFindByUid_s) == 0x18 && sizeof(bifMsgFindByAid_s) == 0x1C && sizeof(bifMsgCatalyst_s) == 0x24 && sizeof(bifMsgAttacked_s) == 0x24);
static_assert(sizeof(bifPartGroupInst_s) == 0xC0 && sizeof(bifPartGroupBranchExtremity_s) == 0x1C && sizeof(bifPartGroupBranchEmitter_s) == 0x20);
static_assert(sizeof(bifPartGroupBranchInst_s) == 0x228 && offsetof(bifPartGroupBranchInst_s, mode) == 0x15C && offsetof(bifPartGroupBranchInst_s, extremity) == 0x1A4);
static_assert(offsetof(bifPartGroupBranchInst_s, emitter) == 0x1D0 && offsetof(bifPartGroupBranchInst_s, needsCatalyst) == 0x20C && offsetof(bifPartGroupBranchInst_s, visibleMsgReceived) == 0x21C);
static_assert(sizeof(bifAnimParams_s) == 0x28 && sizeof(bifPartGroupBranchParams_s) == 0x138 && offsetof(bifPartGroupBranchParams_s, effectAid) == 0x108);
static_assert(offsetof(bifPartGroupBranchParams_s, vertexPathBifUID) == 0x11C && offsetof(bifPartGroupBranchParams_s, ownersValue) == 0x134);
static_assert(sizeof(bifPartGroupBranchState_s) == 0x68 && offsetof(bifPartGroupBranchState_s, mode) == 0x48 && offsetof(bifPartGroupBranchState_s, isFullyGrown) == 0x5C);
static_assert(sizeof(bifPartGroupBudInst_s) == 0xF8 && offsetof(bifPartGroupBudInst_s, budAvatar) == 0xD4 && offsetof(bifPartGroupBudInst_s, catalystMask) == 0xF0);
static_assert(sizeof(bifPartGroupBudParams_s) == 0xD8 && sizeof(bifPartGroupBudState_s) == 0x24);
static_assert(sizeof(bifPartHeadInst_s) == 0x1E8 && offsetof(bifPartHeadInst_s, anim) == 0xA0 && offsetof(bifPartHeadInst_s, mode) == 0x184);
static_assert(offsetof(bifPartHeadInst_s, foodSource) == 0x1A0 && offsetof(bifPartHeadInst_s, headStats) == 0x1B4 && offsetof(bifPartHeadInst_s, perchIdx) == 0x1D8);
static_assert(sizeof(bifPartHeadParams_s) == 0x160 && offsetof(bifPartHeadParams_s, anims) == 0xE8 && offsetof(bifPartHeadParams_s, flowerAid) == 0x148);
static_assert(sizeof(bifPartHeadState_s) == 0x80 && offsetof(bifPartHeadState_s, foodSourceEdible) == 0x60 && offsetof(bifPartHeadState_s, willFallIfAttackedTimer) == 0x78);
static_assert(sizeof(bifPartPerchPathInst_s) == 0xB0 && sizeof(bifPartPerchPathParams_s) == 0xD0);
static_assert(sizeof(bifPartProdPointInst_s) == 0xA8 && sizeof(bifPartProdPointParams_s) == 0xD8 && offsetof(bifPartProdPointState_s, producer) == 0x24);
static_assert(sizeof(bifPartVegBoostInst_s) == 0x140 && offsetof(bifPartVegBoostInst_s, matureAnimAid) == 0x128 && sizeof(bifPartVegBoostParams_s) == 0x100);
static_assert(offsetof(bifPartVegBoostParams_s, matureAnimAid) == 0xF0 && offsetof(bifPartVegBoostParams_s, catalystMask) == 0xF8);
static_assert(sizeof(bifPartVegetableInst_s) == 0xA8 && sizeof(bifPartVegetableParams_s) == 0xD0);
static_assert(sizeof(bifSpecParentNode_s) == 0x10 && sizeof(bifSpecAnimCounter_s) == 0x8 && sizeof(bifSpecInst_s) == 0x4C && sizeof(bifSpecInstCollaborationEntry_s) == 0x10);
static_assert(offsetof(bifSpecInst_s, sectionParent) == 0x14 && offsetof(bifSpecInst_s, groupLists) == 0x28 && offsetof(bifSpecInst_s, branchTemplate) == 0x34);
#endif

}  // namespace detip::native::bif
