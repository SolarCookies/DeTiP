#include "game/modding/variants/variant_looks.h"

#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

#include "game/actor/actor.h"
#include "game/avatar/avatar_types.h"
#include "game/modding/variants/variant_palettes.h"
#include "game/modding/variants/variant_species.h"
#include "game/modding/variants/variant_standins.h"
#include "game/modding/variants/variant_test_wear.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/obj/obj.h"
#include "game/render/render_device.h"
#include "game/scenegraph/scenegraph.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"
#include "render/renderer.h"

namespace detip::native::modding::variants {

namespace {

constexpr int32_t kAnimalClass = 0;         // supportPinataTagClass_e
constexpr uint32_t kFirstVariantType = 2;  // supportPinataAnimalGetVariantType: 2 to 4 for the game's three, 1 for none

constexpr float kMaterialFrom = 0.5f;        // a look counts, and a material shows, from this share on

// The game's looks the mods replace, by species: for each the last requirement loaded, null for none.
using Replaced = std::map<int32_t, std::map<Replaces, const Requirement*>>;

const Replaced& ReplacedLooks() {
  static const Replaced replaced = [] {
    Replaced looks;
    for (const Requirement& requirement : LoadedVariantAssets().requirements) {
      if (requirement.replaces == Replaces::kNew) {
        continue;
      }
      for (const int32_t species : SpeciesOf(requirement)) {
        looks[species][requirement.replaces] = &requirement;
      }
    }
    return looks;
  }();
  return replaced;
}

avatar::avatarInst_s* Asked(const avatar::avatarInst_s* inst) {
  return const_cast<avatar::avatarInst_s*>(inst);  // the game's questions take any avatar and change none
}

const pinataactor::pinataactorInst_s* PinataOf(const avatar::avatarInst_s* inst) {
  return support::pinata_animal::PinataActorOf(Asked(inst));
}

// The look a mod gives in the place of the pinata's own: of its variant when it is one of the game's, else of its wild
// colours, which go as it becomes a resident, and of its resident ones, which come then.
ShownLook ReplacedLook(const avatar::avatarInst_s* inst, int32_t species) {
  if (!ReplacedLooks().contains(species)) {
    return {};
  }
  const pinataactor::pinataactorInst_s* const pinata = PinataOf(inst);
  if (const uint32_t type = support::supportPinataAnimalGetVariantType(Asked(inst)); type >= kFirstVariantType) {
    if (const Requirement* const variant = ReplacedLookOf(species, static_cast<Replaces>(static_cast<uint32_t>(Replaces::kVariant1) + type - kFirstVariantType)); variant != nullptr) {
      return {variant, pinata->variantColBlendTimer};
    }
  }
  const float wildness = pinata->resColBlendTimer;  // 1 for a wild one, 0 for a resident
  const Requirement* const wild = ReplacedLookOf(species, Replaces::kWild);
  const Requirement* const resident = ReplacedLookOf(species, Replaces::kResident);
  if (wild != nullptr && resident != nullptr) {
    return {wildness > 0.5f ? wild : resident, 1.0f};
  }
  return wild != nullptr ? ShownLook{wild, wildness} : ShownLook{resident, 1.0f - wildness};
}

// The mods' look of an avatar of this tag.
ShownLook ShownLookOf(const avatar::avatarInst_s* inst, int32_t tag) {
  if (const std::optional<StandIn> stands = StandInOf(inst); stands) {
    return {stands->requirement, 1.0f};
  }
  if (const ShownLook worn = VariantTestWear(inst, tag); worn.requirement != nullptr) {
    return worn;
  }
  if (tags::Info(tag).tagClass != kAnimalClass || obj::objInstIsDerivedFrom(&inst->objectInstance, actor::kDefIdActor) == 0) {
    return {};
  }
  if (const Requirement* const requirement = VariantWornBy(inst); requirement != nullptr) {
    return {requirement, PinataOf(inst)->variantColBlendTimer};
  }
  return ReplacedLook(inst, tag);
}

}  // namespace

std::shared_ptr<const MadeLook> LookOf(const Requirement& requirement) {
  static std::mutex mutex;
  static std::map<std::string, std::shared_ptr<const MadeLook>> looks;
  render::Renderer* const renderer = render::renderDeviceRenderer();
  if (renderer == nullptr) {
    return nullptr;
  }
  std::lock_guard lock(mutex);
  const auto [at, fresh] = looks.try_emplace(requirement.path);
  if (fresh) {
    at->second = MakeLook(*renderer, LoadedVariantAssets(), requirement);
  }
  return at->second;
}

const Requirement* ReplacedLookOf(int32_t species, Replaces which) {
  const auto looks = ReplacedLooks().find(species);
  if (looks == ReplacedLooks().end()) {
    return nullptr;
  }
  const auto found = looks->second.find(which);
  return found != looks->second.end() ? found->second : nullptr;
}

ShownLook LookShownBy(const avatar::avatarInst_s* inst) {
  return ShownLookOf(inst, avatar::avatarInstGetTag(inst));
}

const Requirement* RequirementShownBy(const avatar::avatarInst_s* inst) {
  const ShownLook shown = LookShownBy(inst);
  return shown.share >= kMaterialFrom ? shown.requirement : nullptr;
}

namespace {

// What the avatar shows as the renderer has it; an empty one for its own colours and for a variant that is all material.
render::models::WornLook WornLookOf(const avatar::avatarInst_s* inst, const ShownLook& shown) {
  if (shown.requirement == nullptr || shown.requirement->pattern.empty()) {
    return {};
  }
  const std::optional<StandIn> stands = StandInOf(inst);
  if (auto changed = ChangedLookOf(stands && stands->pinata != nullptr ? stands->pinata : inst, *shown.requirement); changed != nullptr) {
    return {std::move(changed), shown.share};
  }
  const std::shared_ptr<const MadeLook> made = LookOf(*shown.requirement);
  return made != nullptr ? render::models::WornLook{{made, &made->look}, shown.share} : render::models::WornLook{};
}

}  // namespace

void OpenLookMaterials() {
  static bool opened = false;
  if (opened || render::renderDeviceRenderer() == nullptr) {
    return;
  }
  opened = true;
  for (const Requirement& requirement : LoadedVariantAssets().requirements) {
    if (std::string why; !requirement.traits.material.empty() && !materials::OpenForLooks(requirement.traits.material, &why)) {
      platform::LogWarn("variants: {}: {}", requirement.path, why);
    }
  }
}

DrawnLook::DrawnLook(const avatar::avatarInst_s* inst, int32_t tag, scenegraph::scenegraphInst_s* model) {
  if (LoadedVariantAssets().requirements.empty()) {
    return;
  }
  const ShownLook shown = ShownLookOf(inst, tag);
  scenegraph::scenegraphDrawSetLook(WornLookOf(inst, shown));
  if (shown.requirement != nullptr && !shown.requirement->traits.material.empty() && shown.share >= kMaterialFrom) {
    material_.emplace(materials::OpenedForLooks(shown.requirement->traits.material), model);
  }
}

DrawnLook::~DrawnLook() {
  scenegraph::scenegraphDrawSetLook({});
}

}  // namespace detip::native::modding::variants
