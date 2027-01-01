// actor_message, native: the messages an actor answers: its own handling first, then its strategy's, mind's and
// body's; and its insertion into a scene.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_pending.h"
#include "game/actor/actor_support.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_control_types.h"
#include "game/stats/stats_types.h"

namespace detip::native::actor {

namespace {

constexpr uint32_t kMsgFollowedUp = 7;  // after its parts answer it, the actor tells itself message 110
constexpr uint32_t kMsgFollowUp = 110;

// The messages meHandleMessage answers itself, by what it does with them.
constexpr uint32_t kMsgSceneInsertAgain = 7;     // inserted again into its own scene
constexpr uint32_t kMsgAnimEvent = 11;           // an animation event, to actorAnimEventHandler
constexpr uint32_t kMsgForwardDeflect = 19;      // copied as message 20 to the other avatar
constexpr uint32_t kMsgLinkBoth = 20;            // message 57 to the actor and to the other avatar, each naming the other
constexpr uint32_t kMsgLinkSelf = 21;            // message 57 to the actor naming the other avatar
constexpr uint32_t kMsgHitReset = 39;            // the hit and deflect masks set aside and cleared
constexpr uint32_t kMsgHitSet = 40;              // the masks set from the message, the deflect mode from +12
constexpr uint32_t kMsgHitRestore = 41;          // the masks set aside by message 39 put back
constexpr uint32_t kMsgGetCylinder = 42;         // the actor's cylinder written out; the parts do not see it
constexpr uint32_t kMsgInScene = 44;             // the avatar's handling, then inserted into the scene
constexpr uint32_t kMsgHide = 46;                // hidden: off the visible lists
constexpr uint32_t kMsgShow = 47;                // shown: back on the draw lists and the look ats, its first timer counted down
constexpr uint32_t kMsgBodyFlag2 = 57;           // the body's first flag byte gets bit 2
constexpr uint32_t kMsgPadReleased = 160;        // for this actor: message 154 to the scene, and its pad let go
constexpr uint32_t kMsgResetReckoning = 163;     // the dead reckoning restarted at the actor's position
constexpr uint32_t kMsgReleaseMind = 167;        // the body's controllers deleted and its meters recalculated
constexpr uint32_t kMsgResetReckoningToo = 173;  // as 163

constexpr uint32_t kMsgDeflectForwarded = 20;  // the message 19 is forwarded as
constexpr uint32_t kMsgLink = 57;              // the message 20 and 21 send
constexpr uint32_t kMsgPadReleasedAll = 154;   // the message 160 sends to the scene

// The body's flag byte message 39, 40 and 41 set and clear (byte 8, bit 16), and the one 46 and 47 do (byte 8, bit 4).
constexpr uint32_t kBodyFlagByteHits = 8;
constexpr uint8_t kBodyFlagHitsOff = 16;
constexpr uint8_t kBodyFlagHidden = 4;
constexpr uint8_t kBodyFlagLinked = 2;  // byte 0, set by message 57

// The hit mask message 40 leaves the actor with.
constexpr uint32_t kHitMaskPhysical = 2;

// The regions an actor's scene insertion looks for: its bounding region (2) and its setup exclusion region (4).
constexpr uint32_t kRegionTypeBounding = 2;
constexpr uint32_t kRegionTypeActor = 4;

// The actor types that take region flags.
constexpr uint32_t kTypeRegionA = 1;
constexpr uint32_t kTypeRegionB = 4;

constexpr float kReckoningScale = 1.0f;  // 0x8215C734

// The cylinder message 42 writes: a cylinder shape of 32 bytes, valid.
constexpr uint8_t kCylinderSize = 32;

// A part's message handler (its class's), if the part exists. Returns the handler's answer, or 0 for no part (the
// original leaves the null part in r3).
template <typename Part>
uint32_t SendToPart(Part* part, obj::objMsg_s* msg) {
  if (part == nullptr) {
    return 0;
  }
  return SendMsg(reinterpret_cast<obj::objInst_s*>(part), msg);
}

// A bit of the body's flag byte `index` set or cleared.
void SetBodyFlag(actorBodyInst_s* body, uint32_t index, uint8_t bit, bool on) {
  uint8_t& flags = BodyFlags(body)[index];
  flags = on ? static_cast<uint8_t>(flags | bit) : static_cast<uint8_t>(flags & ~bit);
}

// The stats data of the actor's juice, null without a juice, a stats unit or data.
const stats::statsCommon_s* JuiceStats(const avatar::avatarInst_s* actor) {
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  if (juice == nullptr) {
    return nullptr;
  }
  const stats::statsManagerUnit_s* unit = juice->statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// Message 42: the actor's cylinder for a hit test: the actor's position as its base, its axis up by the y scale times
// the body's height, its radius the z scale times the body's radius.
void WriteCylinder(avatar::avatarInst_s* actor, actorMsgGetCylinder_s* msg) {
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  actorBodyInst_s* body = ActorOf(actor)->body;
  prim::PrimCylinder_s* out = msg->cylinder;
  const ml::mlVec* scale = avatar::avatarInstGetScale(body->actor);
  const float radius = scale->z * body->radius;
  const float height = scale->y * body->height;
  out->head.type = prim::kPrimTypeCylinder;
  out->head.size = kCylinderSize;
  out->head.valid = 1;
  out->base = pos;
  out->axis = {0.0f, height, 0.0f};
  out->radius = radius;
  msg->answered = 1;
}

// A meter of an entity pinata body emptied of its events and recalculated.
void RecalcMeter(entity::entityHappyMeter_s* meter, avatar::avatarInst_s* bodyActor, void (*recalc)(const void*, entity::entityHappyMeter_s*)) {
  entity::entityHappyMeterClearEvents(meter);
  recalc(bodyActor, meter);
}

// Message 167: the body's move and state controllers deleted (its state's entry and id cleared), and its happy and
// sweet and sour meters recalculated (the happy one only when the juice's stats allow it, the other only for a pest).
// The body is an entity pinata body here.
void ReleaseMind(avatar::avatarInst_s* actor) {
  const stats::statsCommon_s* info = JuiceStats(actor);
  actorBodyInst_s* body = ActorOf(actor)->body;
  actorMoveInst_s* move = body->_move.controller;
  if (move != nullptr) {
    obj::objFactoryDeleteInst(AsObj(move));
    body->_move.controller = nullptr;
  }
  actorBodyState_s* state = &body->_state;
  actorStateInst_s* controller = state->controller;
  if (controller != nullptr) {
    obj::objFactoryDeleteInst(AsObj(controller));
    state->controller = nullptr;
  }
  state->current = nullptr;
  state->id = 0;
  entity::entityBodyPinataInst_s* entityBody = reinterpret_cast<entity::entityBodyPinataInst_s*>(body);
  if (info != nullptr && stats::statsCommonGetNoHappyMeterRecalc(info) == 0) {
    RecalcMeter(entity::entityBodyGetHappyMeter(entityBody), body->actor, entity::meRecalcHappyMeterValue);
  }
  if (support::supportPinataTagIsPest(avatar::avatarInstGetTag(actor)) == 0) {
    return;
  }
  RecalcMeter(entity::entityBodyGetSweetNSourMeter(entityBody), body->actor, entity::meRecalcSweetNSourMeterValue);
}

// Whether the actor's type takes region flags.
bool TakesRegions(uint32_t type) {
  return type == kTypeRegionA || type == kTypeRegionB;
}

}  // namespace

// meActorSceneInsert(actor, scene, again): the actor linked into the scene's actor list; on a first insertion its
// position and rotation kept and its bounding and setup exclusion regions looked up; then its body's occupancy taken
// and, once, the actor given a path object in its scene.
void meActorSceneInsert(avatar::avatarInst_s* actor, app::appScene_s* scene, int32_t again) {
  actorInst_s* self = ActorOf(actor);
  ds::dsLinkedListNode_s* node = &self->actorListNode;
  ds::dsLinkedListNode_s* last = app::appSceneGetActorList(scene);
  while (last->prevPtr != nullptr) {
    last = last->prevPtr;
  }
  ds::dsLinkedListNode_s* next = last->nextPtr;
  last->nextPtr = node;
  node->prevPtr = last;
  node->nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = node;
  }
  const uint32_t regionKind = self->type;
  if (again == 0) {
    ml::mlVec pos;
    avatar::avatarPosGet(actor, &self->initialPosition);
    avatar::avatarRotGetPYR(actor, &self->initialRotation);
    if (avatar::avatarInstGetMarkerUniqueId(actor) != 0 && TakesRegions(self->type)) {
      avatar::avatarPosGet(actor, &pos);
      scene::sceneRegion_s* region = scene::sceneRegionGetRegionFlags(app::appSceneGetRegionWorkspace(scene), &pos, kRegionTypeBounding);
      if (region != nullptr) {
        self->_region.boundingRegion = region;
      }
    }
    if (TakesRegions(regionKind)) {
      avatar::avatarPosGet(actor, &pos);
      scene::sceneRegion_s* region = scene::sceneRegionGetRegionFlagsWithIgnoreOption(app::appSceneGetRegionWorkspace(scene), &pos, kRegionTypeActor, 0, AsObj(actor)->tag);
      if (region != nullptr) {
        self->_region.setupExclusionRegion = region;
      }
    }
  }
  ml::mlVec cylinder;
  actorBodyInst_s* body = self->body;
  const float radius = FuncsOf<actorBodyFunc_s>(AsObj(body))->getOccupancyRadius(body, &cylinder);
  actorBodyInst_s* bodyNow = self->body;
  const float pathingRadius = avatar::avatarInstGetScale(bodyNow->actor)->x * bodyNow->width * 0.5f;
  uint32_t occupancyModel = 1;
  uint32_t volumeMask = 0;
  const stats::statsCommon_s* info = JuiceStats(actor);
  if (info != nullptr) {
    occupancyModel = stats::statsCommonGetPathOccupancyModel(info);
    volumeMask = stats::statsCommonGetPathVolumeMask(info);
  }
  Ptr<scene::scenePathObject_s>* pathObject = avatar::avatarInstGetPathObject(actor);
  if (*pathObject != nullptr) {
    return;
  }
  const float height = avatar::avatarInstGetScale(actor)->y * (avatar::avatarInstGetExtentHeight(actor) - avatar::avatarInstGetExtentBelow(actor));
  scene::scenePathObjectSystem_s* pathObjects = app::appSceneGetPathObjects(avatar::avatarInstGetScene(actor));
  *pathObject = scene::scenePathObjectInsert(pathObjects, actor, 1, self->flightModel, bodyNow->_surface.affectedByMask, occupancyModel, volumeMask, 1, &cylinder, radius, height, pathingRadius, nullptr, nullptr);
}
DETIP_NATIVE(sub_821A7280, meActorSceneInsert);

// meHandleMessage(actor, msg): what the actor itself does with a message, then the avatar's handling. Returns nonzero
// when the actor's parts are to see the message too (all but message 42).
uint32_t meHandleMessage(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  actorInst_s* self = ActorOf(actor);
  switch (msg->id) {
    case kMsgSceneInsertAgain:
      meActorSceneInsert(actor, avatar::avatarInstGetScene(actor), 1);
      break;
    case kMsgAnimEvent:
      actorAnimEventHandler(actor, msg);
      break;
    case kMsgForwardDeflect: {
      const actorMsgDeflected_s* deflected = AsMsg<actorMsgDeflected_s>(msg);
      actorMsgDeflected_s query;
      obj::objMsgInit(&query.msg, kMsgDeflectForwarded);
      avatar::avatarInst_s* target = deflected->other;
      query.other = actor;
      query.id = deflected->id;
      query.answer = deflected->answer;
      query.push = deflected->push;
      query.normal = deflected->normal;
      SendMsg(target, &query.msg);
      break;
    }
    case kMsgLinkBoth: {
      const actorMsgAvatars_s* request = AsMsg<actorMsgAvatars_s>(msg);
      actorMsgAvatars_s link;
      obj::objMsgInit(&link.msg, kMsgLink);
      link.avatar = actor;
      link.other = request->avatar;
      SendMsg(actor, &link.msg);
      avatar::avatarInst_s* other = request->avatar;
      link.other = actor;
      link.avatar = other;
      SendMsg(other, &link.msg);
      break;
    }
    case kMsgLinkSelf: {
      actorMsgAvatars_s link;
      obj::objMsgInit(&link.msg, kMsgLink);
      link.avatar = actor;
      link.other = AsMsg<actorMsgAvatars_s>(msg)->avatar;
      SendMsg(actor, &link.msg);
      break;
    }
    case kMsgHitReset: {
      // Retail quirk: the masks are set aside, then the hit mask set aside is overwritten with the cleared one.
      actorBodyInst_s* body = self->body;
      uint32_t* hitMask = avatar::avatarInstGetHitIgnore(actor);
      uint32_t* deflectMask = avatar::avatarInstGetDeflectMask(actor);
      *avatar::avatarInstGetBackupHitMask(actor) = *hitMask;
      *avatar::avatarInstGetDeflectBackupMask(actor) = *deflectMask;
      *hitMask = 0;
      *deflectMask = 0;
      const uint32_t mask = *hitMask;
      *avatar::avatarInstGetBackupHitMask(actor) = mask;
      *hitMask = mask & ~2u;
      SetBodyFlag(body, kBodyFlagByteHits, kBodyFlagHitsOff, true);
      break;
    }
    case kMsgHitSet: {
      // Retail quirk: the hit mask from the message is overwritten with 2 at once.
      const actorMsgMasks_s* masks = AsMsg<actorMsgMasks_s>(msg);
      const uint32_t hit = masks->hitMask;
      const uint32_t surface = masks->surfaceMask;
      const uint32_t mode = masks->deflectMode;
      actorBodyInst_s* body = self->body;
      uint32_t* hitMask = avatar::avatarInstGetHitIgnore(actor);
      *hitMask = hit;
      *avatar::avatarInstGetDeflectMask(actor) = surface;
      *hitMask = kHitMaskPhysical;
      actorBodyHitSetDeflectMode(body, mode & 0xFFu);
      SetBodyFlag(body, kBodyFlagByteHits, kBodyFlagHitsOff, false);
      break;
    }
    case kMsgHitRestore: {
      actorBodyInst_s* body = self->body;
      *avatar::avatarInstGetHitIgnore(actor) = *avatar::avatarInstGetBackupHitMask(actor);
      *avatar::avatarInstGetDeflectMask(actor) = *avatar::avatarInstGetDeflectBackupMask(actor);
      actorBodyHitSetDeflectMode(body, body->_hit.deflection.backupMode);
      SetBodyFlag(body, kBodyFlagByteHits, kBodyFlagHitsOff, false);
      break;
    }
    case kMsgGetCylinder:
      WriteCylinder(actor, AsMsg<actorMsgGetCylinder_s>(msg));
      return 0;
    case kMsgInScene:
      avatar::_avatarMessageHandler(actor, msg);
      meActorSceneInsert(actor, AsMsg<actorMsgScene_s>(msg)->scene, 0);
      return 1;
    case kMsgHide: {
      actorBodyInst_s* body = self->body;
      support::supportAvatarHideRemoveFromVisibleLists(actor);
      SetBodyFlag(body, kBodyFlagByteHits, kBodyFlagHidden, true);
      break;
    }
    case kMsgShow: {
      actorBodyInst_s* body = self->body;
      avatar::avatarDrawAddToLists(actor, avatar::avatarInstGetScene(actor));
      ds::dsLinkedListNode_s* const first = actor->_target.listSentinel.nextPtr;
      if (first != nullptr) {
        scene::sceneTimer_s* const timer = reinterpret_cast<scene::sceneTimer_s*>(first);
        uint32_t count;
        std::memcpy(&count, timer->unknown_24, sizeof(count));
        --count;
        std::memcpy(timer->unknown_24, &count, sizeof(count));
      }
      avatar::avatarLookAtSceneInsert(actor);
      SetBodyFlag(body, kBodyFlagByteHits, kBodyFlagHidden, false);
      break;
    }
    case kMsgBodyFlag2:
      SetBodyFlag(self->body, 0, kBodyFlagLinked, true);
      break;
    case kMsgPadReleased: {
      const actorMsgPadReleased_s* released = AsMsg<actorMsgPadReleased_s>(msg);
      if (released->avatar == actor) {
        actorMsgAvatars_s all;
        obj::objMsgInit(&all.msg, kMsgPadReleasedAll);
        all.avatar = actor;
        scene::sceneObjMsgSendToAllInScene(released->scene, &all.msg);
        actorVPadSetPad(actor, 0);
      }
      break;
    }
    case kMsgResetReckoning:
    case kMsgResetReckoningToo: {
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      net::netDeadReckoningInit(&self->_netsync.deadReckoning, &pos, kReckoningScale);
      break;
    }
    case kMsgReleaseMind:
      ReleaseMind(actor);
      break;
    default:
      break;
  }
  avatar::_avatarMessageHandler(actor, msg);
  return 1;
}
DETIP_NATIVE(sub_821A6B68, meHandleMessage);

// _actorMessageHandler(actor, msg): the actor's own handling; unless it keeps the message to itself, the strategy, mind
// and body answer it in turn, and message 7 is followed by message 110 to the actor. Returns 0 for a message the actor
// kept, else the body's answer (0 without a body), or the actor's answer to 110.
uint32_t _actorMessageHandler(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  if (meHandleMessage(actor, msg) == 0) {
    return 0;
  }
  actorInst_s* self = ActorOf(actor);
  SendToPart(self->strategy.get(), msg);
  SendToPart(self->mind.get(), msg);
  const uint32_t answer = SendToPart(self->body.get(), msg);
  if (static_cast<int32_t>(msg->id) != static_cast<int32_t>(kMsgFollowedUp)) {
    return answer;
  }
  obj::objMsg_s next;
  obj::objMsgInit(&next, kMsgFollowUp);
  return SendMsg(actor, &next);
}
DETIP_NATIVE(sub_821A6A98, _actorMessageHandler);

}  // namespace detip::native::actor
