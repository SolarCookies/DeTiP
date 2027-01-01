// The misc loader's kinds of the how to pages (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool HowToPages(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiJournalHowToPages_s pages;
  for (uint32_t i = 0; i < ui::kHowToPageCount; ++i) {
    fields.Read(Fields::Item("pages", i, "locText"), pages.pages[i].locText);
    fields.Read(Fields::Item("pages", i, "picture"), pages.pages[i].picture);
  }
  return fields.Give(std::move(pages), sizeof(pages), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"how to pages", HowToPages},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiHowTo() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
