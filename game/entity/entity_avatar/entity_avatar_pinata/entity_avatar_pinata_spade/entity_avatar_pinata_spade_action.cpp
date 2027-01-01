// entity_avatar_pinata_spade_action, native: what the spade does at its action points: its hits and taps on a target,
// the whack and the scythe on the ground, the pond and seed holes it digs and fills, and the test for a seed hole near.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar.h"
#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_support.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity {

using namespace spade;

namespace {

// The callouts the cursor runs for the spade: a hard target the head is too small for (132), a hit (131), a tap (135),
// a whack of the ground or not (137, 138), the scythe on dried ground (134) or on long grass (133).
constexpr uint32_t kCalloutHeadTooSmall = 132;
constexpr uint32_t kCalloutHit = 131;
constexpr uint32_t kCalloutTap = 135;
constexpr uint32_t kCalloutWhack = 137;
constexpr uint32_t kCalloutNoWhack = 138;
constexpr uint32_t kCalloutScytheHardSoil = 134;
constexpr uint32_t kCalloutScytheLongGrass = 133;

// The tool actions a client sends the host: a hit (0), a tap (1), a whack (2), a pond hole (3), a pond fill (4), a seed
// hole (5) and a seed hole fill (6).
constexpr int32_t kToolActionHit = 0;
constexpr int32_t kToolActionTap = 1;
constexpr int32_t kToolActionWhack = 2;
constexpr int32_t kToolActionPondDig = 3;
constexpr int32_t kToolActionPondFill = 4;
constexpr int32_t kToolActionSeedDig = 5;
constexpr int32_t kToolActionSeedFill = 6;

// The impact part a tap sends, and the head level a hard target needs.
constexpr uint32_t kImpactTap = 9;
constexpr uint32_t kHardTargetHeadLevel = 5;

// The actor class, and the interrupt bit that leaves a struck actor alone.
constexpr int32_t kDefIdActor = 5;
constexpr uint32_t kInterruptHit = 0x8;

// The seed hole's class, which the fill tells to die after a delay (0x82161104: -2).
constexpr uint32_t kTagClassSeedHole = 29;
constexpr float kDieDelay = -2.0f;

// The scythe's reach past the pond hole's radius (0x821615D8), and its brush.
constexpr float kScytheReach = 4.5f;
constexpr uint32_t kGrassBrushMode = 3;
constexpr uint32_t kGrassBrushMask = 10;

// A pond hole's deepest dig (0x8212D030), and its brush's share of the hole's reach (0x8204CCD0: 0.8).
constexpr float kPondHoleDepthMax = 25.0f;
constexpr float kPondBrushScale = 0.8f;

// The search for a seed hole near (0x820DA098).
constexpr scene::scenePinataSearchFlags_s kSeedHoleSearch{0x800, 4, 0};

// An actor's own part and a pinata actor's own part, where game/actor/actor_support.h and
// game/pinataactor/pinataactor_support.h put them (their pending headers clash with the scene's, so the offsets are
// worked out here the same way: each part after the one before, at its alignment).
actor::actorInst_s* ActorPart(avatarInst_s* actor) {
  const uint32_t offset = PartOffset<actor::actorInst_s>(avatar_support::AvatarSizes().instance);
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + offset);
}

pinataactor::pinataactorInst_s* PinataActorPart(avatarInst_s* actor) {
  const uint32_t actorOffset = PartOffset<actor::actorInst_s>(avatar_support::AvatarSizes().instance);
  const uint32_t offset = PartOffset<pinataactor::pinataactorInst_s>(actorOffset + static_cast<uint32_t>(sizeof(actor::actorInst_s)));
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + offset);
}

// The tool action sent on as a client whose cursor is this box's (hit or tap) at the spade's target.
void SendToolAction(cursor::cursorInst_s* cursor, avatarInst_s* spade, int32_t action) {
  cursor::cursorNetSyncSendToolAction(cursor, action, Spade(spade)->target, nullptr, nullptr, 0u, 0u);
}

