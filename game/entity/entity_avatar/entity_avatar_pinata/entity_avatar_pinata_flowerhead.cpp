// entity_avatar_pinata_flowerhead, native: a flower head, the flower a plant grows that pinatas eat and squash: its
// class, its abilities, being squashed, its modes, its messages and the food source it is (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead.cpp).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/entity/entity_actor_fields.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_food_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_common.h"
#include "game/entity/entity_body_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using namespace produce;

constexpr int32_t kDefIdFlowerHead = 50;

constexpr float kFallGravity = std::bit_cast<float>(0xC28C0000u);  // 0x82161D34: -70
constexpr float kNegate = -1.0f;                                  // 0x820F5ABC
constexpr float kWiltStep = std::bit_cast<float>(0x3C23D70Au);    // 0x820E62A4: 0.01
constexpr int32_t kFoodSourceKind = 7;
constexpr int32_t kCalloutFell = 70;
constexpr int32_t kCalloutParticles = 106;
constexpr int32_t kSquashFromHit = 1;  // the squash mode a hit squashes a resting head in

// The juice owner kinds a new owner takes the head into its owned mode for, and the juice kinds that rest at no owner.
bool IsOwnerKind(uint32_t owner) {
  return owner == 1 || owner == 11 || owner == 12 || owner == 15;
}

// The juice's landing flags (+0x324, unknown_1C[1] of its speech events in pinatajuice_types.h): bit 0 the landing was
// sent, bit 1 the sideways speed stops on landing.
uint32_t& JuiceLandingFlags(pinatajuice::pinatajuiceInst_s* juice) {
  return juice->speechevents.unknown_1C[1];
}

// The messages the head answers (guest offsets in the comments).
struct HitMsg {  // 19: the squasher at +4, handled at +36
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
  uint8_t unknown_08[28];
  uint32_t handled;
};

struct AvatarMsg {  // 160, 316, 317, 319, 320: an avatar at +4
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
};

struct WordMsg {  // 260 the owner kind, 286 the sellability, 352 and 487 and 641 an answer, 679 on or off: a word at +4
  obj::objMsg_s head;
  uint32_t value;
};

struct FoodSourceMsg {  // 269: the food source answered at +4
  obj::objMsg_s head;
  Ptr<scene::scenePinataFoodSource_s> source;
};

struct StartHarvestingMsg {  // 344: the harvester at +4, the locator at +8 (a halfword)
  obj::objMsg_s head;
  Ptr<avatarInst_s> harvester;
  uint16_t kind;
  uint8_t unknown_0A[2];
};

