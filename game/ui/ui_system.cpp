// ui_system, native: the ui system (stage 1 game/ui/ui_system.cpp): the instance (MeUiSystemInst, 0x83DBD4C0) with
// the callbacks the pinata ui system fills in, game messages offered to the message hook and then passed on to every
// XUI scene, the default user's session key, the xui system's tick (its own step, the tick message, the pads'
// keystrokes, the animations and timers, and the handle lists whose work is done freed), its messages to the top scenes,
// and the draw (the cursor camera's capture, the draw hook, the xui system and the ortho avatars).

#include "game/ui/ui_system.h"

#include <cstring>

#include "core/native.h"
#include "core/profile.h"
#include "core/native_alloc.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats_ui.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_tool/cursor_tool_bag_types.h"
#include "game/cursor/cursor_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj_types.h"
#include "game/render/render_photo.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_system_pending.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_pinata.h"
#include "game/ui/ui_xui/ui_xui_pinata_types.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The game messages that clear the xui system's pending scene (+0x74) on their way to the scenes.
constexpr int32_t kMsgSceneClearPendingA = 163;
constexpr int32_t kMsgSceneClearPendingB = 167;

// The tick message's data: a marker word.
constexpr uint32_t kTickMarker = 0x0B0B0B0B;

// The bytes of a key message's data the original hands XuiMessageExtra. It writes 20 (the focus at +0x10 too).
constexpr uint32_t kKeyDataSize = 16;

// XINPUT_KEYSTROKE's flags (1 key down, 4 repeat), the pads only flag of XInputGetKeystroke, and the pads polled.
constexpr uint16_t kKeystrokeKeyDown = 1;
constexpr uint16_t kKeystrokeRepeat = 4;
constexpr uint32_t kKeystrokeFromPads = 1;
constexpr uint32_t kControllers = 4;

// The milliseconds in a second (0x82161168) and zero (0x8215C724), single precision as the original compares them.
constexpr float kMillisecondsPerSecond = 1000.0f;

// The xui system's scene being shown that keeps the tick message from the scenes (appScene_s.mode 1, playing).
constexpr int32_t kSceneModePlay = 1;

// The scene layers (handle lists by scene id) whose top scenes get XuiSystem_c::SendMessageToTopScenes's message, in
// the order the original sends it: the first, then the system's own scene, then the rest (stage 1 reads them at +500,
// then +564, +340, +432, +460, +468, +472, +476 and +496 of the handle manager).
constexpr uint32_t kLayersBeforeScene[] = {125};
constexpr uint32_t kLayersAfterScene[] = {141, 85, 108, 115, 117, 118, 119, 124};

// The cursor tool camera's state once the frame was captured into its texture.
constexpr int32_t kCameraCaptured = 4;

// The ortho avatars are drawn in passes 1 and 2, every part shown from the origin (mlVecConstOrigin, 0x820EB760).
constexpr uint32_t kOrthoPassFirst = 1;
constexpr uint32_t kOrthoPassSecond = 2;
constexpr ml::mlVec kVecOrigin = {0.0f, 0.0f, 0.0f};

// The callbacks that do nothing (nullsub_1, 0x8249E9D0).
void NullHook([[maybe_unused]] void* context) {}

// The handle of the top scene of a scene layer: the first node of its handle list, -1 when the layer has no list or
// the list is empty.
uint32_t TopSceneHandle(const uiXuiHandleList_s* layer) {
  const ds::dsList_s* nodes = layer->list;
  if (nodes == nullptr || nodes->listSize == 0) {
    return kNoHandle;
  }
  return reinterpret_cast<const uiXuiHandleNode_s*>(nodes->base.get())->handle;
}

// The message handed to the scene of `handle` and its children, through a handle node made for it (the handle, its
// object, not removed) as the original builds one in its frame.
void SendToScene(uiXuiSystem_s* self, uint32_t handle, uiXuiGameMessage_s* msg) {
  uiXuiHandleNode_s entry;
  entry.handle = handle;
  entry.removed = 0;
  entry.object = uiXuiHandleManagerGetObj(self->handleManager, handle);
  meSendMessageToSceneAndChildren(&entry, msg);
}

void SendToLayerTop(uiXuiSystem_s* self, uint32_t layer, uiXuiGameMessage_s* msg) {
  const uiXuiHandleList_s* list = self->handleManager->lists[layer];
  if (list == nullptr) {
    return;
  }
  const uint32_t handle = TopSceneHandle(list);
  if (static_cast<int32_t>(handle) != -1) {
    SendToScene(self, handle, msg);
  }
}

