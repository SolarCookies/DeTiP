// debug disintegrate, native only (debug_disintegrate.h).

#include "game/debug/debug_disintegrate.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <vector>

#include "core/number_text.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cursor/cursor_access.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/garden/garden.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_avatar.h"
#include "ml/ml_vec_ops.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// The effect on (supportPinataAvatarHideRemoveToParty's effect word).
constexpr uint32_t kWithEffect = 1;

// The animal strategy a smashed animal falls to pieces and reforms in.
constexpr int32_t kStrategyReconstructing = 1187;

// What happens to the avatar: it breaks up and flies away (--disintegrate), or falls to pieces and reforms
// (--reconstruct), or every avatar of the tag is taken out of the garden for good (--disintegrate with ":gone").
enum class Action : uint8_t { kDisintegrate, kReconstruct, kTakeOut };

constexpr const char* kOptionNames[] = {"--disintegrate", "--reconstruct", "--disintegrate"};

constexpr std::string_view kTakeOutWord = ":gone";
constexpr std::string_view kTakeOutOnceWord = ":gone=";

// One disintegration or reconstruction: the second of the run (fractions allowed, to time it against a screenshot), the
// avatar's tag and what happens to it.
struct Disintegration {
  double second = 0.0;
  int32_t tag = 0;
  Action action = Action::kDisintegrate;
  int32_t onceThere = 0;  // kTakeOut: an avatar of this tag has to be in the garden first (0 for none)
  bool waitingLogged = false;
};

struct Schedule {
  std::vector<Disintegration> wanted;  // still to make, in order of their seconds
  platform::Ticks start = 0;           // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// One entry of the list: "<second>:<tag>", with ":gone" or ":gone=<tag>" after it for a disintegration that takes the
// avatars out. False when it does not read.
bool ReadEntry(std::string_view entry, Disintegration& disintegration) {
  if (disintegration.action == Action::kDisintegrate && entry.ends_with(kTakeOutWord)) {
    disintegration.action = Action::kTakeOut;
    entry.remove_suffix(kTakeOutWord.size());
  } else if (const size_t once = entry.find(kTakeOutOnceWord); disintegration.action == Action::kDisintegrate && once != std::string_view::npos) {
    const std::string_view tag = entry.substr(once + kTakeOutOnceWord.size());
    const std::from_chars_result read = std::from_chars(tag.data(), tag.data() + tag.size(), disintegration.onceThere);
    if (read.ec != std::errc() || read.ptr != tag.data() + tag.size()) {
      return false;
    }
    disintegration.action = Action::kTakeOut;
    entry = entry.substr(0, once);
  }
  const size_t colon = entry.find(':');
  if (colon == std::string_view::npos || colon == 0) {
    return false;
  }
  const char* const secondsEnd = entry.data() + colon;
  const char* const end = entry.data() + entry.size();
  const std::from_chars_result second = NumberFromChars(entry.data(), secondsEnd, disintegration.second);
  const std::from_chars_result tag = std::from_chars(secondsEnd + 1, end, disintegration.tag);
  return second.ec == std::errc() && second.ptr == secondsEnd && tag.ec == std::errc() && tag.ptr == end;
}

// The squared distance on the ground from a point to an avatar.
float DistanceSquared(const ml::mlVec& from, avatar::avatarInst_s* avatar) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  return DistanceSqXZ(pos, from);
}

// Every avatar of the tag taken out of the garden, as a sent crate's content is (entity_avatar_pinata_crate_mode.cpp).
// True once there was one, and one of the other tag the entry waits for.
bool TakeOut(app::appScene_s* scene, const Disintegration& disintegration) {
  std::vector<avatar::avatarInst_s*> found;
  bool ready = disintegration.onceThere == 0;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const each = avatar::avatarInstFromListNode(node);
    if (each->deleteListNode.prevPtr != nullptr) {
      continue;
    }
    ready = ready || each->_pinata.tag == disintegration.onceThere;
    if (each->_pinata.tag == disintegration.tag) {
      found.push_back(each);
    }
  }
  if (!ready || found.empty()) {
    return false;
  }
  for (avatar::avatarInst_s* const avatar : found) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
    scene::meRemoveInst(avatar);
  }
  platform::LogInfo("debug: --disintegrate tag {}: {} avatars are gone from the garden", disintegration.tag, found.size());
  return true;
}

