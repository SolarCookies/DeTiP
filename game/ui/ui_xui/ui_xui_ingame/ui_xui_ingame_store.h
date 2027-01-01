#pragma once

// ui_xui_ingame_store, native: the store scene's functions and the confirm sale box's CreateInstance (each marked with
// its guest symbol where it is defined).

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_store_types.h"

namespace detip::native::ui {

// The open store (the word at 0x83E9A1F8), null while none is up. Native only.
uiStore_s*& StoreOpen();

int32_t Store__CreateInstance(uiXuiHandle object, void** out);
void Store__Arrow__Tick(uiStoreArrow_s* arrow, float seconds);
void Store__DeleteItem(uiStore_s* self, uiStoreItem_s* item);
uiStore_s* Store__Store(uiStore_s* self);
void Store__OnDestroy(uiStore_s* self);
uint32_t Store__OnInit(uiStore_s* self, void* init);
void Store__PopulateList(uiStore_s* self);
void Store__RepositionStuff(uiStore_s* self);
void Store__UpdateSelectedItemText(uiStore_s* self);
uint32_t Store__OnPressing(uiStore_s* self, uiXuiHandle source, uint32_t key);
int32_t StoreConfirmSale__CreateInstance(uiXuiHandle object, void** out);
uiStoreItem_s* Store__Item__Item(uiStoreItem_s* self, int32_t tag, uint32_t x, uint32_t y, int32_t variant);
void Store__InitialiseGrid(uiStore_s* self, uint32_t across, uint32_t down);
int32_t Store__AddItem(uiStore_s* self, uiStoreItem_s* item);
void Store__OnTick(uiStore_s* self, float seconds);
void Store__GameMessageHandler(uiStore_s* self, obj::objMsg_s* msg);

}  // namespace detip::native::ui
