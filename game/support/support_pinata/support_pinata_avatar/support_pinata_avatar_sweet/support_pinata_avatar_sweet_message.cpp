// support_pinata_avatar_sweet_message, native: what a sweet does with the messages it gets: going into the scene, a new
// owner, impacts (a spade hit breaks it, a golf club hit flicks it), the avatars it knows about going away, and the
// animals nearby told it was dropped.

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_pincam_types.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats_support.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_pending.h"
#include "game/support/support_pinata_sweet_support.h"
#include "game/tags/sweet_tags.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

constexpr float kExplodeSize = 0.25f;                               // 0x8212F904
constexpr float kExplodeSpeed = std::bit_cast<float>(0x3D4CCCCDu);  // 0x820CC434, 0.05

constexpr uint32_t kFoodSourceSweet = 10;
constexpr uint32_t kSmellSlotLast = 127;  // the pinata workspace's smell slots run from 1 to 127

// The animal a sweet's drop is told to and the tag whose sweets tell nobody.
constexpr uint32_t kMsgSweetDropped = 483;
constexpr int32_t kTagNotTold = 1373;

constexpr int32_t kCalloutGolfShot = 135;
constexpr uint32_t kSfxImpact = 131;
constexpr uint32_t kHitGolfClub = 9;
constexpr uint32_t kHitIgnored = 7;
constexpr uint32_t kRewardEggBroken = 6;

// meGetFlickVelocity: the flick's tuning (the guest's floats at 0x82BA4EAC: the highest pitch a club lifts, the speed a
// unit of distance and the pitch scale), a random flick's pitch (from -pi / 2 up to -pi / 4) and speed, and the limits
// of the result (the clamp values doubles, rounded to float when stored).
constexpr float kFlickHighestPitch = std::bit_cast<float>(0x3E6E978Du);  // 0.233
constexpr float kFlickSpeedPerUnit = std::bit_cast<float>(0x403CCCCDu);  // 2.95
constexpr float kFlickPitchScale = 3.0f;
constexpr float kLowPitch = std::bit_cast<float>(0xBDB2B8C3u);        // 0x821616A8, -5 degrees
constexpr float kSlowDown = std::bit_cast<float>(0x3ECCCCCDu);        // 0x820C9F6C, 0.4
constexpr float kSandSpeedLow = std::bit_cast<float>(0x3DCCCCCDu);    // 0x8215C720, 0.1
constexpr float kSandPitchRange = std::bit_cast<float>(0x3EFFFFFEu);  // 0x821619C8, about 0.5
constexpr float kSandPitchLow = std::bit_cast<float>(0x3F4CCCCDu);    // 0x8204CCD0, 0.8
constexpr float kSurface19Speed = std::bit_cast<float>(0x3F333333u);  // 0x8204E438, 0.7
constexpr float kSurface20Speed = std::bit_cast<float>(0x3FC00000u);  // 0x820F5AA8, 1.5
constexpr float kRandomSpeed = 128.0f;                                // 0x82161134
constexpr float kQuarterTurn = std::bit_cast<float>(0x3F490FDBu);     // 0x821613E4, pi / 4
constexpr float kFlatLimitLow = -511.0f;                              // 0x821614AC
constexpr float kFlatLimitHigh = 511.0f;                              // 0x821614A8
constexpr double kFlatClampLow = -511.0;                              // 0x821619B8
constexpr double kFlatClampHigh = 511.0;                              // 0x821619C0
constexpr float kUpLimitLow = -800.0f;                                // 0x821619B0
constexpr float kUpLimitHigh = 800.0f;                                // 0x8210A9F0
constexpr double kUpClampLow = -800.0;                                // 0x821619A8
constexpr double kUpClampHigh = 800.0;                                // 0x821619A0

