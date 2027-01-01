// texture_check: the installed textures, as the texture loader gives them to the game (the record db::dbTexture_s,
// game/db/db_types.h, filled from textures.csv by column name), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10.4, Texture as native records; the converter is install/converters/texture.cpp,
// the loader assets/loaders/texture.cpp).
//
// Stage 1 reads an open texture asset as the dbTexture_s at the start of its .data (docs/re/fx_assets.md 13.1, big
// endian), its texels in the .gpu block. So for every texture of the install's index.csv (the 6,205 standalone ones,
// each the one asset of its caff, and the 4,549 a model's caff holds, asset <n> of its owner's caff for
// "<model>#<n>") this reads the asset from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the
// installer's caff reader, loads it through the loader, and compares the values:
//
// * every field of the record the game reads, the loader's against the pack's at the offset stage 1 reads it: the
//   format index, the width and height, the type, the flags, the user flag, the level count (maxLOD), the frame rate,
//   the frame count, the frame bookkeeping (currentFrameLoaded, requiredFrame) and the bytes of one frame;
// * no texels of the game's own (imageDataStart): an asset's are the renderer's;
// * the GPU size the loader reports against the pack's .gpu section (standalone textures, whose caff has one);
// * the renderer's texture: renderTexture is the id the renderer's installed texture table (render::InstalledTextures,
//   read from the same install, no GPU) gives that texture's name, so a draw binds this texture's DDS (on the console
//   the record's second word was the offset of its frame headers, which nothing reads natively). The renderer's calls
//   the loader makes (find, load, release) are defined here over that table, as the game's render device defines them
//   over the running renderer's;
// * the PNG copy beside the DDS (docs/native_install.md 2.2, PNG copies): every texture but a cube map has one, of the
//   DDS's size, whose pixels are the DDS's top level of its first frame decoded as texture_png.h says (the installer's
//   own decode of the DDS file); a cube map has none.
//
// Usage: texture_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no textures.

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/db/db_types.h"
#include "game/render/render_device.h"
#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/png.h"
#include "install/texture_png.h"
#include "render/textures/installed_textures.h"

namespace detip::native::assets {
extern const Loader kLoaderTexture;
}

namespace {

namespace fs = std::filesystem;
namespace install = detip::install;
namespace native = detip::native;
using native::db::dbTexture_s;

constexpr int kSkipped = 77;
constexpr size_t kFailuresShown = 40;
constexpr std::string_view kPackFile = "Beta/packed/debug_pack.bin";
constexpr std::string_view kHashFile = "Beta/packed/debug_hash.bin";
constexpr uint32_t kRecordBytes = 0x1C;  // the guest's dbTexture_s, at the start of the .data

int g_failures = 0;

template <typename... Args>
void Fail(const char* format, Args... args) {
  if (++g_failures <= int(kFailuresShown)) {
    std::printf("  FAIL ");
    std::printf(format, args...);
    std::printf("\n");
  }
}

// The renderer's installed texture table of the install under check; the loader's renderer calls answer from it.
native::render::InstalledTextures g_textures;
uint32_t g_loads = 0, g_releases = 0;

std::optional<std::vector<uint8_t>> ReadFile(const fs::path& path) {
  std::ifstream stream(path, std::ios::binary);
  if (!stream) return std::nullopt;
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(stream)), {});
}

// The pack's caffs by aid (debug_hash.bin: a count, that many 64 bit aids, that many 32 bit offsets, big endian).
std::unordered_map<uint64_t, uint32_t> PackOffsets(const std::vector<uint8_t>& hash) {
  std::unordered_map<uint64_t, uint32_t> offsets;
  if (hash.size() < 4) return offsets;
  const uint32_t count = install::LoadBigU32(hash.data());
  if (hash.size() != 4 + 12 * uint64_t(count)) return offsets;
  for (uint32_t i = 0; i < count; ++i) {
    const uint64_t aid = (uint64_t(install::LoadBigU32(hash.data() + 4 + 8 * i)) << 32) | install::LoadBigU32(hash.data() + 8 + 8 * i);
    offsets[aid] = install::LoadBigU32(hash.data() + 4 + 8 * uint64_t(count) + 4 * i);
  }
  return offsets;
}

