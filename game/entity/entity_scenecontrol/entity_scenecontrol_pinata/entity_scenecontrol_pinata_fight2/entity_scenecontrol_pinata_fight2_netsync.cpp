// entity_scenecontrol_pinata_fight2_netsync, native: the fight's net sync: its create message (the two fighters' game
// ids and the fight's mode) packed, unpacked and made here, the mode and a fighter's result sent to the other boxes, and
// the fighters' interrupt steps.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netsync_support.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kStageExclusion = 39;
constexpr uint32_t kAbilityFight = 9;
constexpr const char* kTagFight2 = "aid_objparams_pinata_scenecontrol_fight2";  // 0x820E7310

using netsync::kGameIdBits;

// The fight's live messages: its mode (254) and a fighter's result (255).
constexpr uint32_t kMsgFightMode = 254;
constexpr uint32_t kMsgFightResult = 255;

// The game id of an avatar copied to `id`; a missing avatar packs as no id (key 0xFF, the rest 0; the sixth byte is
// left as the caller's stack had it in the original, cleared natively).
void CopyAvatarId(obj::gameIdComplete_s* id, const avatar::avatarInst_s* avatar) {
  if (avatar == nullptr) {
    *id = obj::gameIdComplete_s{};
    id->key = 0xFF;
    return;
  }
  *id = avatar->objectInstance._id.complete;
}

}  // namespace

// entitySceneControlPinataFight2NetSyncPackCreate(inst, buffer, offset): the two fighters' game ids (21 bits each) and
// the fight's mode written to the buffer at *offset, which moves past them.
void entitySceneControlPinataFight2NetSyncPackCreate(obj::objInst_s* object, uint8_t* buffer, uint32_t* offset) {
  auto* const inst = reinterpret_cast<entitySceneControlPinataFight2Inst_s*>(object);
  for (const entitySceneControlPinataFightInstFighter_s& fighter : inst->fighter) {
    obj::gameIdComplete_s id;
    CopyAvatarId(&id, fighter.actor);
    net::netPackCommonAvatarTo(buffer, &id, *offset, 1);
    *offset += kGameIdBits;
  }
  net::netPackInst_s* const pack = net::netPackGetFight2ModePack();
  net::netPackInstCompressTo(pack, buffer, &inst->mode, 0, *offset);
  *offset += net::netPackInstGetSizeInBits(pack);
}
DETIP_NATIVE(sub_823CAB00, entitySceneControlPinataFight2NetSyncPackCreate);

// entitySceneControlPinataFight2NetSyncGetCreateSize(inst): the create message's bits: the two game ids (42) and the
// mode pack's.
uint32_t entitySceneControlPinataFight2NetSyncGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return net::netPackInstGetSizeInBits(net::netPackGetFight2ModePack()) + 2 * kGameIdBits;
}
DETIP_NATIVE(sub_823CAAE0, entitySceneControlPinataFight2NetSyncGetCreateSize);

// entitySceneControlPinataFight2NetSyncUnpackCreate(inst, params, buffer, offset): the two fighters' game ids (21 bits
// each) and the fight's mode read from the buffer at *offset into the create params; *offset moves past them.
void entitySceneControlPinataFight2NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* const create = reinterpret_cast<entitySceneControlPinataFight2NetSyncCreateParams_s*>(params);
  net::netPackCommonAvatarFrom(buffer, &create->first, *offset, 1);
  *offset += kGameIdBits;
  net::netPackCommonAvatarFrom(buffer, &create->second, *offset, 1);
  *offset += kGameIdBits;
  net::netPackInst_s* const pack = net::netPackGetFight2ModePack();
  net::netPackInstCompressFrom(pack, buffer, &create->mode, 0, *offset);
  *offset += net::netPackInstGetSizeInBits(pack);
}
DETIP_NATIVE(sub_823CAC00, entitySceneControlPinataFight2NetSyncUnpackCreate);

