// entity_avatar_pinata_fruit_netsync, native: the fruit over the network: its packs, its create message and its
// creation, dropping off its tree, and growing to full size (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_netsync.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_net.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using platform::online::netPackFruitEntries;
using platform::online::netPackInst_s;

constexpr float kNetTimer = 200.0f;  // 0x8212D02C: added to the timer of a fruit made over the network
constexpr uint32_t kColourRipe = 2;
constexpr uint32_t kColourRotten = 3;
constexpr int32_t kCalloutRipe = 127;
constexpr uint32_t kAbilityEat = 10;
constexpr uint32_t kJuiceNotEatable = 0x20 | 0x40 | 0x80;  // the juice's props that switch ability 10 off
constexpr uint32_t kBoolPack = 80;                         // the pinata pack workspace's one flag pack
constexpr uint32_t kMsgDropOffTree = 179;
constexpr uint32_t kMsgGrown = 237;

entityAvatarPinataFruitCreateParams_s* FruitParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataFruitCreateParams_s*>(params);
}

}  // namespace

entityAvatarPinataFruitPacks_s* entityAvatarPinataFruitGetLivePacks() {
  static entityAvatarPinataFruitPacks_s packs{};
  return &packs;
}

// entityAvatarPinataFruitNetSyncInitDataTables(): the fruit's three live packs: its create message, what it sends of
// its tree, and the drop off message.
void entityAvatarPinataFruitNetSyncInitDataTables() {
  entityAvatarPinataFruitPacks_s* packs = entityAvatarPinataFruitGetLivePacks();
  fruit_net::InitPack(&packs->create, platform::online::netPackGetFruitEntries(netPackFruitEntries::kCreate), 8);
  fruit_net::InitPack(&packs->tree, platform::online::netPackGetFruitEntries(netPackFruitEntries::kCreateTree), 3);
  fruit_net::InitPack(&packs->third, platform::online::netPackGetFruitEntries(netPackFruitEntries::kDropOff), 1);
}
DETIP_NATIVE(sub_82342048, entityAvatarPinataFruitNetSyncInitDataTables);

// _entityAvatarPinataFruitNetSyncGetCreateSize(fruit): the bits of the fruit's create message: its pack and two flag
// bits, and its tree's pack and id when it hangs on one.
uint32_t _entityAvatarPinataFruitNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const entityAvatarPinataFruitPacks_s* packs = entityAvatarPinataFruitGetLivePacks();
  return fruit_net::CreateBits(&packs->create, &packs->tree, avatar_support::AsAvatar(inst));
}
DETIP_NATIVE(sub_82342120, _entityAvatarPinataFruitNetSyncGetCreateSize);

// _entityAvatarPinataFruitNetSyncPackCreate(fruit, buffer, offset): the eight pack entries and the tree's part, then
// its food source.
void _entityAvatarPinataFruitNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  const entityAvatarPinataFruitPacks_s* packs = entityAvatarPinataFruitGetLivePacks();
  avatarInst_s* fruit = avatar_support::AsAvatar(inst);
  fruit_net::PackFields(&packs->create, &packs->tree, fruit, buffer, offset);
  fruit_net::PackFoodSource(fruit, buffer, offset);
}
DETIP_NATIVE(sub_82342150, _entityAvatarPinataFruitNetSyncPackCreate);

// _entityAvatarPinataFruitNetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params.
void _entityAvatarPinataFruitNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  const entityAvatarPinataFruitPacks_s* packs = entityAvatarPinataFruitGetLivePacks();
  entityAvatarPinataFruitCreateParams_s* create = FruitParams(params);
  fruit_net::UnpackFields(&packs->create, &packs->tree, &create->fruit, &create->food, buffer, offset);
  fruit_net::UnpackFoodSource(&create->food, buffer, offset);
}
DETIP_NATIVE(sub_82342320, _entityAvatarPinataFruitNetSyncUnpackCreate);

