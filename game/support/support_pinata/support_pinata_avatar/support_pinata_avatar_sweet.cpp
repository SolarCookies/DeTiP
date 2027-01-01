// support_pinata_avatar_sweet, native: sweets (the produce pinatas eat, and the eggs and coloured sweets): their
// abilities, colours, smelly fx, the times they stay healthy and rot, the resting and thrown actions, the golf shot that
// knocks one across the garden, their modes and their serialiser.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/ds/ds_serialise.h"
#include "game/fx/fx.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ml/ml_serialise.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_pending.h"
#include "game/support/support_pinata_sweet_support.h"
#include "game/tags/sweet_tags.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

// The egg abilities a sweet turns on and off together, and the one either flag turns on.
constexpr uint32_t kEggAbilities[] = {3, 4, 10, 9, 122, 5, 6, 64, 65};
constexpr uint32_t kEggAbilityExtra = 2;

// A coloured sweet shows its hits as its name, in the colour of its tag.
constexpr char16_t kColourFormat[] = u"%d";  // 0x82119BF4
constexpr uint32_t kColourNameChars = 4;
constexpr int32_t kColourMax = 99;

// The golf shot: its stat, cues and the class of the avatars a shot is never stopped by.
constexpr uint32_t kStatGolfShots = 9298;
constexpr uint32_t kStatGolfDistance = 9299;
constexpr char kCueHitSweet[] = "XACT_CUE_GOLF_HITSWEET";  // 0x8213D9E8
constexpr char kCuePutt[] = "XACT_CUE_GOLF_PUTT";          // 0x8213DA00

// The juice health of each health kind (the guest's words at 0x82BF7EC8: 0, 1, 0, 0): a healthy sweet (kind 1) is 1,
// a rotting (2) or bad (3) one 0. The juice and the eat data both take the word of the sweet's kind. Animals' diets
// read the juice health (a "state 1" entry wants 0.5 or more), so a healthy sweet must be 1 or no animal eats it.
constexpr int32_t kSweetHealthValues[] = {0, 1, 0, 0};

// The food source flags the sweet sets: enabled while it occupies its partition cube, bad once it rots. The type a
// sweet's food source is made with on a read.
constexpr uint32_t kFoodSourceSweetFlag = 64;

// The callouts a sweet runs as it lands and rots, the garden space kind of sweets, and the scales and speeds of its
// landing and timers.
constexpr int32_t kCalloutLand = 70;
constexpr int32_t kCalloutRot = 127;
constexpr uint32_t kSpaceSweets = 35;
constexpr float kTimeJitter = std::bit_cast<float>(0x3DCCCCD0u);      // 0x821616B8, 0.1
constexpr float kLandSpeedScale = 62500.0f;                           // 0x82161D3C: 250 squared
constexpr float kRestTimeScale = std::bit_cast<float>(0x3F400000u);   // 0x8212BF74, 0.75
constexpr float kRotTimeScale = std::bit_cast<float>(0x3E800000u);    // 0x8212F904, 0.25
constexpr float kMinScale = std::bit_cast<float>(0x3C23D70Au);        // 0x820E62A4, 0.01
constexpr float kFadedEmitterScale = -1.0f;                           // 0x820F5ABC

// The juice's landing flags (+0x324, unknown_1C[1] of its speech events in pinatajuice_types.h): bit 0 the host has
// sent the landing, bit 1 the landing stops it on x and z.
uint32_t& JuiceLandingFlags(pinatajuice::pinatajuiceInst_s* juice) {
  return juice->speechevents.unknown_1C[1];
}

// The avatar's scale set on all three axes (and the avatar marked rescaled) unless it already is that scale, then its
// matrix rebuilt.
void SetUniformScale(avatar::avatarInst_s* avatar, float scale) {
  if (avatar->scale.x != scale || avatar->scale.y != scale || avatar->scale.z != scale) {
    const uint32_t flags = avatar->objectInstance._netsync.actualDirtyFlags;
    avatar->scale.x = scale;
    avatar->scale.y = scale;
    avatar->_mtx.isValid = 0;
    avatar->scale.z = scale;
    avatar->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
  }
  avatar::avatarMtxBuild(avatar);
}

// The scene's partition cubes, as the food source's manager's scene has them.
scene::scenePartitionCubeWorkspace_s* SourceCubes(scene::scenePinataFoodSource_s* source) {
  return &source->manager->scene->partition;
}

// The sweet's food source put in its partition cube (marked enabled).
void OccupyCube(scene::scenePinataFoodSource_s* source) {
  scene::scenePartitionCubeWorkspace_s* cubes = SourceCubes(source);
  source->flags |= scene::kFoodSourceEnabled;
  scene::_scenePartitionCubeUpdateOccupancy(cubes, &source->partition);
}

