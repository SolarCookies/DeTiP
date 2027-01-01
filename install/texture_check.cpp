#include "install/texture_check.h"

#include <cstring>
#include <format>
#include <fstream>

#include "install/dds.h"
#include "install/xenos_texture.h"

namespace detip::install {

namespace {

std::vector<uint8_t> ReadFile(const std::filesystem::path& file) {
  std::ifstream stream(file, std::ios::binary);
  return std::vector<uint8_t>(std::istreambuf_iterator<char>(stream), {});
}

void CheckOne(const CaffAsset& asset, const TextureOwner& owner, uint32_t index, const std::string& installed_file, const std::filesystem::path& content, TextureCheckReport& report) {
  const std::string name = TextureName(owner, index);
  std::string why;
  const std::optional<DbTexture> texture = DbTexture::Parse(asset.data, &why);
  const std::optional<uint32_t> word = texture ? FormatWord(texture->format_index) : std::nullopt;
  if (!word) {
    report.problems.push_back(name + ": not a texture this converts");
    return;
  }
  ++report.textures;

  // The game's side: the fetch its init makes, laid out and converted as the texture cache does it.
  const xenos::TextureFetch fetch = FetchOf(*texture, *word);
  const xenos::LevelConversion conversion(fetch);
  const xenos::BaseLevel base = xenos::BaseLayout(fetch, conversion.layout);
  xenos::ConvertedLevel level;
  if (!xenos::PlanLevel(fetch, conversion, base, fetch.width, fetch.height, 1, 1, &level)) {
    report.problems.push_back(name + ": the game's conversion has no host form for it");
    return;
  }

  const std::vector<uint8_t> file = ReadFile(content / std::filesystem::path(std::u8string(installed_file.begin(), installed_file.end())));
  const std::optional<DdsDescription> description = ReadDdsHeader(file);
  if (!description) {
    report.problems.push_back(name + ": its DDS is missing or unreadable");
    return;
  }
  const DdsLayout dds(*description);
  if (file.size() != dds.FileBytes()) {
    report.problems.push_back(std::format("{}: its DDS is {} bytes, its header says {}", name, file.size(), dds.FileBytes()));
    return;
  }

  const bool array = texture->type == TextureType::kArray;
  const bool cube = texture->type == TextureType::kCube;
  std::vector<uint8_t> converted(level.bytes());
  for (uint32_t frame = 0; frame < texture->StoredFrames(); ++frame) {
    const uint64_t start = uint64_t(texture->texels) + uint64_t(frame) * texture->frame_bytes;
    if (start + base.bytes > asset.gpu.size()) {
      report.problems.push_back(name + ": the game's layout reads past its .gpu section");
      return;
    }
    xenos::ConvertLevelRows(fetch, conversion, base, level, asset.gpu.data() + start, converted.data(), 0, xenos::LevelRows(base));
    // The game's base layout has one layer for a 2D fetch, so of an array it converts the first slice only.
    for (uint32_t layer = 0; layer < base.layers; ++layer) {
      const uint32_t element = array ? layer : frame;
      const uint32_t face = cube ? layer : 0;
      const uint8_t* installed = file.data() + dds.Offset(element, face, 0);
      const uint32_t row_bytes = dds.RowBytes(0);
      bool same = true;
      for (uint32_t row = 0; row < dds.Rows(0) && same; ++row) {
        same = std::memcmp(installed + uint64_t(row) * row_bytes, converted.data() + layer * level.layer_pitch + uint64_t(row) * level.row_pitch, row_bytes) == 0;
      }
      ++report.images;
      report.bytes += uint64_t(row_bytes) * dds.Rows(0);
      if (same) {
        ++report.matched;
      } else {
        report.problems.push_back(std::format("{}: frame {} layer {} differs from the game's conversion", name, frame, layer));
      }
    }
  }
}

}  // namespace

void TextureCheckReport::Add(const TextureCheckReport& other) {
  textures += other.textures;
  images += other.images;
  matched += other.matched;
  bytes += other.bytes;
  problems.insert(problems.end(), other.problems.begin(), other.problems.end());
}

TextureCheckReport CheckCaffTextures(const Caff& caff, const TextureOwner& owner, const std::filesystem::path& content) {
  TextureCheckReport report;
  // Each texture's DDS where the texture converter names it (a model's own after their slots).
  for (const auto& [index, file] : CaffTextureFiles(caff, owner)) CheckOne(caff.assets[index], owner, index, file.file, content, report);
  return report;
}

}  // namespace detip::install