// The messages supportPinataAvatarSweetMessage handles itself.
constexpr uint32_t kMsgSquash = 19;
constexpr uint32_t kMsgSceneInsert = 44;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgAvatarRemoved2 = 316;
constexpr uint32_t kMsgRestored = 173;
constexpr uint32_t kMsgSetOwner = 260;
constexpr uint32_t kMsgEaten = 262;
constexpr uint32_t kMsgGetFoodSource = 269;
constexpr uint32_t kMsgPickedUp = 276;
constexpr uint32_t kMsgDropped = 279;
constexpr uint32_t kMsgIsHealthy = 284;
constexpr uint32_t kMsgSellable = 286;
constexpr uint32_t kMsgHide = 317;
constexpr uint32_t kMsgUnhideRest = 319;
constexpr uint32_t kMsgUnhide = 320;
constexpr uint32_t kMsgRePos = 336;
constexpr uint32_t kMsgIsLying = 352;
constexpr uint32_t kMsgGetSweet = 353;
constexpr uint32_t kMsgLand = 355;
constexpr uint32_t kMsgNetPos = 364;
constexpr uint32_t kMsgExpire = 368;
constexpr uint32_t kMsgNextMode = 370;
constexpr uint32_t kMsgImpact = 455;
constexpr uint32_t kMsgCanPlace = 479;
constexpr uint32_t kMsgIsSweet = 487;
constexpr uint32_t kMsgGetNextModeFrom = 641;
constexpr uint32_t kMsgSpadeHit = 642;
constexpr uint32_t kMsgCarried = 679;

constexpr uint32_t kJuiceHides = 8;  // a strategy flag of the juice's props: a dropped sweet hides once it rests
constexpr uint32_t kAbilityEdible = 9;
constexpr uint32_t kAbilitySellable = 122;
constexpr int32_t kColourStep = 5;
constexpr int32_t kColourLimit = 99;
constexpr float kExpireSoon = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4, 0.01

// The payloads of the messages the sweet reads and answers, as their senders lay them out.
struct MsgSquash_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> squasher;  // +0x04
  uint32_t unknown_08[7];
  uint32_t handled;                    // +0x24 set to 1 by the sweet
};

struct MsgAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

struct MsgWord_s {
  obj::objMsg_s head;
  uint32_t value;  // +0x04
};

struct MsgFoodSource_s {
  obj::objMsg_s head;
  Ptr<scene::scenePinataFoodSource_s> source;  // +0x04
};

struct MsgSweet_s {
  obj::objMsg_s head;
  Ptr<supportPinataAvatarSweet_s> sweet;  // +0x04
};

struct MsgPos_s {
  obj::objMsg_s head;
  Ptr<const ml::mlVec> pos;  // +0x04
};

// 455 Impact: the avatar it came from, where it hit, the direction a club swung, its kind, the hitter's session key and
// cursor.
struct MsgImpact_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> from;          // +0x04
  Ptr<const ml::mlVec> pos;                // +0x08
  Ptr<const ml::mlVec> direction;          // +0x0C
  uint32_t type;                           // +0x10
  uint32_t unknown_14;                     // +0x14
  uint32_t unknown_18;                     // +0x18
  uint8_t sessionKey;                      // +0x1C
  uint8_t unknown_1D[3];
  Ptr<cursor::cursorInst_s> cursor;        // +0x20
};

// 479 CanBePlaced: whether the avatar intersects others, whether it may be placed (twice), and the intersection
// test's scene, notify flag and lists.
struct MsgCanBePlaced_s {
  obj::objMsg_s head;
  uint32_t intersecting;                   // +0x04
  uint32_t placeable;                      // +0x08
  uint32_t placeable2;                     // +0x0C
  uint32_t unknown_10;                     // +0x10
  Ptr<app::appScene_s> scene;              // +0x14
  uint32_t notify;                         // +0x18
  Ptr<ds::dsList2_s> blockers;             // +0x1C
  Ptr<const ds::dsList2_s> ignore;         // +0x20
  uint32_t unknown_24;
};

// 483 SweetDropped: where it dropped and a flag.
struct MsgSweetDropped_s {
  obj::objMsg_s head;
  ml::mlVec pos;   // +0x04
  uint32_t flag;   // +0x10
};

template <typename T>
T* MsgAs(obj::objMsg_s* msg) {
  return reinterpret_cast<T*>(msg);
}

