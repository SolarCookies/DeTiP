// ui_xui_ingame_journal_playerstatus, native: the journal's player status page (JournalPlayerStatus, scene 52) and, by
// the original's link order, most of the player photos page (JournalPlayerPhotos, scene 68): its page lists, its photo
// actions, its state machine, the photo copies kept per slot and the photo shown large.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/app/app_main_file_types.h"
#include "game/cursor/cursor.h"
#include "game/ds/ds_list2.h"
#include "game/fs/fs.h"
#include "game/fs/fs_game/fs_game_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/player/player_access.h"
#include "game/player/player_types.h"
#include "game/render/render_photo.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_playerlog.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_playerstatus.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneStatus = 52;

// The photos page's states (_MeSetState).
constexpr int32_t kStateEnumerate = 1;
constexpr int32_t kStateEnumerated = 2;
constexpr int32_t kStateNoPhotos = 3;
constexpr int32_t kStateTooMany = 4;
constexpr int32_t kStateBrowse = 5;
constexpr int32_t kStateSave = 6;
constexpr int32_t kStateSaving = 7;
constexpr int32_t kStateFailedToLoad = 8;
constexpr int32_t kStateClosing = 9;

// The photos page's actions: back, close, delete a slot's photo and take a photo.
constexpr uint32_t kActionSlot = 195;
constexpr uint32_t kActionTake = 199;

constexpr uint32_t kMaxPhotos = 400;
constexpr uint32_t kPhotoUsedWord = 12;       // a photo copy's header: set when the slot holds a photo
constexpr uint32_t kPipPhotos = 388;
constexpr uint32_t kSaveWidth = 960;
constexpr uint32_t kSaveHeight = 540;
constexpr int32_t kSaveUploading = 2;         // the photo view's save state of an upload
constexpr uint32_t kToolCamera = 7;           // the cursor's camera tool and its level
constexpr uint32_t kToolCameraLevel = 58;
// The photo view's corner elements by word from its +476 (the guest's words 119, 123 and 127): the photo's, the main
// card's and the thumbnail card's, each picked by the row it shows.
constexpr uint32_t kViewPhoto = 0;
constexpr uint32_t kViewMain = 4;
constexpr uint32_t kViewThumb = 8;
constexpr uint32_t kCounterChars = 32;

constexpr const char* kAidPhotoFailed = "photofailedtoload";  // 0x82155008
constexpr const char* kAidTooManyPhotos = "toomanyphotos";    // 0x8215501C
constexpr const char* kPhotoNameFormat = "_%8x_%d_%d";        // 0x8213F1A0
constexpr uint32_t kPhotoNumberAt = 6;                         // the number's place in the file name
constexpr const char16_t* kFormatPhotoCounter = u"%i/%i";      // 0x82154FFC

// The player status page's children, labels and formats.
constexpr const char16_t* kStatusLabels[] = {u"text_Title", u"text_Cash", u"text_Value", u"text_Days", u"text_Hours", u"text_Minutes", u"text_Rank", u"text_Duration"};  // 0x8214C138 to 0x8214C1C0
constexpr const char16_t* kFormatInt = u"%i";               // 0x8214B4CC
constexpr const char16_t* kFormatSpaceUnsigned = u" %u";    // 0x8214C130
constexpr const char16_t* kFormatUnsigned = u"%u";          // 0x82134290
constexpr const char16_t* kTextZero = u"0";                 // 0x821523B0
constexpr uint32_t kLevelChars = 5;

// Language 8 moves the time texts to these x positions.
constexpr int32_t kLanguageMovesTimes = 8;
constexpr float kDaysX = 150.5f;     // 0x82161C04
constexpr float kHoursX = 148.5f;    // 0x82161C00
constexpr float kMinutesX = 152.5f;  // 0x82161BFC

// What the visiting player (the just for fun game's second one) shows: category 9 at level 9999 with 999999999.
constexpr uint32_t kVisitorCategory = 9;
constexpr uint32_t kVisitorLevel = 9999;
constexpr uint32_t kVisitorCash = 999999999;

JournalPlayerPhotosList_s* PhotosListOf(const JournalPlayerPhotos_s* self, uint32_t index) {
  return JournalPlayerPhotosList__GetObjectFromHandle(self->lists[index]);
}

// The selection of the current list.
int32_t CurrentSelection(const JournalPlayerPhotos_s* self) {
  return XuiContainerGetCurSel(PhotosListOf(self, self->currentList)->list.hyper.list.handle);
}

// A photo of the photos.
uiJournalPhoto_s* PhotoAt(const ds::dsList2_s* photos, uint32_t index) {
  return reinterpret_cast<uiJournalPhoto_s*>(photos->base.get() + index * photos->blockSize);
}

// A list of the photos page, its control enabled or disabled.
void EnableList(JournalPlayerPhotos_s* self, uint32_t index, uint32_t enable) {
  uiXuiControlSetEnable(PhotosListOf(self, index)->list.hyper.list.handle, enable);
}

