// entity_scenecontrol_pinata_journal, native: the pinata journal scene controller: the journal avatar, its camera, the
// navigation scene and the page history whose pages open as xui scenes shown on the journal's pages, and the backdrop
// drawn behind them.

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cheats/cheats_cutscenes.h"
#include "game/db/db.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/asset/asset.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_journal/entity_avatar_pinata_journal.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_journal.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_journal/entity_scenecontrol_pinata_journal_params.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"
#include "game/video/video.h"
#include "game/video/video_types.h"

namespace detip::native::entity::scenecontrol {

// The pages read the record the controller writes as ui::JournalPage_s: one layout at every pointer size.
static_assert(sizeof(ui::JournalPage_s) == sizeof(entitySceneControlPinataJournalPage_s));
static_assert(offsetof(ui::JournalPage_s, previous) == offsetof(entitySceneControlPinataJournalPage_s, prev) && offsetof(ui::JournalPage_s, section) == offsetof(entitySceneControlPinataJournalPage_s, section));
static_assert(offsetof(ui::JournalPage_s, tag) == offsetof(entitySceneControlPinataJournalPage_s, tag) && offsetof(ui::JournalPage_s, ownPinata) == offsetof(entitySceneControlPinataJournalPage_s, avatar));
static_assert(offsetof(ui::JournalPage_s, navigation) == offsetof(entitySceneControlPinataJournalPage_s, ui) && offsetof(ui::JournalPage_s, top) == offsetof(entitySceneControlPinataJournalPage_s, topItem1));
static_assert(offsetof(ui::JournalPage_s, second) == offsetof(entitySceneControlPinataJournalPage_s, use2) && offsetof(ui::JournalPage_s, depth) == offsetof(entitySceneControlPinataJournalPage_s, depth));
static_assert(offsetof(ui::JournalPage_s, focused) == offsetof(entitySceneControlPinataJournalPage_s, enable));

// The openers build message 686 as support::supportPinataMsgJournalOpen_s: one layout at every pointer size.
static_assert(sizeof(support::supportPinataMsgJournalOpen_s) == sizeof(entitySceneControlPinataJournalMsgOpenPage_s));
static_assert(offsetof(support::supportPinataMsgJournalOpen_s, avatar) == offsetof(entitySceneControlPinataJournalMsgOpenPage_s, avatar) && offsetof(support::supportPinataMsgJournalOpen_s, index) == offsetof(entitySceneControlPinataJournalMsgOpenPage_s, index));
static_assert(offsetof(support::supportPinataMsgJournalOpen_s, topItem) == offsetof(entitySceneControlPinataJournalMsgOpenPage_s, topItem) && offsetof(support::supportPinataMsgJournalOpen_s, scroll) == offsetof(entitySceneControlPinataJournalMsgOpenPage_s, scroll));

namespace {

using Inst = entitySceneControlPinataJournalInst_s;
using Page = entitySceneControlPinataJournalPage_s;

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr uint16_t kMaxPages = 20;

// The page functions, defined further down.
void meEnableInterface(Inst* inst, uint32_t enable);
void _meOpenPage(Inst* inst, Page* page, uint32_t turn, uint32_t flip, uint32_t kind);
Page* entitySceneControlPinataJournal_meAllocPageParams(Inst* inst);
void entitySceneControlPinataJournal_meNavigateBack(Inst* inst, uint32_t all, uint32_t sameKind);
constexpr uint32_t kOpenLayout = 22;

// The modes of the journal (+0xA0) while the interface is off: opened, turning and turned back.
bool InterfaceIsOff(int32_t mode) {
  return mode == 2 || mode == 3 || mode == 5;
}

// The top page of the history (the block before its top), whether or not the history is empty.
Page* TopPage(ds::dsList2_s* list) {
  return reinterpret_cast<Page*>(list->top.get() - list->blockSize);
}

// The top page of the history taken off (the dsList2_s count and top stepped back).
void PopPage(ds::dsList2_s* list) {
  list->listSize = static_cast<uint16_t>(list->listSize + 0xFFFFu);
  list->top = list->top.get() - list->blockSize;
}

// A fresh page's common fields: its kind, the ui, its content and layout (39, 4), and the avatar and tag.
void FillPage(Inst* inst, Page* page, uint32_t kind, int32_t content, avatar::avatarInst_s* avatar, int32_t tag) {
  page->id = kind;
  page->ui = inst->ui;
  page->section = content;
  page->howTo = 39;
  page->awards = 4;
  page->avatar = avatar;
  page->tag = tag;
}

// The scroll field of the page before a page of `kind`, or 0 when it is not one of that kind.
int32_t FromPreviousOfKind(const Page* previous, uint32_t kind, int32_t Page::*field) {
  if (previous != nullptr && previous->id == kind) {
    return previous->*field;
  }
  return 0;
}

// A list page (the computer records, the residents, the lists of kinds 1, 6, 7 and 17): `kind` showing `content`, its
// top item `item`, the scroll kept from the page before when that was the same list.
void OpenListPage(Inst* inst, int32_t item, uint32_t kind, int32_t content) {
  Page* const page = entitySceneControlPinataJournal_meAllocPageParams(inst);
  const Page* const previous = page->prev;
  FillPage(inst, page, kind, content, nullptr, 1);
  page->topItem1 = item;
  page->index1 = FromPreviousOfKind(previous, kind, &Page::index1);
  page->topItem2 = 0;
  page->index2 = FromPreviousOfKind(previous, kind, &Page::index2);
  page->use2 = 0;
  page->enable = 0;
  _meOpenPage(inst, page, 2, 0, kOpenLayout);
}

// A scene of the xui system closed, its transitions cut short and destroyed.
void DestroyScene(ui::uiXuiSystem_s* system, uint32_t handle) {
  void* const scene = ui::uiXuiSystemGetInstance(system, handle);
  if (scene == nullptr) {
    return;
  }
  ui::uiXuiSceneMeCloseFromHandle(scene);
  void* const object = ui::uiXuiSceneGetOwnObject(scene);
  if (object == nullptr) {
    return;
  }
  ui::uiXuiSceneInterruptTransitions(object);
  ui::uiXuiDestroyObject(object);
}

// The journal's hold on the current can do set (sets 0 and 1 have them): its counter (+132) and the set's hold count
// (+244), raised while the journal is open and lowered again (never below 0).
constexpr uint32_t kCanDoJournal = 132;
constexpr uint32_t kCanDoTotal = 244;

void RaiseModeCounts() {
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    for (const uint32_t offset : {kCanDoJournal, kCanDoTotal}) {
      int32_t* const count = ui::uiGameCanDoGetCount(set, offset);
      ++*count;
    }
  }
}

void LowerModeCounts() {
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    for (const uint32_t offset : {kCanDoJournal, kCanDoTotal}) {
      int32_t* const count = ui::uiGameCanDoGetCount(set, offset);
      if (*count > 0) {
        --*count;
      }
    }
  }
}