// _entityAvatarPinataFruitNetSyncCreateExecute(obj, params): modes 5, 12, 13 and 16 hand the create to the scene record
// of the box the params name (and return null); otherwise the pinata avatar is made with a food source in the scene of
// the params' state (off its cube unless it could be eaten), taking that scene while it is set up; one that was rotting
// (by its modes or its health) goes through mode 4 first (its colour rotten and callout 127 run); then its mode and
// fields, its timer 200 on, its tree waited for when it hangs on one, and its eat ability switched off when its juice
// says so. Returns it, or null. (Without a scene in the params' state the original reads the garden at guest address
// 18944; a native create has its scene.)
obj::objInst_s* _entityAvatarPinataFruitNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  entityAvatarPinataFruitCreateParams_s* create = FruitParams(params);
  entityAvatarPinataFruitCreatePart_s& sent = create->fruit;
  const int32_t mode = sent.mode;
  if (mode == kFruitModeDie || mode == kFruitModeBeingEaten || mode == kFruitModeBeingHarvested || mode == kFruitModeDestroyed) {
    avatar::netsync::avatarNetSyncScene_s* record = avatar::avatarNetSyncGetSceneFromParams(params->gameId.key);
    if (record != nullptr) {
      game::gameLiveSessionPropertiesRemoveRecord(record, params);
    }
    return nullptr;
  }
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* fruit = avatar_support::AsAvatar(made);
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  int32_t sceneState;
  std::memcpy(&sceneState, create->pinataavatar + kFruitParamsSceneState, sizeof(sceneState));
  fruit_net::CreateFoodSource(fruit, &create->food, app::appSceneGetSceneInState(sceneState));
  fruit->scene = app::appSceneGetSceneInState(sceneState);
  if (sent.nextWantedMode == kFruitModeRot || sent.prevMode == kFruitModeRot || sent.wantedMode == kFruitModeRot || part->health == kFruitHealthRotten) {
    _entityAvatarPinataFruitSetMode(fruit, kFruitModeRot);
    model::modelInst_s* model = fruit->_model.draw;
    if (model != nullptr) {
      gl::glModelSetColourDisplacementInBaseTargetFormat(model, kColourRipe, kColourRotten, 1.0f);
    }
    part->colourDisplacementTimer = 0.0f;
    avatar::avatarCalloutExec(&fruit->_callout, kCalloutRipe, nullptr, nullptr, fruit, fruit);
  }
  _entityAvatarPinataFruitSetMode(fruit, sent.mode);
  fruit->scene = nullptr;
  fruit_net::TakeFields(fruit, &sent, &create->food);
  part->timer += kNetTimer;
  fruit_net::WaitForTree(fruit, &sent);
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(fruit->_teamData.get());
  if ((juice->props & kJuiceNotEatable) != 0) {
    support::supportPinataMsg_Send_AbilityModify(fruit, kAbilityEat, 0);
  }
  return made;
}
DETIP_NATIVE(sub_823424C8, _entityAvatarPinataFruitNetSyncCreateExecute);

// entityAvatarPinataFruitNetSyncSendDropOffTree(fruit, dropped): every session member told the fruit came off its tree
// (live message 179), with its next wanted mode and whether it dropped.
void entityAvatarPinataFruitNetSyncSendDropOffTree(avatarInst_s* fruit, uint32_t dropped) {
  const netPackInst_s* pack = &entityAvatarPinataFruitGetLivePacks()->third;
  const netPackInst_s* boolPack = platform::online::netPackPinataGetPack(kBoolPack);
  uint8_t* buffer = produce_net::GetDataBuffer(1u);
  produce_net::PackGameId(buffer, fruit);
  platform::online::netPackInstCompressTo(pack, buffer, &FruitOf(fruit)->nextWantedMode, 0, produce_net::kGameIdBits);
  const uint32_t flagOffset = produce_net::PackBits(pack) + produce_net::kGameIdBits;
  const uint32_t flag = dropped != 0 ? 1u : 0u;
  platform::online::netPackInstCompressTo(boolPack, buffer, &flag, 0, flagOffset);
  produce_net::SendToSessionMembers(kMsgDropOffTree, buffer, produce_net::EntryBits(boolPack, 0) + flagOffset);
  produce_net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82342770, entityAvatarPinataFruitNetSyncSendDropOffTree);

// entityAvatarPinataFruitNetSyncHandleDropOffTree(fruit, msg, offset): the drop off message: the fruit ripe (mode 3,
// unless it is) when it dropped, its next wanted mode taken, then falling (mode 6).
void entityAvatarPinataFruitNetSyncHandleDropOffTree(avatarInst_s* fruit, platform::online::liveMsg_s* msg, uint32_t offset) {
  const netPackInst_s* pack = &entityAvatarPinataFruitGetLivePacks()->third;
  uint32_t dropped = 0;
  int32_t value = 0;
  uint8_t* buffer = produce_net::UnpackLiveMsg(msg, offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &value, 0, produce_net::kGameIdBits);
  net::netPackPinataCompressBoolFrom(buffer, &dropped, produce_net::PackBits(pack) + produce_net::kGameIdBits);
  entityAvatarPinataFruitInst_s* part = FruitOf(fruit);
  if (dropped != 0 && part->mode != kFruitModeRipe) {
    _entityAvatarPinataFruitSetMode(fruit, kFruitModeRipe);
  }
  part->nextWantedMode = value;
  _entityAvatarPinataFruitSetMode(fruit, kFruitModeFall);
  produce_net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82342918, entityAvatarPinataFruitNetSyncHandleDropOffTree);

// entityAvatarPinataFruitNetSyncSendGrown(fruit) (name proposed: its handler, entityAvatarPinataFruit_meReceiveFullSize,
// sets a growing fruit to its full size): every session member told (live message 237), with only the fruit's game id.
void entityAvatarPinataFruitNetSyncSendGrown(avatarInst_s* fruit) {
  uint8_t* buffer = produce_net::GetDataBuffer(1u);
  produce_net::PackGameId(buffer, fruit);
  produce_net::SendToSessionMembers(kMsgGrown, buffer, produce_net::kGameIdBits);
  produce_net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82342A08, entityAvatarPinataFruitNetSyncSendGrown);

}  // namespace detip::native::entity
