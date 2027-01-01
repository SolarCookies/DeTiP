// actor_mind_message, native: the messages a mind answers: an object going away that it was focused on or looking at.

#include "game/actor/actor_mind.h"
#include "game/actor/actor_support.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// objMsg_e: an object removed (the object at +4) and a scene look at removed (the look at at +4).
constexpr uint32_t kMsgObjectRemoved = 160;
constexpr uint32_t kMsgLookAtRemoved = 172;

struct MsgObjectRemoved {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> object;
};

struct MsgLookAtRemoved {
  obj::objMsg_s header;
  Ptr<scene::sceneLookAt_s> lookAt;
};

}  // namespace

// _actorMindMessageHandler(mind, msg): an object removed stops being the focal actor; a look at removed stops being
// looked at (its time and expiry cleared).
void _actorMindMessageHandler(actorMindInst_s* mind, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgObjectRemoved) {
    if (mind->focalActor == AsMsg<MsgObjectRemoved>(msg)->object) {
      mind->focalActor = nullptr;
    }
    return;
  }
  if (id != kMsgLookAtRemoved || mind->_lookat.lookat != AsMsg<MsgLookAtRemoved>(msg)->lookAt) {
    return;
  }
  mind->_lookat.lookat = nullptr;
  mind->_lookat.time = 0.0f;
  mind->_lookat.expiryTime = 0.0f;
}
DETIP_NATIVE(sub_821BC3D0, _actorMindMessageHandler);

}  // namespace detip::native::actor
