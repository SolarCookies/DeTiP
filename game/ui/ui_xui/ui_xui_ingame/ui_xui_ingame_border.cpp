// ui_xui_ingame_border, native: Border, the base of the game's border scenes (the house, credits, mate mini game, sub
// garden, shop, loading and boot borders), BootBorder, the border shown while the game boots, and BouncerBoard, the
// board of the garden's bouncer: a grid of the species (+492), a list of 20 portraits over them (+496) and the cursor
// that moves over the list (+500). A border swoops in and out by playing ranges of its visual's timeline (the range's
// start kept at +472, so its end can be told apart), plays the loading loop with its music while the game loads behind
// it, and holds the topmost garden's cursor and a can do count while it shows.

#include <cstdint>
#include <cstdlib>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_bouncerboard.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/fs/fs.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_builder.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ui {

namespace {

// The timeline ranges (stage 1's UTF-16 names at 0x8214FC70 to 0x8214FEB4).
constexpr const char16_t* kTransAppearStart = u"trans_appear_start";
constexpr const char16_t* kTransAppearEnd = u"trans_appear_end";
constexpr const char16_t* kDanceDisappearStart = u"mate_dance_disappear_start";
constexpr const char16_t* kDanceDisappearEnd = u"mate_dance_disappear_end";
constexpr const char16_t* kTransDisappearStart = u"trans_disappear_start";
constexpr const char16_t* kTransDisappearEnd = u"trans_disappear_end";
constexpr const char16_t* kBorderDisappearStart = u"border_disappear_start";
constexpr const char16_t* kTransLoopStart = u"trans_loop_start";
constexpr const char16_t* kTransLoopEnd = u"trans_loop_end";
constexpr const char16_t* kDanceAppearStart = u"mate_dance_appear_start";
constexpr const char16_t* kDanceAppearEnd = u"mate_dance_appear_end";
constexpr const char16_t* kSceneEnd = u"scene_end";

constexpr const char* kCueLoadingMusic = "XACT_CUE_MUSLOADSCREEN_LOADSCREEN";  // 0x8214FD10
constexpr float kFullVolume = 1.0f;                                            // 0x8215C734
constexpr float kSlideSpeed = 4.0f;                                            // 0x8216118C, rows a second

// The can do counters a border, the bouncer board and a hijacked cursor hold (offsets in a 248 byte set) and the total.
constexpr uint32_t kCanDoBorder = 20;
constexpr uint32_t kCanDoBoard = 32;
constexpr uint32_t kCanDoCursor = 136;
constexpr uint32_t kCanDoTotal = 244;

constexpr uint32_t kSceneBootBorder = 147;
constexpr uint32_t kSceneBouncerBoard = 82;
constexpr int32_t kFileSystemDisc = 2;
constexpr float kPackageDelay = 5.0f;  // 0x820E6E90

constexpr uint32_t kAbilitySend = 80;
constexpr uint32_t kAbilityBack = 81;
constexpr uint32_t kMsgAbility = 295;
constexpr uint32_t kMsgCursorLost = 164;
constexpr uint32_t kMsgCanClose = 660;
constexpr uint32_t kMsgEnable = 663;
constexpr uint32_t kMsgPlayerChanged = 702;
constexpr uint32_t kMsgCameraHold = 237;
constexpr int32_t kToolSceneOwned = 7;  // a tool of this type belongs to the scene the cursor is in

// The cursor camera's hold message (237): the avatar holding it and whether it holds.
struct uiBorderMsgCameraHold_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> holder;  // +4
  uint32_t held;                     // +8
};

const uiBorderVtable_s* VtableOf(const uiBorder_s* self) {
  return reinterpret_cast<const uiBorderVtable_s*>(self->scene.scene.vtable.get());
}

// wcscoll in the C locale: whether two names are the same.
bool SameName(const char16_t* a, const char16_t* b) {
  while (*a != 0 && *a == *b) {
    ++a;
    ++b;
  }
  return *a == *b;
}

// wcsncpy_s(dst, size, src, size - 1): at most size - 1 characters copied and terminated; a null source empties it.
void CopyName(char16_t* dst, uint32_t size, const char16_t* src) {
  uint32_t i = 0;
  if (src != nullptr) {
    for (; i + 1 < size && src[i] != 0; ++i) {
      dst[i] = src[i];
    }
  }
  dst[i] = 0;
}

// A range of the visual's timeline played, its start kept.
void PlayRange(uiBorder_s* self, const char16_t* start, const char16_t* end) {
  CopyName(self->range, kBorderRangeChars, start);
  uiXuiControlPlayVisualRangeEx(self->scene.scene.handle, start, nullptr, end, 1);
}

// The front buffer's users: one more (the first clears its two words), or the border's one let go.
void TakeFrontBuffer() {
  int32_t* users = render::renderGetFrontBufferUsers();
  const int32_t count = *users + 1;
  *users = count;
  if (count == 1) {
    *render::renderGetFrontBufferWord236() = 0;
    *render::renderGetFrontBufferWord232() = 0;
  }
}

void ReleaseFrontBuffer(uiBorder_s* self) {
  if (self->holdsFrontBuffer == 0) {
    return;
  }
  *render::renderGetFrontBufferUsers() -= 1;
  self->holdsFrontBuffer = 0;
}

void StopLoadingMusic(uiBorder_s* self) {
  const uint32_t cue = self->loadingCue;
  if (cue == 0) {
    return;
  }
  audio::audioCueStop(cue, 0);
  self->loadingCue = 0;
  audio::audioMainTick();
}

// A can do counter of a set raised, with the set's total.
void CountCanDo(int32_t set, uint32_t counter) {
  *uiGameCanDoGetCount(set, counter) += 1;
  *uiGameCanDoGetCount(set, kCanDoTotal) += 1;
}

// The main cursor of the scene of the garden of a scene: the topmost garden scene's garden, its scene, that scene's
// cursor block's +20; null along any null. Retail quirk: a scene without a garden reads the guest's address 0.
cursor::cursorInst_s* GardenCursorOf(app::appScene_s* scene) {
  garden::gardenMain_s* garden = scene != nullptr && scene->game != nullptr ? scene->game->garden.get() : nullptr;
  if (garden == nullptr) {
    return nullptr;
  }
  return BorderSceneCursor(garden->scene, 0);
}

