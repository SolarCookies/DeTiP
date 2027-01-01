// net_sync_bif, native: the live bif net sync: a whole plant packed, unpacked and made again, its size, and the
// catalyst and poisoned messages a flora sends the session; also the live vegetable's pack, and what every version of
// the bif net sync shares (stage 1 net_sync_bif_common.h): the workspace, the part classes and a whole bif's parts.

#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/net/net_msg_support.h"
#include "game/net/net_pack.h"
#include "game/net/net_sync/net_sync_bif_classes.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/net/net_sync/net_sync_bif_pending.h"
#include "game/obj/obj.h"
#include "game/obj/obj_netsync/obj_netsync_pending.h"
#include "game/obj/obj_netsync/obj_netsync_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "platform/platform_log.h"

namespace detip::native::net {

namespace {

netSyncBifWorkspace_s g_netSyncBif;

// The live header pack's entries (0x82BBE8A8: the bits of the whole, the part count), and the anim's and the produce
// point generic's (0x82BBFE98 and 0x82BBE978).
constexpr netPackEntry_s kHeaderEntries[] = {U32Entry(0u, 10112u), U32Entry(0u, 127u)};
constexpr netPackEntry_s kAnimEntries[] = {U32Entry(0u, 127u), FloatEntry(6, 0.0f, 1.0f), FloatEntry(16, 0.0f, 2000.0f), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 1u), U32Entry(0u, 1u), FloatEntry(13, 0.0f, 300.0f)};
constexpr netPackEntry_s kProdPointGenericEntries[] = {FloatEntry(12, 0.0f, 2000.0f), FloatEntry(10, 0.0f, 500.0f), FloatEntry(10, 0.0f, 500.0f), IntEntry(0, 15), IntEntry(0, 1), TagEntry()};

// The live part classes' net sync functions (0x820E6458): group branch, bud, head, produce point, boost and vegetable
// from class 92. The guest's boost and vegetable size getter is a constant one the linker shared (stars_SizeOf, 44);
// natively each takes its own create params' size.
uint32_t ValueCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(netSyncBifValueCreateParams_s));
}

constexpr netSyncBifClassFunctions_s kClassFunctions[kBifClassCount] = {
    {nullptr, nullptr, 0},
    {nullptr, nullptr, 0},
    {netSyncBifGroupBranchInit, _netSyncBifGroupBranchGetCreateParamsSize, 1},
    {netSyncBifBudInit, _netSyncBifBudGetCreateParamsSize, 1},
    {netSyncBifHeadInit, _netSyncBifDOV1HeadGetCreateParamsSize, 1},
    {nullptr, nullptr, 0},
    {netSyncBifProdPointInit, _netSyncBifProdPointGetCreateParamsSize, 1},
    {netSyncBifVegBoostInit, ValueCreateParamsSize, 1},
    {netSyncBifVegetableInit, ValueCreateParamsSize, 1},
};

const netSyncBifVersion_s& Version() {
  static const netSyncBifVersion_s version = {&g_netSyncBif.header, 1, &netPackCommonGetWorkspace()->objWithSizeAndObjDefIdNoId, 1, obj::kSetCreate, kClassFunctions};
  return version;
}

// The catalyst message's packs, in the pinata packs.
constexpr uint32_t kCatalystMaskPack = 0x220;
constexpr uint32_t kGrowthStagePack = 0x230;

// The messages, and the object message the poisoned message turns into for the avatar (431), with the poisoner.
constexpr uint32_t kMsgCatalyst = 162;
constexpr uint32_t kMsgPoisoned = 169;
constexpr uint32_t kMsgPoisonedBy = 431;

constexpr int32_t kTagClassPlant = 5;

struct PoisonedByMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> poisoner;
};

// The bif's parts, in a new list of their nodes.
class PartList {
 public:
  explicit PartList(bif::bifPartInst_s* trunk) : list_(ds::dsListAllocX(static_cast<int32_t>(sizeof(Ptr<bif::bifPartInst_s>)), 4)) {
    support::meSupportPinataBifPartGetListOfNodesRecursive(trunk, &list_);
  }
  ~PartList() { gl::glMemFree(list_.get()); }
  PartList(const PartList&) = delete;
  PartList& operator=(const PartList&) = delete;
  uint32_t size() const { return list_->listSize; }
  Ptr<bif::bifPartInst_s>* begin() const { return reinterpret_cast<Ptr<bif::bifPartInst_s>*>(list_->base.get()); }
  Ptr<bif::bifPartInst_s>* end() const { return reinterpret_cast<Ptr<bif::bifPartInst_s>*>(list_->top.get()); }

