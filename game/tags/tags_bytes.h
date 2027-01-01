#pragma once

// tags_bytes, native only: the words and keys of the tag records a save keeps as bytes (tags_save.cpp, tags_raw.cpp and
// what the profile's section holds), little endian whatever the machine, and read back with every length checked.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::tags::bytes {

inline void Put32(std::vector<uint8_t>& bytes, uint32_t value) {
  for (uint32_t shift = 0; shift < 32; shift += 8) {
    bytes.push_back(static_cast<uint8_t>(value >> shift));
  }
}

inline void PutKey(std::vector<uint8_t>& bytes, std::string_view key) {
  bytes.push_back(static_cast<uint8_t>(key.size()));
  bytes.push_back(static_cast<uint8_t>(key.size() >> 8));
  bytes.insert(bytes.end(), key.begin(), key.end());
}

inline void PutBlock(std::vector<uint8_t>& bytes, const std::vector<uint8_t>& block) {
  Put32(bytes, static_cast<uint32_t>(block.size()));
  bytes.insert(bytes.end(), block.begin(), block.end());
}

inline bool Get32(const uint8_t*& at, const uint8_t* end, uint32_t* value) {
  if (end - at < 4) {
    return false;
  }
  *value = static_cast<uint32_t>(at[0]) | static_cast<uint32_t>(at[1]) << 8 | static_cast<uint32_t>(at[2]) << 16 | static_cast<uint32_t>(at[3]) << 24;
  at += 4;
  return true;
}

inline bool GetKey(const uint8_t*& at, const uint8_t* end, std::string* key) {
  if (end - at < 2) {
    return false;
  }
  const size_t length = static_cast<size_t>(at[0]) | static_cast<size_t>(at[1]) << 8;
  at += 2;
  if (static_cast<size_t>(end - at) < length) {
    return false;
  }
  key->assign(reinterpret_cast<const char*>(at), length);
  at += length;
  return true;
}

inline bool GetBlock(const uint8_t*& at, const uint8_t* end, std::vector<uint8_t>* block) {
  uint32_t size = 0;
  if (!Get32(at, end, &size) || static_cast<size_t>(end - at) < size) {
    return false;
  }
  block->assign(at, at + size);
  at += size;
  return true;
}

}  // namespace detip::native::tags::bytes
