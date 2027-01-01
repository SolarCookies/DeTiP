// debug watch, native only (debug_watch.h).

#include "game/debug/debug_watch.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/number_text.h"
#include "game/actor/actor_body.h"
#include "game/anim/anim_types.h"
#include "game/app/app_access.h"
#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/debug/debug_number.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path_types.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_support.h"
#include "game/garden/garden.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scene/scene_types.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// A species watched: its tag, the seconds between two lines and when the next is due.
struct Watch {
  int32_t tag = 0;
  double step = 0.0;
  platform::Ticks due = 0;
};

// The ground an animal covered since its last line, frame by frame, and the ground its clips asked for: the same for an
// animal whose feet do not slide.
struct Travel {
  ml::mlVec last{};  // where it was the frame before
  float across = 0.0f;
  float up = 0.0f;
  float clipAcross = 0.0f;
  float clipUp = 0.0f;
};

struct State {
  std::vector<Watch> watches;
  platform::Ticks start = 0;                      // the game clock as the list was given
  std::unordered_map<uint32_t, Travel> travels;  // by the avatar's unique id
};

State& Watched() {
  static State state;
  return state;
}

bool ReadEntry(std::string_view entry, Watch& watch) {
  const size_t colon = entry.find(':');
  return colon != std::string_view::npos && ReadNumber(entry.substr(0, colon), watch.tag) && ReadNumber(entry.substr(colon + 1), watch.step) && watch.step >= 0.0;
}

// The name without the part before its underscore ("actorBodyStateId_Stand" is "Stand").
std::string_view ShortName(const char* name) {
  const std::string_view whole = name != nullptr ? name : "none";
  const size_t underscore = whole.find('_');
  return underscore != std::string_view::npos ? whole.substr(underscore + 1) : whole;
}

bool IsPathState(std::string_view name) {
  return name == "Pinata_FlyPath" || name == "Pinata_WalkPath" || name == "Pinata_Climb";
}

// The path state's part of the line: its mode, the node it is on, the next, and how fast its clip may play.
std::string PathText(entity::entityBodyPinataInst_s* body, actor::actorStateInst_s* controller) {
  const entity::entityStatePinataPathInst_s* const state = entity::PathStateOf(controller);
  const entity::entityBodyPinataPath_s* const path = entity::PathStackTop(body);
  return std::format(", path mode {} node {} next {} nodes {}", state->mode, path != nullptr ? path->currentNodeIdx : -1, state->nextNodeIdx, state->nodeCount);
}

// The way the animal faces, about the up axis (0 along z, a quarter turn along x).
float Heading(const avatar::avatarInst_s* avatar) {
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(avatar, &rotation);
  return rotation.y;
}

// This frame's step added to the animal's travel.
Travel& Follow(avatar::avatarInst_s* avatar) {
  ml::mlVec at;
  avatar::avatarPosGet(avatar, &at);
  const auto [entry, first] = Watched().travels.try_emplace(avatar::avatarInstGetUniqueId(avatar), Travel{.last = at});
  Travel& travel = entry->second;
  travel.across += std::hypot(at.x - travel.last.x, at.z - travel.last.z);
  travel.up += at.y - travel.last.y;
  travel.last = at;
  ml::mlVec asked{};
  if (avatar::avatarAnimGetMoveDelta(avatar, &asked) != 0) {
    travel.clipAcross += std::hypot(asked.x, asked.z);
    travel.clipUp += asked.y;
  }
  return travel;
}

void LogOne(const Watch& watch, avatar::avatarInst_s* avatar, Travel& travel) {
  entity::entityStrategyPinataAnimalInst_s* const strategy = entity::strategy::ActorStrategy(avatar);
  actor::actorBodyInst_s* const body = entity::strategy::Body(strategy);
  const std::string_view stateName = ShortName(actor::actorBodyStateIdGetName(body->_state.id));
  const bool onPath = body->_state.controller != nullptr && IsPathState(stateName);
  const char* const clip = avatar::avatarAnimGetAnimationNameForStream(avatar, 0);
  const double seconds = static_cast<double>(platform::GameNow() - Watched().start) / static_cast<double>(platform::kTicksPerSecond);
  platform::LogInfo("debug: --watch-pinata {:.2f}: tag {} id {:x} at ({:.2f}, {:.2f}, {:.2f}), went {:.3f} across {:.3f} up (its clips {:.3f} and {:.3f}), facing {:.2f}, {} sub state {}, {}{}, clip {} at {:.3f} of {:.2f} s", seconds, watch.tag, avatar::avatarInstGetUniqueId(avatar), travel.last.x, travel.last.y, travel.last.z, travel.across, travel.up, travel.clipAcross, travel.clipUp, Heading(avatar), ShortName(entity::custom::NameOf(static_cast<int32_t>(strategy->_strategy.strategyId)).c_str()), strategy->subState, stateName, onPath ? PathText(entity::EntityPinataBodyOf(body), body->_state.controller) : std::string(), clip != nullptr ? clip : "none", avatar::avatarAnimGetStreamCycle(avatar), avatar::avatarAnimGetStreamCycleTime(avatar, 0));
  travel = {.last = travel.last};
}

