#pragma once

// ui_xui, native: the game's XUI layer (stage 1 game/ui/ui_xui, the files directly in that folder and its class,
// system, ds and common subfolders): the functions other native modules call, with the native structs in
// ui_xui_types.h and the UI service they run on in ui_xui_pending.h. Functions are named after their stage 1 symbols
// (Class__Method for a C++ method, Class___MeMethod for a private one).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::ui {

// The shared text buffers the game formats into (g_uiTextBuffer at 0x83E9F4B0, 2048 characters; the narrow name
// buffer at 0x83E9ECB0, 2048 bytes). Native only.
inline constexpr uint32_t kUiTextBufferSize = 2048;
char16_t* uiTextBuffer();
char* uiNameBuffer();

// ui_xui_asset.
int32_t uiXuiSceneDbGetScene(const char* name);

// ui_xui_class: the base classes and their registration.
int32_t XuiClass_Button_c__CreateInstance(uiXuiHandle object, void** out);
const uiXuiPropDef_s* XuiClass_Button_c___GetPropDef(uint32_t* count);
int32_t XuiClass_DynamicTexture_c__CreateInstance(uiXuiHandle object, void** out);
int32_t XuiClassList_c__Register(uiXuiHandle object, void** out);
int32_t XuiClass_SpeechBubble__CreateInstance(uiXuiHandle object, void** out);
void uiXuiClassRegisterBaseClasses();
int32_t XuiClass_MessageBox__CreateInstance(uiXuiHandle object, void** out);
int32_t XuiClass_Scene__CreateInstance(uiXuiHandle object, void** out);
int32_t CXuiElementImplBase___ObjectProc(uiXuiHandle object, uiXuiMessage_s* msg, void* self);
const uiXuiSceneFuncs_s* XuiClass_MessageBoxGetFuncs();

// ui_xui_class_pinata: the Viva Pinata classes' CreateInstance and their registration.
int32_t AwardList__CreateInstance(uiXuiHandle object, void** out);
int32_t AwardListAnimal__CreateInstance(uiXuiHandle object, void** out);
int32_t AwardListPlant__CreateInstance(uiXuiHandle object, void** out);
int32_t AwardListTool__CreateInstance(uiXuiHandle object, void** out);
int32_t XuiClassPinataCompetitionList__CreateInstance(uiXuiHandle object, void** out);
int32_t ExperienceBarBead__CreateInstance(uiXuiHandle object, void** out);
int32_t ExperienceBarWedge__CreateInstance(uiXuiHandle object, void** out);
int32_t XuiClassPinataGamerPic__CreateInstance(uiXuiHandle object, void** out);
int32_t XuiClassPinataGamerTag__CreateInstance(uiXuiHandle object, void** out);
int32_t XuiClassPinataReqsList_c__CreateInstance(uiXuiHandle object, void** out);
int32_t XuiClassPinataGamertagList__CreateInstance(uiXuiHandle object, void** out);
void uiXuiClassPinataRegisterBaseClasses();
int32_t uiXuiClassPinataUnRegisterBaseClasses();
// The shared DestroyInstance of the element classes (0x82603B38): the instance's deleting destructor with 1.
int32_t XuiClassPinataGamerTag__DestroyInstance(void* instance);

// ui_xui_class_basiclist: XuiClassBasicList_c, the element base's object procedure (every vtable's first slot) and the
// XDK list and container helpers.
const uiXuiBasicListFuncs_s* XuiClassBasicList_cGetFuncs();
void* XuiClassBasicList_c__scalar_deleting_dtor(void* self, uint32_t flags);
int32_t XuiClassBasicList_c__GetWantFocus(void* self);
int32_t XuiClassBasicList_c___MeOnGetSourceDataImage(void* self, uiXuiSourceData_s* data, uint32_t* handled);
int32_t CXuiElementImplBase__ObjectProc(void* self, uiXuiMessage_s* msg);
int32_t XuiListInsertItems(uiXuiHandle object, int32_t at, int32_t count);
void XuiMessageInsertItems(uiXuiMessage_s* msg, int32_t* data, int32_t at, int32_t count);
int32_t XuiListDeleteItems(uiXuiHandle object, int32_t at, int32_t count);
void XuiMessageDeleteItems(uiXuiMessage_s* msg, int32_t* data, int32_t at, int32_t count);
void XuiClass_Scene___MeEnsureXuiClass_Scene();
// The scene class the first _MeEnsureXuiClass_Scene looked up (0x83A5608C), and XUI's own scene class it looked up with
// it (0x83A56088), which every scene element is (a game scene, or a holder a game scene is nested in). Native only.
uiXuiClass_s* XuiClass_SceneClass();
uiXuiClass_s* XuiClass_SceneBaseClass();
void XuiMessageGetShowstate(uiXuiMessage_s* msg, uint32_t* data);
int32_t XuiContainerGetCurSel(uiXuiHandle object);
int32_t XuiContainerSetCurSel(uiXuiHandle object, int32_t selection);
void XuiMessageSetItemEnable(uiXuiMessage_s* msg, int32_t* data, int32_t item, int32_t enable);
void XuiMessageGetItemEnable(uiXuiMessage_s* msg, int32_t* data, int32_t item);
void XuiMessageGetItemCheck(uiXuiMessage_s* msg, int32_t* data, int32_t item);
void XuiMessageSetItemCheck(uiXuiMessage_s* msg, int32_t* data, int32_t item, int32_t check);
int32_t XuiListIsItemEnabled(uiXuiHandle list, int32_t item);
int32_t XuiListSetItemEnable(uiXuiHandle list, int32_t item, int32_t enable);
int32_t XuiListIsItemChecked(uiXuiHandle list, int32_t item);
int32_t XuiListSetItemCheck(uiXuiHandle list, int32_t item, int32_t check);
int32_t XuiContainerGetCurSelItem(uiXuiHandle object, uiXuiHandle* item);
int32_t XuiClassBasicList_c__DispatchMessageMap(void* self, uiXuiMessage_s* msg);

// ui_xui_class_list: XuiClassList_c and its XDK helpers.
const uiXuiListFuncs_s* XuiClassList_cGetFuncs();
int32_t XuiClassList_c__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
uiXuiList_s* XuiClassList_c__XuiClassList_c(uiXuiList_s* self);
int32_t XuiClassList_c__GetWantFocus(void* self);
int32_t XuiClassList_c___MeOnGhouliesTick(uiXuiList_s* self, const uiXuiGameMessage_s* msg);
uiXuiListItem_s* XuiClassList_c__GetSelectedItem(uiXuiList_s* self);
int32_t XuiClassList_c___MeOnGetSourceDataImage(void* self, uiXuiSourceData_s* data, uint32_t* handled);
int32_t XuiClassList_c___MeOnInsertItems(uiXuiList_s* self, const int32_t* data);
int32_t XuiClassList_c___MeOnDeleteItems(uiXuiList_s* self, const int32_t* data);
void XuiMessageGetCurSel(uiXuiMessage_s* msg, int32_t* data);
uiXuiHandle CXuiList__GetItemControl(uiXuiHandle object, int32_t item);
void XuiContainerGetItemControl(uiXuiMessage_s* msg, int32_t* data, int32_t item);

// ui_xui_class_list_item: a list item's texts and images.
void uiXuiClassListItemKill(uiXuiListItem_s* item);
int32_t uiXuiClassListItemSetText(uiXuiListItem_s* item, uint32_t slot, const char16_t* text);
void uiXuiClassListItemSetImage(uiXuiListItem_s* item, uint32_t slot, const uint8_t* id);
void uiXuiClassListItemSetImageFromPinataLabel(uiXuiListItem_s* item, uint32_t slot, const uint8_t* label);
void uiXuiClassListItemPurgeImages(uiXuiListItem_s* item, uint32_t force);
void meLoadImageItem(uiXuiListImage_s* image);