// The whole caff at `offset` of the pack.
std::optional<install::Caff> PackCaff(std::ifstream& pack, uint32_t offset, std::vector<uint8_t>& bytes, std::string* why) {
  bytes.assign(install::kCaffHeaderBytes, 0);
  pack.clear();
  pack.seekg(offset);
  if (!pack.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) return std::nullopt;
  const std::optional<install::CaffHeader> header = install::CaffHeader::Parse(bytes);
  if (!header) return std::nullopt;
  bytes.resize(header->BytesThroughLookup());
  if (!pack.read(reinterpret_cast<char*>(bytes.data() + install::kCaffHeaderBytes), std::streamsize(bytes.size() - install::kCaffHeaderBytes))) return std::nullopt;
  const std::optional<install::CaffContents> contents = install::ReadCaffContents(bytes, why);
  if (!contents) return std::nullopt;
  bytes.resize(contents->stored_bytes);
  pack.clear();
  pack.seekg(offset);
  if (!pack.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) return std::nullopt;
  return install::ReadCaff(bytes, why);
}

// The pack's record, as stage 1 reads it.
struct PackRecord {
  uint32_t format, frameHeaders;  // the second word: the offset of the frame headers
  uint16_t width, height;
  uint8_t type, flags, userDefined, maxLOD, framesPerSecond, numFrames, currentFrameLoaded, requiredFrame;
  uint32_t imageDataStart, sizeOfOneFrame;
};

PackRecord ReadRecord(std::span<const uint8_t> data) {
  const uint8_t* p = data.data();
  return {install::LoadBigU32(p), install::LoadBigU32(p + 4), install::LoadBigU16(p + 8), install::LoadBigU16(p + 10), p[12], p[13], p[14], p[15], p[16], p[17], p[18], p[19], install::LoadBigU32(p + 20), install::LoadBigU32(p + 24)};
}

// What the pack's records hold in the fields no csv column gives, counted, to show they are as the loader makes them.
std::map<std::string, std::map<uint32_t, uint32_t>> g_values;

// The PNG copies checked, the textures without one, their bytes, and the pixels compared.
uint32_t g_pngs = 0, g_without_png = 0;
uint64_t g_png_bytes = 0, g_png_pixels = 0;

// The texture's PNG copy against its DDS's top level, decoded; a cube map has none.
bool CheckPng(const native::assets::IndexRow& row, const fs::path& content) {
  const auto path = [&](const std::string& file) { return content / fs::path(std::u8string(file.begin(), file.end())); };
  const std::string png_file = install::TexturePngFile(row.file);
  const std::optional<std::vector<uint8_t>> dds = ReadFile(path(row.file));
  const std::optional<std::vector<uint8_t>> png = ReadFile(path(png_file));
  if (!dds) {
    Fail("%s: its DDS %s cannot be read", row.name.c_str(), row.file.c_str());
    return false;
  }
  std::string why;
  const std::optional<install::PngImage> expected = install::TexturePngImage(*dds, &why);
  if (!expected) {
    ++g_without_png;
    if (png) Fail("%s: it has a PNG copy, but should have none (%s)", row.name.c_str(), why.c_str());
    return !png;
  }
  if (!png) {
    Fail("%s: no PNG copy %s", row.name.c_str(), png_file.c_str());
    return false;
  }
  ++g_pngs;
  g_png_bytes += png->size();
  const std::optional<install::PngImage> image = install::DecodePng(*png, &why);
  if (!image) {
    Fail("%s: its PNG copy does not decode: %s", row.name.c_str(), why.c_str());
    return false;
  }
  if (image->width != expected->width || image->height != expected->height || image->channels != expected->channels) {
    Fail("%s: its PNG copy is %u x %u of %u channels, its DDS's top level %u x %u of %u", row.name.c_str(), image->width, image->height, image->channels, expected->width, expected->height, expected->channels);
    return false;
  }
  const auto differ = std::mismatch(image->pixels.begin(), image->pixels.end(), expected->pixels.begin());
  if (differ.first != image->pixels.end()) {
    const size_t at = size_t(differ.first - image->pixels.begin());
    Fail("%s: its PNG copy differs from the DDS at texel %zu channel %zu (%u, the DDS %u)", row.name.c_str(), at / image->channels, at % image->channels, *differ.first, *differ.second);
    return false;
  }
  g_png_pixels += uint64_t(image->width) * image->height;
  return true;
}

