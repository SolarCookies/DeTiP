#include "install/caff.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include <miniz.h>

namespace detip::install {

namespace {

constexpr char kIdentifier[4] = {'C', 'A', 'F', 'F'};
constexpr size_t kBlockInfoBytes = 33;
constexpr size_t kSectionBytes = 14;
constexpr uint8_t kSectionData = 1;
constexpr uint8_t kSectionGpu = 2;

uint32_t BigU32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }

void SetWhy(std::string* why, std::string text) {
  if (why) *why = std::move(text);
}

// A table or block as stored: inflated when the caff is compressed and it was stored deflated (its stored size
// differs from its size). A stream that inflates to less than its size leaves the rest zero, as the game's reader does.
std::optional<std::vector<uint8_t>> Load(std::span<const uint8_t> stored, uint32_t size, bool compressed, std::string* why) {
  std::vector<uint8_t> out(size, 0);
  if (!compressed || stored.size() == size) {
    std::memcpy(out.data(), stored.data(), std::min<size_t>(stored.size(), size));
    return out;
  }
  if (size == 0) return out;
  mz_ulong length = size;
  if (mz_uncompress(out.data(), &length, stored.data(), mz_ulong(stored.size())) != MZ_OK) {
    SetWhy(why, "a zlib stream of the caff does not inflate");
    return std::nullopt;
  }
  return out;
}

// The parts of the lookup table past the block infos: the tags and the section table.
struct Lookup {
  std::vector<CaffTag> tags;
  size_t sections_at = 0;
};

CaffTag ParseTag(std::string_view text) {
  CaffTag tag;
  const size_t first = text.find(',');
  tag.name = std::string(text.substr(0, first));
  if (first != std::string_view::npos) {
    const size_t second = text.find(',', first + 1);
    const std::string stamp(text.substr(first + 1, second == std::string_view::npos ? std::string_view::npos : second - first - 1));
    tag.timestamp = uint32_t(std::strtoul(stamp.c_str(), nullptr, 10));
    if (second != std::string_view::npos) tag.version = std::string(text.substr(second + 1));
  }
  return tag;
}

std::optional<Lookup> ParseLookup(const std::vector<uint8_t>& table, const CaffHeader& header, std::string* why) {
  const size_t offset_at = size_t(header.num_section_types) * kBlockInfoBytes + header.section_type_names_bytes;
  const size_t offsets_at = offset_at + 4;
  const size_t tags_at = offsets_at + size_t(header.num_assets) * 4;
  if (tags_at > table.size()) {
    SetWhy(why, "the lookup table is too small for its assets");
    return std::nullopt;
  }
  const uint32_t tags_bytes = BigU32(table.data() + offset_at);
  Lookup lookup;
  for (uint32_t i = 0; i < header.num_assets; ++i) {
    const size_t start = tags_at + BigU32(table.data() + offsets_at + i * 4);
    const size_t end = i + 1 < header.num_assets ? tags_at + BigU32(table.data() + offsets_at + (i + 1) * 4) : tags_at + tags_bytes;
    if (start > end || end > table.size()) {
      SetWhy(why, "an asset's tag runs past the lookup table");
      return std::nullopt;
    }
    const char* text = reinterpret_cast<const char*>(table.data() + start);
    lookup.tags.push_back(ParseTag(std::string_view(text, strnlen(text, end - start))));
  }
  // After the tags, the length of the symbol file's name and the name (empty in most caffs; the build machine's path of
  // the asset in some animations), then the section table.
  const size_t symbol_at = tags_at + tags_bytes;
  if (symbol_at + 4 > table.size()) {
    SetWhy(why, "the lookup table ends before its symbol file name");
    return std::nullopt;
  }
  lookup.sections_at = symbol_at + 4 + BigU32(table.data() + symbol_at);
  if (lookup.sections_at + size_t(header.num_sections) * kSectionBytes > table.size()) {
    SetWhy(why, "the section table runs past the lookup table");
    return std::nullopt;
  }
  return lookup;
}

// The byteswap and relocation table (the second tables block): the raw byteswap groups (20 bytes each) and entries, the
// raw relocation groups (12 bytes each: source section, destination section, count) and their slot offsets, then the
// same four for the mapped tables. The game's caffs have no byteswaps, so only the relocations are kept.
bool ParseRelocations(const std::vector<uint8_t>& table, const CaffHeader& header, std::vector<CaffRelocations>& out, std::string* why) {
  constexpr size_t kByteswapGroupBytes = 20;
  constexpr size_t kRelocationGroupBytes = 12;
  size_t at = 0;
  auto read = [&](uint32_t groups, uint32_t byteswap_groups, uint32_t byteswaps, uint32_t relocations) {
    at += size_t(byteswap_groups) * kByteswapGroupBytes + size_t(byteswaps) * 4;
    const size_t groups_at = at;
    size_t slots_at = groups_at + size_t(groups) * kRelocationGroupBytes;
    if (slots_at + size_t(relocations) * 4 > table.size()) return false;
    for (uint32_t g = 0; g < groups; ++g) {
      const uint8_t* group = table.data() + groups_at + g * kRelocationGroupBytes;
      CaffRelocations relocation;
      relocation.source = BigU32(group);
      relocation.destination = BigU32(group + 4);
      const uint32_t count = BigU32(group + 8);
      if (slots_at + size_t(count) * 4 > table.size()) return false;
      relocation.slots.reserve(count);
      for (uint32_t i = 0; i < count; ++i) relocation.slots.push_back(BigU32(table.data() + slots_at + i * 4));
      slots_at += size_t(count) * 4;
      out.push_back(std::move(relocation));
    }
    at = slots_at;
    return true;
  };
  if (!read(header.num_relocation_groups, header.num_byteswap_groups, header.num_byteswaps, header.num_relocations) || !read(header.num_mapped_relocation_groups, header.num_mapped_byteswap_groups, header.num_mapped_byteswaps, header.num_mapped_relocations)) {
    SetWhy(why, "the relocation table runs past its block");
    return false;
  }
  return true;
}

}  // namespace

