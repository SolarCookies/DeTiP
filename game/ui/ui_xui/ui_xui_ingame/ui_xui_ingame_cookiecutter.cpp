// ui_xui_ingame_cookiecutter, native: the cookie cutter tool's scene (CookieCutterUI, scene 9: a shape menu and a size
// bar nested in it), and the show judge's animated card (ShowJudge, scene 100) and queue (ShowJudgeQueue, scene 99) the
// link placed beside it.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor_cookiecutter.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_cookiecutter.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_cookiecutter_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kShowJudgeQueueScene = 99;
constexpr uint32_t kShowJudgeScene = 100;
constexpr uint32_t kCookieCutterUIScene = 9;
constexpr uint32_t kShapeMenuScene = 10;
constexpr uint32_t kSizebarScene = 11;

// The judges' tags start here; their names (0x82BF7F58) make the card textures' aids with the seven texture names
// (0x82BF7FF4).
constexpr uint32_t kFirstJudge = 382;
constexpr const char* kJudgeNames[] = {
    "weedling", "leafos", "ivor", "storkos", "sprinkling", "seedos", "bart", "diggerling", "ruffian3", "ruffian1",
    "ruffian2", "ruffian4", "doc", "petula", "", "gatherling", "watchling", "nightwatchling", "jardiniero", "willy",
    "dastardos", "pester", "arfur", "costalot", "fannie", "gretchum", "langston", "", "", "chewdini",
    "sahari", "sparcticus", "maxime", "nanaurf", "jeffe", "babochka", "eddie", "bamaracus", "loather",
};
constexpr const char* kJudgeTextureNames[kShowJudgeTextures] = {"intro", "nay", "shrug", "think", "wait", "yay", "black"};

// The card visual's start and end labels of the states 1 to 11 (0x82BA13C8).
struct uiShowJudgeRange_s {
  const char16_t* start;
  const char16_t* end;
};
constexpr uiShowJudgeRange_s kStateRanges[] = {
    {u"Grow", u"EndGrow"},
    {u"Idle", u"EndIdle"},
    {u"Ponder", u"EndPonder"},
    {u"PonderLoop", u"EndPonderLoop"},
    {u"DecisionGood", u"EndDecisionGood"},
    {u"DecisionGoodLoop", u"EndDecisionGoodLoop"},
    {u"DecisionNeutral", u"EndDecisionNeutral"},
    {u"DecisionNeutralLoop", u"EndDecisionNeutralLoop"},
    {u"DecisionBad", u"EndDecisionBad"},
    {u"DecisionBadLoop", u"EndDecisionBadLoop"},
    {u"Leave", u"EndLeave"},
};
constexpr int32_t kLastState = 11;

// The queue visual's labels for a judge (0x82BA1420): its shuffle in, the shuffle's end, its going and the going's end.
constexpr const char16_t* kQueueShuffle = u"Judge%iShuffle";
constexpr const char16_t* kQueueShuffleEnd = u"EndJudge%iShuffle";
constexpr const char16_t* kQueueGoEnd = u"EndJudge%iGo";
constexpr uint32_t kQueueLabelChars = 20;

constexpr const char16_t* kEnd = u"_End_";

// The cookie cutter's three shapes (0x820E8B98, 128 bytes apart).
constexpr const char* kShapeAids[kCookieCutterShapes] = {
    "aid_texture_pinata_ui_cookiecutter_circle",
    "aid_texture_pinata_ui_cookiecutter_square",
    "aid_texture_pinata_ui_cookiecutter_triangle",
};

// A judge's camera shake: its power and decay (0x82152408, 0x8204CCD0).
constexpr float kShakePower = 8.0f;
constexpr float kShakeDecay = 0.8f;

uiXuiClassStatics_s g_showJudgeQueueClass;  // 0x83D1FAFC, 0x83D1FAF8
uiXuiClassStatics_s g_showJudgeClass;       // 0x83D1FAF4, 0x83D1FAF0
uiXuiClassStatics_s g_cookieCutterUIClass;  // 0x83D1FB04, 0x83D1FB00
uiXuiClassStatics_s g_shapeMenuClass;       // 0x83D1FB14, 0x83D1FB10
uiXuiClassStatics_s g_sizebarClass;         // 0x83D1FB0C, 0x83D1FB08

// The scene's owner, handed to the show's callbacks.
void* OwnerOf(uiXuiScenePinata_s* scene) {
  return scene->scene.owner.get();
}

