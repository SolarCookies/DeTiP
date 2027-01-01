// actor_body_message, native: the body's message handler, which an actor's message reaches after the actor's own
// handling, its strategy and its mind.

#include "game/actor/actor_body/actor_body_support.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The messages the body answers (objMsg_e ids).
constexpr uint32_t kMsgAnimEvent = 0x0B;
constexpr uint32_t kMsgStop = 0x0E;
constexpr uint32_t kMsgSceneInsert = 0x2C;
constexpr uint32_t kMsgReset = 0x5A;
constexpr uint32_t kMsgSurfaceOverride = 0x5E;  // the surface type at +4, held for two frames
constexpr uint32_t kMsgObjectGone = 0xA0;       // the object at +4

// The frames a surface override from a message holds.
constexpr uint16_t kSurfaceOverrideFrames = 2;

// The flag byte 3 bit a reset clears.
constexpr uint8_t kFlagBitResetCleared = 0x04;

// The zero vector (mlVecConstOrigin, 0x820EB760).
constexpr ml::mlVec kOrigin{0.0f, 0.0f, 0.0f};

// The payload of the surface override and object gone messages.
struct actorBodyMsgByte_s {
  obj::objMsg_s head;
  uint8_t value;
};

struct actorBodyMsgObject_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> object;
};

}  // namespace

// _actorBodyMessageHandler(body, msg): the body's state object and move controller see the message first; then an
// anim event goes to the anim event handler, a stop zeroes the avatar's velocity and the wanted one, a scene insert
// records the position and takes the initial state, a reset puts the avatar back where it was first put (position and
// rotation) and takes the default state, a surface override is held for two frames, and an object that went away is
// dropped from the synced avatars and the hit results. Returns the move controller's answer, or the anim event
// handler's or the state's when the message ends in one. (The original returns whatever its last call left in r3; the
// calls whose results are not meaningful return 0 here.)
uint32_t _actorBodyMessageHandler(actorBodyInst_s* body, obj::objMsg_s* msg) {
  if (body->_state.controller != nullptr) {
    SendMsg(AsObj(body->_state.controller.get()), msg);
  }
  uint32_t result = 0;
  if (body->_move.controller != nullptr) {
    result = SendMsg(AsObj(body->_move.controller.get()), msg);
  }
  avatar::avatarInst_s* avatar = body->actor;
  switch (msg->id) {
    case kMsgAnimEvent:
      return actorBodyAnimEventHandler(body, msg);
    case kMsgStop:
      avatar::avatarVelocitySet(avatar, &kOrigin);
      actorBodyMoveSetWantedVelocity(body, &kOrigin);
      return 0;
    case kMsgSceneInsert: {
      ml::mlVec pos;
      avatar::avatarPosGet(avatar, &pos);
      actorBodyInst_s* avatarBody = BodyOf(avatar);
      if (avatarBody != nullptr) {
        avatarBody->position.wanted = pos;
      }
      actorBodyRotationClearWantedRotation(body);
      const uint32_t state = body->_state.initialStateId;
      if (state != 0) {
        actorBodyStateSetState(body, state);
      }
      avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatar, body->boundingVolumeMask);
      avatar::avatarPartitionUpdateOccupancy(avatar, 0);
      return 0;
    }
    case kMsgReset: {
      const actorInst_s* actor = ActorOf(avatar);
      const ml::mlVec pos = actor->initialPosition;
      const ml::mlRot_s rotation = actor->initialRotation;
      actorPosSet(avatar, &pos);
      avatar::avatarRotSetPYR(avatar, &rotation);
      actorBodyInst_s* avatarBody = BodyOf(avatar);
      if (avatarBody != nullptr) {
        actorBodyRotationClearWantedRotation(avatarBody);
      }
      uint8_t* flags = BodyFlags(body);
      flags[3] = static_cast<uint8_t>(flags[3] & ~kFlagBitResetCleared);
      const uint32_t state = body->_state.defaultStateId;
      if (state != 0) {
        return actorBodyStateSetState(body, state);
      }
      return result;
    }
    case kMsgSurfaceOverride: {
      const uint8_t type = AsMsg<actorBodyMsgByte_s>(msg)->value;
      body->_surface.override.counter = kSurfaceOverrideFrames;
      body->_surface.override.type = type;
      return result;
    }
    case kMsgObjectGone: {
      const avatar::avatarInst_s* gone = AsMsg<actorBodyMsgObject_s>(msg)->object;
      if (body->_anim.syncAvatar == gone) {
        body->_anim.syncAvatar = nullptr;
      }
      if (body->_anim.syncAvatar2 == gone) {
        body->_anim.syncAvatar2 = nullptr;
      }
      for (uint32_t i = 0; i < kBodyHitResults; ++i) {
        if (gone == body->_hit.hitResults[i].avatar) {
          body->_hit.hitResults[i].avatar = nullptr;
        }
      }
      return result;
    }
    default:
      return result;
  }
}
DETIP_NATIVE(sub_821A33D0, _actorBodyMessageHandler);

}  // namespace detip::native::actor