// The class's getSize, constructor, destructor, message and tick slots.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, entitySceneControlPinataJournalParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823E4C40, meGetSize);

// meInstTick(inst): a scene waiting to be destroyed (-1 for none) has its transitions cut short and is destroyed.
void meInstTick(Inst* inst) {
  const uint32_t handle = inst->page.toDestroy;
  if (static_cast<int32_t>(handle) == -1) {
    return;
  }
  void* const scene = ui::uiXuiSystemGetObject(ui::uiSystemInstGetXuiSystem(), handle);
  if (scene != nullptr) {
    ui::uiXuiSceneInterruptTransitions(scene);
    ui::uiXuiDestroyObject(scene);
  }
  inst->page.toDestroy = kNone;
}
DETIP_NATIVE(sub_823E5120, meInstTick);

// meFinishedFirstSightingCallback(inst): event 18 once the first sighting is shown.
void meFinishedFirstSightingCallback([[maybe_unused]] void* inst) {
  app::appSceneSwitchToThread(18);
}
DETIP_NATIVE(sub_823E6B78, meFinishedFirstSightingCallback);

// meInstDestruct(inst): the journal avatar removed, the camera disconnected, the page history destroyed, the
// journal's asset unit closed, the journal's use counts of the current mode lowered (modes 0 and 1) and both of its
// remote camera scenes destroyed.
void meInstDestruct(Inst* inst) {
  RemoveAvatar(inst->avatar.inst);
  inst->avatar.inst = nullptr;
  cam::camManDisconnect(&inst->cam.virt);
  ds::dsList2Destruct(&inst->history);
  asset::assetManCloseData(inst->backdrop);
  inst->backdrop = nullptr;
  LowerModeCounts();
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return;
  }
  DestroyScene(system, inst->mateCamera);
  DestroyScene(system, inst->cutsceneCamera);
}
DETIP_NATIVE(sub_823E4FC8, meInstDestruct);

// meShowCutscene(inst, cutscene, cue, sceneId, c, d): the app scene of `sceneId` switched to, and the cutscene camera of
// the in game ui shown on it at normal speed, its end reported to meFinishedFirstSightingCallback; the camera kept.
void meShowCutscene(Inst* inst, const uint8_t* cutscene, const char* cue, int32_t sceneId, uint32_t c, uint32_t d) {
  constexpr float kNormalSpeed = 1.0f;  // 0x8215C734
  app::appScene_s* const scene = app::appSceneGetSceneById(sceneId);
  app::appSceneSwitchToThread(static_cast<uint32_t>(sceneId));
  void* const alls = ui::uiGameGetIngameAllsObj();
  const cheats::CutsceneReplay replay;  // native only: No Cutscenes leaves the journal's replay to play (game/cheats)
  inst->cutsceneCamera = ui::uiGameShowCutsceneRemoteCamera(scene, alls, cutscene, cue, kNormalSpeed, 1, meFinishedFirstSightingCallback, inst, 1, 1, nullptr, 0, static_cast<int32_t>(c), d);
}
DETIP_NATIVE(sub_823E6210, meShowCutscene);