// The food source taken out of its partition cube (no longer marked enabled).
void LeaveCube(scene::scenePinataFoodSource_s* source) {
  scene::scenePartitionCubeWorkspace_s* cubes = SourceCubes(source);
  source->flags &= ~scene::kFoodSourceEnabled;
  scene::_scenePartitionCubeRemoveOccupancy(cubes, &source->partition, &source->partition.occupiedMin, &source->partition.occupiedMax);
}

// The smelly fx told to finish: its spawn period set to stopped, its delete when done flag set, its handle let go.
void FinishSmellyEmitter(supportPinataAvatarSweet_s* sweet, float stopped) {
  fx::fxNextGenEmitter_s* emitter = sweet->smellyEmitter;
  const uint32_t flags = emitter->flags;
  emitter->spawnPeriod = stopped;
  emitter->flags = flags | fx::kEmitterDeleteWhenDone;
  sweet->smellyHandle = -1;
  sweet->smellyEmitter = nullptr;
}

void SetEggAbilities(avatar::avatarInst_s* avatar, uint32_t on) {
  for (const uint32_t ability : kEggAbilities) {
    supportPinataMsg_Send_AbilityModify(avatar, ability, on);
  }
}

// A time from the stats in minutes, made seconds and stretched by up to a tenth at random.
float StatsTime(float minutes) {
  const float random = RandomOneToTwo();
  const float stretch = (random - 1.0f) * kTimeJitter + 1.0f;
  return stretch * minutes * 60.0f;
}

// The scene effect (an emitter of the particle system) behind a handle: the scene's emitter list handle >> 8 & 0xFF,
// its slot handle & 0xFF.
fx::fxNextGenEmitter_s* FxEmitter(app::appScene_s* scene, int32_t handle) {
  const fx::fxNextGenEmitterGroup_s* group = scene->fxNextGen.lists[(static_cast<uint32_t>(handle >> 8)) & 0xFFu];
  return group->slots[static_cast<uint32_t>(handle) & 0xFFu];
}

}  // namespace

// The sweet rested on the surface at pos, when a position is given (a thin wrapper of
// supportPinataAvatarPosRePosOnDiggSurfByVolume; name unknown).
void supportPinataAvatarSweetRePosIfGiven(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  if (pos == nullptr) {
    return;
  }
  supportPinataAvatarPosRePosOnDiggSurfByVolume(avatar, pos, rot);
}
DETIP_NATIVE(sub_8235F628, supportPinataAvatarSweetRePosIfGiven);

// supportPinataAvatarSweetInit(avatar, sweet, data, healthyTime, rottingTime, bounce, hiddenFromAiTimer, smelly,
// smellRadius, restored): the sweet set up. A new one (restored 0) takes its velocity and spin from data, rests
// (maturity 2), is not mature and gets its juice's default and its height offset. Every sweet then takes the floats
// given, whether it smells and how far, has no smelly fx, its colour applied and its squash effect loaded from data's
// asset.
void supportPinataAvatarSweetInit(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const supportPinataAvatarSweetInitData_s* data, float healthyTime, float rottingTime, float bounce, float hiddenFromAiTimer, uint32_t smelly, float smellRadius, int32_t restored) {
  if (restored == 0) {
    pinataavatar::pinataavatarInst_s* pinata = PinataAvatarOf(avatar);
    pinata->velocity = data->velocity;
    sweet->rotation = data->spin;
    sweet->maturity = 2;
    sweet->mode = restored;
    sweet->wantedMode = restored;
    sweet->nextWantedMode = restored;
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
    sweet->health = 1;
    juice->health = static_cast<float>(kSweetHealthValues[1]);
    sweet->timer = 0.0f;
    sweet->shouldStartTimer = 1;
    sweet->hiddenFromAiTimer = 0.0f;
    avatar->_pinata.isMature = static_cast<uint32_t>(restored);
    pinataavatar::pinataavatarInstSetMature(avatar, 0);
    pinataavatar::pinataavatarSetYOffset(avatar);
  }
  sweet->healthyTime = healthyTime;
  sweet->rottingTime = rottingTime;
  sweet->avatar = avatar;
  sweet->bounce = bounce;
  sweet->hasBadSmell = smelly;
  sweet->hiddenFromAiTimer = hiddenFromAiTimer;
  sweet->smellyHandle = -1;
  sweet->badSmellRange = smellRadius;
  supportPinataAvatarSweetApplyColour(avatar, sweet);
  supportPinataAvatarSquashInitSquashEffect(avatar, &sweet->squashEffect, data->squashAid);
}
DETIP_NATIVE(sub_8256CDC0, supportPinataAvatarSweetInit);

