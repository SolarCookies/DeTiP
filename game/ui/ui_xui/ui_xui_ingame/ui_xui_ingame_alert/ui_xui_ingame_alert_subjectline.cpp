// ui_xui_ingame_alert_subjectline, native: IngameAlertSubjectLine (scene 128), the line of alert subjects over the alerts
// bar (the bar nests two: one for its alerts, one for awards). Subjects wait in a queue and show one at a time, each for
// the subject line's delays; a subject with an award grows the award's element in and gives the award and its points.
// Also its registration, and the new resident alert's view callback, which the link placed here.

#include <cmath>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_misc_types.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_newresident.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_scenes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_subjectline.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneSubjectLine = 128;
constexpr int32_t kSceneShown = 5;
constexpr int32_t kQueueGrowth = 10;

// The sub states: waiting for a subject, showing the next one, holding it, its award growing in, hiding.
constexpr uint32_t kSubStateWaiting = 1;
constexpr uint32_t kSubStateShowing = 2;
constexpr uint32_t kSubStateHolding = 3;
constexpr uint32_t kSubStateAward = 4;
constexpr uint32_t kSubStateHiding = 5;

// The ui state counter (of the current can do set) that hides the line while it is held.
constexpr uint32_t kCanDoSubjectLine = 152;

// The html text's expansion of icon tokens: its icon size and flags, as every call here passes them.
constexpr uint32_t kIconSize = 50;

constexpr const char16_t* kNameText = u"text_Label";      // 0x8214D4D0
constexpr const char16_t* kNameAward = u"awardPoints";    // 0x8214D4E8
constexpr const char16_t* kNoAsset = u"NO ASSET";         // 0x8214D500
constexpr const char16_t* kEmptyText = u"";               // 0x82119F44
constexpr const char* kLabelSubject = "subject";          // 0x8214CE68
constexpr const char* kTagZero = "0";                     // 0x82119BDC
constexpr const char* kAidParams = "alertSubjectLineParams";  // 0x8214D514
constexpr uint32_t kSubjectLineDelays = 2;  // the delays asset's (asset::assetMiscFloats_s, the json's delays)

constexpr float kAwardGrowSpeed = 0.3f;  // 0x8210AA10, scale per second

// The subject line's delays: how long a subject shows while more wait, and how long it shows.
float ShortDelay() {
  return uiGetSubjectLineDelays()[0];
}
float FullDelay() {
  return uiGetSubjectLineDelays()[1];
}

// The queue has a subject.
bool HasQueued(const IngameAlertSubjectLine_s* self) {
  return self->queue.top != self->queue.base;
}

// The award script's pending award when it runs and is the award given (the same stats aid, compared as one 64 bit
// word), else null. Its player gets an award's points, and its points are the award's.
const player::playerAwardScript_s* PendingAwardScript(const award::awardId_s* award) {
  const player::playerAwardScript_s* script = &player::playerAwardsGetWorkspace()->pendingAward;
  if (std::memcmp(award->aid, script->award.aid, sizeof(award->aid)) != 0 || script->running == 0) {
    return nullptr;
  }
  return script;
}

// The line ticks at once (by the frame's step) while it shows (scene state 5) and waits for a subject (sub state 1).
void TickNowIfShowing(IngameAlertSubjectLine_s* self) {
  if (self->base.scene.state == kSceneShown && self->subState == static_cast<int32_t>(kSubStateWaiting)) {
    self->base.scene.vtable->onTick(&self->base.scene, app::appGetDeltaTick());
  }
}

}  // namespace

