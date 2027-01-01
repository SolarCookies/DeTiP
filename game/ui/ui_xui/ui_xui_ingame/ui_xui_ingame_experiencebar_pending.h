#pragma once

// ui_xui_ingame experience bar and speech bubble, native: what the experience bar, guide text and harvest menu scenes
// (stage 1 ui_xui_ingame_experiencebar.cpp) and the speech bubble and splash screen scenes (ui_xui_ingame_speechbubble.cpp)
// call that has no native version yet, beyond what ui_xui_ingame_journal_alerts_pending.h already declares. Declared
// only, with the guest symbol each stands for.
//
// A few declarations are not guest functions but fields the original reads inline from structures with no native
// layout yet. They are accessors, with the address or offset the original reads.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::anim {
struct animPose_s;
}  // namespace detip::native::anim

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::cursor {
struct cursorInst_s;
struct cursorMarker_s;
}  // namespace detip::native::cursor

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::model {
struct modelInst_s;
}  // namespace detip::native::model

namespace detip::native::player {
struct playerInst_s;
}  // namespace detip::native::player

namespace detip::native::ui {

struct uiLocTextArgList_s;
struct HarvestMenu_s;

// ---------------------------------------------------------------------------------------------------------------------
// The experience bar's elements (stage 1 ui_xui_class_pinata_experiencebar_wedge.cpp and _bead.cpp, the UI classes
// group's): stand ins with the fields the bar sets, 64 bytes each on the guest.
// ---------------------------------------------------------------------------------------------------------------------

// What a wedge tells its user when it is done filling (1) or emptying (0), and what a wedge's flash and a bead's
// animations tell theirs when they end.
using ExperienceBarFillFunc = void (*)(void* user, uint32_t filled);
using ExperienceBarDoneFunc = void (*)(void* user);

// ExperienceBarWedge::OnTick(this, seconds) (sub_825BBD10), ExperienceBarWedge::_MeSetSubstate(this, substate)
// (sub_825BC0F0), ExperienceBarBead::_MeSetSubstate(this, state) (sub_825BBAC8) and ExperienceBarBead::SetPos(this)
// (sub_825BBBC0: placed on its circle at its angle and turned).
void ExperienceBarWedge__OnTick(ExperienceBarWedge_s* self, float seconds);
void ExperienceBarWedge___MeSetSubstate(ExperienceBarWedge_s* self, uint32_t substate);
void ExperienceBarBead___MeSetSubstate(ExperienceBarBead_s* self, uint32_t state);
void ExperienceBarBead__SetPos(ExperienceBarBead_s* self);

// The wedges a level takes (0x83D1FB40, a word the experience bar's registration copies from the player params).
// Read and written inline.
uint32_t* uiGetExperienceBarWedgesPerLevel();

// ---------------------------------------------------------------------------------------------------------------------
// XuiClass_SpeechBubble (stage 1 ui_xui_class_speechbubble.cpp, the UI classes group's): the speech text control a
// speech bubble or splash screen scene holds
// ---------------------------------------------------------------------------------------------------------------------

struct XuiClass_SpeechBubble_s;

// What the control is set up with (the first 32 bytes of a speech bubble scene's init data): the callback told once all
// of the text shows, the one told when the text is done and the one asked whether it may finish, with their owners,
// the text and the scene mode (3 for the small bubble, 5 for the full one, 10 for a splash screen), the lines it shows
// at once. It is the control's own init block (uiXuiSpeechBubbleInit_s, which XuiClass_SpeechBubble__OnInit reads it
// as) under the name the scenes declare it by, so its words have the same types, and the same places in 64 bit mode.
using XuiClass_SpeechBubbleAllShownFunc = void (*)(void* owner, uint32_t state);
using XuiClass_SpeechBubbleFinishedFunc = void (*)(void* owner, int32_t reason);
using XuiClass_SpeechBubbleCanFinishFunc = int32_t (*)(void* owner);
struct XuiClass_SpeechBubbleInit_s {
  Fn<XuiClass_SpeechBubbleAllShownFunc> allShown;   // +0x00 cleared when the defaults are used
  Ptr<void> allShownOwner;                          // +0x04
  Fn<XuiClass_SpeechBubbleFinishedFunc> finished;   // +0x08 cleared when the defaults are used
  Ptr<void> finishedOwner;                          // +0x0C
  Fn<XuiClass_SpeechBubbleCanFinishFunc> canFinish; // +0x10
  Ptr<void> canFinishOwner;                         // +0x14
  Ptr<const char16_t> text;                         // +0x18
  uint32_t mode;                                    // +0x1C
};

// XuiClass_SpeechBubble::GetObjectFromHandle(handle) (sub_826222E0, stage 1 ui_xui_ingame_pip.cpp),
// XuiClass_SpeechBubble::OnInit(this, init, params) (sub_82294548: params are 16 bytes of speech bubble settings) and
// XuiClass_SpeechBubble::OnTick(this, seconds) (sub_82294738).
XuiClass_SpeechBubble_s* XuiClass_SpeechBubble__GetControlFromHandle(uiXuiHandle handle);
uint32_t XuiClass_SpeechBubble__OnInit(XuiClass_SpeechBubble_s* self, const XuiClass_SpeechBubbleInit_s* init, const void* params);
uint32_t XuiClass_SpeechBubble__OnTick(XuiClass_SpeechBubble_s* self, float seconds);

// The control's state (+4132, 1 showing, 3 done), its text scroll (+4188) and the result its callback is told (+4224,
// 3 when there is none). Read and written inline.
int32_t* XuiClass_SpeechBubbleGetState(XuiClass_SpeechBubble_s* self);
float* XuiClass_SpeechBubbleGetScrollPos(XuiClass_SpeechBubble_s* self);
uint32_t* XuiClass_SpeechBubbleGetResult(XuiClass_SpeechBubble_s* self);

// The default speech bubble settings (16 bytes at 0x83D2167C, copied from "speechbubbleParams" when the speech bubble
// classes register). Read and written inline.
uint8_t* uiGetSpeechBubbleDefaultParams();

// ---------------------------------------------------------------------------------------------------------------------
// Html text, loc text and the ui game
// ---------------------------------------------------------------------------------------------------------------------

// XuiHTMLText::_MeClearTextureCache(html) (sub_825BDB60): the textures the html text holds let go.
void XuiHTMLText___MeClearTextureCache(uiXuiHtmlText_s* html);
// The html control an html text draws into (+4116). Written inline.
void uiXuiHtmlTextSetControl(uiXuiHtmlText_s* html, uiXuiHandle control);

// uiLocTextPinataGetParsedTextFromOpenAsset(data, tag, name, args) (sub_825B5448): the text of a tag's name in an open
// loc text asset.
const char16_t* uiLocTextPinataGetParsedTextFromOpenAsset(const void* data, const char* tag, const char* name, uiLocTextArgList_s* args);

// uiGameCanShowGuideText() (sub_825B02A8) and uiGameCanDoReleaseForScene88(scene) (sub_825AF1B0). (The second as in
// entity_scenecontrol_pinata_frontend_pending.h.)
int32_t uiGameCanShowGuideText();
void uiGameCanDoReleaseForScene88(app::appScene_s* scene);

// EndCredits::meInitMessage2035(msg) (sub_82601028) and EndCredits::meAttachMessageData(msg, data) (sub_82601058),
// stage 1 ui_xui_ingame_endcredits.cpp: an XUIMessage for message 2035 and its 24 byte data block, cleared.
void EndCredits__MeInitMessage2035(uiXuiMessage_s* msg);
void EndCredits__MeAttachMessageData(uiXuiMessage_s* msg, void* data);

// XuiSystem_c::uiXuiSystemImageElementSetTexture(element, texture) (sub_82298600). (As in
// ui_xui_ingame_avatar_xui_pending.h.)
void uiXuiSystemImageElementSetTexture(uiXuiHandle element, const void* texture);

// The ui states (MeUiSystemInst + 20264, 248 bytes each): the current one's index (+496), a word of a given state (its
// open scene counters: +116 harvest menus, +136 menus that stopped the cursor's effects, +208 splash screens, +212 and
// +216 for another and this player, +244 every scene). Read and written inline. (The open harvest menu is
// uiHarvestMenuGetOpen, ui_xui_ingame_experiencebar.h.)
uint32_t uiStateGetIndex();
int32_t* uiStateGetCounterOf(uint32_t state, uint32_t offset);

// A scene opened: its counter at `offset` and the every scene counter of the current state raised (only states 0 and
// 1 count; stage 1 ui_xui_support_xui2_g1.h RaiseOpenCounts, inlined). Native only, over the accessors above.
inline void uiStateRaiseOpenCounts(uint32_t offset) {
  const uint32_t state = uiStateGetIndex();
  if (state != 0 && state != 1) {
    return;
  }
  *uiStateGetCounterOf(state, offset) += 1;
  *uiStateGetCounterOf(state, 244) += 1;
}

// A scene gone: the same counters lowered, neither below 0 (LowerOpenCounts, inlined).
inline void uiStateLowerOpenCounts(uint32_t offset) {
  const uint32_t state = uiStateGetIndex();
  if (state != 0 && state != 1) {
    return;
  }
  for (const uint32_t counter : {offset, 244u}) {
    int32_t* value = uiStateGetCounterOf(state, counter);
    if (*value > 0) {
      *value -= 1;
    }
  }
}

// The ui system's splash screen flag (MeUiSystemInst +20780: set, a splash screen takes no back button). Read inline.
int32_t uiSystemInstGetSplashNoInput();
// The splash screens' text tags by index (0x82BA11E8). Read inline.
const char* uiSplashScreenGetTextTag(uint32_t index);

}  // namespace detip::native::ui

