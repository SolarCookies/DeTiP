// entity_body_pinata_animevent, native: the anim events of a pinata body: footsteps with their sound, blinks and eye
// moods, sweets launched from a locator, the messages sent to the avatar trampling it, the ground dug and grass and sand
// brushed by its anim; and the accessory achievement check.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animevent.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_blink.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_eyes.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/garden/garden_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/ruffian_tags.h"
#include "ml/ml_rnd.h"
#include "ml/ml_rotate.h"
#include "ml/ml_vec_ops.h"
#include "game/ml/ml_rnd/ml_rnd_clock.h"
#include "game/ml/ml_vec/ml_vec_angle.h"

namespace detip::native::entity {

using namespace bodypinata;

namespace {

constexpr int32_t kTagFootstepSurface = 664;  // the tag whose name is the footstep's second part
constexpr uint32_t kCueSize = 128;
constexpr uint32_t kSfxChannelFootstep = 3;
constexpr float kVolumeLow = 0.8f;                                 // 0x3F4CCCCD (8204CCD0)
constexpr float kVolumeRange = std::bit_cast<float>(0x3E4CCCCCu);  // 0.2 less an ulp (82161904)

// The anim events (the message's event: its id at +8) the pinata body handles, from 6 to 97.
constexpr uint32_t kEventFirst = 6;
constexpr uint32_t kEventFootDown = 6;
constexpr uint32_t kEventBlink = 56;
constexpr uint32_t kEventEyeMood = 57;
constexpr uint32_t kEventLaunchSweet = 74;
constexpr uint32_t kEventTramplerHit = 94;
constexpr uint32_t kEventTramplerThrown = 95;
constexpr uint32_t kEventDig = 96;
constexpr uint32_t kEventBrush = 97;
constexpr uint32_t kEventLast = 97;

constexpr uint32_t kMsgTramplerHit = 366;
constexpr uint32_t kMsgTramplerThrown = 440;
constexpr float kEyesClosedSpeed = 10.0f;  // 8210A9F4 (the timers' table +8)
constexpr int32_t kEyesClosed = 1;
constexpr int32_t kEyesSquinting = 3;

constexpr float kBrushMargin = 20.0f;      // 8215C718
constexpr float kSpreadBase = -1.0f;       // 820F5ABC
constexpr float kAngleLow = std::bit_cast<float>(0xC0490FDBu);   // -pi (821613D0)
constexpr float kAngleHigh = std::bit_cast<float>(0x40490FDBu);  // pi (8216123C)
constexpr int32_t kDefIdDiggableBackground = 23;  // the pinatabg class whose background carries the diggable ground
constexpr uint32_t kStrategyDigging = 1066;       // the digger's strategy while it digs
constexpr int32_t kSweetCoughUpOwn = 1;           // the body's override that takes the event's own sweet
constexpr int32_t kClassLaunched = 28;            // spawned sweets of these classes start their own way
constexpr int32_t kClassRestsOnFloor = 35;

// The brush and dig settings (the guest's register and stack arguments).
constexpr uint32_t kBrushMode = 3;
constexpr uint32_t kGrassMask = 11;

// The garden's diggable surface: the first background of its scene when that is a diggable background (class 23),
// null otherwise.
diggablesurface::diggablesurfaceInst_s* GardenSurface(garden::gardenMain_s* garden) {
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(garden));
  if (background == nullptr || static_cast<int32_t>(AsObj(background)->defId) != kDefIdDiggableBackground) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// The pinata's brush radius: its body radius at its scale, plus 20.
float BrushRadius(const entityBodyPinataInst_s* body) {
  return ActorOf(body)->scale.z * body->pinataBody.actorBody.radius + kBrushMargin;
}

// The eyes closed (or squinting) for the closed time.
void CloseEyes(entityBodyPinataInst_s* body, int32_t state) {
  body->_blink.mode = kBlinkModeEnded;
  body->_eyes.state = state;
  body->_eyes.speed = kEyesClosedSpeed;
}

// The pose of the avatar's drawn model, null without a model.
anim::animPose_s* ModelPose(avatar::avatarInst_s* avatar) {
  model::modelInst_s* model = avatar->_model.draw;
  return model != nullptr ? gl::glModelGetPose(model) : nullptr;
}

}  // namespace

// meFootStepGetBestMatch(actor, surface, cue): the footstep cue for the pinata's tag on the surface tag (664 in retail,
// whatever is passed), else its default footstep, else the default of all (in capitals).
void meFootStepGetBestMatch(avatar::avatarInst_s* actor, [[maybe_unused]] int32_t surface, char* cue) {
  const char* name = support::supportPinataTagGetResourceName(TagOf(actor));
  const char* surfaceName = support::supportPinataTagGetShortestName(kTagFootstepSurface);
  audio::audioCueIdPrintf(cue, "XACT_CUE_%s_FSTP%s", name, surfaceName);
  if ((audio::audioCueExists(audio::audioCueIdGetToken(cue)) & 0xFFu) != 0) {
    return;
  }
  audio::audioCueIdPrintf(cue, "XACT_CUE_%s_FSTPDEFAULT", name);
  if ((audio::audioCueExists(audio::audioCueIdGetToken(cue)) & 0xFFu) != 0) {
    return;
  }
  // strncpy_s(cue, 128, default, 127): the default name fits, so it is copied whole with its terminator.
  constexpr char kDefaultCue[] = "XACT_CUE_FOOTSTEPDEFAULT_FSTPDEFAULT";
  static_assert(sizeof(kDefaultCue) <= kCueSize);
  std::memcpy(cue, kDefaultCue, sizeof(kDefaultCue));
  for (char* c = cue; *c != 0; ++c) {
    const int32_t ch = static_cast<int8_t>(*c);
    if (ch >= 'a' && ch <= 'z') {
      *c = static_cast<char>(ch - 32);
    }
  }
}
DETIP_NATIVE(sub_8255DA40, meFootStepGetBestMatch);

// meFootDown(body): a footstep's sound for the pinata, at a volume from 0.8 to 1 by how fast it moves on the ground
// against the speed of a full footstep.
static void meFootDown(entityBodyPinataInst_s* body) {
  avatar::avatarInst_s* actor = ActorOf(body);
  const entityBodyPinataInst_s* own = BodyOfActor(actor);
  const avatar::avatarInst_s* avatar = ActorOf(own);
  const actor::actorBodyMove_s& move = own->pinataBody.actorBody._move;
  const float walk = move.maxSpeedScalar * move.maxSpeed;
  const float speed = LengthXZ(avatar->velocity) / walk;
  const float ratio = std::min(speed, 1.0f);
  const float wanted = ratio * kVolumeRange + kVolumeLow;
  float volume;
  if (wanted > 1.0f) {
    volume = 1.0f;
  } else if (wanted < kVolumeLow) {
    volume = kVolumeLow;
  } else {
    volume = wanted;
  }
  char cue[kCueSize];
  cue[0] = 0;
  meFootStepGetBestMatch(actor, kTagFootstepSurface, cue);
  avatar::avatarSfxRequestExecDefault(actor, kSfxChannelFootstep, cue, 0u, 0u, 0u, volume);
}
DETIP_NATIVE(sub_82385268, meFootDown);

// meLaunchSweet(body, msg, event): on the host, the event's count of sweets launched from the model locator it names,
// each at a random angle, along the locator's facing set to the launch speed and turned by a random spread. A digger
// only launches while its strategy digs; each sweet is the body's cough up tag (or the event's, the second one by its
// chance), when the garden's budget has room for it. A replayed event launches none.
static void meLaunchSweet(entityBodyPinataInst_s* body, const actor::actorAnimEventMsg_s* msg, const entityBodyPinataAnimEventLaunchSweet_s* event) {
  if (live::liveSessionInstIsClient(0u) != 0) {
    return;
  }
  avatar::avatarInst_s* actor = ActorOf(body);
  const uint32_t count = event->numSweets;
  app::appScene_s* scene = actor->scene;
  if (msg->phase != 0) {
    return;
  }
  const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(actor, event->locatorId);
  if (locator == nullptr) {
    return;
  }
  ml::mlVec position;
  ml::mlRot_s locatorRotation;  // read, then never used: the original reuses its room for each sweet's velocity
  ml::mlVec velocity;
  ml::mlRot_s spin;
  ml::mlRot_s angles;
  ml::mlMtx44 mtx;
  avatar::avatarModelLocatorGetPosition(actor, locator, &position);
  avatar::avatarModelLocatorGetRotation(actor, locator, &locatorRotation);
  db::dbLocatorGetMtx(locator, &actor->_mtx.basis, ModelPose(actor), &mtx);

  // The locator's facing: its x and y rows (times zero) plus its z row, set to the launch speed.
  const float rows[3] = {mtx.m[1][0] + mtx.m[0][0], mtx.m[1][1] + mtx.m[0][1], mtx.m[1][2] + mtx.m[0][2]};
  ml::mlVec direction{mtx.m[2][0] + rows[0] * 0.0f, mtx.m[2][1] + rows[1] * 0.0f, mtx.m[2][2] + rows[2] * 0.0f};
  ml::mlVecMeSetLength(&direction, event->launchSpeed);
  if (count == 0) {
    return;
  }
  spin.p = 0.0f;
  for (uint32_t left = count; left != 0; --left) {
    angles.p = ml::mlRndAngle(kAngleLow, kAngleHigh);
    angles.y = ml::mlRndAngle(kAngleLow, kAngleHigh);
    angles.r = ml::mlRndAngle(kAngleLow, kAngleHigh);

    // The spread turns the facing by a random angle about y and z, each from -spread to spread.
    const float first = RandomUnit();
    const float spread = event->launchSpread;
    const float low = spread * kSpreadBase;
    const float second = RandomUnit();
    const float spreadAgain = event->launchSpread;
    const float lowAgain = spreadAgain * kSpreadBase;
    spin.r = low + (spread - low) * first;
    spin.y = lowAgain + (spreadAgain - lowAgain) * second;
    ml::mlVecRotateByRot(&velocity, &spin, &direction);

    const int32_t tag = TagOf(actor);
    if (tags::IsRuffianTag(tag) && ActorPartOf(actor)->strategy->strategyId != kStrategyDigging) {
      continue;
    }
    // The cough up override is the animal body's (+4140), read from any pinata body as the original reads it.
    int32_t sweet = reinterpret_cast<entityBodyPinataAnimalInst_s*>(body)->overrideCoughUpSweetTag;
    if (sweet == kSweetCoughUpOwn) {
      // The tag lookup caches the tag in the name's first word, as the original writes into the event record.
      sweet = support::supportPinataTagGetFromName(const_cast<char*>(event->sweetTag));
      if (event->secondaryProbability > 0.0f) {
        if (ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), event->secondaryProbability)) {
          sweet = support::supportPinataTagGetFromName(const_cast<char*>(event->secondaryTag));
        }
      }
    }
    const int32_t kind = support::supportPinataTagClassify(sweet);
    if (garden::gardenBudgetGetIsTagAvailable(sweet, kind) == 0) {
      continue;
    }
    avatar::avatarInst_s* spawned = spawn::spawn_supportPinataCreateGeneral(scene, &position, &angles, 1.0f, sweet, 1.0f, actor);
    if (kind == kClassLaunched) {
      entityAvatarPinataSeedInst_s* const seed = SeedOf(spawned);
      seed->wantedMode = kSeedModeFall;
      seed->nextWantedMode = kSeedModeRest;
    } else if (kind == kClassRestsOnFloor) {
      support::supportPinataAvatarSweetSetInitialActionRestOnFloor(spawned, entityAvatarPinataSweetGetSweetData(spawned), &velocity, 1u, 0u);
    }
  }
}
DETIP_NATIVE(sub_82385348, meLaunchSweet);

