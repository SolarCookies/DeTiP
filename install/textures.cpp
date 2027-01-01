#include "install/textures.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <format>
#include <set>

#include "install/models.h"

namespace detip::install {

namespace {

using xenos::ConvertedLevel;
using xenos::LevelConversion;

// Channels of the DDS format by the stored component they read, for the 8_8_8_8 formats stored B, G, R, A.
constexpr uint32_t kBgraChannel[4] = {2, 1, 0, 3};

DxgiFormat DxgiOf(xenos::HostFormat format) {
  using F = xenos::HostFormat;
  switch (format) {
    case F::kR8_UNORM: return DxgiFormat::kR8_UNORM;
    case F::kR8_SNORM: return DxgiFormat::kR8_SNORM;
    case F::kRG8_UNORM: return DxgiFormat::kR8G8_UNORM;
    case F::kRG8_SNORM: return DxgiFormat::kR8G8_SNORM;
    case F::kRGBA8_UNORM: return DxgiFormat::kR8G8B8A8_UNORM;
    case F::kRGBA8_SNORM: return DxgiFormat::kR8G8B8A8_SNORM;
    case F::kR16_UNORM: return DxgiFormat::kR16_UNORM;
    case F::kRG16_UNORM: return DxgiFormat::kR16G16_UNORM;
    case F::kRGBA16_UNORM: return DxgiFormat::kR16G16B16A16_UNORM;
    case F::kR16_FLOAT: return DxgiFormat::kR16_FLOAT;
    case F::kRG16_FLOAT: return DxgiFormat::kR16G16_FLOAT;
    case F::kRGBA16_FLOAT: return DxgiFormat::kR16G16B16A16_FLOAT;
    case F::kR32_FLOAT: return DxgiFormat::kR32_FLOAT;
    case F::kRG32_FLOAT: return DxgiFormat::kR32G32_FLOAT;
    case F::kRGB32_FLOAT: return DxgiFormat::kR32G32B32_FLOAT;
    case F::kRGBA32_FLOAT: return DxgiFormat::kR32G32B32A32_FLOAT;
    case F::kBC1_UNORM: return DxgiFormat::kBC1_UNORM;
    case F::kBC2_UNORM: return DxgiFormat::kBC2_UNORM;
    case F::kBC3_UNORM: return DxgiFormat::kBC3_UNORM;
    case F::kBC4_UNORM: return DxgiFormat::kBC4_UNORM;
    case F::kBC4_SNORM: return DxgiFormat::kBC4_SNORM;
    case F::kBC5_UNORM: return DxgiFormat::kBC5_UNORM;
    case F::kBC5_SNORM: return DxgiFormat::kBC5_SNORM;
    default: return DxgiFormat::kUnknown;
  }
}

uint32_t SwizzleComponent(uint32_t swizzle, uint32_t channel) { return (swizzle >> (3 * channel)) & 7; }

// The fetch's swizzle in the DDS format's own channels: a letter for a channel read, 0 or 1 for a constant.
std::string SwizzleText(uint32_t swizzle, bool bgra) {
  std::string text;
  for (uint32_t channel = 0; channel < 4; ++channel) {
    const uint32_t component = SwizzleComponent(swizzle, channel);
    if (component < 4) text += "rgba"[bgra ? kBgraChannel[component] : component];
    else if (component == 4) text += '0';
    else if (component == 5) text += '1';
    else text += '?';
  }
  return text;
}

std::string_view TypeText(TextureType type) {
  switch (type) {
    case TextureType::kCube: return "cube";
    case TextureType::kArray: return "array";
    case TextureType::k2D: break;
  }
  return "2d";
}

// A slot name made safe as a file name on every system the game runs on: the characters Windows refuses and control
// characters become '_', trailing dots and spaces go, and a device name (CON, NUL, COM1...) gets a '_' after it.
std::string FileStem(std::string_view name) {
  std::string stem;
  for (const char c : name) stem += (static_cast<unsigned char>(c) < 0x20 || std::strchr("<>:\"/\\|?*", c) != nullptr) ? '_' : c;
  while (!stem.empty() && (stem.back() == '.' || stem.back() == ' ')) stem.pop_back();
  std::string upper = stem.substr(0, stem.find('.'));
  std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return char(std::toupper(c)); });
  const bool device = upper == "CON" || upper == "PRN" || upper == "AUX" || upper == "NUL" || ((upper.starts_with("COM") || upper.starts_with("LPT")) && upper.size() == 4 && upper[3] >= '1' && upper[3] <= '9');
  if (device) stem += '_';
  return stem;
}