// supportPinataAvatarSweetDestruct(avatar, sweet): the sweet's food source removed, its smelly fx told to finish, its
// eat state released, its patch up task cancelled and its ignore list freed.
void supportPinataAvatarSweetDestruct([[maybe_unused]] avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet) {
  if (sweet->foodSource != nullptr) {
    scene::scenePinataFoodSourceRemove(sweet->foodSource);
    sweet->foodSource = nullptr;
  }
  if (sweet->smellyHandle != -1) {
    FinishSmellyEmitter(sweet, -1.0f);
  }
  supportPinataAvatarEatRelease(&sweet->eatData);
  Ptr<game::gameIdPatchupTask_s>* task = &sweet->squashEffect.patchupTask;
  if (*task != nullptr) {
    game::gameIdPatchupCancelTask(*task);
    *task = nullptr;
  }
  ds::dsList2Destruct(&sweet->avatarIgnoreHitsList);
}
DETIP_NATIVE(sub_8256CEF8, supportPinataAvatarSweetDestruct);

// supportPinataAvatarSweetSetGolfShot(avatar, sweet): the sweet hit like a golf ball: the golf callout for its tag with
// its emitters, the avatars near it it passes through found (all of them, into the ignore list), the sweet flicked,
// its hit count (its colour, up to 99) raised and sent on a host, the golf stat counted, and the hit or putt sound
// played where it was.
void supportPinataAvatarSweetSetGolfShot(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const scene::scenePinataSearchFlags_s filter = {0, 4, 0};
  sweet->isGolfShot = 1;
  int32_t callout = 94;
  switch (tags::BehaviourTag(sweet->avatar->_pinata.tag)) {
    case 1376:
      callout = 95;
      break;
    case 1371:
    case 1378:
      callout = 93;
      break;
    case 1355:
    case 1373:
    case 1374:
    case 1375:
      callout = 96;
      break;
    default:
      break;
  }
  avatar::avatarCalloutExec(&avatar->_callout, callout, meCreateEmittersCalloutCallback, nullptr, avatar, reinterpret_cast<avatar::avatarInst_s*>(&sweet->trailFx));
  ds::dsList2_s* list = &sweet->avatarIgnoreHitsList;
  // The list is reused when it has a block size and a base; the reset clears its count.
  const bool reuse = list->blockSize != 0 && reinterpret_cast<uintptr_t>(list->base.get()) != static_cast<uintptr_t>(-1);
  app::appScene_s* scene = avatar->scene;
  int32_t tagFilter = scene::kScenePinataTagAny;
  int32_t classFilter = scene::kScenePinataClassAny;
  FindMatch found;
  if (reuse) {
    list->listSize = 0;
    list->top = list->base;
  } else {
    ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
    found = FindMatchFor(&classFilter, &tagFilter);
  }
  scene::meFindClose(scene, avatar, nullptr, found.typeOne, found.match, found.data, &filter, 0, 0.0f, nullptr, 1, meIgnoreHitsForGolfShotCallback, nullptr, list);
  supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeFlying);
  if (!IsClient()) {
    int32_t colour = static_cast<int32_t>(sweet->golfPar) + 1;
    colour = std::min(kColourMax, colour);
    sweet->golfPar = static_cast<uint8_t>(colour);
    supportPinataAvatarSweetNetSyncSendColour(avatar, sweet);
  }
  supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatGolfShots);
  supportPinataAvatarSweetApplyColour(avatar, sweet);
  const char* cue = sweet->isGolfChip != 0 ? kCueHitSweet : kCuePutt;
  app::appScene_s* sfxScene = avatar->scene;
  const uint32_t token = CueToken(cue);
  scene::sceneSfxOneShotHash(sfxScene, &token, &pos, nullptr, 1.0f);
}
DETIP_NATIVE(sub_8256CF88, supportPinataAvatarSweetSetGolfShot);

// meIgnoreHitsForGolfShotCallback(data, avatar): nonzero for the avatars a golf shot passes through (tag classes 29, 32
// and 33).
int32_t meIgnoreHitsForGolfShotCallback([[maybe_unused]] void* data, avatar::avatarInst_s* avatar) {
  const int32_t tagClass = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (tagClass == 29) {
    return 1;
  }
  if (tagClass <= 31) {
    return 0;
  }
  return tagClass <= 33 ? 1 : 0;
}
DETIP_NATIVE(sub_8256D2A8, meIgnoreHitsForGolfShotCallback);

