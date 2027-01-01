#pragma once

// entity_avatar_pinata_sweet_net, native: what the sweet's and life sweet's net sync files share: the pinata pack
// workspace's sweet packs, the bits a pack takes, a pack written or read at an offset that then moves past it. It
// brings in entity_avatar_pending.h (the net packs and the pinata avatar's net syncs), so the files that call the
// native support messages do not include it.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet.h"
#include "game/support/support_pinata_sweet.h"
#include "game/tags/sweet_tags.h"

namespace detip::native::game {

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists. (As in
// entity_avatar_pinata_bifplant_pending.h.)
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::game

namespace detip::native::platform::online {

// The live messages' session key pack (the outbox buffers' list at 0x83D3C88C, +908). (As in
// entity_avatar_pinata_home_net.h.)
netPackInst_s* liveMsgsGetSessionKeyPack();

}  // namespace detip::native::platform::online

namespace detip::native::entity::sweet {

using platform::online::netPackInst_s;

// The pinata pack workspace's packs the sweets use: the juice value (+432), the extra tag pack (+464), the version 1
// (+5624), version 2 (+5656) and live (+5688) sweet packs.
inline netPackInst_s* ValuePack() {
  return platform::online::netPackPinataGetPack(432);
}

inline netPackInst_s* TagPack() {
  return platform::online::netPackPinataGetPack(464);
}

inline netPackInst_s* DOV1Pack() {
  return platform::online::netPackPinataGetPack(5624);
}

inline netPackInst_s* DOV2Pack() {
  return platform::online::netPackPinataGetPack(5656);
}

inline netPackInst_s* CreatePack() {
  return platform::online::netPackPinataGetPack(5688);
}

// The bits a pack instance takes, and those of its first entry.
inline uint32_t PackBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

inline uint32_t FirstEntryBits(const netPackInst_s* pack) {
  return pack->firstEntry[0].sizeInBits;
}

// A pack's first entry written or read at *offset, which then moves past the pack.
inline void PackAt(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t* offset) {
  platform::online::netPackInstCompressTo(pack, buffer, data, 0u, *offset);
  *offset += PackBits(pack);
}

inline void UnpackAt(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t* offset) {
  platform::online::netPackInstCompressFrom(pack, buffer, data, 0u, *offset);
  *offset += PackBits(pack);
}

// The tag of the avatar a sweet part belongs to.
inline int32_t SweetAvatarTag(const support::supportPinataAvatarSweet_s* sweet) {
  return sweet->avatar->_pinata.tag;
}

// Whether a tag's create messages carry the extra tag pack.
inline bool HasTagPack(int32_t tag) {
  return tags::IsGolfSweet(tag);
}

// The create handed to the scene the params' game id names (its key, the byte at +2), when that scene has a record.
inline void HandToScene(const obj::objNetSyncCreateParams_s* params) {
  avatar::netsync::avatarNetSyncScene_s* record = avatar::avatarNetSyncGetSceneFromParams(params->gameId.key);
  if (record != nullptr) {
    game::gameLiveSessionPropertiesRemoveRecord(record, params);
  }
}

}  // namespace detip::native::entity::sweet
