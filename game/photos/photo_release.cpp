// photo_release, native only: what a picture holds put straight into the player's hand. See photo_release.h.

#include "game/photos/photo_release.h"

#include <deque>
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>

#include "game/app/app_scene_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_crate.h"
#include "game/cursor/cursor_marker_support.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/garden/garden_in_play.h"
#include "game/garden/garden_support.h"
#include "game/photos/photo_gallery.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/scene/scene_types.h"
#include "platform/platform_log.h"

namespace detip::native::photos {

namespace {

// What a picture holds, on its way into the garden.
struct Release {
  std::string content;              // the photo's in My Photos, empty for a dropped picture
  std::string file;                 // its name in the pictures folder, empty when it has no file there
  std::deque<PhotoCrate> waiting;   // still to be opened
  std::vector<PhotoCrate> skipped;  // what cannot be made here, which stays in the picture
};

struct Releases {
  std::deque<Release> queue;               // the first is the one being placed
  avatar::avatarInst_s* crate = nullptr;   // what the marker unpacks: a crate in no scene, which only the marker and this know
  uint32_t held = 0;                       // the things in it when it was opened
  const app::appScene_s* scene = nullptr;  // the garden it is unpacked in, only to be compared
};

Releases& TheReleases() {
  static Releases releases;
  return releases;
}

// The release's name in the log.
std::string_view NameOf(const Release& release) {
  return release.file.empty() ? std::string_view("an album photo") : std::string_view(release.file);
}

bool IsUnpacking(cursor::cursorMarker_s* marker, const avatar::avatarInst_s* crate) {
  return marker->mode == cursor::kMarkerModeUnpackCrate && pinatajuice::pinatajuiceGetPickedUp(pinatajuice::JuiceOf(marker->tokens[cursor::kMarkerTokenFirst])) == crate;
}

// The crate let go through the garden's list of things that go, which tells everyone who could still know it.
void LetGo(avatar::avatarInst_s* crate, app::appScene_s* scene) {
  crate->scene = scene;
  avatar::_avatarInstAddToDeleteList(crate);
}

// The first release's picture now holds only what is left of it. What was in no picture and is not placed goes to the post
// office, as it would be lost.
void Leave(Release& release, std::optional<PhotoCrate> rest) {
  std::vector<PhotoCrate> left = release.skipped;
  if (rest) {
    left.push_back(std::move(*rest));
  }
  left.insert(left.end(), release.waiting.begin(), release.waiting.end());
  if (!release.file.empty()) {
    if (!cheats::cheatsOn(cheats::Cheat::kKeepPackedPictures)) {
      photoGalleryUnpacked(release.content, release.file, std::move(left));
    }
    return;
  }
  for (const PhotoCrate& crate : left) {
    DeliverCrate(crate);
  }
  release.skipped.clear();
  release.waiting.clear();
}

// The crate in hand watched: its last thing placed is confirmed for the player, and once the marker is done with it its picture
// is brought up to date. A player who stops before the end keeps the rest of the picture for later.
void TickUnpacking(cursor::cursorMarker_s* marker, app::appScene_s* scene) {
  Releases& releases = TheReleases();
  avatar::avatarInst_s* const crate = releases.crate;
  entity::entityAvatarPinataCrateInst_s* const part = entity::CrateOf(crate);
  if (IsUnpacking(marker, crate)) {
    if (part->mode != entity::kCrateModeFreed && marker->accessory.shown == 0 && marker->shopCount == part->storage.numOfObj && cursor::cursorMarkerGetPickedUp(marker) == nullptr) {
      cursor::cursorMarkerCrateGiveUnpackedItemsToGarden(marker, 0xFFFFFFFFu, 0xFFFFFFFFu);
    }
    if (part->mode == entity::kCrateModeFreed && IsUnpacking(marker, crate)) {
      cursor::cursorMarkerRecoil(marker, 1u, 0u);
    }
    if (IsUnpacking(marker, crate)) {
      return;
    }
  }
  Release& release = releases.queue.front();
  const bool emptied = part->mode == entity::kCrateModeFreed;
  if (emptied || part->storage.numOfObj != releases.held || release.file.empty()) {
    Leave(release, emptied ? std::nullopt : PackRest(crate));
  }
  if (!emptied || release.waiting.empty()) {
    platform::LogInfo("photos: what {} holds is {}", NameOf(release), emptied ? "placed" : "not all placed");
    releases.queue.pop_front();
  }
  releases.crate = nullptr;
  LetGo(crate, scene);
}

// The next crate of the first release opened in the marker's hand.
void OpenNext(cursor::cursorInst_s* cursor, app::appScene_s* scene) {
  Releases& releases = TheReleases();
  Release& release = releases.queue.front();
  if (release.waiting.empty()) {
    releases.queue.pop_front();
    return;
  }
  PhotoCrate next = std::move(release.waiting.front());
  release.waiting.pop_front();
  if (const std::string missing = MissingMod(next); !missing.empty()) {
    platform::LogWarn("photos: {} in {} is not released, as it is from a mod that is not loaded", missing, NameOf(release));
    release.skipped.push_back(std::move(next));
    return;
  }
  avatar::avatarInst_s* const crate = MakeCrate(next, scene, cursor->position);
  if (crate == nullptr) {
    release.skipped.push_back(std::move(next));
    return;
  }
  const uint32_t held = entity::CrateOf(crate)->storage.numOfObj;
  const bool opened = cursor::cursorMarkerCrateOpenInHand(cursor->marker, crate);
  if (opened) {
    releases.crate = crate;
    releases.held = held;
    releases.scene = scene;
    platform::LogInfo("photos: what {} holds is in the player's hand", NameOf(release));
    return;
  }
  const bool emptied = entity::CrateOf(crate)->mode == entity::kCrateModeFreed;  // sour pinatas, which come out by themselves
  if (!emptied) {
    platform::LogInfo("photos: what {} holds cannot be placed now", NameOf(release));
  }
  if (emptied || release.file.empty()) {
    Leave(release, emptied ? std::nullopt : std::optional<PhotoCrate>(std::move(next)));
  }
  if (!emptied) {
    releases.queue.pop_front();
  }
  LetGo(crate, scene);
}

// Whether the cursor can take something in hand now. A tool that is not being used is put away first.
bool CursorIsFree(cursor::cursorInst_s* cursor) {
  if (!cursor::util::IsLocal(cursor) || cursor->busyCount != 0 || cursor->holdCount != 0 || cursor::cursorInstIsBusy(cursor) != 0) {
    return false;
  }
  if (cursor->tool != nullptr && cursor->tool->type != cursor::kCursorToolCursor) {
    cursor::cursorInstOpenToolEx(cursor, static_cast<uint32_t>(cursor::kCursorToolCursor), 1, 1, nullptr, 0);
    return false;
  }
  return cursor->marker->mode == cursor::kMarkerModeCombined && cursor::cursorInstIsIdle(cursor) != 0;
}

}  // namespace

void photoRelease(std::string content, std::string file, std::vector<PhotoCrate> crates) {
  TheReleases().queue.push_back({std::move(content), std::move(file), {std::make_move_iterator(crates.begin()), std::make_move_iterator(crates.end())}, {}});
}

bool photoReleaseIsPossible() {
  return garden::gardenMainGetSceneInPlay() != nullptr && !garden::support::IsClientOfRunningSession();
}

void photoReleaseTick() {
  Releases& releases = TheReleases();
  app::appScene_s* const scene = garden::gardenMainGetSceneInPlay();
  if (releases.crate != nullptr && scene != nullptr && scene != releases.scene) {
    FreeCrate(releases.crate);  // the garden it was unpacked in is gone, with the marker that held it
    releases.crate = nullptr;
    releases.queue.pop_front();
  }
  if (releases.queue.empty() || !photoReleaseIsPossible()) {
    return;
  }
  cursor::cursorInst_s* const cursor = scene->game != nullptr ? scene->game->cursorTargets.cursorShown.get() : nullptr;
  if (cursor == nullptr) {
    return;
  }
  if (releases.crate != nullptr) {
    TickUnpacking(cursor->marker, scene);
  } else if (CursorIsFree(cursor)) {
    cursor::cursorInstClampToGarden(cursor, 1u);
    OpenNext(cursor, scene);
  }
}

}  // namespace detip::native::photos
