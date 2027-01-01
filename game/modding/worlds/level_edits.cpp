#include "game/modding/worlds/level_edits.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <numbers>
#include <optional>
#include <variant>

#include "fabric/names.h"
#include "game/modding/worlds/level_kinds.h"

namespace detip::native::modding::worlds {

namespace {

namespace mk = marker;

using fabric::content::AvatarValues;
using fabric::content::Transform;
using fabric::content::WorldEdit;

constexpr uint16_t kTypeAvatar = 3;
constexpr uint16_t kTypeEmitter = 8;
constexpr uint16_t kTypePlaceTag = 27;

// The markers that make an object an edit can take: the types of Avatar, AvatarParams, PinataPlaceObj, PinataPlaceTag,
// PinataBackgroundProp, MapProp and GardenFeature.
constexpr uint16_t kObjectTypes[] = {kTypeAvatar, 13, 25, kTypePlaceTag, 28, 37, 38};

// The signposts between the garden and the trap areas. Without one a player could not come back.
constexpr int32_t kSignBack = 2167;
constexpr int32_t kWaySigns[] = {kSignBack, 2168, 2169};

// Of the garden's markers, those a mod's world made from it has: Avatar, Emitter, SoundSource, PinataSpawn,
// Live_StartingPos and MapProp.
constexpr std::string_view kSceneryKinds[] = {"Avatar", "Emitter", "SoundSource", "PinataSpawn", "Live_StartingPos", "MapProp"};

// Where the way back is in a level whose own markers have none: by the fence, as in the Dessert Desert.
constexpr ml::mlVec kPlaceOfSignBack = {157.7f, -0.2f, 77.2f};
constexpr float kTurnOfSignBack = -1.57f;

// The shadow type the levels' own props have, and the word every emitter marker of theirs has set.
constexpr uint32_t kShadowOfProps = 2;
constexpr uint32_t kEmitterWord = 1;

constexpr std::string_view kModelPrefix = "aid_model_";
constexpr double kSameScale = 1e-4;

// A property of the edit, as the type its kind declares it; `T`'s own zero for one it lacks.
template <typename T>
T ValueOf(const WorldEdit& edit, std::string_view name) {
  const auto found = edit.values.find(std::string(name));
  const T* const value = found != edit.values.end() ? std::get_if<T>(&found->second) : nullptr;
  return value != nullptr ? *value : T{};
}

// The marker keeps which edit names the material its object is dressed in as it's made (level_load.h, DressByEdit). Whether
// the edit names one.
bool Dress(const WorldEdit& edit, EditId id, mk::marker_s& marker) {
  if (MaterialOf(edit).empty()) {
    return false;
  }
  marker.avatar.dressedInLevel = static_cast<uint16_t>(id.level);
  marker.avatar.dressedByEdit = static_cast<uint16_t>(id.edit + 1);
  return true;
}

float Radians(double degrees) {
  return static_cast<float>(degrees * std::numbers::pi / 180.0);
}

// The edit's place and turn on a marker, and the first of its three scales.
void PutAt(const Transform& at, mk::marker_s& marker) {
  mk::marker_Common_Structure_s& common = marker.common;
  common.pos.x = static_cast<float>(at.position[0]);
  common.pos.y = static_cast<float>(at.position[1]);
  common.pos.z = static_cast<float>(at.position[2]);
  common.pyr = {Radians(at.rotation[0]), Radians(at.rotation[1]), Radians(at.rotation[2])};
  common.scale = static_cast<float>(at.scale[0]);
}

// The same for what a marker has one scale for all three axes of.
void Place(const Transform& at, mk::marker_s& marker, EditResult& result) {
  PutAt(at, marker);
  if (std::abs(at.scale[1] - at.scale[0]) > kSameScale || std::abs(at.scale[2] - at.scale[0]) > kSameScale) {
    result.problems.push_back("a level's object has one scale: the first of its three is taken");
  }
}

// A marker of an edit's, which says so (marker_Common_Structure_s::addedByMod).
mk::marker_s NewMarker(uint16_t type, EditId id) {
  mk::marker_s marker;
  std::memset(&marker, 0, sizeof(marker));
  marker.common.markerId = type;
  marker.common.scale = 1.0f;
  marker.common.addedByMod = static_cast<uint16_t>(id.edit + 1);
  if (type == kTypeEmitter) {
    marker.emitter.unknown_50 = kEmitterWord;
  } else if (type == kTypePlaceTag) {
    marker.pinataPlaceTag.addedInLevel = id.level;
  }
  return marker;
}

// Whether a marker is one of the signs between areas, the mods' too.
bool IsWaySign(const mk::marker_s& marker, const Names& names) {
  return marker.common.markerId == kTypePlaceTag && (std::ranges::contains(kWaySigns, marker.pinataPlaceTag.tag) || names.isWaySign(marker.pinataPlaceTag.tag));
}

bool IsSignBack(const mk::marker_s& marker) {
  return marker.common.markerId == kTypePlaceTag && marker.pinataPlaceTag.tag == kSignBack;
}

bool HasId(const std::vector<mk::marker_s>& markers, uint16_t id) {
  return std::ranges::any_of(markers, [id](const mk::marker_s& marker) { return marker.common.uniqueId == id; });
}

// The marker added, with the id it has when that is free, else the first free one of the mods'.
void Add(mk::marker_s marker, std::vector<mk::marker_s>& markers, EditResult& result) {
  uint16_t& id = marker.common.uniqueId;
  if (id != 0 && HasId(markers, id)) {
    result.problems.push_back(std::format("the level has another marker of the id {}: this one gets one of its own", id));
    id = 0;
  }
  if (id == 0) {
    uint32_t free = kFirstModMarker;
    while (free <= std::numeric_limits<uint16_t>::max() && HasId(markers, static_cast<uint16_t>(free))) {
      ++free;
    }
    if (free > std::numeric_limits<uint16_t>::max()) {
      result.problems.push_back("the level has no room for another marker");
      return;
    }
    id = static_cast<uint16_t>(free);
  }
  markers.push_back(marker);
  result.change = Change::kAdded;
}

// Whether a name is the path of a mod's own asset, as no asset of the game's has a name with a slash.
bool IsPath(std::string_view name) {
  return name.contains('/');
}

// The aid of a mod's own model by the path of its Model asset; false, told, for none.
bool OwnModel(const std::string& path, const Names& names, uint8_t* aid, EditResult& result) {
  std::string why;
  const std::string asset = names.ownModel(path, &why);
  if (!asset.empty() && names.asset(asset, aid)) {
    return true;
  }
  const size_t mod = path.find('/');
  result.problems.push_back(std::format("its model {} isn't there, from the file {}/content/{}.json: {}", path, path.substr(0, mod), path.substr(mod + 1), why.empty() ? "it was made, but the game doesn't find it" : why));
  return false;
}

// The aid of a model by its name with or without its prefix, or by its path when it is a mod's; false, told, for none.
bool ModelNamed(const std::string& name, const Names& names, uint8_t* aid, EditResult& result) {
  if (IsPath(name)) {
    return OwnModel(name, names, aid, result);
  }
  if (names.asset(name.starts_with("aid_") ? name : std::string(kModelPrefix) + name, aid)) {
    return true;
  }
  result.problems.push_back(std::format("the game has no model \"{}\"", name));
  return false;
}

template <typename T>
void Store(const T& value, void* to) {
  std::memcpy(to, &value, sizeof(value));
}

// A whole number into a field of type T; false, told, when it doesn't fit.
template <typename T>
bool StoreWhole(int64_t value, const Field& field, void* to, EditResult& result) {
  if (value < static_cast<int64_t>(std::numeric_limits<std::make_signed_t<T>>::min()) || value > static_cast<int64_t>(std::numeric_limits<T>::max())) {
    result.problems.push_back(std::format("{}: {} is out of its range", field.name, value));
    return false;
  }
  Store(static_cast<T>(value), to);
  return true;
}

// One of the edit's values into its field; false, told, when what it names isn't there.
bool Write(const WorldEdit& edit, const Field& field, const Names& names, void* to, EditResult& result) {
  switch (field.kind) {
    case FieldKind::kAid: {
      const std::string name = ValueOf<std::string>(edit, field.name);
      std::memset(to, 0, mk::kAidSize);
      if (IsPath(name)) {
        return OwnModel(name, names, static_cast<uint8_t*>(to), result);
      }
      if (name.empty() || names.asset(name, static_cast<uint8_t*>(to))) {
        return true;
      }
      result.problems.push_back(std::format("{}: the game has no asset \"{}\"", field.name, name));
      return false;
    }
    case FieldKind::kTag: {
      const std::string name = ValueOf<std::string>(edit, field.name);
      const int32_t tag = name.empty() ? 0 : names.tag(name);
      if (tag == 0 && !name.empty()) {
        result.problems.push_back(std::format("{}: there is no tag \"{}\"", field.name, name));
        return false;
      }
      Store(tag, to);
      return true;
    }
    case FieldKind::kCue: {
      const std::string name = ValueOf<std::string>(edit, field.name);
      const uint32_t cue = name.empty() ? 0 : names.cue(name);
      if (cue == 0 && !name.empty()) {
        result.problems.push_back(std::format("{}: \"{}\" is none of the game's cues, and a mod's own sounds can't be played by a level yet", field.name, name));
        return false;
      }
      Store(cue, to);
      return true;
    }
    case FieldKind::kText: {
      const std::string text = ValueOf<std::string>(edit, field.name);
      if (text.size() >= kTextSize) {
        result.problems.push_back(std::format("{}: it has more than {} characters", field.name, kTextSize - 1));
        return false;
      }
      std::memset(to, 0, kTextSize);
      std::memcpy(to, text.data(), text.size());
      return true;
    }
    case FieldKind::kFloat: Store(static_cast<float>(ValueOf<double>(edit, field.name)), to); return true;
    case FieldKind::kFlag: Store<uint32_t>(ValueOf<bool>(edit, field.name) ? 1u : 0u, to); return true;
    case FieldKind::kWord: return StoreWhole<uint32_t>(ValueOf<int64_t>(edit, field.name), field, to, result);
    case FieldKind::kHalf: return StoreWhole<uint16_t>(ValueOf<int64_t>(edit, field.name), field, to, result);
    case FieldKind::kByte: return StoreWhole<uint8_t>(ValueOf<int64_t>(edit, field.name), field, to, result);
  }
  return false;
}

// The values the edit gives written over what the marker has. A name that isn't there refuses the edit: half a marker
// is worse than none.
bool WriteGiven(const WorldEdit& edit, const MarkerKind& kind, const Names& names, mk::marker_s& marker, EditResult& result) {
  mk::marker_Common_Structure_s& common = marker.common;
  if (edit.Gives("child")) {
    common.childId = static_cast<uint16_t>(ValueOf<int64_t>(edit, "child"));
  }
  if (edit.Gives("only_on_host")) {
    common.onlyCreateOnHost = ValueOf<bool>(edit, "only_on_host") ? 1 : 0;
  }
  if (edit.Gives("local_in_net_game")) {
    common.createLocalInNetGame = ValueOf<bool>(edit, "local_in_net_game") ? 1 : 0;
  }
  return std::ranges::all_of(kind.fields, [&](const Field& field) {
    void* const to = FieldIn(marker, field);
    return field.name.empty() || to == nullptr || !edit.Gives(field.name) || Write(edit, field, names, to, result);
  });
}

// A marker's own kind: one of the level's changed when the edit gives its id, else one added.
void MakeMarker(const WorldEdit& edit, EditId edited, const MarkerKind& kind, const Names& names, std::vector<mk::marker_s>& markers, EditResult& result) {
  const int64_t wanted = ValueOf<int64_t>(edit, "id");
  if (wanted < 0 || wanted > std::numeric_limits<uint16_t>::max()) {
    result.problems.push_back(std::format("id: {} is out of its range", wanted));
    return;
  }
  const uint16_t id = static_cast<uint16_t>(wanted);
  const auto own = std::ranges::find_if(markers, [id, &kind](const mk::marker_s& marker) { return id != 0 && marker.common.uniqueId == id && marker.common.markerId == kind.type && marker.common.addedByMod == 0; });
  const bool changes = own != markers.end();
  mk::marker_s marker = changes ? *own : NewMarker(kind.type, edited);
  if (const std::string data = ValueOf<std::string>(edit, "data"); !data.empty()) {
    if (std::string why; !ReadData(data, kind, &marker, &why)) {
      result.problems.push_back(why);
      return;
    }
  }
  if (!WriteGiven(edit, kind, names, marker, result)) {
    return;
  }
  if (changes && IsWaySign(*own, names) && marker.pinataPlaceTag.tag != own->pinataPlaceTag.tag) {
    result.problems.push_back(std::format("{} stays: it is the way between the garden and a trap area", names.describe(*own)));
    return;
  }
  // A file leaves out a transform that says nothing, so one of the level's own keeps its place then.
  if (!changes || !(edit.at == Transform{})) {
    Place(edit.at, marker, result);
  }
  if (kind.type == kTypeAvatar) {
    Dress(edit, edited, marker);
  }
  if (kind.use == Use::kNever) {
    result.problems.push_back("nothing in this game reads a marker of this kind");
  }
  marker.common.uniqueId = id;
  if (!changes) {
    Add(marker, markers, result);
    return;
  }
  *own = marker;
  result.change = Change::kChanged;
  result.done = std::format("changed the level's own {} {} ({})", kind.name, id, names.describe(marker));
}

void ShowModel(const WorldEdit& edit, EditId id, const Names& names, std::vector<mk::marker_s>& markers, EditResult& result) {
  mk::marker_s marker = NewMarker(kTypeAvatar, id);
  if (!ModelNamed(ValueOf<std::string>(edit, "model"), names, marker.avatar.modelAid, result)) {
    return;
  }
  marker.avatar.modelOverride = ValueOf<bool>(edit, "shadow") ? kShadowOfProps : 0;
  Dress(edit, id, marker);
  Place(edit.at, marker, result);
  Add(marker, markers, result);
}

void PlaceObject(const WorldEdit& edit, EditId id, const Names& names, std::vector<mk::marker_s>& markers, EditResult& result) {
  const std::string name = ValueOf<std::string>(edit, "tag");
  mk::marker_s marker = NewMarker(kTypePlaceTag, id);
  marker.pinataPlaceTag.tag = name.empty() ? 0 : names.tag(name);
  if (marker.pinataPlaceTag.tag == 0) {
    result.problems.push_back(name.empty() ? std::string("it names no tag") : std::format("there is no tag \"{}\"", name));
    return;
  }
  Place(edit.at, marker, result);
  Add(marker, markers, result);
}

void PlaceWorldSign(const WorldEdit& edit, EditId id, const Names& names, std::vector<mk::marker_s>& markers, EditResult& result) {
  mk::marker_s marker = NewMarker(kTypePlaceTag, id);
  std::string why;
  marker.pinataPlaceTag.tag = names.signTo(ValueOf<std::string>(edit, "world"), &why);
  if (marker.pinataPlaceTag.tag == 0) {
    result.problems.push_back(why);
    return;
  }
  Place(edit.at, marker, result);
  Add(marker, markers, result);
}

// An avatar of a mod's class: a marker that says which edit has the rest, its own three scales too.
void SpawnAvatar(const WorldEdit& edit, EditId id, std::vector<mk::marker_s>& markers, EditResult& result) {
  mk::marker_s marker = NewMarker(mk::kMarkerTypeModAvatar, id);
  marker.modAvatar.level = id.level;
  marker.modAvatar.edit = id.edit;
  PutAt(edit.at, marker);
  Add(marker, markers, result);
}

double Distance(const mk::marker_s& marker, const Transform& at) {
  return std::hypot(marker.common.pos.x - at.position[0], marker.common.pos.y - at.position[1], marker.common.pos.z - at.position[2]);
}

bool IsOneOf(const mk::marker_s& marker, std::span<const uint16_t> types) {
  return std::ranges::contains(types, marker.common.markerId);
}

// The marker an edit means: the nearest to its place of the types, making one of its class when it names one, within its
// radius. None, told, when there is none.
std::vector<mk::marker_s>::iterator Nearest(const WorldEdit& edit, std::span<const uint16_t> types, const Names& names, std::vector<mk::marker_s>& markers, EditResult& result) {
  const std::string className = ValueOf<std::string>(edit, "class");
  if (!className.empty() && !names.isClass(className)) {
    result.problems.push_back(std::format("the game has no class \"{}\"", className));
    return markers.end();
  }
  const double radius = ValueOf<double>(edit, "radius");
  auto best = markers.end();
  double nearest = std::numeric_limits<double>::max();
  for (auto marker = markers.begin(); marker != markers.end(); ++marker) {
    if (!IsOneOf(*marker, types) || (!className.empty() && !names.makesOne(*marker, className))) {
      continue;
    }
    if (const double distance = Distance(*marker, edit.at); distance < nearest) {
      nearest = distance;
      best = marker;
    }
  }
  if (best == markers.end()) {
    result.problems.push_back("the level places nothing of that kind");
    return best;
  }
  if (nearest > radius) {
    const ml::mlVec& at = best->common.pos;
    result.problems.push_back(std::format("the level places nothing within {:g} of its place: the nearest is {} at ({:.1f}, {:.1f}, {:.1f}), {:.1f} away", radius, names.describe(*best), at.x, at.y, at.z, nearest));
    return markers.end();
  }
  return best;
}

std::string Told(std::string_view did, const mk::marker_s& marker, const Names& names) {
  const ml::mlVec& at = marker.common.pos;
  return std::format("{} {} at ({:.1f}, {:.1f}, {:.1f})", did, names.describe(marker), at.x, at.y, at.z);
}

void ReplaceModel(const WorldEdit& edit, EditId id, const Names& names, std::vector<mk::marker_s>& markers, EditResult& result) {
  constexpr uint16_t kProps[] = {kTypeAvatar};
  const std::string model = ValueOf<std::string>(edit, "model");
  if (model.empty() && MaterialOf(edit).empty()) {
    return;
  }
  const auto marker = Nearest(edit, kProps, names, markers, result);
  if (marker == markers.end()) {
    return;
  }
  if (model.empty()) {
    Dress(edit, id, *marker);
    result.done = Told("a material on", *marker, names);
    result.change = Change::kChanged;
    return;
  }
  uint8_t aid[mk::kAidSize] = {};
  if (!ModelNamed(model, names, aid, result)) {
    return;
  }
  result.done = Told("another model for", *marker, names);
  Dress(edit, id, *marker);
  std::memcpy(marker->avatar.modelAid, aid, sizeof(aid));
  // The animations were made for the old model's bones.
  std::memset(marker->avatar.animAid, 0, sizeof(marker->avatar.animAid));
  std::memset(marker->avatar.animEventsAid, 0, sizeof(marker->avatar.animEventsAid));
  result.change = Change::kChanged;
}

void HideObject(const WorldEdit& edit, const Names& names, std::vector<mk::marker_s>& markers, EditResult& result) {
  const auto marker = Nearest(edit, kObjectTypes, names, markers, result);
  if (marker == markers.end()) {
    return;
  }
  if (IsWaySign(*marker, names)) {
    result.problems.push_back(std::format("{} stays: it is the way between the garden and a trap area", names.describe(*marker)));
    return;
  }
  result.done = Told("left out", *marker, names);
  markers.erase(marker);
  result.change = Change::kRemoved;
}

}  // namespace

void StartWorld(std::span<const std::string> ownedKinds, bool fromGarden, std::vector<marker::marker_s>& markers) {
  std::erase_if(markers, [&](const mk::marker_s& marker) {
    const MarkerKind* const kind = MarkerKindOf(marker.common.markerId);
    const bool ofGardenAlone = fromGarden && (kind == nullptr || !std::ranges::contains(kSceneryKinds, kind->name));
    return ofGardenAlone || std::ranges::any_of(ownedKinds, [kind](const std::string& owned) { return kind != nullptr && MarkerKindOf(owned) == kind; });
  });
}

void KeepWayBack(std::span<const marker::marker_s> from, std::vector<marker::marker_s>& markers) {
  if (std::ranges::any_of(markers, IsSignBack)) {
    return;
  }
  mk::marker_s sign = NewMarker(kTypePlaceTag, {});
  sign.common.addedByMod = 0;  // it is of no edit
  sign.pinataPlaceTag.tag = kSignBack;
  sign.common.pos = kPlaceOfSignBack;
  sign.common.pyr.y = kTurnOfSignBack;
  if (const auto own = std::ranges::find_if(from, IsSignBack); own != from.end()) {
    sign = *own;
  }
  EditResult result;
  Add(sign, markers, result);
}

std::string MaterialOf(const WorldEdit& edit) {
  return ValueOf<std::string>(edit, "material");
}

EditResult MakeEdit(const WorldEdit& edit, EditId id, const Names& names, std::vector<marker::marker_s>& markers) {
  EditResult result;
  if (const MarkerKind* const kind = MarkerKindOf(edit.kind)) {
    MakeMarker(edit, id, *kind, names, markers, result);
  } else if (fabric::Same(edit.kind, kShowModel)) {
    ShowModel(edit, id, names, markers, result);
  } else if (fabric::Same(edit.kind, kGameObject)) {
    PlaceObject(edit, id, names, markers, result);
  } else if (fabric::Same(edit.kind, kWorldSignpost)) {
    PlaceWorldSign(edit, id, names, markers, result);
  } else if (fabric::Same(edit.kind, kReplaceModel)) {
    ReplaceModel(edit, id, names, markers, result);
  } else if (fabric::Same(edit.kind, kHideObject)) {
    HideObject(edit, names, markers, result);
  } else if (edit.kind == fabric::content::kSpawnEdit) {
    SpawnAvatar(edit, id, markers, result);
  } else {
    result.problems.push_back("the game can't make this kind of edit yet");
  }
  return result;
}

}  // namespace detip::native::modding::worlds