// The name of the named frame the timeline is at (the entry before its last named frame's index, as the original reads
// it).
const char16_t* CurrentFrameName(const uiXuiTimeline_s* timeline, int32_t current) {
  return uiXuiTimelineGetNamedFrame(timeline, static_cast<uint32_t>(current - 1))->name;
}

// The visual of a scene's control (attached first when it has none), and the visual's timeline into `timeline`.
uiXuiHandle VisualWithTimeline(uiXuiHandle* control, Ptr<uiXuiTimeline_s>* timeline) {
  uiXuiHandle visual = 0;
  if (uiXuiControlGetVisual(*control, &visual) < 0) {
    CXuiControl__AttachVisual(control);
    uiXuiControlGetVisual(*control, &visual);
  }
  uiXuiTimeline_s* found = nullptr;
  CXuiElement__GetTimeline(&visual, &found);
  *timeline = found;
  return visual;
}

// An image element cleared: the shared text buffer emptied and given as its path.
void ClearImagePath(uiXuiHandle element) {
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  uiXuiImageElementSetImagePath(element, text);
}

// An open texture closed and its slot cleared, when there is one.
void CloseTexture(Ptr<void>* texture) {
  if (*texture != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(texture->get()));
    *texture = nullptr;
  }
}

// A judge's camera shake on the ui system's scene.
void ShakeCamera() {
  cam::camShake_s* shake = cam::camShakeAlloc(uiSystemInstGetScene(), 0);
  shake->power = kShakePower;
  shake->decay = kShakeDecay;
}

// The card's event callback told (owner, judge, event), when it is set.
void NotifyEvent(uiShowJudge_s* self, uint32_t event) {
  if (self->eventCallback != nullptr) {
    self->eventCallback(OwnerOf(&self->scene), self->judge, event);
  }
}

// The judge image's texture of the state and the visual's range of the state played ("_End_" for state 0).
void ShowCard(uiShowJudge_s* self) {
  const void* texture = nullptr;
  switch (static_cast<uint32_t>(self->state) - 1u) {
    case 0:
    case 10:
      texture = self->textures[kShowJudgeTextureWait];
      break;
    case 1:
      texture = self->textures[kShowJudgeTextureIntro];
      break;
    case 2:
    case 3:
    case 4:
    case 6:
    case 8:
      texture = self->textures[kShowJudgeTextureThink];
      break;
    case 5:
      texture = self->textures[kShowJudgeTextureYay];
      break;
    case 7:
      texture = self->textures[kShowJudgeTextureShrug];
      break;
    case 9:
      texture = self->textures[kShowJudgeTextureNay];
      break;
    default:
      break;
  }
  uiXuiSystemImageElementSetTexture(self->judgeImage, texture);
  const int32_t state = self->state;
  if (state == 0) {
    uiXuiControlPlayVisualRangeEx(self->scene.scene.handle, kEnd, nullptr, kEnd, 1);
    return;
  }
  const uiShowJudgeRange_s& range = kStateRanges[state - 1];
  uiXuiControlPlayVisualRangeEx(self->scene.scene.handle, range.start, nullptr, range.end, 1);
}

// A state change told (the state callback with the state) and shown.
void ShowState(uiShowJudge_s* self) {
  if (self->stateCallback != nullptr) {
    self->stateCallback(OwnerOf(&self->scene), self->judge, static_cast<uint32_t>(self->state));
  }
  ShowCard(self);
}

// A named frame of a state reached: the judge image switched to a texture, the camera shaken unless it is leaving, and
// the event told.
void SwitchTexture(uiShowJudge_s* self, uint32_t texture, bool shake, uint32_t event) {
  uiXuiSystemImageElementSetTexture(self->judgeImage, self->textures[texture]);
  if (shake) {
    ShakeCamera();
  }
  NotifyEvent(self, event);
}

// A label of the queue visual for a judge printed into `out` (kQueueLabelChars characters).
void PrintLabel(char16_t* out, const char16_t* format, int32_t judge) {
  gl::glStringUnicodePrintf(out, kQueueLabelChars, format, judge);
}

