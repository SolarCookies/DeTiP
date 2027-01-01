// actor_inst, native: an actor instance: its construction (its body, mind and strategy made from its parameters), its
// destruction, replacing its parts, leaving the A* grid, and its save.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_pending.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"

namespace detip::native::actor {

namespace {

constexpr uint32_t kMsgInScene = 44;          // the scene with it
constexpr uint32_t kMsgConstructed = 87;      // the actor's own message: its params and fromStream
constexpr uint32_t kMsgSceneReady = 163;
constexpr uint32_t kMsgMindReleased = 167;
constexpr uint32_t kPartitionListParts = 2;
constexpr uint32_t kPadLocal = 1;
constexpr uint32_t kPadRemote = 2;
constexpr float kVPadValue = 5.0f;            // 0x40A00000
constexpr int32_t kLoadStageFromSave = 2;     // the serialise manager's stage while a save is loaded

// The node types of the actor's members.
constexpr uint32_t kNodeDraw = 3001;
constexpr uint32_t kNodeRegion = 3002;
constexpr uint32_t kNodeRot = 1011;   // mlRot_s
constexpr uint32_t kNodeVec = 1014;   // mlVec

// What a strategy's parameters start with: the object parameters, then the actor (at +0xB8 on the guest). The
// strategy's own parameter structure (actor_strategy_types.h) starts the same way.
struct StrategyParamsHead_s {
  obj::objParams_s params;
  Ptr<avatar::avatarInst_s> actor;
};

// A part of the actor as the object it is: every part starts with its objInst_s.
template <typename Part>
obj::objInst_s* PartObj(Part* part) {
  return reinterpret_cast<obj::objInst_s*>(part);
}

// The part at slot told it is in the actor's scene: message 44 with the scene, then message 163.
template <typename Part>
void TellInScene(avatar::avatarInst_s* actor, Ptr<Part>* slot) {
  actorMsgScene_s first;
  obj::objMsg_s second;
  obj::objMsgInit(&first.msg, kMsgInScene);
  first.scene = avatar::avatarInstGetScene(actor);
  obj::objMsgInit(&second, kMsgSceneReady);
  SendMsg(PartObj(slot->get()), &first.msg);
  SendMsg(PartObj(slot->get()), &second);
}

// The part at slot deleted, if there is one.
template <typename Part>
void DeletePart(Ptr<Part>* slot) {
  Part* part = *slot;
  if (part != nullptr) {
    obj::objFactoryDeleteInst(PartObj(part));
    *slot = nullptr;
  }
}

// The actor's mind's goals cleared, when it has a mind.
void ClearMindGoals(actorInst_s* self) {
  actorMindInst_s* mind = self->mind;
  if (mind != nullptr) {
    actorMindGoalListClear(mind);
  }
}

// A part made from an aid_ asset: a copy of its parameters opened, the actor put in it (setActor), the instance made
// into slot, the copy freed. Returns the copy (null when it could not be opened and checkCopy is set).
template <typename Part, typename SetActor>
obj::objParams_s* NewPart(avatar::avatarInst_s* actor, const char* aid, Ptr<Part>* slot, bool checkCopy, SetActor setActor) {
  uint8_t local[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(aid, local);
  obj::objParams_s* params = obj::objParamsAssetOpenDuplicate(local);
  if (checkCopy && params == nullptr) {
    return nullptr;
  }
  setActor(params, actor);
  *slot = reinterpret_cast<Part*>(obj::objFactoryNewInstX(params));
  gl::glMemFree(params);
  return params;
}

void SetBodyParamsActor(obj::objParams_s* params, avatar::avatarInst_s* actor) {
  reinterpret_cast<actorBodyParams_s*>(params)->actor = actor;
}

void SetMindParamsActor(obj::objParams_s* params, avatar::avatarInst_s* actor) {
  reinterpret_cast<actorMindParams_s*>(params)->actor = actor;
}

void SetStrategyParamsActor(obj::objParams_s* params, avatar::avatarInst_s* actor) {
  reinterpret_cast<StrategyParamsHead_s*>(params)->actor = actor;
}

// Whether the scene messages are sent: the actor is in a scene and no save is being loaded.
bool TellsScene(avatar::avatarInst_s* actor) {
  return avatar::avatarInstGetScene(actor) != nullptr && serialise::serialiseManagerGetStage() < kLoadStageFromSave;
}

// An object field of the actor (its body, mind or strategy) read or written through the obj factory, with no
// parameters; the result is not kept. The original reads the object straight into the field: the factory stores the
// new instance there before its constructors run, and the body's constructor from a stream reads the actor's body
// back for its animation table (pinataactorInstSetAnimTable). In 64 bit mode a Ptr is the pointer itself, so the
// factory is given the field; a 32 bit Ptr is an arena offset, so that mode goes through a local and the field is set
// only once the object is made.
template <typename Part>
void SerialiseObject(serialise::serialiseStream_s* stream, Ptr<Part>* field, const char* name) {
#if DETIP_NATIVE_POINTER_BITS == 64
  static_assert(sizeof(Ptr<Part>) == sizeof(obj::objInst_s*));
  serialise::serialiseStreamRW_ObjectX(stream, reinterpret_cast<obj::objInst_s**>(field), name, nullptr);
#else
  obj::objInst_s* object = PartObj(field->get());
  serialise::serialiseStreamRW_ObjectX(stream, &object, name, nullptr);
  *field = reinterpret_cast<Part*>(object);
#endif
}

}  // namespace

// _actorInstConstruct(actor, params, fromStream): a new actor takes its type, basis, flight model and threat from the
// parameters; its initial position and rotation, its pad values and net sync state reset; told it is constructed
// (message 87); then, unless it is read from a stream, its body, mind and (with a mind) strategy made from the
// parameters (an instance's parameters passed in, or an aid_ asset). Its virtual pad is the local or the remote one,
// and its partition entry marked for its parts. Always succeeds.
int32_t _actorInstConstruct(avatar::avatarInst_s* actor, const obj::objParams_s* params, int32_t fromStream) {
  actorInst_s* self = ActorOf(actor);
  const actorParams_s* own = ActorParamsOf(params);
  if (fromStream == 0) {
    self->type = own->type;
    self->basis = own->basis;
    self->flightModel = own->flightModel;
    self->threat = own->threat;
  }
  avatar::avatarPosGet(actor, &self->initialPosition);
  avatar::avatarRotGetPYR(actor, &self->initialRotation);
  actorNetSync_s* netsync = &self->_netsync;
  netsync->syncState = 0;
  netsync->manual = 0;
  netsync->updateFlags = 0;
  netsync->deadReckoning.timer = 0.0f;
  netsync->deadReckoning.interval = 1.0f;
  netsync->deadReckoning.oldPos = {0.0f, 0.0f, 0.0f};
  netsync->deadReckoning.newPos = {0.0f, 0.0f, 0.0f};
  for (uint32_t value = 0; value < kVPadValueCount; ++value) {
    self->_vpad.values[value] = kVPadValue;
  }
  actorMsgConstructed_s msg;
  obj::objMsgInit(&msg.msg, kMsgConstructed);
  msg.params = params;
  msg.fromStream = fromStream;
  SendMsg(actor, &msg.msg);
  *avatar::avatarInstGetAnimApplyMoveData(actor) = 0;
  if (fromStream == 0) {
    obj::objParams_s* bodyPtr = own->bodyPtr;
    if (bodyPtr != nullptr) {
      actorInstSetBodyPtr(actor, bodyPtr);
    } else {
      DeletePart(&self->body);
      if (IsAid(own->bodyAid)) {
        NewPart(actor, own->bodyAid, &self->body, false, SetBodyParamsActor);
      }
    }
    obj::objParams_s* mindPtr = own->mindPtr;
    if (mindPtr != nullptr) {
      actorInstSetMindPtr(actor, mindPtr);
    } else if (IsAid(own->mindAid)) {
      actorInstSetMindName(actor, own->mindAid, 0);
    }
    if (self->mind != nullptr) {
      obj::objParams_s* strategyPtr = own->strategyPtr;
      if (strategyPtr != nullptr) {
        DeletePart(&self->strategy);
        ClearMindGoals(self);
        actorInstSetStrategyPtr(actor, strategyPtr);
      } else if (IsAid(own->strategyAid)) {
        actorInstSetStrategyName(actor, own->strategyAid);
      }
    }
  }
  const obj::gameIdComplete_s& id = AsObj(actor)->_id.complete;
  const uint32_t isLocal = obj::objIdIsLocal(id.key, id.save);
  actorVPadSetPad(actor, static_cast<int8_t>(isLocal) == -1 ? kPadLocal : kPadRemote);
  uint32_t* listMask = avatar::avatarInstGetPartitionListMask(actor);
  *listMask |= kPartitionListParts;
  return 1;
}
DETIP_NATIVE(sub_821A5DD8, _actorInstConstruct);

// _actorInstDestruct(actor): its strategy deleted, its mind's goals cleared and the mind deleted, its pad released, its
// body deleted, and the actor taken off the actor list.
void _actorInstDestruct(avatar::avatarInst_s* actor) {
  actorInst_s* self = ActorOf(actor);
  DeletePart(&self->strategy);
  ClearMindGoals(self);
  DeletePart(&self->mind);
  actorVPadSetPad(actor, 0);
  DeletePart(&self->body);
  ds::dsLinkedListNode_s* node = &self->actorListNode;
  ds::dsLinkedListNode_s* prev = node->prevPtr;
  if (prev != nullptr) {
    prev->nextPtr = node->nextPtr;
  }
  ds::dsLinkedListNode_s* next = node->nextPtr;
  if (next != nullptr) {
    next->prevPtr = node->prevPtr;
  }
  node->prevPtr = nullptr;
  node->nextPtr = nullptr;
}
DETIP_NATIVE(sub_821A6030, _actorInstDestruct);

// actorInstSetBodyPtr(actor, params): the body replaced by one made from params (none for null).
void actorInstSetBodyPtr(avatar::avatarInst_s* actor, obj::objParams_s* params) {
  actorInst_s* self = ActorOf(actor);
  DeletePart(&self->body);
  if (params != nullptr) {
    SetBodyParamsActor(params, actor);
    self->body = reinterpret_cast<actorBodyInst_s*>(obj::objFactoryNewInstX(params));
  }
}
DETIP_NATIVE(sub_821A60F0, actorInstSetBodyPtr);

// actorInstSetMindName(actor, aid, fromStream): the mind replaced: the old one's goals cleared, told it is released
// (message 167) when the actor is in a scene, and deleted; a new one made from an aid_ asset, told it is in the scene
// unless it is read from a stream.
void actorInstSetMindName(avatar::avatarInst_s* actor, const char* aid, int32_t fromStream) {
  actorInst_s* self = ActorOf(actor);
  if (self->mind != nullptr) {
    actorMindGoalListClear(self->mind);
    if (avatar::avatarInstGetScene(actor) != nullptr) {
      obj::objMsg_s released;
      obj::objMsgInit(&released, kMsgMindReleased);
      SendMsg(PartObj(self->mind.get()), &released);
    }
    obj::objFactoryDeleteInst(PartObj(self->mind.get()));
    self->mind = nullptr;
  }
  if (aid == nullptr || !IsAid(aid)) {
    return;
  }
  NewPart(actor, aid, &self->mind, false, SetMindParamsActor);
  if (avatar::avatarInstGetScene(actor) == nullptr || fromStream != 0) {
    return;
  }
  TellInScene(actor, &self->mind);
}
DETIP_NATIVE(sub_821A6158, actorInstSetMindName);

// actorInstSetMindPtr(actor, params): the mind replaced by one made from params (none for null), told it is in the
// scene before a save's load stage.
void actorInstSetMindPtr(avatar::avatarInst_s* actor, obj::objParams_s* params) {
  actorInst_s* self = ActorOf(actor);
  DeletePart(&self->mind);
  if (params == nullptr) {
    return;
  }
  SetMindParamsActor(params, actor);
  self->mind = reinterpret_cast<actorMindInst_s*>(obj::objFactoryNewInstX(params));
  if (!TellsScene(actor)) {
    return;
  }
  TellInScene(actor, &self->mind);
}
DETIP_NATIVE(sub_821A6288, actorInstSetMindPtr);

// actorInstSetStrategyName(actor, aid) (IDA: rex_actorInstSetStrategyName): the strategy replaced: the old one
// deleted, the mind's goals cleared; a new one made from an aid_ asset, told it is in the scene before a save's load
// stage.
void actorInstSetStrategyName(avatar::avatarInst_s* actor, const char* aid) {
  actorInst_s* self = ActorOf(actor);
  DeletePart(&self->strategy);
  ClearMindGoals(self);
  if (aid == nullptr || !IsAid(aid)) {
    return;
  }
  if (NewPart(actor, aid, &self->strategy, true, SetStrategyParamsActor) == nullptr) {
    return;
  }
  if (!TellsScene(actor)) {
    return;
  }
  TellInScene(actor, &self->strategy);
}
DETIP_NATIVE(sub_821A6360, actorInstSetStrategyName);

// actorInstSetStrategyPtr(actor, params): a strategy made from params, told it is in the scene before a save's load
// stage (the old one is left as it is).
void actorInstSetStrategyPtr(avatar::avatarInst_s* actor, obj::objParams_s* params) {
  actorInst_s* self = ActorOf(actor);
  SetStrategyParamsActor(params, actor);
  self->strategy = reinterpret_cast<actorStrategyInst_s*>(obj::objFactoryNewInstX(params));
  if (!TellsScene(actor)) {
    return;
  }
  TellInScene(actor, &self->strategy);
}
DETIP_NATIVE(sub_821A6490, actorInstSetStrategyPtr);

// actorInstAStarUnregister(actor): the actor's path object taken off the A* grid and out of its extra cost zone, and
// the zones of the path objects of the avatars it overlapped set again.
void actorInstAStarUnregister(avatar::avatarInst_s* actor) {
  scene::scenePathObject_s* path = *avatar::avatarInstGetPathObject(actor);
  if (path == nullptr) {
    return;
  }
  scene::scenePathObjectAStarUnregister(path);
  scene::scenePathObjectClearExtraCostZone(path);
  const ds::dsList2_s* overlaps = scene::scenePathObjectGetIgnoreList(path);
  const uint8_t* end = overlaps->top;
  for (const uint8_t* block = overlaps->base; block < end; block += sizeof(Ptr<avatar::avatarInst_s>)) {
    avatar::avatarInst_s* other = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(block);
    scene::scenePathObjectSetExtraCostZone(*avatar::avatarInstGetPathObject(other));
  }
}
DETIP_NATIVE(sub_821A6538, actorInstAStarUnregister);

// actorInst_Serialise(stream, actor): an actor instance (2720 bytes on the guest): body, mind, strategy, _draw,
// _region, initialPosition, initialRotation, cutSceneActive, type, basis, flightModel, threat,
// playerControlledSometimes, astar.
int32_t actorInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* actor) {
  actorInst_s* self = ActorOf(actor);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, ActorInstanceSize());
  SerialiseObject(stream, &self->body, "body");
  SerialiseObject(stream, &self->mind, "mind");
  SerialiseObject(stream, &self->strategy, "strategy");
  SerialiseMember(stream, &self->_draw, "_draw", kNodeDraw, 1, actorDraw_Serialise);
  SerialiseMember(stream, &self->_region, "_region", kNodeRegion, 1, actorRegion_Serialise);
  SerialiseMember(stream, &self->initialPosition, "initialPosition", kNodeVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &self->initialRotation, "initialRotation", kNodeRot, 1, ml::mlRot_Serialise);
  serialise::RWInt(stream, &self->cutSceneActive, "cutSceneActive");
  serialise::RWInt(stream, &self->type, "type");
  serialise::RWInt(stream, &self->basis, "basis");
  serialise::RWInt(stream, &self->flightModel, "flightModel");
  serialise::RWInt(stream, &self->threat, "threat");
  serialise::RWBool(stream, &self->playerControlledSometimes, "playerControlledSometimes");
  SerialiseSubStructure(stream, &self->astarMarkAllAsOccupied, static_cast<uint32_t>(sizeof(self->astarMarkAllAsOccupied)), "astar", [&] {
    SetSize<uint32_t>(stream);
    serialise::RWBool(stream, &self->astarMarkAllAsOccupied, "markAllAsOccupied");
  });
  return 1;
}
DETIP_NATIVE(sub_821A65A8, actorInst_Serialise);

// actorInstGetBody(actor): the actor's body (+2416), which the vertex path code reads inline. Native only.
actorBodyInst_s* actorInstGetBody(const avatar::avatarInst_s* actor) {
  return ActorOf(actor)->body;
}

}  // namespace detip::native::actor
