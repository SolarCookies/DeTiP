#include "game/modding/ui/ui_library.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <span>

#include "assets/asset_made_store.h"
#include "fabric/content/localisation.h"
#include "fabric/hash.h"
#include "fabric/names.h"
#include "fabric/ui/document.h"
#include "game/modding/models/models.h"
#include "game/modding/ui/ui_assets.h"
#include "game/modding/ui/ui_textures.h"
#include "game/modding/ui/ui_things.h"
#include "platform/platform_log.h"

namespace detip::native::modding::ui {

namespace {

using fabric::ui::LibraryItem;
using Clock = std::chrono::steady_clock;

constexpr std::string_view kTextType = "loctext";
constexpr std::string_view kTagField = "tag";     // the end of a field's name that holds a tag: "eggTag"
constexpr std::string_view kTagDbField = "tagdb";  // a tag group's
constexpr std::string_view kOwnTagField = "owntag";  // a stats file's own, which the game doesn't read (ui_things.cpp, StatsTags)
constexpr size_t kFolderFills = 60;  // a folder of more is split by the names' next word
constexpr size_t kFolderHolds = 4;   // a word fewer than this begin with makes no folder

// A file on its way into the tree: the name it's placed by, and the item.
struct Placed {
  std::string name;  // "pinata_ui_icon_actor_animal_133"
  uint32_t item = 0;
};

// The word of a name from `at`: up to the next '_' or the name's end.
std::string_view WordAt(const std::string& name, size_t at) {
  return std::string_view(name).substr(at, std::min(name.find('_', at), name.size()) - at);
}

// Places what is left of each name from `at` into a folder: all of them there when they are few, those that begin with the
// same word in a folder of that word when there are many. `placed` is sorted by name.
void Place(std::span<const Placed> placed, size_t at, const std::string& folder, std::vector<LibraryItem>& items) {
  const auto put = [&](const Placed& one) { items[one.item].path = folder + "/" + one.name.substr(at); };
  if (placed.size() <= kFolderFills) {
    std::for_each(placed.begin(), placed.end(), put);
    return;
  }
  for (size_t first = 0; first < placed.size();) {
    const std::string_view word = WordAt(placed[first].name, at);
    size_t end = first + 1;
    while (end < placed.size() && WordAt(placed[end].name, at) == word) {
      ++end;
    }
    // A name that ends with the word stays beside the folder of those that go on.
    const size_t next = at + word.size() + 1;
    const bool ends = placed[first].name.size() < next;
    if (ends) {
      put(placed[first++]);
    }
    if (end - first < kFolderHolds) {
      std::for_each(placed.begin() + static_cast<ptrdiff_t>(first), placed.begin() + static_cast<ptrdiff_t>(end), put);
    } else {
      Place(placed.subspan(first, end - first), next, folder + "/" + std::string(word), items);
    }
    first = end;
  }
}

// What a name is placed by: without the "aid_" and the type it begins with ("aid_texture_"), as its type is the first folder.
std::string PlacedName(std::string_view name, std::string_view type) {
  if (name.starts_with("aid_")) {
    name.remove_prefix(4);
  }
  if (name.starts_with(type) && name.substr(type.size()).starts_with('_')) {
    name.remove_prefix(type.size() + 1);
  }
  return std::string(name);
}

// An asset inside another ("aid_model_pinata_x_default#3") goes by its file's name, in a folder of the one it's in.
std::string InnerName(const assets::IndexRow& row) {
  const std::string_view owner = std::string_view(row.name).substr(0, row.name.find('#'));
  const std::string_view file = std::string_view(row.file).substr(row.file.rfind('/') + 1);
  return std::string(owner) + "/" + std::string(file.substr(0, file.rfind('.')));
}

// Two that ended up with one path, as two pictures of a model may be named alike, are told apart by a number.
void MakeUnique(std::vector<LibraryItem>& items) {
  std::vector<LibraryItem*> sorted;
  for (LibraryItem& item : items) {
    sorted.push_back(&item);
  }
  std::sort(sorted.begin(), sorted.end(), [](const LibraryItem* a, const LibraryItem* b) { return a->path != b->path ? a->path < b->path : a->name < b->name; });
  for (size_t i = 0; i < sorted.size();) {
    const std::string path = sorted[i]->path;
    for (int number = 2; ++i < sorted.size() && sorted[i]->path == path; ++number) {
      sorted[i]->path += " (" + std::to_string(number) + ")";
    }
  }
}

void LogTime(size_t count, std::string_view what, Clock::time_point start) {
  platform::LogInfo("mods: {} of the game's {} listed in {:.2f} s", count, what, std::chrono::duration<double>(Clock::now() - start).count());
}

}  // namespace

assets::ContentBytes ReadLibraryFile(const std::filesystem::path& file, std::string* why) {
  if (std::ifstream stream(file, std::ios::binary | std::ios::ate); stream) {
    std::vector<uint8_t> bytes(static_cast<size_t>(stream.tellg()));
    stream.seekg(0);
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return assets::ContentBytes(std::move(bytes));
  }
  std::string problem;
  assets::ContentBytes bytes = assets::ContentRead(file, &problem);
  if (!bytes && why != nullptr) {
    *why = problem;
  }
  return bytes;
}

GameLibrary::GameLibrary() : language_(fabric::content::CurrentLanguage()), made_names_(ReadMadeNames(language_)), made_things_(FindMadeThings()) {}

std::vector<LibraryItem> GameLibrary::Items() {
  const Clock::time_point start = Clock::now();
  const assets::Index& index = assets::ServiceIndex();
  const std::filesystem::path& content = assets::ServiceContent();
  std::vector<LibraryItem> items;
  items.reserve(index.Count());
  std::unordered_map<std::string_view, std::vector<Placed>> by_type;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const assets::IndexRow& row = index.Row(i);
    if (row.name.empty()) {
      continue;
    }
    LibraryItem item{.path = {}, .name = row.name, .kind = row.type, .file = row.file.empty() ? std::filesystem::path() : content / row.file, .made = row.made};
    if (row.name.find('#') != std::string::npos) {
      item.path = row.type + "/inside/" + InnerName(row);
    } else {
      by_type[row.type].push_back({PlacedName(row.name, row.type), static_cast<uint32_t>(items.size())});
    }
    items.push_back(std::move(item));
  }
  for (auto& [type, placed] : by_type) {
    std::sort(placed.begin(), placed.end(), [](const Placed& a, const Placed& b) { return a.name < b.name; });
    Place(placed, 0, std::string(type), items);
  }
  MakeUnique(items);
  std::sort(items.begin(), items.end(), [](const LibraryItem& a, const LibraryItem& b) { return a.path < b.path; });

