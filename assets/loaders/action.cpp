// The action loader: an action asset (what an actor or a screen lets the player do), installed as
// content/action/<name>.json by the installer's action converter (install/converters/action.cpp,
// docs/native_install.md 10.4, Action), given to the game as the action module's record of its kind
// (game/action/action_inst.h):
//
//   "kind": "abilities"   an actionAbilities_s: "canDo", a whole number by the name of every action command
//   "kind": "list"        an actionList_s: "actions", by the name of every pad button {"command", "trigger", "enabled",
//                         "modified"}, the command and trigger by name (or a number past the names, as one retail list
//                         has)
//   "kind": "interface"   an actionInterfaceAids_s: "lists", by the name of every context the action list asset's name
//                         (16 hex digits for an aid no asset of the install has, empty for none)
//
// Every name of its table must be there: a json lacking one is refused naming every one it lacks; a value that does
// not fit, a name of no command or trigger, or a kind that is none is refused naming it. The pinata juice and the UI
// scenes copy the records into their own tables.

#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/action/action_inst.h"

namespace detip::native::assets {

namespace {

namespace act = action;
using nlohmann::json;

// Reads the members of one table of a json object by the table's names, noting every name it lacks and the first value
// that does not fit.
class Fill {
 public:
  Fill(const Index& index, std::vector<std::string>& missing, std::string& error) : index_(index), missing_(missing), error_(error) {}

  // The object of a field of the document ("canDo"), refused when it is no object.
  const json* Object(const json& parent, std::string_view name) {
    const auto found = parent.find(std::string(name));
    if (found == parent.end() || !found->is_object()) {
      Bad(name, "not an object");
      return nullptr;
    }
    return &*found;
  }

  // A member of an object by its name, noted when missing.
  const json* Need(const json& object, std::string_view where, std::string_view name) {
    const auto found = object.find(std::string(name));
    if (found == object.end()) {
      missing_.push_back(std::format("{} \"{}\"", where, name));
      return nullptr;
    }
    return &*found;
  }

  // A whole number of 32 bits, signed or not.
  template <typename T>
  void Word(const json* value, std::string_view name, T& out) {
    if (value == nullptr) {
      return;
    }
    if (!value->is_number_integer() || value->get<int64_t>() < INT32_MIN || value->get<int64_t>() > UINT32_MAX) {
      Bad(name, "not a whole number of 32 bits");
      return;
    }
    out = static_cast<T>(value->get<int64_t>());
  }

  // An enum value: one of names, or a whole number past them.
  template <size_t N>
  void Enum(const json* value, std::string_view name, const char* const (&names)[N], int32_t& out) {
    if (value == nullptr) {
      return;
    }
    if (value->is_number_integer()) {
      Word(value, name, out);
      return;
    }
    if (value->is_string()) {
      for (size_t i = 0; i < N; ++i) {
        if (value->get_ref<const std::string&>() == names[i]) {
          out = static_cast<int32_t>(i);
          return;
        }
      }
    }
    Bad(name, "no name of its kind");
  }

  // An asset id: the eight bytes native modules keep, zero for an empty name.
  void Aid(const json* value, std::string_view name, uint8_t* out) {
    if (value == nullptr) {
      return;
    }
    uint64_t aid = 0;
    const bool text = value->is_string();
    const bool empty = text && value->get_ref<const std::string&>().empty();
    if (!text || (!empty && !records::ParseAid(value->get_ref<const std::string&>(), index_, &aid))) {
      Bad(name, "not an asset of the install or 16 hex digits");
    }
    records::StoreAid(out, aid);
  }

  void Bad(std::string_view name, std::string_view why) {
    if (error_.empty()) {
      error_ = std::format("\"{}\": {}", name, why);
    }
  }

 private:
  const Index& index_;
  std::vector<std::string>& missing_;
  std::string& error_;
};

void FillAbilities(Fill& f, const json& document, act::actionAbilities_s& out) {
  if (const json* canDo = f.Object(document, "canDo")) {
    for (uint32_t c = 0; c < act::kActionCommands; ++c) {
      f.Word(f.Need(*canDo, "canDo", act::kActionCommandNames[c]), act::kActionCommandNames[c], out.entries[c].canDo);
    }
  }
}

void FillList(Fill& f, const json& document, act::actionList_s& out) {
  const json* actions = f.Object(document, "actions");
  for (uint32_t b = 0; actions != nullptr && b < act::kActionButtons; ++b) {
    const json* action = f.Need(*actions, "actions", act::kActionButtonNames[b]);
    if (action == nullptr) {
      continue;
    }
    const std::string where = std::format("actions \"{}\"", act::kActionButtonNames[b]);
    act::actionInst_s& inst = out.actions[b];
    f.Enum(f.Need(*action, where, "command"), "command", act::kActionCommandNames, inst.command);
    f.Enum(f.Need(*action, where, "trigger"), "trigger", act::kActionTriggerNames, inst.trigger);
    f.Word(f.Need(*action, where, "enabled"), "enabled", inst.enabled);
    f.Word(f.Need(*action, where, "modified"), "modified", inst.modified);
  }
}

void FillInterface(Fill& f, const json& document, act::actionInterfaceAids_s& out) {
  if (const json* lists = f.Object(document, "lists")) {
    for (uint32_t c = 0; c < act::kActionContexts; ++c) {
      f.Aid(f.Need(*lists, "lists", act::kActionContextNames[c]), act::kActionContextNames[c], out.lists[c]);
    }
  }
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const json document = json::parse(content.Text(), nullptr, false);
  if (document.is_discarded() || !document.is_object() || !document.contains("kind") || !document["kind"].is_string()) {
    *problem = request.file.string() + " is not an action json (kind)";
    return false;
  }
  const std::string& kind = document["kind"].get_ref<const std::string&>();
  std::vector<std::string> missing;
  std::string error;
  Fill fill(request.index, missing, error);
  act::actionAbilities_s abilities{};
  act::actionList_s list{};
  act::actionInterfaceAids_s lists{};
  if (kind == "abilities") {
    FillAbilities(fill, document, abilities);
  } else if (kind == "list") {
    FillList(fill, document, list);
  } else if (kind == "interface") {
    FillInterface(fill, document, lists);
  } else {
    *problem = std::format("{}: \"kind\" is \"{}\", not abilities, list or interface", request.file.string(), kind);
    return false;
  }
  if (!missing.empty()) {
    std::string names;
    for (const std::string& item : missing) {
      names += std::format("{}{}", names.empty() ? "" : ", ", item);
    }
    *problem = std::format("{} lacks {}", request.file.string(), names);
    return false;
  }
  if (!error.empty()) {
    *problem = std::format("{}: {}", request.file.string(), error);
    return false;
  }
  if (kind == "abilities") {
    return records::Give(std::move(abilities), sizeof(abilities), out, problem);
  }
  if (kind == "list") {
    return records::Give(std::move(list), sizeof(list), out, problem);
  }
  return records::Give(std::move(lists), sizeof(lists), out, problem);
}

}  // namespace

extern const Loader kLoaderAction;
const Loader kLoaderAction{
    .type = "action",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
