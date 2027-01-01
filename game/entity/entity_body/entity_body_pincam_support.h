#pragma once

// entity pincam, native: what the native pincam body and mind files share: the actor's own part of an avatar, the
// class table pattern and the serialise steps their _Serialise functions use.
//
// These are the actor module's helpers (game/actor/actor_support.h and actor_body/actor_body_support.h) restated: those
// headers bring in the actor's pending headers, whose stand in declarations of the scene and avatar clash with the
// native scene and avatar headers the pincam files include. When those pending declarations go, the pincam files can
// use the actor's own helpers again.

#include <cstdint>

#include "core/part_offset.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity::pincam {

// Where the actor's own part starts in an actor (guest +0x960): after the avatar's part, at the avatar class's
// instance size (actor::ActorPartOffset).
inline uint32_t ActorPartOffset() {
  static const uint32_t offset = [] {
    obj::objSizeInfo_s sizes{};
    avatar::avatar_meGetSize(&sizes);
    return PartOffset<actor::actorInst_s>(sizes.instance);
  }();
  return offset;
}

// The actor's own part of an actor (actor::ActorOf), and the pinata actor's own part after it (guest +0xAA0,
// pinataactor::PinataActorOf).
inline actor::actorInst_s* ActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + ActorPartOffset());
}

inline pinataactor::pinataactorInst_s* PinataActorOf(avatar::avatarInst_s* actor) {
  const uint32_t offset = PartOffset<pinataactor::pinataactorInst_s>(ActorPartOffset() + static_cast<uint32_t>(sizeof(actor::actorInst_s)));
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + offset);
}

// The actor's body (its +0x970), null for none.
inline actor::actorBodyInst_s* BodyOf(avatar::avatarInst_s* actor) {
  return ActorOf(actor)->body;
}

// The body's flag bytes (its _flag.bitArray's base).
inline uint8_t* BodyFlags(actor::actorBodyInst_s* body) {
  return body->_flag.bitArray.base;
}

// A class's own function table and whether it has been filled (the byte after the guest's table).
template <typename Funcs>
struct ClassFuncTable {
  Funcs* funcs;
  bool ready;
};

// A class's function table filled on the first call of its ClassFuncGet.
template <typename Funcs, typename Init>
inline obj::objFunc_s* ClassFuncGet(ClassFuncTable<Funcs>& table, Init init) {
  if (!table.ready) {
    init();
    table.ready = true;
  }
  return reinterpret_cast<obj::objFunc_s*>(table.funcs);
}

// The structure type id of an unregistered sub structure.
inline constexpr uint32_t kNodeSubStructure = 19;

// A member structure of nodeType between a begin and an end, `body` in between (run only when the begin succeeds). A
// failed begin or end clears the member on a read and fails the stream.
template <typename T, typename Body>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// A member structure through its own serialiser, whose result is not kept.
template <typename T>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  SerialiseMember(stream, member, name, nodeType, registerPointer, [&] { serialise(stream, member); });
}

// A sub structure (node type 19, not registered) whose end is not checked: only a failed begin fails it.
template <typename T, typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, T* member, const char* name, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, kNodeSubStructure, 0) != 0) {
    body();
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// The structure's size, unless it already has one: the native size of what is being serialised.
template <typename T>
void SetSize(serialise::serialiseStream_s* stream) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(T)));
}

}  // namespace detip::native::entity::pincam
