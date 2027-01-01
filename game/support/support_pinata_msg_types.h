#pragma once

// support pinata_msg group, native: the structures of the pinata messages, tags, tag classes, tag groups, the garden
// clock and the time controls (stage 1 game/support/support_pinata: support_pinata_msg.cpp, support_pinata_tag*.cpp,
// support_pinata_obj.cpp, support_pinata_time.cpp, support_pinata_timectrl.cpp).
//
// The messages are the payloads the supportPinataMsg_Send_* senders build after an objMsg_s, one structure per message
// id with the guest's fields in the guest's order. The guest size of each (the message table's, which objMsgInit
// clears) is asserted in 32 bit pointer mode; in 64 bit mode a message holding a pointer is larger, and the senders
// clear the whole structure before objMsgInit clears the guest's part. A word the senders pass on without knowing what
// it is stays a uint32_t.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset_misc_types.h"
#include "game/ds/ds_types.h"
#include "game/generator2/generator2_types.h"  // supportPinataTimeCtrl_s, supportPinataTimeCtrlSetFlagEvent_s
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_taggroup_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor

}  // namespace detip::native::cursor

namespace detip::native::bif {

struct bifPartInst_s;  // a part of a plant (game/bif)

}  // namespace detip::native::bif

namespace detip::native::garden {

struct gardenMain_s;  // a garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct scenePinataFoodSource_s;  // a food source of the pinata workspace
struct scenePinataTrigger_s;     // a garden trigger

}  // namespace detip::native::scene

namespace detip::native::pinata {

// The garden clock (supportPinataTimeWorkspace_s, 52 bytes; supportPinataTimeWorkspace_Serialise 825A4AA8). The other
// native modules know it as pinata::pinataClockState_s, so that is its name here and support's name is an alias. The
// time warp eases the clock's time scale up and down across a part of the day (its start and end as day fractions).
struct pinataClockWarp_s {
  uint32_t active;
  float startTime;
  float endTime;
};

struct pinataClockState_s {
  Ptr<garden::gardenMain_s> garden;  // +0x00 the garden, whose first word is its scene
  float time;                        // +0x04 the time of day in seconds, 0 to 86400
  float lastTime;                    // +0x08 the time of day before this tick
  float deltaTime;                   // +0x0C the seconds this tick moved the clock
  float timeScale;                   // +0x10 clock seconds per real second
  Ptr<const asset::assetMiscFloats_s> curve;  // +0x14 the curve over the day (24 keys, the day curve asset), or null
  int32_t daysPassed;                // +0x18
  uint32_t enableTime;               // +0x1C
  float updateTimer;                 // +0x20 seconds to the next time sent to the other boxes
  uint32_t hasInitialNetSync;        // +0x24
  pinataClockWarp_s warp;            // +0x28
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(pinataClockState_s) == 52 && offsetof(pinataClockState_s, warp) == 40);
#endif

}  // namespace detip::native::pinata

namespace detip::native::support {

using supportPinataTimeWorkspace_s = pinata::pinataClockState_s;

struct supportPinataAvatarProducePoint_s;  // a produce point's producer (support_pinata_avatar group)

// supportPinataTimeCtrl_s, laid out in full: the layout the time control functions use until generator2_types.h's
// struct moves here. The two are the same in both pointer modes (36 bytes in 32 bit mode).
inline constexpr uint32_t kTimeCtrlFlags = 5;

struct supportPinataTimeCtrlLayout_s {
  float lastCycle;                                         // +0x00 the cycle at the last update, 0 to 1
  Ptr<const anim::animEvent_Common_Structure_s> events;    // +0x04 the event list asset
  float offset;                                            // +0x08 the cycle's offset
  Ptr<obj::objInst_s> owner;                               // +0x0C told of the events (message 11)
  int32_t flags[kTimeCtrlFlags];                           // +0x10 the values the set flag events set
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataTimeCtrlLayout_s) == 36);
#endif
static_assert(sizeof(supportPinataTimeCtrlLayout_s) == sizeof(supportPinataTimeCtrl_s) && offsetof(supportPinataTimeCtrlLayout_s, owner) == offsetof(supportPinataTimeCtrl_s, owner) && offsetof(supportPinataTimeCtrlLayout_s, flags) == offsetof(supportPinataTimeCtrl_s, flags));

