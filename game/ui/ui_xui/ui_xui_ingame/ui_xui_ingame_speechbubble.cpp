// ui_xui_ingame_speechbubble, native: the speech bubble scenes over a talking character (the full and the small one),
// and the splash screen scene that shows a picture with a speech bubble under it.

#include <algorithm>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/db/db.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_speechbubble.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b1.h"

namespace detip::native::ui {

// The control's init block in a scene's init data is read as the control's own (XuiClass_SpeechBubble__OnInit), so the
// two names of it must agree word for word in either pointer mode.
static_assert(sizeof(XuiClass_SpeechBubbleInit_s) == sizeof(uiXuiSpeechBubbleInit_s));
static_assert(offsetof(XuiClass_SpeechBubbleInit_s, allShown) == offsetof(uiXuiSpeechBubbleInit_s, allShown) && offsetof(XuiClass_SpeechBubbleInit_s, allShownOwner) == offsetof(uiXuiSpeechBubbleInit_s, allShownContext));
static_assert(offsetof(XuiClass_SpeechBubbleInit_s, finished) == offsetof(uiXuiSpeechBubbleInit_s, finished) && offsetof(XuiClass_SpeechBubbleInit_s, finishedOwner) == offsetof(uiXuiSpeechBubbleInit_s, finishedContext));
static_assert(offsetof(XuiClass_SpeechBubbleInit_s, canFinish) == offsetof(uiXuiSpeechBubbleInit_s, mayFinish) && offsetof(XuiClass_SpeechBubbleInit_s, canFinishOwner) == offsetof(uiXuiSpeechBubbleInit_s, mayFinishContext));
static_assert(offsetof(XuiClass_SpeechBubbleInit_s, text) == offsetof(uiXuiSpeechBubbleInit_s, text) && offsetof(XuiClass_SpeechBubbleInit_s, mode) == offsetof(uiXuiSpeechBubbleInit_s, linesShown));

namespace {

// ---------------------------------------------------------------------------------------------------------------------
// SpeechBubble
// ---------------------------------------------------------------------------------------------------------------------

constexpr int32_t kSceneSpeechBubble = 70;
constexpr int32_t kSceneSpeechBubbleSmall = 71;
constexpr uint32_t kTransitionDefault = 2;  // the scene's +412 and +416 when made

constexpr uint32_t kModeSmall = 3;  // the control's mode in the small bubble
constexpr uint32_t kModeFull = 5;   // and in the full one

constexpr uint32_t kAbilityBack = 82;
constexpr uint32_t kAbilityB = 84;
constexpr uint32_t kAbilityA = 113;
constexpr uint32_t kActivitySpeech = 6;

constexpr uint32_t kResultA = 1;
constexpr uint32_t kResultB = 2;
constexpr uint32_t kResultBack = 3;  // also: destroyed, or no result
constexpr int32_t kControlShowing = 1;
constexpr int32_t kControlDone = 3;
constexpr int32_t kSceneClosed = 5;
constexpr uint32_t kNoScene = 0xFFFFFFFFu;

constexpr uint32_t kMsgStopAllSpeech = 167;
constexpr uint32_t kMsgAction = 295;
constexpr uint32_t kMsgTalkerGone = 523;
constexpr uint32_t kMsgProposeAlertsBarSwitch = 660;

// The talker's head locators, tried in turn.
constexpr uint32_t kLocatorHead = 5;
constexpr uint32_t kLocatorHeadSecond = 26;
constexpr uint32_t kLocatorHeadThird = 283;

constexpr const char* kOpenCue = "XACT_CUE_ALERTS_ALERT_SPEECHBUBBLEOPEN";  // 0x82158448
constexpr const char* kAidSpeechBubbleParams = "speechbubbleParams";        // 0x82158E10
constexpr const char16_t* kNoTransition = u"";                              // 0x82119F44

constexpr float kLowerOnFourByThree = 125.0f;     // 0x82161C9C
constexpr float kFourByThree = 1.33333337f;       // 0x821612E8 (0x3FAAAAAB)
constexpr double kAlmostHalf = 0.49999999;        // 0x821611A0 (0x3FDFFFFFF543388F)
constexpr double kTwoPi = 6.2831854820251465;     // 0x821612B0 (0x401921FB60000000)
constexpr float kRadiansToDegrees = 57.2957763f;  // 0x821614C4 (0x42652EE0)
constexpr float kFullTurn = 360.0f;               // 0x82161460
constexpr float kCanvasWidth = 1280.0f;           // the UI's canvas, the console's back buffer

// Native only: where in the small bubble's scene the middle of its balloon is, and the end of its pointer when it points
// straight down (aid_xuipackage_pinata_speechbubblesmall).
constexpr float kSmallMiddle = 143.0f;
constexpr float kSmallPointerEnd = 215.0f;

// Native only: how fast a long passing word goes by. The player does not turn its pages, so it scrolls sooner than a talk.
constexpr uiXuiSpeechBubbleParams_s kPassingWordPace = {.startShowTimeSecs = 2.5f, .endShowTimeSecs = 2.0f, .slowScrollSpeed = 2.0f, .fastScrollSpeed = 5.0f};

// The camera aspect that follows the display, and the 4:3 one.
constexpr uint32_t kAspectFollowDisplay = 3;
constexpr uint32_t kAspectFourByThree = 0;

// The yaw wrapped into one turn the way the bubble does it: -yaw in turns, less its nearest whole turn (rounded from
// half below), back in radians.
float WrapYaw(float yaw) {
  const float turns = -yaw * ml::kInverseTwoPi;
  const double whole = static_cast<double>(static_cast<float>(ml::fpu::ConvertToInt64(static_cast<double>(turns) - kAlmostHalf)));
  return static_cast<float>((static_cast<double>(turns) - whole) * kTwoPi);
}

// A speech bubble scene made for a scene id: XuiClass_Scene_Pinata's, with no pointer element yet and the default
// transitions.
int32_t CreateSpeechBubble(uiXuiHandle object, void** out, int32_t sceneId) {
  SpeechBubble_s* bubble = NewSceneInstance<SpeechBubble_s>(out);
  if (bubble == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&bubble->base, sceneId);
  bubble->base.scene.vtable = SpeechBubbleGetFuncs();
  bubble->bitsNBobs = 0;
  bubble->base.scene.unknown_19C = kTransitionDefault;
  bubble->base.scene.unknown_1A0 = kTransitionDefault;
  return BindSceneInstance(&bubble->base, object, out);
}

// Native only: whether it is the small bubble, a pinata's passing word (uiSpeechBubbleSmallOpen).
bool IsPassingWord(const SpeechBubble_s* self) {
  return self->base.scene.sceneId == kSceneSpeechBubbleSmall;
}

// Native only: the small bubble put over the point its talker's head is at on the canvas.
void PlaceOverHead(uiXuiHandle bubble, float x, float y) {
  const ml::mlVec place = {x - kSmallMiddle, std::max(y - kSmallPointerEnd, 0.0f), 0.0f};
  uiXuiElementSetPosition(bubble, &place);
}

// The bubble's control told a button ended the speech (its result), then either the active speech stopped (a bubble
// that handles stop talking) or the talker told to stop talking to the scene's owner. The message is answered.
void StopTalking(SpeechBubble_s* self, support::supportPinataMsgAction_s* msg, uint32_t result) {
  *XuiClass_SpeechBubbleGetResult(self->control) = result;
  if (self->handleStopTalking != 0) {
    XuiClass_SpeechBubble_s* control = self->control;
    *XuiClass_SpeechBubbleGetState(control) = kControlDone;
    *XuiClass_SpeechBubbleGetScrollPos(control) = 0.0f;
    SpeechBubble___MeStopActiveSpeech(self);
  } else {
    support::supportPinataMsg_Send_TalkToPlayerStop(self->talker, self->base.scene.owner);
  }
  msg->answer = 1;
}

// The speech activity ended when it is still on.
void ResetPlayerActivity(SpeechBubble_s* self) {
  if (self->playerActivityReset == 0) {
    support::supportPinataMsg_Send_SetPlayerActivity(kActivitySpeech, 0);
    self->playerActivityReset = 1;
  }
}

// The id of the focus manager's top entry (the last block of its stack), -1 when the stack is empty.
uint32_t FocusTop(const uiXuiScene_s* scene) {
  const ds::dsList_s* stack = scene->system->focusManager->focusStack;
  const uint8_t* top = stack->top;
  if (top == stack->base.get()) {
    return 0xFFFFFFFFu;
  }
  uint32_t id = 0;
  std::memcpy(&id, top - stack->blockSize, sizeof(id));
  return id;
}

// ---------------------------------------------------------------------------------------------------------------------
// SplashScreen
// ---------------------------------------------------------------------------------------------------------------------

constexpr int32_t kSceneSplashScreen = 120;
constexpr uint32_t kModeSplash = 10;
constexpr uint32_t kOpenCountSplash = 208;
constexpr uint32_t kOpenCountOtherPlayer = 212;
constexpr uint32_t kOpenCountThisPlayer = 216;
constexpr uint8_t kAnyUser = 255;

constexpr uint32_t kMsgCloseSplash = 245;
constexpr uint32_t kMsgCloseSplashForUsers = 246;

constexpr const char* kAidUiParams = "aid_misc_pinata_ui_params_cached_";  // 0x8214BC90
constexpr const char* kAidPipParams = "pipParams";                         // 0x82156F48
constexpr const char* kTagText = "text";                                   // 0x8210B468

// slw: 1 shifted left by the low six bits of n, 0 from 32 on.
uint32_t UserBit(uint32_t n) {
  const uint32_t shift = n & 0x3Fu;
  return shift > 31 ? 0u : 1u << shift;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// SpeechBubble
// ---------------------------------------------------------------------------------------------------------------------

// SpeechBubble's vtable (vtbl_SpeechBubble 0x82158E28, the small bubble's too): XuiClass_Scene_Pinata's with its init,
// destroy, tick, draw test, open, closing, transition end, a key up that lets nothing through (rex_Null) and game
// message handler.
const uiXuiSceneFuncs_s* SpeechBubbleGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return SpeechBubble__OnInit(reinterpret_cast<SpeechBubble_s*>(scene), static_cast<SpeechBubbleInit_s*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { SpeechBubble__OnDestroy(reinterpret_cast<SpeechBubble_s*>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { SpeechBubble__OnTick(reinterpret_cast<SpeechBubble_s*>(scene), seconds); };
    funcs->wantsRender = +[](uiXuiScene_s* scene) { return SpeechBubble__CanBeDrawn(reinterpret_cast<SpeechBubble_s*>(scene)); };
    funcs->onOpenStart = +[](uiXuiScene_s* scene) { SpeechBubble__OnOpenShow(reinterpret_cast<SpeechBubble_s*>(scene)); };
    funcs->onCloseStart = +[](uiXuiScene_s* scene, uint32_t back) { SpeechBubble__OnClosing(reinterpret_cast<SpeechBubble_s*>(scene), back); };
    funcs->onOpened = +[](uiXuiScene_s* scene) { SpeechBubble__OnTransToFinished(reinterpret_cast<SpeechBubble_s*>(scene)); };
    funcs->onNotifyKeyUp = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] uiXuiHandle object, [[maybe_unused]] uint32_t key, [[maybe_unused]] uint32_t user) { return 0u; };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { SpeechBubble__GameMessageHandler(reinterpret_cast<SpeechBubble_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

// SpeechBubble::CreateInstance(hObj, out): a new speech bubble (scene 70). S_OK, or E_OUTOFMEMORY.
int32_t SpeechBubble__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSpeechBubble(object, out, kSceneSpeechBubble);
}
DETIP_NATIVE(sub_826341C8, SpeechBubble__CreateInstance);

// SpeechBubbleSmall::CreateInstance(hObj, out): a new small speech bubble (scene 71, the bubble's vtable). S_OK, or
// E_OUTOFMEMORY.
int32_t SpeechBubbleSmall__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSpeechBubble(object, out, kSceneSpeechBubbleSmall);
}
DETIP_NATIVE(sub_82634250, SpeechBubbleSmall__CreateInstance);

// SpeechBubble::OnInit(this, init): the elements found and the init data taken over (talker, callback, speech,
// options); the talker's head locator found (5, else 26, else 283); the bubble placed (pointed at the talker or on its
// timeline frame) with the first quadrant's transitions; the bubble's control set up with the init's settings or the
// defaults; on the right edge when asked, lower on a 4:3 screen. Returns 1.
uint32_t SpeechBubble__OnInit(SpeechBubble_s* self, SpeechBubbleInit_s* init) {
  uiXuiScene_s* scene = &self->base.scene;
  uiXuiHandle text = 0;
  uiXuiElementGetChildById(scene->handle, u"bitsnbobs", &self->bitsNBobs);  // 0x82158BD8
  uiXuiElementGetChildById(scene->handle, u"text", &text);                  // 0x8214A220
  self->control = XuiClass_SpeechBubble__GetControlFromHandle(text);
  self->finished = init->finished;
  self->finishedContext = init->finishedContext;
  const uint32_t canGetFocus = init->canGetFocus;
  scene->takesFocus = canGetFocus;
  self->talker = init->talker;
  self->followTalker = init->followTalker;
  self->pointAtTalker = init->pointAtTalker;
  self->timelineFrame = init->timelineFrame;
  self->alignRight = init->alignRight;
  SpeechBubble__SetLeftStickVisual(self, canGetFocus);
  self->handleStopTalking = init->handleStopTalking;
  const uint32_t allowBack = init->allowBackButton;
  self->allowBackButton = allowBack;
  self->playerActivityReset = 1;
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityBack, allowBack);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityB, 0);
  avatar::avatarInst_s* talker = self->talker;
  self->locator = avatar::avatarModelLocatorGetFirst(talker, kLocatorHead);
  if (self->locator == nullptr) {
    self->locator = avatar::avatarModelLocatorGetFirst(talker, kLocatorHeadSecond);
  }
  if (self->locator == nullptr) {
    self->locator = avatar::avatarModelLocatorGetFirst(talker, kLocatorHeadThird);
  }
  if (self->pointAtTalker != 0 && self->timelineFrame == -1) {
    SpeechBubble___MeUpdatePosToSuitTalker(self);
  } else {
    const int32_t frame = self->timelineFrame;
    uiXuiElementPlayTimeline(self->bitsNBobs, frame, frame, frame, 1, 0);
  }
  SpeechBubble__SetupTransitions(self, 0);
  init->control.mode = scene->sceneId == kSceneSpeechBubbleSmall ? kModeSmall : kModeFull;
  const void* params = init->params;
  if (init->hasParams == 0) {
    init->control.finished = nullptr;
    init->control.allShown = nullptr;
    params = uiGetSpeechBubbleDefaultParams();
  }
  XuiClass_SpeechBubble__OnInit(self->control, &init->control, params);
  pinataactor::pinataactorSpeechPhrase_s* phrase = init->phrase;
  const int32_t alignRight = self->alignRight;
  self->oldPhrase = nullptr;
  self->canPlayAudio = 0;
  self->phrase = phrase;
  self->speechDone = 0;
  self->waitingToSpeak = 0;
  const uiXuiSystem_s* system = scene->system;
  self->ownerScene = system->scene;
  // Native: the bubble points at its talker's pixel in canvas units (_MeUpdatePosToSuitTalker), so it is anchored as UI
  // placed over the world is.
  uiXuiElementSetPlacedOverWorld(scene->handle);
  ml::mlVec position;
  if (alignRight != 0) {
    float width = 0.0f;
    float height = 0.0f;
    uiXuiElementGetPosition(scene->handle, &position);
    uiXuiElementGetBounds(scene->handle, &width, &height);
    // The original takes the back buffer's width, the canvas's on the console; natively the frame is the window's size.
    const float screenWidth = kCanvasWidth;
    position.x = screenWidth - width - position.x;
    uiXuiElementSetPosition(scene->handle, &position);
  }
  if (video::videoMainIsWideScreen() == 0) {
    uiXuiElementGetPosition(scene->handle, &position);
    position.y += kLowerOnFourByThree;
    uiXuiElementSetPosition(scene->handle, &position);
  }
  return 1;
}
DETIP_NATIVE(sub_826342D8, SpeechBubble__OnInit);

// SpeechBubble::OnDestroy(this): the finished callback told 3 (destroyed) when there is one, the speech activity ended
// when not yet, all speech stopped and the owner scene let go.
void SpeechBubble__OnDestroy(SpeechBubble_s* self) {
  if (self->finished != nullptr) {
    self->finished(self->finishedContext, kResultBack);
    self->finished = nullptr;
  }
  ResetPlayerActivity(self);
  SpeechBubble___MeStopAllSpeech(self);
  self->ownerScene = nullptr;
}
DETIP_NATIVE(sub_82634560, SpeechBubble__OnDestroy);

// SpeechBubble::SetLeftStickVisual(this, on): the "text" child's visual, with or without the left stick hint.
void SpeechBubble__SetLeftStickVisual(SpeechBubble_s* self, uint32_t on) {
  uiXuiHandle text = 0;
  uiXuiElementGetChildById(self->base.scene.handle, u"text", &text);  // 0x8214A220
  const char16_t* visual = on != 0 ? u"speechbubble_text_html" : u"speechbubble_text_html_no_left_stick";  // 0x82158BEC, 0x82158C20
  XuiClass_Scene___MeSetProperty(&self->base.scene, text, u"Visual", visual);  // 0x8214B3B0
}
DETIP_NATIVE(sub_826345E0, SpeechBubble__SetLeftStickVisual);

// SpeechBubble::OnOpenShow(this): the opening cue played in the xui system's scene at full volume, the speech activity
// started (to be reset), no audio yet, then the scene's own open.
void SpeechBubble__OnOpenShow(SpeechBubble_s* self) {
  char cue[128] = {};
  std::memcpy(cue, kOpenCue, std::strlen(kOpenCue) + 1);
  app::appScene_s* sound = uiXuiSystemGetSceneWorkspace(self->base.scene.system, 0);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(sound, &token, nullptr, nullptr, 1.0f);
  // Native: the player does not talk with a pinata that says a word in passing.
  if (!IsPassingWord(self)) {
    support::supportPinataMsg_Send_SetPlayerActivity(kActivitySpeech, 1);
    self->playerActivityReset = 0;
  }
  self->canPlayAudio = 0;
  XuiClass_Scene__OnOpenShow(&self->base.scene);
}
DETIP_NATIVE(sub_82634660, SpeechBubble__OnOpenShow);

// SpeechBubble::OnClosing(this, back): the speech activity ended when not yet, the active speech stopped, no audio, and
// the scene's id taken out of the focus manager when it took the focus.
void SpeechBubble__OnClosing(SpeechBubble_s* self, [[maybe_unused]] uint32_t back) {
  ResetPlayerActivity(self);
  SpeechBubble___MeStopActiveSpeech(self);
  uiXuiScene_s* scene = &self->base.scene;
  self->canPlayAudio = 0;
  self->speechDone = 0;
  const uint32_t canGetFocus = scene->takesFocus;
  if (canGetFocus != 0 && scene->focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
    scene->focusGiven = 0;
  }
}
DETIP_NATIVE(sub_82634710, SpeechBubble__OnClosing);

// SpeechBubble::_MeUpdatePosToSuitTalker(this): the bubble pointed at its talker's head (or at the fixed screen position
// the scene keeps, which then takes the head's): shown while the head is on screen and hidden when it is not, the yaw
// from the head to the bubble's centre turned into a timeline frame of 0 to 360 degrees. Returns the frame.
int32_t SpeechBubble___MeUpdatePosToSuitTalker(SpeechBubble_s* self) {
  uiXuiScene_s* scene = &self->base.scene;
  avatar::avatarInst_s* talker = self->talker;
  model::modelInst_s* model = talker->_model.draw;
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  ml::mlVec position;
  db::dbLocatorGetPosition(self->locator, &talker->_mtx.basis, pose, &position);
  float width = 0.0f;
  float height = 0.0f;
  uiXuiElementGetBounds(scene->handle, &width, &height);
  float yaw = 0.0f;
  ml::mlVec target = {};
  if (scene->rendersToTexture == 0) {
    uint32_t onScreen = 0;
    support::supportCamMapPosToCanvas(&position, &target.x, &onScreen, 1);
    const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
    uint32_t aspect = camera->virtCam->aspectType;
    if (aspect == kAspectFollowDisplay) {
      aspect = camera->viewportAspect;
    }
    const float y = aspect == kAspectFourByThree ? target.y * kFourByThree : target.y;
    if (onScreen != 0) {
      if (uiXuiElementIsShown(scene->handle) == 0) {
        uiXuiElementSetShow(scene->handle, 1);
      }
      if (IsPassingWord(self)) {
        PlaceOverHead(scene->handle, target.x, y);
      }
      position = {target.x, 0.0f, y};
      ml::mlVec bubble;
      uiXuiElementGetPosition(scene->handle, &bubble);
      target = {width * 0.5f + bubble.x, 0.0f, height * 0.5f + bubble.y};
      float raw = 0.0f;
      ml::mlVecGetYawTo(&position, &target, &raw);
      yaw = WrapYaw(raw);
    } else if (uiXuiElementIsShown(scene->handle) != 0) {
      uiXuiElementSetShow(scene->handle, 0);
    }
  } else {
    target = {scene->unknown_1A4 - width * 0.5f, scene->unknown_1A8 - height * 0.5f, scene->unknown_1AC};
    float raw = 0.0f;
    ml::mlVecGetYawTo(&position, &target, &raw);
    scene->unknown_1A4 = position.x;
    scene->unknown_1A8 = position.y;
    scene->unknown_1AC = position.z;
    yaw = WrapYaw(raw);
  }
  const float degrees = yaw * kRadiansToDegrees;
  const float clamped = std::min(std::max(0.0f, degrees), kFullTurn);
  const int32_t frame = ml::fpu::ConvertToInt32TowardZero(clamped);
  uiXuiElementPlayTimeline(self->bitsNBobs, frame, frame, frame, 1, 0);
  return frame;
}
DETIP_NATIVE(sub_826347A0, SpeechBubble___MeUpdatePosToSuitTalker);

// SpeechBubble::SetupTransitions(this, quadrant): the scene's four transition properties set to the quadrant's pair of
// speech bubble transitions (none for a quadrant past 3).
void SpeechBubble__SetupTransitions(SpeechBubble_s* self, uint32_t quadrant) {
  const char16_t* to = kNoTransition;
  const char16_t* from = kNoTransition;
  switch (quadrant) {
    case 0:
      to = u"trans_to_speechbubble3";      // 0x82158CD0
      from = u"trans_from_speechbubble3";  // 0x82158D00
      break;
    case 1:
      to = u"trans_to_speechbubble4";      // 0x82158D34
      from = u"trans_from_speechbubble4";  // 0x82158D64
      break;
    case 2:
      to = u"trans_to_speechbubble2";      // 0x82158C6C
      from = u"trans_from_speechbubble2";  // 0x82158C9C
      break;
    case 3:
      to = u"trans_to_speechbubble1";      // 0x82158D98
      from = u"trans_from_speechbubble1";  // 0x82158DC8
      break;
    default:
      break;
  }
  uiXuiScene_s* scene = &self->base.scene;
  XuiClass_Scene___MeSetProperty(scene, scene->handle, u"TransTo", to);            // 0x821580F8
  XuiClass_Scene___MeSetProperty(scene, scene->handle, u"TransBackTo", to);        // 0x82158108
  XuiClass_Scene___MeSetProperty(scene, scene->handle, u"TransFrom", from);        // 0x82158DFC
  XuiClass_Scene___MeSetProperty(scene, scene->handle, u"TransBackFrom", from);    // 0x8214F5F0
}
DETIP_NATIVE(sub_82634A58, SpeechBubble__SetupTransitions);

// SpeechBubble::_MeStopActiveSpeech(this): the old phrase released when there is one, else the current one.
void SpeechBubble___MeStopActiveSpeech(SpeechBubble_s* self) {
  if (self->oldPhrase != nullptr) {
    pinataactor::pinataactorSpeechPhraseRelease(self->oldPhrase);
    self->oldPhrase = nullptr;
    return;
  }
  if (self->phrase != nullptr) {
    pinataactor::pinataactorSpeechPhraseRelease(self->phrase);
    self->phrase = nullptr;
  }
}
DETIP_NATIVE(sub_82634B60, SpeechBubble___MeStopActiveSpeech);

// SpeechBubble::_MeStopAllSpeech(this): both phrases released.
void SpeechBubble___MeStopAllSpeech(SpeechBubble_s* self) {
  if (self->phrase != nullptr) {
    pinataactor::pinataactorSpeechPhraseRelease(self->phrase);
    self->phrase = nullptr;
  }
  if (self->oldPhrase != nullptr) {
    pinataactor::pinataactorSpeechPhraseRelease(self->oldPhrase);
    self->oldPhrase = nullptr;
  }
}
DETIP_NATIVE(sub_82634BD0, SpeechBubble___MeStopAllSpeech);

// SpeechBubble::GameMessageHandler(this, msg): a button action (295: back 82, B 84, A 113) ends the speech with its
// result; 167 stops all speech; 523 for the talker closes the bubble; a 660 query while the bubble has the focus is
// turned down.
void SpeechBubble__GameMessageHandler(SpeechBubble_s* self, obj::objMsg_s* msg) {
  if (static_cast<int32_t>(msg->id) > static_cast<int32_t>(kMsgTalkerGone)) {
    if (msg->id == kMsgProposeAlertsBarSwitch) {
      support::supportPinataMsgProposeAlertsBarSwitch_s* propose = reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg);
      if (propose->a != 0 && uiXuiElementTreeHasFocus(self->base.scene.handle) != 0) {
        propose->accepted = 0;
      }
    }
    return;
  }
  if (msg->id == kMsgTalkerGone) {
    if (self->talker == reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar) {
      XuiClass_Scene__Close(&self->base.scene);
      self->talker = nullptr;
    }
    return;
  }
  if (msg->id == kMsgStopAllSpeech) {
    SpeechBubble___MeStopAllSpeech(self);
    return;
  }
  // Native: a passing word leaves the buttons to the game.
  if (msg->id != kMsgAction || IsPassingWord(self)) {
    return;
  }
  support::supportPinataMsgAction_s* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  if (action->action == nullptr) {
    return;
  }
  switch (action->action->action) {
    case kAbilityBack:
      StopTalking(self, action, kResultBack);
      break;
    case kAbilityB:
      StopTalking(self, action, kResultB);
      break;
    case kAbilityA:
      StopTalking(self, action, kResultA);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82634C30, SpeechBubble__GameMessageHandler);

// SpeechBubble::OnTick(this, seconds): a phrase waiting for its audio starts speaking (the old one released); while the
// scene has the focus (or takes none) and is not closed, the control and the phrase tick, and once the phrase's audio is
// over and the speech done the finished callback is told the control's result; a following bubble then moves with its
// talker.
void SpeechBubble__OnTick(SpeechBubble_s* self, float seconds) {
  uiXuiScene_s* scene = &self->base.scene;
  if (self->canPlayAudio != 0 && self->waitingToSpeak != 0) {
    if (self->oldPhrase != nullptr) {
      pinataactor::pinataactorSpeechPhraseRelease(self->oldPhrase);
      self->oldPhrase = nullptr;
    }
    if (self->phrase != nullptr) {
      pinataactor::pinataactorSpeechPhraseStartSpeaking(self->phrase, self->talker, 0);
    }
    self->speechDone = 0;
    self->waitingToSpeak = 0;
  }
  bool tick = true;
  if (scene->takesFocus != 0) {
    tick = FocusTop(scene) == scene->id;
  }
  if (tick && scene->state != kSceneClosed) {
    XuiClass_SpeechBubble__OnTick(self->control, seconds);
    if (self->phrase != nullptr) {
      pinataactor::pinataactorSpeechPhraseTick(self->phrase, seconds);
      pinataactor::pinataactorSpeechPhrase_s* phrase = self->oldPhrase;
      if (phrase == nullptr) {
        phrase = self->phrase;
      }
      if (phrase == nullptr || pinataactor::pinataactorSpeechPhraseIsAudioActive(phrase) == 0) {
        if (self->speechDone != 0 && self->finished != nullptr) {
          self->finished(self->finishedContext, *XuiClass_SpeechBubbleGetResult(self->control));
          self->finished = nullptr;
          *XuiClass_SpeechBubbleGetResult(self->control) = kResultBack;
        }
      }
    }
  }
  if (self->talker != nullptr && self->followTalker != 0) {
    SpeechBubble___MeUpdatePosToSuitTalker(self);
  }
}
DETIP_NATIVE(sub_82634DF8, SpeechBubble__OnTick);

// SpeechBubble::OnTransToFinished(this): the bubble's control shown, audio may play and the speech may start, the
// scene at full scale.
void SpeechBubble__OnTransToFinished(SpeechBubble_s* self) {
  *XuiClass_SpeechBubbleGetState(self->control) = kControlShowing;
  self->canPlayAudio = 1;
  const ml::mlVec scale = {1.0f, 1.0f, 1.0f};
  self->waitingToSpeak = 1;
  CXuiElement__SetScale(&self->base.scene.handle, &scale);
}
DETIP_NATIVE(sub_82634F80, SpeechBubble__OnTransToFinished);

// SpeechBubble::CanBeDrawn(this): not while the front buffer has users.
uint32_t SpeechBubble__CanBeDrawn([[maybe_unused]] SpeechBubble_s* self) {
  return render::renderGetFrontBufferBusy() > 0 ? 0u : 1u;
}
DETIP_NATIVE(sub_82634FD0, SpeechBubble__CanBeDrawn);

// uiXuiIngameSpeechBubbleRegisterClasses(): the SpeechBubble and SpeechBubbleSmall scene classes registered, then the
// default speech bubble settings (the "speechbubbleParams" asset, its record uiXuiSpeechBubbleParams_s) copied out and
// the asset closed.
void uiXuiIngameSpeechBubbleRegisterClasses() {
  RegisterSceneClass(u"SpeechBubble", SpeechBubble__CreateInstance);            // 0x82131A78
  RegisterSceneClass(u"SpeechBubbleSmall", SpeechBubbleSmall__CreateInstance);  // 0x82158BB4
  uint8_t aid[8] = {};
  game::gameAssetRefGetAid(kAidSpeechBubbleParams, aid);
  const auto* params = static_cast<const uiXuiSpeechBubbleParams_s*>(asset::assetManOpen_821D1CD0(aid));
  uint8_t* defaults = uiGetSpeechBubbleDefaultParams();
  std::memcpy(defaults, params, sizeof(uiXuiSpeechBubbleParams_s));
  asset::assetManCloseData(params);
}
DETIP_NATIVE(sub_82634FF8, uiXuiIngameSpeechBubbleRegisterClasses);

uint32_t uiSpeechBubbleSmallOpen(avatar::avatarInst_s* talker, const char16_t* text) {
  uiXuiSystem_s* const system = uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return 0;
  }
  SpeechBubbleInit_s init = {};
  init.talker = talker;
  init.followTalker = 1;
  init.pointAtTalker = 1;
  init.timelineFrame = -1;
  init.handleStopTalking = 1;
  init.control.text = text;
  init.hasParams = 1;
  static_assert(sizeof(kPassingWordPace) == sizeof(init.params));
  std::memcpy(init.params, &kPassingWordPace, sizeof(init.params));
  return uiXuiSystemOpenScene(system, kSceneSpeechBubbleSmall, &init, uiSystemInstGetUserIndex(), nullptr, 0, kNoScene, 0, 0, 0, 0);
}

void uiSpeechBubbleSmallClose(uint32_t scene) {
  uiXuiSystem_s* const system = uiSystemInstGetXuiSystem();
  const uiXuiHandle handle = system != nullptr ? uiXuiHandleManagerGetObj(system->handleManager, scene) : 0;
  if (uiXuiHandleIsValid(handle) == 0) {
    return;
  }
  SpeechBubble_s* const bubble = reinterpret_cast<SpeechBubble_s*>(XuiClass_Scene__GetObjectFromHandle(handle));
  if (bubble != nullptr && IsPassingWord(bubble)) {
    bubble->talker = nullptr;
    XuiClass_Scene__Close(&bubble->base.scene);
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// SplashScreen
// ---------------------------------------------------------------------------------------------------------------------

// SplashScreen's vtable (0x82158F28): XuiClass_Scene_Pinata's with its init, destroy, tick and game message handler.
const uiXuiSceneFuncs_s* SplashScreenGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return SplashScreen__OnInit(reinterpret_cast<SplashScreen_s*>(scene), static_cast<const uint32_t*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { SplashScreen__OnDestroy(reinterpret_cast<SplashScreen_s*>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { SplashScreen__OnTick(reinterpret_cast<SplashScreen_s*>(scene), seconds); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { SplashScreen__GameMessageHandler(reinterpret_cast<SplashScreen_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

// SplashScreen::CreateInstance(hObj, out): a new splash screen (scene 120). S_OK, or E_OUTOFMEMORY.
int32_t SplashScreen__CreateInstance(uiXuiHandle object, void** out) {
  SplashScreen_s* splash = NewSceneInstance<SplashScreen_s>(out);
  if (splash == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&splash->base, kSceneSplashScreen);
  splash->base.scene.vtable = SplashScreenGetFuncs();
  return BindSceneInstance(&splash->base, object, out);
}
DETIP_NATIVE(sub_82635190, SplashScreen__CreateInstance);

// SplashScreen::OnInit(this, init): the picture of the init's index opened from the scene's cached params and shown,
// the speech bubble under it set up with its text (with the pip settings, mode 10), the back button taken away when the
// ui says so (else the scene timer paused), and the open scene counters raised (for this or the other player). Returns
// 1.
uint32_t SplashScreen__OnInit(SplashScreen_s* self, const uint32_t* init) {
  uiXuiScene_s* scene = &self->base.scene;
  uiXuiHandle image = 0;
  uiXuiHandle text = 0;
  const auto* params = static_cast<const uiSplashScreenParams_s*>(XuiClass_Scene_Pinata__MeGetDefaultResource(&self->base, scene->sceneId, kAidUiParams));
  self->texture = asset::assetManOpen_821D1CD0(params->pictures[init[0]]);
  uiXuiElementGetChildById(scene->handle, u"image", &image);  // 0x82158F18
  uiXuiSystemImageElementSetTexture(image, self->texture);
  uiXuiElementGetChildById(scene->handle, u"text", &text);  // 0x8214A220
  self->control = XuiClass_SpeechBubble__GetControlFromHandle(text);
  XuiClass_SpeechBubbleInit_s bubble;
  gl::glMemClear1(&bubble, 0, sizeof(bubble));
  bubble.mode = kModeSplash;
  uint8_t aid[8] = {};
  game::gameAssetRefGetAid(kAidPipParams, aid);
  const void* pipParams = asset::assetManOpen_821D1CD0(aid);
  char id[160] = {};
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(&self->base, id);
  const void* locText = XuiClass_Scene_Pinata__GetStaticTextLoctext(scene->desc.package, reinterpret_cast<const uint8_t*>(id));
  bubble.text = uiLocTextPinataGetParsedTextFromOpenAsset(locText, kTagText, uiSplashScreenGetTextTag(init[0]), nullptr);
  XuiClass_SpeechBubble__OnInit(self->control, &bubble, pipParams);
  asset::assetManCloseData(pipParams);
  int32_t noInput = uiSystemInstGetSplashNoInput();
  if (noInput != 0) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityBack, 0);
    noInput = uiSystemInstGetSplashNoInput();
  }
  uiStateRaiseOpenCounts(kOpenCountSplash);
  uint32_t counter = kOpenCountThisPlayer;
  if (scene->user != kAnyUser && uiSystemInstGetUserIndex() != scene->user) {
    self->base.localPlayer = 1;
    counter = kOpenCountOtherPlayer;
  }
  uiStateRaiseOpenCounts(counter);
  if (noInput == 0) {
    scene->pauseSceneTimer = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_82635208, SplashScreen__OnInit);

// SplashScreen::OnDestroy(this): the picture closed and the open scene counters lowered.
void SplashScreen__OnDestroy(SplashScreen_s* self) {
  asset::assetManCloseData(self->texture);
  self->texture = nullptr;
  uiStateLowerOpenCounts(kOpenCountSplash);
  uiStateLowerOpenCounts(self->base.localPlayer != 0 ? kOpenCountOtherPlayer : kOpenCountThisPlayer);
}
DETIP_NATIVE(sub_82635418, SplashScreen__OnDestroy);

// SplashScreen::OnTick(this, seconds): the speech bubble ticks.
void SplashScreen__OnTick(SplashScreen_s* self, float seconds) {
  XuiClass_SpeechBubble__OnTick(self->control, seconds);
}
DETIP_NATIVE(sub_82635510, SplashScreen__OnTick);

// SplashScreen::GameMessageHandler(this, msg): 245 with a word set, or 246 naming this user's bit, closes the splash
// screen; then the scene's handling.
void SplashScreen__GameMessageHandler(SplashScreen_s* self, obj::objMsg_s* msg) {
  const uint32_t value = reinterpret_cast<support::supportPinataMsgWord_s*>(msg)->value;
  bool close = false;
  if (msg->id == kMsgCloseSplash) {
    close = value != 0;
  } else if (msg->id == kMsgCloseSplashForUsers) {
    close = (UserBit(uiSystemInstGetUserIndex()) & value) != 0;
  }
  if (close) {
    XuiClass_Scene__Close(&self->base.scene);
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_82635518, SplashScreen__GameMessageHandler);

}  // namespace detip::native::ui
