#include "game/modding/worlds/level_kinds.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstring>
#include <format>
#include <utility>
#include <vector>

#include "fabric/content/content.h"
#include "fabric/names.h"

namespace detip::native::modding::worlds {

namespace {

namespace mk = marker;

using fabric::content::DeclareMapEditKind;
using fabric::content::PropertyDecl;
using fabric::content::PropertyType;

constexpr Field kAvatarFields[] = {
    {"model", FieldKind::kAid, offsetof(mk::marker_Avatar_Structure_s, modelAid), "The model it shows (aid_model_...)"},
    {"anim", FieldKind::kAid, offsetof(mk::marker_Avatar_Structure_s, animAid), "Its animation set, none for a still model"},
    {"anim_events", FieldKind::kAid, offsetof(mk::marker_Avatar_Structure_s, animEventsAid), "Its animation events"},
    {"shadow_type", FieldKind::kWord, offsetof(mk::marker_Avatar_Structure_s, modelOverride), "How it casts its shadow: 0 not at all, 2 as the game's own props do"},
    {"always_visible", FieldKind::kFlag, offsetof(mk::marker_Avatar_Structure_s, alwaysVisible), "Drawn wherever the camera looks, never left out as out of view"},
    {"still_when_unseen", FieldKind::kFlag, offsetof(mk::marker_Avatar_Structure_s, dontAnimateWhenCulled), "Its animation waits while nobody sees it"},
};
constexpr Field kSoundFields[] = {
    {"cue", FieldKind::kCue, offsetof(mk::marker_SoundSource_Structure_s, cue.hash), "The cue it plays, looping where it is from when the level loads: one of the game's (TiP/Cues), or a mod's sound by its path (Loop on). A scene plays 10 at most"},
};
constexpr Field kRegionFields[] = {
    {"region", FieldKind::kByte, offsetof(mk::marker_Region_Structure_s, regionId), "The region's id"},
    {"flags", FieldKind::kByte, offsetof(mk::marker_Region_Structure_s, flags), ""},
    {"radius", FieldKind::kFloat, offsetof(mk::marker_Region_Structure_s, radius), "How far round it the region reaches"},
    {"tag", FieldKind::kText, offsetof(mk::marker_Region_Structure_s, tag), "The region's name"},
    {"camera_mode", FieldKind::kWord, offsetof(mk::marker_Region_Structure_s, cameraMode), ""},
    {"distance", FieldKind::kWord, offsetof(mk::marker_Region_Structure_s, distance), ""},
    {"pivot", FieldKind::kWord, offsetof(mk::marker_Region_Structure_s, pivot), ""},
    {"alert", FieldKind::kWord, offsetof(mk::marker_Region_Structure_s, alert), ""},
};
constexpr Field kRegionBoxFields[] = {
    {"region", FieldKind::kByte, offsetof(mk::marker_RegionBox_Structure_s, regionId), "The region's id"},
    {"flags", FieldKind::kByte, offsetof(mk::marker_RegionBox_Structure_s, flags), ""},
    {"radius_x", FieldKind::kFloat, offsetof(mk::marker_RegionBox_Structure_s, radiusX), "Half its size along x"},
    {"radius_y", FieldKind::kFloat, offsetof(mk::marker_RegionBox_Structure_s, radiusY), "Half its size along y"},
    {"radius_z", FieldKind::kFloat, offsetof(mk::marker_RegionBox_Structure_s, radiusZ), "Half its size along z"},
    {"tag", FieldKind::kText, offsetof(mk::marker_RegionBox_Structure_s, tag), "The region's name"},
    {"camera_mode", FieldKind::kWord, offsetof(mk::marker_RegionBox_Structure_s, cameraMode), ""},
    {"distance", FieldKind::kWord, offsetof(mk::marker_RegionBox_Structure_s, distance), ""},
    {"pivot", FieldKind::kWord, offsetof(mk::marker_RegionBox_Structure_s, pivot), ""},
    {"alert", FieldKind::kWord, offsetof(mk::marker_RegionBox_Structure_s, alert), ""},
};
constexpr Field kEmitterFields[] = {
    {"effect", FieldKind::kAid, offsetof(mk::marker_Obj_Structure_s, aid), "The effect it emits (aid_fxemitter_...)"},
    {"second_effect", FieldKind::kAid, offsetof(mk::marker_Obj_Structure_s, secondAid), "A second effect with it (a geyser's spray), none for none"},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_40[0]), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_40[1]), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_40[2]), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_4C), ""},
    {"", FieldKind::kWord, offsetof(mk::marker_Obj_Structure_s, unknown_50), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_54[0]), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_54[1]), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_54[2]), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_54[3]), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_64[0]), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_64[1]), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Obj_Structure_s, unknown_64[2]), ""},
};
constexpr Field kCameraStartFields[] = {
    {"camera", FieldKind::kWord, offsetof(mk::marker_CameraStart_Structure_s, id), "Which camera starts here"},
};
constexpr Field kAvatarParamsFields[] = {
    {"params", FieldKind::kAid, offsetof(mk::marker_AvatarParams_Structure_s, aid), "The avatar params asset it makes an avatar of"},
};
constexpr Field kFakeTargetFields[] = {
    {"height", FieldKind::kFloat, offsetof(mk::marker_FakeTarget_Structure_s, height), ""},
    {"radius", FieldKind::kFloat, offsetof(mk::marker_FakeTarget_Structure_s, radius), ""},
};
constexpr Field kCameraMoveFields[] = {
    {"move", FieldKind::kText, offsetof(mk::marker_CameraMoveTo_Structure_s, moveName), "The camera move's name"},
    {"focal_x", FieldKind::kFloat, offsetof(mk::marker_CameraMoveTo_Structure_s, posFocal.x), "The point it looks at"},
    {"focal_y", FieldKind::kFloat, offsetof(mk::marker_CameraMoveTo_Structure_s, posFocal.y), "The point it looks at"},
    {"focal_z", FieldKind::kFloat, offsetof(mk::marker_CameraMoveTo_Structure_s, posFocal.z), "The point it looks at"},
};
constexpr Field kPlaceObjFields[] = {
    {"radius", FieldKind::kFloat, offsetof(mk::marker_PinataPlaceObj_Structure_s, radius), "How far from its place the object may be put"},
    {"tag_group", FieldKind::kAid, offsetof(mk::marker_PinataPlaceObj_Structure_s, groupAid), "The tag group one is picked from (aid_taggroup_...): the new garden's starting junk"},
};
constexpr Field kCutsceneAnimalFields[] = {
    {"model", FieldKind::kAid, offsetof(mk::marker_PinataCutsceneAnimal_Structure_s, modelAid), "The animal's model"},
    {"anim", FieldKind::kAid, offsetof(mk::marker_PinataCutsceneAnimal_Structure_s, animAid), "Its animation set"},
    {"anim_events", FieldKind::kAid, offsetof(mk::marker_PinataCutsceneAnimal_Structure_s, animName), "Its animation events"},
    {"cutscene", FieldKind::kWord, offsetof(mk::marker_PinataCutsceneAnimal_Structure_s, cutsceneNum), "The cutscene it's in"},
};
constexpr Field kTagFields[] = {
    {"tag", FieldKind::kTag, offsetof(mk::marker_PinataPlaceTag_Structure_s, tag), "What it places, by its tag (from TiP/Tags, or its number)"},
};
constexpr Field kBackgroundPropFields[] = {
    {"chance", FieldKind::kWord, offsetof(mk::marker_PinataBackgroundProp_Structure_s, chance), "How likely it's placed"},
    {"tag1", FieldKind::kTag, offsetof(mk::marker_PinataBackgroundProp_Structure_s, tags[0]), "One of the tags it picks from"},
    {"tag2", FieldKind::kTag, offsetof(mk::marker_PinataBackgroundProp_Structure_s, tags[1]), "One of the tags it picks from"},
    {"tag3", FieldKind::kTag, offsetof(mk::marker_PinataBackgroundProp_Structure_s, tags[2]), "One of the tags it picks from"},
};
constexpr Field kStartingPosFields[] = {
    {"index", FieldKind::kByte, offsetof(mk::marker_Live_StartingPos_Structure_s, group), "Which player starts here"},
};
constexpr Field kPodiumFields[] = {
    {"player", FieldKind::kByte, offsetof(mk::marker_PinataRacePodium_Structure_s, playerIndex), ""},
    {"race_position", FieldKind::kWord, offsetof(mk::marker_PinataRacePodium_Structure_s, racePos), ""},
};
constexpr Field kGardenFeatureFields[] = {
    {"feature", FieldKind::kAid, offsetof(mk::marker_GardenFeature_Structure_s, aid), "The garden feature it places (aid_gardenfeature_...)"},
    {"snap", FieldKind::kFlag, offsetof(mk::marker_GardenFeature_Structure_s, snap), "Laid on the corners of the garden's grid"},
};
constexpr Field kSpawnFields[] = {
    {"spawn_point", FieldKind::kHalf, offsetof(mk::marker_PinataSpawn_Structure_s, spawnPoint), "Which of the level's spawn points it is, as the entry points' masks count them"},
    {"", FieldKind::kFloat, offsetof(mk::marker_PinataSpawn_Structure_s, unknown_30), ""},
    {"kind", FieldKind::kWord, offsetof(mk::marker_PinataSpawn_Structure_s, kind), "What kind of spot it is: 1 one in the air, 2 one to climb; most of the levels' own are 0"},
    {"entry_type", FieldKind::kWord, offsetof(mk::marker_PinataSpawn_Structure_s, entryType), "The way of coming in it is kept for, 0 for any"},
};
constexpr Field kContenderFields[] = {
    {"effect", FieldKind::kAid, offsetof(mk::marker_ShowContender_Structure_s, nameAid), "The effect it shows its contender with"},
    {"rank", FieldKind::kWord, offsetof(mk::marker_ShowContender_Structure_s, rank), "The contender's place"},
};
constexpr Field kHelperFields[] = {
    {"model", FieldKind::kAid, offsetof(mk::marker_RaceHelper_Structure_s, avatar.modelAid), "The model it shows (aid_model_...)"},
    {"anim", FieldKind::kAid, offsetof(mk::marker_RaceHelper_Structure_s, avatar.animAid), "Its animation set"},
    {"anim_events", FieldKind::kAid, offsetof(mk::marker_RaceHelper_Structure_s, avatar.animEventsAid), "Its animation events"},
    {"helper", FieldKind::kTag, offsetof(mk::marker_RaceHelper_Structure_s, helperTag), "The helper it stands for, by its tag"},
};
// Nothing in this game reads a vehicle and the native record has no room for one: its fields are only there to be written.
constexpr Field kVehicleFields[] = {
    {"player", FieldKind::kWord, kNowhere, ""},
    {"vehicle", FieldKind::kAid, kNowhere, "The vehicle it places"},
    {"add_player", FieldKind::kWord, kNowhere, ""},
};