// IngameAlertSubjectLine's vtable (vtbl_IngameAlertSubjectLine 0x8214D530): XuiClass_Scene_Pinata's with the line's
// init, destroy, tick, close and transition handlers; key ups are let through and focus changes ignored.
const uiXuiSceneFuncs_s* IngameAlertSubjectLineGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, [[maybe_unused]] void* init) { return IngameAlertSubjectLine__OnInit(AlertOf<IngameAlertSubjectLine_s>(scene)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { IngameAlertSubjectLine__OnDestroy(AlertOf<IngameAlertSubjectLine_s>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { IngameAlertSubjectLine__OnTick(AlertOf<IngameAlertSubjectLine_s>(scene), seconds); };
    funcs->onOpenStart = XuiClass_Scene__OnOpenShow;
    funcs->onCloseStart = XuiClass_Scene__OnClosing;
    funcs->onClosed = +[](uiXuiScene_s* scene) { IngameAlertSubjectLine__OnCloseHide(AlertOf<IngameAlertSubjectLine_s>(scene)); };
    funcs->onOpened = +[](uiXuiScene_s* scene) { IngameAlertSubjectLine__OnTransToFinished(AlertOf<IngameAlertSubjectLine_s>(scene)); };
    funcs->onNotifyKeyUp = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] uiXuiHandle object, [[maybe_unused]] uint32_t key, [[maybe_unused]] uint32_t user) { return 1u; };
    funcs->onSetFocus = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] uint32_t value) { return 0u; };
    funcs->onKillFocus = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] uint32_t value) { return 0u; };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { XuiClass_Scene_Pinata__GameMessageHandler(AlertOf<uiXuiScenePinata_s>(scene), msg); };
    funcs->onNamedFrameStart = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] const char16_t* name) { return 0u; };
    return funcs;
  }();
  return table;
}

// The new resident alert's view confirmation (name proposed: IngameAlertNewResident::_MeViewAnimalCallback)(this,
// result, cancelled): the animal viewed unless cancelled.
void IngameAlertNewResident___MeViewAnimalCallback(IngameAlert_s* alert, [[maybe_unused]] uint32_t result, uint32_t cancelled) {
  if (cancelled != 0) {
    return;
  }
  IngameAlertNewResident__ViewAnimal(reinterpret_cast<IngameAlertNewResident_s*>(alert));
}
DETIP_NATIVE(sub_825D20C8, IngameAlertNewResident___MeViewAnimalCallback);

// IngameAlertSubjectLine::CreateInstance(hObj, out): a new subject line (scene 128), its text and award elements
// cleared. S_OK, or E_OUTOFMEMORY.
int32_t IngameAlertSubjectLine__CreateInstance(uiXuiHandle object, void** out) {
  IngameAlertSubjectLine_s* line = NewSceneInstance<IngameAlertSubjectLine_s>(out);
  if (line == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&line->base, kSceneSubjectLine);
  line->base.scene.vtable = IngameAlertSubjectLineGetFuncs();
  line->textElement = 0;
  line->awardElement = 0;
  return BindSceneInstance(&line->base, object, out);
}
DETIP_NATIVE(sub_825D20D8, IngameAlertSubjectLine__CreateInstance);

// IngameAlertSubjectLine::OnDestroy(this): its queue cleared and destroyed, its html text's textures let go and the
// html text deleted.
void IngameAlertSubjectLine__OnDestroy(IngameAlertSubjectLine_s* self) {
  IngameAlertSubjectLine__ClearQueue(self);
  ds::dsList2Destruct(&self->queue);
  XuiHTMLText___MeClearTextureCache(self->html);
  if (self->html != nullptr) {
    uiXuiHtmlTextDestroy(self->html);
  }
  self->html = nullptr;
}
DETIP_NATIVE(sub_825D2248, IngameAlertSubjectLine__OnDestroy);

// IngameAlertSubjectLine::ClearQueue(this): every queued subject, from the last, lets its arguments and its award go
// and leaves the queue (the original inlines dsList2RemoveBlock).
void IngameAlertSubjectLine__ClearQueue(IngameAlertSubjectLine_s* self) {
  ds::dsList2_s* queue = &self->queue;
  while (queue->top != queue->base) {
    IngameAlertSubject_s* subject = reinterpret_cast<IngameAlertSubject_s*>(queue->top.get() - queue->blockSize);
    if (subject->args != nullptr) {
      uiLocTextArgListRelease(subject->args);
    }
    if (subject->award != nullptr) {
      gl::glMemFree(subject->award);
      subject->award = nullptr;
    }
    ds::dsList2RemoveBlock(queue, subject);
  }
}
DETIP_NATIVE(sub_825D22B0, IngameAlertSubjectLine__ClearQueue);

