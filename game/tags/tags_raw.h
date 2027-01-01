#pragma once

// tags_raw, native only: the pinata tags inside bytes a save keeps whole (docs/native_tags.md 3.9): the packed create
// messages of the store's items and the delivered crates, the create params a crate's units hold, the player's alerts
// and history. Such bytes hold tags as ids, and a mod's tag gets another id when the set of mods changes. So a save
// keeps, beside the bytes, where each mod's tag sits in them and its key; a load writes the ids the keys have now back
// into the bytes. The game's own tags never move and need no record, so a save without mods holds nothing more.
//
// A key the registry lacks (its mod is missing) is written as the "none" of its role. A thing whose own tag is missing
// cannot be made: what keeps it (the store, a crate, the profile) sets it aside with its keys instead.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "game/serialise/serialise_types.h"

namespace detip::native::tags {

// How the bytes use a tag. The numbers are saved.
enum class RawRole : uint8_t {
  kReference = 0,  // a tag it refers to (what it ate, what it was before): the null tag when missing
  kOwn = 1,        // what it is: it cannot be made without it
  kAccessory = 2,  // an accessory slot: the empty slot when missing
};

// One mod's tag in the bytes: where (a bit of a packed message, a byte offset of anything else), its key and role.
struct RawTag {
  uint32_t at = 0;
  RawRole role = RawRole::kReference;
  std::string key;
};

using RawTags = std::vector<RawTag>;

// A tag kept outside a save's own tag fields: a mod's by its key, any other by its id.
struct KeptTag {
  std::string key;
  int32_t id = 0;
};

KeptTag KeepTag(int32_t tag);
// What a kept tag is now: a missing mod's is the null tag.
int32_t TagNow(const KeptTag& kept);

// The id a key has now, kNoTag when the registry lacks it (or a test forgot it, ForgetKeys).
int32_t IdNow(std::string_view key);

// Whether there are mod tags at all: without any nothing here has work.
bool AnyModTags();

// The key of the first own tag the registry lacks; empty when the thing can be made.
std::string MissingOwnKey(const RawTags& tags);

// The tag word at `at` recorded when it is a mod's.
void NoteWord(RawTags* tags, const uint8_t* bytes, uint32_t at, RawRole role);

// The ids the keys have now written into the bytes' words. A place outside the bytes is left alone.
void RestoreWords(uint8_t* bytes, size_t size, const RawTags& tags);

// The mod tags of a packed version 2 create message (objNetSyncPackDOV2Create) that starts at startBit, found by
// unpacking it: every tag entry its class's unpack reads is noted (net_pack.cpp).
RawTags PackedTags(const uint8_t* message, uint32_t startBit);

// The ids the keys have now written into a packed message of `size` bytes.
void RestorePacked(uint8_t* message, size_t size, const RawTags& tags);

// What the unpacking tells PackedTags: a tag entry read at a bit, and that the tag just read is the object's own.
void TracePackedTag(uint32_t bit, int32_t tag);
void TracePackedOwnTag();

// The records as bytes, and beside a block in the garden's save as an optional structure of the one being serialised.
void AppendKeptTag(std::vector<uint8_t>& bytes, const KeptTag& tag);
bool ReadKeptTag(const uint8_t*& at, const uint8_t* end, KeptTag* tag);
void AppendRawTags(std::vector<uint8_t>& bytes, const RawTags& tags);
bool ReadRawTags(const uint8_t*& at, const uint8_t* end, RawTags* tags);
void RWRawTags(serialise::serialiseStream_s* stream, RawTags* tags);

}  // namespace detip::native::tags
