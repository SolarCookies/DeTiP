// support_pinata_avatar_sweet_tick, native: a sweet's tick: its fall and spin, the bad smell a lying sweet spreads to
// the pinatas near it, its rot, and a golf shot that ends in a hole.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/fx/fx_types.h"
#include "game/obj/obj.h"
#include "game/ml/ml_rot.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_pending.h"
#include "game/support/support_pinata_sweet_support.h"
#include "game/tags/sweet_tags.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

constexpr float kMinScale = std::bit_cast<float>(0x3C23D70Au);    // 0x820E62A4, 0.01
constexpr float kSoonTimer = std::bit_cast<float>(0x3C23D70Au);   // 0x820E62A4, 0.01: a golf ball off the course

// The golf course's garden region: a bad sweet used as a ball goes off it.
constexpr uint32_t kRegionGolf = 3;

// The bad smell: once every 64 ticks, the pinatas in range (search attribute 2048, location 4) told with message 581
// (+4 the sweet).
constexpr scene::scenePinataSearchFlags_s kSmellFlags{2048u, 4u, 0u};
constexpr uint32_t kSmellTickMask = 0x3F;
constexpr uint32_t kMsgBadSmell = 581;

// The golf hole a shot drops into (tag class 29), the stats and game event it scores, the money it pays and the
// message the hole gets (369, +4 the sweet).
constexpr uint32_t kClassGolfHole = 29;
constexpr uint32_t kStatHoleInOne = 9210;
constexpr uint32_t kStatLongShot = 9211;
constexpr uint32_t kStatLongestShot = 9299;
constexpr uint32_t kStatFirstShotHole = 9297;
constexpr uint32_t kGameEventGolf = 17;
constexpr uint32_t kGameEventGolfLongShot = 5;
constexpr float kLongShot = 250.0f;                                // 0x82161734
constexpr uint32_t kMoneyAmount = 10;
constexpr float kMoneySpread = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720, 0.1
constexpr uint32_t kMsgHoled = 369;
constexpr char kCueCheer[] = "XACT_CUE_GOLF_CHEER";        // 0x8213D9BC
constexpr char kCueApplause[] = "XACT_CUE_GOLF_APPLAUSE";  // 0x8213D9D0

// The fall: its gravity and the drag of a shot that may not bounce, the volumes a golf shot is tested with (mask 1024)
// against the holes (0x100000), and the most a shot may move between tests.
constexpr float kFallGravity = std::bit_cast<float>(0xC37A0000u);  // 0x821618E0, -250
constexpr float kFallDrag = 100.0f;                                // 0x8215C72C
constexpr uint32_t kVolumeGolf = 1024;
constexpr uint32_t kHitGolfHole = 0x100000;
constexpr float kGolfHitMove = 4.0f;                               // 0x8216118C

// A landing's spin: random within the scale times its speed (+-0.25 by default; a golf shot slower on sand (surface 4),
// surface 19 and the dead surfaces 5, 23 and 24, with its speed scaled there too), and the bounce sound below a fall
// speed of -50.
constexpr float kSpinScale = std::bit_cast<float>(0x3E800000u);         // 0x8212F904, 0.25
constexpr float kSpinScaleSand = std::bit_cast<float>(0x3F000000u);     // 0x820CC70C, 0.5
constexpr float kSpinScaleSlow = std::bit_cast<float>(0x3E333333u);     // 0x8212BF70, 0.175
constexpr float kBounceSand = std::bit_cast<float>(0x3ECCCCCDu);        // 0x820C9F6C, 0.4
constexpr float kBounceSurface19 = std::bit_cast<float>(0x3F4CCCCDu);   // 0x8204CCD0, 0.8
constexpr float kBounceDead = std::bit_cast<float>(0x3C23D70Au);        // 0x820E62A4, 0.01
constexpr float kBounceSoundSpeed = std::bit_cast<float>(0xC2480000u);  // 0x82161194, -50
constexpr uint8_t kSurfaceSand = 4;
constexpr uint8_t kSurfaceDead5 = 5;
constexpr uint8_t kSurface19 = 19;
constexpr uint8_t kSurfaceDead23 = 23;
constexpr uint8_t kSurfaceDead24 = 24;
constexpr char kCueGolfBounce[] = "XACT_CUE_GOLF_BOUNCE";  // 0x8213D990
constexpr char kCueGolfGroan[] = "XACT_CUE_GOLF_GROAN";    // 0x8213D9A8