// ui_xui_class_scene: XuiClass_Scene.
const uiXuiSceneFuncs_s* XuiClass_SceneGetFuncs();
// A copy of a scene vtable for a derived class to change slots of (an arena object, made once by the class).
uiXuiSceneFuncs_s* uiXuiSceneFuncsDerive(const uiXuiSceneFuncs_s* base);
// The scene object of a handle, the scene class looked up first (the inlined _MeEnsureXuiClass_Scene and
// XuiObjectFromHandle every caller repeats); null when the handle has none. Native only.
uiXuiScene_s* XuiClass_Scene__GetObjectFromHandle(uiXuiHandle handle);
uiXuiScene_s* XuiClass_Scene__XuiClass_Scene(uiXuiScene_s* self, int32_t scene);
int32_t XuiClass_Scene___MeOnInit(uiXuiScene_s* self, const uiXuiInit_s* init, uint32_t* handled);
int32_t CXuiElement__SetScale(const uiXuiHandle* element, const ml::mlVec* scale);
void XuiClass_Scene__dtor(uiXuiScene_s* self);
int32_t XuiClass_Scene___MeOnDestroy(uiXuiScene_s* self);
void XuiClass_Scene___MeSetState(uiXuiScene_s* self, int32_t state);
int32_t XuiClass_Scene___MeOnTransitionStart(uiXuiScene_s* self, const uiXuiTransition_s* data);
void XuiClass_Scene__OnOpenShow(uiXuiScene_s* self);
uint32_t XuiClass_Scene___MeOnNotifyKeyUp(uiXuiScene_s* self, uiXuiHandle object, uint32_t key, uint32_t user);
uint32_t XuiClass_Scene___MeOnNotifyKeyCancel(uiXuiScene_s* self, uiXuiHandle object, uint32_t key, uint32_t user);
int32_t XuiClass_Scene___MeOnControlNavigate(uiXuiScene_s* self, uiXuiControlNavigate_s* data, uint32_t* handled);
const char16_t* XuiClass_Scene___MeGetLastFrameName(uiXuiScene_s* self, uiXuiHandle object);
uint32_t XuiClass_Scene__NavigateToScene(uiXuiScene_s* self, uint32_t id);
uint32_t XuiClass_Scene__NavigateBackToScene(uiXuiScene_s* self, uint32_t id);
uint32_t XuiClass_Scene__Close(uiXuiScene_s* self);
void XuiClass_Scene__CloseImmediately(uiXuiScene_s* self, uint32_t fromHandle);
void XuiClass_Scene___MeCloseFromHandle(uiXuiScene_s* self);
uint32_t XuiClass_Scene__Show(uiXuiScene_s* self);
uint32_t XuiClass_Scene__Hide(uiXuiScene_s* self);
void XuiClass_Scene___MeNestSceneInHolder(uiXuiScene_s* self, const uiXuiHandle* holder, uint32_t sceneId, uint32_t navigate, uint32_t* out, uint32_t user, obj::objInst_s* owner, void* data);
void XuiClass_Scene___MeNestScene(uiXuiScene_s* self, const char16_t* holderId, uint32_t sceneId, uint32_t navigate, uint32_t* out, uint32_t user, obj::objInst_s* owner, void* data);
void XuiClass_Scene___MePlayNamedFrames(uiXuiScene_s* self, uiXuiHandle object, const char16_t* start, const char16_t* end, uint32_t loop);
void XuiClass_Scene___MeSetProperty(uiXuiScene_s* self, uiXuiHandle object, const char16_t* name, const char16_t* value);
uint32_t XuiClass_Scene___MeCanHandleButton(uiXuiScene_s* self, uiXuiHandle object, uint32_t key, uint32_t user);
uint32_t XuiClass_MessageBox__OnInit(uiXuiScene_s* self, void* initValue);
void XuiClass_MessageBox__OnDestroy(uiXuiScene_s* self);
const uiXuiNamedFrame_s* XUITimeline__FindNamedFrame(const uiXuiTimeline_s* timeline, const char16_t* name);
void uiBuildRenderMessage(uiXuiMessage_s* msg, uiXuiRenderData_s* data, uiXuiRenderDc_s* device);
int32_t CXuiElement__AddChild(const uiXuiHandle* element, uiXuiHandle child);
uint32_t XuiSceneSetBackScene(uiXuiHandle scene, uiXuiHandle back);
void XuiMessageSetBackScene(uiXuiMessage_s* msg, uint32_t* data, uiXuiHandle back);
uiXuiHandle XuiSceneGetBackScene(uiXuiHandle scene);
void XuiMessageGetBackScene(uiXuiMessage_s* msg, uint32_t* data);
int32_t CXuiElement__GetTimeline(const uiXuiHandle* element, uiXuiTimeline_s** timeline);
uint32_t CXuiTabScene__GetCount(const uiXuiHandle* element);
uiXuiScene_s* XuiClass_Scene__scalar_deleting_dtor(uiXuiScene_s* self, uint32_t flags);
void XuiClass_Scene__OnClosing(uiXuiScene_s* self, uint32_t back);
uiXuiHandle XuiClass_Scene__OnControlNavigate(uiXuiScene_s* self, uiXuiHandle target, uiXuiHandle control);
int32_t XuiClass_Scene__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void TagEditor_MainMenu__SetRandomColour(uiXuiScene_s* self);

