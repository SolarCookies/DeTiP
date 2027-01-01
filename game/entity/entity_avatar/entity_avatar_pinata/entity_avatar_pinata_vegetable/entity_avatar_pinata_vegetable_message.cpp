// entity_avatar_pinata_vegetable_message, native: the vegetable's messages: its message handler, its juice value, its
// insertion into a scene and the owner it is given, impacts, and how a stemmed vegetable lands (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_message.cpp).

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_pending.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr float kValueScale = std::bit_cast<float>(0x3C23D70Au);    // 0x820E62A4: 0.01
constexpr float kLifespanTick = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4: 0.01
constexpr float kSettled = std::bit_cast<float>(0x3A83126Fu);       // 0x8204A4A0: 0.001
constexpr int32_t kFoodSourceKind = 4;
constexpr int32_t kCalloutTapped = 135;
constexpr uint32_t kSfxHit = 131;
constexpr uint32_t kImpactKindTap = 9;
constexpr uint32_t kImpactKindNone = 7;
constexpr uint32_t kImpactOnClient = 8;
constexpr uint32_t kAbilityPickUp = 9;
constexpr uint32_t kAbilitySell = 122;
constexpr int32_t kSquashModeOut = 4;
constexpr uint16_t kLiveCursorTap = 208;
constexpr uint32_t kJuicePropHeldByPinata = 8;  // the vegetable goes to mode 12 when let go

// The messages the vegetable reads (guest offsets in the comments).
struct AvatarMsg {  // 19 (handled at +36), 160, 316, 317, 319, 320: an avatar at +4
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
  uint8_t unknown_08[28];
  uint32_t handled;
};

struct WordMsg {  // a word at +4, read or answered
  obj::objMsg_s head;
  uint32_t value;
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

// The pinata avatar's handler, which most messages end in.
uint32_t PassOn(avatarInst_s* veg, obj::objMsg_s* msg) {
  return pinataavatar::_pinataavatarMessageHandler(veg, msg);
}

void RePosOnSurface(avatarInst_s* veg) {
  support::supportPinataAvatarPosRePosOnDiggSurfByVolume(veg, nullptr, nullptr);
}

// Messages about the vegetable being carried (279 to 336): its land when let go, its sellability, its mode while held.
uint32_t HandleCarryMsg(avatarInst_s* veg, obj::objMsg_s* msg, uint32_t id, int32_t mode) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  switch (id) {
    case 279: {  // let go: it lands, back in its previous mode (12 when it was held by a pinata)
      if (support::supportPinataObjIsDecoy(veg) != 0) {
        break;
      }
      const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(veg);
      part->shouldNotifyAnimalsOnRest = 1;
      int32_t next = kVegetableModeHeld;
      if ((juice->props & kJuicePropHeldByPinata) == 0) {
        if (part->prevMode == kVegetableModeSquashed) {
          part->prevMode = kVegetableModeResting;
        }
        next = part->prevMode;
      }
      part->nextWantedMode = next;
      ml::mlVec& velocity = avatar_support::PinataAvatarOf(veg)->velocity;
      velocity = {};
      _entityAvatarPinataVegetableSetMode(veg, kVegetableModeGrowing);
      return PassOn(veg, msg);
    }
    case 286: {  // its sellability: neither picked up nor sold while set (on the host)
      if (IsClient()) {
        break;
      }
      const uint32_t allowed = reinterpret_cast<const WordMsg*>(msg)->value != 0 ? 0u : 1u;
      support::supportPinataMsg_Send_AbilityModify(veg, kAbilityPickUp, allowed);
      support::supportPinataMsg_Send_AbilityModify(veg, kAbilitySell, allowed);
      pinataavatar::pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(veg, allowed);
      return PassOn(veg, msg);
    }
    case 316:
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() != part->squashEffect.squashingAvatar.get()) {
        break;
      }
      support::supportPinataAvatarSquash_meSetMode(veg, &part->squashEffect, kSquashModeOut);
      return PassOn(veg, msg);
    case 317:  // picked up by itself: held
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() != veg) {
        break;
      }
      part->prevMode = mode;
      _entityAvatarPinataVegetableSetMode(veg, kVegetableModeHeld);
      return PassOn(veg, msg);
    case 319:  // put down by itself: back in its previous mode, which it then wants
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() != veg) {
        break;
      }
      _entityAvatarPinataVegetableSetMode(veg, part->prevMode);
      part->nextWantedMode = part->prevMode;
      return PassOn(veg, msg);
    case 320:
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() != veg) {
        break;
      }
      _entityAvatarPinataVegetableSetMode(veg, part->prevMode);
      return PassOn(veg, msg);
    case 336:  // put on the ground (unless growing)
      if (mode == kVegetableModeGrowing) {
        return 0;
      }
      RePosOnSurface(veg);
      return 0;
    default:
      break;
  }
  return PassOn(veg, msg);
}

