// The fxrumble loader: an fx rumble asset (aid_fxrumble_<name>), installed as content/fxrumble/<name>.json by the
// installer's fxrumble converter (install/converters/fxrumble.cpp, docs/native_install.md 10.4), given to the
// game as the native record pad::dbPadRumble_s (game/pad/pad_types.h) by the beta PDB's names: its time and
// localEffect, and two motors, each its timeLine and inOutFade (ten keys each), osc (min, max, rate, phase) and prim
// (innerRadius, outerRadius, speed). padHardwareRumbleExecAsset, meRumbleTick and meCalcDistanceLevel read it. A json
// lacking a member, or a motor list that is not two motors, is refused, naming it.

#include <format>
#include <string>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/pad/pad_types.h"

namespace detip::native::assets {

namespace {

using pad::dbPadRumble_Motor_s;
using pad::dbPadRumble_s;

// A nested object of a motor (its osc or prim); null, refused, when the motor lacks it.
const nlohmann::json* Part(records::Json& fields, const nlohmann::json& motor, const char* name, size_t m) {
  const auto found = motor.find(name);
  if (found == motor.end() || !found->is_object()) {
    fields.Refuse(std::format("motor {} lacks the object \"{}\"", m, name));
    return nullptr;
  }
  return &*found;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  dbPadRumble_s rumble = {};
  fields.Begin(document, "the rumble");
  fields.Read("time", rumble.time);
  fields.Read("localEffect", rumble.localEffect);
  const nlohmann::json* motors = fields.List(document, "motors");
  if (motors != nullptr && motors->size() != static_cast<size_t>(pad::kRumbleMotors)) {
    fields.Refuse(std::format("it has {} motors, not {}", motors->size(), pad::kRumbleMotors));
  } else if (motors != nullptr) {
    for (size_t m = 0; m < motors->size(); ++m) {
      dbPadRumble_Motor_s& motor = rumble.motors[m];
      fields.Begin((*motors)[m], std::format("motor {}", m));
      fields.Read("timeLine", motor.timeLine);
      fields.Read("inOutFade", motor.inOutFade);
      if (const nlohmann::json* osc = Part(fields, (*motors)[m], "osc", m)) {
        fields.Begin(*osc, std::format("motor {} osc", m));
        fields.Read("min", motor.osc.min);
        fields.Read("max", motor.osc.max);
        fields.Read("rate", motor.osc.rate);
        fields.Read("phase", motor.osc.phase);
      }
      if (const nlohmann::json* prim = Part(fields, (*motors)[m], "prim", m)) {
        fields.Begin(*prim, std::format("motor {} prim", m));
        fields.Read("innerRadius", motor.prim.innerRadius);
        fields.Read("outerRadius", motor.prim.outerRadius);
        fields.Read("speed", motor.prim.speed);
      }
    }
  }
  return fields.Give(std::move(rumble), sizeof(rumble), out, problem);
}

}  // namespace

extern const Loader kLoaderFxrumble;
const Loader kLoaderFxrumble{
    .type = "fxrumble",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