struct PosMsg {  // 364: the position at +4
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

constexpr uint32_t kMsgHit = 19;
constexpr uint32_t kMsgSetScene = 44;
constexpr uint32_t kMsgDetached = 160;
constexpr uint32_t kMsgSetOwner = 260;
constexpr uint32_t kMsgEaten = 262;
constexpr uint32_t kMsgGetFoodSource = 269;
constexpr uint32_t kMsgPickedUp = 276;
constexpr uint32_t kMsgPutDown = 279;
constexpr uint32_t kMsgSellable = 286;
constexpr uint32_t kMsgRemoved = 316;
constexpr uint32_t kMsgCarried = 317;
constexpr uint32_t kMsgReleased = 319;
constexpr uint32_t kMsgReleasedB = 320;
constexpr uint32_t kMsgPlaced = 336;
constexpr uint32_t kMsgHarvested = 344;
constexpr uint32_t kMsgIsResting = 352;
constexpr uint32_t kMsgLanded = 355;
constexpr uint32_t kMsgNetPos = 364;
constexpr uint32_t kMsgWiltSoon = 368;
constexpr uint32_t kMsgRest = 370;
constexpr uint32_t kMsgCanPlace = 479;
constexpr uint32_t kMsgQueryEdible = 487;
constexpr uint32_t kMsgQueryKind = 641;
constexpr uint32_t kMsgWeedCarry = 679;

// How the head falls: its pitch follows the fall, it may bounce, it is kept in the garden and not on the surface. No hit
// data (the original also leaves supportPinataHitTestForHitsCallback, 0x8257D118, in two unused argument slots).
constexpr uint32_t kFallPitch = 1;
constexpr int32_t kFallMayBounce = 1;
constexpr int32_t kFallKeepInGarden = 1;
constexpr int32_t kFallKeepOnSurface = 0;

// What leaving a mode undoes, as the set mode and the messages do it: a lying head (1) stood upright and its food source
// moved to it (back on its cube unless this box is a client), a squashed one (5) unsquashed, modes 6 and 10 made
// available, 9 and 11 put back on the cube.
void LeaveMode(avatarInst_s* head, int32_t mode) {
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  switch (mode) {
    case kFlowerHeadModeLying: {
      ml::mlRot_s rot;
      avatar::avatarRotGetPYR(head, &rot);
      if (!(rot.p == 0.0f) || !(rot.r == 0.0f)) {
        const ml::mlRot_s upright{};
        avatar::avatarRotSetPYR(head, &upright);
        avatar::avatarMtxBuild(head);
      }
      if (!IsClient()) {
        SourceBackInCube(part->foodSource);
      }
      ml::mlVec pos;
      avatar::avatarPosGet(head, &pos);
      scene::scenePinataFoodSource_s* source = part->foodSource;
      scene::scenePinataFoodSourceUpdate(source, &pos, source->manager->scene);
      break;
    }
    case kFlowerHeadModeSquashed: {
      const int32_t kind = part->squashEffect.mode;
      if (kind == 2 || kind == 3 || kind == 4) {
        support::supportPinataAvatarSquashUndoSquash(&part->squashEffect, head);
      }
      break;
    }
    case kFlowerHeadModeEaten:
    case kFlowerHeadModeOwned:
      support::supportPinataAvatarSetupAvailability(head, 1);
      break;
    case kFlowerHeadModeWeedCarried:
    case kFlowerHeadModeCarried:
      SourceBackInCube(part->foodSource);
      break;
    default:
      break;
  }
}

// The colour displacement the head points at: a read stream (or its stub) that finds its node allocates a cleared one
// and reads it; any other stream writes the one it has, when it has one.
void SerialiseColourDisp(serialise::serialiseStream_s* stream, Ptr<bif::bifColourDisp_s>* field) {
  constexpr uint32_t kNodeColourDisp = 0xFFFF80EAu;  // -32534 as the original passes it
  const uint32_t type = stream->streamType;
  bif::bifColourDisp_s* disp = nullptr;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeColourDisp, "colourDisp", 1u);
    if (node == nullptr) {
      return;
    }
    disp = static_cast<bif::bifColourDisp_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(bif::bifColourDisp_s))));
    gl::glMemClear1(disp, 0, static_cast<uint32_t>(sizeof(bif::bifColourDisp_s)));
    serialise::serialiseStreamReadBeginStructureX2(stream, node, disp, "colourDisp", kNodeColourDisp);
    *field = disp;
  } else {
    disp = field->get();
    if (disp == nullptr) {
      return;
    }
    serialise::serialiseStreamWriteBeginStructureX(stream, disp, "colourDisp", kNodeColourDisp, 1u);
  }
  bif::bifColourDisp_Serialise(stream, disp);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// A member structure between a begin (its address registered) and an end through its own serialiser; a failed begin or
// end fails it.
template <typename T>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  serialise::RWStructure(stream, member, name, nodeType, 1, serialise);
}

// The animal stats of an eater, read through its team data juice as the original does. An eater is a pinata actor, not
// a pinata avatar, so produce::StatsOf (which reads the pinata avatar part's juice) does not apply to it.
const stats::statsActorAnimal_s* EaterStats(avatarInst_s* eater) {
  return stats::StatsAs<stats::statsActorAnimal_s>(JuiceOf(eater)->statsUnit->common.get());
}

int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataFlowerHead_meInstConstruct(avatar_support::AsAvatar(inst), params, fromStream));
}

void TickSlot(avatarInst_s* head) {
  entityAvatarPinataFlowerHead_meInstTick(head);
}

}  // namespace

// meGetSize (the flower head's)(sizeInfo): a flower head's instance and parameter sizes (4712 and 872 bytes on the
// guest).
void entityAvatarPinataFlowerHead_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataFlowerHeadInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataFlowerHeadParams_s>();
}
DETIP_NATIVE(sub_8233DC80, entityAvatarPinataFlowerHead_meGetSize);

// entityAvatarPinataFlowerHeadClassFuncGet(): the flower head's function table, the pinata avatar's with its own slots
// over it (size, constructor, destructor, draw, message, tick and the create net sync set).
obj::objFunc_s* entityAvatarPinataFlowerHeadClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataFlowerHeadInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarClassFuncInit(table.funcs);
    obj::objFunc_s& objFuncs = table.funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataFlowerHead_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataFlowerHead_meInstDestruct>;
    table.funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataFlowerHead_meInstMessage>;
    table.funcs->avatar.tickX = TickSlot;
    avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataFlowerHeadNetSyncPackCreate, _entityAvatarPinataFlowerHeadNetSyncUnpackCreate, _entityAvatarPinataFlowerHeadNetSyncGetCreateSize, _entityAvatarPinataFlowerHeadNetSyncGetCreateParamsSize, _entityAvatarPinataFlowerHeadNetSyncCreateExecute);
  });
}
DETIP_NATIVE(sub_8233DC98, entityAvatarPinataFlowerHeadClassFuncGet);

