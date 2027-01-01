// TiP/Light: a light carried where the component is. It's one of the scene's lights (scene/scene_light.cpp) like those of
// the game's lanterns, so it's captured, culled and drawn with them, of a type of its own by which the renderer lights with it
// as its author made it (light/light_types.h).

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string>

#include "game/avatar/avatar.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/modding/avatars/avatars.h"
#include "game/modding/avatars/component_values.h"
#include "game/modding/avatars/game_objects.h"
#include "game/modding/avatars/mod_avatar.h"
#include "game/modding/avatars/object_patches.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "render/deferred/light_cone.h"

namespace detip::native::modding::avatars {

namespace {

using avatar::avatarInst_s;
using fabric::content::ComponentContext;

constexpr float kRadians = std::numbers::pi_v<float> / 180.0f;
constexpr float kNarrowestCone = 1.0f;
constexpr float kWidestCone = 170.0f;
constexpr float kShortestRange = 0.01f;
constexpr int32_t kNoLight = -1;

struct Shine {
  std::array<float, 3> colour{};  // times its intensity
  float range = 0.0f;
  bool glows = false;
  bool spot = false;
  float half_cone = 0.0f;
  float softness = 0.0f;
  ComesInWithLook ramp;
};

class LightWork : public PartWork {
 public:
  explicit LightWork(const Shine& shine) : shine_(shine) {}

  void Entered(avatarInst_s& object) override {
    scene_ = object.scene;
    ChangeLights([this] { ref_ = scene::sceneLightInsertPointLight(&scene_->light); });
    Carry(object);
  }

  void Tick(avatarInst_s& object, [[maybe_unused]] float seconds) override {
    avatar::avatarMtxBuild(&object);
    Carry(object);
  }

  void Left([[maybe_unused]] avatarInst_s& object) override {
    if (ref_ == kNoLight) {
      return;
    }
    ChangeLights([this] { scene::sceneLightRemovePointLight(&scene_->light, ref_); });
    ref_ = kNoLight;
  }

  void Set(avatarInst_s& object, const Shine& shine) {
    shine_ = shine;
    if (ref_ != kNoLight) {
      Carry(object);
    }
  }

 private:
  // The light module reads the list of the scene that's drawn, by its address, which an insert may change: it's given the
  // new one at once rather than at the next frame.
  template <typename Change>
  void ChangeLights(const Change& change) const {
    light::lightMainWorkspace_s& module = *light::lightMainGetWorkspace();
    const bool read = module.pointLightList != nullptr && module.pointLightList == scene_->light.pointLights;
    change();
    if (read) {
      module.pointLightList = scene_->light.pointLights;
    }
  }

  light::lightMainPointLight_s* Record() const {
    const ds::dsList_s* const list = scene_->light.pointLights;
    if (list == nullptr || ref_ == kNoLight) {
      return nullptr;
    }
    auto* const first = reinterpret_cast<light::lightMainPointLight_s*>(list->base.get());
    auto* const last = reinterpret_cast<light::lightMainPointLight_s*>(list->top.get());
    auto* const found = std::find_if(first, last, [this](const light::lightMainPointLight_s& light) { return light.ref == ref_; });
    return found != last ? found : nullptr;
  }

  // A spot shines the way the object's own down points.
  uint32_t ConeOf(const avatarInst_s& object) const {
    const float (&up)[4] = object._mtx.basis.m[1];
    return shine_.spot ? render::deferred::PackLightCone({-up[0], -up[1], -up[2]}, shine_.half_cone, shine_.softness) : 0;
  }

  void Carry(const avatarInst_s& object) const {
    light::lightMainPointLight_s* const light = Record();
    if (light == nullptr) {
      return;
    }
    const float (&at)[4] = object._mtx.basis.m[3];
    light->pos = {at[0], at[1], at[2]};
    const float share = shine_.ramp.Share();
    light->col = {shine_.colour[0] * share, shine_.colour[1] * share, shine_.colour[2] * share, std::bit_cast<float>(ConeOf(object))};
    light->radius = std::max(shine_.range * share, kShortestRange);
    light->type = shine_.glows ? light::kLightTypeOfModWithPool : light::kLightTypeOfMod;
  }

  Shine shine_;
  app::appScene_s* scene_ = nullptr;
  int32_t ref_ = kNoLight;
};

Shine ShineOf(const ComponentContext& context) {
  const float intensity = std::max(FloatOf(context.properties, "intensity"), 0.0f);
  Shine shine{.colour = ColourOf(ValueOf<std::string>(context.properties, "colour")), .ramp = ComesInWithLook(context)};
  for (float& channel : shine.colour) {
    channel *= intensity;
  }
  shine.range = std::max(FloatOf(context.properties, "range"), kShortestRange);
  shine.glows = ValueOf<bool>(context.properties, "glow");
  shine.spot = ValueOf<std::string>(context.properties, "kind") == "Spot";
  shine.half_cone = std::clamp(FloatOf(context.properties, "cone"), kNarrowestCone, kWidestCone) * 0.5f * kRadians;
  shine.softness = std::clamp(FloatOf(context.properties, "softness"), 0.0f, 1.0f);
  return shine;
}

}  // namespace

void AttachLight(ComponentContext& context) {
  MakePart(HostOf(context), {.id = context.id, .at = context.local, .work = std::make_unique<LightWork>(ShineOf(context))});
}

void ApplyLight(ComponentContext& context) {
  if (avatarInst_s* const object = Find(context.id)) {
    static_cast<LightWork*>(WorkOf(object))->Set(*object, ShineOf(context));
  }
}

}  // namespace detip::native::modding::avatars
