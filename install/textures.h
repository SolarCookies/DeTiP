#pragma once

// Textures to DDS (docs/native_install.md 2.2). Each texture asset of a caff, standalone or a model's own, becomes one
// DDS: every level of every face and frame untiled and byte swapped as the game's texture cache does it
// (xenos/texture_untile.h), block compressed data kept as the game's own blocks. What DDS has no place for goes in
// the texture's row of textures.csv.
//
// A standalone texture is named by its asset: texture/<name>.dds. A model's private textures have no names of their
// own, so each is named after the first texture slot of the model's scene graph that holds it:
// model/<model>/<slot name>.dds (TextureFiles below).

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "install/caff.h"
#include "install/dds.h"
#include "install/xenos_texture.h"

namespace detip::install {

// 2: a model's private textures named after their slots (model/<model>/<slot name>.dds), not numbered.
// 3: the dbTexture's flags byte in textures.csv (`flags`), which the texture loader gives the game.
// 4: a small linear texture's base level read from the start of its storage (the weather's hourly colour tables, and two
//    more, were read from the mip tail and installed black).
// 5: a tiled texture of one level read from the start of its storage too, not from the mip tail's place.
// 6: a PNG copy of each texture beside its DDS, for model viewers (texture_png.h): its record's companion, and `png` in
//    its facts.
inline constexpr uint32_t kTextureConverterVersion = 6;

// The facts of one texture, its row of textures.csv.
struct TextureFacts {
  std::string name;          // the asset's name, or "<owner>#<index>" for a model's own texture
  std::string aid;           // 16 hex digits; empty for a texture inside another asset's caff
  std::string owner;         // the asset whose caff holds it, empty for a standalone texture
  std::string file;          // the DDS, from the content folder
  std::string png;           // its PNG copy beside it, from the content folder; empty for a texture without one
  std::string named_by;      // how its file is named: "asset", "slot", "slot suffixed" or "number" (TextureFiles)
  std::string format;        // the DXGI format
  std::string header;        // "legacy" or "dx10"
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t levels = 0;
  std::string type;          // "2d", "cube" or "array"
  uint32_t frames = 0;
  uint32_t fps = 0;
  uint32_t format_index = 0;
  uint32_t format_word = 0;
  std::string swizzle;       // what each channel the game samples reads, in the DDS format's own channels ("rgba", "rg11")
  uint32_t guest_frame_bytes = 0;
  uint32_t flags = 0;        // the dbTexture's flags byte (+0x0D)
  uint64_t layout_bytes = 0; // the bytes LayOutChain gives a frame, which should be guest_frame_bytes
  uint32_t timestamp = 0;    // the asset's tag, for index.csv
  std::string version;
};

std::vector<std::string> TextureCsvColumns();
std::vector<std::string> TextureCsvRow(const TextureFacts& facts);

// The facts as the manifest keeps them, so a resumed install writes textures.csv without converting again.
nlohmann::json FactsToJson(const TextureFacts& facts);
TextureFacts FactsFromJson(const nlohmann::json& json);

// One texture converted: its facts and its DDS file's bytes, or why it couldn't be.
struct ConvertedTexture {
  TextureFacts facts;
  std::vector<uint8_t> dds;
  std::string problem;
};

// What the caff is: its first asset's name and type, and that asset's aid.
struct TextureOwner {
  std::string name;
  std::string type;
  std::string aid;
};

// Whether an asset's tag names a texture.
bool IsTextureTag(const CaffTag& tag);
// A texture asset's name: the owner's for the caff's first asset, else "<owner>#<index>" (its index in the caff).
std::string TextureName(const TextureOwner& owner, uint32_t index);
// Where a standalone texture goes, from the content folder: texture/<name>.dds. Known from the lookup table alone; a
// model's private textures are named from its data (TextureFiles).
std::string StandaloneTextureFile(const TextureOwner& owner);

// One texture slot of a model's scene graph (dbScenegraph_s, read by ReadModelTextureSlots in models.h): the name the
// model gives it and the texture it holds, a texture asset of the model's own caff or a shared texture by name.
struct TextureSlot {
  std::string name;              // the slot's name ("bat_tex_sm", "white_velvet", "BasicPaper.0"); may be empty
  std::optional<uint32_t> inner; // the caff's asset index of a private texture
  std::string shared;            // a shared texture's asset name ("aid_texture_pinata_shared_0751e880")
};

// The installed file of a caff's texture asset and how it was named.
struct TextureFileName {
  std::string file;      // from the content folder
  std::string named_by;  // "asset", "slot", "slot suffixed" or "number"
};

// The installed files of every texture asset of a caff, by its index in the caff. The caff's own texture (a standalone
// texture's caff) is texture/<name>.dds. A model's private textures go in a folder of the model's,
// <owner type>/<owner>/: each named after the first of `slots` (the model's texture slots, in slot order) that holds it,
// made safe as a file name; a second texture under a name already taken (compared as Windows compares names, case
// ignored) gets a numeric suffix, <slot name>_2; a texture no slot names keeps its index in the caff, <index>.dds.
std::map<uint32_t, TextureFileName> TextureFiles(const Caff& caff, const TextureOwner& owner, std::span<const TextureSlot> slots);
// The same with the slots read from the caff's model (none when the caff holds no model).
std::map<uint32_t, TextureFileName> CaffTextureFiles(const Caff& caff, const TextureOwner& owner);

// Converts every texture asset of `caff`.
std::vector<ConvertedTexture> ConvertCaffTextures(const Caff& caff, const TextureOwner& owner);

// The DDS format a fetch's texels convert to, given the shared conversion's host format, and whether its channels are
// the stored bytes in B, G, R, A order (the 8_8_8_8 formats once swapped).
struct DdsFormatChoice {
  DxgiFormat format = DxgiFormat::kUnknown;
  bool bgra = false;
};
DdsFormatChoice ChooseDdsFormat(const xenos::TextureFetch& fetch);

}  // namespace detip::install