// Messages 351 to 368: its growth, landing, net position, rot and lifespan.
uint32_t HandleGrowthMsg(avatarInst_s* veg, obj::objMsg_s* msg, uint32_t id, int32_t mode) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  auto* word = reinterpret_cast<WordMsg*>(msg);
  switch (id) {
    case 351:  // grown: it grows on, wanting to rest
      word->value = 1;
      _entityAvatarPinataVegetableSetMode(veg, kVegetableModeGrowing);
      part->nextWantedMode = kVegetableModeResting;
      return PassOn(veg, msg);
    case 352:  // whether it lies resting or rotten
      if (mode != kVegetableModeResting && mode != kVegetableModeRotten) {
        break;
      }
      word->value = 1;
      return PassOn(veg, msg);
    case 355: {  // landed: unsquashed, or out of its growth into the mode it wants; a thrown one's anim at full speed
      if (mode == kVegetableModeSquashed) {
        _entityAvatarPinataVegetableUnSquash(veg);
      } else if (mode == kVegetableModeGrowing) {
        _entityAvatarPinataVegetableSetMode(veg, part->nextWantedMode);
      }
      if (part->mode == kVegetableModeThrown) {
        anim::animMixer_s* mixer = veg->_anim.mixer;
        if (mixer != nullptr) {
          avatar::animMixerSetStreamCycle(mixer, 0, 1.0f);
        }
        _entityAvatarPinataVegetableSetMode(veg, part->nextWantedMode);
      }
      RePosOnSurface(veg);
      return 0;
    }
    case 364: {  // the host's position: kept for a thrown vegetable to land at, else taken now
      const ml::mlVec* pos = reinterpret_cast<const PosMsg*>(msg)->pos;
      if (mode != kVegetableModeThrown) {
        support::supportPinataAvatarNetSyncCalcNewPos(veg, pos, mode == kVegetableModeGrowing ? 1u : 0u);
        return 0;
      }
      part->netCorrection = 1;
      part->netCorrectionX = pos->x;
      part->netCorrectionZ = pos->z;
      return 0;
    }
    case 366:  // rotten, and its health change sent on
      _entityAvatarPinataVegetableSetMode(veg, kVegetableModeRotten);
      pinataavatar::pinataavatarNetSyncSendHealthChange(veg, 1);
      return 0;
    case 367:  // whether it can be eaten: resting, or squashed with some health left
      if (mode == kVegetableModeResting) {
        word->value = 1;
        return 0;
      }
      if (mode == kVegetableModeSquashed) {
        if (part->health == 0.0f) {
          return 0;
        }
        word->value = 1;
        return 0;
      }
      word->value = 0;
      return 0;
    case 368: {  // its lifespan's time until old age (set) or until dieing (clear) put at a hundredth of a second
      bif::bifLifespan_s* lifespan = part->lifespan;
      if (word->value != 0) {
        lifespan->timeUntilOldAge = kLifespanTick;
      } else {
        lifespan->timeUntilDieing = kLifespanTick;
      }
      return 0;
    }
    default:
      break;
  }
  return PassOn(veg, msg);
}