// A flick component clamped to its limits (the clamp values are doubles, rounded to float when stored).
float ClampFlat(float value) {
  double clamped = value;
  if (value < kFlatLimitLow) {
    clamped = kFlatClampLow;
  } else if (value > kFlatLimitHigh) {
    clamped = kFlatClampHigh;
  }
  return static_cast<float>(clamped);
}

// The next smell slot of the scene's pinata workspace (its flag byte at +0x14, 1 to 127) taken by a smelly sweet that
// has none yet.
void TakeSmellSlot(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet) {
  uint8_t& counter = PinataOf(avatar->scene)->flags[12];
  if (sweet->smellSlot != 0) {
    return;
  }
  sweet->smellSlot = counter;
  const uint8_t next = static_cast<uint8_t>(counter + 1);
  counter = next;
  if (next > kSmellSlotLast) {
    counter = 1;
  }
}

// The actor of a node of the scene's actor list (each actor's actorListNode, the first field of its actor part).
avatar::avatarInst_s* ActorOfNode(ds::dsLinkedListNode_s* node) {
  const uint32_t part = PartOffset<actor::actorInst_s>(entity::avatar_support::AvatarSizes().instance);
  return reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - part);
}

// The actor part of an avatar that is an actor.
actor::actorInst_s* ActorOf(avatar::avatarInst_s* avatar) {
  const uint32_t part = PartOffset<actor::actorInst_s>(entity::avatar_support::AvatarSizes().instance);
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(avatar) + part);
}

}  // namespace

// meGetFlickVelocity(avatar, fromCursor, direction, velocity, lifted): the velocity a flick gives the sweet. Along a
// given direction it flies at 128 with a random pitch; flicked by the player's cursor (fromCursor set) it flies away
// from the cursor at a speed that grows with the cursor's distance and a pitch from the cursor's own pitch less its
// flick power (too low, and lifted is cleared, the shot staying low and slow), adjusted by the surface it lies on;
// otherwise in a random direction at 128. The result is limited to 511 across and 800 up and down.
void meGetFlickVelocity(avatar::avatarInst_s* avatar, avatar::avatarInst_s* fromCursor, const ml::mlVec* direction, ml::mlVec* velocity, uint32_t* lifted) {
  float yaw = 0.0f;
  *lifted = 1;
  const bool noDirection = direction == nullptr || (direction->x == 0.0f && direction->y == 0.0f && direction->z == 0.0f);
  float pitch = 0.0f;
  float speed = 0.0f;
  bool fromPlayer = false;
  bool randomYaw = false;
  if (noDirection && fromCursor != nullptr) {
    // The player's cursor.
    app::appScene_s* scene = avatar->scene;
    scene::scenePinataCursorTargets_s* talk = scene != nullptr ? &PinataOf(scene)->cursorTargets : nullptr;
    cursor::cursorInst_s* player = talk != nullptr ? static_cast<cursor::cursorInst_s*>(talk->cursorShown) : nullptr;
    if (cursor::cursorInstIsSecondPlayer(player) != 0) {
      player = cursor::cursorInstGetPartnerCursor(player);
    }
    avatar::avatarInst_s* cursorAvatar = cursor::cursorInstGetAvatar(player);
    ml::mlVec sweetPos;
    ml::mlVec cursorPos;
    avatar::avatarPosGet(avatar, &sweetPos);
    avatar::avatarPosGet(cursorAvatar, &cursorPos);
    if (!ml::mlVecGetYawTo(&cursorPos, &sweetPos, &yaw)) {
      randomYaw = true;
    } else {
      fromPlayer = true;
      ml::mlRot_s rot;
      avatar::avatarRotGetPYR(cursorAvatar, &rot);
      const ml::mlVec delta = cursorPos - sweetPos;
      // The camera's lowest pitch (degrees) lowers the flick from the cursor's pitch.
      const float power = entity::EntityPincamBodyOf(ActorOf(cursorAvatar)->body)->lowestPitch;
      const float distance = Length(delta);
      ml::mlVec at;
      avatar::avatarPosGet(avatar, &at);
      const uint32_t surface = scene::sceneAStarGetSurfaceTypeAtPosition(&avatar->scene->aStar, &at) & 0xFFu;
      const float cursorPitch = rot.p;
      const float cappedPitch = std::min(cursorPitch, kFlickHighestPitch);
      const float rise = cappedPitch - power * ml::kDegreesToRadians;
      if (rise < 0.0f) {
        *lifted = 0;
        pitch = kLowPitch;
      } else {
        pitch = -rise * kFlickPitchScale;
      }
      speed = kFlickSpeedPerUnit * distance;
      bool slowed = true;
      switch (surface) {
        case 4: {
          const float first = RandomUnit();
          speed *= first * kSlowDown + kSandSpeedLow;
          const float second = RandomUnit();
          pitch *= second * kSandPitchRange + kSandPitchLow;
          break;
        }
        case 19:
          speed *= kSurface19Speed;
          break;
        case 20:
          if (*lifted != 0) {
            slowed = false;
            break;
          }
          speed *= kSurface20Speed;
          break;
        case 5:
        case 23:
        case 24:
          speed *= kSlowDown;
          break;
        default:
          break;
      }
      if (slowed && *lifted == 0) {
        speed *= kSlowDown;
      }
      *velocity = {};
      ml::mlVecFromPitchYawRad(velocity, pitch, yaw, speed);
      if (*lifted == 0) {
        velocity->y = 0.0f;
      }
    }
  }
  if (!fromPlayer) {
    float heading = 0.0f;
    if (!randomYaw && direction != nullptr && ml::mlVecGetYaw(direction, &yaw)) {
      heading = yaw;
      pitch = RandomUnit() * kQuarterTurn - ml::kHalfPi;
    } else {
      heading = RandomUnit() * ml::kTwoPi - ml::kPi;
      pitch = RandomUnit() * kQuarterTurn - ml::kHalfPi;
    }
    *velocity = {};
    ml::mlVecFromPitchYawRad(velocity, pitch, heading, kRandomSpeed);
  }
  velocity->x = ClampFlat(velocity->x);
  velocity->z = ClampFlat(velocity->z);
  const float up = velocity->y;
  if (up < kUpLimitLow) {
    velocity->y = static_cast<float>(kUpClampLow);
  } else if (up > kUpLimitHigh) {
    velocity->y = static_cast<float>(kUpClampHigh);
  } else {
    velocity->y = up;
  }
}
DETIP_NATIVE(sub_8256E070, meGetFlickVelocity);

