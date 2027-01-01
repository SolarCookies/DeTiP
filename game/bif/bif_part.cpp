// bif_part, native: the plant part class every part derives from: its function table, parameters and constructor, and
// the growth messages it answers and sends its owner. Also the hand over of the bif classes' getters to the class
// table. Also its serialiser and the two pinata avatar net messages stage 1 keeps here (pinataavatarInstSetMature and
// pinataavatarInstSendPackedValue).

#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"
#include "game/live/live.h"
#include "game/net/net_pack.h"
#include "game/net/net_msg_support.h"
#include "game/obj/obj_id.h"
#include "game/pinatajuice/pinatajuice.h"

namespace detip::native::bif {

namespace {

// The part's function table (0x83EB2710) and whether bifPartClassFuncInit has filled it (the byte at 0x83EB27D4).
ClassFuncTable<bifPartFunc_s>& PartFuncs() {
  static ClassFuncTable<bifPartFunc_s> table{New<bifPartFunc_s>(), false};
  return table;
}

// The part's constructor and message handler in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return bifPart_meInstConstruct(AsBifPart(inst), reinterpret_cast<const bifPartParams_s*>(params), fromStream);
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  bifPartInstMessage(AsBifPart(inst), msg);
  return 0;
}

// A part's message to its owner: id, -1, 1 and the part's growth stage, sent through the owner's class.
void NotifyOwner(bifPartInst_s* part, uint32_t id) {
  bifMsg_s msg;
  const int32_t growthStage = part->growthStage;
  avatar::avatarInst_s* owner = part->owner;
  MsgInit(&msg, id);
  msg.growthStage.i = growthStage;
  msg.pass = 1;
  msg.value.u = 0xFFFFFFFFu;
  SendObjMessage(owner, &msg);
}

}  // namespace

// The empty slots of the part's table. The guest shares other modules' functions for them: nullsub_1 (0x8249E9D0) for
// the tick and the child adds and removes, rex_Null (0x825CE718, returns 0) for the children, and a function that
// returns 0.0 (0x82473720) for the progress.
void bifPartNullTick([[maybe_unused]] bifPartInst_s* part) {}

bifPartInst_s* bifPartNullGetFirstChild([[maybe_unused]] bifPartInst_s* group, [[maybe_unused]] uint32_t list) {
  return nullptr;
}

bifPartInst_s* bifPartNullGetNextChild([[maybe_unused]] bifPartInst_s* group, [[maybe_unused]] bifPartInst_s* child) {
  return nullptr;
}

void bifPartNullAddChild([[maybe_unused]] bifPartInst_s* group, [[maybe_unused]] bifPartInst_s* child, [[maybe_unused]] uint32_t list) {}

void bifPartNullRemoveChild([[maybe_unused]] bifPartInst_s* child) {}

float bifPartNullCalculateProgress([[maybe_unused]] bifPartInst_s* part) {
  return 0.0f;
}

// bifPart_meGetSize(size): a part's instance and parameter sizes (152 and 192 bytes on the guest).
void bifPart_meGetSize(obj::objSizeInfo_s* size) {
  size->instance = sizeof(bifPartInst_s);
  size->parameters = sizeof(bifPartParams_s);
}
DETIP_NATIVE(sub_822BCC08, bifPart_meGetSize);