// One pad's keystroke passed to XUI: a key down goes to the system's button press, a key that is not a repeat travels
// down the focus stack as a key message, and every keystroke reaches XuiProcessInput.
void ProcessKeystroke(uiXuiSystem_s* self, const uiXuiKeystroke_s* keystroke, uint32_t active) {
  if ((keystroke->flags & kKeystrokeKeyDown) != 0) {
    self->vtable->onGameButtonPress(self, keystroke);
  }
  if (keystroke->virtualKey != 0 && (keystroke->flags & kKeystrokeRepeat) == 0) {
    const uiXuiHandle focus = uiXuiGetFocus(kXuiAnyUser);
    uiXuiGameMessage_s msg;
    uiXuiGameKey_s key;
    std::memset(&msg, 0, sizeof(msg));
    std::memset(&key, 0, sizeof(key));
    const bool down = (keystroke->flags & kKeystrokeKeyDown) != 0;
    uiXuiMessageInit(&msg.base, down ? kXuiGameKeyDown : kXuiGameKeyUp);
    uiXuiMessageExtra(&msg.base, &key, kKeyDataSize);
    msg.active = active;
    key.kind = kXuiGameKeyDown;
    key.key = keystroke->virtualKey;
    key.unknown_04 = keystroke->unicode;
    if (!down) {
      key.kind = kXuiGameKeyUp;
    }
    key.focus = focus;
    key.user = keystroke->userIndex;
    XuiFocusManager__PassMessageDownFocusStack(self->focusManager, kNoHandle, &msg, self->unknown_60);
  }
  uiXuiProcessInput(keystroke);
}

// A handle list whose work is done: it has no node list, or both its node list and its held back insertions are empty,
// or a walk is under way and every node is held back for removal.
bool HandleListIsDone(const uiXuiHandleList_s* handles) {
  const ds::dsList_s* nodes = handles->list;
  if (nodes == nullptr) {
    return true;
  }
  if (nodes->top == nodes->base && handles->safeInsertList->top == handles->safeInsertList->base) {
    return true;
  }
  return handles->iterating != 0 && nodes->listSize == handles->safeDeleteList->listSize;
}

}  // namespace

// The instance (MeUiSystemInst, 0x83DBD4C0), made cleared on first use.
uiSystemInst_s* uiSystemGetInst() {
  static uiSystemInst_s* const inst = NewArray<uiSystemInst_s>(1);
  return inst;
}

uiXuiSystem_s* uiSystemInstGetXuiSystem() {
  return uiSystemGetInst()->xuiSystem;
}

uint32_t uiSystemInstGetUserIndex() {
  return uiSystemGetInst()->user;
}

uint32_t* uiSystemInstGetHoldCount() {
  return &uiSystemGetInst()->holdCount;
}

int32_t* uiSystemInstGetPhotoTaken() {
  return &uiSystemGetInst()->capturePending;
}

// uiSystemMessageHandler(msg): the message offered to the message hook first; unless it took it, every scene of the
// xui system's handle manager gets it as a game message (163 and 167 clear the system's pending scene first). Answers
// the hook's answer when it took the message, else 0 (the original leaves what IterateAllAssets left in r3).
uint32_t uiSystemMessageHandler(void* msg) {
  uiSystemInst_s* inst = uiSystemGetInst();
  void* context = inst->hookContext;
  if (context != nullptr) {
    const uint32_t taken = inst->callbacks.messageHook(context, msg);
    if (taken != 0) {
      return taken;
    }
  }
  uiXuiSystem_s* root = inst->xuiSystem;
  if (root == nullptr) {
    return 0;
  }
  obj::objMsg_s* message = static_cast<obj::objMsg_s*>(msg);
  const int32_t type = static_cast<int32_t>(message->id);
  if (type == kMsgSceneClearPendingA || type == kMsgSceneClearPendingB) {
    root->unknown_74 = 0;
  }
  uiXuiGameMessage_s xuiMessage;
  std::memset(&xuiMessage, 0, sizeof(xuiMessage));
  uiXuiMessageInit(&xuiMessage.base, kXuiGameMessage);
  xuiMessage.gameMsg = message;
  XuiHandleManager_c__IterateAllAssets(root->handleManager, meSendMessageToSceneAndChildren, &xuiMessage);
  return 0;
}
DETIP_NATIVE(sub_8228E258, uiSystemMessageHandler);

// uiSystemGetDefaultUserSessionKey(sessionKey): the signed in user's key in the session the key picks, -1 when the
// user's slot of the live user group is empty.
uint32_t uiSystemGetDefaultUserSessionKey(uint32_t sessionKey) {
  const uint32_t user = uiSystemGetInst()->user;
  if (live::liveUserGroupIsUserSet(user) == 0) {
    return kNoHandle;
  }
  return live::liveUserGroupGetSessionKey(user, sessionKey);
}
DETIP_NATIVE(sub_8228E318, uiSystemGetDefaultUserSessionKey);