const uiXuiSceneFuncs_s* ShowJudgeVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return ShowJudge__OnInit(SceneAs<uiShowJudge_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { ShowJudge__OnDestroy(SceneAs<uiShowJudge_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float) { ShowJudge__OnTick(SceneAs<uiShowJudge_s>(scene)); };
    table.onNamedFrameStart = +[](uiXuiScene_s* scene, const char16_t*) { return ShowJudge__OnTimelineEnd(SceneAs<uiShowJudge_s>(scene)); };
  });
}

const uiXuiSceneFuncs_s* ShowJudgeQueueVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return ShowJudgeQueue__OnInit(SceneAs<uiShowJudgeQueue_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { ShowJudgeQueue__OnDestroy(scene); };
    table.onTick = +[](uiXuiScene_s* scene, float) { ShowJudgeQueue__OnTick(SceneAs<uiShowJudgeQueue_s>(scene)); };
    table.onNamedFrameStart = +[](uiXuiScene_s* scene, const char16_t*) { return ShowJudgeQueue__OnTimelineEnd(SceneAs<uiShowJudgeQueue_s>(scene)); };
  });
}

// vtbl_CookieCutterShapeMenu: the scrolly list's table with the shape menu's init.
const uiXuiSceneFuncs_s* ShapeMenuVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClassPinataScrollyListGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return CookieCutterShapeMenu__OnInit(reinterpret_cast<uiXuiScrollyList_s*>(scene), init); };
  });
}

// vtbl_CookieCutterUI: the pinata scene's table with the cookie cutter's init and destroy.
const uiXuiSceneFuncs_s* CookieCutterUIVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return CookieCutterUI__OnInit(SceneAs<uiCookieCutterUI_s>(scene), static_cast<const uiCookieCutterUIInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { CookieCutterUI__OnDestroy(SceneAs<uiCookieCutterUI_s>(scene)); };
  });
}

// The object of a nested scene's id: its handle from the xui system's handle manager, then its object of the class.
void* NestedObject(uiCookieCutterUI_s* self, uint32_t nested, uiXuiClassStatics_s& statics, const char16_t* name) {
  const uiXuiHandle handle = uiXuiHandleManagerGetObj(self->scene.scene.system->handleManager, nested);
  return ObjectOfClass(handle, statics, name, u"XuiScene");
}

}  // namespace

// ShowJudgeQueue::CreateInstance(handle, out): a new judge queue (scene 99) without images yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t ShowJudgeQueue__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiShowJudgeQueue_s>(object, out, kShowJudgeQueueScene, ShowJudgeQueueVtable(), [](uiShowJudgeQueue_s* queue) {
    for (uiXuiHandle& image : queue->images) {
      image = 0;
    }
  });
}
DETIP_NATIVE(sub_825FD670, ShowJudgeQueue__CreateInstance);

// ShowJudge::CreateInstance(handle, out): a new judge card (scene 100) without its image and name yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t ShowJudge__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiShowJudge_s>(object, out, kShowJudgeScene, ShowJudgeVtable(), [](uiShowJudge_s* card) {
    card->judgeImage = 0;
    card->judgeName = 0;
  });
}
DETIP_NATIVE(sub_825FD6F8, ShowJudge__CreateInstance);

// ShowJudgeQueue::OnInit(this): the five judges set to 1, no card, judge or callback; the visual (attached first when
// there is none), its timeline and the five images of "judge_group" found and cleared; the queue released and its
// visual played to its end. Returns 1.
uint32_t ShowJudgeQueue__OnInit(uiShowJudgeQueue_s* self) {
  uiXuiHandle group = 0;
  self->judges[0] = 1;
  self->card = nullptr;
  self->nextJudge = 0;
  self->currentJudge = -1;
  self->lastFrame = -1;
  self->callback = nullptr;
  self->judges[1] = 1;
  self->judges[2] = 1;
  self->judges[3] = 1;
  self->judges[4] = 1;
  const uiXuiHandle visual = VisualWithTimeline(&self->scene.scene.handle, &self->timeline);
  uiXuiElementGetChildById(visual, u"judge_group", &group);
  constexpr const char16_t* kImageIds[kShowJudgeQueueSize] = {u"0", u"1", u"2", u"3", u"4"};
  for (uint32_t i = 0; i < kShowJudgeQueueSize; ++i) {
    uiXuiElementGetChildById(group, kImageIds[i], &self->images[i]);
  }
  for (uint32_t i = 0; i < kShowJudgeQueueSize; ++i) {
    ClearImagePath(self->images[i]);
    self->portraits[i] = nullptr;
  }
  self->state = 0;
  ShowJudgeQueue__MeReleaseQueue(self);
  uiXuiControlPlayVisualRangeEx(self->scene.scene.handle, kEnd, nullptr, kEnd, 1);
  return 1;
}
DETIP_NATIVE(sub_825FD778, ShowJudgeQueue__OnInit);