// supportPinataAvatarSweetSetInitialActionRestOnFloor(avatar, sweet, velocity, flag, value): the sweet resting on the
// floor (flying to lie in state 3 with flag, else lying), mature, moving with velocity when given, spun at random.
void supportPinataAvatarSweetSetInitialActionRestOnFloor(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const ml::mlVec* velocity, uint32_t flag, uint32_t value) {
  if (flag != 0) {
    sweet->wantedMode = kSweetModeFlying;
    sweet->nextWantedMode = kSweetModeLying;
  } else {
    sweet->wantedMode = kSweetModeLying;
  }
  sweet->maturity = 4;
  avatar->_pinata.isMature = 1;
  pinataavatar::pinataavatarInstSetMature(avatar, 1);
  if (velocity != nullptr) {
    pinataavatar::pinataavatarInst_s* pinata = PinataAvatarOf(avatar);
    pinata->velocity = *velocity;
  }
  RandomSpin(sweet);
  sweet->shouldNotifyAnimalsOnRest = value;
}
DETIP_NATIVE(sub_8256DBA0, supportPinataAvatarSweetSetInitialActionRestOnFloor);

// The sweet thrown from one point towards another (name proposed): flying to lie in state 3, its velocity the step from
// from to to on x and z with 100 up, spun at random.
void supportPinataAvatarSweetSetThrownAt(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, [[maybe_unused]] uint32_t unused, const ml::mlVec* from, const ml::mlVec* to) {
  const float dx = to->x - from->x;
  const float dz = to->z - from->z;
  sweet->scaleStep = 3.0f;
  sweet->wantedMode = kSweetModeGrowing;
  sweet->nextWantedMode = kSweetModeLying;
  pinataavatar::pinataavatarInst_s* pinata = PinataAvatarOf(avatar);
  pinata->velocity = {dx, 100.0f, dz};
  RandomSpin(sweet);
  sweet->shouldNotifyAnimalsOnRest = 1;
}
DETIP_NATIVE(sub_8256DCD0, supportPinataAvatarSweetSetThrownAt);

// supportPinataAvatarSweetCommonStatsGetHealthyTime(stats) and ...GetRottingTime(stats): how long a sweet stays
// healthy, and takes to rot, in seconds.
float supportPinataAvatarSweetCommonStatsGetHealthyTime(const supportPinataAvatarSweetCommonStats_s* stats) {
  return StatsTime(stats->healthyTimePeriod);
}
DETIP_NATIVE(sub_8256DDE8, supportPinataAvatarSweetCommonStatsGetHealthyTime);

float supportPinataAvatarSweetCommonStatsGetRottingTime(const supportPinataAvatarSweetCommonStats_s* stats) {
  return StatsTime(stats->rottenTimePeriod);
}
DETIP_NATIVE(sub_8256DE80, supportPinataAvatarSweetCommonStatsGetRottingTime);

// supportPinataSweetCreateSmellyEmitter(avatar, sweet): the smelly fx of a smelly sweet started at its position, once.
// The original reads a sweet without stats' smelly flag from low memory (address 856); here such a sweet does not
// smell.
void supportPinataSweetCreateSmellyEmitter(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet) {
  stats::statsCommon_s* stats = OwnStats(avatar);
  const supportPinataAvatarSweetCommonStats_s* sweetStats = stats != nullptr ? stats::statsCommonGetSweetCommon(stats) : nullptr;
  app::appScene_s* scene = avatar->scene;
  if (scene == nullptr || sweetStats == nullptr || sweetStats->useFX == 0 || sweet->smellyHandle != -1) {
    return;
  }
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  runTime->flags |= avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR | avatar::kRunTimeHasScale;
  runTime->wp = pos;
  runTime->pyr = {};
  runTime->scale = 0.5f;
  uint8_t aid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(sweetStats->sweetFX, aid);
  const int32_t handle = fx::fxNextGenSceneExecAsset(&scene->fxNextGen, aid, runTime);
  sweet->smellyHandle = handle;
  if (handle != -1) {
    sweet->smellyEmitter = FxEmitter(scene, handle);
  }
}
DETIP_NATIVE(sub_8256DF18, supportPinataSweetCreateSmellyEmitter);

// supportPinataAvatarSweetUnSquash(avatar, sweet): the sweet's squash started over (mode 1, its mode back to the one
// before), the avatar's deflect mask 4, the egg abilities on.
void supportPinataAvatarSweetUnSquash(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet) {
  sweet->mode = sweet->prevMode;
  supportPinataAvatarSquash_meSetMode(nullptr, &sweet->squashEffect, kSquashModeStart);
  avatar->_deflect.surfaceMask = 4;
  supportPinataAvatarSweet_meSetEggAbilities(avatar, 1);
}
DETIP_NATIVE(sub_8256E018, supportPinataAvatarSweetUnSquash);