// ui_xui_class_scene_pinata: XuiClass_Scene_Pinata (the base of every game scene) and the quick search scene.
struct XuiButtonMenuProxy_s;  // the button menu's proxy (ButtonMenu +632), owned by the ingame button menu
const uiXuiSceneFuncs_s* XuiClass_Scene_PinataGetFuncs();
const void* XuiClass_Scene_Pinata__GetStaticTextLoctext(uint32_t package, const uint8_t* aid);
uiXuiScenePinata_s* XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(uiXuiScenePinata_s* self, int32_t scene);
void XuiClass_Scene_Pinata__dtor(uiXuiScenePinata_s* self);
void XuiClass_Scene_Pinata___MeSetLocalPlayer(uiXuiScenePinata_s* self, obj::objInst_s* player);
void XuiClass_Scene_Pinata___MeOnStateChange(uiXuiScenePinata_s* self, uint32_t state);
void XuiClass_Scene_Pinata__GameMessageHandler(uiXuiScenePinata_s* self, obj::objMsg_s* msg);
void XuiClass_Scene_Pinata__OnObjectRemoved(uiXuiScenePinata_s* self);
const void* XuiClass_Scene_Pinata__MeGetDefaultResource(uiXuiScenePinata_s* self, int32_t scene, const char* suffix);
XuiButtonMenuProxy_s* XuiClass_Scene_Pinata___MeGetButtonMenuProxy(uiXuiScenePinata_s* self);
void XuiClass_Scene_Pinata__ModifyAbility(uiXuiScenePinata_s* self, uint32_t ability, uint32_t value);
void XuiClass_Scene_Pinata__GetStaticTextLoctextId(uiXuiScenePinata_s* self, char* id);
uint32_t XuiClass_Scene_Pinata__GetTextForElement(uiXuiScenePinata_s* self, char16_t* out, uint32_t size, const uiXuiHandle* element, const char* name);
int32_t XuiClass_Scene_Pinata__SetElementLocText(uiXuiScenePinata_s* self, const uiXuiHandle* element, const char* name);
int32_t XuiClass_Scene_Pinata__SetElementLocTextControl(uiXuiScenePinata_s* self, const uiXuiHandle* element, const char* name);
uint32_t XuiClass_Scene_Pinata__SetElementLocTextHtml(uiXuiScenePinata_s* self, uiXuiHtmlText_s* html, const char* name, uint32_t iconSize);
int32_t XuiClass_Scene_Pinata__SetElementLocTextById(uiXuiScenePinata_s* self, const char16_t* id, const char* name);
void XuiClass_Scene_Pinata___MeSetActions(uiXuiScenePinata_s* self, uint32_t set);
const void* XuiClass_Scene_Pinata__GetActionCommandLoctext(uiXuiScenePinata_s* self);
void XuiClass_Scene_Pinata___MeHandleAppScenePromotedFromJournal(uiXuiScenePinata_s* self, const obj::objMsg_s* msg);
uiXuiScenePinata_s* XuiClass_Scene_Pinata__scalar_deleting_dtor(uiXuiScenePinata_s* self, uint32_t flags);
player::playerInst_s* XuiClass_Scene_Pinata__GetCurrentPlayer();
int32_t meCompareKeys(const void* a, const void* b);
int32_t meCompareKeyWith(void* file, void* aid);
const uiXuiSceneFuncs_s* SearchQuickGetFuncs();
int32_t SearchQuick__CreateInstance(uiXuiHandle object, void** out);
uint32_t SearchQuick__OnInit(uiSearchQuick_s* self, const uiSearchQuickInit_s* params);
void SearchQuick__OnTick(uiSearchQuick_s* self);
void SearchQuick__GameMessageHandler(uiSearchQuick_s* self, obj::objMsg_s* msg);