// ShowJudgeQueue::OnTick(this): once per new timeline frame while a judge comes, a "_cs" frame shakes the camera and
// announces the next judge (the callback with its tag and place).
void ShowJudgeQueue__OnTick(uiShowJudgeQueue_s* self) {
  const uiXuiTimeline_s* timeline = self->timeline;
  const int32_t current = uiXuiTimelineGetLastNamedFrame(timeline);
  if (current <= 0 || current == self->lastFrame || self->state != 1) {
    return;
  }
  if (libcmt::wcscoll(CurrentFrameName(timeline, current), u"_cs") == 0) {
    ShakeCamera();
    if (self->callback != nullptr) {
      const uint32_t next = self->nextJudge;
      self->callback(OwnerOf(&self->scene), self->judges[next], next);
    }
    ++self->nextJudge;
  }
  self->lastFrame = uiXuiTimelineGetLastNamedFrame(self->timeline);
}
DETIP_NATIVE(sub_825FD8F0, ShowJudgeQueue__OnTick);

// ShowJudgeQueue::OnTimelineEnd(this): at the end of a judge's coming (state 1) or going (state 3) range the queue moves
// on to waiting (2) or gone (4) and plays that end label. Returns 1.
uint32_t ShowJudgeQueue__OnTimelineEnd(uiShowJudgeQueue_s* self) {
  const uiXuiTimeline_s* timeline = self->timeline;
  const int32_t current = uiXuiTimelineGetLastNamedFrame(timeline);
  if (current <= 0) {
    return 1;
  }
  const char16_t* name = CurrentFrameName(timeline, current);
  char16_t end[kQueueLabelChars];
  char16_t label[kQueueLabelChars];
  const int32_t state = self->state;
  if (state == 1) {
    PrintLabel(end, kQueueShuffleEnd, self->currentJudge);
    if (libcmt::wcscoll(name, end) != 0) {
      return 1;
    }
    self->state = 2;
    PrintLabel(label, kQueueShuffleEnd, self->currentJudge);
  } else if (state == 3) {
    PrintLabel(end, kQueueGoEnd, self->currentJudge);
    if (libcmt::wcscoll(name, end) != 0) {
      return 1;
    }
    self->state = 4;
    PrintLabel(label, kQueueGoEnd, self->currentJudge);
  } else {
    return 1;
  }
  uiXuiControlPlayVisualRangeEx(self->scene.scene.handle, label, nullptr, label, 1);
  return 1;
}
DETIP_NATIVE(sub_825FD9D0, ShowJudgeQueue__OnTimelineEnd);

// ShowJudgeQueue::_MeNextJudge(this): the judge on show sent off (its card to state 11), then the next of the five
// comes (its shuffle in to the shuffle's end played), or after the fifth the queue is released and played to its end.
void ShowJudgeQueue__MeNextJudge(uiShowJudgeQueue_s* self) {
  if (self->currentJudge > -1) {
    uiShowJudge_s* card = self->card;
    card->state = kLastState;
    ShowState(card);
  }
  const int32_t next = self->currentJudge + 1;
  self->currentJudge = next;
  if (next < static_cast<int32_t>(kShowJudgeQueueSize)) {
    self->state = 1;
    char16_t start[kQueueLabelChars];
    char16_t wait[kQueueLabelChars];
    PrintLabel(start, kQueueShuffle, next);
    PrintLabel(wait, kQueueShuffleEnd, self->currentJudge);
    uiXuiControlPlayVisualRangeEx(self->scene.scene.handle, start, nullptr, wait, 1);
    return;
  }
  self->state = 0;
  ShowJudgeQueue__MeReleaseQueue(self);
  uiXuiControlPlayVisualRangeEx(self->scene.scene.handle, kEnd, nullptr, kEnd, 1);
}
DETIP_NATIVE(sub_825FDAE0, ShowJudgeQueue__MeNextJudge);

