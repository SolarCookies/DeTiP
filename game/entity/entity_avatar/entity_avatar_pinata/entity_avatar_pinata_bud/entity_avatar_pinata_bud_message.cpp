// entity_avatar_pinata_bud_message, native: the bud's message handler: what it does when it is hit, picked up, dropped,
// eaten, harvested, squashed, sold, placed with the cursor or told about by the net, before the pinata avatar's own
// handler (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_message.cpp).

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr float kFallTimer = 6.0f;  // 0x821319B0
constexpr uint32_t kSurfaceMaskSolid = 4;
constexpr uint16_t kKindKnocksOff = 55;  // the hitter kind that knocks a wobbling bud off
constexpr uint16_t kKindFx = 12;         // a hitter that carries an fx for the bud
constexpr uint16_t kLiveFx = 177;
constexpr int32_t kKnockShake = 7;
constexpr int32_t kPlantStateDropped = 3;
constexpr int32_t kOwnerSold = 15;       // the juice's owner while the bud is being sold
constexpr int32_t kSquashModeOut = 4;
constexpr int32_t kMaturityGrowing = 2;

// The messages the bud reads (guest offsets in the comments).
struct AvatarMsg {  // 19 (handled at +36), 160, 316: an avatar at +4
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
  uint8_t unknown_08[28];
  uint32_t handled;
};

struct WordMsg {  // a word at +4, read or answered
  obj::objMsg_s head;
  uint32_t value;
};

// What hit the bud (11, the record at +12, laid out as the guest's): its kind (the halfword at +8), the aid of the fx it
// carries (+16) and its scale (+176).
struct BudHitter {
  uint8_t unknown_00[8];
  uint16_t kind;
  uint8_t unknown_0A[6];
  uint64_t fxAid;
  uint8_t unknown_18[152];
  float scale;
};

static_assert(offsetof(BudHitter, kind) == 8 && offsetof(BudHitter, fxAid) == 16 && offsetof(BudHitter, scale) == 176);

struct HitMsg {  // 11
  obj::objMsg_s head;
  uint8_t unknown_04[8];
  Ptr<const BudHitter> hitter;
};

struct LiveMsg {  // 124: a live message from another box, its offset and its id (the halfword at +16)
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t id;
};

struct FoodSourceMsg {  // 269: the food source answered at +4
  obj::objMsg_s head;
  Ptr<scene::scenePinataFoodSource_s> source;
};

struct HarvestMsg {  // 344: the harvester at +4, the locator at +8 (a halfword)
  obj::objMsg_s head;
  Ptr<avatarInst_s> harvester;
  uint16_t kind;
};

struct PosMsg {  // 364: the host's position at +4
  obj::objMsg_s head;
  Ptr<const ml::mlVec> pos;
};

struct TreeMsg {  // 423: the tree the bud grows on, answered at +4
  obj::objMsg_s head;
  Ptr<avatarInst_s> tree;
};

struct CanBePlacedMsg {  // 479
  obj::objMsg_s head;
  uint32_t blocked;                 // +0x04
  uint32_t placed;                  // +0x08
  uint32_t placedA;                 // +0x0C
  uint32_t placedB;                 // +0x10
  Ptr<app::appScene_s> scene;       // +0x14
  uint32_t notify;                  // +0x18
  Ptr<ds::dsList2_s> blockers;      // +0x1C
  Ptr<const ds::dsList2_s> ignore;  // +0x20
};

void SetMode(avatarInst_s* bud, int32_t mode) {
  _entityAvatarPinataBudInstSetMode(bud, static_cast<uint32_t>(mode));
}

void RePosOnSurface(avatarInst_s* bud) {
  support::supportPinataAvatarPosRePosOnDiggSurfByVolume(bud, nullptr, nullptr);
}

// The squash undone: the mode before back, the squash set going, colliding again.
void UnSquash(avatarInst_s* bud) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  part->mode = part->prevMode;
  support::supportPinataAvatarSquash_meSetMode(nullptr, &part->squashEffect, support::kSquashModeStart);
  bud->_deflect.surfaceMask = kSurfaceMaskSolid;
}

