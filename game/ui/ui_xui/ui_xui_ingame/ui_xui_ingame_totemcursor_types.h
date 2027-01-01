#pragma once

// ui_xui_ingame_totemcursor, native: the structures of the totem cursor scene and the vision scene the link placed
// after it (stage 1 ui_xui_ingame_totemcursor.cpp; the vision scene's init, destroy and tick are in stage 1
// ui_xui_ingame.cpp and IDA). Fields keep the guest's order; the sizes are asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::ui {

// TotemCursor (scene 137, 500 bytes on the guest): the garden's totem pieces stepped through with the camera locked on
// the selected one, a marker following it on screen. The scene's owner (+12) is the cursor that opened it.
struct uiTotemCursor_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle upButton;                     // +0x1D8 "upButton"
  uiXuiHandle downButton;                   // +0x1DC "downButton"
  uiXuiHandle pieceName;                    // +0x1E0 "pieceName"
  uint32_t index;                           // +0x1E4 the selected piece
  Ptr<avatar::avatarInst_s> selected;       // +0x1E8 its avatar
  int32_t snap;                             // +0x1EC the marker is placed at once on the next draw
  int32_t hasPiece;                         // +0x1F0 the piece's name and actions are shown
};

// The rectangle the vision scene draws into (a D3DRECT: its left, top, right and bottom).
struct uiVisionRect_s {
  int32_t left;
  int32_t top;
  int32_t right;
  int32_t bottom;
};

// Vision (scene 12, 520 bytes on the guest): the vision camera's feed drawn off screen into a texture the scene shows
// through a brush, and its three status lights.
struct uiVision_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle camera;                       // +0x1D8 "cam", the element the feed fills
  uiXuiHandle lightRed;                     // +0x1DC "lightred"
  uiXuiHandle lightAmber;                   // +0x1E0 "lightamber"
  uiXuiHandle lightGreen;                   // +0x1E4 "lightgreen"
  render::TextureId texture;                // +0x1E8 the render target texture
  uiVisionRect_s rect;                      // +0x1EC the target's rectangle
  int32_t width;                            // +0x1FC the element's size, rounded up to 8
  int32_t height;                           // +0x200
  uiXuiHandle brush;                        // +0x204 the texture brush the scene draws with
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiTotemCursor_s) == 500 && offsetof(uiTotemCursor_s, selected) == 488 && offsetof(uiTotemCursor_s, hasPiece) == 496);
static_assert(sizeof(uiVision_s) == 520 && offsetof(uiVision_s, texture) == 488 && offsetof(uiVision_s, rect) == 492 && offsetof(uiVision_s, brush) == 516);
#endif

}  // namespace detip::native::ui
