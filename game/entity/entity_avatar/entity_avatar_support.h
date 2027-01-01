#pragma once

// entity_avatar, native: what the native entity avatar classes share: where the pinata avatar's part and each class's
// own part sit in an instance and in its parameters, the class function table pattern, and the adaptors that put a
// class's functions, written on the avatar they work on, into the object slots of its function table.
//
// Each class lays out only its own part, as the pinata actor does after the actor's: an instance is an avatar
// (avatarInst_s), then the pinata avatar's part (pinataavatarInst_s, guest +0x960), then the class's part (guest
// +0xEC0); a class built on the avatar alone has its part at +0x960. In 32 bit pointer mode the guest's sizes are
// already aligned, so every part sits at the guest's offset. The helpers live in entity::avatar_support so they cannot
// collide with what the other entity folders define in the same namespace. They need nothing of the actor's pending
// declarations, so a file may include game/avatar/avatar_pending.h (the net packs) alongside.

#include <cstdint>

#include "core/native_alloc.h"
#include "core/part_offset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::avatar_support {

// The avatar class's instance and parameter sizes, as avatar_meGetSize reports them (2400 and 456 on the guest).
inline const obj::objSizeInfo_s& AvatarSizes() {
  static const obj::objSizeInfo_s sizes = [] {
    obj::objSizeInfo_s info{};
    avatar::avatar_meGetSize(&info);
    return info;
  }();
  return sizes;
}

// An object of an avatar class as the avatar it is, and back.
inline avatar::avatarInst_s* AsAvatar(obj::objInst_s* inst) {
  return reinterpret_cast<avatar::avatarInst_s*>(inst);
}

inline const avatar::avatarInst_s* AsAvatar(const obj::objInst_s* inst) {
  return reinterpret_cast<const avatar::avatarInst_s*>(inst);
}

using avatar::AsObj;

// The pinata avatar's part: where it starts in an instance (guest +0x960) and in the parameters (guest +0x1C8), and
// a pinata avatar's instance and parameter sizes (3776 and 616 bytes on the guest).
inline uint32_t PinataAvatarPartOffset() {
  return PartOffset<pinataavatar::pinataavatarInst_s>(AvatarSizes().instance);
}

inline uint32_t PinataAvatarParamsPartOffset() {
  return PartOffset<pinataavatar::pinataavatarParams_s>(AvatarSizes().parameters);
}

inline uint32_t PinataAvatarInstanceSize() {
  return PinataAvatarPartOffset() + static_cast<uint32_t>(sizeof(pinataavatar::pinataavatarInst_s));
}

inline uint32_t PinataAvatarParamsSize() {
  return PinataAvatarParamsPartOffset() + static_cast<uint32_t>(sizeof(pinataavatar::pinataavatarParams_s));
}

inline pinataavatar::pinataavatarInst_s* PinataAvatarOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<pinataavatar::pinataavatarInst_s*>(reinterpret_cast<uint8_t*>(avatar) + PinataAvatarPartOffset());
}

inline const pinataavatar::pinataavatarInst_s* PinataAvatarOf(const avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const pinataavatar::pinataavatarInst_s*>(reinterpret_cast<const uint8_t*>(avatar) + PinataAvatarPartOffset());
}

inline pinataavatar::pinataavatarParams_s* PinataAvatarParamsOf(obj::objParams_s* params) {
  return reinterpret_cast<pinataavatar::pinataavatarParams_s*>(reinterpret_cast<uint8_t*>(params) + PinataAvatarParamsPartOffset());
}

inline const pinataavatar::pinataavatarParams_s* PinataAvatarParamsOf(const obj::objParams_s* params) {
  return reinterpret_cast<const pinataavatar::pinataavatarParams_s*>(reinterpret_cast<const uint8_t*>(params) + PinataAvatarParamsPartOffset());
}

// A pinata entity class's own part (Part, guest +0xEC0 on) and its own parameters (Params, guest +0x268 on): where
// they start, the instance and parameter sizes its meGetSize reports, and the part of an instance or parameters.
template <typename Part>
inline uint32_t EntityPartOffset() {
  return PartOffset<Part>(PinataAvatarInstanceSize());
}

