// entity_body_pinata_surfacemonitor, native: the pinata body's surface monitor (the safe surface it was last on), the
// sweet n sour meter's tick and the garden paving a pinata lights.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_surfacemonitor.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_sweetnsourmeter.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"
#include "game/support/support_pinata_sweet.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_types.h"

namespace detip::native::entity {

using namespace bodypinata;

namespace {

// The body flags the monitors use (the flag's number from +0x410).
constexpr uint32_t kFlagOffSafeSurface = 9;      // +0x419: set once the surface timer runs out
constexpr uint32_t kFlagAirborne = 22;           // +0x426
constexpr uint32_t kFlagOnPath = 52;             // +0x444
constexpr uint32_t kFlagSweetNSourMode0 = 133;   // +0x495 to +0x497: the meter's mode is at most 0, 1 or 2
constexpr uint32_t kFlagNoPavingA = 22;          // +1062 (the airborne flag)
constexpr uint32_t kFlagNoPavingB = 116;         // +1156
constexpr uint32_t kFlagNoPavingC = 56;          // +1096
constexpr float kSurfaceTime = 10.0f;            // 8210A9F4
constexpr uint32_t kPreferenceSafe = 2;
constexpr uint32_t kMsgSweetNSourMeterMode = 541;

// The paving grid: 32 by 32 cells, 16 units each, starting 6 A* cells after the A* grid and 256 units before the
// origin; two kinds of pinata find their slabs by their position.
constexpr uint32_t kGardenGridSize = 32;
constexpr int32_t kGridMargin = 6;
constexpr int32_t kTagByPosition = 38;
constexpr int32_t kTagByPosition2 = 29;
constexpr float kGridOffset = 256.0f;  // 0x821611CC
constexpr float kGridScale = 0.0625f;  // 0x821611C8
constexpr uint32_t kFirstPavingTag = 1441;

// The garden's paving slab of a grid cell, null outside the grid or without one that lights.
avatar::avatarInst_s* LightingSlab(const garden::gardenMain_s* garden, int32_t x, int32_t z) {
  if (x < 0 || z < 0 || x >= static_cast<int32_t>(kGardenGridSize) || z >= static_cast<int32_t>(kGardenGridSize)) {
    return nullptr;
  }
  avatar::avatarInst_s* slab = garden::gardenMainGetPavingSlab(garden, static_cast<uint32_t>(x), static_cast<uint32_t>(z));
  if (slab == nullptr || entityAvatarPinataPavingGetLights(slab) == 0) {
    return nullptr;
  }
  return slab;
}

}  // namespace

// A slab the pinata no longer stands on counted down, going out at 0: its model's light cleared, its juice back to its
// disco colour (by its colour index and tag, from tag 1441). Native only: meUpdatePaving and meSceneRemove inline it.
void entityBodyPinata_meReleasePavingSlab(avatar::avatarInst_s* slab) {
  uint32_t* lit = entityAvatarPinataPavingGetLitCount(slab);
  const uint32_t count = *lit - 1;
  *lit = count;
  if (count != 0) {
    return;
  }
  model::modelInst_s* light = slab->_model.draw;
  if (light != nullptr) {
    model::modelInstClearPavingLight(light);
  }
  const uint32_t colour = entityAvatarPinataPavingGetDiscoColour(entityAvatarPinataPavingGetColourIndex(slab) + static_cast<uint32_t>(TagOf(slab)) - kFirstPavingTag);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(slab);
  if (juice != nullptr) {
    juice->colour.rgb = colour;
  }
}

// entityBodyPinataSurfaceMonitorTick(body): unless the pinata is a decoy or has no path search, its surface watch:
// while it is not on a surface of preference 2 (or body flag 22 or 52 is set) flag 9 clears and the surface timer
// restarts at 10, and without flag 52 its position, when the A* data calls it safe, is kept as the last safe one;
// otherwise the timer runs down and flag 9 is set when it runs out.
void entityBodyPinataSurfaceMonitorTick(entityBodyPinataInst_s* body) {
  avatar::avatarInst_s* actor = ActorOf(body);
  if (support::supportPinataObjIsDecoy(actor) != 0) {
    return;
  }
  if (actor->_pathObject.pathObject->aStarInstance == nullptr) {
    return;
  }
  bool off = support::supportPinataActorIsOnSurfaceWithPreference(actor, kPreferenceSafe) == 0;
  if (Flag(body, kFlagAirborne) != 0) {
    off = true;
  }
  entityBodyPinataSurfaceMonitor_s& monitor = body->_surfaceMonitor;
  if (Flag(body, kFlagOnPath) != 0 || off) {
    Flag(body, kFlagOffSafeSurface) = 0;
    monitor.onExcludedSurfaceTimer = kSurfaceTime;
    if (Flag(body, kFlagOnPath) != 0) {
      return;
    }
    ml::mlVec position;
    avatar::avatarPosGet(actor, &position);
    if (support::supportPinataAStarIsWpSafeForActorX(actor, &position, 0u) == 0) {
      return;
    }
    monitor.lastKnownSafeWp = position;
    return;
  }
  if (std::bit_cast<uint32_t>(monitor.onExcludedSurfaceTimer) == 0) {
    return;
  }
  if (RunDown(monitor.onExcludedSurfaceTimer, actor) == 0.0f) {
    Flag(body, kFlagOffSafeSurface) = 1;
  }
}
DETIP_NATIVE(sub_8238A168, entityBodyPinataSurfaceMonitorTick);

// entityBodyPinataSurfaceMonitor_Serialise(stream, surfaceMonitor): the surface monitor (16 bytes):
// onExcludedSurfaceTimer, lastKnownSafeWp. Returns 1.
int32_t entityBodyPinataSurfaceMonitor_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataSurfaceMonitor_s* surfaceMonitor) {
  using namespace serialise;
  SetSize<entityBodyPinataSurfaceMonitor_s>(stream);
  RWFloat(stream, &surfaceMonitor->onExcludedSurfaceTimer, "onExcludedSurfaceTimer");
  SerialiseMember(stream, &surfaceMonitor->lastKnownSafeWp, "lastKnownSafeWp", kNodeVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_8238A288, entityBodyPinataSurfaceMonitor_Serialise);

// entityBodyPinataSweetNSourMeterTick(body, meter): on the box that owns the pinata (and unless the meters are frozen),
// the newest meter event's timer runs down while the current zone lets it; when it runs out the event's value steps one
// toward 0, and the event goes when it gets there, else its timer starts again. Body flags 133 to 135 say the mode is
// at most 0, 1 or 2; a change of mode is told to the actor (message 541: the old and the new mode), sent on when this
// box hosts, and the juice's effects follow. The meter's value is recalculated with the actor as the instance whose
// dirty flags it sets, as the original does.
void entityBodyPinataSweetNSourMeterTick(entityBodyPinataInst_s* body, entityBodyPinataSweetNSourMeter_s* meter) {
  avatar::avatarInst_s* actor = ActorOf(body);
  const int32_t previousMode = meter->currentMode;
  if (IsLocal(actor) && meter->events.top != meter->events.base && ui::uiTutorialGetFrozen() == 0) {
    auto* last = reinterpret_cast<entityBodyPinataMeterEvent_s*>(meter->events.top.get() - meter->events.blockSize);
    const entityBodyPinataMeterMode_s& zone = meter->zoneTable->modes[previousMode];
    if (zone.holdsEvents == 0 && std::bit_cast<uint32_t>(last->timer) != 0) {
      if (RunDown(last->timer, actor) == 0.0f) {
        const int32_t value = last->value;
        if (value > 0) {
          last->value = value - 1;
        } else if (value < 0) {
          last->value = value + 1;
        }
        if (last->value == 0) {
          ds::dsList2RemoveBlock(&meter->events, last);
        } else {
          last->timer = static_cast<float>(support::supportPinataSweetNSourMeterGet()->header.eventTimes[last->eventId]);
        }
      }
    }
    entityBodyPinata_meRecalcSweetNSourMeterValue(actor, meter);
  }
  entityBodyPinataInst_s* actorBody = BodyOfActor(actor);
  const int32_t bodyMode = entityBodyPinataSweetNSourMeterGetMode(actorBody);
  Flag(actorBody, kFlagSweetNSourMode0 + 0) = bodyMode <= 0 ? 1 : 0;
  Flag(actorBody, kFlagSweetNSourMode0 + 1) = bodyMode <= 1 ? 1 : 0;
  Flag(actorBody, kFlagSweetNSourMode0 + 2) = bodyMode <= 2 ? 1 : 0;
  const int32_t mode = entityBodyPinataSweetNSourMeterGetMode(body);
  if (mode != previousMode) {
    entityMsgHappyMeterMode_s msg{};  // the same old and new mode as the happy meter's message
    msg.msg.id = kMsgSweetNSourMeterMode;
    msg.oldMode = previousMode;
    msg.newMode = mode;
    SendMsg(actor, &msg.msg);
    meter->currentMode = mode;
    if (live::liveSessionInstIsHosting(0u) != 0) {
      pinataactor::pinataactorNetSyncSendTwoFlags(actor, mode == 2 ? 1u : 0u, mode == 1 ? 1u : 0u);
    }
  }
  entityBodyPinataSweetNSourMeter_meUpdateEffects(body, meter);
}
DETIP_NATIVE(sub_8238A3A0, entityBodyPinataSweetNSourMeterTick);

// entityBodyPinata_meUpdatePaving(actor, body, garden) (name proposed): in the current garden, the lighting paving
// slabs the pinata is on: those under its path object's nodes (up to the body's count), or the nine around it for the
// two kinds that go by position; none while it is airborne or held (body flags +1062, +1156, +1096). When they change,
// the new slabs light and each old one counts down, going out at 0.
void entityBodyPinata_meUpdatePaving(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, garden::gardenMain_s* garden) {
  Ptr<avatar::avatarInst_s> slabs[kBodyPavingSlabs];
  if (garden != garden::gardenMainGetGarden()) {
    return;
  }
  const bool grounded = Flag(body, kFlagNoPavingA) == 0 && Flag(body, kFlagNoPavingB) == 0 && Flag(body, kFlagNoPavingC) == 0;
  scene::scenePathObject_s* pathObject = actor->_pathObject.pathObject;
  app::appScene_s* scene = actor->scene;
  uint32_t found = 0;
  const int32_t tag = TagOf(actor);
  for (uint32_t i = 0; i < kBodyPavingSlabs; ++i) {
    slabs[i] = nullptr;
  }
  astar::aStarNodeList_s* cells = pathObject->nodeList;
  const auto* aStar = reinterpret_cast<const astar::aStarDataPP_s*>(scene->aStar.data.get());
  if (cells != nullptr && grounded) {
    if (tag == kTagByPosition || tag == kTagByPosition2) {
      const float x = (actor->position.x + kGridOffset) * kGridScale;
      const float z = (actor->position.z + kGridOffset) * kGridScale;
      const int32_t xCell = fpu::ConvertToInt32TowardZero(x);
      const int32_t zCell = fpu::ConvertToInt32TowardZero(z);
      for (int32_t column = zCell - 1; column <= zCell + 1; ++column) {
        for (int32_t row = xCell - 1; row <= xCell + 1; ++row) {
          avatar::avatarInst_s* slab = LightingSlab(garden, row, column);
          if (slab != nullptr) {
            slabs[found] = slab;
            ++found;
          }
        }
      }
    } else {
      const uint8_t* end = cells->nodeList.top;
      for (const uint8_t* cell = cells->nodeList.base; cell < end; cell += sizeof(uint16_t)) {
        const int32_t node = static_cast<int32_t>(*reinterpret_cast<const uint16_t*>(cell) >> 1);
        if (!(node < aStar->numberOfNodesBase) || !(found < body->pavingCount)) {
          continue;
        }
        int32_t nodeX = 0;
        int32_t nodeZ = 0;
        astar::aStarDataPPGetNodeXZ(&aStar->data, node, &nodeX, &nodeZ, nullptr);
        nodeX -= kGridMargin;
        nodeZ -= kGridMargin;
        avatar::avatarInst_s* slab = LightingSlab(garden, nodeX, nodeZ);
        if (slab != nullptr) {
          slabs[found] = slab;
          ++found;
        }
      }
    }
  }
  if (std::memcmp(body->pavingSlabs, slabs, sizeof(slabs)) == 0) {
    return;
  }
  for (uint32_t i = 0; i < body->pavingCount; ++i) {
    avatar::avatarInst_s* slab = slabs[i];
    if (slab != nullptr) {
      entityAvatarPinataPavingSetLit(slab, 1u, 1u);
    }
  }
  for (uint32_t i = 0; i < body->pavingCount; ++i) {
    avatar::avatarInst_s* slab = body->pavingSlabs[i];
    if (slab != nullptr) {
      entityBodyPinata_meReleasePavingSlab(slab);
    }
  }
  std::memcpy(body->pavingSlabs, slabs, sizeof(slabs));
}
DETIP_NATIVE(sub_82389D98, entityBodyPinata_meUpdatePaving);

}  // namespace detip::native::entity
