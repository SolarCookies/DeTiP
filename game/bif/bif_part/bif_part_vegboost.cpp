// bif_part_vegboost, native: the vegetable boost part: an anim that plays while the plant matures, and the boosted
// vegetable name its owner takes when a catalyst reaches it.
//
#include <cstdint>
#include <cstring>

#include "game/asset/asset.h"
#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "game/bif/bif_serialise.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/net/net_sync/net_sync_bif_classes.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/serialise/serialise.h"
#include "game/audio/audio.h"

namespace detip::native::bif {

namespace {

// The vegetable boost's function table (0x83EDCDC0) and whether bifPartVegBoostClassFuncInit has filled it (the byte
// at 0x83EDCE84).
ClassFuncTable<bifPartFunc_s>& VegBoostFuncTable() {
  static ClassFuncTable<bifPartFunc_s> table{New<bifPartFunc_s>(), false};
  return table;
}

// The vegetable boost's constructor, destructor and message handler in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return bifPartVegBoost_meInstConstruct(AsPart<bifPartVegBoostInst_s>(inst), reinterpret_cast<const bifPartVegBoostParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  bifPartVegBoost_meInstDestruct(AsPart<bifPartVegBoostInst_s>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  bifPartVegBoost_meInstMessage(AsBifPart(inst), msg);
  return 0;
}

constexpr uint32_t kMsgGrow = 44;
constexpr uint32_t kMsgCatalyst = 398;
constexpr uint32_t kMsgDone = 434;
constexpr uint32_t kMsgGetBlendMode = 402;
constexpr uint32_t kMsgIsBlocked = 436;  // value: whether the parent blocks it

// The owner's boosted vegetable name: its room (+4324, 50 bytes) and what strncpy_s copies at most.
constexpr uint32_t kBoostNameSize = 50;

constexpr char kEmptyString[] = "";  // 0x820A0E08

// The part done: its anim stopped, once.
void SetDone(bifPartVegBoostInst_s* part) {
  if (part->mode == kVegBoostModeDone) {
    return;
  }
  part->mode = kVegBoostModeDone;
  bifAnimStop(&part->anim);
}

}  // namespace

// bifPartVegBoost_meGetSize(size): the vegetable boost's instance and parameter sizes (320 and 256 bytes on the guest).
void bifPartVegBoost_meGetSize(obj::objSizeInfo_s* size) {
  size->instance = sizeof(bifPartVegBoostInst_s);
  size->parameters = sizeof(bifPartVegBoostParams_s);
}
DETIP_NATIVE(sub_822BBF60, bifPartVegBoost_meGetSize);

// bifPartVegBoostClassFuncGet(): the vegetable boost's function table, filled on the first call.
obj::objFunc_s* bifPartVegBoostClassFuncGet() {
  return ClassFuncGet(VegBoostFuncTable(), bifPartVegBoostClassFuncInit);
}
DETIP_NATIVE(sub_822BBF78, bifPartVegBoostClassFuncGet);

// bifPartVegBoostClassFuncInit(): the part's table with the vegetable boost's slots over it, no tick (nullsub_1), its
// create net sync sets the net module's, as the guest fills them.
void bifPartVegBoostClassFuncInit() {
  bifPartFunc_s* funcs = VegBoostFuncTable().funcs;
  bifPartClassFuncInit(funcs);
  funcs->__objFunc.getSize = bifPartVegBoost_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = Destruct;
  funcs->__objFunc.message = Message;
  funcs->tick = bifPartNullTick;
  net::netSyncBifSetClassCreateNetSync(&funcs->__objFunc, 97, {net::_netSyncBifVegBoostPackCreate, net::_netSyncBifVegBoostUnpackCreate, net::_netSyncBifVegBoostGetCreateSize, net::_netSyncBifVegBoostCreateExecute}, {net::_netSyncBifDOV1VegBoostPackCreate, net::_netSyncBifDOV1VegBoostUnpackCreate, net::_netSyncBifDOV1VegBoostGetCreateSize, net::_netSyncBifDOV2VegBoostCreateExecute}, {net::_netSyncBifDOV2VegBoostPackCreate, net::_netSyncBifDOV2VegBoostUnpackCreate, net::_netSyncBifDOV2VegBoostGetCreateSize, net::_netSyncBifDOV2VegBoostCreateExecute});
}
DETIP_NATIVE(sub_822BBFD8, bifPartVegBoostClassFuncInit);

// bifPartVegBoost_meInstConstruct(part, params, fromStream): a new part takes its mature aid, catalyst mask and anim
// from the params, asks its owner for the anim's blend mode, and starts the anim paused once. Returns 1.
int32_t bifPartVegBoost_meInstConstruct(bifPartVegBoostInst_s* part, const bifPartVegBoostParams_s* params, int32_t fromStream) {
  if (fromStream != 0) {
    return 1;
  }
  avatar::avatarInst_s* owner = part->__bifPart.owner;
  CopyAid(part->matureAnimAid, params->matureAnimAid);
  bifAnim_s& anim = part->anim;
  part->mode = 0;
  part->catalystMask = params->catalystMask;
  anim.mixer = params->anim.mixer;
  anim.animStreamId = params->anim.animStreamId;
  bifAnimSetAnimAid(&anim, params->anim.animationAid, params->anim.animationEventAid);
  CopyName(anim.ownerAvatarName, params->anim.ownerAvatarName);
  CopyName(anim.animAidStem, params->anim.animAidStem);
  const float speed = params->anim.animSpeed;
  if (speed > 0.0f) {
    anim.animCycleDurationScale = speed;
  }
  anim.animCycleDurationVariation = params->anim.animCycleDurationVariation;
  anim.startAnimsOnDemand = params->anim.startAnimsOnDemand;
  anim.useRandomVariation = 1;
  bifMsg_s msg;
  MsgInit(&msg, kMsgGetBlendMode);
  SendObjMessage(owner, &msg);
  anim.blendMode = msg.value.u;
  bifAnimStart(&anim);
  PauseAnimStream(&anim);
  return 1;
}
DETIP_NATIVE(sub_822BC0F0, bifPartVegBoost_meInstConstruct);

// bifPartVegBoost_meInstDestruct(part): its anim stopped.
void bifPartVegBoost_meInstDestruct(bifPartVegBoostInst_s* part) {
  bifAnimStop(&part->anim);
}
DETIP_NATIVE(sub_822BC2E8, bifPartVegBoost_meInstDestruct);

// bifPartVegBoost_meInstMessage(part, msg): growing tells the owner the part is fully grown (once); a catalyst, unless
// the parent blocks it, gives the owner the boosted vegetable's name (the mature anim's name past the owner's shortest
// tag name), marks the catalyst taken and unpauses the anim; a blocked catalyst or the done message stop it. Then the
// part's own messages.
void bifPartVegBoost_meInstMessage(bifPartInst_s* inst, obj::objMsg_s* header) {
  bifPartVegBoostInst_s* part = AsPart<bifPartVegBoostInst_s>(inst);
  const uint32_t id = header->id;
  avatar::avatarInst_s* owner = inst->owner;
  if (id == kMsgGrow) {
    if (part->mode != kVegBoostModeGrowing) {
      const uint32_t fullyGrown = inst->isFullyGrown;
      part->mode = kVegBoostModeGrowing;
      if (fullyGrown == 0) {
        _bifPartInstNotifyOwnerIsFullyGrown(inst);
      }
    }
  } else if (id == kMsgCatalyst) {
    const int32_t mode = part->mode;
    bifPartInst_s* parent = inst->parent;
    bool blocked = mode == kVegBoostModeBoosted || mode == kVegBoostModeDone;
    if (!blocked) {
      bifMsg_s query;
      MsgInit(&query, kMsgIsBlocked);
      query.value.u = 0;
      SendObjMessage(parent, &query);
      blocked = query.value.u != 0;
    }
    if (blocked) {
      SetDone(part);
    } else {
      char* buffer = asset::assetDbGetNameBuffer();
      const char* name = asset::assetDbFindByHash(buffer, part->matureAnimAid) != 0 ? buffer : kEmptyString;
      const char* shortest = support::supportPinataTagGetShortestName(avatar::avatarInstGetTag(owner));
      const char* found = libcmt::strstr(name, shortest);
      libcmt::strncpy_s(entity::BifPlantOf(owner)->vegRipenAnim, kBoostNameSize, found + std::strlen(shortest) + 1, kBoostNameSize - 1);
      bifMsgCatalyst_s* catalyst = AsMsg<bifMsgCatalyst_s>(header);
      catalyst->pass = 0;
      catalyst->mask = 1;
      if (part->mode != kVegBoostModeBoosted) {
        part->mode = kVegBoostModeBoosted;
        bifAnimUnPause(&part->anim);
      }
    }
  } else if (id == kMsgDone) {
    SetDone(part);
  }
  PartMessage(inst, header);
}
DETIP_NATIVE(sub_822BC2F0, bifPartVegBoost_meInstMessage);

// bifPartVegBoostInst_Serialise(stream, part): a vegetable boost (320 bytes): its anim, matureAnimAid,
// matureAnimEventAid, catalystMask and mode (its result not kept). Always 1.
int32_t bifPartVegBoostInst_Serialise(serialise::serialiseStream_s* stream, bifPartVegBoostInst_s* part) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifPartVegBoostInst_s)));
  RWStructure(stream, &part->anim, "anim", kNodeBifAnim, 1, bifAnim_Serialise);
  RWStructure(stream, &part->matureAnimAid, "matureAnimAid", kNodeAssetId, 1, AidSerialise);
  RWStructure(stream, &part->matureAnimEventAid, "matureAnimEventAid", kNodeAssetId, 1, AidSerialise);
  RWInt(stream, &part->catalystMask, "catalystMask");
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  return 1;
}
DETIP_NATIVE(sub_822BC4C0, bifPartVegBoostInst_Serialise);

}  // namespace detip::native::bif