// In the order of the game's own numbers, the list's end (0) left out.
constexpr MarkerKind kKinds[] = {
    {1, "Dummy", "A place with nothing of its own", {}, Use::kNever},
    {2, "Player", "Where a player is placed", {}, Use::kNever},
    {3, "Avatar", "A model placed as an avatar: the level's trees, rocks and props", kAvatarFields, Use::kEveryEntry},
    {4, "Actor", "An actor", {}, Use::kNever},
    {5, "Weapon", "A weapon pickup", {}, Use::kNever},
    {6, "SoundSource", "A sound played from here", kSoundFields, Use::kEveryEntry},
    {7, "Region", "A round region of the level", kRegionFields, Use::kEveryEntry},
    {8, "Emitter", "An effect emitted from here: mist, smoke, a geyser", kEmitterFields, Use::kEveryEntry},
    {9, "WalkInCamera", "A walk in camera", {}, Use::kNever},
    {10, "Destination", "A destination", {}, Use::kNever},
    {11, "CameraStart", "Where a camera starts", kCameraStartFields, Use::kEveryEntry},
    {12, "RegionBox", "A box shaped region of the level", kRegionBoxFields, Use::kEveryEntry},
    {13, "AvatarParams", "An avatar made from a params asset", kAvatarParamsFields, Use::kEveryEntry},
    {14, "FakeTarget", "A target that isn't there", kFakeTargetFields, Use::kEveryEntry},
    {15, "ThrowTo", "A place things are thrown to", {}, Use::kNever},
    {16, "EvadeDestination", "A place to run to", {}, Use::kNever},
    {17, "Collectable", "A collectable", {}, Use::kNever},
    {18, "ClimbPole", "A pole to climb", {}, Use::kNever},
    {19, "CameraMoveTo", "A camera move's end", kCameraMoveFields, Use::kEveryEntry},
    {20, "BotCommandHint", "A hint for bots", {}, Use::kNever},
    {21, "PinataSpawn", "Where pinatas come into the level (the generator's spawn points)", kSpawnFields, Use::kEveryEntry},
    {22, "PinataDestination", "A place pinatas head for", {}, Use::kNever},
    {23, "Vehicle", "A vehicle", kVehicleFields, Use::kNever},
    {24, "Gate", "A gate", {}, Use::kNever},
    {25, "PinataPlaceObj", "A place the new garden's script puts a starting object, picked from a tag group", kPlaceObjFields, Use::kNewGarden},
    {26, "PinataCutsceneAnimal", "An animal a cutscene shows", kCutsceneAnimalFields, Use::kEveryEntry},
    {27, "PinataPlaceTag", "An object placed by its tag: a garden feature, a signpost, the totem pole", kTagFields, Use::kEveryEntry},
    {28, "PinataBackgroundProp", "A background prop picked from up to three tags", kBackgroundPropFields, Use::kNewGarden},
    {29, "VehicleBlock", "A block for vehicles", {}, Use::kNever},
    {30, "DestructibleProp", "A prop that breaks", {}, Use::kNever},
    {31, "Live_StartingPos", "Where a player's cursor starts", kStartingPosFields, Use::kEveryEntry},
    {32, "PinataRacePodium", "A race podium's place", kPodiumFields, Use::kEveryEntry},
    {33, "PinataChallengeCrate", "Where a challenge crate is placed", {}, Use::kNewGarden},
    {34, "PinataGardenFeatureAnimalPen", "The animal pen's place", {}, Use::kNewGarden},
    {35, "PinataGardenFeatureFlowerBed", "A flower bed's place", {}, Use::kNewGarden},
    {36, "PinataGardenFeaturePond", "A pond's place", {}, Use::kNewGarden},
    {37, "MapProp", "A prop of the map placed by its tag (spawn_mapProps)", kTagFields, Use::kEveryEntry},
    {38, "GardenFeature", "A garden feature placed by its asset: the title screen's tree clumps and pools", kGardenFeatureFields, Use::kNewGarden},
    {39, "ShowContender", "A show's contender", kContenderFields, Use::kEveryEntry},
    {40, "Type40", "A marker of retail's not named yet", {}, Use::kNewGarden},
    {41, "RaceSpectatorsA", "Race track spectators", {}, Use::kEveryEntry},
    {42, "RaceSpectatorsB", "Race track spectators", {}, Use::kEveryEntry},
    {43, "Type43", "A marker of retail's not named yet", {}, Use::kNewGarden},
    {44, "Type44", "A marker of retail's not named yet", {}, Use::kNewGarden},
    {45, "RaceSpectatorsC", "Race track spectators", kHelperFields, Use::kEveryEntry},
};

