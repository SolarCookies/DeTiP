#include "game/modding/modding_species.h"

#include <cstdint>
#include <string>
#include <string_view>

#include "fabric/content/content.h"
#include "fabric/names.h"
#include "game/modding/modding_world.h"
#include "game/pinataobj/pinataobj.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::modding {

namespace {

using fabric::content::PropertyType;

constexpr const char* kTable = "TiP/Pinatas";
constexpr const char* kRow = "TiP/Species";
constexpr std::string_view kClassName = "Animal";
constexpr std::string_view kPrefix = "Animal_";       // what a species' whole name starts with
constexpr std::string_view kLowerPrefix = "animal_";  // the same in lower case

// What starts with a prefix, without it.
std::string_view Without(std::string_view text, std::string_view prefix) {
  return text.starts_with(prefix) ? text.substr(prefix.size()) : text;
}

// A late species' short name without what it starts with ("zz1moose" is "moose"); any other name as it is.
std::string WithoutLatePrefix(const std::string& name) {
  const bool late = name.size() > 3 && name.starts_with("zz") && name[2] >= '1' && name[2] <= '3';
  return late ? name.substr(3) : name;
}

// UTF-16 to UTF-8.
std::string Utf8Of(std::u16string_view text) {
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    uint32_t c = text[i];
    if (c >= 0xD800 && c < 0xDC00 && i + 1 < text.size()) {
      c = 0x10000 + ((c - 0xD800) << 10) + (text[++i] - 0xDC00u);
    }
    const int extra = c < 0x80 ? 0 : c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
    constexpr uint8_t kLeads[] = {0x00, 0xC0, 0xE0, 0xF0};
    out += static_cast<char>(kLeads[extra] | c >> (6 * extra));
    for (int left = extra - 1; left >= 0; --left) {
      out += static_cast<char>(0x80 | (c >> (6 * left) & 0x3F));
    }
  }
  return out;
}

// Whether a name, in lower case, is a species' by any of the ways to say it.
bool IsNamed(int32_t tag, std::string_view name) {
  const std::string row = fabric::Lower(SpeciesRowOf(tag));
  if (name == row) {
    return true;
  }
  const tags::TagInfo& info = tags::Info(tag);
  if (info.mod == nullptr) {
    return Without(name, kLowerPrefix) == row;
  }
  const std::string key = fabric::Lower(info.key);
  const size_t afterColon = key.find(':') + 1;
  return name == key || name == key.substr(0, afterColon) + std::string(Without(std::string_view(key).substr(afterColon), kLowerPrefix));
}

// The rows, as the game has them once it shows a world: before that it has no names for its species.
bool FillSpecies(fabric::content::TableRows& rows) {
  if (CurrentWorld().empty()) {
    return false;
  }
  for (uint32_t species = 0; species < tags::SpeciesCount(); ++species) {
    const int32_t tag = tags::SpeciesTag(species);
    if (support::supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    rows.Row(SpeciesRowOf(tag));
    rows.Set("tag", static_cast<int64_t>(tag));
    rows.Set("name", std::string(support::supportPinataTagGetShortestName(tag)));
    const char16_t* const title = pinataobj::pinataobjGetLocName(tag);
    rows.Set("title", title != nullptr ? Utf8Of(title) : std::string());
    rows.Set("class", std::string(kClassName));
  }
  return true;
}

}  // namespace

void DeclareSpecies() {
  fabric::content::DeclareStruct({
      .path = kRow,
      .help = "A pinata species",
      .fields = {
          {.name = "tag", .type = {.type = PropertyType::kInt}, .help = "Its tag, a number"},
          {.name = "name", .type = {.type = PropertyType::kString}, .help = "Its short name"},
          {.name = "title", .type = {.type = PropertyType::kText}, .help = "Its name as the player sees it"},
          {.name = "class", .type = {.type = PropertyType::kEnum, .of = "tip.TagClass"}, .help = "What kind of thing it is"},
      },
  });
  fabric::content::DeclareTable({.path = kTable, .help = "Every pinata species, the game's and the mods': its tag, name, title and class", .row = kRow, .rows = FillSpecies, .label = "title"});
}

void SpeciesWorldEntered(std::string_view) {
  fabric::content::TableChanged(kTable);
  fabric::content::FillTable(kTable);
}

int32_t SpeciesTagOf(std::string_view name) {
  const std::string wanted = fabric::Lower(name);
  if (wanted.empty()) {
    return tags::kNoTag;
  }
  const std::string_view shortName = Without(wanted, kLowerPrefix);
  int32_t late = tags::kNoTag;
  for (uint32_t species = 0; species < tags::SpeciesCount(); ++species) {
    const int32_t tag = tags::SpeciesTag(species);
    if (IsNamed(tag, wanted)) {
      return tag;
    }
    if (tag < tags::kBaseEnd && late == tags::kNoTag && WithoutLatePrefix(fabric::Lower(SpeciesRowOf(tag))) == shortName) {
      late = tag;
    }
  }
  return late != tags::kNoTag ? late : tags::FindModTagByName(std::string(kLowerPrefix) + std::string(shortName));
}

std::string SpeciesRowOf(int32_t tag) {
  const tags::TagInfo& info = tags::Info(tag);
  if (info.mod == nullptr) {
    return support::supportPinataTagGetShortestName(tag);
  }
  return info.mod->name + "_" + std::string(Without(tags::Name(tag), kPrefix));
}

}  // namespace detip::native::modding
