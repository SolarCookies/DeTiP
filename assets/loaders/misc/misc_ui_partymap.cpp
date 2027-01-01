// The misc loader's kinds of the photos slideshow and the vision card upload menu (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool PhotosSlideshowParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiPhotosSlideshowResource_s resource{};
  fields.Aid("defaultAid", resource.defaultAid);
  fields.Aid("unusedAid", resource.unusedAid);
  for (uint32_t i = 0; i < 6; ++i) {
    fields.Aid("aids", resource.aids[i], i);
  }
  for (uint32_t i = 0; i < 4; ++i) {
    fields.Aid("pipAids", resource.pipAids[i], i);
  }
  fields.Read("stepInterval", resource.stepInterval);
  return fields.Give(std::move(resource), sizeof(resource), out, problem);
}

bool UploadVisionCardMenuParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiPhotosUploadVisionCardMenuParams_s params{};
  fields.Aid("giftConfirm", params.giftConfirm);
  fields.Aid("shareConfirm", params.shareConfirm);
  fields.Aid("notEnoughMoney", params.notEnoughMoney);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"ui photos slideshow params", PhotosSlideshowParams},
    {"ui upload vision card menu params", UploadVisionCardMenuParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiPartyMap() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
