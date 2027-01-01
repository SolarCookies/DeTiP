// net_sync_bif_bud, native: a bud's create pack, the live version: its mode, previous mode, received catalyst and the
// bud avatar it grows, patched up once the avatar's game id resolves. Also the bud pack helpers every version's goes
// through (stage 1 net_sync_bif_parts.h, inlined).

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/bif/bif_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud.h"
#include "game/net/net_sync/net_sync_bif_parts.h"

namespace detip::native::net {

namespace {

// The live bud pack's entries (0x82BBFDC8).
constexpr netPackEntry_s kBudEntries[] = {U32Entry(0u, 7u), U32Entry(0u, 7u), U32Entry(0u, 1u), U32Entry(0u, 1u)};

const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* avatar) {
  return &reinterpret_cast<const obj::objInst_s*>(avatar)->_id.complete;
}

}  // namespace

// _netSyncBifBudGetCreateSize and its copies: the bud pack, and a game id when the bud has an avatar.
uint32_t BifBudGetCreateSize(const netPackInst_s* pack, const bif::bifPartGroupBudInst_s* bud) {
  const uint32_t bits = pack->sizeInBits;
  return bud->budAvatar == nullptr ? bits : bits + kGameIdBits;
}

// _netSyncBifBudPackCreate and its copies: the mode, previous mode, received catalyst and whether there is an avatar,
// then the avatar's global game id.
void BifBudPackCreate(const netPackInst_s* pack, const bif::bifPartGroupBudInst_s* bud, uint8_t* buffer, uint32_t* offset) {
  netPackInstCompressTo(pack, buffer, &bud->mode, 0u, *offset);
  netPackInstCompressTo(pack, buffer, &bud->prevMode, 1u, *offset);
  uint32_t value = bud->receivedCatalyst;
  netPackInstCompressTo(pack, buffer, &value, 2u, *offset);
  value = bud->budAvatar != nullptr ? 1u : 0u;
  netPackInstCompressTo(pack, buffer, &value, 3u, *offset);
  *offset += pack->sizeInBits;
  if (value != 0) {
    netPackCommonAvatarTo(buffer, GameIdOf(bud->budAvatar), *offset, 1u);
    *offset += kGameIdBits;
  }
}

// _netSyncBifBudUnpackCreate and its copies: the bud pack read into the params, then the avatar's game id when there
// is one.
void BifBudUnpackCreate(const netPackInst_s* pack, netSyncBifBudCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netPackInstCompressFrom(pack, buffer, &params->mode, 0u, *offset);
  netPackInstCompressFrom(pack, buffer, &params->prevMode, 1u, *offset);
  netPackInstCompressFrom(pack, buffer, &params->receivedCatalyst, 2u, *offset);
  netPackInstCompressFrom(pack, buffer, &params->hasAvatar, 3u, *offset);
  *offset += pack->sizeInBits;
  if (params->hasAvatar != 0) {
    netPackCommonAvatarFrom(buffer, &params->avatarId, *offset, 1u);
    *offset += kGameIdBits;
  }
}

// The bud's modes taken from its create params.
void BifBudCopyIds(bif::bifPartGroupBudInst_s* bud, const netSyncBifBudCreateParams_s* params) {
  bud->mode = params->mode;
  bud->prevMode = params->prevMode;
}

// netSyncBifBudInit(): the bud pack.
void netSyncBifBudInit() {
  netPackInstInit(&netSyncBifGetWorkspace()->bud, kBudEntries);
}
DETIP_NATIVE(sub_824FA738, netSyncBifBudInit);

// _netSyncBifBudGetCreateSize(obj): the bits of the bud's create pack.
uint32_t _netSyncBifBudGetCreateSize(const obj::objInst_s* obj) {
  return BifBudGetCreateSize(&netSyncBifGetWorkspace()->bud, reinterpret_cast<const bif::bifPartGroupBudInst_s*>(obj));
}
DETIP_NATIVE(sub_824FA7A0, _netSyncBifBudGetCreateSize);

// _netSyncBifBudPackCreate(obj, buffer, offset): the bud written at *offset, which moves past it.
void _netSyncBifBudPackCreate(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  BifBudPackCreate(&netSyncBifGetWorkspace()->bud, reinterpret_cast<const bif::bifPartGroupBudInst_s*>(obj), buffer, offset);
}
DETIP_NATIVE(sub_824FA7C0, _netSyncBifBudPackCreate);

// _netSyncBifBudUnpackCreate(obj, params, buffer, offset): the bud read into its create params.
void _netSyncBifBudUnpackCreate([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifBudUnpackCreate(&netSyncBifGetWorkspace()->bud, reinterpret_cast<netSyncBifBudCreateParams_s*>(params), buffer, offset);
}
DETIP_NATIVE(sub_824FA8A0, _netSyncBifBudUnpackCreate);

// _netSyncBifBudCreateExecute(obj, params): the bud made from its create params. A bud with an avatar that is not made
// for its params only waits for the avatar's game id to resolve (the patch up task is kept). Returns obj.
obj::objInst_s* _netSyncBifBudCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  bif::bifPartGroupBudInst_s* bud = reinterpret_cast<bif::bifPartGroupBudInst_s*>(obj);
  const netSyncBifBudCreateParams_s* create = reinterpret_cast<const netSyncBifBudCreateParams_s*>(params);
  _netSyncBifPartCreateExecute(obj, params);
  if (create->hasAvatar != 0 && (create->part.generic.properties & kCreateForParamsOnly) == 0) {
    bud->patchupTask = game::gameIdPatchupAddTask(&create->avatarId, &bud->budAvatar, netSyncBifBudPatchUpBudAvatarCallback, bud);
  }
  BifBudCopyIds(bud, create);
  bud->receivedCatalyst = create->receivedCatalyst;
  return obj;
}
DETIP_NATIVE(sub_824FA960, _netSyncBifBudCreateExecute);

// netSyncBifBudPatchUpBudAvatarCallback(budAvatar, gameId, budRaw): the bud's avatar resolved: the bud keeps it, and the
// avatar takes the bud's locator, owner, the bud itself and its anim cycle scale. Each store goes through the bud's
// avatar pointer read again, as the original does. (The bud's locator is the same record as the bud avatar's.)
void netSyncBifBudPatchUpBudAvatarCallback(avatar::avatarInst_s* budAvatar, [[maybe_unused]] const obj::gameIdComplete_s* gameId, void* budRaw) {
  bif::bifPartGroupBudInst_s* bud = static_cast<bif::bifPartGroupBudInst_s*>(budRaw);
  const db::dbLocatorUnit_s* locator = bud->locator;
  bud->budAvatar = budAvatar;
  *entity::entityAvatarPinataBudGetLocator(budAvatar) = reinterpret_cast<avatar::avatarLocator_s*>(const_cast<db::dbLocatorUnit_s*>(locator));
  avatar::avatarInst_s* owner = bud->__bifPartGroup.__bifPart.owner;
  *entity::entityAvatarPinataBudGetOwner(bud->budAvatar) = owner;
  *entity::entityAvatarPinataBudGetBud(bud->budAvatar) = bud;
  *entity::entityAvatarPinataBudGetBudData(bud->budAvatar) = bud->budData;
}
DETIP_NATIVE(sub_824FA9F0, netSyncBifBudPatchUpBudAvatarCallback);

}  // namespace detip::native::net