// The topmost garden scene's garden, null without one.
garden::gardenMain_s* TopGarden() {
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  return scene != nullptr && scene->game != nullptr ? scene->game->garden.get() : nullptr;
}

// The tool of the marker's cursor belongs to the cursor's scene (its type 7), so a board neither hijacks nor releases
// the cursor.
bool SceneOwnsCursor(const cursor::cursorMarker_s* marker) {
  const cursor::cursorTool_s* tool = marker->cursor->tool;
  return tool != nullptr && tool->type == kToolSceneOwned;
}

// The camera of a cursor, its partner's for a couch cursor.
cursor::cursorCamera_s* CursorCamera(cursor::cursorInst_s* cursor) {
  if (cursor->couch != 0) {
    return cursor::cursorInstGetPartnerCursor(cursor)->camera;
  }
  return cursor->camera;
}

// An icon of the grid let go as the board closes: a loading one marked to let go once loaded, a loaded one closed.
// `always` lets loaded icons go even when the list's panel wants them.
void LetGoGridIcon(uiBouncerBoardGridEntry_s* entry, bool always) {
  if (entry->iconState == kBouncerIconLoading) {
    if (always || entry->wanted == 0) {
      entry->iconState = kBouncerIconLetGo;
      entry->wanted = 0;
    }
  } else if (entry->iconState == kBouncerIconLoaded && (always || entry->wanted == 0)) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(entry->icon));
    entry->icon = nullptr;
    entry->iconState = kBouncerIconNone;
    entry->wanted = 0;
  }
}

// The text buffer emptied and an image element given it as its path.
void ClearImage(uiXuiHandle image) {
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  uiXuiImageElementSetImagePath(image, text);
}

// The board on show (0x83DC35E4), for the icons' load callback.
uiBouncerBoard_s* g_activeBoard = nullptr;

// The bouncer board's table (0x82150178): the pinata scene's with the board's handlers.
const uiXuiSceneFuncs_s* BouncerBoardVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.deletingDestructor = +[](uiXuiScene_s* scene, uint32_t flags) { return &BouncerBoard__scalar_deleting_dtor(SceneAs<uiBouncerBoard_s>(scene), flags)->scene.scene; };
    table.onInit = +[](uiXuiScene_s* scene, void*) { return BouncerBoard__OnInit(SceneAs<uiBouncerBoard_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { BouncerBoard__OnDestroy(SceneAs<uiBouncerBoard_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { BouncerBoard__OnTick(SceneAs<uiBouncerBoard_s>(scene), seconds); };
    table.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t user) { return BouncerBoard__OnPressing(SceneAs<uiBouncerBoard_s>(scene), object, key, user); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { BouncerBoard__GameMessageHandler(SceneAs<uiBouncerBoard_s>(scene), msg); };
  });
}

// BootBorder's table (0x8214FBA8): Border's with the boot border's handlers.
const uiBorderVtable_s* BootBorderVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table = *Border_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return BootBorder__OnInit(SceneAs<uiBootBorder_s>(scene), init); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { BootBorder__OnDestroy(SceneAs<uiBootBorder_s>(scene)); };
    table.appearSweptIn = BootBorder___MePlayLoadingLoop;
    table.loadingFinished = BootBorder___MePlayDisappearSwoopOut;
    table.loadingDone = +[](uiBorder_s* border) { return BootBorder___MeLoadingDone(reinterpret_cast<uiBootBorder_s*>(border)); };
  });
}

}  // namespace

// vtbl_Border (0x8214FEE8): the pinata scene's table with the border's init, destroy, tick and timeline end, no game
// message handling, its virtuals doing nothing (nullsub_1), the loading always done (ReturnOne), the scene's end
// closing it (j_XuiClass_Scene__Close) and ShowBorder. Native only: the guest's table is constant data.
const uiBorderVtable_s* Border_GetVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table.scene = *XuiClass_Scene_PinataGetFuncs();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return Border__OnInit(SceneAs<uiBorder_s>(scene), init); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { Border__OnDestroy(SceneAs<uiBorder_s>(scene)); };
    table.scene.onTick = +[](uiXuiScene_s* scene, float) { Border__OnTick(SceneAs<uiBorder_s>(scene)); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s*, obj::objMsg_s*) {};
    table.scene.onNamedFrameStart = +[](uiXuiScene_s* scene, const char16_t* name) { return Border__OnTimelineEnd(SceneAs<uiBorder_s>(scene), name); };
    table.appearSweptIn = +[](uiBorder_s*) {};
    table.loadingFinished = +[](uiBorder_s*) {};
    table.appearSweptOut = +[](uiBorder_s*) {};
    table.disappearSweptIn = +[](uiBorder_s*) {};
    table.loadingDone = +[](uiBorder_s*) -> uint32_t { return 1; };
    table.finished = +[](uiBorder_s* border) { XuiClass_Scene__Close(&border->scene.scene); };
    table.showBorder = Border__ShowBorder;
  });
}

// Border::CreateInstance(handle, out): a 572 byte border. Retail quirk: the constructor is not run; only the table and
// the handle are set (the fields stay cleared natively). kXuiOk, or kXuiOutOfMemory.
int32_t Border__CreateInstance(uiXuiHandle object, void** out) {
  uiBorder_s* border = AllocInstance<uiBorder_s>(out);
  if (border == nullptr) {
    return kXuiOutOfMemory;
  }
  border->scene.scene.handle = 0;
  border->scene.scene.vtable = &Border_GetVtable()->scene;
  border->scene.scene.handle = object;
  *out = border;
  return kXuiOk;
}
DETIP_NATIVE(sub_825E19D0, Border__CreateInstance);

// Border::Border(this, scene): the pinata scene for the scene id, then the border's fields (music on, the save waited
// for at the loop's start). Returns this.
uiBorder_s* Border__Construct(uiBorder_s* self, uint32_t scene) {
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&self->scene, static_cast<int32_t>(scene));
  self->scene.scene.raised = 0;
  self->unknown_548 = 0;
  self->scene.scene.vtable = &Border_GetVtable()->scene;
  self->unknown_552 = 0;
  self->playsMusic = 1;
  self->looping = 0;
  self->loadingCue = 0;
  self->holdsFrontBuffer = 0;
  self->waitForSaveAtLoop = 1;
  self->waitForSave = 0;
  return self;
}
DETIP_NATIVE(sub_825E1A40, Border__Construct);