// IngameAlertSubjectLine::OnTransToFinished(this): a transition ended: the line hides (sub state 5) while closing,
// gives its award (4) with points pending, else holds its subject (3).
void IngameAlertSubjectLine__OnTransToFinished(IngameAlertSubjectLine_s* self) {
  uint32_t state = kSubStateHolding;
  if (self->closing != 0) {
    state = kSubStateHiding;
  } else if (self->pending != 0) {
    state = kSubStateAward;
  }
  IngameAlertSubjectLine___MeSetSubState(self, state);
}
DETIP_NATIVE(sub_825D28C0, IngameAlertSubjectLine__OnTransToFinished);

// uiXuiIngameAlertSubjectLineRegisterClasses(): the subject line registered with the UI (on XuiScene), then its two
// delays copied from their asset.
void uiXuiIngameAlertSubjectLineRegisterClasses() {
  RegisterSceneClass(u"IngameAlertSubjectLine", IngameAlertSubjectLine__CreateInstance);  // 0x821302C8
  char name[asset::kMaxAidString] = {};
  game::gameAssetRefGetAidString(kAidParams, name);
  const auto* unit = static_cast<const asset::assetMiscFloats_s*>(asset::assetManOpen(name));
  float* delays = uiGetSubjectLineDelaysToFill();
  for (uint32_t i = 0; i < kSubjectLineDelays; ++i) {
    delays[i] = unit->values[i];
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(unit));
}
DETIP_NATIVE(sub_825D2AD0, uiXuiIngameAlertSubjectLineRegisterClasses);

// IngameAlertSubjectLine::OnInit(this): no award, not manual, about to show (sub state 2) yet closing; an empty queue of
// subjects; an html text over the "text_Label" element; the "awardPoints" element and the line hidden; the text emptied
// and the line out of the focus. Returns 1. (The original writes the element into the html text even when there is
// none.)
uint32_t IngameAlertSubjectLine__OnInit(IngameAlertSubjectLine_s* self) {
  const uiXuiHandle handle = self->base.scene.handle;
  self->awardScale = 0.0f;
  self->manual = 0;
  self->subState = static_cast<int32_t>(kSubStateShowing);
  self->closing = 1;
  self->pending = 0;
  self->awardPoints = 0;
  ds::dsList2ConstructX(&self->queue, static_cast<int32_t>(sizeof(IngameAlertSubject_s)), kQueueGrowth, 0);
  uiXuiElementGetChildById(handle, kNameText, &self->textElement);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  self->html = html;
  if (html != nullptr) {
    uiXuiHtmlTextSetControl(html, self->textElement);
  }
  uiXuiElementGetChildById(handle, kNameAward, &self->awardElement);
  uiXuiElementSetShow(self->awardElement, 0);
  uiXuiElementSetShow(handle, 0);
  uiTextExpandIconTokens(self->html, kEmptyText, kIconSize, 1, 0, 1);
  self->base.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825D2158, IngameAlertSubjectLine__OnInit);

// IngameAlertSubjectLine::OnCloseHide(this): a line that was closing shows again; then it waits for a subject (sub
// state 1) and ticks at once when it is showing.
void IngameAlertSubjectLine__OnCloseHide(IngameAlertSubjectLine_s* self) {
  if (self->closing != 0) {
    uiXuiElementSetShow(self->base.scene.handle, 1);
    self->closing = 0;
  }
  IngameAlertSubjectLine___MeSetSubState(self, kSubStateWaiting);
  TickNowIfShowing(self);
}
DETIP_NATIVE(sub_825D28F0, IngameAlertSubjectLine__OnCloseHide);

