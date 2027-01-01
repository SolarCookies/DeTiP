// entity_state_pinata_performtrick, native: the perform trick state: a pinata performs a learned trick as a cutscene.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_performtrick.h"

#include <cstring>

#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/cutscene/cutscene_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_session/live_session_send.h"
#include "game/scene/scene_access.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace statehelp;

namespace {

using State = entityStatePinataPerformTrickInst_s;

constexpr uint32_t kMsgPostSerialise = 110;
constexpr uint32_t kMsgTrickId = 149;  // the live message of a trick
constexpr uint32_t kGameIdBits = 21;

constexpr uint32_t kStatTrickPerformed = 9248;
constexpr uint32_t kTrickPrimary = 1;
constexpr uint32_t kTrickSecondary = 2;
constexpr uint32_t kTrickNameSize = 100;

// The target group's trick bit, set while the trick plays.
constexpr uint8_t kTargetDisableTrick = 0x02;

// The transitions the transition message answers, the buttons they take and the state after the trick's own
// transition.
constexpr uint32_t kTransitionUnavailable = 68;
constexpr uint32_t kTransitionOther = 96;
constexpr uint32_t kButtonsOther = 20481;
constexpr uint32_t kButtonsStand = 32768;
constexpr uint32_t kTransitionAfterTrick = 62;
constexpr uint32_t kStateIdAfterTrick = 146;

// The state's function table (0x83EDF4D8) and whether it is filled (the byte at 0x83EDF588).
actor::ClassFuncTable<actor::actorStateFunc_s>& PerformTrickFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// The class slots in the obj and state table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStatePinataPerformTrick_meInstConstruct(StateOf<State>(inst), reinterpret_cast<const entityStatePinataPerformTrickParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  entityStatePinataPerformTrick_meInstDestruct(StateOf<State>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataPerformTrick_meInstMessage(StateOf<State>(inst), msg);
  return 0;
}

void PreAnim(actor::actorStateInst_s* state, [[maybe_unused]] pad::padInfo_s* pad) {
  entityStatePinataPerformTrick_meInstPreAnim(StateOf<State>(state));
}

}  // namespace

// entityStatePinataPerformTrick_meGetSize(sizeInfo): the sizes of the state and of its parameters (776 and 232 bytes
// on the guest).
void entityStatePinataPerformTrick_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(State);
  sizeInfo->parameters = sizeof(entityStatePinataPerformTrickParams_s);
}
DETIP_NATIVE(sub_8242B238, entityStatePinataPerformTrick_meGetSize);

// entityStatePinataPerformTrickClassFuncGet(): the state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataPerformTrickClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = PerformTrickFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataPerformTrick_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = Destruct;
    funcs->obj.message = Message;
    funcs->preAnim = PreAnim;
  });
}
DETIP_NATIVE(sub_8242B250, entityStatePinataPerformTrickClassFuncGet);

