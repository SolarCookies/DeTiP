// ui_xui_ingame_partymap_photos, native: the photo slideshow (PhotosSlideshow) and its scrolly list (PhotoScrollyList),
// which link in stage 1's party map file: the photos of the player's own content and of the unlocked images, browsed in
// a scrolly list with the current photo shown large, uploaded, written with vision cards, sent to the crate or deleted.
// The slideshow's other functions are in the pip file of the ui ingame group.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/native.h"
#include "game/app/app_trap_areas.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/fs/fs.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pad/pad.h"
#include "game/pad/pad_types.h"
#include "game/photos/photo_folder.h"
#include "game/photos/photo_gallery.h"
#include "game/photos/photo_release.h"
#include "game/render/render_photo.h"
#include "game/replay/replay.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap_pending.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kTextChars = 2048;
constexpr uint32_t kSceneSlideshow = 94;
constexpr uint32_t kSceneInfo = 95;
constexpr uint32_t kSceneScrollyList = 96;

// The slideshow is a state machine of 26 states: _MeSetState enters one, OnTick waits in it and names the next.
//   1 kEnumerate     the player's photo content listed            14 kRewrite        the content written again
//   2 kBuildList     the photos taken in, sorted, listed           15 kRewriteFailed  "photofailedtosave", then 12
//   3 kLoadPhotos    the photos near the current one loaded        16 kSendToCrate    the photo's pinata to the crate
//   4 kLoadFailed    "photofailedtoload", the photo taken away     17 kWriteCrate     the content written for it
//   5 kShowNew       a new photo shown first                       18 kCrateFailed    "photofailedtosave", then 19
//   6 kUpload        the photo uploaded                            19 kSentPip        the sent pinata's pip
//   7 kAskTag        a pip on the photo's tag, answered in a stat  20 kAskDelete      "photodeletepip" (with animal)
//   8 kTakeCards     the vision cards received copied in           21 kDelete         the content deleted
//   9 kWriteContent  the photo's content written                   22 kDeleted        the photo taken off the list
//  10 kWriteFailed   "photofailedtosave", then 12                  23 kBrowse         browsing the list
//  11 kWritten       the vision card redrawn, an autosave          24 kNoPhotos       the notice of no photos
//  12 kDonePip       the pip after writing                         25 kTooMany        "toomanyphotos"
//  13 kWaitPending   waiting for the content's callback            26 kClosed         the slideshow left
constexpr uint32_t kEnumerate = 1;
constexpr uint32_t kBuildList = 2;
constexpr uint32_t kLoadPhotos = 3;
constexpr uint32_t kLoadFailed = 4;
constexpr uint32_t kShowNew = 5;
constexpr uint32_t kUpload = 6;
constexpr uint32_t kAskTag = 7;
constexpr uint32_t kTakeCards = 8;
constexpr uint32_t kWriteContent = 9;
constexpr uint32_t kWriteFailed = 10;
constexpr uint32_t kWritten = 11;
constexpr uint32_t kDonePip = 12;
constexpr uint32_t kWaitPending = 13;
constexpr uint32_t kRewrite = 14;
constexpr uint32_t kRewriteFailed = 15;
constexpr uint32_t kSendToCrate = 16;
constexpr uint32_t kWriteCrate = 17;
constexpr uint32_t kCrateFailed = 18;
constexpr uint32_t kSentPip = 19;
constexpr uint32_t kAskDelete = 20;
constexpr uint32_t kDelete = 21;
constexpr uint32_t kDeleted = 22;
constexpr uint32_t kBrowse = 23;
constexpr uint32_t kNoPhotos = 24;
constexpr uint32_t kTooMany = 25;
constexpr uint32_t kClosed = 26;

// A file unit's and a read or write's states.
constexpr int32_t kFileFailed = 29;
constexpr int32_t kSourceDone = 38;
constexpr int32_t kSourceFailed = 41;

constexpr uint32_t kPipKind = 388;
constexpr uint32_t kMaxPhotos = 400;
constexpr uint32_t kStatAnswer = 9052;  // the player stat a question pip answers in
constexpr uint32_t kStatPhotoCount = 9226;
constexpr uint32_t kTabBack = 80;
constexpr uint32_t kTabUpload = 203;
constexpr uint32_t kHeldBack = 0x40000;  // the pad's held buttons that step through the list
constexpr uint32_t kHeldForward = 0x400000;
constexpr uint32_t kDeviceEntries = 8;
constexpr uint32_t kThumbWidth = 128;
constexpr uint32_t kThumbHeight = 72;
constexpr uint32_t kImageWidth = 960;
constexpr uint32_t kImageHeight = 540;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgAvatarRemoved = 316;
constexpr uint32_t kMsgUiAction = 295;
constexpr int32_t kNoAction = 220;

constexpr float kFxSpeed = 0.1f;  // 0x3DCCCCCD
constexpr float kStepHalf = 0.5f;
constexpr float kFadeLength = std::bit_cast<float>(0x3EB33333u);  // 0.35, a float of the guest's data (0x82BC0EE4)

uiXuiClassStatics_s g_photoScrollyListClass;  // 0x83D215A8, 0x83D215A4

std::vector<photos::PhotoCrate> g_released;  // native only: the pinata taken out of a photo, until the photo is saved without it

// The scrolly list's pinata scene part and its scene (the list is a pinata scene at its start).
uiXuiScenePinata_s* ListPinata(uiXuiScrollyList_s* list) {
  return reinterpret_cast<uiXuiScenePinata_s*>(list);
}

uiXuiScene_s* ListScene(uiXuiScrollyList_s* list) {
  return &ListPinata(list)->scene;
}

// The photo at `index`, and the current one.
uiPhoto_s* PhotoAt(uiPhotosSlideshow_s* self, uint32_t index) {
  return reinterpret_cast<uiPhoto_s*>(self->photos.base.get() + static_cast<uint32_t>(self->photos.blockSize) * index);
}

uiPhoto_s* CurrentPhoto(uiPhotosSlideshow_s* self) {
  return PhotoAt(self, self->current);
}

// The image and page slots of a photo.
uiPhotoImageSlot_s* ImageSlot(uiPhotosSlideshow_s* self, const uiPhoto_s* photo) {
  return &self->images[photo->imageSlot];
}

uiPhotoPageSlot_s* PageSlot(uiPhotosSlideshow_s* self, const uiPhoto_s* photo) {
  return &self->pages[photo->pageSlot];
}

// The photo's content data (the first bytes of its file record).
platform::ContentData_s* ContentOf(uiPhoto_s* photo) {
  return reinterpret_cast<platform::ContentData_s*>(&photo->file);
}

// The slideshow's words in the photo's file record after its open flags: the texture is being read (+340) and the read
// is done (+344, also cleared as the bytes of its page).
int32_t GetReading(const uiPhoto_s* photo) {
  int32_t value;
  std::memcpy(&value, &photo->file.unknown_144[0], sizeof(value));
  return value;
}

void SetReading(uiPhoto_s* photo, int32_t value) {
  std::memcpy(&photo->file.unknown_144[0], &value, sizeof(value));
}

int32_t GetRead(const uiPhoto_s* photo) {
  int32_t value;
  std::memcpy(&value, &photo->file.unknown_144[4], sizeof(value));
  return value;
}

void SetRead(uiPhoto_s* photo, int32_t value) {
  std::memcpy(&photo->file.unknown_144[4], &value, sizeof(value));
}

// The photo whose file record a pending read's content is.
uiPhoto_s* PhotoOfContent(support::supportPinataPhotoFile_s* content) {
  return reinterpret_cast<uiPhoto_s*>(reinterpret_cast<uint8_t*>(content) - offsetof(uiPhoto_s, file));
}

// The state of the photo's read or write. (Retail reads address 12 without one; natively that is no state.)
int32_t SourceStatus(const uiPhoto_s* photo) {
  const app::appMainFileSubUnit_s* source = photo->file.open;
  return source != nullptr ? app::appMainFileSubUnitGetMode(source) : 0;
}

// The photo's file unit failed, or its read or write did (`status`). (Retail reads +952 of address 0 without a unit.)
bool PhotoFailed(const uiPhoto_s* photo, int32_t status) {
  const app::appMainFileUnit_s* unit = photo->file.unit;
  return (unit != nullptr && app::appMainFileUnitGetMode(unit) == kFileFailed) || status == kSourceFailed;
}

// The photo's file unit and its read or write let go: the unit loses a user (and closes with none left), the read or
// write is flagged to close.
void LetGoFile(uiPhoto_s* photo) {
  app::appMainFileUnit_s* unit = photo->file.unit;
  if (unit != nullptr) {
    uint32_t& users = app::appMainFileUnitCounter(unit);
    --users;
    if (users == 0) {
      app::appMainFileUnitFlagForClose(unit) = 1;
    }
    photo->file.unit = nullptr;
  }
  app::appMainFileSubUnit_s* source = photo->file.open;
  if (source != nullptr) {
    app::appMainFileSubUnitFlagForClose(source) = 1;
    photo->file.open = nullptr;
  }
}

// The vision card scene's image emptied and the card drawn again.
void BlankVisioncard() {
  uiXuiScene_s* card = uiGetPhotosVisionCard();
  const uiXuiHandle image = PhotosVisioncardGetImage(card);
  char16_t* buffer = uiTextBuffer();
  buffer[0] = 0;
  uiXuiImageElementSetImagePath(image, buffer);
  uiSceneRenderToTexture(card);
}

// A focused scene gives its id back to the focus manager.
void ReleaseFocus(uiXuiScene_s* scene) {
  XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
  scene->focusGiven = 0;
}

// The pip shown by the last state closed (ClearSelection set it back to -1).
bool PipClosed(const uiPhotosSlideshow_s* self) {
  return self->pip == -1;
}

// The question pip was answered yes (in the stat of the player the pinata code talks to).
bool AnsweredYes() {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatAnswer, player::playerInstGetCurrentPlayer()) != 0;
}

// The save game thumbnail's file is read (or failed to be).
bool ThumbnailFileDone() {
  const support::supportPinataSaveGameSlot_s* content = support::supportPinataSaveGameGetContent();
  return content->thumbnailRead != 0 || content->thumbnailError != 0;
}

// The save game thumbnail loaded, unless it is read or held already.
void LoadThumbnail() {
  support::supportPinataSaveGameSlot_s* content = support::supportPinataSaveGameGetContent();
  if (content->thumbnailRead != 0 || content->thumbnailData != nullptr) {
    return;
  }
  support::supportPinataSaveGameLoadThumbnail(content);
}

