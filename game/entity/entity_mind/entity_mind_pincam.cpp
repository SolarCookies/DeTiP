// entity_mind_pincam, native: the pincam mind (the camera's mind): its messages, the avatars its camera goals follow
// when one is exchanged or removed, and its save.

#include "game/entity/entity_mind/entity_mind_pincam.h"

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_types.h"
#include "game/entity/entity_body/entity_body_pincam_support.h"
#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_achievegoal.h"
#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_initialisegoal.h"
#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_releasegoal.h"
#include "game/entity/entity_mind/entity_mind_pincam_pending.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

namespace {

// The pincam mind's table (0x83EDED30) and whether it is filled (the byte at 0x83EDEDE4).
pincam::ClassFuncTable<actor::actorMindFunc_s>& PincamMindFuncs() {
  static pincam::ClassFuncTable<actor::actorMindFunc_s> table{New<actor::actorMindFunc_s>(), false};
  return table;
}

// The constructor slot: ReturnOne (0x8237ACF8, the entity module's function that answers 1, which the table names
// dbLoctextInitLoctextAsset). A native slot has its own signature, so this stands in for it.
int32_t ConstructNothing([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return 1;
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityMindPincam_meInstMessage(reinterpret_cast<entityMindPincamInst_s*>(inst), msg);
}

// The messages the pincam mind takes (objMsg_e).
constexpr uint32_t kMsgAvatarExchanged = 159;  // the old avatar at +4, the new at +8
constexpr uint32_t kMsgAvatarRemoved = 160;    // the avatar at +4
constexpr uint32_t kMsgFightCamAvatars = 238;  // the fight camera's two avatars at +4 and +8
constexpr uint32_t kMsgAvatarHidden = 316;     // the avatar at +4

// The mind's first goal of an id, or null.
actor::actorMindGoal_s* FirstGoal(actor::actorMindInst_s* mind, uint32_t id) {
  for (ds::dsLinkedListNode_s* link = mind->_goal.sentinel.nextPtr; link != nullptr; link = link->nextPtr) {
    actor::actorMindGoal_s* goal = reinterpret_cast<actor::actorMindGoal_s*>(link);
    if (static_cast<int32_t>(goal->id) == static_cast<int32_t>(id)) {
      return goal;
    }
  }
  return nullptr;
}

template <typename Goal>
Goal* FirstGoalOf(actor::actorMindInst_s* mind, uint32_t id) {
  return reinterpret_cast<Goal*>(FirstGoal(mind, id));
}

}  // namespace

// entityMindPincam_meGetSize(sizeInfo): the sizes of a pincam mind and of its parameters (296 and 336 bytes on the
// guest).
void entityMindPincam_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityMindPincamInst_s);
  sizeInfo->parameters = sizeof(actor::actorMindParams_s);
}
DETIP_NATIVE(sub_823A03A8, entityMindPincam_meGetSize);

// entityMindPincamClassFuncGet(): the pincam mind's function table, filled on the first call: actorMindClassFuncInit's,
// with its own slots. The guest's first call returns what the base init leaves in r3; the table is returned here.
obj::objFunc_s* entityMindPincamClassFuncGet() {
  pincam::ClassFuncTable<actor::actorMindFunc_s>& table = PincamMindFuncs();
  return pincam::ClassFuncGet(table, [&table] {
    actor::actorMindFunc_s* funcs = table.funcs;
    actor::actorMindClassFuncInit(funcs);
    funcs->obj.getSize = entityMindPincam_meGetSize;
    funcs->obj.constructor = ConstructNothing;
    funcs->obj.destructor = obj::objNullDestructor;
    funcs->obj.message = Message;
    funcs->tick = entityMindActorMindTick;
    funcs->achieveGoal = _entityMindPincamAchieveGoal;
    funcs->initialiseGoal = _entityMindPincamInitialiseGoal;
    funcs->releaseGoal = _entityMindPincamReleaseGoal;
  });
}
DETIP_NATIVE(sub_823A03C0, entityMindPincamClassFuncGet);

