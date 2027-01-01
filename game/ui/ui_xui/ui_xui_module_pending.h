#pragma once

// ui_xui, native: what the game's XUI layer calls in other game modules that have no native version yet. Declared
// only, with the guest symbol each stands for. Fields the original reads inline out of structures of modules that are
// not native are declared as accessors, with the offset each stands for.
//
// The UI service itself (every Xui* call) is in ui_xui_pending.h.

#include <cstdint>

#include "core/native_ptr.h"
#include "render/render_types.h"

namespace detip::native::support {

struct supportPinataLabelRect_s;  // a rectangle in pixels, left, top, right, bottom (support_pinata_label_types.h)

}  // namespace detip::native::support

namespace detip::native::render {

// D3DDevice_CreateTexture(width, height, depth, levels, usage, format, pool, type) (0x8265C168): a texture the game
// draws into, made in the renderer. (As in support_pinata_label_pending.h.)
TextureId CreateGameTexture(uint32_t width, uint32_t height, uint32_t depth, uint32_t levels, uint32_t usage, uint32_t format, uint32_t pool, uint32_t type);

}  // namespace detip::native::render

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): strcmp. (Also in other pending headers.)
int32_t glStringCompare(const char* a, const char* b);

// glStringDupe(out, text) (sub_82227598): a heap copy of text into *out.
void glStringDupe(Ptr<char>* out, const char* text);

// glStringStripChars(text) (sub_822277D8): every "_" taken out of text, in place (the callers still pass the
// characters, which the retail function ignores).
void glStringStripChars(char* text);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// The guest CRT's string functions. (As in the other pending headers.)
int32_t wcscmp(const char16_t* a, const char16_t* b);
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::render {

// D3DResource_Release(resource) (0x8265CDA8) of a texture the game made (a scene's render texture, a label's): native
// as Release (render_device.h, repeated here word for word), which the ui's callers call by that name.
void Release(TextureId texture);

}  // namespace detip::native::render

namespace detip::native::ui {

struct uiXuiMessage_s;
struct uiXuiScene_s;
struct uiXuiSystem_s;
struct uiXuiHandleManager_s;

// XuiHandleManager_c::GetObj(manager, handle) (sub_82297CC8, stage 1 game/ds/ds_list.cpp): the object of a scene id,
// from the list its top half selects; 0 for -1, a missing list or node.
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// The xui system of the ui system (MeUiSystemInst +40). (As in the other pending headers.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();

// XuiMessages::XuiMessageSetCurSel(msg, data, selection) (sub_8228EC48, stage 1 game/ui/ui_xui/ui_xui_ingame/
// ui_xui_ingame_journal/ui_xui_ingame_journal_storymenu.cpp): an XM_SET_CURSEL message with its 8 bytes of data.
void XuiMessageSetCurSel(uiXuiMessage_s* msg, int32_t* data, int32_t selection);

// The flag at 0x83A561F0: set when the scenes are not scaled for the screen.
int32_t uiXuiScenesNotScaled();

// uiSceneCreateRenderTexture(scene, width, height) (sub_82293010, native in ui_xui_class_scene.cpp): the scene's render
// texture made at its size (its dbTexture and d3dTexture fields).
void uiSceneCreateRenderTexture(uiXuiScene_s* scene, float width, float height);

// uiOffscreenBegin(rect) (sub_82204E50) and uiOffscreenResolve(header) (sub_82205068), native in
// game/draw/draw_offscreen_texture.cpp: what is drawn from the begin to the resolve goes into the header's texture,
// the begun rectangle at its top left corner. (As in support_pinata_label_pending.h.)
void uiOffscreenBegin(const support::supportPinataLabelRect_s* rect);
void uiOffscreenResolve(render::TextureRef header);

// The tag the tag editor edits (TagEditor_MainMenu +528): its colour bytes and changed mark. Its struct belongs to the
// ingame tag editor.
struct uiTagEditorTag_s {
  uint8_t unknown_00;
  uint8_t colourA0;   // +0x01
  uint8_t colourA1;   // +0x02
  uint8_t unknown_03;
  uint8_t colourB0;   // +0x04
  uint8_t colourB1;   // +0x05
  uint8_t unknown_06;
  uint8_t colourC0;   // +0x07
  uint8_t colourC1;   // +0x08
  uint8_t flags;      // +0x09
  uint8_t unknown_0A[34];
  uint32_t changed;   // +0x2C
};

// TagEditor_MainMenu's fields: the tag being edited (+528) and the count of its colour list (+532's list, its count
// the first word of its +4).
uiTagEditorTag_s* TagEditor_MainMenuGetTag(uiXuiScene_s* editor);
int32_t TagEditor_MainMenuGetColourCount(uiXuiScene_s* editor);

}  // namespace detip::native::ui

namespace detip::native::support {

struct supportPinataLabelWorkspace_s;

}  // namespace detip::native::support