// The journal closed from the photos page: the close ability off and the journal of the scene's workspace closed.
void ClosePhotosJournal(JournalPlayerPhotos_s* self) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalAbilityClose, 0);
  uiSystemPinataCloseJournal(self->base.scene.system->scene, 1, 0);
}

// The device of an enumerated photo noted in the photos' three device reservations: a reservation of that device
// already does; otherwise the first empty one takes the first free reservation of the file workspace (its last one when
// all are taken).
void NotePhotoDevice(uint32_t device) {
  Ptr<uiJournalDeviceReservation_s>* slots = uiJournalPhotosGetDevices();
  for (uint32_t slot = 0; slot < kPhotoDeviceReservations; ++slot) {
    uiJournalDeviceReservation_s* reservation = slots[slot];
    if (reservation != nullptr) {
      if (reservation->device == device) {
        return;
      }
      continue;
    }
    uiJournalDeviceReservation_s* free = appMainFileGetReservations();
    for (uint32_t index = 0; free->inUse != 0 && index + 1 < kFileReservations; ++index) {
      ++free;
    }
    free->device = device;
    slots[slot] = free;
    free->inUse = 1;
    return;
  }
}

// The enumerated content of the player's own photos copied into the photos (up to 400), each with its device noted.
// Returns how many were taken.
uint32_t TakeEnumeratedPhotos(JournalPlayerPhotos_s* self) {
  const uint32_t count = self->enumeration->itemCount;
  uint32_t taken = 0;
  if (count == 0) {
    return taken;
  }
  ds::dsList2_s* photos = uiJournalPhotosGetList();
  ds::dsList2ConstructX(photos, static_cast<int32_t>(sizeof(uiJournalPhoto_s)), static_cast<int32_t>(count), 0);
  uint32_t offset = 0;
  for (uint32_t left = count; left != 0; --left, offset += kPhotoContentBytes) {
    const auto* content = reinterpret_cast<const uiJournalPhoto_s*>(static_cast<const uint8_t*>(self->enumeration->buffer.get()) + offset);
    if (support::supportPinataPhoto_meIsOwnContentName(content->fileName) == 0 || taken >= kMaxPhotos) {
      continue;
    }
    auto* photo = static_cast<uiJournalPhoto_s*>(ds::dsList2Insert(photos));
    photo->content = nullptr;
    photo->request = nullptr;
    if (photo != content) {
      std::memcpy(photo, content, kPhotoContentBytes);
    }
    photo->unknown_13C = 0;
    photo->unknown_140 = 0;
    photo->reading = 0;
    photo->read = 0;
    photo->unknown_14C = 0;
    photo->unknown_150 = 0;
    ++taken;
    NotePhotoDevice(content->device);
  }
  return taken;
}

// The photos page's pip (388) with a message from its aid (and text arguments), its handle kept; its close clears it
// again (the callback told the page's id).
void ShowPhotosPip(JournalPlayerPhotos_s* self, const char* aidName, uiLocTextArgList_s* args) {
  uint8_t aid[8];
  game::gameAssetRefGetAid(aidName, aid);
  const auto closed = +[](void* context) { JournalPlayerPhotos___MeClearShown(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context))); };
  void* const context = reinterpret_cast<void*>(static_cast<uintptr_t>(self->base.scene.id));
  self->shown = static_cast<int32_t>(uiGameShowPipEx(self->base.scene.owner.get(), kPipPhotos, 1, 0, aid, args, closed, context, 0, 1, 0, 0xFFFFFFFFu, 0));
}

// The visiting player: the just for fun game is on and the player is its second one (who shows no rank or cash).
bool IsVisitingPlayer(const player::playerInst_s* player) {
  return player::playerInstGetJustForFunFlag() != 0 && player::playerInstGetTutorialPlayer() == player;
}

// A time text moved to its x for the language.
void MoveTimeText(uiXuiHandle text, float x) {
  ml::mlVec position;
  uiXuiElementGetPosition(text, &position);
  position.x = x;
  uiXuiElementSetPosition(text, &position);
}

}  // namespace

// JournalPlayerPhotos::OnNotifySelChanged(this, source, a, handled) (name proposed): once the scene is initialised, a
// selection change of the current list kept as the page's selection, in the journal page (both selections and which
// list is current) and in the page before it when that one is of the same kind. The residents page's slot too. Returns
// 0.
uint32_t JournalPlayerPhotos__OnNotifySelChanged(uiXuiScene_s* scene, uiXuiHandle source, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t* handled) {
  JournalPlayerPhotos_s* self = JournalSceneOf<JournalPlayerPhotos_s>(scene);
  if (self->base.scene.resultOk == 0) {
    return 0;
  }
  const uiXuiHandle current = self->lists[self->currentList];
  if (source != current) {
    return 0;
  }
  const int32_t selection = XuiContainerGetCurSel(current);
  if (selection == -1) {
    return 0;
  }
  self->selection = selection;
  self->page->selection = selection;
  self->page->secondSelection = self->selection;
  self->page->second = self->currentList != 0 ? 1 : 0;
  JournalPage_s* page = self->page;
  JournalPage_s* parent = JournalPageGetPrevious(page);
  if (parent == nullptr || static_cast<int32_t>(parent->unknown_00) != static_cast<int32_t>(page->unknown_00)) {
    return 0;
  }
  parent->selection = self->selection;
  JournalPageGetPrevious(self->page)->secondSelection = self->selection;
  return 0;
}
DETIP_NATIVE(sub_82614100, JournalPlayerPhotos__OnNotifySelChanged);