// The sweet's colour applied (name proposed): a coloured sweet shows its hit count as its name and takes its tag's
// juice colour.
void supportPinataAvatarSweetApplyColour(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet) {
  char16_t name[kColourNameChars + 20];
  const int32_t tag = tags::BehaviourTag(avatar->_pinata.tag);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (!tags::IsGolfSweet(tag)) {
    return;
  }
  gl::glStringUnicodePrintf(name, kColourNameChars, kColourFormat, static_cast<uint32_t>(sweet->golfPar));
  juice->display.shown = 1;
  pinatajuice::pinatajuiceSetUserDefinedName(juice, name);
  switch (tag) {
    case 1375:
      juice->nameColour = 0xFFFF0000u;
      break;
    case 1376:
      juice->nameColour = 0xFF00FF00u;
      break;
    case 1377:
      juice->nameColour = 0xFF0000FFu;
      break;
    case 1378:
      juice->nameColour = 0xFFFFFF00u;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8256E5F0, supportPinataAvatarSweetApplyColour);

// supportPinataAvatarSweet_meSetEggAbilities(avatar, on): the egg abilities turned on or off.
void supportPinataAvatarSweet_meSetEggAbilities(avatar::avatarInst_s* avatar, uint32_t on) {
  SetEggAbilities(avatar, on);
}
DETIP_NATIVE(sub_8233D598, supportPinataAvatarSweet_meSetEggAbilities);

// meSetEggAbilities(avatar, on, extra): the egg abilities turned on or off, and ability 2 on when either is set.
void meSetEggAbilities(avatar::avatarInst_s* avatar, uint32_t on, uint32_t extra) {
  SetEggAbilities(avatar, on);
  supportPinataMsg_Send_AbilityModify(avatar, kEggAbilityExtra, on != 0 || extra != 0 ? 1u : 0u);
}
DETIP_NATIVE(sub_8235F638, meSetEggAbilities);

// supportPinataAvatarSweetSetMode(avatar, sweet, mode): the sweet moved to a mode, the one it leaves undone first:
// leaving growing (13) it takes its full scale and hits again, and leaving flying (1, also after growing) its food
// source goes back in its partition cube; leaving others sets whether its timer starts. Then the new mode: flying and
// growing (at a tiny scale) take the food source out of its cube; landing settles a slow sweet (its next mode, the host
// forcing the position) or flies on; lying ends a golf shot (its distance a player stat), drops the avatar its shot
// ignored, starts the timer and smell, and tells the animals it landed; rotting and bad set its health kind and value;
// squashed unsquashes when done; broken leaves the scene; eaten starts the eating. The egg abilities follow (on for
// landing, lying, rotting, a finished squash and carried, off otherwise).
void supportPinataAvatarSweetSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, int32_t mode) {
  const int32_t old = sweet->mode;
  if (old == mode) {
    return;
  }
  bool occupyAgain = false;
  switch (old) {
    case kSweetModeOwned:
      supportPinataAvatarSetupAvailability(avatar, 1);
      sweet->shouldStartTimer = 1;
      break;
    case kSweetModeLying:
    case kSweetModeRotting:
    case kSweetModeBad:
      sweet->shouldStartTimer = 1;
      break;
    case kSweetModeSquashed: {
      const int32_t squash = sweet->squashEffect.mode;
      if (squash == kSquashModeIntoCore || squash == kSquashModeLoopCore || squash == kSquashModeOutOfCore) {
        supportPinataAvatarSquashUndoSquash(&sweet->squashEffect, avatar);
      }
      sweet->shouldStartTimer = 1;
      break;
    }
    case kSweetModeGrowing: {
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
      const stats::statsCommon_s* stats = JuiceStats(juice);
      SetUniformScale(avatar, stats::statsCommonGetScale(stats));
      avatar->_hit.hitMask = 0;
      avatar::avatarHit_meInitialiseHits(avatar);
      avatar::avatarDeflectConstruct(avatar, 0);
      occupyAgain = true;
      break;
    }
    case kSweetModeFlying:
      occupyAgain = true;
      break;
    case kSweetModeCarried:
    case kSweetModeHidden:
      OccupyCube(sweet->foodSource);
      sweet->shouldStartTimer = 0;
      break;
    case kSweetModePickedUp:
      sweet->shouldStartTimer = 0;
      break;
    default:
      break;
  }
  if (occupyAgain) {
    if (!IsClient()) {
      OccupyCube(sweet->foodSource);
    }
    ml::mlVec pos;
    avatar::avatarPosGet(avatar, &pos);
    scene::scenePinataFoodSource_s* source = sweet->foodSource;
    scene::scenePinataFoodSourceUpdate(source, &pos, source->manager->scene);
  }

  sweet->mode = mode;
  uint32_t eggs = 1;
  switch (mode) {
    case kSweetModeGrowing:
      avatar->_hit.hitMask = 0;
      avatar->_deflect.surfaceMask = 0;
      SetUniformScale(avatar, kMinScale);
      [[fallthrough]];
    case kSweetModeFlying: {
      scene::scenePinataFoodSource_s* source = sweet->foodSource;
      if ((source->flags & scene::kFoodSourceEnabled) != 0) {
        LeaveCube(source);
      }
      eggs = 0;
      break;
    }
    case kSweetModeLanding: {
      pinataavatar::pinataavatarInst_s* pinata = PinataAvatarOf(avatar);
      const float step = avatar->_timer.secs;
      const float vx = pinata->velocity.x;
      const float vz = pinata->velocity.z;
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
      const float speedSquared = vx * vx + pinata->velocity.y * pinata->velocity.y + vz * vz;
      if (speedSquared < (step * step) * kLandSpeedScale) {
        if (IsHosting() && (JuiceLandingFlags(juice) & 1u) == 0) {
          supportPinataAvatarNetSyncSendForcePositionAndLand(avatar, &avatar->position, 1);
        }
        supportPinataAvatarPosRePosOnDiggSurfByVolume(avatar, nullptr, nullptr);
        if (sweet->nextWantedMode == kSweetModeFlying) {
          sweet->nextWantedMode = sweet->maturity == 4 ? kSweetModeLying : kSweetModeRotting;
        }
        supportPinataAvatarSweetSetMode(avatar, sweet, sweet->nextWantedMode);
        JuiceLandingFlags(juice) = JuiceLandingFlags(juice) & 0xFFFFFFFCu;
      } else {
        supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeFlying);
        if ((JuiceLandingFlags(juice) & 2u) != 0) {
          pinata->velocity.x = 0.0f;
          pinata->velocity.z = 0.0f;
        }
      }
      avatar::avatarCalloutExec(&avatar->_callout, kCalloutLand, nullptr, nullptr, avatar, avatar);
      return;
    }
    case kSweetModeLying: {
      if (sweet->isGolfShot != 0) {
        ml::mlVec pos;
        avatar::avatarPosGet(avatar, &pos);
        const float distance = Distance(sweet->initialShotPos, pos);
        supportPinataMsg_RaisePlayerStat(kStatGolfDistance, static_cast<uint32_t>(ml::ConvertToInt64TowardZero(distance)));
        sweet->isGolfShot = 0;
        supportAvatarTrailRelease(avatar, &sweet->trailFx);
      }
      avatar::avatarInst_s* dropped = sweet->trainToIgnore;
      if (dropped != nullptr) {
        ds::dsList2_s* list = &sweet->avatarIgnoreHitsList;
        uint8_t* const end = list->top;
        uint32_t index = 0;
        for (uint8_t* entry = list->base; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>), ++index) {
          if (reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry)->get() != dropped) {
            continue;
          }
          // dsList2RemoveBlock, inlined: the blocks after it moved down, the list one block shorter.
          const uint32_t stride = list->blockSize;
          uint8_t* const at = list->base + stride * index;
          uint8_t* const last = list->top - stride;
          if (at < last) {
            std::memmove(at, at + stride, static_cast<size_t>(last - at));
          }
          uint8_t* const top = list->top;
          const uint16_t size = list->blockSize;
          list->listSize = static_cast<uint16_t>(list->listSize + 0xFFFFu);
          list->top = top - size;
          break;
        }
        sweet->trainToIgnore = nullptr;
      }
      if (sweet->shouldStartTimer != 0) {
        sweet->timer = sweet->healthyTime;
        if (garden::SpaceCheck2(static_cast<uint32_t>(PinataAvatarOf(avatar)->juice.tagClass)) != 0) {
          sweet->timer *= kRestTimeScale;
        }
      }
      supportPinataSweetCreateSmellyEmitter(avatar, sweet);
      if (sweet->shouldNotifyAnimalsOnRest == 0) {
        break;
      }
      supportPinataAvatarSendAvatarDroppedToNearestAnimal(avatar);
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
      if (juice != nullptr && avatar->scene != nullptr) {
        garden::gardenMain_s* garden = PinataOf(avatar->scene)->garden;
        juice->creationPlayedTime = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
      }
      sweet->shouldNotifyAnimalsOnRest = 0;
      break;
    }
    case kSweetModePickedUp: {
      scene::scenePinataFoodSource_s* source = sweet->foodSource;
      if (source != nullptr) {
        LeaveCube(source);
      }
      if (sweet->smellyHandle != -1) {
        FinishSmellyEmitter(sweet, kFadedEmitterScale);
      }
      eggs = 0;
      break;
    }
    case kSweetModeRotting: {
      scene::scenePinataFoodSource_s* source = sweet->foodSource;
      source->flags |= scene::kFoodSourceBad;
      if (sweet->shouldStartTimer != 0) {
        sweet->timer = sweet->rottingTime;
        if (garden::SpaceCheck2(kSpaceSweets) != 0) {
          sweet->timer *= kRotTimeScale;
        }
      }
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
      sweet->health = 2;
      juice->health = static_cast<float>(kSweetHealthValues[1 + 1]);
      avatar::avatarCalloutExec(&avatar->_callout, kCalloutRot, nullptr, nullptr, avatar, avatar);
      break;
    }
    case kSweetModeBad: {
      LeaveCube(sweet->foodSource);
      if (sweet->shouldStartTimer != 0) {
        sweet->timer = kRotTimeScale;
      }
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
      sweet->health = 3;
      eggs = 0;
      juice->health = static_cast<float>(kSweetHealthValues[1 + 2]);
      break;
    }
    case kSweetModeSquashed:
      if (supportPinataAvatarSquashUpdateSquashEffect(avatar, &sweet->squashEffect) == 0) {
        eggs = 0;
        break;
      }
      supportPinataAvatarSweetUnSquash(avatar, sweet);
      break;
    case kSweetModeBroken:
      scene::sceneAvatarRemoveInstX(avatar);
      eggs = 0;
      break;
    case kSweetModeEaten: {
      const int32_t kind = sweet->health;
      sweet->eatData.timer = 0.0f;
      sweet->eatData.variable = sweet->eatenCallback;
      sweet->eatData.health = static_cast<float>(kSweetHealthValues[kind]);
      supportPinataAvatarEat_meSetMode(avatar, &sweet->eatData, sweet->foodSource, kEatModeExplode);
      supportPinataAvatarSetupAvailability(avatar, 0);
      eggs = 0;
      break;
    }
    case kSweetModeOwned:
      supportPinataAvatarSetupAvailability(avatar, 0);
      eggs = 0;
      break;
    case kSweetModeCarried:
      LeaveCube(sweet->foodSource);
      break;
    case kSweetModeHidden:
      LeaveCube(sweet->foodSource);
      eggs = 0;
      break;
    default:
      break;
  }
  supportPinataAvatarSweet_meSetEggAbilities(avatar, eggs);
}
DETIP_NATIVE(sub_8256D2D8, supportPinataAvatarSweetSetMode);

