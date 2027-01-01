#pragma once

// support_pinata_sweet, native: the structures of the sweet support files (a sweet, the produce pinatas eat, and the
// stats record it is set up from), the mate mini game's maze (its layout records, its Loathers and the maze itself),
// the happy and sweet and sour meters' tables and the wishing well's chosen items.
//
// The squash effect and the eat data a sweet holds in place are the avatar support files' (support_pinata_avatar_types.h).
// Same conventions as the other native types headers: guest field order,
// Ptr and Fn for addresses, guest offsets in the comments, unknown_NN padding, size asserts in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/ds/ds_types.h"
#include "game/stats/stats_types.h"
#include "game/pinataactor/pinataactor_body_types.h"  // support::supportAvatarTrail_s
#include "game/support/support_pinata_avatar_types.h"  // supportPinataAvatarSquashScaleEffect_s, supportPinataAvatarEatData_s
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::fx {

struct fxNextGenEmitter_s;  // a scene emitter of the particle system (game/fx)

}  // namespace detip::native::fx

namespace detip::native::game {

struct gameIdPatchupTask_s;  // a game id waiting for its object after a load (stage 1 game/game)

}  // namespace detip::native::game

namespace detip::native::scene {

struct scenePinataFoodSource_s;  // a food or drink source (game/scene)

}  // namespace detip::native::scene