// supportPinataAvatarSweetMessage(avatar, sweet, msg): a sweet's message handler. An eaten sweet hands every message to
// its eating. Otherwise it answers what it is asked (its food source, health, whether it lies, its next mode), reacts
// to being squashed, picked up, dropped, hidden, carried, landed, moved by the net, flicked and hit by a spade, and
// changes its abilities when it may or may not be sold. Returns 0 for the messages it consumes, else 1.
uint32_t supportPinataAvatarSweetMessage(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, obj::objMsg_s* msg) {
  const int32_t mode = sweet->mode;
  if (mode == kSweetModeEaten) {
    supportPinataAvatarEatMessageHandler(avatar, &sweet->eatData, sweet->foodSource, msg);
    return 1;
  }
  const auto setMode = [&](int32_t next) { supportPinataAvatarSweetSetMode(avatar, sweet, next); };
  const auto rePos = [&] { supportPinataAvatarPosRePosOnDiggSurfByVolume(avatar, nullptr, nullptr); };
  switch (msg->id) {
    case kMsgSquash: {
      MsgSquash_s* squash = MsgAs<MsgSquash_s>(msg);
      uint32_t result = 1;
      if (mode == kSweetModeLying || mode == kSweetModeRotting) {
        result = 0;
        avatar->_deflect.surfaceMask = 0;
        if (sweet->squashEffect.mode == kSquashModeStart) {
          avatar::avatarInst_s* squasher = squash->squasher;
          const int32_t current = sweet->mode;
          sweet->squashEffect.squashingAvatar = squasher;
          sweet->prevMode = current;
          setMode(kSweetModeSquashed);
        }
      }
      squash->handled = 1;
      return result;
    }
    case kMsgSceneInsert:
      supportPinataAvatarSweet_meHandleSceneInsertMsg(avatar, sweet, msg);
      return 0;
    case kMsgAvatarRemoved:
    case kMsgAvatarRemoved2:
      supportPinataAvatarSweet_meAvatarRemoved(avatar, sweet, MsgAs<MsgAvatar_s>(msg)->avatar);
      return 1;
    case kMsgRestored:
      if (sweet->hasBadSmell != 0) {
        TakeSmellSlot(avatar, sweet);
        if (sweet->mode == kSweetModeLying) {
          supportPinataSweetCreateSmellyEmitter(avatar, sweet);
        }
      }
      supportPinataAvatarSweetApplyColour(avatar, sweet);
      return 1;
    case kMsgSetOwner:
      supportPinataAvatarSweet_meHandleSetOwnerMsg(avatar, sweet, msg);
      return 1;
    case kMsgEaten:
      setMode(kSweetModeEaten);
      return 1;
    case kMsgGetFoodSource:
      MsgAs<MsgFoodSource_s>(msg)->source = sweet->foodSource;
      return 1;
    case kMsgPickedUp: {
      // A decoy only leaves its mode on a client.
      if (supportPinataObjIsDecoy(avatar) == 0 || IsClient()) {
        if (mode != kSweetModeHidden) {
          sweet->prevMode = mode;
        }
        setMode(kSweetModePickedUp);
      }
      const uint32_t colour = sweet->golfPar;
      if (colour != 0 && !IsClient()) {
        int32_t next = static_cast<int32_t>(colour) + kColourStep;
        next = std::min(kColourLimit, next);
        sweet->golfPar = static_cast<uint8_t>(next);
        supportPinataAvatarSweetNetSyncSendColour(avatar, sweet);
      }
      supportPinataAvatarSweetApplyColour(avatar, sweet);
      return 1;
    }
    case kMsgDropped: {
      if (supportPinataObjIsDecoy(avatar) != 0) {
        return 1;
      }
      sweet->shouldNotifyAnimalsOnRest = 1;
      int32_t next = kSweetModeHidden;
      if ((JuiceOf(avatar)->props & kJuiceHides) == 0) {
        if (sweet->prevMode == kSweetModeSquashed) {
          sweet->prevMode = kSweetModeLying;
        }
        next = sweet->prevMode;
      }
      sweet->nextWantedMode = next;
      pinataavatar::pinataavatarInst_s* pinata = PinataAvatarOf(avatar);
      pinata->velocity = {};
      setMode(kSweetModeFlying);
      supportPinataAvatarSweet_meTellNearbyAnimalsAboutSweetDropped(avatar);
      return 1;
    }
    case kMsgIsHealthy:
      MsgAs<MsgWord_s>(msg)->value = sweet->health == 1 ? 1u : 0u;
      return 1;
    case kMsgSellable: {
      if (IsClient()) {
        return 1;
      }
      const uint32_t allowed = MsgAs<MsgWord_s>(msg)->value != 0 ? 0u : 1u;
      supportPinataMsg_Send_AbilityModify(avatar, kAbilityEdible, allowed);
      supportPinataMsg_Send_AbilityModify(avatar, kAbilitySellable, allowed);
      pinataavatar::pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(avatar, allowed);
      return 1;
    }
    case kMsgHide:
      if (MsgAs<MsgAvatar_s>(msg)->avatar.get() == avatar) {
        sweet->prevMode = mode;
        setMode(kSweetModeHidden);
      }
      return 1;
    case kMsgUnhideRest:
      if (MsgAs<MsgAvatar_s>(msg)->avatar.get() == avatar) {
        setMode(sweet->prevMode);
        sweet->nextWantedMode = sweet->prevMode;
      }
      return 1;
    case kMsgUnhide:
      if (MsgAs<MsgAvatar_s>(msg)->avatar.get() == avatar) {
        setMode(sweet->prevMode);
      }
      return 1;
    case kMsgRePos:
      if (mode != kSweetModeFlying) {
        rePos();
      }
      return 0;
    case kMsgIsLying:
      if (mode == kSweetModeLying || mode == kSweetModeRotting) {
        MsgAs<MsgWord_s>(msg)->value = 1;
      }
      return 1;
    case kMsgGetSweet:
      MsgAs<MsgSweet_s>(msg)->sweet = sweet;
      return 0;
    case kMsgLand:
      if (mode == kSweetModeSquashed) {
        supportPinataAvatarSweetUnSquash(avatar, sweet);
      } else if (mode == kSweetModeFlying) {
        setMode(sweet->nextWantedMode);
      }
      if (sweet->mode == kSweetModeLanding) {
        setMode(sweet->nextWantedMode);
      }
      rePos();
      return 0;
    case kMsgNetPos:
      supportPinataAvatarNetSyncCalcNewPos(avatar, MsgAs<MsgPos_s>(msg)->pos, mode == kSweetModeFlying ? 1u : 0u);
      return 0;
    case kMsgExpire:
      sweet->timer = kExpireSoon;
      return 0;
    case kMsgNextMode:
      setMode(sweet->nextWantedMode);
      return 1;
    case kMsgImpact:
      supportPinataAvatarSweet_meHandleImpactMsg(avatar, sweet, msg);
      return 0;
    case kMsgCanPlace: {
      MsgCanBePlaced_s* place = MsgAs<MsgCanBePlaced_s>(msg);
      const uint32_t placeable = supportPinataCursorCanBePlaced(avatar, place->scene, 1);
      place->placeable = placeable;
      place->placeable2 = placeable;
      place->unknown_10 = 0;
      if (placeable == 0) {
        place->intersecting = 1;
        pinatajuice::pinatajuiceGetIsIntersectingOtherAvatars(avatar, place->scene, place->notify, place->blockers, place->ignore);
      }
      return 1;
    }
    case kMsgIsSweet:
      MsgAs<MsgWord_s>(msg)->value = 1;
      return 1;
    case kMsgGetNextModeFrom:
      MsgAs<MsgWord_s>(msg)->value = static_cast<uint32_t>(sweet->maturity);
      return 1;
    case kMsgSpadeHit:
      if (MsgAs<MsgWord_s>(msg)->value == 0) {
        supportPinataAvatarSweet_meKilledBySpade(avatar, sweet, nullptr);
      }
      return 0;
    case kMsgCarried:
      if (MsgAs<MsgWord_s>(msg)->value != 0) {
        sweet->prevMode = mode;
        setMode(kSweetModeCarried);
      } else {
        setMode(sweet->prevMode);
      }
      return 1;
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_825699A8, supportPinataAvatarSweetMessage);

// supportPinataAvatarSweet_meHandleSceneInsertMsg(avatar, sweet, msg): the sweet put in the scene: the avatar's own
// handling, a food source, a smell slot for smelly sweets (the workspace's counter, 1 to 127), its mode set again on a
// host, rested on the surface unless flying or growing, its smelly fx on a client, and a smelly sweet's drop sound.
void supportPinataAvatarSweet_meHandleSceneInsertMsg(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, obj::objMsg_s* msg) {
  pinataavatar::_pinataavatarMessageHandler(avatar, msg);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (sweet->foodSource == nullptr) {
    sweet->foodSource = scene::scenePinataFoodSourceInsert(&PinataOf(avatar->scene)->foodSource, avatar, avatar, nullptr, kFoodSourceSweet, 1);
  }
  if (sweet->hasBadSmell != 0) {
    TakeSmellSlot(avatar, sweet);
  }
  if (!IsClient() && juice->owner == 0) {
    supportPinataAvatarSweetSetMode(avatar, sweet, sweet->wantedMode);
  }
  if (juice->pickup.pickedUpBy.id.id == 0) {
    const int32_t mode = sweet->mode;
    if (mode != kSweetModeFlying && mode != kSweetModeGrowing) {
      supportPinataAvatarPosRePosOnDiggSurfByVolume(avatar, nullptr, nullptr);
    }
  }
  if (IsClient() && sweet->mode == kSweetModeLying) {
    supportPinataSweetCreateSmellyEmitter(avatar, sweet);
  }
  stats::statsCommon_s* stats = OwnStats(avatar);
  const supportPinataAvatarSweetCommonStats_s* sweetStats = stats != nullptr ? stats::statsCommonGetSweetCommon(stats) : nullptr;
  app::appScene_s* scene = avatar->scene;
  // The original reads a sweet without stats' smelly flag from low memory; here such a sweet plays no drop sound.
  if (scene == nullptr || sweetStats == nullptr || sweetStats->useFX == 0) {
    return;
  }
  const uint32_t token = audio::audioCueIdGetToken(sweetStats->sweetCue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
}
DETIP_NATIVE(sub_8256A8F0, supportPinataAvatarSweet_meHandleSceneInsertMsg);

// supportPinataAvatarSweet_meHandleSetOwnerMsg(avatar, sweet, msg): a sweet given an owner of kind 1, 11, 12 or 15
// becomes owned; one given back (kind 0) lies again when its juice's owner is of kind 12 or 15, the latter lying next
// with its mode before set to lying.
void supportPinataAvatarSweet_meHandleSetOwnerMsg(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, obj::objMsg_s* msg) {
  switch (MsgAs<MsgWord_s>(msg)->value) {
    case 0: {
      const int32_t kind = JuiceOf(avatar)->owner;
      if (kind == 12) {
        supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeLying);
      } else if (kind == 15) {
        supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeLying);
        sweet->prevMode = kSweetModeLying;
        sweet->nextWantedMode = kSweetModeLying;
      }
      break;
    }
    case 1:
    case 11:
    case 12:
    case 15:
      supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeOwned);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8256AA78, supportPinataAvatarSweet_meHandleSetOwnerMsg);