// The device of a content noted in the slideshow's three device slots: a slot on it already does; otherwise the first
// empty slot takes the first free entry of the file workspace's device table (its last entry when all are taken).
void NoteDevice(uiPhotosSlideshow_s* self, uint32_t device) {
  for (Ptr<uint32_t>& slot : self->devices) {
    uint32_t* entry = slot;
    if (entry != nullptr) {
      if (entry[0] == device) {
        return;
      }
      continue;
    }
    uint32_t index = 0;
    while (app::appMainFileWorkspaceGetDeviceEntry(index)[1] != 0 && index != kDeviceEntries - 1) {
      ++index;
    }
    uint32_t* free = app::appMainFileWorkspaceGetDeviceEntry(index);
    free[0] = device;
    free[1] = 1;
    slot = free;
    return;
  }
}

// A photo of the player's own content added from an enumerated item (its header copied, the slideshow's words after
// it cleared), its device noted.
void AddContentPhoto(uiPhotosSlideshow_s* self, const platform::ContentData_s* item) {
  auto* photo = static_cast<uiPhoto_s*>(ds::dsList2InsertAndClear(&self->photos));
  photo->unit = nullptr;
  photo->thumb = nullptr;
  photo->image = nullptr;
  photo->isContent = 1;
  support::supportPinataSaveGameContentHeader_s header;
  support::supportPinataSaveGameCopyHeader(&header, item);
  std::memcpy(ContentOf(photo), &header.content, sizeof(header.content));
  photo->file.unit = nullptr;
  photo->file.open = nullptr;
  photo->file.active = 0;
  photo->file.done = 0;
  std::memset(photo->file.unknown_144, 0, sizeof(photo->file.unknown_144));
  photo->file.submitting = 0;
  photo->file.targetSet = 0;
  photo->thumbResource = nullptr;
  photo->imageResource = nullptr;
  photo->imageSlot = -1;
  photo->pageSlot = -1;
  ++self->loadedCount;
  NoteDevice(self, item->deviceId);
}

// Native only: a picture of the pictures folder added as the player's own content, under the names the gallery gave it.
void AddFolderPicture(uiPhotosSlideshow_s* self, const photos::GalleryPicture& picture) {
  auto* photo = static_cast<uiPhoto_s*>(ds::dsList2InsertAndClear(&self->photos));
  photo->isContent = 1;
  platform::ContentData_s* const content = ContentOf(photo);
  const std::u16string title = photos::PathOf(picture.title).u16string();
  title.copy(content->displayName, std::size(content->displayName) - 1);
  picture.content.copy(content->fileName, std::size(content->fileName) - 1);
  photo->imageSlot = -1;
  photo->pageSlot = -1;
  ++self->loadedCount;
}

// Native only: whether a photo is one of the pictures folder alone, with no content file.
bool IsOfFolder(const uiPhoto_s* photo) {
  return photo->isContent != 0 && photos::IsFolderPicture(uiPhotoContentName(photo));
}

// A photo of an unlocked image's slot added, cleared, with the slot as its image and page slot.
void AddSlotPhoto(uiPhotosSlideshow_s* self, uint32_t slot) {
  auto* photo = static_cast<uiPhoto_s*>(ds::dsList2InsertAndClear(&self->photos));
  photo->unit = nullptr;
  photo->thumb = nullptr;
  photo->image = nullptr;
  photo->isContent = 0;
  gl::glMemClear1(ContentOf(photo), 0, sizeof(platform::ContentData_s));
  photo->file.unit = nullptr;
  photo->file.open = nullptr;
  photo->file.active = 0;
  photo->file.done = 0;
  std::memset(photo->file.unknown_144, 0, sizeof(photo->file.unknown_144));
  photo->file.submitting = 0;
  photo->file.targetSet = 0;
  photo->thumbResource = nullptr;
  photo->imageResource = nullptr;
  photo->imageSlot = static_cast<int32_t>(slot);
  photo->pageSlot = static_cast<int32_t>(slot);
}

// The scrolly list shown again on the current photo: selected, idle, its intro timeline played.
void ShowListAgain(uiPhotosSlideshow_s* self) {
  uiXuiScrollyList_s* list = self->scrollyList;
  XuiClassPinataScrollyList__SetSelection(list, self->current);
  list->state = 0;
  const int32_t start = list->idle.start;
  uiXuiElementPlayTimeline(ListScene(list)->handle, start, start, list->idle.end, 1, 1);
}

// The scrolly list's scene interrupted and destroyed, the list forgotten.
void DestroyList(uiPhotosSlideshow_s* self) {
  uiXuiScene_s* list = ListScene(self->scrollyList);
  const uiXuiHandle object = uiXuiHandleManagerGetObj(list->system->handleManager, list->id);
  if (object != 0) {
    uiXuiSceneInterruptTransitions(object);
    uiXuiDestroyObject(object);
  }
  self->scrollyList = nullptr;
}

// The step timer and the fade timer run up to their limits, and the photo's image fades in by the fade timer (out
// while fading out).
void TickFade(uiPhotosSlideshow_s* self, float seconds) {
  const float stepped = self->stepTimer + seconds;
  const float interval = self->stepInterval;
  self->stepTimer = stepped;
  if (stepped > interval) {
    self->stepTimer = interval;
  }
  const float faded = self->fadeTimer + seconds;
  const float length = self->fadeLength;
  self->fadeTimer = faded;
  if (faded > length) {
    self->fadeTimer = length;
  }
  const float ratio = self->fadeTimer / length;
  float opacity = std::min(std::max(0.0f, ratio), 1.0f);
  if (self->fadingOut != 0) {
    opacity = 1.0f - opacity;
  }
  uiXuiElementSetOpacity(self->photoImage, opacity);
}

// The photo a step left out of the list's window shows the default image again, its thumbnail let go.
void ResetStepThumbnail(uiPhotosSlideshow_s* self, uint32_t index) {
  uiPhoto_s* photo = PhotoAt(self, index);
  const void* unit = asset::assetManOpen_821D1CD0(self->defaultAid);
  photo->unit = unit;
  uiXuiScrollyList_s* list = self->scrollyList;
  if (XuiClassPinataScrollyListGetItemCount(list) > static_cast<int32_t>(index) && static_cast<int32_t>(index) >= 0) {
    XuiClassPinataScrollyListItemSetImages(XuiClassPinataScrollyListGetItemAt(list, static_cast<int32_t>(index)), nullptr, unit);
    XuiClassPinataScrollyList___MeRefreshListAppearance(list, 0);
  }
  PhotosSlideshow__ReleaseThumb(photo);
  SetRead(photo, 0);
}

// The scrolly list's buttons off and its navigation disabled.
void ListButtonsOff(uiPhotosSlideshow_s* self) {
  BagDisplay__SetButtonsEnabled(self->scrollyList, 0);
  self->scrollyList->enabled = 0;
}

// The saving indicator shown when it is not, closed when it is.
void ShowSavingIndicator(uiPhotosSlideshow_s* self) {
  if (static_cast<int32_t>(self->savingIndicator) != -1) {
    return;
  }
  self->savingIndicator = uiGameShowSaving(nullptr);
}

void CloseSavingIndicator(uiPhotosSlideshow_s* self) {
  const uint32_t saving = self->savingIndicator;
  if (static_cast<int32_t>(saving) == -1) {
    return;
  }
  uiGameCloseSaving(saving);
  self->savingIndicator = 0xFFFFFFFFu;
}

// A pip of the slideshow (kind 388) with its text arguments, ClearSelection told the scene's id when it closes; its
// handle kept. (The guest hands the id over as the callback's word; natively it rides in the context pointer.)
void ShowPip(uiPhotosSlideshow_s* self, const uint8_t* aid, uiLocTextArgList_s* args) {
  void* context = reinterpret_cast<void*>(static_cast<uintptr_t>(self->scene.scene.id));
  self->pip = static_cast<int32_t>(uiGameShowPipEx(self->scene.scene.owner, kPipKind, 1, 0, aid, args, PhotosSlideshow__ClearSelection, context, 0, 1, 0, 0xFFFFFFFFu, 0));
}

// A pip whose one text argument is a tag's name.
void ShowTagPip(uiPhotosSlideshow_s* self, const uint8_t* aid, int32_t tag) {
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  uiLocTextArgListAddTagNameArg(args, tag);
  ShowPip(self, aid, args);
  uiLocTextArgListRelease(args);
}

// The "photofailedtosave" pip, naming the device of the photo's content (its name in the shared text buffer).
void ShowFailedToSavePip(uiPhotosSlideshow_s* self, uiPhoto_s* photo, uint8_t* aid) {
  char16_t* buffer = uiTextBuffer();
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  platform::ContentGetDeviceName(photo->file.deviceId, buffer, kTextChars);
  const int32_t length = libcmt::lstrlenW(buffer);
  uiLocTextArgListAddTextArg(args, buffer, static_cast<uint32_t>(length + 1));
  game::gameAssetRefGetAid("photofailedtosave", aid);
  ShowPip(self, aid, args);
  uiLocTextArgListRelease(args);
}

// The photo's content written: its file unit and write kept in the photo, its image's header and pixels and its page
// written.
void WriteContent(uiPhotosSlideshow_s* self, uiPhoto_s* photo) {
  uiPhotoImageSlot_s* image = ImageSlot(self, photo);
  uiPhotoPageSlot_s* page = PageSlot(self, photo);
  support::supportPinataPhoto_meWriteContent(&photo->file, &photo->file.unit, &photo->file.open, &image->header, image->pixels, page->data);
}

// An image's vision cards cleared and the image no longer from online.
void ClearImageCards(uiPhotoImageSlot_s* image) {
  gl::glMemClear1(&image->header.card, 0, sizeof(image->header.card));
  image->header.pictureSet = 0;
}

// The photo of an unlocked image's slot, -1 for index -1.
int32_t SlotPhoto(const uiPhotosSlideshow_s* self, uint32_t index) {
  if (static_cast<int32_t>(index) == -1) {
    return -1;
  }
  return static_cast<int32_t>(self->imageList.images[index].index);
}

// A finished read of a photo's texture: the texture made a db texture at `header` (into `slot` of the photo), or
// without a texture the slideshow quits. Then no read is pending. Returns whether a texture came.
bool TakeRenderedTexture(uiPhotosSlideshow_s* self, uiPhoto_s* photo, render::renderBuffer_s* texture, db::dbTexture_s* header, Ptr<const void>& slot) {
  SetReading(photo, 0);
  bool came = false;
  if (texture != nullptr) {
    slot = db::dbTextureCreateDbTextureFromExistingD3DTexture(render::renderBufferGetTexture(texture), header);
    came = true;
  } else {
    self->quit = 1;
  }
  self->pendingContent = nullptr;
  self->pendingTexture = nullptr;
  return came;
}