// entityStatePinataPerformTrick_meInstConstruct(state, params, fromStream): the body's look at off (inlined), and for a
// new state the trick set up: the stat of a performed trick set, the actor's position kept with no offset, the stand
// transition to leave by, the trick's name ("primary" or "secondary", the primary when this box is a Live client and no
// trick was asked for) and its cutscene picked (the paddle trick when the body is under water and the pinata knows its
// paddle tricks, else the plain trick), the nearby pinatas cheering unless this box is a session's client, the hit
// resolver off, and the cutscene's bundles asked for. 0 when there is no trick or no cutscene for it.
int32_t entityStatePinataPerformTrick_meInstConstruct(State* state, [[maybe_unused]] const entityStatePinataPerformTrickParams_s* params, int32_t fromStream) {
  actor::actorBodyInst_s* body = state->state.body;
  AddLookAtDisables(body, 1);
  if (fromStream != 0) {
    return 1;
  }
  entityBodyPinataAnimalInst_s* animal = EntityAnimalBodyOf(body);
  avatar::avatarInst_s* actor = state->state.body->actor;
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  const int32_t wanted = animal->_tricks.requestedTrick;
  char trickName[kTrickNameSize] = {};
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatTrickPerformed);
  avatar::avatarPosGet(actor, &state->posBeforeCutscene);
  state->posOffset = {0.0f, 0.0f, 0.0f};
  state->exitStateTransition = kTransitionStand;

  const char* name;
  if (live::liveSessionInstIsClient(0) != 0 && wanted == 0) {
    name = "primary";
  } else if (wanted == static_cast<int32_t>(kTrickPrimary)) {
    name = "primary";
  } else if (wanted == static_cast<int32_t>(kTrickSecondary)) {
    name = "secondary";
  } else {
    return 0;
  }
  CopyLabel(trickName, kTrickNameSize, name);

  animal->_tricks.currentTrick = animal->_tricks.requestedTrick;
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(0);
  if (session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0) {
    entityBodyPinataAnimalTricks_meCheerNearbyAnimals(body->actor);
  }
  animal->_tricks.trickRequestedTimer = 0.0f;
  animal->_tricks.requestedTrick = 0;
  DisableHitResolver(body);

  uint8_t aid[asset::kAidSize];
  bool paddle = false;
  if (body->_hit.water.isUnderWater != 0 && (juice->runtime.hasFlagsTo & kJuiceFlagPaddleTricks) != 0) {
    asset::assetIdPrintf(state->cutsAid, "aid_cutscene_pinata_actor_animal_%s_paddletrick%s", stats->common.assetModel, trickName);
    asset::statsCommonGetStatsAidFromTag(state->cutsAid, aid);
    paddle = asset::assetDbExists(aid) != 0 && asset::IsAid(state->cutsAid);
  }
  if (paddle) {
    state->underwater = 1;
  } else {
    asset::assetIdPrintf(state->cutsAid, "aid_cutscene_pinata_actor_animal_%s_trick%s", stats->common.assetModel, trickName);
    asset::statsCommonGetStatsAidFromTag(state->cutsAid, aid);
    if (asset::assetDbExists(aid) == 0) {
      return 0;
    }
    state->underwater = 0;
  }
  asset::statsCommonGetStatsAidFromTag(state->cutsAid, aid);
  if (asset::assetDbExists(aid) == 0 || !asset::IsAid(state->cutsAid)) {
    return 0;
  }
  SetTargetGroupDisableBits(EntityPinataBodyOf(body), kTargetDisableTrick, true);
  asset::assetDbPackageManagerInitLoadUnit(&state->loadUnit.unit);
  state->bundlesLoading = 1;
  asset::statsCommonGetStatsAidFromTag(state->cutsAid, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, &state->loadUnit.unit, 0, 1);
  return 1;
}
DETIP_NATIVE(sub_8242B2E0, entityStatePinataPerformTrick_meInstConstruct);

// entityStatePinataPerformTrick_meInstDestruct(state): the body's look at back on (inlined), its hit resolver on, the
// trick's cutscene cleaned up and the target group's trick bit cleared.
void entityStatePinataPerformTrick_meInstDestruct(State* state) {
  actor::actorBodyInst_s* body = state->state.body;
  AddLookAtDisables(body, 0xFF);
  actor::actorBodyHitEnableHitResolver(body);
  entityStatePinataPerformTrick_meCleanupCutscene(state);
  SetTargetGroupDisableBits(EntityPinataBodyOf(body), kTargetDisableTrick, false);
}
DETIP_NATIVE(sub_8242B5A0, entityStatePinataPerformTrick_meInstDestruct);

// entityStatePinataPerformTrick_meInstMessage(state, msg): after a load from a save (message 110) the trick's bundles
// load again (meLoadBundles, inlined: the load unit set up and the trick's bundle asked for) and its cutscene takes its
// post serialise step; the transition message goes to the transition code.
void entityStatePinataPerformTrick_meInstMessage(State* state, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgPostSerialise) {
    uint8_t aid[asset::kAidSize];
    asset::statsCommonGetStatsAidFromTag(state->cutsAid, aid);
    asset::assetDbExists(aid);  // its result unused, as the original's
    asset::assetDbPackageManagerInitLoadUnit(&state->loadUnit.unit);
    state->bundlesLoading = 1;
    uint8_t bundleAid[asset::kAidSize];
    asset::statsCommonGetStatsAidFromTag(state->cutsAid, bundleAid);
    asset::assetDbPackageManagerLoadBundlesX(bundleAid, &state->loadUnit.unit, 1, 0);
    cutscene::cutsceneStackNode_s* node = state->cutscene;
    if (node != nullptr) {
      cutscene::cutsceneInstPostSerialise(node);
    }
  } else if (id == kMsgStateTransition) {
    entityStatePinataPerformTrick_meProcessTransitionMsg(state, AsTransitionMsg(msg));
  }
}
DETIP_NATIVE(sub_8242B850, entityStatePinataPerformTrick_meInstMessage);

// entityStatePinataPerformTrick_meProcessTransitionMsg(state, msg): the buttons of a transition asked about during a
// trick: 68 is not taken (125), 96 takes 20481, the stand transitions 32768, the rest none.
void entityStatePinataPerformTrick_meProcessTransitionMsg([[maybe_unused]] State* state, entityMsgStateTransition_s* msg) {
  switch (msg->transition) {
    case kTransitionUnavailable:
      msg->transition = kTransitionNotTaken;
      msg->value = 0;
      return;
    case kTransitionOther:
      msg->value = static_cast<int32_t>(kButtonsOther);
      return;
    case kTransitionStand:
    case kTransitionStandQuick:
      msg->value = static_cast<int32_t>(kButtonsStand);
      return;
    default:
      msg->value = 0;
      return;
  }
}
DETIP_NATIVE(sub_8242B8E8, entityStatePinataPerformTrick_meProcessTransitionMsg);