// supportPinataAvatarSweet_Serialise(stream, sweet): the sweet read or written: its food source (a read makes a new one
// in the scene's food sources when the node is there), timers, smell, scale step, health, modes, maturity, spin,
// squash effect, eat data, golf shot state and trail (whose handle a read clears, as it does the emitter's), the avatars
// its shot ignores, its par, start and the session key of the player who flicked it. Returns 1.
int32_t supportPinataAvatarSweet_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarSweet_s* sweet) {
  using namespace serialise;
  constexpr uint32_t kNodeFoodSource = 0xFFFF985Eu;   // -26530
  constexpr uint32_t kNodeSquashEffect = 0xFFFFB400u;  // -19456
  constexpr uint32_t kNodeEatData = 0xFFFFB3F9u;       // -19463
  constexpr uint32_t kNodeTrailFx = 9057;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataAvatarSweet_s)));
  scene::scenePinataFoodSourceWorkspace_s* foodSources = &PinataOf(sweet->avatar->scene)->foodSource;
  const uint32_t type = stream->streamType;
  scene::scenePinataFoodSource_s* source = nullptr;
  bool haveSource = false;
  if (type == kStreamRead || type == kStreamReadStub) {
    serialiseTreeNode_s* node = serialiseStreamReadFindStructureNodeX(stream, kNodeFoodSource, "foodSource", 1);
    if (node != nullptr) {
      source = static_cast<scene::scenePinataFoodSource_s*>(ds::dsPageListInsert(&foodSources->list));
      gl::glMemClear1(source, 0, static_cast<uint32_t>(sizeof(scene::scenePinataFoodSource_s)));
      source->manager = foodSources;
      scene::scenePartitionInstInitialise(&source->partition, source);
      source->partition.listMask |= kFoodSourceSweetFlag;
      serialiseStreamReadBeginStructureX2(stream, node, source, "foodSource", kNodeFoodSource);
      sweet->foodSource = source;
      haveSource = true;
    }
  } else {
    source = sweet->foodSource;
    if (source != nullptr) {
      serialiseStreamWriteBeginStructureX(stream, source, "foodSource", kNodeFoodSource, 1);
      haveSource = true;
    }
  }
  if (haveSource) {
    scene::scenePinataFoodSource_Serialise(stream, source);
    serialiseStreamRW_EndStructureX2(stream);
  }

  RWFloat(stream, &sweet->timer, "timer");
  RWFloat(stream, &sweet->hiddenFromAiTimer, "hiddenFromAiTimer");
  RWBool(stream, &sweet->hasBadSmell, "hasBadSmell");
  RWFloat(stream, &sweet->badSmellRange, "badSmellRange");
  RWFloat(stream, &sweet->scaleStep, "scaleStep");
  RWIntLeaveSuccess(stream, &sweet->health, "health");
  // Native only: a sweet saved by a native build from before the health words were read right holds the opposite juice
  // health (0 while healthy, 1 while rotting). The guest keeps the juice health the word of the sweet's kind at all
  // times, so a read sets it from the kind; for a save the guest wrote this changes nothing.
  if (stream->streamType == kStreamRead && sweet->health >= 1 && sweet->health <= 3 && sweet->avatar != nullptr) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(sweet->avatar);
    if (juice != nullptr) {
      juice->health = static_cast<float>(kSweetHealthValues[sweet->health]);
    }
  }
  RWIntLeaveSuccess(stream, &sweet->prevMode, "prevMode");
  RWIntLeaveSuccess(stream, &sweet->mode, "mode");
  RWIntLeaveSuccess(stream, &sweet->wantedMode, "wantedMode");
  RWIntLeaveSuccess(stream, &sweet->nextWantedMode, "nextWantedMode");
  RWIntLeaveSuccess(stream, &sweet->maturity, "maturity");
  RWStructure(stream, &sweet->rotation, "rotation", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  RWBool(stream, &sweet->shouldStartTimer, "shouldStartTimer");
  RWStructure(stream, &sweet->squashEffect, "squashEffect", kNodeSquashEffect, 1, supportPinataAvatarSquashScaleEffect_Serialise);
  RWStructure(stream, &sweet->eatData, "eatData", kNodeEatData, 1, supportPinataAvatarEatData_Serialise);
  // The emitter's handle does not survive a read.
  sweet->smellyHandle = stream->streamType == kStreamRead ? -1 : sweet->smellyHandle;
  RWBool(stream, &sweet->shouldNotifyAnimalsOnRest, "shouldNotifyAnimalsOnRest");
  RWBool(stream, &sweet->isGolfShot, "isGolfShot");
  RWBool(stream, &sweet->isGolfChip, "isGolfChip");
  supportAvatarTrail_s* trail = &sweet->trailFx;
  if (serialiseStreamRW_BeginStructureX(stream, trail, "trailFx", kNodeTrailFx, 1) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportAvatarTrail_s)));
    // The trail's handle does not survive a read either.
    trail->effect = stream->streamType == kStreamRead ? nullptr : trail->effect.get();
    if (serialiseStreamRW_EndStructureX2(stream) == 0) {
      serialiseStreamRW_Failed(stream, trail, static_cast<uint32_t>(sizeof(supportAvatarTrail_s)));
    }
  } else {
    serialiseStreamRW_Failed(stream, trail, static_cast<uint32_t>(sizeof(supportAvatarTrail_s)));
  }
  ds::dsList2_s* ignored = &sweet->avatarIgnoreHitsList;
  for (uint8_t* item = ds::dsList2SerialiseInitX(stream, ignored, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), "avatarIgnoreHitsList"); item != nullptr; item = ds::dsList2SerialiseLoopX(stream, ignored, item)) {
    RWPointer(stream, reinterpret_cast<Ptr<avatar::avatarInst_s>*>(item), "listItem");
  }
  RWByte(stream, &sweet->golfPar, "golfPar");
  RWStructure(stream, &sweet->initialShotPos, "initialShotPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWByte(stream, &sweet->sessionKeyOfPlayerFlickingSweet, "sessionKeyOfPlayerFlickingSweet");
  RWPointer(stream, &sweet->trainToIgnore, "trainToIgnore");
  return 1;
}
DETIP_NATIVE(sub_8256E6D0, supportPinataAvatarSweet_Serialise);

}  // namespace detip::native::support