// A photo texture read asked of the save thread: the pixels and their size, the texture's width and height, and
// SetRenderedTexture told when it is done. (The native request names its first two words a buffer out and a header;
// the slideshow hands it its pixels and their byte count.)
void RequestRead(const uint8_t* pixels, uint32_t size, uint32_t width, uint32_t height) {
  auto* out = reinterpret_cast<Ptr<render::renderBuffer_s>*>(const_cast<uint8_t*>(pixels));
  support::supportPinataPhoto_meRequestRead(out, reinterpret_cast<const void*>(static_cast<uintptr_t>(size)), width, height, PhotosSlideshow__SetRenderedTexture);
}

// Whether the top most garden scene is a trap area's (33, 34 or a mod's).
bool TopGardenIsTrapArea() {
  const app::appScene_s* garden = garden::gardenMainGetTopMostGardenScene();
  if (garden == nullptr) {
    return false;
  }
  for (uint32_t unit = 0; unit < app::kAppSceneStackUnits; ++unit) {
    if (app::appSceneStackGetUnitScene(unit) == garden) {
      return app::IsTrapArea(app::appSceneStackGetUnitId(unit));
    }
  }
  return false;
}

// vtbl_XuiClassPinataScrollyList is the PhotoScrollyList's own; vtbl_PhotosSlideshow: the pinata scene's table with
// the slideshow's init, destroy, tick, open show, closing and message handler.
const uiXuiSceneFuncs_s* SlideshowVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* params) { return PhotosSlideshow__OnInit(SceneAs<uiPhotosSlideshow_s>(scene), static_cast<const uiPhotosSlideshowParams_s*>(params)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { PhotosSlideshow__OnDestroy(SceneAs<uiPhotosSlideshow_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { PhotosSlideshow__OnTick(SceneAs<uiPhotosSlideshow_s>(scene), seconds); };
    table.onOpenStart = +[](uiXuiScene_s* scene) { PhotosSlideshow__OnOpenShow(SceneAs<uiPhotosSlideshow_s>(scene)); };
    table.onCloseStart = +[](uiXuiScene_s* scene, uint32_t closing) { PhotosSlideshow__OnClosing(SceneAs<uiPhotosSlideshow_s>(scene), closing); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { PhotosSlideshow__GameMessageHandler(SceneAs<uiPhotosSlideshow_s>(scene), msg); };
  });
}

// Native only: a folder picture asked of the gallery, and its image and page loaded once it is there. False when it cannot be.
bool LoadFolderPicture(uiPhotosSlideshow_s* self, uiPhoto_s* photo, bool forImage) {
  const std::string_view content = uiPhotoContentName(photo);
  const photos::PictureLoad load = photos::photoGalleryLoad(content);
  if (load == photos::PictureLoad::kLoaded) {
    if (forImage) {
      PhotosSlideshow___MeLoadPhotoImage(self, photo);
    }
    if (photo->pageSlot == -1) {
      PhotosSlideshow___MeLoadPhotoPage(self, photo);
    }
    photo->file.done = 1;
  }
  if (load != photos::PictureLoad::kLoading) {
    photos::photoGalleryLetGo(content);
  }
  return load != photos::PictureLoad::kFailed;
}

// The slideshow left for the garden with the plain cursor in hand.
void CloseToCursor(uiPhotosSlideshow_s* self) {
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  cursor::cursorMain_s* const cursors = scene != nullptr ? cursor::appSceneGetCursorMain(scene) : nullptr;
  cursor::cursorInst_s* const cursor = cursors != nullptr ? cursor::cursorMainGetFirstCursor(cursors) : nullptr;
  if (cursor != nullptr) {
    PhotosSlideshow___MeSetState(self, kClosed);
    cursor::cursorInstOpenToolEx(cursor, 0, 1, 1, nullptr, 0);
  }
}

// State 1: once the enumeration is done, every item that is the player's own photo content becomes a photo (up to
// 400); then state 2, or 25 with 400 or more. Natively the pictures of the pictures folder join them.
uint32_t TickEnumerate(uiPhotosSlideshow_s* self) {
  fs::fsGameEnumInstTick(self->enumeration);
  fs::fsGameEnumInst_s* enumeration = self->enumeration;
  if (enumeration->pending != 0) {
    return 0;
  }
  const uint32_t found = enumeration->itemCount;
  const auto* const items = static_cast<const platform::ContentData_s*>(enumeration->buffer.get());
  std::vector<std::string> names;
  for (uint32_t item = 0; item < found; ++item) {
    names.emplace_back(items[item].fileName);
  }
  const std::vector<photos::GalleryPicture>* const pictures = photos::photoGalleryLook(names);
  if (pictures == nullptr) {
    return 0;
  }
  self->loadedCount = 0;
  if (found + pictures->size() != 0) {
    ds::dsList2ConstructX(&self->photos, static_cast<int32_t>(sizeof(uiPhoto_s)), static_cast<int32_t>(found + pictures->size()), 0);
    for (uint32_t item = 0; item < found; ++item) {
      const platform::ContentData_s* const content = items + item;
      if (support::supportPinataPhoto_meIsOwnContentName(content->fileName) == 0 || self->loadedCount >= static_cast<int32_t>(kMaxPhotos)) {
        continue;
      }
      AddContentPhoto(self, content);
    }
    for (const photos::GalleryPicture& picture : *pictures) {
      if (self->loadedCount < static_cast<int32_t>(kMaxPhotos)) {
        AddFolderPicture(self, picture);
      }
    }
  }
  fs::fsGameEnumInstRelease(self->enumeration);
  const int32_t loaded = self->loadedCount;
  self->enumeration = nullptr;
  return loaded < static_cast<int32_t>(kMaxPhotos) ? kBuildList : kTooMany;
}

// State 2: a photo for every unlocked image's slot in use joins the content photos; with none at all state 24, else
// the photos sorted, the scrolly list made and filled, and state 5 while new photos wait to be shown, else 3.
uint32_t TickBuildList(uiPhotosSlideshow_s* self) {
  const uint32_t counted = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPhotoCount, player::playerInstGetLocalPlayer());
  const uint32_t total = self->imageList.miscCount + counted;
  self->photoTotal = total;
  if (total != 0) {
    // A list never made has no block size, or (on the guest) a base of -1.
    if (self->photos.blockSize == 0 || reinterpret_cast<uintptr_t>(self->photos.base.get()) == UINTPTR_MAX) {
      ds::dsList2ConstructX(&self->photos, static_cast<int32_t>(sizeof(uiPhoto_s)), static_cast<int32_t>(total), 0);
    }
    for (uint32_t slot = 0; slot < support::kSaveGameImages; ++slot) {
      if (self->imageList.images[slot].exists != 0) {
        AddSlotPhoto(self, slot);
      }
    }
  }
  if (self->photos.listSize == 0) {
    return kNoPhotos;
  }
  if (self->photos.top.get() > self->photos.base.get()) {
    crt::qsort(self->photos.base, self->photos.listSize, self->photos.blockSize, PhotosSlideshow___MeComparePhotos);
  }
  PhotosSlideshow___MeCreateScrollyList(self);
  PhotosSlideshow___MeFillScrollyList(self, 0);
  return self->newPhotos != 0 ? kShowNew : kLoadPhotos;
}

// State 3: the windows set up and the next photo loaded; a photo that failed to load goes to state 4. With the current
// photo loaded too the list is browsed (state 23); a quit ends the slideshow (state 26) and closes the bag.
uint32_t TickLoadPhotos(uiPhotosSlideshow_s* self) {
  PhotosSlideshow___MeSetupWindows(self);
  const uint32_t next = PhotosSlideshow___MeLoadNextPhoto(self);
  if (self->removeIndex != -1) {
    return kLoadFailed;
  }
  const uint32_t current = PhotosSlideshow___MeLoadCurrentPhoto(self);
  if (self->quit != 0) {
    PhotosSlideshow___MeSetState(self, kClosed);
    cursor::cursorToolBagCloseScene();
    return 0;
  }
  if (next == 0 || current == 0) {
    return 0;
  }
  self->saving = 0;
  return kBrowse;
}

// State 4: once the pip closed and the pending read has its texture, the failed photo is taken away; the list shows
// again (state 3), or without photos goes (state 24).
uint32_t TickLoadFailed(uiPhotosSlideshow_s* self) {
  support::supportPinataPhotoFile_s* target = self->pendingContent;
  const int32_t ready = target == nullptr ? 1 : GetRead(PhotoOfContent(target));
  if (!PipClosed(self) || ready == 0) {
    return 0;
  }
  PhotosSlideshow___MeRemovePhoto(self);
  if (self->photos.listSize != 0) {
    ShowListAgain(self);
    return kLoadPhotos;
  }
  DestroyList(self);
  return kNoPhotos;
}

// State 6: the upload ticks; once done a photo not from online shows on a blank vision card, the upload icon hides,
// and the list is browsed.
uint32_t TickUpload(uiPhotosSlideshow_s* self, float seconds) {
  if (support::supportPinataPhoto_meTickUpload(seconds) == 0) {
    return 0;
  }
  uiPhoto_s* photo = CurrentPhoto(self);
  if (ImageSlot(self, photo)->header.pictureSet == 0) {
    BlankVisioncard();
    uiXuiSystemImageElementSetTexture(self->photoImage, photo->image);
  }
  XuiElementSetShow(self->uploadIcon, 0);
  return kBrowse;
}

// State 9: once written, a photo that can go to the crate has its pinata burst and removed and its file unit's
// callback cleared (state 11), else state 13; a failure goes to state 10.
uint32_t TickWriteContent(uiPhotosSlideshow_s* self) {
  uiPhoto_s* photo = CurrentPhoto(self);
  const int32_t status = SourceStatus(photo);
  if (status != kSourceDone) {
    return PhotoFailed(photo, status) ? kWriteFailed : 0;
  }
  if (PhotosSlideshow___MeCanSendToCrate(self) == 0) {
    return kWaitPending;
  }
  // The burst's mode and point are registers the original leaves as they were (r5, r6); natively none.
  support::supportAvatarFxExplodeFrom(self->params.avatar, kFxSpeed, kFxSpeed, 0, 0, nullptr, 0);
  scene::sceneAvatarRemoveInstX(self->params.avatar);
  app::appMainFileUnitSetDoneCallback(photo->file.unit, nullptr, nullptr);
  return kWritten;
}

// States 14 and 17: once written, `done` (state 14 lets the photo's file go first); a failure goes to `failed`.
uint32_t TickWrite(uiPhotosSlideshow_s* self, uint32_t done, uint32_t failed, bool letGo) {
  uiPhoto_s* photo = CurrentPhoto(self);
  const int32_t status = SourceStatus(photo);
  if (status == kSourceDone) {
    if (letGo) {
      LetGoFile(photo);
    }
    return done;
  }
  return PhotoFailed(photo, status) ? failed : 0;
}

// State 21: the photo's content deletes; with its file unit idle state 22, with it failed the file goes and the list is
// browsed. A photo without a file unit enters state 21 again.
uint32_t TickDelete(uiPhotosSlideshow_s* self) {
  uiPhoto_s* photo = CurrentPhoto(self);
  if (IsOfFolder(photo)) {
    return kDeleted;  // native only: the gallery moves its file
  }
  app::appMainFileUnit_s* unit = photo->file.unit;
  if (unit == nullptr) {
    self->state = 0;
    return kDelete;
  }
  bool idle;
  if (app::appMainFileUnitGetCreationFlags(unit) != 0) {
    ds::dsLinkedListNode_s* node = app::appMainFileUnitGetFileSentinel(unit);
    for (ds::dsLinkedListNode_s* next = node->prevPtr; next != nullptr; next = next->prevPtr) {
      node = next;
    }
    uint32_t count = 0;
    for (ds::dsLinkedListNode_s* link = node->nextPtr; link != nullptr; link = link->nextPtr) {
      ++count;
    }
    idle = count == 0;
  } else {
    idle = app::appMainFileUnitGetPending(unit) == 0;
  }
  if (idle) {
    return kDeleted;
  }
  if (app::appMainFileUnitGetMode(unit) != kFileFailed) {
    return 0;
  }
  LetGoFile(photo);
  return kBrowse;
}

// State 22: once the pip closed the photo is deleted; the list shows again on a photo still there (state 3), or
// without photos goes (state 24).
uint32_t TickDeleted(uiPhotosSlideshow_s* self) {
  if (!PipClosed(self)) {
    return 0;
  }
  PhotosSlideshow___MeDeleteCurrentPhoto(self);
  const uint32_t count = self->photos.listSize;
  if (count != 0) {
    if (self->current == count) {
      self->current = 0;
    }
    ShowListAgain(self);
    return kLoadPhotos;
  }
  self->saving = 0;
  DestroyList(self);
  return kNoPhotos;
}

// State 23: with the list idle, the photo a step left gets its default image back (more than 7 photos); then, once the
// step timer is full and there is more than one photo, a held left or right steps the list, restarting both timers with
// the photo fading out.
void TickBrowse(uiPhotosSlideshow_s* self) {
  if (self->scrollyList->state != 0) {
    return;
  }
  const int32_t left = self->stepFrom;
  if (left >= 0) {
    if (self->photos.listSize > 7) {
      ResetStepThumbnail(self, static_cast<uint32_t>(left));
    }
    self->stepFrom = -1;
  }
  if (!(self->stepTimer == self->stepInterval) || self->photos.listSize <= 1) {
    return;
  }
  const uint32_t held = pad::CurrentPage(&self->scene.scene.system->padInfo.pad->history)->held;
  const uint32_t back = held & kHeldBack;
  const uint32_t forward = held & kHeldForward;
  if (back == 0 && forward == 0) {
    return;
  }
  self->scrollyList->enabled = 1;
  uiXuiScrollyList_s* list = self->scrollyList;
  if (forward != 0) {
    XuiClassPinataScrollyList___MeNavigateForward(list, 0, 1);
  } else {
    XuiClassPinataScrollyList__MeNavigateBack(list, 0, 1);
  }
  self->scrollyList->enabled = 0;
  self->stepTimer = 0.0f;
  self->fadeTimer = 0.0f;
  self->fadingOut = 1;
}

// The state OnTick goes to from the current one, 0 for none.
uint32_t TickState(uiPhotosSlideshow_s* self, float seconds) {
  switch (self->state) {
    case kEnumerate:
      return TickEnumerate(self);
    case kBuildList:
      return TickBuildList(self);
    case kLoadPhotos:
      return TickLoadPhotos(self);
    case kLoadFailed:
      return TickLoadFailed(self);
    case kUpload:
      return TickUpload(self, seconds);
    case kAskTag:
      return PipClosed(self) ? (AnsweredYes() ? kTakeCards : kBrowse) : 0;
    case kTakeCards:
      return ThumbnailFileDone() ? kWriteContent : 0;
    case kWriteContent:
      return TickWriteContent(self);
    case kWriteFailed:
    case kRewriteFailed:
      return PipClosed(self) ? kDonePip : 0;
    case kWritten:
      return kBrowse;
    case kDonePip:
    case kSentPip:
      return PipClosed(self) ? kBrowse : 0;
    case kWaitPending:
      return self->photosPending != 0 ? kRewrite : 0;
    case kRewrite:
      return TickWrite(self, kDonePip, kRewriteFailed, true);
    case kSendToCrate:
      return ThumbnailFileDone() ? kWriteCrate : 0;
    case kWriteCrate:
      return TickWrite(self, kSentPip, kCrateFailed, false);
    case kCrateFailed:
      return PipClosed(self) ? kSentPip : 0;
    case kAskDelete:
      return PipClosed(self) ? (AnsweredYes() ? kDelete : kBrowse) : 0;
    case kDelete:
      return TickDelete(self);
    case kDeleted:
      return TickDeleted(self);
    case kBrowse:
      TickBrowse(self);
      return 0;
    case kTooMany:
      return PipClosed(self) ? kBuildList : 0;
    default:
      return 0;
  }
}

// State 4: "photofailedtoload" with the failed photo's name.
void EnterLoadFailed(uiPhotosSlideshow_s* self, uint8_t* aid) {
  ListButtonsOff(self);
  const char16_t* name = ContentOf(PhotoAt(self, static_cast<uint32_t>(self->removeIndex)))->displayName;
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  const int32_t length = libcmt::lstrlenW(name);
  uiLocTextArgListAddTextArg(args, name, static_cast<uint32_t>(length + 1));
  game::gameAssetRefGetAid("photofailedtoload", aid);
  ShowPip(self, aid, args);
  uiLocTextArgListRelease(args);
}

// State 5: the first new photo found becomes the current one: the photo of the first unused new tag's slot (a species
// tag's slot is the tag less 3, kind 2 the tag less 216), the new slot's, or the first of the new photos; then loaded,
// with the list hidden.
void EnterShowNew(uiPhotosSlideshow_s* self) {
  int32_t found = -1;
  for (uint32_t i = 0; i < 3 && found == -1; ++i) {
    const int32_t tag = self->params.newTags[i];
    if (tag == 1) {
      continue;
    }
    const int32_t kind = support::supportPinataTagClassify(tag);
    uint32_t index = 0xFFFFFFFFu;
    if (kind == 0) {
      index = static_cast<uint32_t>(tag - 3);
    } else if (kind == 2) {
      index = static_cast<uint32_t>(tag - 216);
    }
    found = SlotPhoto(self, index);
    self->params.newTags[i] = 1;
  }
  const int32_t newSlot = self->params.newSlot;
  if (newSlot != -1) {
    found = SlotPhoto(self, static_cast<uint32_t>(newSlot + 213));
    self->params.newSlot = -1;
  }
  if (found == -1 && self->params.openNewest != 0) {
    found = static_cast<int32_t>(self->photoTotal - self->newPhotos);
  }
  self->current = static_cast<uint32_t>(self->loadedCount) + static_cast<uint32_t>(found);
  PhotosSlideshow___MeLoadCurrentPhoto(self);
  BagDisplay__SetButtonsEnabled(self->scrollyList, 0);
  XuiElementSetShow(ListScene(self->scrollyList)->handle, 0);
  self->scrollyList->enabled = 0;
  garden::meSetTabEntryValue(reinterpret_cast<garden::gardenTabScene_s*>(self), 0, kTabBack);
  --self->newPhotos;
}

// State 6: the photo's content uploaded with its image and page, the upload icon shown for a photo from online.
void EnterUpload(uiPhotosSlideshow_s* self) {
  ListButtonsOff(self);
  uiPhoto_s* photo = CurrentPhoto(self);
  uiPhotoImageSlot_s* image = ImageSlot(self, photo);
  if (image->header.pictureSet != 0) {
    XuiElementSetShow(self->uploadIcon, 1);
  }
  uiPhotoPageSlot_s* page = PageSlot(self, photo);
  support::supportPinataPhoto_meBeginUpload(&photo->file, &image->header, image->pixels, image->size, page->data, page->size, PhotosSlideshow__SetVisible, self);
}

// State 7: the question pip for the photo's tag (by its kind), its answer stat cleared first.
void EnterAskTag(uiPhotosSlideshow_s* self) {
  ListButtonsOff(self);
  const int32_t tag = static_cast<int32_t>(ImageSlot(self, CurrentPhoto(self))->header.statsA[0]);
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  uiLocTextArgListAddTagNameArg(args, tag);
  const uint8_t* aid = support::supportPinataTagClassify(tag) == 0 ? self->aidAskSpecies : self->aidAskOther;
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatAnswer, 0);
  ShowPip(self, aid, args);
  uiLocTextArgListRelease(args);
}

