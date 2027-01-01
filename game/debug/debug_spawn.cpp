// debug spawn, native only (debug_spawn.h).

#include "game/debug/debug_spawn.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/avatar/avatar.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/garden/garden.h"
#include "game/generator2/generator2.h"
#include "game/generator2/generator2_types.h"
#include "game/modding/pinatas/pinata_parts.h"
#include "game/modding/variants/variant_visitors.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/tags/tags.h"
#include "game/ui/ui_game.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// A plain visitor, as the generator's own slots queue one.
constexpr uint32_t kKindPlain = 0;

constexpr uint32_t kRequirementsUnblock = 25;  // the requirement set of a species kept out until the player opens its way
constexpr uint32_t kStatSpeciesSighted = 29;   // the player's stat, by species, that opens it

// The word after the second that makes the visitor a resident once it is in the garden.
constexpr std::string_view kResidentWord = "resident";

// One visitor to bring: its species as given (a tag, or a name looked up once the tag tables are loaded), its second
// of the run and whether it is to become a resident.
struct Visitor {
  std::string species;
  uint32_t second = 0;
  bool resident = false;
  std::string variant;  // the path of the mod's custom variant it is to be, empty for none
  int32_t tag = 0;      // 0 until looked up
  bool refusedLogged = false;
};

struct Schedule {
  std::vector<Visitor> visitors;  // still to bring, in order of their seconds
  std::vector<Visitor> brought;   // asked for and looked for in the scene, to be made what they are to be
  platform::Ticks start = 0;      // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

bool SameName(std::string_view a, std::string_view b) {
  return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
}

// The species' tag: the number given, else the species whose shortest name it is. 0 for none.
int32_t SpeciesTag(std::string_view species) {
  int32_t tag = 0;
  const std::from_chars_result read = std::from_chars(species.data(), species.data() + species.size(), tag);
  if (read.ec == std::errc() && read.ptr == species.data() + species.size()) {
    return tag;
  }
  for (uint32_t index = 0; index < tags::SpeciesCount(); ++index) {
    const int32_t candidate = tags::SpeciesTag(index);
    if (SameName(support::supportPinataTagGetShortestName(candidate), species)) {
      return candidate;
    }
  }
  return 0;
}

// Every species as "<shortest name> <tag>", comma separated, for the warning about a name that is none of them.
std::string SpeciesNames() {
  std::string names;
  for (uint32_t index = 0; index < tags::SpeciesCount(); ++index) {
    const int32_t tag = tags::SpeciesTag(index);
    names += std::format("{}{} {}", names.empty() ? "" : ", ", support::supportPinataTagGetShortestName(tag), tag);
  }
  return names;
}

// One entry of the list: "<species>:<second>", then ":resident" and ":<mod>/<variant>", each if wanted. False when it does not read.
bool ReadEntry(std::string_view entry, Visitor& visitor) {
  std::string variant;
  if (const size_t last = entry.rfind(':'); last != std::string_view::npos && entry.find('/', last) != std::string_view::npos) {
    variant = entry.substr(last + 1);
    entry.remove_suffix(entry.size() - last);
  }
  bool resident = false;
  if (entry.size() > kResidentWord.size() + 1 && entry.ends_with(kResidentWord) && entry[entry.size() - kResidentWord.size() - 1] == ':') {
    resident = true;
    entry.remove_suffix(kResidentWord.size() + 1);
  }
  const size_t colon = entry.rfind(':');
  if (colon == std::string_view::npos || colon == 0) {
    return false;
  }
  uint32_t second = 0;
  const std::from_chars_result read = std::from_chars(entry.data() + colon + 1, entry.data() + entry.size(), second);
  if (read.ec != std::errc() || read.ptr != entry.data() + entry.size()) {
    return false;
  }
  visitor = {.species = std::string(entry.substr(0, colon)), .second = second, .resident = resident, .variant = std::move(variant)};
  return true;
}

// The search's extra test: an animal of the species that is not a resident yet.
int32_t IsNotResident([[maybe_unused]] void* context, avatar::avatarInst_s* candidate) {
  const uint8_t* const resident = avatar::avatarInstGetResidentFlag(candidate);
  return resident != nullptr && *resident == 0 ? 1 : 0;
}

// Whether the species is one of the game's few whose visitor waits outside, at the obstacle its garden puts in its way,
// until the player has met its unblock requirements and answered its first sighting's alert (the ApproachGarden
// strategy's sub states 159 to 157).
bool WayIsClosed(int32_t tag) {
  return requirements::requirementsExist(tag, kRequirementsUnblock) != 0 && support::supportPinataPermissions_meIsTagClassUnlocked(tag) == 0;
}

// The way opened for a visitor that is to be a resident, as the ApproachGarden strategy opens it once the alert was
// answered: the species counted as sighted and its garden obstacle taken away.
void OpenWay(avatar::avatarInst_s* visitor, app::appScene_s* scene) {
  const int32_t tag = visitor->_pinata.tag;
  if (!WayIsClosed(tag)) {
    return;
  }
  // The lookup keeps the tag over the name's first word, as the original does, so it takes the stats' name writable.
  const int32_t sighted = support::supportPinataTagGetFromName(const_cast<char*>(stats::statsActorCommonGetTagName(entity::strategy::ActorStats(visitor))));
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatSpeciesSighted, sighted, 1);
  garden::gardenObstacleRemoveForAvatar(scene::scenePinataGetGarden(scene), visitor);
  platform::LogInfo("debug: --spawn-pinata tag {}: its way into the garden is opened, as if its unblock requirements were met", tag);
}

