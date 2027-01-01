// entity mind pinata animal stuck, native (stage 1 game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/
// entity_mind_pinata_animal_stuck.cpp): an animal stuck behind other avatars: asking them to move, its contacts, its
// save.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_stuck.h"

#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "ml/ml_constants.h"

namespace detip::native::entity {

namespace {

// entityMindPinataAnimalStuckInst_s.mode.
constexpr int32_t kStuckModeClear = 0;
constexpr int32_t kStuckModeContactDetected = 1;
constexpr int32_t kStuckModeWaiting = 2;  // the other avatar cannot move: wait a while
constexpr int32_t kStuckModeStuck = 3;    // the actor is told to trample the other avatar

constexpr float kStuckWaitTime = 4.0f;  // 0x8216118C

// entityMindPinataAnimalStuckContact_s.status.
constexpr int32_t kContactTouching = 1;
constexpr int32_t kContactLeaving = 2;

constexpr float kContactValidTime = 2.0f;                                // 0x820E6F80
constexpr float kContactDecayTime = std::bit_cast<float>(0x3F99999Au);  // 1.2 (0x821611E8)

// objMsg_e.
constexpr uint32_t kMsgAvatarRemoved = 160;    // the avatar at +4
constexpr uint32_t kMsgTrampleAvatar = 615;    // the actor at +4: it is stuck and should trample
constexpr uint32_t kMsgStuckAvatarDone = 644;  // the avatar at +4: the one the mind waits for

// pinataactorBody flag 52 (+0x444): the body keeps no contacts (it flies, or is busy).
constexpr uint32_t kFlagUseOldFloor = 52;

// meSetMode(clear), inlined: no mode, nobody waited for, no fail timer and no contacts.
void ClearStuck(entityMindPinataAnimalStuckInst_s* stuck) {
  stuck->mode = kStuckModeClear;
  stuck->waitingForAvatar = nullptr;
  stuck->failTimer = 0.0f;
  stuck->persistentContacts.listSize = 0;
  stuck->persistentContacts.top = stuck->persistentContacts.base;
}

// supportPinataMsg_Send_ActorStuck, inlined: the actor told it is stuck (message 615 with itself at +4).
void SendActorStuck(avatar::avatarInst_s* actor) {
  entityMsgAvatar_s msg;
  msg.msg.id = kMsgTrampleAvatar;
  msg.avatar = actor;
  SendAvatarMsg(actor, &msg.msg);
}

// The persistent contact of `avatar`, null when it has none.
entityMindPinataAnimalStuckContact_s* FindContact(entityMindPinataAnimalStuckInst_s* stuck, const avatar::avatarInst_s* avatar) {
  for (uint8_t* contact = stuck->persistentContacts.base; contact < stuck->persistentContacts.top.get(); contact += sizeof(entityMindPinataAnimalStuckContact_s)) {
    entityMindPinataAnimalStuckContact_s* const unit = reinterpret_cast<entityMindPinataAnimalStuckContact_s*>(contact);
    if (unit->avatar == avatar) {
      return unit;
    }
  }
  return nullptr;
}

// dsList2Insert, inlined: a block appended to the persistent contact list, the list grown first when it is full
// (glMemRealloc, or glMemAlloc for a list with no memory yet).
entityMindPinataAnimalStuckContact_s* AppendContact(entityMindPinataAnimalStuckInst_s* stuck) {
  ds::dsList2_s& list = stuck->persistentContacts;
  if (list.top.get() == list.max.get()) {
    uint8_t* const base = list.base;
    const uint32_t used = static_cast<uint32_t>(list.top.get() - base);
    const uint32_t size = static_cast<uint32_t>(list.allocSize) * list.blockSize + used;
    uint8_t* const memory = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
    list.base = memory;
    list.top = memory + used;
    list.max = memory + size;
  }
  list.listSize = static_cast<uint16_t>(list.listSize + 1);
  uint8_t* const slot = list.top;
  list.top = slot + list.blockSize;
  return reinterpret_cast<entityMindPinataAnimalStuckContact_s*>(slot);
}

// meUpdatePersistentContacts(mind): the contacts this tick did not see start leaving (forgotten after 1.2 seconds); one
// it saw again whose wait has run out is the avatar to ask when it is within a quarter turn ahead, dropped otherwise.
// Returns that avatar, or null.
avatar::avatarInst_s* meUpdatePersistentContacts(entityMindPinataAnimalInst_s* mind) {
  uint32_t count = mind->_stuck.persistentContacts.listSize;
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  ds::dsList2_s* const list = &mind->_stuck.persistentContacts;
  uint32_t i = 0;
  while (i < count) {
    entityMindPinataAnimalStuckContact_s* const contact = reinterpret_cast<entityMindPinataAnimalStuckContact_s*>(list->base + list->blockSize * i);
    const int32_t state = contact->status;
    if (state == kContactTouching) {
      if (contact->wasContactThisTick == 0) {
        contact->decayTimer = kContactDecayTime;
        contact->status = kContactLeaving;
      } else if (WordIsSet(contact->validTimer)) {
        if (CountDown(contact->validTimer, actor->_timer.secs) == 0.0f) {
          const float yaw = avatar::avatarRotGetRelativeYawToAvatar(AnimalActor(mind), contact->avatar);
          if (std::fabs(yaw) <= ml::kHalfPi) {
            return contact->avatar;
          }
          ds::dsList2RemoveBlock(list, contact);
          --count;
          continue;
        }
      }
    } else if (state == kContactLeaving && WordIsSet(contact->decayTimer)) {
      if (CountDown(contact->decayTimer, actor->_timer.secs) == 0.0f) {
        ds::dsList2RemoveBlock(list, contact);
        --count;
        continue;
      }
    }
    ++i;
    contact->wasContactThisTick = 0;
  }
  return nullptr;
}
DETIP_NATIVE(sub_82399380, meUpdatePersistentContacts);

// meDetectContacts(mind): the avatars the body touches this tick (its deflect's contact list) kept in the mind's
// persistent contacts: a new one is added touching with a valid timer of 2, a leaving one touches again, any other not
// touching gets its timer back to 2; each is marked as a contact this tick. A body with flag 52 keeps none. Whether
// there are contacts.
uint32_t meDetectContacts(entityMindPinataAnimalInst_s* mind) {
  entityBodyPinataInst_s* const body = AnimalBody(mind);
  if (PinataBodyFlag(body, kFlagUseOldFloor) != 0) {
    return 0;
  }
  entityMindPinataAnimalStuckInst_s* const stuck = &mind->_stuck;
  const uint8_t* const end = body->_deflect.contacts.top;
  for (const uint8_t* touched = body->_deflect.contacts.base; touched < end; touched += sizeof(Ptr<avatar::avatarInst_s>)) {
    avatar::avatarInst_s* const avatar = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(touched);
    entityMindPinataAnimalStuckContact_s* contact = FindContact(stuck, avatar);
    if (contact == nullptr) {
      contact = AppendContact(stuck);
      contact->validTimer = kContactValidTime;
      contact->avatar = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(touched);
      contact->status = kContactTouching;
    } else if (contact->status != kContactTouching) {
      if (contact->status != kContactLeaving) {
        contact->validTimer = kContactValidTime;
      } else {
        // The original loads the timer and stores it back (lfs, stfs), which only quiets a signaling NaN.
        contact->validTimer = contact->validTimer;
      }
      contact->status = kContactTouching;
    }
    contact->wasContactThisTick = 1;
  }
  return stuck->persistentContacts.listSize != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82399210, meDetectContacts);

}  // namespace

// _entityMindPinataAnimalStuckMessageHandler(mind, msg): an avatar removed from the scene is dropped from the stuck
// state (meSetMode clear, inlined, when it was the one waited for or the last contact; the walk skips the contact after
// each one it removes and runs to the old end of the list, as the original does); the waited for avatar being done
// tells the actor it is stuck (supportPinataMsg_Send_ActorStuck, inlined).
void _entityMindPinataAnimalStuckMessageHandler(entityMindPinataAnimalInst_s* mind, obj::objMsg_s* msg) {
  entityMindPinataAnimalStuckInst_s* const stuck = &mind->_stuck;
  if (msg->id == kMsgAvatarRemoved) {
    const avatar::avatarInst_s* const avatar = reinterpret_cast<const entityMsgAvatar_s*>(msg)->avatar;
    if (avatar == stuck->waitingForAvatar) {
      stuck->waitingForAvatar = nullptr;
      ClearStuck(stuck);
      return;
    }
    const uint8_t* const top = stuck->persistentContacts.top;
    for (uint8_t* cursor = stuck->persistentContacts.base; cursor < top; cursor += sizeof(entityMindPinataAnimalStuckContact_s)) {
      entityMindPinataAnimalStuckContact_s* const contact = reinterpret_cast<entityMindPinataAnimalStuckContact_s*>(cursor);
      if (avatar != contact->avatar) {
        continue;
      }
      contact->avatar = nullptr;
      ds::dsList2RemoveBlock(&stuck->persistentContacts, contact);
      if (stuck->persistentContacts.listSize == 0) {
        ClearStuck(stuck);
        return;
      }
    }
    return;
  }
  if (msg->id == kMsgStuckAvatarDone && stuck->waitingForAvatar == reinterpret_cast<const entityMsgAvatar_s*>(msg)->avatar) {
    SendActorStuck(AnimalActor(mind));
    stuck->mode = kStuckModeStuck;
  }
}
DETIP_NATIVE(sub_82398EB0, _entityMindPinataAnimalStuckMessageHandler);

// entityMindPinataAnimalStuckTick(mind): clear, contacts make it detect them; on contact it asks the contact that stays
// to move out of the way of its destination (by its stand space radius, the actor's scale z times the body's radius:
// entityMindPinataAnimalStuckSendMoveOffMyDestination, inlined), clearing when the contacts are gone; waiting, the
// actor is told it is stuck once the timer runs out (avatarTimerCountDown and supportPinataMsg_Send_ActorStuck,
// inlined).
void entityMindPinataAnimalStuckTick(entityMindPinataAnimalInst_s* mind) {
  entityMindPinataAnimalStuckInst_s* const stuck = &mind->_stuck;
  const int32_t mode = stuck->mode;
  if (mode == kStuckModeClear) {
    if (meDetectContacts(mind) != 0) {
      stuck->mode = kStuckModeContactDetected;
    }
    return;
  }
  if (mode == kStuckModeContactDetected) {
    if (meDetectContacts(mind) == 0) {
      ClearStuck(stuck);
      return;
    }
    avatar::avatarInst_s* const avatar = meUpdatePersistentContacts(mind);
    stuck->waitingForAvatar = avatar;
    if (avatar == nullptr) {
      return;
    }
    const actor::actorBodyInst_s* const body = ActorPart(AnimalActor(mind))->body;
    const ml::mlVec* const destination = &mind->mind.destinationPositionStack[mind->mind.destinationPositionIndex];
    const float radius = body->actor->scale.z * body->radius;
    entityMindPinataAnimalStuckSendMoveOutOfMyWay(mind, avatar, destination, radius);
    return;
  }
  if (static_cast<uint32_t>(mode) >= static_cast<uint32_t>(kStuckModeStuck) || !WordIsSet(stuck->failTimer)) {
    return;
  }
  if (CountDown(stuck->failTimer, AnimalActor(mind)->_timer.secs) != 0.0f) {
    return;
  }
  SendActorStuck(AnimalActor(mind));
  stuck->mode = kStuckModeStuck;
}
DETIP_NATIVE(sub_82398FE8, entityMindPinataAnimalStuckTick);

// entityMindPinataAnimalStuckSendMoveOutOfMyWay(mind, avatar, position, radius): the avatar asked to get out of the way
// of the position (supportPinataMsg_Send_ActorGetOutOfMyWay) and waited for. When it is not blocked: an avatar that
// neither moves nor can be trampled gets trampled (the actor is told so), else the mind waits 4 seconds. Returns 1, or
// 0 when it is blocked.
uint32_t entityMindPinataAnimalStuckSendMoveOutOfMyWay(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* avatar, const ml::mlVec* position, float radius) {
  uint32_t blocked = 0;
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  const uint32_t moving = support::supportPinataMsg_Send_ActorGetOutOfMyWay(avatar, actor, position, radius, &blocked);
  mind->_stuck.waitingForAvatar = avatar;
  if (blocked != 0) {
    return 0;
  }
  const uint32_t trampled = support::supportPinataMsg_Send_CanBeTrampledByActor(avatar, actor);
  if (moving == 0 && trampled == 0) {
    SendActorStuck(AnimalActor(mind));
    mind->_stuck.mode = kStuckModeStuck;
    return 1;
  }
  mind->_stuck.mode = kStuckModeWaiting;
  mind->_stuck.failTimer = kStuckWaitTime;
  return 1;
}
DETIP_NATIVE(sub_82399148, entityMindPinataAnimalStuckSendMoveOutOfMyWay);

// entityMindPinataAnimalStuckInst_Serialise(stream, stuck): the stuck block (32 bytes on the guest): mode, failTimer,
// waitingForAvatar, then each persistent contact (status, avatar, validTimer, decayTimer, wasContactThisTick) through
// the list's serialise walk.
int32_t entityMindPinataAnimalStuckInst_Serialise(serialise::serialiseStream_s* stream, entityMindPinataAnimalStuckInst_s* stuck) {
  using namespace serialise;
  SetSize(stream, sizeof(entityMindPinataAnimalStuckInst_s));
  RWIntLeaveSuccess(stream, &stuck->mode, "mode");
  RWFloat(stream, &stuck->failTimer, "failTimer");
  RWPointer(stream, &stuck->waitingForAvatar, "waitingForAvatar");
  ds::dsList2_s* const list = &stuck->persistentContacts;
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, list, sizeof(entityMindPinataAnimalStuckContact_s), "persistentContactList"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, list, block)) {
    entityMindPinataAnimalStuckContact_s* const contact = reinterpret_cast<entityMindPinataAnimalStuckContact_s*>(block);
    RWIntLeaveSuccess(stream, &contact->status, "status");
    RWPointer(stream, &contact->avatar, "avatar");
    RWFloat(stream, &contact->validTimer, "validTimer");
    RWFloat(stream, &contact->decayTimer, "decayTimer");
    RWBool(stream, &contact->wasContactThisTick, "wasContactThisTick");
  }
  return 1;
}
DETIP_NATIVE(sub_823994F0, entityMindPinataAnimalStuckInst_Serialise);

}  // namespace detip::native::entity