// entityBodyPinataAnimEventMessage(body, msg): the pinata body's anim events: a footstep, a blink (looped, stopped,
// closed or squinting), an eye mood, sweets launched, the avatar that trampled it hit or thrown, the ground dug, and
// grass, sand and snow brushed. 1 when the event is the body's, else 0.
uint32_t entityBodyPinataAnimEventMessage(entityBodyPinataInst_s* body, actor::actorAnimEventMsg_s* msg) {
  const anim::animEvent_Common_Structure_s* event = msg->event;
  avatar::avatarInst_s* actor = ActorOf(body);
  const uint32_t id = event->eventId;
  if (id - kEventFirst > kEventLast - kEventFirst) {
    return 0;
  }
  switch (id) {
    case kEventFootDown:
      meFootDown(body);
      return 1;
    case kEventBlink:
      if (msg->phase != 0) {
        return 1;
      }
      switch (anim::animEventAs<anim::animEvent_Pinata_Blink_Structure_s>(event)->extra.type) {
        case 0:
          entityBodyPinataBlinkStartLoop(&body->_blink, 1u);
          return 1;
        case 1:
          entityBodyPinataBlinkStartLoop(&body->_blink, 0u);
          return 1;
        case 2:
          CloseEyes(body, kEyesClosed);
          return 1;
        case 3:
          CloseEyes(body, kEyesSquinting);
          return 1;
        default:
          return 1;
      }
    case kEventEyeMood: {
      const anim::animEventExtra_Pinata_Mood_s& eyes = anim::animEventAs<anim::animEvent_Pinata_Mood_Structure_s>(event)->extra;
      const int32_t mood = eyes.type;
      body->_mood.currentTimer = eyes.timeOut;
      body->_mood.currentMood = mood;
      entityBodyPinataEyesSetMood(body, &body->_eyes, mood);
      return 1;
    }
    case kEventLaunchSweet:
      if (IsLocal(actor)) {
        meLaunchSweet(body, msg, anim::animEventAs<entityBodyPinataAnimEventLaunchSweet_s>(event));
      }
      return 1;
    case kEventTramplerHit:
    case kEventTramplerThrown: {
      if (!IsLocal(actor)) {
        return 1;
      }
      avatar::avatarInst_s* trampler = body->pinataBody.targetAvatar;
      if (trampler == nullptr) {
        return 1;
      }
      obj::objMsg_s sent{};
      sent.id = id == kEventTramplerHit ? kMsgTramplerHit : kMsgTramplerThrown;
      SendMsg(trampler, &sent);
      return 1;
    }
    case kEventDig: {
      garden::gardenMain_s* garden = actor->scene->game->garden;
      if (live::liveSessionInstIsClient(0u) != 0) {
        return 1;
      }
      const int32_t tag = TagOf(actor);
      const ml::mlVec position = body->pinataBody.targetPosition;
      const float radius = tags::IsRuffianTag(tag) ? garden->ruffians.ruffiansControllerInst->coughUpDirtRadius : BrushRadius(BodyOfActor(actor));
      diggablesurface::diggablesurfaceInst_s* surface = GardenSurface(garden);
      diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, &position, radius, 0.0f, 0.0f, kBrushMode, 1u, 0u, 0u, 1u, 1u);
      return 1;
    }
    case kEventBrush: {
      diggablesurface::diggablesurfaceInst_s* surface = GardenSurface(actor->scene->game->garden);
      if (surface == nullptr || live::liveSessionInstIsClient(0u) != 0) {
        return 1;
      }
      const entityBodyPinataInst_s* pinata = BodyOfActor(actor);
      const float x = body->pinataBody.targetPosition.x;
      const float z = body->pinataBody.targetPosition.z;
      const ml::mlVec position{x, body->pinataBody.targetPosition.y, z};
      const float radius = BrushRadius(pinata);
      diggablesurface::meApplyGrassBrush(surface, x, z, radius, kBrushMode, kGrassMask, 1u, 0u);
      diggablesurface::meApplyGrassRemoteBrush(x, z, radius, kBrushMode, kGrassMask, 0u);
      surface->tagCountCacheInvalid = 1;
      for (const uint32_t snow : {0u, 1u}) {
        diggablesurface::diggablesurfaceSandAndSnowApplyLocalBrush(surface, &position, BrushRadius(BodyOfActor(actor)), kBrushMode, snow, 1u);
      }
      return 1;
    }
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82384C40, entityBodyPinataAnimEventMessage);

