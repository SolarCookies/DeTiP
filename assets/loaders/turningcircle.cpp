// The turningcircle loader: a turning circle asset (aid_turningcircle_<name>), installed as
// content/turningcircle/<name>.json by the installer's turningcircle converter (install/converters/
// turningcircle.cpp, docs/native_install.md 10.4), given to the game as the native record turningcircle::
// turningCircleInst_s (game/turningcircle/turningcircle.h): each gait by its name (walk, run, tiptoe, swimslow,
// swimfast), each an object of animSpeedMin, animSpeedMax and five radius values. A json lacking a gait or a member is
// refused, naming it.

#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/turningcircle/turningcircle.h"

namespace detip::native::assets {

namespace {

using turningcircle::turningCircleInst_s;
using turningcircle::turningCircleRadius_s;

// A gait's object into its record.
void ReadGait(records::Json& fields, const nlohmann::json& document, std::string_view gait, turningCircleRadius_s& out) {
  const auto found = document.find(std::string(gait));
  if (found == document.end() || !found->is_object()) {
    fields.Refuse(std::format("it lacks the gait \"{}\"", gait));
    return;
  }
  fields.Begin(*found, std::string(gait));
  fields.Read("animSpeedMin", out.animSpeedMin);
  fields.Read("animSpeedMax", out.animSpeedMax);
  fields.Read("radius", out.radius);
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  turningCircleInst_s circles = {};
  ReadGait(fields, document, "walk", circles.walk);
  ReadGait(fields, document, "run", circles.run);
  ReadGait(fields, document, "tiptoe", circles.tiptoe);
  ReadGait(fields, document, "swimslow", circles.swimslow);
  ReadGait(fields, document, "swimfast", circles.swimfast);
  return fields.Give(std::move(circles), sizeof(circles), out, problem);
}

}  // namespace

extern const Loader kLoaderTurningcircle;
const Loader kLoaderTurningcircle{
    .type = "turningcircle",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
