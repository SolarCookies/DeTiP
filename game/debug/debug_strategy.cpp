// debug strategy, native only (debug_strategy.h).

#include "game/debug/debug_strategy.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include "core/number_text.h"
#include "game/actor/actor_mind.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cursor/cursor_access.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_demo.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_registry.h"
#include "game/entity/entity_strategy/entity_strategy_custom/strategy_runner.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/garden/garden.h"
#include "game/pinataactor/pinataactor_body_flag_names.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/scene/scene_types.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

namespace custom = entity::custom;

// What an entry's name begins with when it is a body flag to set, not a strategy to start.
constexpr char kFlagMark = '+';

// One strategy to start: the second of the run, the tag of the species and the strategy's name.
struct Start {
  double second = 0.0;
  int32_t tag = 0;
  std::string name;
  std::string waitingFor;  // why it has not started yet, as last logged
};

// An animal the option started, and the strategy it was last seen in.
struct Watched {
  avatar::avatarInst_s* avatar = nullptr;
  int32_t strategy = 0;
};

struct Schedule {
  std::vector<Start> wanted;  // still to start
  std::vector<Watched> watched;
  platform::Ticks start = 0;  // the game clock as the list was given
  bool faultyAdded = false;
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// One entry of the list: "<second>:<tag>:<name>", the name with a colon of its own when it is a mod's. False when it
// does not read.
bool ReadEntry(std::string_view entry, Start& start) {
  const size_t first = entry.find(':');
  const size_t second = first != std::string_view::npos ? entry.find(':', first + 1) : std::string_view::npos;
  if (second == std::string_view::npos || second + 1 == entry.size()) {
    return false;
  }
  const char* const text = entry.data();
  const std::from_chars_result seconds = NumberFromChars(text, text + first, start.second);
  const std::from_chars_result tag = std::from_chars(text + first + 1, text + second, start.tag);
  start.name = entry.substr(second + 1);
  return seconds.ec == std::errc() && seconds.ptr == text + first && tag.ec == std::errc() && tag.ptr == text + second;
}

// The id of a strategy by its name, a program's key or the game's own name; none (1000) for neither.
int32_t StrategyId(const std::string& name) {
  const int32_t id = custom::IdOf(name);
  return id != 0 ? id : static_cast<int32_t>(actor::actorStrategyIdGetIdFromDb(name.c_str()));
}

template <typename Visit>
void ForEachAvatar(app::appScene_s* scene, Visit visit) {
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->deleteListNode.prevPtr == nullptr) {
      visit(avatar);
    }
  }
}

// The living animal of the tag nearest the shown cursor, null for none.
avatar::avatarInst_s* NearestToCursor(app::appScene_s* scene, int32_t tag) {
  cursor::cursorInst_s* const cursor = scene->game != nullptr ? scene->game->cursorTargets.cursorShown.get() : nullptr;
  if (cursor == nullptr) {
    return nullptr;
  }
  const ml::mlVec from = *cursor::cursorInstGetPosition(cursor);
  avatar::avatarInst_s* nearest = nullptr;
  float least = 0.0f;
  ForEachAvatar(scene, [&](avatar::avatarInst_s* avatar) {
    if (avatar->_pinata.tag != tag || avatar->_pinata.tagClass != 0) {
      return;
    }
    const float distance = avatar::avatarPosGetDistanceToPointSqr(avatar, &from);
    if (nearest == nullptr || distance < least) {
      nearest = avatar;
      least = distance;
    }
  });
  return nearest;
}

int32_t StrategyOf(avatar::avatarInst_s* avatar) {
  return static_cast<int32_t>(entity::strategy::ActorStrategy(avatar)->_strategy.strategyId);
}

// One line each time the reason changes.
void LogWaiting(Start& start, const std::string& reason) {
  if (start.waitingFor != reason) {
    platform::LogInfo("debug: --strategy tag {}: {} has to wait: {}; trying again each frame", start.tag, start.name, reason);
    start.waitingFor = reason;
  }
}

