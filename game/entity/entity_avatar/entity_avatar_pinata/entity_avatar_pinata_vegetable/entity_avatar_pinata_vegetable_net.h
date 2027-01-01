#pragma once

// entity_avatar_pinata_vegetable_net, native: what the vegetable's three create messages share (stage 1
// entity_avatar_support2.h's vegetable namespace): the nine entries packed and unpacked with the lifespan after them,
// and the fields a digital object create sets; and what the net sync files call that has no native version yet. The net
// sync files need no scene, so they take the pinata avatar's net sync sets, the live sessions and the net packs from
// entity_avatar_pending.h (through entity_avatar_pinata_produce_net.h).

#include <cstdint>
#include <cstring>

#include "game/avatar/avatar.h"
#include "game/bif/bif.h"
#include "game/bif/bif_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_net.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::plant {

struct plantLifespanSync_s;  // the lifespan a create message carries (entity_avatar_pinata_bifplant_create.h)

}  // namespace detip::native::entity::plant

namespace detip::native::bif {

// The lifespan's net sync packers (not native yet: bif.h), live, version 1 and version 2. (As in
// entity_avatar_pinata_bifplant_pending.h.)
void bifLifespanNetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
void bifLifespanNetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV1NetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV1NetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV2NetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV2NetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);

}  // namespace detip::native::bif

