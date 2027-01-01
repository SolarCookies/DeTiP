#pragma once

// The objparams records (docs/native_install.md 10.4, Objparams): what an object is built from, as the native params
// structs its class's construct reads, and every member of those structs an objparams asset's json gives, for the
// objparams loader (objparams.cpp) to fill a record by member name and for its check to compare each member with the
// console's asset.
//
// An asset's parameters are its class's, made of parts (a kind): the parameters of a class that holds its base's as its
// struct's first member are one part (a scene controller's, a state's, a mind's); an avatar's are avatarParams_s, then
// the pinata avatar's part, then the class's own, each after the one before at that size rounded up to the part's
// alignment, as the classes' meGetSize lay them out (entity_avatar_support.h, actor_support.h). The json gives each
// part as an object named after its struct, nested as the struct nests:
//
//   {"asset": "aid_objparams_pinata_scenecontrol_ambienttune", "aid": "...", "kind": "entitySceneControlPinataAmbientTune",
//    "size": 2384, "record": {"entitySceneControlPinataAmbientTune": {"base": {"__objParameters": {"tag": ...}, ...},
//                             "mainGarden": {"dayTunes": "aid_misc_pinata_audio_cuelist_ambienttune_tune_day", ...}, ...}}}
//
// A part lists every member of its struct (its path, how the json gives it, how many, where it is in the native struct
// and in the console's part); the parts and kinds are written by tools/detip/objparams_records/gen.py into the
// objparams_<family>.cpp files and objparams_kinds.cpp beside this one, one translation unit a group of module headers
// that compile together.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

namespace detip::native::assets::objparams {

// How the json gives a member, and what the console's asset holds there.
enum class Scalar : uint8_t {
  kF32,      // a number (a value that is not a finite number as the string of its bits, "0x7fc00000")
  kI32,      // whole numbers in their range
  kU32,
  kI16,
  kU16,
  kI8,
  kU8,
  kChar,     // text of at most count characters, the rest of the array zero
  kAid,      // eight bytes naming an asset: the asset's name, 16 hex digits for an aid no asset has, empty for none
  kHex,      // count bytes the struct does not name yet (unknown_<offset>), as a string of hex digits
  kRuntime,  // count bytes the game sets when it makes the object (the parameters' own aid, pointers): zero in every
             // asset and not in the json
  kZero,     // count bytes of padding or unknown bytes zero in every asset: not in the json
  kSize,     // the parameters' size (objParams_s.size): the native record's, written by the loader; not in the json
};

// The bytes one value of a scalar takes, the same in the native struct and the console's asset (kRuntime excepted:
// a pointer's width is the host's).
constexpr uint32_t Width(Scalar scalar) {
  switch (scalar) {
    case Scalar::kF32:
    case Scalar::kI32:
    case Scalar::kU32: return 4;
    case Scalar::kI16:
    case Scalar::kU16:
    case Scalar::kSize: return 2;
    case Scalar::kAid: return 8;
    default: return 1;
  }
}

// Whether the json gives the member.
constexpr bool InJson(Scalar scalar) {
  return scalar != Scalar::kRuntime && scalar != Scalar::kZero && scalar != Scalar::kSize;
}

// One member of a part.
struct Member {
  std::string_view path;  // its member access in its struct ("base.__objParameters.tag", "subGardens[1].dayTunes"),
                          // which is also its place in the json object of its part
  Scalar scalar;
  uint32_t count;  // values; characters for kChar; bytes for kHex, kRuntime and kZero
  size_t offset;   // in the native struct
  uint32_t guest;  // in the console's part
};

// A params struct: its members and its size and alignment natively and on the console.
struct Part {
  std::string_view record;  // the struct's name ("avatarParams_s")
  size_t size;              // sizeof
  size_t align;             // alignof
  uint32_t guestSize;
  uint32_t guestAlign;
  std::span<const Member> members;

  // Its object's name in the json: the struct's without "Params_s" ("avatar", "entitySceneControlPinataAmbientTune").
  std::string_view JsonName() const { return record.substr(0, record.size() - std::string_view("Params_s").size()); }
};

// A class's parameters: its parts in order.
struct Kind {
  std::string_view name;  // the class ("entityAvatarPinataBag"), as its assets' classId names it
  std::span<const Part* const> parts;
};

// An asset read by its name rather than its classId (an empty classId, or another class's size).
struct Named {
  std::string_view asset;
  std::string_view kind;
};

// The kinds and the named assets (objparams_kinds.cpp).
std::span<const Kind> Kinds();
std::span<const Named> NamedAssets();
const Kind* FindKind(std::string_view name);

// A part where its kind places it: in the native record and in the console's asset.
struct Placed {
  const Part* part;
  size_t offset;
  uint32_t guest;
};

inline size_t AlignUp(size_t size, size_t align) {
  return (size + align - 1) & ~(align - 1);
}

// The kind's parts placed, each after the one before at that size rounded up to its alignment (the native record's
// with the native sizes, the asset's with the console's); the native record's size, and the asset's in *guestSize.
template <size_t N>
size_t Place(const Kind& kind, Placed (&out)[N], size_t* count, uint32_t* guestSize) {
  size_t native = 0;
  uint32_t guest = 0;
  *count = 0;
  for (const Part* part : kind.parts) {
    if (*count == N) {
      break;
    }
    native = AlignUp(native, part->align);
    guest = static_cast<uint32_t>(AlignUp(guest, part->guestAlign));
    out[(*count)++] = {part, native, guest};
    native += part->size;
    guest += part->guestSize;
  }
  *guestSize = guest;
  return native;
}

// The most parts a kind has (the pinata actor's and the background's three).
inline constexpr size_t kMaxParts = 4;

// For the generated tables: a member's offset, once its bytes are its scalar's width times its count (a pointer is
// kRuntime, whose width differs between the host and the console, and is not held to it).
consteval size_t Checked(size_t offset, size_t bytes, Scalar scalar, uint32_t count) {
  if (scalar != Scalar::kRuntime && bytes != Width(scalar) * count) {
    throw "an objparams member's width is not its table's: run tools/detip/objparams_records/gen.py";
  }
  return offset;
}

}  // namespace detip::native::assets::objparams

// A member of the part struct P (a using in each part's namespace) in a generated table.
#define DETIP_OBJPARAMS_MEMBER(path, scalar, count, guest) ::detip::native::assets::objparams::Member{#path, ::detip::native::assets::objparams::Scalar::scalar, count, ::detip::native::assets::objparams::Checked(offsetof(P, path), sizeof(std::declval<P&>().path), ::detip::native::assets::objparams::Scalar::scalar, count), guest}