// IngameAlertSubjectLine::AddSubject(this, key, args, label, tag, award, first): a subject queued first (the line's
// timer set to its full delay, so the current subject hides at once) or last, with its loc text key, a copy of its
// arguments, a copy of its award and its label and tag (both empty without a label); the line ticks at once when it is
// showing.
void IngameAlertSubjectLine__AddSubject(IngameAlertSubjectLine_s* self, const char* key, uiLocTextArgList_s* args, const char* label, const char* tag, const award::awardId_s* award, uint32_t first) {
  IngameAlertSubject_s* subject = nullptr;
  if (first != 0) {
    subject = static_cast<IngameAlertSubject_s*>(ds::dsList2InsertAt(&self->queue, 0));
    self->timer = FullDelay();
  } else {
    subject = static_cast<IngameAlertSubject_s*>(ds::dsList2Insert(&self->queue));
  }
  libcmt::strncpy_s(subject->key, kSubjectKeySize, key, kSubjectKeySize - 1);
  if (args != nullptr) {
    uiLocTextArgList_s* copy = uiLocTextArgListInit();
    subject->args = copy;
    uiLocTextArgListCopy(copy, args);
  } else {
    subject->args = nullptr;
  }
  if (award != nullptr) {
    award::awardId_s* copy = static_cast<award::awardId_s*>(gl::glMemAlloc(sizeof(award::awardId_s)));
    subject->award = copy;
    *copy = *award;
  } else {
    subject->award = nullptr;
  }
  if (label != nullptr) {
    libcmt::strncpy_s(subject->label, kSubjectNameSize, label, kSubjectNameSize - 1);
    libcmt::strncpy_s(subject->tag, kSubjectNameSize, tag, kSubjectNameSize - 1);
  } else {
    subject->label[0] = 0;
    subject->tag[0] = 0;
  }
  TickNowIfShowing(self);
}
DETIP_NATIVE(sub_825D2980, IngameAlertSubjectLine__AddSubject);

// IngameAlertSubjectLine::OnTick(this, step): waiting, a queued subject shows; holding, the next one shows at once when
// manual, else the line hides once the subject has shown its full delay (or its short delay with more queued); giving
// an award, the award's element grows toward its scale at 0.3 a second and the line hides once no points are pending or
// the award's player has no valid points. Then, once the tutorial has let the game go, the line hides while the ui
// state's subject line counter is held.
void IngameAlertSubjectLine__OnTick(IngameAlertSubjectLine_s* self, float step) {
  const int32_t state = self->subState;
  if (state == static_cast<int32_t>(kSubStateWaiting)) {
    if (HasQueued(self)) {
      IngameAlertSubjectLine___MeSetSubState(self, kSubStateShowing);
    }
  } else if (state == static_cast<int32_t>(kSubStateHolding)) {
    if (self->manual != 0) {
      if (HasQueued(self)) {
        IngameAlertSubjectLine___MeShowNextSubject(self);
      }
    } else {
      const float shown = self->timer + step;
      self->timer = shown;
      if (FullDelay() < shown) {
        IngameAlertSubjectLine___MeSetSubState(self, kSubStateHiding);
      } else if (HasQueued(self) && ShortDelay() < shown) {
        IngameAlertSubjectLine___MeSetSubState(self, kSubStateHiding);
      }
    }
  } else if (state == static_cast<int32_t>(kSubStateAward)) {
    ml::mlVec scale;
    uiXuiElementGetScale(self->awardElement, &scale);
    const float wanted = self->awardScale;
    const float current = scale.y;
    if (current != wanted) {
      // A step of at most 0.3 a second toward the wanted scale, which is taken once it is within a step.
      const float gap = wanted - current;
      const float maxStep = step * kAwardGrowSpeed;
      const float beyond = std::fabs(gap) - maxStep;
      const float move = beyond >= 0.0f ? maxStep : 0.0f;
      const float signedMove = gap >= 0.0f ? move : -move;
      scale.y = beyond >= 0.0f ? signedMove + current : wanted;
      uiXuiElementSetScale(self->awardElement, &scale);
    }
    if (self->pending == 0) {
      IngameAlertSubjectLine___MeSetSubState(self, kSubStateHiding);
    }
    const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
    if (player != nullptr && player->pointsValid == 0) {
      IngameAlertSubjectLine___MeSetSubState(self, kSubStateHiding);
    }
  }
  if (uiTutorialGetReleased() != 0) {
    const bool held = uiStateGetWord(kCanDoSubjectLine) > 0;
    uiXuiElementSetShow(self->base.scene.handle, held ? 0u : 1u);
  }
}
DETIP_NATIVE(sub_825D2368, IngameAlertSubjectLine__OnTick);