// Border::OnInit(this, initData): the visual attached and the swoop in played, a can do count taken (counter 20 of the
// current set), and the topmost garden's main cursor held (once). Returns 1.
uint32_t Border__OnInit(uiBorder_s* self, [[maybe_unused]] void* initData) {
  CXuiControl__AttachVisual(&self->scene.scene.handle);
  Border___MePlayAppearSwoopIn(self);
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    CountCanDo(set, kCanDoBorder);
  }
  self->refocusCursor = 0;
  cursor::cursorInst_s* cursor = GardenCursorOf(garden::gardenMainGetTopMostGardenScene());
  if (cursor != nullptr && cursor->locks.unknown_3800 == 0) {
    const int32_t holds = cursor->holdCount;
    cursor->locks.unknown_3800 = 1;
    cursor->holdCount = holds + 1;
  }
  return 1;
}
DETIP_NATIVE(sub_825E1AA8, Border__OnInit);

// Border::OnDestroy(this): the can do count, the front buffer and the loading music let go; the topmost garden scene's
// main cursor's marker refocused when the border was told to; the topmost garden's cursor let go.
void Border__OnDestroy(uiBorder_s* self) {
  uiGameCanDoRelease14();
  ReleaseFrontBuffer(self);
  StopLoadingMusic(self);
  if (self->refocusCursor != 0) {
    cursor::cursorInst_s* cursor = BorderSceneCursor(garden::gardenMainGetTopMostGardenScene(), 0);
    // Retail quirk: without a cursor the original passes the word at guest address 224; natively no marker.
    cursor::cursorMarkerRefocus(cursor != nullptr ? cursor->marker.get() : nullptr);
  }
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr || scene->game == nullptr || scene->game->garden == nullptr) {
    return;
  }
  cursor::cursorInst_s* cursor = GardenCursorOf(garden::gardenMainGetTopMostGardenScene());
  if (cursor == nullptr || cursor->locks.unknown_3800 == 0) {
    return;
  }
  const int32_t holds = cursor->holdCount;
  cursor->locks.unknown_3800 = 0;
  cursor->holdCount = holds - 1;
}
DETIP_NATIVE(sub_825E1BB0, Border__OnDestroy);

// Border::OnTimelineEnd(this, name): a named frame other than the range just started: the loop's start swoops the
// appear out (or waits for the save, when asked), the dance's disappearance, the swoop out and the scene's end go to
// their virtuals. Returns 0.
uint32_t Border__OnTimelineEnd(uiBorder_s* self, const char16_t* name) {
  if (SameName(self->range, name)) {
    return 0;
  }
  if (SameName(name, kTransLoopStart)) {
    if (self->waitForSaveAtLoop != 0) {
      self->waitForSave = 1;
    } else {
      VtableOf(self)->appearSweptIn(self);
      self->waitForSave = 0;
    }
  } else if (SameName(name, kDanceDisappearStart)) {
    VtableOf(self)->appearSweptOut(self);
  } else if (SameName(name, kTransDisappearStart)) {
    VtableOf(self)->disappearSweptIn(self);
  } else if (SameName(name, kSceneEnd)) {
    VtableOf(self)->finished(self);
  }
  return 0;
}
DETIP_NATIVE(sub_825E1CE0, Border__OnTimelineEnd);

// Border::OnTick(this): a held appear goes on once no save runs; a playing loop ends once the loading is done (the
// front buffer and the music let go, then the loading finished virtual).
void Border__OnTick(uiBorder_s* self) {
  if (self->waitForSave != 0) {
    if (scene::scenePinataSavingIsActive() == 0) {
      VtableOf(self)->appearSweptIn(self);
      self->waitForSave = 0;
    }
    return;
  }
  if (self->looping == 0 || VtableOf(self)->loadingDone(self) == 0) {
    return;
  }
  ReleaseFrontBuffer(self);
  if (self->playsMusic != 0) {
    StopLoadingMusic(self);
  }
  VtableOf(self)->loadingFinished(self);
  self->looping = 0;
}
DETIP_NATIVE(sub_825E1DF0, Border__OnTick);

// Border::ShowBorder(this, show): the border's own frame appears or goes.
void Border__ShowBorder(uiBorder_s* self, uint32_t show) {
  if (show != 0) {
    Border___MePlayBorderAppear(self);
  } else {
    Border___MePlayBorderDisappear(self);
  }
}
DETIP_NATIVE(sub_825E1EE8, Border__ShowBorder);

// Border::_MePlayAppearSwoopIn(this).
void Border___MePlayAppearSwoopIn(uiBorder_s* self) {
  PlayRange(self, kTransAppearStart, kTransAppearEnd);
}
DETIP_NATIVE(sub_825E1EF8, Border___MePlayAppearSwoopIn);

// Border::_MePlayDisappearSwoopIn(this): the mate dance's disappearance.
void Border___MePlayDisappearSwoopIn(uiBorder_s* self) {
  PlayRange(self, kDanceDisappearStart, kDanceDisappearEnd);
}
DETIP_NATIVE(sub_825E1F60, Border___MePlayDisappearSwoopIn);

// Border::_MePlayDisappearSwoopOut(this).
void Border___MePlayDisappearSwoopOut(uiBorder_s* self) {
  PlayRange(self, kTransDisappearStart, kTransDisappearEnd);
}
DETIP_NATIVE(sub_825E1FC8, Border___MePlayDisappearSwoopOut);

// Border::_MePlayBorderAppear(this): the whole timeline of the visual played, when it is an element with an object.
void Border___MePlayBorderAppear(uiBorder_s* self) {
  uiXuiHandle visual = 0;
  uiXuiControlGetVisual(self->scene.scene.handle, &visual);
  uiXuiClass_s* elementClass = uiXuiElementClass();
  if (visual == 0 || elementClass == nullptr) {
    return;
  }
  const uiXuiHandle element = uiXuiDynamicCast(visual, elementClass);
  if (element == 0) {
    return;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(element, &object) < 0) {
    return;
  }
  if (object != nullptr) {
    uiXuiElementPlayTimeline(element, 0, 0, 0, 0, 1);
  }
}
DETIP_NATIVE(sub_825E2030, Border___MePlayBorderAppear);

// Border::_MePlayBorderDisappear(this).
void Border___MePlayBorderDisappear(uiBorder_s* self) {
  PlayRange(self, kBorderDisappearStart, kTransDisappearEnd);
}
DETIP_NATIVE(sub_825E20C0, Border___MePlayBorderDisappear);