std::string Lower(std::string_view text) {
  std::string lower(text);
  std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return lower;
}

ConvertedTexture ConvertOne(const CaffAsset& asset, const TextureOwner& owner, uint32_t index, const TextureFileName& file) {
  ConvertedTexture out;
  TextureFacts& facts = out.facts;
  facts.name = TextureName(owner, index);
  facts.aid = index == 0 ? owner.aid : std::string();
  facts.owner = index == 0 ? std::string() : owner.name;
  facts.file = file.file;
  facts.named_by = file.named_by;
  facts.timestamp = asset.tag.timestamp;
  facts.version = asset.tag.version;

  std::string why;
  const std::optional<DbTexture> texture = DbTexture::Parse(asset.data, &why);
  if (!texture) {
    out.problem = why;
    return out;
  }
  const std::optional<uint32_t> word = FormatWord(texture->format_index);
  if (!word) {
    out.problem = std::format("its format index {} is not in the format table", texture->format_index);
    return out;
  }
  const xenos::TextureFetch fetch = FetchOf(*texture, *word);
  const LevelConversion conversion(fetch);
  const DdsFormatChoice choice = ChooseDdsFormat(fetch);
  if (conversion.layout.block_bytes == 0 || choice.format == DxgiFormat::kUnknown) {
    out.problem = std::format("its Xenos format {} has no DDS form", fetch.format);
    return out;
  }
  const GuestChain chain = LayOutChain(fetch, conversion.layout, texture->levels);

  facts.width = texture->width;
  facts.height = texture->height;
  facts.levels = texture->levels;
  facts.type = std::string(TypeText(texture->type));
  facts.frames = texture->frames;
  facts.fps = texture->fps;
  facts.format_index = texture->format_index;
  facts.format_word = *word;
  facts.swizzle = SwizzleText(fetch.swizzle, choice.bgra);
  facts.guest_frame_bytes = texture->frame_bytes;
  facts.flags = texture->flags;
  facts.layout_bytes = chain.bytes;
  facts.format = std::string(DxgiName(choice.format));

  const uint32_t stored_frames = texture->StoredFrames();
  const uint64_t needed = uint64_t(texture->texels) + uint64_t(stored_frames - 1) * texture->frame_bytes + chain.bytes;
  if (needed > asset.gpu.size()) {
    out.problem = std::format("its texels need {} bytes of its .gpu section, which holds {}", needed, asset.gpu.size());
    return out;
  }

  const bool cube = texture->type == TextureType::kCube;
  const bool array = texture->type == TextureType::kArray;
  const DdsLayout dds({choice.format, texture->width, texture->height, texture->levels, array ? texture->frames : stored_frames, cube});
  facts.header = dds.Dx10() ? "dx10" : "legacy";
  out.dds.assign(dds.FileBytes(), 0);
  const std::vector<uint8_t> header = dds.Header();
  std::memcpy(out.dds.data(), header.data(), header.size());

  std::vector<uint8_t> converted;
  for (uint32_t frame = 0; frame < stored_frames; ++frame) {
    for (uint32_t l = 0; l < texture->levels; ++l) {
      const GuestLevel& guest = chain.levels[l];
      ConvertedLevel level;
      if (!xenos::PlanLevel(fetch, conversion, guest.guest, guest.width, guest.height, 1, 1, &level)) {
        out.problem = "its format has no host form";
        return out;
      }
      converted.assign(level.bytes(), 0);
      const uint8_t* src = asset.gpu.data() + texture->texels + uint64_t(frame) * texture->frame_bytes + guest.storage_offset;
      xenos::ConvertLevelRows(fetch, conversion, guest.guest, level, src, converted.data(), 0, xenos::LevelRows(guest.guest));
      // Each layer of the level to its place in the DDS, cropped to the DDS level's rows (a decoded DXT3A level is
      // converted in whole 4 x 4 blocks).
      const uint32_t row_bytes = dds.RowBytes(l);
      const uint32_t rows = dds.Rows(l);
      for (uint32_t layer = 0; layer < guest.guest.layers; ++layer) {
        const uint32_t element = array ? layer : frame;
        const uint32_t face = cube ? layer : 0;
        uint8_t* dst = out.dds.data() + dds.Offset(element, face, l);
        for (uint32_t row = 0; row < rows; ++row) {
          std::memcpy(dst + uint64_t(row) * row_bytes, converted.data() + layer * level.layer_pitch + uint64_t(row) * level.row_pitch, row_bytes);
        }
      }
    }
  }
  return out;
}

}  // namespace

