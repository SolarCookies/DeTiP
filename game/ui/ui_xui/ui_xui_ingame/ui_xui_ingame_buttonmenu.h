#pragma once

// ui_xui_ingame_buttonmenu, native: ButtonMenu's functions (stage 1 ui_xui_ingame_buttonmenu.cpp; each marked with its
// guest symbol where it is defined) and the accessors other native modules declared for its fields (native only and
// unmarked). The cookie cutter steps the same stage 1 file holds are declared in ui_xui_ingame_buttonmenu_cursor.h.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

// uiButtonMenuParams_s: the menu's params asset ("aid_misc_pinata_ui_params_cached_" of scene 125,
// aid_misc_pinata_ui_params_cached_ingamebuttonmenu), the data assetManOpen gives for it (docs/native_install.md 10.4,
// Misc as native records), the json's art[i] (buttonAid, leafAid, flashAid, colour) and fadeTime: the art of each slot
// key and couch action (three texture aids and the text colour, 32 bytes each on the console) and the fade time.
struct uiButtonMenuArtRecord_s {
  uint8_t buttonAid[8];  // +0x00
  uint8_t leafAid[8];    // +0x08
  uint8_t flashAid[8];   // +0x10
  uint8_t colour[4];     // +0x18 red first
};
struct uiButtonMenuParams_s {
  uiButtonMenuArtRecord_s art[kButtonMenuArts];  // +0x000
  float fadeTime;                                // +0x100
};

// ButtonMenu.
uiButtonMenu_s* ButtonMenu__GetObjectFromHandle(uiXuiHandle handle);
void ButtonMenu__NotifyFocusChange(uint32_t from, uint32_t to, void* proxy);
int32_t ButtonMenu__CreateInstance(uiXuiHandle object, void** out);
uiButtonMenu_s* ButtonMenu__ButtonMenu(uiButtonMenu_s* self);
void ButtonMenu__OnCloseHide(uiButtonMenu_s* self);
void ButtonMenu__OpenButtonArt(uiButtonMenu_s* self, uiButtonMenuArt_s* out, const uiButtonMenuArtRecord_s* record);
void ButtonMenu__RefreshPanel(uiButtonMenu_s* self, uint32_t scene, uint32_t scenePanel, uint32_t changed);
void ButtonMenu___MeUpdateGameSceneness(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel);
uint32_t ButtonMenu___MeGetSceneActionEnabled(uiButtonMenu_s* self, uint32_t scene, uint32_t action);
uint32_t ButtonMenu__OnPress(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
uint32_t ButtonMenu__OnPressRepeat(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
uint32_t ButtonMenu__OnHoldStart(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
uint32_t ButtonMenu__OnHoldEnd(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
uint32_t ButtonMenu__OnInit(uiButtonMenu_s* self, void* init);
void ButtonMenu__OnDestroy(uiButtonMenu_s* self);
void ButtonMenu__OnTick(uiButtonMenu_s* self, float seconds);
void ButtonMenu__GameMessageHandler(uiButtonMenu_s* self, obj::objMsg_s* msg);
void uiButtonMenuMessage(uiButtonMenu_s* menu, obj::objMsg_s* msg);  // native only: a game message through the menu's class table
uint32_t ButtonMenu___MeUpdateInterfaceForAvatar(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel, uint32_t mode, avatar::avatarInst_s* avatar);
uint32_t ButtonMenu___MeUpdateInterfaceForScene(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel);
uint32_t ButtonMenu___MeGetAvatarActionEnabled(avatar::avatarInst_s* avatar, uint32_t action, uint32_t couch);
void ButtonMenu___MeUpdateButtonText(uiButtonMenu_s* menu, void* field, void* button, char16_t* text, uint32_t size);
void ButtonMenu___MeUpdateAction(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel, uint32_t slot, uiButtonMenuAction_s* action);
void ButtonMenu___MeCancelAction(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel, uiButtonMenuAction_s* action, uint32_t user);
void ButtonMenu___MeRefreshState(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel, uint32_t slot);
uint32_t ButtonMenu__OnPressing(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
void ButtonMenu___MeGetButtonStuff(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel, uiXuiHandle control, uiXuiButton_s** outButton, uint32_t* outSlot, uiButtonMenuAction_s** outAction, int32_t** outShows);
uint32_t ButtonMenu___MeCanHandleButton(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
uint32_t ButtonMenu___MeHandleInput(uiButtonMenu_s* self, uiXuiHandle control, uint32_t key, uint32_t user, uint32_t hold, uint32_t repeat);
void ButtonMenu___MeSetPanelPlayerAndState(uiButtonMenu_s* menu, uiButtonMenuPanel_s* panel, uint32_t user);
void ButtonMenu___MeUpdateCouchSocialPosition(uiButtonMenu_s* self, float seconds);
ml::mlVec* ButtonMenuGetHome(uiButtonMenu_s* self);
int32_t ButtonMenu__SetPosition(uiButtonMenu_s* self, const ml::mlVec* position);
uint32_t ButtonMenu___MeIsPageEnabled(uiButtonMenu_s* self, uiButtonMenuPanel_s* panel);
void ButtonMenu___MeHideButtonPrompts(uiButtonMenu_s* self);
void ButtonMenu__meRestartCouchPulse(uiButtonMenu_s* self);

// The fields other modules read and write inline (native only): the competition options' (ui_xui_ingame_competition_
// pending.h): the button with the guide's focus (+624), whether the guide was told of it (+628), whether a button's action
// is set (its action's id, the action at +592 of the button), the player panel's slot buttons (+712, 16 bytes apart) and
// their art's text colours (+484, 16 bytes apart, read as one word) and the player panel (+640); the cursor's
// (cursor_inst_pending.h): a proxy's menu id (+0) and xui system (+4), a panel (+640 or +796) and its action group (+64);
// the frontend's (entity_scenecontrol_pinata_frontend_pending.h): the player panel ignoring the cursor (+700).
void* uiButtonMenuGetCurrentButton(const uiButtonMenu_s* menu);
int32_t uiButtonMenuGetShown(const uiButtonMenu_s* menu);
int32_t uiButtonMenuButtonIsSet(const void* button);
void* uiButtonMenuGetPadButton(const uiButtonMenu_s* menu, uint32_t pad);
uint32_t uiButtonMenuGetPadColour(const uiButtonMenu_s* menu, uint32_t pad);
void* uiButtonMenuGetTextField(uiButtonMenu_s* menu);
uint32_t uiButtonMenuProxyGetHandle(const XuiButtonMenuProxy_s* proxy);
uiXuiSystem_s* uiButtonMenuProxyGetXuiSystem(const XuiButtonMenuProxy_s* proxy);
uiButtonMenuPanel_s* uiButtonMenuGetPanel(uiButtonMenu_s* menu, uint32_t couch);
uint32_t uiButtonMenuPanelGetGroup(const uiButtonMenuPanel_s* panel);
void uiButtonMenuSetIgnoresCursor(uiButtonMenu_s* menu, uint32_t ignores);

}  // namespace detip::native::ui
