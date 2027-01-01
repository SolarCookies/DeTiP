#pragma once

// entity_avatar_pinata_cursor, native: what the cursor avatar's files call that has no native version yet. Declared
// only, with the guest symbol each stands for; they get their definitions when their modules go native. Declarations
// other pending headers already have are repeated word for word; entity_avatar_pending.h is not included, since
// game/avatar/avatar_pending.h (which it brings in) clashes with the native support and scene headers the cursor uses.
//
// Fields the original reads or writes inline in structures of modules that are not native (the game/cursor module's
// cursors, markers and cookie cutters, a drawn model, the juice's set XZ callback, the renderer's clip plane) are
// declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types_pending.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorCookieCutter_s;  // the shape a garden cursor's ring follows (+1248 of a cursor)
struct cursorMain_s;          // the scene's cursors (+2280 of the pinata workspace)
struct cursorMarker_s;        // a cursor's marker (+224)

// cursorMainGetWorkspace(scene) (sub_821F6840): the scene's cursors (the original reads them inline, the scene's +18944,
// its +2280). (As in entity_avatar_pinata_crate_pending.h.) cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor
// of a session key. (As in entity_scenecontrol_misc_pending.h.)
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// cursorInstRunCallout(cursor, actor, callout, other) (sub_822C9ED0), and a cursor's session key (the byte at +172).
// (As in entity_avatar_pinata_spade_pending.h.)
void cursorInstRunCallout(cursorInst_s* cursor, avatar::avatarInst_s* actor, uint32_t callout, avatar::avatarInst_s* other);
uint8_t cursorInstGetSessionKey(const cursorInst_s* cursor);

// A cursor's marker (+224) and whether it is driven remotely (+1280, which also turns the ring with the avatar). Read
// inline. (As in entity_body_pincam_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);

// A cursor's player (+108, nonzero while the cursor is active). Read inline. (As in entity_scenecontrol_misc_pending.h.)
player::playerInst_s* cursorInstGetPlayer(const cursorInst_s* cursor);

// A cursor's shape (+1248), its busy word (+5020) and its size blend (+5516); a marker's mode (+968, 3 while it uses the
// cursor's interact radius). Read inline.
cursorCookieCutter_s* cursorInstGetShape(const cursorInst_s* cursor);
int32_t cursorInstGetBusy(const cursorInst_s* cursor);
float cursorInstGetSizeBlend(const cursorInst_s* cursor);
int32_t cursorMarkerGetMode(const cursorMarker_s* marker);

// cursorCookieCutterGetPointInShape(shape, turn, radius, centre, point, angle) (sub_822C34F0): the point of the shape at
// a turn (0 to 1) round a centre at a radius, and the angle there (the guest's r3, f1, f2 and r6 to r8; r4 and r5 are
// unread).
void cursorCookieCutterGetPointInShape(cursorCookieCutter_s* shape, float turn, float radius, const ml::mlVec* centre, ml::mlVec* point, float* angle);

// cursorProjectedTextureInit(cursor, texture, aid) (sub_822E4558): the cursor's projected texture made from an aid.
void cursorProjectedTextureInit(cursorInst_s* cursor, Ptr<cursorProjectedTexture_s>* texture, const uint8_t* aid);

// cursorSurfaceMonitorNotifyPosChange(monitor, pos, a) (sub_822E4730) and cursorSurfaceMonitorGetHeightAtPos(monitor,
// pos, height) (sub_822E5338): the ground's height under a point, also left in *height when given.
void cursorSurfaceMonitorNotifyPosChange(cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos, uint32_t a);
float cursorSurfaceMonitorGetHeightAtPos(cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos, float* height);

}  // namespace detip::native::cursor

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelDrawPYRScaleVec(model, pos, rot, scale, pass, view) (sub_82225140): a model drawn once at a place, in the pass,
// seen through the view. (Native in game/gl/gl_model.cpp, as gl_model.h.)
void glModelDrawPYRScaleVec(model::modelInst_s* model, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* scale, uint32_t pass, const scene::sceneObjDrawView_s* view);

// glModelSetAllVisible(model, mtx, a, view) (sub_82224E18): every part of the model shown, from the eye at view. (As in
// fx_pending.h.)
void glModelSetAllVisible(model::modelInst_s* model, const ml::mlMtx44* mtx, uint32_t a, const ml::mlVec* view);

// glModelMake(aid, a) (sub_822245A0) and glModelKill(model) (sub_82224F30). (As in avatar_pending.h.)
model::modelInst_s* glModelMake(const uint8_t* aid, uint32_t a);
void glModelKill(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::model {

// A drawn model's own colour set: its flag (+192), the colour (+196 and +580) and the byte at +577. Written inline.
void modelInstSetOwnColour(modelInst_s* model, uint32_t colour);

}  // namespace detip::native::model

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinataavatar {

// pinataavatarClassFuncInit(funcs) (sub_82511E18), _pinataavatarMessageHandler(avatar, msg) (sub_82513A08),
// pinataavatarInstTick(avatar) (sub_82516080) and pinataavatarInstDraw(avatar, params) (sub_825131B0). (As in
// entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatajuice {

// pinatajuiceGetPickedUp(juice) (sub_82519E50): what the juice's avatar has picked up. (As in
// entity_strategy_decl_animal.h, which defines it.)
avatar::avatarInst_s* pinatajuiceGetPickedUp(pinatajuiceInst_s* juice);

// How the avatar is put back on the ground (+436, which the native juice types as its onSetXZ with three words): set
// inline. (As in entity_avatar_pinata_sweet_pending.h.)
using pinatajuiceRePosFunc = void (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot);
void pinatajuiceSetRePos(pinatajuiceInst_s* juice, pinatajuiceRePosFunc rePos);

}  // namespace detip::native::pinatajuice

namespace detip::native::render {

// render_DisableUserClipPlanes(device) (sub_82208268): no user clip planes for the passes that follow. (As in
// scene_main_pending.h; the guest passes the draw's clip argument, which the native renderer does not take.)
void DisableUserClipPlanes();

// render_SetUserClipPlanes(view, proj, arg) (sub_822082C0): the user clip plane set for the passes that follow, from
// the view's matrices. The plane itself (g_userClipPlanes, 0x82C3AE00: x, y, z, d) and its enable word (+16). Written
// inline.
void SetUserClipPlanes(const ml::mlMtx44* view, const ml::mlMtx44* proj, uint32_t arg);
float* UserClipPlane();
uint32_t* UserClipPlaneEnabled();

}  // namespace detip::native::render

namespace detip::native::scene {

// A draw view's matrices (its view matrix at +0, the projection after it) and camera position (+14548). Read inline.
// (The position as in pinataactor_accessory_pending.h.)
const ml::mlMtx44* sceneObjDrawViewGetMatrices(const sceneObjDrawView_s* view);
const ml::mlVec* sceneObjDrawViewGetCameraPos(const sceneObjDrawView_s* view);

}  // namespace detip::native::scene