// entityMindPincam_meInstMessage(mind, msg): an avatar exchanged or removed is followed in the camera goals (and the
// watched avatar forgotten when it is removed or hidden), the fight camera takes its two avatars; then the actor mind's
// message handler. The native actor handler answers nothing, so 0 is returned as the actor mind's slot does.
uint32_t entityMindPincam_meInstMessage(entityMindPincamInst_s* mind, obj::objMsg_s* msg) {
  const actor::actorMsgAvatars_s* avatars = reinterpret_cast<const actor::actorMsgAvatars_s*>(msg);
  switch (msg->id) {
    case kMsgAvatarExchanged:
      entityMindPincam_meHandleAvatarExchange(mind, avatars->avatar, avatars->other);
      break;
    case kMsgAvatarRemoved:
      if (avatars->avatar.get() == mind->banjoCam.oldFocalActor.get()) {
        mind->banjoCam.oldFocalActor = nullptr;
      }
      entityMindPincam_meHandleAvatarExchange(mind, avatars->avatar, nullptr);
      break;
    case kMsgFightCamAvatars: {
      auto* goal = FirstGoalOf<actor::actorMindGoal_AvatarCamFight_s>(&mind->mind, actor::actorMindGoalId_AvatarCamFight);
      if (goal != nullptr) {
        goal->extra.avatar1 = avatars->avatar;
        goal->extra.avatar2 = avatars->other;
      }
      break;
    }
    case kMsgAvatarHidden:
      if (avatars->avatar.get() == mind->banjoCam.oldFocalActor.get()) {
        mind->banjoCam.oldFocalActor = nullptr;
      }
      break;
    default:
      break;
  }
  actor::_actorMindMessageHandler(&mind->mind, msg);
  return 0;
}
DETIP_NATIVE(sub_823A0470, entityMindPincam_meInstMessage);

// entityMindPincam_meHandleAvatarExchange(mind, from, to): the first focal actor, fight, totem and bouncer board
// camera goal that follows the old avatar follows the new one instead (the fight camera either of its two), and so does
// the body's line of sight target.
void entityMindPincam_meHandleAvatarExchange(entityMindPincamInst_s* mind, avatar::avatarInst_s* from, avatar::avatarInst_s* to) {
  entityBodyPincamInst_s* body = EntityPincamBodyOf(pincam::BodyOf(mind->mind.actor));
  actor::actorMindInst_s* actorMind = &mind->mind;
  if (auto* goal = FirstGoalOf<actor::actorMindGoal_AvatarCamBoundedCam_s>(actorMind, actor::actorMindGoalId_AvatarCamBoundedCam); goal != nullptr && goal->extra.focalAvatar.get() == from) {
    goal->extra.focalAvatar = to;
  }
  if (auto* goal = FirstGoalOf<actor::actorMindGoal_AvatarCamFight_s>(actorMind, actor::actorMindGoalId_AvatarCamFight); goal != nullptr) {
    if (goal->extra.avatar1.get() == from) {
      goal->extra.avatar1 = to;
    } else if (goal->extra.avatar2.get() == from) {
      goal->extra.avatar2 = to;
    }
  }
  if (auto* goal = FirstGoalOf<actor::actorMindGoal_AvatarCamTotemCam_s>(actorMind, actor::actorMindGoalId_AvatarCamTotemCam); goal != nullptr && goal->extra.focalAvatar.get() == from) {
    goal->extra.focalAvatar = to;
  }
  if (auto* goal = FirstGoalOf<actor::actorMindGoal_AvatarCamBouncerBoardCam_s>(actorMind, actor::actorMindGoalId_AvatarCamBouncerBoardCam); goal != nullptr && goal->extra.focalAvatar.get() == from) {
    goal->extra.focalAvatar = to;
  }
  if (body->lineOfSight.target.get() == from) {
    body->lineOfSight.target = to;
  }
}
DETIP_NATIVE(sub_823A07C8, entityMindPincam_meHandleAvatarExchange);

// entityMindPincamInst_Serialise(stream, mind): the pincam mind's banjo cam: the focal actor it watched, the blend's
// position and timer, and the old look at.
int32_t entityMindPincamInst_Serialise(serialise::serialiseStream_s* stream, entityMindPincamInst_s* mind) {
  using namespace serialise;
  pincam::SetSize<entityMindPincamInst_s>(stream);
  entityMindPincamBanjoCam_s* banjoCam = &mind->banjoCam;
  pincam::SerialiseSubStructure(stream, banjoCam, "banjoCam", [&] {
    pincam::SetSize<entityMindPincamBanjoCam_s>(stream);
    RWPointer(stream, &banjoCam->oldFocalActor, "oldFocalActor");
    pincam::SerialiseMember(stream, &banjoCam->blendPos, "blendPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
    RWFloat(stream, &banjoCam->blendTimer, "blendTimer");
    pincam::SerialiseMember(stream, &banjoCam->oldLookAtPos, "oldLookAtPos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  });
  return 1;
}
DETIP_NATIVE(sub_823A08D8, entityMindPincamInst_Serialise);

}  // namespace detip::native::entity
