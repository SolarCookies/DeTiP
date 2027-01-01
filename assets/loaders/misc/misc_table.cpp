// The misc loader's kinds of the interaction tables (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/table/table_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool InteractWeights(Fields& fields, const char* group, Loaded& out, std::string* problem) {
  table::tableInteractWeights_s weights;
  weights.rows.resize(fields.Count(group));
  for (uint32_t i = 0; i < weights.rows.size(); ++i) {
    fields.Read(Fields::Item(group, i, "weights"), weights.rows[i].weights);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(weights)) + BytesOf(weights.rows);
  return fields.Give(std::move(weights), bytes, out, problem);
}

bool InteractAnimalAction(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  return InteractWeights(fields, "levels", out, problem);
}

bool InteractHelperResponse(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  return InteractWeights(fields, "moods", out, problem);
}

bool InteractAnimalResponse(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  table::tableInteractResponses_s responses;
  responses.levels.resize(fields.Count("levels"));
  for (uint32_t i = 0; i < responses.levels.size(); ++i) {
    fields.Read(Fields::Item("levels", i, "responses"), responses.levels[i].responses);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(responses)) + BytesOf(responses.levels);
  return fields.Give(std::move(responses), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"interact animal action", InteractAnimalAction},
    {"interact helper response", InteractHelperResponse},
    {"interact animal response", InteractAnimalResponse},
};

}  // namespace

std::span<const MiscKind> MiscKindsTable() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