// Messages from 455 on: impacts, its placing, its kind, the spade and its transmuting.
uint32_t HandleLateMsg(avatarInst_s* veg, obj::objMsg_s* msg, uint32_t id, int32_t mode) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  auto* word = reinterpret_cast<WordMsg*>(msg);
  switch (id) {
    case 455:
      return entityAvatarPinataVegetable_meHandleImpactMsg(veg, msg);
    case 479: {  // whether it can be placed: where it cannot, whether it overlaps other avatars there
      auto* place = reinterpret_cast<CanBePlacedMsg*>(msg);
      const uint32_t placeable = support::supportPinataCursorCanBePlaced(veg, place->scene, 1);
      place->placed = placeable;
      place->placedA = placeable;
      place->placedB = 0;
      if (placeable != 0) {
        break;
      }
      const ds::dsList2_s* ignore = place->ignore;
      ds::dsList2_s* blockers = place->blockers;
      place->blocked = 1;
      pinatajuice::pinatajuiceGetIsIntersectingOtherAvatars(veg, place->scene, place->notify, blockers, ignore);
      return PassOn(veg, msg);
    }
    case 487:
      word->value = 1;
      return PassOn(veg, msg);
    case 636:  // transmuted into its stats' avatar
      support::supportPinataAvatarTransmute(veg, VegetableStats(veg)->acidBreathInTo);
      return 0;
    case 641:  // its maturity
      word->value = static_cast<uint32_t>(part->maturity);
      return PassOn(veg, msg);
    case 642:  // killed by the spade (when the message's word is 0)
      if (word->value != 0) {
        break;
      }
      _entityAvatarPinataVegetableKilledBySpade(veg);
      return PassOn(veg, msg);
    case 679:  // carried (or put back in its previous mode)
      if (word->value == 0) {
        _entityAvatarPinataVegetableSetMode(veg, part->prevMode);
        return PassOn(veg, msg);
      }
      part->prevMode = mode;
      _entityAvatarPinataVegetableSetMode(veg, kVegetableModeCarried);
      return PassOn(veg, msg);
    default:
      break;
  }
  return PassOn(veg, msg);
}

}  // namespace

// entityAvatarPinataVegetableSetJuiceValue(vegetable) (name proposed): the juice's value multiplier 0 set from the
// vegetable's value (its mature one when mature, else its old one), a hundredth of it. The value is read as an unsigned
// word and converted as a 64 bit integer.
void entityAvatarPinataVegetableSetJuiceValue(avatarInst_s* vegetable) {
  const entityAvatarPinataVegetableInst_s* part = VegetableOf(vegetable);
  const uint32_t value = part->maturity == kVegetableMaturityMature ? part->matureValueScale : part->oldValueScale;
  const float amount = static_cast<float>(static_cast<double>(static_cast<int64_t>(static_cast<uint64_t>(value)))) * kValueScale;
  pinatajuice::pinatajuiceSetValueMultiplier(JuiceOf(vegetable), 0, amount);
}
DETIP_NATIVE(sub_82379430, entityAvatarPinataVegetableSetJuiceValue);

// entityAvatarPinataVegetable_meHandleSceneInsertMsg(vegetable, msg): the pinata avatar's handling, a food source of its
// scene's garden when it has none, on this box (with no owner) its wanted mode (and its stemmed landing), and a
// repositioning on the diggable surface unless it is carried, is growing or picked up, or is still settling.
// Returns the pinata avatar handler's answer (the original returns the last call's leftover r3, which no sender reads).
uint32_t entityAvatarPinataVegetable_meHandleSceneInsertMsg(avatarInst_s* veg, obj::objMsg_s* msg) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  const uint32_t result = PassOn(veg, msg);
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(veg);
  if (part->foodSource.get() == nullptr) {
    part->foodSource = scene::scenePinataFoodSourceInsert(FoodSources(veg->scene), veg, veg, nullptr, kFoodSourceKind, 1);
  }
  if (IsLocal(veg) && juice->owner == 0) {
    _entityAvatarPinataVegetableSetMode(veg, part->wantedMode);
    if (part->createdFromPlant != 0) {
      meSetStemmedLandPyr(veg);
    }
  }
  if (juice->pickup.pickedUpBy.id.id != 0) {
    return result;
  }
  const int32_t mode = part->mode;
  if (mode == kVegetableModeGrowing || mode == kVegetableModePickedUp || part->settleFrames != 0) {
    return result;
  }
  RePosOnSurface(veg);
  return result;
}
DETIP_NATIVE(sub_82379498, entityAvatarPinataVegetable_meHandleSceneInsertMsg);

// entityAvatarPinataVegetable_meHandleSetOwnerMsg(vegetable, msg): the vegetable's mode by its new owner: no owner rests
// it (mode 3) when its juice's owner is 12 or 15 (15 also its next wanted and previous modes), owners 1, 11 and 15 own
// it (mode 13), owner 12 owns it after two frames of settling.
void entityAvatarPinataVegetable_meHandleSetOwnerMsg(avatarInst_s* veg, obj::objMsg_s* msg) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  switch (reinterpret_cast<const WordMsg*>(msg)->value) {
    case 0: {
      const int32_t type = JuiceOf(veg)->owner;
      if (type == 12) {
        _entityAvatarPinataVegetableSetMode(veg, kVegetableModeResting);
      } else if (type == 15) {
        _entityAvatarPinataVegetableSetMode(veg, kVegetableModeResting);
        part->nextWantedMode = kVegetableModeResting;
        part->prevMode = kVegetableModeResting;
      }
      break;
    }
    case 12:
      part->settleFrames = 2;
      [[fallthrough]];
    case 1:
    case 11:
    case 15:
      _entityAvatarPinataVegetableSetMode(veg, kVegetableModeOwned);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82379588, entityAvatarPinataVegetable_meHandleSetOwnerMsg);

