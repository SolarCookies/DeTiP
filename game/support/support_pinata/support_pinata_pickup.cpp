// support_pinata_pickup, native: one pinata picking another up and putting it down: the messages each is sent, the
// carrier's juice taking the carried one and its game id, and the carried one's juice marked as picked up.

#include <cassert>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_support.h"

namespace detip::native::support {

using namespace pinata_sweet;

namespace {

// The messages of picking up: 292 asks whether the avatar can be picked up (the ability query, kind 10).
constexpr uint32_t kMsgCanBePickedUp = 292;
constexpr uint32_t kMsgPickingUp = 275;
constexpr uint32_t kMsgPickedUp = 276;
constexpr uint32_t kMsgPickedUpHeld = 277;
constexpr uint32_t kMsgPuttingDown = 278;
constexpr uint32_t kMsgPutDown = 279;
constexpr uint32_t kCanBePickedUpQuery = 10;

// The carrying flag of a juice's props (bit 0) and the key of a carried game id that names none.
constexpr uint32_t kPropsCarrying = 1;
constexpr uint8_t kNoKey = 0xFF;

// A pick up message: the id, then (279) what it is put down on, room left for the rest the guest's size clears.
struct PickUpMsg_s {
  obj::objMsg_s head;
  Ptr<const void> onto;
  uint32_t unused[6];
};

// A message made as objMsgInit makes it: cleared to the guest's size for the id, which the struct must hold.
template <typename T>
T MakeMsg(uint32_t id) {
  T msg{};
  assert(obj::objMsgGetSize(id) <= sizeof(T));
  obj::objMsgInit(&msg.head, id);
  return msg;
}

// A carrier's juice cleared of what it carries.
void ClearCarried(pinatajuice::pinatajuiceInst_s* juice) {
  pinatajuice::pinatajuiceCarrier_s& carried = juice->pickup.pickingUp;
  carried.avatar = nullptr;
  carried.id.key = kNoKey;
  carried.id.id = 0;
  carried.id.save = 0;
  carried.id.index = 0;
  juice->props &= ~kPropsCarrying;
}

// A carried juice no longer picked up, its carry time back to 0.
void ClearPickedUp(pinatajuice::pinatajuiceInst_s* juice) {
  pinatajuice::pinatajuiceClearPickedUp(juice);
  juice->pickup.offset = 0.0f;
}

}  // namespace

// supportPinataPickUpCanBePickedUp(avatar): the avatar answers the host's can be picked up query, and nobody carries it
// already (its juice's carrier id is clear).
uint32_t supportPinataPickUpCanBePickedUp(avatar::avatarInst_s* avatar) {
  player::playerInst_s* const host = player::playerMainGetHost();
  auto msg = MakeMsg<supportPinataMsgAbilityQuery_s>(kMsgCanBePickedUp);
  msg.player = host;
  msg.answered = 0;
  msg.ability = kCanBePickedUpQuery;
  msg.a = 0;
  SendMsg(avatar, &msg.head);
  if (JuiceOf(avatar)->pickup.pickedUpBy.id.id != 0) {
    return 0;
  }
  return msg.answer != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82590C68, supportPinataPickUpCanBePickedUp);

// supportPinataPickUpPickingUp(carrier, carried, time, held): the carrier told it picks up, the carried one told it is
// picked up (held or not), the carrier's juice taking the carried one and its game id, and the carried one's juice
// marked as picked up at `time`.
void supportPinataPickUpPickingUp(avatar::avatarInst_s* carrier, avatar::avatarInst_s* carried, float time, uint32_t held) {
  auto picking = MakeMsg<PickUpMsg_s>(kMsgPickingUp);
  SendMsg(carrier, &picking.head);
  auto picked = MakeMsg<PickUpMsg_s>(held != 0 ? kMsgPickedUpHeld : kMsgPickedUp);
  SendMsg(carried, &picked.head);
  pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(carrier);
  pinatajuice::pinatajuiceInst_s* const carriedJuice = JuiceOf(carried);
  juice->pickup.pickingUp.avatar = carried;
  static_assert(sizeof(juice->pickup.pickingUp.id) == sizeof(carried->objectInstance._id.complete));
  std::memcpy(&juice->pickup.pickingUp.id, &carried->objectInstance._id.complete, sizeof(juice->pickup.pickingUp.id));
  pinatajuice::pinatajuiceSetPickedUpByAvatar(carriedJuice, carrier);
  carriedJuice->pickup.offset = time;
}
DETIP_NATIVE(sub_82590CE8, supportPinataPickUpPickingUp);

// supportPinataPickUpPuttingDown(carrier): the carrier told it puts down, the carried one told it is put down, and both
// juices cleared.
void supportPinataPickUpPuttingDown(avatar::avatarInst_s* carrier) {
  pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(carrier);
  avatar::avatarInst_s* const carried = pinatajuice::pinatajuiceGetPickingUp(juice);
  pinatajuice::pinatajuiceInst_s* const carriedJuice = JuiceOf(carried);
  auto putting = MakeMsg<PickUpMsg_s>(kMsgPuttingDown);
  SendMsg(carrier, &putting.head);
  auto put = MakeMsg<PickUpMsg_s>(kMsgPutDown);
  put.onto = nullptr;
  SendMsg(carried, &put.head);
  ClearCarried(juice);
  ClearPickedUp(carriedJuice);
}
DETIP_NATIVE(sub_82590DE0, supportPinataPickUpPuttingDown);

// supportPinataPickUpPutMeDownBoth(carried, onto): the carried one's carrier told it puts down and its juice cleared,
// the carried one told it is put down (on onto, null for the ground), its juice cleared and the two words of its model at +588 and +592
// cleared.
void supportPinataPickUpPutMeDownBoth(avatar::avatarInst_s* carried, const void* onto) {
  avatar::avatarInst_s* const carrier = pinatajuice::pinatajuiceGetPickedUp(JuiceOf(carried));
  pinatajuice::pinatajuiceInst_s* const carrierJuice = JuiceOf(carrier);
  auto putting = MakeMsg<PickUpMsg_s>(kMsgPuttingDown);
  SendMsg(carrier, &putting.head);
  ClearCarried(carrierJuice);
  pinatajuice::pinatajuiceInst_s* const carriedJuice = JuiceOf(carried);
  auto put = MakeMsg<PickUpMsg_s>(kMsgPutDown);
  put.onto = onto;
  SendMsg(carried, &put.head);
  ClearPickedUp(carriedJuice);
  if (carried->_model.draw != nullptr) {
    *gl::glModelGetWord592(carried->_model.draw) = 0;
    *gl::glModelGetWord588(carried->_model.draw) = 0;
  }
}
DETIP_NATIVE(sub_82590E98, supportPinataPickUpPutMeDownBoth);

}  // namespace detip::native::support