// The species' animals followed, and logged when their line is due.
void FollowSpecies(const Watch& watch, app::appScene_s* scene, bool due) {
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->deleteListNode.prevPtr == nullptr && avatar->_pinata.tag == watch.tag && avatar->_pinata.tagClass == 0) {
      Travel& travel = Follow(avatar);
      if (due) {
        LogOne(watch, avatar, travel);
      }
    }
  }
}

// The numbers of the body's flags that are set ("13 99").
std::string FlagsText(actor::actorBodyInst_s* body) {
  const pinataactor::pinataactorBodyInst_s* const pinata = pinataactor::PinataBodyOf(body);
  std::string text;
  for (size_t i = 0; i < std::size(pinata->flags); ++i) {
    if (pinata->flags[i] != 0) {
      text += std::format("{}{}", text.empty() ? "" : " ", i);
    }
  }
  return text;
}

std::string StrategyName(int32_t strategy) {
  return std::string(ShortName(entity::custom::NameOf(strategy).c_str()));
}

constexpr int32_t kStrategyRoamSubGarden = 1192;

// The ground round an animal as the search for a spot to go to sees it: how many places there are within a few steps, how many
// of them each of the search's tests refuses, and the size of the animal.
std::string GroundText(const avatar::avatarInst_s* animal) {
  constexpr float kReach = 96.0f;
  const astar::aStarData_s* const grid = animal->scene->aStar.data;
  if (grid == nullptr) {
    return "no grid";
  }
  const astar::aStarSurfaceTable_s* const surfaces = &animal->_pathObject.pathObject->aStarInstance->surfaces;
  ml::mlVec at;
  avatar::avatarPosGet(animal, &at);
  int32_t places = 0, solid = 0, occupied = 0, unclear = 0, costly = 0, tight = 0, open = 0;
  std::map<int32_t, int32_t> refused;  // the grounds of the places that are only closed by what they are
  float tightest = 0.0f;
  for (int32_t i = 0; i < grid->numberOfNodes; ++i) {
    const astar::aStarNodeData_s& node = *astar::Node<astar::aStarNodeData_s>(grid, i);
    if (std::hypot(node.position.x - at.x, node.position.z - at.z) > kReach) {
      continue;
    }
    ++places;
    solid += astar::SolidCount(&node) != 0;
    occupied += astar::OccupancyCount(&node) != 0;
    const bool clear = astar::aStarDataIsNodeClear(grid, i, surfaces);
    unclear += !clear;
    if (!clear && astar::SolidCount(&node) == 0 && astar::OccupancyCount(&node) == 0) {
      ++refused[astar::SurfaceOf(&node)];
    }
    open += clear && !(node.extraCostScale > 1.0f);
    costly += node.extraCostScale > 1.0f;
    if (node.freeSpaceRadius != 0.0f) {
      ++tight;
      tightest = tightest == 0.0f ? node.freeSpaceRadius : std::min(tightest, node.freeSpaceRadius);
    }
  }
  std::string grounds;
  for (const auto& [ground, count] : refused) {
    grounds += std::format(" {}:{}", ground, count);
  }
  const actor::actorBodyInst_s* const body = actor::ActorOf(animal)->body;
  return std::format("({:.1f}, {:.1f}), its radius {:.1f} at scale {:.2f}: of {} places within {:.0f}, {} solid, {} occupied, {} not clear for it, {} costly, {} with little space (least {:.1f}), {} open; grounds closed to it:{}", at.x, at.z, body->radius, animal->scale.z, places, kReach, solid, occupied, unclear, costly, tight, tightest, open, grounds.empty() ? " none" : grounds);
}

}  // namespace

bool debugWatchConfigure(std::string_view list) {
  State& state = Watched();
  state = {};
  state.start = platform::GameNow();
  if (list.empty()) {
    return true;
  }
  std::vector<Watch> read;
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Watch watch;
    if (!ReadEntry(list.substr(at, end - at), watch)) {
      return false;
    }
    read.push_back(watch);
    at = end + 1;
  }
  state.watches = std::move(read);
  return true;
}

void debugWatchTick() {
  State& state = Watched();
  if (state.watches.empty()) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  const platform::Ticks now = platform::GameNow();
  for (Watch& watch : state.watches) {
    const bool due = now >= watch.due;
    if (due) {
      watch.due = now + static_cast<platform::Ticks>(watch.step * static_cast<double>(platform::kTicksPerSecond));
    }
    FollowSpecies(watch, scene, due);
  }
}

void debugWatchStrategy(const avatar::avatarInst_s* animal, int32_t strategy, int32_t previous) {
  const std::vector<Watch>& watches = Watched().watches;
  if (std::ranges::none_of(watches, [animal](const Watch& watch) { return watch.tag == animal->_pinata.tag; })) {
    return;
  }
  platform::LogInfo("debug: --watch-pinata: tag {} id {:x} starts {} ({}) after {} ({}), body flags {}", animal->_pinata.tag, avatar::avatarInstGetUniqueId(animal), StrategyName(strategy), strategy, StrategyName(previous), previous, FlagsText(actor::ActorOf(animal)->body));
  if (strategy == kStrategyRoamSubGarden || previous == kStrategyRoamSubGarden) {
    platform::LogInfo("debug: --watch-pinata: tag {} id {:x} stands at {}", animal->_pinata.tag, avatar::avatarInstGetUniqueId(animal), GroundText(animal));
  }
}

}  // namespace detip::native::debug
