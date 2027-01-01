// DeTiP native: a self test of the asset cache (assets/asset_cache.h, docs/native_assets.md 3.4 to 3.7): the default
// budget, level 1 bytes kept and trimmed least recently used first, the small window with Streamed Assets on, level 2
// entries kept Resident, taken back, dropped and freed, a policy change letting go of what it no longer keeps, and the
// content layer reading a file once and then from the cache, and small files read ahead (assets/asset_read_ahead.h) of
// who asks for them, and the shelf that keeps them for the next start (assets/asset_shelf.h).
//
// It prints every failed check and exits 1 when any failed.

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "assets/asset_cache.h"
#include "assets/asset_content.h"
#include "assets/asset_read_ahead.h"
#include "assets/asset_shelf.h"

namespace {

using namespace detip::native::assets;

int failures = 0;

void Check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what);
    ++failures;
  }
}

constexpr uint64_t kGiB = 1024ull * 1024 * 1024;

ContentBytes BytesOf(size_t size) {
  return ContentBytes(std::vector<uint8_t>(size, 0x5A));
}

// A built entry standing in for the service's: freeing it counts.
struct FakeEntry {
  int kind = 0;
};
int freed = 0;
void FreeFake(void* entry) {
  ++freed;
  delete static_cast<FakeEntry*>(entry);
}

void DefaultBudget() {
  Check(CacheDefaultBudget(32 * kGiB) == 16 * kGiB, "32 GB of system memory gives half of it");
  Check(CacheDefaultBudget(6 * kGiB) == 2 * kGiB, "6 GB gives the system memory less 4 GB");
  Check(CacheDefaultBudget(2 * kGiB) == kGiB / 2, "2 GB gives the 512 MB floor");
}

void ContentLeastRecentlyUsed() {
  Cache cache;
  cache.SetPolicy({.streamed = false, .budget = 100});
  cache.KeepContent("a", BytesOf(40));
  cache.KeepContent("b", BytesOf(40));
  Check(cache.ResidentBytes() == 80 && cache.ContentCount() == 2, "two files kept under the budget");
  cache.KeepContent("c", BytesOf(40));
  Check(!cache.FindContent("a") && cache.FindContent("b") && cache.FindContent("c"), "over the budget, the oldest file goes first");
  Check(cache.ResidentBytes() == 80, "trimmed to under the low mark");
  cache.FindContent("b");  // b is now the most recently used
  cache.KeepContent("d", BytesOf(40));
  Check(cache.FindContent("b") && !cache.FindContent("c") && cache.FindContent("d"), "a hit makes a file the most recently used");
  cache.KeepContent("huge", BytesOf(101));
  Check(!cache.FindContent("huge"), "a file larger than the budget is not kept");
  cache.KeepContent("b", BytesOf(10));
  Check(cache.FindContent("b").Size() == 40, "a file kept already stays as it is");
}

void StreamedWindow() {
  Cache cache;
  cache.SetPolicy({.streamed = true, .budget = 8 * kGiB});
  Check(!cache.KeepsBuilt(), "Streamed Assets on keeps no built asset");
  cache.KeepContent("a", BytesOf(kStreamedContentWindow / 2));
  cache.KeepContent("b", BytesOf(kStreamedContentWindow / 2));
  Check(cache.ContentCount() == 2, "the window holds the files read last");
  cache.KeepContent("c", BytesOf(kStreamedContentWindow / 2));
  Check(!cache.FindContent("a") && cache.FindContent("c"), "past the window, the oldest goes");
  Check(cache.ResidentBytes() <= kStreamedContentWindow, "the window is the limit with Streamed Assets on");
}