namespace detip::native::garden {

struct gardenMain_s;

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's label workspace (gardenMain +19208). (As in scene_pinata_pending.h.)
support::supportPinataLabelWorkspace_s* gardenMainGetLabels(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::db {

struct dbTexture_s;

// dbTextureCreateDbTextureFromExistingD3DTexture(d3dTexture, texture): a db texture made around a renderer texture
// (into texture when given, else allocated). (As in support_pinata_label_pending.h.)
dbTexture_s* dbTextureCreateDbTextureFromExistingD3DTexture(render::TextureId d3dTexture, dbTexture_s* texture);

}  // namespace detip::native::db

namespace detip::native::live {

// The live search (0x82C49630): its state (+4, 2 failed), liveSearchInstEnd() (sub_82233B90), and its results' count
// (0x83D3CA3C +8). (As in ui_xui_ingame_competition_lobby_pending.h.)
int32_t liveSearchInstGetState();
int32_t* liveSearchResultsGetCount();
void liveSearchInstEnd();

}  // namespace detip::native::live

namespace detip::native::ui {

struct uiButtonMenu_s;         // a ButtonMenu instance
struct uiButtonMenuPanel_s;    // one of a button menu's two player panels (156 bytes from its +640)
struct XuiButtonMenuProxy_s;   // the button menu's proxy (ButtonMenu +632), owned by the ingame button menu
struct uiSearchQuick_s;

// XuiElementSetShow(element, show) (native in ui_xui_ingame_competition_lobby_slot.cpp; as in
// ui_xui_ingame_competition_lobby.h).
void XuiElementSetShow(uint32_t element, uint32_t show);

// The shared DestroyInstance of the scene classes (XuiShared::XuiClassDestroyInstance, sub_825E8C68, stage 1
// ui_xui_ingame) and of the list classes (JournalVillageGossipList::DestroyInstance, sub_82612C08, stage 1
// ui_xui_frontend). (As in the ingame pending headers.)
int32_t XuiShared_XuiClassDestroyInstance(void* instance);
int32_t JournalVillageGossipList__DestroyInstance(void* instance);

// The classes the competition lobby and the journal entry make (native there): XuiClass_Scene_Pinata (sub_825C4098),
// the hyper list (sub_825C4108), the accessories list (sub_825C4178) and the avatar viewer (sub_825C4228, destroyed by
// sub_825C4298). (As in ui_xui_ingame_competition_lobby.h.)
int32_t XuiClass_Scene_Pinata__CreateInstance(uint32_t object, void** out);
int32_t XuiClassPinataHyperList_c__CreateInstance(uint32_t object, void** out);
int32_t XuiClassPinataAccessoriesList__CreateInstance(uint32_t object, void** out);
int32_t XuiClassPinataAvatarViewer_c__CreateInstance(uint32_t object, void** out);
int32_t XuiClassPinataAvatarViewer_c__DestroyInstance(void* object);

// The ui system's signed in user (MeUiSystemInst +44). (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

// ButtonMenu::GetObjectFromHandle(object) (sub_822C57D0). (As in cursor_inst_pending.h.)
uiButtonMenu_s* uiButtonMenuGetObjectFromHandle(uint32_t object);

// A button menu's proxy (+632). Read inline.
XuiButtonMenuProxy_s* uiButtonMenuGetProxy(uiButtonMenu_s* menu);

// A button menu proxy's menu handle (+0) and the XUI system it was made on (+4). Read inline. (As in
// cursor_inst_pending.h.)
uint32_t uiButtonMenuProxyGetHandle(const XuiButtonMenuProxy_s* proxy);
uiXuiSystem_s* uiButtonMenuProxyGetXuiSystem(const XuiButtonMenuProxy_s* proxy);

// A button menu's panel of the main cursor (+640) or the couch cursor (+796). (As in cursor_inst_pending.h.) A panel's
// state (+40, 1 while it shows a scene's actions) and the scene id it shows (+52). Read inline.
uiButtonMenuPanel_s* uiButtonMenuGetPanel(uiButtonMenu_s* menu, uint32_t couch);
int32_t uiButtonMenuPanelGetState(const uiButtonMenuPanel_s* panel);
uint32_t uiButtonMenuPanelGetScene(const uiButtonMenuPanel_s* panel);

// ButtonMenu::_MeRefreshState(menu, panel, button) (sub_825E6A88, stage 1 ui_xui_ingame_buttonmenu.cpp).
void ButtonMenu___MeRefreshState(uiButtonMenu_s* menu, uiButtonMenuPanel_s* panel, uint32_t button);

// XuiButtonMenuProxy::NotifyStateChange(proxy, id, a, b) (sub_825E4AF0; as in ui_xui_ingame_competition_pending.h),
// NotifyActionChange(proxy, scene, action) (sub_825E4B90; as in garden_pending.h) and _MeSceneHasActions(proxy, id)
// (sub_825E4C18), stage 1 ui_xui_ingame_buttonmenu_proxy.cpp.
void XuiButtonMenuProxy__NotifyStateChange(XuiButtonMenuProxy_s* proxy, uint32_t id, uint32_t a, uint32_t b);
void XuiButtonMenuProxy__NotifyActionChange(XuiButtonMenuProxy_s* proxy, uint32_t scene, uint32_t action);
uint32_t XuiButtonMenuProxy___MeSceneHasActions(XuiButtonMenuProxy_s* proxy, uint32_t id);

// SearchQuick::_MeSetStatus(scene, status) (sub_825CA8C8) and SearchQuick::_MePickResult(scene, a) (sub_825CA9F0): the
// quick search's status text and the result it picks, -1 for none (stage 1 ui_xui_frontend_starmenu.cpp).
void SearchQuick___MeSetStatus(uiSearchQuick_s* scene, uint32_t status);
int32_t SearchQuick___MePickResult(uiSearchQuick_s* self);

}  // namespace detip::native::ui

namespace detip::native::game {

// gameLiveMainBeginCustomSearch(params) (sub_824CDB40): native in game/game_live (game_live.h, which this header cannot
// include beside its own live records).
void gameLiveMainBeginCustomSearch(const uint32_t* params);

}  // namespace detip::native::game