// meJournalAvatarCallback(event, inst): the journal avatar's events: opened (0: mode 2), closed (1: mode 1), turning
// (2: mode 5, 3: mode 3) and turned (4: mode 4) switch the interface back on when it was off (modes 2, 3 and 5) and
// off again for 0, 2 and 3; event 5 makes the waiting page the one to destroy.
void meJournalAvatarCallback(uint32_t event, void* user) {
  Inst* const inst = static_cast<Inst*>(user);
  const auto setMode = [inst](int32_t mode, bool disable) {
    if (InterfaceIsOff(inst->mode)) {
      meEnableInterface(inst, 1);
    }
    inst->mode = mode;
    if (disable) {
      meEnableInterface(inst, 0);
    }
  };
  switch (event) {
    case 0:
      setMode(2, true);
      break;
    case 1:
      setMode(1, false);
      break;
    case 2:
      setMode(5, true);
      break;
    case 3:
      setMode(3, true);
      break;
    case 4:
      setMode(4, false);
      break;
    case 5: {
      const uint32_t pending = inst->page.previous;
      if (static_cast<int32_t>(pending) != -1) {
        inst->page.toDestroy = pending;
        inst->page.previous = kNone;
      }
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_823E6340, meJournalAvatarCallback);

// meTurnToMenuPage(inst, item): the menu page (kind 0 showing `item`) opened with a page flip.
void meTurnToMenuPage(Inst* inst, int32_t item) {
  Page* const page = entitySceneControlPinataJournal_meAllocPageParams(inst);
  FillPage(inst, page, 0, item, nullptr, 1);
  page->topItem1 = 0;
  page->index1 = 0;
  page->topItem2 = 0;
  page->index2 = 0;
  page->use2 = 0;
  page->enable = 1;
  _meOpenPage(inst, page, 2, 1, kOpenLayout);
}
DETIP_NATIVE(sub_823E6530, meTurnToMenuPage);

// meTurnToComputerRecordsPage(inst, item): the computer records list (kind 16, content 57).
void meTurnToComputerRecordsPage(Inst* inst, int32_t item) {
  OpenListPage(inst, item, 16, 57);
}
DETIP_NATIVE(sub_823E65D0, meTurnToComputerRecordsPage);

// meTurnToEntryPage(inst, kind, tag, avatar, layout): an entry page (content 63), unless it is the page open already.
void meTurnToEntryPage(Inst* inst, uint32_t kind, int32_t tag, avatar::avatarInst_s* avatar, uint32_t layout) {
  ds::dsList2_s* const list = &inst->history;
  if (list->top.get() != list->base.get()) {
    const Page* const current = TopPage(list);
    if (current != nullptr && current->id == kind && current->avatar.get() == avatar && current->tag == tag) {
      return;
    }
  }
  Page* const page = entitySceneControlPinataJournal_meAllocPageParams(inst);
  FillPage(inst, page, kind, 63, avatar, tag);
  page->topItem1 = 0;
  page->index1 = 0;
  page->topItem2 = 0;
  page->index2 = 0;
  page->use2 = 0;
  page->enable = 0;
  _meOpenPage(inst, page, 2, 0, layout);
}
DETIP_NATIVE(sub_823E66B8, meTurnToEntryPage);

// meTurnToResidentsPage(inst, item): the residents list (kind 13, content 63).
void meTurnToResidentsPage(Inst* inst, int32_t item) {
  OpenListPage(inst, item, 13, 63);
}
DETIP_NATIVE(sub_823E6790, meTurnToResidentsPage);

// meInstConstruct(inst, params): the journal controller: its asset opened with its time, its camera ("Little-Johnny-
// Journal Cam") set up from the params' view, connected and made current; the navigation scene (66) opened under the
// ui's user and its object kept as the ui; no open, waiting or doomed page; the journal avatar's place, rotation, tag
// and scale from the params (on a 4:3 screen moved up 1.3 and scaled by 0.85); an empty history of 20 pages; the
// photos' asset id copied; the interface switched back on when it was off, mode 4, the current mode's use counts
// raised and no remote camera scenes. 1.
int32_t meInstConstruct(Inst* inst, const entitySceneControlPinataJournalParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  constexpr char kNameCam[] = "Little-Johnny-Journal Cam";
  constexpr uint32_t kSceneNavigation = 66;
  constexpr float kNarrowRaise = 1.3f;   // 0x821300B0
  constexpr float kNarrowScale = 0.85f;  // 0x82BF7BF8
  static void* navigationClass = nullptr;  // the class static of L"JournalNavigation" (0x83D21490)
  [[maybe_unused]] static void* sceneClass = nullptr;  // the class static of its base L"XuiScene" (0x83D2148C)
  inst->backdrop = asset::assetManOpen_821D1CD0(params->journalAid);
  inst->backdropTiles = params->time;
  cam::camVirt_s* const camera = &inst->cam.virt;
  cam::camVirtInit(camera, kNameCam, 1);
  inst->cam.pos = params->camPos;
  inst->cam.pitch = params->camPitch;
  inst->cam.yaw = params->camYaw;
  camera->pos = inst->cam.pos;
  camera->rot = {inst->cam.pitch, inst->cam.yaw, 0.0f};
  cam::camManConnect(0, camera);
  cam::camManSetCameraViewX(0, kNameCam);
  inst->cam.connected = 1;
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  const uint32_t handle = ui::uiXuiSystemOpenScene(system, kSceneNavigation, nullptr, ui::uiSystemInstGetUserIndex(), inst, 0, kNone, 0, 0, 0, 0);
  if (navigationClass == nullptr) {
    navigationClass = ui::uiXuiFindClass(u"JournalNavigation");
    sceneClass = ui::uiXuiFindClass(u"XuiScene");
  }
  // The handle's object and its instance, as XuiSystem_c::GetInstance looks them up. Retail quirk: the ui is left as it
  // was (natively null) when the handle is not an object.
  void* const navigation = ui::uiXuiSystemGetInstance(system, handle);
  inst->page.current = kNone;
  inst->page.previous = kNone;
  inst->page.toDestroy = kNone;
  inst->ui = navigation;
  const int32_t wide = static_cast<int32_t>(video::videoMainGetWideScreen());
  inst->avatar.pos = params->avatarPos;
  inst->avatar.rot = params->avatarRot;
  const float scale = params->avatarScale;
  inst->avatar.inst = nullptr;
  inst->avatar.scale = scale;
  inst->avatar.tag = params->avatarTag;
  if (wide == 0) {
    inst->avatar.pos.y += kNarrowRaise;
    inst->avatar.scale = scale * kNarrowScale;
  }
  ds::dsList2ConstructX(&inst->history, static_cast<int32_t>(sizeof(Page)), kMaxPages, 1);
  inst->history.listSize = 0;
  inst->history.top = inst->history.base;
  CopyAssetId(inst->photos, params->photosAid);
  if (InterfaceIsOff(inst->mode)) {
    meEnableInterface(inst, 1);
  }
  inst->mode = 4;
  RaiseModeCounts();
  inst->mateCamera = kNone;
  inst->cutsceneCamera = kNone;
  return 1;
}
DETIP_NATIVE(sub_823E4CF0, meInstConstruct);

// The message 686 opener of an entry list page (content 63) with the given layout, its item and scroll; avatar none,
// tag 1 and the rest cleared. Opened with no flip.
void OpenEntriesPage(Inst* inst, uint32_t kind, int32_t layout12, int32_t layout16, int32_t item, int32_t scroll36, int32_t scroll44) {
  Page* const page = entitySceneControlPinataJournal_meAllocPageParams(inst);
  FillPage(inst, page, kind, 63, nullptr, 1);
  page->howTo = layout12;
  page->awards = layout16;
  page->topItem1 = item;
  page->index1 = scroll36;
  page->topItem2 = 0;
  page->index2 = scroll44;
  page->use2 = 0;
  page->enable = 0;
  _meOpenPage(inst, page, 2, 0, kOpenLayout);
}

// A list page of entries whose tag the message gives, its scroll kept from the page before when that was the same list
// (as OpenListPage).
void OpenIndexedListPage(Inst* inst, int32_t item, uint32_t kind, int32_t tag) {
  Page* const page = entitySceneControlPinataJournal_meAllocPageParams(inst);
  const Page* const previous = page->prev;
  FillPage(inst, page, kind, 63, nullptr, tag);
  page->topItem1 = item;
  page->index1 = FromPreviousOfKind(previous, kind, &Page::index1);
  page->topItem2 = 0;
  page->index2 = FromPreviousOfKind(previous, kind, &Page::index2);
  page->use2 = 0;
  page->enable = 0;
  _meOpenPage(inst, page, 2, 0, kOpenLayout);
}

// Message 686: the page of the message's kind opened.
void TurnToPage(Inst* inst, const entitySceneControlPinataJournalMsgOpenPage_s* msg) {
  const uint32_t kind = msg->kind;
  switch (kind) {
    case 0:
      meTurnToMenuPage(inst, static_cast<int32_t>(msg->item));
      break;
    case 1:
    case 17:
      OpenListPage(inst, static_cast<int32_t>(msg->topItem), kind, static_cast<int32_t>(msg->item));
      break;
    case 2:
      meTurnToEntryPage(inst, 2, static_cast<int32_t>(msg->index), msg->avatar, msg->scroll);
      break;
    case 3:
      OpenEntriesPage(inst, 3, static_cast<int32_t>(msg->layout12), 4, 0, 0, 0);
      break;
    case 4: {
      const int32_t scroll = static_cast<int32_t>(msg->scroll);
      OpenEntriesPage(inst, 4, 39, static_cast<int32_t>(msg->layout16), static_cast<int32_t>(msg->topItem), scroll, scroll);
      break;
    }
    case 5: {
      const int32_t item = static_cast<int32_t>(msg->topItem);
      Page* const page = entitySceneControlPinataJournal_meAllocPageParams(inst);
      const Page* const previous = page->prev;
      FillPage(inst, page, 5, 63, nullptr, 1);
      page->topItem1 = item;
      page->index1 = FromPreviousOfKind(previous, 5, &Page::index1);
      page->topItem2 = 0;
      page->index2 = 0;
      page->use2 = 0;
      page->enable = 0;
      _meOpenPage(inst, page, 2, 0, kOpenLayout);
      break;
    }
    case 6:
    case 7:
      OpenListPage(inst, static_cast<int32_t>(msg->topItem), kind, 63);
      break;
    case 8:
      OpenIndexedListPage(inst, static_cast<int32_t>(msg->topItem), 8, static_cast<int32_t>(msg->index));
      break;
    case 9:
    case 11:
      OpenEntriesPage(inst, kind, 39, 4, 0, 0, 0);
      break;
    case 10:
      OpenEntriesPage(inst, 10, 39, 4, 0, static_cast<int32_t>(msg->topItem), 0);
      break;
    case 12:
      OpenEntriesPage(inst, 12, 39, 4, 0, 0, static_cast<int32_t>(msg->scroll));
      break;
    case 13:
      meTurnToResidentsPage(inst, static_cast<int32_t>(msg->topItem));
      break;
    case 16:
      meTurnToComputerRecordsPage(inst, static_cast<int32_t>(msg->topItem));
      break;
    default:
      break;
  }
}

// Message 243, an xui scene going: when it shows a render texture, the journal's page override showing that texture
// (the two page overrides, then the two pairs) is set to the blank page texture, or to none.
void ShowPageTexture(Inst* inst, const entitySceneControlPinataJournalMsgSceneDestroying_s* msg) {
  avatar::avatarInst_s* const journal = inst->avatar.inst;
  if (journal == nullptr) {
    return;
  }
  void* const scene = msg->scene;
  if (ui::uiXuiSceneHasRenderTexture(scene) == 0) {
    return;
  }
  const void* const texture = ui::uiXuiSceneGetRenderTexture(scene);
  void* const shown = entity::entityAvatarPinataJournalHasBlankTexture() != 0 ? entity::entityAvatarPinataJournalGetBlankTexture() : nullptr;
  for (uint32_t i = 0; i < 2; ++i) {
    gl::glModelTexOverride_s* const override = entity::entityAvatarPinataJournalGetCoverOverride(journal, i);
    if (texture == gl::glModelTexOverrideGetTexture(override)) {
      gl::glModelTexOverrideReplaceTexture(override, shown, 0);
      return;
    }
  }
  for (uint32_t pair = 0; static_cast<int32_t>(pair) < 2; ++pair) {
    for (uint32_t i = 0; i < 2; ++i) {
      gl::glModelTexOverride_s* const override = entity::entityAvatarPinataJournalGetPageOverride(journal, pair, i);
      if (texture == gl::glModelTexOverrideGetTexture(override)) {
        gl::glModelTexOverrideReplaceTexture(override, shown, 0);
        return;
      }
    }
  }
}

// Message 693, a first sighting of the tag: its audio cue and cutscene, shown as scene 33 or 34 for the tags whose
// shortest name holds "zz1" or "zz2", else 1, with whether the tag is unlocked.
void ShowFirstSighting(Inst* inst, const entitySceneControlPinataJournalMsgShowIntro_s* msg) {
  uint8_t cutscene[kJournalCutsceneSize];
  char cue[kJournalCueSize];
  char cueSource[kJournalCueSize];
  std::memcpy(cue, support::supportPinataTagGetFirstSightingAudioCue(cueSource, msg->tag), kJournalCueSize);
  ui::uiGameGetFirstSightingCutscene(msg->tag, cutscene);
  int32_t sceneId = 1;
  if (tags::RegionOf(msg->tag) == tags::Region::kPinarctic) {
    sceneId = 33;
  } else if (tags::RegionOf(msg->tag) == tags::Region::kDessertDesert) {
    sceneId = 34;
  }
  const uint32_t unlocked = support::supportPinataPermissions_meIsTagUnlocked(msg->tag);
  meShowCutscene(inst, cutscene, cue, sceneId, static_cast<uint32_t>(msg->tag), unlocked);
}

// Message 695, the journal closed: the interface off, the journal closed (for the top garden scene being a sub garden
// or not), and the shown cursor of the avatar's scene put by the avatar.
void CloseJournal(Inst* inst, const entitySceneControlPinataJournalMsgBackToGarden_s* msg) {
  meEnableInterface(inst, 0);
  const int32_t subGarden = support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene());
  ui::uiSystemPinataCloseJournal(inst->base.scene, 1, static_cast<uint32_t>(subGarden));
  avatar::avatarInst_s* const avatar = msg->avatar;
  app::appScene_s* const scene = avatar->scene;
  cursor::cursorInst_s* cursor = nullptr;
  if (scene != nullptr) {
    cursor = scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0);
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  cursor::cursorInstSetPosAndRot(cursor, &pos, nullptr, 1);
}

// entitySceneControlPinataJournal_meInstMessage(inst, msg): the journal's messages: 160 its avatar gone, 163 the scene
// begins (the journal avatar spawned, its events heard, the ui told), 173 stale scene handles cleared, 181 and 182 its
// camera off and on, 243 a page texture, 660 a switch answered no, 686 a page turned to, 689 back a page (or the
// journal closed from the first page: the message answers 1), 693 a first sighting, 694 the mate camera shown, 695 the
// journal closed, 696 a cutscene. Then the scene controller's own handler.
void entitySceneControlPinataJournal_meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kStaleHandle = 0xEEEEEEEEu;
  constexpr uint32_t kMsgJournalSpawned = 690;
  switch (msg->id) {
    case 160:
      if (AsMsg<entitySceneControlPinataJournalMsgAvatarRemoved_s>(msg)->avatar.get() == inst->avatar.inst.get()) {
        inst->avatar.inst = nullptr;
      }
      break;
    case 163: {
      avatar::avatarInst_s* const journal = spawn::spawn_supportPinataCreateGeneralEx(inst->base.scene, &inst->avatar.pos, &inst->avatar.rot, inst->avatar.tag, 0u, 3, inst->avatar.scale, 0.0f);
      inst->avatar.inst = journal;
      entity::entityAvatarPinataJournalSetListener(journal, meJournalAvatarCallback, inst);
      obj::objMsg_s spawned;
      obj::objMsgInit(&spawned, kMsgJournalSpawned);
      ui::uiSystemMessageHandler(&spawned);
      break;
    }
    case 173:
      if (inst->page.current == kStaleHandle) {
        inst->page.current = kNone;
      }
      if (inst->page.previous == kStaleHandle) {
        inst->page.previous = kNone;
      }
      if (inst->page.toDestroy == kStaleHandle) {
        inst->page.toDestroy = kNone;
      }
      break;
    case 181:
      if (inst->cam.connected != 0) {
        cam::camManDisconnect(&inst->cam.virt);
        inst->cam.connected = 0;
      }
      break;
    case 182:
      if (inst->cam.connected == 0) {
        cam::camManConnect(0, &inst->cam.virt);
        inst->cam.connected = 1;
      }
      break;
    case 243:
      ShowPageTexture(inst, AsMsg<entitySceneControlPinataJournalMsgSceneDestroying_s>(msg));
      break;
    case 660:
      AsMsg<entitySceneControlPinataJournalMsgProposeSwitch_s>(msg)->allowed = 0;
      break;
    case 686:
      TurnToPage(inst, AsMsg<entitySceneControlPinataJournalMsgOpenPage_s>(msg));
      break;
    case 689: {
      auto* const back = AsMsg<entitySceneControlPinataJournalMsgNavigateBack_s>(msg);
      if (inst->history.listSize <= 1 && (back->all == 0 || back->sameKind != 0)) {
        meEnableInterface(inst, 0);
        ui::uiSystemPinataCloseJournal(inst->base.scene, 0, 0);
        back->closed = 1;
      } else {
        entitySceneControlPinataJournal_meNavigateBack(inst, back->all, back->sameKind);
        back->closed = 0;
      }
      break;
    }
    case 693:
      ShowFirstSighting(inst, AsMsg<entitySceneControlPinataJournalMsgShowIntro_s>(msg));
      break;
    case 694: {
      auto* const dance = AsMsg<entitySceneControlPinataJournalMsgShowMateDance_s>(msg);
      void* const alls = ui::uiGameGetIngameAllsObj();
      inst->mateCamera = ui::uiGameShowMateRemoteCamera(alls, nullptr, nullptr, dance->tag, 1, 0, 0, 0, nullptr, 1, dance->hybrid);
      break;
    }
    case 695:
      CloseJournal(inst, AsMsg<entitySceneControlPinataJournalMsgBackToGarden_s>(msg));
      break;
    case 696: {
      auto* const cutscene = AsMsg<entitySceneControlPinataJournalMsgShowCutscene_s>(msg);
      meShowCutscene(inst, cutscene->cutscene, cutscene->cue, 1, 1, 1);
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823E52C8, entitySceneControlPinataJournal_meInstMessage);

// meInstDraw(inst, drawParams): the backdrop over the whole screen, behind the journal: its texture's current frame
// through the screen quad and copy shaders, without blending or the alpha test, repeated backdropTiles times across
// and as often down as keeps the texture's shape on the screen's. (The original reads the texture without checking
// that it opened; nothing is drawn natively when it did not.)
void meInstDraw(scene::sceneControlObjInst_s* control, [[maybe_unused]] uint32_t drawParams) {
  constexpr uint64_t kSampler0 = 0x80000000u;  // the dirty bit of sampler 0
  Inst* const inst = reinterpret_cast<Inst*>(control);
  gpu::D3DDevice* const device = render::renderGetDevice();
  auto* const backdrop = static_cast<db::dbTexture_s*>(inst->backdrop.get());
  if (device == nullptr || backdrop == nullptr) {
    return;
  }
  render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(render::renderShaderId::kScreenQuadVertexShader));
  render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(render::renderShaderId::kCopyPixelShader));
  render::renderDeviceSetAlphaBlendEnable(device, 0);
  render::renderDeviceSetAlphaTestEnable(device, 0);
  const video::videoParams_s& screen = *video::videoMainGetParams();
  const float width = static_cast<float>(static_cast<int32_t>(screen.width));
  const float height = static_cast<float>(static_cast<int32_t>(screen.height));
  const ml::mlVec2 topLeft{0.0f, 0.0f};
  const ml::mlVec2 bottomRight{width, height};
  const render::TextureRef frame = db::dbTextureGetCurrentFrameHeader(backdrop);
  render::renderDeviceSetTexture(device, 0, frame.texture, frame.frame, kSampler0);
  const float tiles = inst->backdropTiles;
  render::drawScreenRect(&topLeft, &bottomRight, 0, device, tiles, height / width * tiles);
}
DETIP_NATIVE(sub_823E5190, meInstDraw);

}  // namespace

// entitySceneControlPinataJournalClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataJournalClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataJournal_meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
    funcs.draw = meInstDraw;
  });
}
DETIP_NATIVE(sub_823E4C58, entitySceneControlPinataJournalClassFuncGet);

namespace {

// meEnableInterface(inst, enable): the open page scene's interface ability (194) switched, and the top page enabled to
// match.
void meEnableInterface(entitySceneControlPinataJournalInst_s* inst, uint32_t enable) {
  void* const object = ui::uiXuiSystemGetObject(ui::uiSystemInstGetXuiSystem(), inst->page.current);
  ui::uiScenePinataModifyAbility(ui::uiScenePinataGetObjectFromHandle(object), 194, enable);
  Page* const top = TopPage(&inst->history);
  if (top != nullptr) {
    top->enable = enable;
  }
}
DETIP_NATIVE(sub_823E62D0, meEnableInterface);

}  // namespace

// entitySceneControlPinataJournalPage_Serialise(stream, page): the page (60 bytes on the guest): id, prev, section,
// howTo, awards, tag, avatar, topItem1, index1, topItem2, index2, use2, depth, enable.
int32_t entitySceneControlPinataJournalPage_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataJournalPage_s* page) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Page));
  RWIntLeaveSuccess(stream, &page->id, "id");
  RWPointer(stream, &page->prev, "prev");
  RWIntLeaveSuccess(stream, &page->section, "section");
  RWIntLeaveSuccess(stream, &page->howTo, "howTo");
  RWIntLeaveSuccess(stream, &page->awards, "awards");
  RWTagLeaveSuccess(stream, &page->tag, "tag");
  RWPointer(stream, &page->avatar, "avatar");
  RWInt(stream, &page->topItem1, "topItem1");
  RWInt(stream, &page->index1, "index1");
  RWInt(stream, &page->topItem2, "topItem2");
  RWInt(stream, &page->index2, "index2");
  RWBool(stream, &page->use2, "use2");
  RWInt(stream, &page->depth, "depth");
  RWBool(stream, &page->enable, "enable");
  return 1;
}
DETIP_NATIVE(sub_823E7370, entitySceneControlPinataJournalPage_Serialise);

