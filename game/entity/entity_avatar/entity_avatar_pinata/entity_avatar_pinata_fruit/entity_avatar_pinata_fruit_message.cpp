// entity_avatar_pinata_fruit_message, native: how a fruit answers its messages: a change of owner and an impact (a tap,
// a shake, a hit), and the message handler that routes the rest (being squashed, picked up, put down, sold, packed,
// harvested, eaten, knocked off its tree) before the pinata avatar's own handler (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_message.cpp).

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/bif/bif_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr float kTinyScale = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4: 0.01
constexpr float kFallTimer = 6.0f;                               // 0x821319B0
constexpr int32_t kCalloutTapped = 135;
constexpr uint32_t kSfxImpact = 131;
constexpr uint32_t kImpactKindShake = 7;
constexpr uint32_t kImpactKindTap = 9;
constexpr uint32_t kImpactOnClient = 8;  // the impact's flag that has clients take it too
constexpr uint32_t kAbilitySell = 9;
constexpr uint32_t kAbilityCrateAdd = 122;
constexpr uint32_t kJuicePropPack = 0x8;  // the juice's property 8: a dropped fruit is marked for packing
constexpr uint16_t kLiveDropOffTree = 179;
constexpr uint16_t kLiveTap = 208;
constexpr uint16_t kLiveFullSize = 237;
constexpr int32_t kGardenOwn = 12;       // the juice's owners a set owner message of owner 0 tests
constexpr int32_t kGardenVisiting = 15;
constexpr int32_t kKnockShake = 7;

// The messages the fruit reads (guest offsets in the comments).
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

struct ProducePointMsg {  // 273: the tree's produce point at +4, null when taken off
  obj::objMsg_s head;
  Ptr<support::supportPinataAvatarProducePoint_s> point;
};

struct HarvestMsg {  // 344: the harvester at +4, the locator at +8 (a halfword)
  obj::objMsg_s head;
  Ptr<avatarInst_s> harvester;
  uint16_t kind;
};

struct FloatMsg {  // 348: the seconds a growth takes at +4
  obj::objMsg_s head;
  float value;
};

struct PosMsg {  // 364: the host's position at +4
  obj::objMsg_s head;
  Ptr<const ml::mlVec> pos;
};

struct AttachMsg {  // 407: the parent at +4, its locator at +8
  obj::objMsg_s head;
  Ptr<avatarInst_s> parent;
  Ptr<const db::dbLocatorUnit_s> locator;
};

struct TreeMsg {  // 423: the fruit's tree, answered at +4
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

// The pinata avatar's handler, which most messages end in.
uint32_t PassOn(avatarInst_s* fruit, obj::objMsg_s* msg) {
  return pinataavatar::_pinataavatarMessageHandler(fruit, msg);
}

void RePosOnSurface(avatarInst_s* fruit) {
  support::supportPinataAvatarPosRePosOnDiggSurfByVolume(fruit, nullptr, nullptr);
}

// Squash (19): the message is marked handled; a resting or rotting fruit whose squash is ready keeps its mode and its
// squasher and is squashed, and either way the message ends here; any other fruit passes it on.
uint32_t OnSquash(avatarInst_s* fruit, obj::objMsg_s* msg, int32_t mode) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  auto* squash = reinterpret_cast<AvatarMsg*>(msg);
  bool handled = false;
  if (mode == kFruitModeRot || mode == kFruitModeRest) {
    if (part->squashEffect.mode == support::kSquashModeStart) {
      part->prevMode = mode;
      part->squashEffect.squashingAvatar = squash->avatar;
      _entityAvatarPinataFruitSetMode(fruit, kFruitModeSquashed);
    }
    handled = true;
  }
  squash->handled = 1;
  if (handled) {
    return 0;
  }
  return PassOn(fruit, msg);
}

// Scene insert (44): passed on first; a fruit of this box with no owner and no mode takes its wanted mode, and one no
// one carries, not falling and not attached, is put back on the surface. Returns the pinata avatar handler's answer
// (the original returns the last call's leftover r3, which no sender reads).
uint32_t OnSceneInsert(avatarInst_s* fruit, obj::objMsg_s* msg) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  const uint32_t result = PassOn(fruit, msg);
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(fruit);
  if (IsLocal(fruit) && juice->owner == 0 && part->mode == 0) {
    _entityAvatarPinataFruitSetMode(fruit, part->wantedMode);
  }
  if (juice->pickup.pickedUpBy.id.id != 0 || part->mode == kFruitModeFall || fruit->_attach.get() != nullptr) {
    return result;
  }
  RePosOnSurface(fruit);
  return result;
}

