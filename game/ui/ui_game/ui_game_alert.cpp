// ui_game_alert, native: the in game alerts and the saved alerts the journal shows (stage 1
// game/ui/ui_game/ui_game_alert.cpp): a saved alert made (its kind, size, the player's word, the garden's day and time)
// and copied, shown again from the journal, and whether an alert scene was opened or viewed.

#include <bit>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/award/award.h"
#include "game/cheats/cheats_cutscenes.h"
#include "game/garden/garden.h"
#include "game/garden/garden_main_ida.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_game/ui_game_pending.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

// The kinds have no pointers, so their sizes are the guest's in both pointer modes.
static_assert(sizeof(uiGameAlertSavedAward_s) == kSavedAlertSizes[kSavedAlertAward - 1]);
static_assert(sizeof(uiGameAlertSavedFight_s) == kSavedAlertSizes[kSavedAlertFight - 1]);
static_assert(sizeof(uiGameAlertSavedFirstSighting_s) == kSavedAlertSizes[kSavedAlertFirstSighting - 1]);
static_assert(sizeof(uiGameAlertSavedMail_s) == kSavedAlertSizes[kSavedAlertMail - 1]);

// The time a saved alert gets without a running clock: a quiet NaN.
constexpr float kNoTime = std::bit_cast<float>(0x7FC00000u);

// The scenes of the alerts (129 to 135) and of the pip (114), by a handle's high half, and the scene ids there are.
constexpr int32_t kSceneFirstAlert = 129;
constexpr int32_t kSceneLastAlert = 135;
constexpr int32_t kScenePip = 114;
constexpr uint32_t kSceneEnd = 150;
constexpr uint32_t kHandleFreed = 0xEEEEEEEEu;

// The pips the journal shows an award and a mail with (the characters who speak them), and the mail pips' labels.
constexpr uint32_t kPipAward = 383;
constexpr uint32_t kPipMail = 1831;
constexpr const char* kMailPipName = "mailPip";
constexpr const char* kMailSentPipName = "mailSentPip";

// The text buffers the award's and the first sighting's names are made in.
constexpr uint32_t kTextSize = 128;

// The class statics IngameAlert::GetObjectFromHandle looks up on its first call.
uiXuiClass_s* g_alertClass = nullptr;
uiXuiClass_s* g_alertBaseClass = nullptr;

uiXuiHandle SceneObject(uiXuiSystem_s* system, uint32_t handle) {
  return uiXuiHandleManagerGetObj(system->handleManager, handle);
}

// The pip of an award or mail alert, with its text arguments: kept open, switching to the journal, keeping its actions.
void ShowPip(void* owner, uint32_t pip, const uint8_t* aid, uiLocTextArgList_s* args) {
  uiGameShowPipEx(owner, pip, 1, 0, aid, args, nullptr, nullptr, 1, 1, 0, 0xFFFFFFFFu, 0);
}

}  // namespace

// uiGameAlertSavedView(saved, owner): a saved alert shown again from the journal: an award or a mail as its pip, a
// first sighting as its cutscene in the garden scene. Other kinds show nothing. The original answers what its last
// call left in r3; nothing reads it.
void uiGameAlertSavedView(const uiGameAlertSaved_s* saved, void* owner) {
  uint8_t aid[asset::kAidSize];
  char text[kTextSize];
  const uint32_t kind = saved->kind;
  if (static_cast<int32_t>(kind) == static_cast<int32_t>(kSavedAlertAward)) {
    const auto* alert = reinterpret_cast<const uiGameAlertSavedAward_s*>(saved);
    char award[kTextSize];
    if (asset::assetDbFindByHash(text, alert->awardAid) == 0) {
      return;  // native only: the award of a mod that is not there
    }
    uiLocTextArgList_s* args = uiLocTextArgListInit();
    award::awardIdStripValueDivisionFromReqsAid(award, text);
    uiXuiIngameAlertAwardGetAwardText(award, args, nullptr, nullptr);
    ShowPip(owner, kPipAward, alert->pipAid, args);
    uiLocTextArgListRelease(args);
    return;
  }
  if (static_cast<int32_t>(kind) == static_cast<int32_t>(kSavedAlertFirstSighting)) {
    const auto* alert = reinterpret_cast<const uiGameAlertSavedFirstSighting_s*>(saved);
    char cueOut[kTextSize];
    uiGameGetFirstSightingCutscene(alert->tag, aid);
    const char* cue = support::supportPinataTagGetFirstSightingAudioCue(cueOut, alert->tag);
    std::memcpy(text, cue, sizeof(text));
    app::appScene_s* scene = garden::gardenMainGetGardenScene();
    const int32_t tag = alert->tag;
    const char16_t* name = pinataobj::pinataobjGetLocName(tag);
    const cheats::CutsceneReplay replay;  // native only: No Cutscenes leaves the player log's replay to play (game/cheats)
    uiGameShowCutsceneRemoteCamera(scene, owner, aid, text, 1.0f, 1, nullptr, nullptr, 1, 1, name, 0, tag, 1);
    return;
  }
  if (static_cast<int32_t>(kind) != static_cast<int32_t>(kSavedAlertMail)) {
    return;
  }
  const auto* mail = reinterpret_cast<const uiGameAlertSavedMail_s*>(saved);
  const char* name = mail->received != 0 ? kMailPipName : kMailSentPipName;
  game::gameAssetRefGetAid(name, aid);
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  uiXuiIngameAlertMailFormArgList(args, &mail->sent, mail->sender, mail->text);
  ShowPip(owner, kPipMail, aid, args);
  uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_825AD660, uiGameAlertSavedView);