namespace {

// _meOpenPage(inst, page, turn, flip, kind): the open page becomes the waiting one (a waiting one is destroyed), the
// page's scene opened under the ui's user with its parameters (freed after), and its texture shown on the journal:
// flipped to with the flip animation (the journal swaps its two page textures; in journal mode 2 it goes to mode 5),
// or set as the next page otherwise.
void _meOpenPage(entitySceneControlPinataJournalInst_s* inst, entitySceneControlPinataJournalPage_s* page, uint32_t turn, uint32_t flip, uint32_t kind) {
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  const uint32_t open = inst->page.current;
  if (static_cast<int32_t>(open) != -1) {
    const uint32_t pending = inst->page.previous;
    if (static_cast<int32_t>(pending) != -1) {
      inst->page.toDestroy = pending;
      inst->page.previous = kNone;
    }
    inst->page.previous = open;
  }
  Page* const previous = page->prev;
  if (previous != nullptr) {
    previous->enable = 0;
  }
  uint32_t sceneId = 0;
  void* const params = entitySceneControlPinataJournalAllocAndInitParamsForPage(inst, page, &sceneId, kind);
  inst->page.current = ui::uiXuiSystemOpenScene(system, sceneId, params, ui::uiSystemInstGetUserIndex(), inst, 0, kNone, 0, 0, 1, 0);
  if (params != nullptr) {
    gl::glMemFree(params);
  }
  // The page's instance, as XuiSystem_c::GetInstance looks it up (inlined). Retail quirk: the scene is the frame's word
  // as it was when the handle is not an object (natively null).
  void* const scene = ui::uiXuiSystemGetInstance(system, inst->page.current);
  static_cast<ui::JournalNavigation_s*>(inst->ui.get())->owner = inst->page.current;  // the navigation tells the page of its presses
  avatar::avatarInst_s* const journal = inst->avatar.inst;
  if (flip != 0) {
    const uint32_t back = entity::entityAvatarPinataJournalGetCoverFlipFlop(journal) != 0 ? 1u : 0u;
    gl::glModelTexOverrideReplaceTexture(entity::entityAvatarPinataJournalGetCoverOverride(journal, back), ui::uiXuiSceneGetRenderTexture(scene), 0);
    const uint32_t swapped = entity::entityAvatarPinataJournalGetCoverFlipFlop(journal);
    const int32_t mode = entity::entityAvatarPinataJournalGetMode(journal);
    entity::entityAvatarPinataJournalSetCoverFlipFlop(journal, swapped == 0 ? 1u : 0u);
    if (mode == 2) {
      entity::entityAvatarPinataJournal_meSetJournalMode(journal, 5);
    }
    entity::entityAvatarPinataJournalRefreshOverrides(journal);
    return;
  }
  const uint32_t turnFlag = inst->mode == 4 ? 0u : turn;
  entity::entityAvatarPinataJournalSetNextPage(journal, ui::uiXuiSceneGetRenderTexture(scene), 0, turnFlag);
}
DETIP_NATIVE(sub_823E69E8, _meOpenPage);

// entitySceneControlPinataJournal_meAllocPageParams(inst): a new page on the history, its previous page the old top
// and its depth the pages before it. A full history (20 pages) drops its oldest page first and relinks the rest: each
// page's previous and depth renumbered, the list pages keeping their scroll from a page before of the same kind. The
// new page.
entitySceneControlPinataJournalPage_s* entitySceneControlPinataJournal_meAllocPageParams(entitySceneControlPinataJournalInst_s* inst) {
  ds::dsList2_s* const list = &inst->history;
  if (!(list->listSize < kMaxPages)) {
    ds::dsList2RemoveBlock(list, list->base);
    uint8_t* const end = list->top;
    Page* previous = nullptr;
    int32_t depth = 0;
    for (uint8_t* block = list->base; block < end; block += sizeof(Page)) {
      Page* const page = reinterpret_cast<Page*>(block);
      const uint32_t kind = page->id;
      page->prev = previous;
      page->depth = depth;
      switch (kind) {
        case 1:
        case 5:
        case 6:
        case 7:
        case 8:
        case 13:
        case 16:
        case 17:
          page->index1 = FromPreviousOfKind(previous, kind, &Page::index1);
          page->index2 = FromPreviousOfKind(previous, kind, &Page::index2);
          break;
        default:
          break;
      }
      previous = page;
      ++depth;
    }
  }
  Page* const current = list->top.get() != list->base.get() ? TopPage(list) : nullptr;
  if (list->top.get() == list->max.get()) {
    ds::meRealloc(list, list->allocSize);
  }
  Page* const page = reinterpret_cast<Page*>(list->top.get());
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = list->top.get() + list->blockSize;
  page->prev = current;
  page->depth = static_cast<int32_t>(static_cast<uint32_t>(list->listSize) - 1u);
  return page;
}
DETIP_NATIVE(sub_823E6088, entitySceneControlPinataJournal_meAllocPageParams);

// entitySceneControlPinataJournal_meNavigateBack(inst, all, sameKind): back from the top page (its enable cleared):
// one page, or with `all` every page down to the first (only those of the top page's kind with `sameKind`). Going all
// the way back lands on the first page when it is the main menu (enabled and opened with a flip), else takes that page
// off too (retail quirk: even when it is the only one) and turns to the menu. Otherwise the page reached is opened,
// with a flip when it is the menu (enabled when the page left was the menu too).
void entitySceneControlPinataJournal_meNavigateBack(entitySceneControlPinataJournalInst_s* inst, uint32_t all, uint32_t sameKind) {
  ds::dsList2_s* const list = &inst->history;
  Page* const left = TopPage(list);
  left->enable = 0;
  const uint32_t kind = left->id;
  if (list->listSize > 1) {
    PopPage(list);
    if (all != 0) {
      while (list->listSize > 1) {
        if (sameKind != 0 && static_cast<int32_t>(kind) != static_cast<int32_t>(TopPage(list)->id)) {
          break;
        }
        PopPage(list);
      }
    }
  }
  Page* const page = TopPage(list);
  if (all != 0 && sameKind == 0) {
    if (page->id != 0 || page->section != 0) {
      PopPage(list);
      meTurnToMenuPage(inst, 0);
      return;
    }
    page->enable = 1;
    _meOpenPage(inst, page, 1, 1, kOpenLayout);
    return;
  }
  const uint32_t menu = page->id == 0 ? 1u : 0u;
  if (menu != 0 && kind == 0) {
    page->enable = 1;
  }
  _meOpenPage(inst, page, 1, menu, kOpenLayout);
}
DETIP_NATIVE(sub_823E6878, entitySceneControlPinataJournal_meNavigateBack);

}  // namespace

