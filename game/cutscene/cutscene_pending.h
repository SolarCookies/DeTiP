#pragma once

// cutscene, native: what the cutscene player calls or reads that has no native version yet, each with the guest symbol
// or address it stands for. (The cutscene asset is the native record db::dbCutscene_s the cutscene loader fills, read
// by its members.)

#include <cstdint>

#include "core/native_ptr.h"
#include "game/cutscene/cutscene_types.h"
#include "game/draw/draw_types.h"
#include "ml/ml_types.h"

namespace detip::native::db {

struct dbTexture_s;

}  // namespace detip::native::db

namespace detip::native::app {

// The frame's step in ticks (DeltaTick, 0x83D30254). Read inline. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::garden {

struct gardenMain_s;

// gardenMainGetGarden() (sub_824E10D8). (As in garden.h.)
gardenMain_s* gardenMainGetGarden();

}  // namespace detip::native::garden

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (As in video_main_ida.h.)
gpu::D3DDevice* renderGetDevice();

}  // namespace detip::native::render

namespace detip::native::draw {

drawDesaturation_s* drawGetDesaturation();

}  // namespace detip::native::draw

namespace detip::native::live {

struct liveSessionInst_s;

// The session of key 0 (g_liveSessions +20), its mode (+12, 2 while playing) and whether it is a multiplayer game
// (+492), and liveSessionInstIsMultiplayerGame(sessionKey) (sub_82239E88), as live.h declares the last one (live.h
// clashes with the pinata actor's pending types here). Read inline.
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetMode(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsMultiplayerGame(const liveSessionInst_s* session);
int32_t liveSessionInstIsMultiplayerGame(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::pad {

// The word after the rumble workspace (0x82C4E63C): while set, a cutscene of the game's own leaves the active pad's
// rumble alone. Read inline.
uint32_t padHardwareRumbleGetCutsceneExempt();

}  // namespace detip::native::pad

namespace detip::native::scene {

struct sceneObjDrawParams_s;

// sceneSfxOneShotHash(scene, token, position, direction, volume) (sub_8226CA28). (As in the bif plant's pending header.)
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* position, const ml::mlVec* direction, float volume);

}  // namespace detip::native::scene

namespace detip::native::ui {

// The ui system's signed in user (MeUiSystemInst +44), the pad whose rumble a cutscene holds. (As in ui_system.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui
