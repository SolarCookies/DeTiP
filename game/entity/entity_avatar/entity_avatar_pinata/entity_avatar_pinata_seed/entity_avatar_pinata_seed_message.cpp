// entity_avatar_pinata_seed_message, native: how a seed answers its messages: a change of owner (owned, or let go in a
// garden where it plants itself when it may), and the message handler itself (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_message.cpp).

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_pending.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr float kPlantDelay = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720: 0.1
constexpr float kDieDelay = -2.0f;                                // 0x82161104
constexpr float kResetTime = std::bit_cast<float>(0x3C23D70Au);   // 0x820E62A4: 0.01
constexpr int32_t kGardenOwn = 12;       // the juice's owners a set owner message of owner 0 tests
constexpr int32_t kGardenVisiting = 15;
constexpr int32_t kFoodSourceKind = 1;
constexpr uint16_t kAnimEventCrack = 85;
constexpr int32_t kCalloutCrack = 58;
constexpr int32_t kCalloutAttacked = 135;
constexpr uint16_t kLiveSeeded = 232;
constexpr uint16_t kLivePutDown = 233;
constexpr uint32_t kAbilityGrab = 9;
constexpr uint32_t kAbilitySell = 122;
constexpr uint32_t kJuicePropPack = 0x8;  // the juice's property 8: a dropped seed is marked for packing
constexpr uint32_t kSellType = 4;
constexpr uint32_t kMsgSeedSet = 333;     // sent to the scene with the seed at +4
constexpr int32_t kSquashModeOut = 4;

// The messages the seed reads (guest offsets in the comments).
struct AvatarMsg {  // 19 (handled at +36), 160, 279, 316, 317, 319, 320: an avatar at +4
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
  uint8_t unknown_08[28];
  uint32_t handled;
};

struct WordMsg {  // a word at +4, read or answered
  obj::objMsg_s head;
  uint32_t value;
};

struct AnimEventMsg {  // 11: the anim event at +12, its id the halfword at +8 of it
  obj::objMsg_s head;
  uint8_t unknown_04[8];
  Ptr<const uint8_t> event;
};

struct LiveMsg {  // 124: a live message from another box, its id the halfword at +16
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t id;
};

struct DescribeMsg {  // 261: a text buffer at +4 of +8 characters
  obj::objMsg_s head;
  Ptr<char> text;
  uint32_t size;
};

struct FoodSourceMsg {  // 269: the food source answered at +4
  obj::objMsg_s head;
  Ptr<scene::scenePinataFoodSource_s> source;
};

struct ProducePointMsg {  // 273: the produce point at +4
  obj::objMsg_s head;
  Ptr<support::supportPinataAvatarProducePoint_s> point;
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

struct CheatFlagsMsg {  // 438: seven flags at +4 to +28
  obj::objMsg_s head;
  uint32_t flags[7];
};

struct SeedSetMsg {  // 333: the seed at +4
  obj::objMsg_s head;
  Ptr<avatarInst_s> seed;
};

struct CanBePlacedMsg {  // 479
  obj::objMsg_s head;
  uint32_t blocked;                 // +0x04
  uint32_t placed;                  // +0x08
  uint32_t placedA;                 // +0x0C
  uint32_t plantable;               // +0x10
  Ptr<app::appScene_s> scene;       // +0x14
  uint32_t notify;                  // +0x18
  Ptr<ds::dsList2_s> blockers;      // +0x1C
  Ptr<const ds::dsList2_s> ignore;  // +0x20
};

// The pinata avatar's handler, which most messages end in.
uint32_t PassOn(avatarInst_s* seed, obj::objMsg_s* msg) {
  return pinataavatar::_pinataavatarMessageHandler(seed, msg);
}

void RePosOnSurface(avatarInst_s* seed) {
  support::supportPinataAvatarPosRePosOnDiggSurfByVolume(seed, nullptr, nullptr);
}

// The seed's anim mixer's first stream rewound to its start.
void RewindAnim(avatarInst_s* seed) {
  anim::animMixer_s* mixer = seed->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycle(mixer, 0, 0.0f);
  }
}