inline supportPinataTimeCtrlLayout_s* AsTimeCtrlLayout(supportPinataTimeCtrl_s* ctrl) {
  return reinterpret_cast<supportPinataTimeCtrlLayout_s*>(ctrl);
}

// supportPinataTagGroup_Unit_s: a tag group (56 bytes on the guest): its asset id, its uses, the tags and the tag
// classes it names (16 byte entries, sorted by value) and a value its asset sets. requirements_pending.h has the same
// layout under the same names; it moves here.
struct supportPinataTagGroup_Unit_s {
  uint8_t aid[8];               // +0x00 assetId_s, the tree's key
  int32_t referenceCount;       // +0x08
  ds::dsList2_s tagGroup;       // +0x0C supportPinataTagGroupEntry_s
  ds::dsList2_s tagClassGroup;  // +0x20 supportPinataTagGroupEntry_s
  int32_t linkIndex;            // +0x34 the value an item of kind 9 sets
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataTagGroup_Unit_s) == 56 && offsetof(supportPinataTagGroup_Unit_s, tagClassGroup) == 32);
#endif

// An entry of a tag group's lists: its kind (6 a tag, 11 a tag class), the tag or class, and the flags of the parts of
// the asset that named it.
struct supportPinataTagGroupEntry_s {
  uint32_t kind;
  int32_t value;
  uint32_t flags;
  uint32_t unknown_0C;
};

static_assert(sizeof(supportPinataTagGroupEntry_s) == 16);

inline constexpr uint32_t kTagGroupEntryTag = 6;
inline constexpr uint32_t kTagGroupEntryClass = 11;

// The key the tag group searches test an entry against: the tag (for a tag search), the class (for a class search) and
// the flags wanted (-1 for any).
struct supportPinataTagGroupKey_s {
  int32_t tag;
  int32_t tagClass;
  uint32_t flags;
};

// The tag groups (0x83DC2370): an initialised flag, the memory the groups live in and the tree of them by asset id.
// Natively the tree's data word is a group's index in the groups' table (a host pointer does not fit in the tree's 31
// bits of data).
struct supportPinataTagGroupWorkspace_s {
  int32_t initialised;
  ds::dsMemoryContainer_s memory;
  ds::dsBinaryTree64_s tree;
};

// The tag group assets' items (supportPinataTagGroupItem_s, supportPinataTagGroupAsset_s) are in
// support_pinata_taggroup_types.h.

// supportPinataTagClass_e: 46 is "none". The tag class tables (ClassData and the class names, 0x82BA3C20 on): the
// classes' names kept inline (32 bytes each, lowered once at start up by meInitSundry), then the class data
// meQuickSortTagClassData sorts by each class's last tag, which supportPinataTagClassify binary searches. The guest's
// two entries after the 45 classes are other data the search can reach for a tag past the last class.
inline constexpr int32_t kTagClassNone = 46;
inline constexpr int32_t kTagClassCount = 45;
inline constexpr uint32_t kTagClassNameSize = 32;
inline constexpr uint32_t kTagClassDataEntries = 47;

struct supportPinataTagClassData_s {
  int32_t tagClass;
  int32_t lastTag;
};

struct supportPinataTagClassTables_s {
  char inlineNames[kTagClassCount][kTagClassNameSize];
  supportPinataTagClassData_s data[kTagClassDataEntries];
};

// The tags: supportPinataTag_e runs from the null tag (1) to one before kTagCount in the base game, whose names table
// it sizes. kTagCount itself is the sentinel "none"; tables and walks over every tag use the registry instead
// (tags::End(), docs/native_tags.md).
inline constexpr int32_t kTagNull = 1;
inline constexpr int32_t kTagCount = 2260;

// The obstacle removal table (0x83DC1B38, 1076 bytes): a loaded flag, then four entries of 268 bytes. An entry is a
// removal the shops sell: the tag of the obstacle it clears, which is also the player stat that makes it for sale, the
// player stat its purchase sets (which marks it done), its reel picture, the shopkeeper's speech phrase list that
// tells of it, and its price. The entries are the obstacleRemovalLookup asset's record, copied in once.
inline constexpr uint32_t kObstacleRemovalEntries = 4;
inline constexpr uint32_t kObstacleRemovalNameChars = 128;

struct supportPinataObstacleRemovalEntry_s {
  int32_t tag;                              // +0x000 the obstacle's tag, and the stat that makes the removal for sale
  uint32_t stat;                            // +0x004 the stat the purchase sets
  char texture[kObstacleRemovalNameChars];  // +0x008 the reel's picture (a texture asset's name)
  char phrase[kObstacleRemovalNameChars];   // +0x088 the speech phrase list the shopkeeper tells of it with
  int32_t price;                            // +0x108
};

