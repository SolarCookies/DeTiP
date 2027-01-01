// The texture loader: a texture asset, installed as a DDS (texture/<name>.dds, a model's own ones
// model/<model>/<slot name>.dds) with its row of content/textures.csv by the installer's texture converter
// (install/converters/texture.cpp, docs/native_install.md 2.2), given to the game as the record db::dbTexture_s
// (game/db/db_types.h), which the game binds and draws (game/db/db_texture.cpp).
//
// * The record's fields come from the texture's row of textures.csv, found by the texture's name, each from the column
//   of its name (db_types.h names it at the field): format_index, width, height, type ("2d", "cube" or "array"),
//   levels (maxLOD), fps, frames, flags and guest_frame_bytes (sizeOfOneFrame). The table is read once per install;
//   a file lacking a column is refused naming every one it lacks, and a cell that is not what its field holds is
//   refused naming its row and column. The frame bookkeeping starts cleared; the init (dbTextureInitTexture) sets it.
// * The frames. The texels are the renderer's texture of the DDS, each frame (or array slice) a slice of it behind one
//   id: renderTexture holds that id, found by the texture's aid (by its name for a model's own textures, which have no
//   aid), and its upload is asked for now, so it is on the GPU before the first draw (docs/native_renderer.md decision
//   7.13). Before the render device runs there is no renderer to ask, and the texture loads without one.
// * Sizes. The CPU size is the native record's; the GPU size is the console's .gpu block (frames times the bytes of
//   one; for the array texture its one stored frame, which holds every slice), which is what the asset system counts.
//   Closing the asset lets the renderer's texture go.
// * A texture made for a mod (assets/asset_made.h) has no row: its DDS says the same.

#include <cctype>
#include <cstring>
#include <filesystem>
#include <format>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

#include "assets/asset_csv.h"
#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "core/native_alloc.h"
#include "game/db/db_types.h"
#include "game/render/render_device.h"

