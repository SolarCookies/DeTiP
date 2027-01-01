// pad_access, native: the pad infos', the hardware's and the managers' fields as the game's modules read them inline,
// each module under the names its pending header declares. They are not stage 1 functions, so none is marked. Each is
// defined over the pad module's own layout (pad_types.h) with exactly the signature the callers use.
//
// Two names tell less than the truth and are kept as the modules wrote them: "pressed" is the page's held word (+8, the
// buttons down this frame and the last) in padInfoGetCurrentFramePressed, and its pressed word (+0) in
// padInfoGetCurrentFrameButtonsPressed and padInfoGetCurrentPagePressed.

#include "core/native.h"
#include "game/ds/ds_list.h"
#include "game/pad/pad.h"

namespace detip::native::pad {

// A frame of a pad's history as two modules lay it out: from the word before the page, so every field is 4 bytes on.
struct padFrame_s;
struct padInputState_s;

namespace {

const padHistoryPage_s* PageOf(const padInfo_s* pad) {
  return &pad->history.history[pad->history.currentPage];
}

padHistoryPage_s* PageOf(padInfo_s* pad) {
  return CurrentPage(&pad->history);
}

template <typename Frame>
const Frame* FrameOf(const padHistory_s* history) {
  return reinterpret_cast<const Frame*>(reinterpret_cast<const uint8_t*>(history) + sizeof(padHistoryPage_s) * static_cast<size_t>(history->currentPage));
}

// The info on top of a manager's stack, null for an empty one.
padInfo_s* TopOf(uint32_t manager) {
  const padManager_s& stack = padManagerGetWorkspace()[manager];
  if (stack.size == 0) {
    return nullptr;
  }
  return (reinterpret_cast<const padManagerUnit_s*>(stack.list->top.get()) - 1)->pad;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// A pad info: its link, its kind, its port and the functions of its kind
// ---------------------------------------------------------------------------------------------------------------------

ds::dsLinkedListNode_s* padInfoGetNode(padInfo_s* pad) {
  return &pad->listNode;
}

padInfo_s* padInfoGetNext(const padInfo_s* pad) {
  return reinterpret_cast<padInfo_s*>(pad->listNode.nextPtr.get());
}

int32_t padInfoGetKind(const padInfo_s* pad) {
  return static_cast<int32_t>(pad->type);
}

uint32_t padInfoGetFlags(const padInfo_s* pad) {
  return pad->history.properties;
}

uint32_t padInfoGetUser(padInfo_s* pad) {
  const padInfoGetFunc getPlayer = pad->getPlayer;
  return getPlayer(pad);
}

int32_t padInfoGetPadIndex(padInfo_s* pad) {
  return static_cast<int32_t>(padInfoGetUser(pad));
}

void padInfoSetUser(padInfo_s* pad, uint32_t user) {
  const padInfoSetFunc setPlayer = pad->setPlayer;
  setPlayer(pad, user);
}

void padInfoSetPlayer(padInfo_s* pad, uint32_t user) {
  padInfoSetUser(pad, user);
}

void padInfoSetPort(padInfo_s* pad, uint32_t port) {
  padInfoSetUser(pad, port);
}

void padInfoSetPadIndex(padInfo_s* pad, int32_t index) {
  padInfoSetUser(pad, static_cast<uint32_t>(index));
}

// The reset of its kind (+252).
void padInfoClear(padInfo_s* pad) {
  const padInfoFunc reset = pad->reset;
  reset(pad);
}

void padInfoCallTick(padInfo_s* pad) {
  padInfoClear(pad);
}

// ---------------------------------------------------------------------------------------------------------------------
// A pad info's current page
// ---------------------------------------------------------------------------------------------------------------------

uint32_t padInfoGetCurrentFrameButtonsPressed(const padInfo_s* pad) {
  return PageOf(pad)->pressed;
}

uint32_t padInfoGetCurrentPagePressed(const padInfo_s* pad) {
  return PageOf(pad)->pressed;
}

uint32_t padInfoGetButtons(const padInfo_s* pad) {
  return PageOf(pad)->pressed;
}

uint32_t padInfoGetCurrentFramePressed(const padInfo_s* pad) {
  return PageOf(pad)->held;
}

uint32_t padInfoGetCurrentFrameButtonsDown(const padInfo_s* pad) {
  return PageOf(pad)->buttons;
}

uint32_t padInfoGetCurrentFrameButtons(padInfo_s* pad) {
  return PageOf(pad)->buttons;
}

uint32_t padInfoGetCurrentFrameButtons(const padInfo_s* pad) {
  return PageOf(pad)->buttons;
}

// The main and the sub stick, four floats.
float* padInfoGetCurrentFrameSticks(padInfo_s* pad) {
  return &PageOf(pad)->sticks[0].x;
}

float* padInfoGetCurrentFrameTriggers(padInfo_s* pad) {
  return PageOf(pad)->analogues;
}

float padInfoGetCurrentPageSubStickX(const padInfo_s* pad) {
  return PageOf(pad)->sticks[1].x;
}

float padInfoGetThrottleStick(const padInfo_s* pad) {
  return PageOf(pad)->sticks[0].x;
}

float padInfoGetLaneStick(const padInfo_s* pad) {
  return PageOf(pad)->sticks[0].y;
}

const padFrame_s* padInfoGetCurrentFrame(const padInfo_s* pad) {
  return FrameOf<padFrame_s>(&pad->history);
}

// ---------------------------------------------------------------------------------------------------------------------
// The hardware (0x82C4AC54) and its rumble (0x82C4E5A0)
// ---------------------------------------------------------------------------------------------------------------------

const padFrame_s* padPortGetCurrentFrame(int32_t port) {
  return FrameOf<padFrame_s>(&padHardwareGetWorkspace()->pads[port]->history);
}

int32_t padHardwareGetStatus() {
  return static_cast<int32_t>(padHardwareGetWorkspace()->status);
}

uint32_t padGetConnected() {
  return padHardwareGetWorkspace()->status;
}

uint32_t padGetBit(uint32_t pad) {
  return padGetFlag(pad);
}

uint32_t& padHardwareRumblePause() {
  return padHardwareRumbleGetWorkspace()->pause;
}

uint32_t& padHardwareRumbleCameraHeld() {
  return padHardwareRumbleGetWorkspace()->pause;
}

uint32_t* padHardwareGetRumblePaused() {
  return &padHardwareRumbleGetWorkspace()->pause;
}

ml::mlVec* padHardwareRumbleGetControllerPos(uint32_t controller) {
  return &padHardwareRumbleGetWorkspace()->controllers[controller].wp;
}

ml::mlVec* padGetRacePosition(uint32_t port) {
  return padHardwareRumbleGetControllerPos(port);
}

uint32_t* padHardwareRumbleGetControllerUsers(uint32_t controller) {
  return &padHardwareRumbleGetWorkspace()->controllers[controller].active;
}

// The bass and the treble power.
float* padHardwareRumbleGetControllerPower(uint32_t controller) {
  return &padHardwareRumbleGetWorkspace()->controllers[controller].powerBass;
}

// The word after the rumble workspace (0x82C4E63C), which nothing in the retail build sets.
uint32_t padHardwareRumbleGetLocked() {
  return 0;
}

uint32_t padHardwareRumbleGetCutsceneExempt() {
  return padHardwareRumbleGetLocked();
}

// ---------------------------------------------------------------------------------------------------------------------
// The pad managers (0x83DBCC90, one of 16 bytes a padManagerPad_e)
// ---------------------------------------------------------------------------------------------------------------------

padInfo_s* padManagerGetTopPad(uint32_t manager) {
  return TopOf(manager);
}

const padInputState_s* padManagerGetLatestState(uint32_t pad) {
  const padInfo_s* const top = TopOf(pad);
  return top != nullptr ? FrameOf<padInputState_s>(&top->history) : nullptr;
}

uint32_t& padManagerHolds(uint32_t unit) {
  return padManagerGetWorkspace()[unit].lock;
}

uint32_t padManagerGetHoldCount(uint32_t unit) {
  return padManagerGetWorkspace()[unit].lock;
}

uint32_t* padManagerGetPushCount() {
  return &padManagerGetWorkspace()[1].lock;
}

int32_t* padManagerGetLockPushes() {
  return reinterpret_cast<int32_t*>(&padManagerGetWorkspace()[1].lock);
}

uint32_t* padManagerGetEndOfScene(uint32_t unit) {
  return &padManagerGetWorkspace()[unit].endOfScene;
}

}  // namespace detip::native::pad
