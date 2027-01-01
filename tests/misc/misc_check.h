#pragma once

// What misc_check's kind checks share (misc_check.cpp): the pack's block of one asset read as stage 1's reader reads it
// (big endian, each value at its offset and width) and compared with the record the loader gave the game, value by
// value. The kinds' checks are kept a file a record header (misc_check_<family>.cpp, as the loader's kinds are), each
// with its table; a difference fails naming the asset, the field and the offset.

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/caff.h"
#include "tests/pack_reader.h"

namespace detip::tests::misc {

class Check {
 public:
  Check(const std::string& asset, std::string_view kind, const std::vector<uint8_t>& block, Failures& failures) : asset_(asset), kind_(kind), block_(block), failures_(failures) {}

  std::string_view Kind() const { return kind_; }
  size_t Size() const { return block_.size(); }
  uint64_t Values() const { return values_; }

  // The pack's values, for walking a record stream: 0 past the block.
  uint32_t Word(size_t at) const { return at + 4 <= block_.size() ? install::LoadBigU32(block_.data() + at) : 0u; }

  void F32(size_t at, float record, std::string_view name) { Compare(at, 4, install::LoadBigU32(block_.data() + Clamp(at, 4)), std::bit_cast<uint32_t>(record), name); }
  void I32(size_t at, int32_t record, std::string_view name) { Compare(at, 4, install::LoadBigU32(block_.data() + Clamp(at, 4)), static_cast<uint32_t>(record), name); }
  void U32(size_t at, uint32_t record, std::string_view name) { Compare(at, 4, install::LoadBigU32(block_.data() + Clamp(at, 4)), record, name); }
  void U16(size_t at, uint16_t record, std::string_view name) { Compare(at, 2, install::LoadBigU16(block_.data() + Clamp(at, 2)), record, name); }
  void U8(size_t at, uint8_t record, std::string_view name) { Compare(at, 1, block_[Clamp(at, 1)], record, name); }
  void I8(size_t at, int8_t record, std::string_view name) { U8(at, static_cast<uint8_t>(record), name); }

  // Text of `room` bytes: the pack's up to its NUL (or the room) against the record's.
  void T(size_t at, size_t room, std::string_view record, std::string_view name) {
    ++values_;
    if (!Inside(at, room, name)) {
      return;
    }
    const char* text = reinterpret_cast<const char*>(block_.data() + at);
    const std::string_view pack(text, strnlen(text, room));
    if (pack != record) {
      failures_.Fail("%s: %s at +0x%zX is \"%.*s\" in the pack, \"%.*s\" in the record", asset_.c_str(), std::string(name).c_str(), at, static_cast<int>(pack.size()), pack.data(), static_cast<int>(record.size()), record.data());
    }
  }
  template <size_t N>
  void T(size_t at, size_t room, const char (&record)[N], std::string_view name) {
    T(at, room, std::string_view(record, strnlen(record, N)), name);
  }

  // Bytes kept as they are: aids (8) and colours (4).
  void Bytes(size_t at, const uint8_t* record, size_t count, std::string_view name) {
    ++values_;
    if (!Inside(at, count, name)) {
      return;
    }
    if (std::memcmp(block_.data() + at, record, count) != 0) {
      failures_.Fail("%s: %s at +0x%zX differs from the pack (%zu bytes)", asset_.c_str(), std::string(name).c_str(), at, count);
    }
  }
  void A(size_t at, const uint8_t* record, std::string_view name) { Bytes(at, record, 8, name); }
  void C(size_t at, const uint8_t* record, std::string_view name) { Bytes(at, record, 4, name); }

  // A list's length in the pack against the record's.
  void Count(std::string_view name, size_t pack, size_t record) {
    ++values_;
    if (pack != record) {
      failures_.Fail("%s: %zu %s in the pack, %zu in the record", asset_.c_str(), pack, std::string(name).c_str(), record);
    }
  }