// Border::_MePlayLoadingLoop(this): the front buffer held (once), the loading music started at full volume when the
// border plays it, and the loop played.
void Border___MePlayLoadingLoop(uiBorder_s* self) {
  if (self->holdsFrontBuffer == 0) {
    TakeFrontBuffer();
    self->holdsFrontBuffer = 1;
  }
  if (self->playsMusic != 0) {
    const uint32_t token = audio::audioCueIdGetToken(kCueLoadingMusic);
    uint32_t cue = audio::audioPrepare2d(token, 0);
    if (cue != 0) {
      audio::audioCueSetVolume(cue, kFullVolume);
      cue = audio::audioCuePlayPrepared(cue);
    }
    self->loadingCue = cue;
    audio::audioMainTick();
  }
  self->looping = 1;
  PlayRange(self, kTransLoopStart, kTransLoopEnd);
}
DETIP_NATIVE(sub_825E2128, Border___MePlayLoadingLoop);

// Border::_MePlayAppearSwoopOut(this): the mate dance's appearance.
void Border___MePlayAppearSwoopOut(uiBorder_s* self) {
  PlayRange(self, kDanceAppearStart, kDanceAppearEnd);
}
DETIP_NATIVE(sub_825E2208, Border___MePlayAppearSwoopOut);

// ---------------------------------------------------------------------------------------------------------------------
// BootBorder
// ---------------------------------------------------------------------------------------------------------------------

// BootBorder::CreateInstance(handle, out): a 576 byte boot border (scene 147). kXuiOk, or kXuiOutOfMemory.
int32_t BootBorder__CreateInstance(uiXuiHandle object, void** out) {
  return BorderCreateInstance<uiBootBorder_s>(object, out, kSceneBootBorder, BootBorderVtable());
}
DETIP_NATIVE(sub_825E1810, BootBorder__CreateInstance);

// BootBorder::OnInit(this, initData): the visual attached and swooping in (not waiting for saves at the loop), its
// masking background shown, the front buffer held and two ticks to go once the loading is done. Returns 1.
uint32_t BootBorder__OnInit(uiBootBorder_s* self, [[maybe_unused]] void* initData) {
  uiBorder_s* border = &self->border;
  uiXuiHandle child = 0;
  uiXuiHandle visual = 0;
  CXuiControl__AttachVisual(&border->scene.scene.handle);
  Border___MePlayAppearSwoopIn(border);
  border->waitForSaveAtLoop = 0;
  uiXuiControlGetVisual(border->scene.scene.handle, &visual);
  uiXuiElementGetChildById(visual, u"maskingBackground", &child);  // 0x8214FB84
  XuiElementSetShow(child, 1);
  TakeFrontBuffer();
  border->holdsFrontBuffer = 1;
  self->framesLeft = 2;
  return 1;
}
DETIP_NATIVE(sub_825E1888, BootBorder__OnInit);

// BootBorder::OnDestroy(this): booting from the disc, the package manager's word at +428 counts down and, at 0, its
// timer at +432 is set to 5 seconds (netSyncWait and keepAliveTimer in the native workspace).
void BootBorder__OnDestroy([[maybe_unused]] uiBootBorder_s* self) {
  if (fs::fsGetFileSystemType() != kFileSystemDisc) {
    return;
  }
  asset::assetDbPackageManagerWorkspace_s* packages = asset::assetDbPackageManagerGetWorkspace();
  --packages->netSyncWait;
  if (packages->netSyncWait == 0) {
    packages->keepAliveTimer = kPackageDelay;
  }
}
DETIP_NATIVE(sub_825E1940, BootBorder__OnDestroy);

// The boot border's appear swept in (a jump to Border::_MePlayLoadingLoop).
void BootBorder___MePlayLoadingLoop(uiBorder_s* self) {
  Border___MePlayLoadingLoop(self);
}
DETIP_NATIVE(sub_825E1998, BootBorder___MePlayLoadingLoop);

// The boot border's loading finished (a jump to Border::_MePlayDisappearSwoopOut).
void BootBorder___MePlayDisappearSwoopOut(uiBorder_s* self) {
  Border___MePlayDisappearSwoopOut(self);
}
DETIP_NATIVE(sub_825E19A0, BootBorder___MePlayDisappearSwoopOut);

// BootBorder::_MeLoadingDone(this) (name proposed): done once two more ticks have gone by.
uint32_t BootBorder___MeLoadingDone(uiBootBorder_s* self) {
  const uint32_t left = self->framesLeft;
  if (left == 0) {
    return 1;
  }
  self->framesLeft = left - 1;
  return 0;
}
DETIP_NATIVE(sub_825E19A8, BootBorder___MeLoadingDone);

// ---------------------------------------------------------------------------------------------------------------------
// BouncerBoard
// ---------------------------------------------------------------------------------------------------------------------

uiBouncerBoard_s*& BouncerBoardActive() {
  return g_activeBoard;
}

// BouncerBoard::CreateInstance(handle, out): a new bouncer board (508 bytes, scene 82). kXuiOk, or kXuiOutOfMemory.
int32_t BouncerBoard__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiBouncerBoard_s>(object, out, kSceneBouncerBoard, BouncerBoardVtable());
}
DETIP_NATIVE(sub_825E2270, BouncerBoard__CreateInstance);

// The board's grid cursor (name proposed: BouncerBoardButtons::BouncerBoardButtons)(this, board): its icon and its four
// buttons found in the board, the icon hidden. Returns this.
uiBuilderGridCursor_s* BouncerBoard__ConstructButtons(uiBuilderGridCursor_s* self, uiBouncerBoard_s* board) {
  static constexpr const char16_t* kButtonIds[kBouncerCursorButtons] = {u"cursor_button_L", u"cursor_button_R", u"cursor_button_U", u"cursor_button_D"};  // 0x821500F4 to 0x82150154
  self->element = 0;
  for (uiXuiHandle& button : self->buttons) {
    button = 0;
  }
  self->board = board;
  uiXuiElementGetChildById(board->scene.scene.handle, u"cursor_icon", &self->element);  // 0x821500DC
  for (uint32_t i = 0; i < kBouncerCursorButtons; ++i) {
    uiXuiElementGetChildById(self->board->scene.scene.handle, kButtonIds[i], &self->buttons[i]);
  }
  XuiElementSetShow(self->element, 0);
  return self;
}
DETIP_NATIVE(sub_825E22E8, BouncerBoard__ConstructButtons);