 private:
  Ptr<ds::dsList_s> list_;
};

// Where a bif's parts start in its create params: after the count, at a part's alignment.
constexpr size_t kFirstPartOffset = (sizeof(uint32_t) + alignof(netSyncBifPartCreateParams_s) - 1) / alignof(netSyncBifPartCreateParams_s) * alignof(netSyncBifPartCreateParams_s);

const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* avatar) {
  return &reinterpret_cast<const obj::objInst_s*>(avatar)->_id.complete;
}

}  // namespace

netSyncBifWorkspace_s* netSyncBifGetWorkspace() {
  return &g_netSyncBif;
}

const netSyncBifClassFunctions_s* netSyncBifGetClassFunctions() {
  return kClassFunctions;
}

void netSyncBifSetClassCreateNetSync(obj::objFunc_s* funcs, int32_t tag, const netSyncBifCreateFunctions_s& live, const netSyncBifCreateFunctions_s& dov1, const netSyncBifCreateFunctions_s& dov2) {
  const uint32_t index = static_cast<uint32_t>(tag - kFirstBifClass);
  const struct {
    uint32_t set;
    const netSyncBifCreateFunctions_s* functions;
    const netSyncBifClassFunctions_s* classes;
  } versions[] = {
      {obj::kSetCreate, &live, netSyncBifGetClassFunctions()},
      {obj::kSetDOV1CreateSlave, &dov1, netSyncDOV1BifGetClassFunctions()},
      {obj::kSetDOV2Create, &dov2, netSyncDOV2BifGetClassFunctions()},
  };
  for (const auto& version : versions) {
    obj::objNetSyncFunctionSet_s& set = funcs->netsync[version.set];
    set.netSyncPackGeneric = version.functions->pack;
    set.netSyncUnpackGeneric = version.functions->unpack;
    set.netSyncGetGenericSize = version.functions->size;
    set.netSyncGetGenericParamsSize = index < kBifClassCount ? version.classes[index].getCreateParamsSize : nullptr;
    set.netSyncGenericExecute = version.functions->execute;
  }
}

uint32_t& netSyncBifParamsCount(entity::plant::plantBifParams_s* params) {
  return *reinterpret_cast<uint32_t*>(params);
}

uint8_t* netSyncBifParamsFirstPart(entity::plant::plantBifParams_s* params) {
  return reinterpret_cast<uint8_t*>(params) + kFirstPartOffset;
}

// netSyncBifInit and the version 2 init, after their header packs: each part class's net sync init.
void netSyncBifCommonInitClasses(const netSyncBifClassFunctions_s* classes) {
  for (uint32_t i = 0; i < kBifClassCount; ++i) {
    if (classes[i].init != nullptr) {
      classes[i].init();
    }
  }
}

// netSyncBifPack and its copies: the bif obj's parts written at *offset, the header first, which moves past them: per
// part its size in bits and its definition id, then its object net sync generic pack.
void netSyncBifCommonPack(const netSyncBifVersion_s& version, avatar::avatarInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  bif::bifPartInst_s* trunk = support::supportPinataMsg_Send_GetBifTrunk(obj);
  const PartList parts(trunk);
  const uint32_t start = *offset;
  *offset = start + version.header->sizeInBits;
  const uint32_t count = parts.size();
  uint32_t value = 0;
  for (Ptr<bif::bifPartInst_s>* node = parts.begin(); node < parts.end(); ++node) {
    const uint32_t partStart = *offset;
    bif::bifPartInst_s* part = *node;
    *offset = partStart + version.partPack->sizeInBits;
    obj::objNetSyncCallGenericPack(version.set, &part->inst, part->inst.defId, buffer, offset);
    value = *offset - partStart;
    netPackInstCompressTo(version.partPack, buffer, &value, 0u, partStart);
    value = part->inst.defId;
    netPackInstCompressTo(version.partPack, buffer, &value, version.defIdIndex, partStart);
  }
  value = *offset - start;
  netPackInstCompressTo(version.header, buffer, &value, 0u, start);
  netPackInstCompressTo(version.header, buffer, &count, version.countIndex, start);
}

