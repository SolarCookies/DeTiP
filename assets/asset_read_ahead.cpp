// Small files read ahead (asset_read_ahead.h): the lists of what to read, made once, and the thread that reads them.

#include "assets/asset_read_ahead.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "assets/asset_content.h"
#include "assets/asset_shelf.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"
#include "platform/platform_time.h"

namespace detip::native::assets {

namespace {

using Files = std::vector<std::filesystem::path>;

// The types read whole, those a garden asks for in play first. The others are too large to read on the chance (models,
// accessories, textures, texts, movies, fonts) or are read before play begins.
constexpr std::string_view kSmallTypes[] = {
    "animevents", "objparams", "fxparticle", "fxemitter", "fxrumble", "fxcamshake", "action", "callout", "xwavebank", "xwavebankloc", "actorgoals", "expression", "turningcircle", "misc", "marker", "taggroup", "reqspinata", "statspinata", "scriptpinata", "script", "scripttable", "statetable", "bifspecpinata", "gardenfeature", "skeleton", "animtable", "aidlist", "pip", "entrypoint", "cutsceneevents", "cutscene", "uimenuitems", "xuicachefile", "xuiloadlist", "xlsdata", "vincedata",
};

constexpr std::string_view kModelType = "model";
constexpr std::string_view kAnimType = "anim";
constexpr std::string_view kModelStart = "aid_model_";
constexpr std::string_view kAnimStart = "aid_anim_";

constexpr double kMiB = 1024.0 * 1024.0;

struct ReadAhead {
  std::mutex mutex;
  std::condition_variable changed;
  std::deque<Files> wanted;                      // the animations of models opened, read first
  std::unordered_map<std::string, Files> byModel; // the animations not asked for yet, by the model's name between start and form
  std::atomic<bool> stopping = false;
  std::unique_ptr<platform::Thread> thread;
};

ReadAhead& State() {
  static ReadAhead state;
  return state;
}

// "aid_model_pinata_actor_animal_worm_default" without its start and its form: "pinata_actor_animal_worm". Empty for a
// name that is not so.
std::string_view ModelledThing(std::string_view name) {
  if (!name.starts_with(kModelStart)) {
    return {};
  }
  name.remove_prefix(kModelStart.size());
  const size_t form = name.rfind('_');
  return form == std::string_view::npos ? std::string_view() : name.substr(0, form);
}

// The longest of `things` an animation's name goes on from ("pinata_actor_animal_worm" of "aid_anim_pinata_actor_animal_
// worm_eat"). Empty when there is none.
std::string AnimatedThing(std::string_view name, const std::unordered_set<std::string>& things) {
  if (!name.starts_with(kAnimStart)) {
    return {};
  }
  std::string thing(name.substr(kAnimStart.size()));
  while (!thing.empty() && !things.contains(thing)) {
    const size_t part = thing.rfind('_');
    thing.resize(part == std::string::npos ? 0 : part);
  }
  return thing;
}

// What the thread starts with.
struct Plan {
  std::filesystem::path content;
  Files small;
  uint64_t limit = 0;
};

// The plan, and State().byModel, from the index's rows that are installed files.
Plan MakePlan(const Index& index, const std::filesystem::path& content) {
  Plan plan;
  plan.content = content;
  std::array<Files, std::size(kSmallTypes)> ofType;
  std::unordered_set<std::string> things;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    if (const IndexRow& row = index.Row(i); row.type == kModelType) {
      things.emplace(ModelledThing(row.name));
    }
  }
  things.erase(std::string());
  std::unordered_map<std::string, Files>& byModel = State().byModel;
  Files unmodelled;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const IndexRow& row = index.Row(i);
    if (row.file.empty() || row.made) {
      continue;
    }
    const std::filesystem::path file = InstalledFile(content, row);
    if (const auto type = std::ranges::find(kSmallTypes, std::string_view(row.type)); type != std::end(kSmallTypes)) {
      ofType[static_cast<size_t>(type - std::begin(kSmallTypes))].push_back(file);
    } else if (row.type == kAnimType) {
      const std::string thing = AnimatedThing(row.name, things);
      (thing.empty() ? unmodelled : byModel[thing]).push_back(file);
    }
  }
  for (Files& files : ofType) {
    std::ranges::move(files, std::back_inserter(plan.small));
  }
  std::ranges::move(unmodelled, std::back_inserter(plan.small));
  return plan;
}

