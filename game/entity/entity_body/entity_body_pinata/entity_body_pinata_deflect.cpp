// entity_body_pinata_deflect, native: the avatars a pinata body touches: its deflect priority from its size, the
// contacts it signals, and their save.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_deflect.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"

namespace detip::native::entity {

using namespace bodypinata;

namespace {

constexpr uint32_t kFlagContactHit = 36;          // +0x434: set by a contact that counts
constexpr float kPriorityStep = std::bit_cast<float>(0x3DE38E39u);  // 1 / 9 (82161724)
constexpr float kPrioritySpread = 98.0f;
constexpr float kPriorityMax = 99.0f;
constexpr uint32_t kNodeContact = 0xFFFFB3B1u;    // -19535

constexpr uint32_t kModeFence = 13;      // a fence (its tag class) counts when its stats make it a gate
constexpr uint32_t kModeNoClass = 46;        // has no class type
constexpr uint32_t kClassTypeActor = 1;

// The class type of each pinata mode (ClassTypes, 0x820D36F0, constant data of the executable): 45 entries and the
// words after the table the original reads on into for higher modes.
constexpr uint32_t kClassTypes[] = {
    1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0x12041406, 0x05130307, 0x15161718,
};

}  // namespace

// entityBodyPinataDeflectSetPriorityFromLogicalSize(body): the avatar's deflect priority from its logical size: 1 for
// the smallest, up by 98 over nine sizes, at most 99.
void entityBodyPinataDeflectSetPriorityFromLogicalSize(entityBodyPinataInst_s* body) {
  avatar::avatarInst_s* actor = ActorOf(body);
  const int32_t size = static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(actor));
  const float sized = static_cast<float>(size);
  const float priority = (sized - 1.0f) * kPriorityStep * kPrioritySpread + 1.0f;
  float clamped = 1.0f;
  if (priority > kPriorityMax) {
    clamped = kPriorityMax;
  } else if (!(priority < 1.0f)) {
    clamped = priority;
  }
  actor->_deflect.priority = static_cast<uint32_t>(fpu::ConvertToInt32TowardZero(clamped));
}
DETIP_NATIVE(sub_823859F0, entityBodyPinataDeflectSetPriorityFromLogicalSize);

// entityBodyPinataDeflectSignalContact(body, other): an avatar touching the body joins this frame's contacts unless it
// was expected; a fence whose stats make it a gate (statsAvatarFence_s isAGate, +844), or an avatar whose mode is of
// class type 1 (an actor), sets the body's contact hit flag. The original reads a fence's stats unit at +2468 of it, its
// pinata avatar juice's unit, which its team data points at.
void entityBodyPinataDeflectSignalContact(entityBodyPinataInst_s* body, avatar::avatarInst_s* other) {
  const ds::dsList2_s& expected = body->_deflect.anticipatedContacts;
  for (const uint8_t* entry = expected.base; entry < expected.top.get(); entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    if (other == *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry)) {
      return;
    }
  }
  const uint32_t mode = static_cast<uint32_t>(ModeOf(other));
  uint32_t counts = 0;
  if (mode == kModeFence) {
    counts = reinterpret_cast<const stats::statsAvatarFence_s*>(JuiceStats(other))->isAGate != 0 ? 1u : 0u;
  }
  const uint32_t type = mode == kModeNoClass ? 0u : kClassTypes[mode];
  if (counts != 0 || type == kClassTypeActor) {
    Flag(body, kFlagContactHit) = 1;
  }
  const Ptr<avatar::avatarInst_s> block = other;
  ds::dsList2InsertAndSetBlock(&body->_deflect.contacts, &block);
}
DETIP_NATIVE(sub_82385A88, entityBodyPinataDeflectSignalContact);

// entityBodyPinataDeflect_Serialise(stream, deflect): the deflect (40 bytes): anticipatedContactList, each contact a
// structure with its avatar pointer, and contactList of avatar pointers. Returns 1.
int32_t entityBodyPinataDeflect_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataDeflect_s* deflect) {
  using namespace serialise;
  SetSize<entityBodyPinataDeflect_s>(stream);
  constexpr int32_t kBlock = static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>));
  ds::dsList2_s* expected = &deflect->anticipatedContacts;
  for (uint8_t* entry = ds::dsList2SerialiseInitX(stream, expected, kBlock, "anticipatedContactList"); entry != nullptr; entry = ds::dsList2SerialiseLoopX(stream, expected, entry)) {
    auto* avatar = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry);
    SerialiseMember(stream, avatar, "avatar", kNodeContact, 1, [&] {
      SetSize<Ptr<avatar::avatarInst_s>>(stream);
      RWPointer(stream, avatar, "avatar");
    });
  }
  ds::dsList2_s* contacts = &deflect->contacts;
  for (uint8_t* entry = ds::dsList2SerialiseInitX(stream, contacts, kBlock, "contactList"); entry != nullptr; entry = ds::dsList2SerialiseLoopX(stream, contacts, entry)) {
    RWPointer(stream, reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry), "avatarPtr");
  }
  return 1;
}
DETIP_NATIVE(sub_82385B50, entityBodyPinataDeflect_Serialise);

}  // namespace detip::native::entity