// JournalPlayerPhotos::_MeComparePhotos(a, b): two photos by the number at the start of their file names
// ("_%8x_%d_%d"): 1 when b's is greater, -1 when it is less, 0 when equal.
int32_t JournalPlayerPhotos___MeComparePhotos(const void* a, const void* b) {
  uint32_t numberA = 0;
  int32_t secondA = 0;
  int32_t thirdA = 0;
  libcmt::sscanf_s(static_cast<const uiJournalPhoto_s*>(a)->fileName + kPhotoNumberAt, kPhotoNameFormat, &numberA, &secondA, &thirdA);
  uint32_t numberB = 0;
  int32_t secondB = 0;
  int32_t thirdB = 0;
  libcmt::sscanf_s(static_cast<const uiJournalPhoto_s*>(b)->fileName + kPhotoNumberAt, kPhotoNameFormat, &numberB, &secondB, &thirdB);
  if (numberB > numberA) {
    return 1;
  }
  return numberB >= numberA ? 0 : -1;
}
DETIP_NATIVE(sub_82614648, JournalPlayerPhotos___MeComparePhotos);

// JournalPlayerPhotos::_MeInitPageLists(this) (name proposed): each list shows its two photos of the page (the first
// list from the page's first photo, the second two on) with its selection.
void JournalPlayerPhotos___MeInitPageLists(JournalPlayerPhotos_s* self) {
  for (uint32_t index = 0; index < kJournalPhotosLists; ++index) {
    const uint32_t first = static_cast<uint32_t>(self->page->top) + index * kJournalPhotosPerList;
    JournalContentsList_s* list = &PhotosListOf(self, index)->list;
    list->entries = uiJournalPhotosGetList();
    list->first = first;
    const uint32_t shown = list->hyper.list.items->listSize;
    if (static_cast<int32_t>(shown) > 0) {
      XuiListDeleteItems(list->hyper.list.handle, 0, static_cast<int32_t>(shown));
    }
    list->count = static_cast<int32_t>(static_cast<uint32_t>(list->entries->listSize) - list->first);
    if (list->count > static_cast<int32_t>(kJournalPhotosPerList)) {
      list->count = static_cast<int32_t>(kJournalPhotosPerList);
    }
    if (list->count > 0) {
      list->hyper.list.inserting = 1;
      XuiListInsertItems(list->hyper.list.handle, 0, list->count);
      list->hyper.list.inserting = 0;
    }
    list->hyper.selectionChanged = JournalPlayerPhotos_meSelectionChangeCallback;
    XuiContainerSetCurSel(list->hyper.list.handle, index == 0 ? self->page->selection : self->page->secondSelection);
    list->hyper.list.locked = self->focused == 0 ? 1u : 0u;
  }
}
DETIP_NATIVE(sub_826146D8, JournalPlayerPhotos___MeInitPageLists);

// JournalPlayerPhotos::_MeUpdateAbilities(this) (name proposed): the photo actions by the page's state: none while busy
// (any state but 3 and 5); in state 5 the delete action (195) only over a slot holding a photo, in state 3 not at all;
// the take action (199) while the couch cursor may be used, and back (81) and close (82).
void JournalPlayerPhotos___MeUpdateAbilities(JournalPlayerPhotos_s* self) {
  const int32_t state = self->state;
  uint32_t canDelete = 0;
  if (state == kStateBrowse) {
    const int32_t selection = CurrentSelection(self);
    canDelete = self->slotTextures[self->currentList * kJournalPhotosPerList + static_cast<uint32_t>(selection)] != nullptr ? 1u : 0u;
  } else if (state != kStateNoPhotos) {
    for (const uint32_t ability : {kActionSlot, kActionTake, kJournalActionBack, kJournalActionClose}) {
      XuiClass_Scene_Pinata__ModifyAbility(&self->base, ability, 0);
    }
    return;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionSlot, canDelete);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionTake, support::supportPinataPermissions_meCanUseCouchCursor());
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalActionBack, 1);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalActionClose, 1);
}
DETIP_NATIVE(sub_82614C68, JournalPlayerPhotos___MeUpdateAbilities);