void CheckOne(const native::assets::Index& index, const native::assets::IndexRow& row, const fs::path& content, const install::CaffAsset& asset, bool standalone, uint32_t& identical) {
  if (asset.data.size() < kRecordBytes) {
    Fail("%s: its .data is %zu bytes, less than a dbTexture", row.name.c_str(), asset.data.size());
    return;
  }
  const PackRecord pack = ReadRecord(asset.data);
  g_values[standalone ? "flags (standalone)" : "flags (in models)"][pack.flags]++;
  g_values["userDefined"][pack.userDefined]++;
  g_values["currentFrameLoaded"][pack.currentFrameLoaded]++;
  g_values["requiredFrame"][pack.requiredFrame]++;

  const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
  native::assets::Loaded loaded;
  std::string problem;
  if (!native::assets::kLoaderTexture.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
    Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
    return;
  }
  const dbTexture_s& texture = *static_cast<const dbTexture_s*>(loaded.data);
  bool same = true;
  auto field = [&](const char* name, uint64_t a, uint64_t b) {
    if (a != b) {
      Fail("%s: %s is %llu in the pack, %llu from the loader", row.name.c_str(), name, static_cast<unsigned long long>(a), static_cast<unsigned long long>(b));
      same = false;
    }
  };
  field("format", pack.format, texture.format);
  field("width", pack.width, texture.width);
  field("height", pack.height, texture.height);
  field("type", pack.type, texture.type);
  field("flags", pack.flags, texture.flags);
  field("userDefined", pack.userDefined, texture.userDefined);
  field("maxLOD", pack.maxLOD, texture.maxLOD);
  field("framesPerSecond", pack.framesPerSecond, texture.framesPerSecond);
  field("numFrames", pack.numFrames, texture.numFrames);
  field("currentFrameLoaded", pack.currentFrameLoaded, texture.currentFrameLoaded);
  field("requiredFrame", pack.requiredFrame, texture.requiredFrame);
  field("sizeOfOneFrame", pack.sizeOfOneFrame, texture.sizeOfOneFrame);
  if (texture.imageDataStart != nullptr) {
    Fail("%s: the loader gives CPU texels; they are the renderer's", row.name.c_str());
    same = false;
  }
  if (standalone && loaded.gpuSize != asset.gpu.size()) {
    Fail("%s: the loader counts %u GPU bytes, the pack's .gpu has %zu", row.name.c_str(), loaded.gpuSize, asset.gpu.size());
    same = false;
  }
  const native::render::TextureInfo* info = g_textures.Info(texture.renderTexture);
  if (info == nullptr || g_textures.FindByName(row.name) != texture.renderTexture) {
    Fail("%s: renderTexture %u is not the renderer's texture of it (%s)", row.name.c_str(), texture.renderTexture.value, info ? info->name.c_str() : "none");
    same = false;
  }
  same = CheckPng(row, content) && same;
  if (same) ++identical;
  loaded.release(loaded.data);  // the loader always sets its release, which lets the renderer's texture go
}

}  // namespace

