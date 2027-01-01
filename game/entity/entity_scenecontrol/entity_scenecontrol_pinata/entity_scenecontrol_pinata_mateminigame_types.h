#pragma once

// entity_scenecontrol_pinata_mateminigame, native: the mate mini game's (the romance maze's) scene controller: its
// instance (2552 bytes on the guest, sceneControlObjInst_s first), the playing state block inside it that the maze and
// the Loathers are handed, and the controller's settings record. The class has no serialiser; the field names come
// from the stage 1 comments of mateminigame.cpp and the files of entity_scenecontrol_pinata_mateminigame/.

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/cam/cam_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::fx {

struct effectScreenBlur;  // the screen blur behind a character line (stage 1 game/fx)

}  // namespace detip::native::fx

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::support {

struct supportPinataMateMiniGame_s;  // the maze supportPinataMateMiniGameLoadMiniGame makes (stage 1 game/support)

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiMateMiniGame_s;         // the MateMiniGame XUI scene object
struct SpeechBubble_s;           // a SpeechBubble XUI scene object (ui_xui_ingame_speechbubble.h)
struct uiMateMiniGameResults_s;  // the GameResults XUI scene object

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// The bytes of an asset id (assetId_s) and of a cue name of the settings.
inline constexpr uint32_t kMateMiniGameAidSize = 8;
inline constexpr uint32_t kMateMiniGameCueNameSize = 128;

// The pickup cue names the load copies from the settings into the play block: twelve blocks of 128 bytes. The fixed
// stage 1 bug: the original copies twelve, not fourteen; more would run over the fields after the block.
inline constexpr uint32_t kMateMiniGameCueNames = 12;

// The help pips the maze offers, each once.
inline constexpr uint32_t kMateMiniGameFlags = 12;
inline constexpr uint32_t kMateMiniGamePipThresholds = 10;

// entitySceneControlPinataMateMiniGameLoatherSettings_s (name proposed): the Loathers' part of the settings asset, the
// fields the maze's Loathers read. The install names none of them; they are the json's loose fields at the console's
// offsets given in the comments (unknown_020, unknown_044, unknown_084, unknown_350 and unknown_37C), which the misc
// loader reads into this part of the record.
struct entitySceneControlPinataMateMiniGameLoatherSettings_s {
  float scale;                                     // +0x020 the red Loather's
  float scaleSmall;                                // +0x024 the blue Loather's
  float laughTime;                                 // +0x028 the seconds a Loather laughs
  float homingRate;                                // +0x02C the share of the gap closed a tick while chasing or going home
  ml::mlVec offset;                                // +0x034 a coin kind floats at its place plus this
  float spinRate;                                  // +0x054 a coin's spin, radians a second
  uint8_t model[kMateMiniGameAidSize];             // +0x058 the Loathers' model
  uint8_t modelLarge[kMateMiniGameAidSize];        // +0x060 the heart's model
  uint8_t flareAid[kMateMiniGameAidSize];          // +0x068 the star flare an exploding Loather leaves
  uint8_t beamAid[kMateMiniGameAidSize];           // +0x070 the zap beams' texture
  float flareSize;                                 // +0x078
  float flareTime;                                 // +0x07C
  uint8_t animDefault[kMateMiniGameAidSize];       // +0x088 the three idle animation sets: default, colour and moving
  uint8_t animColour[kMateMiniGameAidSize];        // +0x090 also the laugh
  uint8_t animMoving[kMateMiniGameAidSize];        // +0x098
  uint8_t animLaugh[kMateMiniGameAidSize];         // +0x0A0 the waiting laugh
  uint8_t animFlash[kMateMiniGameAidSize];         // +0x0A8
  uint8_t animAltDefault[kMateMiniGameAidSize];    // +0x0B0 the same in the alternate mode
  uint8_t animAltColour[kMateMiniGameAidSize];     // +0x0B8
  uint8_t animAltMoving[kMateMiniGameAidSize];     // +0x0C0
  uint8_t animAltLaugh[kMateMiniGameAidSize];      // +0x0C8
  float cycleDistance;                             // +0x350 the moving animation's cycle: this over the speed,
  float cycleShortest;                             // +0x354 clamped to these two
  float cycleLongest;                              // +0x358
  float cycleColour;                               // +0x35C the colour set's cycle
  float cycleDefault;                              // +0x360 the default set's
  float cycleLaughWait;                            // +0x364 the waiting laugh's
  float scaleLarge;                                // +0x37C the heart's scale
};

// entitySceneControlPinataMateMiniGameSettings_s (name proposed): the controller's settings asset (opened from the
// parameters' aid at +208, aid_misc_pinata_mateminigame_aaaaglobals), the data assetManOpen gives for it
// (docs/native_install.md 10.4, Misc as native records), the json's fields of the same names (cueNames[i].name). Only
// the fields the controller and the Loathers read are kept; the offsets are the console's, the cues 128 bytes each there.
struct entitySceneControlPinataMateMiniGameSettings_s {
  float chargePush;                       // +0x004 a push past this charges
  float endingTime;                       // +0x008 the ending clock's seconds
  float endingClockRate;                  // +0x00C the clock's rate while it ends
  float timePenalty;                      // +0x010 seconds lost at a hit
  float spinTime;                         // +0x014 the spin or stun after a hit; also the area's width
  float areaDepth;                        // +0x018
  float stateWait;                        // +0x01C the seconds a closing state waits
  float sizeRatio;                        // +0x040 the two special animals' size ratio
  float chainReach;                       // +0x080 a hit sets off the armed Loathers this near
  uint8_t mazeAid[kMateMiniGameAidSize];  // +0x0D0 the maze when the mate data has none
  uint8_t mateUnitAids[3][kMateMiniGameAidSize];        // +0x0D8 the player's mate unit's first three assets
  uint8_t mateUnitAids2[3][kMateMiniGameAidSize];       // +0x108 and its other three
  uint8_t ringAidA[kMateMiniGameAidSize];               // +0x120 the red ring's model
  uint8_t ringAidB[kMateMiniGameAidSize];               // +0x128 the yellow ring's
  std::string reachedCue;                 // +0x130 played when the mate is reached
  std::string lossCue;                    // +0x2B0 played when the maze is lost
  float cameraY;                          // +0x338
  float cameraZ;                          // +0x33C
  float cameraPitch;                      // +0x340
  float commentaryWait;                   // +0x344 before a commentary line
  float lineWait;                         // +0x348 between lines; the meter's fill time is written here
  float bubbleTime;                       // +0x34C
  float turnLimit;                        // +0x368 degrees the player may face off the stick
  float slowPush;                         // +0x36C below it the player turns on the spot at 10 degrees
  uint32_t extraHeartCredit;              // +0x370 paid for every heart past the meter
  uint32_t twinHeartCredit;               // +0x374 paid for the twin heart
  float wildCardChance;                   // +0x378
  float followHeight;                     // +0x380 the follow camera's height (the play block's cameraHeight)
  float cameraDistance;                   // +0x384 the follow camera behind the player
  float heartTimeBonus;                   // +0x388 seconds each heart left adds
  float coinRate;                         // +0x38C money a coin
  float twinChance;                       // +0x390
  float distanceScalar;                   // +0x398 the sound's distance scalar while the game runs
  std::string cueNames[kMateMiniGameCueNames];  // +0x39C the pickup cues
  float bubbleX;                          // +0x99C the bubble's corner when it does not point
  float bubbleY;                          // +0x9A0
  entitySceneControlPinataMateMiniGameLoatherSettings_s loather;  // the Loathers' part (+0x020 to +0x380)
};

// entitySceneControlPinataMateMiniGamePlay_s (name proposed): the playing state block (the "game", instance +0x178)
// that meInstTick hands TickPlaying and the Loathers.
struct entitySceneControlPinataMateMiniGamePlay_s {
  uint32_t over;                          // +0x000 set once the mate is reached
  int32_t lives;                          // +0x004
  int32_t counted;                        // +0x008 the results' count
  float time;                             // +0x00C the seconds left
  float ending;                           // +0x010 while above 0 the clock runs at the settings' ending rate
  float spin;                             // +0x014 the spin after a hazard, its seconds left
  float stun;                             // +0x018 the stun after a Loather, its seconds left
  float boundsCentre[2];                  // +0x01C x and z of the area the player is kept in
  float boundsRadius;                     // +0x024
  float spinYaw;                          // +0x028 the yaw the spin starts from
  float spinRate;                         // +0x02C the spin's radians a second
  uint32_t canEnd;                        // +0x030 the A button ends the game; also the first play's button 80 flash
  uint32_t flags[kMateMiniGameFlags];     // +0x034 the help pips owed; [2] the camera alert, [3] the lost alert, [10] and [11] the A prompts
  float pipThresholds[kMateMiniGamePipThresholds];  // +0x064 the seconds into the game each pip waits for
  uint8_t unknown_08C[8];
  uint32_t hurt;                          // +0x094 set at every hit
  Ptr<avatar::avatarInst_s> player;       // +0x098 the player's pinata
  Ptr<avatar::avatarInst_s> mate;         // +0x09C
  Ptr<support::supportPinataMateMiniGame_s> maze;                       // +0x0A0
  Ptr<entitySceneControlPinataMateMiniGameSettings_s> settings;         // +0x0A4
  Ptr<ui::uiMateMiniGame_s> ui;           // +0x0A8 the MateMiniGame scene object
  Ptr<pad::padInfo_s> pad;                // +0x0AC the player's pad
  Ptr<pad::padInfo_s> pad2;               // +0x0B0 the same pad again
  Ptr<ui::SpeechBubble_s> bubble;       // +0x0B4 the open speech bubble (the pip scene)
  float meterAlpha;                       // +0x0B8 the meter's opacity
  uint8_t unknown_0BC[4];
  int32_t hearts;                         // +0x0C0 the hearts picked up
  int32_t heartsNeeded;                   // +0x0C4
  uint32_t meterFull;                     // +0x0C8 the mate can be reached
  float heartWait;                        // +0x0CC seconds after a heart (the mate keeps still)
  uint32_t reacted;                       // +0x0D0 also the help line owed
  int32_t twinHearts;                     // +0x0D4 the heart count that pays the twin bonus
  uint32_t topLevel;                      // +0x0D8 the level is 6 or more
  float throwWait;                        // +0x0DC seconds until the mate may throw again; the scene timer
  uint32_t followCamera;                  // +0x0E0 0: the bubble points at the maze's point
  float cameraHeight;                     // +0x0E4
  float cameraYaw;                        // +0x0E8
  uint32_t spinDone;                      // +0x0EC set when a spin or stun ends, cleared after a hit
  uint32_t mirrored;                      // +0x0F0 the maze is mirrored
  uint32_t won;                           // +0x0F4 the twin bonus
  uint32_t perfect;                       // +0x0F8 the wild card
  uint32_t cameraMode;                    // +0x0FC the pad's index at first, then the cursor camera's mode
  char cueNames[kMateMiniGameCueNames][kMateMiniGameCueNameSize];  // +0x100 the pickup cues
  uint32_t cueCount;                      // +0x700 the pickups so far: the next cue is cueNames[n]
  uint32_t goalPending;                   // +0x704 the mate's reaction goal is still to be queued
};

// entitySceneControlPinataMateMiniGameInst_s (name proposed): the controller.
struct entitySceneControlPinataMateMiniGameInst_s {
  scene::sceneControlObjInst_s base;
  cam::camVirt_s camera;                  // +0x0A0
  uint8_t meterFullText[kMateMiniGameAidSize];   // +0x118 the loc text tables of the lines, from the parameters
  uint8_t hitText[kMateMiniGameAidSize];         // +0x120
  uint8_t slowText[kMateMiniGameAidSize];        // +0x128
  uint8_t helpText[kMateMiniGameAidSize];        // +0x130
  uint8_t commentaryText[kMateMiniGameAidSize];  // +0x138
  uint8_t mazeSceneId[kMateMiniGameAidSize];     // +0x140 handed to the maze's load
  uint8_t textTable[kMateMiniGameAidSize];       // +0x148 the results' texts
  int32_t tagA;                           // +0x150 the first mate's tag, also the maze's leaderboard stat
  int32_t tagB;                           // +0x154
  uint8_t unknown_158[8];
  obj::gameIdComplete_s mateKey;          // +0x160 the mate controller's uid it reports to
  uint8_t unknown_166[2];
  uint32_t state;                         // +0x168
  float stateTime;                        // +0x16C seconds in the state
  uint32_t entered;                       // +0x170 1 on the tick it was entered
  uint32_t enteredLate;                   // +0x174 the same a tick late
  entitySceneControlPinataMateMiniGamePlay_s play;  // +0x178
  uint32_t uiOpen;                        // +0x880
  uint32_t leaving;                       // +0x884
  uint32_t gameEvent;                     // +0x888 the character line or help pip playing, -1 none
  float pipTimer;                         // +0x88C the bubble's time left
  float pipTime;                          // +0x890 seconds since the last line
  uint32_t bubbleDone;                    // +0x894
  uint32_t commentaryRow;                 // +0x898 the row of commentary lines picked (the guest keeps its address)
  uint32_t commentaryLine;                // +0x89C the next line of the row
  uint32_t skipIntro;                     // +0x8A0
  uint32_t ringsShown;                    // +0x8A4 also: waiting for the player to move
  Ptr<avatar::avatarInst_s> ringA;        // +0x8A8
  Ptr<avatar::avatarInst_s> ringB;        // +0x8AC
  float ringAngle;                        // +0x8B0 also the fade
  Ptr<entitySceneControlPinataMateMiniGameInst_s> waitingForGarden;  // +0x8B4 set to itself while no garden is up
  uint8_t unknown_8B8[256];
  uint32_t noMates;                       // +0x9B8 the mates were not found
  uint32_t resultsStarted;                // +0x9BC
  uint32_t resultsStep;                   // +0x9C0
  float resultsDelay;                     // +0x9C4
  float resultsTimer;                     // +0x9C8
  float finishTime;                       // +0x9CC
  float totalTime;                        // +0x9D0
  uint32_t heartsLeft;                    // +0x9D4
  float money;                            // +0x9D8
  uint32_t coinBonus;                     // +0x9DC
  uint32_t resultsWord;                   // +0x9E0 cleared when the results start
  float timeLimit;                        // +0x9E4
  int32_t heartsStart;                    // +0x9E8 the lives a round starts with
  Ptr<ui::uiMateMiniGameResults_s> results;  // +0x9EC
  Ptr<fx::effectScreenBlur> blur;       // +0x9F0 the screen blur behind a line, null none
  uint32_t bubbleAngle;                   // +0x9F4 degrees, 0 to 360
};

// The parameters (280 bytes on the guest): the scene controller's, then the lines' loc text tables from +0xE0.
struct entitySceneControlPinataMateMiniGameParams_s {
  scene::sceneControlObjParams_s base;
  uint8_t settingsAid[kMateMiniGameAidSize];     // +0x0D0
  uint32_t skipIntro;                     // +0x0D8
  uint8_t unknown_0DC[4];
  uint8_t meterFullText[kMateMiniGameAidSize];   // +0x0E0
  uint8_t hitText[kMateMiniGameAidSize];         // +0x0E8
  uint8_t slowText[kMateMiniGameAidSize];        // +0x0F0
  uint8_t helpText[kMateMiniGameAidSize];        // +0x0F8
  uint8_t commentaryText[kMateMiniGameAidSize];  // +0x100
  uint8_t mazeSceneId[kMateMiniGameAidSize];     // +0x108
  uint8_t textTable[kMateMiniGameAidSize];       // +0x110
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataMateMiniGamePlay_s) == 0x708 && offsetof(entitySceneControlPinataMateMiniGamePlay_s, pipThresholds) == 0x64 && offsetof(entitySceneControlPinataMateMiniGamePlay_s, hurt) == 0x94);
static_assert(offsetof(entitySceneControlPinataMateMiniGamePlay_s, bubble) == 0xB4 && offsetof(entitySceneControlPinataMateMiniGamePlay_s, throwWait) == 0xDC && offsetof(entitySceneControlPinataMateMiniGamePlay_s, cueNames) == 0x100);
static_assert(sizeof(entitySceneControlPinataMateMiniGameInst_s) == 2552 && offsetof(entitySceneControlPinataMateMiniGameInst_s, camera) == 0xA0 && offsetof(entitySceneControlPinataMateMiniGameInst_s, meterFullText) == 0x118);
static_assert(offsetof(entitySceneControlPinataMateMiniGameInst_s, tagA) == 0x150 && offsetof(entitySceneControlPinataMateMiniGameInst_s, mateKey) == 0x160 && offsetof(entitySceneControlPinataMateMiniGameInst_s, play) == 0x178);
static_assert(offsetof(entitySceneControlPinataMateMiniGameInst_s, uiOpen) == 0x880 && offsetof(entitySceneControlPinataMateMiniGameInst_s, waitingForGarden) == 0x8B4 && offsetof(entitySceneControlPinataMateMiniGameInst_s, noMates) == 0x9B8);
static_assert(offsetof(entitySceneControlPinataMateMiniGameInst_s, timeLimit) == 0x9E4 && offsetof(entitySceneControlPinataMateMiniGameInst_s, bubbleAngle) == 0x9F4);
static_assert(sizeof(entitySceneControlPinataMateMiniGameParams_s) == 280 && offsetof(entitySceneControlPinataMateMiniGameParams_s, meterFullText) == 0xE0 && offsetof(entitySceneControlPinataMateMiniGameParams_s, textTable) == 0x110);
#endif

}  // namespace detip::native::entity::scenecontrol