// entityStatePinataPerformTrick_meTickCutscene(state): the trick's cutscene ticked by the frame's delta; a finished one
// is cleaned up. While it plays, the first frame the actor moves from the state's position sets the position offset.
void entityStatePinataPerformTrick_meTickCutscene(State* state) {
  cutscene::cutsceneStackNode_s* node = state->cutscene;
  if (node == nullptr) {
    return;
  }
  if (cutscene::cutsceneInstTick(node, nullptr, cutscene::cutsceneGetDeltaTick()) != 0) {
    entityStatePinataPerformTrick_meCleanupCutscene(state);
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(state->state.body->actor, &pos);
  if (!(state->posOffset.x == 0.0f) || !(state->posOffset.y == 0.0f) || !(state->posOffset.z == 0.0f)) {
    return;
  }
  state->posOffset = pos - state->posBeforeCutscene;
}
DETIP_NATIVE(sub_8242B9C0, entityStatePinataPerformTrick_meTickCutscene);

// entityStatePinataPerformTrick_meCleanupCutscene(state): the trick's cutscene freed (the body no longer in it), the
// trick's position offset cleared, the actor put back at the state's position and the trick's bundles freed.
void entityStatePinataPerformTrick_meCleanupCutscene(State* state) {
  cutscene::cutsceneStackNode_s* node = state->cutscene;
  avatar::avatarInst_s* actor = state->state.body->actor;
  if (node != nullptr) {
    cutscene::cutsceneInstFree(node, app::appSceneGetCutscenes(actor->scene));
    state->cutscene = nullptr;
    BodyFlag(EntityPinataBodyOf(actor::ActorOf(actor)->body.get()), kFlagInCutscene) = 0;
  }
  state->posOffset = {};
  actor::actorPosSet(actor, &state->posBeforeCutscene);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&state->loadUnit.unit);
}
DETIP_NATIVE(sub_8242BA98, entityStatePinataPerformTrick_meCleanupCutscene);

// entityStatePinataPerformTrickInstSendTrickId(actor, trick): every session member told the actor's trick (its game
// id, and a flag that is set for any trick but 1; message 149). The buffer and the packs are the live and net
// modules'; the values handed to a pack are host numbers.
void entityStatePinataPerformTrickInstSendTrickId(avatar::avatarInst_s* actor, uint32_t trick) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  net::netPackCommonAvatarTo(buffer, &actor->objectInstance._id.complete, 0, 1);
  const uint32_t flag = trick != kTrickPrimary ? 1u : 0u;
  live::netPackInst_s* boolPack = net::netPackPinataGetBoolPack();
  net::netPackInstCompressTo(boolPack, buffer, &flag, 0, kGameIdBits);
  const uint32_t bits = net::netPackInstGetFirstEntryBits(boolPack) + kGameIdBits;
  live::SendToSessionMembers(kMsgTrickId, buffer, bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8242BE00, entityStatePinataPerformTrickInstSendTrickId);

// entityStatePinataPerformTrickInst_Serialise(stream, state): the perform trick state (776 bytes on the guest): the
// trick's cutscene (made again on a read), the exit transition, whether it is underwater, the trick's cutscene asset
// and the positions before and during the cutscene. Returns 1.
int32_t entityStatePinataPerformTrickInst_Serialise(serialise::serialiseStream_s* stream, State* state) {
  using namespace serialise;
  constexpr uint32_t kNodeCutsceneStackNode = 9030;  // cutsceneStackNode_s
  constexpr uint32_t kNodeCutsAid = 1001;            // the asset id node type assetId_Serialise is given here
  constexpr const char* kNameCutscene = "cutscene";
  actor::SetSize<State>(stream);
  // The cutscene the state points to, which a read makes again (a read stream or its stub finds its node and, when
  // there is one, makes it, reads it and points the state at it; any other stream writes the one there is).
  const uint32_t type = stream->streamType;
  if (type == kStreamRead || type == kStreamReadStub) {
    serialiseTreeNode_s* node = serialiseStreamReadFindStructureNodeX(stream, kNodeCutsceneStackNode, kNameCutscene, 1);
    if (node != nullptr) {
      auto* made = static_cast<cutscene::cutsceneStackNode_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(cutscene::cutsceneStackNode_s))));
      serialiseStreamReadBeginStructureX2(stream, node, made, kNameCutscene, kNodeCutsceneStackNode);
      state->cutscene = made;
      cutscene::cutsceneStackNode_Serialise(stream, made);
      serialiseStreamRW_EndStructureX2(stream);
    }
  } else if (state->cutscene != nullptr) {
    cutscene::cutsceneStackNode_s* node = state->cutscene;
    serialiseStreamWriteBeginStructureX(stream, node, kNameCutscene, kNodeCutsceneStackNode, 1);
    cutscene::cutsceneStackNode_Serialise(stream, node);
    serialiseStreamRW_EndStructureX2(stream);
  }
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  RWBool(stream, &state->underwater, "underwater");
  actor::SerialiseMember(stream, &state->cutsAid, "cutsAid", kNodeCutsAid, 1, [&] { audio::assetIdText_Serialise(stream, state->cutsAid); });
  actor::SerialiseMember(stream, &state->posBeforeCutscene, "posBeforeCutscene", kNodeVec, 1, ml::mlVec_Serialise);
  actor::SerialiseMember(stream, &state->posOffset, "posOffset", kNodeVec, 1, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_8242BB20, entityStatePinataPerformTrickInst_Serialise);

