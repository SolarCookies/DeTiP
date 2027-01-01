// debug cursor, native only (debug_cursor.h).

#include "game/debug/debug_cursor.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <vector>

#include "core/number_text.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/garden/garden.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "ml/ml_vec_ops.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// How far (on the ground) an avatar a held move follows may get from the cursor before the cursor is put on it again,
// unless the cursor targets it already: a cursor moved every frame judges its target afresh each time.
constexpr float kFollowDistance = 1.5f;

// The words after the tag that limit a move to the garden's residents of the tag, or to its visitors, and the word that
// passes over the avatar of the tag closest to the cursor when the move starts (to reach a second one, such as a
// partner).
constexpr std::string_view kResidentWord = ":resident";
constexpr std::string_view kVisitorWord = ":visitor";
constexpr std::string_view kOtherWord = ":other";
constexpr std::string_view kOutdoorsWord = ":outdoors";

// Which of the tag's avatars a move may go onto.
enum class Residency { kAny, kResident, kVisitor };

// One move: the second of the run, the last second it is held (the same for a single move) and the tag of the avatar
// the cursor goes onto.
struct Move {
  uint32_t second = 0;
  uint32_t until = 0;
  int32_t tag = 0;
  Residency residency = Residency::kAny;
  bool anchored = false;  // the avatar closest to the anchor rather than to the cursor
  bool pointOnly = false; // no tag: the cursor goes to the anchor itself
  bool other = false;     // the avatar closest to the cursor at the start is passed over
  bool outdoors = false;  // an avatar inside something (its home) is passed over
  avatar::avatarInst_s* passedOver = nullptr;
  float anchorX = 0.0f;
  float anchorZ = 0.0f;
  bool missingLogged = false;
  bool movedLogged = false;
};

