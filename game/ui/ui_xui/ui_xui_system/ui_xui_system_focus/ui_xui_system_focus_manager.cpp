// ui_xui_system_focus_manager, native: the xui focus stack: which scene has the focus, the modal count that holds the
// pads, and the scene timer pause (with its screen blur, rumble, sound effect and one shot pauses) a focused scene can
// ask for. The stack holds handle manager ids (a scene id in the top half).

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/ds/ds_list.h"
#include "game/fx/fx.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_managers_pending.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_tables.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;
constexpr uint32_t kSceneButtonMenu = 125;        // XuiScene_Pinata_Ingame_ButtonMenu: told every message passed down
constexpr uint32_t kPadUnitGame = 0;              // the pad manager unit a modal scene holds
constexpr uint32_t kCanDoPauseCount = 108;        // the can do set's counts a paused scene timer raises
constexpr uint32_t kCanDoHoldCount = 244;
constexpr float kTimeStopped = 0.0f;              // 0x8215C724
constexpr float kTimeRunning = 1.0f;              // 0x8215C734
constexpr float kBlurTime = 0.3f;                 // 0x8210AA10: the blur's fade in and hold
constexpr float kBlurStrength = 1.0f;             // 0x8215C734

// The handle manager of the focus manager's xui system.
uiXuiHandleManager_s* HandleManager(const uiXuiFocusManager_s* self) {
  return self->xuiSystem->handleManager;
}

// Whether the scene of a handle manager id is modal (the descriptor of its scene id, the top half).
bool IsModal(uint32_t handle) {
  return uiXuiSceneDescGet(handle >> 16)->modal != 0;
}

// The entry on top of the focus stack.
uint32_t* TopEntry(ds::dsList_s* stack) {
  return reinterpret_cast<uint32_t*>(stack->top - stack->blockSize);
}

// The screen blur of a paused scene timer (the focus manager's field is typed after the shared header's forward
// declaration; the effect is the fx module's).
fx::effectScreenBlur* Blur(const uiXuiFocusManager_s* self) {
  return reinterpret_cast<fx::effectScreenBlur*>(static_cast<uiXuiScreenBlur_s*>(self->blurEffect));
}

// Whether the scene's time keeps running while the scene timer is paused: the box has joined the current group's
// session.
bool SessionKeepsTime() {
  const live::liveSessionInst_s* session = live::liveSessionsGetCurrentGroup();
  return session != nullptr && live::liveSessionInstGetWord492(session) != 0;
}

}  // namespace

// XuiFocusManager::CanGetFocus(this, handle): 1 when the handle is on top of the focus stack, else whether its object
// is a descendant of the top's object; 0 with an empty stack.
uint32_t XuiFocusManager__CanGetFocus(uiXuiFocusManager_s* self, uint32_t handle) {
  ds::dsList_s* stack = self->focusStack;
  if (stack->top == stack->base) {
    return 0;
  }
  const uint32_t topHandle = *TopEntry(stack);
  if (topHandle == handle) {
    return 1;
  }
  const uiXuiHandle topObject = uiXuiHandleManagerGetObj(HandleManager(self), topHandle);
  const uiXuiHandle object = uiXuiHandleManagerGetObj(HandleManager(self), handle);
  // XuiElementIsDescendantEx takes the ancestor first.
  return static_cast<uint32_t>(uiXuiElementIsDescendant(object, topObject));
}
DETIP_NATIVE(sub_82297020, XuiFocusManager__CanGetFocus);

// XuiFocusManager::PassMessageDownFocusStack(this, user, msg, stopHandle): the message broadcast to the objects of the
// stack from the top down (first set for the top only), each but the empty (-1) entries; with a stop handle, only to it
// and to the button menu's scenes. Returns the message's result.
uint32_t XuiFocusManager__PassMessageDownFocusStack(uiXuiFocusManager_s* self, [[maybe_unused]] uint32_t user, uiXuiGameMessage_s* msg, uint32_t stopHandle) {
  msg->first = 1;
  for (int32_t index = static_cast<int32_t>(self->focusStack->listSize - 1u); index >= 0; --index) {
    ds::dsList_s* stack = self->focusStack;
    const uint32_t handle = *reinterpret_cast<const uint32_t*>(stack->base + static_cast<uint32_t>(stack->blockSize) * static_cast<uint32_t>(index));
    const bool skip = static_cast<int32_t>(stopHandle) != -1 && stopHandle != handle && (handle >> 16) != kSceneButtonMenu;
    if (static_cast<int32_t>(handle) != -1 && !skip) {
      // The inlined XuiHandleManager_c::GetObj.
      uiXuiHandleList_s* list = HandleManager(self)->lists[handle >> 16];
      uiXuiHandle object = 0;
      if (list != nullptr) {
        const uiXuiHandleNode_s* node = uiXuiSystemHandleList_c__meGetNode(list, handle);
        if (node != nullptr) {
          object = node->object;
        }
      }
      uiXuiBroadcastMessage(object, &msg->base);
    }
    msg->first = 0;
  }
  return msg->result;
}
DETIP_NATIVE(sub_822970C0, XuiFocusManager__PassMessageDownFocusStack);