// bifPartClassFuncGet(): the part's function table, filled on the first call.
obj::objFunc_s* bifPartClassFuncGet() {
  ClassFuncTable<bifPartFunc_s>& table = PartFuncs();
  return ClassFuncGet(table, [&table] { bifPartClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_822BCC20, bifPartClassFuncGet);

// bifPartClassFuncInit(funcs): the part's slots of a class table (the derived parts fill theirs over it): no update,
// destroy or remove net sync, its size, constructor, message handler, state restore and dump, and empty tick, child
// and progress slots.
void bifPartClassFuncInit(bifPartFunc_s* funcs) {
  ClearNetSync(&funcs->__objFunc);
  funcs->__objFunc.getSize = bifPart_meGetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = obj::objNullDestructor;
  funcs->__objFunc.message = Message;
  funcs->tick = bifPartNullTick;
  funcs->getFirstChild = bifPartNullGetFirstChild;
  funcs->getNextChild = bifPartNullGetNextChild;
  funcs->stateRestore = _bifPartInstStateRestore;
  funcs->stateDump = _bifPartInstStateDump;
  funcs->calculateProgress = bifPartNullCalculateProgress;
  funcs->addChild = bifPartNullAddChild;
  funcs->removeChild = bifPartNullRemoveChild;
  ClearCreateNetSync(&funcs->__objFunc);
}
DETIP_NATIVE(sub_822BCC80, bifPartClassFuncInit);

// bifPartParamsInit(params): the object parameters, sized for a part, named "objDefId_bifPart" and tagged, with no
// owner. (On the guest, objParamsInit leaves stack garbage in +0x94 to +0x9F; the native objParamsInit has its own
// account of that.)
void bifPartParamsInit(bifPartParams_s* params) {
  obj::objParamsInit(&params->params);
  params->params.size = static_cast<uint16_t>(sizeof(bifPartParams_s));
  SetParamsNames(&params->params, kDefIdBifPart, kTagBifPart);
  params->owner = nullptr;
}
DETIP_NATIVE(sub_822BCE08, bifPartParamsInit);

// bifPart_meInstConstruct(part, params, fromStream): a new part (not one read from a stream) has no parent and no
// growth, and takes its owner and growth stage from the params; either way its two links are cleared. Returns 1.
int32_t bifPart_meInstConstruct(bifPartInst_s* part, const bifPartParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    part->parent = nullptr;
    part->isFullyGrown = 0;
    part->isStunted = 0;
    part->hasChanged = 0;
    part->owner = params->owner;
    part->progress = 0.0f;
    part->growthStage = params->growthStage;
  }
  part->childLink.prevPtr = nullptr;
  part->childLink.nextPtr = nullptr;
  part->groupLink.prevPtr = nullptr;
  part->groupLink.nextPtr = nullptr;
  return 1;
}
DETIP_NATIVE(sub_822BCE98, bifPart_meInstConstruct);

// bifPartInstMessage(part, msg): whether the part is fully grown or stunted, and the part found by its uid.
void bifPartInstMessage(bifPartInst_s* part, obj::objMsg_s* msg) {
  PartMessage(part, msg);
}
DETIP_NATIVE(sub_822BCEF0, bifPartInstMessage);

// _bifPartInstNotifyOwnerIsFullyGrown(part): the owner told once that the part is fully grown.
void _bifPartInstNotifyOwnerIsFullyGrown(bifPartInst_s* part) {
  if (part->isFullyGrown != 0) {
    return;
  }
  NotifyOwner(part, kMsgPartFullyGrown);
  part->isFullyGrown = 1;
}
DETIP_NATIVE(sub_822BCF40, _bifPartInstNotifyOwnerIsFullyGrown);

// _bifPartInstNotifyOwnerIsStunted(part): the owner told once that the part is stunted.
void _bifPartInstNotifyOwnerIsStunted(bifPartInst_s* part) {
  if (part->isStunted != 0) {
    return;
  }
  NotifyOwner(part, kMsgPartStunted);
  part->isStunted = 1;
}
DETIP_NATIVE(sub_822BCFA8, _bifPartInstNotifyOwnerIsStunted);

// The bif classes' getters handed to the class table (native only, unmarked: the guest's table has them from the
// start). Runs once before the first plant part is made.
void bifClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(kDefIdBifPart, bifPartClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdBifPartGroup, bifPartGroupClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdBifPartGroupBranch, bifPartGroupBranchClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdBifPartGroupBud, bifPartGroupBudClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdBifPartPerchPath, bifPartPerchPathClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdBifPartProdPoint, bifPartProdPointClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdBifPartHead, bifPartHeadClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdBifPartVegBoost, bifPartVegBoostClassFuncGet);
  obj::objDefSetClassFuncGet(kDefIdBifPartVegetable, bifPartVegetableClassFuncGet);
}