// meInstDestruct (the flower head's)(head): its colour displacement, food source, eat state and pending patch up let go.
void entityAvatarPinataFlowerHead_meInstDestruct(avatarInst_s* head) {
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  if (part->colourDisp.get() != nullptr) {
    gl::glMemFree(part->colourDisp);
    part->colourDisp = nullptr;
  }
  if (part->foodSource.get() != nullptr) {
    scene::scenePinataFoodSourceRemove(part->foodSource);
    part->foodSource = nullptr;
  }
  support::supportPinataAvatarEatRelease(&part->eatData);
  Ptr<game::gameIdPatchupTask_s>* patchup = &part->squashEffect.patchupTask;
  if (patchup->get() != nullptr) {
    game::gameIdPatchupCancelTask(*patchup);
    *patchup = nullptr;
  }
}
DETIP_NATIVE(sub_8233DEE8, entityAvatarPinataFlowerHead_meInstDestruct);

// _entityAvatarPinataFlowerHeadUnSquash(head): the flower head stands up again: its mode back, its squash over, its
// deflect surface mask 4 and its abilities on. (The original passes no avatar to the squash's set mode.)
void _entityAvatarPinataFlowerHeadUnSquash(avatarInst_s* head) {
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  part->mode = part->prevMode;
  support::supportPinataAvatarSquash_meSetMode(nullptr, &part->squashEffect, 1);
  head->_deflect.surfaceMask = 4;
  meSetHeadAbilities(head, 1, 1);
}
DETIP_NATIVE(sub_8233F410, _entityAvatarPinataFlowerHeadUnSquash);

// entityAvatarPinataFlowerHeadCreateFoodSource(head, scene): the flower head becomes one of the scene's food sources
// (kind 7); one it is already is put back in its partition cube.
void entityAvatarPinataFlowerHeadCreateFoodSource(avatarInst_s* head, app::appScene_s* scene) {
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  scene::scenePinataFoodSource_s* source = part->foodSource;
  if (source == nullptr) {
    part->foodSource = scene::scenePinataFoodSourceInsert(FoodSources(scene), head, head, nullptr, kFoodSourceKind, 1);
    return;
  }
  if (SourceInCube(source)) {
    return;
  }
  SourceBackInCube(source);
}
DETIP_NATIVE(sub_8233F6A8, entityAvatarPinataFlowerHeadCreateFoodSource);

// meSetHeadAbilities(head, on, extra): the flower head's abilities switched with on; ability 2 with on or extra.
void meSetHeadAbilities(avatarInst_s* head, uint32_t on, uint32_t extra) {
  for (const uint32_t ability : {3u, 4u, 10u, 9u, 5u, 6u, 64u, 65u}) {
    support::supportPinataMsg_Send_AbilityModify(head, ability, on);
  }
  support::supportPinataMsg_Send_AbilityModify(head, 2, (on != 0 || extra != 0) ? 1u : 0u);
}
DETIP_NATIVE(sub_8233F850, meSetHeadAbilities);

// entityAvatarPinataFlowerHead_meAttract(head, avatar) (name proposed; the head's eaten callback): on the host, a pinata
// (class 5) the head attracts (its juice stats' kinds have the head's kind bit; one of tag class 0 or 2 only while its
// body may be hurt): kind 128 sets its mind's +156 to 1067, kind 256 makes it a resident (one of tag class 0 only
// without its body's +2936). (Without juice stats the original reads the kinds from guest address 2052; a native
// animal has its stats.)
void entityAvatarPinataFlowerHead_meAttract(avatarInst_s* head, avatarInst_s* avatar) {
  constexpr int32_t kDefIdPinataAnimal = 5;
  constexpr int32_t kTagClassAnimal = 0;
  if (IsClient() || obj::objInstIsDerivedFrom(avatar_support::AsObj(avatar), kDefIdPinataAnimal) == 0) {
    return;
  }
  const int32_t variant = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (variant == 0 || variant == 2) {
    const uint8_t* wantResident = entityActorGetWantResident(avatar);
    if (wantResident != nullptr && *wantResident == 0) {
      return;
    }
  }
  // The kinds of flower head the pinata is drawn to: an animal's are the bits of its eat record's first word (the
  // beta's treatToadstoolAsPoisonous); a helper's record holds zero there (the end of its intro cue's name). The
  // record is the eater's team data juice's (guest +0x78, its stats unit at +0x30).
  const uint32_t kind = FlowerHeadOf(head)->specialAbility;
  const uint32_t kinds = variant == kTagClassAnimal ? static_cast<uint32_t>(EaterStats(avatar)->eat.treatToadstoolAsPoisonous) : 0u;
  if ((kinds & kind) == 0) {
    return;
  }
  if (static_cast<int32_t>(kind) == 128) {
    entity::entityStrategyPinataAnimalSetPriorityNextStrategy(avatar, 1067);
  } else if (static_cast<int32_t>(kind) == 256) {
    if (variant != 0 || reinterpret_cast<const entity::entityBodyPinataAnimalInst_s*>(actor::actorInstGetBody(avatar))->isWildcard == 0) {
      support::supportPinataMsg_Send_SetResident(avatar, 0, 1);
    }
  }
}
DETIP_NATIVE(sub_8233F748, entityAvatarPinataFlowerHead_meAttract);