// The next file: of a model's animations first, then of the small ones from `next` on. False when stopping. Waits while
// there is neither, `idle` told before each wait.
bool Next(ReadAhead& ahead, const Files& small, size_t& next, std::filesystem::path& file, const std::function<void()>& idle) {
  std::unique_lock lock(ahead.mutex);
  for (;;) {
    if (ahead.stopping) {
      return false;
    }
    if (!ahead.wanted.empty()) {
      Files& files = ahead.wanted.front();
      file = std::move(files.back());
      files.pop_back();
      if (files.empty()) {
        ahead.wanted.pop_front();
      }
      return true;
    }
    if (next < small.size()) {
      file = small[next++];
      return true;
    }
    lock.unlock();
    idle();
    lock.lock();
    if (ahead.wanted.empty() && !ahead.stopping) {
      ahead.changed.wait(lock);
    }
  }
}

void Run(const Plan& plan) {
  ReadAhead& ahead = State();
  const platform::Ticks start = platform::Now();
  uint64_t files = 0;
  uint64_t bytes = 0;
  bool told = false;
  const auto tell = [&](std::string_view when) {
    platform::LogInfo("assets: read ahead {}: {} files, {:.1f} MB, {:.0f} s after it began", when, files, static_cast<double>(bytes) / kMiB, platform::TicksToSeconds(platform::Now() - start));
  };
  ShelfWait(ahead.stopping);  // most of it comes from there, and the disk has one thing to do at a time
  ContentList(plan.content, ahead.stopping);
  const auto idle = [&] {
    if (!std::exchange(told, true)) {
      tell("the small files");
    }
    ShelfWrite();
  };
  size_t next = 0;
  std::filesystem::path file;
  while (Next(ahead, plan.small, next, file, idle)) {
    if (bytes >= plan.limit) {
      tell("up to its limit");
      return;
    }
    if (const uint64_t read = ContentReadAhead(file, ahead.stopping); read != 0) {
      ++files;
      bytes += read;
    }
  }
  tell("until the end");
}

}  // namespace

void ReadAheadStart(const Index& index, const std::filesystem::path& content, uint64_t limit) {
  ReadAhead& ahead = State();
  Plan plan = MakePlan(index, content);
  plan.limit = limit;
  ahead.stopping = false;
  ahead.thread = std::make_unique<platform::Thread>("read ahead", platform::ThreadPriority::kBackground, [plan = std::move(plan)] { Run(plan); });
}

void ReadAheadStop() {
  ReadAhead& ahead = State();
  if (ahead.thread == nullptr) {
    return;
  }
  {
    std::lock_guard lock(ahead.mutex);
    ahead.stopping = true;
  }
  ahead.changed.notify_all();
  ahead.thread.reset();  // joins
  ahead.wanted.clear();
  ahead.byModel.clear();
}

void ReadAheadOfModel(std::string_view name) {
  ReadAhead& ahead = State();
  if (ahead.thread == nullptr) {
    return;
  }
  // byModel is the game thread's alone once the thread runs, which only sees what is moved into `wanted`.
  const auto found = ahead.byModel.find(std::string(ModelledThing(name)));
  if (found == ahead.byModel.end()) {
    return;
  }
  {
    std::lock_guard lock(ahead.mutex);
    ahead.wanted.push_back(std::move(found->second));
  }
  ahead.byModel.erase(found);
  ahead.changed.notify_all();
}

}  // namespace detip::native::assets