// IngameAlertSubjectLine::_MeSetSubState(this, state): leaving the award state clears the award (its scale, points and
// block), sets the player's update flag again and hides the award's element. Then 2 shows the next subject and the
// scene, 3 restarts the timer, 4 gives the award (its points to the award script's player while the script runs it,
// the award to the players) with the player's update flag cleared and its element shown at full scale, 5 hides the
// scene. The original returns what its last call leaves in r3, which no caller reads.
void IngameAlertSubjectLine___MeSetSubState(IngameAlertSubjectLine_s* self, uint32_t state) {
  if (self->subState == static_cast<int32_t>(kSubStateAward)) {
    self->awardScale = 0.0f;
    self->pending = 0;
    self->awardPoints = 0;
    gl::glMemClear1(&self->award, 0, sizeof(self->award));
    player::playerInst_s* player = player::playerInstGetCurrentPlayer();
    if (player != nullptr) {
      player->update = 1;
    }
    uiXuiElementSetShow(self->awardElement, 0);
  }
  self->subState = static_cast<int32_t>(state);
  switch (state) {
    case kSubStateShowing:
      IngameAlertSubjectLine___MeShowNextSubject(self);
      self->base.scene.vtable->show(&self->base.scene);
      return;
    case kSubStateHolding:
      self->timer = 0.0f;
      return;
    case kSubStateAward: {
      // Retail quirk: with points pending but no script player, the original adds them through guest address 0;
      // natively they are dropped.
      const player::playerAwardScript_s* script = PendingAwardScript(&self->award);
      player::playerInst_s* scriptPlayer = script != nullptr ? script->player.get() : nullptr;
      const uint32_t points = self->pending;
      if (points != 0 && scriptPlayer != nullptr) {
        if (scriptPlayer->pointsValid != 0) {
          player::meSetPlayerPoints(scriptPlayer, scriptPlayer->points + points, 0);
        } else {
          scriptPlayer->pendingPoints += points;
        }
      }
      player::playerAwardsGive(&self->award);
      player::playerInst_s* player = player::playerInstGetCurrentPlayer();
      if (player != nullptr) {
        player->update = 0;
      }
      uiXuiElementSetShow(self->awardElement, 1);
      const ml::mlVec scale = {1.0f, 1.0f, 1.0f};
      uiXuiElementSetScale(self->awardElement, &scale);
      return;
    }
    case kSubStateHiding:
      self->base.scene.vtable->hide(&self->base.scene);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_825D2550, IngameAlertSubjectLine___MeSetSubState);

// IngameAlertSubjectLine::_MeShowNextSubject(this): the first queued subject's text shown: with a label and a tag the
// text they name (parsed with the arguments when there are any; "NO ASSET" when there is none), else its "subject" text
// of tag "0". Its arguments are let go; an award it carries becomes the line's (with the award script's points when the
// script runs it, grown in at full scale), and the subject leaves the queue.
void IngameAlertSubjectLine___MeShowNextSubject(IngameAlertSubjectLine_s* self) {
  IngameAlertSubject_s* subject = reinterpret_cast<IngameAlertSubject_s*>(self->queue.base.get());
  uiLocTextArgList_s* args = subject->args;
  const char16_t* text = nullptr;
  if (subject->label[0] != 0 && subject->tag[0] != 0) {
    if (args != nullptr && args->list.listSize != 0) {
      text = uiLocTextPinataGetParsedText(subject->key, subject->label, subject->tag, args);
    } else {
      text = uiLocTextGetText(subject->key, subject->label, subject->tag);
    }
    if (text == nullptr) {
      text = kNoAsset;
    }
  } else {
    text = uiLocTextPinataGetParsedText(subject->key, kLabelSubject, kTagZero, args);
  }
  uiTextExpandIconTokens(self->html, text, kIconSize, 1, 0, 1);
  if (subject->args != nullptr) {
    uiLocTextArgListRelease(subject->args);
  }
  award::awardId_s* award = subject->award;
  if (award != nullptr) {
    const player::playerAwardScript_s* script = PendingAwardScript(award);
    const uint32_t points = script != nullptr ? script->points : 0;
    self->awardPoints = points;
    self->pending = points;
    self->awardScale = 1.0f;
    self->award = *award;
    gl::glMemFree(award);
    subject->award = nullptr;
  }
  ds::dsList2RemoveBlock(&self->queue, subject);
}
DETIP_NATIVE(sub_825D2748, IngameAlertSubjectLine___MeShowNextSubject);

}  // namespace detip::native::ui