std::optional<CaffHeader> CaffHeader::Parse(std::span<const uint8_t> bytes) {
  if (bytes.size() < kCaffHeaderBytes || std::memcmp(bytes.data(), kIdentifier, sizeof(kIdentifier)) != 0) return std::nullopt;
  const uint8_t* p = bytes.data();
  CaffHeader header;
  header.num_assets = BigU32(p + 28);
  header.num_sections = BigU32(p + 32);
  header.num_section_types = p[73];
  header.compressed = p[74] != 0;
  header.section_type_names_bytes = BigU32(p + 76);
  header.num_byteswap_groups = BigU32(p + 36);
  header.num_byteswaps = BigU32(p + 40);
  header.num_relocation_groups = BigU32(p + 44);
  header.num_relocations = BigU32(p + 48);
  header.num_mapped_byteswap_groups = BigU32(p + 52);
  header.num_mapped_byteswaps = BigU32(p + 56);
  header.num_mapped_relocation_groups = BigU32(p + 60);
  header.num_mapped_relocations = BigU32(p + 64);
  for (int t = 0; t < 2; ++t) {
    header.tables[t].size = BigU32(p + 80 + 20 * t);
    header.tables[t].stored_size = BigU32(p + 80 + 20 * t + 16);
  }
  if (header.num_section_types < 1 || header.num_section_types > 2) return std::nullopt;
  return header;
}