// The seed put in a scene (44): the pinata avatar's handling, its plant's bundles, a food source of the scene's garden,
// its wanted mode on the host when its juice has no owner, a settle onto the ground unless carried or falling, and the
// scene told of a seed whose stats ask it (not for a decoy). Returns the pinata avatar handler's answer (the original
// returns the last call's leftover r3, which no sender reads).
uint32_t HandleSceneInsert(avatarInst_s* seed, obj::objMsg_s* msg) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  const uint32_t result = PassOn(seed, msg);
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(seed);
  _entityAvatarPinataSeedLoadBundlesForPlant(seed, 0);
  if (part->foodSource.get() == nullptr) {
    part->foodSource = scene::scenePinataFoodSourceInsert(FoodSources(seed->scene), seed, seed, nullptr, kFoodSourceKind, 1);
  }
  if (!IsClient() && juice->owner == 0) {
    _entityAvatarPinataSeedSetMode(seed, part->wantedMode);
  }
  if (juice->pickup.pickedUpBy.id.id == 0 && part->mode != kSeedModeFall) {
    RePosOnSurface(seed);
  }
  if (support::supportPinataObjIsDecoy(seed) != 0 || SeedStats(seed)->isWeed == 0) {
    return result;
  }
  SeedSetMsg set{};
  obj::objMsgInit(&set.head, kMsgSeedSet);
  set.seed = seed;
  scene::sceneObjMsgSendToAllInScene(seed->scene, &set.head);
  return result;
}

// Squashed (19) while resting, on an excluded surface, seeding itself, rotting or dying: it stops colliding and, when
// its squash effect is ready, keeps its squasher and its mode and is squashed. Taken (+36 set) either way; in the other
// modes the pinata avatar's handling runs too.
uint32_t HandleSquash(avatarInst_s* seed, obj::objMsg_s* msg, int32_t mode) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  auto* squash = reinterpret_cast<AvatarMsg*>(msg);
  bool handled = false;
  switch (mode) {
    case kSeedModeRest:
    case kSeedModeOnExcludedSurface:
    case kSeedModeSelfSeed:
    case kSeedModeRot:
    case kSeedModeDie:
      seed->_deflect.surfaceMask = 0;
      if (part->squashEffect.mode == support::kSquashModeStart) {
        part->squashEffect.squashingAvatar = squash->avatar;
        part->prevMode = part->mode;
        _entityAvatarPinataSeedSetMode(seed, kSeedModeSquashed);
      }
      handled = true;
      break;
    default:
      break;
  }
  squash->handled = 1;
  if (handled) {
    return 0;
  }
  return PassOn(seed, msg);
}

// An avatar gone (160, 316): the squasher stops the squash; the seed's hole is forgotten.
uint32_t HandleAvatarGone(avatarInst_s* seed, obj::objMsg_s* msg) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  avatarInst_s* avatar = reinterpret_cast<const AvatarMsg*>(msg)->avatar;
  if (avatar == part->squashEffect.squashingAvatar.get()) {
    support::supportPinataAvatarSquash_meSetMode(seed, &part->squashEffect, kSquashModeOut);
    return PassOn(seed, msg);
  }
  if (part->seedHole.get() == avatar) {
    part->seedHole = nullptr;
    part->wasPlantedInASeedHole = 0;
  }
  return PassOn(seed, msg);
}

// A live message (124): another box seeded it (232) or put it down (233: its carrier's marker recoils and it will rest,
// standing); anything else is passed on.
uint32_t HandleLive(avatarInst_s* seed, obj::objMsg_s* msg) {
  const uint16_t id = reinterpret_cast<const LiveMsg*>(msg)->id;
  if (id == kLiveSeeded) {
    _entityAvatarPinataSeedSetMode(seed, kSeedModeSeed);
    return 0;
  }
  if (id != kLivePutDown) {
    return PassOn(seed, msg);
  }
  cursor::cursorInst_s* carrier = cursor::cursorMainGetCursorCarryingAvatar(seed);
  if (carrier != nullptr) {
    cursor::cursorMarkerRecoil(cursor::cursorInstGetMarker(carrier), 0, 0);
  }
  SeedOf(seed)->nextWantedMode = kSeedModeRest;
  PlayAnim(seed, "stand");
  return 0;
}

// Touched (276, 277): the anim mixer's first stream paused once more and the mixer marked changed.
uint32_t HandleTouch(avatarInst_s* seed, obj::objMsg_s* msg) {
  anim::animMixer_s* mixer = seed->_anim.mixer;
  if (mixer != nullptr) {
    MixerPauseStep(mixer, 1);
  }
  return PassOn(seed, msg);
}