// uiSystemInit(): the callbacks set (the pinata ui system's init, kill, tick and message hook, two that do nothing and
// the xui system's maker), then the maker run with the hook context to make the xui system, which is set up.
void uiSystemInit() {
  uiSystemInst_s* inst = uiSystemGetInst();
  uiSystemCallbacks_s callbacks;
  std::memset(&callbacks, 0, sizeof(callbacks));
  callbacks.onInit = uiSystemPinata_meOnInit;
  callbacks.onKill = uiSystemPinata_meOnKill;
  callbacks.onTick = uiSystemPinata_meOnTick;
  callbacks.messageHook = uiSystemPinata_meOnMessage;
  callbacks.onSceneLoad = NullHook;
  callbacks.onSceneKill = NullHook;
  callbacks.makeRoot = uiXuiPinataInit;
  inst->callbacks = callbacks;
  const uiSystemMakeRootFunc makeRoot = inst->callbacks.makeRoot;
  if (makeRoot == nullptr) {
    return;
  }
  uiXuiSystem_s* root = inst->xuiSystem;
  makeRoot(inst->hookContext, &root);
  inst->xuiSystem = root;
  if (root != nullptr) {
    uiXuiSystemInit(root);
  }
}
DETIP_NATIVE(sub_8228DF70, uiSystemInit);

// XuiSystem_c::RunAnims(this, seconds): the XUI animations run on by the seconds in milliseconds (when there are any),
// and the frame's seconds kept.
void XuiSystem_c__RunAnims(uiXuiSystem_s* self, float seconds) {
  const float milliseconds = seconds * kMillisecondsPerSecond;
  if (!(milliseconds > 0.0f)) {
    return;
  }
  uiXuiAnimRun(milliseconds);
  self->frameSeconds = seconds;
}
DETIP_NATIVE(sub_82299290, XuiSystem_c__RunAnims);

// meUiSystemDrawOrthoAvatarPass(): every avatar of the ortho avatar list that has a model is drawn in the orthographic
// camera: every part of it shown, then drawn at its x and y with its rotation and its model scale times its scale, in
// passes 1 and 2.
void meUiSystemDrawOrthoAvatarPass() {
  const ds::dsList_s* list = uiSystemGetInst()->orthoAvatars;
  const Ptr<avatar::avatarInst_s>* end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list->top.get());
  for (const Ptr<avatar::avatarInst_s>* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list->base.get()); entry < end; ++entry) {
    model::modelInst_s* model = (*entry)->_model.draw;
    if (model == nullptr) {
      continue;
    }
    ml::mlVec pos;
    ml::mlRot_s pyr;
    avatar::avatarPosGet(*entry, &pos);
    avatar::avatarRotGetPYR(*entry, &pyr);
    const avatar::avatarInst_s* avatar = *entry;
    const ml::mlVec2 xy = {pos.x, pos.y};
    const float scale = avatar->_model.scale.x * avatar->scale.x;
    gl::glModelSetAllVisible(model, nullptr, 0, &kVecOrigin);
    gl::glModelDrawOrtho(model, &xy, &pyr, scale, kOrthoPassFirst);
    gl::glModelDrawOrtho(model, &xy, &pyr, scale, kOrthoPassSecond);
  }
}
DETIP_NATIVE(sub_8228E060, meUiSystemDrawOrthoAvatarPass);

// uiSystemDraw(unused, drawArg, callDrawHook): unless the ui system is held, a pending capture of the frame into the
// shown cursor's camera texture is resolved and the camera moved on to captured; then the draw hook (with
// callDrawHook), the xui system drawn and the ortho avatars drawn.
void uiSystemDraw([[maybe_unused]] uint32_t unused, uint32_t drawArg, uint32_t callDrawHook) {
  uiSystemInst_s* inst = uiSystemGetInst();
  if (inst->holdCount != 0) {
    return;
  }
  if (inst->capturePending != 0 && inst->xuiSystem != nullptr) {
    cursor::cursorInst_s* cursor = nullptr;
    app::appScene_s* scene = inst->xuiSystem->scene;
    // Retail tests the address of the pinata workspace's cursor block for null, never the workspace; natively a scene
    // without its workspace has no cursor.
    if (scene != nullptr && scene->game != nullptr) {
      cursor = scene->game->cursorTargets.cursorShown;
    }
    // Retail reads through a null cursor and tool (guest addresses 4040 and 100, zero); natively they give no texture.
    cursor::cursorToolCamera_s* camera = cursor != nullptr ? reinterpret_cast<cursor::cursorToolCamera_s*>(cursor->tool.get()) : nullptr;
    render::renderTexture_s* texture = camera != nullptr ? camera->captureTexture.get() : nullptr;
    if (texture != nullptr) {
      render::renderResolveFrameIntoTexture(texture);
      cursor::cursorToolCameraSetState(camera, kCameraCaptured);
    }
    inst->capturePending = 0;
  }
  if (callDrawHook != 0) {
    const uiSystemContextFunc hook = inst->callbacks.drawHook;
    if (hook != nullptr) {
      hook(inst->hookContext);
    }
  }
  uiXuiSystem_s* root = inst->xuiSystem;
  if (root != nullptr) {
    uiXuiVideoDrawFrames();
    XuiSystem_c__Draw(root, drawArg);
  }
  if (inst->orthoAvatars != nullptr) {
    meUiSystemDrawOrthoAvatarPass();
  }
}
DETIP_NATIVE(sub_8228E138, uiSystemDraw);

