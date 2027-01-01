#pragma once

// ui_xui_system, native: the game's xui system (XuiSystem_c over CXuiModule, stage 1 ui_xui_system.cpp), its start and
// scene close helpers (ui_xui_system/ui_xui_system_wrapper.cpp), the picture in picture data (ui_xui_ds/ui_xui_ds_pip.cpp)
// and the shared loading and video scenes (ui_xui_common/ui_xui_common_shared). The functions ui_xui.h already declares
// (XuiSystem_c__CreateScene and the texture url functions) are not repeated; those ui_xui_pinata_pending.h declares are,
// word for word.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_system_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::ui {

struct uiLocTextArgList_s;
struct uiXuiPip_s;

// XuiSystem_c's and CXuiModule's vtables (vtbl_XuiSystem_c 0x82129990, vtbl_CXuiModule 0x821299E4), built on first
// use. Native only. The slot types of uiXuiSystemFuncs_s differ from the functions the guest puts in three slots (+0x08
// the frame step given the milliseconds, +0x0C the frame, +0x30 the game button press): small adapters fill them.
const uiXuiSystemFuncs_s* XuiSystem_cGetFuncs();
const uiXuiSystemFuncs_s* CXuiModuleGetFuncs();

// XuiSystem_c.
uiXuiScene_s* XuiSystem_c__GetInstance(uiXuiHandleManager_s* manager, uint32_t handle);
void meDestroyScenesInList(uiXuiHandleManager_s* manager, uint32_t list);
uiXuiSystem_s* XuiSystem_c__XuiSystem_c(uiXuiSystem_s* self);
uiXuiSystem_s* XuiSystem_c__scalar_deleting_dtor(uiXuiSystem_s* self, uint32_t flags);
void XuiSystem_c__dtor(uiXuiSystem_s* self);
int32_t meXuiSystemTextureLoader(void* context, const char16_t* url, uiXuiImageInfo_s* info, void** texture);
void uiXuiSystemImageElementSetTexture(uiXuiHandle element, const void* texture);
int32_t uiXuiSystemControlSetTexture_Obj(uiXuiHandle control, const void* texture);
void XuiSystem_c__Kill(uiXuiSystem_s* self);
int32_t XuiSystem_c__RegisterXuiClasses(uiXuiSystem_s* self);
int32_t XuiSystem_c__UnregisterXuiClasses(uiXuiSystem_s* self);
void meSetRemoteCameraCutsceneValue(uiXuiSystem_s* self, uint32_t value);
uint32_t XuiSystem_c___MeRegisterFont(uiXuiSystem_s* self, uint32_t font);
void XuiSystem_c___MeGetCorrectedAssetName(uiXuiSystem_s* self, const uiXuiAssetDesc_s* desc, char* dst, uint32_t size);
void XuiSystem_c___MeGetURLAndFile(uiXuiSystem_s* self, const uiXuiAssetDesc_s* desc, const void* unused, char16_t* url, uint32_t urlSize, char16_t* file, uint32_t fileSize);
uint32_t XuiSystem_c__LoadSkin(uiXuiSystem_s* self);
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uint32_t uiXuiSystemIsMatingAllowed();
app::appScene_s* XuiSystem_c__meGetSceneWorkspace(uiXuiSystem_s* self);

// The handle list walk callbacks (ds::dsListIterateFunc: a node of a handle list, uiXuiHandleNode_s, and the walk's
// data), handed to XuiHandleManager_c::IterateAllAssets: a scene of the owner marked active or not, a message sent to
// a scene and its children that are not scenes, a scene drawn in the normal pass or into its texture, and the scenes
// of an owner destroyed.
void meStackPromote(void* node, void* owner);
void meStackDemote(void* node, void* owner);
void meSendMessageToSceneAndChildren(void* node, void* msg);
void meDrawNormalPass(void* node, void* data);
void meDrawSceneOffscreen(void* node, void* data);
void meDestroyScenesOfIdCallback(void* node, void* owner);