// Put down (279), unless a decoy: it tells the animals when it rests, falls with no speed (to be marked for packing when
// its juice says so, else back in its mode before), and the avatar at +4 joins its ignore list.
uint32_t HandlePutDown(avatarInst_s* seed, obj::objMsg_s* msg) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  if (support::supportPinataObjIsDecoy(seed) != 0) {
    return PassOn(seed, msg);
  }
  part->shouldNotifyAnimalsOnRest = 1;
  part->nextWantedMode = (JuiceOf(seed)->props & kJuicePropPack) != 0 ? kSeedModeMarkedForPacking : part->prevMode;
  ml::mlVec& velocity = avatar_support::PinataAvatarOf(seed)->velocity;
  velocity = {};
  _entityAvatarPinataSeedSetMode(seed, kSeedModeFall);
  avatarInst_s* ignore = reinterpret_cast<const AvatarMsg*>(msg)->avatar;
  if (ignore == nullptr) {
    return PassOn(seed, msg);
  }
  *static_cast<Ptr<avatarInst_s>*>(ds::dsList2Insert(&part->avatarIgnoreList)) = ignore;
  return PassOn(seed, msg);
}

// Sellable (286), on the host: grabbing and selling switched off for a seed that is not for sale (+4 set), on
// otherwise, and the others told.
uint32_t HandleSellable(avatarInst_s* seed, obj::objMsg_s* msg) {
  if (IsClient()) {
    return PassOn(seed, msg);
  }
  const uint32_t on = reinterpret_cast<const WordMsg*>(msg)->value != 0 ? 0u : 1u;
  support::supportPinataMsg_Send_AbilityModify(seed, kAbilityGrab, on);
  support::supportPinataMsg_Send_AbilityModify(seed, kAbilitySell, on);
  pinataavatar::pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(seed, on);
  return PassOn(seed, msg);
}

// The seven cheat flags (438) kept as the top bits of the seed's cheat flags, in the order the original stores them.
void SetCheatFlags(avatarInst_s* seed, const obj::objMsg_s* msg) {
  constexpr uint32_t kFieldForBit[] = {0, 1, 2, 3, 5, 6, 4};
  const auto* cheats = reinterpret_cast<const CheatFlagsMsg*>(msg);
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  for (uint32_t i = 0; i < 7; ++i) {
    const uint32_t bit = 0x80000000u >> i;
    part->cheatFlags = (part->cheatFlags & ~bit) | ((cheats->flags[kFieldForBit[i]] & 1u) << (31 - i));
  }
}

// Whether the seed can be placed in the scene (479): placeable (+8 and +12), plantable there (+16), and where it cannot
// be placed, +4 set and the avatars it overlaps gathered.
uint32_t HandleCanBePlaced(avatarInst_s* seed, obj::objMsg_s* msg) {
  auto* place = reinterpret_cast<CanBePlacedMsg*>(msg);
  const uint32_t placeable = support::supportPinataCursorCanBePlaced(seed, place->scene, 1);
  place->placedA = placeable;
  place->placed = placeable;
  place->plantable = placeable == 0 ? 0u : entityAvatarPinataSeedCanBePlanted(seed, place->scene);
  if (place->placed == 0) {
    const ds::dsList2_s* ignore = place->ignore;
    ds::dsList2_s* blockers = place->blockers;
    place->blocked = 1;
    pinatajuice::pinatajuiceGetIsIntersectingOtherAvatars(seed, place->scene, place->notify, blockers, ignore);
  }
  return PassOn(seed, msg);
}

