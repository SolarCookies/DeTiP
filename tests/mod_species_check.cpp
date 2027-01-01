// mod_species_check: the species as mods name them (game/modding/modding_species.h, docs/native_fabric.md, The game's
// tables), with species of two made up mods in the registry. It links the game library whole, as mod_tags_check does, and
// needs no install.
//
// - every species has a row of its own, a name an asset may be called by, and the row's name leads back to it;
// - each way to name one of the game's, a late one and a mod's; a name two mods have stands for neither alone.
//
// Usage: mod_species_check. Exits 0 when every check holds, 1 when any fails.

#include <array>
#include <cstdint>
#include <cstdio>
#include <set>
#include <string>

#include "fabric/names.h"
#include "game/modding/modding_species.h"
#include "game/tags/tags.h"

namespace {

namespace modding = detip::native::modding;
namespace tags = detip::native::tags;

int gFailures = 0;

void Check(bool ok, const std::string& what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what.c_str());
    ++gFailures;
  }
}

void CheckNamed(const char* name, int32_t tag) {
  const int32_t found = modding::SpeciesTagOf(name);
  Check(found == tag, std::string(name) + " is tag " + std::to_string(tag) + ", not " + std::to_string(found));
}

void CheckRows() {
  std::set<std::string> rows;
  for (uint32_t species = 0; species < tags::SpeciesCount(); ++species) {
    const int32_t tag = tags::SpeciesTag(species);
    const std::string row = modding::SpeciesRowOf(tag);
    Check(rows.insert(row).second, row + " is one species' row");
    Check(detip::native::fabric::ValidName(row), row + " is a name for a row");
    CheckNamed(row.c_str(), tag);
  }
}

}  // namespace

int main() {
  const int32_t worm = tags::Table().Find("tip:Animal_worm");
  const int32_t animal = tags::Table().Info(worm).tagClass;
  const tags::ModInfo demo{.name = "demopinata", .version = "1.0"};
  const tags::ModInfo other{.name = "other", .version = "1.0"};
  const std::array<tags::ModTag, 4> added = {{
      {.key = "demopinata:Animal_glowworm", .tagClass = animal, .mod = &demo, .base = worm},
      {.key = "demopinata:Animal_twin", .tagClass = animal, .mod = &demo, .base = worm},
      {.key = "other:Animal_twin", .tagClass = animal, .mod = &other, .base = worm},
      {.key = "other:Animal_worm", .tagClass = animal, .mod = &other, .base = worm},
  }};
  std::string error;
  Check(tags::Freeze(added, &error), "the made up tags are taken: " + error);

  CheckRows();
  const int32_t moose = tags::Find("tip:Animal_zz1moose");
  const int32_t glow = tags::Find("demopinata:Animal_glowworm");
  Check(worm != tags::kNoTag && moose != tags::kNoTag && glow != tags::kNoTag, "the tags the check asks for are there");
  for (const char* const name : {"worm", "Worm", "Animal_worm", "animal_WORM"}) {
    CheckNamed(name, worm);
  }
  for (const char* const name : {"zz1moose", "Animal_zz1moose", "moose", "Animal_moose"}) {
    CheckNamed(name, moose);
  }
  for (const char* const name : {"demopinata_glowworm", "demopinata:glowworm", "demopinata:Animal_glowworm", "DemoPinata:animal_GlowWorm", "glowworm", "Animal_glowworm"}) {
    CheckNamed(name, glow);
  }
  CheckNamed("demopinata_twin", tags::Find("demopinata:Animal_twin"));
  CheckNamed("other:twin", tags::Find("other:Animal_twin"));
  CheckNamed("other_worm", tags::Find("other:Animal_worm"));
  for (const char* const name : {"twin", "", "Animal_", "nosuch", "other:glowworm", "demopinata:"}) {
    CheckNamed(name, tags::kNoTag);
  }

  if (gFailures != 0) {
    std::printf("mod_species_check: %d checks failed\n", gFailures);
    return 1;
  }
  std::printf("mod_species_check: every check holds\n");
  return 0;
}