// A golf shot that came to rest groans when a seed hole (tag class 29) is within 10 of it; the search asks nothing of
// it (the guest's zero record at 0x820DA08C).
constexpr int32_t kClassSeedHole = 29;
constexpr float kGroanRadius = 10.0f;  // 0x8210A9F4
constexpr scene::scenePinataSearchFlags_s kNoFlags{};

// The rotting sweet's explosion: its fx at 50 below the sweet, its parts' speed and spread and its callout.
constexpr float kRotFxDrop = 50.0f;                               // 0x820E74EC
constexpr float kRotFxSpeed = std::bit_cast<float>(0x3E800000u);  // 0x8212F904, 0.25
constexpr float kRotFxSpread = std::bit_cast<float>(0x3D4CCCCDu); // 0x820CC434, 0.05
constexpr uint32_t kRotFxCallout = 21;

// The model's colour displacement a rotting sweet blends to (target 1 from the base 0).
constexpr uint32_t kDisplacementBase = 0;
constexpr uint32_t kDisplacementRotten = 1;

// The messages the tick sends, an objMsg_s head and the sweet, built in room enough for objMsgInit's clear.
struct MsgAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

union MsgAvatarRoom_u {
  MsgAvatar_s msg;
  uint8_t bytes[256];
};

void SendAvatarMsg(avatar::avatarInst_s* to, uint32_t id, avatar::avatarInst_s* avatar) {
  MsgAvatarRoom_u room{};
  obj::objMsgInit(&room.msg.head, id);
  room.msg.avatar = avatar;
  SendMsg(to, &room.msg.head);
}

// A timer counted down by step and kept from going below zero (fsel on its negation); returns the new value.
float CountDown(float* timer, float step) {
  const float left = *timer - step;
  const float kept = std::max(left, 0.0f);
  *timer = kept;
  return kept;
}

// The bits of a float as the original tests them: a timer whose word is 0 is not stepped (a -0.0 is).
bool HasBits(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

// The cue of a name played once in the avatar's scene, at a position or none.
void PlayCue(avatar::avatarInst_s* avatar, const char* name, const ml::mlVec* at) {
  app::appScene_s* scene = avatar->scene;
  const uint32_t token = CueToken(name);
  scene::sceneSfxOneShotHash(scene, &token, at, nullptr, 1.0f);
}

// The pose the model of an avatar draws with, null without a model.
const anim::animPose_s* DrawPose(const avatar::avatarInst_s* avatar) {
  model::modelInst_s* model = avatar->_model.draw;
  return model != nullptr ? gl::glModelGetPose(model) : nullptr;
}

}  // namespace

// meCheckGolfHits(avatar, sweet, checkDistance): every volume unit of the shot (mask 1024) swept from where the avatar
// was to where it is and tested for a golf hole (moving, then where it stands, from where the moving test stopped). A
// holed shot stops (its velocity cleared but for its fall) and its trail ends; the units after it are still tested and
// the last one's answer kept, as the original does. With checkDistance, a shot that moved over 4 is not tested.
// Nonzero when holed.
uint32_t meCheckGolfHits(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, uint32_t checkDistance) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const ml::mlVec& previous = avatar->prevPosition;
  const float x = pos.x;
  if (checkDistance != 0 && DistanceXZ(pos, previous) > kGolfHitMove) {
    return 0;
  }
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(app::appSceneGetObjHits(avatar->scene));
  const anim::animPose_s* pose = DrawPose(avatar);
  uint32_t holed = 0;
  const avatar::avatarVolumeUnit_s* unit = avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kVolumeGolf, 0, 0xFFFFFFFFu, 1);
  const float y = pos.y;
  const float z = pos.z;
  while (unit != nullptr) {
    ml::mlVec centre;
    const float radius = db::meSphereTransform(reinterpret_cast<const db::dbModelVolume_s*>(unit), &avatar->_mtx.basis, pose, &centre);
    const float movedX = x - previous.x;
    const float movedY = y - previous.y;
    const float movedZ = z - previous.z;
    ml::mlVec start{centre.x - movedX, centre.y - movedY, centre.z - movedZ};
    *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(scene::sceneObjHitWorkspaceGetIgnoreList(hits))) = avatar;
    int32_t count = scene::sceneObjHitTestMovingSphereVol(hits, &start, &centre, radius, kHitGolfHole);
    holed = meTestHitVolumes(avatar, sweet, hits, count);
    if (holed == 0) {
      count = scene::sceneObjHitTestStaticSphereVol(hits, &centre, radius, kHitGolfHole);
      holed = meTestHitVolumes(avatar, sweet, hits, count);
    }
    if (holed != 0) {
      ml::mlVec& velocity = PinataAvatarOf(avatar)->velocity;
      const float fall = velocity.y;
      velocity = {0.0f, fall, 0.0f};
      sweet->isGolfShot = 0;
      supportAvatarTrailRelease(avatar, &sweet->trailFx);
    }
    unit = reinterpret_cast<const avatar::avatarVolumeUnit_s*>(db::avatarVolumeFindUnit(avatar, unit, kVolumeGolf, 0, 0xFFFFFFFFu));
  }
  scene::sceneObjHitUnlock(hits);
  return holed;
}
DETIP_NATIVE(sub_8256C8C0, meCheckGolfHits);

// meVelocityTick(avatar, sweet, step): the sweet's fall stepped (supportPinataAvatarTickFall: it bounces unless it is
// a golf shot that may not, slowed by drag then, kept in the garden's boundaries unless a golf ball's shot, hits passing
// through the avatars of its ignore list while it is a golf shot or has a train to ignore). Landing, it spins at random
// in proportion to its speed before the fall (less on some surfaces for a golf shot, whose speed is scaled there for
// the spin only), a hard landing plays the golf bounce (and the host sends a golf shot's move), and it lands (mode 2).
// A golf shot is then tested for holes; one that came to rest without holing groans when it lies within 10 of a seed
// hole.
void meVelocityTick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, float step) {
  const uint32_t golfing = sweet->isGolfShot;
  const int32_t mayBounce = golfing == 0 || sweet->isGolfChip != 0 ? 1 : 0;
  ml::mlVec velocity = PinataAvatarOf(avatar)->velocity;
  ds::dsList2_s* hitList = nullptr;
  if ((golfing != 0 || sweet->trainToIgnore != nullptr) && sweet->avatarIgnoreHitsList.top != sweet->avatarIgnoreHitsList.base) {
    hitList = &sweet->avatarIgnoreHitsList;
  }
  int32_t boundaries = 1;
  if (golfing != 0 && tags::IsBadSweet(avatar->_pinata.tag)) {
    boundaries = 0;
  }
  const float drag = mayBounce != 0 ? 0.0f : kFallDrag;
  if (static_cast<int32_t>(supportPinataAvatarTickFall(avatar, step, kFallGravity, 0, nullptr, nullptr, nullptr, sweet->bounce, drag, hitList, mayBounce, boundaries, mayBounce == 0 ? 1 : 0)) == 2) {
    float spinScale = kSpinScale;
    if (sweet->isGolfShot != 0) {
      ml::mlVec pos;
      avatar::avatarPosGet(avatar, &pos);
      const uint8_t surface = scene::sceneAStarGetSurfaceTypeAtPosition(app::appSceneGetAStar(avatar->scene), &pos);
      float bounceScale = 1.0f;
      bool scaled = true;
      if (surface == kSurfaceSand) {
        bounceScale = kBounceSand;
        spinScale = kSpinScaleSand;
      } else if (surface == kSurface19) {
        bounceScale = kBounceSurface19;
        spinScale = kSpinScaleSlow;
      } else if (surface == kSurfaceDead5 || surface == kSurfaceDead23 || surface == kSurfaceDead24) {
        bounceScale = kBounceDead;
        spinScale = kSpinScaleSlow;
      } else {
        scaled = false;
      }
      if (scaled) {
        velocity *= bounceScale;
      }
    }
    // Three draws: the second sets the spin about y, the first about z (roll), the third about x (pitch).
    const float spinLow = -spinScale;
    const float first = RandomOneToTwo();
    const float second = RandomOneToTwo();
    const float third = RandomOneToTwo();
    const float range = spinScale - spinLow;
    ml::mlRot_s& spin = sweet->rotation;
    spin.p = spinLow + range * (third - 1.0f);
    spin.y = spinLow + range * (second - 1.0f);
    spin.r = spinLow + range * (first - 1.0f);
    const float speed = Length(velocity);
    spin = {spin.p * speed, spin.y * speed, spin.r * speed};
    if (velocity.y < kBounceSoundSpeed) {
      ml::mlVec at;
      avatar::avatarPosGet(avatar, &at);
      PlayCue(avatar, kCueGolfBounce, &at);
      if (IsHosting() && sweet->isGolfShot != 0) {
        supportPinataAvatarSweetNetSyncSendFlickMove(avatar);
      }
    }
    supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeLanding);
  }

  uint32_t holed = 0;
  bool tested = false;
  if (sweet->isGolfShot != 0) {
    holed = meCheckGolfHits(avatar, sweet, 1);
    tested = true;
  } else if (golfing != 0) {
    holed = meCheckGolfHits(avatar, sweet, 0);
    tested = true;
  }
  if (tested && holed != 0) {
    return;
  }
  if (sweet->isGolfShot != 0 || golfing == 0) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const int32_t kind = kClassSeedHole;
  const avatar::avatarInst_s* hole = scene::meFindClose(avatar->scene, avatar, &pos, 0, scene::meMatchPinataClass, &kind, &kNoFlags, 0, kGroanRadius, nullptr, 1, nullptr, nullptr, nullptr);
  if (hole == nullptr) {
    return;
  }
  PlayCue(avatar, kCueGolfGroan, nullptr);
}
DETIP_NATIVE(sub_8256BF48, meVelocityTick);

