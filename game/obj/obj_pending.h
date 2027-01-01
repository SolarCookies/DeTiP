#pragma once

// obj, native: what the native obj code calls that has no native version yet. Declared only, with the guest symbol
// each stands for; they get their definitions when their modules go native.
//
// A few are not guest functions but fields the original reads inline from structures that have no native layout yet
// (the scene, the app's scene units, the live sessions, the gameId workspace, the ticker, the avatar fields a save
// section keeps). They are declared as accessors, with the guest address or offset the original reads, and are replaced
// by plain field reads once those structures are native. Declarations other pending headers already have are repeated
// here word for word, so this module does not pull in theirs (several of them declare obj functions of their own).

#include <cstdint>

#include "game/anim/anim_pending.h"  // asset::assetManOpen_821D1CD0, asset::meFindUnitByData, asset::assetManCloseUnitX
#include "game/asset/asset.h"
#include "game/obj/obj_types.h"

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;  // a pinata's juice (game/pinatajuice)

}  // namespace detip::native::pinatajuice

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. objNetSyncTick inlines it (the
// word at 0x83D27BD0, the scene at its +4).
appScene_s* appSceneGetActiveScene();

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// scene type at +16. Read inline.
inline constexpr uint32_t kAppSceneUnits = 5;
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The scene's type, sceneMainWorkspace_s +132 (9 while it shuts down). Read inline.
uint32_t appSceneGetType(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;  // an avatar, an object of class 2 (its objInst_s first)

// avatarInst_s fields a save section reads inline: the tag at +132 and the type at +136 (0 or 2 while the resident
// flag counts). (Also in diggablesurface_pending.h.)
int32_t avatarInstGetTag(const avatarInst_s* avatar);
uint32_t avatarInstGetType(const avatarInst_s* avatar);

// The avatar's maturity (+144), model scale (+592), and the model aid (the first 8 bytes of the block whose address is
// at +596, null for none). Read inline.
uint32_t avatarInstGetIsMature(const avatarInst_s* avatar);
float avatarInstGetModelScale(const avatarInst_s* avatar);
const uint8_t* avatarInstGetModelAid(const avatarInst_s* avatar);

// The avatar's resident flag: the byte at +1120 of the block whose address is at +2416, null when it has none. Read
// inline.
const uint8_t* avatarInstGetResidentFlag(const avatarInst_s* avatar);

// The avatar's juice (+120), the pinatajuiceInst_s a pinata avatar keeps at its +2420. Read inline. (Also in
// requirements_pending.h.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);

}  // namespace detip::native::avatar

namespace detip::native::game {

struct gameIdStorage_s;  // the ids of one box and save slot

// gameIdInst_Serialise(stream, inst) (sub_822223B0): the instance's id as a "gameId" structure; reading sets the
// instance up again with the storage.
int32_t gameIdInst_Serialise(serialise::serialiseStream_s* stream, obj::gameIdInst_s* inst);

// gameIdSetup(inst, params, owner) (sub_82221E68): the object's id made from its id parameters and linked into the
// storage of its box and save slot.
void gameIdSetup(obj::gameIdInst_s* inst, const obj::gameIdParams_s* params, obj::objInst_s* owner);

// gameIdWorkspaceStorageRemove(storage, idInst) (sub_82222AA8, name proposed): the id unlinked from the storage.
void gameIdWorkspaceStorageRemove(gameIdStorage_s* storage, obj::gameIdInst_s* idInst);

// The gameId workspace (gameIdWorkspace_s at 0x83D28F20, 13140 bytes a save slot): this box's storage of a save slot
// at +20 + save * 13140, and a remote box's at +2648 + (save * 5 + key) * 2628. The original computes them inline.
gameIdStorage_s* gameIdWorkspaceGetLocalStorage(uint32_t save);
gameIdStorage_s* gameIdWorkspaceGetRemoteStorage(uint32_t save, int32_t key);

}  // namespace detip::native::game

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match.
int32_t glStringCompare(const char* a, const char* b);

// glTickerGetRetraceSecs() (sub_822279A0): the seconds of the last retrace.
float glTickerGetRetraceSecs();

// glTickerWorkspace_s.secs (the float at 0x83D30254): the frame's length in seconds. Read inline.
float glTickerGetSecs();

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// the guest CRT's own.
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

// liveSessionsGetCurrentGroup(): the session of the current group (101), the word at g_liveSessions + 28 (0x82C4A4D8),
// null for none. Read inline.
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A session's state at +12 (2, 3 and 4 are the started states), its local user (the save slot it plays) at +4 and its
// second member count at +456, which the net sync code takes as ready. Read inline.
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
uint32_t liveSessionInstGetLocalUser(const liveSessionInst_s* session);
uint32_t liveSessionInstGetReady(const liveSessionInst_s* session);

// liveSessionObjSyncRequestSync(obj, how) (sub_8223A840): the object queued for a net sync message of kind how.
int32_t liveSessionObjSyncRequestSync(obj::objInst_s* inst, uint32_t how);

// liveUserGroupIsDefaultUserInSession(a) (sub_8223EAC8): nonzero when the default user has a session key.
int32_t liveUserGroupIsDefaultUserInSession(uint32_t a);

// liveHresultConvertToLocal(hr) (sub_8222D548): a live HRESULT as the game's own, 0x80149901 when it knows none.
uint32_t liveHresultConvertToLocal(uint32_t hr);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user,
// else key unchanged. It reads the Xbox Live sessions' users, so it waits for the live module.
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::support {

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0).
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// supportSceneIsThisTheFrontEndGardenScene(scene) (sub_8228D030).
int32_t supportSceneIsThisTheFrontEndGardenScene(const app::appScene_s* scene);

}  // namespace detip::native::support

namespace detip::native::xenontv {

// xenontvTaskHandleTick(hr) (sub_822A8750): an HRESULT as the xenontv module maps it, 0x80149901 when it knows none.
uint32_t xenontvTaskHandleTick(uint32_t hr);

}  // namespace detip::native::xenontv