// Each visitor brought, once it is in the scene: given the parts it has no egg for and its variant, or made a resident, as the BecomeResident
// strategy's end makes one (meCompleteResidencyChange: supportPinataMsg_Send_SetResident, then the residence taken in by
// uiGameAvatarNewResident, which gives it its default name, such as "Bispotti 1", and counts it); the others are
// looked for again the next frame.
void DressVisitors(Schedule& wanted, app::appScene_s* scene) {
  const scene::scenePinataSearchFlags_s anywhere{};
  const ml::mlVec origin{};
  std::erase_if(wanted.brought, [&](const Visitor& brought) {
    const int32_t tag = brought.tag;
    avatar::avatarInst_s* const visitor = scene::meFindClose(scene, nullptr, &origin, 0, scene::meMatchPinataTag, &tag, &anywhere, 0, 0.0f, nullptr, 0, IsNotResident, nullptr, nullptr);
    if (visitor == nullptr) {
      return false;
    }
    modding::pinatas::GiveMissingParts(visitor);
    if (!brought.variant.empty() && !modding::variants::VariantGiveTo(visitor, brought.variant)) {
      platform::LogWarn("debug: --spawn-pinata tag {}: it cannot be {}", tag, brought.variant);
    }
    if (!brought.resident) {
      return true;
    }
    OpenWay(visitor, scene);
    support::supportPinataMsg_Send_SetResident(visitor, 1, 1);
    ui::uiGameAvatarNewResident(visitor, 1);
    platform::LogInfo("debug: --spawn-pinata tag {}: the visitor is made a resident", tag);
    return true;
  });
}

}  // namespace

bool debugSpawnConfigure(std::string_view list) {
  Schedule& wanted = Wanted();
  wanted = {};
  wanted.start = platform::GameNow();
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Visitor visitor;
    if (!ReadEntry(list.substr(at, end - at), visitor)) {
      wanted.visitors.clear();
      return false;
    }
    wanted.visitors.push_back(std::move(visitor));
    at = end + 1;
  }
  std::stable_sort(wanted.visitors.begin(), wanted.visitors.end(), [](const Visitor& a, const Visitor& b) { return a.second < b.second; });
  return true;
}

void debugSpawnTick(garden::gardenMain_s* gardenMain, generator2::generator2Generator_s* generator) {
  Schedule& wanted = Wanted();
  if (garden::gardenMainGetGarden() != gardenMain) {
    return;
  }
  if (!wanted.brought.empty()) {
    if (app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene(); scene != nullptr) {
      DressVisitors(wanted, scene);
    }
  }
  const platform::Ticks elapsed = platform::GameNow() - wanted.start;
  while (!wanted.visitors.empty() && elapsed >= static_cast<platform::Ticks>(wanted.visitors.front().second) * platform::kTicksPerSecond) {
    Visitor& visitor = wanted.visitors.front();
    if (generator == nullptr) {
      platform::LogWarn("debug: --spawn-pinata {}: this copy is in another's garden, whose visitors its host makes; nothing is asked", visitor.species);
      wanted.visitors.erase(wanted.visitors.begin());
      continue;
    }
    if (visitor.tag == 0) {
      visitor.tag = SpeciesTag(visitor.species);
    }
    if (visitor.tag == 0) {
      platform::LogWarn("debug: --spawn-pinata {}: no species has that tag or name; the species are {}", visitor.species, SpeciesNames());
      wanted.visitors.erase(wanted.visitors.begin());
      continue;
    }
    if (generator2::generator2CreateListAdd(generator, gardenMain, visitor.tag, kKindPlain) == 0) {
      if (!visitor.refusedLogged) {
        platform::LogInfo("debug: --spawn-pinata {} (tag {}): the visitor generator refuses it for now; asking again each frame", visitor.species, visitor.tag);
        visitor.refusedLogged = true;
      }
      return;
    }
    platform::LogInfo("debug: --spawn-pinata {} (tag {}): queued on the visitor generator's create list", visitor.species, visitor.tag);
    if (!visitor.resident && WayIsClosed(visitor.tag)) {
      platform::LogInfo("debug: --spawn-pinata {} (tag {}): it will wait outside until the player has met its unblock requirements and answered its first sighting, as the game has it; \":resident\" opens its way", visitor.species, visitor.tag);
    }
    wanted.brought.push_back(visitor);
    wanted.visitors.erase(wanted.visitors.begin());
  }
}

}  // namespace detip::native::debug
