// entity_avatar_pinata_slotmachine_access, native: the machine's fields the shop's controller declared accessors for
// before the machine was native (entity_scenecontrol_pinata_slotmachine_pending.h), defined over the machine's own
// part. They stand for fields stage 1 reads and writes inline (meSpawnSlotMachine, meTickPad,
// meSpeechBubbleFinishedCallBack and the facia's lines among them), so they carry no marker; each comment gives the
// guest offset in the machine.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine_pending.h"

namespace detip::native::entity {

using namespace slotmachine;

// Whether its abilities are on (+3784) and whether it waits for the player to confirm (+5984).
uint32_t* entityAvatarPinataSlotMachineGetAbilities(avatarInst_s* machine) {
  return &SlotMachineOf(machine)->enabled;
}

uint32_t* entityAvatarPinataSlotMachineGetConfirming(avatarInst_s* machine) {
  return &SlotMachineOf(machine)->confirming;
}

// Its callback and the owner it passes back (+5928, +5932), and the shopkeeper's tag (+5936).
void entityAvatarPinataSlotMachineSetCallBack(avatarInst_s* machine, entityAvatarPinataSlotMachineCallBack callBack, void* owner) {
  Inst* part = SlotMachineOf(machine);
  part->owner = owner;
  part->callBack = callBack;
}

entityAvatarPinataSlotMachineCallBack entityAvatarPinataSlotMachineGetCallBack(const avatarInst_s* machine) {
  return SlotMachineOf(machine)->callBack;
}

void* entityAvatarPinataSlotMachineGetCallBackOwner(const avatarInst_s* machine) {
  return SlotMachineOf(machine)->owner;
}

void entityAvatarPinataSlotMachineSetShopkeeperTag(avatarInst_s* machine, int32_t tag) {
  SlotMachineOf(machine)->displayType = tag;
}

// The ability update its owner held back (+3856), with the enable (+3860) and the table (+6056) it was asked for.
uint32_t entityAvatarPinataSlotMachineGetAbilitiesHeld(const avatarInst_s* machine) {
  return SlotMachineOf(machine)->abilitiesHeld;
}

uint32_t entityAvatarPinataSlotMachineGetHeldEnable(const avatarInst_s* machine) {
  return SlotMachineOf(machine)->heldEnable;
}

const entityAvatarPinataSlotMachineAbilityTable_s* entityAvatarPinataSlotMachineGetHeldAbilityTable(const avatarInst_s* machine) {
  return SlotMachineOf(machine)->abilityTable;
}

// Its mode (+3776, kSlotMachineMode*), and the selection's row and column of four (+3864, +3868).
int32_t entityAvatarPinataSlotMachineGetMode(const avatarInst_s* machine) {
  return SlotMachineOf(machine)->mode;
}

uint32_t* entityAvatarPinataSlotMachineGetRow(avatarInst_s* machine) {
  return &SlotMachineOf(machine)->row;
}

uint32_t entityAvatarPinataSlotMachineGetColumn(const avatarInst_s* machine) {
  return SlotMachineOf(machine)->column;
}

// Whether it waits for the host's answer (+6060).
uint32_t* entityAvatarPinataSlotMachineGetAwaitingHost(avatarInst_s* machine) {
  return &SlotMachineOf(machine)->busy;
}

// The texts of its display scenes: the shop's name on the title panel (+5996), the sale's percentage on the sale panel
// (+6004), the top line on the section panel (+6012) and the bottom line on the item description panel (+6020), each
// the panel's element at its +472; and the item price panel's own handle (+6028, its +4).
ui::uiXuiHandle* entityAvatarPinataSlotMachineGetShopNameText(avatarInst_s* machine) {
  return ui::uiSlotMachineTitleGetText(SlotMachineOf(machine)->title);
}

ui::uiXuiHandle* entityAvatarPinataSlotMachineGetSaleText(avatarInst_s* machine) {
  return ui::uiSlotMachineSaleGetVariation(SlotMachineOf(machine)->sale);
}

ui::uiXuiHandle* entityAvatarPinataSlotMachineGetTopLineText(avatarInst_s* machine) {
  return ui::uiSlotMachineTitleGetText(SlotMachineOf(machine)->section);
}

ui::uiXuiHandle* entityAvatarPinataSlotMachineGetBottomLineText(avatarInst_s* machine) {
  return ui::uiSlotMachineTitleGetText(SlotMachineOf(machine)->description);
}

uint32_t entityAvatarPinataSlotMachineGetPriceHandle(avatarInst_s* machine) {
  return ui::uiXuiObjectGetHandle(SlotMachineOf(machine)->price);
}

// The shopkeeper's icon on the machine's face: its texture, kept to close with the machine's (+5488, the gift texture's
// field), and the face's override (+3884, FACE_0).
void entityAvatarPinataSlotMachineSetIconTexture(avatarInst_s* machine, void* texture) {
  SlotMachineOf(machine)->textureGift = texture;
}

gl::glModelTexOverride_s* entityAvatarPinataSlotMachineGetIconOverride(avatarInst_s* machine) {
  return SlotMachineOf(machine)->faceOverride;
}

}  // namespace detip::native::entity