// CXuiModule.
int32_t CXuiModule__CreateMainCanvas(uiXuiSystem_s* self);
int32_t CXuiModule__PreRender(uiXuiSystem_s* self);
void CXuiModule__XuiMessagePreRender(uiXuiMessage_s* msg, uiXuiRenderData_s* data, uiXuiRenderDc_s* dc);
int32_t CXuiModule__Render(uiXuiSystem_s* self);
void CXuiModule__RunFrame(uiXuiSystem_s* self);
int32_t CXuiModule__RunFrameSeconds(uiXuiSystem_s* self, float seconds);
void CXuiModule__Uninit(uiXuiSystem_s* self);
int32_t CXuiModule__InitCommon(uiXuiSystem_s* self);
int32_t CXuiModule__XuiControlSetImagePath(uiXuiHandle handle, const char16_t* path);
void CXuiModule__XuiMessageSetSourceImage(uiXuiMessage_s* msg, uiXuiSourceImage_s* data, uint32_t a, uint32_t b, uint32_t c, const char16_t* path);
uiXuiSystem_s* CXuiModule__scalar_deleting_dtor(uiXuiSystem_s* self, uint32_t flags);
int32_t CXuiModule__XuiElementSkinChanged(uiXuiHandle element);

// ui_xui_system_wrapper.
void sharedVideoFrameCallback(uiSharedVideo_s* video);
uint32_t uiXuiSystemSceneClose(uiXuiSystem_s* system, uint32_t* handle);
uiXuiPip_s* Pip__GetObjectFromHandle(uiXuiHandle handle);
uint32_t uiXuiSystemInit(uiXuiSystem_s* system);
uint32_t uiXuiSystemSceneCloseEx(uiXuiSystem_s* system, uint32_t* handle, uint32_t a, uint32_t destroy);

// ui_xui_ds_pip.
uiXuiDsPip_s* uiXuiDsPipInit(const uint8_t* aid);
void uiXuiDsPipRelease(uiXuiDsPip_s* pip);
const char16_t* uiXuiDsPipGetFirstText(uiXuiDsPip_s* pip, const char* group, const char* name, uiLocTextArgList_s* args);
int32_t uiXuiDsPipGetFirstTextId(char* out, uiXuiDsPip_s* pip);

// ui_xui_common_shared_loading: Common_Shared_Loading (vtbl_Common_Shared_Loading 0x82128050, its table built on first
// use, native only).
const uiXuiSceneFuncs_s* Common_Shared_LoadingGetFuncs();
int32_t Common_Shared_Loading__CreateInstance(uiXuiHandle object, void** out);

// ui_xui_common_shared_video: CommonSharedVideo (vtbl_CommonSharedVideo 0x82128148, its table built on first use, native
// only).
const uiXuiSceneFuncs_s* CommonSharedVideoGetFuncs();
int32_t CommonSharedVideo__CreateInstance(uiXuiHandle object, void** out);
CommonSharedVideo_s* CommonSharedVideo__scalar_deleting_dtor(CommonSharedVideo_s* self, uint32_t flags);
uint32_t CommonSharedVideo__OnInit(CommonSharedVideo_s* self, const sharedVideoParams_s* params);
void CommonSharedVideo__OnDraw(CommonSharedVideo_s* self);
void CommonSharedVideo___MeUpdateSubtitle(CommonSharedVideo_s* self);
void CommonSharedVideo___MePauseSceneAudio(CommonSharedVideo_s* self, uint32_t pause);
void XuiTextElementSetText(uiXuiHandle* element, const char16_t* text);
void CommonSharedVideo__Register();
void CommonSharedVideo__OnDestroy(CommonSharedVideo_s* self);
void CommonSharedVideo__ReleaseScenePause(CommonSharedVideo_s* self);
void CommonSharedVideo__OnTick(CommonSharedVideo_s* self);
uint32_t sharedVideoSceneStart(CommonSharedVideo_s* self);

}  // namespace detip::native::ui