  clips_.Build(items);
  languages_.clear();
  for (const fabric::content::Language& language : fabric::content::Languages()) {
    std::filesystem::path file = content / "texts" / (language.code + ".csv");
    if (std::error_code error; std::filesystem::exists(file, error)) {
      languages_.emplace_back(language.name, std::move(file));
    }
  }
  LogTime(items.size(), "files", start);
  return items;
}

std::vector<fabric::ui::Thing> GameLibrary::Things(const std::atomic<bool>& stopping) {
  const Clock::time_point start = Clock::now();
  std::vector<TaggedThing> read = ReadThings(language_, made_names_, made_things_, stopping);
  bodies_.Build(read);
  std::vector<fabric::ui::Thing> things;
  things.reserve(read.size());
  things_.clear();
  for (TaggedThing& one : read) {
    things_.emplace(one.tag, one.thing.path);
    things.push_back(std::move(one.thing));
  }
  LogTime(things.size(), "things", start);
  return things;
}

std::optional<std::string> GameLibrary::Text(const std::filesystem::path& file, std::string* why) {
  const assets::ContentBytes bytes = ReadLibraryFile(file, why);
  return bytes ? std::optional(std::string(bytes.Text())) : std::nullopt;
}

std::optional<fabric::ui::TextureShape> GameLibrary::ShapeOf(const std::filesystem::path& file, std::string* why) {
  return TextureShapeOf(file, why);
}

std::optional<fabric::ui::Image> GameLibrary::TextureLevel(const std::filesystem::path& file, uint32_t level, uint32_t face, std::string* why) {
  return ui::TextureLevel(file, level, face, why);
}

std::vector<std::pair<std::string, std::filesystem::path>> GameLibrary::Languages(const LibraryItem& item) const {
  return item.kind == kTextType ? languages_ : std::vector<std::pair<std::string, std::filesystem::path>>();
}

std::vector<std::string> GameLibrary::MadeOf(std::string_view asset) const {
  std::vector<std::string> names;
  for (models::MadeModel& model : models::ModelsMadeOf(asset)) {
    names.push_back(std::move(model.asset));
  }
  return names;
}

std::string GameLibrary::ThingMadeOf(std::string_view asset) const {
  const auto made = std::ranges::find_if(made_things_, [asset](const auto& one) { return fabric::Same(one.second, asset); });
  return made != made_things_.end() ? ThingOfTag(made->first) : std::string();
}

uint64_t GameLibrary::StampOf(const LibraryItem& item) const {
  if (!item.made) {
    return fabric::ui::StampOf(item.file);
  }
  const assets::ContentBytes bytes = ReadLibraryFile(item.file, nullptr);
  return fabric::Hash64().Part(bytes.Text()).value();
}

std::string GameLibrary::ThingOf(std::string_view field, int64_t number) const {
  const std::string name = fabric::Lower(field);
  if ((!name.ends_with(kTagField) && name != kTagDbField) || name == kOwnTagField) {
    return {};
  }
  return ThingOfTag(static_cast<int32_t>(number));
}

std::string GameLibrary::ThingOfTag(int32_t tag) const {
  const auto found = tag != tags::kNoTag ? things_.find(tag) : things_.end();
  return found != things_.end() ? found->second : std::string();
}

fabric::ui::AssetBody GameLibrary::BodyOfAsset(std::string_view path, std::string_view type, const fabric::ui::Json& values) const {
  const SeenAsset seen = SeenAs(path, type, values);
  fabric::ui::AssetBody body{.seen = seen.seen, .thing = ThingOfTag(seen.tag), .model = seen.model, .look = seen.look, .note = seen.note};
  if (std::string made = seen.alone ? std::string() : ThingMadeOf(path); !made.empty()) {
    body.seen = true;
    body.thing = std::move(made);
  }
  return body;
}

fabric::ui::StagePiece GameLibrary::PieceOf(std::string_view component, const fabric::ui::Json& values) const { return PieceOfComponent(component, values); }

bool GameLibrary::IsPatched(std::string_view target, std::string_view key, std::string_view thing, std::string_view look) const {
  return PatternOf(look, target, key) || (!thing.empty() && ThingOfTag(TagOfKey(target, key)) == thing);
}

}  // namespace detip::native::modding::ui
