// pinataavatar_class, native: the pinata avatar class: an avatar (the produce, eggs and other pinata things that are
// not actors) with the pinata's construction, drawing, ticking and net syncs. Every pinata entity class starts from
// this table.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/pinataavatar/pinataavatar.h"
#include "game/pinataavatar/pinataavatar_netsync.h"
#include "game/pinatajuice/pinatajuice.h"

namespace detip::native::pinataavatar {

namespace {

// The class's own tag for its table (entity_avatar_support.h keys each table by a type).
struct pinataavatarClassTag_s {};

// nullsub_1 (0x8249E9D0), the pre and post draw the class leaves empty.
void NoPrePostDraw([[maybe_unused]] avatar::avatarInst_s* avatar, [[maybe_unused]] int32_t view) {}

// The slot at +0xC0 (0x825CE718 on the guest, a function answering 0 that the linker shares with the character alert):
// the move query a pinata avatar answers with nothing until its class puts its own there. The shared
// pinataavatarFunc_s still types the slot as a void call of the avatar, so it is stored through a cast as the entity
// classes store theirs.
using MoveFunc = uint32_t (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, ml::mlVec* outPos, const ml::mlRot_s* rot, ml::mlRot_s* outRot, uint32_t keep);

uint32_t NoMove([[maybe_unused]] avatar::avatarInst_s* avatar, [[maybe_unused]] const ml::mlVec* pos, [[maybe_unused]] ml::mlVec* outPos, [[maybe_unused]] const ml::mlRot_s* rot, [[maybe_unused]] ml::mlRot_s* outRot, [[maybe_unused]] uint32_t keep) {
  return 0;
}

// The net sync sets the class fills: the live create, then the version 1 and version 2 dynamic object creates.
constexpr uint32_t kSetCreate = 0;
constexpr uint32_t kSetDOV1Create = 4;
constexpr uint32_t kSetDOV2Create = 5;

void Tick(avatar::avatarInst_s* avatar) {
  pinataavatarInstTick(avatar);
}

void TeamDataDestruct(avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceTeamDataDestruct(avatar);
}

}  // namespace

// pinataavatar_meGetSize(sizeInfo) (name proposed): a pinata avatar's instance and parameter sizes (3776 and 616 bytes
// on the guest).
void pinataavatar_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = entity::avatar_support::PinataAvatarInstanceSize();
  sizeInfo->parameters = entity::avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_82511DA0, pinataavatar_meGetSize);

// pinataavatarClassFuncGet(): the pinata avatar's function table, filled on the first call.
obj::objFunc_s* pinataavatarClassFuncGet() {
  auto& table = entity::avatar_support::ClassFuncs<pinataavatarClassTag_s>();
  return entity::avatar_support::ClassFuncGet(table, [&table] { pinataavatarClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_82511DB8, pinataavatarClassFuncGet);

// pinataavatarClassFuncInit(funcs): the avatar's table with the pinata avatar's own functions over it: size,
// construction, destruction, messages, tick and draw, empty pre and post draws, the juice's team data destructor, the
// three create net sync sets with their should sync test, and the move slot.
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs) {
  using namespace entity::avatar_support;
  avatar::avatarClassFuncInit(&funcs->avatar);
  obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
  objFuncs.getSize = pinataavatar_meGetSize;
  objFuncs.constructor = ConstructSlot<_pinataavatarInstConstruct>;
  objFuncs.destructor = DestructSlot<_pinataavatarInstDestruct>;
  objFuncs.message = MessageSlot<_pinataavatarMessageHandler>;
  funcs->avatar.tickX = Tick;
  funcs->avatar.draw = pinataavatarInstDraw;
  funcs->avatar.preDraw = NoPrePostDraw;
  funcs->avatar.postDraw = NoPrePostDraw;
  funcs->avatar.teamDataDestruct = TeamDataDestruct;
  SetNetSync(objFuncs.netsync[kSetCreate], _pinataavatarNetSyncPackCreate, _pinataavatarNetSyncUnpackCreate, _pinataavatarNetSyncGetCreateSize, _pinataavatarNetSyncGetCreateParamsSize, _pinataavatarNetSyncCreateExecute);
  objFuncs.netSyncShouldSync = _pinataavatarNetSyncCanSync;
  SetNetSync(objFuncs.netsync[kSetDOV1Create], _pinataavatarDOV1NetSyncPackCreate, _pinataavatarDOV1NetSyncUnpackCreate, _pinataavatarDOV1NetSyncGetCreateSize, pinataavatarDOV2NetSyncGetCreateParamsSize, _pinataavatarDOV1NetSyncCreateExecute);
  SetNetSync(objFuncs.netsync[kSetDOV2Create], _pinataavatarDOV2NetSyncPackCreate, _pinataavatarDOV2NetSyncUnpackCreate, _pinataavatarDOV2NetSyncGetCreateSize, _pinataavatarDOV2NetSyncGetCreateParamsSize, _pinataavatarDOV2NetSyncCreateExecute);
  const MoveFunc move = NoMove;
  funcs->extra = reinterpret_cast<pinataavatarExtraFunc>(reinterpret_cast<void (*)()>(move));
}
DETIP_NATIVE(sub_82511E18, pinataavatarClassFuncInit);

}  // namespace detip::native::pinataavatar