// ShowJudgeQueue::_MeReleaseQueue(queue): the five images cleared, their open textures closed, no judge on show.
void ShowJudgeQueue__MeReleaseQueue(void* queue) {
  auto* self = static_cast<uiShowJudgeQueue_s*>(queue);
  for (uint32_t i = 0; i < kShowJudgeQueueSize; ++i) {
    ClearImagePath(self->images[i]);
    CloseTexture(&self->portraits[i]);
  }
  self->currentJudge = -1;
}
DETIP_NATIVE(sub_825FDC80, ShowJudgeQueue__MeReleaseQueue);

// ShowJudge::OnInit(this): no queue, judge 1 and no callbacks; the visual (attached first when there is none), its
// timeline and the judge's image and name found, the image cleared and no textures yet, then the hidden state shown.
// Returns 1.
uint32_t ShowJudge__OnInit(uiShowJudge_s* self) {
  self->queue = nullptr;
  self->judge = 1;
  self->stateCallback = nullptr;
  self->eventCallback = nullptr;
  self->lastFrame = -1;
  const uiXuiHandle visual = VisualWithTimeline(&self->scene.scene.handle, &self->timeline);
  uiXuiElementGetChildById(visual, u"judge_image", &self->judgeImage);
  uiXuiElementGetChildById(visual, u"judge_name", &self->judgeName);
  ClearImagePath(self->judgeImage);
  for (Ptr<void>& texture : self->textures) {
    texture = nullptr;
  }
  self->state = 0;
  ShowJudge__MeReleaseJudgeTextures(self);
  ShowState(self);
  return 1;
}
DETIP_NATIVE(sub_825FDCF0, ShowJudge__OnInit);

// ShowJudge::OnTick(this): once per new timeline frame of a state 1 to 11, the frame named for the state switches the
// judge image's texture (with a camera shake for all but leaving) and tells the event.
void ShowJudge__OnTick(uiShowJudge_s* self) {
  const uiXuiTimeline_s* timeline = self->timeline;
  const int32_t current = uiXuiTimelineGetLastNamedFrame(timeline);
  if (current <= 0 || current == self->lastFrame) {
    return;
  }
  const int32_t state = self->state;
  if (state < 1 || state >= 12) {
    return;
  }
  const char16_t* name = CurrentFrameName(timeline, current);
  switch (static_cast<uint32_t>(state) - 1u) {
    case 0:
      if (libcmt::wcscoll(name, u"GrowSwitchTexture") == 0) {
        SwitchTexture(self, kShowJudgeTextureIntro, true, 6);
      }
      break;
    case 4:
      if (libcmt::wcscoll(name, u"DecisionGoodSwitchTexture") == 0) {
        SwitchTexture(self, kShowJudgeTextureYay, true, 10);
      }
      break;
    case 6:
      if (libcmt::wcscoll(name, u"DecisionNeutralSwitchTexture") == 0) {
        SwitchTexture(self, kShowJudgeTextureShrug, true, 12);
      }
      break;
    case 8:
      if (libcmt::wcscoll(name, u"DecisionBadSwitchTexture") == 0) {
        SwitchTexture(self, kShowJudgeTextureNay, true, 14);
      }
      break;
    case 10:
      if (libcmt::wcscoll(name, u"LeaveSwitchTexture") == 0) {
        SwitchTexture(self, kShowJudgeTextureYay, false, 15);
      }
      break;
    default:
      break;
  }
  self->lastFrame = uiXuiTimelineGetLastNamedFrame(self->timeline);
}
DETIP_NATIVE(sub_825FDEE8, ShowJudge__OnTick);

// ShowJudge::OnTimelineEnd(this): when the timeline is at the end label of an odd state's range, the card moves on to
// the next state (11 back to 0 with its textures released; 3 to 4 also tells event 8) and shows it. Returns 1.
uint32_t ShowJudge__OnTimelineEnd(uiShowJudge_s* self) {
  const uiXuiTimeline_s* timeline = self->timeline;
  const int32_t current = uiXuiTimelineGetLastNamedFrame(timeline);
  if (current <= 0) {
    return 1;
  }
  const int32_t state = self->state;
  if (state < 1 || state >= 12) {
    return 1;
  }
  const char16_t* name = CurrentFrameName(timeline, current);
  const char16_t* endLabel = kStateRanges[state - 1].end;
  const uint32_t step = static_cast<uint32_t>(state) - 1u;
  if (step > 10 || (step & 1u) != 0) {
    return 1;
  }
  if (libcmt::wcscoll(name, endLabel) != 0) {
    return 1;
  }
  switch (step) {
    case 2:
      self->state = 4;
      NotifyEvent(self, 8);
      break;
    case 10:
      self->state = 0;
      ShowJudge__MeReleaseJudgeTextures(self);
      break;
    default:
      self->state = state + 1;
      break;
  }
  ShowState(self);
  return 1;
}
DETIP_NATIVE(sub_825FE170, ShowJudge__OnTimelineEnd);