// supportPinataAvatarSweetTick(avatar, sweet): a sweet's tick by its mode. Growing (13) it grows toward its full scale
// at its scale step, then falls and spins like a flying one (1), which as a golf ball off the course soon goes bad
// (mode 6). Lying (3) it counts its hidden from AI timer down, smells, and rots (mode 5) when its timer runs out;
// rotting (5) it darkens with the rot and goes bad (mode 6); bad (6) it explodes into its fx and leaves the scene when
// its timer runs out. Squashed (7) it is unsquashed once the squash is over, eaten (9) it ticks its eating. The smelly
// emitter follows a sweet that lay or rotted this tick.
void supportPinataAvatarSweetTick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet) {
  bool moved = false;
  const float step = avatar->_timer.secs;
  switch (sweet->mode) {
    case kSweetModeGrowing: {
      const stats::statsCommon_s* stats = JuiceStats(JuiceOf(avatar));
      const float scale = avatar->scale.z;
      // Retail reads the full scale from guest address 652 when there are no stats; natively that is 0.
      const float full = stats != nullptr ? stats::statsCommonGetScale(stats) : 0.0f;
      if (scale < full) {
        const float gap = full - scale;
        const float rate = sweet->scaleStep;
        const float grow = rate * step;
        const float left = std::fabs(gap) - grow;
        const float growBy = left >= 0.0f ? grow : 0.0f;
        sweet->scaleStep = left >= 0.0f ? rate : 0.0f;
        const float grown = (gap >= 0.0f ? growBy : -growBy) + scale;
        const float reached = left >= 0.0f ? grown : full;
        const float target = std::min(std::max(kMinScale, reached), full);
        if (avatar->scale.x != target || avatar->scale.y != target || avatar->scale.z != target) {
          const uint32_t flags = avatar->objectInstance._netsync.actualDirtyFlags;
          avatar->scale.x = target;
          avatar->scale.y = target;
          avatar->_mtx.isValid = 0;
          avatar->scale.z = target;
          avatar->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
        }
        avatar::avatarMtxBuild(avatar);
      }
      meVelocityTick(avatar, sweet, step);
      supportPinataAvatarSweet_meRotationTick(avatar, sweet, step);
      break;
    }
    case kSweetModeFlying:
      meVelocityTick(avatar, sweet, step);
      supportPinataAvatarSweet_meRotationTick(avatar, sweet, step);
      if (sweet->isGolfShot != 0 && tags::IsBadSweet(avatar->_pinata.tag)) {
        if (supportPinataAvatarGetGardenRegionAtPosition(avatar) != kRegionGolf) {
          supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeBad);
          sweet->timer = kSoonTimer;
        }
      }
      break;
    case kSweetModeLying:
      if (HasBits(sweet->hiddenFromAiTimer)) {
        CountDown(&sweet->hiddenFromAiTimer, step);
      }
      meBadSmellTick(avatar, sweet);
      if (HasBits(sweet->timer)) {
        if (CountDown(&sweet->timer, avatar->_timer.secs) == 0.0f) {
          supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeRotting);
          pinataavatar::pinataavatarNetSyncSendHealthChange(avatar, 1);
        }
      }
      moved = true;
      break;
    case kSweetModeRotting: {
      const float rotTime = sweet->rottingTime;
      float rot = 1.0f;
      if (rotTime != 0.0f) {
        const float rotted = (sweet->timer - rotTime) / -rotTime;
        if (!(rotted > 1.0f)) {
          rot = std::max(0.0f, rotted);
        }
      }
      model::modelInst_s* model = avatar->_model.draw;
      if (model != nullptr) {
        gl::glModelSetColourDisplacementInBaseTargetFormat(model, kDisplacementBase, kDisplacementRotten, rot);
      }
      if (HasBits(sweet->timer)) {
        if (CountDown(&sweet->timer, avatar->_timer.secs) == 0.0f) {
          supportPinataAvatarSweetSetMode(avatar, sweet, kSweetModeBad);
          pinataavatar::pinataavatarNetSyncSendHealthChange(avatar, 0);
        }
      }
      moved = true;
      break;
    }
    case kSweetModeBad: {
      model::modelInst_s* model = avatar->_model.draw;
      if (model != nullptr) {
        gl::glModelSetColourDisplacementInBaseTargetFormat(model, kDisplacementBase, kDisplacementRotten, 1.0f);
      }
      if (!HasBits(sweet->timer)) {
        break;
      }
      if (CountDown(&sweet->timer, avatar->_timer.secs) != 0.0f) {
        break;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(avatar, &pos);
      pos.y -= kRotFxDrop;
      // The original's register leftovers in the unused word are not passed; the parts count is 0.
      supportAvatarFxExplodeFrom(avatar, kRotFxSpeed, kRotFxSpread, 0, 0, &pos, kRotFxCallout);
      scene::sceneAvatarRemoveInstX(avatar);
      break;
    }
    case kSweetModeSquashed:
      if (supportPinataAvatarSquashUpdateSquashEffect(avatar, &sweet->squashEffect) != 0) {
        supportPinataAvatarSweetUnSquash(avatar, sweet);
      }
      break;
    case kSweetModeEaten:
      supportPinataAvatarEatTick(avatar, &sweet->eatData, sweet->foodSource);
      break;
    default:
      break;
  }
  if (sweet->smellyHandle == -1 || !moved) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  sweet->smellyEmitter->basePos = pos;
}
DETIP_NATIVE(sub_8256BB08, supportPinataAvatarSweetTick);

