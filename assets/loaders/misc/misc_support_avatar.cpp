// The misc loader's kinds of the avatar squash and wobble (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/support/support_pinata_avatar_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

void SquashCore(Fields& fields, const char* group, support::supportPinataAvatarSquashCore_s& core) {
  fields.Read(Fields::Item(group, 0, "scale"), core.scale);
  fields.Read(Fields::Item(group, 0, "duration"), core.duration);
  fields.Read(Fields::Item(group, 0, "unknown_08"), core.unknown_08);
}

bool AvatarSquash(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  support::supportPinataAvatarSquashAsset_s squash{};
  fields.Read("intoCorePoints", squash.intoCorePoints);
  SquashCore(fields, "intoCore", squash.intoCore);
  fields.Read("loopCorePoints", squash.loopCorePoints);
  SquashCore(fields, "loopCore", squash.loopCore);
  fields.Read("outOfCorePoints", squash.outOfCorePoints);
  SquashCore(fields, "outOfCore", squash.outOfCore);
  fields.Text("fxName", squash.fxName);
  return fields.Give(std::move(squash), sizeof(squash), out, problem);
}

bool AvatarWobble(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  support::supportPinataAvatarPosWobble_s wobble{};
  fields.Read("points", wobble.points);
  fields.Read("duration", wobble.duration);
  fields.Read("scale", wobble.scale);
  fields.Read("rise", wobble.rise);
  fields.Read("wobbleTimer", wobble.wobbleTimer);
  float originalWp[3] = {};
  fields.Read("originalWp", originalWp);
  wobble.originalWp.x = originalWp[0];
  wobble.originalWp.y = originalWp[1];
  wobble.originalWp.z = originalWp[2];
  return fields.Give(std::move(wobble), sizeof(wobble), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"avatar squash", AvatarSquash},
    {"avatar wobble", AvatarWobble},
};

}  // namespace

std::span<const MiscKind> MiscKindsSupportAvatar() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
