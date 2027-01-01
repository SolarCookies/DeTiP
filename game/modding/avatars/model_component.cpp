// TiP/Model: one of the game's models, or a mod's, on an avatar. The model is an object hung on the avatar's (mod_avatar.h),
// so the game draws it, animates it and moves it with the avatar, and nothing here runs each frame.

#include <string>
#include <string_view>
#include <utility>

#include "fabric/report.h"
#include "game/avatar/avatar_types.h"
#include "game/modding/avatars/avatars.h"
#include "game/modding/avatars/component_values.h"
#include "game/modding/avatars/game_objects.h"
#include "game/modding/avatars/mod_avatar.h"
#include "game/modding/materials/materials.h"

namespace detip::native::modding::avatars {

namespace {

constexpr std::string_view kModelPrefix = "aid_model_";
constexpr std::string_view kAnimationPrefix = "aid_anim_";

}  // namespace

void ShowModel(fabric::content::ComponentContext& context) {
  const std::string model = ValueOf<std::string>(context.properties, "model");
  if (model.empty()) {
    return;
  }
  ObjectRequest request{.id = context.id, .at = context.local, .shadow = ValueOf<bool>(context.properties, "shadow")};
  AidOf(model, kModelPrefix, request.model);
  if (const std::string animation = ValueOf<std::string>(context.properties, "animation"); !animation.empty()) {
    AidOf(animation, kAnimationPrefix, request.animation);
  }
  const avatar::avatarInst_s& object = MakePart(HostOf(context), std::move(request));
  const std::string material = ValueOf<std::string>(context.properties, "material");
  if (std::string why; !material.empty() && !materials::MaterialPutOn(&object, material, &why)) {
    fabric::GameWarn("{}: {} keeps its model's own looks: {}", context.avatar_class, context.name, why);
  }
}

void RemovePart(fabric::content::ComponentContext& context) {
  if (avatar::avatarInst_s* const object = Find(context.id)) {
    Remove(object);
  }
}

}  // namespace detip::native::modding::avatars
