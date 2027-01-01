#pragma once

// What the asset checks share to read the game's own pack as stage 1 reads it: the pack's caffs found by aid through
// Beta/packed/debug_hash.bin, an asset's .data read from Beta/packed/debug_pack.bin with the installer's caff reader,
// and the big endian values in it. The checks compare what a loader gives the game with what this reads.

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"

namespace detip::tests {

inline constexpr std::string_view kPackFile = "Beta/packed/debug_pack.bin";
inline constexpr std::string_view kHashFile = "Beta/packed/debug_hash.bin";

// A check's failures: printed up to a limit, all counted.
class Failures {
 public:
  template <typename... Args>
  void Fail(const char* format, Args... args) {
    if (++count_ <= kShown) {
      std::printf("  FAIL ");
      std::printf(format, args...);
      std::printf("\n");
    }
  }
  int Count() const { return count_; }

 private:
  static constexpr int kShown = 30;
  int count_ = 0;
};

inline std::optional<std::vector<uint8_t>> ReadFile(const std::filesystem::path& path) {
  std::ifstream stream(path, std::ios::binary);
  if (!stream) {
    return std::nullopt;
  }
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(stream)), {});
}

// The game's pack: its caffs by aid, and the .data of the one asset of a caff.
class Pack {
 public:
  // False when the game folder holds no pack.
  bool Open(const std::filesystem::path& game) {
    const std::optional<std::vector<uint8_t>> hash = ReadFile(game / kHashFile);
    pack_.open(game / kPackFile, std::ios::binary);
    if (!hash || !pack_) {
      return false;
    }
    // debug_hash.bin: a count, that many 64 bit aids, that many 32 bit offsets, big endian.
    if (hash->size() < 4) {
      return false;
    }
    const uint32_t count = install::LoadBigU32(hash->data());
    if (hash->size() != 4 + 12 * uint64_t(count)) {
      return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
      offsets_[BigU64(hash->data() + 4 + 8 * i)] = install::LoadBigU32(hash->data() + 4 + 8 * uint64_t(count) + 4 * i);
    }
    return true;
  }

  // The whole caff of aid, inflated (its assets, sections and relocations, for install::AssetReader); none when the
  // pack lacks it.
  std::optional<install::Caff> WholeCaff(uint64_t aid) {
    const auto found = offsets_.find(aid);
    if (found == offsets_.end()) {
      return std::nullopt;
    }
    const uint32_t offset = found->second;
    std::string why;
    std::vector<uint8_t> bytes(install::kCaffHeaderBytes);
    pack_.clear();
    pack_.seekg(offset);
    if (!pack_.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) {
      return std::nullopt;
    }
    const std::optional<install::CaffHeader> header = install::CaffHeader::Parse(bytes);
    if (!header) {
      return std::nullopt;
    }
    bytes.resize(header->BytesThroughLookup());
    if (!pack_.read(reinterpret_cast<char*>(bytes.data() + install::kCaffHeaderBytes), std::streamsize(bytes.size() - install::kCaffHeaderBytes))) {
      return std::nullopt;
    }
    const std::optional<install::CaffContents> contents = install::ReadCaffContents(bytes, &why);
    if (!contents) {
      return std::nullopt;
    }
    bytes.resize(contents->stored_bytes);
    pack_.clear();
    pack_.seekg(offset);
    if (!pack_.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) {
      return std::nullopt;
    }
    return install::ReadCaff(bytes, &why);
  }

  // The .data of the one asset of the caff of aid, as stage 1 reads it (big endian); none when the pack lacks it.
  std::optional<std::vector<uint8_t>> Asset(uint64_t aid) {
    const std::optional<install::Caff> caff = WholeCaff(aid);
    if (!caff || caff->assets.size() != 1) {
      return std::nullopt;
    }
    const std::span<const uint8_t> data = caff->assets[0].data;
    return std::vector<uint8_t>(data.begin(), data.end());
  }

  // A big endian 64 bit number (an aid as stage 1 reads it).
  static uint64_t BigU64(const uint8_t* bytes) {
    uint64_t value = 0;
    for (uint32_t i = 0; i < 8; ++i) {
      value = (value << 8) | bytes[i];
    }
    return value;
  }

 private:
  std::ifstream pack_;
  std::unordered_map<uint64_t, uint32_t> offsets_;
};

// An aid kept as the eight bytes every native module keeps it in (the top byte first), as a number.
inline uint64_t AidOf(const uint8_t* bytes) {
  return Pack::BigU64(bytes);
}

}  // namespace detip::tests