// A value from the console's bytes, the highest first.
template <typename T>
T FromBigEndian(const uint8_t* bytes) {
  T value = 0;
  for (size_t i = 0; i < sizeof(T); ++i) {
    value = static_cast<T>(value << 8 | bytes[i]);
  }
  return value;
}

template <typename T>
void Turn(const std::vector<uint8_t>& from, size_t offset, void* to) {
  const T value = FromBigEndian<T>(from.data() + offset);
  std::memcpy(to, &value, sizeof(value));
}

size_t SizeOf(FieldKind kind) {
  switch (kind) {
    case FieldKind::kAid: return mk::kAidSize;
    case FieldKind::kHalf: return sizeof(uint16_t);
    case FieldKind::kByte: return sizeof(uint8_t);
    case FieldKind::kText: return kTextSize;
    default: return sizeof(uint32_t);
  }
}

// The part every marker starts with, but for its type.
constexpr Field kCommonFields[] = {
    {"", FieldKind::kHalf, offsetof(mk::marker_Common_Structure_s, uniqueId), ""},
    {"", FieldKind::kHalf, offsetof(mk::marker_Common_Structure_s, childId), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Common_Structure_s, pos.x), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Common_Structure_s, pos.y), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Common_Structure_s, pos.z), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Common_Structure_s, pyr.p), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Common_Structure_s, pyr.y), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Common_Structure_s, pyr.r), ""},
    {"", FieldKind::kFloat, offsetof(mk::marker_Common_Structure_s, scale), ""},
    {"", FieldKind::kWord, offsetof(mk::marker_Common_Structure_s, onlyCreateOnHost), ""},
    {"", FieldKind::kWord, offsetof(mk::marker_Common_Structure_s, createLocalInNetGame), ""},
};

