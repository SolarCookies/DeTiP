// The misc loader's kinds of the avatar ui (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer
// to, from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_game_avatar_types.h"

namespace detip::native::assets::misc {

namespace {

using records::Fields;

bool AvatarParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiGameAvatarParams_s params{};
  fields.Read("renameCheer", params.renameCheer);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"ui avatar params", AvatarParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiAvatar() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
