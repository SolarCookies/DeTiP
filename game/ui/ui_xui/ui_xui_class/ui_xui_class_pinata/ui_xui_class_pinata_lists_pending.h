#pragma once

// ui_xui_class_pinata_lists, native: what the pinata list classes and the html text call that has no native version
// yet, or whose native version sits behind a header that clashes with this group's. Declared only, with the guest
// symbol each stands for; a declaration repeated from another header says so. Fields the original reads inline out of
// structures of modules that are not native are declared as accessors, with the offset each stands for.
//
// The UI service itself is in game/ui/ui_xui/ui_xui_pending.h; the calls of it this group needs that it does not have
// yet are at the end, under the same convention (XuiFoo becomes ui::uiXuiFoo with the same arguments).

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::obj {

struct gameIdComplete_s;

}  // namespace detip::native::obj

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::requirements {

struct reqAnimal_Structure_s;

}  // namespace detip::native::requirements

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::libcmt {

// The guest CRT's string functions. (As in the other pending headers.)
// wcsncpy_s(dst, size, src, count) (sub_82ADE758), wcsncat_s(dst, size, src, count) (sub_82AE05D8), wcscoll(a, b)
// (sub_82AE0770), sprintf_s(buffer, size, format, ...) (sub_82ADE598) and strstr(haystack, needle) (sub_82ADEBD8).
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
int32_t wcsncat_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
int32_t wcscoll(const char16_t* a, const char16_t* b);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);
const char* strstr(const char* haystack, const char* needle);

// wcschr(text, character) (sub_82AE13C0): the first place of the character in the wide string, null when it has none.
char16_t* wcschr(char16_t* text, char16_t character);

}  // namespace detip::native::libcmt

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (As in
// gl_string_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8) and gameAssetRefGetAidString(label, aidText) (sub_822214B0): the asset
// id, or its text, of a game asset reference. (As in asset_pending.h and audio_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

// gameIdFindOwner(id, a, b) (sub_82221FE8): the object of a complete game id. (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameGlobalIdAreEqual(a, b) (sub_822217A8): whether two 16 byte global ids are one. (As in player_pending.h.)
int32_t gameGlobalIdAreEqual(const uint8_t* a, const uint8_t* b);

}  // namespace detip::native::game

namespace detip::native::pinataobj {

// pinataobjGetLocNameOfStats(stats) (sub_82523B88): the localised name of a species. (As in
// ui_xui_ingame_avatar_pending.h.)
const char16_t* pinataobjGetLocNameOfStats(const stats::statsCommon_s* stats);

}  // namespace detip::native::pinataobj

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8): a player's stat asked for. (As in
// ui_xui_pinata_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataAnimalGetBaseTag(tag) (sub_8255A4E8, native in support_pinata_animal_evolve.cpp; support_pinata_animal.h
// declares it but brings in the fx and entity headers): the species a variant's tag belongs to.
int32_t supportPinataAnimalGetBaseTag(int32_t tag);

}  // namespace detip::native::support

namespace detip::native::garden {

// The requirement data of a garden's requirement set (the word at +19412 + set * 4 of the garden, the run of entries
// it points at).
const requirements::reqAnimal_Structure_s* gardenMainGetRequirementSet(const gardenMain_s* garden, uint32_t set);

}  // namespace detip::native::garden

namespace detip::native::traps {

// The traps manager's list (the dsList2_s at +96 of 0x83D1DFB0, of traps_manager_types.h's trapData_s).
ds::dsList2_s* trapsManagerGetTraps();

}  // namespace detip::native::traps

namespace detip::native::platform::online {

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16, as in
// ui_xui_pinata_pending.h) and its xuid (+64; entity_avatar_pinata_crate_pending.h declares it in namespace live).
// Read inline.
uint32_t liveUserGroupGetMember(uint32_t user);
uint64_t liveUserGroupGetUserXuid(uint32_t user);

}  // namespace detip::native::platform::online

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with

// The hyper list's message map (sub_825B6F28, native in ui_xui_ingame_journal_storymenu.cpp; ui_xui_ingame_journal.h
// declares it) and the one the requirements, accessories and award lists share
// (Ingame_Journal_LeaderboardMenu_List::DispatchMessageMap, sub_825BF250, as in ui_xui_ingame_journal_pages_pending.h).
// Both answer an item count for all items with the list's item count and hand everything else to XuiClassList_c's.
int32_t XuiClassPinataHyperList_c__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
int32_t Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap(void* self, uiXuiMessage_s* msg);

// uiSystemPinataPlayShortDownSfx(scene) (sub_825B6DF8, native in ui_xui_ingame_journal_storymenu.cpp; as
// ui_xui_ingame_journal.h declares it).
void uiSystemPinataPlayShortDownSfx(app::appScene_s* scene);

// XuiSystem_c::meGetSceneWorkspace(system, a) (sub_8229A530). (As in cursor_tool_bag_pending.h.)
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);

// uiLocTextGetTextById(locText, tag, name) (sub_8228DA40). (As in entity_avatar_pinata_crate_pending.h.)
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* tag, const char* name);

// uiLocTextPinataGetParsedText(aid, label, tag, args) (sub_825B5310). (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
const char16_t* uiLocTextPinataGetParsedText(const char* aid, const char* label, const char* tag, uiLocTextArgList_s* args);

// uiLocTextArgListInit() (sub_825B4F30, which the accessories list inlines), uiLocTextArgListAddTextArg(list, text,
// length) (sub_825B5128) and uiLocTextArgListRelease(list) (sub_825B4F78). (As in ui_xui_pinata_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiGameGetImageFromTag(tag, image) (sub_825B4698): the 8 byte image asset id of a tag. (As in
// entity_avatar_pinata_bag_pending.h.)
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);

// The UI service calls this group needs are in ui_xui_pending.h (uiXuiGetFocus, uiXuiElementSetDrawScale,
// uiXuiRemoveGlyphSubstitution, uiXuiRegisterTextIcon).

// uiTextIconGetTexture (0x825BE4E0, not decompiled in stage 1): the callback the html text registers its icon glyphs
// with: the font's height as the glyph's size, the uv rectangle (0, 0, 1, 1) and the glyph's texture from the icon
// list.
int32_t uiTextIconGetTexture(void* context, uint32_t glyph, uint32_t a, uint16_t* width, uint16_t* height, uint16_t* flags, void** texture, float* uv);

}  // namespace detip::native::ui