// State 8: a photo that can go to the crate takes the vision cards received into its image (now from online), and the
// save game thumbnail's file opens. Returns whether it cannot (the slideshow goes on to state 12).
bool EnterTakeCards(uiPhotosSlideshow_s* self) {
  ListButtonsOff(self);
  if (PhotosSlideshow___MeCanSendToCrate(self) == 0) {
    return true;
  }
  uiPhoto_s* photo = CurrentPhoto(self);
  const support::supportPinataPhotoCard_s* received = self->params.receivedCards;
  uiPhotoImageSlot_s* image = ImageSlot(self, photo);
  support::supportPinataPhotoCard_s* cards = &image->header.card;
  *cards = *received;
  image->header.pictureSet = 1;
  meVisionFreeCards();
  self->params.receivedCards = nullptr;
  LoadThumbnail();
  return false;
}

// State 9: a photo that can go to the crate has its content written, with the saving indicator. Returns whether it
// cannot (the slideshow goes on to state 12).
bool EnterWriteContent(uiPhotosSlideshow_s* self) {
  ListButtonsOff(self);
  if (PhotosSlideshow___MeCanSendToCrate(self) == 0) {
    return true;
  }
  WriteContent(self, CurrentPhoto(self));
  ShowSavingIndicator(self);
  return false;
}

