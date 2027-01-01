// entity_avatar_pinata_biftree_class, native: the tree class: its sizes and its function table (the pinata avatar's,
// with the tree's construction, messages, tick and its create, update and digital object net syncs), and the native
// only install that puts it on the object factory.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

namespace {

using avatar_support::ConstructSlot;
using avatar_support::DestructSlot;
using avatar_support::MessageSlot;

// The tree's def id in the object factory's class table (obj_def.cpp).
constexpr int32_t kDefIdBifTree = 37;

// The tick slot: the tree's tick (a void tick of the avatar).
void Tick(avatar::avatarInst_s* tree) {
  _entityAvatarPinataBifTreeInstTick(tree);
}

}  // namespace

// entityAvatarPinataBifTree_meGetSize(sizeInfo): a tree's instance and parameter sizes (4384 and 744 bytes on the
// guest).
void entityAvatarPinataBifTree_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataBifTreeInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataBifTreeParams_s>();
}
DETIP_NATIVE(sub_82313408, entityAvatarPinataBifTree_meGetSize);

// entityAvatarPinataBifTreeClassFuncGet(): the tree's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataBifTreeClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataBifTreeInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataBifTreeClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_82313420, entityAvatarPinataBifTreeClassFuncGet);

// entityAvatarPinataBifTreeClassFuncInit(funcs): the pinata avatar's table with the tree's functions over it: its size,
// constructor, destructor, messages and tick, and the create (0), update (1, its params size the spade's update data
// getter the guest's table shares), version 1 (4) and version 2 (5) net sync sets. The original fills the tree's own
// table whatever it is given.
void entityAvatarPinataBifTreeClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataBifTreeInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataBifTree_meGetSize;
  objFuncs.constructor = ConstructSlot<_entityAvatarPinataBifTreeInstConstruct>;
  objFuncs.destructor = DestructSlot<_entityAvatarPinataBifTreeInstDestruct>;
  objFuncs.message = MessageSlot<_entityAvatarPinataBifTreeMessageHandler>;
  table->avatar.tickX = Tick;
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataBifTreeNetSyncPackCreate, _entityAvatarPinataBifTreeNetSyncUnpackCreate, _entityAvatarPinataBifTreeNetSyncGetSizeInBitsCreate, _entityAvatarPinataBifTreeNetSyncGetParamsSizeCreate, _entityAvatarPinataBifTreeNetSyncExecuteCreate);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetUpdate], _entityAvatarPinataBifTreeNetSyncPackUpdate, _entityAvatarPinataBifTreeNetSyncUnpackUpdate, _entityAvatarPinataBifTreeNetSyncGetSizeInBitsUpdate, _entityAvatarPinataSpadeNetSyncGetUpdateDataSize, _entityAvatarPinataBifTreeNetSyncExecuteUpdate);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataBifTreeDOV1NetSyncPackCreate, _entityAvatarPinataBifTreeDOV1NetSyncUnpackCreate, _entityAvatarPinataBifTreeDOV1NetSyncGetSizeInBitsCreate, _entityAvatarPinataBifTreeDOV1NetSyncGetParamsSizeCreate, _entityAvatarPinataBifTreeDOV1NetSyncExecuteCreate);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _entityAvatarPinataBifTreeDOV2NetSyncPackCreate, _entityAvatarPinataBifTreeDOV2NetSyncUnpackCreate, _entityAvatarPinataBifTreeDOV2NetSyncGetSizeInBitsCreate, _entityAvatarPinataBifTreeDOV2NetSyncGetParamsSizeCreate, _entityAvatarPinataBifTreeDOV2NetSyncExecuteCreate);
}
DETIP_NATIVE(sub_82313480, entityAvatarPinataBifTreeClassFuncInit);

// entityAvatarPinataBifTreeInstall() (native only): the tree's getter on the object factory, and its _Serialise on its
// node type (10000 and its def id, as the factory saves an object).
void entityAvatarPinataBifTreeInstall() {
  obj::objDefSetClassFuncGet(kDefIdBifTree, entityAvatarPinataBifTreeClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(10000 + kDefIdBifTree), serialise::SerialiseFuncOf<avatar::avatarInst_s, entityAvatarPinataBifTreeInst_Serialise>);
}

}  // namespace detip::native::entity
