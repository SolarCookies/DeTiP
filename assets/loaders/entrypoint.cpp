// The entry point loader: an entry point asset (aid_entrypoint_<name>), installed as content/entrypoint/<name>.json by
// the installer's entry point converter (install/converters/entrypoint.cpp, docs/native_install.md 10.4), given
// to the game as the native record garden::gardenEntryPointAsset_s (game/garden/garden_entrypoint_types.h): its records
// grouped by type, each group in the asset's order. The garden's entry point code, the helpers' controllers and the
// animals' strategies read them.
//
// The json's "records": each {"type": <RegionId, PinataEntry, PinataPeekWalkthrough or PinataReturn>, <its members>}:
// regionId for a RegionId; markerId, firstFlag, secondFlag and stat for a PinataEntry; peekMarkerId, walkFromId and
// walkToId for a PinataPeekWalkthrough; markerId for a PinataReturn. A record of another type or one lacking a member is
// refused, naming it.

#include <format>
#include <string>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/garden/garden_entrypoint_types.h"

namespace detip::native::assets {

namespace {

using garden::gardenEntryPointAsset_s;

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  gardenEntryPointAsset_s asset;
  const nlohmann::json* records = fields.List(document, "records");
  for (size_t i = 0; records != nullptr && i < records->size(); ++i) {
    fields.Begin((*records)[i], std::format("record {}", i));
    const std::string type = fields.Text("type");
    if (type == "RegionId") {
      fields.Read("regionId", asset.regions.emplace_back());
    } else if (type == "PinataEntry") {
      garden::gardenEntryPointEntry_s& entry = asset.entries.emplace_back();
      fields.Read("markerId", entry.markerId);
      fields.Read("firstFlag", entry.firstFlag);
      fields.Read("secondFlag", entry.secondFlag);
      fields.Read("stat", entry.stat);
    } else if (type == "PinataPeekWalkthrough") {
      garden::gardenEntryPointPeekWalkthrough_s& markers = asset.peekWalkthroughs.emplace_back();
      fields.Read("peekMarkerId", markers.peekMarkerId);
      fields.Read("walkFromId", markers.walkFromId);
      fields.Read("walkToId", markers.walkToId);
    } else if (type == "PinataReturn") {
      fields.Read("markerId", asset.returns.emplace_back());
    } else if (!type.empty()) {
      fields.Refuse(std::format("record {}: \"{}\" is not an entry point record type (RegionId, PinataEntry, PinataPeekWalkthrough or PinataReturn)", i, type));
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(asset)) + records::BytesOf(asset.regions) + records::BytesOf(asset.entries) + records::BytesOf(asset.peekWalkthroughs) + records::BytesOf(asset.returns);
  return fields.Give(std::move(asset), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderEntrypoint;
const Loader kLoaderEntrypoint{
    .type = "entrypoint",
    .load = Load,
};

}  // namespace detip::native::assets