namespace detip::native::support {

// ---------------------------------------------------------------------------------------------------------------------
// Sweets
// ---------------------------------------------------------------------------------------------------------------------

// The bytes of the names in the sweet stats record.
inline constexpr uint32_t kSweetStatsNameSize = 128;

// supportPinataAvatarSweetCommonStats_s: a sweet's own stats, the sweetStats record of a sweet's and a life sweet's
// stats (game/stats/stats_types.h): its healthy and rotten times (minutes), whether it uses its effect (useFX: a
// smelly sweet), the stats tag of that effect (sweetFX) and the cue played as it goes into the scene (sweetCue).
using supportPinataAvatarSweetCommonStats_s = stats::supportPinataAvatarSweetCommonStats_s;

// The characters of the squash effect's asset name in a sweet's params.
inline constexpr uint32_t kSweetSquashNameSize = 128;

// supportPinataAvatarSweetInitData_s (name proposed): what a new sweet starts with, a part of its avatar's params: the
// velocity it flies off with, its spin and its squash effect's asset, by name (the objparams asset holds the text, as
// the toy's and the bud's do).
struct supportPinataAvatarSweetInitData_s {
  ml::mlVec velocity;                    // +0x00
  ml::mlRot_s spin;                      // +0x0C
  char squashAid[kSweetSquashNameSize];  // +0x18 an aid_ asset name
};

// supportPinataAvatarSweet_s (708 bytes, its serialiser's size): the sweet part of a sweet avatar (the entity part at
// guest +0xEC0 of the avatar), passed beside the avatar to every sweet function. The names are those its serialiser
// saves; the three floats from +0x008 are also the position the DOV net create messages carry.
struct supportPinataAvatarSweet_s {
  Ptr<avatar::avatarInst_s> avatar;                           // +0x000
  Ptr<scene::scenePinataFoodSource_s> foodSource;             // +0x004
  float timer;                                                // +0x008 counts down to the next mode
  float healthyTime;                                          // +0x00C the timer a lying sweet starts with
  float rottingTime;                                          // +0x010 the timer a rotting sweet starts with
  float hiddenFromAiTimer;                                    // +0x014
  uint32_t hasBadSmell;                                       // +0x018
  float badSmellRange;                                        // +0x01C
  float scaleStep;                                            // +0x020 the rate a flight grows at; 3 when thrown
  int32_t health;                                             // +0x024 1 healthy, 2 rotting, 3 bad
  int32_t prevMode;                                           // +0x028 the mode a hide, carry or squash goes back to
  int32_t mode;                                               // +0x02C kSweetMode*
  int32_t wantedMode;                                         // +0x030 the mode last asked for
  int32_t nextWantedMode;                                     // +0x034 the mode after the landing
  int32_t maturity;                                           // +0x038 the initial action
  ml::mlRot_s rotation;                                       // +0x03C the spin, radians a second
  float bounce;                                               // +0x048 handed to the fall
  uint32_t shouldStartTimer;                                  // +0x04C
  supportPinataAvatarSquashScaleEffect_s squashEffect;        // +0x050
  supportPinataAvatarEatData_s eatData;                       // +0x234
  Fn<supportPinataAvatarEatenFunc> eatenCallback;             // +0x258 what eatData's callback is set to as it is eaten
  Ptr<fx::fxNextGenEmitter_s> smellyEmitter;                  // +0x25C
  int32_t smellyHandle;                                       // +0x260 -1 for none
  uint8_t smellSlot;                                          // +0x264 which of every 64 ticks it smells on
  uint8_t unknown_265[3];                                     // +0x265
  uint32_t shouldNotifyAnimalsOnRest;                         // +0x268 also the initial action's value
  uint32_t isGolfShot;                                        // +0x26C set while a golf shot flies
  uint32_t isGolfChip;                                        // +0x270 the shot was lifted and may bounce
  supportAvatarTrail_s trailFx;                               // +0x274 the golf shot's callout emitters
  ds::dsList2_s avatarIgnoreHitsList;                         // +0x298 the avatars a golf shot passes through
  uint8_t golfPar;                                            // +0x2AC the hit count, shown as its colour
  uint8_t unknown_2AD[3];                                     // +0x2AD
  ml::mlVec initialShotPos;                                   // +0x2B0
  uint8_t sessionKeyOfPlayerFlickingSweet;                    // +0x2BC
  uint8_t unknown_2BD[3];                                     // +0x2BD
  Ptr<avatar::avatarInst_s> trainToIgnore;                    // +0x2C0 dropped from the ignore list as the sweet lies
};

// A sweet's modes.
inline constexpr int32_t kSweetModeFlying = 1;
inline constexpr int32_t kSweetModeLanding = 2;
inline constexpr int32_t kSweetModeLying = 3;
inline constexpr int32_t kSweetModePickedUp = 4;
inline constexpr int32_t kSweetModeRotting = 5;
inline constexpr int32_t kSweetModeBad = 6;
inline constexpr int32_t kSweetModeSquashed = 7;
inline constexpr int32_t kSweetModeBroken = 8;
inline constexpr int32_t kSweetModeEaten = 9;
inline constexpr int32_t kSweetModeCarried = 10;
inline constexpr int32_t kSweetModeHidden = 11;
inline constexpr int32_t kSweetModeOwned = 12;
inline constexpr int32_t kSweetModeGrowing = 13;

// The create params the sweet's net create messages read and write: the first version's (312 bytes), the second's and
// the current one's, laid out as far as the sweet reaches (the avatar's create params own the rest).
struct supportPinataAvatarSweetDOV1CreateParams_s {
  uint8_t unknown_000[272];
  ml::mlVec pos;                // +0x110
  int32_t mode;                 // +0x11C
  int32_t prevMode;             // +0x120
  int32_t nextWantedMode;       // +0x124
  uint8_t sessionKey;           // +0x128 the carrying cursor's, -2 for none
  uint8_t unknown_129[15];
};

struct supportPinataAvatarSweetDOV2CreateParams_s {
  uint8_t unknown_00[36];
  int32_t tag;                  // +0x24
  uint8_t unknown_28[160];
  ml::mlVec pos;                // +0xC8
  int32_t mode;                 // +0xD4
  int32_t prevMode;             // +0xD8
  int32_t nextWantedMode;       // +0xDC
  uint32_t colour;              // +0xE0
};

struct supportPinataAvatarSweetCreateParams_s {
  uint8_t unknown_000[28];
  int32_t sceneState;           // +0x01C the app scene state the sweet is made in
  uint8_t unknown_020[24];
  int32_t tag;                  // +0x038
  uint8_t unknown_03C[244];
  int32_t mode;                 // +0x130
  int32_t prevMode;             // +0x134
  int32_t nextWantedMode;       // +0x138
  uint8_t unknown_13C[4];
  uint32_t colour;              // +0x140
};

// ---------------------------------------------------------------------------------------------------------------------
// The mate mini game's maze
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataMateMiniGameStart_s: a place the player may start.
struct supportPinataMateMiniGameStart_s {
  float x;
  float z;
  float yaw;
};

// supportPinataMateMiniGameLevel_s (name proposed): the maze layout asset's header (208 bytes on the console, the
// json's fields of the same names; the offsets are the console's). Its record, supportPinataMateMiniGameLayout_s
// below, holds the objects and the surface after it.
struct supportPinataMateMiniGameLevel_s {
  supportPinataMateMiniGameStart_s starts[5];  // +0x00
  float mateX;                    // +0x3C the mate's spot
  float mateZ;                    // +0x40
  float pointX;                   // +0x44 the point the bubbles point from
  float pointY;                   // +0x48
  float scale;                    // +0x50 the mates' scale
  float pickupReach;              // +0x54
  float chaseReach;               // +0x58 a Loather this near starts to chase
  float mateReach;                // +0x5C
  float totalTime;                // +0x60
  float minimumTime;              // +0x64
  int32_t baseLevel;              // +0x68
  float timePerLevel;             // +0x6C
  int32_t heartLevels[4];         // +0x70
  float hurryTime;                // +0x80
  float nearMate;                 // +0x84
  uint32_t noCharge;              // +0x88
  uint32_t canTurn;               // +0x8C
  float animSpeed;                // +0x90
  int32_t objectCount;            // +0x94 the objects that follow the header
  int32_t brushCount;             // +0x98 the dig brushes after them
  int32_t hasSurface;             // +0x9C nonzero: a run length coded surface follows the objects instead
  uint32_t levelOffset;           // +0xA0
  uint32_t levelValues[5];        // +0xA4
  float fastTime;                 // +0xB8
  uint32_t optionalBase;          // +0xBC the optional objects placed at the lowest level
  uint32_t optionalTotal;         // +0xC0 the optional objects there are (objects with kMateMiniGameUnitOptional)
  int32_t optionalPerLevel;       // +0xC4 the optional objects added a level
  float maxSpeed;                 // +0xC8
  uint32_t requiredLevel;         // +0xCC
};

// supportPinataMateMiniGameUnit_s: a layout object (20 bytes; a Loather's definition): its flags, its home and patrol
// speed and the circles that follow it.
struct supportPinataMateMiniGameUnit_s {
  uint32_t flags;         // +0x00 kMateMiniGameUnit*
  float homeX;            // +0x04
  float homeZ;            // +0x08
  float speed;            // +0x0C the patrol speed
  int32_t circleCount;    // +0x10 its circles (supportPinataMateMiniGameObject_s.circles)
};

// supportPinataMateMiniGameUnit_s.flags. In the layouts' terms 0x1 is a sleeping Loather, 0x4 a hidden object, 0x40
// the blue Loather and 0x80 a heart; kind 0 is the red Loather.
inline constexpr uint32_t kMateMiniGameUnitColour = 0x1;     // sleeping: colour target 2 and the sleeping animation set
inline constexpr uint32_t kMateMiniGameUnitMoving = 0x2;     // follows its path every tick; the anim follows its speed
inline constexpr uint32_t kMateMiniGameUnitEmitter = 0x4;    // hidden: runs callout 56 while hidden
inline constexpr uint32_t kMateMiniGameUnitOptional = 0x40;  // the blue Loather: its own scale and colour target 1; placed only when picked
inline constexpr uint32_t kMateMiniGameUnitHeart = 0x80;     // its own model and scale; can be lit; counted
inline constexpr uint32_t kMateMiniGameUnitInactive = 0x100;  // set while it explodes, zaps or laughs

// supportPinataMateMiniGameCircle_s: a circle of a unit's path (24 bytes).
struct supportPinataMateMiniGameCircle_s {
  int32_t setsSpeed;      // +0x00 nonzero when reaching it sets the speed
  float speed;            // +0x04
  float centreX;          // +0x0C
  float centreZ;          // +0x10
  int32_t kind;           // +0x14 the segment to it: 0 a straight line, 1 and 2 a half circle one way or the other
};

// supportPinataMateMiniGameObject_s: an object of a maze layout (the json's objects[i], its circles circles[j]): a
// Loather's definition and the circles of its path.
struct supportPinataMateMiniGameObject_s {
  supportPinataMateMiniGameUnit_s unit;
  std::vector<supportPinataMateMiniGameCircle_s> circles;
};

// supportPinataMateMiniGameLayout_s: a maze layout asset (aid_misc_pinata_mateminigame_*, the settings excepted), the
// data assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): its header, its objects (the
// header's objectCount) and its surface, the run length coded bytes supportPinataMateMiniGameSurfaceRead reads (the
// json's surface; empty when the header has no surface). The console's layout held the dig brushes before the surface;
// no shipped maze has any, and the loader refuses a layout that would have them.
struct supportPinataMateMiniGameLayout_s {
  supportPinataMateMiniGameLevel_s level;
  std::vector<supportPinataMateMiniGameObject_s> objects;
  std::vector<uint8_t> surface;
};

// The segment kinds.
inline constexpr int32_t kMateMiniGameCircleArcForward = 2;

// A block of a Loather's circle list: the circle and whether the Loather owns it.
struct supportPinataMateMiniGameCircleBlock_s {
  Ptr<supportPinataMateMiniGameCircle_s> circle;
  uint32_t owned;
};

// supportPinataMateMiniGameBrush_s: a dig brush of the layout (16 bytes).
struct supportPinataMateMiniGameBrush_s {
  int32_t type;           // 1 to 13
  float x;
  float z;
  float radius;
};

// A block of the maze's brush list: the brush and a zero word.
struct supportPinataMateMiniGameBrushBlock_s {
  Ptr<const supportPinataMateMiniGameBrush_s> brush;
  uint32_t unused;
};

// supportPinataMateMiniGameLoather_s (name proposed): a placed layout object, a Loather, a heart or another pickup (92
// bytes on the guest, a block of the maze's unit list).
struct supportPinataMateMiniGameLoather_s {
  Ptr<supportPinataMateMiniGameUnit_s> unit;                // +0x00 its definition
  uint32_t unitOwned;                                       // +0x04 freed with the Loather
  uint32_t visible;                                         // +0x08 shown: the avatar's hide count follows it
  int32_t state;                                            // +0x0C kMateMiniGameLoatherState*
  ds::dsList2_s circles;                                    // +0x10 of supportPinataMateMiniGameCircleBlock_s
  Ptr<supportPinataMateMiniGameCircleBlock_s> currentCircle;  // +0x24 null before the first
  uint8_t unknown_28[4];                                    // +0x28
  float travelled;                                          // +0x2C along the segment
  float speedOverride;                                      // +0x30 the speed the last circle set
  float spin;                                               // +0x34 a coin's spin, radians
  uint32_t speedOverridden;                                 // +0x38
  Ptr<avatar::avatarInst_s> avatar;                         // +0x3C
  ml::mlVec position;                                       // +0x40
  float timer;                                              // +0x4C of the waiting states and of the flashing
  uint32_t emitting;                                        // +0x50 callout 56 ran for the hidden emitter
  uint32_t emitterRef;                                      // +0x54 released when it shows again
  int32_t colourTarget;                                     // +0x58 its colour displacement target, -1 for none
};

// A Loather's states.
inline constexpr int32_t kMateMiniGameLoatherStateExplode = 1;
inline constexpr int32_t kMateMiniGameLoatherStatePop = 2;
inline constexpr int32_t kMateMiniGameLoatherStateZap = 3;
inline constexpr int32_t kMateMiniGameLoatherStateLaugh = 4;
inline constexpr int32_t kMateMiniGameLoatherStateLaughWait = 5;
inline constexpr int32_t kMateMiniGameLoatherStateChase = 6;
inline constexpr int32_t kMateMiniGameLoatherStateReturn = 7;
inline constexpr int32_t kMateMiniGameLoatherStatePatrol = 8;
inline constexpr int32_t kMateMiniGameLoatherStateFlash = 9;

// supportPinataMateMiniGame_s (name proposed): the maze supportPinataMateMiniGameLoadMiniGame makes (48 bytes on the
// guest): its copy of the layout (twice), its units and its dig brushes.
struct supportPinataMateMiniGame_s {
  Ptr<supportPinataMateMiniGameLayout_s> data;      // +0x00 the layout's copy (the Loathers point into it)
  Ptr<supportPinataMateMiniGameLevel_s> level;      // +0x04 the copy's header
  ds::dsList2_s loathers;                           // +0x08 of supportPinataMateMiniGameLoather_s
  ds::dsList2_s brushes;                            // +0x1C of supportPinataMateMiniGameBrushBlock_s
};

// ---------------------------------------------------------------------------------------------------------------------
// The meters' tables
// ---------------------------------------------------------------------------------------------------------------------

// The happy meter's event values a row holds, and the speeds it moves at (indexed -13 to 13). The sweet and sour
// meter's table has one event.
inline constexpr uint32_t kHappyMeterEvents = 68;
inline constexpr uint32_t kHappyMeterSpeeds = 27;
inline constexpr int32_t kHappyMeterSpeedBias = 13;
inline constexpr uint32_t kSweetNSourMeterEvents = 1;

// supportPinataHappyMeter_RuntimeRow_s (276 bytes): a tag and what each event gives it.
struct supportPinataHappyMeter_RuntimeRow_s {
  int32_t tag;
  int32_t values[kHappyMeterEvents];
};

// A meter table asset (happyMeter, aid_xlsdata_pinata_happymeter_*, and SweetNSourMeter,
// aid_xlsdata_pinata_sweetnsourmeter_*, installed as content/xlsdata/<name>.csv: the columns tag and "event 0" on, a
// first row whose tag reads "time" giving each event's time, then a row per pinata tag), the data assetManOpen gives
// for them: the events' times (the meters' event timers) and what each event gives each tag.
struct supportPinataMeterTableRow_s {
  int32_t tag;
  std::vector<int32_t> values;  // by event
};
struct supportPinataMeterTable_s {
  std::vector<int32_t> eventTimes;
  std::vector<supportPinataMeterTableRow_s> rows;
};

// The happy meter's copy of its table's head (280 bytes, as the console's asset began): its row count, its event
// count and each event's time.
struct supportPinataHappyMeterDb_s {
  int32_t count;
  int32_t eventCount;
  int32_t eventTimes[kHappyMeterEvents];
};

// An entry of the happyMeterSpeed asset (the json's entries[i]): 1 while entries follow, the speed it adds to and the
// value (in hundredths).
struct supportPinataHappyMeterSpeedEntry_s {
  int32_t valid;
  int32_t speed;
  int32_t value;
};

// supportPinataHappyMeterSpeedTable_s: a meter speed asset (aid_misc_pinata_happymeter_speed_*,
// aid_misc_pinata_sweetnsourmeter_speed_*), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as
// native records): its entries in order; the reader takes them up to the first whose valid is not 1.
struct supportPinataHappyMeterSpeedTable_s {
  std::vector<supportPinataHappyMeterSpeedEntry_s> entries;
};

// supportPinataHappyMeterWorkspace_s: the happy meter (0x83D1BE60): its table's head, the runtime rows (a dsList_s of
// supportPinataHappyMeter_RuntimeRow_s sorted by tag) and the speeds.
struct supportPinataHappyMeterWorkspace_s {
  supportPinataHappyMeterDb_s db;          // +0x000
  Ptr<ds::dsList_s> rows;                  // +0x118
  float speeds[kHappyMeterSpeeds];         // +0x11C
};

// An entry of the sweet and sour meter's table (8 bytes): a tag and what an event moves its meter by. Events past the
// first read on into the entries that follow (the original's indexing, kept).
struct supportPinataSweetNSourMeterEntry_s {
  int32_t tag;
  int32_t value;
};

// The sweet and sour meter's copy of its table's head (12 bytes, as the console's asset began): its entry count, its
// event count and the event's time.
struct supportPinataSweetNSourMeterHeader_s {
  int32_t count;
  int32_t eventCount;
  int32_t eventTimes[kSweetNSourMeterEvents];
};

// supportPinataSweetNSourMeter_s: the sweet and sour meter (0x83D1DD08): the asset's header and the table, a dsList_s
// of supportPinataSweetNSourMeterEntry_s sorted by tag.
struct supportPinataSweetNSourMeter_s {
  supportPinataSweetNSourMeterHeader_s header;  // +0x00
  Ptr<ds::dsList_s> table;                      // +0x0C
};

// ---------------------------------------------------------------------------------------------------------------------
// The wishing well
// ---------------------------------------------------------------------------------------------------------------------

// The bytes of the guest's package load unit, which an item holds in place (the native unit is smaller in 32 bit
// pointer mode).
inline constexpr uint32_t kGuestLoadUnitSize = 472;

// supportPinataWishingWellItem_s (480 bytes): an item the well chose: its tag and the load of its bundles.
struct supportPinataWishingWellItem_s {
  int32_t tag;                                       // +0x00
  uint8_t unknown_04[4];                             // +0x04
  union {
    asset::assetDbPackageManagerLoadUnit_s unit;     // +0x08
    uint8_t unitGuestBytes[kGuestLoadUnitSize];
  };
};

// The item tables and bonus rows of the well's params.
inline constexpr uint32_t kWishingWellTables = 8;
inline constexpr uint32_t kWishingWellRows = 5;
inline constexpr uint32_t kWishingWellPatternSize = 128;
inline constexpr uint32_t kWishingWellOutputReactions = 4;
inline constexpr uint32_t kWishingWellRandomPhrases = 6;

// An item table (the json's tables[i], 132 bytes on the console): the money it gives and the stats tag of the tag
// group of its items ("aid_" when it has any).
struct supportPinataWishingWellTable_s {
  uint32_t money;
  std::string pattern;
};

// A bonus row (the json's rows[i]): the amounts it takes and the weights of the eight tables out of 100.
struct supportPinataWishingWellRow_s {
  int32_t lowest;
  int32_t highest;
  uint32_t weights[kWishingWellTables];
};

// supportPinataWishingWellParams_s (name proposed): the wishing well's params asset
// (aid_misc_pinata_wishingwell_cointable, the well's +3896), the data assetManOpen gives for it (docs/native_install.md
// 10.4, Misc as native records), the json's fields of the same names. Only the fields the support code reads are kept;
// the offsets are the console's.
struct supportPinataWishingWellParams_s {
  supportPinataWishingWellTable_s tables[kWishingWellTables];  // +0x000
  supportPinataWishingWellRow_s rows[kWishingWellRows];        // +0x420
  uint32_t leastItems;                                         // +0x4EC
  uint32_t mostItems;                                          // +0x4F0
  float speechDelayMin;                                        // +0x4F4 the seconds between the well's random phrases
  float speechDelayMax;                                        // +0x4F8
  std::string bonusCue;                                        // +0x7FC played when the bonus comes out (128 bytes)
  std::string outputReactionCues[kWishingWellOutputReactions]; // +0x87C its reaction to a bonus item, by the item's kind
  std::string randomPhraseCues[kWishingWellRandomPhrases];     // +0xA7C what it says now and then
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataWishingWellItem_s) == 480 && offsetof(supportPinataWishingWellItem_s, unit) == 8);
#endif

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataAvatarSweet_s) == 708 && offsetof(supportPinataAvatarSweet_s, squashEffect) == 0x50 && offsetof(supportPinataAvatarSweet_s, eatData) == 0x234);
static_assert(offsetof(supportPinataAvatarSweet_s, smellyHandle) == 0x260 && offsetof(supportPinataAvatarSweet_s, trailFx) == 0x274 && offsetof(supportPinataAvatarSweet_s, avatarIgnoreHitsList) == 0x298);
static_assert(offsetof(supportPinataAvatarSweet_s, golfPar) == 0x2AC && offsetof(supportPinataAvatarSweet_s, sessionKeyOfPlayerFlickingSweet) == 0x2BC && offsetof(supportPinataAvatarSweet_s, trainToIgnore) == 0x2C0);
static_assert(sizeof(supportPinataAvatarSweetDOV1CreateParams_s) == 312 && offsetof(supportPinataAvatarSweetDOV1CreateParams_s, sessionKey) == 296);
static_assert(offsetof(supportPinataAvatarSweetDOV2CreateParams_s, pos) == 200 && offsetof(supportPinataAvatarSweetDOV2CreateParams_s, colour) == 224);
static_assert(offsetof(supportPinataAvatarSweetCreateParams_s, tag) == 56 && offsetof(supportPinataAvatarSweetCreateParams_s, mode) == 304 && offsetof(supportPinataAvatarSweetCreateParams_s, colour) == 320);
static_assert(sizeof(supportPinataMateMiniGameUnit_s) == 20 && sizeof(supportPinataMateMiniGameBrush_s) == 16);
static_assert(sizeof(supportPinataMateMiniGameCircleBlock_s) == 8 && sizeof(supportPinataMateMiniGameBrushBlock_s) == 8);
static_assert(sizeof(supportPinataMateMiniGameLoather_s) == 92 && offsetof(supportPinataMateMiniGameLoather_s, avatar) == 0x3C && offsetof(supportPinataMateMiniGameLoather_s, colourTarget) == 0x58);
static_assert(sizeof(supportPinataMateMiniGame_s) == 48 && offsetof(supportPinataMateMiniGame_s, brushes) == 28);
static_assert(sizeof(supportPinataHappyMeter_RuntimeRow_s) == 276 && offsetof(supportPinataHappyMeterWorkspace_s, rows) == 280 && offsetof(supportPinataHappyMeterWorkspace_s, speeds) == 284);
static_assert(sizeof(supportPinataSweetNSourMeter_s) == 16);
static_assert(sizeof(supportPinataHappyMeterDb_s) == 280 && sizeof(supportPinataSweetNSourMeterHeader_s) == 12);
#endif

}  // namespace detip::native::support
