// replay fingerprint, native only (replay_fingerprint.h).

#include "game/replay/replay_fingerprint.h"

#include <bit>
#include <cstddef>
#include <format>

#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_support.h"
#include "game/app/app_scene.h"
#include "game/app/app_ticker.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/garden/garden_access.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/modding/packets/ground_layer.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/obj/obj.h"
#include "game/player/player_access.h"
#include "game/player/player_types.h"
#include "game/replay/replay_stream.h"
#include "game/scene/scene_types.h"

namespace detip::native::replay {

namespace {

constexpr std::string_view kSystemNames[kFingerprintSystems] = {"game", "pinatas", "player", "objects"};

// Takes the state's values system by system: each value goes into its system's hash and, when dumping, onto the line
// of the object it belongs to. Compute and Dump go through the same walk, so a dump always shows what was hashed.
class Collector {
 public:
  explicit Collector(std::string* dump) : dump_(dump) {}

  // A new object of a system, named for the dump.
  void Begin(FingerprintSystem system, std::string_view name) {
    system_ = static_cast<size_t>(system);
    if (dump_ != nullptr) {
      *dump_ += std::format("{} {}:", kSystemNames[system_], name);
    }
  }
  void End() {
    if (dump_ != nullptr) {
      *dump_ += '\n';
    }
  }

  void U32(std::string_view name, uint32_t value) {
    hashes_[system_].Add(value);
    if (dump_ != nullptr) {
      *dump_ += std::format(" {}={}", name, value);
    }
  }
  void F32(std::string_view name, float value) {
    hashes_[system_].Add(std::bit_cast<uint32_t>(value));
    if (dump_ != nullptr) {
      *dump_ += std::format(" {}={:.9g}", name, value);
    }
  }
  void Vec(std::string_view name, const ml::mlVec& value) {
    hashes_[system_].Add(std::bit_cast<uint32_t>(value.x));
    hashes_[system_].Add(std::bit_cast<uint32_t>(value.y));
    hashes_[system_].Add(std::bit_cast<uint32_t>(value.z));
    if (dump_ != nullptr) {
      *dump_ += std::format(" {}=({:.9g},{:.9g},{:.9g})", name, value.x, value.y, value.z);
    }
  }
  void Quat(std::string_view name, const ml::mlQuat& value) {
    hashes_[system_].Add(std::bit_cast<uint32_t>(value.x));
    hashes_[system_].Add(std::bit_cast<uint32_t>(value.y));
    hashes_[system_].Add(std::bit_cast<uint32_t>(value.z));
    hashes_[system_].Add(std::bit_cast<uint32_t>(value.w));
    if (dump_ != nullptr) {
      *dump_ += std::format(" {}=({:.9g},{:.9g},{:.9g},{:.9g})", name, value.x, value.y, value.z, value.w);
    }
  }

  void CountObject() { ++objects_; }

  Fingerprint Result() const {
    Fingerprint print;
    for (size_t i = 0; i < kFingerprintSystems; ++i) {
      print.systems[i] = hashes_[i].Value();
    }
    print.objects = objects_;
    return print;
  }

