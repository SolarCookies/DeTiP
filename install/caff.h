#pragma once

// Reading the game's caffs (docs/re/fx_assets.md 2.3, docs/native_install.md 2.1), on the host: a 120 byte big
// endian header, the lookup table (block infos, section type names, the assets' tags and the section table), the
// byteswap and relocation table, then the blocks: .data (block 0) and, when there is one, .gpu (block 1). Tables and
// blocks are zlib streams when the caff is compressed and storing them deflated made them smaller.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace detip::install {

inline constexpr size_t kCaffHeaderBytes = 120;

// One of the two tables blocks of the header.
struct CaffTable {
  uint32_t size = 0;             // inflated
  uint32_t stored_size = 0;      // as stored in the file
};

struct CaffHeader {
  uint32_t num_assets = 0;
  uint32_t num_sections = 0;
  uint8_t num_section_types = 0;
  bool compressed = false;
  uint32_t section_type_names_bytes = 0;
  CaffTable tables[2];
  // The byteswap and relocation tables' counts, raw and mapped (none of the game's caffs has byteswaps).
  uint32_t num_byteswap_groups = 0;
  uint32_t num_byteswaps = 0;
  uint32_t num_relocation_groups = 0;
  uint32_t num_relocations = 0;
  uint32_t num_mapped_byteswap_groups = 0;
  uint32_t num_mapped_byteswaps = 0;
  uint32_t num_mapped_relocation_groups = 0;
  uint32_t num_mapped_relocations = 0;

  // Parses the 120 header bytes; none for bytes that are not a caff header.
  static std::optional<CaffHeader> Parse(std::span<const uint8_t> bytes);
  // The bytes from the header's start to the end of the lookup table.
  uint64_t BytesThroughLookup() const { return kCaffHeaderBytes + tables[0].stored_size; }
};

// One asset's tag: its name, timestamp and version, as "name,timestamp,version".
struct CaffTag {
  std::string name;
  uint32_t timestamp = 0;
  std::string version;
};

// What the lookup table says, without the blocks: every asset's tag, each block's size, and how many bytes the whole
// caff takes in its file.
struct CaffContents {
  CaffHeader header;
  std::vector<CaffTag> tags;
  uint32_t block_sizes[2] = {};
  uint32_t block_stored_sizes[2] = {};
  uint64_t stored_bytes = 0;
};

// Reads the contents from the header and the lookup table as stored (`bytes` holds at least BytesThroughLookup()).
std::optional<CaffContents> ReadCaffContents(std::span<const uint8_t> bytes, std::string* why);

// One asset of a whole caff: its tag, its sections' bytes and their numbers in the section table (1 based, as the
// relocation table names them; 0 for a section the asset does not have).
struct CaffAsset {
  CaffTag tag;
  std::span<const uint8_t> data;
  std::span<const uint8_t> gpu;
  uint32_t data_section = 0;
  uint32_t gpu_section = 0;
};

// A section of a whole caff, by its number less one: the asset it belongs to (0 based), its block (1 .data, 2 .gpu)
// and its bytes.
struct CaffSection {
  uint32_t asset = 0;
  uint8_t type = 0;
  std::span<const uint8_t> bytes;
};

// The pointers of one section that are offsets into another (a relocation group, raw or mapped): the offsets of the
// pointer slots in the source section. Every pointer the game's loader turns into an address is listed in one.
struct CaffRelocations {
  uint32_t source = 0;       // 1 based section numbers
  uint32_t destination = 0;
  std::vector<uint32_t> slots;
};

// A whole caff, inflated: its blocks and the assets over them. The assets' spans point into the blocks, so a caff
// moves but never copies.
struct Caff {
  CaffContents contents;
  std::vector<uint8_t> data_block;
  std::vector<uint8_t> gpu_block;
  std::vector<CaffAsset> assets;
  std::vector<CaffSection> sections;
  std::vector<CaffRelocations> relocations;

  Caff() = default;
  Caff(Caff&&) = default;
  Caff& operator=(Caff&&) = default;
  Caff(const Caff&) = delete;
  Caff& operator=(const Caff&) = delete;
};

// Reads a whole caff from its stored bytes (contents.stored_bytes of them). The assets' spans point into the result.
std::optional<Caff> ReadCaff(std::span<const uint8_t> bytes, std::string* why);

}  // namespace detip::install
