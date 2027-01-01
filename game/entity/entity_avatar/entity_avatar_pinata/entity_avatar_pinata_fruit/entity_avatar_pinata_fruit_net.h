#pragma once

// entity_avatar_pinata_fruit_net, native: what the fruit's three create messages share (stage 1
// entity_avatar_pinata_fruit_create.h): the eight entries packed and unpacked with the tree's part after them, the
// fields a create sets, and the fruit's pack instances; and what the net sync files call that has no native version
// yet. The net sync files need no scene, so they take the pinata avatar's net sync sets, the live sessions and the net
// packs from entity_avatar_pending.h (through entity_avatar_pinata_produce_net.h); the food source is read and switched
// off through the class's native only calls.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_net.h"
#include "game/net/net_pack.h"
#include "game/net/net_pack_init.h"
#include "game/obj/obj_types.h"

namespace detip::native::game {

// What gameIdPatchupAddTask calls once the object of an id exists: (avatar, id, userData). gameIdPatchupAddTask(id,
// slot, callback, userData) (sub_82221B28). (As in bif_pending.h.) gameLiveSessionPropertiesRemoveRecord(record,
// params) (sub_824D26F0): a create put off until its scene exists. (As in entity_avatar_pinata_bifplant_pending.h.)
using gameIdPatchupCallback = void (*)(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);
gameIdPatchupTask_s* gameIdPatchupAddTask(const obj::gameIdComplete_s* id, Ptr<avatar::avatarInst_s>* slot, gameIdPatchupCallback callback, void* userData);
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::game

namespace detip::native::net {

// netPackDOV1PinataCompressCarryingCursor(avatar, buffer, offset) (sub_824F93D8): when a cursor carries the avatar, the
// cursor's session key written at *offset, which moves past it. (As in entity_avatar_pinata_vegetable_net.h.)
void netPackDOV1PinataCompressCarryingCursor(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);

}  // namespace detip::native::net

namespace detip::native::platform::online {

// netPackDOV1PinataCompressBoolTo(buffer, flag, extraOffset) (sub_824F9308) and netPackDOV1PinataCompressBoolFrom(buffer,
// flag, extraOffset) (sub_824F9368): a flag written or read; the bits it took. (As in
// entity_avatar_pinata_egg_pending.h.) netPackCommonAvatarFrom(buffer, id, extraOffset, global) (sub_822228D0): an
// object's game id read; the bits read. (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t netPackDOV1PinataCompressBoolTo(uint8_t* buffer, uint32_t flag, uint32_t extraOffset);

// The live messages' session key pack (the outbox buffers' list at 0x83D3C88C, +908). Read inline. (As in
// entity_avatar_pinata_home_net.h.)
netPackInst_s* liveMsgsGetSessionKeyPack();

// The fruit's version 1 pack instances (0x83DBD860, its eight entries, and +16, the tree part's three), set up by the
// pinata net code. Read inline.
netPackInst_s* netPackPinataGetFruitDOV1Pack();
netPackInst_s* netPackPinataGetFruitDOV1TreePack();

// The entries of the fruit's packs the data tables set up: the live create's eight (0x82BD7688), its tree part's three
// (0x82BD7828) and the drop off message's one (0x82BD75D4); version 2's eight (0x82BD78F8), three (0x82BD7A98) and
// one (0x82BD78C4). Guest data tables, read inline.
enum class netPackFruitEntries : uint32_t {
  kCreate,
  kCreateTree,
  kDropOff,
  kDOV2Create,
  kDOV2CreateTree,
  kDOV2Third,
};

netPackEntry_s* netPackGetFruitEntries(netPackFruitEntries table);

}  // namespace detip::native::platform::online

namespace detip::native::scene {

// scenePinataFoodSourceNetSyncCompressTo(buffer, offset, has, enabled) (sub_8253FF88): a food source's two flags written
// at *offset, which moves past them. (Native in game/scene/scene_pinata_foodsource.h, which cannot sit beside
// game/avatar/avatar_pending.h.)
void scenePinataFoodSourceNetSyncCompressTo(uint8_t* buffer, uint32_t* offset, uint32_t first, uint32_t second);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataMsg_Send_AbilityModify(target, ability, state) (sub_82588BF8, native in support_pinata_msg.h, which
// cannot sit beside game/avatar/avatar_pending.h).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);

}  // namespace detip::native::support

namespace detip::native::entity {

// The fruit's own pack instances (0x83DBD8C0, the live create's eight entries, +16 its tree part's three, +32 the drop
// off message's one; 0x83DBD890, version 2's eight, +16 its tree part's three, +32 a third of one), set up by its data
// tables (entity_avatar_pinata_fruit_netsync.cpp and _dov2netsync.cpp).
struct entityAvatarPinataFruitPacks_s {
  platform::online::netPackInst_s create;
  platform::online::netPackInst_s tree;
  platform::online::netPackInst_s third;
};

entityAvatarPinataFruitPacks_s* entityAvatarPinataFruitGetLivePacks();
entityAvatarPinataFruitPacks_s* entityAvatarPinataFruitGetDOV2Packs();

}  // namespace detip::native::entity

namespace detip::native::entity::fruit_net {

using avatar::avatarInst_s;
using platform::online::netPackInst_s;
using net::InitPack;

// The bits of a create message: the pack and the two food source flags, the tree's pack and id when it hangs on one.
inline uint32_t CreateBits(const netPackInst_s* pack, const netPackInst_s* tree, const avatarInst_s* fruit) {
  const uint32_t size = produce_net::PackBits(pack) + 2u;
  if (FruitOf(fruit)->producePoints.get() == nullptr) {
    return size;
  }
  return produce_net::PackBits(tree) + size + produce_net::kGameIdBits;
}

// The eight entries of `pack` (one of them whether the fruit hangs on a tree), then the tree's id and the tree pack's
// three entries when it does, *offset moved past them.
inline void PackFields(const netPackInst_s* pack, const netPackInst_s* tree, avatarInst_s* fruit, uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  platform::online::netPackInstCompressTo(pack, buffer, &part->timer, 0, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->mode, 1, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->wantedMode, 2, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->nextWantedMode, 3, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->prevMode, 4, *offset);
  uint32_t local = part->producePoints.get() != nullptr ? 1u : 0u;
  platform::online::netPackInstCompressTo(pack, buffer, &local, 5, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->maturity, 6, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->health, 7, *offset);
  *offset += produce_net::PackBits(pack);
  if (local == 0) {
    return;
  }
  support::supportPinataAvatarProducePoint_s* point = part->producePoints;
  net::netPackCommonAvatarTo(buffer, &point->avatar->objectInstance._id.complete, *offset, 1u);
  *offset += produce_net::kGameIdBits;
  local = static_cast<uint32_t>(point->uid);
  platform::online::netPackInstCompressTo(tree, buffer, &local, 0, *offset);
  platform::online::netPackInstCompressTo(tree, buffer, &part->scaleCycle, 1, *offset);
  platform::online::netPackInstCompressTo(tree, buffer, &part->scaleStep, 2, *offset);
  *offset += produce_net::PackBits(tree);
}

// The same read into the create params.
inline void UnpackFields(const netPackInst_s* pack, const netPackInst_s* tree, entityAvatarPinataFruitCreatePart_s* params, entityAvatarPinataFruitCreateFood_s* food, const uint8_t* buffer, uint32_t* offset) {
  platform::online::netPackInstCompressFrom(pack, buffer, &params->timer, 0, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &params->mode, 1, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &params->wantedMode, 2, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &params->nextWantedMode, 3, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &params->prevMode, 4, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &params->onTree, 5, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &food->maturity, 6, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &food->health, 7, *offset);
  *offset += produce_net::PackBits(pack);
  if (params->onTree == 0) {
    return;
  }
  net::netPackCommonAvatarFrom(buffer, &params->treeId, *offset, 1u);
  *offset += produce_net::kGameIdBits;
  platform::online::netPackInstCompressFrom(tree, buffer, &params->treePoint, 0, *offset);
  platform::online::netPackInstCompressFrom(tree, buffer, &params->scaleCycle, 1, *offset);
  platform::online::netPackInstCompressFrom(tree, buffer, &params->scaleStep, 2, *offset);
  *offset += produce_net::PackBits(tree);
}

// The food source's two flags after the fields (the live and version 2 messages).
inline void PackFoodSource(avatarInst_s* fruit, uint8_t* buffer, uint32_t* offset) {
  uint32_t has = 0;
  uint32_t enabled = 0;
  entityAvatarPinataFruitGetFoodSourceState(fruit, &has, &enabled);
  scene::scenePinataFoodSourceNetSyncCompressTo(buffer, offset, has, enabled);
}

inline void UnpackFoodSource(entityAvatarPinataFruitCreateFood_s* food, const uint8_t* buffer, uint32_t* offset) {
  *offset += net::netPackPinataCompressBoolFrom(buffer, &food->hasFood, *offset);
  *offset += net::netPackPinataCompressBoolFrom(buffer, &food->foodOn, *offset);
}

// The food source a created fruit gets in `scene`, taken off its cube unless the params say it could be eaten.
inline void CreateFoodSource(avatarInst_s* fruit, const entityAvatarPinataFruitCreateFood_s* food, app::appScene_s* scene) {
  entityAvatarPinataFruitCreateFoodSource(fruit, scene);
  if (food->foodOn != 0) {
    return;
  }
  entityAvatarPinataFruitDisableFoodSource(fruit);
}

// The fields of a created fruit after its mode: its modes, timer, maturity, health and the juice health of that health.
inline void TakeFields(avatarInst_s* fruit, const entityAvatarPinataFruitCreatePart_s* params, const entityAvatarPinataFruitCreateFood_s* food) {
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  part->wantedMode = params->wantedMode;
  part->nextWantedMode = params->nextWantedMode;
  part->prevMode = params->prevMode;
  part->timer = params->timer;
  part->maturity = food->maturity;
  const int32_t health = food->health;
  part->health = health;
  static_cast<pinatajuice::pinatajuiceInst_s*>(fruit->_teamData.get())->health = FruitJuiceSize(health);
}

// A fruit on a tree waits for the tree (its id patched up through the attach callback) and takes the tree's scale
// cycle and step.
inline void WaitForTree(avatarInst_s* fruit, entityAvatarPinataFruitCreatePart_s* params) {
  if (params->onTree == 0) {
    return;
  }
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  part->waitingForTree = 1;
  part->treePoint = params->treePoint;
  game::gameIdPatchupAddTask(&params->treeId, &part->tree, entityAvatarPinataFruitAttachToTreeCallback, fruit);
  part->scaleCycle = params->scaleCycle;
  part->scaleStep = params->scaleStep;
}

// What the digital object create executes do with the fruit the pinata avatar's made: a food source in the active scene
// when it had one, its mode and fields, its colour fade full and callout 127 for a fruit of health 2, and its tree.
inline void DOExecute(avatarInst_s* fruit, entityAvatarPinataFruitCreatePart_s* params, const entityAvatarPinataFruitCreateFood_s* food) {
  constexpr int32_t kCalloutRipe = 127;
  if (food->hasFood != 0) {
    CreateFoodSource(fruit, food, app::appSceneGetActiveScene());
  }
  _entityAvatarPinataFruitSetMode(fruit, params->mode);
  TakeFields(fruit, params, food);
  if (FruitOf(fruit)->health == kFruitHealthRotten) {
    FruitOf(fruit)->colourDisplacementTimer = 1.0f;
    avatar::avatarCalloutExec(&fruit->_callout, kCalloutRipe, nullptr, nullptr, fruit, fruit);
  }
  WaitForTree(fruit, params);
}

}  // namespace detip::native::entity::fruit_net
