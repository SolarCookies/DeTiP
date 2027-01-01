// cursor_controls, native: the cursor's controls (cursorControls_s): its pad set up and released, the control scheme
// read from the scheme's asset, the six inputs it reads from the pad each tick and the delta an input gives (stage 1
// game/cursor/cursor_controls.cpp; the cookie cutter's tick the game compiled into that file is not converted here).

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <cstring>
#include <iterator>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera_pending.h"
#include "game/cursor/cursor_controls.h"
#include "game/cursor/cursor_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_spline.h"

namespace detip::native::cursor {

namespace {

namespace fpu = ml::fpu;

// The virtual pad kinds the controls make: a remote cursor's and a local one's (added to the scene's pads).
constexpr uint32_t kPadKindRemote = 2;
constexpr uint32_t kPadKindMultiplayer = 3;

// The names a local cursor's pad is added to the scene under.
constexpr const char* kCouchCursorName = "Couch Cursor";  // 0x8212B4D0
constexpr const char* kLocalCursorName = "Local Cursor";  // 0x8212B4E0

// The control scheme's asset per type: advanced, basic, and the couch versions of both.
constexpr const char* kSchemeAssets[] = {
    "controls_advanced",        // 0x8212B3F4
    "controls_basic",           // 0x8212B3E4
    "controls_advanced_couch",  // 0x8212B408
    "controls_basic_couch",     // 0x8212B420
};

// The two inputs a stick drives, which go through the cursor's response curve.
constexpr uint32_t kStickInputs = 2;

// The scene's pads as the controls reach them: the cursor block's pad fields (its +64 on) laid out as a multiplayer
// workspace. The original adds 64 to the block's address even without a scene (handing on guest address 64); here a
// cursor without a scene hands on null.
scene::sceneMultiplayerWorkspace_s* MultiplayerPads(const cursorInst_s* cursor) {
  cursorMain_s* cursors = util::SceneCursors(cursor->base.scene);
  return cursors != nullptr ? reinterpret_cast<scene::sceneMultiplayerWorkspace_s*>(&cursors->padActive) : nullptr;
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(cursorMain_s, padActive) == 64 && offsetof(cursorMain_s, padPushed) - offsetof(cursorMain_s, padActive) == offsetof(scene::sceneMultiplayerWorkspace_s, pushed));
static_assert(offsetof(cursorMain_s, pad) - offsetof(cursorMain_s, padActive) == offsetof(scene::sceneMultiplayerWorkspace_s, pads));
#endif

// Every input's value cleared.
void ClearInputs(cursorControls_s* controls) {
  for (cursorControlInput_s& input : controls->inputs) {
    input.value = 0.0f;
  }
}

// A button pair as an axis: 1 for the second held, -1 for the first, 0 for both or none.
float ButtonAxis(uint32_t buttons, uint32_t negative, uint32_t positive) {
  const float first = (buttons & negative) != 0 ? 1.0f : 0.0f;
  const float second = (buttons & positive) != 0 ? 1.0f : 0.0f;
  return second + -first;
}

// A scheme's inputs copied over the controls' own (the original copies only when the two differ).
void CopyScheme(cursorControls_s* controls, const cursorControlsSchemeRecord_s* scheme) {
  if (static_cast<const void*>(controls->inputs) != static_cast<const void*>(scheme)) {
    std::copy(std::begin(scheme->inputs), std::end(scheme->inputs), controls->inputs);
  }
}

// The look inversion of the player's options (its profile's +16, the pitch inverted when it is 0, and +20, the yaw's).
void ApplyLookInversion(cursorControls_s* controls, const player::profileInst_s* options) {
  controls->inputs[kCursorInputPitch].inverted = options->unknown_10 == 0 ? 1u : 0u;
  controls->inputs[kCursorInputYaw].inverted = options->unknown_14;
}

}  // namespace

// cursorControlsInit(holder, cursor, type): the controls made for the cursor: a local cursor gets a multiplayer pad on
// its controller (the ui system's user for a cursor that is not remote, else the couch pad of its parameters), added
// to the scene's pads and counted for the rumble; a remote one a remote pad. Then the control scheme set, every input's
// scale 1 and input on.
void cursorControlsInit(Ptr<cursorControls_s>* holder, cursorInst_s* cursor, uint32_t type) {
  auto* controls = static_cast<cursorControls_s*>(gl::glMemAlloc(sizeof(cursorControls_s)));
  *holder = controls;
  gl::glMemClear1(controls, 0, sizeof(cursorControls_s));
  (*holder)->cursor = cursor;
  if (util::IsLocal(cursor)) {
    pad::padInfoInit(&(*holder)->pad, kPadKindMultiplayer, 0);
    uint32_t controller = static_cast<uint32_t>(static_cast<int32_t>(cursor->params.user));
    if (cursor->couch == 0) {
      controller = ui::uiSystemInstGetUserIndex();
    }
    pad::padInfoSetUser((*holder)->pad, controller);
    cursorInst_s* owner = (*holder)->cursor;
    scene::sceneMultiplayerWorkspace_s* pads = MultiplayerPads(owner);
    pad::padInfo_s* added = (*holder)->pad;
    if (owner->padPushed == 0) {
      owner->padPushed = 1;
    }
    const char* name = owner->couch != 0 ? kCouchCursorName : kLocalCursorName;
    scene::sceneMultiplayerAddPad(pads, added, name);
    const uint32_t index = pad::padInfoGetUser((*holder)->pad);
    if (pad::padHardwareRumbleGetLocked() == 0) {
      uint32_t* users = pad::padHardwareRumbleGetControllerUsers(index);
      ++*users;
    }
  } else {
    pad::padInfoInit(&(*holder)->pad, kPadKindRemote, 0);
  }
  cursorControlsSetType(*holder, type);
  for (cursorControlInput_s& input : (*holder)->inputs) {
    input.scale = 1.0f;
  }
  (*holder)->active = 1;
  (*holder)->frozen = 0;
}
DETIP_NATIVE(sub_822C2860, cursorControlsInit);

// cursorControlsKill(holder): a local cursor's pad uncounted for the rumble (its motors stopped once nobody uses the
// controller) and taken out of the scene's pads; the pad released and the controls freed.
void cursorControlsKill(Ptr<cursorControls_s>* holder) {
  cursorControls_s* controls = *holder;
  pad::padInfo_s* pad = nullptr;
  if (util::IsLocal(controls->cursor)) {
    const uint32_t index = pad::padInfoGetUser(controls->pad);
    if (pad::padHardwareRumbleGetLocked() == 0) {
      uint32_t* users = pad::padHardwareRumbleGetControllerUsers(index);
      const uint32_t left = *users - 1;
      *users = left;
      if (left == 0) {
        float* power = pad::padHardwareRumbleGetControllerPower(index);
        power[0] = 0.0f;
        power[1] = 0.0f;
      }
    }
    cursorControls_s* current = *holder;
    cursorInst_s* cursor = current->cursor;
    scene::sceneMultiplayerWorkspace_s* pads = MultiplayerPads(cursor);
    pad::padInfo_s* removed = current->pad;
    if (cursor->padPushed != 0) {
      cursor->padPushed = 0;
    }
    scene::sceneMultiplayerRemovePad(pads, removed);
    pad = (*holder)->pad;
  } else {
    pad = controls->pad;
  }
  pad::padInfoRelease(pad);
  gl::glMemFree(*holder);
  *holder = nullptr;
}
DETIP_NATIVE(sub_822C2A08, cursorControlsKill);

// cursorControlsSetType(controls, type): the control scheme set (the advanced one while the tutorial holds the game
// frozen) and its inputs copied from the scheme's asset, onto the partner cursor's controls too; for a local cursor
// the look inversion taken from its player's options, on both.
void cursorControlsSetType(cursorControls_s* controls, uint32_t type) {
  cursorInst_s* partner = cursorInstGetPartnerCursor(controls->cursor);
  if (ui::uiTutorialGetFrozen() != 0 && ui::uiTutorialGetReleased() == 0) {
    controls->type = kCursorControlsAdvanced;
  } else {
    controls->type = type;
  }
  // An unknown scheme opens the cleared aid, as the original does.
  uint8_t aid[asset::kAidSize] = {};
  if (controls->type < std::size(kSchemeAssets)) {
    game::gameAssetRefGetAid(kSchemeAssets[controls->type], aid);
  }
  const auto* scheme = static_cast<const cursorControlsSchemeRecord_s*>(asset::assetManOpen_821D1CD0(aid));
  CopyScheme(controls, scheme);
  if (partner != nullptr && partner->controls != nullptr) {
    partner->controls->type = controls->type;
    CopyScheme(partner->controls, scheme);
  }
  asset::assetManCloseData(scheme);
  const cursorInst_s* cursor = controls->cursor;
  if (!util::IsLocal(cursor)) {
    return;
  }
  const player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
  if (player == nullptr) {
    return;
  }
  const player::profileInst_s* options = player->profile;
  ApplyLookInversion(controls, options);
  if (partner == nullptr || partner->controls == nullptr) {
    return;
  }
  ApplyLookInversion(partner->controls, options);
}
DETIP_NATIVE(sub_822C2B20, cursorControlsSetType);

// cursorControlsReadInput(input, state): one pad input's value: a stick axis, the triggers, a button (0 or 1) or a
// pair of buttons as an axis; 0 for an input it does not know.
float cursorControlsReadInput(uint32_t input, const cursorControlsPadState_s* state) {
  switch (input) {
    case 1:
      return state->triggers;
    case 2:
      return state->leftX;
    case 3:
      return state->leftY;
    case 4:
      return (state->pressed & 0x40u) != 0 ? 1.0f : 0.0f;
    case 5:
      return state->rightX;
    case 6:
      return state->rightY;
    case 7:
      return (state->pressed & 0x80u) != 0 ? 1.0f : 0.0f;
    case 8:
      return ButtonAxis(state->held, 0x4u, 0x8u);
    case 9:
      return ButtonAxis(state->held, 0x1u, 0x2u);
    case 10:
      return ButtonAxis(state->held, 0x1000u, 0x2000u);
    case 11:
      return ButtonAxis(state->held, 0x4000u, 0x8000u);
    case 12:
      return ButtonAxis(state->held, 0x100u, 0x200u);
    case 13:
      return ButtonAxis(state->held, 0x8000u, 0x1000u);
    case 14:
      return ButtonAxis(state->held, 0x4000u, 0x2000u);
    case 15:
      return ButtonAxis(state->pressed, 0x1000u, 0x2000u);
    case 16:
      return ButtonAxis(state->pressed, 0x4000u, 0x8000u);
    case 17:
      return ButtonAxis(state->pressed, 0x100u, 0x200u);
    default:
      return 0.0f;
  }
}
DETIP_NATIVE(sub_822C2D10, cursorControlsReadInput);

// cursorControlsTick(controls): each input read from the pad's current frame (negated when inverted). While input is
// held off for a few ticks, or the pad of a local or couch cursor is not active, the controls read nothing.
void cursorControlsTick(cursorControls_s* controls) {
  pad::padInfo_s* pad = controls->pad;
  const uint32_t frozen = controls->frozen;
  if (frozen != 0) {
    controls->active = 0;
    controls->frozen = frozen - 1;
    ClearInputs(controls);
    return;
  }
  const cursorInst_s* cursor = controls->cursor;
  if (util::IsLocal(cursor) || cursor->couch != 0) {
    const int32_t active = pad::padManagerIsActive(pad);
    controls->active = active;
    if (active == 0) {
      ClearInputs(controls);
      return;
    }
  } else {
    controls->active = 1;
  }
  const float* sticks = pad::padInfoGetCurrentFrameSticks(pad);
  const float* triggers = pad::padInfoGetCurrentFrameTriggers(pad);
  cursorControlsPadState_s state{};
  state.triggers = triggers[1] - triggers[0];
  state.held = pad::padInfoGetCurrentFramePressed(pad);
  state.pressed = pad::padInfoGetCurrentFrameButtonsPressed(pad);
  state.leftX = sticks[0];
  state.leftY = sticks[1];
  state.rightX = sticks[2];
  state.rightY = sticks[3];
  for (cursorControlInput_s& input : controls->inputs) {
    if (input.kind == 0) {
      input.value = 0.0f;
      continue;
    }
    const float value = cursorControlsReadInput(input.kind, &state);
    input.value = value;
    if (input.inverted != 0) {
      input.value = -value;
    }
  }
}
DETIP_NATIVE(sub_822C2FA8, cursorControlsTick);

// cursorControlsGetDeltaValue(controls, input, value, scale): the delta an input gives: the value times its sensitivity
// and the scale, the two stick inputs (0 and 1) through the first of the cursor's response curves at the value's size
// (kept within 0 to 1); a remote cursor's delta times the input's scale too.
float cursorControlsGetDeltaValue(cursorControls_s* controls, uint32_t input, float value, float scale) {
  float response = 1.0f;
  if (input < kStickInputs) {
    const float curve = ml::mlSplineCatmullRom(kCursorCurveKeys, std::fabs(value), controls->cursor->params.stickCurves[0], 0);
    response = std::min(std::max(0.0f, curve), 1.0f);
  }
  const cursorControlInput_s& entry = controls->inputs[input];
  const float delta = entry.sensitivity * response * scale * value;
  if (util::IsLocal(controls->cursor)) {
    return delta;
  }
  return entry.scale * delta;
}
DETIP_NATIVE(sub_822C3168, cursorControlsGetDeltaValue);

}  // namespace detip::native::cursor
