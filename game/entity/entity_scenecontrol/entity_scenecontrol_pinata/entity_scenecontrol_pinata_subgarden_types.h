#pragma once

// entity_scenecontrol_pinata_subgarden, native: the pinata sub garden scene controller's instance (216 bytes on the
// guest, as its getSize gives it). Its parameters are the scene controller's own. Names are proposed from what the
// stage 1 code does with each field.

#include <cstddef>
#include <cstdint>

#include "game/scene/scene_control_types.h"

namespace detip::native::astar {

struct aStarNodeList_s;  // a list of A* nodes and its graph (game/astar)

}  // namespace detip::native::astar

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataSubGardenInst_s: the cursor's footprint in the A* data, how far the sub garden's cursors
// are set up, and the main garden's couch cursor kept to restore it on leaving.
struct entitySceneControlPinataSubGardenInst_s {
  scene::sceneControlObjInst_s base;
  int32_t aStarNode;                       // +0xA0 the A* node the cursor last stood on
  Ptr<astar::aStarNodeList_s> aStarList;   // +0xA4 the cursor's footprint (a dsList2 of node words and the graph)
  uint32_t aStarRegistered;                // +0xA8 the footprint is registered
  uint32_t setUpCursor;                    // +0xAC the sub garden's cursor is still to set up
  uint32_t mainCursorTaken;                // +0xB0 the main garden's couch cursor was dealt with
  uint32_t cursorReady;                    // +0xB4 the sub garden's couch cursor is set up
  uint32_t cursorSetUp;                    // +0xB8 the tick stops setting the cursors up once set
  uint32_t keptKind;                       // +0xBC the kept couch cursor: its create kind
  uint32_t keptPart;                       // +0xC0 its create part
  uint32_t keptKey;                        // +0xC4 its key
  int32_t keptUser;                        // +0xC8 its user, sign extended
  uint8_t keptBox;                         // +0xCC its box byte (the cursor's +172)
  uint8_t unknown_CD[3];
  uint32_t keptTurbo;                      // +0xD0 its turbo mode
  uint32_t kept;                           // +0xD4 a couch cursor was kept
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataSubGardenInst_s) == 216 && offsetof(entitySceneControlPinataSubGardenInst_s, cursorSetUp) == 0xB8 && offsetof(entitySceneControlPinataSubGardenInst_s, keptBox) == 0xCC && offsetof(entitySceneControlPinataSubGardenInst_s, kept) == 0xD4);
#endif

}  // namespace detip::native::entity::scenecontrol