// A live message (124): a drop off the tree, a tap from another box (sent on as an impact for clients) or the full
// size; anything else is passed on.
uint32_t OnLive(avatarInst_s* fruit, obj::objMsg_s* msg) {
  const auto* live = reinterpret_cast<const LiveMsg*>(msg);
  switch (live->id) {
    case kLiveDropOffTree:
      entityAvatarPinataFruitNetSyncHandleDropOffTree(fruit, live->msg, live->offset);
      return 0;
    case kLiveTap:
      return support::supportPinataMsg_Send_Impact(fruit, nullptr, nullptr, 0, kImpactKindTap, kImpactOnClient, 0xFFFFFFFFu, 0);
    case kLiveFullSize:
      entityAvatarPinataFruit_meReceiveFullSize(fruit, live->msg, live->offset);
      return 0;
    default:
      return PassOn(fruit, msg);
  }
}

// Put down (279), unless the fruit is a decoy: it is dropped (telling the animals when it rests) and falls with no
// speed, to land in its kept mode (a squashed one resting), or marked for packing when its juice has property 8.
uint32_t OnPutDown(avatarInst_s* fruit, obj::objMsg_s* msg) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  if (support::supportPinataObjIsDecoy(fruit) != 0) {
    return PassOn(fruit, msg);
  }
  part->shouldNotifyAnimalsOnRest = 1;
  int32_t next = kFruitModeMarkedForPacking;
  if ((JuiceOf(fruit)->props & kJuicePropPack) == 0) {
    if (part->prevMode == kFruitModeSquashed) {
      part->prevMode = kFruitModeRest;
    }
    next = part->prevMode;
  }
  part->nextWantedMode = next;
  ml::mlVec& velocity = avatar_support::PinataAvatarOf(fruit)->velocity;
  velocity = {};
  _entityAvatarPinataFruitSetMode(fruit, kFruitModeFall);
  return PassOn(fruit, msg);
}

// Sellable (286), on the host: selling and crating switched off for a fruit that is not for sale (+4 set), on
// otherwise, and the others told.
uint32_t OnSellable(avatarInst_s* fruit, obj::objMsg_s* msg) {
  if (!IsClient()) {
    const uint32_t on = reinterpret_cast<const WordMsg*>(msg)->value != 0 ? 0u : 1u;
    support::supportPinataMsg_Send_AbilityModify(fruit, kAbilitySell, on);
    support::supportPinataMsg_Send_AbilityModify(fruit, kAbilityCrateAdd, on);
    pinataavatar::pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(fruit, on);
  }
  return PassOn(fruit, msg);
}

// Landed (355): a squashed fruit is unsquashed, a falling one takes its next wanted mode, and so does one that is
// landing; then it is put back on the surface.
uint32_t OnLanded(avatarInst_s* fruit, int32_t mode) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  if (mode == kFruitModeSquashed) {
    _entityAvatarPinataFruitUnSquash(fruit);
  } else if (mode == kFruitModeFall) {
    _entityAvatarPinataFruitSetMode(fruit, part->nextWantedMode);
  }
  if (part->mode == kFruitModeLand) {
    _entityAvatarPinataFruitSetMode(fruit, part->nextWantedMode);
  }
  RePosOnSurface(fruit);
  return 0;
}

// Query rottable (367): yes for a resting fruit and a squashed one that is not rotten, no for anything else but a
// squashed rotten fruit, which leaves the answer alone.
uint32_t OnQueryRottable(avatarInst_s* fruit, obj::objMsg_s* msg, int32_t mode) {
  auto* word = reinterpret_cast<WordMsg*>(msg);
  if (mode == kFruitModeRest) {
    word->value = 1;
  } else if (mode == kFruitModeSquashed) {
    if (FruitOf(fruit)->health != kFruitHealthRotten) {
      word->value = 1;
    }
  } else {
    word->value = 0;
  }
  return 0;
}

// Reset timer (368): the timer goes to 0.01 for a good fruit when +4 is set, for a rotten one when it is not.
uint32_t OnResetTimer(avatarInst_s* fruit, obj::objMsg_s* msg) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  const int32_t wanted = reinterpret_cast<const WordMsg*>(msg)->value != 0 ? kFruitHealthGood : kFruitHealthRotten;
  if (part->health == wanted) {
    part->timer = kTinyScale;
  }
  return 0;
}

// Regrow (408): the fruit grows again when asked, wanting to grow and to rest after; unless it is tiny already its
// scale goes to 0.01 (its matrix marked stale and its scale dirty).
uint32_t OnRegrow(avatarInst_s* fruit, obj::objMsg_s* msg) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  if (reinterpret_cast<const WordMsg*>(msg)->value != 0) {
    _entityAvatarPinataFruitSetMode(fruit, kFruitModeGrow);
  }
  part->wantedMode = kFruitModeGrow;
  part->nextWantedMode = kFruitModeRest;
  if (fruit->scale.x == kTinyScale && fruit->scale.y == kTinyScale && fruit->scale.z == kTinyScale) {
    return PassOn(fruit, msg);
  }
  const uint32_t flags = fruit->objectInstance._netsync.actualDirtyFlags;
  fruit->scale = {kTinyScale, kTinyScale, kTinyScale};
  fruit->_mtx.isValid = 0;
  fruit->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyScale;
  return PassOn(fruit, msg);
}

// Knock off (422, a bif message: the knock's kind, then whether a growing fruit drops too): the fruit falls off its tree,
// a growing one to die, others to rest (the host tells the others which). A shake needs the fall timer running (and
// clears the message's pass flag).
uint32_t OnKnockOff(avatarInst_s* fruit, obj::objMsg_s* msg) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  auto* knock = reinterpret_cast<bif::bifMsg_s*>(msg);
  if (knock->arg[0].i == kKnockShake) {
    if (!(part->willFallIfAttackedTimer > 0.0f)) {
      return PassOn(fruit, msg);
    }
    knock->pass = 0;
  } else if (part->maturity == kFruitMaturityGrowing && knock->arg[1].i == 0) {
    return PassOn(fruit, msg);
  }
  uint32_t dropped = 0;
  int32_t next = kFruitModeDie;
  if (part->maturity != kFruitMaturityGrowing) {
    next = kFruitModeRest;
    dropped = 1;
  }
  part->nextWantedMode = next;
  _entityAvatarPinataFruitSetMode(fruit, kFruitModeFall);
  if (IsHosting()) {
    entityAvatarPinataFruitNetSyncSendDropOffTree(fruit, dropped);
  }
  return PassOn(fruit, msg);
}

// Can be placed (479): the cursor's answer for the scene goes to +8 and +12 (+16 cleared); where it cannot be placed,
// +4 is set and the avatars it overlaps are gathered.
uint32_t OnCanBePlaced(avatarInst_s* fruit, obj::objMsg_s* msg) {
  auto* place = reinterpret_cast<CanBePlacedMsg*>(msg);
  const uint32_t placeable = support::supportPinataCursorCanBePlaced(fruit, place->scene, 0);
  place->placed = placeable;
  place->placedA = placeable;
  place->placedB = 0;
  if (placeable != 0) {
    return PassOn(fruit, msg);
  }
  const ds::dsList2_s* ignore = place->ignore;
  ds::dsList2_s* blockers = place->blockers;
  place->blocked = 1;
  pinatajuice::pinatajuiceGetIsIntersectingOtherAvatars(fruit, place->scene, place->notify, blockers, ignore);
  return PassOn(fruit, msg);
}

// The mode is kept and `mode` set, or with `on` clear the kept mode comes back; passed on either way.
uint32_t MarkOrRestore(avatarInst_s* fruit, obj::objMsg_s* msg, bool on, int32_t currentMode, int32_t mode) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  if (!on) {
    _entityAvatarPinataFruitSetMode(fruit, part->prevMode);
    return PassOn(fruit, msg);
  }
  part->prevMode = currentMode;
  _entityAvatarPinataFruitSetMode(fruit, mode);
  return PassOn(fruit, msg);
}