void BuiltEntries() {
  freed = 0;
  Cache cache;
  cache.SetPolicy({.streamed = false, .budget = 100});
  Check(cache.KeepsBuilt(), "Streamed Assets off keeps built assets");
  FakeEntry* one = new FakeEntry{1};
  FakeEntry* two = new FakeEntry{2};
  cache.KeepBuilt(1, one, 30, FreeFake);
  cache.KeepBuilt(2, two, 30, FreeFake);
  Check(cache.BuiltCount() == 2 && cache.ResidentBytes() == 60, "two built entries Resident");
  Check(cache.TakeBuilt(1) == one && cache.BuiltCount() == 1 && cache.ResidentBytes() == 30, "an Open takes a Resident entry back");
  Check(cache.TakeBuilt(1) == nullptr, "taken entries are no longer the cache's");
  Check(freed == 0, "taking back frees nothing");
  cache.KeepBuilt(1, one, 30, FreeFake);
  cache.KeepContent("file", BytesOf(50));  // 110: over the budget, the oldest (entry 2) goes
  Check(cache.TakeBuilt(2) == nullptr && freed == 1, "the budget trims built entries least recently used first");
  Check(cache.ResidentBytes() == 80, "the total counts both levels");
  FakeEntry* three = new FakeEntry{3};
  cache.KeepBuilt(3, three, 10, FreeFake);
  cache.DropBuilt([](const void* entry) { return static_cast<const FakeEntry*>(entry)->kind == 3; }, EvictReason::kVerify);
  Check(cache.TakeBuilt(3) == nullptr && freed == 2 && cache.BuiltCount() == 1, "dropping a type frees its entries only");
  cache.SetPolicy({.streamed = true, .budget = 100});
  Check(cache.BuiltCount() == 0 && freed == 3, "Streamed Assets turned on frees every Resident entry");
  Check(static_cast<bool>(cache.FindContent("file")), "and keeps the bytes the window holds");
  FakeEntry* four = new FakeEntry{4};
  cache.KeepBuilt(4, four, 10, FreeFake);
  Check(cache.BuiltCount() == 0 && freed == 4, "an entry offered while built assets are not kept is freed at once");
  cache.SetPolicy({.streamed = false, .budget = 100});
  cache.KeepBuilt(5, new FakeEntry{5}, 10, FreeFake);
  cache.Clear(EvictReason::kShutdown);
  Check(cache.BuiltCount() == 0 && cache.ContentCount() == 0 && cache.ResidentBytes() == 0 && freed == 5, "Clear lets go of everything");
}

void ContentLayer() {
  const std::filesystem::path file = std::filesystem::temp_directory_path() / "detip_asset_cache_check.bin";
  {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << "content bytes";
  }
  TheCache().SetPolicy({.streamed = false, .budget = 1024 * 1024});
  std::string problem;
  const ContentBytes first = ContentRead(file, &problem);
  Check(first && first.Text() == "content bytes", "the content layer reads an installed file");
  Check(TheCache().ContentCount() == 1, "and offers its bytes to the cache");
  std::filesystem::remove(file);
  const ContentBytes second = ContentRead(file, &problem);
  Check(second && second.Bytes().data() == first.Bytes().data(), "the next read takes the kept bytes, not the disk");
  TheCache().Clear(EvictReason::kShutdown);
  const ContentBytes gone = ContentRead(file, &problem);
  Check(!gone && problem.starts_with("cannot open "), "a file that cannot be read gives no bytes and says why");
}

