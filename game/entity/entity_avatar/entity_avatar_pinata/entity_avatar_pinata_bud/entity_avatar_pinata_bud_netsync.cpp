// entity_avatar_pinata_bud_netsync, native: the bud's net sync: its create message, a bud fed with the params of one,
// and the fx message it sends (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_netsync.cpp).

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/bif/bif_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_net.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr uint32_t kVersionLive = 0;
constexpr uint32_t kSurfaceMaskSolid = 4;
constexpr uint32_t kMsgFx = 177;
constexpr uint32_t kPackFxScale = 464;                            // the pinata pack workspace's fx scale pack
constexpr float kFxScaleMin = 0.0f;                               // 0x8215C724
constexpr float kFxScaleMax = std::bit_cast<float>(0x3FF33333u);  // 0x82161794: 1.9

// The live packs: the modes, the values and the pinata pack workspace's uid pack.
bud_net::CreatePacks Packs() {
  return {platform::online::netPackPinataGetBudModesPack(kVersionLive), platform::online::netPackPinataGetBudValuesPack(kVersionLive), platform::online::netPackPinataGetPack(bud_net::kPackUid)};
}

entityAvatarPinataBudCreateParams_s* BudParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataBudCreateParams_s*>(params);
}

}  // namespace

// entityAvatarPinataBudNetSyncGetCreateSize(bud): the bits of the bud's create message: its packs, two flag bits, and
// for a bud on a parent the part's uid and game id.
uint32_t entityAvatarPinataBudNetSyncGetCreateSize(const obj::objInst_s* inst) {
  return bud_net::CreateBits(Packs(), BudOf(avatar_support::AsAvatar(inst))->owner.get() != nullptr);
}
DETIP_NATIVE(sub_8231EC50, entityAvatarPinataBudNetSyncGetCreateSize);

// entityAvatarPinataBudNetSyncPackCreate(bud, buffer, offset): the bud's part of its create message; a bud on a parent
// sends the parent, and the food source goes through its own net sync.
void entityAvatarPinataBudNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* bud = avatar_support::AsAvatar(inst);
  bud_net::PackCreate(Packs(), bud, buffer, offset, BudOf(bud)->owner.get() != nullptr, [&](uint32_t has, uint32_t enabled) { scene::scenePinataFoodSourceNetSyncCompressTo(buffer, offset, has, enabled); });
}
DETIP_NATIVE(sub_8231EC90, entityAvatarPinataBudNetSyncPackCreate);

// entityAvatarPinataBudNetSyncUnpackCreate(obj, params, buffer, offset): the bud's part read into the params.
void entityAvatarPinataBudNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  bud_net::UnpackCreate(Packs(), &BudParams(params)->bud, buffer, offset, net::netPackPinataCompressBoolFrom);
}
DETIP_NATIVE(sub_8231EF08, entityAvatarPinataBudNetSyncUnpackCreate);

// entityAvatarPinataBudNetSyncCreateExecute(obj, params): a bud from a create message. It is put off on the scene
// record the params name (null returned) while its parent's owner is not here, or when its mode is not 2, 5 or 9. The
// made bud gets its food source in the app scene of the params' state (off its cube unless it was on); a bud on a parent
// is linked to its bif part both ways, takes the part's anim cycle scale and its group's bud scale. Then it takes the
// params' state.
obj::objInst_s* entityAvatarPinataBudNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  entityAvatarPinataBudCreateParams_s* create = BudParams(params);
  const entityAvatarPinataBudCreatePart_s& part = create->bud;
  avatarInst_s* owner = nullptr;
  const bool onParent = part.onParent != 0;
  if (onParent) {
    owner = game::gameIdFindOwner(&part.parentId, 1, 1);
  }
  const int32_t mode = part.mode;
  if ((onParent && owner == nullptr) || (mode != kBudModeGrowing && mode != kBudModeGrown && mode != kBudModeWobbling)) {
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
  avatarInst_s* bud = avatar_support::AsAvatar(made);
  int32_t sceneState;
  std::memcpy(&sceneState, create->pinataavatar + kBudParamsSceneState, sizeof(sceneState));
  bud_net::CreateFoodSource(bud, &part, app::appSceneGetSceneInState(sceneState));
  if (onParent) {
    bif::bifPartInst_s* bifPart = support::supportPinataMsg_Send_GetBifPartByUid(owner, part.parentUid);
    auto* budPart = reinterpret_cast<bif::bifPartGroupBudInst_s*>(bifPart);
    avatar::avatarLocator_s* locator = budPart->locator;
    budPart->budAvatar = bud;
    entityAvatarPinataBudInst_s* own = BudOf(bud);
    own->locUnit = locator;
    BudOf(budPart->budAvatar)->attachedToAvatar = bifPart->owner;
    BudOf(budPart->budAvatar)->owner = budPart;
    BudOf(budPart->budAvatar)->animCycleDurationScale = budPart->budData;
    bif::bifPartInst_s* const parent = bifPart->parent;
    entityAvatarPinataBudInstSetBudScale(budPart->budAvatar, bif::PartFuncs(parent)->calculateProgress(parent));
  }
  entityAvatarPinataBudNetSyncFeedBudAvatarWithParams(bud, params);
  return made;
}
DETIP_NATIVE(sub_8231F0F8, entityAvatarPinataBudNetSyncCreateExecute);

