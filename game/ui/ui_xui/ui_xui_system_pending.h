#pragma once

// ui_xui_system, native: what the xui system's files (ui_xui_system.cpp, ui_xui_system/ui_xui_system_wrapper.cpp,
// ui_xui_ds/ui_xui_ds_pip.cpp and the shared video and loading scenes) call that has no native version yet. Declared
// only, with the guest symbol each stands for. Fields the original reads inline out of structures of modules that are
// not native are declared as accessors, with the address or offset each stands for. The UI service itself is in
// ui_xui_pending.h; the calls of it these files need beyond those are at the end of the ui namespace here.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::desc {

// The saved category volumes (0x82BF73EC, four floats: +0 sound effects, +4 speech, +8 music, +12 a fourth), owned by
// the audio volumes description (stage 1 game/desc/desc_execute/desc_execute_audiovolumes.cpp). Read and written
// inline. (As in ui_xui_pinata_pending.h.)
float* descAudioVolumesGet();

}  // namespace detip::native::desc

namespace detip::native::game {

// The cutscene blends running (the word at 0x83DC25E0, stage 1's g_uiGameHoldCount). Read and written inline. (As in
// entity_scenecontrol_misc_pending.h.)
int32_t* gameCutsceneBlendCount();

}  // namespace detip::native::game

namespace detip::native::libcmt {

// wcsstr(string, search) and wcsncat_s(dst, size, src, count): the guest C runtime's.
const char16_t* wcsstr(const char16_t* string, const char16_t* search);
int32_t wcsncat_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::platform {
struct XmvPlayer_s;  // a movie being played (game/net/net_deadreckoning.h)
}  // namespace detip::native::platform

namespace detip::native::movie {

struct moviePlayerWmv_s;  // a video player (stage 1 game/movie)
using xmvPlayer_s = platform::XmvPlayer_s;  // the console's XMV player a video player drives (its +12), natively the platform's

// moviePlayerWmvInit(a) (sub_8224C7F8), moviePlayerWmvStop(player, a) (sub_8224CE10), moviePlayerWmvRelease(player)
// (sub_8224CCE0) and moviePlayerWmvRenderFrame(player, a) (sub_8224CD90). (As in entity_scenecontrol_misc_pending.h.)
moviePlayerWmv_s* moviePlayerWmvInit(uint32_t a);
int32_t moviePlayerWmvStop(moviePlayerWmv_s* movie);
int32_t moviePlayerWmvRelease(moviePlayerWmv_s* player);
int32_t moviePlayerWmvRenderFrame(moviePlayerWmv_s* movie);

// moviePlayerWmvPlayFile(player, aid) (sub_8224C9F8): the movie played; its XMV player, null when it could not be made.
// (entity_scenecontrol_misc_pending.h declares it void; the shared video uses the answer.)
xmvPlayer_s* moviePlayerWmvPlayFile(moviePlayerWmv_s* player, const char* aid);

// A video player's XMV player (+12, null when none was made) and its status callback with its context (+44 and +48).
// Read and written inline. (As in entity_scenecontrol_misc_pending.h.)
xmvPlayer_s* moviePlayerWmvGetXmv(const moviePlayerWmv_s* player);
int32_t moviePlayerWmvSetStatusCallback(moviePlayerWmv_s* movie, void (*callback)(void* context), void* context);

// A movie player's first two words, as the shared video's status callback reads and writes them inline: +0 set while
// the video's owner wants its timer killed when the video starts, +4 set while the video plays. (As in
// ui_xui_managers_pending.h.)
uint32_t* moviePlayerWmvGetTimerWanted(moviePlayerWmv_s* player);
uint32_t* moviePlayerWmvGetPlaying(moviePlayerWmv_s* player);

// A video player's frame callback with its context (+36 and +40), the word cleared when it is stopped (+8) and its
// volume (+32). Read and written inline.
void moviePlayerWmvSetFrameCallback(moviePlayerWmv_s* player, void (*callback)(void* context), void* context);
int32_t* moviePlayerWmvUnknown08(moviePlayerWmv_s* player);
float* moviePlayerWmvVolume(moviePlayerWmv_s* player);

// IXMediaXmvPlayer_GetStatus(player, status) (sub_82968390) and IXMediaXmvPlayer_SetCallback(player, kind, callback,
// context) (sub_829683F8): the console's video player, natively our own mp4 player. (As in
// entity_scenecontrol_misc_pending.h.)
void xmvPlayerGetStatus(xmvPlayer_s* xmv, int32_t* status);
void xmvPlayerSetCallback(xmvPlayer_s* xmv, uint32_t kind, void (*callback)(void* context), void* context);

// IXMediaXmvPlayer::GetSourceVoice (0x8296D6A0) then XAudioSourceVoice_SetVolume (0x8267C1D8): the volume of the
// voice the XMV player plays its sound through.
void xmvPlayerSetVolume(xmvPlayer_s* xmv, float volume);

}  // namespace detip::native::movie

namespace detip::native::pad {

struct padInfo_s;

// padInfoInit(slot, kind, flags) (sub_82254150): a virtual pad made into slot. (As in actor_pending.h.)
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);

// padManagerPush(pad, name) (sub_82254690). (As in actor_pending.h.)
void padManagerPush(padInfo_s* pad, const char* name);

}  // namespace detip::native::pad