// States 10, 15 and 18: the photo's file let go, the saving indicator closed and "photofailedtosave" shown. State 10
// clears the image's cards first, 10 and 15 forget the pinata.
void EnterWriteFailed(uiPhotosSlideshow_s* self, uint8_t* aid, bool clearCards, bool forgetAvatar) {
  ListButtonsOff(self);
  uiPhoto_s* photo = CurrentPhoto(self);
  if (clearCards) {
    ClearImageCards(ImageSlot(self, photo));
  }
  LetGoFile(photo);
  if (forgetAvatar) {
    self->params.avatar = nullptr;
  }
  CloseSavingIndicator(self);
  ShowFailedToSavePip(self, photo, aid);
}

// Native only: the pinata just captured put into the photo's picture too, made from the card as releasing it makes it.
void PutCaptureInPicture(uiPhotosSlideshow_s* self, const uiPhoto_s* photo) {
  if (replay::replayPlaying() && !replay::replayPhotosNoted()) {
    return;  // a recording from before did not make it
  }
  PhotosSlideshow___MeCreatePhotoPinata(self);
  photos::photoGalleryAdd(uiPhotoContentName(photo), PhotosSlideshowPackPinata());
}

// State 11: the photo's file let go, the vision card drawn with the photo and shown as the photo's image, and the game
// autosaved.
void EnterWritten(uiPhotosSlideshow_s* self) {
  ListButtonsOff(self);
  self->params.avatar = nullptr;
  uiPhoto_s* photo = CurrentPhoto(self);
  LetGoFile(photo);
  const void* texture = photo->image;
  uiXuiScene_s* card = uiGetPhotosVisionCard();
  uiXuiSystemImageElementSetTexture(PhotosVisioncardGetImage(card), texture);
  uiSceneRenderToTexture(card);
  uiXuiSystemImageElementSetTexture(self->photoImage, PhotosVisioncardGetTexture(uiGetPhotosVisionCard()));
  CloseSavingIndicator(self);
  PutCaptureInPicture(self, photo);  // native only
  support::supportPinataSaveGameAutoSaveToDefaultSpot(1, 1, 0, 1);
}

// State 13: the photo's file unit tells SetPhotosPending once written; the file let go, the saving indicator shown.
void EnterWaitPending(uiPhotosSlideshow_s* self) {
  self->params.avatar = nullptr;
  uiPhoto_s* photo = CurrentPhoto(self);
  app::appMainFileUnitSetDoneCallback(photo->file.unit, PhotosSlideshow__SetPhotosPending, self);
  self->photosPending = 0;
  LetGoFile(photo);
  ShowSavingIndicator(self);
}

// State 19: the vision card blanked and the photo shown, its file let go, then the sent pip with the image's tag. Natively a
// pinata that can be placed at once was not sent: the player gets it in hand.
void EnterSentPip(uiPhotosSlideshow_s* self) {
  ListButtonsOff(self);
  uiPhoto_s* photo = CurrentPhoto(self);
  BlankVisioncard();
  uiXuiSystemImageElementSetTexture(self->photoImage, photo->image);
  LetGoFile(photo);
  CloseSavingIndicator(self);
  if (!g_released.empty()) {
    photos::photoRelease({}, {}, std::exchange(g_released, {}));
    CloseToCursor(self);
    return;
  }
  ShowTagPip(self, self->aidSent, static_cast<int32_t>(ImageSlot(self, photo)->header.statsA[0]));
}

// State 20: the delete question pip, naming the pinata of an image from online; its answer stat cleared first.
void EnterAskDelete(uiPhotosSlideshow_s* self, uint8_t* aid) {
  ListButtonsOff(self);
  uiPhotoImageSlot_s* image = ImageSlot(self, CurrentPhoto(self));
  uiLocTextArgList_s* args = nullptr;
  if (image->header.pictureSet != 0) {
    game::gameAssetRefGetAid("photodeletewithanimalpip", aid);
    args = uiLocTextArgListInit();
    uiLocTextArgListAddTagNameArg(args, static_cast<int32_t>(image->header.statsA[0]));
  } else {
    game::gameAssetRefGetAid("photodeletepip", aid);
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatAnswer, 0);
  ShowPip(self, aid, args);
  if (args != nullptr) {
    uiLocTextArgListRelease(args);
  }
}

// State 21: the photo's content deleted through a new file unit on the save game's drive (the first photo forgets the
// pinata).
void EnterDelete(uiPhotosSlideshow_s* self) {
  ListButtonsOff(self);
  const uint32_t current = self->current;
  if (current == 0 && self->params.avatar != nullptr) {
    self->params.avatar = nullptr;
  }
  uiPhoto_s* photo = PhotoAt(self, current);
  photo->file.open = nullptr;
  photo->file.unit = nullptr;
  if (IsOfFolder(photo)) {
    return;
  }
  photo->file.unit = app::appMainFileUnitInitDelete(-1, support::supportPinataSaveGameGetContent()->device, ContentOf(photo));
}

// State 22: the photo's file let go; an image from online has its pinata made and sent to the crate, its cards
// cleared, and the sent pip shows with its tag.
void EnterDeleted(uiPhotosSlideshow_s* self) {
  ListButtonsOff(self);
  uiPhoto_s* photo = CurrentPhoto(self);
  LetGoFile(photo);
  photos::photoGalleryDelete(uiPhotoContentName(photo));  // native only
  uiPhotoImageSlot_s* image = ImageSlot(self, photo);
  if (image->header.pictureSet == 0) {
    return;
  }
  PhotosSlideshow___MeCreatePhotoPinata(self);
  PhotosSlideshow___MeSendPinataToCrate(self);
  ClearImageCards(image);
  ShowTagPip(self, self->aidSent, static_cast<int32_t>(image->header.statsA[0]));
}

// What leaving the current state does: state 5 shows the photo it opened and offers the upload again, state 24 hides
// its notice.
void LeaveState(uiPhotosSlideshow_s* self) {
  const int32_t state = self->state;
  if (state == static_cast<int32_t>(kShowNew)) {
    self->previous = static_cast<int32_t>(self->current);
    PhotosSlideshow___MeShowPhoto(self);
    self->current = 0;
    self->previous = -1;
    garden::meSetTabEntryValue(reinterpret_cast<garden::gardenTabScene_s*>(self), 0, kTabUpload);
  } else if (state == static_cast<int32_t>(kNoPhotos)) {
    XuiElementSetShow(self->noPhotosNotice, 0);
  }
}

// What entering `state` does (the table above kEnumerate). Returns whether the slideshow goes on to state 12.
bool EnterState(uiPhotosSlideshow_s* self, uint32_t state, uint8_t* aid) {
  switch (state) {
    case kEnumerate:
      // The original also hands over the enumeration's flags (1), its buffer size (4096) and its most items (500),
      // which the native enumerator sets itself.
      fs::fsGameEnumInstInit(&self->enumeration, -1, 0);
      break;
    case kLoadPhotos:
      ListButtonsOff(self);
      break;
    case kLoadFailed:
      EnterLoadFailed(self, aid);
      break;
    case kShowNew:
      EnterShowNew(self);
      break;
    case kUpload:
      EnterUpload(self);
      break;
    case kAskTag:
      EnterAskTag(self);
      break;
    case kTakeCards:
      return EnterTakeCards(self);
    case kWriteContent:
      return EnterWriteContent(self);
    case kWriteFailed:
      EnterWriteFailed(self, aid, true, true);
      break;
    case kWritten:
      EnterWritten(self);
      break;
    case kDonePip:
      self->params.avatar = nullptr;
      CloseSavingIndicator(self);
      ShowPip(self, self->aidDone, nullptr);
      break;
    case kWaitPending:
      EnterWaitPending(self);
      break;
    case kRewrite: {
      const uint32_t current = self->current;
      self->photosPending = 0;
      uiPhoto_s* photo = PhotoAt(self, current);
      ClearImageCards(ImageSlot(self, photo));
      WriteContent(self, photo);
      break;
    }
    case kRewriteFailed:
      EnterWriteFailed(self, aid, false, true);
      break;
    case kSendToCrate:
      ListButtonsOff(self);
      PhotosSlideshow___MeCreatePhotoPinata(self);
      if (photos::photoReleaseIsPossible()) {
        g_released.push_back(PhotosSlideshowPackPinata());  // native only: placed once the photo is saved without it
      } else {
        PhotosSlideshow___MeSendPinataToCrate(self);
      }
      ClearImageCards(ImageSlot(self, CurrentPhoto(self)));
      LoadThumbnail();
      break;
    case kWriteCrate:
      ListButtonsOff(self);
      WriteContent(self, CurrentPhoto(self));
      ShowSavingIndicator(self);
      break;
    case kCrateFailed:
      EnterWriteFailed(self, aid, false, false);
      break;
    case kSentPip:
      EnterSentPip(self);
      break;
    case kAskDelete:
      EnterAskDelete(self, aid);
      break;
    case kDelete:
      EnterDelete(self);
      break;
    case kDeleted:
      EnterDeleted(self);
      break;
    case kBrowse: {
      uiXuiScrollyList_s* list = self->scrollyList;
      const uint32_t on = self->photos.listSize > 1 ? 1u : 0u;
      BagDisplay__SetButtonsEnabled(list, on);
      XuiElementSetShow(ListScene(self->scrollyList)->handle, on);
      self->scrollyList->enabled = 0;
      break;
    }
    case kNoPhotos:
      XuiElementSetShow(self->noPhotosNotice, 1);
      break;
    case kTooMany:
      game::gameAssetRefGetAid("toomanyphotos", aid);
      ShowPip(self, aid, nullptr);
      break;
    default:  // 2, 26 and any other state: nothing to do
      break;
  }
  return false;
}

}  // namespace

// PhotoScrollyList::CreateInstance(handle, out): a new pinata scrolly list (scene 96) with the scrolly list's own
// table. kXuiOk, or kXuiOutOfMemory.
int32_t PhotoScrollyList__CreateInstance(uiXuiHandle object, void** out) {
  *out = nullptr;
  // Cleared, as every XUI class instance is natively (AllocInstance in ui_xui_ingame_avatar_support.h).
  auto* list = static_cast<uiXuiScrollyList_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(uiXuiScrollyList_s))));
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassPinataScrollyList__XuiClassPinataScrollyList(list, kSceneScrollyList);
  ListScene(list)->vtable = XuiClassPinataScrollyListGetFuncs();
  ListScene(list)->handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_82624118, PhotoScrollyList__CreateInstance);