// entityAvatarPinataFlowerHead_meInstConstruct(head, params, fromNet): mature, with the produce juice calls; one made
// here starts with special ability 1, its modes, timer and food source cleared and no occupancy, and a head of tag 1628
// to 1640 but 1632, 1633, 1635, 1636 and 1638 has its juice's basic value negated; every head gets its squash effect
// and its harvest's wobble asset from the params. Returns 1.
uint32_t entityAvatarPinataFlowerHead_meInstConstruct(avatarInst_s* head, const obj::objParams_s* params, int32_t fromNet) {
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  const entityAvatarPinataFlowerHeadParams_s* own = FlowerHeadParamsOf(params);
  head->_pinata.isMature = 1;
  pinataavatar::pinataavatarInstSetMature(head, 1);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(head);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetPlaceHere(juice, vegetable::ReturnOne);
    pinatajuice::pinatajuiceInstSetOnSetXZ(juice, support::supportPinataAvatarPosRePosOnDiggSurfByVolume);
  }
  if (fromNet == 0) {
    part->specialAbility = 1;
    part->mode = 0;
    part->prevMode = 0;
    part->wantedMode = 0;
    part->timer = 0.0f;
    part->fireOffParticleEffect = 0;
    part->foodSource = nullptr;
    avatar_support::PinataAvatarOf(head)->canHaveAStarOccupancy = 0;
    pinataavatar::pinataavatarSetYOffset(head);
    switch (static_cast<uint32_t>(head->_pinata.tag) - 1628u) {
      case 0:
      case 1:
      case 2:
      case 3:
      case 6:
      case 9:
      case 11:
      case 12: {
        pinatajuice::pinatajuiceInst_s* value = JuiceOf(head);
        const float basic = static_cast<float>(value->basicValue);
        const float negated = basic * kNegate;
        pinatajuice::pinatajuiceSetBasicValue(value, ml::fpu::ConvertToInt32TowardZero(negated));
        break;
      }
      default:
        break;
    }
  }
  support::supportPinataAvatarSquashInitSquashEffect(head, &part->squashEffect, own->squashAsset);
  libcmt::strncpy_s(part->harvestData.wobbleAsset, kFlowerHeadAssetTextSize, own->wobbleAsset, kFlowerHeadAssetTextSize - 1);
  return 1;
}
DETIP_NATIVE(sub_8233DD70, entityAvatarPinataFlowerHead_meInstConstruct);

// meInstTick (the flower head's)(head): its particle countdown run down; falling (mode 1) it drops (gravity -70, its
// stats' bounce) and lands in mode 2; at rest (3) its timer runs out into mode 4 (sending its health change); squashed
// (5) it unsquashes once the squash is done; eaten (6) and harvested (8) run those ticks. Then it ticks as a pinata
// avatar. (Without stats the original reads the bounce from guest address 900; a native head has its stats.)
void entityAvatarPinataFlowerHead_meInstTick(avatarInst_s* head) {
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  const stats::statsAvatarFlowerHead_s* stats = StatsOf<stats::statsAvatarFlowerHead_s>(head);
  if (part->fireOffParticleEffect != 0) {
    --part->fireOffParticleEffect;
  }
  switch (part->mode) {
    case kFlowerHeadModeLying:
      if (support::supportPinataAvatarTickFall(head, head->_timer.secs, kFallGravity, kFallPitch, &part->peakHeight, &part->peakPitch, &part->peakRoll, stats->damping, 0.0f, nullptr, kFallMayBounce, kFallKeepInGarden, kFallKeepOnSurface) == 2) {
        entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModeFalling);
      }
      break;
    case kFlowerHeadModeResting: {
      if (!IsRunning(part->timer)) {
        break;
      }
      const float left = part->timer - head->_timer.secs;
      const float kept = std::max(left, 0.0f);
      part->timer = kept;
      if (kept == 0.0f) {
        entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModeExploded);
        pinataavatar::pinataavatarNetSyncSendHealthChange(head, 0);
      }
      break;
    }
    case kFlowerHeadModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(head, &part->squashEffect) != 0) {
        _entityAvatarPinataFlowerHeadUnSquash(head);
      }
      break;
    case kFlowerHeadModeEaten:
      support::supportPinataAvatarEatTick(head, &part->eatData, part->foodSource);
      break;
    case kFlowerHeadModeHarvested:
      support::supportPinataAvatarHarvestTick(head, &part->harvestData);
      break;
    default:
      break;
  }
  pinataavatar::pinataavatarInstTick(head);
}
DETIP_NATIVE(sub_8233DF68, entityAvatarPinataFlowerHead_meInstTick);