bool ReadHex(std::string_view hex, std::vector<uint8_t>* bytes) {
  if (hex.size() % 2 != 0) {
    return false;
  }
  for (size_t i = 0; i < hex.size(); i += 2) {
    uint8_t byte = 0;
    const char* const end = hex.data() + i + 2;
    if (const auto read = std::from_chars(hex.data() + i, end, byte, 16); read.ec != std::errc() || read.ptr != end) {
      return false;
    }
    bytes->push_back(byte);
  }
  return true;
}

void ReadFields(std::span<const Field> fields, const std::vector<uint8_t>& bytes, mk::marker_s* out) {
  for (const Field& field : fields) {
    void* const to = FieldIn(*out, field);
    if (to == nullptr || field.offset + SizeOf(field.kind) > bytes.size()) {
      continue;
    }
    switch (field.kind) {
      case FieldKind::kAid:
      case FieldKind::kText: std::memcpy(to, bytes.data() + field.offset, SizeOf(field.kind)); break;
      case FieldKind::kHalf: Turn<uint16_t>(bytes, field.offset, to); break;
      case FieldKind::kByte: Turn<uint8_t>(bytes, field.offset, to); break;
      default: Turn<uint32_t>(bytes, field.offset, to); break;
    }
  }
}

PropertyDecl PropertyOf(const Field& field) {
  PropertyDecl property{.name = std::string(field.name), .help = std::string(field.help)};
  switch (field.kind) {
    case FieldKind::kAid:
    case FieldKind::kText: property.type = {.type = PropertyType::kString}; property.value = std::string(); break;
    case FieldKind::kTag: property.type = {.type = PropertyType::kString, .of = "TiP/Tags"}; property.value = std::string(); break;
    case FieldKind::kCue: property.type = {.type = PropertyType::kString, .of = "TiP/AnyCue"}; property.value = std::string(); break;
    case FieldKind::kFlag: property.type = {.type = PropertyType::kBool}; property.value = false; break;
    case FieldKind::kFloat: property.type = {.type = PropertyType::kFloat}; property.value = 0.0; break;
    default: property.type = {.type = PropertyType::kInt}; property.value = int64_t{0}; break;
  }
  return property;
}