// Messages from 336 on: settling, harvesting, picking up, landing, the host's position, timers, cheats, attacks,
// placing, selling.
uint32_t HandleLateMsg(avatarInst_s* seed, obj::objMsg_s* msg, uint32_t id, int32_t mode) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  auto* word = reinterpret_cast<WordMsg*>(msg);
  switch (id) {
    case 336:  // put on the ground, unless launching, falling or seeding
      if (mode == kSeedModeAttemptLaunch || mode == kSeedModeFall || mode == kSeedModeSeed) {
        return 0;
      }
      RewindAnim(seed);
      RePosOnSurface(seed);
      return 0;
    case 344: {  // harvested by the message's harvester
      const auto* harvest = reinterpret_cast<const HarvestMsg*>(msg);
      support::supportPinataAvatarHarvestInit(seed, harvest->harvester, &part->harvestData, harvest->kind);
      _entityAvatarPinataSeedSetMode(seed, kSeedModeBeingHarvested);
      return PassOn(seed, msg);
    }
    case 352:  // whether it can be picked up: resting, rotting or seeding itself
      if (mode == kSeedModeRest || mode == kSeedModeRot || mode == kSeedModeSelfSeed) {
        word->value = 1;
      }
      return PassOn(seed, msg);
    case 355:  // landed: unsquashed, or out of its fall into its next wanted mode; then on the ground
      if (mode == kSeedModeSquashed) {
        _entityAvatarPinataSeedUnSquash(seed);
      } else if (mode == kSeedModeFall) {
        _entityAvatarPinataSeedSetMode(seed, part->nextWantedMode);
      }
      RePosOnSurface(seed);
      return 0;
    case 364:  // the host's position, on the surface while it falls
      support::supportPinataAvatarNetSyncCalcNewPos(seed, reinterpret_cast<const PosMsg*>(msg)->pos, mode == kSeedModeFall ? 1u : 0u);
      return 0;
    case 368:  // its timer runs out at once
      part->timer = kResetTime;
      return 0;
    case 370:  // its next wanted mode
      _entityAvatarPinataSeedSetMode(seed, part->nextWantedMode);
      return PassOn(seed, msg);
    case 438:
      SetCheatFlags(seed, msg);
      return PassOn(seed, msg);
    case 455:  // attacked: its callout
      avatar::avatarCalloutExec(&seed->_callout, kCalloutAttacked, nullptr, nullptr, seed, seed);
      return PassOn(seed, msg);
    case 479:
      return HandleCanBePlaced(seed, msg);
    case 487:  // it can be sold
      word->value = 1;
      return PassOn(seed, msg);
    case 641:  // its sell type
      word->value = kSellType;
      return PassOn(seed, msg);
    case 679:  // marked for sale, or back in its mode before
      if (word->value == 0) {
        _entityAvatarPinataSeedSetMode(seed, part->prevMode);
        return PassOn(seed, msg);
      }
      part->prevMode = mode;
      _entityAvatarPinataSeedSetMode(seed, kSeedModeMarkedForSale);
      return PassOn(seed, msg);
    default:
      return PassOn(seed, msg);
  }
}

}  // namespace

// entityAvatarPinataSeed_meHandleSetOwnerMsg(seed, msg): an owned seed (owners 1, 11, 12, 15) becomes a decoy. Owner 0
// in a garden (a visited one also puts its mode before to rest): a seed let off big brother in a scene plants itself
// when it can be planted (or lies in a hole) and big brother agrees; otherwise its hole dies and it rests.
void entityAvatarPinataSeed_meHandleSetOwnerMsg(avatarInst_s* seed, obj::objMsg_s* msg) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  switch (reinterpret_cast<const WordMsg*>(msg)->value) {
    case 1:
    case 11:
    case 12:
    case 15:
      _entityAvatarPinataSeedSetMode(seed, kSeedModeDecoy);
      return;
    case 0:
      break;
    default:
      return;
  }
  const int32_t owner = JuiceOf(seed)->owner;
  if (owner != kGardenOwn) {
    if (owner != kGardenVisiting) {
      return;
    }
    part->prevMode = kSeedModeRest;
  }
  app::appScene_s* scene = seed->scene;
  if (part->plantOnBuy != 0 && scene != nullptr) {
    const int32_t tag = SeedStats(seed)->produceDb;
    if (entityAvatarPinataSeedCanBePlanted(seed, scene) == 0 && part->seedHole.get() == nullptr) {
      return;
    }
    if (entityAvatarPinataSeedBigBrotherSaysYes(seed, tag, 0) != 0) {
      _entityAvatarPinataSeedSetMode(seed, kSeedModeSeed);
      part->timer = kPlantDelay;
      return;
    }
    avatarInst_s* hole = part->seedHole;
    if (hole != nullptr) {
      support::supportPinataMsg_Send_Die(hole, 0, kDieDelay);
    }
  }
  _entityAvatarPinataSeedSetMode(seed, kSeedModeRest);
}
DETIP_NATIVE(sub_8235D228, entityAvatarPinataSeed_meHandleSetOwnerMsg);

