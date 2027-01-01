// game_digitalobjects_crate, native: the part of the crate message handler (game_digitalobjects.cpp,
// gameDigitalObjectsLiveMessageHandler) that writes the placed crate's own fields. The crate's types and the live
// module's can not be seen in one file (pinataactor_types_pending.h and live_types.h both define the string verify),
// so the handler hands the crate here.

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/game/game_digitalobjects.h"

namespace detip::native::game {

namespace {

// The properties a crate placed by the host gets: placed by the host, and a gift too.
constexpr uint32_t kCratePlacedProperties = 0x2;
constexpr uint32_t kCratePlacedGiftProperties = 0x6;

}  // namespace

void gameDigitalObjectsStampPlacedCrate(avatar::avatarInst_s* crate, uint32_t gift, uint64_t senderId) {
  entity::entityAvatarPinataCrateInst_s* const own = entity::CrateOf(crate);
  own->properties = own->properties | (gift != 0 ? kCratePlacedGiftProperties : kCratePlacedProperties);
  entity::_entityAvatarPinataCrateInstSetMode(crate, entity::kCrateModeReceived);
  own->fromId = senderId;
}

}  // namespace detip::native::game