struct Schedule {
  std::vector<Move> moves;    // still to make, in order of their seconds
  platform::Ticks start = 0;  // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// One entry of the list: "<second>:<tag>" or "<second>-<last second>:<tag>", either with ":resident" or ":visitor" after
// the tag for a resident or a visitor only, then ":other" to pass over the one closest to the cursor, and "@<x>/<z>"
// last for the avatar closest to that point of the garden, or "<second>:@<x>/<z>" (no tag) for that point itself. False
// when it does not read.
bool ReadEntry(std::string_view entry, Move& move) {
  if (const size_t at = entry.find('@'); at != std::string_view::npos) {
    const std::string_view anchor = entry.substr(at + 1);
    const size_t slash = anchor.find('/');
    if (slash == std::string_view::npos) {
      return false;
    }
    const std::from_chars_result x = NumberFromChars(anchor.data(), anchor.data() + slash, move.anchorX);
    const std::from_chars_result z = NumberFromChars(anchor.data() + slash + 1, anchor.data() + anchor.size(), move.anchorZ);
    if (x.ec != std::errc() || x.ptr != anchor.data() + slash || z.ec != std::errc() || z.ptr != anchor.data() + anchor.size()) {
      return false;
    }
    move.anchored = true;
    entry = entry.substr(0, at);
  }
  if (entry.ends_with(kOutdoorsWord)) {
    move.outdoors = true;
    entry.remove_suffix(kOutdoorsWord.size());
  }
  if (entry.ends_with(kOtherWord)) {
    move.other = true;
    entry.remove_suffix(kOtherWord.size());
  }
  if (entry.ends_with(kResidentWord)) {
    move.residency = Residency::kResident;
    entry.remove_suffix(kResidentWord.size());
  } else if (entry.ends_with(kVisitorWord)) {
    move.residency = Residency::kVisitor;
    entry.remove_suffix(kVisitorWord.size());
  }
  const size_t colon = entry.find(':');
  if (colon == std::string_view::npos || colon == 0) {
    return false;
  }
  const char* const end = entry.data() + entry.size();
  const char* const secondsEnd = entry.data() + colon;
  const std::from_chars_result second = std::from_chars(entry.data(), secondsEnd, move.second);
  if (second.ec != std::errc()) {
    return false;
  }
  move.until = move.second;
  if (second.ptr != secondsEnd) {
    if (*second.ptr != '-') {
      return false;
    }
    const std::from_chars_result until = std::from_chars(second.ptr + 1, secondsEnd, move.until);
    if (until.ec != std::errc() || until.ptr != secondsEnd || move.until < move.second) {
      return false;
    }
  }
  if (move.anchored && secondsEnd + 1 == end && move.residency == Residency::kAny) {
    move.pointOnly = true;
    return true;
  }
  const std::from_chars_result tag = std::from_chars(secondsEnd + 1, end, move.tag);
  return tag.ec == std::errc() && tag.ptr == end;
}

// The search's extra tests of a resident only and a visitor only move: an avatar that is a resident, or one that is not.
int32_t IsResident([[maybe_unused]] void* context, avatar::avatarInst_s* candidate) {
  const uint8_t* const resident = avatar::avatarInstGetResidentFlag(candidate);
  return resident != nullptr && *resident != 0 ? 1 : 0;
}

int32_t IsVisitor([[maybe_unused]] void* context, avatar::avatarInst_s* candidate) {
  const uint8_t* const resident = avatar::avatarInstGetResidentFlag(candidate);
  return resident != nullptr && *resident == 0 ? 1 : 0;
}

// The search's extra test for a move's residency, null for any.
scene::scenePinataSearchExtraFunc ResidencyTest(Residency residency) {
  switch (residency) {
    case Residency::kResident:
      return IsResident;
    case Residency::kVisitor:
      return IsVisitor;
    default:
      return nullptr;
  }
}

// The search's extra test of a move: of its residency, outdoors when it asks for that, and not the avatar it passes
// over.
int32_t PassesMove(void* context, avatar::avatarInst_s* candidate) {
  const Move* const move = static_cast<const Move*>(context);
  if (candidate == move->passedOver || (move->outdoors && debugAvatarIsIndoors(candidate))) {
    return 0;
  }
  const scene::scenePinataSearchExtraFunc residency = ResidencyTest(move->residency);
  return residency == nullptr || residency(nullptr, candidate) != 0 ? 1 : 0;
}

// The closest avatar of the move's tag to `from` that the move may go onto, null for none. A move passing over one
// notes, the first time, the closest of the others it may go onto (to the cursor) as the one to pass over.
avatar::avatarInst_s* FindMoveAvatar(app::appScene_s* scene, Move& move, const ml::mlVec* from, const ml::mlVec* cursorAt) {
  const scene::scenePinataSearchFlags_s anywhere{};
  const int32_t tag = move.tag;
  if (move.other && move.passedOver == nullptr) {
    move.passedOver = scene::meFindClose(scene, nullptr, cursorAt, 0, scene::meMatchPinataTag, &tag, &anywhere, 0, 0.0f, nullptr, 1, PassesMove, &move, nullptr);
    if (move.passedOver == nullptr) {
      return nullptr;
    }
  }
  return scene::meFindClose(scene, nullptr, from, 0, scene::meMatchPinataTag, &tag, &anywhere, 0, 0.0f, nullptr, 1, PassesMove, &move, nullptr);
}

// The cursor on the avatar of the tag closest to it (logged the first time). False when the scene has no cursor or no
// such avatar.
bool MoveCursor(app::appScene_s* scene, Move& move) {
  const int32_t tag = move.tag;
  cursor::cursorInst_s* const cursor = scene->game->cursorTargets.cursorShown;
  if (cursor == nullptr) {
    return false;
  }
  const ml::mlVec anchor{move.anchorX, cursor->position.y, move.anchorZ};
  const ml::mlVec* const from = move.anchored ? &anchor : &cursor->position;
  avatar::avatarInst_s* found = nullptr;
  ml::mlVec position = anchor;
  if (!move.pointOnly) {
    found = FindMoveAvatar(scene, move, from, &cursor->position);
    if (found == nullptr) {
      return false;
    }
    avatar::avatarPosGet(found, &position);
  }
  const cursor::cursorTarget_s* const target = cursor->target;
  const bool targeted = found != nullptr && target != nullptr && target->info.avatar.get() == found;
  if (move.movedLogged && (targeted || DistanceSqXZ(position, cursor->position) < kFollowDistance * kFollowDistance)) {
    return true;  // a held move's avatar targeted or still close: the cursor is left as it is
  }
  const ml::mlRot_s rotation = cursor->rotation;
  const ml::mlVec was = cursor->position;
  cursor::cursorInstSetPosAndRot(cursor, &position, &rotation, 0u);
  // The cursor only takes a new target in a tick its stick moved it (its moved word, which the marker's judgement of a
  // change asks for), so one target tick runs as if the stick had carried it there, as the cursor's own tick runs it
  // after its movement (cursor_meInstTick).
  if (cursor::cursorTarget_s* const targets = cursor->target; targets != nullptr && cursor->base.scene != nullptr) {
    const int32_t moved = cursor->moved;
    cursor->moved = 1;
    cursor::cursorTargetTick(targets);
    cursor->moved = moved;
  }
  if (!move.movedLogged) {
    platform::LogInfo("debug: --cursor-to tag {}: the cursor is put at ({:.1f}, {:.1f}, {:.1f}) from ({:.1f}, {:.1f}, {:.1f}){}", tag, position.x, position.y, position.z, was.x, was.y, was.z, move.until > move.second ? ", and kept on it" : "");
    move.movedLogged = true;
  }
  return true;
}

}  // namespace