// entityAvatarPinataVegetable_meHandleImpactMsg(vegetable, msg): a tap (kind 9) taps it (mode 6, on the host the tap
// sent) unless it is rotten already or this is a client and the tap is not for clients, then plays its tapped callout
// with the impact's maker (itself when none). A hit (kinds 1 to 8 but 7), on the host and not in mode 5, takes the
// hit's damage (killed as by a spade when no health is left) and plays the hit sound. Returns 1.
uint32_t entityAvatarPinataVegetable_meHandleImpactMsg(avatarInst_s* veg, obj::objMsg_s* msg) {
  const auto* impact = reinterpret_cast<const support::supportPinataMsgImpact_s*>(msg);
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  const uint32_t kind = impact->c;
  if (kind - 1u > 8u || kind == kImpactKindNone) {
    return 1;
  }
  if (kind == kImpactKindTap) {
    if (part->mode != kVegetableModeRotten && (!IsClient() || (impact->d & kImpactOnClient) != 0)) {
      _entityAvatarPinataVegetableSetMode(veg, kVegetableModeRotten);
      if (IsHosting()) {
        support::supportPinataImpactNetSyncSendProduceTap(veg);
      }
    }
    avatarInst_s* maker = impact->from.get() != nullptr ? impact->from.get() : veg;
    avatar::avatarCalloutExec(&veg->_callout, kCalloutTapped, nullptr, nullptr, veg, maker);
    return 1;
  }
  if (part->mode == kVegetableModeKilled || IsClient()) {
    return 1;
  }
  const uint32_t strength = pinataavatar::pinataavatarImpactGetHitStrength(veg, kind);
  if (!(static_cast<int32_t>(pinataavatar::pinataavatarImpactInflictDamage(veg, strength, 1)) > 0)) {
    _entityAvatarPinataVegetableKilledBySpade(veg);
  }
  pinataavatar::pinataavatarImpactPlayImpactSfx(veg, kSfxHit, -1, impact->cursor);
  return 1;
}
DETIP_NATIVE(sub_82379810, entityAvatarPinataVegetable_meHandleImpactMsg);

// meSetStemmedLandPyr(vegetable): a vegetable whose stats land it on its stem takes its land anim and is turned to it:
// its root joint's rotation before and after the anim is built, each of pitch, yaw and roll kept from after when it
// moved less than 0.001, else 0; the anim paused once more and the mixer marked changed. (The original returns the
// matrix build's leftover r3, or the vegetable; no caller reads it.)
void meSetStemmedLandPyr(avatarInst_s* veg) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  if (VegetableStats(veg)->hasAStem == 0) {
    return;
  }
  PlayAnim(veg, part->landAnim);
  ml::mlRot_s before{};
  ml::mlRot_s after{};
  avatar::avatarAnimJointGetRotationFromRef(veg, 0, &before);
  avatar::avatarAnimUpdateAnimation(veg);
  avatar::avatarAnimBuildAnimation(veg);
  avatar::avatarAnimJointGetRotationFromRef(veg, 0, &after);
  anim::animMixer_s* mixer = veg->_anim.mixer;
  if (mixer != nullptr) {
    MixerPauseStep(mixer, 1);
  }
  const auto keep = [](float now, float was) {
    const bool settled = !(was < now - kSettled) && !(was > now + kSettled);
    return settled ? now : 0.0f;
  };
  ml::mlRot_s pyr;
  pyr.p = keep(after.p, before.p);
  pyr.y = keep(after.y, before.y);
  pyr.r = keep(after.r, before.r);
  avatar::avatarRotSetPYR(veg, &pyr);
  avatar::avatarMtxBuild(veg);
}
DETIP_NATIVE(sub_82379678, meSetStemmedLandPyr);