// uiGameAlertSavedInit(kind): a saved alert of the kind (null for a kind past 5): its size, the current player's
// profile word at +716 and the garden's day and time. The original reads guest address 716 for a player without a
// profile; natively that counts 0.
uiGameAlertSaved_s* uiGameAlertSavedInit(uint32_t kind) {
  if (kind - 1 > kSavedAlertKinds - 1) {
    return nullptr;
  }
  const uint32_t size = kSavedAlertSizes[kind - 1];
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  auto* saved = static_cast<uiGameAlertSaved_s*>(gl::glMemAlloc(size));
  gl::glMemGetAllocSize(saved);
  saved->kind = kind;
  saved->size = size;
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  saved->count = player != nullptr && player->profile != nullptr ? static_cast<uint32_t>(player->profile->saveSlot) : 0u;
  if (garden == nullptr) {
    saved->day = 0;
    saved->time = kNoTime;
    return saved;
  }
  const pinata::pinataClockState_s* clock = garden->time;
  saved->day = static_cast<uint32_t>(clock->daysPassed) + 1;
  if (clock->enableTime == 0) {
    saved->time = kNoTime;
    return saved;
  }
  saved->time = clock->time;
  return saved;
}
DETIP_NATIVE(sub_825AD4B0, uiGameAlertSavedInit);

// uiGameAlertSavedDupe(saved): a copy of a saved alert (as many bytes as its size says).
uiGameAlertSaved_s* uiGameAlertSavedDupe(const uiGameAlertSaved_s* saved) {
  auto* copy = static_cast<uiGameAlertSaved_s*>(gl::glMemAlloc(saved->size));
  gl::glMemGetAllocSize(copy);
  const uint32_t size = saved->size;
  if (size != 0 && copy != saved) {
    std::memcpy(copy, saved, size);
  }
  return copy;
}
DETIP_NATIVE(sub_825AD5E0, uiGameAlertSavedDupe);

// uiGameAlertCheckOpened(alert): whether the alert scene of a handle left the bar (a pip or remote camera opened from
// it); 1 when the handle is not an alert's or has no object.
int32_t uiGameAlertCheckOpened(uint32_t alert) {
  uiXuiSystem_s* system = uiSystemGetInst()->xuiSystem;
  const int32_t scene = static_cast<int32_t>(alert >> 16);
  if (system == nullptr || scene < kSceneFirstAlert || scene > kSceneLastAlert) {
    return 1;
  }
  const uiXuiHandle object = SceneObject(system, alert);
  if (object == 0) {
    return 1;
  }
  return IngameAlert__GetObjectFromHandle(object)->leftBar;
}
DETIP_NATIVE(sub_825AD868, uiGameAlertCheckOpened);

// uiGameAlertCheckViewed(alert): whether the alert or pip scene of a handle was viewed; 1 for no handle, a freed one,
// another scene's or one without an object.
int32_t uiGameAlertCheckViewed(uint32_t alert) {
  if (static_cast<int32_t>(alert) == -1 || alert == kHandleFreed) {
    return 1;
  }
  const uint32_t scene = alert >> 16;
  if (scene >= kSceneEnd) {
    return 1;
  }
  uiXuiSystem_s* system = uiSystemGetInst()->xuiSystem;
  if (system == nullptr) {
    return 1;
  }
  if (static_cast<int32_t>(scene) == kScenePip) {
    const uiXuiHandle object = SceneObject(system, alert);
    if (object == 0) {
      return 1;
    }
    return static_cast<int32_t>(uiXuiPipGetViewed(Pip__GetObjectFromHandle(object)));
  }
  if (static_cast<int32_t>(scene) <= kSceneFirstAlert - 1 || static_cast<int32_t>(scene) > kSceneLastAlert) {
    return 1;
  }
  const uiXuiHandle object = SceneObject(system, alert);
  if (object == 0) {
    return 1;
  }
  return IngameAlert__GetObjectFromHandle(object)->viewed;
}
DETIP_NATIVE(sub_825AD8E0, uiGameAlertCheckViewed);

// IngameAlert::GetObjectFromHandle(handle): the alert object of the XUI handle (the class looked up on the first call).
// The original leaves its frame's slot as it was when the handle has no object; natively that is null.
IngameAlert_s* IngameAlert__GetObjectFromHandle(uiXuiHandle handle) {
  if (g_alertClass == nullptr) {
    g_alertClass = uiXuiFindClass(u"IngameAlert");
    g_alertBaseClass = uiXuiFindClass(u"XuiScene");
  }
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<IngameAlert_s*>(object);
}
DETIP_NATIVE(sub_82523C98, IngameAlert__GetObjectFromHandle);

// A saved alert's kind and size, as the player's alerts read them. Native only.
int32_t uiGameAlertSavedGetKind(const uiGameAlertSaved_s* saved) {
  return static_cast<int32_t>(saved->kind);
}

uint32_t uiGameAlertSavedGetSize(const uiGameAlertSaved_s* saved) {
  return saved->size;
}

void uiGameAlertSavedVisitTags(const uint8_t* bytes, uint32_t at, const std::function<void(uint32_t)>& visit) {
  const uint32_t kind = reinterpret_cast<const uiGameAlertSaved_s*>(bytes + at)->kind;
  if (kind == kSavedAlertFight) {
    visit(at + static_cast<uint32_t>(offsetof(uiGameAlertSavedFight_s, tagA)));
    visit(at + static_cast<uint32_t>(offsetof(uiGameAlertSavedFight_s, tagB)));
  } else if (kind == kSavedAlertFirstSighting) {
    visit(at + static_cast<uint32_t>(offsetof(uiGameAlertSavedFirstSighting_s, tag)));
  }
}

}  // namespace detip::native::ui
