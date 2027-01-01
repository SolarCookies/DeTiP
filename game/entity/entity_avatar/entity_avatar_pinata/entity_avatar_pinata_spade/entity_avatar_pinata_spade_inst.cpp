// entity_avatar_pinata_spade_inst, native: the spade's construction and destruction, its three parts (head, handle,
// extra) set and shown, and its save.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart/entity_avatar_pinata_spadepart.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace spade;

namespace {

// The surface tag a new spade stands on.
constexpr int32_t kSurfaceStart = 2260;

// The save's node types: a sub structure, and a spade part unit.
constexpr uint32_t kNodeStruct = 19;
constexpr uint32_t kNodePartUnit = 46016;

// The part in `unit` changed to the tag `first` plus index, when that tag lies between first and last and differs from
// the part's. Whether it changed.
bool SetPart(avatarInst_s* spade, entityAvatarPinataSpadePartUnit_s* unit, int32_t index, int32_t first, int32_t last) {
  const int32_t tag = index + first;
  if (!(tag > first) || !(tag < last)) {
    return false;
  }
  const int32_t current = unit->avatar.get() != nullptr ? unit->avatar->_pinata.tag : 1;
  if (tag == current) {
    return false;
  }
  entityAvatarPinataSpadePartUnitKill(unit);
  entityAvatarPinataSpadePartUnitSetPart(unit, spade, tag);
  return true;
}

// A member structure between a begin (registering its address when asked) and an end, its own steps in between; a
// failed begin or end fails it (the read clears it).
template <typename T, typename Body>
void Member(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// A member structure whose end is not checked (the sub structure macro): only a failed begin fails it.
template <typename T, typename Body>
void SubStructure(serialise::serialiseStream_s* stream, T* member, const char* name, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, kNodeStruct, 0u) != 0) {
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

}  // namespace

// entityAvatarPinataSpade_meInstConstruct(spade, params, fromStream): the spade's state cleared, its hole sizes, hold
// time and move speed taken from its stats, its interface set for its target when it may change, and mode 1. Returns
// 1. The original copies each hole size through a pointer it tests for null first (the copy macro), which a field never
// is.
uint32_t entityAvatarPinataSpade_meInstConstruct(avatarInst_s* spade, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  part->abilitiesOn = 1u;
  part->nearbyAvatar = 0;
  part->preppingForAction = 0;
  part->quitOutOfMultiSpank = 0;
  part->hitHoldDoHit = 0;
  part->interfaceId = 0;
  part->animInterfaceId = 0;
  part->digList = nullptr;
  part->bladeReady = 0;
  part->bladeLit = 0;
  part->bladeCount = 0;
  part->targetLocked = 0;
  for (entityAvatarPinataSpadePartUnit_s* unit : {&part->parts.head, &part->parts.handle, &part->parts.extra}) {
    unit->level = 0;
    unit->avatar = nullptr;
    unit->locator = nullptr;
    unit->attachToLocator = 0;
  }
  const stats::statsAvatarSpade_s* stats = SpadeStats(spade);
  part->pondHole.depth = stats->pondHole.depth;
  part->pondHole.radius = stats->pondHole.radius;
  part->seedHole.depth = stats->seedHole.depth;
  part->seedHole.radius = stats->seedHole.radius;
  part->pondHole.growth = 0.0f;
  part->moveDelta = stats->multiSpankMoveSpeed;
  part->cursorMoveDelta = 1.0f;
  part->hitHoldDuration = stats->hitHoldDuration;
  part->timer = 0.0f;
  part->hiddenItem.nearness = 0.0f;
  part->hiddenItem.pos = {};
  part->surface = kSurfaceStart;
  if (entityAvatarPinataSpade_meGetCanChangeSpadeHitAbility(spade) != 0) {
    const uint32_t id = entityAvatarPinataSpade_meGetTargetInterfaceId(spade, &part->targetPos, part->target);
    entityAvatarPinataSpade_meSetSpadeInterface(spade, static_cast<int32_t>(id), 0u);
  }
  entityAvatarPinataSpade_meSetMode(spade, kSpadeModeIdle);
  return 1;
}
DETIP_NATIVE(sub_82369598, entityAvatarPinataSpade_meInstConstruct);

// entityAvatarPinataSpade_meInstDestruct(spade): its dig list freed, its cursor given back its tool value (in the
// multi hit, mode 14), its cursor's area cleared, and its cursor's target given back its mode when the spade locked it.
void entityAvatarPinataSpade_meInstDestruct(avatarInst_s* spade) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  if (part->digList.get() != nullptr) {
    ds::dsList2Destruct(part->digList);
    gl::glMemFree(part->digList);
    part->digList = nullptr;
  }
  if (part->mode == kSpadeModeMulti && part->parentCursor.get() != nullptr) {
    *cursor::cursorInstGetToolValue(part->parentCursor) = part->cursorMoveDelta;
  }
  if (part->parentCursor.get() != nullptr) {
    cursor::cursorAreaClear(cursor::cursorInstGetArea(part->parentCursor));
  }
  if (part->targetLocked == 0) {
    return;
  }
  if (part->parentCursor.get() != nullptr) {
    RestoreCursorTargetMode(part->parentCursor);
  }
  part->targetLocked = 0;
}
DETIP_NATIVE(sub_82369710, entityAvatarPinataSpade_meInstDestruct);

