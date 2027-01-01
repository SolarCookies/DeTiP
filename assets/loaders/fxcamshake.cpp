// The fxcamshake loader: an fx camera shake asset (aid_fxcamshake_<name>), installed as content/fxcamshake/<name>.json
// by the installer's fxcamshake converter (install/converters/fxcamshake.cpp, docs/native_install.md 10.4), given
// to the game as the native record cam::camShakeDb_s (game/cam/cam_types.h) by the beta PDB's names: direction, power,
// decay, radiusInner and radiusOuter. camShakeExecAsset reads it. A json lacking a member is refused, naming it.

#include <string>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/cam/cam_types.h"

namespace detip::native::assets {

namespace {

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  cam::camShakeDb_s shake = {};
  fields.Begin(document, "the shake");
  fields.Read("direction", shake.direction);
  fields.Read("power", shake.power);
  fields.Read("decay", shake.decay);
  fields.Read("radiusInner", shake.radiusInner);
  fields.Read("radiusOuter", shake.radiusOuter);
  return fields.Give(std::move(shake), sizeof(shake), out, problem);
}

}  // namespace

extern const Loader kLoaderFxcamshake;
const Loader kLoaderFxcamshake{
    .type = "fxcamshake",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
