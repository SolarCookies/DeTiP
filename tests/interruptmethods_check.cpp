// interruptmethods_check: the installed interrupt method tables, as the interruptmethods loader gives them to the game
// (the native record table::tableInterruptMethodsDb_s, game/table/table_types.h), against what stage 1 reads from the
// game's own pack (docs/native_install.md 10, Adding an asset type; the converter is install/converters/
// interruptmethods.cpp, the loader assets/loaders/interruptmethods.cpp).
//
// Stage 1's tableInterruptMethodsInit reads the asset in place: the four counts and the name table's size, then, from
// the next even address after the names, a pair of half words for each interrupt of each strategy of each table, which
// it unpacks into rows: the row's strategy the strategy's index plus 1051, each definition's next strategy the pair's
// first half word plus 1051 and its handler method the second. So for every interruptmethods asset of the install's
// index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the
// installer's caff reader, loads content/interruptmethods/<name>.json through the loader, and compares:
//
// * the counts stage 1 copies into the table (the handler methods' against the game's kInterruptHandlerMethodNames);
// * the names of the asset's name table, list by list (the tables', strategies' and interrupts' against the record's,
//   the handler methods' against kInterruptHandlerMethodNames);
// * every row and definition as stage 1 unpacks it against the same values unpacked from the record as the native
//   tableInterruptMethodsInit does (the strategy ids, the next strategy ids, the handler methods);
// * every byte after the definitions zero in the pack.
//
// Usage: interruptmethods_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches,
// 1 when anything differs, 77 (skipped, for ctest) when the game folder or the install has no interruptmethods assets.

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/table/table_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderInterruptmethods;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace tb = detip::native::table;

constexpr int kSkipped = 77;
constexpr uint32_t kHeaderBytes = 10;

int16_t BigI16(const uint8_t* bytes) {
  return static_cast<int16_t>((bytes[0] << 8) | bytes[1]);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: interruptmethods_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("interruptmethods") == 0) {
    std::printf("interruptmethods_check: skipped (no pack under %s or no interruptmethods assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t names = 0, rows = 0, definitions = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "interruptmethods") continue;
    ++assets;
    const char* const asset = row.name.c_str();
    if (row.file.empty()) {
      failures.Fail("%s: not installed", asset);
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (!block || block->size() < kHeaderBytes) {
      failures.Fail("%s: not read from the pack", asset);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderInterruptmethods.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto& record = *static_cast<const tb::tableInterruptMethodsDb_s*>(loaded.data);
    const int before = failures.Count();

    // The counts, as stage 1 copies them into the table.
    const uint8_t* const data = block->data();
    const int32_t tableCount = BigI16(data), strategyCount = BigI16(data + 2), interruptCount = BigI16(data + 4), handlerCount = BigI16(data + 6), namesSize = BigI16(data + 8);
    const auto count = [&](const char* what, size_t got, int32_t wanted) {
      if (got != static_cast<size_t>(wanted)) failures.Fail("%s: %zu %s, the pack %d", asset, got, what, wanted);
    };
    count("tables", record.tableNames.size(), tableCount);
    count("strategies", record.strategyNames.size(), strategyCount);
    count("interrupts", record.interruptNames.size(), interruptCount);
    count("handler methods", tb::kInterruptHandlerMethodCount, handlerCount);
    if (failures.Count() != before || kHeaderBytes + namesSize > block->size()) {
      failures.Fail("%s: the counts differ; nothing more compared", asset);
      loaded.release(loaded.data);
      continue;
    }

    // The name table, list by list.
    std::vector<std::string> packNames;
    for (size_t at = kHeaderBytes; at < kHeaderBytes + namesSize;) {
      const std::string name(reinterpret_cast<const char*>(data + at));
      packNames.push_back(name);
      at += name.size() + 1;
    }
    std::vector<std::string> recordNames;
    recordNames.insert(recordNames.end(), record.tableNames.begin(), record.tableNames.end());
    recordNames.insert(recordNames.end(), record.strategyNames.begin(), record.strategyNames.end());
    recordNames.insert(recordNames.end(), record.interruptNames.begin(), record.interruptNames.end());
    for (const char* method : tb::kInterruptHandlerMethodNames) recordNames.push_back(method);
    if (packNames.size() != recordNames.size()) failures.Fail("%s: the pack's name table holds %zu names, the record %zu", asset, packNames.size(), recordNames.size());
    for (size_t n = 0; n < packNames.size() && n < recordNames.size(); ++n, ++names) {
      if (packNames[n] != recordNames[n]) failures.Fail("%s: name %zu is \"%s\", the pack's \"%s\"", asset, n, recordNames[n].c_str(), packNames[n].c_str());
    }

    // Every row and definition, unpacked as stage 1 unpacks the pack and as the native init unpacks the record.
    uint32_t source = kHeaderBytes + static_cast<uint32_t>(namesSize);
    source += source & 1;
    const size_t end = source + 4 * size_t(tableCount) * strategyCount * interruptCount;
    if (end > block->size()) {
      failures.Fail("%s: the pack's definitions run past its end", asset);
    } else {
      for (int32_t t = 0; t < tableCount; ++t) {
        for (int32_t s = 0; s < strategyCount; ++s, ++rows) {
          const uint32_t packStrategy = static_cast<uint32_t>(s + 1051);
          const uint32_t recordStrategy = static_cast<uint32_t>(s) + tb::kInterruptFirstStrategyId;
          if (packStrategy != recordStrategy) failures.Fail("%s: table %d row %d is strategy %u, the pack's %u", asset, t, s, recordStrategy, packStrategy);
          for (int32_t i = 0; i < interruptCount; ++i, source += 4, ++definitions) {
            const uint32_t packNext = static_cast<uint32_t>(BigI16(data + source) + 1051);
            const int32_t packMethod = BigI16(data + source + 2);
            const tb::tableInterruptMethodsDbDefinition_s& definition = record.Definition(t, s, i);
            const uint32_t next = definition.defaultNextStrategy + tb::kInterruptFirstStrategyId;
            const int32_t method = static_cast<int32_t>(definition.handlerMethod);
            if (next != packNext || method != packMethod) {
              failures.Fail("%s: %s %s %s leads to %u by method %d, the pack's %u by %d", asset, record.tableNames[t].c_str(), record.strategyNames[s].c_str(), record.interruptNames[i].c_str(), next, method, packNext, packMethod);
            }
          }
        }
      }
      for (size_t at = end; at < block->size(); ++at) {
        if ((*block)[at] != 0) failures.Fail("%s: the pack's byte at +0x%zx, after the definitions, is not zero", asset, at);
      }
    }
    if (failures.Count() == before) ++same;
    loaded.release(loaded.data);
  }

  std::printf("interruptmethods: %u assets, %u the same as the pack, %llu names, %llu rows and %llu definitions compared\n", assets, same, static_cast<unsigned long long>(names), static_cast<unsigned long long>(rows), static_cast<unsigned long long>(definitions));
  if (failures.Count() > 0) {
    std::printf("interruptmethods_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("interruptmethods_check: all match\n");
  return 0;
}
