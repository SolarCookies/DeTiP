// The statetable loader: a state table (aid_statetable_<name>), installed as content/statetable/<name>.json by the
// installer's statetable converter (install/converters/statetable.cpp, docs/native_install.md 10.4), given to
// the game as the native record of game/actor/actor_body_types.h: its entries (actor::actorBodyStateTableEntry_s, the
// beta PDB's stateId, stateParamsName, moveParamsName and animLabel) in one block in the asset's order, ended by an
// entry of no stateId. The data assetManOpen gives is the first entry; the body counts the entries up to the end entry
// and finds a state's by a binary search of the names.
//
// The json's "entries": each {"stateId", "stateParamsName", "moveParamsName", "animLabel"}, text that fits its member
// with its terminating zero. An entry lacking a member, or one of no stateId (which would end the table early), is
// refused, naming it.

#include <format>
#include <string>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body_types.h"

namespace detip::native::assets {

namespace {

using actor::actorBodyStateTableEntry_s;

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  const nlohmann::json* list = fields.List(document, "entries");
  const size_t count = list != nullptr ? list->size() : 0;
  actorBodyStateTableEntry_s* entries = NewArray<actorBodyStateTableEntry_s>(count + 1);  // and the end entry
  if (entries == nullptr) {
    *problem = "out of memory";
    return false;
  }
  for (size_t i = 0; i < count; ++i) {
    actorBodyStateTableEntry_s& entry = entries[i];
    fields.Begin((*list)[i], std::format("entry {}", i));
    fields.Read("stateId", entry.stateId);
    fields.Read("stateParamsName", entry.stateParamsName);
    fields.Read("moveParamsName", entry.moveParamsName);
    fields.Read("animLabel", entry.animLabel);
    if (entry.stateId[0] == 0) {
      fields.Refuse(std::format("entry {}: an empty stateId would end the table", i));
    }
  }
  if (!fields.Clean(problem)) {
    DeleteArray(entries);
    return false;
  }
  out.kind = kKindRecords;
  out.data = entries;
  out.dataSize = static_cast<uint32_t>((count + 1) * sizeof(actorBodyStateTableEntry_s));
  out.release = [](void* data) { DeleteArray(static_cast<actorBodyStateTableEntry_s*>(data)); };
  out.blocks = OneBlock;  // one block from NewArray
  return true;
}

}  // namespace

extern const Loader kLoaderStatetable;
const Loader kLoaderStatetable{
    .type = "statetable",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
