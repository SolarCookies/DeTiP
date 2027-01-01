// The mods' part of a world's save (fabric/content/content.h, WorldSaveData; docs/native_fabric.md, Saved with
// the world): the saved avatars as records the game keeps in its own save, spawned again when the world loads, and each
// mod's own data (rex.world_data), by its folder, and the game's own parts (DeclareWorldSavePart), by their names.
//
//   {"format": 1, "avatars": [{"class": "MyMod/Statue", "world": "TiP/Garden", "at": {"position": [40, 0, -89]}, "values": {"colour": "Red"}}],
//    "mods": {"MyMod": {"visits": 3}}, "game": {"packets": {...}}}

#include "fabric/content/world_saves.h"

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/content/avatars.h"
#include "fabric/content/classes.h"
#include "fabric/content/components.h"
#include "fabric/content/content.h"
#include "fabric/json_read.h"
#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric::content {
namespace {

constexpr int kFormat = 1;

// The saved avatars that aren't in the world now, each a record that names its world; the
// mods' data as the world loaded with it, while there's no source to hand it to; the source; the game's parts, and
// the parts the last restore had that no declaration names, kept for the next save.
struct Kept {
  std::mutex mutex;
  nlohmann::json records = nlohmann::json::array();
  nlohmann::json mods = nlohmann::json::object();
  ModDataSource source;
  std::vector<WorldSavePartDecl> parts;
  nlohmann::json unknown_parts = nlohmann::json::object();
};

Kept& GetKept() {
  static auto* kept = new Kept();
  return *kept;
}

nlohmann::json EmptySave() {
  return {{"format", kFormat}, {"avatars", nlohmann::json::array()}};
}

nlohmann::json RecordOf(const SavedAvatar& avatar) {
  nlohmann::json record = {{"class", avatar.path}, {"world", avatar.world}, {"at", WriteTransform(avatar.at)}};
  if (!avatar.values.empty()) record["values"] = avatar.values;
  return record;
}

std::string TextOf(const nlohmann::json& record, const char* key) {
  const auto found = record.find(key);
  return found != record.end() && found->is_string() ? found->get<std::string>() : std::string();
}

// Spawns one record's avatar, saved, with the values it kept; false with `why` when it can't be now.
bool Spawn(const nlohmann::json& record, std::string* why) {
  SpawnRequest request{.path = TextOf(record, "class"), .at = {}, .values = {}, .world = TextOf(record, "world"), .saved = true};
  try {
    request.at = ReadTransform(Fields(record, "at"));
  } catch (const ReadError& error) {
    *why = error.what();
    return false;
  }
  if (const auto values = record.find("values"); values != record.end() && values->is_object()) request.values = values->dump();
  std::vector<std::string> dropped;
  if (SpawnAvatar(request, why, &dropped) == 0) return false;
  for (const std::string& value : dropped) GameWarn("saved avatar of {}: {}, so it has its class's", request.path, value);
  return true;
}

// The records a save has, each with the world it's in: those that name none (an old save's) are in `world`.
nlohmann::json RecordsOf(const nlohmann::json& save, std::string_view world) {
  nlohmann::json records = nlohmann::json::array();
  const auto avatars = save.is_object() ? save.find("avatars") : save.end();
  if (avatars == save.end() || !avatars->is_array()) {
    GameWarn("the mods' part of the world's save can't be read, so nothing of it is spawned or kept");
    return records;
  }
  for (nlohmann::json record : *avatars) {
    if (!record.is_object() || TextOf(record, "class").empty()) {
      GameWarn("a record in the world's save isn't an avatar's; it's dropped");
      continue;
    }
    if (TextOf(record, "world").empty()) record["world"] = world;
    records.push_back(std::move(record));
  }
  return records;
}

// The game's parts as a save holds them: each part's JSON by its name, the ones no declaration names kept as they came.
nlohmann::json SaveParts(const std::vector<WorldSavePartDecl>& parts, nlohmann::json kept) {
  for (const WorldSavePartDecl& part : parts) {
    const std::string text = part.save();
    if (text.empty()) continue;
    nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
    if (json.is_discarded()) GameWarn("the game's world save part {} isn't JSON; it isn't saved", part.name);
    else kept[part.name] = std::move(json);
  }
  return kept;
}

// Hands each declared part what the save had of it, empty for nothing; gives the rest, to keep.
nlohmann::json RestoreParts(const std::vector<WorldSavePartDecl>& parts, const nlohmann::json& saved) {
  nlohmann::json unknown = saved.is_object() ? saved : nlohmann::json::object();
  for (const WorldSavePartDecl& part : parts) {
    const auto found = unknown.find(part.name);
    const std::string text = found != unknown.end() ? found->dump() : std::string();
    if (found != unknown.end()) unknown.erase(found);
    part.restore(text);
  }
  return unknown;
}

}  // namespace

bool DeclareWorldSavePart(WorldSavePartDecl decl) {
  if (decl.name.empty() || !decl.save || !decl.restore) {
    GameError("a world save part needs a name, a save and a restore");
    return false;
  }
  Kept& kept = GetKept();
  std::lock_guard lock(kept.mutex);
  if (std::any_of(kept.parts.begin(), kept.parts.end(), [&decl](const WorldSavePartDecl& part) { return part.name == decl.name; })) {
    GameError("the world save part {} is declared twice", decl.name);
    return false;
  }
  kept.parts.push_back(std::move(decl));
  return true;
}