// entityAvatarPinataFlowerHead_meHandleSetOwnerMsg(head, msg): no owner (kind 0) sets mode 3 when the head's juice is
// of kind 12 or 15. An owner of kind 1, 11, 12 or 15 takes the head into its owned mode (10) unless it is there: what
// its mode set up is undone, then it is unavailable with its abilities off.
void entityAvatarPinataFlowerHead_meHandleSetOwnerMsg(avatarInst_s* head, obj::objMsg_s* msg) {
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  const uint32_t owner = reinterpret_cast<const WordMsg*>(msg)->value;
  if (owner == 0) {
    const int32_t kind = JuiceOf(head)->owner;
    if (kind == 12 || kind == 15) {
      entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModeResting);
    }
    return;
  }
  if (!IsOwnerKind(owner)) {
    return;
  }
  const int32_t mode = part->mode;
  if (mode == kFlowerHeadModeOwned) {
    return;
  }
  LeaveMode(head, mode);
  part->mode = kFlowerHeadModeOwned;
  support::supportPinataAvatarSetupAvailability(head, 0);
  meSetHeadAbilities(head, 0, 0);
}
DETIP_NATIVE(sub_8233F468, entityAvatarPinataFlowerHead_meHandleSetOwnerMsg);

// entityAvatarPinataFlowerHeadInst_Serialise(stream, head): mode, prevMode, wantedMode, peakHeight, peakPitch,
// peakRoll, timer, fireOffParticleEffect, colourDisp, foodSource, eatData, squashEffect, harvestData,
// shouldNotifyAnimalsOnRest and specialAbility.
int32_t entityAvatarPinataFlowerHeadInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* head) {
  using namespace serialise;
  constexpr uint32_t kNodeEatData = 0xFFFFB3F9u;       // -19463
  constexpr uint32_t kNodeSquashEffect = 0xFFFFB400u;  // -19456
  constexpr uint32_t kNodeHarvest = 0xFFFFB3FCu;       // -19460
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  scene::scenePinataFoodSourceWorkspace_s* sources = FoodSources(head->scene);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataFlowerHeadInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWIntLeaveSuccess(stream, &part->prevMode, "prevMode");
  RWIntLeaveSuccess(stream, &part->wantedMode, "wantedMode");
  RWFloat(stream, &part->peakHeight, "peakHeight");
  RWFloat(stream, &part->peakPitch, "peakPitch");
  RWFloat(stream, &part->peakRoll, "peakRoll");
  RWFloat(stream, &part->timer, "timer");
  RWInt(stream, &part->fireOffParticleEffect, "fireOffParticleEffect");
  SerialiseColourDisp(stream, &part->colourDisp);
  food_serialise::SerialiseFoodSource(stream, &part->foodSource, sources, "foodSource");
  SerialiseMember(stream, &part->eatData, "eatData", kNodeEatData, support::supportPinataAvatarEatData_Serialise);
  SerialiseMember(stream, &part->squashEffect, "squashEffect", kNodeSquashEffect, support::supportPinataAvatarSquashScaleEffect_Serialise);
  SerialiseMember(stream, &part->harvestData, "harvestData", kNodeHarvest, support::supportPinataAvatarHarvest_Serialise);
  RWBool(stream, &part->shouldNotifyAnimalsOnRest, "shouldNotifyAnimalsOnRest");
  RWIntLeaveSuccess(stream, &part->specialAbility, "specialAbility");
  return 1;
}
DETIP_NATIVE(sub_8233F910, entityAvatarPinataFlowerHeadInst_Serialise);