// Messages 160 and 316: the squash runs out when its squasher goes; the bud is removed when the avatar it grows on goes.
void AvatarGone(avatarInst_s* bud, const obj::objMsg_s* msg) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  avatarInst_s* avatar = reinterpret_cast<const AvatarMsg*>(msg)->avatar;
  if (avatar == part->squashEffect.squashingAvatar.get()) {
    support::supportPinataAvatarSquash_meSetMode(bud, &part->squashEffect, kSquashModeOut);
    return;
  }
  avatarInst_s* attached = part->attachedToAvatar;
  if (attached != nullptr && avatar == attached) {
    scene::sceneAvatarRemoveInstX(bud);
  }
}

// Message 422: the bud falls (to rot next when it is growing, else to rest), its growth paused once more. A shake is
// refused (its +8 cleared) while the bud's fall timer runs, and does nothing otherwise.
void Fall(avatarInst_s* bud, obj::objMsg_s* msg) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  auto* fall = reinterpret_cast<bif::bifMsg_s*>(msg);
  if (fall->arg[0].i == kKnockShake) {
    if (part->willFallIfAttackedTimer <= 0.0f) {
      return;
    }
    fall->pass = 0;
  }
  part->nextWantedMode = part->maturity == kMaturityGrowing ? kBudModeRotting : kBudModeResting;
  anim::animMixer_s* mixer = bud->_anim.mixer;
  if (mixer != nullptr) {
    MixerPauseStep(mixer, 1);
  }
  SetMode(bud, kBudModeFalling);
}

// Message 416: the bud's anim cycle scaled by the message's factor and the scale kept; the mixer takes the new cycle time
// when it is above 0 and the mixer's first controller has an anim.
void ScaleCycle(avatarInst_s* bud, const obj::objMsg_s* msg) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  const float factor = reinterpret_cast<const bif::bifMsg_s*>(msg)->arg[0].f;
  const float time = avatar::avatarAnimGetStreamCycleTime(bud, 0) * factor;
  part->animCycleDurationScale *= factor;
  if (time <= 0.0f) {
    return;
  }
  anim::animMixer_s* mixer = bud->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  const anim::animCtrl_s* ctrl = mixer->streamUnits.get()[0].anCtrl;
  if (ctrl == nullptr) {
    return;
  }
  bool hasAnim = false;
  for (const uint8_t byte : ctrl->state.animAid) {
    hasAnim = hasAnim || byte != 0;
  }
  if (!hasAnim) {
    return;
  }
  avatar::animMixerSetStreamCycleTime(mixer, 0, time);
}

// Message 479: whether the bud can be placed where the cursor is: the answer in +8 and +12, +16 cleared; where it
// cannot, +4 set and the avatars it overlaps gathered.
void CanBePlaced(avatarInst_s* bud, obj::objMsg_s* msg) {
  auto* place = reinterpret_cast<CanBePlacedMsg*>(msg);
  const uint32_t placed = support::supportPinataCursorCanBePlaced(bud, place->scene, 0);
  place->placed = placed;
  place->placedA = placed;
  place->placedB = 0;
  if (placed != 0) {
    return;
  }
  place->blocked = 1;
  pinatajuice::pinatajuiceGetIsIntersectingOtherAvatars(bud, place->scene, place->notify, place->blockers, place->ignore);
}

