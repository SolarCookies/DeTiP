// support_pinata_obj, native: what the gameplay code asks of any pinata object: its residency and maturity, whether it
// is a decoy, whether it reacts to another object, its worth, and the obstacle removal table loaded at start up.
//
// The obstacle removal table (0x83DC1B38) and the byte per tag it marks (0x82BB9558) are native statics. The table is
// the obstacleRemovalLookup asset's record (supportPinataObstacleRemoval_s), copied in whole as stage 1 does; natively
// the asset loader fills that record from the installed json.

#include <cstdint>
#include <cstring>
#include <vector>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/support/support_pinata_msg_support.h"
#include "game/tags/tags.h"

namespace detip::native::support {

using namespace pinata_msg;

namespace {

// The tag classes that can be resident (an animal and a helper) and the one class never counted.
constexpr uint32_t kTagClassAnimal = 0;
constexpr uint32_t kTagClassHelper = 2;
constexpr uint32_t kClassNotCounted = 46;
constexpr int32_t kObjTypeActor = 1;

constexpr uint32_t kMsgGetMaturity = 641;  // the object answers its maturity

constexpr int32_t kResidencyNone = 1;
constexpr int32_t kResidencyResident = 2;
constexpr int32_t kResidencyOther = 3;

constexpr uint32_t kMaturityYoung = 2;
constexpr uint32_t kMaturityAdult = 4;

// How a pinata came to the garden (pinatajuice_Owner_e): its own, bought, and the kind an object without juice reads.
constexpr int32_t kOwnerOwn = 0;
constexpr int32_t kOwnerBought = 8;
constexpr int32_t kOwnerNoJuice = 7;

constexpr const char* kObstacleRemovalLookupName = "obstacleRemovalLookup";  // 0x8213F110

// The obstacle removal table and the tags it marks.
supportPinataObstacleRemoval_s& ObstacleRemoval() {
  static supportPinataObstacleRemoval_s table{};
  return table;
}

// Whether the object's tag class can be resident.
bool CanBeResident(const avatar::avatarInst_s* object) {
  const uint32_t tagClass = object->_pinata.tagClass;
  return tagClass == kTagClassAnimal || tagClass == kTagClassHelper;
}

// The residency the object's class and its body's resident flag give (a body whose flag is clear is resident).
int32_t Residency(avatar::avatarInst_s* object) {
  if (!CanBeResident(object)) {
    return kResidencyOther;
  }
  const pinataactor::pinataactorBodyInst_s* const body = PinataBodyOf(object);
  if (body != nullptr && body->flags[pinataactor::kFlagWantResident] == 0) {
    return kResidencyResident;
  }
  return kResidencyNone;
}

// Whether the object counts towards the garden's worth: its own or bought juice, or any juice when `anyOwner` is set.
bool OwnedForWorth(const pinatajuice::pinatajuiceInst_s* juice, uint32_t anyOwner) {
  if (juice != nullptr && juice->owner == kOwnerOwn) {
    return true;
  }
  if (anyOwner != 0) {
    return true;
  }
  return juice != nullptr && juice->owner == kOwnerBought;
}

}  // namespace

// supportPinataObstacleTags(): a byte per tag id (tags::End() of them), set for the tags an obstacle removal clears
// (native only).
uint8_t* supportPinataObstacleTags() {
  static std::vector<uint8_t> obstacleTags(static_cast<size_t>(tags::End()), 0);
  return obstacleTags.data();
}

// supportPinataObjGetResidency(object): 3 for an object of a class that cannot be resident, 2 for a resident, 1
// otherwise.
int32_t supportPinataObjGetResidency(avatar::avatarInst_s* object) {
  return Residency(object);
}
DETIP_NATIVE(sub_8258D168, supportPinataObjGetResidency);

// supportPinataObjGetMaturity(object): 2 young or 4 adult by its age for an object that can be resident, else the
// answer of its own message handler to message 641.
uint32_t supportPinataObjGetMaturity(avatar::avatarInst_s* object) {
  if (CanBeResident(object)) {
    return object->_pinata.age < 0.5f ? kMaturityYoung : kMaturityAdult;
  }
  supportPinataMsgWord_s msg{};
  obj::objMsgInit(&msg.head, kMsgGetMaturity);
  obj::objInstSendMsg(&object->objectInstance, &msg.head);
  return msg.value;
}
DETIP_NATIVE(sub_8258D1C0, supportPinataObjGetMaturity);

// supportPinataObjIsDecoy(object): whether the object's juice came to the garden as a decoy (kinds 1, 9, 11, 12, 13 and
// 15; an object without juice reads kind 7).
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* object) {
  const pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(object);
  const int32_t kind = juice != nullptr ? juice->owner : kOwnerNoJuice;
  switch (kind) {
    case 1:
    case 9:
    case 11:
    case 12:
    case 13:
    case 15:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8258D258, supportPinataObjIsDecoy);

// supportPinataObjHasReactionTo(object, other, mask): whether the base tag of the other object is in the tag group the
// object reacts to. The mask comes in r5, which the original never sets but hands on to the group test, as its callers
// leave the reaction mask there.
uint32_t supportPinataObjHasReactionTo(avatar::avatarInst_s* object, avatar::avatarInst_s* other, uint32_t mask) {
  const int32_t tag = other->_pinata.tag;
  if (tag == kTagNull) {
    return 0;
  }
  const supportPinataTagGroup_Unit_s* const reactions = JuiceOf(object)->reactionUnit;
  if (reactions == nullptr) {
    return 0;
  }
  const int32_t baseTag = supportPinataAnimalGetBaseTag(tag);
  return supportPinataTagGroupIsTagInGroup(baseTag, &reactions->tagGroup, mask) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8258D2E0, supportPinataObjHasReactionTo);

// supportPinataObjGetWorth(object, skipContents, anyOwner): the worth of the accessories a counted actor wears (those
// not temporary) plus its juice's value when the juice's avatar counts too.
int32_t supportPinataObjGetWorth(avatar::avatarInst_s* object, uint32_t skipContents, uint32_t anyOwner) {
  uint32_t worth = 0;
  const uint32_t tagClass = object->_pinata.tagClass;
  if (tagClass != kClassNotCounted && supportPinataTagClassObjType(tagClass) == kObjTypeActor && skipContents == 0 && Residency(object) != kResidencyResident && OwnedForWorth(JuiceOf(object), anyOwner)) {
    const ds::dsList_s* const accessories = PinataActorOf(object)->accessoryWorkspace.list;
    if (accessories != nullptr) {
      const uint8_t* block = accessories->base;
      for (uint32_t left = accessories->listSize; left != 0; --left, block += accessories->blockSize) {
        const auto* const accessory = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(block);
        if (accessory->temporary == 0) {
          worth += static_cast<uint32_t>(accessory->value);
        }
      }
    }
  }
  const pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(object);
  if (juice == nullptr) {
    return static_cast<int32_t>(worth);
  }
  avatar::avatarInst_s* const owner = juice->avatar;
  if (Residency(owner) == kResidencyResident || !OwnedForWorth(JuiceOf(owner), anyOwner)) {
    return static_cast<int32_t>(worth);
  }
  return static_cast<int32_t>(static_cast<uint32_t>(pinatajuice::pinatajuiceGetValue(juice)) + worth);
}
DETIP_NATIVE(sub_8258D340, supportPinataObjGetWorth);

// supportPinataObstacleRemovalInit(): the obstacleRemovalLookup record copied in once (its first word too), and each
// tag its entries name marked as one an obstacle removal clears.
void supportPinataObstacleRemovalInit() {
  supportPinataObstacleRemoval_s& table = ObstacleRemoval();
  if (table.loaded != 0) {
    return;
  }
  uint8_t aid[kAidSize];
  game::gameAssetRefGetAid(kObstacleRemovalLookupName, aid);
  const auto* const data = static_cast<const supportPinataObstacleRemovalLookup_s*>(asset::assetManOpen_821D1CD0(aid));
  for (uint32_t i = 0; i < kObstacleRemovalEntries; ++i) {
    table.entries[i] = data->entries[i];
  }
  asset::assetManCloseData(data);
  for (const supportPinataObstacleRemovalEntry_s& entry : table.entries) {
    if (entry.tag != 0) {
      supportPinataObstacleTags()[entry.tag] = 1;
    }
  }
  table.loaded = 1;
}
DETIP_NATIVE(sub_8258D4D0, supportPinataObstacleRemovalInit);

const supportPinataObstacleRemovalEntry_s& supportPinataObstacleRemovalGetEntry(uint32_t removal) {
  return ObstacleRemoval().entries[removal];
}

}  // namespace detip::native::support
