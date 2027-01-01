// pip_check: the installed pip assets, as the pip loader gives them to the game (the native record ui::uiPipAsset_s,
// game/ui/ui_xui/ui_xui_ds/ui_xui_ds_pip_types.h), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/pip.cpp, the loader
// assets/loaders/pip.cpp).
//
// Stage 1's pip scene (Pip::_MeShowNextItem and _MeShowItem) steps a pip asset's items in place, each its size (+4)
// rounded up to 8 bytes on, until an item of type 0, and reads each by its type (+0): a movie's name (+8); a text's loc
// text (+8), wildcard (+136), journal page (+140), cue (+144) and speaker (+272); a choice's loc text (+8), button loc
// text (+136), kind (+264), focus (+268), three stats (+272) and cue (+284); a cutscene's aid (+8), cue (+16), volume
// (+144), overlay (+148) and binoculars (+276); money's loc text (+8), label loc text (+136), show funds (+264), show
// total (+268), amount (+272) and cue (+276). Its texts are copied with strncpy_s up to 127 characters. So for every pip
// asset of the install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through
// debug_hash.bin) with the installer's caff reader, steps it as stage 1 does, loads content/pip/<name>.json through the
// loader, and compares item by item: the type and every member where stage 1 reads it (floats by their bits), and that
// the record ends in its end item where the pack's items end.
//
// Usage: pip_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no pip assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/ui/ui_xui/ui_xui_ds/ui_xui_ds_pip_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderPip;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace ui = detip::native::ui;

constexpr int kSkipped = 77;
constexpr size_t kTextBytes = 128;

// One pip asset compared: the pack's block beside the loader's record.
class Compare {
 public:
  Compare(const char* asset, const std::vector<uint8_t>& block, tests::Failures& failures) : asset_(asset), block_(block), failures_(failures) {}

  uint64_t values = 0;

  // A word of the pack's item at +at against the record's member.
  void Word(size_t item, size_t base, size_t at, const char* name, uint32_t got) {
    ++values;
    if (base + at + 4 > block_.size()) {
      failures_.Fail("%s: item %zu %s at +%zu runs past the pack's %zu bytes", asset_, item, name, at, block_.size());
      return;
    }
    const uint32_t want = install::LoadBigU32(block_.data() + base + at);
    if (want != got) failures_.Fail("%s: item %zu %s is 0x%08x, the pack's 0x%08x", asset_, item, name, got, want);
  }

  // A text of the pack's item at +at, as strncpy_s copies it (up to its zero, at most 127 characters).
  void Text(size_t item, size_t base, size_t at, const char* name, const char* got) {
    ++values;
    if (base + at + kTextBytes > block_.size()) {
      failures_.Fail("%s: item %zu %s at +%zu runs past the pack's %zu bytes", asset_, item, name, at, block_.size());
      return;
    }
    const char* start = reinterpret_cast<const char*>(block_.data() + base + at);
    const std::string want(start, strnlen(start, kTextBytes - 1));
    if (want != got) failures_.Fail("%s: item %zu %s is \"%s\", the pack's \"%s\"", asset_, item, name, got, want.c_str());
  }

  // The eight bytes of an aid of the pack's item at +at.
  void Aid(size_t item, size_t base, size_t at, const char* name, const uint8_t* got) {
    ++values;
    if (base + at + 8 > block_.size() || std::memcmp(block_.data() + base + at, got, 8) != 0) failures_.Fail("%s: item %zu %s differs from the pack's", asset_, item, name);
  }

 private:
  const char* asset_;
  const std::vector<uint8_t>& block_;
  tests::Failures& failures_;
};