// JournalPlayerPhotos::_MeOnPhotosChecked(this) (name proposed): the page's photos whose device is gone lose their
// content and request; a save in states 2 and 6 whose photo is being read gets no texture and the read is no longer
// wanted; in state 7 the photo view's save ends (an upload's with the upload); then the page goes to state 9.
void JournalPlayerPhotos___MeOnPhotosChecked(JournalPlayerPhotos_s* self) {
  const ds::dsList2_s* photos = uiJournalPhotosGetList();
  uint32_t index = static_cast<uint32_t>(self->page->top);
  uint32_t end = index + 4u;
  end = std::min<uint32_t>(end, photos->listSize);
  for (; index < end; ++index) {
    uiJournalPhoto_s* photo = PhotoAt(photos, index);
    if (fs::fsGameDeviceIsValidDeviceId(&photo->device) == 0) {
      photo->content = nullptr;
      photo->request = nullptr;
    }
  }
  const int32_t state = self->state;
  if (state == kStateEnumerated || state == kStateSave) {
    const uiJournalPhoto_s* photo = self->savePhoto;
    if (photo != nullptr && photo->reading != 0) {
      *self->saveResult = nullptr;
      *uiJournalPhotosGetSaveDone() = 1;
    }
  } else if (state == kStateSaving) {
    uiXuiScene_s* view = uiJournalPhotosGetViewPhoto();
    const int32_t save = PhotosViewPhotoGetSave(view);
    PhotosViewPhotoClearCallback(view);
    if (save == kSaveUploading) {
      support::supportPinataPhoto_meEndUpload();
    }
  }
  JournalPlayerPhotos___MeSetState(self, kStateClosing);
}
DETIP_NATIVE(sub_82614D68, JournalPlayerPhotos___MeOnPhotosChecked);

// The photo read's texture callback (texture) (name proposed): released when the read is no longer wanted, else the
// open photos page's photo marked read and the texture stored where the page wants it. The original returns the
// release's answer or the texture, which no caller reads.
void JournalPlayerPhotos_meOnSaveTexture(render::renderBuffer_s* texture) {
  if (*uiJournalPhotosGetSaveDone() != 0) {
    render::textureRelease(texture);
    return;
  }
  JournalPlayerPhotos_s* target = *uiJournalPhotosGetOpenPage();
  target->savePhoto->read = 1;
  *target->saveResult = texture;
}
DETIP_NATIVE(sub_82614E68, JournalPlayerPhotos_meOnSaveTexture);

// JournalPlayerPhotos::_MeSetPending(this, slot) (name proposed): no photo copying, the slot to copy to kept.
void JournalPlayerPhotos___MeSetPending(JournalPlayerPhotos_s* self, uint32_t slot) {
  self->pendingSlot = slot;
  self->pending = -1;
}
DETIP_NATIVE(sub_82614EA0, JournalPlayerPhotos___MeSetPending);

// JournalPlayerPhotos::_MeShowSelectedPhoto(this) (name proposed): when the selected slot holds no photo copy, the
// visioncard renders its texture and the photo view shows the page's save texture large, its other two images cleared
// and hidden.
void JournalPlayerPhotos___MeShowSelectedPhoto(JournalPlayerPhotos_s* self) {
  const int32_t selection = CurrentSelection(self);
  const uint32_t slot = self->currentList * kJournalPhotosPerList + static_cast<uint32_t>(selection);
  int32_t used = 0;
  std::memcpy(&used, uiJournalPhotosGetCopy(slot)->header + kPhotoUsedWord, sizeof(used));
  if (used != 0) {
    return;
  }
  uiXuiScene_s* card = uiGetPhotosVisionCard();
  char16_t* text = uiTextBuffer();
  text[0] = static_cast<char16_t>(used);
  uiXuiImageElementSetImagePath(PhotosVisioncardGetImage(card), text);
  uiSceneRenderToTexture(card);
  uiXuiScene_s* view = uiJournalPhotosGetViewPhoto();
  const uiXuiHandle large = PhotosViewPhotoGetImage(view, static_cast<uint32_t>(*PhotosViewPhotoGetShown(view)) + kViewPhoto);
  const void* texture = self->saveDbTexture;
  uiXuiSystemImageElementSetTexture(large, texture);
  uiXuiElementSetShow(large, texture != nullptr ? 1u : 0u);
  const uint32_t shown = static_cast<uint32_t>(*PhotosViewPhotoGetShown(view));
  const uiXuiHandle second = PhotosViewPhotoGetImage(view, shown + kViewMain);
  uiXuiSystemImageElementSetTexture(second, nullptr);
  const uiXuiHandle third = PhotosViewPhotoGetImage(view, shown + kViewThumb);
  uiXuiSystemImageElementSetTexture(third, nullptr);
  uiXuiElementSetShow(second, 0);
  uiXuiElementSetShow(third, 0);
}
DETIP_NATIVE(sub_82614EB0, JournalPlayerPhotos___MeShowSelectedPhoto);