DdsFormatChoice ChooseDdsFormat(const xenos::TextureFetch& fetch) {
  const LevelConversion conversion(fetch);
  ConvertedLevel level;
  xenos::BaseLevel guest;
  guest.blocks_w = 1;
  guest.blocks_h = 1;
  if (!xenos::PlanLevel(fetch, conversion, guest, 1, 1, 1, 1, &level)) return {};
  DdsFormatChoice choice{DxgiOf(level.format), false};
  // The 8_8_8_8 formats keep the stored byte order; where the game's swizzle reads red from the third byte and blue
  // from the first, the bytes are B, G, R, A and the DDS says so.
  if (choice.format == DxgiFormat::kR8G8B8A8_UNORM && !conversion.layout.expand_to_rgba8 && SwizzleComponent(fetch.swizzle, 0) == 2 && SwizzleComponent(fetch.swizzle, 1) == 1 && SwizzleComponent(fetch.swizzle, 2) == 0) {
    choice = {DxgiFormat::kB8G8R8A8_UNORM, true};
  }
  return choice;
}

bool IsTextureTag(const CaffTag& tag) { return tag.name.starts_with("aid_texture_"); }

std::string TextureName(const TextureOwner& owner, uint32_t index) { return index == 0 ? owner.name : std::format("{}#{}", owner.name, index); }

std::string StandaloneTextureFile(const TextureOwner& owner) { return "texture/" + owner.name + ".dds"; }

std::map<uint32_t, TextureFileName> TextureFiles(const Caff& caff, const TextureOwner& owner, std::span<const TextureSlot> slots) {
  std::map<uint32_t, TextureFileName> files;
  const auto is_texture = [&](uint32_t index) { return index < caff.assets.size() && IsTextureTag(caff.assets[index].tag); };
  if (owner.type == "texture" && is_texture(0)) files[0] = {StandaloneTextureFile(owner), "asset"};

  // The names taken in the model's folder, lower case: a name is claimed whole, or with the first free suffix.
  const std::string folder = owner.type + "/" + owner.name + "/";
  std::set<std::string> taken;
  const auto claim = [&](const std::string& stem) {
    std::string name = stem;
    for (uint32_t suffix = 2; taken.contains(Lower(name)); ++suffix) name = std::format("{}_{}", stem, suffix);
    taken.insert(Lower(name));
    return name;
  };
  // Each private texture by the first slot that holds it and has a name, in slot order.
  for (const TextureSlot& slot : slots) {
    if (!slot.inner || !is_texture(*slot.inner) || files.contains(*slot.inner)) continue;
    const std::string stem = FileStem(slot.name);
    if (stem.empty()) continue;
    const std::string name = claim(stem);
    files[*slot.inner] = {folder + name + ".dds", name == stem ? "slot" : "slot suffixed"};
  }
  // The rest keep their index in the caff.
  for (uint32_t i = 0; i < caff.assets.size(); ++i) {
    if (is_texture(i) && !files.contains(i)) files[i] = {folder + claim(std::to_string(i)) + ".dds", "number"};
  }
  return files;
}