// BouncerBoard::scalar_deleting_dtor(this, flags): the pinata scene destroyed, and freed when bit 0 of flags is set.
// Returns this.
uiBouncerBoard_s* BouncerBoard__scalar_deleting_dtor(uiBouncerBoard_s* self, uint32_t flags) {
  self->scene.scene.vtable = BouncerBoardVtable();
  XuiClass_Scene_Pinata__dtor(&self->scene);
  if ((flags & 1) != 0) {
    FreeInstance(self);
  }
  return self;
}
DETIP_NATIVE(sub_825E23B8, BouncerBoard__scalar_deleting_dtor);

// BouncerBoard::meSetSpeciesShown(tag, shown) (name proposed): the grid entry of the species marked allowed or not and,
// with the list shown, the cross of the row showing it shown or hidden.
void BouncerBoard__meSetSpeciesShown(int32_t tag, uint32_t shown) {
  uiBouncerBoard_s* board = g_activeBoard;
  if (board == nullptr) {
    return;
  }
  uiBouncerBoardGrid_s* grid = board->grid;
  uiBouncerBoardGridEntry_s* entry = nullptr;
  for (int32_t i = 0; i < grid->count; ++i) {
    if (grid->entries[i].tag == tag) {
      entry = &grid->entries[i];
      break;
    }
  }
  // Retail quirk: without the species the original writes guest address 104; natively nothing is written.
  if (entry != nullptr) {
    entry->allowed = shown;
  }
  if (board->listShown == 0) {
    return;
  }
  uiBouncerBoardList_s* list = board->list;
  for (uint32_t row = 0; row < kBouncerListRowsShown; ++row) {
    const uiBouncerBoardGridEntry_s* item = list->rows[row].entry;
    if (item != nullptr && tag == item->tag) {
      XuiElementSetShow(list->rows[row].cross, shown);
      return;
    }
  }
}
DETIP_NATIVE(sub_825E2418, BouncerBoard__meSetSpeciesShown);

// BouncerBoard::OnInit(this): the garden's bouncer board avatar kept, the grid, the list (20 empty rows) and the grid
// cursor made, the buttons off, and the board made the active one. Returns 1.
uint32_t BouncerBoard__OnInit(uiBouncerBoard_s* self) {
  // Retail quirk: without a garden the original reads +240 of guest address 0; natively there is no avatar.
  garden::gardenMain_s* garden = TopGarden();
  avatar::avatarInst_s* boardAvatar = garden != nullptr ? garden->bouncerBoard.board.get() : nullptr;
  self->scene.scene.takesFocus = 0;
  self->listShown = 0;
  self->enabled = 0;
  self->closing = 0;
  self->boardAvatar = boardAvatar;
  self->selecting = 0;
  self->playerCursor = nullptr;
  auto* grid = static_cast<uiBouncerBoardGrid_s*>(gl::glMemAlloc(sizeof(uiBouncerBoardGrid_s)));
  if (grid != nullptr) {
    BouncerBoardGrid_meConstruct(grid, self);
  }
  self->grid = grid;
  auto* list = static_cast<uiBouncerBoardList_s*>(gl::glMemAlloc(sizeof(uiBouncerBoardList_s)));
  if (list != nullptr) {
    for (uiBouncerBoardListRow_s& row : list->rows) {
      row.image = 0;
      row.backdrop = 0;
      row.cross = 0;
    }
    for (uiXuiHandle& element : list->panel) {
      element = 0;
    }
    BouncerBoardList_meConstruct(list, self);
  }
  self->list = list;
  auto* memory = static_cast<uiBuilderGridCursor_s*>(gl::glMemAlloc(sizeof(uiBuilderGridCursor_s)));
  self->cursor = memory != nullptr ? BouncerBoard__ConstructButtons(memory, self) : nullptr;
  BouncerBoard__meSetEnabled(self, 0);
  g_activeBoard = self;
  return 1;
}
DETIP_NATIVE(sub_825E24C0, BouncerBoard__OnInit);

// BouncerBoard::OnDestroy(this): the grid's icons let go (loading ones marked to let go once loaded), the grid, the
// list and the cursor deleted, and no board active.
void BouncerBoard__OnDestroy(uiBouncerBoard_s* self) {
  uiBouncerBoardGrid_s* grid = self->grid;
  if (grid != nullptr) {
    for (int32_t i = 0; i < grid->count; ++i) {
      LetGoGridIcon(&grid->entries[i], true);
    }
    gl::glMemFree(grid);
  }
  if (self->list != nullptr) {
    gl::glMemFree(self->list);
  }
  if (self->cursor != nullptr) {
    gl::glMemFree(self->cursor);
  }
  self->grid = nullptr;
  self->list = nullptr;
  self->cursor = nullptr;
  g_activeBoard = nullptr;
}
DETIP_NATIVE(sub_825E25D8, BouncerBoard__OnDestroy);

// BouncerBoard::OnTick(this, step): with the list shown, it slides and the cursor ticks (and the board closes while
// selecting); else the panel's time runs down and the next resident shows.
void BouncerBoard__OnTick(uiBouncerBoard_s* self, float step) {
  uiBouncerBoardList_s* list = self->list;
  if (self->listShown != 0) {
    BouncerBoard__meSlideList(list, step);
    BuilderGridCursor__Tick(self->cursor, step);
    if (self->selecting != 0) {
      BouncerBoard_meClose(self);
    }
    return;
  }
  const float left = list->panelTime;
  if (left > 0.0f) {
    const float now = left - step;
    list->panelTime = now;
    if (!(now > 0.0f)) {
      BouncerBoardList_meShowNextResident(list, 0);
    }
  }
}
DETIP_NATIVE(sub_825E26A0, BouncerBoard__OnTick);

// BouncerBoard::OnPressing(this, object, button, user): whether the cursor's buttons took the press (they get the
// pressed object; the original also leaves the button and the user in their registers).
uint32_t BouncerBoard__OnPressing(uiBouncerBoard_s* self, uiXuiHandle object, [[maybe_unused]] uint32_t button, [[maybe_unused]] uint32_t user) {
  return BouncerBoardButtons_mePress(self->cursor, object) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825E2738, BouncerBoard__OnPressing);