template <typename Params>
inline uint32_t EntityParamsPartOffset() {
  return PartOffset<Params>(PinataAvatarParamsSize());
}

template <typename Part>
inline uint32_t EntityInstanceSize() {
  return EntityPartOffset<Part>() + static_cast<uint32_t>(sizeof(Part));
}

template <typename Params>
inline uint32_t EntityParamsSize() {
  return EntityParamsPartOffset<Params>() + static_cast<uint32_t>(sizeof(Params));
}

template <typename Part>
inline Part* EntityPartOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<Part*>(reinterpret_cast<uint8_t*>(avatar) + EntityPartOffset<Part>());
}

template <typename Part>
inline const Part* EntityPartOf(const avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const Part*>(reinterpret_cast<const uint8_t*>(avatar) + EntityPartOffset<Part>());
}

template <typename Part>
inline avatar::avatarInst_s* AvatarOfEntityPart(Part* part) {
  return reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(part) - EntityPartOffset<Part>());
}

template <typename Params>
inline Params* EntityParamsOf(obj::objParams_s* params) {
  return reinterpret_cast<Params*>(reinterpret_cast<uint8_t*>(params) + EntityParamsPartOffset<Params>());
}

template <typename Params>
inline const Params* EntityParamsOf(const obj::objParams_s* params) {
  return reinterpret_cast<const Params*>(reinterpret_cast<const uint8_t*>(params) + EntityParamsPartOffset<Params>());
}

// A class built on the avatar alone (the explode parts effect, the anim delete, the competitor): its part at guest
// +0x960 and its parameters at guest +0x1C8.
template <typename Part>
inline uint32_t AvatarPartOffset() {
  return PartOffset<Part>(AvatarSizes().instance);
}

template <typename Params>
inline uint32_t AvatarParamsPartOffset() {
  return PartOffset<Params>(AvatarSizes().parameters);
}

template <typename Part>
inline Part* AvatarPartOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<Part*>(reinterpret_cast<uint8_t*>(avatar) + AvatarPartOffset<Part>());
}

template <typename Part>
inline const Part* AvatarPartOf(const avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const Part*>(reinterpret_cast<const uint8_t*>(avatar) + AvatarPartOffset<Part>());
}

template <typename Params>
inline Params* AvatarParamsPartOf(obj::objParams_s* params) {
  return reinterpret_cast<Params*>(reinterpret_cast<uint8_t*>(params) + AvatarParamsPartOffset<Params>());
}

template <typename Params>
inline const Params* AvatarParamsPartOf(const obj::objParams_s* params) {
  return reinterpret_cast<const Params*>(reinterpret_cast<const uint8_t*>(params) + AvatarParamsPartOffset<Params>());
}

// A class's own function table (the guest's in its data section) and whether its ClassFuncInit has filled it (the
// byte after it). ClassFuncs<Tag> makes the table of the class named by Tag (its own part type) on first use;
// ClassFuncGet fills it through `init` on the first call.
template <typename Funcs>
struct ClassFuncTable {
  Funcs* funcs;
  bool ready;
};

template <typename Tag, typename Funcs = pinataavatar::pinataavatarFunc_s>
ClassFuncTable<Funcs>& ClassFuncs() {
  static ClassFuncTable<Funcs> table{New<Funcs>(), false};
  return table;
}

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

// The object slots of a class table filled from functions written on the avatar: the constructor (avatar, params,
// fromStream), the destructor (avatar) and the message handler (avatar, msg). Each converts the object to the avatar
// it is and passes the result on.
template <auto Construct>
int32_t ConstructSlot(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return static_cast<int32_t>(Construct(AsAvatar(inst), params, fromStream));
}

template <auto Destruct>
void DestructSlot(obj::objInst_s* inst) {
  Destruct(AsAvatar(inst));
}

template <auto Message>
uint32_t MessageSlot(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return static_cast<uint32_t>(Message(AsAvatar(inst), msg));
}

}  // namespace detip::native::entity::avatar_support