// The impact sent to the spade's target from its position: the part, the cursor's owner and the cursor.
void SendImpact(avatarInst_s* spade, const ml::mlVec* pos, uint32_t part) {
  cursor::cursorInst_s* cursor = Cursor(spade);
  support::supportPinataMsg_Send_Impact(Spade(spade)->target, spade, pos, 0u, part, 0u, cursor::cursorInstGetOwnerKey(cursor), cursor);
}

// The hidden item nearest pos within the radius dug up for the spade's cursor.
void TryDigHiddenItem(avatarInst_s* spade, const ml::mlVec* pos, float radius) {
  garden::gardenHiddenItemsTryDigNearest(Garden(spade), pos, radius, Cursor(spade));
}

// The seed hole's heights test: the cursor within 0.6 of both the marker's heights (no marker passes).
bool CursorInSeedHoleRange(cursor::cursorInst_s* cursor) {
  constexpr float kSeedHoleHeightRange = 0.6f;  // 0x820CC430
  cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(cursor);
  if (marker == nullptr) {
    return true;
  }
  const avatarInst_s* markerAvatar = marker->tokens[0];
  const float height = cursor::cursorInstGetPos(cursor)->y;
  if (!(std::fabs(entity::CursorAvatarOf(markerAvatar)->bumpHighest - height) < kSeedHoleHeightRange)) {
    return false;
  }
  return std::fabs(height - entity::CursorAvatarOf(markerAvatar)->bumpLowest) < kSeedHoleHeightRange;
}

}  // namespace

// _entityAvatarPinataSpadeSendHit(spade, force): a hit on the target the hit was prepared on: a target of tag 402
// takes it only with a head of level 5 (else the cursor is told); then, on the host when the cursor is this box's (or
// forced), the target gets the impact of the spade's handle (an actor whose strategy has the hit interrupt pending is
// left alone, others keep the cursor's session key) and the scene hears it was smashed once the tutorial is released.
// The cursor hears of the hit (131); a client whose cursor is this box's sends it on.
void _entityAvatarPinataSpadeSendHit(avatarInst_s* spade, uint32_t force) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  avatarInst_s* target = part->target;
  bool hit = true;
  if (target == nullptr || target != part->hitPrep.target.get()) {
    hit = false;
  } else if (target->_pinata.tag == kTagHardTarget && static_cast<uint32_t>(part->parts.head.level) < kHardTargetHeadLevel) {
    hit = false;
    cursor::cursorInstRunCallout(part->parentCursor, target, kCalloutHeadTooSmall, spade);
  } else if (pinataobj::pinataobjGetInteractionPossible(target) != 0 && !IsClient() && (IsLocal(part->parentCursor) || force != 0)) {
    ml::mlVec pos;
    avatar::avatarPosGet(spade, &pos);
    if (part->parts.handle.avatar.get() == nullptr) {
      return;
    }
    avatarInst_s* struck = part->target;
    const uint32_t handle = static_cast<uint32_t>(part->parts.handle.level);
    if (obj::objInstIsDerivedFrom(avatar_support::AsObj(struck), kDefIdActor) != 0) {
      const auto* strategy = reinterpret_cast<const entityStrategyPinataAnimalInst_s*>(ActorPart(struck)->strategy.get());
      if ((strategy->_interrupt.unhandledInterruptMask.subMasks[0] & kInterruptHit) != 0) {
        return;
      }
      PinataActorPart(struck)->talkToPlayerData.sessionKey = cursor::cursorInstGetSessionKey(part->parentCursor);
    }
    SendImpact(spade, &pos, handle);
    if (ui::uiTutorialGetReleased() != 0) {
      support::supportPinataMsg_BroadcastToScene_AvatarSmashed(part->target);
    }
  }
  if (hit || IsClient()) {
    ToolEvent(spade, kCalloutHit);
  }
  if (IsClient() && hit) {
    cursor::cursorInst_s* cursor = part->parentCursor;
    if (IsLocal(cursor)) {
      SendToolAction(cursor, spade, kToolActionHit);
    }
  }
}
DETIP_NATIVE(sub_823692B0, _entityAvatarPinataSpadeSendHit);