// Messages from 344 to 370: harvesting, growth, dropping, landing, the host's position, rot and the timers.
uint32_t HandleGrowthMsg(avatarInst_s* fruit, obj::objMsg_s* msg, uint32_t id, int32_t mode) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  auto* word = reinterpret_cast<WordMsg*>(msg);
  switch (id) {
    case 344: {  // harvested by the message's harvester
      const auto* harvest = reinterpret_cast<const HarvestMsg*>(msg);
      support::supportPinataAvatarHarvestInit(fruit, harvest->harvester, &part->harvestData, harvest->kind);
      _entityAvatarPinataFruitSetMode(fruit, kFruitModeBeingHarvested);
      return PassOn(fruit, msg);
    }
    case 348:  // the seconds its growth takes
      part->scaleStep = 1.0f / reinterpret_cast<const FloatMsg*>(msg)->value;
      return PassOn(fruit, msg);
    case 351:  // forced off its tree: a growing one to die, others to rest
      word->value = 1;
      part->nextWantedMode = part->mode == kFruitModeGrow ? kFruitModeDie : kFruitModeRest;
      _entityAvatarPinataFruitSetMode(fruit, kFruitModeFall);
      part->producePoints = nullptr;
      return PassOn(fruit, msg);
    case 352:  // whether it lies resting or rotting
      if (mode == kFruitModeRest || mode == kFruitModeRot) {
        word->value = 1;
      }
      return PassOn(fruit, msg);
    case 355:
      return OnLanded(fruit, mode);
    case 364: {  // the host's position, on the surface while it falls
      const ml::mlVec* pos = reinterpret_cast<const PosMsg*>(msg)->pos;
      support::supportPinataAvatarNetSyncCalcNewPos(fruit, pos, mode == kFruitModeFall ? 1u : 0u);
      return 0;
    }
    case 366:  // trampled: rotting, and its health change sent on
      _entityAvatarPinataFruitSetMode(fruit, kFruitModeRot);
      pinataavatar::pinataavatarNetSyncSendHealthChange(fruit, 1);
      return 0;
    case 367:
      return OnQueryRottable(fruit, msg, mode);
    case 368:
      return OnResetTimer(fruit, msg);
    case 370:  // back in its next wanted mode
      _entityAvatarPinataFruitSetMode(fruit, part->nextWantedMode);
      return 0;
    default:
      return PassOn(fruit, msg);
  }
}

// Messages from 407 on: attaching, regrowing, its tree, impacts, placing, acid breath, its maturity, the spade and
// sale.
uint32_t HandleLateMsg(avatarInst_s* fruit, obj::objMsg_s* msg, uint32_t id, int32_t mode) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  auto* word = reinterpret_cast<WordMsg*>(msg);
  switch (id) {
    case 407: {  // attached by its first locator to the parent's locator
      const auto* attach = reinterpret_cast<const AttachMsg*>(msg);
      const db::dbLocatorUnit_s* parentLocator = attach->locator;
      const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(fruit, 1);
      avatar::avatarAttachSetWantedAvatarLocatorToParentLocator(fruit, attach->parent, locator, parentLocator);
      return PassOn(fruit, msg);
    }
    case 408:
      return OnRegrow(fruit, msg);
    case 422:
      return OnKnockOff(fruit, msg);
    case 423: {  // its tree (the producer of its produce point)
      support::supportPinataAvatarProducePoint_s* point = part->producePoints;
      if (point != nullptr) {
        reinterpret_cast<TreeMsg*>(msg)->tree = point->avatar;
      }
      return PassOn(fruit, msg);
    }
    case 424: {  // its food source eaten from: it falls if attacked in the next six seconds
      auto* eaten = reinterpret_cast<bif::bifMsgFoodSource_s*>(msg);
      if (eaten->foodSource.get() == part->foodSource.get()) {
        part->willFallIfAttackedTimer = kFallTimer;
        eaten->pass = 0;
      }
      return PassOn(fruit, msg);
    }
    case 435:  // paused, or back in its kept mode
      return MarkOrRestore(fruit, msg, reinterpret_cast<const bif::bifMsg_s*>(msg)->arg[0].i != 0, mode, kFruitModePause);
    case 455:
      return entityAvatarPinataFruit_meHandleImpactMsg(fruit, msg);
    case 479:
      return OnCanBePlaced(fruit, msg);
    case 487:  // it can be picked up
      word->value = 1;
      return PassOn(fruit, msg);
    case 636:  // acid breath: transmuted into its stats' avatar (without stats the original reads guest address 888)
      support::supportPinataAvatarTransmute(fruit, FruitStats(fruit)->acidBreathInTo);
      return 0;
    case 641:  // its maturity
      word->value = static_cast<uint32_t>(part->maturity);
      return PassOn(fruit, msg);
    case 642:  // the spade: it dies when the word is 0
      if (word->value == 0) {
        _entityAvatarPinataFruitSetMode(fruit, kFruitModeDie);
      }
      return PassOn(fruit, msg);
    case 679:  // marked for sale, or back in its kept mode
      return MarkOrRestore(fruit, msg, word->value != 0, mode, kFruitModeMarkedForSale);
    default:
      return PassOn(fruit, msg);
  }
}

}  // namespace