// PhotosSlideshow::CreateInstance(handle, out): a new slideshow, built by its constructor. kXuiOk, or
// kXuiOutOfMemory.
int32_t PhotosSlideshow__CreateInstance(uiXuiHandle object, void** out) {
  uiPhotosSlideshow_s* memory = AllocInstance<uiPhotosSlideshow_s>(out);
  if (memory == nullptr) {
    return kXuiOutOfMemory;
  }
  uiPhotosSlideshow_s* slideshow = PhotosSlideshow__PhotosSlideshow(memory);
  if (slideshow == nullptr) {
    return kXuiOutOfMemory;
  }
  slideshow->scene.scene.handle = object;
  *out = slideshow;
  return kXuiOk;
}
DETIP_NATIVE(sub_82624190, PhotosSlideshow__CreateInstance);

// PhotosSlideshow::OnOpenShow(this): the screen blurred, the scene opened and given the focus.
void PhotosSlideshow__OnOpenShow(uiPhotosSlideshow_s* self) {
  PhotosSlideshow__MeSetScreenBlurred(self, 1);
  XuiClass_Scene__OnOpenShow(&self->scene.scene);
  uiXuiElementSetFocus(self->scene.scene.handle, self->scene.scene.user);
}
DETIP_NATIVE(sub_82624C00, PhotosSlideshow__OnOpenShow);

// PhotosSlideshow::OnClosing(this, closing): a closing slideshow lets its photo viewer go; a focused scene gives the
// focus back.
void PhotosSlideshow__OnClosing(uiPhotosSlideshow_s* self, uint32_t closing) {
  if (closing != 0) {
    uiPhotoViewer_s* viewer = self->viewer;
    if (viewer != nullptr) {
      uiPhotoViewerClearUser(viewer);
      self->viewer = nullptr;
    }
  }
  if (self->scene.scene.takesFocus == 0 || self->scene.scene.focusGiven == 0) {
    return;
  }
  ReleaseFocus(&self->scene.scene);
}
DETIP_NATIVE(sub_82624C48, PhotosSlideshow__OnClosing);

// PhotosSlideshow::OnTick(this, seconds): outside a closing transition the photo fades, the state ticks (entering the
// state it names) and the abilities follow the state.
void PhotosSlideshow__OnTick(uiPhotosSlideshow_s* self, float seconds) {
  const int32_t transition = self->scene.scene.state;
  if (transition >= 3 && transition <= 5) {
    return;
  }
  TickFade(self, seconds);
  const uint32_t next = TickState(self, seconds);
  if (next != 0) {
    PhotosSlideshow___MeSetState(self, next);
  }
  PhotosSlideshow___MeUpdateAbilities(self);
}
DETIP_NATIVE(sub_82624F70, PhotosSlideshow__OnTick);

// PhotosSlideshow::_MeCreateScrollyList(this): the scrolly list scene nested in the "sceneScrollyList" holder, with
// GoToPhoto as its navigate callback and the rest of its init cleared (no arrow keys, no price label), and its
// PhotoScrollyList object kept. (A failed lookup leaves the nested scene's id in the original's slot; natively null.)
void PhotosSlideshow___MeCreateScrollyList(uiPhotosSlideshow_s* self) {
  uiXuiScrollyListInit_s init{};
  init.navigate = +[](uiXuiScrollyList_s* list, uint32_t selection, uint32_t, uint32_t, void*, uint32_t*, float) -> uint32_t {
    PhotosSlideshow__GoToPhoto(list, selection);
    return 0;
  };
  uiXuiHandle nested = 0;
  XuiClass_Scene___MeNestScene(&self->scene.scene, u"sceneScrollyList", kSceneScrollyList, 1, &nested, self->scene.scene.user, self->scene.scene.owner, &init);
  const uiXuiHandle object = uiXuiHandleManagerGetObj(self->scene.scene.system->handleManager, nested);
  self->scrollyList = static_cast<uiXuiScrollyList_s*>(ObjectOfClass(object, g_photoScrollyListClass, u"PhotoScrollyList", u"XuiScene"));
}
DETIP_NATIVE(sub_826267A0, PhotosSlideshow___MeCreateScrollyList);

// PhotosSlideshow::_MeFillScrollyList(this, show): every photo added to the scrolly list with its image (the default
// one opened for a photo without any) and its "n/total" counter; the list's arrows and abilities off, the list shown
// or not, and a focused list gives the focus back.
void PhotosSlideshow___MeFillScrollyList(uiPhotosSlideshow_s* self, uint32_t show) {
  char16_t text[32];
  std::memset(text, 0, sizeof(text));
  auto* photo = reinterpret_cast<uiPhoto_s*>(self->photos.base.get());
  auto* const end = reinterpret_cast<uiPhoto_s*>(self->photos.top.get());
  const uint32_t total = self->photos.listSize;
  uint32_t number = 1;
  const void* images[2] = {nullptr, nullptr};
  for (; photo < end; ++photo, ++number) {
    if (photo->thumb == nullptr && photo->unit == nullptr) {
      photo->unit = asset::assetManOpen_821D1CD0(self->defaultAid);
    }
    const void* own = photo->thumb;
    images[1] = own != nullptr ? own : photo->unit.get();
    gl::glStringUnicodePrintf(text, 32, u"%i/%i", number, total);
    XuiClassPinataScrollyList__AddItem(self->scrollyList, images, 2, text, photo, -1);
  }
  XuiClass_Scene_Pinata__ModifyAbility(ListPinata(self->scrollyList), 81, 0);
  XuiClass_Scene_Pinata__ModifyAbility(ListPinata(self->scrollyList), 82, 0);
  XuiClass_Scene_Pinata__ModifyAbility(ListPinata(self->scrollyList), 80, 0);
  uiXuiScrollyList_s* list = self->scrollyList;
  list->hasItems = 0;
  uiXuiControlSetEnable(list->arrowForward, 0);
  uiXuiControlSetEnable(list->arrowBack, static_cast<uint32_t>(list->hasItems));
  XuiElementSetShow(list->arrowForward, 0);
  XuiElementSetShow(list->arrowBack, 0);
  XuiElementSetShow(ListScene(self->scrollyList)->handle, show);
  self->scrollyList->enabled = 0;
  uiXuiScene_s* scene = ListScene(self->scrollyList);
  if (scene->focusGiven != 0) {
    ReleaseFocus(scene);
  }
}
DETIP_NATIVE(sub_82626870, PhotosSlideshow___MeFillScrollyList);

// PhotosSlideshow::_MeSetState(this, state): unless the slideshow is in `state` already, the old state is left and the
// new one entered; states 8 and 9 go on to state 12 when the photo cannot go to the crate.
void PhotosSlideshow___MeSetState(uiPhotosSlideshow_s* self, uint32_t state) {
  uint8_t aid[8];
  if (self->state == static_cast<int32_t>(state)) {
    return;
  }
  for (;;) {
    LeaveState(self);
    self->state = static_cast<int32_t>(state);
    if (!EnterState(self, state, aid)) {
      return;
    }
    state = kDonePip;
    if (self->state == static_cast<int32_t>(kDonePip)) {
      return;
    }
  }
}
DETIP_NATIVE(sub_826269F0, PhotosSlideshow___MeSetState);

// PhotosSlideshow::_MeLoadNextPhoto(this): the next photo of the image window still without its image (the player's
// own content only), else of the page window without its page, is opened, or once open its image and page are
// loaded; a failed open marks it to be removed. Returns 1 when every photo of the windows is loaded, else 0.
uint32_t PhotosSlideshow___MeLoadNextPhoto(uiPhotosSlideshow_s* self) {
  uiPhoto_s* photo = nullptr;
  int32_t found = 0;
  bool forImage = false;
  int32_t index = self->imageWindowFirst;
  const auto nextIndex = [self](int32_t at) {
    const int32_t next = at + 1;
    return next == self->loadedCount ? 0 : next;
  };
  if (self->imageWindowCount > 0) {
    for (int32_t step = 0; step < self->imageWindowCount && photo == nullptr; ++step) {
      uiPhoto_s* candidate = PhotoAt(self, static_cast<uint32_t>(index));
      if (candidate->isContent != 0 && candidate->imageSlot == -1) {
        photo = candidate;
        found = index;
        forImage = true;
      }
      index = nextIndex(index);
    }
  }
  if (photo == nullptr) {
    index = self->pageWindowFirst;
    if (!(self->pageWindowCount > 0)) {
      return 1;
    }
    for (int32_t step = 0; step < self->pageWindowCount && photo == nullptr; ++step) {
      uiPhoto_s* candidate = PhotoAt(self, static_cast<uint32_t>(index));
      if (candidate->pageSlot == -1) {
        photo = candidate;
        found = index;
      }
      index = nextIndex(index);
    }
    if (photo == nullptr) {
      return 1;
    }
  }
  if (IsOfFolder(photo)) {
    self->removeIndex = LoadFolderPicture(self, photo, forImage) ? self->removeIndex : found;
    return 0;
  }
  if (photo->file.active == 0) {
    support::supportPinataPermissions_meOpenContent(&photo->file);
    return 0;
  }
  const int32_t status = SourceStatus(photo);
  if (status == kSourceDone) {
    photo->file.active = 0;
    photo->file.done = 1;
    if (forImage && photo->imageSlot == -1) {
      PhotosSlideshow___MeLoadPhotoImage(self, photo);
    }
    if (photo->pageSlot == -1) {
      PhotosSlideshow___MeLoadPhotoPage(self, photo);
    }
    LetGoFile(photo);
    return 0;
  }
  if (PhotoFailed(photo, status)) {
    photo->file.active = 0;
    photo->file.done = 0;
    LetGoFile(photo);
    self->removeIndex = found;
  }
  return 0;
}
DETIP_NATIVE(sub_82625C28, PhotosSlideshow___MeLoadNextPhoto);

