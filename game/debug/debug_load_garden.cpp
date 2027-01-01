// debug load garden, native only: a saved garden opened by itself from the title (debug_load_garden.h).

#include "game/debug/debug_load_garden.h"

#include <cstdint>
#include <string>

#include "game/fs/fs.h"
#include "platform/platform_log.h"

namespace detip::native::debug {

namespace {

constexpr std::string_view kJustForFunEnd = "_jff";  // what the game ends a Just for Fun garden's content name with
constexpr int32_t kSignedInUser = -1;
constexpr uint32_t kEveryDevice = 0;

struct Asked {
  std::string content;
  bool titlePassed = false;
  Ptr<fs::fsGameEnumInst_s> search;
};

Asked& TheGarden() {
  static Asked asked;
  return asked;
}

void EndSearch(Asked& asked) {
  if (asked.search != nullptr) {
    fs::fsGameEnumInstRelease(asked.search);
    asked.search = nullptr;
  }
}

}  // namespace

bool debugLoadGardenConfigure(std::string_view content) {
  Asked& asked = TheGarden();
  EndSearch(asked);
  asked.content = content;
  asked.titlePassed = false;
  return !content.empty();
}

bool debugLoadGardenWanted() {
  return !TheGarden().content.empty();
}

bool debugLoadGardenTakeTitle() {
  Asked& asked = TheGarden();
  const bool take = !asked.content.empty() && !asked.titlePassed;
  asked.titlePassed = asked.titlePassed || take;
  return take;
}

LoadGardenSearch debugLoadGardenFind(platform::ContentData_s& save) {
  Asked& asked = TheGarden();
  if (asked.search == nullptr) {
    fs::fsGameEnumInstInit(&asked.search, kSignedInUser, kEveryDevice);
    return LoadGardenSearch::kLooking;
  }
  fs::fsGameEnumInstTick(asked.search);
  if (asked.search->pending != 0) {
    return LoadGardenSearch::kLooking;
  }
  LoadGardenSearch result = LoadGardenSearch::kMissing;
  const auto* const saves = static_cast<const platform::ContentData_s*>(asked.search->buffer.get());
  for (uint32_t i = 0; saves != nullptr && i < asked.search->itemCount; ++i) {
    if (asked.content == saves[i].fileName) {
      save = saves[i];
      result = LoadGardenSearch::kFound;
      break;
    }
  }
  EndSearch(asked);
  return result;
}

bool debugLoadGardenIsJustForFun() {
  return TheGarden().content.ends_with(kJustForFunEnd);
}

void debugLoadGardenDone(std::string_view why) {
  Asked& asked = TheGarden();
  if (why.empty()) {
    platform::LogInfo("load garden: {} is being opened", asked.content);
  } else {
    platform::LogError("load garden: {} is not opened: {}", asked.content, why);
  }
  EndSearch(asked);
  asked.content.clear();
}

}  // namespace detip::native::debug