// Messages past 336: harvest, the pick up query, landing, the host's position, the anim speed, the plant's state,
// falling, the tree, the food source eaten from, removal, placing and the pick up flag. Whether the pinata avatar's
// handler runs after.
bool HandleHigh(avatarInst_s* bud, obj::objMsg_s* msg, int32_t mode) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  auto* word = reinterpret_cast<WordMsg*>(msg);
  switch (msg->id) {
    case 344: {
      const auto* harvest = reinterpret_cast<const HarvestMsg*>(msg);
      support::supportPinataAvatarHarvestInit(bud, harvest->harvester, &part->harvestData, harvest->kind);
      SetMode(bud, kBudModeHarvested);
      return true;
    }
    case 352:
      if (mode == kBudModeResting || mode == kBudModeRotting) {
        word->value = 1;
      }
      return true;
    case 355:  // landed: unsquashed, or out of its fall into its next wanted mode; then on the ground
      if (mode == kBudModeSquashed) {
        UnSquash(bud);
      } else if (mode == kBudModeFalling) {
        SetMode(bud, part->nextWantedMode);
      }
      RePosOnSurface(bud);
      return false;
    case 364:
      support::supportPinataAvatarNetSyncCalcNewPos(bud, reinterpret_cast<const PosMsg*>(msg)->pos, mode == kBudModeFalling ? 1u : 0u);
      return false;
    case 416:
      ScaleCycle(bud, msg);
      return true;
    case 417:  // the plant's state: dropped, it wobbles
      if (reinterpret_cast<const bif::bifMsg_s*>(msg)->arg[0].i == kPlantStateDropped) {
        SetMode(bud, kBudModeWobbling);
      }
      return true;
    case 422:
      Fall(bud, msg);
      return true;
    case 423: {  // the tree it grows on
      bif::bifPartGroupBudInst_s* owner = part->owner;
      if (owner != nullptr) {
        reinterpret_cast<TreeMsg*>(msg)->tree = BudPart(owner)->owner;
      }
      return true;
    }
    case 424: {  // its food source eaten from: it falls if attacked in the next six seconds
      auto* eaten = reinterpret_cast<bif::bifMsgFoodSource_s*>(msg);
      if (eaten->foodSource.get() == part->foodSource.get()) {
        part->willFallIfAttackedTimer = kFallTimer;
        eaten->pass = 0;
      }
      return true;
    }
    case 455:
      scene::sceneAvatarRemoveInstX(bud);
      return true;
    case 479:
      CanBePlaced(bud, msg);
      return true;
    case 487:
      word->value = 1;
      return true;
    default:
      return true;
  }
}

// Messages from 263 to 335: its food source, picked up, knocked off, sellable and an avatar gone.
bool HandleMiddle(avatarInst_s* bud, obj::objMsg_s* msg, int32_t mode) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  switch (msg->id) {
    case 269:
      reinterpret_cast<FoodSourceMsg*>(msg)->source = part->foodSource;
      return true;
    case 276:  // picked up (a decoy only on a client): off the floor, its mode kept
      if (support::supportPinataObjIsDecoy(bud) == 0 || IsClient()) {
        part->prevMode = mode;
        SetMode(bud, kBudModeOffFloor);
      }
      return true;
    case 279:  // put down (unless a decoy): it tells the animals when it rests and falls back into its mode before
      if (support::supportPinataObjIsDecoy(bud) == 0) {
        const int32_t prev = part->prevMode;
        part->shouldNotifyAnimalsOnRest = 1;
        part->nextWantedMode = prev;
        SetMode(bud, kBudModeFalling);
      }
      return true;
    case 286:  // its sellability (on the host)
      if (!IsClient()) {
        const uint32_t sellable = reinterpret_cast<const WordMsg*>(msg)->value != 0 ? 0u : 1u;
        support::supportPinataMsg_Send_AbilityModify(bud, 9, sellable);
        support::supportPinataMsg_Send_AbilityModify(bud, 122, sellable);
        pinataavatar::pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(bud, sellable);
      }
      return true;
    case 316:
      AvatarGone(bud, msg);
      return true;
    default:
      return true;
  }
}