std::string_view UseHelp(Use use) {
  switch (use) {
    case Use::kNewGarden: return ". The game lays it out in a new garden, which keeps what it makes";
    case Use::kNever: return ". Nothing in this game reads one";
    default: return "";
  }
}

PropertyDecl MaterialWorn() {
  return {.name = "material", .type = {.type = PropertyType::kAsset, .of = "Material"}, .help = "A mod's TiP/ModelMaterial it's dressed in; none to keep its looks"};
}

void DeclareMarker(const MarkerKind& kind) {
  std::vector<PropertyDecl> properties = {
      {.name = "id", .type = {.type = PropertyType::kInt}, .value = int64_t{0}, .help = "The marker's unique id in its level: what the game's systems find it by. One of the level's own markers of this kind is changed; a new one takes it, or a free one for 0"},
      {.name = "child", .type = {.type = PropertyType::kInt}, .value = int64_t{0}, .help = "The marker's child id"},
      {.name = "only_on_host", .type = {.type = PropertyType::kBool}, .value = false, .help = "Made only on the host of a network game"},
      {.name = "local_in_net_game", .type = {.type = PropertyType::kBool}, .value = false, .help = "What it makes is kept in step on each machine of a network game"},
  };
  for (const Field& field : kind.fields) {
    if (!field.name.empty()) {
      properties.push_back(PropertyOf(field));
    }
  }
  if (kind.name == "Avatar") {
    properties.push_back(MaterialWorn());
  }
  properties.push_back({.name = "data", .type = {.type = PropertyType::kString}, .value = std::string(), .help = "The marker's bytes as the game had them (hex), for the parts it has that aren't named above; the fields above are written over them"});
  DeclareMapEditKind({
      .path = std::string(kMarkerFolder) + std::string(kind.name),
      .help = std::format("{}: one of a level's markers{}", kind.help, UseHelp(kind.use)),
      .transform = true,
      .properties = std::move(properties),
  });
}

