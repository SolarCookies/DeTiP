#pragma once

// entity_avatar_pinata_slotmachine, native: the slot machine's functions with native versions, by the file they are
// in. Each is marked with its guest symbol where it is defined. A machine is an avatar::avatarInst_s; its own part is
// SlotMachineOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

struct xuiMessage_s;  // an XUI message (entity_scenecontrol_pinata_mateminigame.h)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

using SlotMachineItem = entityAvatarPinataSlotMachineItem_s;
using SlotMachineIcon = entityAvatarPinataSlotMachineIcon_s;

// entity_avatar_pinata_slotmachine_class.cpp
void entityAvatarPinataSlotMachine_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataSlotMachineClassFuncGet();
uint32_t entityAvatarPinataSlotMachine_meInstConstruct(avatar::avatarInst_s* machine, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataSlotMachine_meInstDestruct(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachine_meInstTick(avatar::avatarInst_s* machine);
uint32_t entityAvatarPinataSlotMachine_meInstMessage(avatar::avatarInst_s* machine, obj::objMsg_s* msg);
void entityAvatarPinataSlotMachineInstall();  // native only: the getter put on the native object factory
int32_t* entityAvatarPinataSlotMachineGetCurrent();  // native only: g_entityAvatarPinataSlotMachineCurrent (0x83DBDA80)

// entity_avatar_pinata_slotmachine_query.cpp: the checks the ability tables name
uint32_t entityAvatarPinataSlotMachine_meQueryCanHunt(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryCanBuy(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryCanBuyCrate(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryCanDeliverCrate(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryHasAnyGuests(avatar::avatarInst_s* machine);
uint32_t entityAvatarPinataSlotMachine_meQueryCanReturnCrate(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryCrateNotReturned(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryCrateCanForward();
uint32_t entityAvatarPinataSlotMachine_meQueryCanFetchAnimal(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryCanCollectAnimal(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryCanReleaseAnimal(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meAmIHosting();
uint32_t entityAvatarPinataSlotMachine_meQueryHasAnyMoney(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryCanGoBack(avatar::avatarInst_s* machine);
uint32_t entityAvatarPinataSlotMachine_meQueryCanGift(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryCanSwap(avatar::avatarInst_s* machine, SlotMachineItem* item);
uint32_t entityAvatarPinataSlotMachine_meQueryHaveFullPermissions();
const entityAvatarPinataSlotMachineAbilityTable_s* entityAvatarPinataSlotMachineGetAbilityTable(int32_t offset);  // native only: the guest's tables at 0x820E7FD0 + offset

// entity_avatar_pinata_slotmachine_abilities.cpp (the original leaves its last call's answer in r3 from these; no caller
// reads it, so they answer nothing natively)
void _entityAvatarPinataSlotMachineSetSlotMachineAbilities(avatar::avatarInst_s* machine, uint32_t enable);
void entityAvatarPinataSlotMachine_meUpdateSlotMachineAbilities(avatar::avatarInst_s* machine, uint32_t enable, const entityAvatarPinataSlotMachineAbilityTable_s* table);
void entityAvatarPinataSlotMachine_meSetSlotMachineMode(avatar::avatarInst_s* machine, uint32_t mode);
void entityAvatarPinataSlotMachine_meAskUserToConfirm(avatar::avatarInst_s* machine, uint32_t question, uint32_t yes, uint32_t no);
void entityAvatarPinataSlotMachine_meConfirmedCheckout(avatar::avatarInst_s* machine);

// entity_avatar_pinata_slotmachine_items.cpp
uint32_t entityAvatarPinataSlotMachine_meHasAnyItems(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachineUpdateItemStates(avatar::avatarInst_s* machine);
int32_t entityAvatarPinataSlotMachine_meSortAccessoryPosList(const void* a, const void* b);
int32_t entityAvatarPinataSlotMachine_meSearchAccessoryPosList(void* position, void* key);
void entityAvatarPinataSlotMachine_mePokeInDummyItem(avatar::avatarInst_s* machine);
uint32_t entityAvatarPinataSlotMachine_meSetInitialItem(avatar::avatarInst_s* machine);
SlotMachineItem* entityAvatarPinataSlotMachineGetSelectedItem(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachineSetItems(avatar::avatarInst_s* machine, ds::dsList2_s* source, uint32_t classesBack, uint32_t canGoBack, uint32_t keepsClass, uint32_t classArg);
void entityAvatarPinataSlotMachineSelectItem(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachine_meSetItemUnlockableAndAvailabilityState(SlotMachineItem* item);
void entityAvatarPinataSlotMachine_meInitClassList(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachine_meUpdateItemUnlockableAndAvailabilityState(avatar::avatarInst_s* machine, SlotMachineItem* item);
void entityAvatarPinataSlotMachine_meInitItemListForClass(avatar::avatarInst_s* machine, int32_t kind, int32_t label);
int32_t entityAvatarPinataSlotMachine_meGetAnimalTag(int32_t tag);
void entityAvatarPinataSlotMachine_meDisplayReceivedCrates(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachine_meDisplayPlayers(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachine_meInitAccessoryPosList(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachine_meInitAccessoryColourList(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachineInitAccessoryList(avatar::avatarInst_s* machine);
uint32_t entityAvatarPinataSlotMachineListAccessories(avatar::avatarInst_s* machine, int32_t colour);
uint32_t entityAvatarPinataSlotMachineShuntReels(avatar::avatarInst_s* machine, uint32_t down);
uint32_t entityAvatarPinataSlotMachineNavigateNext(avatar::avatarInst_s* machine, uint32_t forward);
void entityAvatarPinataSlotMachineNavigateBack(avatar::avatarInst_s* machine);

// entity_avatar_pinata_slotmachine_display.cpp
void entityAvatarPinataSlotMachine_meInitTextureForItem(SlotMachineIcon* icon, model::modelInst_s* model, uint32_t column, uint32_t row, const char* label, const char* columnLabel);
void entityAvatarPinataSlotMachine_meKillIcon(SlotMachineIcon* icon);
void entityAvatarPinataSlotMachine_meSetItemTexture(avatar::avatarInst_s* machine, SlotMachineIcon* icon);
uint32_t entityAvatarPinataSlotMachineHasLoadedAccessory(avatar::avatarInst_s* machine, const SlotMachineItem* accessory);
void entityAvatarPinataSlotMachineSetItemPrice(avatar::avatarInst_s* machine, int32_t price);
void entityAvatarPinataSlotMachine_meKillAsyncAccessory(avatar::avatarInst_s* machine);
void meSetCurrentDisplayType(int32_t type);
int32_t XuiControlSetEnable(uint32_t control, uint32_t enable);
scenecontrol::xuiMessage_s* XuiMessageSetEnablestate(scenecontrol::xuiMessage_s* msg, uint32_t* data, uint32_t enable);
int32_t XuiControlSetEnable2(uint32_t control, uint32_t enable);
scenecontrol::xuiMessage_s* XuiMessageSetEnablestate2(scenecontrol::xuiMessage_s* msg, uint32_t* data, uint32_t enable);
void entityAvatarPinataSlotMachine_meIconAsyncLoadCallback(void* icon, const uint8_t* aid, void* data);
void entityAvatarPinataSlotMachine_meAccessoryAsyncLoadCallback(void* machine, const uint8_t* aid, void* data);
void entityAvatarPinataSlotMachine_meLoadAsyncAccessory(avatar::avatarInst_s* machine, int32_t tag);
void entityAvatarPinataSlotMachine_meInitTexturesAndOverrides(avatar::avatarInst_s* machine, const obj::objParams_s* params);
void entityAvatarPinataSlotMachine_meKillTexturesAndOverrides(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachine_meInitDisplay(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachine_meSelectionChangedHandler(avatar::avatarInst_s* machine, uint32_t refreshIcons);
uint32_t entityAvatarPinataSlotMachine_meGetItemIconAid(avatar::avatarInst_s* machine, const SlotMachineItem* item, uint8_t* aid, int8_t* label);

}  // namespace detip::native::entity