// entityAvatarPinataFlowerHeadSetMode(head, mode): the head changes mode (nothing when it is in it already). What the
// old mode set up is undone (LeaveMode), then the new one starts; most end by switching the head's abilities.
//   0 abilities on.                    1 lying: off its cube, abilities off but ability 2.
//   2 falling: landed once its fall speed is below what gravity adds this frame (then mode 3, and the host sends the
//     landing unless the juice's landing bit 0 is set), else back to lying (1) and its x and z speed cleared when bit
//     1 is set; either way both bits are cleared and callout 70 runs. No abilities set.
//   3 at rest: still, and the animals told once if it was waiting to (the juice's creation time given the garden's
//     played seconds).
//   4 exploded: off its cube, its bif blown apart.   5 squashed: unsquashed once the squash is done, else abilities off.
//   6 eaten: its eat set up with meAttract.          7 off its cube.   8 and 10: unavailable.
//   9 off its cube, abilities on.      11 off its cube, ability 2 only.
// (The original returns what its last call leaves in r3; no caller reads it.)
void entityAvatarPinataFlowerHeadSetMode(avatarInst_s* head, int32_t mode) {
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  pinataavatar::pinataavatarInst_s* pinata = avatar_support::PinataAvatarOf(head);
  const int32_t old = part->mode;
  if (old == mode) {
    return;
  }
  LeaveMode(head, old);
  part->mode = mode;

  uint32_t on = 1;
  uint32_t extra = 1;
  switch (mode) {
    case kFlowerHeadModeAbilitiesOn:
      break;
    case kFlowerHeadModeLying:
      if (SourceInCube(part->foodSource)) {
        SourceOffCube(part->foodSource);
      }
      on = 0;
      break;
    case kFlowerHeadModeFalling: {
      const float step = head->_timer.secs;
      const float fall = pinata->velocity.y;
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(head);
      if (std::fabs(fall) < std::fabs(step * kFallGravity)) {
        support::supportPinataAvatarPosRePosOnDiggSurfByVolume(head, nullptr, nullptr);
        entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModeResting);
        if (IsHosting() && (JuiceLandingFlags(juice) & 1u) == 0) {
          support::supportPinataAvatarNetSyncSendForcePositionAndLand(head, &head->position, 1);
        }
        JuiceLandingFlags(juice) = JuiceLandingFlags(juice) & 0xFFFFFFFCu;
      } else {
        entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModeLying);
        if ((JuiceLandingFlags(juice) & 2u) != 0) {
          pinata->velocity.x = 0.0f;
          pinata->velocity.z = 0.0f;
        }
      }
      avatar::avatarCalloutExec(&head->_callout, kCalloutFell, nullptr, nullptr, head, head);
      return;
    }
    case kFlowerHeadModeResting:
      pinata->velocity.x = 0.0f;
      pinata->velocity.y = 0.0f;
      pinata->velocity.z = 0.0f;
      if (part->shouldNotifyAnimalsOnRest != 0) {
        support::supportPinataAvatarSendAvatarDroppedToNearestAnimal(head);
        pinatajuice::pinatajuiceInst_s* juice = JuiceOf(head);
        app::appScene_s* scene = head->scene;
        if (juice != nullptr && scene != nullptr) {
          garden::gardenMain_s* garden = scene->game->garden;
          juice->creationPlayedTime = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
        }
        part->shouldNotifyAnimalsOnRest = 0;
      }
      break;
    case kFlowerHeadModeExploded:
      SourceOffCube(part->foodSource);
      support::supportPinataBifExplodeBifAvatar(head, 1.0f);
      on = 0;
      extra = 0;
      break;
    case kFlowerHeadModeSquashed:
      if (support::supportPinataAvatarSquashUpdateSquashEffect(head, &part->squashEffect) == 0) {
        on = 0;
        extra = 0;
        break;
      }
      _entityAvatarPinataFlowerHeadUnSquash(head);
      break;
    case kFlowerHeadModeEaten: {
      scene::scenePinataFoodSource_s* source = part->foodSource;
      part->eatData.timer = 0.0f;
      part->eatData.variable = entityAvatarPinataFlowerHead_meAttract;
      part->eatData.health = 1.0f;
      support::supportPinataAvatarEat_meSetMode(head, &part->eatData, source, 1);
      support::supportPinataAvatarSetupAvailability(head, 0);
      on = 0;
      extra = 0;
      break;
    }
    case kFlowerHeadModePickedUp:
      if (part->foodSource.get() != nullptr) {
        SourceOffCube(part->foodSource);
      }
      on = 0;
      extra = 0;
      break;
    case kFlowerHeadModeHarvested:
    case kFlowerHeadModeOwned:
      support::supportPinataAvatarSetupAvailability(head, 0);
      on = 0;
      extra = 0;
      break;
    case kFlowerHeadModeWeedCarried:
      SourceOffCube(part->foodSource);
      break;
    case kFlowerHeadModeCarried:
      SourceOffCube(part->foodSource);
      on = 0;
      break;
    default:
      on = 0;
      extra = 0;
      break;
  }
  meSetHeadAbilities(head, on, extra);
}
DETIP_NATIVE(sub_8233EF68, entityAvatarPinataFlowerHeadSetMode);