std::string WithWorldSavePart(std::string_view data, std::string_view part, const std::function<std::string(std::string_view json)>& change) {
  nlohmann::json save = data.empty() ? EmptySave() : nlohmann::json::parse(data, nullptr, false);
  const std::string name(part);
  if (!save.is_object() || (save.contains("game") && !save["game"].is_object())) {
    GameWarn("the mods' part of the world's save can't be read, so its part {} stays as it is", name);
    return std::string(data);
  }
  nlohmann::json& parts = save["game"];
  const nlohmann::json changed = nlohmann::json::parse(change(parts.contains(name) ? parts[name].dump() : std::string()), nullptr, false);
  if (changed.is_discarded()) {
    GameWarn("the game's world save part {} isn't JSON; it stays as it is", name);
    return std::string(data);
  }
  parts[name] = changed;
  return save.dump();
}

void SetModDataSource(ModDataSource source) {
  Kept& kept = GetKept();
  std::lock_guard lock(kept.mutex);
  kept.source = std::move(source);
}

std::string WorldSaveData() {
  nlohmann::json records = nlohmann::json::array();
  for (const SavedAvatar& avatar : SavedAvatars()) records.push_back(RecordOf(avatar));
  nlohmann::json mods;
  ModDataSource source;
  std::vector<WorldSavePartDecl> parts;
  nlohmann::json unknown_parts;
  {
    Kept& kept = GetKept();
    std::lock_guard lock(kept.mutex);
    for (const nlohmann::json& record : kept.records) records.push_back(record);
    mods = kept.mods;
    source = kept.source;
    parts = kept.parts;
    unknown_parts = kept.unknown_parts;
  }
  // Outside the lock: the source reads the Lua VM under its own, and the parts read the game.
  if (source.save) mods = source.save();
  nlohmann::json game = SaveParts(parts, std::move(unknown_parts));
  // Nothing to keep: the game's save stays as the game alone would write it.
  const bool has_mods = mods.is_object() && !mods.empty();
  if (records.empty() && !has_mods && game.empty()) return {};
  nlohmann::json save = EmptySave();
  save["avatars"] = std::move(records);
  if (has_mods) save["mods"] = std::move(mods);
  if (!game.empty()) save["game"] = std::move(game);
  return save.dump();
}

void RestoreWorldSave(std::string_view data, std::string_view world) {
  nlohmann::json records = nlohmann::json::array();
  nlohmann::json mods = nlohmann::json::object();
  nlohmann::json game = nlohmann::json::object();
  if (!data.empty()) {
    const nlohmann::json save = nlohmann::json::parse(data, nullptr, false);
    if (save.is_object() && save.contains("mods") && save["mods"].is_object()) mods = save["mods"];
    if (save.is_object() && save.contains("game") && save["game"].is_object()) game = save["game"];
    records = RecordsOf(save, world);
  }
  ModDataSource source;
  std::vector<WorldSavePartDecl> parts;
  {
    Kept& kept = GetKept();
    std::lock_guard lock(kept.mutex);
    kept.records = std::move(records);
    kept.mods = mods;
    source = kept.source;
    parts = kept.parts;
  }
  if (!mods.empty()) Info("world data back for {} mods", mods.size());
  if (source.restore) source.restore(mods);
  nlohmann::json unknown = RestoreParts(parts, game);
  {
    Kept& kept = GetKept();
    std::lock_guard lock(kept.mutex);
    kept.unknown_parts = std::move(unknown);
  }
}

void KeepSavedAvatar(const SavedAvatar& avatar) {
  Kept& kept = GetKept();
  std::lock_guard lock(kept.mutex);
  kept.records.push_back(RecordOf(avatar));
}

size_t SpawnSavedAvatars(std::string_view world) {
  // The world's records are out of the list while they're spawned, so an avatar and its record are never both there.
  std::vector<nlohmann::json> records;
  {
    Kept& kept = GetKept();
    std::lock_guard lock(kept.mutex);
    nlohmann::json others = nlohmann::json::array();
    for (nlohmann::json& record : kept.records) {
      if (Same(TextOf(record, "world"), world)) records.push_back(std::move(record));
      else others.push_back(std::move(record));
    }
    kept.records = std::move(others);
  }
  if (records.empty()) return 0;
  size_t spawned = 0;
  std::vector<nlohmann::json> waiting;
  for (nlohmann::json& record : records) {
    if (std::string why; Spawn(record, &why)) {
      ++spawned;
    } else {
      Info("saved avatar of {} kept for the next save, not spawned: {}", TextOf(record, "class"), why);
      waiting.push_back(std::move(record));
    }
  }
  Info("{} saved avatars back in {}, {} kept for mods that aren't loaded", spawned, world, waiting.size());
  Kept& kept = GetKept();
  std::lock_guard lock(kept.mutex);
  for (nlohmann::json& record : waiting) kept.records.push_back(std::move(record));
  return spawned;
}

}  // namespace detip::native::fabric::content