// PhotosSlideshow::_MeLoadCurrentPhoto(this): the current photo's image: a photo of the player's own content with an
// image slot reads its texture (960 by 540) and takes it once read; a slot photo opens its unlocked image. Once there,
// the image shows (an online image through the vision card, else the card blanked), fully faded out, with its details.
// Then the next thumbnail loads. Returns its result, or 0 while the image is still being read.
uint32_t PhotosSlideshow___MeLoadCurrentPhoto(uiPhotosSlideshow_s* self) {
  uiPhoto_s* photo = CurrentPhoto(self);
  if (photo->image != nullptr) {
    return PhotosSlideshow___MeLoadNextThumb(self);
  }
  bool loading = true;
  if (photo->isContent != 0) {
    const int32_t slot = photo->imageSlot;
    if (slot != -1) {
      uiPhotoImageSlot_s* image = &self->images[slot];
      if (GetReading(photo) == 0) {
        PhotosSlideshow___MeShowPhoto(self);
        self->pendingContent = &photo->file;
        self->pendingTexture = &photo->imageResource;
        const uiPhotoImageSlot_s* reading = ImageSlot(self, photo);
        RequestRead(reading->pixels, reading->size, kImageWidth, kImageHeight);
        SetReading(photo, 1);
        loading = false;
        SetRead(photo, 0);
      } else if (GetRead(photo) != 0) {
        loading = TakeRenderedTexture(self, photo, photo->imageResource, &image->texture, photo->image);
      } else {
        loading = false;
      }
    }
  } else {
    PhotosSlideshow___MeShowPhoto(self);
    uint8_t aid[8];
    support::supportPinataSaveGameGetEntryPair(self->imageList.images, photo->imageSlot, aid, nullptr);
    photo->image = asset::assetManOpen_821D1CD0(aid);
  }
  const void* image = photo->image;
  if (image == nullptr) {
    if (!loading) {
      return 0;
    }
    return PhotosSlideshow___MeLoadNextThumb(self);
  }
  const void* texture = nullptr;
  if (photo->isContent != 0 && self->images[photo->imageSlot].header.pictureSet != 0) {
    uiXuiScene_s* card = uiGetPhotosVisionCard();
    uiXuiSystemImageElementSetTexture(PhotosVisioncardGetImage(card), image);
    uiSceneRenderToTexture(card);
    texture = PhotosVisioncardGetTexture(uiGetPhotosVisionCard());
  } else {
    BlankVisioncard();
    texture = photo->image;
  }
  uiXuiSystemImageElementSetTexture(self->photoImage, texture);
  uiXuiElementSetOpacity(self->photoImage, 0.0f);
  self->fadeTimer = 0.0f;
  self->fadingOut = 0;
  PhotosSlideshow___MeSetDetails(self);
  return PhotosSlideshow___MeLoadNextThumb(self);
}
DETIP_NATIVE(sub_82625E80, PhotosSlideshow___MeLoadCurrentPhoto);

// PhotosSlideshow::_MeLoadNextThumb(this): outside state 5, the next photo of the thumbnail window without its
// thumbnail: the player's own content reads its texture (128 by 72) and takes it once read; a slot photo opens its
// unlocked image's thumbnail. Once there, the scrolly list's entry shows it and the photo's default image is let go.
// Returns 1 when there is nothing to load, else 0.
uint32_t PhotosSlideshow___MeLoadNextThumb(uiPhotosSlideshow_s* self) {
  if (self->state == static_cast<int32_t>(kShowNew)) {
    return 1;
  }
  const int32_t count = self->photos.listSize;
  int32_t index = self->thumbWindowFirst;
  uiPhoto_s* photo = nullptr;
  int32_t found = 0;
  if (!(self->thumbWindowCount > 0)) {
    return 1;
  }
  for (int32_t step = 0; step < self->thumbWindowCount && photo == nullptr; ++step) {
    uiPhoto_s* candidate = PhotoAt(self, static_cast<uint32_t>(index));
    const bool content = candidate->isContent != 0;
    if (candidate->thumb == nullptr && (!content || candidate->pageSlot != -1)) {
      photo = candidate;
      found = index;
    }
    const int32_t next = index + 1;
    index = next == count ? 0 : next;
  }
  if (photo == nullptr) {
    return 1;
  }
  if (photo->isContent != 0) {
    if (GetReading(photo) == 0) {
      self->pendingContent = &photo->file;
      self->pendingTexture = &photo->thumbResource;
      const uiPhotoPageSlot_s* page = PageSlot(self, photo);
      RequestRead(page->data, page->size, kThumbWidth, kThumbHeight);
      SetReading(photo, 1);
      SetRead(photo, 0);
    } else if (GetRead(photo) != 0) {
      TakeRenderedTexture(self, photo, photo->thumbResource, &PageSlot(self, photo)->texture, photo->thumb);
    }
  } else {
    uint8_t aid[8];
    support::supportPinataSaveGameGetEntryPair(self->imageList.images, photo->imageSlot, nullptr, aid);
    photo->thumb = asset::assetManOpen_821D1CD0(aid);
  }
  const void* thumb = photo->thumb;
  if (thumb == nullptr) {
    return 0;
  }
  uiXuiScrollyList_s* list = self->scrollyList;
  if (XuiClassPinataScrollyListGetItemCount(list) > found && found >= 0) {
    XuiClassPinataScrollyListItemSetImages(XuiClassPinataScrollyListGetItemAt(list, found), nullptr, thumb);
    XuiClassPinataScrollyList___MeRefreshListAppearance(list, 0);
  }
  const void* unit = photo->unit;
  if (unit != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(unit));
    photo->unit = nullptr;
  }
  return 0;
}
DETIP_NATIVE(sub_82626100, PhotosSlideshow___MeLoadNextThumb);

// PhotosSlideshow::OnDestroy(this): the photo image emptied; every photo lets its file, its read, its image, its
// thumbnail and its default image go; the photo list freed (its block kept when the list keeps a spare); the content
// enumeration closed and freed; the saving indicator closed; the details cleared, the vision cards freed, the scene
// beside it stopped; the viewer and the storage request let go; the slideshow counts lowered; the three device
// reservations given back.
void PhotosSlideshow__OnDestroy(uiPhotosSlideshow_s* self) {
  const uiXuiHandle image = self->photoImage;
  self->scrollyList = nullptr;
  char16_t* buffer = uiTextBuffer();
  buffer[0] = 0;
  uiXuiImageElementSetImagePath(image, buffer);
  ds::dsList2_s* photos = &self->photos;
  auto* const end = reinterpret_cast<uiPhoto_s*>(photos->top.get());
  for (auto* photo = reinterpret_cast<uiPhoto_s*>(photos->base.get()); photo < end; ++photo) {
    if (photo->isContent != 0) {
      LetGoFile(photo);
      photo->file.active = 0;
      photo->file.done = 0;
    }
    PhotosSlideshow__ReleaseImage(photo);
    PhotosSlideshow__ReleaseThumb(photo);
    const void* unit = photo->unit;
    if (unit != nullptr) {
      asset::assetManCloseUnitX(asset::meFindUnitByData(unit));
      photo->unit = nullptr;
    }
  }
  uint8_t* blocks = photos->base;
  if (blocks != nullptr && reinterpret_cast<uintptr_t>(blocks) != UINTPTR_MAX && ds::meKeepSpareList(photos) == 0) {
    gl::glMemFree(photos->base);
  }
  photos->base = nullptr;
  photos->top = nullptr;
  photos->max = nullptr;
  photos->listSize = 0;
  photos->blockSize = 0;
  photos->allocSize = 0;
  fs::fsGameEnumInst_s* enumeration = self->enumeration;
  if (enumeration != nullptr) {
    platform::HandleClose(enumeration->handle);
    void* items = enumeration->buffer;
    if (items != nullptr) {
      gl::glMemFree(items);
    }
    gl::glMemFree(enumeration);
    self->enumeration = nullptr;
  }
  const uint32_t saving = self->savingIndicator;
  if (static_cast<int32_t>(saving) != -1) {
    uiGameCloseSaving(saving);
    self->savingIndicator = 0xFFFFFFFFu;
  }
  PhotosSlideshow___MeClearDetails(self);
  photos::photoGalleryClose();  // native only
  g_released.clear();
  if (self->params.receivedCards != nullptr) {
    meVisionFreeCards();
    self->params.receivedCards = nullptr;
  }
  self->params.avatar = nullptr;
  const uint32_t scene = self->infoScene;
  if (static_cast<int32_t>(scene) != -1) {
    // The handle manager's node of the scene's id looked up inline (meGetNode); its object stopped.
    const uiXuiHandle object = uiXuiHandleManagerGetObj(self->scene.scene.system->handleManager, scene);
    if (object != 0) {
      uiXuiSceneInterruptTransitions(object);
      uiXuiScenePlayBackFromTransition(object);
    }
    self->infoScene = 0xFFFFFFFFu;
  }
  uiPhotoViewer_s* viewer = self->viewer;
  if (viewer != nullptr) {
    uiPhotoViewerClearUser(viewer);
    self->viewer = nullptr;
  }
  uiStorageRequestClear();
  const int32_t sub = support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene());
  if (sub == 0 || uiGameCanDoGetCurrentSet() == 1) {
    for (const uint32_t offset : {200u, 244u}) {
      int32_t& counter = uiGameCanDoCount(static_cast<uint32_t>(sub), offset);
      if (counter > 0) {
        --counter;
      }
    }
  }
  for (Ptr<uint32_t>& device : self->devices) {
    uint32_t* reservation = device;
    if (reservation != nullptr) {
      reservation[1] = 0;
      reservation[0] = 0;
      device = nullptr;
    }
  }
}
DETIP_NATIVE(sub_82624CD0, PhotosSlideshow__OnDestroy);