// The header read: the part count into params, the whole's bits into a local the original never uses. The offset moves
// past the header. Returns where the first part's create params go.
uint8_t* netSyncBifCommonUnpackHeader(const netSyncBifVersion_s& version, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  const uint32_t start = *offset;
  uint32_t bits = 0;
  netPackInstCompressFrom(version.header, buffer, &bits, 0u, start);
  netPackInstCompressFrom(version.header, buffer, &netSyncBifParamsCount(params), version.countIndex, start);
  *offset += version.header->sizeInBits;
  return netSyncBifParamsFirstPart(params);
}

// After the parts' create params: their total size, with the count's, stored where the guest stores it: at +12 of the
// bif's create params, the first part's version number word.
void netSyncBifCommonUnpackTotal(entity::plant::plantBifParams_s* params) {
  uint32_t total = static_cast<uint32_t>(kFirstPartOffset);
  uint8_t* cursor = netSyncBifParamsFirstPart(params);
  for (uint32_t i = netSyncBifParamsCount(params); i != 0; --i) {
    const uint32_t size = reinterpret_cast<obj::objNetSyncCreateParams_s*>(cursor)->size;
    total += size;
    cursor += size;
  }
  reinterpret_cast<obj::objNetSyncCreateParams_s*>(netSyncBifParamsFirstPart(params))->versionNumber = total;
}

// netSyncBifExecute and its copies: each part of the bif obj made from its create params, in the order of the pack, by
// its class's create execute of the version's set. Natively the parts end where the params do not go with the plant: past
// the count sent, or at a part of another class (a crate a photo brought may hold anything).
void netSyncBifCommonExecute(const netSyncBifVersion_s& version, avatar::avatarInst_s* obj, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams) {
  bif::bifPartInst_s* trunk = support::supportPinataMsg_Send_GetBifTrunk(obj);
  const PartList parts(trunk);
  uint8_t* cursor = netSyncBifParamsFirstPart(params);
  uint32_t left = netSyncBifParamsCount(params);
  for (Ptr<bif::bifPartInst_s>* node = parts.begin(); node < parts.end(); ++node, --left) {
    netSyncBifPartCreateParams_s* partParams = reinterpret_cast<netSyncBifPartCreateParams_s*>(cursor);
    if (left == 0 || partParams->generic.defId != (*node)->inst.defId) {
      platform::LogWarn("net: a plant's message does not go with its parts; the rest stay as they were made");
      return;
    }
    if (createForParams != 0) {
      partParams->generic.properties |= kCreateForParamsOnly;
    }
    partParams->scene = scene;
    const obj::objFunc_s* functions = obj::objDefGetFuncPtr(static_cast<int32_t>(partParams->generic.defId));
    bif::bifPartInst_s* part = *node;
    functions->netsync[version.set].netSyncGenericExecute(&part->inst, &partParams->generic);
    cursor += partParams->generic.size;
  }
}

// netSyncBifGetSizeInBits and its copies: the bits the pack of the bif with trunk takes: the header, and for each part
// whose class can pack, the part pack and the part's message.
uint32_t netSyncBifCommonGetSizeInBits(const netSyncBifVersion_s& version, bif::bifPartInst_s* trunk, uint32_t bits) {
  const PartList parts(trunk);
  for (Ptr<bif::bifPartInst_s>* node = parts.begin(); node < parts.end(); ++node) {
    bif::bifPartInst_s* part = *node;
    if (version.classes[part->inst.tag - kFirstBifClass].canPack == 0) {
      continue;
    }
    uint32_t size = 0;
    obj::objNetSyncGetUpdateSize(version.set, &part->inst, part->inst.defId, &size);
    bits = version.partPack->sizeInBits + size + bits;
  }
  return bits;
}