// JournalPlayerPhotos::_MeCopyPhoto(entry, slot) (name proposed): the photo a photo's read request holds copied into
// the slot's copy: the copy cleared, the 2752 byte header, then its two data blocks and their sizes.
void JournalPlayerPhotos___MeCopyPhoto(uiJournalPhoto_s* entry, uint32_t slot) {
  const auto* request = reinterpret_cast<const app::appMainFileSubUnit_s*>(entry->request.get());
  const auto* photo = static_cast<const uiJournalSavePhoto_s*>(request->data.get());
  uiJournalPhotoCopy_s* copy = uiJournalPhotosGetCopy(slot);
  const uint8_t* const firstData = reinterpret_cast<const uint8_t*>(photo) + kPhotoHeaderBytes;
  const uint8_t* const secondData = firstData + photo->firstSize;
  gl::glMemClear1(copy, 0, static_cast<uint32_t>(sizeof(uiJournalPhotoCopy_s)));
  if (static_cast<const void*>(copy) != photo) {
    std::memcpy(copy->header, photo, kPhotoHeaderBytes);
  }
  const uint32_t firstSize = photo->firstSize;
  if (firstSize != 0 && copy->first != firstData) {
    std::memcpy(copy->first, firstData, firstSize);
  }
  copy->firstSize = photo->firstSize;
  const uint32_t secondSize = photo->secondSize;
  if (secondSize != 0 && copy->second != secondData) {
    std::memcpy(copy->second, secondData, secondSize);
  }
  copy->secondSize = photo->secondSize;
}
DETIP_NATIVE(sub_82614FD0, JournalPlayerPhotos___MeCopyPhoto);

// JournalPlayerPhotos::_MeClearShown(handle) (name proposed): the photos page of a scene id, while it is still there,
// shows no pip.
void JournalPlayerPhotos___MeClearShown(uint32_t handle) {
  const uiXuiHandle object = uiXuiHandleManagerGetObj(uiSystemInstGetXuiSystem()->handleManager, handle);
  if (uiXuiHandleIsValid(object) == 0) {
    return;
  }
  JournalPlayerPhotos__GetObjectFromHandle(object)->shown = -1;
}
DETIP_NATIVE(sub_826150D8, JournalPlayerPhotos___MeClearShown);

// uiXuiIngameJournalPlayerPhotosRegisterClasses(): the photos page (a XuiScene) and its list (a XuiList) registered.
void uiXuiIngameJournalPlayerPhotosRegisterClasses() {
  RegisterSceneClass(u"JournalPlayerPhotos", JournalPlayerPhotos__CreateInstance);
  JournalRegisterListClass(u"JournalPlayerPhotosList", JournalPlayerPhotosList__CreateInstance);
}
DETIP_NATIVE(sub_826152A8, uiXuiIngameJournalPlayerPhotosRegisterClasses);

// JournalPlayerStatus's vtable (vtbl_JournalPlayerStatus 0x821551D0): its destroy slot is the menus' default
// abilities' thunk and its tick the play time's.
const uiXuiSceneFuncs_s* JournalPlayerStatusGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return JournalPlayerStatus__OnInit(JournalSceneOf<JournalPlayerStatus_s>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->onDestroy = +[]([[maybe_unused]] uiXuiScene_s* scene) { j_uiGameSetDefaultInMenuCanDos(); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { JournalPlayerStatus__OnTick(JournalSceneOf<JournalPlayerStatus_s>(scene), seconds); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalPlayerStatus__GameMessageHandler(JournalSceneOf<JournalPlayerStatus_s>(scene), msg); };
    return funcs;
  }();
  return table;
}

// JournalPlayerStatus::CreateInstance(hObj, out): a new player status page (scene 52), its handles and page cleared.
// S_OK, or E_OUTOFMEMORY.
int32_t JournalPlayerStatus__CreateInstance(uiXuiHandle object, void** out) {
  JournalPlayerStatus_s* page = NewSceneInstance<JournalPlayerStatus_s>(out);
  if (page == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&page->base, kSceneStatus);
  page->base.scene.vtable = JournalPlayerStatusGetFuncs();
  for (uiXuiHandle* text : {&page->gamertagText, &page->rankText, &page->cashText, &page->valueText, &page->daysText, &page->hoursText, &page->minutesText, &page->gamerPicture}) {
    *text = 0;
  }
  page->page = nullptr;
  return BindSceneInstance(&page->base, object, out);
}
DETIP_NATIVE(sub_826153D8, JournalPlayerStatus__CreateInstance);

