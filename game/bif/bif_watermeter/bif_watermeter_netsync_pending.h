#pragma once

// bif_watermeter net sync, native: what the watering messages call that has no native version yet. Declared only.

#include <cstdint>

namespace detip::native::cursor {

struct cursorMain_s;   // the scene's cursors
struct cursorInst_s;   // a cursor

}  // namespace detip::native::cursor

namespace detip::native::scene {

struct sceneMainPinataWorkspace_s;  // the pinata game's workspace (appScene_s +0x4A00)

// The pinata workspace's cursors (+2280). (As in entity_scenecontrol_misc_pending.h.)
cursor::cursorMain_s* scenePinataGetCursorMain(sceneMainPinataWorkspace_s* pinata);

}  // namespace detip::native::scene