// bifPartInst_Serialise(stream, part): a part (152 bytes): parent, owner, uid, growthStage, progress, isFullyGrown,
// isStunted, hasChanged. Always 1.
int32_t bifPartInst_Serialise(serialise::serialiseStream_s* stream, bifPartInst_s* part) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifPartInst_s)));
  RWPointer(stream, &part->parent, "parent");
  RWPointer(stream, &part->owner, "owner");
  RWInt(stream, &part->uid, "uid");
  RWInt(stream, &part->growthStage, "growthStage");
  RWFloat(stream, &part->progress, "progress");
  RWBool(stream, &part->isFullyGrown, "isFullyGrown");
  RWBool(stream, &part->isStunted, "isStunted");
  RWBool(stream, &part->hasChanged, "hasChanged");
  return 1;
}
DETIP_NATIVE(sub_822BD010, bifPartInst_Serialise);

}  // namespace detip::native::bif

namespace detip::native::pinataavatar {

namespace {

constexpr uint32_t kMsgMature = 245;
constexpr uint32_t kMsgPackedValue = 246;
constexpr uint32_t kPackValue = 0x2D0;  // the pinata packs' value pack (0x83DBE370 + 720)
constexpr int8_t kLocalKey = -1;        // objIdIsLocal's answer for this box's key

// Whether the avatar is this box's and of no tag class (the word at +136, which the original tests), the only ones
// whose changes are sent.
bool SendsChanges(const avatar::avatarInst_s* avatar) {
  const obj::gameIdComplete_s& id = avatar->objectInstance._id.complete;
  if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) != kLocalKey) {
    return false;
  }
  return avatar->_pinata.tagClass == 0;
}

// A pinata live message to every box: the avatar's id, then what `pack` writes after it.
template <typename Pack>
void SendToAll(avatar::avatarInst_s* avatar, uint32_t msgId, Pack pack) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  const uint32_t idBits = net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0, 1);
  const uint32_t bits = pack(buffer, idBits) + idBits;
  live::liveSessionSendMessage(0, 2, 0xFFFFFFFFu, 1, msgId, 6, nullptr, buffer, bits);
  platform::online::meLiveMsgsInstReleaseDataBuffer(buffer);
}

}  // namespace

// pinataavatarInstSetMature(avatar, mature): for an avatar of this box, its maturity sent to every box (message 245).
void pinataavatarInstSetMature(avatar::avatarInst_s* avatar, uint32_t mature) {
  if (!SendsChanges(avatar)) {
    return;
  }
  SendToAll(avatar, kMsgMature, [mature](uint8_t* buffer, uint32_t bit) { return net::netPackPinataCompressBoolTo(buffer, mature, bit); });
}
DETIP_NATIVE(sub_825654D8, pinataavatarInstSetMature);

// pinataavatarInstSendPackedValue(avatar, value): for an avatar of this box, its value as a scale code sent to every
// box (message 246).
void pinataavatarInstSendPackedValue(avatar::avatarInst_s* avatar, float value) {
  if (!SendsChanges(avatar)) {
    return;
  }
  SendToAll(avatar, kMsgPackedValue, [value](uint8_t* buffer, uint32_t bit) {
    const uint32_t index = pinatajuice::pinatajuiceScaleToCode(value);
    const net::netPackInst_s* pack = net::netPackPinataGetPack(kPackValue);
    net::netPackInstCompressTo(pack, buffer, &index, 0, bit);
    return pack->sizeInBits;
  });
}
DETIP_NATIVE(sub_825655B8, pinataavatarInstSendPackedValue);

}  // namespace detip::native::pinataavatar

namespace detip::native::bif {

}  // namespace detip::native::bif
