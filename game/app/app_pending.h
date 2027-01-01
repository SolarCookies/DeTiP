#pragma once

// app, native: what the native app main loop (boot, tick, digital objects, files, guide, missing controller screen,
// pause, errors) calls that has no native version yet. Declared only, with the guest symbol each stands for; they get
// their definitions when their modules go native. Where another pending header already declares one, the declaration
// here is the same, word for word.
//
// Many are not guest functions but globals or fields the original reads inline from structures with no native layout
// yet (the debug hooks, the ticker, the draw state, the pad manager, the notification listeners, the scene transition
// types, the script op handlers). They are declared as accessors with the address each stands for, and become plain
// field reads once those modules are native. The Xbox services (files, saves storage, time, the guide's blades, Xbox
// Live) go through the platform layer's names, as docs/native_convert_brief.md asks.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/app/app_types.h"
#include "game/debug/debug.h"
#include "game/ds/ds_types.h"
#include "game/fs/fs_pending.h"
#include "game/game/game.h"
#include "game/gl/gl.h"
#include "game/presence/presence.h"
#include "game/scene/scene_fwd.h"
#include "platform/platform_win32.h"

namespace detip::native::platform::online {

// XShowKeyboardUI(userIndex, flags, defaultText, title, description, result, resultSize, async) (the console's): the
// on screen keyboard shown; 5 (ERROR_ACCESS_DENIED) while the guide is busy, else 997 with async running until it
// closes.
uint32_t ShowKeyboardUI(uint32_t userIndex, uint32_t flags, const char16_t* defaultText, const char16_t* title, const char16_t* description, char16_t* result, uint32_t resultSize, AsyncResult_s* async);

// XShowDeviceSelectorUI(userIndex, contentType, flags, bytesRequested, deviceId, async) (the console's): the storage
// device selector shown, the chosen device into deviceId; 5 while the guide is busy.
uint32_t ShowDeviceSelectorUI(uint32_t userIndex, uint32_t contentType, uint32_t flags, uint64_t bytesRequested, uint32_t* deviceId, AsyncResult_s* async);

// XShowMarketplaceUI(userIndex, entryPoint, offerId, contentCategories) (the console's): the marketplace shown; 5 while
// the guide is busy.
uint32_t ShowMarketplaceUI(uint32_t userIndex, uint32_t entryPoint, uint64_t offerId, uint32_t contentCategories);

// XShowSigninUI(panes, flags) (the console's): the sign in shown; 5 while the guide is busy.
uint32_t ShowSigninUI(uint32_t panes, uint32_t flags);

// XTS_PinataServiceGift(userIndex, sendTo, description, size, data, context) (sub_82ACE200): a gift sent to sendTo
// through the title's Live service; the service answers through XTS_PinataServiceGift_OnCommit or _OnRollback.
void PinataServiceGift(uint32_t userIndex, uint64_t sendTo, const char16_t* description, uint32_t size, const void* data, uint32_t context);

// A gift the service holds for a user, as XTS_PinataServiceRetrieveForUser_ParseResults leaves it: the sender's
// description, the gift's size, then its data (at most 8000 bytes).
struct PinataServiceResult_s {
  uint8_t unknown_000[544];
  char16_t description[258];
  uint32_t size;
  uint8_t data[8000];
};

static_assert(sizeof(PinataServiceResult_s) == 9064);

// XTS_PinataServiceRetrieveForUser_ParseResults(response, maxResults, count, results, total) (sub_82ACE340): at most
// maxResults gifts of the service's response into results, their number into count and the gifts waiting into total.
// An HRESULT: negative on failure, 0x8050004E for a result over its buffer.
int32_t PinataServiceRetrieveParseResults(const void* response, uint32_t maxResults, uint32_t* count, PinataServiceResult_s* results, uint32_t* total);

}  // namespace detip::native::platform::online

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (the guest CRT's). (As in asset_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

// strncpy_s(dst, size, src, count) (sub_82ADE340). (As in actor_mind_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

// wcsncpy_s(dst, size, src, count) (the guest CRT's). (As in entity_avatar_pinata_crate_pending.h.)
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::xnet {

// XNetRandom(buffer, size) (sub_82938670): size random bytes. (As in player_pending.h.)
void XNetRandom(uint8_t* buffer, uint32_t size);

}  // namespace detip::native::xnet

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. (As in obj_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

// glTickerGetRetraceSecs() (sub_822279A0): the seconds of the last retrace. (As in obj_pending.h.)
float glTickerGetRetraceSecs();

// The models waiting to be dumped (Me_71.dumpList, 0x82C3BF68), a dsList_s of 8 byte blocks appMainInit makes.
// Written inline.
Ptr<ds::dsList_s>* glModelGetDumpList();

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (As in entity_avatar_pinata_slotmachine_pending.h.)
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// liveNetworkNonceAreEqual(a, b) (sub_82232528): whether two 8 byte nonces match.
int32_t liveNetworkNonceAreEqual(const uint8_t* a, const uint8_t* b);

// liveMainThreadSuperFunctionJobby(data) (sub_8222DA70): the live thread's work, which appMainInit makes debug hook 21.
void liveMainThreadSuperFunctionJobby(void* data);

}  // namespace detip::native::live

namespace detip::native::ui {

struct uiXuiSystem_s;  // the XUI system the ui draws its scenes with

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// The ui system instance's XUI system (MeUiSystemInst +0x28). (As in cursor_tool_bag_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();

// The ui system's signed in user (the word at 0x83DBD4C0 +44). Read inline. (As in support_pinata_world_pending.h.)
uint32_t uiSystemGetSignedInUser();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8). (As in
// cursor_tool_bag_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

}  // namespace detip::native::ui

namespace detip::native::pad {

// The pad hardware's rumble pause flag (Me_116.pause, the word at 0x82C4E638). Written inline. (As in
// scene_pinata_saving_pending.h.)
uint32_t& padHardwareRumblePause();

// padManagerIsActiveConnected(disconnectedPad, unit) (sub_82254858): whether every pad of the pad manager's unit is
// connected; the first one that is not into *disconnectedPad.
int32_t padManagerIsActiveConnected(void** disconnectedPad, uint32_t unit);

// The word at +8 of a pad manager unit (g_padManager_Me 0x83DBCC90 + 16 * unit + 8: 0x83DBCC98 and 0x83DBCCA8), which
// the XUI focus manager and the exit manager count up while they hold the pads; both set keep the game from halting.
// Read inline.
uint32_t padManagerGetHoldCount(uint32_t unit);

// The pad hardware's status (g_padHardwareXTL_Me, the word at 0x82C4AC54): nonzero once the signed in user's state is
// known. Read inline.
int32_t padHardwareGetStatus();

}  // namespace detip::native::pad

namespace detip::native::debug {

// debugHookCall(hook, data) (sub_82200870): the debug hook of the slot called with data when one is set (the debug
// hooks at 0x83D28CF0; retail sets none). The original inlines the call for some slots. (As in scene_main_pending.h.)
int32_t debugHookCall(uint32_t hook, void* data);

// The debug hooks (debugHook, 0x83D28CF0): a function per slot, called with one argument when set. Read and written
// inline.
using debugHookFunc = void (*)(void* data);
Fn<debugHookFunc>* debugHookGetHooks();

// debugHookProjectInit() (sub_824F0BF0).
void debugHookProjectInit();

// The filter meErrorHandler replaced (0x82C34FBC), which it calls on. Written inline.
platform::ExceptionFilter* debugGetPreviousExceptionFilter();

}  // namespace detip::native::debug

namespace detip::native::game {

// gameIdMasterInit() (sub_82221D58) and gameAssetRefRegisterNewAssetRef(aid) (sub_82221640): the id master set up, and
// an asset reference table loaded from the aid.
void gameIdMasterInit();
void gameAssetRefRegisterNewAssetRef(const char* aid);

}  // namespace detip::native::game

namespace detip::native::achievement {

// achievementMainTick() (sub_821A0000).
int32_t achievementMainTick();

}  // namespace detip::native::achievement

namespace detip::native::serialise {

// serialiseManagerTick() (sub_8227FE10) and serialiseManagerConstruct() (sub_8227E360).
void serialiseManagerTick();
void serialiseManagerConstruct();

// The serialise manager's stage (0x82C54BF8 + 12, Me_134.stage): 2 and on while a save is loaded. Read inline. (As in
// actor_pending.h.)
int32_t serialiseManagerGetStage();

// The serialise manager's first word (0x82C54BF8): nonzero while it runs a save or a load. Read inline.
int32_t serialiseManagerGetBusy();

}  // namespace detip::native::serialise

namespace detip::native::render {

// drawFramebufferTick() (sub_822040D0) and drawOffscreenInit() (sub_82204560).
void drawFramebufferTick();
void drawOffscreenInit();

// The draw flags held internally (the word at 0x83D28DBC); bit 8 while a scene transition is not idle. Read inline. (As
// in scene_misc_pending.h.)
uint32_t* drawGetFlagsInternalSet();

// The word after them (0x83D28DC0), which only appMainInit writes. Written inline.
uint32_t* drawGetFlagsInternalClear();

// The line drawing state (Me_56: the width at 0x82C37170, 2 by default, and the word after it, -1 by default). Written
// inline. (These four are native in game/draw/draw_common.cpp, declared in draw.h.)
float* drawGetLineWidth();
uint32_t* drawGetLineState();

}  // namespace detip::native::render

namespace detip::native::gpu {

struct D3DTexture;  // a texture of the GPU layer

// D3DDevice_CreateTexture(width, height, depth, levels, usage, format, pool, type) (D3DDevice_CreateTexture,
// 0x8265C168): a new texture. (As in fx_pending.h; native in game/render/render_resources.cpp.)
D3DTexture* D3DDevice_CreateTexture(uint32_t width, uint32_t height, uint32_t depth, uint32_t levels, uint32_t usage, uint32_t format, uint32_t pool, uint32_t type);

}  // namespace detip::native::gpu

namespace detip::native::post {

// postGetDownsampleSize(level, width, height) (sub_822049E8): the size of the post chain's downsample at level.
void postGetDownsampleSize(uint32_t level, uint32_t* width, uint32_t* height);

// The two luminance readback textures (g_luminanceReadbackTex, 0x82C3ADEC). Written inline. (Native in
// game/draw/draw_offscreen.cpp, declared in draw.h.)
Ptr<gpu::D3DTexture>* postGetLuminanceReadbackTextures();

}  // namespace detip::native::post

namespace detip::native::os {

// osStopwatchCalculateOverhead() (sub_82252408).
void osStopwatchCalculateOverhead();

}  // namespace detip::native::os

namespace detip::native::script {

struct scriptListEntry_s;  // a running script of an object's list (stage 1 game/script)

// An op handler of the script lists (the table at 0x82C4FD80): handler(entry, scene, 0, 0) answers 1 (the script
// ended), 2 (go on), 3 (not mine, pass it on) or 4 (wait).
using scriptOpHandlerFunc = uint32_t (*)(scriptListEntry_s* entry, app::appScene_s* scene, int32_t a, int32_t b);

// The op handlers (0x82C4FD80) and how many are registered (0x83DBD384). Read and written inline.
Fn<scriptOpHandlerFunc>* scriptListGetOpHandlers();
int32_t* scriptListGetOpHandlerCount();

}  // namespace detip::native::script

namespace detip::native::base {

// baseAssetInit() (sub_821F02C0) and meExecuteScriptOpcode(entry) (sub_821F0540: 1 for the end opcode, 2 for opcode 13,
// else 3).
void baseAssetInit();
uint32_t meExecuteScriptOpcode(script::scriptListEntry_s* entry);

}  // namespace detip::native::base

namespace detip::native::scenegraph {

struct scenegraphDrawStaticWorkspace_s;  // a bounded thread's draw state (scenegraph_types.h)

// The draw workspace of a bounded thread (Me_5[thread], 0x82BEBC78 + 2552 * thread). scenegraph.h gives only the calling
// thread's; appMainInit copies the first into the other five. Read and written inline.
scenegraphDrawStaticWorkspace_s* scenegraphDrawGetWorkspaceOfThread(uint32_t thread);

}  // namespace detip::native::scenegraph

namespace detip::native::xenontv {

// xenontvConsoleTick(console) (sub_822A8000), meXenontvConsoleSetMode(console, mode) (sub_822A8200: 1 log off, 2 log
// on) and xenontvConsoleSendToLog(console, level, format, ...) (sub_822A8180).
void xenontvConsoleTick(app::xenontvConsole_s* console);
void meXenontvConsoleSetMode(app::xenontvConsole_s* console, int32_t mode);
void xenontvConsoleSendToLog(app::xenontvConsole_s* console, uint32_t level, const char* format, ...);

}  // namespace detip::native::xenontv

namespace detip::native::video {

// videoMainAfterRender(present, a) (sub_8229B610): the frame presented.
void videoMainAfterRender(uint32_t present, uint32_t a);

}  // namespace detip::native::video

namespace detip::native::movie {

// meGetFileNameForMovieCopy(player, aid, fileName, size) (sub_8224CF78): the file of a movie's aid.
int32_t meGetFileNameForMovieCopy(moviePlayerWmv_s* unused, const char* movie, char* out);

// The XMV player of a movie player (+0x0C), null once it is gone. Read inline.
platform::XmvPlayer_s* moviePlayerWmvGetXmvPlayer(const moviePlayerWmv_s* player);

}  // namespace detip::native::movie

namespace detip::native::app {

// main_ReleaseNotOptBuild() (rex_main_ReleaseNotOptBuild_821C3D58): the game's main.
void main_ReleaseNotOptBuild();

// The demo build's flag (the word at 0x82C33D48 main sets; sceneMainInitGame and the screen saver read it). Read
// inline. (As in player_pending.h.)
int32_t appMainGetDemoMode();

// mePlayVideo(movie, data, size, pad) (sub_821C49B0): a movie in memory played to its end; the pad, when given, may skip
// it. Stage 1 game/app/app_boot has no decompiled version of it.
void mePlayVideo(appBootXenonMovie_s* movie, void* data, uint32_t size, void* pad);

}  // namespace detip::native::app