// supportPinataAvatarSweet_meHandleImpactMsg(avatar, sweet, msg): a hit on a sweet that is not broken: a golf club hit
// flicks a lying or rotting sweet (and the host tells the session); other hits (but type 7) damage it on the host,
// break it when its health is gone (an egg broken by a player is rewarded) and play the impact sound.
void supportPinataAvatarSweet_meHandleImpactMsg(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, obj::objMsg_s* msg) {
  MsgImpact_s* impact = MsgAs<MsgImpact_s>(msg);
  const int32_t mode = sweet->mode;
  if (mode == kSweetModeBroken) {
    return;
  }
  const uint32_t type = impact->type;
  if (type - 1u > 8u || type == kHitIgnored) {
    return;
  }
  if (type == kHitGolfClub) {
    if (mode != kSweetModeLying && mode != kSweetModeRotting) {
      return;
    }
    ml::mlVec velocity;
    meGetFlickVelocity(avatar, impact->from, impact->direction, &velocity, &sweet->isGolfChip);
    meFlickSweet(avatar, sweet, &velocity);
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
    uint32_t& landing = juice->speechevents.unknown_1C[1];  // the landing flags (+0x324)
    landing &= ~2u;
    sweet->sessionKeyOfPlayerFlickingSweet = impact->sessionKey;
    avatar::avatarPosGet(avatar, &sweet->initialShotPos);
    if (IsHosting() && live::liveSessionInstIsUserLocal(0, sweet->sessionKeyOfPlayerFlickingSweet) != 0) {
      supportPinataAvatarSweetNetSyncSendFlick(avatar, sweet, &velocity, impact->sessionKey, sweet->isGolfChip);
    }
    avatar::avatarCalloutExec(&avatar->_callout, kCalloutGolfShot, nullptr, nullptr, avatar, avatar);
    return;
  }
  if (IsClient()) {
    return;
  }
  const uint32_t strength = pinataavatar::pinataavatarImpactGetHitStrength(avatar, type);
  if (!(static_cast<int32_t>(pinataavatar::pinataavatarImpactInflictDamage(avatar, strength, 1)) > 0)) {
    supportPinataAvatarSweet_meKilledBySpade(avatar, sweet, impact->pos);
    if (tags::IsBadSweet(avatar->_pinata.tag)) {
      supportPinataRewardPlayerForAction(kRewardEggBroken, impact->sessionKey, impact->cursor, avatar, 0);
    }
  }
  pinataavatar::pinataavatarImpactPlayImpactSfx(avatar, kSfxImpact, -1, impact->cursor);
}
DETIP_NATIVE(sub_8256AB60, supportPinataAvatarSweet_meHandleImpactMsg);

