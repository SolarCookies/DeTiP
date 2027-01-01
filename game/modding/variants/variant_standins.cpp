#include "game/modding/variants/variant_standins.h"

#include <array>
#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>

#include "game/avatar/avatar_types.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_looks.h"
#include "game/stats/stats.h"

namespace detip::native::modding::variants {

namespace {

constexpr int32_t kNoColour = -1;
constexpr int32_t kFirstModNumber = 0x100;  // the game uses a colour number's low byte only
constexpr std::array kGameVariants = {Replaces::kVariant1, Replaces::kVariant2, Replaces::kVariant3};

struct Table {
  std::shared_mutex mutex;
  std::unordered_map<const avatar::avatarInst_s*, StandIn> avatars;
  std::atomic<bool> any = false;  // whether there is one, for the avatars of a game without
};

Table& StandIns() {
  static Table table;
  return table;
}

bool HasMods() {
  return !LoadedVariantAssets().requirements.empty();
}

void Put(const avatar::avatarInst_s* shown, StandIn stands) {
  Table& table = StandIns();
  std::unique_lock lock(table.mutex);
  table.avatars[shown] = stands;
  table.any = true;
}

// Which of the species' looks a colour number of the game's is.
Replaces LookOfColour(int32_t species, int32_t colour) {
  if (colour < 0) {
    return Replaces::kResident;
  }
  Replaces look = Replaces::kNew;
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(species);
  if (unit == nullptr) {
    return look;
  }
  for (uint32_t i = 0; i < kGameVariants.size() && look == Replaces::kNew; ++i) {
    if (stats::statsActorAnimalGetVariantColour(unit->common, i) == static_cast<uint32_t>(colour)) {
      look = kGameVariants[i];
    }
  }
  --unit->refCount;
  return look;
}

}  // namespace

void StandInFor(const avatar::avatarInst_s* shown, const avatar::avatarInst_s* pinata) {
  if (HasMods()) {
    const std::optional<StandIn> other = StandInOf(pinata);
    Put(shown, other ? *other : StandIn{RequirementShownBy(pinata), pinata});
  }
}

void StandInForColour(const avatar::avatarInst_s* shown, int32_t species, int32_t colour) {
  if (HasMods()) {
    Put(shown, {.requirement = ReplacedLookOf(species, LookOfColour(species, colour))});
  }
}

void StandInForLook(const avatar::avatarInst_s* shown, const Requirement& look) {
  Put(shown, {.requirement = &look});
}

void StandInEnd(const avatar::avatarInst_s* shown) {
  Table& table = StandIns();
  if (!table.any) {
    return;
  }
  std::unique_lock lock(table.mutex);
  table.avatars.erase(shown);
  table.any = !table.avatars.empty();
}

std::optional<StandIn> StandInOf(const avatar::avatarInst_s* inst) {
  Table& table = StandIns();
  if (!table.any) {
    return std::nullopt;
  }
  std::shared_lock lock(table.mutex);
  const auto found = table.avatars.find(inst);
  return found != table.avatars.end() ? std::optional(found->second) : std::nullopt;
}

int32_t EntryNumberOf(const avatar::avatarInst_s* pinata, int32_t colour) {
  const Requirement* const look = HasMods() ? RequirementShownBy(pinata) : nullptr;
  if (look == nullptr || look->replaces != Replaces::kNew) {
    return colour;  // a look in the place of the game's is found again by the game's number
  }
  return kFirstModNumber + static_cast<int32_t>(look - LoadedVariantAssets().requirements.data());
}

int32_t GameColourOf(int32_t number) {
  return number < kFirstModNumber ? number : kNoColour;
}

void StandInForEntry(const avatar::avatarInst_s* shown, int32_t species, int32_t number) {
  const std::vector<Requirement>& requirements = LoadedVariantAssets().requirements;
  if (const size_t mod = static_cast<size_t>(number) - kFirstModNumber; number >= kFirstModNumber && mod < requirements.size()) {
    StandInForLook(shown, requirements[mod]);
  } else {
    StandInForColour(shown, species, GameColourOf(number));
  }
}

}  // namespace detip::native::modding::variants