// _netSyncBifVegetableGetCreateSize(obj) (name proposed; bifPartVegetable's class init sets it): the bits of the live
// vegetable's create pack.
uint32_t _netSyncBifVegetableGetCreateSize([[maybe_unused]] const obj::objInst_s* obj) {
  return g_netSyncBif.vegetable.sizeInBits;
}
DETIP_NATIVE(sub_824FEB88, _netSyncBifVegetableGetCreateSize);

// _netSyncBifVegetablePackCreate(obj, buffer, offset) (name proposed): the vegetable's mode written at *offset, which
// moves past it.
void _netSyncBifVegetablePackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifPackOne(&g_netSyncBif.vegetable, &reinterpret_cast<bif::bifPartVegetableInst_s*>(obj)->mode, buffer, offset);
}
DETIP_NATIVE(sub_824FEB98, _netSyncBifVegetablePackCreate);

// _netSyncBifVegetableUnpackCreate(obj, params, buffer, offset) (name proposed): the vegetable's mode read into its
// create params.
void _netSyncBifVegetableUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifUnpackOne(&g_netSyncBif.vegetable, &reinterpret_cast<netSyncBifValueCreateParams_s*>(params)->value, buffer, offset);
}
DETIP_NATIVE(sub_824FEBF8, _netSyncBifVegetableUnpackCreate);

// netSyncBifInit(): the header pack, every bif part class's net sync, then the anim and produce point generic packs.
void netSyncBifInit() {
  netPackInstInit(&g_netSyncBif.header, kHeaderEntries);
  netSyncBifCommonInitClasses(kClassFunctions);
  netPackInstInit(&g_netSyncBif.anim, kAnimEntries);
  netPackInstInit(&g_netSyncBif.prodPointGeneric, kProdPointGenericEntries);
}
DETIP_NATIVE(sub_824FEC60, netSyncBifInit);

// netSyncBifPack(obj, buffer, offset): the bif written at *offset, which moves past it.
void netSyncBifPack(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset) {
  netSyncBifCommonPack(Version(), avatar, buffer, offset);
}
DETIP_NATIVE(sub_824FED70, netSyncBifPack);

// netSyncBifUnpack(obj, params, buffer, offset): the bif read into params: the part count, then each part's create
// params (objNetSyncUnpackCreateNoIdParams, given the properties word of the first part's place as it is then, as the
// original reads it), one after the other, and their total size.
void netSyncBifUnpack([[maybe_unused]] obj::objInst_s* obj, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  uint8_t* cursor = netSyncBifCommonUnpackHeader(Version(), params, buffer, offset);
  const obj::objNetSyncCreateParams_s* first = reinterpret_cast<const obj::objNetSyncCreateParams_s*>(netSyncBifParamsFirstPart(params));
  for (uint32_t i = 0; i < netSyncBifParamsCount(params); ++i) {
    obj::objNetSyncCreateParams_s* part = reinterpret_cast<obj::objNetSyncCreateParams_s*>(cursor);
    obj::objNetSyncUnpackCreateNoIdParams(buffer, offset, first->objParamsAidHash, part);
    cursor += part->size;
  }
  netSyncBifCommonUnpackTotal(params);
}
DETIP_NATIVE(sub_824FEEB0, netSyncBifUnpack);

// netSyncBifExecute(obj, params, scene, createForParams): each part of the bif made from its create params.
void netSyncBifExecute(avatar::avatarInst_s* avatar, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams) {
  netSyncBifCommonExecute(Version(), avatar, params, scene, createForParams);
}
DETIP_NATIVE(sub_824FEF90, netSyncBifExecute);

// netSyncBifGetSizeInBits(obj): the bits the bif's pack takes. A flora with no trunk yet counts the part manager it
// keeps (a plant's for a tag of the plant class, else a tree's).
uint32_t netSyncBifGetSizeInBits(const avatar::avatarInst_s* avatar) {
  const uint32_t bits = g_netSyncBif.header.sizeInBits;
  bif::bifPartInst_s* trunk = support::supportPinataMsg_Send_GetBifTrunk(const_cast<avatar::avatarInst_s*>(avatar));
  if (trunk == nullptr) {
    const int32_t tag = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get())->tag;
    if (support::supportPinataTagClassify(tag) == kTagClassPlant) {
      trunk = entity::entityAvatarPinataBifPlantGetCollaboration(avatar);
    } else {
      trunk = entity::entityAvatarPinataBifTreeGetCollaboration(avatar);
    }
  }
  return netSyncBifCommonGetSizeInBits(Version(), trunk, bits);
}
DETIP_NATIVE(sub_824FF078, netSyncBifGetSizeInBits);