// JournalPlayerStatus::GameMessageHandler(this, msg): an action (295): 81 navigates back a page and 117 back, 82 closes
// the journal, each answered; the scene's handling follows.
void JournalPlayerStatus__GameMessageHandler(JournalPlayerStatus_s* self, obj::objMsg_s* msg) {
  if (msg->id == kJournalMsgAction) {
    const auto* action = reinterpret_cast<const support::supportPinataMsgAction_s*>(msg);
    if (action->action != nullptr) {
      const int32_t id = static_cast<int32_t>(action->action->action);
      if (id == static_cast<int32_t>(kJournalActionBack) || id == static_cast<int32_t>(kJournalActionAltBack)) {
        support::supportPinataMsg_Send_JournalNavigateBack(id == static_cast<int32_t>(kJournalActionAltBack) ? 1u : 0u, 0);
        JournalAnswerAction(msg, 1);
      } else if (id == static_cast<int32_t>(kJournalActionClose)) {
        XuiClass_Scene_Pinata__ModifyAbility(&self->base, kJournalAbilityClose, 0);
        uiSystemPinataCloseJournal(self->base.scene.system->scene, 1, 0);
        JournalAnswerAction(msg, 1);
      }
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_826159A8, JournalPlayerStatus__GameMessageHandler);

// j_uiGameSetDefaultInMenuCanDos(): the thunk the player status page's destroy slot holds.
void j_uiGameSetDefaultInMenuCanDos() {
  uiGameSetDefaultInMenuCanDos();
}
DETIP_NATIVE(sub_82615858, j_uiGameSetDefaultInMenuCanDos);

// JournalPlayerStatus::OnTick(this, seconds): the play time updated (a thunk to _MeUpdateTime).
void JournalPlayerStatus__OnTick(JournalPlayerStatus_s* self, [[maybe_unused]] float seconds) {
  JournalPlayerStatus___MeUpdateTime(self);
}
DETIP_NATIVE(sub_826159A0, JournalPlayerStatus__OnTick);

// JournalPlayerPhotos::GameMessageHandler(this, msg): an action (295): back (81) navigates the journal back and close
// (82) closes it, both ending the page (state 9); the slot action (195) reads the selected slot's photo (state 6); take
// (199) closes the journal and opens the top garden's first cursor's camera tool. An action started (294) of back,
// close or take disables both lists. The journal's previous page (687) and next page (688) keep the page's first photo.
// The scene's handling follows.
void JournalPlayerPhotos__GameMessageHandler(JournalPlayerPhotos_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kJournalMsgAction) {
    switch (JournalActionOf(msg)) {
      case kJournalActionBack:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 1);
        JournalPlayerPhotos___MeSetState(self, kStateClosing);
        JournalAnswerAction(msg, 1);
        break;
      case kJournalActionClose:
        ClosePhotosJournal(self);
        JournalPlayerPhotos___MeSetState(self, kStateClosing);
        JournalAnswerAction(msg, 1);
        break;
      case kActionSlot:
        JournalPlayerPhotos___MeSetState(self, kStateSave);
        JournalAnswerAction(msg, 1);
        break;
      case kActionTake: {
        ClosePhotosJournal(self);
        JournalAnswerAction(msg, 1);
        cursor::cursorInst_s* cursor = GardenCursor(garden::gardenMainGetTopMostGardenScene(), 0);
        if (cursor != nullptr) {
          cursor::cursorInstOpenToolEx(cursor, kToolCamera, kToolCameraLevel, 1, nullptr, 0);
        }
        JournalPlayerPhotos___MeSetState(self, kStateClosing);
        break;
      }
      default:
        break;
    }
  } else if (id == kJournalMsgActionStarted) {
    const auto* started = reinterpret_cast<const support::supportPinataMsgAction_s*>(msg);
    if (started->action != nullptr) {
      const int32_t action = static_cast<int32_t>(started->action->action);
      if (action >= static_cast<int32_t>(kJournalActionBack) && (action <= static_cast<int32_t>(kJournalActionClose) || action == static_cast<int32_t>(kActionTake))) {
        EnableList(self, 0, 0);
        EnableList(self, 1, 0);
        self->leaving = 1;
      }
    }
    JournalAnswerAction(msg, 1);
  } else if (id == kJournalMsgPrevPage) {
    *uiJournalPhotosGetFirstShown() = static_cast<uint32_t>(self->page->top);
    support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
  } else if (id == kJournalMsgNextPage) {
    const JournalPage_s* page = self->page;
    const uint32_t first = static_cast<uint32_t>(page->top);
    *uiJournalPhotosGetFirstShown() = first;
    support::supportPinataMsg_Send_JournalOpenPage17(page->section, first + 4);
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_826141F0, JournalPlayerPhotos__GameMessageHandler);

// JournalPlayerPhotos::_MeSetState(this, state): the page moves to a new state, leaving the saving state (7) enabling
// the current list again. 1 enumerates the photo content; 2, once enumerated while the photos page is open, takes the
// player's photos, sorts them and fills the page (then 3 without photos, 4 with 400 of them); 3 shows the no photos
// text; 4 the too many photos pip; 6 reads the photo copy of the selected slot back into a texture (the selected photo
// marked as being read, the texture going to the save texture); 8 tells of the photo that failed to load and removes
// it. The enumeration's maximum, buffer and flags words the original passes are the enumerator's own natively.
void JournalPlayerPhotos___MeSetState(JournalPlayerPhotos_s* self, int32_t state) {
  if (self->state == state) {
    return;
  }
  for (;;) {
    if (self->state == kStateSaving) {
      EnableList(self, self->currentList, 1);
    }
    self->state = state;
    int32_t next = 0;
    switch (state) {
      case kStateEnumerate:
        fs::fsGameEnumInstInit(&self->enumeration, -1, 0);
        return;
      case kStateEnumerated: {
        if (self->enumeration == nullptr || *uiJournalPhotosGetOpen() != 1) {
          return;
        }
        const uint32_t taken = TakeEnumeratedPhotos(self);
        fs::fsGameEnumInstRelease(self->enumeration);
        self->enumeration = nullptr;
        ds::dsList2_s* photos = uiJournalPhotosGetList();
        const uint32_t count = photos->listSize;
        if (count == 0) {
          next = kStateNoPhotos;
          break;
        }
        if (photos->top.get() > photos->base.get()) {
          crt::qsort(photos->base.get(), count, photos->blockSize, JournalPlayerPhotos___MeComparePhotos);
        }
        JournalPlayerPhotos___MeInitPageLists(self);
        if (taken != kMaxPhotos) {
          return;
        }
        next = kStateTooMany;
        break;
      }
      case kStateNoPhotos:
        uiXuiElementSetShow(self->noPhotosText, 1);
        return;
      case kStateTooMany:
        ShowPhotosPip(self, kAidTooManyPhotos, nullptr);
        return;
      case kStateSave: {
        const uiXuiHandle list = PhotosListOf(self, self->currentList)->list.hyper.list.handle;
        uiXuiControlSetEnable(list, 0);
        const uint32_t selection = static_cast<uint32_t>(XuiContainerGetCurSel(list));
        const uint32_t first = static_cast<uint32_t>(self->page->top);
        const uint32_t row = self->currentList * kJournalPhotosPerList;
        self->saveResult = &self->saveTexture;
        self->savePhoto = PhotoAt(uiJournalPhotosGetList(), first + row + selection);
        const uint32_t again = static_cast<uint32_t>(XuiContainerGetCurSel(list));
        uiJournalPhotoCopy_s* copy = uiJournalPhotosGetCopy(self->currentList * kJournalPhotosPerList + again);
        // The read is handed the copy's data and its size, as the original passes them (support types the two
        // parameters as the out buffer and the header).
        const auto done = +[](render::renderBuffer_s* texture, [[maybe_unused]] render::renderBuffer_s* target) { JournalPlayerPhotos_meOnSaveTexture(texture); };
        support::supportPinataPhoto_meRequestRead(reinterpret_cast<Ptr<render::renderBuffer_s>*>(copy->first), reinterpret_cast<const void*>(static_cast<uintptr_t>(copy->firstSize)), kSaveWidth, kSaveHeight, done);
        self->savePhoto->reading = 1;
        self->savePhoto->read = 0;
        return;
      }
      case kStateFailedToLoad: {
        ds::dsList2_s* photos = uiJournalPhotosGetList();
        uiJournalPhoto_s* photo = PhotoAt(photos, self->failedPhoto);
        uiLocTextArgList_s* args = uiLocTextArgListInit();
        const int32_t length = libcmt::lstrlenW(photo->name);
        uiLocTextArgListAddTextArg(args, photo->name, static_cast<uint32_t>(length + 1));
        ShowPhotosPip(self, kAidPhotoFailed, args);
        uiLocTextArgListRelease(args);
        ds::dsList2RemoveBlock(photos, photo);
        JournalPlayerPhotos___MeInitPageLists(self);
        return;
      }
      default:
        return;
    }
    if (self->state == next) {
      return;
    }
    state = next;
  }
}
DETIP_NATIVE(sub_826147E0, JournalPlayerPhotos___MeSetState);

// JournalPlayerPhotosList::_MeInitHyperListUnit(this, unit, item, index): the item of photo `index` of the page shows
// the slot's photo texture (the empty image without one) and the photo's number out of all ("%i/%i"); the unit a live
// photo link and the photo. Returns 1.
uint32_t JournalPlayerPhotosList___MeInitHyperListUnit(JournalPlayerPhotosList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  char16_t text[kCounterChars] = {};
  const int32_t number = static_cast<int32_t>(index + self->list.first);
  const ds::dsList2_s* photos = self->list.entries;
  const render::renderBuffer_s* texture = (*uiJournalPhotosGetOpenPage())->slotTextures[number % static_cast<int32_t>(kPhotoSlots)];
  uiJournalPhoto_s* photo = PhotoAt(photos, static_cast<uint32_t>(number));
  if (texture != nullptr) {
    auto* image = static_cast<uiXuiListImage_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(uiXuiListImage_s))));
    image->source.texture = render::renderBufferGetTextureId(texture);
    image->kind = kXuiListImageTexture;
    item->slots[0].image = image;
  } else {
    uiXuiClassListItemSetImage(item, 0, uiJournalPhotosGetEmptyImage());
  }
  const uint32_t shownNumber = index + self->list.first + 1;
  gl::glStringUnicodePrintf(text, kCounterChars, kFormatPhotoCounter, shownNumber, static_cast<uint32_t>(self->list.entries->listSize));
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, text, 0, 0, 8, 0);
  uiXuiHyperListLink_s& link = unit->links[0];
  link.data = 1;
  link.kind = kHyperLinkPhoto;
  link.shown = 1;
  link.gameId.id = 0;
  link.gameId.key = 0xFF;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  unit->linkCount = std::max(unit->linkCount, 1u);
  unit->data.pointer = photo;
  if (unit->links[0].shown != 0) {
    unit->selected = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82615130, JournalPlayerPhotosList___MeInitHyperListUnit);