namespace {

// The camera sub structure ("cam", 144 bytes): virt, pos, pitch, yaw.
int32_t CameraSerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataJournalCamera_s* cam) {
  using namespace serialise;
  constexpr uint32_t kNodeCamVirt = 9027;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataJournalCamera_s));
  RWStructure(stream, &cam->virt, "virt", kNodeCamVirt, 1, cam::camVirt_Serialise);
  RWStructure(stream, &cam->pos, "pos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &cam->pitch, "pitch");
  RWFloat(stream, &cam->yaw, "yaw");
  return 1;
}

// The pad sub structure ("pad", 8 bytes): info, timer.
int32_t PadSerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataJournalPad_s* pad) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataJournalPad_s));
  RWPointer(stream, &pad->info, "info");
  RWFloat(stream, &pad->timer, "timer");
  return 1;
}

// The avatar sub structure ("avatar", 36 bytes): tag, inst, pos, rot, scale.
int32_t AvatarSerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataJournalAvatar_s* avatar) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataJournalAvatar_s));
  RWTagLeaveSuccess(stream, &avatar->tag, "tag");
  RWPointer(stream, &avatar->inst, "inst");
  RWStructure(stream, &avatar->pos, "pos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &avatar->rot, "rot", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  RWFloat(stream, &avatar->scale, "scale");
  return 1;
}

