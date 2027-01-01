#pragma once

// ui_xui_ingame_remotecamera, native: what the remote camera scenes call or read inline that has no native version or
// accessor yet. Declared only, with the guest symbol or address each stands for; copies of other pending headers'
// declarations say where they come from.

#include <cstdint>

#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::cam {
struct camVirt_s;
}  // namespace detip::native::cam

namespace detip::native::cutscene {
struct cutsceneStackNode_s;
struct cutsceneMainWorkspace_s;
}  // namespace detip::native::cutscene

namespace detip::native::gl {
struct glModelTexOverride_s;
}  // namespace detip::native::gl

namespace detip::native::model {
struct modelInst_s;
}  // namespace detip::native::model

namespace detip::native::stats {
struct statsCommon_s;
}  // namespace detip::native::stats

namespace detip::native::app {

// A scene's cutscenes (+3144 of the scene). Read inline. (As in entity_scenecontrol_pinata_mate_pending.h.)
cutscene::cutsceneMainWorkspace_s* appSceneGetCutscenes(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::cutscene {

// cutsceneInstCreate(ws, aid, flags, scale, virt, avatar, useCamera) (sub_821F6988), cutsceneInstFree(cutInst, ws)
// (sub_821F6CC8) and cutsceneInstTick(cutscene, camera, step) (sub_821F7130; nonzero once it ends). (As in
// entity_scenecontrol_pinata_mate_pending.h.)
cutsceneStackNode_s* cutsceneInstCreate(cutsceneMainWorkspace_s* ws, const uint8_t* aid, uint32_t flags, float scale, cam::camVirt_s* virt, avatar::avatarInst_s* avatar, int32_t useCamera);
void cutsceneInstFree(cutsceneStackNode_s* cutInst, cutsceneMainWorkspace_s* ws);
uint32_t cutsceneInstTick(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt, float delta);

// cutsceneInstDraw(cutscene, a) (sub_821F7330). (As in entity_scenecontrol_pinata_competition_pending.h.)
void cutsceneInstDraw(cutsceneStackNode_s* cutInst, int32_t cam);

// A cutscene's actors (+68 the count, +72 the actors, 120 bytes each with the avatar first). Read inline. (As in
// entity_scenecontrol_pinata_mate_pending.h.)
int32_t cutsceneInstGetActorCount(const cutsceneStackNode_s* cutInst);
avatar::avatarInst_s* cutsceneInstGetActor(const cutsceneStackNode_s* cutInst, int32_t index);

// A cutscene's useLastTime word (+0xB8: the camera follows the previous local time), written inline.
void cutsceneInstSetUseLastTime(cutsceneStackNode_s* cutInst, uint32_t use);

// The scene a scene's cutscene workspace belongs to (cutsceneMainWorkspace_s.scene, +0). Read inline.
app::appScene_s* cutsceneWorkspaceGetScene(const cutsceneMainWorkspace_s* ws);

}  // namespace detip::native::cutscene

namespace detip::native::game {

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string a label stands for, copied to aidText (128
// bytes). (As in ui_xui_ingame_border_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game

namespace detip::native::gl {

// The model asset id a drawn model was made from (glModel_s +0). Read inline. (As in avatar_pending.h.)
const uint8_t* glModelGetAid(const model::modelInst_s* model);


}  // namespace detip::native::gl

namespace detip::native::libcmt {

// The guest CRT's strncpy_s(dst, size, src, count) (sub_82ADE340) and wcsncpy_s(dst, size, src, count) (sub_82ADE758),
// as in app_pending.h, and wcscoll(a, b) (sub_82AE0770), as in ui_xui_ingame_journal_pages_pending.h.
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
int32_t wcscoll(const char16_t* a, const char16_t* b);

}  // namespace detip::native::libcmt

namespace detip::native::render {

// The render globals (0x83A560A8): the front buffer's users (+228, above 0 while nothing may show over the game), and
// the two words the first user clears (+232 and +236). Read and written inline. (As in
// ui_xui_ingame_border_pending.h.)
int32_t* renderGetFrontBufferUsers();
uint32_t* renderGetFrontBufferWord232();
uint32_t* renderGetFrontBufferWord236();

}  // namespace detip::native::render

namespace detip::native::support {


}  // namespace detip::native::support