// Whether the bytes of a file come into the cache within two seconds.
bool ComesIntoCache(const std::filesystem::path& file) {
  for (int i = 0; i < 200 && !TheCache().HasContent(file.generic_string()); ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return TheCache().HasContent(file.generic_string());
}

void OpenShelf(const std::filesystem::path& content) {
  ShelfOpen(content, 1024 * 1024);
  ShelfWait(false);
}

void ReadingAhead() {
  const std::filesystem::path content = std::filesystem::temp_directory_path() / "detip_read_ahead_check";
  Index index;
  const auto install = [&](const char* name, const char* type, const char* file) {
    const std::filesystem::path path = content / file;
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary | std::ios::trunc) << name;
    index.Add({.name = name, .aid = index.Count() + 1ull, .type = type, .file = file});
    return InstalledFile(content, index.Row(index.Count() - 1));
  };
  const std::filesystem::path model = install("aid_model_garden_worm_default", "model", "model/worm.glb");
  const std::filesystem::path events = install("aid_animevents_garden_worm_eat", "animevents", "animevents/worm_eat.json");
  const std::filesystem::path eat = install("aid_anim_garden_worm_eat", "anim", "anim/worm_eat.glb");
  const std::filesystem::path loose = install("aid_anim_nobody_waves", "anim", "anim/nobody_waves.glb");
  TheCache().SetPolicy({.streamed = false, .budget = 1024 * 1024});

  OpenShelf(content);
  ReadAheadStart(index, content, 1024 * 1024);
  Check(ComesIntoCache(events) && ComesIntoCache(loose), "small files and the animations of no model are read ahead");
  Check(!TheCache().HasContent(eat.generic_string()) && !TheCache().HasContent(model.generic_string()), "a model's animations wait for it, and models are not read ahead");
  ReadAheadOfModel("aid_model_garden_worm_default");
  Check(ComesIntoCache(eat), "a model opened brings its animations");
  std::filesystem::remove_all(content);
  std::string problem;
  Check(ContentExists(eat) && ContentRead(eat, &problem).Text() == "aid_anim_garden_worm_eat", "a file read ahead needs the disk no more");
  Check(ContentExists(model), "a file listed ahead is known to be there without asking the disk");
  ReadAheadStop();
  ShelfClose();
  ReadAheadOfModel("aid_model_garden_worm_default");
  TheCache().Clear(EvictReason::kShutdown);
  Check(!ContentRead(eat, &problem), "a file gone since is missed when it is read");

  // What was read is on the shelf now, for the next start.
  OpenShelf(content);
  Check(ContentRead(eat, &problem).Text() == "aid_anim_garden_worm_eat" && TheCache().HasContent(events.generic_string()), "the shelf brings the files read before");
  Check(!TheCache().HasContent(model.generic_string()), "and none that was not");
  ShelfClose();
  TheCache().Clear(EvictReason::kShutdown);
  const std::filesystem::path shelf = ShelfFile(content);
  std::filesystem::resize_file(shelf, std::filesystem::file_size(shelf) - 1);
  OpenShelf(content);
  Check(TheCache().ContentCount() == 2, "an entry cut short is left out, and only that one");
  ShelfClose();
  TheCache().Clear(EvictReason::kShutdown);
  OpenShelf(content);
  Check(TheCache().ContentCount() == 2, "and the shelf was written again without it");
  ShelfClose();
  TheCache().Clear(EvictReason::kShutdown);
}

// The shelf of a content folder whose file changed since. A folder is listed once a run, so this is a run of its own, the first
// time (`changed` false) to shelve the file and the second to find it changed.
int ShelfRun(const std::filesystem::path& content, bool changed) {
  TheCache().SetPolicy({.streamed = false, .budget = 1024 * 1024});
  OpenShelf(content);
  Check(!TheCache().HasContent((content / "a.json").generic_string()) && TheCache().HasContent((content / "b.json").generic_string()) == changed, "only a file that is as it was comes from the shelf");
  std::string problem;
  Check(ContentRead(content / "a.json", &problem).Text() == (changed ? "new" : "old"), "a changed file is read from its own place");
  Check(ContentRead(content / "b.json", &problem).Text() == "same", "and the others as they were");
  ShelfClose();
  return failures;
}

void ShelfAfterChange(const char* program) {
  const std::filesystem::path content = std::filesystem::temp_directory_path() / "detip_shelf_check";
  std::filesystem::create_directories(content);
  const auto write = [&](const char* name, const char* text) { std::ofstream(content / name, std::ios::binary | std::ios::trunc) << text; };
  const auto run = [&](const char* how) { return std::system(std::format("{} {} {}", program, how, content.string()).c_str()); };
  std::filesystem::remove(ShelfFile(content));
  write("a.json", "old");
  write("b.json", "same");
  Check(run("--shelve") == 0, "files are put on the shelf");
  std::this_thread::sleep_for(std::chrono::milliseconds(50));  // the same size, so only the time tells
  write("a.json", "new");
  Check(run("--shelved") == 0, "and one that changed is not taken from it");
  std::filesystem::remove_all(content);
  std::filesystem::remove(ShelfFile(content));
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 3) {
    return ShelfRun(argv[2], std::string_view(argv[1]) == "--shelved");
  }
  DefaultBudget();
  ContentLeastRecentlyUsed();
  StreamedWindow();
  BuiltEntries();
  ContentLayer();
  ReadingAhead();
  ShelfAfterChange(argv[0]);
  if (failures != 0) {
    std::printf("asset_cache_check: %d failed\n", failures);
    return 1;
  }
  std::printf("asset_cache_check: all passed\n");
  return 0;
}
