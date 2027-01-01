#pragma once

// ui_xui_ingame alert scenes (the mate and new resident alerts and the subject line), native: what they call that has
// no native version yet, beyond the group's ui_xui_ingame_journal_alerts_pending.h and the other alert classes'
// ui_xui_ingame_alert_classes_pending.h (whose return callback type, remote camera stand in and open mail alert these
// share). Declared only, with the guest symbol each stands for; they get their definitions when their modules go
// native. A few declarations are not guest functions but fields or statics the original reads inline; they are
// accessors, with the address or offset the original reads.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_classes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::player {
struct playerInst_s;
}  // namespace detip::native::player

namespace detip::native::ui {

struct IngameAlertMail_s;

// The mate remote camera scene's init data (scene 35, stage 1 ui_xui_ingame_remotecamera_mate.cpp, the ingame group's;
// 56 bytes on the guest). Its first 24 bytes are uiRemoteCameraInit_s's, which IngameAlert::_MeShowRemoteCamera fills;
// the two parents, the house's tag, the house and the mating's uid follow.
struct uiRemoteCameraMateInit_s {
  Fn<uiRemoteCameraFinishedFunc> finished;   // +0x00
  Ptr<IngameAlert_s> alert;                  // +0x04
  uint32_t unknown_08;
  uint32_t unknown_0C;
  uint32_t canLeave;                         // +0x10
  uint32_t closes;                           // +0x14
  Ptr<avatar::avatarInst_s> parentA;         // +0x18
  Ptr<avatar::avatarInst_s> parentB;         // +0x1C
  int32_t houseTag;                          // +0x20
  Ptr<avatar::avatarInst_s> house;           // +0x24
  obj::gameIdComplete_s uid;                 // +0x28
  uint8_t unknown_2E[2];
  uint32_t unknown_30;                       // +0x30
  uint32_t unknown_34;                       // +0x34 never set by the mate alert
};

static_assert(offsetof(uiRemoteCameraMateInit_s, alert) == offsetof(uiRemoteCameraInit_s, alert) && offsetof(uiRemoteCameraMateInit_s, closes) == offsetof(uiRemoteCameraInit_s, closes) && offsetof(uiRemoteCameraMateInit_s, parentA) == offsetof(uiRemoteCameraInit_s, target));
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiRemoteCameraMateInit_s) == 56 && offsetof(uiRemoteCameraMateInit_s, uid) == 40);
#endif

// The subject line's delays (0x83D1F944, the block uiGetSubjectLineDelays of the group's pending header reads), to be
// filled from their asset: [0] how long a subject shows while more wait, [1] how long it shows. Native only.
float* uiGetSubjectLineDelaysToFill();


// The ui's wide text buffer (g_uiTextBuffer, 0x83E9F4B0, 2048 characters). (As in cursor_tool_bag_pending.h.)
inline constexpr uint32_t kUiTextBufferChars = 2048;
char16_t* uiGetTextBuffer();

// Whether the tutorial has released the game it froze (the guest word at 0x83DC25F0, +520 of the ui game's can do
// sets). (As in cursor_cookiecutter_pending.h.)
uint32_t uiTutorialGetReleased();

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// ---------------------------------------------------------------------------------------------------------------------
// Converted by the group, header to come.

// IngameAlertMail_meCollectCrate(this) (sub_825D0BD0) and IngameAlertMail_meTakeCrate(alert) (sub_825D1080, 1 once taken),
// ui_xui_ingame_alert_mail.cpp.
void IngameAlertMail_meCollectCrate(IngameAlertMail_s* self);
uint32_t IngameAlertMail_meTakeCrate(IngameAlertMail_s* alert);

}  // namespace detip::native::ui

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in ui_xui_ingame_avatar_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said. (As in
// bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);
// gameAssetRefGetAidString(label, aidText) (sub_822214B0). (As in audio_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38): the localised name of a tag. (As in entity_avatar_pinata_bag_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj
