#pragma once

// ui_xui_ingame_tageditor, native: the tag (label) editor (stage 1 ui_xui_ingame_tageditor.cpp): its main menu scene,
// the bars, their button and texture lists, and BinaryReader's destructors the link placed among them. Each is marked
// with its guest symbol where it is defined.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_tageditor_types.h"

namespace detip::native::obj {
struct objMsg_s;
}  // namespace detip::native::obj

namespace detip::native::ui {

// The tag editor's open texture count (0x83E9A200) and its asynchronous loads under way (0x83E9A204). Native only.
uint32_t* TagEditorOpenTextureCount();
uint32_t* TagEditorAsyncLoadCount();
uiTagEditorMainMenu_s* TagEditorMainMenuOpen();  // the main menu open now (0x83E9A208), null for none

// TagEditor_MainMenu.
int32_t TagEditor_MainMenu__CreateInstance(uiXuiHandle object, void** out);
uint32_t TagEditor_MainMenu__OnInit(uiTagEditorMainMenu_s* self);
void TagEditor_MainMenu__OnDestroy(uiTagEditorMainMenu_s* self);
void TagEditor_MainMenu__GameMessageHandler(uiTagEditorMainMenu_s* self, obj::objMsg_s* msg);
uint32_t TagEditor_MainMenu__OnKeyUp(uiTagEditorMainMenu_s* self);
void TagEditor_MainMenu__SetBarLists(uiTagEditorMainMenu_s* self);
void TagEditor_MainMenu__RefreshBarLists(uiTagEditorMainMenu_s* self);
void TagEditor_MainMenu__SetStartingColour(uiTagEditorMainMenu_s* self);
void TagEditor_MainMenu__OnTick(uiTagEditorMainMenu_s* self, float seconds);
uint32_t TagEditor_MainMenu__OnPressing(uiTagEditorMainMenu_s* self, uiXuiHandle source, uint32_t key);
void TagEditor_MainMenu__SetWantedCursorPos(uiTagEditorMainMenu_s* self, uiXuiHandle element, float seconds, uint32_t snap);

// The bars.
const char16_t* TagEditor__GetName(uiTagEditorItem_s* self);
void TagEditor__ScrollBar(uiTagEditorBar_s* bar, int32_t direction);
uint32_t TagEditor__CanScrollBar(uiTagEditorBar_s* bar, int32_t direction);
void TagEditor__SetBarSelection(uiTagEditorBar_s* bar, uint32_t index);
uiTagEditorItem_s* TagEditor__NextSelectable(uiTagEditorBar_s* bar, uint32_t index, uint32_t* outIndex);
uiTagEditorItem_s* TagEditor__PreviousSelectable(uiTagEditorBar_s* bar, uint32_t index, uint32_t* outIndex);
void TagEditor_ButtonBar__Tick(uiTagEditorBar_s* bar, float seconds);
void TagEditor_ButtonBar__SetSelectedAndOpen(uiTagEditorBar_s* bar, uint32_t index, uint32_t now);

// TagEditor_ButtonList: its two constructors (two textures, or a label element) and its draw.
uiTagEditorButtonList_s* TagEditor_ButtonList__TagEditor_ButtonList(uiTagEditorButtonList_s* self, uint32_t index, db::dbTexture_s* texture0, db::dbTexture_s* texture1, const void* locText, const char* tag);
uiTagEditorButtonList_s* TagEditor_ButtonList__TagEditor_ButtonList(uiTagEditorButtonList_s* self, uint32_t element, const void* locText, const char* tag);
void TagEditor_ButtonList__Draw(uiTagEditorItem_s* self, const support::supportPinataLabelRect_s* rect, support::supportPinataLabel_s* label, support::supportPinataLabelWorkspace_s* workspace, float alpha);

// The label workspace's tag colours (made by it, natively not inline), and its list items without a destructor freed.
uiTagEditorTagColour_s* TagEditor_TagColour__Create(int32_t index, uint32_t colour);
void TagEditor_ItemFree(uiTagEditorItem_s* item);

// TagEditor_TextureList.
uint32_t TagEditor_TextureList__GetCount(uiTagEditorItem_s* self);
void TagEditor_TextureList__Create(ds::dsList2_s* list, const char* name, uint32_t element);
uiTagEditorTextureList_s* TagEditor_TextureList__Construct(uiTagEditorTextureList_s* self, int32_t id, uint32_t element, const char* name, uint32_t shouldColourise);
uiTagEditorItem_s* TagEditor_TextureList__DeletingDestructor(uiTagEditorItem_s* self, uint32_t flags);
void TagEditor_TextureList__Destruct(uiTagEditorTextureList_s* self);
void TagEditor_TextureList__Open(uiTagEditorTextureList_s* self, uint32_t now);
void TagEditor_TextureList__Release(uiTagEditorTextureList_s* self);
uint32_t TagEditor_TextureList__CheckRequirements(uiTagEditorTextureList_s* self, const char* name);
void TagEditor_TextureList__Draw(uiTagEditorItem_s* self, const support::supportPinataLabelRect_s* rect, support::supportPinataLabel_s* label, support::supportPinataLabelWorkspace_s* workspace, float alpha);
void TagEditor_TextureList__CreateFromTwoLists(ds::dsList2_s* list, const char* colouredName, const char* plainName);

// BinaryReader.
void BinaryReader__dtor(BinaryReader_s* self);
BinaryReader_s* BinaryReader__DeletingDestructor(BinaryReader_s* self, uint32_t flags);

}  // namespace detip::native::ui