 private:
  std::string* dump_;
  size_t system_ = 0;
  Hash32 hashes_[kFingerprintSystems];
  uint32_t objects_ = 0;
};

// An object's name: its class, its tag and its game id (the number, the box that made it and its save), which stay the
// same from run to run, and its place in its scene's list.
std::string ObjectName(uint32_t unit, uint32_t index, const obj::objInst_s& object) {
  const obj::gameIdComplete_s& id = object._id.complete;
  return std::format("scene{}#{} def{} tag{} id{}.{}.{}", unit, index, object.defId, object.tag, id.id, id.key, id.save);
}

void CollectGame(Collector& collector) {
  collector.Begin(FingerprintSystem::kGame, "clock");
  const gl::glTickerWorkspace_s* ticker = gl::glTickerGetWorkspace();
  collector.F32("secs", ticker->secs);
  collector.U32("count", static_cast<uint32_t>(ticker->count));
  collector.F32("remainder", ticker->remainder);
  collector.U32("ticks", app::appGetTickCount());
  collector.F32("gameSecs", app::appGetGameSeconds());
  collector.U32("seed", *ml::mlRndGetGlobalPtr());
  collector.End();
  const app::appSceneWorkspace_s* workspace = app::appSceneGetWorkspace();
  for (uint32_t unit = 0; unit < app::kAppSceneUnitCount; ++unit) {
    const app::appSceneUnit_s& sceneUnit = workspace->scenes[unit];
    const app::appScene_s* scene = sceneUnit.scene;
    if (scene == nullptr) {
      continue;
    }
    collector.Begin(FingerprintSystem::kGame, std::format("scene{}", unit));
    collector.U32("id", static_cast<uint32_t>(sceneUnit.id));
    collector.U32("unload", static_cast<uint32_t>(sceneUnit.unload));
    collector.U32("ticks", scene->timer.elapsedTicks);
    collector.F32("total", scene->timer.elapsedTotalSecs);
    collector.F32("scale", scene->timer.scale);
    collector.End();
  }
}

void CollectActor(Collector& collector, const avatar::avatarInst_s& avatar) {
  const actor::actorInst_s* part = actor::ActorOf(&avatar);
  const actor::actorStrategyInst_s* strategy = part->strategy;
  collector.U32("strategy", strategy != nullptr ? strategy->strategyId : 0);
  collector.U32("previous", strategy != nullptr ? strategy->previousStrategyId : 0);
  const actor::actorBodyInst_s* body = part->body;
  collector.U32("state", body != nullptr ? body->_state.id : 0);
  const actor::actorMindInst_s* mind = part->mind;
  uint32_t goal = 0;
  uint32_t goals = 0;
  if (mind != nullptr) {
    const ds::dsLinkedListNode_s* current = mind->_goal.current;
    if (current != nullptr && current != &mind->_goal.sentinel) {
      goal = reinterpret_cast<const actor::actorMindGoal_s*>(current)->id;
    }
    for (const ds::dsLinkedListNode_s* node = mind->_goal.sentinel.nextPtr; node != nullptr && node != &mind->_goal.sentinel && goals < 64; node = node->nextPtr) {
      ++goals;
    }
  }
  collector.U32("goal", goal);
  collector.U32("goals", goals);
}

void CollectAvatars(Collector& collector) {
  const app::appSceneWorkspace_s* workspace = app::appSceneGetWorkspace();
  for (uint32_t unit = 0; unit < app::kAppSceneUnitCount; ++unit) {
    app::appScene_s* scene = workspace->scenes[unit].scene;
    if (scene == nullptr) {
      continue;
    }
    uint32_t index = 0;
    for (ds::dsLinkedListNode_s* node = scene->obj.avatarListSentinel.nextPtr; node != nullptr; node = node->nextPtr, ++index) {
      const avatar::avatarInst_s& avatar = *avatar::avatarInstFromListNode(node);
      const bool actor = obj::objInstIsDerivedFrom(&avatar.objectInstance, actor::kDefIdActor) != 0;
      collector.CountObject();
      collector.Begin(actor ? FingerprintSystem::kPinatas : FingerprintSystem::kObjects, ObjectName(unit, index, avatar.objectInstance));
      collector.U32("def", avatar.objectInstance.defId);
      collector.U32("tag", avatar.objectInstance.tag);
      collector.U32("id", (uint32_t{avatar.objectInstance._id.complete.id} << 16) | (uint32_t{avatar.objectInstance._id.complete.key} << 8) | avatar.objectInstance._id.complete.save);
      collector.U32("deleting", avatar.deleteListNode.prevPtr != nullptr ? 1 : 0);
      collector.Vec("pos", avatar.position);
      collector.Quat("orient", avatar.orientation);
      collector.Vec("scale", avatar.scale);
      collector.U32("pinataTag", static_cast<uint32_t>(avatar._pinata.tag));
      collector.F32("age", avatar._pinata.age);
      if (actor) {
        CollectActor(collector, avatar);
        if (const uint32_t variant = modding::variants::VariantFingerprint(&avatar); variant != 0) {
          collector.U32("variant", variant);  // only then: without mods a fingerprint is what it was
        }
      }
      collector.End();
    }
  }
}

// The mods' ground of each garden, and a line only where some lies: without mods a fingerprint is what it was.
void CollectGround(Collector& collector) {
  const app::appSceneWorkspace_s* workspace = app::appSceneGetWorkspace();
  for (uint32_t unit = 0; unit < app::kAppSceneUnitCount; ++unit) {
    const app::appScene_s* scene = workspace->scenes[unit].scene;
    if (scene == nullptr || scene->game == nullptr) {
      continue;
    }
    if (const uint32_t surfaces = modding::packets::GroundFingerprint(garden::gardenMainGetLinkedDiggableSurface(scene->game->garden)); surfaces != 0) {
      collector.Begin(FingerprintSystem::kObjects, std::format("ground{}", unit));
      collector.U32("surfaces", surfaces);
      collector.End();
    }
  }
}

void CollectPlayer(Collector& collector) {
  const player::playerInst_s* player = player::playerWorkspaceGetLocalPlayer();
  collector.Begin(FingerprintSystem::kPlayer, "local");
  collector.U32("present", player != nullptr ? 1 : 0);
  if (player != nullptr) {
    collector.U32("credits", player->credits);
    collector.U32("points", player->points);
    collector.U32("pending", player->pendingPoints);
    collector.U32("level", player->level);
    collector.U32("category", player->category);
    collector.U32("permissions", player->permissions);
    collector.F32("played", player->time.playedPinataSecs);
    collector.F32("playedReal", player->time.playedRealSecs);
    collector.U32("hours", player->playedHours);
    collector.U32("days", player->playedDays);
  }
  collector.End();
  const app::appSceneWorkspace_s* workspace = app::appSceneGetWorkspace();
  for (uint32_t unit = 0; unit < app::kAppSceneUnitCount; ++unit) {
    const app::appScene_s* scene = workspace->scenes[unit].scene;
    if (scene == nullptr || scene->game == nullptr || scene->game->garden == nullptr) {
      continue;
    }
    collector.Begin(FingerprintSystem::kPlayer, std::format("garden{}", unit));
    collector.F32("played", scene->game->garden->playedSecs);
    collector.End();
  }
}

void Collect(Collector& collector) {
  CollectGame(collector);
  CollectAvatars(collector);
  CollectGround(collector);
  CollectPlayer(collector);
}

}  // namespace

std::string_view FingerprintSystemName(FingerprintSystem system) {
  const size_t index = static_cast<size_t>(system);
  return index < kFingerprintSystems ? kSystemNames[index] : std::string_view("unknown");
}

uint16_t Fingerprint::Combined() const {
  Hash32 hash;
  for (const uint32_t value : systems) {
    hash.Add(value);
  }
  const uint32_t value = hash.Value();
  return static_cast<uint16_t>(value ^ (value >> 16));
}

Fingerprint FingerprintTake() {
  Collector collector(nullptr);
  Collect(collector);
  return collector.Result();
}

std::string FingerprintDump() {
  std::string dump;
  Collector collector(&dump);
  Collect(collector);
  return dump;
}

}  // namespace detip::native::replay