// XuiSystem_c::SendMessageToTopScenes(this, msg): the message sent to the top scene of the first layer, the system's
// own scene, then the top scenes of the other eight layers.
void XuiSystem_c__SendMessageToTopScenes(uiXuiSystem_s* self, uiXuiGameMessage_s* msg) {
  for (const uint32_t layer : kLayersBeforeScene) {
    SendToLayerTop(self, layer, msg);
  }
  const uint32_t scene = self->unknown_60;
  if (static_cast<int32_t>(scene) != -1) {
    SendToScene(self, scene, msg);
  }
  for (const uint32_t layer : kLayersAfterScene) {
    SendToLayerTop(self, layer, msg);
  }
}
DETIP_NATIVE(sub_82298F00, XuiSystem_c__SendMessageToTopScenes);

// uiSystemTick(this): the system's own tick, then a tick message to the scenes when the system takes every user's
// input (all of them, or the top scenes when it shows one scene), the pads' keystrokes passed to XUI (unless input is
// blocked, or still delayed: then the delay runs down while a scene is shown), the animations run by the frame's time
// (or the loading screen updated while the front buffer is held), the timers run, and the handle lists whose work is
// done freed. The xui system's +0x5C is the user whose input it takes, +0x60 the scene it shows, +0x68 input blocked,
// +0x6C the seconds input stays ignored, +0x70 the frame's seconds and +0x74 a scene pending.
void uiSystemTick(uiXuiSystem_s* self) {
  DETIP_ZONE("uiSystemTick");
  self->vtable->onTick(self);
  const app::appScene_s* scene = self->scene;
  uint32_t active = ((scene == nullptr || scene->mode != kSceneModePlay) && self->unknown_74 == 0) ? 1u : 0u;
  bool sentToAll = false;
  if (static_cast<int32_t>(self->unknown_5C) == -1) {
    uiXuiGameMessage_s msg;
    uint32_t marker = 0;
    std::memset(&msg, 0, sizeof(msg));
    uiXuiMessageInit(&msg.base, kXuiGameTick);
    uiXuiMessageExtra(&msg.base, &marker, sizeof(marker));
    msg.active = active;
    marker = kTickMarker;
    if (static_cast<int32_t>(self->unknown_60) == -1) {
      XuiHandleManager_c__IterateAllAssets(self->handleManager, meSendMessageToSceneAndChildren, &msg);
      sentToAll = true;
    } else {
      XuiSystem_c__SendMessageToTopScenes(self, &msg);
    }
  }
  if (!sentToAll) {
    active = 1;
  }

  if (self->unknown_68 == 0) {
    if (self->unknown_6C > 0.0f) {
      if (self->scene != nullptr) {
        self->unknown_6C -= app::appGetDeltaTick();
      }
    } else {
      for (uint32_t user = 0; user < kControllers; ++user) {
        if (static_cast<int32_t>(self->unknown_60) != -1 && user != uiSystemGetInst()->user) {
          continue;
        }
        uiXuiKeystroke_s keystroke;
        if (platform::input::GetKeystroke(user, kKeystrokeFromPads, &keystroke) != 0) {
          continue;
        }
        ProcessKeystroke(self, &keystroke, active);
      }
    }
  }

  if (*render::renderGetFrontBufferUsers() > 0) {
    video::videoMainUpdateUILoadingScreen();
  } else {
    const float seconds = app::appGetDeltaTick();
    const float milliseconds = seconds * kMillisecondsPerSecond;
    if (milliseconds > 0.0f) {
      uiXuiAnimRun(milliseconds);
      self->frameSeconds = seconds;
    }
  }
  uiXuiTimersRun();

  for (Ptr<uiXuiHandleList_s>& slot : self->handleManager->lists) {
    uiXuiHandleList_s* handles = slot;
    if (handles == nullptr || !HandleListIsDone(handles)) {
      continue;
    }
    uiXuiSystemHandleList_c__Destroy(handles);
    gl::glMemFree(handles);
    slot = nullptr;
  }
  cheats::cheatsUiTick();  // native only: the popups No Pip Popups and Ignore Alerts end (game/cheats)
}
DETIP_NATIVE(sub_82298BD0, uiSystemTick);

}  // namespace detip::native::ui