// entityAvatarPinataBudNetSyncSendFx(bud, scale, aid) (name proposed): live message 177 to every session member, an fx
// for the other boxes to start at the bud: the bud's game id, the fx's 64 bit aid (through the xuid packer) and its
// scale held to 0 to 1.9, its whole part sent in 1/128ths.
void entityAvatarPinataBudNetSyncSendFx(avatarInst_s* bud, float scale, const uint64_t* aid) {
  const platform::online::netPackInst_s* pack = platform::online::netPackPinataGetPack(kPackFxScale);
  uint8_t* buffer = produce_net::GetDataBuffer(1u);
  const double clampedLow = std::max(kFxScaleMin, scale);
  produce_net::PackGameId(buffer, bud);
  const uint32_t offset = net::netPackPinataCompressXUIDTo(buffer, *aid, produce_net::kGameIdBits) + produce_net::kGameIdBits;
  const float over = static_cast<float>(clampedLow - static_cast<double>(kFxScaleMax));
  const double clamped = over >= 0.0f ? static_cast<double>(kFxScaleMax) : clampedLow;
  const uint32_t word = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(clamped)) << 7;
  platform::online::netPackInstCompressTo(pack, buffer, &word, 0, offset);
  produce_net::SendToSessionMembers(kMsgFx, buffer, produce_net::PackBits(pack) + offset);
  produce_net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8231F340, entityAvatarPinataBudNetSyncSendFx);

// entityAvatarPinataBudNetSyncFeedBudAvatarWithParams(bud, params): the bud takes a create message's state; a bud not
// in modes 9, 12 or 13 starts over in its mode, hitting and colliding with surface 4 only.
void entityAvatarPinataBudNetSyncFeedBudAvatarWithParams(avatarInst_s* bud, const obj::objNetSyncCreateParams_s* params) {
  const entityAvatarPinataBudCreatePart_s& part = reinterpret_cast<const entityAvatarPinataBudCreateParams_s*>(params)->bud;
  entityAvatarPinataBudInst_s* own = BudOf(bud);
  own->nextWantedMode = part.nextWantedMode;
  own->wantedMode = part.wantedMode;
  own->prevMode = part.prevMode;
  const int32_t mode = part.mode;
  own->mode = mode;
  if (!bud_net::KeepsMode(mode)) {
    own->mode = kBudModeNone;
    bud->_hit.hitMask = kSurfaceMaskSolid;
    bud->_deflect.surfaceMask = kSurfaceMaskSolid;
    _entityAvatarPinataBudInstSetMode(bud, static_cast<uint32_t>(mode));
  }
  bif::bifColourDisp_s* disp = own->colourDisp;
  own->timer = part.timer;
  own->initialScale = part.initialScale;
  disp->blendTimer = part.colourBlend;
  disp->originReason = part.colourOrigin;
  disp->targetReason = part.colourTarget;
}
DETIP_NATIVE(sub_8231F290, entityAvatarPinataBudNetSyncFeedBudAvatarWithParams);

}  // namespace detip::native::entity