  // Fails naming a problem of the asset's own.
  void Fail(std::string_view what) { failures_.Fail("%s: %s", asset_.c_str(), std::string(what).c_str()); }

 private:
  bool Inside(size_t at, size_t bytes, std::string_view name) {
    if (at + bytes <= block_.size()) {
      return true;
    }
    failures_.Fail("%s: %s at +0x%zX lies past the asset's %zu bytes", asset_.c_str(), std::string(name).c_str(), at, block_.size());
    return false;
  }
  size_t Clamp(size_t at, size_t bytes) const { return at + bytes <= block_.size() ? at : 0; }
  void Compare(size_t at, size_t bytes, uint32_t pack, uint32_t record, std::string_view name) {
    ++values_;
    if (!Inside(at, bytes, name)) {
      return;
    }
    if (pack != record) {
      failures_.Fail("%s: %s at +0x%zX is 0x%X in the pack, 0x%X in the record", asset_.c_str(), std::string(name).c_str(), at, pack, record);
    }
  }

  const std::string& asset_;
  std::string_view kind_;
  const std::vector<uint8_t>& block_;
  Failures& failures_;
  uint64_t values_ = 0;
};

// A kind's check: the record the loader gave (its data) against the pack.
using KindCheckFunc = void (*)(Check& c, const void* record);
struct KindCheck {
  std::string_view kind;
  KindCheckFunc check;
};

// The families' tables, a file each (misc_check_<family>.cpp, apart as the loader's are).
std::span<const KindCheck> ChecksAsset();
std::span<const KindCheck> ChecksGameRef();
std::span<const KindCheck> ChecksPinata();
std::span<const KindCheck> ChecksPlayer();
std::span<const KindCheck> ChecksGarden();
std::span<const KindCheck> ChecksTraps();
std::span<const KindCheck> ChecksLive();
std::span<const KindCheck> ChecksAudio();
std::span<const KindCheck> ChecksCursor();
std::span<const KindCheck> ChecksCursorCamera();
std::span<const KindCheck> ChecksUiShop();
std::span<const KindCheck> ChecksUiStarMenu();
std::span<const KindCheck> ChecksUiBubble();
std::span<const KindCheck> ChecksUiAlert();
std::span<const KindCheck> ChecksUiFrontend();
std::span<const KindCheck> ChecksUiLoadingBorder();
std::span<const KindCheck> ChecksUiPincam();
std::span<const KindCheck> ChecksUiHowTo();
std::span<const KindCheck> ChecksUiCompetition();
std::span<const KindCheck> ChecksUiBag();
std::span<const KindCheck> ChecksUiButtonMenu();
std::span<const KindCheck> ChecksUiPartyMap();
std::span<const KindCheck> ChecksUiVideo();
std::span<const KindCheck> ChecksEntityBody();
std::span<const KindCheck> ChecksEntityCocoon();
std::span<const KindCheck> ChecksEntityStore();
std::span<const KindCheck> ChecksEntityCredits();
std::span<const KindCheck> ChecksEntityAchievements();
std::span<const KindCheck> ChecksEntityMate();
std::span<const KindCheck> ChecksEntityRace();
std::span<const KindCheck> ChecksTable();
std::span<const KindCheck> ChecksSupportSweet();
std::span<const KindCheck> ChecksSupportAnimal();
std::span<const KindCheck> ChecksSupportLabel();
std::span<const KindCheck> ChecksSupportFight();
std::span<const KindCheck> ChecksSupportObstacles();
std::span<const KindCheck> ChecksSupportAvatar();
std::span<const KindCheck> ChecksBif();
std::span<const KindCheck> ChecksChallenge();
std::span<const KindCheck> ChecksAward();
std::span<const KindCheck> ChecksPinataScript();
std::span<const KindCheck> ChecksUiAvatar();
std::span<const KindCheck> ChecksStrategy();
std::span<const KindCheck> ChecksWeather();

}  // namespace detip::tests::misc
