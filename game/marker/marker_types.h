#pragma once

// marker, native (stage 2): the structures of a level's markers (stage 1 game/marker/) on host data: the marker
// list a level's markers asset is copied into, the part every marker starts with, and the markers of each type.
//
// A markers asset (type marker, docs/re/marker_lists.md, docs/native_install.md 10.4) is what a level places. On the
// console it is its markers back to back, each its 44 byte common part and its type's own fields, its length fixed by
// its type (the table at 0x82117420), up to a type 0 marker. Natively a markers asset is its markers, one marker_s
// record each, in order and in one block, the type 0 marker last; marker_s is the union of every type's structure,
// each starting with the common part, so a reader holding a marker_Common_Structure_s reads its type's named fields
// through that type's structure, and the next marker is the next record. The marker loader (assets/loaders/
// marker.cpp) fills them by name from content/marker/<name>.json. The names are the PDB's (the beta build's
// marker_*_Structure_s, whose sizeOf word retail no longer has; aids are 8 bytes and tags 4); the parts the PDB does
// not name keep stage 1's readers' names. The console's offset of each field follows it.

#include <cstddef>
#include <cstdint>

#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::audio {

// audioCueHash_s: a sound cue by the hash of its name (stage 1 game/audio), until the audio module is native.
struct audioCueHash_s {
  uint32_t hash;
};

}  // namespace detip::native::audio

namespace detip::native::obj {

struct objInst_s;  // an object (game/obj)

}  // namespace detip::native::obj