std::optional<CaffContents> ReadCaffContents(std::span<const uint8_t> bytes, std::string* why) {
  const std::optional<CaffHeader> header = CaffHeader::Parse(bytes);
  if (!header) {
    SetWhy(why, "not a caff header");
    return std::nullopt;
  }
  if (bytes.size() < header->BytesThroughLookup()) {
    SetWhy(why, "the caff ends inside its lookup table");
    return std::nullopt;
  }
  const std::optional<std::vector<uint8_t>> table = Load(bytes.subspan(kCaffHeaderBytes, header->tables[0].stored_size), header->tables[0].size, header->compressed, why);
  if (!table) return std::nullopt;
  if (table->size() < size_t(header->num_section_types) * kBlockInfoBytes) {
    SetWhy(why, "the lookup table is too small for its block infos");
    return std::nullopt;
  }
  std::optional<Lookup> lookup = ParseLookup(*table, *header, why);
  if (!lookup) return std::nullopt;

  CaffContents contents;
  contents.header = *header;
  contents.tags = std::move(lookup->tags);
  contents.stored_bytes = kCaffHeaderBytes + header->tables[0].stored_size + header->tables[1].stored_size;
  for (uint8_t b = 0; b < header->num_section_types; ++b) {
    const uint8_t* info = table->data() + b * kBlockInfoBytes;
    contents.block_sizes[b] = BigU32(info + 9);
    const uint32_t stored = BigU32(info + 29);
    contents.block_stored_sizes[b] = header->compressed || stored != 0 ? stored : contents.block_sizes[b];
    contents.stored_bytes += contents.block_stored_sizes[b];
  }
  return contents;
}

std::optional<Caff> ReadCaff(std::span<const uint8_t> bytes, std::string* why) {
  std::optional<CaffContents> contents = ReadCaffContents(bytes, why);
  if (!contents) return std::nullopt;
  if (bytes.size() < contents->stored_bytes) {
    SetWhy(why, "the caff's file ends before its blocks do");
    return std::nullopt;
  }
  const CaffHeader& header = contents->header;
  const std::optional<std::vector<uint8_t>> table = Load(bytes.subspan(kCaffHeaderBytes, header.tables[0].stored_size), header.tables[0].size, header.compressed, why);
  const std::optional<Lookup> lookup = table ? ParseLookup(*table, header, why) : std::nullopt;
  if (!lookup) return std::nullopt;

  Caff caff;
  size_t at = kCaffHeaderBytes + header.tables[0].stored_size + header.tables[1].stored_size;
  std::vector<uint8_t>* blocks[2] = {&caff.data_block, &caff.gpu_block};
  for (uint8_t b = 0; b < header.num_section_types; ++b) {
    std::optional<std::vector<uint8_t>> block = Load(bytes.subspan(at, contents->block_stored_sizes[b]), contents->block_sizes[b], header.compressed, why);
    if (!block) return std::nullopt;
    *blocks[b] = std::move(*block);
    at += contents->block_stored_sizes[b];
  }

  caff.assets.resize(header.num_assets);
  for (uint32_t i = 0; i < header.num_assets; ++i) caff.assets[i].tag = contents->tags[i];
  for (uint32_t s = 0; s < header.num_sections; ++s) {
    const uint8_t* section = table->data() + lookup->sections_at + s * kSectionBytes;
    const uint32_t asset = BigU32(section);
    const uint32_t start = BigU32(section + 4);
    const uint32_t size = BigU32(section + 8);
    const uint8_t type = section[12];
    if (asset < 1 || asset > header.num_assets || (type != kSectionData && type != kSectionGpu)) {
      SetWhy(why, "a section names an asset or block the caff does not have");
      return std::nullopt;
    }
    const std::vector<uint8_t>& block = type == kSectionData ? caff.data_block : caff.gpu_block;
    if (uint64_t(start) + size > block.size()) {
      SetWhy(why, "a section runs past the end of its block");
      return std::nullopt;
    }
    std::span<const uint8_t>& target = type == kSectionData ? caff.assets[asset - 1].data : caff.assets[asset - 1].gpu;
    target = std::span<const uint8_t>(block.data() + start, size);
    (type == kSectionData ? caff.assets[asset - 1].data_section : caff.assets[asset - 1].gpu_section) = s + 1;
    caff.sections.push_back({asset - 1, type, target});
  }

  const std::optional<std::vector<uint8_t>> relocation_table = Load(bytes.subspan(kCaffHeaderBytes + header.tables[0].stored_size, header.tables[1].stored_size), header.tables[1].size, header.compressed, why);
  if (!relocation_table || !ParseRelocations(*relocation_table, header, caff.relocations, why)) return std::nullopt;
  caff.contents = std::move(*contents);
  return caff;
}

}  // namespace detip::install