// supportPinataAvatarSweet_meRotationTick(avatar, sweet, step): the avatar turned by its spin times the step, unless it
// does not spin.
void supportPinataAvatarSweet_meRotationTick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, float step) {
  const ml::mlRot_s* spin = &sweet->rotation;
  if (ml::mlRotIsZero(spin) != 0) {
    return;
  }
  const float px = spin->p * step;
  const float py = spin->y * step;
  const float pz = spin->r * step;
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(avatar, &rot);
  rot = {rot.p + px, rot.y + py, rot.r + pz};
  avatar::avatarRotSetPYR(avatar, &rot);
}
DETIP_NATIVE(sub_8256C668, supportPinataAvatarSweet_meRotationTick);

// meBadSmellTick(avatar, sweet): once every 64 ticks (when the scene's tick count matches the sweet's smell slot), a
// smelly sweet tells every pinata of class 0 within its smell range about the smell.
void meBadSmellTick(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet) {
  if (sweet->hasBadSmell == 0) {
    return;
  }
  app::appScene_s* scene = avatar->scene;
  const uint32_t ticks = PinataOf(scene)->flagsScene->timer.elapsedTicks;
  if (((ticks ^ sweet->smellSlot) & kSmellTickMask) != 0) {
    return;
  }
  int32_t classFilter = 0;
  const float radius = sweet->badSmellRange;
  int32_t tagFilter = scene::kScenePinataTagAny;
  ds::dsList2_s list;
  ds::dsList2ConstructX(&list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  const FindMatch found = FindMatchFor(&classFilter, &tagFilter);
  scene::meFindClose(scene, avatar, nullptr, found.typeOne, found.match, found.data, &kSmellFlags, 0, radius, nullptr, 1, nullptr, nullptr, &list);
  const uint8_t* const top = list.top;
  const uint8_t* const first = list.base;
  if (first != top) {
    for (const uint8_t* entry = first; entry < top; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
      avatar::avatarInst_s* pinata = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry);
      SendAvatarMsg(pinata, kMsgBadSmell, avatar);
    }
  }
  ds::dsList2Destruct(&list);
}
DETIP_NATIVE(sub_8256C718, meBadSmellTick);

