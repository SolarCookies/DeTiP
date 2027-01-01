// entity_avatar_pinata_fertiliserpile_net, native: the fertiliser pile's net sync (its create message) and its class
// (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile_net.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile_pending.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using platform::online::netPackInst_s;

constexpr int32_t kDefIdFertiliserPile = 36;
constexpr int32_t kModeInScene = 4;  // modes 4 and 5: the create goes to the scene's record instead

// The bits of entry `index` of the pile's pack.
uint32_t EntryBits(const netPackInst_s* pack, uint32_t index) {
  return pack->firstEntry.get()[index].sizeInBits;
}

// The offset moved past entries `first` and `first + 1` of the pile's pack.
void Advance(uint32_t* offset, uint32_t first) {
  const netPackInst_s* pack = platform::online::netPackPinataGetFertiliserPilePack();
  *offset = EntryBits(pack, first + 1) + EntryBits(pack, first) + *offset;
}

entityAvatarPinataFertiliserPileCreateParams_s* PileParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataFertiliserPileCreateParams_s*>(params);
}

// The class's slots: the shared size (the bouncer board's getSize on the guest, sub_8231B788, which gives every 32 byte
// pinata entity part its 3808 bytes), and the constructor on the avatar.
void GetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataFertiliserPileInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}

int32_t ConstructSlot(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataFertiliserPile_meInstConstruct(avatar_support::AsAvatar(inst)));
}

void TickSlot(avatarInst_s* inst) {
  entityAvatarPinataFertiliserPile_meInstTick(inst);
}

}  // namespace

// _entityAvatarPinataFertiliserPileNetSyncGetCreateSize(inst): the bits of the pile's first two entries, and of the
// next two for a pile that rots.
uint32_t _entityAvatarPinataFertiliserPileNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const netPackInst_s* pack = platform::online::netPackPinataGetFertiliserPilePack();
  const uint32_t size = EntryBits(pack, 1) + EntryBits(pack, 0);
  const auto* pile = avatar_support::EntityPartOf<entityAvatarPinataFertiliserPileInst_s>(avatar_support::AsAvatar(inst));
  if (pile->iAmRotting == 0) {
    return size;
  }
  return EntryBits(pack, 3) + EntryBits(pack, 2) + size;
}
DETIP_NATIVE(sub_8233CD30, _entityAvatarPinataFertiliserPileNetSyncGetCreateSize);

// _entityAvatarPinataFertiliserPileNetSyncGetCreateParamsSize(params): the create params' size (320 bytes on the guest).
uint32_t _entityAvatarPinataFertiliserPileNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataFertiliserPileCreateParams_s));
}
DETIP_NATIVE(sub_8233CD68, _entityAvatarPinataFertiliserPileNetSyncGetCreateParamsSize);

// entityAvatarPinataFertiliserPileClassFuncGet(): the pile's function table, the pinata avatar's with its own slots
// over it (getSize, constructor, the null destructor, tick, message and the create net sync set).
obj::objFunc_s* entityAvatarPinataFertiliserPileClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataFertiliserPileInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarClassFuncInit(table.funcs);
    obj::objFunc_s& objFuncs = table.funcs->avatar.objFunctions;
    objFuncs.getSize = GetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    table.funcs->avatar.tickX = TickSlot;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataFertiliserPile_meInstMessage>;
    avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataFertiliserPileNetSyncPackCreate, _entityAvatarPinataFertiliserPileNetSyncUnpackCreate, _entityAvatarPinataFertiliserPileNetSyncGetCreateSize, _entityAvatarPinataFertiliserPileNetSyncGetCreateParamsSize, _entityAvatarPinataFertiliserPileNetSyncCreateExecute);
  });
}
DETIP_NATIVE(sub_8233CFC8, entityAvatarPinataFertiliserPileClassFuncGet);

// _entityAvatarPinataFertiliserPileNetSyncPackCreate(pile, buffer, offset): its mode and whether it rots, then, when it
// rots, its two rot timers.
void _entityAvatarPinataFertiliserPileNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataFertiliserPileInst_s* pile = FertiliserPileOf(avatar_support::AsAvatar(inst));
  const netPackInst_s* pack = platform::online::netPackPinataGetFertiliserPilePack();
  const int32_t mode = pile->mode;
  const uint32_t rotting = pile->iAmRotting;
  platform::online::netPackInstCompressTo(pack, buffer, &mode, 0, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &rotting, 1, *offset);
  Advance(offset, 0);
  if (rotting == 0) {
    return;
  }
  platform::online::netPackInstCompressTo(pack, buffer, &pile->rotTimer, 2, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &pile->rotBlendTimer, 3, *offset);
  Advance(offset, 2);
}
DETIP_NATIVE(sub_8233CD70, _entityAvatarPinataFertiliserPileNetSyncPackCreate);

// _entityAvatarPinataFertiliserPileNetSyncUnpackCreate(obj, params, buffer, offset): the same read into the create
// params.
void _entityAvatarPinataFertiliserPileNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataFertiliserPileCreateParams_s* create = PileParams(params);
  const netPackInst_s* pack = platform::online::netPackPinataGetFertiliserPilePack();
  uint32_t rotting = 0;
  platform::online::netPackInstCompressFrom(pack, buffer, &create->mode, 0, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &rotting, 1, *offset);
  create->iAmRotting = rotting;
  Advance(offset, 0);
  if (rotting == 0) {
    return;
  }
  platform::online::netPackInstCompressFrom(pack, buffer, &create->rotTimer, 2, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->rotBlendTimer, 3, *offset);
  Advance(offset, 2);
}
DETIP_NATIVE(sub_8233CE48, _entityAvatarPinataFertiliserPileNetSyncUnpackCreate);

// _entityAvatarPinataFertiliserPileNetSyncCreateExecute(obj, params): modes 4 and 5 hand the create to the scene record
// of the box the params name (and return null); otherwise the pinata avatar is made, set to the mode and given whether
// it rots and its rot timers. Returns it, or null.
obj::objInst_s* _entityAvatarPinataFertiliserPileNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  entityAvatarPinataFertiliserPileCreateParams_s* create = PileParams(params);
  const int32_t mode = create->mode;
  if (mode == kModeInScene || mode == kModeInScene + 1) {
    avatar::netsync::avatarNetSyncScene_s* record = avatar::avatarNetSyncGetSceneFromParams(params->gameId.key);
    if (record != nullptr) {
      game::gameLiveSessionPropertiesRemoveRecord(record, params);
    }
    return nullptr;
  }
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* avatar = avatar_support::AsAvatar(made);
  entityAvatarPinataFertiliserPileSetMode(avatar, create->mode, nullptr);
  entityAvatarPinataFertiliserPileInst_s* pile = FertiliserPileOf(avatar);
  pile->iAmRotting = create->iAmRotting;
  if (create->iAmRotting != 0) {
    pile->rotTimer = create->rotTimer;
    pile->rotBlendTimer = create->rotBlendTimer;
  }
  return made;
}
DETIP_NATIVE(sub_8233CF18, _entityAvatarPinataFertiliserPileNetSyncCreateExecute);

// The pile's class getter put on the native object factory, and its _Serialise on its node type (native only).
void entityAvatarPinataFertiliserPileInstall() {
  obj::objDefSetClassFuncGet(kDefIdFertiliserPile, entityAvatarPinataFertiliserPileClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(10000 + kDefIdFertiliserPile), serialise::SerialiseFuncOf<avatarInst_s, entityAvatarPinataFertiliserPileInst_Serialise>);
}

}  // namespace detip::native::entity