// XuiFocusManager::_MeFixFocus(this): the scene on top of the stack given the xui focus for its user and the focus
// change callback told; the last focus handle becomes the top's (-1 with an empty stack).
void XuiFocusManager___MeFixFocus(uiXuiFocusManager_s* self) {
  ds::dsList_s* stack = self->focusStack;
  uint32_t focus = kNoHandle;
  if (stack->top != stack->base) {
    const uint32_t* top = TopEntry(stack);
    const uiXuiScene_s* scene = uiXuiSystemGetInstance(HandleManager(self), *top);
    // Stage 1 reads a missing scene's handle and user at guest address 0 (zeros); natively they are 0 directly.
    const uiXuiHandle element = scene != nullptr ? scene->handle : 0;
    const uint32_t sceneUser = scene != nullptr ? scene->user : 0;
    uiXuiElementSetFocus(element, sceneUser);
    if (self->focusChangeCallback) {
      self->focusChangeCallback(self->lastFocusHandle, *top, self->focusChangeContext);
    }
    focus = *top;
  }
  self->lastFocusHandle = focus;
}
DETIP_NATIVE(sub_82297198, XuiFocusManager___MeFixFocus);

// XuiFocusManager::GiveFocusTo(this, handle): the handle pushed on the stack; a modal scene's first hold takes the
// pads, a scene that pauses the timer pauses it (the first one) and is marked; then the focus fixed.
void XuiFocusManager__GiveFocusTo(uiXuiFocusManager_s* self, uint32_t handle) {
  auto* slot = static_cast<uint32_t*>(ds::dsListInsert(&self->focusStack));
  *slot = handle;
  if (IsModal(handle)) {
    const uint32_t numModal = self->numModal + 1;
    const int32_t modalMode = static_cast<int32_t>(self->modalMode);
    self->numModal = numModal;
    if (modalMode == 0 && numModal == 1) {
      uint32_t& holds = pad::padManagerHolds(kPadUnitGame);
      ++holds;
      self->modalMode = 1;
    }
  }
  uiXuiScene_s* scene = uiXuiSystemGetInstance(HandleManager(self), handle);
  // Stage 1 reads and writes a missing scene's fields at guest addresses 360 and 364; natively a missing scene pauses
  // nothing.
  if (scene != nullptr && scene->pauseSceneTimer != 0) {
    const uint32_t count = self->numPauseSceneTimer + 1;
    const int32_t paused = static_cast<int32_t>(self->pausedSceneTimer);
    self->numPauseSceneTimer = count;
    if (paused == 0 && count == 1) {
      XuiFocusManager___MePauseSceneTimer(self);
    }
    scene->pausedTimer = 1;
  }
  XuiFocusManager___MeFixFocus(self);
}
DETIP_NATIVE(sub_82297238, XuiFocusManager__GiveFocusTo);

// XuiFocusManager::_MeRemoveHandle(this, handle): the handle's last entry (from the top down) taken off the stack; a
// modal scene's last hold gives the pads back, the last scene pausing the timer resumes it; the focus fixed when the
// entry was the top or the stack is empty.
void XuiFocusManager___MeRemoveHandle(uiXuiFocusManager_s* self, uint32_t handle) {
  ds::dsList_s* stack = self->focusStack;
  if (stack->top == stack->base) {
    XuiFocusManager___MeFixFocus(self);
    return;
  }
  uint32_t index = stack->listSize;
  const uint32_t blockSize = stack->blockSize;
  uint8_t* first = stack->base;
  bool wasTop = true;
  uint32_t* entry = nullptr;
  for (;;) {
    --index;
    entry = reinterpret_cast<uint32_t*>(first + blockSize * index);
    if (handle == *entry) {
      break;
    }
    wasTop = false;
    if (index == 0) {
      return;
    }
  }
  ds::dsListRemoveBlock(stack, entry);
  if (IsModal(handle)) {
    const uint32_t numModal = self->numModal - 1;
    const int32_t modalMode = static_cast<int32_t>(self->modalMode);
    self->numModal = numModal;
    if (modalMode != 0 && numModal == 0) {
      uint32_t& holds = pad::padManagerHolds(kPadUnitGame);
      --holds;
      self->modalMode = 0;
    }
  }
  uiXuiScene_s* scene = uiXuiSystemGetInstance(HandleManager(self), handle);
  // As in GiveFocusTo: natively a missing scene resumes nothing.
  if (scene != nullptr && scene->pausedTimer != 0) {
    const uint32_t count = self->numPauseSceneTimer - 1;
    const int32_t paused = static_cast<int32_t>(self->pausedSceneTimer);
    self->numPauseSceneTimer = count;
    if (paused != 0 && count == 0) {
      XuiFocusManager___MeUnPauseSceneTimer(self);
    }
    scene->pausedTimer = 0;
  }
  if (wasTop) {
    XuiFocusManager___MeFixFocus(self);
  }
}
DETIP_NATIVE(sub_82297318, XuiFocusManager___MeRemoveHandle);

