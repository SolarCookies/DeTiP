// The pip loader: a pip asset (aid_pip_<name>), installed as content/pip/<name>.json by the installer's pip converter
// (install/converters/pip.cpp, docs/native_install.md 10.4), given to the game as the native record
// ui::uiPipAsset_s (game/ui/ui_xui/ui_xui_ds/ui_xui_ds_pip_types.h): its items in order, each its type and its type's
// members read by name, then an end item. The pip scene shows the items one after another; the character and mail
// alerts take the first text.
//
// The json's "items": each {"type": <Movie, Text, Choice, Cutscene or Money>, <its members>}: movie for a Movie; loc,
// wildcard, journalPage, cue and speaker for a Text; loc, buttonLoc, kind, focus, stats (three) and cue for a Choice;
// cutscene (an asset of the install, 16 hex digits or empty), cue, volume, overlay and binoculars for a Cutscene; loc,
// labelLoc, showFunds, showTotal, amount and cue for Money. Text fits its 128 byte member with its zero. An item of
// another type, one lacking a member, or a choice of a kind the pip scene has no buttons for, is refused, naming it.

#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/ui/ui_xui/ui_xui_ds/ui_xui_ds_pip_types.h"

namespace detip::native::assets {

namespace {

using ui::uiPipAsset_s;
using ui::uiPipItem_s;

// The item types by their names in the json (the end item is not written there).
struct ItemType {
  std::string_view name;
  int32_t type;
};
constexpr ItemType kItemTypes[] = {
    {"Movie", ui::kPipItemMovie},
    {"Text", ui::kPipItemText},
    {"Choice", ui::kPipItemChoice},
    {"Cutscene", ui::kPipItemCutscene},
    {"Money", ui::kPipItemMoney},
};

// The members of an item of its type.
void ReadItem(records::Json& fields, const Index& index, size_t at, uiPipItem_s& item) {
  switch (item.type) {
    case ui::kPipItemMovie:
      fields.Read("movie", item.movie.movie);
      break;
    case ui::kPipItemText:
      fields.Read("loc", item.text.loc);
      fields.Read("wildcard", item.text.wildcard);
      fields.Read("journalPage", item.text.journalPage);
      fields.Read("cue", item.text.cue);
      fields.Read("speaker", item.text.speaker);
      break;
    case ui::kPipItemChoice:
      fields.Read("loc", item.choice.loc);
      fields.Read("buttonLoc", item.choice.buttonLoc);
      fields.Read("kind", item.choice.kind);
      fields.Read("focus", item.choice.focus);
      fields.Read("stats", item.choice.stats);
      fields.Read("cue", item.choice.cue);
      if (item.choice.kind >= ui::kPipChoiceKinds) {
        fields.Refuse(std::format("item {}: a choice of kind {}, the pip scene has {}", at, item.choice.kind, ui::kPipChoiceKinds));
      }
      break;
    case ui::kPipItemCutscene:
      fields.Aid("cutscene", index, item.cutscene.cutscene);
      fields.Read("cue", item.cutscene.cue);
      fields.Read("volume", item.cutscene.volume);
      fields.Read("overlay", item.cutscene.overlay);
      fields.Read("binoculars", item.cutscene.binoculars);
      break;
    case ui::kPipItemMoney:
      fields.Read("loc", item.money.loc);
      fields.Read("labelLoc", item.money.labelLoc);
      fields.Read("showFunds", item.money.showFunds);
      fields.Read("showTotal", item.money.showTotal);
      fields.Read("amount", item.money.amount);
      fields.Read("cue", item.money.cue);
      break;
    default:
      break;
  }
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  uiPipAsset_s asset;
  const nlohmann::json* items = fields.List(document, "items");
  for (size_t i = 0; items != nullptr && i < items->size(); ++i) {
    fields.Begin((*items)[i], std::format("item {}", i));
    const std::string type = fields.Text("type");
    uiPipItem_s& item = asset.items.emplace_back();
    for (const ItemType& known : kItemTypes) {
      if (type == known.name) {
        item.type = known.type;
      }
    }
    if (item.type == ui::kPipItemEnd) {
      if (!type.empty()) {
        fields.Refuse(std::format("item {}: \"{}\" is not a pip item type (Movie, Text, Choice, Cutscene or Money)", i, type));
      }
      continue;
    }
    ReadItem(fields, request.index, i, item);
  }
  asset.items.emplace_back();  // the end item
  const uint32_t bytes = static_cast<uint32_t>(sizeof(asset)) + records::BytesOf(asset.items);
  return fields.Give(std::move(asset), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderPip;
const Loader kLoaderPip{
    .type = "pip",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