// Why the animal cannot start the strategy now, for the log: the first body flag that is not as its entry asks, or else
// what the strategy itself answers.
std::string WhyNot(const entity::entityStrategyPinataAnimalInst_s* strategy, int32_t id) {
  if (strategy->_controller != nullptr) {
    return "a scene control holds it";
  }
  // The game works this flag out only while it asks (meCheckFlags), so here it always reads as not set.
  static const uint32_t kWorkedOut = pinataactor::BodyFlagFind("InSubGarden");
  const entity::entityStrategyPinataSelector_s& selector = strategy->_selector;
  const uint8_t* const flags = reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(entity::strategy::Body(strategy))->flags;
  for (uint32_t i = 0; i < selector.count; ++i) {
    const entity::entityStrategyPinataSelectorEntry_s& entry = selector.table[i];
    if (entry.id != id) {
      continue;
    }
    for (uint32_t flag = 0; flag < entity::kStrategyFlagCount; ++flag) {
      const std::string_view name = pinataactor::BodyFlagName(flag);
      if (!name.empty() && flag != kWorkedOut && ((entry.required[flag] != 0 && flags[flag] == 0) || (entry.forbidden[flag] != 0 && flags[flag] != 0))) {
        return std::format("{} is {}", name, flags[flag] != 0 ? "set" : "not set");
      }
    }
    return selector.runtime[i].repeatFailedTimer > 0.0f ? "it is blocked for it" : "the strategy has nothing to do for it";
  }
  return "there is no such strategy";
}

// Sets the body flag, as the game does to ask something of an animal.
void SetFlag(avatar::avatarInst_s* avatar, std::string_view name) {
  const uint32_t flag = pinataactor::BodyFlagFind(name);
  if (flag == pinataactor::kNoBodyFlag) {
    platform::LogWarn("debug: --strategy: there is no body flag {}", name);
    return;
  }
  reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(entity::strategy::Body(entity::strategy::ActorStrategy(avatar)))->flags[flag] = 1;
  platform::LogInfo("debug: --strategy tag {}: {} is set", avatar->_pinata.tag, name);
}

bool TryStart(app::appScene_s* scene, Start& start) {
  avatar::avatarInst_s* const avatar = NearestToCursor(scene, start.tag);
  if (avatar == nullptr) {
    LogWaiting(start, "there is none in the garden");
    return false;
  }
  if (start.name.front() == kFlagMark) {
    SetFlag(avatar, std::string_view(start.name).substr(1));
    return true;
  }
  entity::entityStrategyPinataAnimalInst_s* const strategy = entity::strategy::ActorStrategy(avatar);
  const std::string before = custom::NameOf(StrategyOf(avatar));
  const int32_t id = StrategyId(start.name);
  if (strategy->_controller != nullptr || entity::entityStrategyPinataSelectorTryToDo(strategy, id, &strategy->_selector) == 0) {
    LogWaiting(start, WhyNot(strategy, id));
    return false;
  }
  platform::LogInfo("debug: --strategy tag {}: its animal goes from {} to {}", start.tag, before, start.name);
  std::vector<Watched>& watched = Wanted().watched;
  std::erase_if(watched, [avatar](const Watched& each) { return each.avatar == avatar; });
  watched.push_back({avatar, StrategyOf(avatar)});
  return true;
}

// The strategies the started animals take after, one line each. An animal that left the scene is let go.
void LogWatched(app::appScene_s* scene) {
  std::vector<Watched>& watched = Wanted().watched;
  if (watched.empty()) {
    return;
  }
  std::vector<Watched> present;
  ForEachAvatar(scene, [&](avatar::avatarInst_s* avatar) {
    const auto it = std::find_if(watched.begin(), watched.end(), [avatar](const Watched& each) { return each.avatar == avatar; });
    if (it == watched.end()) {
      return;
    }
    const int32_t now = StrategyOf(avatar);
    if (now != it->strategy) {
      platform::LogInfo("debug: --strategy tag {}: its animal goes from {} to {}", avatar->_pinata.tag, custom::NameOf(it->strategy), custom::NameOf(now));
    }
    present.push_back({avatar, now});
  });
  watched = std::move(present);
}

}  // namespace

bool debugStrategyConfigure(std::string_view list) {
  std::vector<Start> read;
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Start start;
    if (!ReadEntry(list.substr(at, end - at), start)) {
      return false;
    }
    read.push_back(std::move(start));
    at = end + 1;
  }
  Schedule& schedule = Wanted();
  schedule.wanted = std::move(read);
  schedule.start = platform::GameNow();
  if (!schedule.faultyAdded) {
    schedule.faultyAdded = true;
    custom::AddFaultyProgram();
    custom::SetTrace(true);
  }
  return true;
}

void debugStrategyTick() {
  Schedule& schedule = Wanted();
  if (schedule.wanted.empty() && schedule.watched.empty()) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  LogWatched(scene);
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --romance's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : schedule.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  std::erase_if(schedule.wanted, [scene, elapsed](Start& start) { return elapsed >= static_cast<platform::Ticks>(start.second * static_cast<double>(platform::kTicksPerSecond)) && TryStart(scene, start); });
}

}  // namespace detip::native::debug