struct supportPinataObstacleRemoval_s {
  uint32_t loaded;
  supportPinataObstacleRemovalEntry_s entries[kObstacleRemovalEntries];
};

static_assert(sizeof(supportPinataObstacleRemovalEntry_s) == 268 && sizeof(supportPinataObstacleRemoval_s) == 1076);

// supportPinataObstacleRemovalLookup_s: the obstacleRemovalLookup asset (aid_misc_pinata_obstacles_removal), the data
// assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): its four entries.
struct supportPinataObstacleRemovalLookup_s {
  supportPinataObstacleRemovalEntry_s entries[kObstacleRemovalEntries];
};

// supportPinataGameEvent_s: a game event (76 bytes on the guest): its type, its alert parameters and ten fields whose
// meaning is the type's (an avatar, a value, a text id). Each field holds a word or a pointer. pinatajuice_pending.h
// reads fields[0] as the status table entry, fields[1] as the avatar, fields[2] as the text id and fields[4] as the
// text arguments; generator2_generator.cpp's sighting event has its avatar in fields[0].
inline constexpr uint32_t kGameEventAlertWords = 8;
inline constexpr uint32_t kGameEventFields = 10;

union supportPinataGameEventField_u {
  uint32_t word;
  int32_t value;
  float real;
  Ptr<void> pointer;
};

struct supportPinataGameEvent_s {
  uint32_t type;                                      // +0x00 gameEventId_e
  uint32_t alert[kGameEventAlertWords];               // +0x04 gameEventAlertParams_s
  supportPinataGameEventField_u fields[kGameEventFields];  // +0x24
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataGameEvent_s) == 76 && offsetof(supportPinataGameEvent_s, fields) == 36);
#endif

// The live error meShowLiveError shows once: its error code (+8) and whether it was shown (+12).
struct supportPinataLiveError_s {
  uint32_t unknown_00[2];
  uint32_t code;
  uint32_t shown;
};

// The routing words every bif part answers (the first three words of a bif message): no particular part (-1), keep
// passing it on (1; a part clears it to stop its group's walk), any growth stage (-1, or the stage written back).
struct supportPinataMsgBifRouting_s {
  int32_t part;
  uint32_t passOn;
  int32_t stage;
};

// The messages. Each starts with its objMsg_s; the comment gives the id and its guest size.

// A message with nothing after its id (312, 313, 355, 513, 544, 606, 700, 707; 4 bytes).
struct supportPinataMsgEmpty_s {
  obj::objMsg_s head;
};

// A message of one word, sent or answered (8 bytes).
struct supportPinataMsgWord_s {
  obj::objMsg_s head;
  uint32_t value;
};

// A message of one float, sent or answered (8 bytes).
struct supportPinataMsgFloat_s {
  obj::objMsg_s head;
  float value;
};

// A message of one avatar (8 bytes).
struct supportPinataMsgAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

// A message of two words, the second answered or set (12 bytes).
struct supportPinataMsgWords2_s {
  obj::objMsg_s head;
  uint32_t first;
  uint32_t second;
};

// 603 QueryCanCancelCallout (12): the avatar asked about at +4, the answer at +8.
struct supportPinataMsgQueryCanCancelCallout_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t answer;
};

// A message of three words (16 bytes).
struct supportPinataMsgWords3_s {
  obj::objMsg_s head;
  uint32_t first;
  uint32_t second;
  uint32_t third;
};

// A message of four words (20 bytes).
struct supportPinataMsgWords4_s {
  obj::objMsg_s head;
  uint32_t words[4];
};

// A bif message: the routing, then up to five words (the bif messages are 16 to 40 bytes).
struct supportPinataMsgBif_s {
  obj::objMsg_s head;
  supportPinataMsgBifRouting_s routing;
  uint32_t words[6];
};

// 273 SetParentalProducePoint (8).
struct supportPinataMsgSetParentalProducePoint_s {
  obj::objMsg_s head;
  Ptr<supportPinataAvatarProducePoint_s> point;
};

// 423 GetParentAttachedTo (12): the parent answered at +4.
struct supportPinataMsgGetParentAttachedTo_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> parent;
  uint32_t value;
};