// pinataactorAccessoryCheckAchievement(actor): on the actor's own box, an achievement earned (its stat set, the player
// told the first time, the juice's bonus value raised and its sound played, the accessory achievement 9216 announced the
// first time); with none earned, a pending value change of the juice sent and its relations synced.
void pinataactorAccessoryCheckAchievement(avatar::avatarInst_s* actor) {
  constexpr int32_t kJuiceOwnerShop = 3;
  constexpr uint32_t kBonusAchievement = 5;  // the juice's value bonus (its add[5])
  constexpr uint32_t kStatAchievementFirst = 7004;
  constexpr uint32_t kStatAchievementTold = 9234;
  constexpr uint32_t kStatAccessoryAchievement = 9216;
  constexpr uint32_t kStatAchievementChecked = 4599;
  constexpr uint32_t kEventCharacter = 1835;  // the character and line of the accessory achievement announcement
  constexpr uint32_t kEventLine = 18;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (juice != nullptr && juice->owner == kJuiceOwnerShop) {
    return;
  }
  uint32_t sound = 0;
  int32_t bonus = 0;
  uint32_t index = 0;
  const int32_t earned = entity::scenecontrol::entitySceneControlPinataAchievementsFindEarned(actor, &sound, &bonus, &index);
  if (earned == 0) {
    if (!IsLocal(actor)) {
      return;
    }
    pinatajuice::pinatajuiceInst_s* own = JuiceOf(actor);
    if (!(own->extraValueBreakdown.add[kBonusAchievement] > 0)) {
      return;
    }
    if (!IsLocal(own->avatar) || own->extraValueBreakdown.add[kBonusAchievement] == 0) {
      return;
    }
    own->extraValueBreakdown.add[kBonusAchievement] = 0;
    support::supportPinataMsg_Send_ValueChanged(own->avatar);
    pinatajuice::pinatajuice_meSyncDirtyRelations(own);
    return;
  }
  if (!IsLocal(actor)) {
    return;
  }
  const uint32_t stat = index + kStatAchievementFirst;
  const uint32_t had = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer());
  support::supportPinataMsg_Send_SetClearPlayerStat(stat, 1u);
  if (had == 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatAchievementTold);
  }
  pinatajuice::pinatajuiceInst_s* own = JuiceOf(actor);
  if (own->extraValueBreakdown.add[kBonusAchievement] != 0) {
    return;
  }
  app::appScene_s* scene = actor->scene;
  pinatajuice::pinatajuiceSetValueBonus(own, kBonusAchievement, bonus);
  if (scene != nullptr) {
    scene::sceneSfxOneShotHash(scene, &sound, nullptr, nullptr, 1.0f);
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatAccessoryAchievement, player::playerInstGetCurrentPlayer()) == 0) {
    support::supportPinataMsg_Send_SetClearPlayerStat(kStatAccessoryAchievement, 1u);
    game::gameEventSendCharacterFromTableEx(kEventCharacter, kEventLine, 0xFFFFFFFFu, actor, 0u, 0u, 0u, 0u, nullptr, 0u, 0u, 0u, 1u, 0xFFFFFFFFu, 0u, 0xFFFFFFFFu);
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatAchievementChecked, 1u);
}
DETIP_NATIVE(sub_8255D828, pinataactorAccessoryCheckAchievement);

}  // namespace detip::native::entity