namespace detip::native::marker {

using ml::mlRot_s;
using ml::mlVec;

// The bytes of an assetId_s, which a marker holds aligned to 8.
inline constexpr uint32_t kAidSize = 8;

// The marker types: the console's 0 to 46 (its size table at 0x82117420 has a length for each), then the port's own, an
// avatar of a mod's placed by a map edit (game/modding/avatars), which no markers asset has.
inline constexpr uint32_t kMarkerTypeCount = 48;
inline constexpr uint16_t kMarkerTypeModAvatar = 47;

// The marker type 0, which ends a markers asset, and the sound source markers.
inline constexpr uint16_t kMarkerTypeEnd = 0;
inline constexpr uint16_t kMarkerTypeSoundSource = 5;

// The name of each type for the json: the beta's marker enum for 0 to 36, retail's own named after their readers
// (docs/re/marker_lists.md), "Type<n>" for the ones nothing names.
inline constexpr const char* kMarkerTypeNames[kMarkerTypeCount] = {
    "Null", "Dummy", "Player", "Avatar", "Actor", "Weapon", "SoundSource", "Region", "Emitter", "WalkInCamera", "Destination", "CameraStart",
    "RegionBox", "AvatarParams", "FakeTarget", "ThrowTo", "EvadeDestination", "Collectable", "ClimbPole", "CameraMoveTo", "BotCommandHint",
    "PinataSpawn", "PinataDestination", "Vehicle", "Gate", "PinataPlaceObj", "PinataCutsceneAnimal", "PinataPlaceTag", "PinataBackgroundProp",
    "VehicleBlock", "DestructibleProp", "Live_StartingPos", "PinataRacePodium", "PinataChallengeCrate", "PinataGardenFeatureAnimalPen",
    "PinataGardenFeatureFlowerBed", "PinataGardenFeaturePond", "MapProp", "GardenFeature", "ShowContender", "Type40", "RaceRacerFan",
    "RaceAnimalFan", "Type43", "Type44", "RaceHelper", "ShowCrowd", "ModAvatar",
};

// marker_Common_Structure_s: what every marker starts with.
struct marker_Common_Structure_s {
  uint16_t markerId;  // its type, which gives its size
  uint16_t uniqueId;
  uint16_t childId;
  // Native only, unused on the console: for a marker a mod's map edit added (game/modding/worlds), one more than the edit's
  // place among those of its level. 0 for the level's own.
  uint16_t addedByMod;
  mlVec pos;
  mlRot_s pyr;
  float scale;
  int32_t onlyCreateOnHost;
  int32_t createLocalInNetGame;  // the object made from it is flagged to sync over the network
};

// The bytes of a region marker's tag name.
inline constexpr uint32_t kRegionTagSize = 64;

// marker_Region_Structure_s: a sphere region.
struct marker_Region_Structure_s {
  marker_Common_Structure_s common;
  uint8_t regionId;
  uint8_t flags;
  uint16_t unused_2E;
  float radius;
  char tag[kRegionTagSize];
  int32_t cameraMode;
  int32_t distance;
  int32_t pivot;
  int32_t alert;
};

// marker_RegionBox_Structure_s: a box region, turned by the marker's yaw.
struct marker_RegionBox_Structure_s {
  marker_Common_Structure_s common;
  uint8_t regionId;
  uint8_t flags;
  uint16_t unused_2E;
  float radiusX;
  float radiusY;
  float radiusZ;
  char tag[kRegionTagSize];
  int32_t cameraMode;
  int32_t distance;
  int32_t pivot;
  int32_t alert;
};

// marker_SoundSource_Structure_s: a sound playing at the marker.
struct marker_SoundSource_Structure_s {
  marker_Common_Structure_s common;
  audio::audioCueHash_s cue;
};

// marker_PinataPlaceTag_Structure_s: a pinata (or other tagged object) placed by its tag.
struct marker_PinataPlaceTag_Structure_s {
  marker_Common_Structure_s common;
  int32_t tag;  // supportPinataTagDb_s
  uint32_t addedInLevel;  // native only, past the console's record: the level of the edit common.addedByMod is
};

// marker_AvatarParams_Structure_s: an avatar made from a params asset.
struct marker_AvatarParams_Structure_s {
  marker_Common_Structure_s common;
  uint8_t pad_2C[4];
  uint8_t aid[kAidSize];
};

// marker_Avatar_Structure_s: an avatar made from its model, its animations and two switches.
struct marker_Avatar_Structure_s {
  marker_Common_Structure_s common;
  // Native only, unused on the console: the mods' map edit whose material the avatar wears (game/modding/worlds), by its level
  // and one more than its place among that level's edits; 0 for none.
  uint16_t dressedInLevel;
  uint16_t dressedByEdit;
  uint8_t modelAid[kAidSize];
  uint8_t animAid[kAidSize];
  uint8_t animEventsAid[kAidSize];
  uint32_t modelOverride;         // the avatar params' model override, when set
  int32_t alwaysVisible;          // the avatar drawn whatever views see it
  int32_t dontAnimateWhenCulled;  // the avatar's animation skipped while it is culled
};

// An object marker (markerObjExecute's; the PDB has no name for it): an entitySceneControlFx made from its two aids,
// the placement and the further values the object's params take.
struct marker_Obj_Structure_s {
  marker_Common_Structure_s common;
  uint8_t pad_2C[4];
  uint8_t aid[kAidSize];
  uint8_t secondAid[kAidSize];
  float unknown_40[3];
  float unknown_4C;
  uint32_t unknown_50;
  float unknown_54[4];
  float unknown_64[3];
};

// The stream source marker (markerStreamSourceExecute's; name proposed): a scene timer on the background avatar at
// the marker, with two sizes.
struct marker_StreamSource_Structure_s {
  marker_Common_Structure_s common;
  float unknown_2C;
  float unknown_30;
};

// marker_CameraStart_Structure_s: where the camera starts.
struct marker_CameraStart_Structure_s {
  marker_Common_Structure_s common;
  int32_t id;  // +44
};

// marker_FakeTarget_Structure_s: a target that is not there.
struct marker_FakeTarget_Structure_s {
  marker_Common_Structure_s common;
  float height;  // +44
  float radius;  // +48
};

// marker_CameraMoveTo_Structure_s: a camera move, by its kind's name, and the point it looks at.
inline constexpr uint32_t kCameraMoveNameSize = 64;
struct marker_CameraMoveTo_Structure_s {
  marker_Common_Structure_s common;
  char moveName[kCameraMoveNameSize];  // +44 the beta's type (camMoveNameDb_s), renamed so the json's marker type keeps its key
  mlVec posFocal;                  // +108
};

// marker_PinataSpawn_Structure_s: a way point hub (the garden's way points) or a competitor's spot (the show, whose
// uniqueId is the competitor's kind): the spawn point the entry point's mask is indexed by, its kind (1 a flying spot,
// 2 a climbing spot) and the entry type it is kept for (0 for any).
struct marker_PinataSpawn_Structure_s {
  marker_Common_Structure_s common;
  uint16_t spawnPoint;  // +44
  uint16_t unused_2E;
  float unknown_30;     // +48, 0.01 in the assets, read by nothing
  uint32_t kind;        // +52
  int32_t entryType;    // +56
};

// marker_PinataPlaceObj_Structure_s: an object of a tag group placed within a radius (the new garden's starting junk).
struct marker_PinataPlaceObj_Structure_s {
  marker_Common_Structure_s common;
  float radius;                 // +44
  uint8_t groupAid[kAidSize];  // +48 tagGroupAid
};

// marker_PinataCutsceneAnimal_Structure_s: an animal of a cut scene: its model and animations, the cut scene it is for,
// and the object made from it (set at run time).
struct marker_PinataCutsceneAnimal_Structure_s {
  marker_Common_Structure_s common;
  uint8_t pad_2C[4];
  uint8_t modelAid[kAidSize];  // +48
  uint8_t animAid[kAidSize];   // +56
  uint8_t animName[kAidSize];  // +64 animEvents
  uint32_t cutsceneNum;        // +72
  Ptr<obj::objInst_s> inst;    // +76, the object made from it (runtime)
};

// marker_PinataBackgroundProp_Structure_s: a background prop: its chance in percent and the tags of its variants.
inline constexpr uint32_t kBackgroundPropVariants = 3;
struct marker_PinataBackgroundProp_Structure_s {
  marker_Common_Structure_s common;
  uint32_t chance;                         // +44
  int32_t tags[kBackgroundPropVariants];  // +48 tag1, tag2, tag3
};

// marker_Live_StartingPos_Structure_s: a player's starting point, by its group.
struct marker_Live_StartingPos_Structure_s {
  marker_Common_Structure_s common;
  int8_t group;  // +44 index
};

// marker_PinataRacePodium_Structure_s: a place on the race's podium.
struct marker_PinataRacePodium_Structure_s {
  marker_Common_Structure_s common;
  uint8_t playerIndex;  // +44
  uint32_t racePos;     // +48
};

// marker_GardenFeature_Structure_s (type 38, retail's own): a garden feature asset placed at the marker (the title
// screen's tree clumps and pools), and whether its placement snaps to the grid's corners.
struct marker_GardenFeature_Structure_s {
  marker_Common_Structure_s common;
  uint8_t pad_2C[4];
  uint8_t aid[kAidSize];  // +48
  uint32_t snap;          // +56
};

// marker_ShowContender_Structure_s (type 39, retail's own): a contender spot of the show, its effect's name and rank.
struct marker_ShowContender_Structure_s {
  marker_Common_Structure_s common;
  uint8_t pad_2C[4];
  uint8_t nameAid[kAidSize];  // +48
  int32_t rank;               // +56
};

// marker_RaceHelper_Structure_s (type 45, retail's own): an avatar marker with the tag of the helper it stands for.
struct marker_RaceHelper_Structure_s {
  marker_Avatar_Structure_s avatar;
  uint8_t unknown_54[4];
  int32_t helperTag;  // +88
};

// marker_ShowCrowd_Structure_s (type 46, retail's own): an avatar marker with the competitor whose icon its placard
// shows.
struct marker_ShowCrowd_Structure_s {
  marker_Avatar_Structure_s avatar;
  uint8_t unknown_54[4];
  int32_t competitor;  // +88
};

// marker_ModAvatar_Structure_s (type 47, the port's own): an avatar of a mod's class, by the map edit that places it,
// which has its class and its values (game/modding/worlds/level_load.h, EditOfMarker).
struct marker_ModAvatar_Structure_s {
  marker_Common_Structure_s common;
  uint32_t level;
  uint32_t edit;
};

// marker_s: a marker of any type, the record a markers asset is made of. common is its type and place; the member of
// its type (by markerId) holds its own fields. Types with no own fields read only common.
struct marker_s {
  union {
    marker_Common_Structure_s common;
    marker_Avatar_Structure_s avatar;                          // 3
    marker_SoundSource_Structure_s soundSource;                // 6
    marker_Region_Structure_s region;                          // 7
    marker_Obj_Structure_s emitter;                            // 8
    marker_CameraStart_Structure_s cameraStart;                // 11
    marker_RegionBox_Structure_s regionBox;                    // 12
    marker_AvatarParams_Structure_s avatarParams;              // 13
    marker_FakeTarget_Structure_s fakeTarget;                  // 14
    marker_CameraMoveTo_Structure_s cameraMoveTo;              // 19
    marker_PinataSpawn_Structure_s pinataSpawn;                // 21
    marker_PinataPlaceObj_Structure_s pinataPlaceObj;          // 25
    marker_PinataCutsceneAnimal_Structure_s cutsceneAnimal;    // 26
    marker_PinataPlaceTag_Structure_s pinataPlaceTag;          // 27, and 37 (MapProp)
    marker_PinataBackgroundProp_Structure_s backgroundProp;    // 28
    marker_Live_StartingPos_Structure_s startingPos;           // 31
    marker_PinataRacePodium_Structure_s racePodium;            // 32
    marker_GardenFeature_Structure_s gardenFeature;            // 38
    marker_ShowContender_Structure_s showContender;            // 39
    marker_RaceHelper_Structure_s raceHelper;                  // 45
    marker_ShowCrowd_Structure_s showCrowd;                    // 46
    marker_ModAvatar_Structure_s modAvatar;                    // 47
    marker_StreamSource_Structure_s streamSource;              // 14 (as the execute table runs it; the json names its two floats height and radius)
  };
};

// markerList_s: a level's markers, copied into one block: the count and the block's size, then the marker records one
// after another (marker_s, from the 8 byte aligned address after this header).
struct alignas(8) markerList_s {
  uint32_t numMarkers;
  uint32_t size;  // in bytes, this header included
};

// The first record of a list (whether or not it has any), and the record after a marker.
inline marker_Common_Structure_s* markerListFirstRecord(markerList_s* list) {
  return &reinterpret_cast<marker_s*>(list + 1)->common;
}
inline marker_Common_Structure_s* markerNextRecord(marker_Common_Structure_s* marker) {
  return &(reinterpret_cast<marker_s*>(marker) + 1)->common;
}
inline const marker_Common_Structure_s* markerNextRecord(const marker_Common_Structure_s* marker) {
  return &(reinterpret_cast<const marker_s*>(marker) + 1)->common;
}

// A marker as its type's structure (the member of its record).
template <typename T>
T* markerAs(marker_Common_Structure_s* marker) {
  return reinterpret_cast<T*>(marker);
}
template <typename T>
const T* markerAs(const marker_Common_Structure_s* marker) {
  return reinterpret_cast<const T*>(marker);
}

static_assert(sizeof(markerList_s) % alignof(marker_s) == 0);

static_assert(sizeof(markerList_s) == 0x8 && sizeof(marker_Common_Structure_s) == 0x2C && sizeof(marker_Region_Structure_s) == 0x84 && sizeof(marker_RegionBox_Structure_s) == 0x8C);
static_assert(sizeof(marker_SoundSource_Structure_s) == 0x30 && sizeof(marker_PinataPlaceTag_Structure_s) == 0x34 && sizeof(marker_AvatarParams_Structure_s) == 0x38);
static_assert(offsetof(marker_Avatar_Structure_s, modelAid) == 0x30 && offsetof(marker_Avatar_Structure_s, modelOverride) == 0x48 && sizeof(marker_Avatar_Structure_s) == 0x54);
static_assert(offsetof(marker_Obj_Structure_s, unknown_40) == 0x40 && offsetof(marker_Obj_Structure_s, unknown_50) == 0x50 && sizeof(marker_Obj_Structure_s) == 0x70);
static_assert(sizeof(marker_StreamSource_Structure_s) == 0x34);

}  // namespace detip::native::marker
