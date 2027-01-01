#pragma once

// entity_scenecontrol_pinata_credits, native: the credits scene controller's instance (1600 bytes on the guest) and
// parameters (640 bytes, kept whole in the instance), laid out from the offsets stage 1 reads. Names are proposed where
// the beta gives none.

#include <cstddef>
#include <cstdint>
#include <vector>
#include <string>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::entity::scenecontrol {

// A pest's line of the credits: its tag (1 for none) and the line the ui is asked about.
struct entitySceneControlPinataCreditsPestLine_s {
  int32_t tag;
  uint32_t line;
};

// entitySceneControlPinataCreditsParams_s: what the credits are made from (640 bytes on the guest).
struct entitySceneControlPinataCreditsParams_s {
  scene::sceneControlObjParams_s base;
  uint8_t animalRecordsAid[8];          // +0x0D0 the streamed asset of the animals' records
  uint8_t cardAid[8];                   // +0x0D8 the animal card's asset
  uint8_t unknown_E0[8];                // +0x0E0
  uint8_t musicCueListAid[8];           // +0x0E8
  uint8_t fxAid[8];                     // +0x0F0 the effect where an animal leaves or warps
  float musicLevel;                     // +0x0F8 the music's level, and its fade rate
  int32_t cameraPointId;                // +0x0FC the garden camera point of the credits
  uint8_t unknown_100[4];               // +0x100
  int32_t animalsPerRound;              // +0x104
  float pauseMin;                       // +0x108 the pause between rounds, drawn between the two
  float pauseMax;                       // +0x10C
  float waitMin;                        // +0x110 an added animal's wait, drawn between the two
  float waitMax;                        // +0x114
  float explodeSize;                    // +0x118
  float cardTime;                       // +0x11C
  entitySceneControlPinataCreditsPestLine_s pestLines[10];  // +0x120
  char pestText[128];                   // +0x170 the bubble text of a pest's line
  char lastText[128];                   // +0x1F0 the bubble text once no animal is left
  uint8_t tagGroupAid[8];               // +0x270 the tag group the next animal is picked from
  float chooseRadius;                   // +0x278 animals this near a chosen one start the credits
  float fleeDistance;                   // +0x27C
};

// A credits animal (16 bytes): its avatar, its way, a wait (a NaN until one is drawn) and its time outside.
struct entitySceneControlPinataCreditsAnimal_s {
  Ptr<avatar::avatarInst_s> avatar;
  int32_t way;
  float wait;
  float outside;
};

// An animal record of the credits sequence (the json's records[i]): its tag, its name and the card's text (empty when it
// has no card), 32 bytes each on the console.
struct entitySceneControlPinataCreditsAnimalRecord_s {
  uint32_t kind;          // nonzero for a record
  int32_t tag;
  std::string name;
  std::string text;
};

// entitySceneControlPinataCreditsAnimals_s: the credits sequence asset (aid_misc_pinata_credits_sequence, the streamed
// unit the credits open), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): its
// animal records in order. On the console each record gave its size (the next followed it) and a zero first word ended
// them; natively the end is not a record.
struct entitySceneControlPinataCreditsAnimals_s {
  std::vector<entitySceneControlPinataCreditsAnimalRecord_s> records;
};

// entitySceneControlPinataCreditsInst_s: the credits (1600 bytes on the guest).
struct entitySceneControlPinataCreditsInst_s {
  scene::sceneControlObjInst_s base;
  entitySceneControlPinataCreditsParams_s params;  // +0x0A0 copied whole
  uint32_t unknown_320;                            // +0x320 9 at construction
  uint8_t unknown_324[16];                         // +0x324
  uint32_t mode;                                   // +0x334
  Ptr<entitySceneControlPinataCreditsAnimals_s> animalRecords;  // +0x338 the streamed unit's data
  uint32_t unknown_33C;                            // +0x33C
  float unknown_340;                               // +0x340
  uint32_t finished;                               // +0x344 also the music fading out
  Ptr<cursor::cursorInst_s> cursor;                // +0x348 the garden cursor
  uint8_t unknown_34C[4];                          // +0x34C
  float waitTime;                                  // +0x350
  float roundPause;                                // +0x354
  uint32_t menu;                                   // +0x358 the button menu scene's handle
  uint32_t bubble;                                 // +0x35C the credits bubble scene's handle
  cam::camVirt_s camera;                           // +0x360 "scenecontroller"
  Ptr<const db::dbAudioCueList_s> musicCues;       // +0x3D8 the music's cue list
  scene::sceneSfxUnit_s musicUnit;                 // +0x3DC
  int32_t musicCue;                                // +0x430 the cue list entry playing
  float musicLevel;                                // +0x434
  ds::dsList2_s animals;                           // +0x438 of entitySceneControlPinataCreditsAnimal_s
  int32_t animalTag;                               // +0x44C 1 for none
  asset::assetDbPackageManagerLoadUnit_s animalUnit;  // +0x450 the bundles of the animal tag's stats (472 bytes on the guest)
  uint32_t animalsShown;                           // +0x628 on the guest
  int32_t rounds;                                  // +0x62C
  ml::mlVec point;                                 // +0x630 where the animals gather
  Ptr<avatar::avatarInst_s> watched;               // +0x63C the animal the camera follows
};

// The credits modes.
inline constexpr uint32_t kCreditsModeStart = 0;
inline constexpr uint32_t kCreditsModeWait = 1;
inline constexpr uint32_t kCreditsModeCursor = 2;
inline constexpr uint32_t kCreditsModeMenu = 3;
inline constexpr uint32_t kCreditsModeEnd = 4;
inline constexpr uint32_t kCreditsModeRound = 5;
inline constexpr uint32_t kCreditsModeAddAnimal = 6;
inline constexpr uint32_t kCreditsModeAnimalAdded = 7;
inline constexpr uint32_t kCreditsModeLastAnimal = 8;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataCreditsParams_s) == 640 && offsetof(entitySceneControlPinataCreditsParams_s, pestLines) == 288 && offsetof(entitySceneControlPinataCreditsParams_s, fleeDistance) == 636);
// The native load unit is not the guest's 472 bytes (asset_types.h keeps only what the native package manager uses), so
// the fields after it sit at the guest's offsets less the difference, and the instance's size differs with it.
static_assert(offsetof(entitySceneControlPinataCreditsInst_s, mode) == 820 && offsetof(entitySceneControlPinataCreditsInst_s, camera) == 864);
static_assert(offsetof(entitySceneControlPinataCreditsInst_s, musicUnit) == 988 && offsetof(entitySceneControlPinataCreditsInst_s, animals) == 1080 && offsetof(entitySceneControlPinataCreditsInst_s, animalUnit) == 1104);
static_assert(sizeof(entitySceneControlPinataCreditsInst_s) - sizeof(asset::assetDbPackageManagerLoadUnit_s) + 472 == 1600);
static_assert(offsetof(entitySceneControlPinataCreditsInst_s, watched) - sizeof(asset::assetDbPackageManagerLoadUnit_s) + 472 == 1596);
#endif

}  // namespace detip::native::entity::scenecontrol