// meInstMessage (the flower head's)(head, msg): a head being eaten (6) or harvested (8) passes every message to its eat
// or harvest handler first. Otherwise: hit (19) while resting it is squashed when its squash is in mode 1; set to a
// scene (44) it becomes a food source, takes its wanted mode on the host and runs callout 106 when it fires off
// particles, and settles on the surface unless carried or lying; detached or removed (160, 316) by its squasher its
// squash ends; picked up (276) it goes to mode 7 (a lying head only on a client); put down (279, not a decoy) it lies (1)
// and will notify the animals when it rests; sellability (286) on the host; a carry (317) of itself takes it into mode
// 11 off its cube, a release (319, 320) back to the mode before; harvested (344) it goes to mode 8; landed (355) it
// stands up; and the queries answer what a flower head is. Returns the pinata avatar handler's answer; for the messages
// it ends itself the original returns what its last call leaves, which no sender reads: the native answers 0 there.
uint32_t entityAvatarPinataFlowerHead_meInstMessage(avatarInst_s* head, obj::objMsg_s* msg) {
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  const int32_t mode = part->mode;
  if (part->mode == kFlowerHeadModeEaten) {
    support::supportPinataAvatarEatMessageHandler(head, &part->eatData, part->foodSource, msg);
    return pinataavatar::_pinataavatarMessageHandler(head, msg);
  }
  if (part->mode == kFlowerHeadModeHarvested) {
    support::supportPinataAvatarHarvestMessageHandler(head, &part->harvestData, msg);
    return pinataavatar::_pinataavatarMessageHandler(head, msg);
  }
  switch (msg->id) {
    case kMsgHit: {
      auto* hit = reinterpret_cast<HitMsg*>(msg);
      if (mode == kFlowerHeadModeResting) {
        head->_deflect.surfaceMask = 0;
        if (part->squashEffect.mode == kSquashFromHit) {
          avatarInst_s* squasher = hit->avatar;
          const int32_t now = part->mode;
          part->squashEffect.squashingAvatar = squasher;
          part->prevMode = now;
          entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModeSquashed);
        }
      }
      hit->handled = 1;
      break;
    }
    case kMsgSetScene: {
      const uint32_t answer = pinataavatar::_pinataavatarMessageHandler(head, msg);
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(head);
      entityAvatarPinataFlowerHeadCreateFoodSource(head, head->scene);
      if (juice->owner == 0) {
        if (!IsClient()) {
          entityAvatarPinataFlowerHeadSetMode(head, part->wantedMode);
        }
        if (part->fireOffParticleEffect != 0) {
          avatar::avatarCalloutExec(&head->_callout, kCalloutParticles, nullptr, nullptr, head, head);
        }
      }
      if (juice->pickup.pickedUpBy.id.id != 0 || part->mode == kFlowerHeadModeLying) {
        return answer;
      }
      support::supportPinataAvatarPosRePosOnDiggSurfByVolume(head, nullptr, nullptr);
      return answer;
    }
    case kMsgDetached:
    case kMsgRemoved:
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() == part->squashEffect.squashingAvatar.get()) {
        support::supportPinataAvatarSquash_meSetMode(head, &part->squashEffect, 4);
      }
      break;
    case kMsgSetOwner:
      entityAvatarPinataFlowerHead_meHandleSetOwnerMsg(head, msg);
      break;
    case kMsgEaten:
      entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModeEaten);
      break;
    case kMsgGetFoodSource:
      reinterpret_cast<FoodSourceMsg*>(msg)->source = part->foodSource;
      break;
    case kMsgPickedUp:
      if (mode != kFlowerHeadModeLying || IsClient()) {
        entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModePickedUp);
      }
      break;
    case kMsgPutDown:
      if (support::supportPinataObjIsDecoy(head) == 0) {
        ml::mlVec& speed = avatar_support::PinataAvatarOf(head)->velocity;
        part->shouldNotifyAnimalsOnRest = 1;
        speed = {};
        entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModeLying);
      }
      break;
    case kMsgSellable:
      if (!IsClient()) {
        const uint32_t sellable = reinterpret_cast<const WordMsg*>(msg)->value != 0 ? 0u : 1u;
        support::supportPinataMsg_Send_AbilityModify(head, 9, sellable);
        support::supportPinataMsg_Send_AbilityModify(head, 122, sellable);
        pinataavatar::pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(head, sellable);
      }
      break;
    case kMsgCarried:
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() != head) {
        break;
      }
      part->prevMode = mode;
      if (mode == kFlowerHeadModeCarried) {
        break;
      }
      LeaveMode(head, mode);
      part->mode = kFlowerHeadModeCarried;
      SourceOffCube(part->foodSource);
      meSetHeadAbilities(head, 0, 1);
      break;
    case kMsgReleased:
    case kMsgReleasedB:
      if (reinterpret_cast<const AvatarMsg*>(msg)->avatar.get() == head) {
        entityAvatarPinataFlowerHeadSetMode(head, part->prevMode);
      }
      break;
    case kMsgPlaced:
      if (mode == kFlowerHeadModeLying) {
        return 0;
      }
      support::supportPinataAvatarPosRePosOnDiggSurfByVolume(head, nullptr, nullptr);
      return 0;
    case kMsgHarvested: {
      const auto* harvest = reinterpret_cast<const StartHarvestingMsg*>(msg);
      support::supportPinataAvatarHarvestInit(head, harvest->harvester, &part->harvestData, harvest->kind);
      if (part->mode == kFlowerHeadModeHarvested) {
        break;
      }
      LeaveMode(head, part->mode);
      part->mode = kFlowerHeadModeHarvested;
      support::supportPinataAvatarSetupAvailability(head, 0);
      meSetHeadAbilities(head, 0, 0);
      break;
    }
    case kMsgIsResting:
      if (mode == kFlowerHeadModeResting) {
        reinterpret_cast<WordMsg*>(msg)->value = 1;
      }
      break;
    case kMsgLanded:
      if (mode == kFlowerHeadModeSquashed) {
        _entityAvatarPinataFlowerHeadUnSquash(head);
      } else if (mode == kFlowerHeadModeLying) {
        entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModeResting);
      }
      support::supportPinataAvatarPosRePosOnDiggSurfByVolume(head, nullptr, nullptr);
      return 0;
    case kMsgNetPos:
      support::supportPinataAvatarNetSyncCalcNewPos(head, reinterpret_cast<const PosMsg*>(msg)->pos, mode == kFlowerHeadModeLying ? 1u : 0u);
      return 0;
    case kMsgWiltSoon:
      part->timer = kWiltStep;
      break;
    case kMsgRest:
      entityAvatarPinataFlowerHeadSetMode(head, kFlowerHeadModeResting);
      break;
    case kMsgCanPlace: {
      auto* place = reinterpret_cast<CanBePlacedMsg*>(msg);
      const uint32_t can = support::supportPinataCursorCanBePlaced(head, place->scene, 0);
      place->placed = can;
      place->placedA = can;
      place->placedB = 0;
      if (can == 0) {
        const ds::dsList2_s* ignore = place->ignore;
        ds::dsList2_s* blockers = place->blockers;
        place->blocked = 1;
        pinatajuice::pinatajuiceGetIsIntersectingOtherAvatars(head, place->scene, place->notify, blockers, ignore);
      }
      break;
    }
    case kMsgQueryEdible:
      reinterpret_cast<WordMsg*>(msg)->value = 1;
      break;
    case kMsgQueryKind:
      reinterpret_cast<WordMsg*>(msg)->value = 4;
      break;
    case kMsgWeedCarry:
      if (reinterpret_cast<const WordMsg*>(msg)->value == 0) {
        entityAvatarPinataFlowerHeadSetMode(head, part->prevMode);
        break;
      }
      part->prevMode = mode;
      if (mode == kFlowerHeadModeWeedCarried) {
        break;
      }
      LeaveMode(head, mode);
      part->mode = kFlowerHeadModeWeedCarried;
      SourceOffCube(part->foodSource);
      meSetHeadAbilities(head, 1, 1);
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(head, msg);
}
DETIP_NATIVE(sub_8233E108, entityAvatarPinataFlowerHead_meInstMessage);