// meFlickSweet(avatar, sweet, velocity): the sweet sent flying with velocity, spun at random, as a golf shot.
void meFlickSweet(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const ml::mlVec* velocity) {
  pinataavatar::pinataavatarInst_s* pinata = PinataAvatarOf(avatar);
  pinata->velocity = *velocity;
  RandomSpin(sweet);
  supportPinataAvatarSweetSetGolfShot(avatar, sweet);
}
DETIP_NATIVE(sub_8256AD20, meFlickSweet);

// supportPinataAvatarSweet_meTellNearbyAnimalsAboutSweetDropped(avatar): every actor of the scene of tag class 0 that
// can see the sweet (within its sight range) told where it dropped; sweets of tag 1373 tell nobody.
void supportPinataAvatarSweet_meTellNearbyAnimalsAboutSweetDropped(avatar::avatarInst_s* avatar) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  if (tags::BehaviourTag(avatar->_pinata.tag) == kTagNotTold) {
    return;
  }
  ds::dsLinkedListNode_s* node = avatar->scene->obj.actorListSentinel.nextPtr;
  if (node == nullptr) {
    return;
  }
  do {
    avatar::avatarInst_s* animal = ActorOfNode(node);
    if (animal->_pinata.tagClass == 0) {
      const float distanceSqr = avatar::avatarPosGetDistanceToAvatarSqr(avatar, animal);
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(animal);
      if (juice != nullptr) {
        stats::statsManagerUnit_s* senses = juice->statsUnit;
        if (senses != nullptr) {
          const stats::statsCommon_s* sensesStats = senses->common;
          if (sensesStats != nullptr) {
            const float range = stats::statsActorGetEyesightRange(stats::StatsAs<stats::statsActorCommon_s>(sensesStats));
            if (!(distanceSqr > range * range)) {
              MsgSweetDropped_s msg;
              obj::objMsgInit(&msg.head, kMsgSweetDropped);
              msg.flag = 1;
              msg.pos = pos;
              SendMsg(animal, &msg.head);
            }
          }
        }
      }
    }
    node = node->nextPtr;
  } while (node != nullptr);
}
DETIP_NATIVE(sub_8256AE18, supportPinataAvatarSweet_meTellNearbyAnimalsAboutSweetDropped);