// The page scenes sub structure ("page", 12 bytes): current, previous, toDestroy as xui handles.
int32_t PageScenesSerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataJournalPageScenes_s* page) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataJournalPageScenes_s));
  serialiseStreamRW_XuiHandleX(stream, &page->current, "current");
  serialiseStreamRW_XuiHandleX(stream, &page->previous, "previous");
  serialiseStreamRW_XuiHandleX(stream, &page->toDestroy, "toDestroy");
  return 1;
}

// The photos sub structure ("photos", 8 bytes): no members.
struct PhotosBlock_s {
  uint8_t aid[obj::kAidSize];
};

int32_t PhotosSerialise(serialise::serialiseStream_s* stream, [[maybe_unused]] PhotosBlock_s* photos) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(PhotosBlock_s));
  return 1;
}

}  // namespace

// entitySceneControlPinataJournalInst_Serialise(stream, inst): the instance (416 bytes on the guest): the mode (result
// dropped) and timer; the camera, the pad, the journal avatar and the page scenes as unregistered sub structures (their
// ends not checked); the page history (a page structure each) and the photos. 1.
int32_t entitySceneControlPinataJournalInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataJournalInst_s* inst) {
  using namespace serialise;
  constexpr uint32_t kStructure = kNodeStructure;
  constexpr uint32_t kNodePage = static_cast<uint32_t>(-25511);
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  RWIntLeaveSuccess(stream, &inst->mode, "mode");
  RWFloat(stream, &inst->timer, "timer");
  RWSubStructure(stream, &inst->cam, "cam", kStructure, 0, CameraSerialise);
  RWSubStructure(stream, &inst->pad, "pad", kStructure, 0, PadSerialise);
  RWSubStructure(stream, &inst->avatar, "avatar", kStructure, 0, AvatarSerialise);
  RWSubStructure(stream, &inst->page, "page", kStructure, 0, PageScenesSerialise);
  ds::dsList2_s* const pages = &inst->history;
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, pages, static_cast<int32_t>(sizeof(Page)), "history"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, pages, block)) {
    RWStructure(stream, reinterpret_cast<Page*>(block), "history", kNodePage, 1, entitySceneControlPinataJournalPage_Serialise);
  }
  RWSubStructure(stream, reinterpret_cast<PhotosBlock_s*>(inst->photos), "photos", kStructure, 0, PhotosSerialise);
  return 1;
}
DETIP_NATIVE(sub_823E6B80, entitySceneControlPinataJournalInst_Serialise);

// The journal's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataJournalInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataJournal, entitySceneControlPinataJournalClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataJournal), serialise::SerialiseFuncOf<entitySceneControlPinataJournalInst_s, entitySceneControlPinataJournalInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
