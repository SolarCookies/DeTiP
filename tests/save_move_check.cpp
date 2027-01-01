// save_move_check: the player's saves moved to another folder (platform/platform_save_move.h): none there, moved whole, set aside
// beside saves that are there already, a copy that was cut short before, and a place that cannot be written to.
//
// Usage: save_move_check. Exits 0 when every check holds, 1 when any fails.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include "platform/platform_files.h"
#include "platform/platform_save_move.h"

namespace {

namespace fs = std::filesystem;
namespace platform = detip::native::platform;
using platform::SaveMove;

int g_failed = 0;

void Check(bool holds, std::string_view what) {
  std::printf("%s: %.*s\n", holds ? "ok" : "FAILED", int(what.size()), what.data());
  if (!holds) ++g_failed;
}

void Write(const fs::path& file, std::string_view text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}

std::string Read(const fs::path& file) {
  std::ifstream stream(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(stream), {}};
}

const fs::path kProfile = fs::path("B13EBABEBABEBABE") / "4D53085F" / "00000001" / "pinpro" / "profile.txt";
const fs::path kAccount = fs::path("rexliveless") / "account.json";

}  // namespace

int main() {
  const fs::path root = fs::temp_directory_path() / "detip_save_move_check";
  fs::remove_all(root);
  const fs::path app = root / "app" / "retip";
  const fs::path shared = root / "games" / "DeTiP" / "saves";

  Check(platform::MoveSaves(app, shared) == SaveMove::kNothing && !fs::exists(shared), "no saves, nothing made");
  fs::create_directories(app / "rexliveless");
  Check(platform::MoveSaves(app, shared) == SaveMove::kNothing, "folders without a file are no saves");

  Write(app / kProfile, "first");
  Write(app / kAccount, std::string(3 << 20, 'a'));
  Write(app / "empty.txt", "");
  Write(root / "games" / "DeTiP" / "saves.part" / "left.txt", "cut short");
  fs::create_directories(shared / "rexliveless");
  Check(platform::MoveSaves(app, shared) == SaveMove::kMoved, "moved");
  Check(Read(shared / kProfile) == "first" && fs::file_size(shared / kAccount) == 3 << 20 && fs::exists(shared / "empty.txt"), "every file is there, whole");
  Check(!fs::exists(shared / "left.txt") && !fs::exists(root / "games" / "DeTiP" / "saves.part"), "nothing is left of a copy that was cut short");
  Check(!fs::exists(app) && Read(root / "app" / "retip_moved" / kProfile) == "first", "the old folder has another name");
  Check(platform::MoveSaves(app, shared) == SaveMove::kNothing, "and is not moved again");

  Write(app / kProfile, "second");
  fs::path aside;
  Check(platform::MoveSaves(app, shared, &aside) == SaveMove::kSetAside, "set aside");
  Check(Read(shared / kProfile) == "first" && Read(aside / kProfile) == "second", "the saves that were there stay in use");
  Write(app / kProfile, "third");
  const fs::path before = aside;
  Check(platform::MoveSaves(app, shared, &aside) == SaveMove::kSetAside && aside != before && Read(before / kProfile) == "second" && Read(aside / kProfile) == "third", "a second time takes a new folder");

  Write(app / kProfile, "fourth");
  Write(root / "file", "not a folder");
  Check(platform::MoveSaves(app, root / "file" / "saves") == SaveMove::kFailed && Read(app / kProfile) == "fourth", "a place that cannot be written to leaves them where they are");

  fs::remove_all(root);
  return g_failed == 0 ? 0 : 1;
}