// entityAvatarPinataSpadeSetHead(spade, index): the head part of the index (tags 1112 to 1131), its abilities then set
// again.
void entityAvatarPinataSpadeSetHead(avatarInst_s* spade, int32_t index) {
  if (SetPart(spade, &Spade(spade)->parts.head, index, 1111, 1132)) {
    entityAvatarPinataSpade_meSetAbilitiesEnabled(spade, 1u);
  }
}
DETIP_NATIVE(sub_8236C110, entityAvatarPinataSpadeSetHead);

// entityAvatarPinataSpadeSetHandle(spade, index): the handle part of the index (tags 1134 to 1153).
void entityAvatarPinataSpadeSetHandle(avatarInst_s* spade, int32_t index) {
  SetPart(spade, &Spade(spade)->parts.handle, index, 1133, 1154);
}
DETIP_NATIVE(sub_8236C188, entityAvatarPinataSpadeSetHandle);

// entityAvatarPinataSpadeSetExtra(spade, index): the extra part of the index (tags 1156 to 1175).
void entityAvatarPinataSpadeSetExtra(avatarInst_s* spade, int32_t index) {
  SetPart(spade, &Spade(spade)->parts.extra, index, 1155, 1176);
}
DETIP_NATIVE(sub_8236C1F0, entityAvatarPinataSpadeSetExtra);

// entityAvatarPinataSpadeShowParts(spade, show) (name proposed): the head, handle and extra parts in a scene added to
// or taken off the draw lists.
void entityAvatarPinataSpadeShowParts(avatarInst_s* spade, uint32_t show) {
  entityAvatarPinataSpadeParts_s& parts = Spade(spade)->parts;
  for (entityAvatarPinataSpadePartUnit_s* unit : {&parts.head, &parts.handle, &parts.extra}) {
    avatarInst_s* avatar = unit->avatar;
    if (avatar == nullptr) {
      continue;
    }
    app::appScene_s* scene = avatar->scene;
    if (scene == nullptr) {
      continue;
    }
    if (show != 0) {
      avatar::avatarDrawAddToLists(avatar, scene);
    } else {
      avatar::avatarDrawRemoveFromLists(avatar, 0u);
    }
  }
}
DETIP_NATIVE(sub_8236D1A0, entityAvatarPinataSpadeShowParts);

// entityAvatarPinataSpadeInst_Serialise(stream, spade): a spade (4088 bytes on the guest): mode, target, targetPos,
// preppingForAction, quitOutOfMultiSpank, cursorMoveDelta, moveDelta, hitHoldDuration, hitHoldDoHit, timer,
// interfaceId, animInterfaceId, pondHole and seedHole (depth, radius), parts (head, handle, extra), surface,
// parentCursor, hitPrep (target).
int32_t entityAvatarPinataSpadeInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* spade) {
  using namespace serialise;
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataSpadeInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWPointer(stream, &part->target, "target");
  Member(stream, &part->targetPos, "targetPos", ml::kTypeIdVec, 1u, [&] { ml::mlVec_Serialise(stream, &part->targetPos); });
  RWBool(stream, &part->preppingForAction, "preppingForAction");
  RWBool(stream, &part->quitOutOfMultiSpank, "quitOutOfMultiSpank");
  RWFloat(stream, &part->cursorMoveDelta, "cursorMoveDelta");
  RWFloat(stream, &part->moveDelta, "moveDelta");
  RWFloat(stream, &part->hitHoldDuration, "hitHoldDuration");
  RWBool(stream, &part->hitHoldDoHit, "hitHoldDoHit");
  RWFloat(stream, &part->timer, "timer");
  RWIntLeaveSuccess(stream, &part->interfaceId, "interfaceId");
  RWIntLeaveSuccess(stream, &part->animInterfaceId, "animInterfaceId");
  SubStructure(stream, &part->pondHole, "pondHole", [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataSpadePondHole_s)));
    RWFloat(stream, &part->pondHole.depth, "depth");
    RWFloat(stream, &part->pondHole.radius, "radius");
  });
  SubStructure(stream, &part->seedHole, "seedHole", [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataSpadeSeedHole_s)));
    RWFloat(stream, &part->seedHole.depth, "depth");
    RWFloat(stream, &part->seedHole.radius, "radius");
  });
  SubStructure(stream, &part->parts, "parts", [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataSpadeParts_s)));
    Member(stream, &part->parts.head, "head", kNodePartUnit, 1u, [&] { entityAvatarPinataSpadePartUnit_Serialise(stream, &part->parts.head); });
    Member(stream, &part->parts.handle, "handle", kNodePartUnit, 1u, [&] { entityAvatarPinataSpadePartUnit_Serialise(stream, &part->parts.handle); });
    Member(stream, &part->parts.extra, "extra", kNodePartUnit, 1u, [&] { entityAvatarPinataSpadePartUnit_Serialise(stream, &part->parts.extra); });
  });
  RWIntLeaveSuccess(stream, &part->surface, "surface");
  RWPointer(stream, &part->parentCursor, "parentCursor");
  SubStructure(stream, &part->hitPrep, "hitPrep", [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataSpadeHitPrep_s)));
    RWPointer(stream, &part->hitPrep.target, "target");
  });
  return 1;
}
DETIP_NATIVE(sub_8236D768, entityAvatarPinataSpadeInst_Serialise);

}  // namespace detip::native::entity