// The renderer's calls the loader makes, over the installed texture table (render_device.h says what they do in game).
namespace detip::native::render {

TextureId renderFindInstalledTexture(Aid aid, std::string_view name) {
  const TextureId byAid = aid != 0 ? g_textures.Find(aid) : TextureId{};
  return byAid ? byAid : g_textures.FindByName(name);
}

void renderLoadInstalledTexture(TextureId texture) {
  if (texture) ++g_loads;
}

void renderReleaseInstalledTexture(TextureId texture) {
  if (texture) ++g_releases;
}

}  // namespace detip::native::render

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: texture_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  const std::optional<std::vector<uint8_t>> hash = ReadFile(game / kHashFile);
  std::ifstream pack(game / kPackFile, std::ios::binary);
  native::assets::Index index;
  std::string why;
  if (!hash || !pack || !index.Load(content, &why) || index.CountOfType("texture") == 0 || !g_textures.Open(content.parent_path())) {
    std::printf("texture_check: skipped (no pack under %s or no textures in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }
  const std::unordered_map<uint64_t, uint32_t> offsets = PackOffsets(*hash);

  // The textures by the caff holding them: a standalone texture's own (asset 0), a model's (asset <n>).
  struct Wanted {
    uint32_t row;
    uint32_t asset;
  };
  std::map<uint64_t, std::vector<Wanted>> byCaff;
  uint32_t textures = 0, standalone = 0, inner = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "texture") continue;
    ++textures;
    if (row.file.empty()) {
      Fail("%s: not installed", row.name.c_str());
      continue;
    }
    const size_t hashMark = row.name.rfind('#');
    if (hashMark == std::string::npos) {
      ++standalone;
      byCaff[row.aid].push_back({i, 0});
      continue;
    }
    ++inner;
    const int32_t owner = index.FindName(std::string_view(row.name).substr(0, hashMark));
    const uint32_t asset = static_cast<uint32_t>(std::stoul(row.name.substr(hashMark + 1)));
    if (owner < 0 || index.Row(static_cast<uint32_t>(owner)).aid == 0) {
      Fail("%s: its owner is not in the index", row.name.c_str());
      continue;
    }
    byCaff[index.Row(static_cast<uint32_t>(owner)).aid].push_back({i, asset});
  }

  uint32_t identical = 0;
  std::vector<uint8_t> bytes;
  for (const auto& [aid, wanted] : byCaff) {
    const auto offset = offsets.find(aid);
    std::optional<install::Caff> caff = offset != offsets.end() ? PackCaff(pack, offset->second, bytes, &why) : std::nullopt;
    for (const Wanted& want : wanted) {
      const native::assets::IndexRow& row = index.Row(want.row);
      if (!caff || want.asset >= caff->assets.size()) {
        Fail("%s: not read from the pack", row.name.c_str());
        continue;
      }
      CheckOne(index, row, content, caff->assets[want.asset], want.asset == 0, identical);
    }
  }

  std::printf("texture: %u textures (%u standalone, %u in models), %u identical in every field stage 1 reads\n", textures, standalone, inner, identical);
  std::printf("  the renderer's texture asked to load %u times and released %u times\n", g_loads, g_releases);
  std::printf("  PNG copies: %u, %.1f MiB, %llu texels the same as their DDS's top level; %u textures (cube maps) without one\n", g_pngs, double(g_png_bytes) / (1024.0 * 1024.0), static_cast<unsigned long long>(g_png_pixels), g_without_png);
  for (const auto& [name, values] : g_values) {
    std::printf("  the pack's %s:", name.c_str());
    for (const auto& [value, count] : values) std::printf(" %u x%u", value, count);
    std::printf("\n");
  }
  if (g_failures > 0) {
    std::printf("texture_check: %d failed\n", g_failures);
    return 1;
  }
  std::printf("texture_check: all match\n");
  return 0;
}