// ui_xui_class_button: XuiClass_Button_c.
void XuiClass_Button_c___MeEnsureXuiClass_Button_c();
// The button class the first _MeEnsureXuiClass_Button_c looked up (0x83A5506C). Native only.
uiXuiClass_s* XuiClass_Button_cClass();

// ui_xui_system_focus_manager: XuiFocusManager.
uint32_t XuiFocusManager__CanGetFocus(uiXuiFocusManager_s* self, uint32_t handle);
void XuiFocusManager__GiveFocusTo(uiXuiFocusManager_s* self, uint32_t handle);
void XuiFocusManager___MeRemoveHandle(uiXuiFocusManager_s* self, uint32_t handle);

// ui_xui_system_handle_list: uiXuiSystemHandleList_c.
uiXuiHandleNode_s* uiXuiSystemHandleList_c__meGetNode(uiXuiHandleList_s* self, uint32_t handle);
uint32_t uiXuiSystemHandleList_c__AddItem(uiXuiHandleList_s* self, uiXuiHandle object, uint32_t* handle);
uint32_t uiXuiSystemHandleList_c__RemoveItem(uiXuiHandleList_s* self, uint32_t* handle);

// ui_xui_packagemanager.
void uiXuiPackageManagerHandleSceneRemoved(uint32_t index, void* owner, uint32_t handle);

// ui_xui_class_pinata_htmltext.
uint32_t uiTextExpandIconTokens(uiXuiHtmlText_s* html, const char16_t* text, uint32_t a, uint32_t b, uint32_t iconSize, uint32_t d);

// ui_xui_system: XuiSystem_c.
// The texture url of a texture, "dbtexture://<the texture's address in hex>#" (stage 1 printed a 32 bit address with
// "%s%X#"; natively the whole pointer is written, so the url still names it in 64 bit), and the texture a url names.
// Native only: uiXuiSystemGetTextureURL and meXuiSystemTextureLoader use them.
void uiXuiTextureUrlWrite(char16_t* dst, uint32_t size, const void* texture);
void* uiXuiTextureUrlRead(const char16_t* url);
const char16_t* uiXuiSystemGetTextureURL(const void* texture, char16_t* dst, uint32_t size);
uint32_t XuiSystem_c__CreateScene(uiXuiSystem_s* self, uint32_t sceneId, uiXuiHandle* outHandle, uiXuiSceneCreateInit_s* initData, uint32_t a, uint32_t b);

// ui/ui_elements.cpp: each video element's player renders its next frame, as XUI's video control did when it drew.
// Native only, called by the UI system's draw.
void uiXuiVideoDrawFrames();

}  // namespace detip::native::ui
