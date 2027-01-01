// loader_bench: how long the animation, reqspinata and interruptmethods loaders take to build each installed asset of
// their type, the costliest types of the long frames on a scene change (docs/native_profiling.md 10). Every asset of a
// type is built once to warm the file cache, then again timed; the figures are the timed pass's total, mean, median,
// worst and the slowest assets.
//
// Usage: loader_bench <install content folder> [anim|reqspinata|interruptmethods] [<first n assets>] [<csv file>]: the csv
// gets every timed build (type, asset, microseconds). Not run by ctest: it measures, it checks nothing.

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"

namespace detip::native::assets {
extern const Loader kLoaderAnim;
extern const Loader kLoaderReqspinata;
extern const Loader kLoaderInterruptmethods;
}  // namespace detip::native::assets

namespace {

namespace fs = std::filesystem;
namespace assets = detip::native::assets;

struct Bench {
  std::string_view type;
  const assets::Loader* loader;
};

constexpr Bench kBenches[] = {{"anim", &assets::kLoaderAnim}, {"reqspinata", &assets::kLoaderReqspinata}, {"interruptmethods", &assets::kLoaderInterruptmethods}};

// Builds every asset of the type once (released at once); the time of each build in microseconds, by name.
std::vector<std::pair<double, std::string>> Pass(const assets::Index& index, const fs::path& content, const Bench& bench, uint32_t limit, uint32_t* failed) {
  std::vector<std::pair<double, std::string>> times;
  for (uint32_t row_index = 0; row_index < index.Count(); ++row_index) {
    const assets::IndexRow& row = index.Row(row_index);
    if (row.type != bench.type || row.file.empty()) continue;
    if (limit != 0 && times.size() >= limit) break;
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    assets::Loaded loaded;
    std::string problem;
    const auto start = std::chrono::steady_clock::now();
    const bool ok = bench.loader->load(assets::LoadRequest{row, file, index}, loaded, &problem);
    const auto end = std::chrono::steady_clock::now();
    if (!ok) {
      ++*failed;
      continue;
    }
    if (loaded.release) loaded.release(loaded.data);
    times.emplace_back(std::chrono::duration<double, std::micro>(end - start).count(), row.name);
  }
  return times;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::printf("usage: loader_bench <install content folder> [anim|reqspinata|interruptmethods] [<first n assets>] [<csv file>]\n");
    return 1;
  }
  const fs::path content = argv[1];
  const std::string_view only = argc > 2 ? argv[2] : "";
  const uint32_t limit = argc > 3 ? static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10)) : 0;
  FILE* const csv = argc > 4 ? std::fopen(argv[4], "w") : nullptr;
  assets::Index index;
  std::string why;
  if (!index.Load(content, &why)) {
    std::printf("loader_bench: no index in %s (%s)\n", content.string().c_str(), why.c_str());
    return 1;
  }
  for (const Bench& bench : kBenches) {
    if (!only.empty() && only != bench.type) continue;
    uint32_t failed = 0;
    Pass(index, content, bench, limit, &failed);
    failed = 0;
    std::vector<std::pair<double, std::string>> times = Pass(index, content, bench, limit, &failed);
    if (times.empty()) {
      std::printf("%s: no assets\n", std::string(bench.type).c_str());
      continue;
    }
    if (csv != nullptr) {
      for (const auto& [us, name] : times) std::fprintf(csv, "%s,%s,%.1f\n", std::string(bench.type).c_str(), name.c_str(), us);
    }
    std::sort(times.begin(), times.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    double total = 0;
    for (const auto& [us, name] : times) total += us;
    std::printf("%s: %zu built (%u refused), %.1f ms in all, mean %.1f us, median %.1f us, worst %.1f us\n", std::string(bench.type).c_str(), times.size(), failed, total / 1000, total / times.size(), times[times.size() / 2].first, times.front().first);
    for (size_t i = 0; i < std::min<size_t>(5, times.size()); ++i) {
      std::printf("  %9.1f us %s\n", times[i].first, times[i].second.c_str());
    }
  }
  if (csv != nullptr) std::fclose(csv);
  return 0;
}
