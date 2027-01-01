// The xenontv loader: a save thumbnail (aid_xenontv_pinata_<name>), installed as content/xenontv/<name>.json and its
// image content/xenontv/<name>.png by the installer's xenontv converter (install/converters/xenontv.cpp,
// docs/native_install.md 10.4), given to the game as the native record support::supportPinataSaveGameThumbnail_s
// (game/support/support_core_types.h): the image's width and height and its PNG file's bytes, which the save code
// hands the save content as its thumbnail (supportPinataSaveGameLoadThumbnail). The PNG is the form a save's thumbnail
// takes, so it is kept as it is, not decoded.
//
// The json's fields: "width", "height" and "image" (the PNG file, from the json's folder). Refused, naming it: a
// missing field, an image that is not installed, not a PNG file or not of the size the json gives.

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/support/support_core_types.h"

namespace detip::native::assets {

namespace {

using support::supportPinataSaveGameThumbnail_s;

constexpr uint8_t kPngSignature[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
constexpr size_t kIhdrWidth = 16, kIhdrHeight = 20;  // the IHDR chunk's width and height, big endian

uint32_t BigU32(const std::vector<uint8_t>& bytes, size_t at) {
  return (uint32_t(bytes[at]) << 24) | (uint32_t(bytes[at + 1]) << 16) | (uint32_t(bytes[at + 2]) << 8) | bytes[at + 3];
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  supportPinataSaveGameThumbnail_s thumbnail;
  fields.Begin(document, "the thumbnail");
  fields.Read("width", thumbnail.width);
  fields.Read("height", thumbnail.height);
  const std::string image = fields.Text("image");
  if (!image.empty()) {
    const std::filesystem::path file = request.file.parent_path() / std::filesystem::path(std::u8string(image.begin(), image.end()));
    std::string why;
    const ContentBytes png = ContentRead(file, &why);
    thumbnail.png.assign(png.Bytes().begin(), png.Bytes().end());
    if (!png) {
      fields.Refuse(std::format("its image {} is not installed", image));
    } else if (thumbnail.png.size() < kIhdrHeight + 4 || !std::equal(std::begin(kPngSignature), std::end(kPngSignature), thumbnail.png.begin())) {
      fields.Refuse(std::format("its image {} is not a PNG file", image));
    } else if (BigU32(thumbnail.png, kIhdrWidth) != thumbnail.width || BigU32(thumbnail.png, kIhdrHeight) != thumbnail.height) {
      fields.Refuse(std::format("its image {} is {} by {}, not the {} by {} the json gives", image, BigU32(thumbnail.png, kIhdrWidth), BigU32(thumbnail.png, kIhdrHeight), thumbnail.width, thumbnail.height));
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(thumbnail) + thumbnail.png.size());
  return fields.Give(std::move(thumbnail), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderXenontv;
const Loader kLoaderXenontv{
    .type = "xenontv",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