std::map<uint32_t, TextureFileName> CaffTextureFiles(const Caff& caff, const TextureOwner& owner) {
  return TextureFiles(caff, owner, ReadModelTextureSlots(caff, owner));
}

std::vector<ConvertedTexture> ConvertCaffTextures(const Caff& caff, const TextureOwner& owner) {
  std::vector<ConvertedTexture> textures;
  for (const auto& [index, file] : CaffTextureFiles(caff, owner)) textures.push_back(ConvertOne(caff.assets[index], owner, index, file));
  return textures;
}

// The last column, slots, is not the texture's own fact: textures.csv draws it from the models' texture slots
// (converters/texture.cpp), so TextureCsvRow leaves it out.
std::vector<std::string> TextureCsvColumns() {
  return {"name", "aid", "owner", "file", "format", "header", "width", "height", "levels", "type", "frames", "fps", "format_index", "format_word", "swizzle", "guest_frame_bytes", "flags", "slots"};
}

std::vector<std::string> TextureCsvRow(const TextureFacts& f) {
  return {f.name, f.aid, f.owner, f.file, f.format, f.header, std::to_string(f.width), std::to_string(f.height), std::to_string(f.levels), f.type, std::to_string(f.frames), std::to_string(f.fps), std::to_string(f.format_index), std::format("{:08X}", f.format_word), f.swizzle, std::to_string(f.guest_frame_bytes), std::to_string(f.flags)};
}

nlohmann::json FactsToJson(const TextureFacts& f) {
  return {
      {"name", f.name}, {"aid", f.aid}, {"owner", f.owner}, {"file", f.file}, {"png", f.png}, {"named_by", f.named_by}, {"format", f.format}, {"header", f.header},
      {"width", f.width}, {"height", f.height}, {"levels", f.levels}, {"type", f.type}, {"frames", f.frames}, {"fps", f.fps},
      {"format_index", f.format_index}, {"format_word", f.format_word}, {"swizzle", f.swizzle},
      {"guest_frame_bytes", f.guest_frame_bytes}, {"flags", f.flags}, {"layout_bytes", f.layout_bytes}, {"timestamp", f.timestamp}, {"version", f.version},
  };
}

TextureFacts FactsFromJson(const nlohmann::json& j) {
  TextureFacts f;
  f.name = j.value("name", "");
  f.aid = j.value("aid", "");
  f.owner = j.value("owner", "");
  f.file = j.value("file", "");
  f.png = j.value("png", "");
  f.named_by = j.value("named_by", "");
  f.format = j.value("format", "");
  f.header = j.value("header", "");
  f.width = j.value("width", 0u);
  f.height = j.value("height", 0u);
  f.levels = j.value("levels", 0u);
  f.type = j.value("type", "");
  f.frames = j.value("frames", 0u);
  f.fps = j.value("fps", 0u);
  f.format_index = j.value("format_index", 0u);
  f.format_word = j.value("format_word", 0u);
  f.swizzle = j.value("swizzle", "");
  f.guest_frame_bytes = j.value("guest_frame_bytes", 0u);
  f.flags = j.value("flags", 0u);
  f.layout_bytes = j.value("layout_bytes", uint64_t(0));
  f.timestamp = j.value("timestamp", 0u);
  f.version = j.value("version", "");
  return f;
}

}  // namespace detip::install
