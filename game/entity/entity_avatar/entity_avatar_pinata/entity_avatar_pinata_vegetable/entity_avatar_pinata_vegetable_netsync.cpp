// entity_avatar_pinata_vegetable_netsync, native: a vegetable over the network: its create message (its nine fields and
// its lifespan) and the vegetable made from it (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_netsync.cpp).
//
// This version's create params differ from the digital object versions' after the lifespan: the big flag, the maturity
// and the size sit straight after it (entityAvatarPinataVegetableLiveCreatePart_s).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_net.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr uint32_t kVersionLive = 0;
constexpr float kForever = 9999999.0f;     // 0x82161208
constexpr int32_t kLifespanRipening = 2;
constexpr uint32_t kAbilityVegetable = 10;
constexpr uint32_t kJuiceNotEatable = 0xE0u;  // the juice's props that switch ability 10 off

entityAvatarPinataVegetableCreateParams_s* VegetableParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataVegetableCreateParams_s*>(params);
}

}  // namespace

// _entityAvatarPinataVegetableNetSyncGetCreateSize(vegetable): the pinata avatar's and the vegetable's packs.
uint32_t _entityAvatarPinataVegetableNetSyncGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return produce_net::PackBits(platform::online::netPackPinataAvatarGetCreatePack(kVersionLive)) + produce_net::PackBits(platform::online::netPackPinataGetVegetablePack(kVersionLive));
}
DETIP_NATIVE(sub_82379960, _entityAvatarPinataVegetableNetSyncGetCreateSize);

// _entityAvatarPinataVegetableNetSyncPackCreate(vegetable, buffer, offset): the fields and the lifespan.
void _entityAvatarPinataVegetableNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  vegetable_net::PackCreate(platform::online::netPackPinataGetVegetablePack(kVersionLive), bif::bifLifespanNetSyncCompressTo, avatar_support::AsAvatar(inst), buffer, offset);
}
DETIP_NATIVE(sub_82379978, _entityAvatarPinataVegetableNetSyncPackCreate);

// _entityAvatarPinataVegetableNetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params, in
// this version's layout, the lifespan marked present.
void _entityAvatarPinataVegetableNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataVegetableLiveCreatePart_s& create = VegetableParams(params)->vegetable;
  vegetable_net::UnpackCreate(platform::online::netPackPinataGetVegetablePack(kVersionLive), bif::bifLifespanNetSyncCompressFrom, &create.part, &create.big, &create.maturity, &create.size, buffer, offset);
}
DETIP_NATIVE(sub_82379AB8, _entityAvatarPinataVegetableNetSyncUnpackCreate);

// _entityAvatarPinataVegetableNetSyncCreateExecute(obj, params): a vegetable sent in modes 5, 7, 9 or 10 is put off on
// the scene record of the box the params name (null returned). Otherwise the pinata avatar is made and becomes a food
// source of the garden of the scene in the params' state (which it takes as its scene while it is set up); one whose
// wanted, next wanted or previous mode is 6 goes through mode 6 (its colour's blend ended); a thrown one (mode 2) is
// lifted by 1 and made growing, wanting mode 2. Its maturity, health, size (added to its anim name), mode, fields, anim
// (unless growing or owned), juice value and lifespan follow; the lifespan then never runs out (its times 9999999, its
// mode 2), as the original overwrites what it was sent. One whose juice's status is not locked has its vertical speed
// cleared, and one whose juice has props 0x20 to 0x80 its eat ability off. Returns the vegetable. (Without a scene in
// the params' state the original reads the garden at guest address 18944; a native create has its scene.)
obj::objInst_s* _entityAvatarPinataVegetableNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  entityAvatarPinataVegetableCreateParams_s* create = VegetableParams(params);
  entityAvatarPinataVegetableCreatePart_s& sent = create->vegetable.part;
  const int32_t sentMode = sent.mode;
  if (sentMode == kVegetableModeExploded || sentMode == kVegetableModeEaten || sentMode == kVegetableModeHarvested || sentMode == kVegetableModeKilled) {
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
  avatarInst_s* veg = avatar_support::AsAvatar(made);
  entityAvatarPinataVegetableInst_s* part = VegetableOf(veg);
  int32_t sceneState;
  std::memcpy(&sceneState, create->pinataavatar + kVegetableParamsSceneState, sizeof(sceneState));
  entityAvatarPinataVegetableInsertFoodSource(veg, app::appSceneGetSceneInState(sceneState));
  veg->scene = app::appSceneGetSceneInState(sceneState);
  if (sent.nextWantedMode == kVegetableModeRotten || sent.prevMode == kVegetableModeRotten || sent.wantedMode == kVegetableModeRotten) {
    _entityAvatarPinataVegetableSetMode(veg, kVegetableModeRotten);
    part->colourDisp->blendTimer = 0.0f;
    bif::bifColourDispTick(part->colourDisp);
  }
  if (sent.mode == kVegetableModeThrown) {
    sent.wantedMode = kVegetableModeThrown;
    sent.mode = kVegetableModeGrowing;
    ml::mlVec pos;
    avatar::avatarPosGet(veg, &pos);
    pos.y += 1.0f;
    avatar::avatarPosSet(veg, &pos);
    avatar::avatarMtxBuild(veg);
  }
  part->maturity = create->vegetable.maturity;
  pinatajuice::pinatajuiceInst_s* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(veg->_teamData.get());
  part->health = create->vegetable.big != 0 ? 1.0f : 0.0f;
  juice->health = part->health;
  part->size = create->vegetable.size;
  vegetable_net::AppendSize(part, create->vegetable.size);
  _entityAvatarPinataVegetableSetMode(veg, sent.mode);
  veg->scene = nullptr;
  part->wantedMode = sent.wantedMode;
  part->nextWantedMode = sent.nextWantedMode;
  part->prevMode = sent.prevMode;
  const int32_t mode = sent.mode;
  if (mode != kVegetableModeGrowing && mode != kVegetableModeOwned) {
    vegetable_net::PlayLandAnim(veg);
  }
  part->oldValueScale = sent.oldValueScale;
  part->matureValueScale = sent.matureValueScale;
  entityAvatarPinataVegetableSetJuiceValue(veg);
  vegetable_net::SetLifespan(part, sent.lifespan);
  // Retail quirk: the times just sent are overwritten at once.
  bif::bifLifespan_s* lifespan = part->lifespan;
  lifespan->timeUntilOldAge = kForever;
  lifespan->timeUntilDieing = kForever;
  lifespan->mode = kLifespanRipening;
  lifespan->timeUntilDead = kForever;
  const pinatajuice::pinatajuiceInst_s* held = static_cast<const pinatajuice::pinatajuiceInst_s*>(veg->_teamData.get());
  if (held->speechevents.statusLocked == 0) {
    avatar_support::PinataAvatarOf(veg)->velocity.y = 0.0f;
  }
  if ((held->props & kJuiceNotEatable) != 0) {
    support::supportPinataMsg_Send_AbilityModify(veg, kAbilityVegetable, 0);
  }
  return made;
}
DETIP_NATIVE(sub_82379BE0, _entityAvatarPinataVegetableNetSyncCreateExecute);

}  // namespace detip::native::entity