// Messages below 262: hit, squash, the scene, live messages, the squasher gone and its sale.
bool HandleLow(avatarInst_s* bud, obj::objMsg_s* msg, int32_t mode) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  switch (msg->id) {
    case 11: {  // hit: a knock off the plant while wobbling, or an fx sent to the others (not by a client)
      const BudHitter* hitter = reinterpret_cast<const HitMsg*>(msg)->hitter;
      const uint16_t kind = hitter->kind;
      if (kind == kKindKnocksOff && mode == kBudModeWobbling) {
        part->nextWantedMode = kBudModeRotting;
        SetMode(bud, kBudModeFalling);
        return true;
      }
      if (kind != kKindFx) {
        return true;
      }
      if (IsClient()) {
        return false;
      }
      entityAvatarPinataBudNetSyncSendFx(bud, hitter->scale, &hitter->fxAid);
      return true;
    }
    case 19: {  // squashed while resting or rotting, when its squash is ready
      auto* squash = reinterpret_cast<AvatarMsg*>(msg);
      if (mode == kBudModeResting || mode == kBudModeRotting) {
        bud->_deflect.surfaceMask = 0;
        if (part->squashEffect.mode == support::kSquashModeStart) {
          part->squashEffect.squashingAvatar = squash->avatar;
          part->prevMode = part->mode;
          SetMode(bud, kBudModeSquashed);
        }
      }
      squash->handled = 1;
      return true;
    }
    case 44: {  // put in a scene: the pinata avatar's handling first, then its wanted mode when nothing owns it
      pinataavatar::_pinataavatarMessageHandler(bud, msg);
      const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(bud);
      const int32_t owner = juice->owner;
      bud->_hit.hitMask = 0;
      avatar::avatarLookAtRemoveAll(bud);
      if (owner == 0 && part->mode == kBudModeNone) {
        SetMode(bud, part->wantedMode);
      }
      if (part->mode != kBudModeFalling && juice->pickup.pickedUpBy.id.id == 0) {
        RePosOnSurface(bud);
      }
      return false;
    }
    case 124: {
      const auto* live = reinterpret_cast<const LiveMsg*>(msg);
      if (live->id != kLiveFx) {
        return true;
      }
      entityAvatarPinataBudReceiveFxMsg(bud, live->msg, live->offset);
      return false;
    }
    case 160:
      AvatarGone(bud, msg);
      return true;
    case 260: {  // its sale state: let go while being sold it falls to rest, sold it is marked
      const uint32_t state = reinterpret_cast<const WordMsg*>(msg)->value;
      if (state == 0) {
        if (JuiceOf(bud)->owner == kOwnerSold) {
          SetMode(bud, kBudModeFalling);
          part->nextWantedMode = kBudModeResting;
          part->prevMode = kBudModeResting;
        }
      } else if (state == 1 || state == 15) {
        SetMode(bud, kBudModeSold);
      }
      return true;
    }
    default:
      return true;
  }
}

}  // namespace

// _entityAvatarPinataBudMessageHandler(bud, msg): a bud being eaten or harvested hands every message to that first.
// Otherwise it answers its messages, and the pinata avatar's handler runs after, except where a message is finished
// here (put in a scene, a live fx, a landing, the host's position, a reposition, a client's fx hit). (The original
// returns nothing; the native answers the pinata avatar handler's answer, or 0.)
uint32_t _entityAvatarPinataBudMessageHandler(avatarInst_s* bud, obj::objMsg_s* msg) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  const int32_t mode = part->mode;
  bool passOn = true;
  if (mode == kBudModeEaten) {
    support::supportPinataAvatarEatMessageHandler(bud, &part->eatData, part->foodSource, msg);
  } else if (mode == kBudModeHarvested) {
    support::supportPinataAvatarHarvestMessageHandler(bud, &part->harvestData, msg);
  } else {
    const int32_t id = static_cast<int32_t>(msg->id);
    if (id > 336) {
      passOn = HandleHigh(bud, msg, mode);
    } else if (id == 336) {  // put on the ground, unless on a plant, falling, eaten or harvested
      if (part->attachedToAvatar.get() == nullptr && mode != kBudModeFalling && mode != kBudModeEaten && mode != kBudModeHarvested) {
        RePosOnSurface(bud);
      }
      passOn = false;
    } else if (id > 262) {
      passOn = HandleMiddle(bud, msg, mode);
    } else if (id == 262) {
      SetMode(bud, kBudModeEaten);
    } else {
      passOn = HandleLow(bud, msg, mode);
    }
  }
  if (!passOn) {
    return 0;
  }
  return pinataavatar::_pinataavatarMessageHandler(bud, msg);
}
DETIP_NATIVE(sub_8231DEF0, _entityAvatarPinataBudMessageHandler);

}  // namespace detip::native::entity