// XuiFocusManager::_MePauseSceneTimer(this): with a scene, its time stopped (unless the session keeps it running), the
// pause counts of the current can do set counted up, the screen blurred, the rumble, the top garden scene's sound
// effects and one shots paused.
void XuiFocusManager___MePauseSceneTimer(uiXuiFocusManager_s* self) {
  app::appScene_s* scene = self->xuiSystem->scene;
  if (scene == nullptr) {
    return;
  }
  if (!SessionKeepsTime()) {
    scene->timer.scale = kTimeStopped;
  }
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    int32_t* pauses = uiGameCanDoGetCount(set, kCanDoPauseCount);
    *pauses = static_cast<int32_t>(static_cast<uint32_t>(*pauses) + 1u);
    int32_t* holds = uiGameCanDoGetCount(set, kCanDoHoldCount);
    *holds = static_cast<int32_t>(static_cast<uint32_t>(*holds) + 1u);
  }
  XuiFocusManager___MeSetScreenBlurred(self, 1);
  self->pausedSceneTimer = 1;
  pad::padHardwareRumblePause() = 1;
  scene::sceneSfxPause(&garden::gardenMainGetTopMostGardenScene()->sfx, 1);
  // The inlined sceneSfxOneShotPause.
  scene::sceneSfxOneShotPause(&garden::gardenMainGetTopMostGardenScene()->sfxOneShot, 1);
}
DETIP_NATIVE(sub_82297448, XuiFocusManager___MePauseSceneTimer);

// XuiFocusManager::_MeUnPauseSceneTimer(this): the pause counts of the current can do set counted down (not below 0);
// with a scene, its time running again (unless the session kept it running), the blur let go (the inlined
// _MeSetScreenBlurred(0)), the rumble, the top garden scene's sound effects and one shots resumed.
void XuiFocusManager___MeUnPauseSceneTimer(uiXuiFocusManager_s* self) {
  self->pausedSceneTimer = 0;
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    int32_t* pauses = uiGameCanDoGetCount(set, kCanDoPauseCount);
    if (*pauses > 0) {
      --*pauses;
    }
    int32_t* holds = uiGameCanDoGetCount(set, kCanDoHoldCount);
    if (*holds > 0) {
      --*holds;
    }
  }
  app::appScene_s* scene = self->xuiSystem->scene;
  if (scene == nullptr) {
    self->blurEffect = nullptr;
    return;
  }
  if (!SessionKeepsTime()) {
    scene->timer.scale = kTimeRunning;
  }
  // Stage 1 writes to guest address 76 when there is no blur; natively nothing.
  fx::effectScreenBlur* blur = Blur(self);
  if (blur != nullptr) {
    blur->holdForever = 0;
  }
  self->blurEffect = nullptr;
  pad::padHardwareRumblePause() = 0;
  scene::sceneSfxPause(&garden::gardenMainGetTopMostGardenScene()->sfx, 0);
  // The inlined sceneSfxOneShotPause.
  scene::sceneSfxOneShotPause(&garden::gardenMainGetTopMostGardenScene()->sfxOneShot, 0);
}
DETIP_NATIVE(sub_82297560, XuiFocusManager___MeUnPauseSceneTimer);

// XuiFocusManager::_MeSetScreenBlurred(this, blurred): blurred, a new screen blur over the xui system's scene (faded in
// over 0.3 seconds, held 0.3, its time moved by hand and held for ever, at full strength); else the blur told to end
// (no longer held) and let go.
void XuiFocusManager___MeSetScreenBlurred(uiXuiFocusManager_s* self, uint32_t blurred) {
  if (blurred == 0) {
    // Stage 1 writes to guest address 76 when there is no blur; natively nothing.
    fx::effectScreenBlur* blur = Blur(self);
    if (blur != nullptr) {
      blur->holdForever = 0;
    }
    self->blurEffect = nullptr;
    return;
  }
  auto* block = static_cast<fx::effectScreenBlur*>(Allocate(sizeof(fx::effectScreenBlur)));
  if (block == nullptr) {
    self->blurEffect = nullptr;
    return;
  }
  fx::effectScreenBlur* blur = fx::effectScreenBlur__effectScreenBlur(block, self->xuiSystem->scene, kBlurTime, kBlurTime, 1, 1, kBlurStrength);
  self->blurEffect = reinterpret_cast<uiXuiScreenBlur_s*>(blur);
}
DETIP_NATIVE(sub_82297690, XuiFocusManager___MeSetScreenBlurred);

}  // namespace detip::native::ui