// JournalPlayerStatus::OnInit(this, init): the texts found (the time texts moved for language 8), then the journal
// player's picture, the signed in user's gamertag, the player's rank, cash, garden value and play time shown (the
// visiting player as category 9 at level 9999 with 999999999), the page view counted and the labels set. Returns 1.
uint32_t JournalPlayerStatus__OnInit(JournalPlayerStatus_s* self, const JournalPageInit_s* init) {
  self->page = init->page;
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, u"text_Gamertag", &self->gamertagText);     // 0x8214C058
  uiXuiElementGetChildById(handle, u"text_RankData", &self->rankText);         // 0x8214C074
  uiXuiElementGetChildById(handle, u"text_CashData", &self->cashText);         // 0x8214C090
  uiXuiElementGetChildById(handle, u"text_ValueData", &self->valueText);       // 0x82155198
  uiXuiElementGetChildById(handle, u"text_DaysData", &self->daysText);         // 0x8214C0AC
  uiXuiElementGetChildById(handle, u"text_HoursData", &self->hoursText);       // 0x8214C0C8
  uiXuiElementGetChildById(handle, u"text_MinutesData", &self->minutesText);   // 0x8214C0E8
  uiXuiElementGetChildById(handle, u"image_Gamerpiccy", &self->gamerPicture);  // 0x8214C10C
  if (loc::locGetLanguage() == kLanguageMovesTimes) {
    MoveTimeText(self->daysText, kDaysX);
    MoveTimeText(self->hoursText, kHoursX);
    MoveTimeText(self->minutesText, kMinutesX);
  }
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  player::playerInst_s* player = uiGetUiPlayer();
  uiXuiSystemImageElementSetTexture(self->gamerPicture, support::gardenMainGetLabels(0xFFFFFFFFu));
  // The gamertag of the signed in user (not checked for a user, as the original does).
  uiXuiTextElementSetText(self->gamertagText, platform::online::liveUserGroupGetGamertag(uiSystemInstGetUserIndex()));
  // The rank: the title of the player's category and its level.
  const uint32_t category = IsVisitingPlayer(player) ? kVisitorCategory : player->category;
  player::playerTitleGetTextForCategory(category, text, kUiTextBufferSize);
  const uint32_t level = IsVisitingPlayer(player) ? kVisitorLevel : player->level;
  char16_t levelText[kLevelChars];
  gl::glStringUnicodePrintf(levelText, kLevelChars, kFormatSpaceUnsigned, level);
  libcmt::wcsncat_s(text, kUiTextBufferSize, levelText, kUiTextBufferSize - 1);
  uiXuiTextElementSetText(self->rankText, text);
  // The cash and the garden's value.
  const uint32_t cash = IsVisitingPlayer(player) ? kVisitorCash : player->credits;
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatUnsigned, cash);
  uiXuiTextElementSetText(self->cashText, text);
  player::playerInstCalculateGardenValue(player);
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatUnsigned, player->gardenValue);
  uiXuiTextElementSetText(self->valueText, text);
  JournalPlayerStatus___MeUpdateTime(self);
  JournalCountPageView();
  for (const char16_t* label : kStatusLabels) {
    XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, label, nullptr);
  }
  return 1;
}
DETIP_NATIVE(sub_82615470, JournalPlayerStatus__OnInit);