namespace detip::native::render {

// The render globals' back buffer size (0x83A560A8: +180 its width, +184 its height). Read inline. (As in
// ui_xui_ingame_avatar_pending.h.) The xui system's start reads them through the front buffer's present parameters
// (meCreatePresentParams, sub_8229BF20).
int32_t renderGetBackBufferWidth();
int32_t renderGetBackBufferHeight();

}  // namespace detip::native::render

namespace detip::native::support {

// g_happy_meter_events_frozen_flag (0x83DC25EC): nonzero while the happy meter's events are frozen. Read inline. (As
// in entity_avatar_pinata_bifplant_pending.h.)
int32_t supportPinataGetHappyMeterEventsFrozen();

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiLocTextArgList_s;      // the arguments a localised text is filled with
struct uiXuiPip_s;              // a pip scene (Pip, ui_xui_ingame_pip)
struct uiXuiResourceManager_s;  // XuiResourceManager (ui_xui_managers_types.h)

// ---------------------------------------------------------------------------------------------------------------------
// The scene's draw (stage 1 ui_xui_class_scene.cpp, not converted with it)
// ---------------------------------------------------------------------------------------------------------------------

// uiSceneRender(scene) (sub_82293620, not decompiled in stage 1): a scene drawn.
void uiSceneRender(uiXuiScene_s* scene);
// uiSceneRenderToTexture(scene) (sub_82293698, native in ui_xui_system.cpp): a scene drawn into its own texture.
void uiSceneRenderToTexture(uiXuiScene_s* scene);

// uiSceneRenderToTexture(scene) (sub_82293698): a scene drawn into its texture. (As in support_pinata_shop_pending.h.)
void uiSceneRenderToTexture(uiXuiScene_s* scene);

// ---------------------------------------------------------------------------------------------------------------------
// Other ui modules
// ---------------------------------------------------------------------------------------------------------------------

// XuiShared::XuiClassDestroyInstance(instance) (sub_825E8C68): the DestroyInstance of every class, which deletes the
// instance through its deleting destructor. (As in ui_xui_ingame_journal_alerts_pending.h.)
int32_t XuiShared_XuiClassDestroyInstance(void* instance);

// XuiElementSetShow::SetShow(element, show) (sub_825C4018): the game's copy of the XDK's show helper. Native in
// ui_xui_ingame_competition_lobby_slot.cpp. (As in ui_xui_ingame_competition_lobby.h.)
void XuiElementSetShow(uiXuiHandle element, uint32_t show);

// uiLocTextPinataGetParsedText(aid, label, tag, args) (sub_825B5310). (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
const char16_t* uiLocTextPinataGetParsedText(const char* aid, const char* label, const char* tag, uiLocTextArgList_s* args);


// CXuiModule::ProcessInput(this, seconds) (sub_8229A968, the XDK's own, not in stage 1): the input step of the module's
// vtable. (As in ui_xui_pinata_pending.h.)
int32_t CXuiModule__ProcessInput(uiXuiSystem_s* self, float seconds);

// ---------------------------------------------------------------------------------------------------------------------
// The UI service: calls beyond ui_xui_pending.h's (to move there)
// ---------------------------------------------------------------------------------------------------------------------

// XuiRenderInitShared(device, presentParams, textureLoader) (sub_826E5A08): the UI renderer started on the game's
// device and back buffer with the texture loader (Xui::g_prender). Natively the device and buffer are the renderer's.
int32_t uiXuiRenderInitShared(uiXuiTextureLoaderFunc loader);
// Whether the UI renderer is started (Xui::g_prender, 0x83E9C218, set).
int32_t uiXuiRenderIsInitialised();
// The UI renderer let go (its Release, vtable +4) and forgotten.
void uiXuiRenderRelease();
// The xui render device (0x83E9C220): the first dc made, kept (AddRef'd) as the device. Null before.
uiXuiRenderDc_s* uiXuiRenderGetDevice();
void uiXuiRenderSetDevice(uiXuiRenderDc_s* dc);

// XuiRegisterResourceTransport(transport, out) (sub_826B9E48): the resource manager registered as a transport (the
// original hands its frame word at +0x50 as the second argument).
int32_t uiXuiRegisterResourceTransport(uiXuiResourceManager_s* transport, void* out);
// The transport of a name found in the transport list (0x83E9C208, under its lock 0x83D26700), released (its vtable
// +4) and removed (XuiTransportListFind, XuiTransportListRemove; stage 1 inlines the walk).
void uiXuiUnregisterResourceTransport(const char16_t* name);

// XuiVideoRegister() (sub_829575F8), XuiVideoUnregister() and XuiVideoSetPlayer(video, player) (sub_82956690): the
// video element class, and the XMV player a video element shows.
int32_t uiXuiVideoRegister();
void uiXuiVideoUnregister();
int32_t uiXuiVideoSetPlayer(uiXuiHandle video, movie::xmvPlayer_s* player);

// The XUI text element class (its runtime static at 0x83E9D284), null before the UI knows it.
uiXuiClass_s* uiXuiTextElementClass();

// Two words of the runtime's scene object (the XuiSceneElement class's, at +72 and +76) that XuiSystem_c::CreateScene,
// the credits, the star menu and the pip set inline after XuiDynamicCast to uiXuiSceneClass() and
// XuiObjectFromHandle. Their meaning is not known yet.
void uiXuiSceneSetUnknown48(uiXuiHandle scene, uint32_t value);
void uiXuiSceneSetUnknown4C(uiXuiHandle scene, uint32_t value);

}  // namespace detip::native::ui