// _entityAvatarPinataSpadeSendTap(spade, force, send): a tap on the target the hit was prepared on: on the host, when
// the cursor is this box's (or forced), the target gets a tap impact (part 9); the cursor hears of the tap (135); a
// client whose cursor is this box's sends it on when asked.
void _entityAvatarPinataSpadeSendTap(avatarInst_s* spade, uint32_t force, uint32_t send) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  avatarInst_s* target = part->target;
  if (target == nullptr || target != part->hitPrep.target.get() || pinataobj::pinataobjGetInteractionPossible(target) == 0) {
    return;
  }
  if (!IsClient() && (IsLocal(part->parentCursor) || force != 0)) {
    ml::mlVec pos;
    avatar::avatarPosGet(spade, &pos);
    SendImpact(spade, &pos, kImpactTap);
  }
  ToolEvent(spade, kCalloutTap);
  if (IsClient()) {
    cursor::cursorInst_s* cursor = part->parentCursor;
    if (IsLocal(cursor) && send != 0) {
      SendToolAction(cursor, spade, kToolActionTap);
    }
  }
}
DETIP_NATIVE(sub_82369480, _entityAvatarPinataSpadeSendTap);

// _entityAvatarPinataSpadeWhackSurface(spade, sphere): a whack of the ground when the spade can hit (the cursor hears
// 137, else 138): on the host the garden's surface is dug with the pond hole's brush (mode 4); a client whose cursor is
// this box's sends it as tool action 2.
void _entityAvatarPinataSpadeWhackSurface(avatarInst_s* spade, const ml::mlVec* sphere) {
  if (entityAvatarPinataSpade_meCanSpadeHitTap(spade, 0u, 1u) == 0) {
    ToolEvent(spade, kCalloutNoWhack);
    return;
  }
  ToolEvent(spade, kCalloutWhack);
  if (!IsClient()) {
    diggablesurface::diggablesurfaceInst_s* surface = GardenDiggableSurface(spade);
    if (surface != nullptr) {
      const entityAvatarPinataSpadePondHole_s& pond = Spade(spade)->pondHole;
      const float depth = pond.depth;
      const float radius = pond.radius;
      diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, sphere, radius, depth, depth, 4u, 1u, 0u, 0u, 1u, 1u);
    }
  }
  if (IsClient()) {
    cursor::cursorInst_s* cursor = Cursor(spade);
    if (IsLocal(cursor)) {
      cursor::cursorNetSyncSendToolAction(cursor, kToolActionWhack, nullptr, sphere, nullptr, 0u, 0u);
    }
  }
}
DETIP_NATIVE(sub_823697C8, _entityAvatarPinataSpadeWhackSurface);

// entityAvatarPinataSpade_meScytheGrass(spade, pos): when the spade can hit, the grass of the garden's surface cut
// around pos (the pond hole's radius and 4.5): the cursor hears 134 on dried ground or 133 on long grass, and the brush
// is applied here and sent to the session (only on the host while a live session runs). The surface counts its tags
// again.
void entityAvatarPinataSpade_meScytheGrass(avatarInst_s* spade, const ml::mlVec* pos) {
  if (entityAvatarPinataSpade_meCanSpadeHitTap(spade, 0u, 1u) == 0) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* surface = GardenDiggableSurface(spade);
  if (surface == nullptr) {
    return;
  }
  const int32_t tag = Spade(spade)->surface;
  if (tag == kSurfaceHardSoil) {
    ToolEvent(spade, kCalloutScytheHardSoil);
  } else if (tag == kSurfaceLongGrass) {
    ToolEvent(spade, kCalloutScytheLongGrass);
  }
  if (!IsHosting() && game::gameLiveSessionIsActive(0u) != 0) {
    return;
  }
  const float radius = Spade(spade)->pondHole.radius + kScytheReach;
  diggablesurface::meApplyGrassBrush(surface, pos->x, pos->z, radius, kGrassBrushMode, kGrassBrushMask, 1u, 0u);
  diggablesurface::meApplyGrassRemoteBrush(pos->x, pos->z, radius, kGrassBrushMode, kGrassBrushMask, 0u);
  surface->tagCountCacheInvalid = 1u;
}
DETIP_NATIVE(sub_823698F8, entityAvatarPinataSpade_meScytheGrass);