// _entityAvatarPinataVegetableMessageHandler(vegetable, msg): an eaten vegetable (mode 9) passes its messages to its eat
// state, a harvested one (10) to its harvest, first. Then its own messages: a squash (19), its scene insertion (44),
// the cursor tapping it (124), its squash's owner (160), its owner (260), being eaten (262), its food source (269),
// picked up and let go (276 to 336), harvested (344), its growth, landing and rot (351 to 370), and impacts, placing,
// its maturity, the spade and transmuting (455 on). Most end in the pinata avatar's handler, whose answer is returned;
// for the others the original returns the last call's leftover r3, which no sender reads: the native answers 0, or the
// impact's or the scene insert's answer.
uint32_t _entityAvatarPinataVegetableMessageHandler(avatarInst_s* veg, obj::objMsg_s* msg) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  const int32_t mode = part->mode;
  if (mode == kVegetableModeEaten) {
    support::supportPinataAvatarEatMessageHandler(veg, &part->eatData, part->foodSource, msg);
    return PassOn(veg, msg);
  }
  if (mode == kVegetableModeHarvested) {
    support::supportPinataAvatarHarvestMessageHandler(veg, &part->harvestData, msg);
    return PassOn(veg, msg);
  }
  const uint32_t id = msg->id;
  if (static_cast<int32_t>(id) > 370) {
    return HandleLateMsg(veg, msg, id, mode);
  }
  if (static_cast<int32_t>(id) > 344) {
    if (id == 370) {  // landed in its next wanted mode
      _entityAvatarPinataVegetableSetMode(veg, part->nextWantedMode);
      return PassOn(veg, msg);
    }
    return HandleGrowthMsg(veg, msg, id, mode);
  }
  if (id == 344) {  // harvested by the message's harvester
    const auto* harvest = reinterpret_cast<const HarvestMsg*>(msg);
    support::supportPinataAvatarHarvestInit(veg, harvest->harvester, &part->harvestData, harvest->kind);
    _entityAvatarPinataVegetableSetMode(veg, kVegetableModeHarvested);
    return PassOn(veg, msg);
  }
  if (static_cast<int32_t>(id) > 276) {
    return HandleCarryMsg(veg, msg, id, mode);
  }
  switch (id) {
    case 276:  // picked up (a decoy only on a client): mode 4, remembering its mode unless held
      if (support::supportPinataObjIsDecoy(veg) != 0 && !IsClient()) {
        break;
      }
      if (mode != kVegetableModeHeld) {
        part->prevMode = mode;
      }
      _entityAvatarPinataVegetableSetMode(veg, kVegetableModePickedUp);
      return PassOn(veg, msg);
    case 19: {  // squashed: a resting or rotten vegetable that can be squashed is (and takes the message's squasher)
      auto* squash = reinterpret_cast<AvatarMsg*>(msg);
      bool handled = false;
      if (mode == kVegetableModeResting || mode == kVegetableModeRotten) {
        veg->_deflect.surfaceMask = 0;
        if (part->squashEffect.mode == 1) {
          part->squashEffect.squashingAvatar = squash->avatar;
          part->prevMode = part->mode;
          _entityAvatarPinataVegetableSetMode(veg, kVegetableModeSquashed);
        }
        handled = true;
      }
      squash->handled = 1;
      if (handled) {
        return 0;
      }
      return PassOn(veg, msg);
    }
    case 44:
      return entityAvatarPinataVegetable_meHandleSceneInsertMsg(veg, msg);
    case 124:  // the cursor's tap passed on as an impact of kind 9
      if (reinterpret_cast<const LiveMsg*>(msg)->id != kLiveCursorTap) {
        break;
      }
      return support::supportPinataMsg_Send_Impact(veg, nullptr, nullptr, 0, kImpactKindTap, kImpactOnClient, 0xFFFFFFFFu, 0);
    case 160:
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() != part->squashEffect.squashingAvatar.get()) {
        break;
      }
      support::supportPinataAvatarSquash_meSetMode(veg, &part->squashEffect, kSquashModeOut);
      return PassOn(veg, msg);
    case 260:
      entityAvatarPinataVegetable_meHandleSetOwnerMsg(veg, msg);
      return PassOn(veg, msg);
    case 262:
      _entityAvatarPinataVegetableSetMode(veg, kVegetableModeEaten);
      return PassOn(veg, msg);
    case 269:  // its food source
      reinterpret_cast<FoodSourceMsg*>(msg)->source = part->foodSource;
      return PassOn(veg, msg);
    default:
      break;
  }
  return PassOn(veg, msg);
}
DETIP_NATIVE(sub_823783E0, _entityAvatarPinataVegetableMessageHandler);

}  // namespace detip::native::entity
