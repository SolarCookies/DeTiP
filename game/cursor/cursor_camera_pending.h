#pragma once

// cursor camera, controls and surface monitor, native: what cursor_camera.cpp, cursor_controls.cpp and
// cursor_surfacemonitor.cpp call that has no native version yet. Declared only, with the guest symbol each stands for;
// they get their definitions when their modules go native. Signatures repeat the ones other pending headers already
// have.
//
// Fields the original reads or writes inline in structures that are not native yet (the virtual pad and its current
// frame, the pad hardware's rumble workspace, the tutorial's words, the ui system's user) are declared as accessors
// with the offset or address they stand for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::pad {

// padInfoInit(slot, kind, flags) (sub_82254150): a virtual pad made into slot. padInfoRelease(pad) (sub_82254400).
// (As in actor_pending.h.)
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);
void padInfoRelease(padInfo_s* pad);

// padManagerIsActive(pad) (sub_822547F8). (As in entity_scenecontrol_pinata_slotmachine_pending.h.)
int32_t padManagerIsActive(padInfo_s* pad);

// The pad's user slot (its function at +264): the pad given to a user. (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.) The user a pad's class reports (its function at +260 called with
// the pad). Called inline. (As in support_pinata_world_pending.h.)
void padInfoSetUser(padInfo_s* pad, uint32_t user);
uint32_t padInfoGetUser(padInfo_s* pad);

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its two sticks (four
// floats from its +20) and its two triggers (two floats from its +36, the left then the right). Read inline. (As in
// actor_pending.h.)
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);
float* padInfoGetCurrentFrameTriggers(padInfo_s* pad);

// The pad's current frame's buttons pressed (its +4, padHistoryPage_s.pressed; as in
// entity_mind_pinata_basic_pending.h) and the word at its +12 (padHistoryPage_s.held; entity_scenecontrol_misc_pending.h
// names it the buttons pressed this frame). Read inline.
uint32_t padInfoGetCurrentFrameButtonsPressed(const padInfo_s* pad);
uint32_t padInfoGetCurrentFramePressed(const padInfo_s* pad);

// The pad hardware's rumble workspace (padHardwareRumbleWorkspace_s at 0x82C4E5A0): a controller's count of users
// (+20 + 36 * controller, its meController_s.active), its two motor powers (+32 and +36 + 36 * controller, powerBass
// and powerTreble), and the word after the workspace (+156) that, set, leaves the counts alone. Read and written
// inline.
uint32_t* padHardwareRumbleGetControllerUsers(uint32_t controller);
float* padHardwareRumbleGetControllerPower(uint32_t controller);
uint32_t padHardwareRumbleGetLocked();

}  // namespace detip::native::pad

namespace detip::native::ui {

// Whether the tutorial is frozen (the guest word at 0x83DC25EC) and released (0x83DC25F0). (As in
// entity_body_pinata_pending.h.)
uint32_t uiTutorialGetFrozen();
uint32_t uiTutorialGetReleased();

// The index of the ui system's signed in user (MeUiSystemInst +0x2C, 0x83DBD4EC), the default pad of a local cursor.
// Read inline. (As in entity_scenecontrol_misc_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in cursor_cookiecutter_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::scene {

// The scene's diggable surface avatar (the word at +1644 points 2400 bytes into it; null when the word is 0). Read
// inline. (As in cursor_cookiecutter_pending.h.)
avatar::avatarInst_s* sceneMainGetDiggableSurfaceAvatar(const app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in cursor_cookiecutter_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::traps {

// trapsManagerIsTrapHere(sceneId, pos) (sub_825AC020): the height a trap at pos raises what stands on it, 0 for none.
// (As in diggablesurface_pending.h.)
float trapsManagerIsTrapHere(int32_t sceneId, const ml::mlVec* pos);

}  // namespace detip::native::traps