// 556 GiveMoney (16).
struct supportPinataMsgGiveMoney_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> target;
  uint32_t amount;
  uint32_t taken;
};

// 463 GetBifTrunk (8).
struct supportPinataMsgGetBifTrunk_s {
  obj::objMsg_s head;
  Ptr<bif::bifPartInst_s> trunk;
};

// 382 GetBifBranchFromAnim (32): the animation's asset id at +16, the branch answered at +24.
struct supportPinataMsgGetBifBranchFromAnim_s {
  obj::objMsg_s head;
  supportPinataMsgBifRouting_s routing;
  uint8_t aid[8];
  Ptr<bif::bifPartInst_s> branch;
  uint32_t unknown_1C;
};

// 380 Wilt (20) and 381 Die (24).
struct supportPinataMsgWilt_s {
  obj::objMsg_s head;
  supportPinataMsgBifRouting_s routing;
  float amount;
};

struct supportPinataMsgDie_s {
  obj::objMsg_s head;
  supportPinataMsgBifRouting_s routing;
  uint32_t cause;
  float delay;
};

// 397 GetBifSpecAid (16): the spec's asset id answered at +8.
struct supportPinataMsgGetBifSpecAid_s {
  obj::objMsg_s head;
  uint32_t unknown_04;
  uint8_t aid[8];
};

// 406 NotifyOwnerToExposePerchPath (12).
struct supportPinataMsgNotifyOwnerToExposePerchPath_s {
  obj::objMsg_s head;
  int32_t uid;
  uint32_t expose;
};

// 416 SetAnimDuration (24).
struct supportPinataMsgSetAnimDuration_s {
  obj::objMsg_s head;
  supportPinataMsgBifRouting_s routing;
  float duration;
  uint32_t anim;
};

// 424 SetProduceWillFallNext (20).
struct supportPinataMsgSetProduceWillFallNext_s {
  obj::objMsg_s head;
  supportPinataMsgBifRouting_s routing;
  Ptr<scene::scenePinataFoodSource_s> produce;
};

// 428 GetBifPartByUid (24): the part answered at +20.
struct supportPinataMsgGetBifPartByUid_s {
  obj::objMsg_s head;
  supportPinataMsgBifRouting_s routing;
  int32_t uid;
  Ptr<bif::bifPartInst_s> part;
};

// 439 WaterFromRemote (24).
struct supportPinataMsgWaterFromRemote_s {
  obj::objMsg_s head;
  float amount;
  uint32_t a;
  uint32_t b;
  uint8_t flag;
  uint8_t unknown_11[3];
  Ptr<cursor::cursorInst_s> cursor;
};

// 344 StartHarvesting (12).
struct supportPinataMsgStartHarvesting_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> harvester;
  uint16_t kind;
  uint8_t unknown_0A[2];
};

// 264 Water (32): the position, the amount, the kind and the player watering.
struct supportPinataMsgWater_s {
  obj::objMsg_s head;
  ml::mlVec pos;
  float amount;
  uint32_t kind;
  Ptr<player::playerInst_s> player;
  Ptr<cursor::cursorInst_s> cursor;
};

// 395 GetWaterMeter (8), 622 GetTargetGroup (8), 360 GetEntrance (8), 361 GetQueue (8) and 353 GetSweetData (8): the
// answer at +4.
struct supportPinataMsgPointer_s {
  obj::objMsg_s head;
  Ptr<void> pointer;
};

// 563 PlayerFocused (8).
struct supportPinataMsgPlayer_s {
  obj::objMsg_s head;
  Ptr<player::playerInst_s> player;
};

// 269 GetFoodSource (8).
struct supportPinataMsgGetFoodSource_s {
  obj::objMsg_s head;
  Ptr<scene::scenePinataFoodSource_s> source;
};

// 457 SetHealth (20).
struct supportPinataMsgSetHealth_s {
  obj::objMsg_s head;
  float health;
  uint32_t a;
  uint32_t unknown_0C;
  uint32_t b;
};

// 266 GetIsOpen (16): open answered at +4, +12 copied out.
struct supportPinataMsgGetIsOpen_s {
  obj::objMsg_s head;
  uint32_t open;
  uint32_t unknown_08;
  uint32_t value;
};

