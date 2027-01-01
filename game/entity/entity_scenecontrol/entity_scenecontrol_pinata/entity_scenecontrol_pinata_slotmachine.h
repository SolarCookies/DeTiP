#pragma once

// entity_scenecontrol_pinata_slotmachine, native: the slot machine shop controller's functions other files call (each
// marked with its guest symbol where it is defined). Its class saves nothing of its own, so its install only hands
// its getter to the class table.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::pinataactor {

struct pinataactorSpeechPhrase_s;  // a phrase being spoken (game/pinataactor)

}  // namespace detip::native::pinataactor

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataSlotMachineClassFuncGet();

// The speech bubble and its phrases.
void entitySceneControlPinataSlotMachine_meSpeechBubbleSetAssistantSpeech(entitySceneControlPinataSlotMachineInst_s* inst, uint32_t speech);
void entitySceneControlPinataSlotMachine_meSpeechbubbleSetFirstTimeSpeech(entitySceneControlPinataSlotMachineInst_s* inst, uint32_t speech);
void entitySceneControlPinataSlotMachine_meSpeechBubbleSetHelperText(entitySceneControlPinataSlotMachineInst_s* inst, entitySceneControlPinataSlotMachineItem_s* item);
int32_t entitySceneControlPinataSlotMachine_meSpeechBubbleCanFinishCallBack(entitySceneControlPinataSlotMachineInst_s* inst);
void entitySceneControlPinataSlotMachine_meSpeechBubbleFinishedCallBack(entitySceneControlPinataSlotMachineInst_s* inst, int32_t reason);
void entitySceneControlPinataSlotMachine_meSpeechBubbleSetSpeechPhrase(entitySceneControlPinataSlotMachineInst_s* inst, pinataactor::pinataactorSpeechPhrase_s* phrase, uint32_t waitForStick, uint32_t holdAbility);
void entitySceneControlPinataSlotMachine_meCreateSpeechPhraseIndexLookupTable(int32_t tag);
pinataactor::pinataactorSpeechPhrase_s* meGetDisplayBoxSpeechForShortcutted(entitySceneControlPinataSlotMachineInst_s* inst, uint32_t speech, int32_t which);

// Prices and accessories.
int32_t entitySceneControlPinataSlotMachine_meGetItemPrice(entitySceneControlPinataSlotMachineInst_s* inst, const entitySceneControlPinataSlotMachineItem_s* item);
int32_t entitySceneControlPinataSlotMachine_meIsWearingAccessory(entitySceneControlPinataSlotMachineInst_s* inst, const entitySceneControlPinataSlotMachineItem_s* item);
int32_t entitySceneControlPinataSlotMachine_meIsAccessoryPosOccupied(entitySceneControlPinataSlotMachineInst_s* inst, const entitySceneControlPinataSlotMachineItem_s* item);
void entitySceneControlPinataSlotMachineHandleAccessoryReply(entitySceneControlPinataSlotMachineInst_s* inst, uint32_t kind, int32_t done, int32_t available);

// The shop's modes, actions, pad, crates and the hunter.
void entitySceneControlPinataSlotMachine_meSetMode(entitySceneControlPinataSlotMachineInst_s* inst, int32_t mode);
int32_t entitySceneControlPinataSlotMachine_meProcessAction(entitySceneControlPinataSlotMachineInst_s* inst, uint32_t action, entitySceneControlPinataSlotMachineItem_s* item, int32_t confirmed);
void entitySceneControlPinataSlotMachine_meTickPad(entitySceneControlPinataSlotMachineInst_s* inst);
void entitySceneControlPinataSlotMachine_meShowCrateSendMenu(entitySceneControlPinataSlotMachineInst_s* inst, int32_t gift);
void entitySceneControlPinataSlotMachine_meCallOutHelper(entitySceneControlPinataSlotMachineInst_s* inst);
void entityScenecontrolPinataSlotmachineNotifyAnimalCollected(entitySceneControlPinataSlotMachineInst_s* inst, int32_t collected);

// The class's getter handed to the class table (native only, unmarked).
void entitySceneControlPinataSlotMachineInstall();

}  // namespace detip::native::entity::scenecontrol
