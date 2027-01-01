#pragma once

// entity_avatar_pinata_bud_net, native: what the bud's create messages share (stage 1 entity_avatar_pinata_bud_create.h):
// the bud's part packed and unpacked through a version's packs, and a digital object create executed; and what the net
// sync files call that has no native version yet. The net sync files need no scene, so they take the pinata avatar's
// net sync sets, the live sessions and the net packs from entity_avatar_pending.h (through
// entity_avatar_pinata_produce_net.h); the food source is read and switched off through the class's native only calls.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/bif/bif_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_net.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"

namespace detip::native::game {

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists. (As
// in entity_avatar_pinata_bifplant_pending.h.)
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::game

namespace detip::native::net {

// netPackPinataCompressXUIDTo(buffer, xuid, bit) and netPackPinataCompressXUIDFrom(buffer, xuid, bit): an eight byte
// value (an asset id read as one) written or read; the bits it took. (As in
// entity_scenecontrol_pinata_netsync_pending.h.)
uint32_t netPackPinataCompressXUIDTo(uint8_t* buffer, uint64_t xuid, uint32_t bit);
uint32_t netPackPinataCompressXUIDFrom(const uint8_t* buffer, uint64_t* xuid, uint32_t bit);

}  // namespace detip::native::net

namespace detip::native::platform::online {

// netPackDOV1PinataCompressBoolTo(buffer, flag, extraOffset) (sub_824F9308) and netPackDOV1PinataCompressBoolFrom(buffer,
// flag, extraOffset) (sub_824F9368): a flag written or read; the bits it took. (As in
// entity_avatar_pinata_egg_pending.h.) netPackCommonAvatarFrom(buffer, id, extraOffset, global) (sub_822228D0): an
// object's game id read; the bits read. (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t netPackDOV1PinataCompressBoolTo(uint8_t* buffer, uint32_t flag, uint32_t extraOffset);

// The bud's packs, set up by the pinata net code: each version's modes pack (one entry, sent four times) and values
// pack (six entries) (0x83DBD700 and +16 live, 0x83DBD6C0 and +16 version 1, 0x83DBD6E0 and +16 version 2), and the
// game id pack version 1 sends the parent's uid through (0x83DBE330, before the pinata pack workspace). Read inline.
netPackInst_s* netPackPinataGetBudModesPack(uint32_t version);
netPackInst_s* netPackPinataGetBudValuesPack(uint32_t version);
netPackInst_s* netPackPinataGetGameIdPack();

}  // namespace detip::native::platform::online

namespace detip::native::scene {

// scenePinataFoodSourceNetSyncCompressTo(buffer, offset, has, enabled) (sub_8253FF88): a food source's two flags written
// at *offset, which moves past them. (Native in game/scene/scene_pinata_foodsource.h, which cannot sit beside
// game/avatar/avatar_pending.h.)
void scenePinataFoodSourceNetSyncCompressTo(uint8_t* buffer, uint32_t* offset, uint32_t first, uint32_t second);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataMsg_Send_GetBifPartByUid(target, uid) (sub_82588238, native in support_pinata_msg.h, which cannot sit
// beside game/avatar/avatar_pending.h): the bif part of a uid on the plant or tree.
bif::bifPartInst_s* supportPinataMsg_Send_GetBifPartByUid(avatar::avatarInst_s* target, uint32_t uid);

}  // namespace detip::native::support

namespace detip::native::entity::bud_net {

using avatar::avatarInst_s;
using platform::online::netPackInst_s;

// The pinata pack workspace's uid pack (+384), which the live and version 2 messages send the parent's uid through.
inline constexpr uint32_t kPackUid = 384;
inline constexpr uint32_t kValueCount = 6;

// A version's packs: the modes, the values and the parent's uid.
struct CreatePacks {
  const netPackInst_s* modes;
  const netPackInst_s* values;
  const netPackInst_s* uid;
};

// The bits of a create message: the modes pack four times, the values and two flag bits, and the parent's uid and game
// id when it is sent.
inline uint32_t CreateBits(const CreatePacks& packs, bool onParent) {
  const uint32_t size = (produce_net::PackBits(packs.modes) << 2) + produce_net::PackBits(packs.values) + 2u;
  if (!onParent) {
    return size;
  }
  return produce_net::EntryBits(packs.uid, 0) + size + produce_net::kGameIdBits;
}

// Whether a digital object message sends the bud's parent: its net sync still new (+76, kNetSyncNew) and a parent.
inline bool SendsParent(const avatarInst_s* bud) {
  return (bud->objectInstance._netsync.properties & obj::kNetSyncNew) != 0 && BudOf(bud)->owner.get() != nullptr;
}

// The bud's part of a create message packed at *offset: its modes, its values (its timer, initial scale, its colour
// display's target's blend time, origin and target, and whether it is sent on its parent), its food source
// (`packFoodSource`, given whether it has one and whether that is on), and for a bud on its parent the part's uid and the
// plant's game id.
template <typename FoodSource>
void PackCreate(const CreatePacks& packs, avatarInst_s* bud, uint8_t* buffer, uint32_t* offset, bool onParent, FoodSource packFoodSource) {
  entityAvatarPinataBudInst_s* part = BudOf(bud);
  const bif::bifColourDisp_s* disp = part->colourDisp;
  const uint32_t target = disp->targetReason;
  const int32_t modes[4] = {part->mode, part->wantedMode, part->nextWantedMode, part->prevMode};
  const uint32_t flag = onParent ? 1u : 0u;
  const float timer = part->timer;
  const float initialScale = part->initialScale;
  const float blend = disp->spec.reasons[target].blendTime;
  const uint32_t origin = disp->originReason;
  const void* const values[kValueCount] = {&timer, &initialScale, &blend, &origin, &target, &flag};
  for (const int32_t& mode : modes) {
    platform::online::netPackInstCompressTo(packs.modes, buffer, &mode, 0, *offset);
    *offset += produce_net::PackBits(packs.modes);
  }
  for (uint32_t i = 0; i < kValueCount; ++i) {
    platform::online::netPackInstCompressTo(packs.values, buffer, values[i], i, *offset);
  }
  *offset += produce_net::PackBits(packs.values);
  uint32_t has = 0;
  uint32_t enabled = 0;
  entityAvatarPinataBudGetFoodSourceState(bud, &has, &enabled);
  packFoodSource(has, enabled);
  if (flag == 0) {
    return;
  }
  bif::bifPartInst_s* owner = BudPart(part->owner);
  const uint32_t uid = owner->uid;
  platform::online::netPackInstCompressTo(packs.uid, buffer, &uid, 0, *offset);
  *offset += produce_net::EntryBits(packs.uid, 0);
  net::netPackCommonAvatarTo(buffer, &owner->owner->objectInstance._id.complete, *offset, 1u);
  *offset += produce_net::kGameIdBits;
}

// The bud's part of a create message unpacked from *offset into the params' part, as PackCreate packed it; the food
// source's two flags are read by `unpackBool(buffer, field, offset)`, which returns the bits it took.
template <typename UnpackBool>
void UnpackCreate(const CreatePacks& packs, entityAvatarPinataBudCreatePart_s* part, const uint8_t* buffer, uint32_t* offset, UnpackBool unpackBool) {
  int32_t* const modes[4] = {&part->mode, &part->wantedMode, &part->nextWantedMode, &part->prevMode};
  void* const values[kValueCount] = {&part->timer, &part->initialScale, &part->colourBlend, &part->colourOrigin, &part->colourTarget, &part->onParent};
  for (int32_t* mode : modes) {
    platform::online::netPackInstCompressFrom(packs.modes, buffer, mode, 0, *offset);
    *offset += produce_net::PackBits(packs.modes);
  }
  for (uint32_t i = 0; i < kValueCount; ++i) {
    platform::online::netPackInstCompressFrom(packs.values, buffer, values[i], i, *offset);
  }
  *offset += produce_net::PackBits(packs.values);
  *offset += unpackBool(buffer, &part->hasFoodSource, *offset);
  *offset += unpackBool(buffer, &part->foodSourceOn, *offset);
  if (static_cast<int32_t>(part->onParent) == 0) {
    return;
  }
  platform::online::netPackInstCompressFrom(packs.uid, buffer, &part->parentUid, 0, *offset);
  *offset += produce_net::EntryBits(packs.uid, 0);
  net::netPackCommonAvatarFrom(buffer, &part->parentId, *offset, 1u);
  *offset += produce_net::kGameIdBits;
}

// The food source a created bud gets in `scene` when it had one, taken off its cube unless it was on.
inline void CreateFoodSource(avatarInst_s* bud, const entityAvatarPinataBudCreatePart_s* part, app::appScene_s* scene) {
  if (part->hasFoodSource == 0) {
    return;
  }
  entityAvatarPinataBudCreateFoodSource(bud, scene);
  if (part->foodSourceOn == 0) {
    entityAvatarPinataBudDisableFoodSource(bud);
  }
}

// Modes a created bud keeps (9, 12 and 13); any other is set again from 0.
inline bool KeepsMode(int32_t mode) {
  return mode == kBudModeWobbling || mode == kBudModeSquashed || mode == kBudModeEaten;
}

// A bud's digital object create executed: a bud on a parent waits until the parent's owner is found here (null until
// then); the pinata avatar is made by `create`; its food source; a bud not on a parent takes its modes, timer, initial
// scale and colour display from the params. Returns the bud, or null.
template <typename Create>
obj::objInst_s* CreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const entityAvatarPinataBudCreatePart_s* part, Create create, app::appScene_s* scene) {
  if (static_cast<int32_t>(part->onParent) != 0 && game::gameIdFindOwner(&part->parentId, 1, 1) == nullptr) {
    return nullptr;
  }
  obj::objInst_s* made = create(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* bud = avatar_support::AsAvatar(made);
  CreateFoodSource(bud, part, scene);
  if (static_cast<int32_t>(part->onParent) != 0) {
    return made;
  }
  entityAvatarPinataBudInst_s* own = BudOf(bud);
  own->nextWantedMode = part->nextWantedMode;
  own->wantedMode = part->wantedMode;
  own->prevMode = part->prevMode;
  const int32_t mode = part->mode;
  own->mode = mode;
  if (!KeepsMode(mode)) {
    own->mode = kBudModeNone;
    _entityAvatarPinataBudInstSetMode(bud, static_cast<uint32_t>(mode));
  }
  bif::bifColourDisp_s* disp = own->colourDisp;
  own->timer = part->timer;
  own->initialScale = part->initialScale;
  disp->blendTimer = part->colourBlend;
  disp->originReason = part->colourOrigin;
  disp->targetReason = part->colourTarget;
  return made;
}

}  // namespace detip::native::entity::bud_net