// _entityAvatarPinataSpadeFillHole(spade, kind, sphere): kind 0 fills the hole the cursor targets (on the host a seed
// hole, class 29, is told to die; a client whose cursor is this box's sends tool action 6), kind 1 fills the ground at
// the sphere (on the host the surface is raised over the pond hole's reach, mode 3; a client sends tool action 4).
void _entityAvatarPinataSpadeFillHole(avatarInst_s* spade, uint32_t kind, const ml::mlVec* sphere) {
  if (kind < 1) {
    cursor::cursorInst_s* cursor = Cursor(spade);
    avatarInst_s* target = cursor::cursorTargetGetAvatar(cursor::cursorInstGetTarget(cursor));
    if (target == nullptr) {
      return;
    }
    if (IsHosting()) {
      if (target->_pinata.tagClass == kTagClassSeedHole) {
        support::supportPinataMsg_Send_Die(target, 0u, kDieDelay);
      }
      return;
    }
    if (IsLocal(cursor)) {
      cursor::cursorNetSyncSendToolAction(cursor, kToolActionSeedFill, target, nullptr, nullptr, 0u, 0u);
    }
    return;
  }
  if (kind != 1) {
    return;
  }
  if (!IsHosting()) {
    cursor::cursorInst_s* cursor = Cursor(spade);
    if (IsLocal(cursor)) {
      cursor::cursorNetSyncSendToolAction(cursor, kToolActionPondFill, nullptr, sphere, nullptr, 0u, 0u);
    }
    return;
  }
  if (Garden(spade) == nullptr) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* surface = GardenDiggableSurface(spade);
  if (surface == nullptr) {
    return;
  }
  const entityAvatarPinataSpadePondHole_s& pond = Spade(spade)->pondHole;
  const float radius = pond.growth + pond.radius;
  diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, sphere, radius, 0.0f, 0.0f, 3u, 1u, 1u, 0u, 1u, 1u);
}
DETIP_NATIVE(sub_82369D18, _entityAvatarPinataSpadeFillHole);

// _entityAvatarPinataSpadeDigHole(spade, kind, pos): kind 1 digs a pond hole, kind 0 a seed hole, each when the spade
// can (unlocked). On the host a pond hole is dug into the garden's surface (its brush 0.8 of the hole's reach, its
// depth at most 25, between locking and unlocking the surface's fin vertex buffer); a seed hole is made at pos
// (pressed into the surface, placed), unless another lies near or the cursor is out of the marker's heights. Either way
// the hidden item nearest pos is dug up. A client whose cursor is this box's sends it as tool action 3 (pond, with the
// hole's reach) or 5 (seed).
void _entityAvatarPinataSpadeDigHole(avatarInst_s* spade, uint32_t kind, const ml::mlVec* pos) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  if (kind < 1) {
    if (entityAvatarPinataSpade_meCanSpadeDigFillSeedHoles(spade, 0u, 1u) == 0) {
      return;
    }
    if (entityAvatarPinataSpade_meIsAnotherSeedHoleAroundHere(part->parentCursor, pos) != 0) {
      return;
    }
    cursor::cursorInst_s* cursor = part->parentCursor;
    if (!CursorInSeedHoleRange(cursor)) {
      return;
    }
    if (!IsHosting()) {
      if (IsLocal(cursor)) {
        cursor::cursorNetSyncSendToolAction(cursor, kToolActionSeedDig, nullptr, pos, nullptr, 0u, 0u);
      }
      return;
    }
    avatarInst_s* hole = spawn::spawn_supportPinataCreateGeneralEx(spade->scene, pos, nullptr, kTagSeedHole, 0u, 0u, part->seedHole.radius, 1.0f);
    diggablesurface::diggablesurfaceInst_s* surface = GardenDiggableSurface(spade);
    if (surface != nullptr) {
      const auto* mould = static_cast<const db::dbMoldGeometry_s*>(hole->_model.model->runtime->unit19.get());
      if (mould != nullptr) {
        avatar::avatarMtxBuild(hole);
        diggablesurface::diggablesurfaceInstApplyMoldGeometry(surface, mould, &hole->_mtx.basis, nullptr, 0u);
      }
    }
    pinataobj::pinataobjPlaceHere(hole, pos, nullptr);
    TryDigHiddenItem(spade, pos, part->seedHole.radius);
    return;
  }
  if (kind != 1) {
    return;
  }
  if (entityAvatarPinataSpade_meCanSpadeDigFillPondHoles(spade, 0u, 1u) == 0) {
    return;
  }
  if (!IsHosting()) {
    cursor::cursorInst_s* cursor = part->parentCursor;
    if (!IsLocal(cursor)) {
      return;
    }
    const float reach = part->pondHole.growth + part->pondHole.radius;
    cursor::cursorNetSyncSendToolAction(cursor, kToolActionPondDig, nullptr, pos, &reach, 0u, 0u);
    return;
  }
  diggablesurface::diggablesurfaceInst_s* surface = GardenDiggableSurface(spade);
  if (surface != nullptr) {
    const uint32_t index = surface->finIndex;
    diggablesurface::diggablesurfaceFinVertex_s* locked = surface->finLockedData[index];
    diggablesurface::diggableSurfaceLockVB(surface, index, &locked);
    surface->finLockedData[index] = locked;
    const float growth = part->pondHole.growth;
    const float reachDepth = part->pondHole.depth + growth;
    const float depth = std::min(kPondHoleDepthMax, reachDepth);
    const float radius = (part->pondHole.radius + growth) * kPondBrushScale;
    const uint32_t noDigList = part->digList.get() == nullptr ? 1u : 0u;
    diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, pos, radius, depth, depth, 0u, noDigList, 1u, 0u, 1u, 0u);
    diggablesurface::diggableSurfaceUnlockVB(surface, surface->finIndex);
  }
  const float reach = part->pondHole.growth + part->pondHole.radius;
  TryDigHiddenItem(spade, pos, reach);
}
DETIP_NATIVE(sub_82369A10, _entityAvatarPinataSpadeDigHole);