// 479 CanBePlaced (40): whether the avatar can be placed where it is in the scene. A receiver that decided sets
// +4 and the answers; the juice tests the rest for overlaps: the avatars in the way are told when `notify` is set and
// added to `blockers`, those of `ignore` do not count, and `budgetChecked` leaves the garden budget out of it.
struct supportPinataMsgCanBePlaced_s {
  obj::objMsg_s head;
  uint32_t decided;
  uint32_t placeable;
  uint32_t first;
  uint32_t second;
  Ptr<app::appScene_s> scene;
  uint32_t notify;
  Ptr<ds::dsList2_s> blockers;
  Ptr<const ds::dsList2_s> ignore;
  uint32_t budgetChecked;
};

// 292 AbilityQuery (24): the answer at +8, whether it was answered at +12; `a` asks for the partner cursor of the
// player's.
struct supportPinataMsgAbilityQuery_s {
  obj::objMsg_s head;
  uint32_t ability;
  uint32_t answer;
  uint32_t answered;
  uint32_t a;
  Ptr<player::playerInst_s> player;
};

// 293 AbilityModify (20): taken at +16.
struct supportPinataMsgAbilityModify_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> target;
  uint32_t ability;
  uint32_t state;
  uint32_t taken;
};

// An action an action message hands its target (16 bytes; actionInterface_s's actions are 16 bytes): the action's id
// first; the senders clear +12. entity_mind_pinata_animal_pending.h has the same layout; it moves here.
struct supportPinataActionExec_s {
  uint32_t action;
  uint32_t unknown_04;
  uint32_t unknown_08;
  uint32_t unknown_0C;
};

// 294 ActionPreExecute, 295 ActionExecute and 298 ActionCancelled (24): the action (its +12 cleared), the trigger, the
// answer at +12, the flag byte (294 and 295) and which player acts (the second player's cursor when set).
struct supportPinataMsgAction_s {
  obj::objMsg_s head;
  Ptr<supportPinataActionExec_s> action;
  Ptr<avatar::avatarInst_s> trigger;
  uint32_t answer;
  uint8_t flag;
  uint8_t unknown_11[3];
  uint32_t secondPlayer;
};

// 296 ActionQuery (20): the answer at +16.
struct supportPinataMsgActionQuery_s {
  obj::objMsg_s head;
  uint32_t group;
  uint32_t slot;
  Ptr<uint32_t> action;
  int32_t answer;
};

// 297 ActionModify (28): taken at +20, and the reply (+24) the action as the target's table holds it, which the button
// menu matches against its slots' actions to refresh the one that changed.
struct supportPinataMsgActionModify_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> target;
  uint32_t group;
  uint32_t slot;
  Ptr<const uint32_t> action;
  int32_t taken;
  Ptr<const uint32_t> changed;
};

// 301 CursorHasNewTarget (28): the avatar the cursor targets now and the one before, the group of actions the target
// offers and the type of the cursor's scene.
struct supportPinataMsgCursorHasNewTarget_s {
  obj::objMsg_s head;
  uint32_t interfaceId;
  Ptr<avatar::avatarInst_s> target;
  Ptr<avatar::avatarInst_s> previous;
  uint32_t unknown_10;
  uint32_t sceneType;
  uint32_t remote;
};

// 302 CursorHotSwapTool (16): the answer at +12.
struct supportPinataMsgCursorHotSwapTool_s {
  obj::objMsg_s head;
  uint32_t tool;
  uint32_t level;
  uint32_t answer;
};

// 299 CursorTarget (20): a cursor targets the avatar (shown 1) or leaves it (0), in the scene of sceneId.
// supportPinataMsgCursorSelect_s (300): whether the avatar is selected (nonzero) or let go, and the cursor that selected
// it. The guest keeps the cursor in the word at +8; natively it is a whole pointer, as the strategies read it.
struct supportPinataMsgCursorSelect_s {
  obj::objMsg_s head;
  uint32_t selected;
  Ptr<cursor::cursorInst_s> cursor;
};

struct supportPinataMsgCursorTarget_s {
  obj::objMsg_s head;
  uint32_t shown;
  Ptr<cursor::cursorInst_s> cursor;
  uint8_t flag;
  uint8_t unknown_0D[3];
  int32_t sceneId;
};

// 308 CursorItemMenuHasClosed (12).
struct supportPinataMsgCursorItemMenuHasClosed_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> item;
  uint32_t menu;
};

// 637 CreatedByTransmute (8): the tag it was made from.
struct supportPinataMsgCreatedByTransmute_s {
  obj::objMsg_s head;
  int32_t tag;
};