// entitySceneControlPinataFight2NetSyncGetCreateParamsSize(params): the create params' size (96 bytes on the guest).
uint32_t entitySceneControlPinataFight2NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entitySceneControlPinataFight2NetSyncCreateParams_s));
}
DETIP_NATIVE(sub_823CAAF8, entitySceneControlPinataFight2NetSyncGetCreateParamsSize);

// entitySceneControlPinataFight2NetSyncCreateExecute(netSync, params): a fight another box made, made here: with both
// fighters in a scene the controller is created (its aid from the fight2 tag), takes them on (the stage freed, their
// trample masks kept on the host), starts in mode 0, takes their fight ability away and makes its lights. Without
// them the scene lets the pending create go. The controller, or null.
obj::objInst_s* entitySceneControlPinataFight2NetSyncCreateExecute(obj::objInst_s* netSync, obj::objNetSyncCreateParams_s* params) {
  auto* const create = reinterpret_cast<entitySceneControlPinataFight2NetSyncCreateParams_s*>(params);
  avatar::avatarInst_s* const first = reinterpret_cast<avatar::avatarInst_s*>(game::gameIdFindOwner(&create->first, 1, 1));
  avatar::avatarInst_s* const second = reinterpret_cast<avatar::avatarInst_s*>(game::gameIdFindOwner(&create->second, 1, 1));
  if (first == nullptr || second == nullptr || first->scene == nullptr || second->scene == nullptr) {
    avatar::netsync::avatarNetSyncScene_s* const waiting = avatar::avatarNetSyncGetSceneFromParams(create->base.generic.gameId.key);
    if (waiting != nullptr) {
      game::gameLiveSessionPropertiesRemoveRecord(waiting, params);
    }
    return nullptr;
  }
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(kTagFight2, aid);
  CopyAssetId(create->base.objParamsAid, aid);
  obj::objInst_s* const made = scene::_sceneControlNetSyncCreateExecute(netSync, params);
  if (made == nullptr) {
    return nullptr;
  }
  auto* const inst = reinterpret_cast<entitySceneControlPinataFight2Inst_s*>(made);
  if (!IsClient() && inst->stage != nullptr) {
    support::supportPinataStageFree(inst->stage, kStageExclusion);
    inst->stage = nullptr;
  }
  inst->fighter[0].actor = first;
  inst->fighter[1].actor = second;
  if (!IsClient()) {
    for (entitySceneControlPinataFightInstFighter_s& slot : inst->fighter) {
      entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(slot.actor);
      slot.trampleMask = static_cast<uint32_t>(strategy->_trample.enabledMask);
      strategy->_trample.enabledMask = 0;
    }
  }
  entitySceneControlPinataFight2SetMode(inst, kFightModeStart);
  support::supportPinataMsg_Send_AbilityModify(inst->fighter[0].actor, kAbilityFight, 0);
  support::supportPinataMsg_Send_AbilityModify(inst->fighter[1].actor, kAbilityFight, 0);
  entityScenecontrolPinataFight2SupportCreateLights(inst);
  return made;
}
DETIP_NATIVE(sub_823CAC88, entitySceneControlPinataFight2NetSyncCreateExecute);

// entitySceneControlPinataFight2NetSyncSendMode(inst, mode): the fight's game id and its new mode (through the mode
// pack) sent to the session's other boxes (message 254).
void entitySceneControlPinataFight2NetSyncSendMode(entitySceneControlPinataFight2Inst_s* inst, uint32_t mode) {
  net::netPackInst_s* const pack = net::netPackGetFight2ModePack();
  uint8_t* const buffer = netsync::GetDataBuffer(1);
  const uint32_t bits = net::netPackCommonAvatarTo(buffer, &inst->base.objInstance._id.complete, 0, 1);
  net::netPackInstCompressTo(pack, buffer, &mode, 0, bits);
  netsync::SendToSessionMembers(kMsgFightMode, buffer, net::netPackInstGetSizeInBits(pack) + bits, netsync::kChannelGame);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823CAE38, entitySceneControlPinataFight2NetSyncSendMode);