// ShowJudge::SetJudge(this, judge): the judge's seven textures opened ("aid_texture_pinata_competition_<judge>_<name>"),
// its name set (empty without a lobby) and the show started at state 1 (event 5 told).
void ShowJudge__SetJudge(uiShowJudge_s* self, uint32_t judge) {
  char aid[128];
  self->judge = judge;
  ShowJudge__MeReleaseJudgeTextures(self);
  for (uint32_t i = 0; i < kShowJudgeTextures; ++i) {
    asset::assetIdPrintf(aid, "aid_texture_pinata_competition_%s_%s", kJudgeNames[self->judge - kFirstJudge], kJudgeTextureNames[i]);
    self->textures[i] = asset::assetManOpen(aid);
  }
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  const char16_t* text = lobby != nullptr ? CompetitionLobby__GetJudgeNameText(lobby, self->judge) : u"";
  uiXuiTextElementSetText(self->judgeName, text);
  const uiJudgeEventFunc eventCallback = self->eventCallback;
  self->state = 1;
  if (eventCallback != nullptr) {
    eventCallback(OwnerOf(&self->scene), self->judge, 5);
  }
  ShowState(self);
}
DETIP_NATIVE(sub_825FE610, ShowJudge__SetJudge);

// ShowJudge::_MeIsStateEven(this): whether the card rests in one of the even states 2 to 10.
uint32_t ShowJudge__MeIsStateEven(const uiShowJudge_s* self) {
  const uint32_t step = static_cast<uint32_t>(self->state) - 2u;
  if (step > 8) {
    return 0;
  }
  return (step & 1u) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825FE7F0, ShowJudge__MeIsStateEven);

// ShowJudge::SetState(this, state): the state set, its event told (state 0 releases the textures instead) and shown.
void ShowJudge__SetState(uiShowJudge_s* self, uint32_t state) {
  self->state = static_cast<int32_t>(state);
  switch (state) {
    case 0:
      ShowJudge__MeReleaseJudgeTextures(self);
      break;
    case 1:
      NotifyEvent(self, 5);
      break;
    case 3:
      NotifyEvent(self, 7);
      break;
    case 4:
      NotifyEvent(self, 8);
      break;
    case 5:
      NotifyEvent(self, 9);
      break;
    case 7:
      NotifyEvent(self, 11);
      break;
    case 9:
      NotifyEvent(self, 13);
      break;
    default:
      break;
  }
  ShowState(self);
}
DETIP_NATIVE(sub_825FE850, ShowJudge__SetState);

// ShowJudge::_MeReleaseJudgeTextures(this): the judge image cleared and the open textures closed.
void ShowJudge__MeReleaseJudgeTextures(uiShowJudge_s* self) {
  ClearImagePath(self->judgeImage);
  for (Ptr<void>& texture : self->textures) {
    CloseTexture(&texture);
  }
}
DETIP_NATIVE(sub_825FEA48, ShowJudge__MeReleaseJudgeTextures);

// uiXuiIngameShowJudgeRegisterClasses(): the judge queue and the judge card registered.
void uiXuiIngameShowJudgeRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"ShowJudgeQueue", u"XuiScene", ShowJudgeQueue__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_showJudgeQueueClass},
      {u"ShowJudge", u"XuiScene", ShowJudge__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_showJudgeClass},
  };
  RegisterClasses(classes);
}
DETIP_NATIVE(sub_825FEAA8, uiXuiIngameShowJudgeRegisterClasses);