// The head's class getter put on the native object factory, and its _Serialise on its node type (native only).
void entityAvatarPinataFlowerHeadInstall() {
  obj::objDefSetClassFuncGet(kDefIdFlowerHead, entityAvatarPinataFlowerHeadClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(10000 + kDefIdFlowerHead), serialise::SerialiseFuncOf<avatarInst_s, entityAvatarPinataFlowerHeadInst_Serialise>);
}

// The head's fields game/bif writes inline (native only; bif_pending.h declares them).
ml::mlVec* entityAvatarPinataFlowerHeadGetSpeed(avatarInst_s* avatar) {
  return &avatar_support::PinataAvatarOf(avatar)->velocity;
}

int32_t* entityAvatarPinataFlowerHeadGetWantedMode(avatarInst_s* avatar) {
  return &FlowerHeadOf(avatar)->wantedMode;
}

float* entityAvatarPinataFlowerHeadGetTimer(avatarInst_s* avatar) {
  return &FlowerHeadOf(avatar)->timer;
}

uint32_t* entityAvatarPinataFlowerHeadGetFireOffParticles(avatarInst_s* avatar) {
  return &FlowerHeadOf(avatar)->fireOffParticleEffect;
}

Ptr<bif::bifColourDisp_s>* entityAvatarPinataFlowerHeadGetColourDisp(avatarInst_s* avatar) {
  return &FlowerHeadOf(avatar)->colourDisp;
}

Ptr<scene::scenePinataFoodSource_s>* entityAvatarPinataFlowerHeadGetFoodSource(avatarInst_s* avatar) {
  return &FlowerHeadOf(avatar)->foodSource;
}

uint32_t* entityAvatarPinataFlowerHeadGetNotifyAnimalsOnRest(avatarInst_s* avatar) {
  return &FlowerHeadOf(avatar)->shouldNotifyAnimalsOnRest;
}

uint32_t* entityAvatarPinataFlowerHeadGetSpecialAbility(avatarInst_s* avatar) {
  return &FlowerHeadOf(avatar)->specialAbility;
}

}  // namespace detip::native::entity
