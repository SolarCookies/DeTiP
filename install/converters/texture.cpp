// The texture converter (docs/native_install.md 2.2): every texture asset of a caff, standalone or a model's own, to one
// DDS, with its row of textures.csv, and beside it a PNG copy for model viewers (texture_png.h; none for a cube map).
// The work is textures.cpp's. A model's private textures are named after the slots that hold them, which only the
// model's data says, so they are planned by asset alone and their files named when the caff is converted (TextureFiles).

#include <algorithm>
#include <format>
#include <map>
#include <unordered_map>

#include "install/converters/converter.h"
#include "install/texture_png.h"

namespace detip::install {

namespace {

constexpr std::string_view kTypes[] = {"texture"};
constexpr std::string_view kModelConverterName = "model";
constexpr char kSlotSeparator = ';';  // slot names hold spaces, dots, dashes, '&' and '#', never ';'

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  for (uint32_t i = 0; i < contents.tags.size(); ++i) {
    if (!IsTextureTag(contents.tags[i])) continue;
    const bool standalone = i == 0 && owner.type == "texture";
    files.push_back({standalone ? StandaloneTextureFile(owner) : std::string(), TextureName(owner, i)});
  }
}

// The PNG copy of a converted texture as its DDS's companion, with its file in the facts; none for a texture without one.
std::vector<CompanionFile> PngCopy(ConvertedTexture& texture) {
  CompanionFile png{TexturePngFile(texture.facts.file), texture.problem.empty() ? TexturePng(texture.dds) : std::vector<uint8_t>()};
  if (png.bytes.empty()) return {};
  texture.facts.png = png.file;
  return {std::move(png)};
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  for (ConvertedTexture& texture : ConvertCaffTextures(work.caff, work.owner)) {
    std::vector<CompanionFile> companions = work.texture_pngs != nullptr ? PngCopy(texture) : std::vector<CompanionFile>();
    files.push_back({texture.facts.file, texture.facts.name, std::move(texture.dds), FactsToJson(texture.facts), std::move(texture.problem), std::move(companions)});
  }
}

std::vector<std::string> Row(const nlohmann::json& facts) {
  return TextureCsvRow(FactsFromJson(facts));
}

// textures.csv's slots column: the names of the slots each texture is used under across every installed model (their
// facts' texture_slots), in the models' order, each name once, separated by ';'.
std::unordered_map<std::string, std::vector<std::string>> SlotsColumn(const std::map<std::string, OutputRecord>& outputs) {
  std::unordered_map<std::string, std::vector<std::string>> names;
  for (const auto& [path, record] : outputs) {
    if (record.converter != kModelConverterName) continue;
    for (const auto& [texture, slots] : ModelFactsFromJson(record.facts).texture_slots) {
      std::vector<std::string>& list = names[texture];
      for (const std::string& slot : slots) {
        if (std::find(list.begin(), list.end(), slot) == list.end()) list.push_back(slot);
      }
    }
  }
  std::unordered_map<std::string, std::vector<std::string>> cells;
  for (const auto& [texture, list] : names) {
    std::string cell;
    for (const std::string& slot : list) cell += (cell.empty() ? "" : std::string(1, kSlotSeparator)) + slot;
    cells[texture] = {std::move(cell)};
  }
  return cells;
}

// How the textures' files are named, how many have a PNG copy and its size, and how many textures' whole mip chain
// matches the dbTexture's frame size (the ones that do not as notes).
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  size_t matches = 0, pngs = 0;
  uint64_t png_bytes = 0;
  std::map<std::string, size_t> named_by, without_png;
  summary.notes_title = "layout differences";
  for (const OutputRecord* record : outputs) {
    const TextureFacts facts = FactsFromJson(record->facts);
    ++named_by[facts.named_by];
    if (facts.png.empty()) ++without_png[facts.type + " " + facts.format];
    for (const CompanionRecord& companion : record->companions) {
      ++pngs;
      png_bytes += companion.size;
    }
    if (facts.layout_bytes == facts.guest_frame_bytes) ++matches;
    else summary.notes.push_back(std::format("{}: the guest layout gives {} bytes a frame, the dbTexture says {}", facts.name, facts.layout_bytes, facts.guest_frame_bytes));
  }
  if (outputs.empty()) return;
  summary.lines.push_back(std::format("Texture names: {} by their asset; of a model's own, {} after their slot, {} of them with a suffix, {} by their number", named_by["asset"], named_by["slot"] + named_by["slot suffixed"], named_by["slot suffixed"], named_by["number"]));
  summary.lines.push_back(std::format("Guest layout: the whole mip chain's size equals the dbTexture's frame size for {} of {} textures", matches, outputs.size()));
  std::string without;
  for (const auto& [kind, count] : without_png) without += std::format("{}{} {}", without.empty() ? "" : ", ", count, kind);
  summary.lines.push_back(std::format("PNG copies: {} files, {:.1f} MiB; without one: {}", pngs, double(png_bytes) / (1024.0 * 1024.0), without.empty() ? "none" : without));
}

}  // namespace

extern const Converter kTextureConverter;
const Converter kTextureConverter{
    .name = "texture",
    .option = "textures",
    .version = kTextureConverterVersion,
    .types = kTypes,
    .inner_type = "texture",
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"textures.csv", TextureCsvColumns, Row, SlotsColumn},
    .summarise = Summarise,
};

}  // namespace detip::install