// supportPinataAvatarSweet_meKilledBySpade(avatar, sweet, from): the sweet explodes into bits from where it was hit and
// is broken.
void supportPinataAvatarSweet_meKilledBySpade(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, const ml::mlVec* from) {
  supportAvatarFxExplodeFrom(avatar, kExplodeSize, kExplodeSpeed, 0, 0, from, 21);
  supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeBroken);
}
DETIP_NATIVE(sub_8256AF10, supportPinataAvatarSweet_meKilledBySpade);

// supportPinataAvatarSweet_meAvatarRemoved(avatar, sweet, removed): an avatar leaving the scene forgotten by the sweet:
// the one its shot ignores to the last, the one squashing it (the squash goes out of core), or one in its ignore list.
void supportPinataAvatarSweet_meAvatarRemoved(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, avatar::avatarInst_s* removed) {
  if (sweet->trainToIgnore.get() == removed) {
    sweet->trainToIgnore = nullptr;
    return;
  }
  if (removed == sweet->squashEffect.squashingAvatar.get()) {
    supportPinataAvatarSquash_meSetMode(avatar, &sweet->squashEffect, kSquashModeOutOfCore);
    return;
  }
  ds::dsList2_s* list = &sweet->avatarIgnoreHitsList;
  uint8_t* const top = list->top;
  uint32_t index = 0;
  for (uint8_t* entry = list->base; entry < top; entry += sizeof(Ptr<avatar::avatarInst_s>), ++index) {
    if (removed == reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry)->get()) {
      ds::dsList2RemoveBlock(list, list->base + list->blockSize * index);
      return;
    }
  }
}
DETIP_NATIVE(sub_8256AF78, supportPinataAvatarSweet_meAvatarRemoved);

}  // namespace detip::native::support