namespace detip::native::game {

// gameEventSendPlayerLevelChange(level, player, categoryChanged, a) (sub_824CBF40): the level change event; its handle.
uint32_t gameEventSendPlayerLevelChange(uint32_t level, player::playerInst_s* player, uint32_t categoryChanged, uint32_t a);

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid text an asset ref label names. (As in
// audio_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in cursor_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// support_pinata_msg_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::app {

// The pause state (appMainPauseWorkspace_s at 0x83D26F5C): its mode (+0, 2 paused). Read inline. (As in
// scene_main_pending.h.)
int32_t appMainGetPauseMode();

}  // namespace detip::native::app

namespace detip::native::render {

// The render globals (0x83A560A8): the back buffer's width (+180) and the front buffer's users (+228, above 0 while
// nothing may show over the game). Read inline. (The first as in ui_xui_ingame_avatar_pending.h.)
int32_t renderGetBackBufferWidth();
int32_t renderGetFrontBufferBusy();

}  // namespace detip::native::render

namespace detip::native::video {

// Whether the display is wide (the word at 0x83A561F0). Read inline. (As in entity_scenecontrol_misc_pending.h.)
int32_t videoMainIsWideScreen();

}  // namespace detip::native::video

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890). (As in avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::d3dx {

// D3DXQuaternionRotationYawPitchRoll(out, yaw, pitch, roll) (sub_82712728). (As in support_pinata_service_pending.h.)
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);

}  // namespace detip::native::d3dx

namespace detip::native::cursor {

// The marker's cursor (+8) and its two wedge avatars (+36, +40). Read inline. (As in cursor_pending.h.)
cursorInst_s* cursorMarkerGetCursor(const cursorMarker_s* marker);
avatar::avatarInst_s* cursorMarkerGetWedge(const cursorMarker_s* marker, uint32_t which);

}  // namespace detip::native::cursor