// BouncerBoard::meSetEnabled(this, enable) (name proposed): sending a resident away needs a player with a stage
// (+28, its permissions); back and the four cursor buttons follow `enable`.
void BouncerBoard__meSetEnabled(uiBouncerBoard_s* self, uint32_t enable) {
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const uint32_t send = enable != 0 && player != nullptr && player::playerInstGetStage(player) != 0 ? 1 : 0;
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilitySend, send);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, enable);
  uiBuilderGridCursor_s* cursor = self->cursor;
  for (const uiXuiHandle button : cursor->buttons) {
    uiXuiControlSetEnable(button, enable);
  }
  self->enabled = enable;
}
DETIP_NATIVE(sub_825E2EC8, BouncerBoard__meSetEnabled);

// The grid refreshed (name proposed: BouncerBoardGrid_meRefresh)(grid): each entry gets the garden's unlocked flag of
// its species (none without the garden's bouncer board), the count of the unlocked ones, and the order sorted.
// Retail quirk: without a garden the original reads +240 of guest address 0.
void BouncerBoard__meRefreshGrid(uiBouncerBoardGrid_s* grid) {
  grid->unlockedCount = 0;
  for (int32_t i = 0; i < grid->count; ++i) {
    uiBouncerBoardGridEntry_s* entry = &grid->entries[i];
    const garden::gardenMain_s* garden = TopGarden();
    uint32_t unlocked = 0;
    if (garden != nullptr && garden->bouncerBoard.board != nullptr) {
      unlocked = garden::gardenBouncerBoardFlags(&garden->bouncerBoard).unlocked[static_cast<size_t>(tags::SpeciesOf(entry->tag))];
    }
    entry->unlocked = unlocked;
    if (unlocked != 0) {
      grid->unlockedCount += 1;
    }
  }
  std::qsort(grid->order, static_cast<size_t>(grid->count), sizeof(grid->order[0]), BuilderGridCursor__CompareBlocks);
}
DETIP_NATIVE(sub_825E3148, BouncerBoard__meRefreshGrid);

// A grid entry's icon wanted (name proposed: BouncerBoardGrid_meRequestIcon)(grid, entry, wanted): the icon loads the
// first time (state 1, loading); the wanted word is kept, and an icon let go while loading is wanted again.
void BouncerBoard__meRequestIcon([[maybe_unused]] uiBouncerBoardGrid_s* grid, uiBouncerBoardGridEntry_s* entry, uint32_t wanted) {
  const int32_t state = entry->iconState;
  if (state == kBouncerIconNone) {
    entry->iconState = kBouncerIconLoading;
    asset::assetManOpenAsync(entry->iconAid, entry, BuilderGridCursor__ArtLoaded);
    entry->wanted = wanted;
    return;
  }
  entry->wanted = wanted;
  if (state == kBouncerIconLetGo) {
    entry->iconState = kBouncerIconLoading;
  }
}
DETIP_NATIVE(sub_825E3210, BouncerBoard__meRequestIcon);

// The list's slide (name proposed: BouncerBoardList_meSlide)(list, step): while sliding, its progress moves on at 4 a
// second; each row's three elements are placed along the slide from their home positions, and at the end the list
// takes its new page.
void BouncerBoard__meSlideList(uiBouncerBoardList_s* list, float step) {
  if (list->sliding == 0) {
    return;
  }
  const float progress = step * kSlideSpeed + list->slideProgress;
  list->slideProgress = progress;
  if (!(progress < 1.0f)) {
    BouncerBoardList_meSetPage(list, list->targetPage);
    list->sliding = 0;
    return;
  }
  for (uiBouncerBoardListRow_s& row : list->rows) {
    const ml::mlVec slide = list->slide;
    const float t = list->slideProgress;
    const ml::mlVec first = row.imageHome + slide * t;
    const ml::mlVec second = row.backdropHome + slide * t;
    uiXuiElementSetPosition(row.image, &first);
    uiXuiElementSetPosition(row.backdrop, &second);
    uiXuiElementSetPosition(row.cross, &second);
  }
}
DETIP_NATIVE(sub_825E34F0, BouncerBoard__meSlideList);

