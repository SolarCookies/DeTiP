#include "game/modding/variants/variant_traits.h"

#include <algorithm>
#include <format>
#include <string>
#include <string_view>

#include "fabric/content/localisation.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/loc/loc_detip.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/player/player.h"
#include "game/player/player_access.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::modding::variants {

namespace {

constexpr std::string_view kSpeciesWord = "{species}";
constexpr float kOwnSize = 1.0f;

// The model switches of the three wildcards every species has.
constexpr uint32_t kBredWildcard = 10;
constexpr uint32_t kPairedWildcardNever = 20;  // what two wildcards give a profile that had romanced the species before
constexpr uint32_t kPairedWildcardFirst = 21;  // and one that had not

const VariantTraits* TraitsOf(const avatar::avatarInst_s* avatar) {
  const Requirement* const requirement = avatar != nullptr ? VariantWornBy(avatar) : nullptr;
  return requirement != nullptr ? &requirement->traits : nullptr;
}

std::u16string SpeciesName(int32_t species) {
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(species);
  if (unit == nullptr) {
    return {};
  }
  const char16_t* const name = pinataobj::pinataobjGetLocNameOfStats(unit->common);
  std::u16string copy = name != nullptr ? name : u"";
  unit->refCount -= 1;
  return copy;
}

// The variant's own name for a pinata of the species, in the language the game shows; empty for a variant without one.
std::u16string NameFor(const VariantTraits& traits, int32_t species) {
  const std::string language = fabric::content::CurrentLanguage();
  const auto translated = std::ranges::find(traits.names, language, &std::pair<std::string, std::string>::first);
  std::u16string name = loc::locDetipUtf16(translated != traits.names.end() ? translated->second : traits.name);
  const std::u16string word = loc::locDetipUtf16(kSpeciesWord);
  if (const size_t at = name.find(word); at != std::u16string::npos) {
    name.replace(at, word.size(), SpeciesName(species));
  }
  return name;
}

// The kind of wildcard in this player's own profile, as a romance of two wildcards picks it (entity_scenecontrol_pinata_mate).
uint32_t WildcardSwitchOf(WildcardKind kind, int32_t species) {
  if (kind == WildcardKind::kBred) {
    return kBredWildcard;
  }
  const bool first = player::playerInstGetSpeciesRomances(player::playerMainGetHost(), species) == 0;
  const uint32_t paired = first ? kPairedWildcardFirst : kPairedWildcardNever;
  return kind == WildcardKind::kPaired ? paired : kPairedWildcardNever + kPairedWildcardFirst - paired;
}

void SetSize(avatar::avatarInst_s* avatar, float size) {
  ml::mlVec& scale = avatar->_model.scale;
  if (scale.x == size && scale.y == size && scale.z == size) {
    return;
  }
  scale = {size, size, size};
  avatar->_mtx.isValid = 0;
  avatar->objectInstance._netsync.actualDirtyFlags |= avatar::kDirtyModelScale;
  if (avatar->_model.draw == nullptr) {
    return;
  }
  // The hanging parts of the model are built at its size (meConstructModel).
  ml::mlVec built = avatar->scale * size;
  avatar::avatarModelMembraneDestruct(&avatar->_model.membraneList);
  avatar::avatarModelMembraneConstruct(avatar->_model.model, &avatar->_model.membraneList, &built);
  avatar::avatarExtentReset(avatar);
}

}  // namespace

bool VariantImmune(const avatar::avatarInst_s* avatar, Immunity what) {
  const VariantTraits* const traits = TraitsOf(avatar);
  return traits != nullptr && (traits->immune & static_cast<uint8_t>(what)) != 0;
}

float VariantPriceOf(const pinatajuice::pinatajuiceInst_s* juice) {
  const VariantTraits* const traits = TraitsOf(juice->avatar);
  return traits != nullptr ? traits->price : 1.0f;
}

void VariantSettle(avatar::avatarInst_s* pinata, const Requirement& requirement) {
  const VariantTraits& traits = requirement.traits;
  const int32_t species = pinata->_pinata.tag;
  pinatajuice::pinatajuiceInst_s* const juice = support::pinata_animal::AvatarJuice(pinata);
  if (const std::u16string name = NameFor(traits, species); !name.empty()) {
    pinatajuice::pinatajuiceSetUserDefinedName(juice, name.c_str());
  }
  entity::entityBodyPinataAnimalInst_s* const body = support::pinata_animal::AnimalBody(pinata);
  if (traits.wildcard != WildcardKind::kNone && body->isWildcard == 0) {
    entity::entityBodyPinataAnimalSetIsWildcard(body, WildcardSwitchOf(traits.wildcard, species));
  }
  if (traits.famous) {
    juice->props |= pinatajuice::kJuiceFamous;
  }
}

void TickVariantTraits() {
  for (avatar::avatarInst_s* const pinata : VariantWearers()) {
    const VariantTraits& traits = *TraitsOf(pinata);
    SetSize(pinata, traits.scale);
    if (const char16_t* const name = support::pinata_animal::AvatarJuice(pinata)->userDefinedName; name != nullptr && !traits.name.empty()) {
      ui::uiXuiTextKeepWhole(name);
    }
  }
}

void VariantSizeEnd(avatar::avatarInst_s* pinata) {
  SetSize(pinata, kOwnSize);
}

void VariantSizeLike(avatar::avatarInst_s* shown, const avatar::avatarInst_s* pinata) {
  if (const VariantTraits* const traits = TraitsOf(pinata); traits != nullptr) {
    SetSize(shown, traits->scale);
  }
}

bool VariantHasSize(const avatar::avatarInst_s* avatar) {
  const VariantTraits* const traits = TraitsOf(avatar);
  return traits != nullptr && traits->scale != kOwnSize;
}

ml::mlVec VariantSavedScale(const avatar::avatarInst_s* avatar) {
  ml::mlVec scale = avatar->_model.scale;
  if (VariantHasSize(avatar)) {
    scale = {kOwnSize, kOwnSize, kOwnSize};
  }
  return scale;
}

std::string VariantNote(avatar::avatarInst_s* avatar) {
  const Requirement* const requirement = avatar != nullptr ? VariantWornBy(avatar) : nullptr;
  if (requirement == nullptr) {
    return {};
  }
  const pinatajuice::pinatajuiceInst_s* const juice = support::pinata_animal::AvatarJuice(avatar);
  const entity::entityBodyPinataAnimalInst_s* const body = support::pinata_animal::AnimalBody(avatar);
  return std::format("{} of value {}, wildcard {}, {}famous, model scale {}", requirement->path, pinatajuice::pinatajuiceGetValue(juice), static_cast<uint32_t>(body->isWildcard), (juice->props & pinatajuice::kJuiceFamous) != 0 ? "" : "not ", avatar->_model.scale.x);
}

}  // namespace detip::native::modding::variants
