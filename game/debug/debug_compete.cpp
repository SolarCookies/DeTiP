// debug compete, native only (debug_compete.h).

#include "game/debug/debug_compete.h"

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
#include "game/garden/garden.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/ui/ui_system.h"
#include "ml/ml_vec_ops.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// MeCompete's offline call: hosting, not joining, no parent scene, the invite word set.
constexpr uint32_t kHosting = 1;
constexpr uint32_t kNotJoining = 0;
constexpr uint32_t kNoParentScene = 0xFFFFFFFFu;
constexpr uint32_t kInvite = 1;

// One entry: the second of the run and the resident's tag.
struct Entry {
  double second = 0.0;
  int32_t tag = 0;
  bool waitingLogged = false;
};

struct Schedule {
  std::vector<Entry> wanted;  // still to enter, in order of their seconds
  platform::Ticks start = 0;  // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// One entry of the list: "<second>:<tag>". False when it does not read.
bool ReadEntry(std::string_view text, Entry& entry) {
  const size_t colon = text.find(':');
  if (colon == std::string_view::npos || colon == 0) {
    return false;
  }
  const char* const secondsEnd = text.data() + colon;
  const char* const end = text.data() + text.size();
  const std::from_chars_result second = NumberFromChars(text.data(), secondsEnd, entry.second);
  const std::from_chars_result tag = std::from_chars(secondsEnd + 1, end, entry.tag);
  return second.ec == std::errc() && second.ptr == secondsEnd && tag.ec == std::errc() && tag.ptr == end;
}

// The squared distance on the ground from a point to an avatar.
float DistanceSquared(const ml::mlVec& from, avatar::avatarInst_s* avatar) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  return DistanceSqXZ(pos, from);
}

// The avatar of the tag nearest the shown cursor entered as the star menu's Compete button enters it. True once done.
bool TryEnter(app::appScene_s* scene, const Entry& entry) {
  cursor::cursorInst_s* const cursor = scene->game != nullptr ? scene->game->cursorTargets.cursorShown.get() : nullptr;
  if (cursor == nullptr) {
    return false;
  }
  const ml::mlVec from = *cursor::cursorInstGetPosition(cursor);
  avatar::avatarInst_s* avatar = nullptr;
  float nearest = 0.0f;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const each = avatar::avatarInstFromListNode(node);
    if (each->deleteListNode.prevPtr != nullptr || each->_pinata.tag != entry.tag) {
      continue;
    }
    const float distance = DistanceSquared(from, each);
    if (avatar == nullptr || distance < nearest) {
      avatar = each;
      nearest = distance;
    }
  }
  if (avatar == nullptr) {
    return false;
  }
  support::supportPinataCompetitionSetup(kHosting, kNotJoining, ui::uiSystemInstGetUserIndex(), avatar, kNoParentScene, kInvite);
  platform::LogInfo("debug: --compete tag {}: entered as the star menu's Compete button enters it", entry.tag);
  return true;
}

}  // namespace

bool debugCompeteConfigure(std::string_view list) {
  std::vector<Entry> read;
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Entry entry;
    if (!ReadEntry(list.substr(at, end - at), entry)) {
      return false;
    }
    read.push_back(entry);
    at = end + 1;
  }
  std::stable_sort(read.begin(), read.end(), [](const Entry& a, const Entry& b) { return a.second < b.second; });
  Schedule& schedule = Wanted();
  schedule.wanted = std::move(read);
  schedule.start = platform::GameNow();
  return true;
}

void debugCompeteTick(garden::gardenMain_s* gardenMain) {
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
  Entry& entry = schedule.wanted.front();
  if (elapsed < static_cast<platform::Ticks>(entry.second * static_cast<double>(platform::kTicksPerSecond))) {
    return;
  }
  if (TryEnter(scene, entry)) {
    schedule.wanted.erase(schedule.wanted.begin());
    return;
  }
  if (!entry.waitingLogged) {
    platform::LogInfo("debug: --compete tag {}: waiting for an avatar of the tag in the garden; trying again each frame", entry.tag);
    entry.waitingLogged = true;
  }
}

}  // namespace detip::native::debug