// CookieCutterShapeMenu::CreateInstance(handle, out): a new shape menu (a scrolly list, scene 10). kXuiOk, or
// kXuiOutOfMemory.
int32_t CookieCutterShapeMenu__CreateInstance(uiXuiHandle object, void** out) {
  uiXuiScrollyList_s* menu = AllocInstance<uiXuiScrollyList_s>(out);
  if (menu == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassPinataScrollyList__XuiClassPinataScrollyList(menu, kShapeMenuScene);
  menu->base.scene.vtable = ShapeMenuVtable();
  menu->base.scene.handle = object;
  *out = menu;
  return kXuiOk;
}
DETIP_NATIVE(sub_825FEBD0, CookieCutterShapeMenu__CreateInstance);

// CookieCutterSizebar::CreateInstance(handle, out): a new size bar (a pinata scene, scene 11). kXuiOk, or
// kXuiOutOfMemory.
int32_t CookieCutterSizebar__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiXuiScenePinata_s>(object, out, kSizebarScene, CookieCutterSizebar_GetVtable());
}
DETIP_NATIVE(sub_825FEC48, CookieCutterSizebar__CreateInstance);

// CookieCutterUI::CreateInstance(handle, out): a new cookie cutter scene (scene 9) with no holders yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t CookieCutterUI__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCookieCutterUI_s>(object, out, kCookieCutterUIScene, CookieCutterUIVtable(), [](uiCookieCutterUI_s* ui) {
    ui->shapeHolder = 0;
    ui->sizeHolder = 0;
  });
}
DETIP_NATIVE(sub_825FECC0, CookieCutterUI__CreateInstance);

// CookieCutterShapeMenu::OnInit(this, initData): the menu kept from the focus, then the scrolly list's own init.
uint32_t CookieCutterShapeMenu__OnInit(uiXuiScrollyList_s* self, const void* init) {
  self->base.scene.takesFocus = 0;
  return XuiClassPinataScrollyList__OnInit(self, static_cast<const uiXuiScrollyListInit_s*>(init));
}
DETIP_NATIVE(sub_825FED40, CookieCutterShapeMenu__OnInit);

// CookieCutterUI::OnInit(this, init): the cookie cutter kept, the shape menu nested in its holder (told of selections)
// and given the three shapes, the size bar nested in its own. Returns 1.
uint32_t CookieCutterUI__OnInit(uiCookieCutterUI_s* self, const uiCookieCutterUIInit_s* init) {
  uiXuiScene_s* scene = &self->scene.scene;
  uint32_t nested = 0;
  self->cursor = init->cursor;
  uiXuiElementGetChildById(scene->handle, u"shapeMenuContainer", &self->shapeHolder);
  uiXuiElementGetChildById(scene->handle, u"sizebarContainer", &self->sizeHolder);
  // The original leaves the last word of the block (+24) as its frame held; natively it is cleared.
  uiXuiScrollyListInit_s menuInit{};
  menuInit.navigate = meShapeMenuSelectionChanged;
  XuiClass_Scene___MeNestSceneInHolder(scene, &self->shapeHolder, kShapeMenuScene, 1, &nested, scene->user, scene->owner, &menuInit);
  self->shapeMenu = static_cast<uiXuiScrollyList_s*>(NestedObject(self, nested, g_shapeMenuClass, u"CookieCutterShapeMenu"));
  const void* images[2] = {nullptr, nullptr};
  for (uint32_t i = 0; i < kCookieCutterShapes; ++i) {
    void* texture = asset::assetManOpen(kShapeAids[i]);
    self->shapeTextures[i] = texture;
    images[1] = texture;
    XuiClassPinataScrollyList__AddItem(self->shapeMenu, images, 2, nullptr, self, -1);
  }
  uint32_t sizebarInit = 0;
  XuiClass_Scene___MeNestSceneInHolder(scene, &self->sizeHolder, kSizebarScene, 1, &nested, scene->user, scene->owner, &sizebarInit);
  // Retail quirk: the original looks both objects up through one frame slot, so a size bar handle without an object
  // left the shape menu there; natively it is null.
  self->sizebar = static_cast<uiXuiScenePinata_s*>(NestedObject(self, nested, g_sizebarClass, u"CookieCutterSizebar"));
  return 1;
}
DETIP_NATIVE(sub_825FED50, CookieCutterUI__OnInit);

// CookieCutterUI::OnDestroy(this): the three shape textures closed and the shape menu emptied.
void CookieCutterUI__OnDestroy(uiCookieCutterUI_s* self) {
  for (Ptr<void>& texture : self->shapeTextures) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(texture.get()));
    texture = nullptr;
  }
  XuiClassPinataScrollyList__ClearItems(self->shapeMenu);
}
DETIP_NATIVE(sub_825FEF28, CookieCutterUI__OnDestroy);