// netSyncBifSendCatalystMsg(flora, catalystMask, growthStage): the flora's game id, the catalyst mask and the growth
// stage sent to the session.
void netSyncBifSendCatalystMsg(avatar::avatarInst_s* flora, uint32_t catalystMask, int32_t growthStage) {
  const netPackInst_s* maskPack = netPackPinataGetPack(kCatalystMaskPack);
  const netPackInst_s* growthPack = netPackPinataGetPack(kGrowthStagePack);
  uint8_t* buffer = GetDataBuffer(1u);
  netPackCommonAvatarTo(buffer, GameIdOf(flora), 0u, 1u);
  uint32_t value = catalystMask;
  netPackInstCompressTo(maskPack, buffer, &value, 0u, kGameIdBits);
  value = static_cast<uint32_t>(growthStage);
  const uint32_t growthAt = maskPack->sizeInBits + kGameIdBits;
  netPackInstCompressTo(growthPack, buffer, &value, 0u, growthAt);
  const uint32_t bits = growthPack->sizeInBits + growthAt;
  SendToSessionMembers(kMsgCatalyst, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824FF178, netSyncBifSendCatalystMsg);

// netSyncBifHandleCatalystMsg(flora, msg, msgOffset): a catalyst message for a flora in a scene: its mask and growth
// stage sent on to the flora. (The original leaves its result in r3 as the release left it; natively 0.)
uint32_t netSyncBifHandleCatalystMsg(avatar::avatarInst_s* flora, const platform::online::liveMsg_s* msg, uint32_t offset) {
  if (flora->scene == nullptr) {
    return 0;
  }
  const netPackInst_s* maskPack = netPackPinataGetPack(kCatalystMaskPack);
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t mask = 0;
  uint32_t growthStage = 0;
  netPackInstCompressFrom(maskPack, buffer, &mask, 0u, kGameIdBits);
  netPackInstCompressFrom(netPackPinataGetPack(kGrowthStagePack), buffer, &growthStage, 0u, maskPack->sizeInBits + kGameIdBits);
  support::supportPinataMsg_Send_Catalyst(flora, mask, 1u, flora->scene, static_cast<int32_t>(growthStage));
  ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_824FF318, netSyncBifHandleCatalystMsg);

// netSyncBifSendPoisoned(avatar, poisonedBy): the avatar's and the poisoner's game ids sent to the session. (The
// original leaves its result in r3 as the release left it; natively 0.)
uint32_t netSyncBifSendPoisoned(avatar::avatarInst_s* flora, avatar::avatarInst_s* poisoner) {
  uint8_t* buffer = GetDataBuffer(1u);
  netPackCommonAvatarTo(buffer, GameIdOf(flora), 0u, 1u);
  netPackCommonAvatarTo(buffer, GameIdOf(poisoner), kGameIdBits, 1u);
  SendToSessionMembers(kMsgPoisoned, buffer, kGameIdBits * 2);
  ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_824FF400, netSyncBifSendPoisoned);

// netSyncBifHandlePoisoned(avatar, msg, offset): a poisoned message: when the poisoner is known here, the avatar is
// sent the poisoned by message (431) with it. (The original leaves its result in r3 as the release left it; natively
// 0.)
uint32_t netSyncBifHandlePoisoned(avatar::avatarInst_s* flora, const platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  obj::gameIdComplete_s id = {};
  netPackCommonAvatarFrom(buffer, &id, kGameIdBits, 1u);
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&id, 1u, 1u);
  if (owner != nullptr) {
    PoisonedByMsg_s poisoned = {};
    obj::objMsgInit(&poisoned.head, kMsgPoisonedBy);
    poisoned.poisoner = owner;
    obj::objInst_s* object = reinterpret_cast<obj::objInst_s*>(flora);
    object->func->message(object, &poisoned.head);
  }
  ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_824FF560, netSyncBifHandlePoisoned);

}  // namespace detip::native::net
