// xenontv_check: the installed save thumbnails, as the xenontv loader gives them to the game (the native record
// support::supportPinataSaveGameThumbnail_s, game/support/support_core_types.h), against the game's own files
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/xenontv.cpp, the loader
// assets/loaders/xenontv.cpp).
//
// The console's save code read each thumbnail's file whole (GAME:\gardensave.png and the others) and handed its bytes to
// the save content. So for every xenontv asset of the install's index.csv that has a file, this reads the game's file at
// the root of the game folder and compares the record's PNG with it byte for byte, and the record's width and height
// with the file's IHDR. An asset without a file in the install must be one the game has no file for.
//
// Usage: xenontv_check <game folder> <install content folder>. Exits 0 when everything matches, 1 when anything
// differs, 77 (skipped, for ctest) when the game folder or the install has no save thumbnails.

#include <cstdio>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/support/support_core_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderXenontv;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
using native::support::supportPinataSaveGameThumbnail_s;

constexpr int kSkipped = 77;

// The file of each thumbnail asset at the root of the game folder (the paths the console's save slots name).
const std::map<std::string, std::string> kFiles = {
    {"aid_xenontv_pinata_gardensavethumbnail", "gardensave.png"},
    {"aid_xenontv_pinata_gardensavethumbnailjfun", "gardensavejff.png"},
    {"aid_xenontv_pinata_photosavethumbnail", "photosave.png"},
    {"aid_xenontv_pinata_settingssavethumbnail", "settingssave.png"},
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: xenontv_check <game folder> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  native::assets::Index index;
  std::string why;
  if (!fs::is_regular_file(game / "gardensave.png") || !index.Load(content, &why) || index.CountOfType("xenontv") == 0) {
    std::printf("xenontv_check: skipped (no save thumbnails in %s or no xenontv assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0, withoutFile = 0;
  uint64_t bytes = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "xenontv") continue;
    const char* const asset = row.name.c_str();
    const auto known = kFiles.find(row.name);
    if (row.file.empty()) {
      ++withoutFile;
      if (known != kFiles.end()) failures.Fail("%s: not installed, and the game has %s", asset, known->second.c_str());
      continue;
    }
    ++assets;
    const std::optional<std::vector<uint8_t>> file = known != kFiles.end() ? tests::ReadFile(game / known->second) : std::nullopt;
    if (!file || file->size() < 24) {
      failures.Fail("%s: installed, and the game has no file for it", asset);
      continue;
    }
    const fs::path installed = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderXenontv.load(native::assets::LoadRequest{row, installed, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto& thumbnail = *static_cast<const supportPinataSaveGameThumbnail_s*>(loaded.data);
    const int before = failures.Count();
    if (thumbnail.png != *file) failures.Fail("%s: the PNG (%zu bytes) differs from %s (%zu bytes)", asset, thumbnail.png.size(), known->second.c_str(), file->size());
    if (thumbnail.width != install::LoadBigU32(file->data() + 16) || thumbnail.height != install::LoadBigU32(file->data() + 20)) failures.Fail("%s: %u by %u, the file's IHDR %u by %u", asset, thumbnail.width, thumbnail.height, install::LoadBigU32(file->data() + 16), install::LoadBigU32(file->data() + 20));
    bytes += file->size();
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("xenontv_check: %u of %u save thumbnails the same as the game's files (%llu bytes compared; %u xenontv assets without a file, as the game has none for them)\n", same, assets, static_cast<unsigned long long>(bytes), withoutFile);
  if (failures.Count() != 0) {
    std::printf("xenontv_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