// 515 Directed (32): towards an avatar (kind 6) or a position (kind 5).
struct supportPinataMsgDirected_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> target;
  Ptr<avatar::avatarInst_s> avatar;
  ml::mlVec pos;
  uint32_t kind;
  uint8_t flag;
  uint8_t unknown_1D[3];
};

// 490 SetScared (28).
struct supportPinataMsgScared_s {
  obj::objMsg_s head;
  ml::mlVec pos;
  Ptr<avatar::avatarInst_s> source;
  uint32_t kind;
  float amount;
};

// 489 GetScared (24): where the target was scared, whether its fed flag is set and how scared it is.
struct supportPinataMsgGetScared_s {
  obj::objMsg_s head;
  ml::mlVec pos;
  uint32_t fed;
  float amount;
};

// 491 SetBurning (16).
struct supportPinataMsgSetBurning_s {
  obj::objMsg_s head;
  ml::mlVec pos;
};

// 444 GetDizzy (12).
struct supportPinataMsgFloatWord_s {
  obj::objMsg_s head;
  float value;
  uint32_t word;
};

// 449 SetCheered (12).
struct supportPinataMsgSetCheered_s {
  obj::objMsg_s head;
  float amount;
  Ptr<avatar::avatarInst_s> source;
};

// 460 SetXZ (16).
struct supportPinataMsgSetXZ_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> target;
  Ptr<const ml::mlVec> pos;
  Ptr<const ml::mlRot_s> rot;
};

// 467 ProjectileHit (28): whether the projectile does damage, the avatar hit, the projectile, where and along which
// normal it hit, and its strength (the fight state reads +16 and +20 as vectors).
struct supportPinataMsgProjectileHit_s {
  obj::objMsg_s head;
  uint32_t damages;
  Ptr<avatar::avatarInst_s> target;
  Ptr<avatar::avatarInst_s> projectile;
  Ptr<const ml::mlVec> position;
  Ptr<const ml::mlVec> normal;
  uint32_t strength;
};

// 455 Impact (36): what hit, where from, the projectile (+0x0C, a pointer the receivers read: the bif plant's, tree's
// and egg's views), the kind (c), the answer word, the strength (d), the session key (flag) and the cursor. Laid out as
// the receivers read it: natively the pointers at +4, +8 and +0x0C take 8 bytes each, so a word at +0x0C put the kind
// where they read the projectile's high half and the kind they read was the zero answer word (every tap and hit was
// ignored).
struct supportPinataMsgImpact_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> from;
  Ptr<const ml::mlVec> pos;
  Ptr<avatar::avatarInst_s> part;
  uint32_t c;
  uint32_t unknown_14;
  uint32_t d;
  uint8_t flag;
  uint8_t unknown_1D[3];
  Ptr<cursor::cursorInst_s> cursor;
};

// 456 ImpactInstantDestruction (24): from what, where, along which direction (null) and the impact kind 8.
struct supportPinataMsgImpactInstantDestruction_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> from;
  Ptr<const ml::mlVec> pos;
  Ptr<const ml::mlVec> dir;
  uint32_t kind;
  uint32_t unknown_14;
};

// 494 IsActorMyChild (12).
struct supportPinataMsgIsActorMyChild_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> actor;
  uint32_t answer;
};

// 498 AddAccessory (16) and 499 RemoveAccessory (12).
struct supportPinataMsgAccessory_s {
  obj::objMsg_s head;
  int32_t accessory;
  uint32_t colour;
  uint32_t answer;
};

// 482 GameEvent (8).
struct supportPinataMsgGameEvent_s {
  obj::objMsg_s head;
  Ptr<const supportPinataGameEvent_s> event;
};

// 487 CanBeTrampledByActor (12).
struct supportPinataMsgCanTrample_s {
  obj::objMsg_s head;
  uint32_t answer;
  Ptr<avatar::avatarInst_s> actor;
};

// 512 LoudNoise (16).
struct supportPinataMsgLoudNoise_s {
  obj::objMsg_s head;
  ml::mlVec pos;
};

// 573 GetOutOfMyWay (32).
struct supportPinataMsgGetOutOfMyWay_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> actor;
  ml::mlVec pos;
  float radius;
  uint32_t moved;
  uint32_t value;
};

