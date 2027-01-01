// entity_scenecontrol_pinata_fight2_support, native: what the fight's message handler and tick lean on: the other box's
// reply to a fight challenge, the fighters' projectile bundles and the fighters' lights.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netsync_support.h"
#include "game/light/light_types.h"
#include "game/stats/stats.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr int32_t kLightKindFighter = 3;
constexpr float kLightScale = 1.6f;  // 0x821613F8
constexpr uint32_t kTagAidSize = 128;  // the stats aid name of a tag

// The reply to a fight challenge: the flag after the fight's and the avatar's game ids, the fight state an accepted
// fight puts the avatar in, and the ui message of a refused one.
constexpr uint32_t kFightBoolBit = 42;
constexpr uint32_t kFightStateAccepted = 10;
constexpr uint32_t kMsgFightRefused = 671;

// The point light of `ref` in a scene's lights, null when it is not there.
light::lightMainPointLight_s* FindPointLight(const scene::sceneLightWorkspace_s* lights, int32_t ref) {
  if (lights == nullptr) {
    return nullptr;
  }
  ds::dsList_s* const list = lights->pointLights;
  if (list == nullptr) {
    return nullptr;
  }
  uint8_t* const end = list->top;
  for (uint8_t* entry = list->base; entry < end; entry += sizeof(light::lightMainPointLight_s)) {
    auto* const light = reinterpret_cast<light::lightMainPointLight_s*>(entry);
    if (light->ref == ref) {
      return light;
    }
  }
  return nullptr;
}

}  // namespace

// entitySceneControlPinataFight2Support_meHandleFightReplyMsg(msg, offset, inst): the other box's reply to a fight
// challenge (live message 255): the avatar of its game id, and whether it accepted. An accepted fight puts the avatar in
// fight state 10; a refused one tells the ui (message 671) and plays the fight's sound once. (The original returns
// what its last call left; nothing reads it.)
void entitySceneControlPinataFight2Support_meHandleFightReplyMsg(live::liveMsg_s* msg, uint32_t offset, entitySceneControlPinataFight2Inst_s* inst) {
  uint32_t accepted = 0;
  obj::gameIdComplete_s gameId{};
  uint8_t* const buffer = netsync::UnpackLiveMsg(msg, offset);
  net::netPackCommonAvatarFrom(buffer, &gameId, netsync::kGameIdBits, 1);
  avatar::avatarInst_s* const avatar = reinterpret_cast<avatar::avatarInst_s*>(game::gameIdFindOwner(&gameId, 1, 1));
  net::netPackPinataCompressBoolFrom(buffer, &accepted, kFightBoolBit);
  netsync::ReleaseDataBuffer(buffer);
  if (avatar == nullptr) {
    return;
  }
  if (accepted != 0) {
    support::supportPinataMsg_Send_SetFightState(avatar, kFightStateAccepted);
    return;
  }
  fightMsgAvatar_s refused;
  obj::objMsgInit(&refused.header, kMsgFightRefused);
  refused.avatar = avatar;
  ui::uiSystemMessageHandler(&refused);
  const uint32_t token = audio::audioCueIdGetToken(inst->soundCue);
  scene::sceneSfxOneShotHash(inst->base.scene, &token, nullptr, nullptr, 1.0f);
}
DETIP_NATIVE(sub_823CB158, entitySceneControlPinataFight2Support_meHandleFightReplyMsg);

// entityScenecontrolPinataFight2SupportLoadProjectileBundles(inst, flags): for each fighter its pinata's projectile
// bundle loaded into the fighter's load unit (reset first), with the caller's flags (the load's force sync).
void entityScenecontrolPinataFight2SupportLoadProjectileBundles(entitySceneControlPinataFight2Inst_s* inst, uint32_t flags) {
  for (uint32_t i = 0; i < 2; ++i) {
    avatar::avatarInst_s* const avatar = inst->fighter[i].actor;
    if (avatar == nullptr) {
      continue;
    }
    const stats::statsCommon_s* const stats = ActorStats(avatar);
    char tagAid[kTagAidSize] = {};
    uint8_t aid[obj::kAidSize] = {};
    stats::statsCommonGetStatsAidFromTag(stats::statsCommonGetProjectileTag(stats), tagAid);
    asset::statsCommonGetStatsAidFromTag(tagAid, aid);
    asset::assetDbPackageManagerLoadUnit_s* const unit = &inst->projectileLoadUnit[i];
    asset::assetDbPackageManagerInitLoadUnit(unit);
    asset::assetDbPackageManagerLoadBundlesX(aid, unit, flags, 0);
  }
}
DETIP_NATIVE(sub_823CB280, entityScenecontrolPinataFight2SupportLoadProjectileBundles);

// entityScenecontrolPinataFight2SupportCreateLights(inst): a point light for each fighter that has none (in the scene of
// the first fighter whose scene has lights): marked a fighter's light (kind 3), at the fighter's position, its radius
// the fighter's size (its model's scale times its bounding sphere times its scale) times 1.6.
void entityScenecontrolPinataFight2SupportCreateLights(entitySceneControlPinataFight2Inst_s* inst) {
  scene::sceneLightWorkspace_s* lights = nullptr;
  avatar::avatarInst_s* const first = inst->fighter[0].actor;
  if (first != nullptr) {
    lights = app::appSceneGetLight(first->scene);
  }
  if (lights == nullptr) {
    avatar::avatarInst_s* const second = inst->fighter[1].actor;
    if (second == nullptr) {
      return;
    }
    lights = app::appSceneGetLight(second->scene);
    if (lights == nullptr) {
      return;
    }
  }
  for (uint32_t i = 0; i < 2; ++i) {
    entitySceneControlPinataFightInstFighter_s& slot = inst->fighter[i];
    if (inst->lights[i] != -1) {
      continue;
    }
    const int32_t ref = scene::sceneLightInsertPointLight(lights);
    inst->lights[i] = ref;
    if (ref == -1 || slot.actor == nullptr) {
      continue;
    }
    ml::mlVec pos;
    avatar::avatarPosGet(slot.actor, &pos);
    light::lightMainPointLight_s* const light = FindPointLight(lights, inst->lights[i]);
    if (light != nullptr) {
      light->type = kLightKindFighter;
    }
    scene::sceneLightSetPointLightPosition(lights, inst->lights[i], &pos);
    const int32_t placed = inst->lights[i];
    light::lightMainPointLight_s* const sized = FindPointLight(lights, placed);
    if (sized != nullptr) {
      const avatar::avatarInst_s* const fighter = slot.actor;
      const float size = fighter->_model.scale.z * fighter->_extent.animatedCylinder.boundingSphereRadius * fighter->scale.z;
      sized->radius = size * kLightScale;
    }
  }
}
DETIP_NATIVE(sub_823CB348, entityScenecontrolPinataFight2SupportCreateLights);

}  // namespace detip::native::entity::scenecontrol