// JournalPlayerStatus::_MeUpdateTime(this): the journal player's played time split into days, hours and minutes, each
// shown as an integer; "0" in all three without a player. The original returns what the last text set leaves in r3,
// which the tick thunk passes on and nothing reads.
void JournalPlayerStatus___MeUpdateTime(JournalPlayerStatus_s* self) {
  const player::playerInst_s* player = uiGetUiPlayer();
  if (player == nullptr) {
    uiXuiTextElementSetText(self->daysText, kTextZero);
    uiXuiTextElementSetText(self->hoursText, kTextZero);
    uiXuiTextElementSetText(self->minutesText, kTextZero);
    return;
  }
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  float parts[3];
  float seconds = 0.0f;
  player::meSplitPlayedTime(player->time.playedPinataSecs, &parts[0], &parts[1], &parts[2], &seconds);
  const uiXuiHandle texts[] = {self->daysText, self->hoursText, self->minutesText};
  for (uint32_t index = 0; index < 3; ++index) {
    const int32_t value = static_cast<int32_t>(parts[index]);
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, kFormatInt, value);
    uiXuiTextElementSetText(texts[index], text);
  }
}
DETIP_NATIVE(sub_82615860, JournalPlayerStatus___MeUpdateTime);

}  // namespace detip::native::ui