// 522 TalkToPlayerStart (32): the phrase to say (every stage 1 caller passes a speech asset name or null), whether
// the player must listen, the phrase type (b) and the stand state (a) the actor talks in, the cursor marker, and
// whether the target took the talk.
struct supportPinataMsgTalkToPlayerStart_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> target;
  Ptr<const char> speech;
  uint32_t wanted;
  uint32_t b;
  uint32_t a;
  Ptr<obj::objInst_s> marker;
  uint32_t talking;
};

// 523 TalkToPlayerStop (16).
struct supportPinataMsgTalkToPlayerStop_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> target;
  Ptr<obj::objInst_s> other;
  uint32_t taken;
};

// The player stat messages: 645, 647, 648 and 650 (12): the stat and a value; 649, 652 and 653 (16): the stat, its
// key and a value (653 answers it).
struct supportPinataMsgStat_s {
  obj::objMsg_s head;
  uint32_t stat;
  uint32_t value;
};

struct supportPinataMsgAutoStat_s {
  obj::objMsg_s head;
  uint32_t stat;
  int32_t key;
  uint32_t value;
};

// 660 ProposeAlertsBarSwitch (16).
struct supportPinataMsgProposeAlertsBarSwitch_s {
  obj::objMsg_s head;
  uint32_t a;
  uint32_t b;
  uint32_t accepted;
};

// 316 AvatarSmashed (12), 317 AvatarPacked (16) and 320 AvatarUnmarked (12). The crate is only in the broadcast 317
// (the crate the avatar was packed into).
struct supportPinataMsgSceneAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<app::appScene_s> scene;
  Ptr<avatar::avatarInst_s> crate;
};

// 609 SickStateNotifyDastardos (16 on the guest): the animal, whether it is sick (0 healed) and whether poisoned.
struct supportPinataMsgSickStateNotify_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> animal;
  uint32_t sick;
  uint32_t poisoned;
};

// 578 GetTrappedWalkOutPosition (24).
struct supportPinataMsgGetTrappedWalkOutPosition_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> target;
  ml::mlVec pos;
  uint32_t answered;
};

// 611 ActorInteruptDastardos (16).
struct supportPinataMsgActorInterupt_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> actor;
  uint32_t unknown_08;
  float time;
};

// 323 TriggerActivated (16).
struct supportPinataMsgTriggerActivated_s {
  obj::objMsg_s head;
  Ptr<scene::scenePinataTrigger_s> trigger;
  Ptr<avatar::avatarInst_s> triggerAvatar;
  Ptr<avatar::avatarInst_s> activatorAvatar;
};

// 535 IsFighting (12) and 550 FinishedTalking (12).
struct supportPinataMsgAvatarAnswer_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t answer;
};

// 681 SendHelperToGarden (16).
struct supportPinataMsgSendHelperToGarden_s {
  obj::objMsg_s head;
  uint32_t helper;
  uint8_t flag;
  uint8_t unknown_09[3];
  uint32_t answer;
};

// 655 RunScript (20 on the guest): the script's aid, set once a script controller started it, and what the script
// calls once it finished (pinatascriptInstInitEx's endCallback) with its data.
using supportPinataRunScriptEndFunc = void (*)(void* data);
struct supportPinataMsgRunScript_s {
  obj::objMsg_s head;
  Ptr<const uint8_t> script;
  uint32_t answer;
  Fn<supportPinataRunScriptEndFunc> endCallback;
  Ptr<void> endCallbackData;
};

// 558 TryScareRuffian (16).
struct supportPinataMsgTryScareRuffian_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> actor;
  Ptr<const ml::mlVec> pos;
  uint32_t a;
};

// 332 FightEnded (12).
struct supportPinataMsgFightEnded_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> winner;
  Ptr<avatar::avatarInst_s> loser;
};

// 686 OpenPage (36 bytes on the guest): the page the journal opens, as its scene control reads it
// (entitySceneControlPinataJournalMsgOpenPage_s, the same layout): its kind, a menu's item or a list's content, two
// layout words, an entry page's avatar, an entry page's tag or an indexed list's second index, a list's top item and a
// scroll. The avatar is a pointer, so the words after it sit further on in 64 bit mode: every opener fills the fields by
// name.
struct supportPinataMsgJournalOpen_s {
  obj::objMsg_s head;
  uint32_t kind;                     // +0x04
  uint32_t item;                     // +0x08
  uint32_t layout12;                 // +0x0C
  uint32_t layout16;                 // +0x10
  Ptr<avatar::avatarInst_s> avatar;  // +0x14
  uint32_t index;                    // +0x18
  uint32_t topItem;                  // +0x1C
  uint32_t scroll;                   // +0x20
};