// meShapeMenuSelectionChanged(list, shape, frames, repeat, ui, answer, framesF): the shape the menu landed on becomes the
// cookie cutter's. The original answers what cursorCookieCutterSetShape left in r3 (the list ignores it); natively 0.
uint32_t meShapeMenuSelectionChanged([[maybe_unused]] uiXuiScrollyList_s* list, uint32_t shape, [[maybe_unused]] uint32_t frames, [[maybe_unused]] uint32_t repeat, void* data, [[maybe_unused]] uint32_t* answer, [[maybe_unused]] float framesF) {
  cursor::cursorCookieCutterSetShape(static_cast<uiCookieCutterUI_s*>(data)->cursor, shape);
  return 0;
}
DETIP_NATIVE(sub_825FEF70, meShapeMenuSelectionChanged);

// uiXuiIngameCookieCutterRegisterClasses(): the cookie cutter scene, its shape menu and its size bar registered.
void uiXuiIngameCookieCutterRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"CookieCutterUI", u"XuiScene", CookieCutterUI__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_cookieCutterUIClass},
      {u"CookieCutterShapeMenu", u"XuiScene", CookieCutterShapeMenu__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_shapeMenuClass},
      {u"CookieCutterSizebar", u"XuiScene", CookieCutterSizebar__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_sizebarClass},
  };
  RegisterClasses(classes);
}
DETIP_NATIVE(sub_825FEF78, uiXuiIngameCookieCutterRegisterClasses);

// ShowJudge::OnDestroy(this): the judge textures released (a jump to _MeReleaseJudgeTextures).
void ShowJudge__OnDestroy(uiShowJudge_s* self) {
  ShowJudge__MeReleaseJudgeTextures(self);
}
DETIP_NATIVE(sub_825FDEE0, ShowJudge__OnDestroy);

// The judge queue's and card's fields the competition show reads and writes inline (the guest offsets in
// ui_xui_ingame_cookiecutter_types.h). Native only.
int32_t uiShowJudgeQueueGetState(const uiShowJudgeQueue_s* queue) {
  return queue->state;
}

void uiShowJudgeQueueSetState(uiShowJudgeQueue_s* queue, int32_t state) {
  queue->state = state;
}

int32_t uiShowJudgeQueueGetJudge(const uiShowJudgeQueue_s* queue) {
  return queue->currentJudge;
}

void uiShowJudgeQueueSetJudge(uiShowJudgeQueue_s* queue, int32_t judge) {
  queue->currentJudge = judge;
}

uint32_t uiShowJudgeQueueGetControl(const uiShowJudgeQueue_s* queue) {
  return queue->scene.scene.handle;
}

uiShowJudge_s* uiShowJudgeQueueGetPanel(uiShowJudgeQueue_s* queue) {
  return queue->card;
}

void uiShowJudgeQueueSetPanel(uiShowJudgeQueue_s* queue, uiShowJudge_s* panel) {
  queue->card = panel;
}

uint32_t* uiShowJudgeQueueGetCharacters(uiShowJudgeQueue_s* queue) {
  return queue->judges;
}

Ptr<void>* uiShowJudgeQueueGetPortraits(uiShowJudgeQueue_s* queue) {
  return queue->portraits;
}

uint32_t* uiShowJudgeQueueGetImages(uiShowJudgeQueue_s* queue) {
  return queue->images;
}

void uiShowJudgeQueueSetEventCallback(uiShowJudgeQueue_s* queue, uiJudgeEventFunc callback) {
  queue->callback = callback;
}

void uiShowJudgeSetQueue(uiShowJudge_s* panel, uiShowJudgeQueue_s* queue) {
  panel->queue = queue;
}

int32_t uiShowJudgeGetState(const uiShowJudge_s* panel) {
  return panel->state;
}

void uiShowJudgeSetEventCallback(uiShowJudge_s* panel, uiJudgeEventFunc callback) {
  panel->eventCallback = callback;
}

void uiShowJudgeSetStateCallback(uiShowJudge_s* panel, uiJudgeStateFunc callback) {
  panel->stateCallback = callback;
}

// vtbl_CookieCutterSizebar: the pinata scene's table with the cheque's focus hold clear as its init. Native only.
const uiXuiSceneFuncs_s* CookieCutterSizebar_GetVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return Cheque__ClearFocusHold(scene); };
  });
}

}  // namespace detip::native::ui
