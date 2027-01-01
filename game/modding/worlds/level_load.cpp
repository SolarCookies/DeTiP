#include "game/modding/worlds/level_load.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "fabric/content/content.h"
#include "fabric/names.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/audio/audio.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/materials/materials.h"
#include "game/modding/modding.h"
#include "game/modding/models/models.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/worlds/level_edits.h"
#include "game/modding/worlds/level_kinds.h"
#include "game/modding/worlds/mod_worlds.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"

namespace detip::native::modding::worlds {

namespace {

namespace mk = marker;

struct Level {
  std::string_view markers;            // the markers asset
  std::string_view world;              // as a map edit names it
  const GameLevel* from = nullptr;     // the game's one a mod's is made from; null for the game's own
};

constexpr Level kGameLevels[] = {
    {"aid_marker_pinata_game_newfrontend_garden", "TiP/TitleScreen"},
    {"aid_marker_pinata_game_garden_base", "TiP/Garden"},
    {"aid_marker_pinata_game_garden_arctic_base", "TiP/Arctic"},
    {"aid_marker_pinata_game_garden_desert_base", "TiP/Desert"},
};

// The game's levels, then the mods'.
std::span<const Level> Levels() {
  static const std::vector<Level> levels = [] {
    std::vector<Level> all(std::begin(kGameLevels), std::end(kGameLevels));
    for (const ModWorld& world : ModWorlds()) {
      all.push_back({world.markers, world.path, world.from});
    }
    return all;
  }();
  return levels;
}

// The edits each level was last made with, by its place in Levels: what the markers of the mods' avatars name.
std::vector<std::vector<fabric::content::WorldEdit>>& Edits() {
  static std::vector<std::vector<fabric::content::WorldEdit>> edits(Levels().size());
  return edits;
}

constexpr std::string_view kGarden = "TiP/Garden";

// The params asset that says which class a tag's object is of, but for the pinatas and helpers.
constexpr const char* kAvatarParams = "aid_objparams_pinata_avatar_{}";
constexpr const char* kActorParams = "aid_objparams_pinata_actor_{}";

// The room an asset's name takes.
constexpr size_t kAssetNameSize = 128;

// The level a markers asset is of, by its place in Levels; past the last for any other.
size_t LevelOf(const uint8_t* aid) {
  const uint64_t wanted = asset::LoadAid(aid);
  size_t level = 0;
  for (; level < Levels().size(); ++level) {
    uint8_t known[mk::kAidSize];
    asset::statsCommonGetStatsAidFromTag(std::string(Levels()[level].markers).c_str(), known);
    if (asset::LoadAid(known) == wanted) {
      break;
    }
  }
  return level;
}

bool AssetNamed(std::string_view name, uint8_t* aid) {
  asset::statsCommonGetStatsAidFromTag(std::string(name).c_str(), aid);
  return asset::LoadAid(aid) != 0 && asset::assetDbExists(aid) != 0;
}

// A tag of the game by its short name ("apple"), as the old files have most of them. Several can share one: the first is
// meant, as it was then (Fruit_apple, not the tree). A late species' name counts without its zz1 to zz3 too.
int32_t TagOfShortName(std::string_view name) {
  static const std::unordered_map<std::string, int32_t> tagsByName = [] {
    std::unordered_map<std::string, int32_t> found;
    for (int32_t tag = tags::kNullTag + 1; tag < tags::kBaseEnd; ++tag) {
      if (support::supportPinataTagIsUsable(tag) == 0) {
        continue;
      }
      const std::string shortName = things::Lowered(support::supportPinataTagGetShortestName(tag));
      found.emplace(shortName, tag);
      if (shortName.size() > 3 && shortName.starts_with("zz") && shortName[2] >= '1' && shortName[2] <= '3') {
        found.emplace(shortName.substr(3), tag);
      }
    }
    return found;
  }();
  const auto found = tagsByName.find(things::Lowered(name));
  return found != tagsByName.end() ? found->second : tags::kNoTag;
}

// A tag by its short name, its whole one, or its number as an old file may have it.
int32_t TagNamed(std::string_view name) {
  if (std::ranges::all_of(name, [](char c) { return c >= '0' && c <= '9'; })) {
    const int32_t tag = std::atoi(std::string(name).c_str());
    return tags::IsTag(tag) ? tag : tags::kNoTag;
  }
  const int32_t tag = TagOfShortName(name);
  return tag != tags::kNoTag ? tag : things::TagNamed(name);
}

// The mods' own models that edits place are made as those of props.
constexpr std::string_view kPlacedModelKind = "pinata_avatar_prop";

std::string OwnModelNamed(std::string_view path, std::string* why) {
  const std::optional<models::MadeModel> made = models::MakeModelOf(path, kPlacedModelKind, why);
  return made ? made->asset : std::string();
}

uint32_t CueNamed(std::string_view name) {
  const uint32_t cue = audio::audioCueIdGetToken(std::string(name).c_str());
  return static_cast<uint8_t>(audio::audioCueExists(cue)) != 0 ? cue : 0;
}

// The class of a params asset's object, 0 when it can't be opened.
int32_t ClassOfParams(const uint8_t* aid) {
  obj::objParams_s* const params = asset::assetDbExists(aid) != 0 ? obj::objParamsAssetOpenDuplicate(aid) : nullptr;
  if (params == nullptr) {
    return 0;
  }
  const std::string_view name(params->classId, strnlen(params->classId, sizeof(params->classId)));
  constexpr std::string_view kPrefix = "objDefId_";
  const int32_t id = name.starts_with(kPrefix) ? static_cast<int32_t>(obj::objDefGetIdFromClassName(std::string(name.substr(kPrefix.size())).c_str())) : 0;
  gl::glMemFree(params);
  return id;
}

int32_t ClassOfTag(int32_t tag) {
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  if (tagClass == support::kTagClassNone) {
    return 0;
  }
  const std::string_view className = support::supportPinataTagClassName(tagClass);
  uint8_t aid[mk::kAidSize];
  if (AssetNamed(std::vformat(kAvatarParams, std::make_format_args(className)), aid) || AssetNamed(std::vformat(kActorParams, std::make_format_args(className)), aid)) {
    return ClassOfParams(aid);
  }
  return 0;
}

// The class of what a marker makes, 0 for one that is only known as it is made.
int32_t ClassOfMarker(const mk::marker_s& marker) {
  switch (marker.common.markerId) {
    case 3: return obj::kDefIdAvatar;
    case 13: return ClassOfParams(marker.avatarParams.aid);
    case 27:
    case 37: return ClassOfTag(marker.pinataPlaceTag.tag);
    default: return 0;
  }
}

bool MakesOne(const mk::marker_s& marker, std::string_view className) {
  const int32_t wanted = static_cast<int32_t>(obj::objDefGetIdFromClassName(std::string(className).c_str()));
  for (int32_t id = ClassOfMarker(marker); id != 0; id = obj::objDefGetUnit(id)->parentId) {
    if (id == wanted) {
      return true;
    }
  }
  return false;
}

std::string NameOfAsset(const uint8_t* aid) {
  char name[kAssetNameSize] = {};
  return asset::assetDbFindByHash(name, aid) != 0 ? name : "";
}

std::string Describe(const mk::marker_s& marker) {
  switch (marker.common.markerId) {
    case 3: return NameOfAsset(marker.avatar.modelAid);
    case 13: return NameOfAsset(marker.avatarParams.aid);
    case 25: return NameOfAsset(marker.pinataPlaceObj.groupAid);
    case 27:
    case 37: return support::supportPinataTagName(marker.pinataPlaceTag.tag);
    case 38: return NameOfAsset(marker.gardenFeature.aid);
    default: return mk::kMarkerTypeNames[marker.common.markerId];
  }
}

int32_t SignToWorld(std::string_view path, std::string* why) {
  if (path.empty()) {
    *why = "it names no world";
    return 0;
  }
  const ModWorld* const world = ModWorldAt(path);
  if (const int32_t tag = world != nullptr ? SignTo(*world) : tags::kNoTag; tag != tags::kNoTag) {
    return tag;
  }
  *why = std::format("{} is no world of a mod that can be entered", path);
  return 0;
}

const Names& GameNames() {
  static const Names names{
      .asset = AssetNamed,
      .ownModel = OwnModelNamed,
      .tag = TagNamed,
      .cue = CueNamed,
      .isClass = [](std::string_view name) { return obj::objDefGetIdFromClassName(std::string(name).c_str()) != 0; },
      .makesOne = MakesOne,
      .isWaySign = [](int32_t tag) { return ModWorldOfSign(tag) != nullptr; },
      .describe = Describe,
      .signTo = SignToWorld,
  };
  return names;
}

std::vector<mk::marker_s> MarkersOf(const mk::markerList_s& list) {
  const auto* const first = reinterpret_cast<const mk::marker_s*>(&list + 1);
  return {first, first + list.numMarkers};
}

mk::markerList_s* ListOf(const std::vector<mk::marker_s>& markers) {
  const uint32_t size = static_cast<uint32_t>(sizeof(mk::markerList_s) + markers.size() * sizeof(mk::marker_s));
  auto* const list = static_cast<mk::markerList_s*>(gl::glMemAlloc(size));
  list->numMarkers = static_cast<uint32_t>(markers.size());
  list->size = size;
  if (!markers.empty()) {
    std::memcpy(list + 1, markers.data(), markers.size() * sizeof(mk::marker_s));
  }
  return list;
}

// The kinds of object a mod's world has its own of in place of those of the world it is made from.
std::vector<std::string> KindsOwned(std::string_view world) {
  std::vector<std::string> kinds;
  for (fabric::content::OwnedKind& owned : fabric::content::WorldOwnedKinds(world)) {
    kinds.push_back(std::move(owned.kind));
  }
  return kinds;
}

// What the edit at a place of a level says an object of its wears, if anything.
void Dress(size_t level, size_t place, const avatar::avatarInst_s& made) {
  if (level >= Edits().size() || place >= Edits()[level].size()) {
    return;
  }
  const fabric::content::WorldEdit& edit = Edits()[level][place];
  const std::string material = MaterialOf(edit);
  if (material.empty()) {
    return;
  }
  if (std::string why; !materials::MaterialPutOn(&made, material, &why)) {
    fabric::content::WorldEditProblem(edit, "its material isn't shown: " + why);
  }
}

}  // namespace

void MakePlacedModels() {
  for (const Level& level : Levels()) {
    for (const fabric::content::WorldEdit& edit : fabric::content::WorldEdits(level.world)) {
      const auto model = edit.values.find("model");
      const std::string* const name = model != edit.values.end() ? std::get_if<std::string>(&model->second) : nullptr;
      if (name != nullptr && models::IsModelPath(*name)) {
        std::string why;
        models::MakeModelOf(*name, kPlacedModelKind, &why);
      }
    }
  }
}

void EditLevel(const uint8_t* aid, Ptr<marker::markerList_s>& list) {
  if (!Active() || list == nullptr) {
    return;
  }
  const size_t level = LevelOf(aid);
  if (level == Levels().size()) {
    return;
  }
  const std::string_view world = Levels()[level].world;
  const GameLevel* const from = Levels()[level].from;
  std::vector<fabric::content::WorldEdit>& edits = Edits()[level];
  edits = fabric::content::WorldEdits(world);
  if (edits.empty() && from == nullptr) {
    return;
  }
  const std::vector<mk::marker_s> own = MarkersOf(*list);
  std::vector<mk::marker_s> markers = own;
  if (from != nullptr) {
    StartWorld(KindsOwned(world), from->world == kGarden, markers);
  }
  uint32_t counts[4] = {};
  for (size_t i = 0; i < edits.size(); ++i) {
    const fabric::content::WorldEdit& edit = edits[i];
    if (fabric::Same(edit.kind, kWorldSignpost) && world != kGarden) {
      // A world built on the garden has the edits of it, which are right there.
      if (from == nullptr || fabric::Same(edit.path, world)) {
        fabric::content::WorldEditProblem(edit, "a signpost to a world can only stand in the garden");
      }
      continue;
    }
    const EditResult result = MakeEdit(edit, {.level = static_cast<uint32_t>(level), .edit = static_cast<uint32_t>(i)}, GameNames(), markers);
    ++counts[static_cast<size_t>(result.change)];
    for (const std::string& problem : result.problems) {
      fabric::content::WorldEditProblem(edit, problem);
    }
    if (!result.done.empty()) {
      platform::LogInfo("mods: {}, edit {}: {}", edit.path, edit.name, result.done);
    }
  }
  if (from != nullptr) {
    KeepWayBack(own, markers);
  }
  gl::glMemFree(list);
  list = ListOf(markers);
  platform::LogInfo("mods: the level of {} has {} markers: {} added, {} changed and {} left out by {} edits", world, markers.size(), counts[static_cast<size_t>(Change::kAdded)], counts[static_cast<size_t>(Change::kChanged)], counts[static_cast<size_t>(Change::kRemoved)], edits.size());
}

const fabric::content::WorldEdit* EditOfMarker(const mk::marker_ModAvatar_Structure_s& marker, std::string_view* world) {
  if (marker.level >= Edits().size() || marker.edit >= Edits()[marker.level].size()) {
    return nullptr;
  }
  *world = Levels()[marker.level].world;
  return &Edits()[marker.level][marker.edit];
}

void DressByEdit(const mk::marker_Avatar_Structure_s& marker, const avatar::avatarInst_s& made) {
  Dress(marker.dressedInLevel, marker.dressedByEdit - 1u, made);
}

void DressByEdit(const mk::marker_PinataPlaceTag_Structure_s& marker, const avatar::avatarInst_s& made) {
  Dress(marker.addedInLevel, marker.common.addedByMod - 1u, made);
}

}  // namespace detip::native::modding::worlds