// The members stage 1 reads of an item of its type.
void CompareItem(Compare& compare, size_t i, size_t at, const ui::uiPipItem_s& item) {
  switch (item.type) {
    case ui::kPipItemMovie:
      compare.Text(i, at, 8, "movie", item.movie.movie);
      break;
    case ui::kPipItemText:
      compare.Text(i, at, 8, "loc", item.text.loc);
      compare.Word(i, at, 136, "wildcard", item.text.wildcard);
      compare.Word(i, at, 140, "journalPage", static_cast<uint32_t>(item.text.journalPage));
      compare.Text(i, at, 144, "cue", item.text.cue);
      compare.Word(i, at, 272, "speaker", item.text.speaker);
      break;
    case ui::kPipItemChoice:
      compare.Text(i, at, 8, "loc", item.choice.loc);
      compare.Text(i, at, 136, "buttonLoc", item.choice.buttonLoc);
      compare.Word(i, at, 264, "kind", item.choice.kind);
      compare.Word(i, at, 268, "focus", item.choice.focus);
      for (uint32_t b = 0; b < ui::kPipChoiceButtons; ++b) compare.Word(i, at, 272 + 4 * b, "stats", static_cast<uint32_t>(item.choice.stats[b]));
      compare.Text(i, at, 284, "cue", item.choice.cue);
      break;
    case ui::kPipItemCutscene:
      compare.Aid(i, at, 8, "cutscene", item.cutscene.cutscene);
      compare.Text(i, at, 16, "cue", item.cutscene.cue);
      compare.Word(i, at, 144, "volume", std::bit_cast<uint32_t>(item.cutscene.volume));
      compare.Text(i, at, 148, "overlay", item.cutscene.overlay);
      compare.Word(i, at, 276, "binoculars", item.cutscene.binoculars);
      break;
    case ui::kPipItemMoney:
      compare.Text(i, at, 8, "loc", item.money.loc);
      compare.Text(i, at, 136, "labelLoc", item.money.labelLoc);
      compare.Word(i, at, 264, "showFunds", item.money.showFunds);
      compare.Word(i, at, 268, "showTotal", item.money.showTotal);
      compare.Word(i, at, 272, "amount", static_cast<uint32_t>(item.money.amount));
      compare.Text(i, at, 276, "cue", item.money.cue);
      break;
    default:
      break;
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: pip_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("pip") == 0) {
    std::printf("pip_check: skipped (no pack under %s or no pip assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t items = 0, values = 0;
  uint64_t byType[ui::kPipItemMoney + 1] = {};
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "pip") continue;
    ++assets;
    const char* const asset = row.name.c_str();
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (row.file.empty() || !block) {
      failures.Fail("%s: not installed or not read from the pack", asset);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderPip.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    const auto& record = *static_cast<const ui::uiPipAsset_s*>(loaded.data);
    Compare compare(asset, *block, failures);

    // Stage 1's walk: each item's size rounded up to 8 bytes on, to the item of type 0.
    size_t at = 0;
    size_t i = 0;
    for (;; ++i) {
      if (at + 8 > block->size()) {
        failures.Fail("%s: the pack's item %zu at +%zu runs past its %zu bytes", asset, i, at, block->size());
        break;
      }
      const int32_t type = static_cast<int32_t>(install::LoadBigU32(block->data() + at));
      if (i >= record.items.size()) {
        failures.Fail("%s: the record ends before the pack's item %zu", asset, i);
        break;
      }
      const ui::uiPipItem_s& item = record.items[i];
      ++compare.values;
      if (item.type != type) {
        failures.Fail("%s: item %zu is of type %d, the pack's %d", asset, i, item.type, type);
        break;
      }
      if (type == ui::kPipItemEnd) break;
      if (type <= ui::kPipItemMoney) ++byType[type];
      CompareItem(compare, i, at, item);
      at += (install::LoadBigU32(block->data() + at + 4) + 7) & ~size_t(7);
    }
    if (i + 1 != record.items.size()) failures.Fail("%s: the record has %zu items, the pack's walk %zu", asset, record.items.size(), i + 1);
    items += i;
    values += compare.values;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  const auto n = [](uint64_t value) { return static_cast<unsigned long long>(value); };
  std::printf("pip_check: %u of %u pips the same as the pack (%llu items: movie %llu, text %llu, choice %llu, cutscene %llu, money %llu; %llu values compared)\n", same, assets, n(items), n(byType[ui::kPipItemMovie]), n(byType[ui::kPipItemText]), n(byType[ui::kPipItemChoice]), n(byType[ui::kPipItemCutscene]), n(byType[ui::kPipItemMoney]), n(values));
  if (failures.Count() != 0) {
    std::printf("pip_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