// PhotosSlideshow::GameMessageHandler(this, msg): the avatar made of the photo going away (160, 316) forgets it and
// frees the received vision cards. Ui actions: 80 goes back to the list (to the new photos first, state 5 from 23,
// while there are any; else state 3), 82 ends the slideshow (26) into the top garden's first cursor's tool 0, 201 ends
// it and closes the bag, 202 asks to delete (20), 203 uploads (6), 204 asks for a tag (7), 205 sends the pinata to the
// crate (16), or natively releases what the photo's picture holds. Then the scene's own handling.
void PhotosSlideshow__GameMessageHandler(uiPhotosSlideshow_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAvatarGone || id == kMsgAvatarRemoved) {
    avatar::avatarInst_s* avatar = self->params.avatar;
    if (avatar != nullptr && avatar == reinterpret_cast<const uiObjMsgAvatar_s*>(msg)->avatar.get()) {
      const void* cards = self->params.receivedCards;
      self->params.avatar = nullptr;
      if (cards != nullptr) {
        meVisionFreeCards();
        self->params.receivedCards = nullptr;
      }
    }
    XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
    return;
  }
  if (id != kMsgUiAction) {
    XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
    return;
  }
  auto* action = reinterpret_cast<uiObjMsgUiAction_s*>(msg);
  switch (action->action != nullptr ? *action->action : kNoAction) {
    case 80:
      if (self->newPhotos != 0) {
        const uint32_t current = self->current;
        self->state = static_cast<int32_t>(kBrowse);
        self->previous = static_cast<int32_t>(current);
        PhotosSlideshow___MeSetState(self, kShowNew);
      } else {
        PhotosSlideshow___MeSetState(self, kLoadPhotos);
      }
      break;
    case 82:
      CloseToCursor(self);
      break;
    case 201:
      PhotosSlideshow___MeSetState(self, kClosed);
      cursor::cursorToolBagCloseScene();
      break;
    case 202:
      PhotosSlideshow___MeSetState(self, kAskDelete);
      break;
    case 203:
      PhotosSlideshow___MeSetState(self, kUpload);
      break;
    case 204:
      PhotosSlideshow___MeSetState(self, kAskTag);
      break;
    case 205: {
      // Native only: what the photo's picture holds goes into the player's hand.
      const std::string_view content = uiPhotoContentName(CurrentPhoto(self));
      if (photos::photoReleaseIsPossible() && photos::photoGalleryHolds(content)) {
        photos::photoGalleryRelease(content);
        CloseToCursor(self);
      } else {
        PhotosSlideshow___MeSetState(self, kSendToCrate);
      }
      break;
    }
    default:
      XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
      return;
  }
  action->handled = 1;
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_82626348, PhotosSlideshow__GameMessageHandler);

// PhotosSlideshow::PhotosSlideshow(this): the scene of id 94, its fields cleared: windows of 7 thumbnails, 3 images and
// 9 pages, no current photo or pips, the list stepping every half second, the fade as long as its tunable; the three
// image slots and nine page slots emptied; the slideshow made the ui's storage request. Returns this.
uiPhotosSlideshow_s* PhotosSlideshow__PhotosSlideshow(uiPhotosSlideshow_s* self) {
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&self->scene, kSceneSlideshow);
  self->scene.scene.vtable = SlideshowVtable();
  self->scrollyList = nullptr;
  self->loadedCount = 0;
  self->photoTotal = 0;
  self->state = 0;
  self->enumeration = nullptr;
  self->photoImage = 0;
  self->thumbWindowCount = 7;
  self->unknown_892F0 = 0;
  self->unknown_892F4 = 0;
  self->current = 0;
  self->previous = -1;
  self->stepFrom = -1;
  self->thumbWindowFirst = 0;
  self->unknown_240 = 0;
  self->imageWindowCount = 3;
  self->imageWindowFirst = 0;
  self->unknown_24C = 0;
  self->pageWindowCount = 9;
  self->pageWindowFirst = 0;
  self->unknown_89300 = 0;
  self->unknown_D1424 = 0;
  self->unknown_D1428 = 0;
  self->savingIndicator = 0xFFFFFFFFu;
  self->pip = -1;
  self->viewer = nullptr;
  self->photoInfoGroup = 0;
  for (uiXuiHandle& icon : self->targetIcons) {
    icon = 0;
  }
  for (uiXuiHandle& value : self->targetValues) {
    value = 0;
  }
  self->gardenTypeIcon = 0;
  self->gardenValue = 0;
  self->nightDayIcon = 0;
  self->playerLevel = 0;
  self->playerIcon = 0;
  self->unknown_D1480 = 0;
  self->stepInterval = kStepHalf;
  self->unknown_D147C = 0;
  self->stepTimer = 0.0f;
  self->unknown_D2CEC = 0;
  self->sessionValue = 0;
  self->infoScene = 0xFFFFFFFFu;
  self->uploadIcon = 0;
  self->fadeTimer = 0.0f;
  self->fadingOut = 0;
  self->fadeLength = kFadeLength;
  self->noPhotosNotice = 0;
  self->quit = 0;
  self->removeIndex = -1;
  self->photosPending = 0;
  self->saving = 0;
  self->unknown_D2D24 = 0;
  for (uiPhotoImageSlot_s& image : self->images) {
    gl::glMemClear1(&image.header, 0, sizeof(image.header));
    gl::glMemClear1(image.pixels, 0, sizeof(image.pixels));
    image.size = 0;
    gl::glMemClear1(&image.texture, 0, sizeof(image.texture));
  }
  for (uiPhotoPageSlot_s& page : self->pages) {
    gl::glMemClear1(page.data, 0, sizeof(page.data));
    page.size = 0;
    gl::glMemClear1(&page.texture, 0, sizeof(page.texture));
  }
  self->pendingContent = nullptr;
  self->pendingTexture = nullptr;
  for (uint32_t& word : self->unknown_D1470) {
    word = 0;
  }
  uiStorageRequestSet(self, 0);
  return self;
}
DETIP_NATIVE(sub_82624208, PhotosSlideshow__PhotosSlideshow);

// PhotosSlideshow::OnInit(this, params): the params kept, the aids and step interval taken from the slideshow's
// resource, the elements found, the details cleared and the unlocked images listed, the new photos counted, the scene
// of id 95 opened beside it, the upload icon and the no photos notice hidden, the slideshow counts stepped up, the
// devices forgotten, and the slideshow set to enumerate its photos. Returns 1.
uint32_t PhotosSlideshow__OnInit(uiPhotosSlideshow_s* self, const uiPhotosSlideshowParams_s* params) {
  char16_t* buffer = uiTextBuffer();
  if (&self->params != params) {
    self->params = *params;
  }
  const auto* resource = static_cast<const uiPhotosSlideshowResource_s*>(XuiClass_Scene_Pinata__MeGetDefaultResource(&self->scene, static_cast<int32_t>(self->scene.scene.sceneId), "aid_misc_pinata_ui_params_cached_"));
  std::memcpy(self->defaultAid, resource->defaultAid, sizeof(self->defaultAid));
  std::memcpy(self->resourceAids, resource->aids, sizeof(self->resourceAids));
  std::memcpy(self->aidAskSpecies, resource->pipAids[0], sizeof(self->aidAskSpecies));
  std::memcpy(self->aidAskOther, resource->pipAids[1], sizeof(self->aidAskOther));
  std::memcpy(self->aidDone, resource->pipAids[2], sizeof(self->aidDone));
  std::memcpy(self->aidSent, resource->pipAids[3], sizeof(self->aidSent));
  self->stepInterval = resource->stepInterval;
  uiXuiElementGetChildById(self->scene.scene.handle, u"photo", &self->photoImage);
  uiXuiElementGetChildById(self->scene.scene.handle, u"photoInfoGroup", &self->photoInfoGroup);
  for (uint32_t target = 0; target < 3; ++target) {
    gl::glStringUnicodePrintf(buffer, kTextChars, u"targetIcon%i", target);
    uiXuiElementGetChildById(self->photoInfoGroup, buffer, &self->targetIcons[target]);
    gl::glStringUnicodePrintf(buffer, kTextChars, u"targetValue%i", target);
    uiXuiElementGetChildById(self->photoInfoGroup, buffer, &self->targetValues[target]);
  }
  uiXuiElementGetChildById(self->photoInfoGroup, u"gardenTypeIcon", &self->gardenTypeIcon);
  uiXuiElementGetChildById(self->photoInfoGroup, u"gardenValue", &self->gardenValue);
  uiXuiElementGetChildById(self->photoInfoGroup, u"nightDayIcon", &self->nightDayIcon);
  uiXuiElementGetChildById(self->photoInfoGroup, u"playerLevel", &self->playerLevel);
  uiXuiElementGetChildById(self->photoInfoGroup, u"player_icon", &self->playerIcon);
  PhotosSlideshow___MeClearDetails(self);
  support::supportPinataSaveGame_meBuildUnlockedImageList(&self->imageList);

  // The photos to show first: each tag not yet looked at, the slot when there is one, and with openNewest the misc
  // photos counted before the player's stat.
  self->newPhotos = 0;
  for (const int32_t tag : self->params.newTags) {
    if (tag != 1) {
      ++self->newPhotos;
    }
  }
  if (self->params.newSlot != -1) {
    ++self->newPhotos;
  }
  if (self->params.openNewest != 0) {
    self->newPhotos += self->imageList.miscCount;
  }

  // The scene of id 95 opened beside the slideshow, given the running session's word.
  const live::liveSessionInst_s* session = live::liveSessionsGetRunning();
  uint32_t sessionValue = 1;
  if (session != nullptr && live::liveSessionInstGetState(session) != 0) {
    sessionValue = live::liveSessionInstGetWord484(session);
  }
  // The scene's init block; its first word is left as the original's frame held it (natively null).
  uiXuiSceneCreateInit_s init;
  init.system = nullptr;
  init.data = nullptr;
  init.owner = nullptr;
  uiXuiHandle created = 0;
  uiXuiSystem_s* system = self->scene.scene.system;
  init.parent = 0xFFFFFFFFu;
  self->sessionValue = sessionValue;
  init.rendersToTexture = 1;
  init.user = static_cast<uint8_t>(uiSystemInstGetUserIndex());
  const uint32_t scene = XuiSystem_c__CreateScene(system, kSceneInfo, &created, &init, 0, 0);
  uiXuiSceneNavigateFirst(system->root, created, init.user);
  self->infoScene = scene;

  uiXuiElementGetChildById(self->scene.scene.handle, u"hideBarcode", &self->uploadIcon);
  XuiElementSetShow(self->uploadIcon, 0);
  uiXuiElementGetChildById(self->scene.scene.handle, u"noPhotos", &self->noPhotosNotice);
  XuiClass_Scene_Pinata__GetTextForElement(&self->scene, buffer, kTextChars, &self->noPhotosNotice, "noPhotosLabel");
  uiXuiTextElementSetText(self->noPhotosNotice, buffer);
  XuiElementSetShow(self->noPhotosNotice, 0);

  // The counts' set is 1 under an app scene of id 33 or 34, else 0 (not the current set); set 1 is only stepped when
  // the current set is 1.
  const uint32_t set = TopGardenIsTrapArea() ? 1u : 0u;
  if (set == 0 || uiGameCanDoGetCurrentSet() == 1) {
    uiGameCanDoCount(set, 200) += 1;
    uiGameCanDoCount(set, 244) += 1;
  }
  for (Ptr<uint32_t>& device : self->devices) {
    device = nullptr;
  }
  PhotosSlideshow___MeSetState(self, kEnumerate);
  return 1;
}
DETIP_NATIVE(sub_82624540, PhotosSlideshow__OnInit);

const uiXuiSceneFuncs_s* PhotosSlideshow_GetVtable() {
  return SlideshowVtable();
}

}  // namespace detip::native::ui