// _entityAvatarPinataSeedMessageHandler(seed, msg): a seed being eaten (13) or harvested (14) passes every message to
// that state first; otherwise it answers its own (an anim's crack, being put in a scene, squashed, picked up and put
// down, marked for sale or packing, landing, placing, selling) and most end in the pinata avatar's handler, whose answer
// is returned; for the others the original returns the last call's leftover r3, which no sender reads: the native
// answers 0, or the scene insert's answer.
uint32_t _entityAvatarPinataSeedMessageHandler(avatarInst_s* seed, obj::objMsg_s* msg) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  const int32_t mode = part->mode;
  if (mode == kSeedModeBeingEaten) {
    support::supportPinataAvatarEatMessageHandler(seed, &part->eatData, part->foodSource, msg);
    return PassOn(seed, msg);
  }
  if (mode == kSeedModeBeingHarvested) {
    support::supportPinataAvatarHarvestMessageHandler(seed, &part->harvestData, msg);
    return PassOn(seed, msg);
  }
  const uint32_t id = msg->id;
  if (static_cast<int32_t>(id) >= 336) {
    return HandleLateMsg(seed, msg, id, mode);
  }
  switch (id) {
    case 11: {  // an anim event: the crack plays its callout
      const uint8_t* event = reinterpret_cast<const AnimEventMsg*>(msg)->event;
      uint16_t eventId;
      std::memcpy(&eventId, event + 8, sizeof(eventId));
      if (eventId != kAnimEventCrack) {
        return PassOn(seed, msg);
      }
      avatar::avatarCalloutExec(&seed->_callout, kCalloutCrack, nullptr, nullptr, seed, seed);
      return 0;
    }
    case 19:
      return HandleSquash(seed, msg, mode);
    case 44:
      return HandleSceneInsert(seed, msg);
    case 124:
      return HandleLive(seed, msg);
    case 160:
    case 316:
      return HandleAvatarGone(seed, msg);
    case 173:  // its plant's bundles loaded now
      _entityAvatarPinataSeedLoadBundlesForPlant(seed, 1);
      return PassOn(seed, msg);
    case 260:
      entityAvatarPinataSeed_meHandleSetOwnerMsg(seed, msg);
      return PassOn(seed, msg);
    case 261: {  // described: "<stats name> seed"
      const auto* describe = reinterpret_cast<const DescribeMsg*>(msg);
      libcmt::sprintf_s(describe->text, describe->size, "%s seed", SeedStats(seed)->avatarCommon.common.name);
      return PassOn(seed, msg);
    }
    case 262:
      _entityAvatarPinataSeedSetMode(seed, kSeedModeBeingEaten);
      return PassOn(seed, msg);
    case 269:  // its food source
      reinterpret_cast<FoodSourceMsg*>(msg)->source = part->foodSource;
      return PassOn(seed, msg);
    case 273:  // its produce point
      part->producePoints = reinterpret_cast<const ProducePointMsg*>(msg)->point;
      return PassOn(seed, msg);
    case 276:  // picked up: selected, remembering its mode unless marked for packing, its anim rewound and paused
      if (mode != kSeedModeMarkedForPacking) {
        part->prevMode = mode;
      }
      _entityAvatarPinataSeedSetMode(seed, kSeedModeSelectedByCursor);
      RewindAnim(seed);
      return HandleTouch(seed, msg);
    case 277:
      return HandleTouch(seed, msg);
    case 279:
      return HandlePutDown(seed, msg);
    case 286:
      return HandleSellable(seed, msg);
    case 317:  // packed: marked for packing, its mode kept
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() != seed) {
        return PassOn(seed, msg);
      }
      part->prevMode = mode;
      _entityAvatarPinataSeedSetMode(seed, kSeedModeMarkedForPacking);
      return PassOn(seed, msg);
    case 319:  // unpacked: back in its mode before, which it then wants after landing
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() != seed) {
        return PassOn(seed, msg);
      }
      _entityAvatarPinataSeedSetMode(seed, part->prevMode);
      part->nextWantedMode = part->prevMode;
      return PassOn(seed, msg);
    case 320:  // unmarked: back in its mode before
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() != seed) {
        return PassOn(seed, msg);
      }
      _entityAvatarPinataSeedSetMode(seed, part->prevMode);
      return PassOn(seed, msg);
    default:
      return PassOn(seed, msg);
  }
}
DETIP_NATIVE(sub_8235C2F0, _entityAvatarPinataSeedMessageHandler);

}  // namespace detip::native::entity