// entityStatePinataPerformTrick_meInstPreAnim(state): once the trick's bundles are loaded, the trick's cutscene starts
// from where the actor stands (its position kept, the offset cleared, only its yaw kept) and the body is in a cutscene.
// While the cutscene plays it ticks. When there is none (it ended or never started) the body stands (paddling under
// water, tested for water), the owning box keeps its position as the body's wanted one, the exit transition is sent,
// and the next state is picked: 146 after transition 62; for the stand transitions the swimming stand while the body or
// the trick is under water and the stand otherwise; for others the stand on a remote copy and none on the owning box.
void entityStatePinataPerformTrick_meInstPreAnim(State* state) {
  if (state->bundlesLoading != 0) {
    if (asset::assetDbPackageManagerIsUnitLoaded(&state->loadUnit.unit) == 0) {
      return;
    }
    cutscene::cutsceneStackNode_s* node = state->cutscene;
    state->bundlesLoading = 0;
    if (node == nullptr) {
      avatar::avatarInst_s* actor = state->state.body->actor;
      avatar::avatarPosGet(actor, &state->posBeforeCutscene);
      state->posOffset = {};
      ml::mlRot_s rotation;
      avatar::avatarRotGetPYR(actor, &rotation);
      rotation.p = 0.0f;
      rotation.r = 0.0f;
      avatar::avatarRotSetPYR(actor, &rotation);
      uint8_t aid[asset::kAidSize];
      asset::statsCommonGetStatsAidFromTag(state->cutsAid, aid);
      app::appScene_s* scene = actor->scene;
      const uint32_t flags = support::supportPinataCutsceneGetFlags(aid);
      state->cutscene = cutscene::cutsceneInstCreate(app::appSceneGetCutscenes(scene), aid, flags, 1.0f, nullptr, actor, 1);
      BodyFlag(EntityPinataBodyOf(actor::ActorOf(actor)->body.get()), kFlagInCutscene) = 1;
    }
  }
  if (state->cutscene != nullptr) {
    entityStatePinataPerformTrick_meTickCutscene(state);
  }
  if (state->cutscene != nullptr) {
    return;
  }
  actor::actorBodyInst_s* body = state->state.body;
  avatar::avatarInst_s* actor = body->actor;
  if (state->underwater != 0) {
    actor::actorBodyAnimSetAnimSafe(body, "paddlestand1");
    support::supportPinataActorBodyTestForInWater(actor, body);
  } else {
    actor::actorBodyAnimSetAnimSafe(body, "stand1");
  }
  if (IsLocal(actor)) {
    ml::mlVec pos;
    avatar::avatarPosGet(actor, &pos);
    body->position.wanted = pos;
  }
  pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
  const int32_t transition = static_cast<int32_t>(state->exitStateTransition);
  actor::actorBodyInst_s* stateBody = state->state.body;
  uint32_t next;
  if (transition == static_cast<int32_t>(kTransitionAfterTrick)) {
    next = kStateIdAfterTrick;
  } else if (transition > 97 && transition <= 99) {
    next = stateBody->_hit.water.isUnderWater != 0 || state->underwater != 0 ? kStateIdSwimStand : kStateIdStand;
  } else {
    next = IsLocal(stateBody->actor) ? 0u : kStateIdStand;
  }
  state->state.wantedStateId = next;
}
DETIP_NATIVE(sub_8242B640, entityStatePinataPerformTrick_meInstPreAnim);

}  // namespace detip::native::entity