// BouncerBoard::GameMessageHandler(this, msg): with the list shown, the send ability (80) toggles the allowed flag of
// the species under the cursor (the garden's budget told, unless this box is a client) and back (81) marks the board
// for closing; the loss of its cursor (164) does too; a close request (660) is refused while the list shows; an
// enable (663) enables the buttons, or when it disables marks the board as selecting, and a board marked for closing
// is disabled; a change of a local player (702) refreshes the buttons. Then the pinata scene's handling.
void BouncerBoard__GameMessageHandler(uiBouncerBoard_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAbility) {
    auto* button = reinterpret_cast<uiBorderMsgButton_s*>(msg);
    const int32_t* ability = self->listShown != 0 ? button->button.get() : nullptr;
    if (ability != nullptr) {
      const int32_t which = *ability;
      if (which == static_cast<int32_t>(kAbilitySend)) {
        const uiBuilderGridCursor_s* cursor = self->cursor;
        const int32_t cell = cursor->y * 5 + cursor->x;
        uiBouncerBoardListRow_s* row = &self->list->rows[cell];
        uiBouncerBoardGridEntry_s* entry = row->entry;
        entry->allowed = entry->allowed == 0 ? 1 : 0;
        if (live::liveSessionInstIsClient(0) == 0) {
          garden::gardenBudgetSetSpeciesAllowed(TopGarden(), row->entry->tag, row->entry->allowed);
        }
        XuiElementSetShow(row->cross, row->entry->allowed);
        garden::gardenBudgetSendSpeciesUnlocked(row->entry->tag, row->entry->allowed);
        button->handled = 1;
      } else if (which == static_cast<int32_t>(kAbilityBack)) {
        self->closing = 1;
        button->handled = 1;
      }
    }
  } else if (id == kMsgCursorLost) {
    if (reinterpret_cast<const uiBorderMsgObject_s*>(msg)->object.get() == self->playerCursor.get()) {
      self->closing = 1;
      self->playerCursor = nullptr;
    }
  } else if (id == kMsgCanClose) {
    auto* words = reinterpret_cast<uiBorderMsgWords_s*>(msg);
    words->word0C = (self->listShown == 0 ? 1u : 0u) & words->word0C;
  } else if (id == kMsgEnable) {
    auto* words = reinterpret_cast<uiBorderMsgWords_s*>(msg);
    if (words->word04 != 0) {
      if (self->enabled == 0) {
        BouncerBoard__meSetEnabled(self, 1);
      }
    } else {
      self->selecting = 1;
    }
    if (self->closing != 0) {
      BouncerBoard__meSetEnabled(self, 0);
      self->closing = 0;
    }
    words->word08 = self->enabled;
  } else if (id == kMsgPlayerChanged) {
    const auto* player = static_cast<const player::playerInst_s*>(reinterpret_cast<const uiBorderMsgObject_s*>(msg)->object.get());
    if (player::playerInstIsLocal(player) != 0) {
      BouncerBoard__meSetEnabled(self, self->enabled);
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_825E2768, BouncerBoard__GameMessageHandler);

// BouncerBoard_meOpen(this, second): the board opened for the main or the other cursor of its scene: the cursor
// hijacked (its avatars' textures and effects stopped and a can do count taken, unless its scene owns it), held (once),
// its camera told the board holds it, the board given the cursor's user, the grid refreshed, the list reset, the grid
// cursor put on the first cell, the board given the focus and a can do count taken.
void BouncerBoard_meOpen(uiBouncerBoard_s* self, uint32_t second) {
  cursor::cursorInst_s* cursor = BorderSceneCursor(self->scene.scene.system->scene, second);
  // Retail quirk: without a cursor the original reads +224 of guest address 0; natively the board does not open.
  if (cursor == nullptr) {
    return;
  }
  cursor::cursorMarker_s* marker = cursor->marker;
  if (!SceneOwnsCursor(marker) && marker->hidden != 1) {
    for (avatar::avatarInst_s* token : marker->tokens) {
      entity::CursorAvatarOf(token)->texture->shown = 0;
      entity::entityAvatarPinataCursor_meStopFx(token);
    }
    const int32_t subGarden = support::supportSceneIsThisASubGardenScene(marker->cursor->base.scene);
    if (subGarden == 0 || uiGameCanDoGetCurrentSet() == 1) {
      CountCanDo(subGarden, kCanDoCursor);
    }
    marker->hideHeld = 1;
    marker->hidden = 1;
  }
  if (cursor->locks.hijacked == 0) {
    const int32_t holds = cursor->holdCount;
    cursor->locks.hijacked = 1;
    cursor->holdCount = holds + 1;
  }
  // The camera avatar's message handler (its object's class table) told the board's avatar holds it.
  auto* camera = reinterpret_cast<obj::objInst_s*>(CursorCamera(cursor)->avatar.get());
  uiBorderMsgCameraHold_s msg;
  obj::objMsgInit(&msg.head, kMsgCameraHold);
  msg.holder = self->boardAvatar;
  msg.held = 1;
  camera->func->message(camera, &msg.head);
  self->scene.localPlayer = second;
  self->playerCursor = cursor;
  self->scene.scene.user = static_cast<uint8_t>(pad::padInfoGetUser(cursor->controls->pad));
  self->listShown = 1;
  BouncerBoard__meRefreshGrid(self->grid);
  BouncerBoardList_meReset(self->list);
  uiBuilderGridCursor_s* buttons = self->cursor;
  buttons->x = 0;
  buttons->y = 0;
  buttons->floor = 0;
  buttons->targetX = 0;
  buttons->targetY = 0;
  buttons->targetFloor = 0;
  buttons->cell = nullptr;
  uiXuiElementGetPosition(buttons->element, &buttons->position);
  buttons->sliding = 0;
  buttons->slide = {0.0f, 0.0f, 0.0f};
  buttons->slideProgress = 0.0f;
  buttons->spin = 0.0f;
  BuilderGridCursor__SetCell(buttons, 0, 0, 0);
  self->scene.scene.takesFocus = 1;
  XuiFocusManager__GiveFocusTo(self->scene.scene.system->focusManager, self->scene.scene.id);
  self->scene.scene.focusGiven = 1;
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    CountCanDo(set, kCanDoBoard);
  }
}
DETIP_NATIVE(sub_825E29A8, BouncerBoard_meOpen);

// BouncerBoard_meClose(this): the board closed: the cursor it held (else its scene's main cursor) given back its
// avatars' textures and effects and its can do count (unless its scene owns it), the board's flags cleared, the grid
// cursor's icon and every row hidden and their images emptied, the panel back to the first resident, the grid's icons
// not wanted let go, the board's focus removed, the cursor let go (when the board held one) and its camera reset, and
// the board's can do count dropped (not below 0).
void BouncerBoard_meClose(uiBouncerBoard_s* self) {
  cursor::cursorInst_s* cursor = self->playerCursor;
  if (cursor == nullptr) {
    cursor = BorderSceneCursor(self->scene.scene.system->scene, 0);
  }
  // Retail quirk: without a cursor the original reads +224 of guest address 0; natively the cursor's part is skipped.
  if (cursor != nullptr) {
    cursor::cursorMarker_s* marker = cursor->marker;
    if (!SceneOwnsCursor(marker) && marker->hidden != 0) {
      for (avatar::avatarInst_s* token : marker->tokens) {
        entity::entityAvatarPinataCursorInst_s* part = entity::CursorAvatarOf(token);
        part->texture->shown = 1;
        part->lightOn = 1;
        if (part->target.inst != nullptr) {
          entity::entityAvatarPinataCursor_meStartFx(token);
        }
      }
      uiGameCanDoReleaseForScene88(marker->cursor->base.scene);
      marker->hideHeld = 0;
      marker->hidden = 0;
    }
  }
  self->selecting = 0;
  self->closing = 0;
  self->enabled = 0;
  self->listShown = 0;
  XuiElementSetShow(self->cursor->element, 0);
  uiBouncerBoardList_s* list = self->list;
  for (uiBouncerBoardListRow_s& row : list->rows) {
    XuiElementSetShow(row.image, 0);
    XuiElementSetShow(row.backdrop, 0);
    XuiElementSetShow(row.cross, 0);
    ClearImage(row.image);
  }
  list->panelEntry = nullptr;
  BouncerBoardList_meShowNextResident(list, 1);
  uiBouncerBoardGrid_s* grid = self->grid;
  for (int32_t i = 0; i < grid->count; ++i) {
    LetGoGridIcon(&grid->entries[i], false);
  }
  self->scene.scene.takesFocus = 0;
  XuiFocusManager___MeRemoveHandle(self->scene.scene.system->focusManager, self->scene.scene.id);
  const cursor::cursorInst_s* took = self->playerCursor;
  self->scene.scene.focusGiven = 0;
  if (cursor != nullptr) {
    if (took != nullptr && cursor->locks.hijacked != 0) {
      const int32_t holds = cursor->holdCount;
      cursor->locks.hijacked = 0;
      cursor->holdCount = holds - 1;
    }
    cursor::cursorCameraResetDefaultCamera(CursorCamera(cursor), 0, 0);
  }
  self->playerCursor = nullptr;
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    int32_t* board = uiGameCanDoGetCount(set, kCanDoBoard);
    if (*board > 0) {
      *board -= 1;
    }
    int32_t* total = uiGameCanDoGetCount(set, kCanDoTotal);
    if (*total > 0) {
      *total -= 1;
    }
  }
}
DETIP_NATIVE(sub_825E2C20, BouncerBoard_meClose);