// entityAvatarPinataSpade_meIsAnotherSeedHoleAroundHere(cursor, pos): whether a seed hole (tag 499) lies within the
// reach of the cursor marker's first avatar of pos: the scene's closest one, else any avatar of that tag waiting in the
// scene's insert list within the reach on x and z. The original passes the marker's avatar as the search's unused word,
// which the native signature keeps as a word (0 here).
uint32_t entityAvatarPinataSpade_meIsAnotherSeedHoleAroundHere(cursor::cursorInst_s* cursor, const ml::mlVec* pos) {
  const avatarInst_s* owner = cursor::cursorInstGetMarker(cursor)->tokens[0];
  app::appScene_s* scene = cursor::cursorInstGetScene(cursor);
  const float range = entity::CursorAvatarOf(owner)->size.current;
  if (scene::scenePinataSearchFindClosestPinataTag(scene, nullptr, pos, kTagSeedHole, 0u, nullptr, &kSeedHoleSearch, 0u, range) != nullptr) {
    return 1;
  }
  for (ds::dsLinkedListNode_s* link = scene->obj.insertListSentinel.nextPtr; link != nullptr; link = link->nextPtr) {
    avatarInst_s* avatar = reinterpret_cast<avatarInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(avatarInst_s, avatarListNode));
    if (avatar->_pinata.tag != kTagSeedHole) {
      continue;
    }
    ml::mlVec at;
    avatar::avatarPosGet(avatar, &at);
    const float dx = pos->x - at.x;
    if (dx < -range || dx > range) {
      continue;
    }
    const float dz = pos->z - at.z;
    if (dz < -range) {
      continue;
    }
    if (!(dz > range)) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8236D288, entityAvatarPinataSpade_meIsAnotherSeedHoleAroundHere);

#if DETIP_NATIVE_POINTER_BITS == 32
// The scene's insert list the seed hole search walks is the word the original reads at +1620.
static_assert(offsetof(app::appScene_s, obj) + offsetof(scene::sceneObjWorkspace_s, insertListSentinel) + offsetof(ds::dsLinkedListNode_s, nextPtr) == 1620);
#endif

}  // namespace detip::native::entity