// entityAvatarPinataFruit_meHandleSetOwnerMsg(fruit, msg): an owned fruit (owners 1, 11, 12, 15) goes to its owned
// mode; owner 0 makes it rest in the player's own garden, and in a visited one makes it fall, to rest.
void entityAvatarPinataFruit_meHandleSetOwnerMsg(avatarInst_s* fruit, obj::objMsg_s* msg) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  switch (reinterpret_cast<const WordMsg*>(msg)->value) {
    case 1:
    case 11:
    case 12:
    case 15:
      _entityAvatarPinataFruitSetMode(fruit, kFruitModeOwned);
      return;
    case 0: {
      const int32_t owner = JuiceOf(fruit)->owner;
      if (owner == kGardenOwn) {
        _entityAvatarPinataFruitSetMode(fruit, kFruitModeRest);
      } else if (owner == kGardenVisiting) {
        _entityAvatarPinataFruitSetMode(fruit, kFruitModeFall);
        part->prevMode = kFruitModeRest;
        part->nextWantedMode = kFruitModeRest;
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82341E00, entityAvatarPinataFruit_meHandleSetOwnerMsg);

// entityAvatarPinataFruit_meHandleImpactMsg(fruit, msg): on the host (or for an impact meant for clients too): a tap
// makes a resting fruit rot (the host tells the others) and runs the tapped callout with the impact's maker (the fruit
// when none); a shake makes a ripe fruit fall; any other impact damages it on the host (destroying it when nothing is
// left) and plays the impact sound. Returns what the original leaves in r3 where it is the session test's answer, else
// 0.
uint32_t entityAvatarPinataFruit_meHandleImpactMsg(avatarInst_s* fruit, obj::objMsg_s* msg) {
  const auto* impact = reinterpret_cast<const support::supportPinataMsgImpact_s*>(msg);
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  const uint32_t client = live::liveSessionInstIsClient(0u);
  if (client != 0 && (impact->d & kImpactOnClient) == 0) {
    return client;
  }
  const uint32_t kind = impact->c;
  if (kind - 1u > 8u) {
    return client;
  }
  if (kind == kImpactKindTap) {
    if (part->mode == kFruitModeRest) {
      _entityAvatarPinataFruitSetMode(fruit, kFruitModeRot);
      if (IsHosting()) {
        support::supportPinataImpactNetSyncSendProduceTap(fruit);
      }
    }
    avatarInst_s* maker = impact->from.get() != nullptr ? impact->from.get() : fruit;
    avatar::avatarCalloutExec(&fruit->_callout, kCalloutTapped, nullptr, nullptr, fruit, maker);
    return 0;
  }
  if (kind == kImpactKindShake) {
    if (part->mode != kFruitModeRipe) {
      return client;
    }
    _entityAvatarPinataFruitSetMode(fruit, kFruitModeFall);
    return 0;
  }
  cursor::cursorInst_s* cursor = impact->cursor;
  const uint32_t onClient = live::liveSessionInstIsClient(0u);
  if (onClient != 0) {
    return onClient;
  }
  const uint32_t strength = pinataavatar::pinataavatarImpactGetHitStrength(fruit, kind);
  if (!(static_cast<int32_t>(pinataavatar::pinataavatarImpactInflictDamage(fruit, strength, 1)) > 0)) {
    _entityAvatarPinataFruitSetMode(fruit, kFruitModeDestroyed);
  }
  pinataavatar::pinataavatarImpactPlayImpactSfx(fruit, kSfxImpact, -1, cursor);
  return 0;
}
DETIP_NATIVE(sub_82341EE8, entityAvatarPinataFruit_meHandleImpactMsg);

// _entityAvatarPinataFruitMessageHandler(fruit, msg): a fruit being eaten (mode 12) or harvested (13) passes its
// messages to its eat or harvest state first. Otherwise each message the fruit knows changes its mode, answers a query
// or reaches the helpers above, and almost all of them then go on to the pinata avatar's handler, whose answer is
// returned; for the others the original returns the last call's leftover r3, which no sender reads: the native answers
// 0, or the impact's, the live tap's or the scene insert's answer.
uint32_t _entityAvatarPinataFruitMessageHandler(avatarInst_s* fruit, obj::objMsg_s* msg) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  const int32_t mode = part->mode;
  if (mode == kFruitModeBeingEaten) {
    support::supportPinataAvatarEatMessageHandler(fruit, &part->eatData, part->foodSource, msg);
    return PassOn(fruit, msg);
  }
  if (mode == kFruitModeBeingHarvested) {
    support::supportPinataAvatarHarvestMessageHandler(fruit, &part->harvestData, msg);
    return PassOn(fruit, msg);
  }
  const uint32_t id = msg->id;
  if (static_cast<int32_t>(id) >= 407) {
    return HandleLateMsg(fruit, msg, id, mode);
  }
  if (static_cast<int32_t>(id) >= 344) {
    return HandleGrowthMsg(fruit, msg, id, mode);
  }
  switch (id) {
    case 19:
      return OnSquash(fruit, msg, mode);
    case 44:
      return OnSceneInsert(fruit, msg);
    case 124:
      return OnLive(fruit, msg);
    case 160:
    case 316:  // its squasher gone: the squash runs out
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() == part->squashEffect.squashingAvatar.get()) {
        support::supportPinataAvatarSquash_meSetMode(fruit, &part->squashEffect, support::kSquashModeOutOfCore);
      }
      return PassOn(fruit, msg);
    case 260:
      entityAvatarPinataFruit_meHandleSetOwnerMsg(fruit, msg);
      return PassOn(fruit, msg);
    case 262:
      _entityAvatarPinataFruitSetMode(fruit, kFruitModeBeingEaten);
      return PassOn(fruit, msg);
    case 269:  // its food source
      reinterpret_cast<FoodSourceMsg*>(msg)->source = part->foodSource;
      return PassOn(fruit, msg);
    case 273: {  // its tree's produce point; a growing fruit taken off it leaves the scene
      support::supportPinataAvatarProducePoint_s* point = reinterpret_cast<const ProducePointMsg*>(msg)->point;
      part->producePoints = point;
      if (point == nullptr && mode == kFruitModeGrow) {
        scene::sceneAvatarRemoveInstX(fruit);
      }
      return PassOn(fruit, msg);
    }
    case 276:  // picked up (unless a decoy): selected, remembering its mode unless marked for packing
      if (support::supportPinataObjIsDecoy(fruit) == 0) {
        if (mode != kFruitModeMarkedForPacking) {
          part->prevMode = mode;
        }
        _entityAvatarPinataFruitSetMode(fruit, kFruitModeSelectedByCursor);
      }
      return PassOn(fruit, msg);
    case 279:
      return OnPutDown(fruit, msg);
    case 286:
      return OnSellable(fruit, msg);
    case 317:  // packed: marked for packing, its mode kept
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() == fruit) {
        part->prevMode = mode;
        _entityAvatarPinataFruitSetMode(fruit, kFruitModeMarkedForPacking);
      }
      return PassOn(fruit, msg);
    case 319:  // unpacked: back in its kept mode, which it then wants after landing
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() == fruit) {
        _entityAvatarPinataFruitSetMode(fruit, part->prevMode);
        part->nextWantedMode = part->prevMode;
      }
      return PassOn(fruit, msg);
    case 320:  // unmarked: back in its kept mode
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() == fruit) {
        _entityAvatarPinataFruitSetMode(fruit, part->prevMode);
      }
      return PassOn(fruit, msg);
    case 336:  // put on the ground, unless on its tree or falling
      if (part->producePoints.get() != nullptr || mode == kFruitModeFall) {
        return 0;
      }
      RePosOnSurface(fruit);
      return 0;
    default:
      return PassOn(fruit, msg);
  }
}
DETIP_NATIVE(sub_82340D00, _entityAvatarPinataFruitMessageHandler);

}  // namespace detip::native::entity
