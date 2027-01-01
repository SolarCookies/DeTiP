// The scripttable loader: a script table (aid_scripttable_<name>), installed as content/scripttable/<name>.json by the
// installer's scripttable converter (install/converters/scripttable.cpp, docs/native_install.md 10.4), given to
// the game as the native record of game/actor/actor_mind_types.h: its entries (actor::actorMindScriptTableEntry_s, a
// script's name and its asset) in one block in the asset's order, ended by an entry of no name. The data assetManOpen
// gives is the first entry; the mind counts the entries up to the end entry and finds a script by a binary search of the
// names.
//
// The json's "entries": each {"name", "scriptAid"}, text that fits its member with its terminating zero. An entry lacking
// a member, or one of no name (which would end the table early), is refused, naming it.

#include <format>
#include <string>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "core/native_alloc.h"
#include "game/actor/actor_mind_types.h"

namespace detip::native::assets {

namespace {

using actor::actorMindScriptTableEntry_s;

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  const nlohmann::json* list = fields.List(document, "entries");
  const size_t count = list != nullptr ? list->size() : 0;
  actorMindScriptTableEntry_s* entries = NewArray<actorMindScriptTableEntry_s>(count + 1);  // and the end entry
  if (entries == nullptr) {
    *problem = "out of memory";
    return false;
  }
  for (size_t i = 0; i < count; ++i) {
    actorMindScriptTableEntry_s& entry = entries[i];
    fields.Begin((*list)[i], std::format("entry {}", i));
    fields.Read("name", entry.name);
    fields.Read("scriptAid", entry.scriptAid);
    if (entry.name[0] == 0) {
      fields.Refuse(std::format("entry {}: an empty name would end the table", i));
    }
  }
  if (!fields.Clean(problem)) {
    DeleteArray(entries);
    return false;
  }
  out.kind = kKindRecords;
  out.data = entries;
  out.dataSize = static_cast<uint32_t>((count + 1) * sizeof(actorMindScriptTableEntry_s));
  out.release = [](void* data) { DeleteArray(static_cast<actorMindScriptTableEntry_s*>(data)); };
  out.blocks = OneBlock;  // one block from NewArray
  return true;
}

}  // namespace

extern const Loader kLoaderScripttable;
const Loader kLoaderScripttable{
    .type = "scripttable",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