// 689 NavigateBack (16).
struct supportPinataMsgJournalNavigateBack_s {
  obj::objMsg_s head;
  uint32_t a;
  uint32_t b;
  uint32_t answer;
};

// 586 PlayMessage (16).
struct supportPinataMsgPlayMessage_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> sender;
  uint32_t event;
  uint32_t answer;
};

// 338 LeavingCompetition (12).
struct supportPinataMsgLeavingCompetition_s {
  obj::objMsg_s head;
  uint32_t leaving;
  Ptr<avatar::avatarInst_s> competitor;
};

// 701 DiggableSurface_Modified (20): the changed vertex box.
struct supportPinataMsgDiggableSurfaceModified_s {
  obj::objMsg_s head;
  int32_t x0;
  int32_t z0;
  int32_t x1;
  int32_t z1;
};

// 289 CheckVacancies (16).
struct supportPinataMsgCheckVacancies_s {
  obj::objMsg_s head;
  uint32_t a;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t answer;
};

// 287 TakeIn (16): a home (or a house block) asked to take an animal in: the beds it wants (+4), the animal (+8) and
// whether it was taken (+12). The homes, the house blocks and the animals' home strategy all use this layout, so the
// answer is found at every pointer size.
struct supportPinataMsgHomeTakeIn_s {
  obj::objMsg_s head;
  int32_t beds;
  Ptr<avatar::avatarInst_s> animal;
  uint32_t answer;
};

// 288 UsesPath (16): an animal leaving a home (or a house block) by its path: the animal (+4), whether it had a bed
// (+8, answered) and whether it leaves for good (+12).
struct supportPinataMsgHomeCheckOut_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> animal;
  uint32_t hadBed;
  uint32_t leave;
};

// 564 WasTamedFromPest (12).
struct supportPinataMsgWasTamedFromPest_s {
  obj::objMsg_s head;
  uint32_t tamed;
  uint32_t value;
};

// 11 AnimationEvent (20): what a time control tells its owner: the cycle, the event and 0 for its start, 1 its end.
struct supportPinataMsgAnimationEvent_s {
  obj::objMsg_s head;
  float cycle;
  uint32_t unknown_08;
  Ptr<const anim::animEvent_Common_Structure_s> event;
  uint32_t end;
};

// 398 Catalyst (40): the catalyst, a word, the scene and the growth stage; the answer at +32. The fertiliser fills it
// without the routing and with the cursor that pours it at +36.
struct supportPinataMsgCatalyst_s {
  obj::objMsg_s head;
  supportPinataMsgBifRouting_s routing;
  uint32_t catalyst;
  uint32_t a;
  Ptr<app::appScene_s> scene;
  int32_t stage;
  uint32_t answer;
  Ptr<cursor::cursorInst_s> cursor;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataMsgEmpty_s) == 4 && sizeof(supportPinataMsgWord_s) == 8 && sizeof(supportPinataMsgWords2_s) == 12 && sizeof(supportPinataMsgWords3_s) == 16 && sizeof(supportPinataMsgWords4_s) == 20);
static_assert(sizeof(supportPinataMsgBif_s) == 40 && sizeof(supportPinataMsgGetBifBranchFromAnim_s) == 32 && sizeof(supportPinataMsgWater_s) == 32 && sizeof(supportPinataMsgCanBePlaced_s) == 40);
static_assert(sizeof(supportPinataMsgAction_s) == 24 && sizeof(supportPinataMsgActionModify_s) == 28 && sizeof(supportPinataMsgCursorHasNewTarget_s) == 28 && sizeof(supportPinataMsgDirected_s) == 32);
static_assert(sizeof(supportPinataMsgScared_s) == 28 && sizeof(supportPinataMsgGetScared_s) == 24 && sizeof(supportPinataMsgImpact_s) == 36 && sizeof(supportPinataMsgGetOutOfMyWay_s) == 32 && sizeof(supportPinataMsgTalkToPlayerStart_s) == 32);
static_assert(sizeof(supportPinataMsgJournalOpen_s) == 36 && sizeof(supportPinataMsgAnimationEvent_s) == 20 && sizeof(supportPinataMsgCatalyst_s) == 40 && sizeof(supportPinataMsgGetTrappedWalkOutPosition_s) == 24);
#endif

}  // namespace detip::native::support