// meTestHitVolumes(avatar, sweet, hits, count): nonzero when one of the avatars hit is a golf hole: the shot counted
// for the player who hit it when that player is on this box (a long one over 250 too, with its game event, and the
// longest shot raised), the hole paid out and told on the host, the cheer (a first shot hole, counted) or applause
// played, and the hit count reset on the host.
uint32_t meTestHitVolumes(avatar::avatarInst_s* avatar, supportPinataAvatarSweet_s* sweet, scene::sceneObjHitWorkspace_s* hits, int32_t count) {
  avatar::avatarInst_s* hole = nullptr;
  for (int32_t i = 0; i < count; ++i) {
    avatar::avatarInst_s* candidate = scene::sceneObjHitWorkspaceGetContact(hits, i);
    if (candidate->_pinata.tagClass == kClassGolfHole) {
      hole = candidate;
      break;
    }
  }
  if (hole == nullptr) {
    return 0;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(hole, &pos);
  if (live::liveSessionInstIsUserLocal(0, sweet->sessionKeyOfPlayerFlickingSweet) != 0) {
    supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatHoleInOne);
    const ml::mlVec& start = sweet->initialShotPos;
    const float distance = Distance(start, pos);
    if (distance > kLongShot) {
      supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatLongShot);
      supportPinataGameEvent_s event{};
      event.type = kGameEventGolf;
      event.alert[0] = kGameEventGolfLongShot;
      supportPinataMsg_Send_GameEvent(&event);
    }
    const uint32_t length = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(distance));
    supportPinataMsg_RaisePlayerStat(kStatLongestShot, length);
  }
  if (!IsClient()) {
    supportPinataBootyCreateMoneyAtPos(avatar->scene, &pos, kMoneyAmount, kMoneySpread);
    SendAvatarMsg(hole, kMsgHoled, avatar);
  }
  if (sweet->golfPar == 1) {
    PlayCue(avatar, kCueCheer, nullptr);
    supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatFirstShotHole);
  } else {
    PlayCue(avatar, kCueApplause, nullptr);
  }
  if (!IsClient()) {
    sweet->golfPar = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_8256CB88, meTestHitVolumes);

}  // namespace detip::native::support