namespace detip::native::game {

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists. (As
// in entity_avatar_pinata_bifplant_pending.h.)
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::game

namespace detip::native::libcmt {

// strncat_s(dst, size, src, count) (sub_82ADE8C8): the guest CRT's. (As in asset_pending.h.)
int32_t strncat_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::net {

// netPackDOV1PinataCompressCarryingCursor(avatar, buffer, offset) (sub_824F93D8): when a cursor carries the avatar, the
// cursor's session key written at *offset, which moves past it.
void netPackDOV1PinataCompressCarryingCursor(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);

}  // namespace detip::native::net

namespace detip::native::platform::online {

// The pinata avatar's create packs (0x83DBD588 live, 0x83DBD568 version 1, 0x83DBD578 version 2; stage 1's vegetable
// files call them the lifespan's) and the vegetable's own packs, nine entries each (0x83DBDB08 live, 0x83DBDAE8 version
// 1, 0x83DBDAF8 version 2), and the live messages' session key pack (the outbox buffers' list at 0x83D3C88C, +908).
// Read inline. (The first as in entity_avatar_pinata_bifplant_pending.h, the last as in entity_avatar_pinata_home_net.h.)
netPackInst_s* netPackPinataAvatarGetCreatePack(uint32_t version);
netPackInst_s* netPackPinataGetVegetablePack(uint32_t version);
netPackInst_s* liveMsgsGetSessionKeyPack();

}  // namespace detip::native::platform::online

namespace detip::native::support {

// supportPinataMsg_Send_AbilityModify(target, ability, state) (sub_82588BF8, native in support_pinata_msg.h, which
// cannot sit beside game/avatar/avatar_pending.h).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);

}  // namespace detip::native::support

namespace detip::native::entity::vegetable_net {

using avatar::avatarInst_s;
using platform::online::netPackInst_s;

using LifespanToFunc = void (*)(bif::bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
using LifespanFromFunc = void (*)(plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);

inline constexpr float kBigScale = 0.5f;  // 0x820CC70C: a health above it sends the big flag

// The nine entries, written at *offset, which then moves past the pack, and the lifespan after them.
inline void PackCreate(netPackInst_s* pack, LifespanToFunc lifespanTo, avatarInst_s* veg, uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  platform::online::netPackInstCompressTo(pack, buffer, &part->mode, 0, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->wantedMode, 1, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->nextWantedMode, 2, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->prevMode, 3, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->matureValueScale, 4, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->oldValueScale, 5, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->maturity, 6, *offset);
  const uint32_t big = part->health > kBigScale ? 1u : 0u;
  platform::online::netPackInstCompressTo(pack, buffer, &big, 7, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->size, 8, *offset);
  *offset += produce_net::PackBits(pack);
  lifespanTo(part->lifespan, buffer, offset);
}

// The same read into the create params (the big flag, maturity and size where each version keeps them); the lifespan is
// marked present.
inline void UnpackCreate(netPackInst_s* pack, LifespanFromFunc lifespanFrom, entityAvatarPinataVegetableCreatePart_s* part, uint32_t* big, int32_t* maturity, int32_t* size, const uint8_t* buffer, uint32_t* offset) {
  platform::online::netPackInstCompressFrom(pack, buffer, &part->mode, 0, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &part->wantedMode, 1, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &part->nextWantedMode, 2, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &part->prevMode, 3, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &part->matureValueScale, 4, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &part->oldValueScale, 5, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, maturity, 6, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, big, 7, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, size, 8, *offset);
  *offset += produce_net::PackBits(pack);
  part->hasLifespan = 1;
  lifespanFrom(reinterpret_cast<plant::plantLifespanSync_s*>(&part->lifespan), buffer, offset);
}

// The size added to an anim name ("120", "150" or "200").
inline void AppendSize(entityAvatarPinataVegetableInst_s* part, int32_t size) {
  static constexpr const char* kSizeNames[] = {"120", "150", "200"};
  if (size >= 1 && size <= 3) {
    libcmt::strncat_s(part->landAnim, kVegetableAnimNameSize, kSizeNames[size - 1], kVegetableAnimNameSize - 1);
  }
}

// The lifespan's sent times, mode and mode before put on the vegetable's lifespan.
inline void SetLifespan(entityAvatarPinataVegetableInst_s* part, const entityAvatarPinataVegetableLifespanSync_s& sync) {
  bif::bifLifespan_s* lifespan = part->lifespan;
  lifespan->timeUntilOldAge = sync.timeUntilOldAge;
  lifespan->timeUntilDieing = sync.timeUntilDieing;
  lifespan->timeUntilDead = sync.timeUntilDead;
  lifespan->excludedSurfaceTime = sync.excludedSurfaceTime;
  lifespan->mode = sync.mode;
  lifespan->prevMode = sync.prevMode;
}

// The anim of the vegetable's land anim name started from its anim table (when it has one and the anim is there).
inline void PlayLandAnim(avatarInst_s* veg) {
  if (veg->_anim.table.get() == nullptr) {
    return;
  }
  const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(veg, VegetableOf(veg)->landAnim, nullptr);
  if (entry != nullptr) {
    avatar::avatarAnimTableSetAnimFromExternTableEntry(veg, veg->_anim.table, entry);
  }
}

// What the digital object creates do with a vegetable made from the params in `scene`: a food source of the scene's
// garden, its mode (through mode 6 first when its wanted, next wanted or previous mode is 6), its fields and health,
// its size added to its anim name and that anim started (unless it is growing), its juice value, and its lifespan's
// times.
inline void CreateExecuteFields(avatarInst_s* veg, const entityAvatarPinataVegetableDOCreatePart_s* params, app::appScene_s* scene) {
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  const entityAvatarPinataVegetableCreatePart_s& sent = params->part;
  entityAvatarPinataVegetableInsertFoodSource(veg, scene);
  if (sent.nextWantedMode == kVegetableModeRotten || sent.prevMode == kVegetableModeRotten || sent.wantedMode == kVegetableModeRotten) {
    _entityAvatarPinataVegetableSetMode(veg, kVegetableModeRotten);
  }
  _entityAvatarPinataVegetableSetMode(veg, sent.mode);
  part->wantedMode = sent.wantedMode;
  part->nextWantedMode = sent.nextWantedMode;
  part->prevMode = sent.prevMode;
  part->maturity = params->maturity;
  part->health = params->big != 0 ? 1.0f : 0.0f;
  static_cast<pinatajuice::pinatajuiceInst_s*>(veg->_teamData.get())->health = part->health;
  part->size = params->size;
  AppendSize(part, params->size);
  if (sent.mode != kVegetableModeGrowing) {
    PlayLandAnim(veg);
  }
  part->oldValueScale = sent.oldValueScale;
  part->matureValueScale = sent.matureValueScale;
  entityAvatarPinataVegetableSetJuiceValue(veg);
  SetLifespan(part, sent.lifespan);
}

}  // namespace detip::native::entity::vegetable_net
