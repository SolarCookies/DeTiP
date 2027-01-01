#pragma once

// The kinds of map edit a level takes as it is made (docs/native_fabric_worlds.md 2): the 45 kinds of marker a level is
// made of, each a kind of its own under "TiP/Marker/", and the four ways to say something of a level without knowing its
// markers. One table has each marker's fields with their place in the game's record (marker/marker_types.h), so the kinds'
// properties, what an edit writes and the bytes an old file kept are all read from it.
//
// Nothing here needs the game to run: the tests load the mods with it.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "game/marker/marker_types.h"

namespace detip::native::modding::worlds {

inline constexpr std::string_view kShowModel = "TiP/ShowModel";
inline constexpr std::string_view kGameObject = "TiP/GameObject";
inline constexpr std::string_view kWorldSignpost = "TiP/WorldSignpost";
inline constexpr std::string_view kReplaceModel = "TiP/ReplaceModel";
inline constexpr std::string_view kHideObject = "TiP/HideObject";
inline constexpr std::string_view kMarkerFolder = "TiP/Marker/";

enum class FieldKind : uint8_t {
  kAid,    // an asset by its name
  kTag,    // a pinata tag by its name or number
  kCue,    // a sound cue by its name, kept as its hash
  kWord,   // four bytes, two, one
  kHalf,
  kByte,
  kFlag,   // four bytes, 0 or 1
  kFloat,
  kText,   // a name of at most kTextSize - 1 characters
};
inline constexpr size_t kTextSize = 64;

// A field the record has no room for.
inline constexpr uint16_t kNowhere = 0xFFFF;

struct Field {
  std::string_view name;  // the property's; empty for one only an old file's bytes have
  FieldKind kind = FieldKind::kWord;
  uint16_t offset = 0;    // in the record, which is the console's too
  std::string_view help;
};

// When the game reads a marker a mod adds.
enum class Use : uint8_t {
  kEveryEntry,  // each time the level is made
  kNewGarden,   // as a new garden is laid out; what it makes is then the garden's, saved with it
  kNever,       // nothing in this game reads one
};

struct MarkerKind {
  uint16_t type = 0;      // the marker's (marker_Common_Structure_s::markerId)
  std::string_view name;  // under kMarkerFolder
  std::string_view help;
  std::span<const Field> fields;
  Use use = Use::kEveryEntry;
};

// The kinds of marker, in the order of their types.
std::span<const MarkerKind> MarkerKinds();
// The kind of a map edit's path ("TiP/Marker/Avatar"), null for one that is no marker's.
const MarkerKind* MarkerKindOf(std::string_view path);
// The kind of a type, null for a type the old files have no kind of.
const MarkerKind* MarkerKindOf(uint16_t type);

// A field's place in a record; null for one it has no room for.
void* FieldIn(marker::marker_s& marker, const Field& field);

// The bytes of a marker as the console had them, in hex, into a record: what an old file's "data" holds. False with *why
// when they are not the bytes of one of this kind.
bool ReadData(std::string_view hex, const MarkerKind& kind, marker::marker_s* out, std::string* why);

// Declares the kinds. Before the mods are read.
void DeclareLevelKinds();

}  // namespace detip::native::modding::worlds
