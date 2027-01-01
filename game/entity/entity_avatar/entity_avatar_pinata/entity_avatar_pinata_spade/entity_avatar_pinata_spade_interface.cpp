// entity_avatar_pinata_spade_interface, native: the spade's interface: the four actions it shows (a row of the spade's
// interfaces), which interface its target calls for, and its hit and tap abilities.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"

namespace detip::native::entity {

using namespace spade;

namespace {

// The messages the interface sends: the action a slot shows (296), how angry a pinata is (446, a float answer) and
// whether a kind 19 target is in use (357, a word answer).
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kMsgAngry = 446;
constexpr uint32_t kMsgInUse = 357;

// The interface group the spade's actions are in.
constexpr uint32_t kGroupSpade = 3;

// The accessory a pinata wears that gives it interface 3.
constexpr int32_t kTagAccessory = 1904;

// The hit abilities the interface leaves alone: the seed hole dig and fill and the area dig.
bool KeepsHitAbility(uint32_t ability) {
  const int32_t value = static_cast<int32_t>(ability);
  return value == 33 || value == 35 || value == 75;
}

// The interface's four actions set from its row: the hit in slot 0, the tap in slot 2, then slots 3 and 1.
void SetRowActions(avatarInst_s* spade, const entityAvatarPinataSpadeInterface_s& row) {
  entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 0u, row.hit.ability, row.hit.state);
  entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 2u, row.tap.ability, row.tap.state);
  entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 3u, row.slot3.ability, row.slot3.state);
  entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 1u, row.slot1.ability, row.slot1.state);
}

// The interface on: its abilities enabled and limited by the player's permissions for the target.
void EnableAndLimit(avatarInst_s* spade) {
  entityAvatarPinataSpade_meSetAbilitiesEnabled(spade, 1u);
  support::supportPinataPermissionsLimitSpadeActions(spade, Spade(spade)->target);
}

}  // namespace

// entityAvatarPinataSpade_meUpdateInterfaceAction(spade, slot, ability, state): the action the spade's slot shows asked
// for (message 296, group 3), and changed when it differs.
void entityAvatarPinataSpade_meUpdateInterfaceAction(avatarInst_s* spade, uint32_t slot, uint32_t ability, uint32_t state) {
  uint32_t action[4] = {};  // the ability, its state, a word and whether it changed
  support::supportPinataMsgActionQuery_s msg{};
  obj::objMsgInit(&msg.head, kMsgActionQuery);
  msg.slot = slot;
  msg.group = kGroupSpade;
  msg.action = action;
  msg.answer = 0;
  SendMsg(spade, &msg.head);
  if (static_cast<int32_t>(ability) == static_cast<int32_t>(action[0]) && static_cast<int32_t>(state) == static_cast<int32_t>(action[1])) {
    return;
  }
  action[0] = ability;
  action[1] = state;
  action[3] = 1u;
  support::supportPinataMsg_Send_ActionModify(spade, kGroupSpade, slot, action);
}
DETIP_NATIVE(sub_8236B968, entityAvatarPinataSpade_meUpdateInterfaceAction);

// entityAvatarPinataSpade_meUpdateInterfaceToSuitNewTarget(spade): the interface of the spade's target, when its hit
// ability may change.
void entityAvatarPinataSpade_meUpdateInterfaceToSuitNewTarget(avatarInst_s* spade) {
  if (entityAvatarPinataSpade_meGetCanChangeSpadeHitAbility(spade) == 0) {
    return;
  }
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  const uint32_t id = entityAvatarPinataSpade_meGetTargetInterfaceId(spade, &part->targetPos, part->target);
  entityAvatarPinataSpade_meSetSpadeInterface(spade, static_cast<int32_t>(id), 0u);
}
DETIP_NATIVE(sub_8236BB10, entityAvatarPinataSpade_meUpdateInterfaceToSuitNewTarget);

// entityAvatarPinataSpade_meGetCanChangeSpadeHitAbility(spade): not while it prepares an action; not in modes 4, 5, 7,
// 13 to 17, 22 to 27 and 29; in the others it may.
uint32_t entityAvatarPinataSpade_meGetCanChangeSpadeHitAbility(avatarInst_s* spade) {
  const entityAvatarPinataSpadeInst_s* part = Spade(spade);
  if (part->preppingForAction != 0) {
    return 0;
  }
  switch (static_cast<uint32_t>(part->mode)) {
    case 4: case 5: case 7: case 13: case 14: case 15: case 16: case 17: case 22: case 23: case 24: case 25: case 26:
    case 27: case 29:
      return 0;
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_8236C258, entityAvatarPinataSpade_meGetCanChangeSpadeHitAbility);

// entityAvatarPinataSpade_meSetSpadeHitTapAbility(spade, hit, tap): when its hit ability may change, the hit ability of
// its interface set (unless it is the seed hole dig or fill or the area dig, 33, 35 or 75) and its tap ability.
void entityAvatarPinataSpade_meSetSpadeHitTapAbility(avatarInst_s* spade, uint32_t hit, uint32_t tap) {
  if (entityAvatarPinataSpade_meGetCanChangeSpadeHitAbility(spade) == 0) {
    return;
  }
  const uint32_t ability = Row(Spade(spade)->interfaceId).hit.ability;
  if (!KeepsHitAbility(ability)) {
    AbilityModify(spade, ability, hit);
  }
  AbilityModify(spade, Row(Spade(spade)->interfaceId).tap.ability, tap);
}
DETIP_NATIVE(sub_8236C308, entityAvatarPinataSpade_meSetSpadeHitTapAbility);

// entityAvatarPinataSpade_meSetSpadeInterface(spade, id, force): a new interface (or a forced one) sets the spade's
// four actions from its row; the seed hole interface (17) asked for again off the water checks the seed holes and sets
// its first action again. The abilities are then enabled and limited by the player's permissions for the target.
void entityAvatarPinataSpade_meSetSpadeInterface(avatarInst_s* spade, int32_t id, uint32_t force) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  if (id == part->interfaceId && force == 0) {
    if (id == kInterfaceSeedHole) {
      const int32_t surface = part->surface;
      if (surface != kSurfaceShallowWater && surface != kSurfaceDeepWater) {
        entityAvatarPinataSpade_meCanSpadeDigFillSeedHoles(spade, 1u, force);
        const entityAvatarPinataSpadeInterface_s& row = Row(part->interfaceId);
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 0u, row.hit.ability, row.hit.state);
      }
    }
  } else {
    part->interfaceId = id;
    SetRowActions(spade, Row(id));
  }
  EnableAndLimit(spade);
}
DETIP_NATIVE(sub_8236BA08, entityAvatarPinataSpade_meSetSpadeInterface);