namespace detip::native::assets {

namespace {

using db::dbTexture_s;

// What a texture's row of textures.csv gives the record, by the column of each field's name.
struct TextureRow {
  uint32_t format = 0;          // format_index
  uint16_t width = 0;           // width
  uint16_t height = 0;          // height
  uint8_t type = 0;             // type: db::kTextureType2D, kTextureTypeCube or kTextureTypeArray
  uint8_t levels = 0;           // levels: maxLOD
  uint8_t framesPerSecond = 0;  // fps
  uint8_t frames = 0;           // frames: one at least
  uint8_t flags = 0;            // flags
  uint32_t frameBytes = 0;      // guest_frame_bytes: sizeOfOneFrame
};

// textures.csv of one install, by lower case texture name.
struct TextureTable {
  bool read = false;
  std::string problem;  // why it could not be read
  std::unordered_map<std::string, TextureRow> rows;
};

std::string Lowered(std::string_view text) {
  std::string lowered(text);
  for (char& c : lowered) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return lowered;
}

// The type column's text as the record's type; false for another text.
bool TypeOf(std::string_view text, uint8_t* type) {
  if (text == "2d") {
    *type = db::kTextureType2D;
  } else if (text == "cube") {
    *type = db::kTextureTypeCube;
  } else if (text == "array") {
    *type = db::kTextureTypeArray;
  } else {
    return false;
  }
  return true;
}

// Reads textures.csv into a table, its columns by name; false with table.problem set when it is missing, lacks a
// column or has a cell its field cannot hold.
bool ReadTable(const std::filesystem::path& file, TextureTable& table) {
  CsvTable csv;
  if (!csv.Load(file, &table.problem)) {
    return false;
  }
  records::Sheet sheet(csv, file, "the texture record");
  const int32_t name = sheet.Need("name");
  const int32_t format = sheet.Need("format_index");
  const int32_t width = sheet.Need("width");
  const int32_t height = sheet.Need("height");
  const int32_t type = sheet.Need("type");
  const int32_t levels = sheet.Need("levels");
  const int32_t fps = sheet.Need("fps");
  const int32_t frames = sheet.Need("frames");
  const int32_t frameBytes = sheet.Need("guest_frame_bytes");
  const int32_t flags = sheet.Need("flags");
  if (!sheet.Complete(&table.problem)) {
    return false;
  }
  for (size_t r = 0; r < sheet.Rows(); ++r) {
    TextureRow row;
    row.format = sheet.Unsigned(r, format);
    row.width = sheet.Half(r, width);
    row.height = sheet.Half(r, height);
    row.levels = sheet.Byte(r, levels);
    row.framesPerSecond = sheet.Byte(r, fps);
    row.frames = sheet.Byte(r, frames);
    row.flags = sheet.Byte(r, flags);
    row.frameBytes = sheet.Unsigned(r, frameBytes);
    if (!TypeOf(sheet.Text(r, type), &row.type)) {
      sheet.Refuse(std::format("row {} ({}): the type \"{}\" is not 2d, cube or array", r + 1, sheet.Text(r, name), sheet.Text(r, type)));
    }
    if (row.frames == 0) {
      sheet.Refuse(std::format("row {} ({}): a texture has one frame at least", r + 1, sheet.Text(r, name)));
    }
    table.rows.emplace(Lowered(sheet.Text(r, name)), row);
  }
  table.read = sheet.Clean(&table.problem);
  return table.read;
}

// The table of the install a request is in, read at its first texture and kept. Loads may run on any thread.
const TextureTable& TableFor(const std::filesystem::path& content) {
  static std::mutex mutex;
  static std::map<std::filesystem::path, TextureTable> tables;
  std::lock_guard lock(mutex);
  auto [it, made] = tables.try_emplace(content);
  if (made) {
    ReadTable(content / "textures.csv", it->second);
  }
  return it->second;
}

// The content root a request's file is under: its file less the index row's path ('/' separated).
std::filesystem::path ContentRootOf(const LoadRequest& request) {
  std::filesystem::path root = request.file;
  for (size_t at = 0; at != std::string::npos; at = request.row.file.find('/', at + 1)) {
    root = root.parent_path();
  }
  return root;
}

// Frees the record and lets the renderer's texture go.
void Release(void* data) {
  const auto* texture = static_cast<const dbTexture_s*>(data);
  render::renderReleaseInstalledTexture(texture->renderTexture);
  Free(data);
}

// What a made texture's DDS says of itself (assets/asset_made.cpp): one frame of B8G8R8A8 texels.
bool ReadMade(const LoadRequest& request, TextureRow& row, std::string* problem) {
  constexpr uint32_t kFormatA8R8G8B8 = 4;  // the entry of dbTextureFormatLookupTable (game/db/db_texture.cpp)
  constexpr size_t kHeaderBytes = 128;
  const ContentBytes file = request.Read(problem);
  if (file.Size() < kHeaderBytes) {
    return false;
  }
  const auto word = [&file](size_t index) {
    uint32_t value = 0;
    std::memcpy(&value, file.Bytes().data() + index * sizeof(value), sizeof(value));
    return value;
  };
  row.format = kFormatA8R8G8B8;
  row.height = static_cast<uint16_t>(word(3));
  row.width = static_cast<uint16_t>(word(4));
  row.type = db::kTextureType2D;
  row.levels = static_cast<uint8_t>(word(7));
  row.frames = 1;
  row.frameBytes = static_cast<uint32_t>(file.Size() - kHeaderBytes);
  return true;
}

// What textures.csv says of an installed texture.
bool ReadInstalled(const LoadRequest& request, TextureRow& row, std::string* problem) {
  const TextureTable& table = TableFor(ContentRootOf(request));
  if (!table.read) {
    *problem = table.problem;
    return false;
  }
  const auto found = table.rows.find(Lowered(request.row.SourceName()));
  if (found == table.rows.end()) {
    *problem = "textures.csv has no row for it";
    return false;
  }
  row = found->second;
  return true;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  TextureRow row;
  if (!(request.row.made ? ReadMade(request, row, problem) : ReadInstalled(request, row, problem))) {
    return false;
  }

  auto* const texture = static_cast<dbTexture_s*>(AllocateCleared(sizeof(dbTexture_s)));
  if (texture == nullptr) {
    *problem = "out of memory";
    return false;
  }
  texture->format = row.format;
  texture->renderTexture = render::renderFindInstalledTexture(request.row.aid, request.row.SourceName());
  texture->width = row.width;
  texture->height = row.height;
  texture->type = row.type;
  texture->flags = row.flags;
  texture->maxLOD = row.levels;
  texture->framesPerSecond = row.framesPerSecond;
  texture->numFrames = row.frames;
  texture->sizeOfOneFrame = row.frameBytes;
  render::renderLoadInstalledTexture(texture->renderTexture);

  out.kind = kKindTexture;
  out.data = texture;
  out.dataSize = sizeof(dbTexture_s);
  const uint32_t storedFrames = row.type == db::kTextureTypeArray ? 1 : row.frames;
  out.gpuSize = row.frameBytes * storedFrames;
  out.release = Release;
  return true;
}

}  // namespace

extern const Loader kLoaderTexture;
const Loader kLoaderTexture{
    .type = "texture",
    .load = Load,
};

}  // namespace detip::native::assets
