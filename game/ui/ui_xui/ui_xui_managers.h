#pragma once

// ui_xui_managers, native: the functions of the xui managers that ui_xui.h does not declare: the package manager
// (ui_xui_packagemanager.cpp), the assetMan:// resource transport (ui_xui_resourcemanager.cpp), the focus manager
// (ui_xui_system_focus_manager.cpp), the handle lists (ui_xui_system_handle_list.cpp) and the handle manager with the
// shared video's status callback (ui_xui_system_handle_manager.cpp). Their structs are in ui_xui_managers_types.h and
// ui_xui_types.h.

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"

namespace detip::native::ui {

// ui_xui_packagemanager: the 127 xui packages (the guest's table at 0x82BDB0C0), each one's data read whole from its
// asset, the files of its dependency list cached beside it, and its users counted.
// The package of an index, the table built on first use from kXuiPackageNames. Native only.
uiXuiPackage_s* uiXuiPackageGet(uint32_t index);
uint32_t uiXuiPackageManagerCache(uint32_t index, void* owner);
void meEnsureUserList(uiXuiPackage_s* package);
uint32_t meCachePackage(uiXuiPackage_s* package);
void uiXuiPackageManagerPurge(uiXuiPackage_s* package, uint32_t all);
uint32_t meAddDbFilesToList(uiXuiPackage_s* package, const uiXuiCacheFile_s* files, uint32_t count);
void meCacheFiles(uiXuiPackage_s* package);
uint32_t meInitTextureFileCacheEntry(uiXuiPackageFile_s* file, const uint8_t* aid);
const uiXuiPackageFile_s* uiXuiPackageManagerGetResource(uint32_t index, const uint8_t* aid);
// The scene name of a package (the guest's table of the 127 names at 0x82BE9890, "XuiPackage_" and the package's title), as load lists name it. Read inline by the original.
const char* uiXuiPackageManagerGetSceneName(int32_t index);

// ui_xui_resourcemanager: XuiResourceManager and XuiResourceReader.
// Their vtables, built on first use. Native only.
const uiXuiResourceManagerFuncs_s* XuiResourceManagerGetFuncs();
const uiXuiResourceReaderFuncs_s* XuiResourceReaderGetFuncs();
int32_t XuiResourceManager__Open(uiXuiResourceManager_s* self, const char16_t* name, uiXuiResourceReader_s** outReader);
void XuiResourceManager__AddRef(uiXuiResourceManager_s* self);
uint32_t XuiResourceManager__Release(uiXuiResourceManager_s* self);
const char16_t* XuiResourceManager__GetName(uiXuiResourceManager_s* self);
int32_t XuiResourceManager__Init(uiXuiResourceManager_s* self);
int32_t XuiResourceManager__GetFileAttributesA(uiXuiResourceManager_s* self);
uiXuiResourceReader_s* XuiResourceReader__XuiResourceReader(uiXuiResourceReader_s* self, uiXuiResourceManager_s* manager, const char* name);
uiXuiResourceReader_s* XuiResourceReader__scalar_deleting_dtor(uiXuiResourceReader_s* self, uint32_t flags);
void XuiResourceReader__AddRef(uiXuiResourceReader_s* self);
uint32_t XuiResourceReader__Release(uiXuiResourceReader_s* self);
uiXuiResourceManager_s* XuiResourceReader__GetManager(uiXuiResourceReader_s* self);
int32_t XuiResourceReader__SetManager(uiXuiResourceReader_s* self, uiXuiResourceManager_s* manager);
uint32_t XuiResourceReader__GetTotalBytes(uiXuiResourceReader_s* self);
uint32_t XuiResourceReader__GetRemainingBytes(uiXuiResourceReader_s* self);
int32_t XuiResourceReader__GetBuffer(uiXuiResourceReader_s* self, void** outBuffer);
int32_t XuiResourceReader__ReleaseBuffer(uiXuiResourceReader_s* self);
int32_t XuiResourceReader__Read(uiXuiResourceReader_s* self, void* dst, uint32_t size, uint32_t* outRead);
int32_t XuiResourceReader__Seek(uiXuiResourceReader_s* self, uint32_t origin, uint32_t offset);

// ui_xui_system_focus_manager: XuiFocusManager (CanGetFocus, GiveFocusTo and _MeRemoveHandle are in ui_xui.h).
uint32_t XuiFocusManager__PassMessageDownFocusStack(uiXuiFocusManager_s* self, uint32_t user, uiXuiGameMessage_s* msg, uint32_t stopHandle);
void XuiFocusManager___MeFixFocus(uiXuiFocusManager_s* self);
void XuiFocusManager___MePauseSceneTimer(uiXuiFocusManager_s* self);
void XuiFocusManager___MeUnPauseSceneTimer(uiXuiFocusManager_s* self);
void XuiFocusManager___MeSetScreenBlurred(uiXuiFocusManager_s* self, uint32_t blurred);

// ui_xui_system_handle_list: uiXuiSystemHandleList_c (meGetNode, AddItem and RemoveItem are in ui_xui.h).
void uiXuiSystemHandleList_c___meIterateEnd(uiXuiHandleList_s* self);
void uiXuiSystemHandleList_c__Destroy(uiXuiHandleList_s* self);

// ui_xui_system_handle_manager: XuiHandleManager_c and the shared video's status callback (the movie player's callback
// of kind 2, given the shared video's callback block).
void XuiHandleManager_c__IterateAllAssets(uiXuiHandleManager_s* self, ds::dsListIterateFunc callback, void* context);
void sharedVideoStatusCallback(uiSharedVideo_s* video);

}  // namespace detip::native::ui