// The pinata body flags (from +1040) set while the animal is in its home (+1051, what GoHome tests before the animal
// settles in) and while it is inside something else (+1092).
bool debugAvatarIsIndoors(avatar::avatarInst_s* avatar) {
  constexpr uint32_t kBodyFlagInHome = 11;
  constexpr uint32_t kBodyFlagInside = 52;
  if (obj::objInstIsDerivedFrom(&avatar->objectInstance, actor::kDefIdActor) == 0) {
    return false;
  }
  actor::actorBodyInst_s* const body = actor::ActorOf(avatar)->body;
  if (body == nullptr) {
    return false;
  }
  const uint8_t* const flags = pinataactor::PinataBodyOf(body)->flags;
  return flags[kBodyFlagInHome] != 0 || flags[kBodyFlagInside] != 0;
}

bool debugCursorConfigure(std::string_view list) {
  Schedule& wanted = Wanted();
  wanted = {};
  wanted.start = platform::GameNow();
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Move move;
    if (!ReadEntry(list.substr(at, end - at), move)) {
      wanted.moves.clear();
      return false;
    }
    wanted.moves.push_back(move);
    at = end + 1;
  }
  std::stable_sort(wanted.moves.begin(), wanted.moves.end(), [](const Move& a, const Move& b) { return a.second < b.second; });
  return true;
}

// Run by the garden the player is in: the main garden, or a sub garden (the Desert, the Arctic) while it is on top.
void debugCursorTick(garden::gardenMain_s* gardenMain) {
  Schedule& wanted = Wanted();
  if (wanted.moves.empty() || garden::gardenMainGetTopMostGarden() != gardenMain) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, the main loop's first frame, as
  // --spawn-pinata's do: the list is read before the clock becomes virtual, when GameNow() is the host's time, which
  // differs from run to run and put a replay's moves on other frames than its recording's.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  while (!wanted.moves.empty() && elapsed >= static_cast<platform::Ticks>(wanted.moves.front().second) * platform::kTicksPerSecond) {
    Move& move = wanted.moves.front();
    // A window the garden did not tick through (a pip or a remote camera held it) still moves the cursor once.
    const bool held = elapsed < static_cast<platform::Ticks>(move.until + 1) * platform::kTicksPerSecond || !move.movedLogged;
    if (!MoveCursor(scene, move)) {
      if (!held && move.until > move.second) {
        wanted.moves.erase(wanted.moves.begin());  // its window passed with nothing to aim at
        continue;
      }
      if (!move.missingLogged) {
        platform::LogInfo("debug: --cursor-to tag {}: no cursor or no avatar of the tag yet; trying again each frame", move.tag);
        move.missingLogged = true;
      }
      return;
    }
    if (held && move.until > move.second) {
      return;  // kept on the avatar each frame until its last second has passed
    }
    wanted.moves.erase(wanted.moves.begin());
  }
}

}  // namespace detip::native::debug