// entityAvatarPinataSpade_meDoNewTargetContextSwitch(spade, target, pos): the interface the new target calls for: in
// the multi hit modes (13 to 15) the dig interface (19) and its actions; in the held whack modes (4, 5 and 7) the
// target's own interface, or (for none, or the hole interfaces 17 and 18) no interface. The abilities are then enabled
// and limited by the player's permissions.
void entityAvatarPinataSpade_meDoNewTargetContextSwitch(avatarInst_s* spade, avatarInst_s* target, const ml::mlVec* pos) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  switch (static_cast<uint32_t>(part->mode)) {
    case 13: case 14: case 15:
      if (part->interfaceId != kInterfaceDig) {
        part->interfaceId = kInterfaceDig;
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 0u, 70u, 3u);
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 2u, 0u, 0u);
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 3u, 72u, 0u);
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 1u, 16u, 0u);
      }
      break;
    case 4: case 5: case 7: {
      const int32_t id = static_cast<int32_t>(entityAvatarPinataSpade_meGetTargetInterfaceId(spade, pos, target));
      if (id != 0 && (id <= 16 || id > 18)) {
        entityAvatarPinataSpade_meSetSpadeInterface(spade, id, 0u);
        return;
      }
      if (part->interfaceId != 0) {
        part->interfaceId = 0;
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 0u, 0u, 0u);
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 2u, 0u, 0u);
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 3u, 0u, 0u);
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 1u, 16u, 0u);
      }
      break;
    }
    default:
      return;
  }
  EnableAndLimit(spade);
}
DETIP_NATIVE(sub_8236BD38, entityAvatarPinataSpade_meDoNewTargetContextSwitch);

// entityAvatarPinataSpade_meGetTargetInterfaceId(spade, pos, target): the interface for a target by its class: none
// and the classes 3 and 34 dig (19 on long grass, else 17); a pinata (0) wearing the accessory 3, else 1 when it is
// angry or at full health, else 2; a tree (2) 13, 15 for tag 402; a plant (5) by its stats' flags 6, 8, 5 or 9; and
// fixed ones for the other classes; 0 for the rest.
uint32_t entityAvatarPinataSpade_meGetTargetInterfaceId(avatarInst_s* spade, [[maybe_unused]] const ml::mlVec* pos, avatarInst_s* target) {
  if (target == nullptr) {
    return Spade(spade)->surface == kSurfaceLongGrass ? 19u : 17u;
  }
  switch (target->_pinata.tagClass) {
    case 0: {
      if (pinataactor::pinataactorAccessoryHasAccessory(target, kTagAccessory) != 0) {
        return 3;
      }
      support::supportPinataMsgFloat_s msg{};
      obj::objMsgInit(&msg.head, kMsgAngry);
      SendMsg(target, &msg.head);
      if (msg.value > 0.0f) {
        return 1;
      }
      const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(target->_teamData.get());
      return juice->health == 1.0f ? 1u : 2u;
    }
    case 2:
      return target->_pinata.tag == kTagHardTarget ? 15u : 13u;
    case 3:
    case 34:
      return Spade(spade)->surface == kSurfaceLongGrass ? 19u : 17u;
    case 5: {
      const uint32_t flags = stats::StatsAs<stats::statsAvatarBifPlant_s>(JuiceStats(target))->plantMask;
      if ((flags & kBifPlantStatsFlowers) != 0 || (flags & kBifPlantStatsWaterFlower) != 0) {
        return (flags & kBifPlantStatsVegetable) != 0 ? 8u : 6u;
      }
      if ((flags & kBifPlantStatsWeed) != 0) {
        return (flags & kBifPlantStatsVegetable) != 0 ? 9u : 5u;
      }
      return 0;
    }
    case 6:
      return 7;
    case 7:
      return 21;
    case 10: case 13: case 15: case 18: case 21: case 22: case 24: case 27: case 28: case 41: case 42:
      return 16;
    case 12:
      return 4;
    case 16:
      return 20;
    case 17:
      return 10;
    case 19: {
      support::supportPinataMsgWord_s msg{};
      obj::objMsgInit(&msg.head, kMsgInUse);
      SendMsg(target, &msg.head);
      return msg.value != 0 ? 22u : 16u;
    }
    case 25:
      return 12;
    case 29:
      return 18;
    case 35:
      return 11;
    case 36:
      return 5;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8236B6A0, entityAvatarPinataSpade_meGetTargetInterfaceId);

}  // namespace detip::native::entity
