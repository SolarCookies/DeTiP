#pragma once

// actor, native: what the native actor files share: the actor's own part of an actor instance and of its parameters
// found after the avatar's, the class table pattern, the message send through an object's class, and the random
// number and name search the original inlines.

#include <cstdint>

#include "core/part_offset.h"
#include "game/actor/actor_pending.h"
#include "game/actor/actor_types.h"
#include "game/asset/asset_aid.h"
#include "game/avatar/avatar_message_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/obj/obj_types.h"

namespace detip::native::actor {

// The avatar class's instance and parameter sizes, as avatar_meGetSize reports them.
inline const obj::objSizeInfo_s& AvatarSizes() {
  static const obj::objSizeInfo_s sizes = [] {
    obj::objSizeInfo_s info{};
    avatar::avatar_meGetSize(&info);
    return info;
  }();
  return sizes;
}

// Where the actor's own part starts in an actor instance (guest +0x960), and where its parameters start in an actor's
// parameters (guest +0x1C8).
inline uint32_t ActorPartOffset() {
  return PartOffset<actorInst_s>(AvatarSizes().instance);
}

inline uint32_t ActorParamsPartOffset() {
  return PartOffset<actorParams_s>(AvatarSizes().parameters);
}

// An actor's instance and parameter sizes: the avatar's, then the actor's own part (2720 and 1000 bytes on the guest).
inline uint32_t ActorInstanceSize() {
  return ActorPartOffset() + static_cast<uint32_t>(sizeof(actorInst_s));
}

inline uint32_t ActorParamsSize() {
  return ActorParamsPartOffset() + static_cast<uint32_t>(sizeof(actorParams_s));
}

// The actor's own part of an actor, and the actor a part belongs to.
inline actorInst_s* ActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + ActorPartOffset());
}

inline const actorInst_s* ActorOf(const avatar::avatarInst_s* actor) {
  return reinterpret_cast<const actorInst_s*>(reinterpret_cast<const uint8_t*>(actor) + ActorPartOffset());
}

inline avatar::avatarInst_s* AvatarOf(actorInst_s* part) {
  return reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(part) - ActorPartOffset());
}

// The actor's own part of an actor's parameters.
inline actorParams_s* ActorParamsOf(obj::objParams_s* params) {
  return reinterpret_cast<actorParams_s*>(reinterpret_cast<uint8_t*>(params) + ActorParamsPartOffset());
}

inline const actorParams_s* ActorParamsOf(const obj::objParams_s* params) {
  return reinterpret_cast<const actorParams_s*>(reinterpret_cast<const uint8_t*>(params) + ActorParamsPartOffset());
}

using avatar::AsObj;

template <typename Inst>
inline obj::objInst_s* AsObj(Inst* inst) {
  return &inst->__objectInstance;
}

// An object of an avatar class as the avatar it is.
inline avatar::avatarInst_s* AsAvatar(obj::objInst_s* inst) {
  return reinterpret_cast<avatar::avatarInst_s*>(inst);
}

// An object's class table as the table type of its class.
template <typename Funcs>
inline const Funcs* FuncsOf(const obj::objInst_s* inst) {
  return reinterpret_cast<const Funcs*>(inst->func.get());
}

using obj::SendMsg;
using avatar::SendMsg;

// A message's own payload after its id.
template <typename Msg>
inline Msg* AsMsg(obj::objMsg_s* msg) {
  return reinterpret_cast<Msg*>(msg);
}

// A class's own function table (the guest's in its data section) and whether its ClassFuncInit has filled it (the
// byte after it). Made on first use, as every instance points at it.
template <typename Funcs>
struct ClassFuncTable {
  Funcs* funcs;
  bool ready;
};

// A class's function table filled on the first call of its ClassFuncGet, through its ClassFuncInit.
template <typename Funcs, typename Init>
inline obj::objFunc_s* ClassFuncGet(ClassFuncTable<Funcs>& table, Init init) {
  if (!table.ready) {
    init();
    table.ready = true;
  }
  return reinterpret_cast<obj::objFunc_s*>(table.funcs);
}

// The net sync function set of a class table filled, or cleared with nulls.
inline void SetNetSync(obj::objNetSyncFunctionSet_s& set, obj::objNetSyncPackFunc pack, obj::objNetSyncUnpackFunc unpack, obj::objNetSyncGetSizeFunc getSize, obj::objNetSyncGetParamsSizeFunc getParamsSize, obj::objNetSyncExecuteFunc execute) {
  set.netSyncPackGeneric = pack;
  set.netSyncUnpackGeneric = unpack;
  set.netSyncGetGenericSize = getSize;
  set.netSyncGetGenericParamsSize = getParamsSize;
  set.netSyncGenericExecute = execute;
}

inline void ClearNetSync(obj::objNetSyncFunctionSet_s& set) {
  SetNetSync(set, nullptr, nullptr, nullptr, nullptr, nullptr);
}

using ml::RandomUnit;

// The binary search of a sorted name table (names 0 .. last, in compare's order) every XGetIdFromName inlines: the
// index of name, or -1 when it is not there. The callers test for an empty name first.
inline int32_t FindSortedName(const char* const* names, int32_t last, const char* name, int32_t (*compare)(const char*, const char*)) {
  int32_t low = 0;
  int32_t high = last;
  do {
    const int32_t middle = (low + high) >> 1;
    const int32_t order = compare(names[middle], name);
    if (order < 0) {
      low = middle + 1;
    } else if (order > 0) {
      high = middle - 1;
    } else {
      return middle;
    }
  } while (low <= high);
  return -1;
}

using asset::IsAid;

}  // namespace detip::native::actor