// BouncerBoardGrid_meConstruct(this, board): an entry for every species (tags 3 to 168) the topmost garden's bouncer
// board may unlock: the grid, its tag, its stats' sort order, its name, no icon yet, the garden's allowed flag of it
// and its icon's aid; each goes into the order. The rest of the 166 entries are emptied (tag 1) and ordered after them.
void BouncerBoardGrid_meConstruct(uiBouncerBoardGrid_s* self, uiBouncerBoard_s* board) {
  constexpr int32_t kFirstTag = 3;
  self->board = board;
  self->unlockedCount = 0;
  self->count = 0;
  for (uint32_t i = 0; i < kBouncerBoardSpecies; ++i) {
    const int32_t tag = kFirstTag + static_cast<int32_t>(i);
    // The original passes the board as a leftover argument; the topmost garden takes none.
    const garden::gardenMain_s* known = garden::gardenMainGetTopMostGarden();
    // Retail quirk: without a garden the original reads +240 of guest address 0.
    if (known == nullptr || known->bouncerBoard.board == nullptr || garden::gardenBouncerBoardFlags(&known->bouncerBoard).unlockable[i] == 0) {
      continue;
    }
    uiBouncerBoardGridEntry_s* entry = &self->entries[self->count];
    stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
    const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
    const char16_t* name = pinataobj::pinataobjGetLocNameOfStats(stats);
    entry->grid = self;
    entry->tag = tag;
    // Retail quirk: without stats the original reads +668 of guest address 0.
    entry->order = stats != nullptr ? stats::statsCommonGetSortOrder(stats) : 0;
    CopyName(entry->name, kBouncerBoardNameChars, name);
    entry->icon = nullptr;
    entry->iconState = kBouncerIconNone;
    entry->wanted = 0;
    entry->unlocked = 0;
    const garden::gardenMain_s* garden = TopGarden();
    entry->allowed = garden != nullptr && garden->bouncerBoard.board != nullptr ? garden::gardenBouncerBoardFlags(&garden->bouncerBoard).allowed[i] : 0;
    stats::statsCommonGetIconAid(stats, entry->iconAid);
    // Retail quirk: without the stats unit the original writes guest address 8.
    if (unit != nullptr) {
      unit->refCount -= 1;
    }
    self->order[self->count] = entry;
    self->count += 1;
  }
  const int32_t count = self->count;
  if (count < static_cast<int32_t>(kBouncerBoardSpecies)) {
    for (uint32_t index = static_cast<uint32_t>(count); index < kBouncerBoardSpecies; ++index) {
      uiBouncerBoardGridEntry_s* entry = &self->entries[index];
      entry->grid = nullptr;
      entry->tag = 1;
      entry->icon = nullptr;
      entry->iconState = kBouncerIconNone;
      entry->wanted = 0;
      entry->unlocked = 0;
      entry->allowed = 0;
      self->order[index] = entry;
    }
  }
}
DETIP_NATIVE(sub_825E2FA0, BouncerBoardGrid_meConstruct);

// BouncerBoardList_meConstruct(this, board): the list's 20 rows found by their numbered ids (the portrait's image,
// backdrop and cross), the image's and backdrop's home positions kept (when they are elements) and every element hidden,
// the image emptied; the slide stopped, the large portrait's four elements found and the first resident shown.
void BouncerBoardList_meConstruct(uiBouncerBoardList_s* self, uiBouncerBoard_s* board) {
  static constexpr const char16_t* kRowFormats[3] = {u"portrait_image_%02d", u"portrait_backdrop_%02d", u"portrait_cross_%02d"};  // 0x8214FFA0, 0x8214FFC8, 0x8214FFF8
  static constexpr const char16_t* kPanelIds[kBouncerPanelElements] = {u"portrait_image_large", u"portrait_backdrop_large", u"portrait_cross_large", u"portrait_minicross_large"};  // 0x82150020 to 0x821500A8
  self->board = board;
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  for (uint32_t row = 0; row < kBouncerListRows; ++row) {
    uiBouncerBoardListRow_s& at = self->rows[row];
    uiXuiHandle* handles[3] = {&at.image, &at.backdrop, &at.cross};
    for (uint32_t element = 0; element < 3; ++element) {
      gl::glStringUnicodePrintf(text, kUiTextBufferSize, kRowFormats[element], row);
      uiXuiElementGetChildById(self->board->scene.scene.handle, text, handles[element]);
    }
    ml::mlVec* homes[2] = {&at.imageHome, &at.backdropHome};
    for (uint32_t element = 0; element < 2; ++element) {
      if (ElementObjectOfClass(*handles[element], uiXuiElementClass()) != nullptr) {
        uiXuiElementGetPosition(*handles[element], homes[element]);
      }
    }
    at.entry = nullptr;
    XuiElementSetShow(at.image, 0);
    XuiElementSetShow(at.backdrop, 0);
    XuiElementSetShow(at.cross, 0);
    ClearImage(at.image);
  }
  self->pages = 0;
  self->page = 0;
  self->targetPage = 0;
  self->sliding = 0;
  self->slideProgress = 0.0f;
  for (uint32_t i = 0; i < kBouncerPanelElements; ++i) {
    uiXuiElementGetChildById(self->board->scene.scene.handle, kPanelIds[i], &self->panel[i]);
  }
  self->panelEntry = nullptr;
  BouncerBoardList_meShowNextResident(self, 1);
}
DETIP_NATIVE(sub_825E3288, BouncerBoardList_meConstruct);

}  // namespace detip::native::ui