// meSendFightResult(inst, avatar, won) (name proposed): the fight's game id, the avatar's and whether it won sent to
// the session's other boxes (message 255, on the alert channel).
void meSendFightResult(entitySceneControlPinataFight2Inst_s* inst, avatar::avatarInst_s* avatar, uint32_t won) {
  uint8_t* const buffer = netsync::GetDataBuffer(1);
  const uint32_t offset = net::netPackCommonAvatarTo(buffer, &inst->base.objInstance._id.complete, 0, 1);
  net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, offset, 1);
  const uint32_t result = won != 0 ? 1u : 0u;
  const uint32_t bits = offset + kGameIdBits;
  net::netPackInstCompressTo(netsync::BoolPack(), buffer, &result, 0, bits);
  netsync::SendToSessionMembers(kMsgFightResult, buffer, net::netPackInstGetFirstEntryBits(netsync::BoolPack()) + bits, netsync::kChannelAlert);
  netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823CAFB0, meSendFightResult);

// The fight mode a live message from another box carries (message 254), as the fight's message handler inlines it:
// read through the mode pack after the fight's game id (native only, unmarked).
uint32_t entitySceneControlPinataFight2UnpackModeMsg(live::liveMsg_s* msg, uint32_t offset) {
  uint32_t mode = 0;
  uint8_t* const buffer = netsync::UnpackLiveMsg(msg, offset);
  net::netPackInstCompressFrom(net::netPackGetFight2ModePack(), buffer, &mode, 0, kGameIdBits);
  netsync::ReleaseDataBuffer(buffer);
  return mode;
}

// entityScenecontrolPinataFight2NetSyncCheckInterrupts(inst) (name proposed): each fighter's interrupt steps. Step 0: a
// fighter hit (fight state 5 or 6) whose move carries it backwards starts one (1). Step 1: once it is back in fight
// state 8 or 13 that state is kept, it walks back to its place (half way) with the A* off and fights again (2). Step 2:
// once its goals are done it gets its fight state back (0). Nonzero while a fighter is in a step.
uint32_t entityScenecontrolPinataFight2NetSyncCheckInterrupts(entitySceneControlPinataFight2Inst_s* inst) {
  constexpr float kBackShare = 0.5f;  // 0x820CC70C
  uint32_t interrupted = 0;
  for (uint32_t i = 0; i < 2; ++i) {
    entitySceneControlPinataFightInstFighter_s& slot = inst->fighter[i];
    avatar::avatarInst_s* const avatar = slot.actor;
    const uint32_t step = slot.hitBodgeMode;
    actor::actorMindInst_s* const mind = MindOf(avatar);
    bool busy = false;
    if (step == 0) {
      const int32_t state = AskFightState(avatar);
      if (state == 6 || state == 5) {
        ml::mlVec delta;
        if (avatar::avatarAnimGetMoveDataDeltaTranslationBase(avatar, 0, &delta) != 0) {
          if (delta.z < 0.0f) {
            slot.hitBodgeMode = 1;
            busy = true;
          }
        }
      }
    } else if (step == 1) {
      const int32_t state = AskFightState(avatar);
      if (state == 8 || state == 13) {
        slot.hitBodgeFightState = state;
        pinataobj::pinataobjAffectAStar(avatar, 0);
        entityScenecontrolPinataFight2LogicMoveBackToFightPosition(inst, i, kBackShare);
        pinataobj::pinataobjAffectAStar(avatar, 1);
        AddTransitionGoal(mind, kTransitionFight);
        slot.hitBodgeMode = 2;
        busy = true;
      }
    } else if (step == 2 && mind->_goal.sentinel.nextPtr == nullptr) {
      support::supportPinataMsg_Send_SetFightState(avatar, static_cast<uint32_t>(slot.hitBodgeFightState));
      slot.hitBodgeMode = 0;
      continue;
    }
    if (busy || slot.hitBodgeMode != 0) {
      interrupted |= 1;
    }
  }
  return interrupted;
}
DETIP_NATIVE(sub_823CA918, entityScenecontrolPinataFight2NetSyncCheckInterrupts);

}  // namespace detip::native::entity::scenecontrol