// How an edit of one of the level's own markers finds it.
std::vector<PropertyDecl> Finding() {
  return {
      {.name = "radius", .type = {.type = PropertyType::kFloat}, .value = 10.0, .help = "How far from its place it may be: the nearest within it is the one"},
      {.name = "class", .type = {.type = PropertyType::kString}, .value = std::string(), .help = "The game's class of what it makes (avatar, entityAvatarPinataSignpost, entityAvatarPinataBifTree, ...), or one derived from it; empty for any"},
  };
}

}  // namespace

std::span<const MarkerKind> MarkerKinds() {
  return kKinds;
}

const MarkerKind* MarkerKindOf(std::string_view path) {
  if (path.size() <= kMarkerFolder.size() || !fabric::Same(path.substr(0, kMarkerFolder.size()), kMarkerFolder)) {
    return nullptr;
  }
  const std::string_view name = path.substr(kMarkerFolder.size());
  const auto found = std::ranges::find_if(kKinds, [name](const MarkerKind& kind) { return fabric::Same(kind.name, name); });
  return found != std::end(kKinds) ? &*found : nullptr;
}

const MarkerKind* MarkerKindOf(uint16_t type) {
  const auto found = std::ranges::find(kKinds, type, &MarkerKind::type);
  return found != std::end(kKinds) ? &*found : nullptr;
}

void* FieldIn(marker::marker_s& marker, const Field& field) {
  return field.offset == kNowhere ? nullptr : reinterpret_cast<uint8_t*>(&marker) + field.offset;
}

bool ReadData(std::string_view hex, const MarkerKind& kind, marker::marker_s* out, std::string* why) {
  std::vector<uint8_t> bytes;
  if (!ReadHex(hex, &bytes) || bytes.size() < sizeof(mk::marker_Common_Structure_s)) {
    *why = "data isn't the hex of a marker's bytes";
    return false;
  }
  if (const uint16_t type = FromBigEndian<uint16_t>(bytes.data()); type != kind.type) {
    *why = std::format("data is of a marker of type {}, not {} ({})", type, kind.type, kind.name);
    return false;
  }
  ReadFields(kCommonFields, bytes, out);
  ReadFields(kind.fields, bytes, out);
  return true;
}

void DeclareLevelKinds() {
  DeclareMapEditKind({
      .path = std::string(kShowModel),
      .help = "One of the game's models shown where it's placed, turned and scaled: a prop without a class",
      .transform = true,
      .properties = {
          {.name = "model", .type = {.type = PropertyType::kString, .of = "TiP/Models"}, .value = std::string("pinata_avatar_prop_barrel_default"), .help = "The model, from TiP/Models"},
          MaterialWorn(),
          {.name = "shadow", .type = {.type = PropertyType::kBool}, .value = true, .help = "Whether it casts a shadow"},
      },
  });

  DeclareMapEditKind({
      .path = std::string(kGameObject),
      .help = "One of the game's objects by its tag (a tree, a prop, a signpost, a pinata), placed where it says each time the level is entered: the level's, so a garden never saves it",
      .transform = true,
      .properties = {
          {.name = "tag", .type = {.type = PropertyType::kString, .of = "TiP/Tags"}, .value = std::string(), .help = "The object's tag by name (\"sunflower\" or its full name, from TiP/Tags), or its number"},
          MaterialWorn(),
      },
  });

  DeclareMapEditKind({
      .path = std::string(kWorldSignpost),
      .help = "A signpost to a world of a mod's own, for the player's garden. The way back is in the world",
      .transform = true,
      .properties = {
          {.name = "world", .type = {.type = PropertyType::kString}, .value = std::string(), .help = "The world it leads to, by its path (\"MyMod/MyWorld\")"},
          MaterialWorn(),
      },
  });

  std::vector<PropertyDecl> replace = Finding();
  replace.push_back({.name = "model", .type = {.type = PropertyType::kString, .of = "TiP/Models"}, .value = std::string(), .help = "The model it's shown with instead, from TiP/Models; empty to keep its own"});
  replace.push_back(MaterialWorn());
  DeclareMapEditKind({
      .path = std::string(kReplaceModel),
      .help = "One of the level's props, the nearest to its place, shown with another model",
      .transform = true,
      .properties = std::move(replace),
  });

  DeclareMapEditKind({
      .path = std::string(kHideObject),
      .help = "One of the level's own objects, the nearest to its place, left out of the level",
      .transform = true,
      .properties = Finding(),
  });

  for (const MarkerKind& kind : kKinds) {
    DeclareMarker(kind);
  }
}

}  // namespace detip::native::modding::worlds
