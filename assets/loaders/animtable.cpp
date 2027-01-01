// The animtable loader: an anim table asset (aid_animtable_<name>), installed as content/animtable/<name>.json by the
// installer's animtable converter (install/converters/animtable.cpp, docs/native_install.md 10.4), given to the
// game as the native record anim::animTableAsset_s (game/anim/anim_types.h): its entries and aliases in order, each
// member read by the beta PDB's name. supportPinataAnimTableGetReference builds a tag's runtime table from it.
//
// The json's "entries" (label, animName, eventTableName, animDuration, cycleStart, tweenTime, fadeTime, playMode,
// terminateMode, blendMode, stream) and "aliases" (label, aliasedTo). An entry lacking a member, text longer than its
// array holds, or entries not sorted by label (the game finds them by binary search) are refused, naming them.

#include <cstring>
#include <format>
#include <string>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/anim/anim_types.h"

namespace detip::native::assets {

namespace {

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  anim::animTableAsset_s table;
  const nlohmann::json* entries = fields.List(document, "entries");
  for (size_t i = 0; entries != nullptr && i < entries->size(); ++i) {
    fields.Begin((*entries)[i], std::format("entry {}", i));
    anim::animTableAssetEntry_s& entry = table.entries.emplace_back();
    fields.Read("label", entry.label);
    fields.Read("animName", entry.animName);
    fields.Read("eventTableName", entry.eventTableName);
    fields.Read("animDuration", entry.animDuration);
    fields.Read("cycleStart", entry.cycleStart);
    fields.Read("tweenTime", entry.tweenTime);
    fields.Read("fadeTime", entry.fadeTime);
    fields.Read("playMode", entry.playMode);
    fields.Read("terminateMode", entry.terminateMode);
    fields.Read("blendMode", entry.blendMode);
    fields.Read("stream", entry.stream);
    if (i > 0 && std::strcmp(table.entries[i - 1].label, entry.label) > 0) {
      fields.Refuse(std::format("entry {} (\"{}\") comes after \"{}\": the entries must be sorted by label", i, entry.label, table.entries[i - 1].label));
    }
  }
  const nlohmann::json* aliases = fields.List(document, "aliases");
  for (size_t i = 0; aliases != nullptr && i < aliases->size(); ++i) {
    fields.Begin((*aliases)[i], std::format("alias {}", i));
    anim::animTableAlias_s& alias = table.aliases.emplace_back();
    fields.Read("label", alias.label);
    fields.Read("aliasedTo", alias.aliasedTo);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table) + table.entries.size() * sizeof(anim::animTableAssetEntry_s) + table.aliases.size() * sizeof(anim::animTableAlias_s));
  return fields.Give(std::move(table), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderAnimtable;
const Loader kLoaderAnimtable{
    .type = "animtable",
    .load = Load,
};

}  // namespace detip::native::assets