// The avatar of the tag nearest the shown cursor (the one --cursor-to keeps it on, in view) breaks up and flies to the
// first other avatar of the scene. True once it went.
bool TryMake(app::appScene_s* scene, const Disintegration& disintegration) {
  if (disintegration.action == Action::kTakeOut) {
    return TakeOut(scene, disintegration);
  }
  cursor::cursorInst_s* const cursor = scene->game != nullptr ? scene->game->cursorTargets.cursorShown.get() : nullptr;
  if (cursor == nullptr) {
    return false;
  }
  const ml::mlVec from = *cursor::cursorInstGetPosition(cursor);
  avatar::avatarInst_s* avatar = nullptr;
  avatar::avatarInst_s* target = nullptr;
  float nearest = 0.0f;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const each = avatar::avatarInstFromListNode(node);
    if (each->deleteListNode.prevPtr != nullptr) {
      continue;
    }
    if (each->_pinata.tag == disintegration.tag) {
      const float distance = DistanceSquared(from, each);
      if (avatar == nullptr || distance < nearest) {
        avatar = each;
        nearest = distance;
      }
    } else if (target == nullptr) {
      target = each;
    }
  }
  if (avatar != nullptr && disintegration.action == Action::kReconstruct) {
    entity::entityStrategyPinataAnimalInst_s* const strategy = entity::strategy::ActorStrategy(avatar);
    const int32_t taken = entity::entityStrategyPinataSelectorTryToDo(strategy, kStrategyReconstructing, &strategy->_selector);
    platform::LogInfo("debug: --reconstruct tag {}: its animal tries the reconstructing strategy ({})", disintegration.tag, taken != 0 ? "taken" : "refused");
    return true;
  }
  if (avatar == nullptr || target == nullptr) {
    return false;
  }
  support::supportPinataAvatarHideRemoveToParty(avatar, target, kWithEffect, nullptr, nullptr, nullptr);
  platform::LogInfo("debug: --disintegrate tag {}: an avatar breaks up and flies to an avatar of tag {}", disintegration.tag, target->_pinata.tag);
  return true;
}

// The list's entries added to the schedule with their action, in order of their seconds; false (and nothing added)
// when an entry does not read.
bool Configure(std::string_view list, Action action) {
  std::vector<Disintegration> read;
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Disintegration disintegration;
    disintegration.action = action;
    if (!ReadEntry(list.substr(at, end - at), disintegration)) {
      return false;
    }
    read.push_back(disintegration);
    at = end + 1;
  }
  Schedule& schedule = Wanted();
  if (schedule.wanted.empty()) {
    schedule.start = platform::GameNow();
  }
  schedule.wanted.insert(schedule.wanted.end(), read.begin(), read.end());
  std::stable_sort(schedule.wanted.begin(), schedule.wanted.end(), [](const Disintegration& a, const Disintegration& b) { return a.second < b.second; });
  return true;
}

}  // namespace

bool debugDisintegrateConfigure(std::string_view list) {
  return Configure(list, Action::kDisintegrate);
}

bool debugReconstructConfigure(std::string_view list) {
  return Configure(list, Action::kReconstruct);
}

void debugDisintegrateTick(garden::gardenMain_s* gardenMain) {
  Schedule& schedule = Wanted();
  if (schedule.wanted.empty() || garden::gardenMainGetGarden() != gardenMain) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --romance's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : schedule.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  Disintegration& disintegration = schedule.wanted.front();
  if (elapsed < static_cast<platform::Ticks>(disintegration.second * static_cast<double>(platform::kTicksPerSecond))) {
    return;
  }
  if (TryMake(scene, disintegration)) {
    schedule.wanted.erase(schedule.wanted.begin());
    return;
  }
  if (!disintegration.waitingLogged) {
    platform::LogInfo("debug: {} tag {}: waiting for an avatar of the tag in the garden; trying again each frame", kOptionNames[size_t(disintegration.action)], disintegration.tag);
    disintegration.waitingLogged = true;
  }
}

}  // namespace detip::native::debug
