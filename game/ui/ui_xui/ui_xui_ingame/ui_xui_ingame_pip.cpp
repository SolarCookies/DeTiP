// ui_xui_ingame_pip, native: the pip (Pip, scene 114: the in game messages of the pinata characters, a queue of text,
// choice, money, cutscene and movie items) and the scenes the link places beside it: the video options' TV texts, the
// speech bubble's class lookup, the photo slideshow's photo pages, images, windows, details and blur, the photo upload
// menu (PhotosUploadVisionCardMenu), the photo viewer (PhotosViewPhoto) and the vision card (PhotosVisioncard).

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_access.h"
#include "game/app/app.h"
#include "game/app/app_main_file_types.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cheats/cheats_ui.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_lifesweet/entity_avatar_pinata_lifesweet_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune_types.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/garden/garden_access.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/obj/obj.h"
#include "game/photos/photo_gallery.h"
#include "game/photos/photo_release.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/render/render_device.h"
#include "game/render/render_photo.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_world.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_pinata.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_audio_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_video.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_partymap_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip_pending.h"

namespace detip::native::ui {

namespace {

// ---------------------------------------------------------------------------------------------------------------------
// Shared
// ---------------------------------------------------------------------------------------------------------------------

constexpr uint32_t kTextChars = kUiTextBufferSize;
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The vision card's barcode texture: the offscreen rectangle's sides rounded up to 8 pixels, the texture's to 32, made
// D3DFMT_A8R8G8B8 as a texture.
constexpr int32_t kBarcodeAlign = 8;
constexpr int32_t kBarcodeTextureAlign = 32;
constexpr uint32_t kBarcodeFormat = 0x18280186u;
constexpr uint32_t kBarcodeType = 3;

// A side rounded up to a power of two alignment.
int32_t RoundUp(int32_t side, int32_t align) {
  const int32_t remainder = side & (align - 1);
  return remainder != 0 ? side + (align - remainder) : side;
}

constexpr uint32_t kMsgButton = 295;
constexpr uint32_t kNoButton = 220;   // the button id of a button message without its block
constexpr uint32_t kMsgCloseRequest = 660;

// The button pressed of a button message (295), 220 when the message has none.
uint32_t ButtonOf(const obj::objMsg_s* msg) {
  const auto* button = reinterpret_cast<const uiXuiButtonActionMsg_s*>(msg);
  return button->action != nullptr ? static_cast<uint32_t>(*button->action) : kNoButton;
}

// A message's handled word (+12; a button message's or a close request's answer).
void SetHandled(obj::objMsg_s* msg, uint32_t handled) {
  reinterpret_cast<uiXuiButtonActionMsg_s*>(msg)->handled = handled;
}

// strncpy_s(dst, size, src, size - 1): at most size - 1 characters, always ended.
void CopyString(char* dst, uint32_t size, const char* src) {
  const size_t length = strnlen(src, size - 1);
  std::memmove(dst, src, length);
  dst[length] = '\0';
}

// The shared text buffer emptied, the empty path an image element is given to drop its image.
const char16_t* EmptyPath() {
  char16_t* buffer = uiTextBuffer();
  buffer[0] = 0;
  return buffer;
}

// The just for fun flag of the player workspace (the guest's garden is played).
bool JustForFun() {
  return player::playerGetWorkspace()->justForFunFlag != 0;
}

// The element of a scene id of a scene's xui system, 0 for none.
uiXuiHandle SceneObject(const uiXuiScene_s* scene, uint32_t id) {
  return uiXuiHandleManagerGetObj(scene->system->handleManager, id);
}

// The element of a scene id of the ui's xui system, 0 for none.
uiXuiHandle UiSceneObject(uint32_t id) {
  return uiXuiHandleManagerGetObj(uiSystemInstGetXuiSystem()->handleManager, id);
}

// A scene element played back from its transition.
void PlayBack(uiXuiHandle scene) {
  uiXuiSceneInterruptTransitions(scene);
  uiXuiScenePlayBackFromTransition(scene);
}

// The id of the app scene unit holding `scene`, -1 when no unit does.
int32_t AppSceneUnitId(const app::appScene_s* scene) {
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.scene.get() == scene) {
      return unit.id;
    }
  }
  return -1;
}

// One of the current can do set's counters and its total raised (the first and the second set only).
void CountCanDo(uint32_t offset) {
  uiGameCanDoSets_s* sets = uiGameCanDoGetSets();
  const int32_t current = sets->currentSet;
  if (current != 0 && current != 1) {
    return;
  }
  uiGameCanDoSet_s& set = sets->sets[current];
  set.counts[offset / sizeof(int32_t)] += 1;
  set.holdCount += 1;
}

// A sound unit made cleared.
scene::sceneSfxUnit_s* NewSfxUnit() {
  auto* unit = static_cast<scene::sceneSfxUnit_s*>(gl::glMemAlloc(sizeof(scene::sceneSfxUnit_s)));
  scene::sceneSfxUnitInit(unit);
  return unit;
}

// The garden scene the pip pauses and resumes the sounds of: the top most garden scene when it is not the front end's
// and is the one drawn; null otherwise.
app::appScene_s* PausableGarden() {
  app::appScene_s* top = garden::gardenMainGetTopMostGardenScene();
  if (top == nullptr || gl::glStringCompare(top->sceneName, "aid_script_pinata_game_newfrontend_garden") == 0) {  // 0x82112088
    return nullptr;
  }
  return app::appSceneGetIsTheDrawnScene(top) != 0 ? top : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// The statics of this file's classes (looked up by name)
// ---------------------------------------------------------------------------------------------------------------------

uiXuiClassStatics_s g_speechBubbleClass;   // 0x83A56094, 0x83A56090
uiXuiClassStatics_s g_slideshowClass;      // 0x83D215A0, 0x83D2159C
uiXuiClassStatics_s g_photoScrollyClass;   // 0x83D215A8, 0x83D215A4
uiXuiClassStatics_s g_uploadClass;         // 0x83D215B0, 0x83D215AC
uiXuiClassStatics_s g_pipClass;            // 0x83D215D8, 0x83D215D4

// The open slideshow (0x83E9A1D8) and the word after it (0x83E9A1DC), the open photo viewer (0x83E9A1E0) and the
// open vision card (0x83E9A1E4).
uiPhotosSlideshow_s* g_openSlideshow = nullptr;
uint32_t g_discardTexture = 0;
uiPhotosViewPhoto_s* g_viewPhoto = nullptr;
uiPhotosVisioncard_s* g_visioncard = nullptr;

// The slideshow's detail units (the guest keeps them at +0xD1470 to +0xD1480, which uiPhotosSlideshow_s types as words)
// and the pinata made from a photo (+0xD2CEC, likewise). Natively they are kept here for the one open slideshow.
struct SlideshowUnits_s {
  const void* icons[3];
  const void* frame;
  const void* padlock;
  avatar::avatarInst_s* photoPinata;
};
SlideshowUnits_s g_slideshowUnits = {};

// The pip's speech bubble settings for its edit boxes (0x82BA1208: the text set per item, 9 lines unless an item asks
// otherwise) and the pip params (0x83D215C4, copied from "pipParams" when the classes register).
uiXuiSpeechBubbleInit_s g_editParams = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 9};
uiXuiSpeechBubbleParams_s g_pipParams = {};

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// VideoOptions' TV texts
// ---------------------------------------------------------------------------------------------------------------------

namespace {

// The TV type text given its localised name.
void SetTvText(uiVideoOptions_s* self, const char* name) {
  XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &self->chooserTv, name);
}

}  // namespace

// VideoOptions::SetTVText(this, type): the TV type text for type 0 to 4 (CRT, LCD, plasma, DLP, custom), nothing above.
void VideoOptions__SetTVText(uiVideoOptions_s* self, uint32_t type) {
  switch (type) {
    case 0:
      VideoOptions__SetTVTextCRT(self);
      break;
    case 1:
      VideoOptions__SetTVTextLCD(self);
      break;
    case 2:
      VideoOptions__SetTVTextPlasma(self);
      break;
    case 3:
      VideoOptions__SetTVTextDLP(self);
      break;
    case 4:
      VideoOptions__SetTVTextCustom(self);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82622258, VideoOptions__SetTVText);

// VideoOptions::SetTVTextCRT(this): "CRT".
void VideoOptions__SetTVTextCRT(uiVideoOptions_s* self) {
  SetTvText(self, "CRT");  // 0x82156B8C
}
DETIP_NATIVE(sub_8262228C, VideoOptions__SetTVTextCRT);

// VideoOptions::SetTVTextLCD(this): "LCD".
void VideoOptions__SetTVTextLCD(uiVideoOptions_s* self) {
  SetTvText(self, "LCD");  // 0x82156B90
}
DETIP_NATIVE(sub_8262229C, VideoOptions__SetTVTextLCD);

// VideoOptions::SetTVTextPlasma(this): "Plasma".
void VideoOptions__SetTVTextPlasma(uiVideoOptions_s* self) {
  SetTvText(self, "Plasma");  // 0x82156B94
}
DETIP_NATIVE(sub_826222AC, VideoOptions__SetTVTextPlasma);

// VideoOptions::SetTVTextDLP(this): "DLP".
void VideoOptions__SetTVTextDLP(uiVideoOptions_s* self) {
  SetTvText(self, "DLP");  // 0x82156B9C
}
DETIP_NATIVE(sub_826222BC, VideoOptions__SetTVTextDLP);

// VideoOptions::SetTVTextCustom(this): "Custom".
void VideoOptions__SetTVTextCustom(uiVideoOptions_s* self) {
  SetTvText(self, "Custom");  // 0x82156BA0
}
DETIP_NATIVE(sub_826222CC, VideoOptions__SetTVTextCustom);

// XuiClass_SpeechBubble::GetObjectFromHandle(handle): the speech bubble of a handle, the class looked up on the first
// call.
uiXuiSpeechBubble_s* XuiClass_SpeechBubble__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<uiXuiSpeechBubble_s*>(ObjectOfClass(handle, g_speechBubbleClass, u"XuiClass_SpeechBubble", u"XuiHtmlControl"));  // 0x82127FAC, 0x82128000
}
DETIP_NATIVE(sub_826222E0, XuiClass_SpeechBubble__GetObjectFromHandle);

// ---------------------------------------------------------------------------------------------------------------------
// PhotosSlideshow
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr float kBlurAmount = 0.3f;  // 0x8210AA10
constexpr uint32_t kPhotoHeaderBytes = sizeof(support::supportPinataPhotoThumbnailLayout_s);  // 2752

// The slideshow's states this file reads.
constexpr int32_t kStateLoadPhotos = 3;
constexpr int32_t kStateShowNew = 5;
constexpr int32_t kStateUpload = 6;
constexpr int32_t kStateWaitPending = 13;
constexpr int32_t kStateBrowse = 23;
constexpr int32_t kStateNoPhotos = 24;
constexpr uint32_t kStateClosed = 26;

// The abilities of the slideshow's buttons (the names of 203 to 205 are guessed from what enables them).
constexpr uint32_t kAbilityBack = 80;
constexpr uint32_t kAbilityClose = 82;
constexpr uint32_t kAbilityView = 201;
constexpr uint32_t kAbilityDelete = 202;
constexpr uint32_t kAbilityUpload = 203;
constexpr uint32_t kAbilityCrate = 204;
constexpr uint32_t kAbilityOnline = 205;
constexpr uint32_t kTabEntryButtons = 3;

constexpr int32_t kDigitalObjectsActive = 2;  // the digital objects' mode while signed in to Live

// The resource's aids after its default one (+0xD1488): the icon of a pinata not known yet, three frames, and the
// locked and unlocked padlocks.
constexpr uint32_t kAidUnknownIcon = 0;
constexpr uint32_t kAidFirstFrame = 1;
constexpr uint32_t kAidLocked = 4;
constexpr uint32_t kAidUnlocked = 5;
constexpr uint32_t kAidBytes = 8;

constexpr int32_t kNoTag = 1;
constexpr int32_t kTagCrate = 171;
constexpr int32_t kClassEgg = 12;
constexpr int32_t kClassBifTree = 6;
constexpr int32_t kMatureRipe = 4;    // a fruit's or vegetable's maturity once ripe
constexpr int32_t kSweetRotting = 2;  // a sweet's health while it rots
constexpr uint32_t kMsgPhotoPinata = 370;  // what a pinata of some classes hears once made from a photo
constexpr uint32_t kCrateSent = 64;        // the crate's property set while it is sent

constexpr ml::mlVec kSpawnPos = {};        // 0x820EB760
constexpr ml::mlRot_s kSpawnRot = {};      // 0x8211A2EC

// The photo at `index`.
uiPhoto_s* PhotoAt(uiPhotosSlideshow_s* self, uint32_t index) {
  return reinterpret_cast<uiPhoto_s*>(self->photos.base.get() + static_cast<uint32_t>(self->photos.blockSize) * index);
}

// The slideshow's words in a photo's file record after its open flags: the texture is being read (+340 of the photo,
// the record's +324) and the read is done (+344, the record's +328, also cleared as the bytes of its page).
int32_t FileWord(const support::supportPinataPhotoFile_s* file, uint32_t index) {
  int32_t value;
  std::memcpy(&value, &file->unknown_144[index * sizeof(int32_t)], sizeof(value));
  return value;
}

void SetFileWord(support::supportPinataPhotoFile_s* file, uint32_t index, int32_t value) {
  std::memcpy(&file->unknown_144[index * sizeof(int32_t)], &value, sizeof(value));
}

constexpr uint32_t kFileReading = 0;
constexpr uint32_t kFileRead = 1;

// The decoded photo a photo's read holds: its header, then its image's pixels and its page.
const support::supportPinataPhotoThumbnailLayout_s* DecodedPhoto(const uiPhoto_s* photo) {
  // Native only: a picture of the pictures folder is laid out the same by the gallery.
  if (photos::IsFolderPicture(uiPhotoContentName(photo))) {
    return reinterpret_cast<const support::supportPinataPhotoThumbnailLayout_s*>(photos::photoGalleryLoaded(uiPhotoContentName(photo)));
  }
  return static_cast<const support::supportPinataPhotoThumbnailLayout_s*>(photo->file.open->data.get());
}

// An asset's data a photo or the slideshow holds closed, and the field cleared.
void CloseData(Ptr<const void>& field) {
  const void* data = field;
  if (data == nullptr) {
    return;
  }
  asset::assetManCloseData(data);
  field = nullptr;
}

void CloseData(const void*& field) {
  if (field == nullptr) {
    return;
  }
  asset::assetManCloseData(field);
  field = nullptr;
}

// The image, thumbnail and asset of a photo let go.
void ReleasePhoto(uiPhoto_s* photo) {
  PhotosSlideshow__ReleaseImage(photo);
  PhotosSlideshow__ReleaseThumb(photo);
  CloseData(photo->unit);
}

// The view ability (or state 5's back) and close on, the abilities 202 to 205 off.
void SetViewAbilities(uiPhotosSlideshow_s* self, uint32_t ability) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, ability, 1);
  for (const uint32_t off : {kAbilityDelete, kAbilityUpload, kAbilityCrate, kAbilityOnline}) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, off, 0);
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityClose, 1);
}

// The vision card's photo emptied and the card drawn again.
void BlankVisioncard() {
  uiXuiImageElementSetImagePath(g_visioncard->photo, EmptyPath());
  uiSceneRenderToTexture(&g_visioncard->scene.scene);
}

// One of the resource's aids.
const uint8_t* ResourceAid(const uiPhotosSlideshow_s* self, uint32_t index) {
  return reinterpret_cast<const uint8_t*>(self->resourceAids) + index * kAidBytes;
}

// Whether the garden player knows a pinata: a pest always; else one he has had (player stats 3 and 4 of the tag, the
// first asked of both players while the guest's garden is played).
bool PinataKnown(int32_t tag) {
  if (support::supportPinataTagIsPest(tag) != 0) {
    return true;
  }
  const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  uint32_t seen = support::supportPinataMsg_Send_QueryAutoPlayerStat(3, tag, players->localPlayer);
  if (players->justForFunFlag != 0) {
    seen += support::supportPinataMsg_Send_QueryAutoPlayerStat(3, tag, players->tutorialPlayer);
  }
  seen += support::supportPinataMsg_Send_QueryAutoPlayerStat(4, tag, player::playerInstGetCurrentPlayer());
  return seen != 0;
}

// The hex stamp of a content photo's file name (sscanf_s of "_%8x_%d_%d", 0x8213F1A0, from the photo's +286; only the
// stamp is used): 0 when the name does not start with one.
uint32_t PhotoStamp(const uiPhoto_s* photo) {
  constexpr uint32_t kStampOffset = 270;
  constexpr uint32_t kStampDigits = 8;
  const char* text = reinterpret_cast<const char*>(&photo->file) + kStampOffset;
  if (text[0] != '_') {
    return 0;
  }
  uint32_t stamp = 0;
  for (uint32_t i = 1; i <= kStampDigits; ++i) {
    const char c = text[i];
    uint32_t digit;
    if (c >= '0' && c <= '9') {
      digit = static_cast<uint32_t>(c - '0');
    } else if (c >= 'a' && c <= 'f') {
      digit = static_cast<uint32_t>(c - 'a' + 10);
    } else if (c >= 'A' && c <= 'F') {
      digit = static_cast<uint32_t>(c - 'A' + 10);
    } else {
      break;
    }
    stamp = stamp * 16 + digit;
  }
  return stamp;
}

// Whether the photos may go to Live now: signed in on the default user, the digital objects active, and the top
// garden not a sub garden.
bool CanUseLive() {
  return live::liveUserGroupIsDefaultUserSignedInLive() != 0 && *app::appMainDigitalObjectsGetState() == kDigitalObjectsActive && support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) == 0;
}

}  // namespace

// PhotosSlideshow::_MeFreePhotoPage(this, photo) (name proposed): the photo's decoded page cleared and freed.
void PhotosSlideshow___MeFreePhotoPage(uiPhotosSlideshow_s* self, uiPhoto_s* photo) {
  gl::glMemClear1(self->pages[photo->pageSlot].data, 0, kPhotoPageBytes);
  self->pages[photo->pageSlot].size = 0;
  photo->pageSlot = -1;
  photo->file.done = 0;
  SetFileWord(&photo->file, kFileRead, 0);
}
DETIP_NATIVE(sub_82628000, PhotosSlideshow___MeFreePhotoPage);

// PhotosSlideshow::_MeLoadPhotoImage(this, photo) (name proposed): the photo's decoded image (its header and pixels)
// copied into the next image slot, which wraps around once all are used.
void PhotosSlideshow___MeLoadPhotoImage(uiPhotosSlideshow_s* self, uiPhoto_s* photo) {
  const support::supportPinataPhotoThumbnailLayout_s* image = DecodedPhoto(photo);
  uiPhotoImageSlot_s* slot = &self->images[self->unknown_892F0];
  if (&slot->header != image) {
    std::memcpy(&slot->header, image, kPhotoHeaderBytes);
  }
  slot->size = image->sizeA;
  const uint32_t bytes = image->sizeA;
  uint8_t* destination = self->images[self->unknown_892F0].pixels;
  const uint8_t* pixels = reinterpret_cast<const uint8_t*>(image) + kPhotoHeaderBytes;
  if (bytes != 0 && destination != pixels) {
    std::memcpy(destination, pixels, bytes);
  }
  photo->imageSlot = static_cast<int32_t>(self->unknown_892F0);
  if (self->unknown_892F4 == 0) {
    const int32_t next = static_cast<int32_t>(self->unknown_892F0) + 1;
    self->unknown_892F0 = static_cast<uint32_t>(next);
    if (next == self->imageWindowCount) {
      self->unknown_892F0 = 0;
      self->unknown_892F4 = 1;
    }
  }
}
DETIP_NATIVE(sub_82628078, PhotosSlideshow___MeLoadPhotoImage);

// PhotosSlideshow::_MeFreePhotoImage(this, photo) (name proposed): the header of the image slot to fill next cleared,
// the pixels of the photo's slot cleared, its size cleared and the photo left without a slot.
void PhotosSlideshow___MeFreePhotoImage(uiPhotosSlideshow_s* self, uiPhoto_s* photo) {
  gl::glMemClear1(&self->images[self->unknown_892F0].header, 0, kPhotoHeaderBytes);
  gl::glMemClear1(self->images[photo->imageSlot].pixels, 0, kPhotoImageBytes);
  self->images[photo->imageSlot].size = 0;
  photo->imageSlot = -1;
}
DETIP_NATIVE(sub_82628188, PhotosSlideshow___MeFreePhotoImage);

// PhotosSlideshow::_MeStep(this, forward) (name proposed): the scrolly list's selection becomes the current photo; when
// the step goes past the photos loaded, the page and the image of the photos left behind are let go; then the list is
// not held and the slideshow goes to state 3.
void PhotosSlideshow___MeStep(uiPhotosSlideshow_s* self, uint32_t forward) {
  self->previous = static_cast<int32_t>(self->current);
  self->current = self->scrollyList->selection;
  int32_t from;
  int32_t freePage;
  int32_t freeImage;
  if (forward != 0) {
    from = self->thumbWindowFirst;
    freePage = self->pageWindowFirst;
    freeImage = self->imageWindowFirst;
  } else {
    from = static_cast<int32_t>(self->unknown_240);
    freePage = static_cast<int32_t>(self->unknown_89300);
    freeImage = static_cast<int32_t>(self->unknown_24C);
  }
  self->stepFrom = from;
  int32_t previous = self->previous;
  const int32_t loaded = self->loadedCount;
  const int32_t current = static_cast<int32_t>(self->current);
  bool release;
  if (previous < loaded && current < loaded) {
    release = true;
  } else if (!(previous < loaded) && !(current < loaded)) {
    release = false;
  } else {
    if (forward != 0) {
      previous = current;
    }
    release = previous != 0;
  }
  if (release) {
    if (loaded > self->pageWindowCount) {
      uiPhoto_s* photo = PhotoAt(self, static_cast<uint32_t>(freePage));
      self->unknown_D1424 = static_cast<uint32_t>(photo->pageSlot);
      PhotosSlideshow___MeFreePhotoPage(self, photo);
    }
    if (self->loadedCount > self->imageWindowCount) {
      uiPhoto_s* photo = PhotoAt(self, static_cast<uint32_t>(freeImage));
      self->unknown_892F0 = static_cast<uint32_t>(photo->imageSlot);
      PhotosSlideshow___MeFreePhotoImage(self, photo);
    }
  }
  self->scrollyList->holding = 0;
  PhotosSlideshow___MeSetState(self, kStateLoadPhotos);
}
DETIP_NATIVE(sub_82628218, PhotosSlideshow___MeStep);

// PhotosSlideshow::_MeShowPhoto(this) (name proposed): with a previous photo and nothing saving, the photo and the
// vision card's photo emptied, the card drawn, and the previous photo's image let go.
void PhotosSlideshow___MeShowPhoto(uiPhotosSlideshow_s* self) {
  if (self->previous < 0 || self->saving != 0) {
    return;
  }
  uiXuiImageElementSetImagePath(self->photoImage, EmptyPath());
  BlankVisioncard();
  PhotosSlideshow__ReleaseImage(PhotoAt(self, static_cast<uint32_t>(self->previous)));
}
DETIP_NATIVE(sub_82628360, PhotosSlideshow___MeShowPhoto);

// PhotosSlideshow::GoToPhoto(list, index) (name proposed; the scrolly list's navigate callback): the open slideshow
// steps to a photo (forward unless it is the one before, wrapping at the ends), unless it is already there or the
// slideshow is in state 5.
void PhotosSlideshow__GoToPhoto(uiXuiScrollyList_s* list, uint32_t index) {
  uiPhotosSlideshow_s* self = g_openSlideshow;
  const int32_t target = static_cast<int32_t>(index);
  const int32_t current = static_cast<int32_t>(self->current);
  if (target == current || self->state == kStateShowNew) {
    return;
  }
  const int32_t last = static_cast<int32_t>(self->photos.listSize) - 1;
  uint32_t forward;
  if (current == 0 && target == last) {
    forward = 0;
  } else if (current == last && target == 0) {
    forward = 1;
  } else {
    forward = target > current ? 1u : 0u;
  }
  PhotosSlideshow___MeStep(self, forward);
}
DETIP_NATIVE(sub_82628AB0, PhotosSlideshow__GoToPhoto);

// PhotosSlideshow::SetRenderedTexture(pending, target) (name proposed; the photo read's done callback, the read's
// texture first): while the slideshow lets textures go, the texture is released; else it becomes the slideshow's
// pending texture and the photo's read is marked done.
void PhotosSlideshow__SetRenderedTexture(render::renderBuffer_s* pending, render::renderBuffer_s* target) {
  if (g_discardTexture != 0) {
    render::renderBufferRelease(pending);
    return;
  }
  uiPhotosSlideshow_s* self = g_openSlideshow;
  SetFileWord(self->pendingContent, kFileRead, 1);
  *self->pendingTexture = pending;
}
DETIP_NATIVE(sub_82628B20, PhotosSlideshow__SetRenderedTexture);

// PhotosSlideshow::ClearSelection(context) (name proposed; the slideshow's pips' closed callback, the scene id in the
// context): the slideshow of a valid handle forgets its pip.
void PhotosSlideshow__ClearSelection(void* context) {
  const uiXuiHandle object = UiSceneObject(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context)));
  if (uiXuiHandleIsValid(object) == 0) {
    return;
  }
  auto* slideshow = static_cast<uiPhotosSlideshow_s*>(ObjectOfClass(object, g_slideshowClass, u"PhotosSlideshow", u"XuiScene"));  // 0x82157078
  slideshow->pip = -1;
}
DETIP_NATIVE(sub_82628B68, PhotosSlideshow__ClearSelection);

// PhotosSlideshow::SetVisible(object, visible) (name proposed; the upload's done callback): the scene hidden (its table's
// +120) when the word is set, shown (+116) otherwise.
void PhotosSlideshow__SetVisible(void* object, uint32_t visible) {
  auto* scene = static_cast<uiXuiScene_s*>(object);
  if (visible != 0) {
    scene->vtable->hide(scene);
  } else {
    scene->vtable->show(scene);
  }
}
DETIP_NATIVE(sub_82628C10, PhotosSlideshow__SetVisible);

// PhotosSlideshow::SetPhotosPending(a, slideshow) (name proposed; the file unit's done callback): the slideshow has
// photos to take in.
void PhotosSlideshow__SetPhotosPending(uint32_t a, void* slideshow) {
  static_cast<uiPhotosSlideshow_s*>(slideshow)->photosPending = 1;
}
DETIP_NATIVE(sub_82628C38, PhotosSlideshow__SetPhotosPending);

// PhotosSlideshow::_MeSetScreenBlurred(this, on): the screen blurred (a new 0.3 blur of the scene held until told, once)
// or no longer (the blur's hold let go and the blur forgotten). The blur is kept in the slideshow's +0xD143C (the party
// map's viewer field).
void PhotosSlideshow__MeSetScreenBlurred(uiPhotosSlideshow_s* self, uint32_t on) {
  if (on != 0) {
    if (self->viewer != nullptr) {
      return;
    }
    auto* effect = static_cast<fx::effectScreenBlur*>(Allocate(sizeof(fx::effectScreenBlur)));
    if (effect != nullptr) {
      effect = fx::effectScreenBlur__effectScreenBlur(effect, self->scene.scene.system->scene, kBlurAmount, kBlurAmount, 0, 1, 1.0f);
    }
    self->viewer = reinterpret_cast<uiPhotoViewer_s*>(effect);
    return;
  }
  uiPhotoViewer_s* effect = self->viewer;
  if (effect != nullptr) {
    uiPhotoViewerClearUser(effect);
    self->viewer = nullptr;
  }
}
DETIP_NATIVE(sub_82628C50, PhotosSlideshow__MeSetScreenBlurred);

// The blur's hold let go (+76 of the screen blur the slideshow keeps as its viewer). Native only.
void uiPhotoViewerClearUser(uiPhotoViewer_s* viewer) {
  reinterpret_cast<fx::effectScreenBlur*>(viewer)->holdForever = 0;
}

// PhotosSlideshow::Photo::ReleaseImage(photo) (name proposed): the photo's image let go: its texture read and db
// texture, or its asset.
void PhotosSlideshow__ReleaseImage(uiPhoto_s* photo) {
  if (photo->isContent != 0) {
    render::renderBuffer_s* resource = photo->imageResource;
    if (resource != nullptr) {
      render::renderBufferRelease(resource);
      photo->imageResource = nullptr;
    }
    const void* texture = photo->image;
    if (texture != nullptr) {
      db::dbTextureReleaseDbTexture(const_cast<db::dbTexture_s*>(static_cast<const db::dbTexture_s*>(texture)));
      photo->image = nullptr;
    }
    return;
  }
  CloseData(photo->image);
}
DETIP_NATIVE(sub_826296B8, PhotosSlideshow__ReleaseImage);

// PhotosSlideshow::Photo::ReleaseThumb(photo) (name proposed): the photo's thumbnail let go: its texture read and db
// texture, or its asset.
void PhotosSlideshow__ReleaseThumb(uiPhoto_s* photo) {
  if (photo->isContent != 0) {
    render::renderBuffer_s* resource = photo->thumbResource;
    if (resource != nullptr) {
      render::renderBufferRelease(resource);
      photo->thumbResource = nullptr;
    }
    const void* texture = photo->thumb;
    if (texture != nullptr) {
      db::dbTextureReleaseDbTexture(const_cast<db::dbTexture_s*>(static_cast<const db::dbTexture_s*>(texture)));
      photo->thumb = nullptr;
    }
    return;
  }
  CloseData(photo->thumb);
}
DETIP_NATIVE(sub_82629740, PhotosSlideshow__ReleaseThumb);

// PhotosSlideshow::_MeComparePhotos(a, b): the qsort order of two photos: content photos after the others; two others
// by their page slot; two content photos by the hex stamp of their file names ("_%8x_%d_%d" from the name's seventh
// character), equal for the same stamp, else 1 when b's is the later one and -1 when it is not.
int32_t PhotosSlideshow___MeComparePhotos(const void* a, const void* b) {
  const auto* first = static_cast<const uiPhoto_s*>(a);
  const auto* second = static_cast<const uiPhoto_s*>(b);
  // Native only: the pictures folder's own come after the album's, by name.
  const bool firstOfFolder = first->isContent != 0 && photos::IsFolderPicture(uiPhotoContentName(first));
  const bool secondOfFolder = second->isContent != 0 && photos::IsFolderPicture(uiPhotoContentName(second));
  if (first->isContent != 0 && second->isContent != 0 && (firstOfFolder || secondOfFolder)) {
    return firstOfFolder != secondOfFolder ? (firstOfFolder ? 1 : -1) : uiPhotoContentName(first).compare(uiPhotoContentName(second));
  }
  if (second->isContent != 0) {
    if (first->isContent == 0) {
      return 1;
    }
  } else {
    if (first->isContent != 0) {
      return -1;
    }
    if (first->pageSlot < second->pageSlot) {
      return -1;
    }
    if (first->pageSlot > second->pageSlot) {
      return 1;
    }
    return 0;
  }
  const uint32_t firstStamp = PhotoStamp(first);
  const uint32_t secondStamp = PhotoStamp(second);
  if (secondStamp > firstStamp) {
    return 1;
  }
  return secondStamp == firstStamp ? 0 : -1;
}
DETIP_NATIVE(sub_826295B8, PhotosSlideshow___MeComparePhotos);

// uiXuiIngamePhotosSlideshowRegisterClasses(): the slideshow and its photo list registered over XuiScene.
void uiXuiIngamePhotosSlideshowRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"PhotosSlideshow", u"XuiScene", PhotosSlideshow__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_slideshowClass},     // 0x82157078
      {u"PhotoScrollyList", u"XuiScene", PhotoScrollyList__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_photoScrollyClass},  // 0x82157054
  };
  RegisterClasses(classes);
}
DETIP_NATIVE(sub_826297C8, uiXuiIngamePhotosSlideshowRegisterClasses);

// PhotosSlideshow::_MeGetWindow(this, wanted, count, first, last) (name proposed): the window of up to `wanted` loaded
// photos around the current one: how many, and the first and the last photo, wrapping at the ends. Under 3 photos the
// window is them all from photo 0. A window reaching past either end grows by the slideshow's photo total (+528).
void PhotosSlideshow___MeGetWindow(uiPhotosSlideshow_s* self, int32_t wanted, int32_t* count, int32_t* first, uint32_t* last) {
  const int32_t loaded = self->loadedCount;
  const int32_t photos = self->photos.listSize;
  int32_t size = wanted;
  size = std::min(size, loaded);
  if (size < 3) {
    *count = size;
    *first = 0;
    *last = size != 0 ? static_cast<uint32_t>(size - 1) : 0u;
    return;
  }
  int32_t back;
  int32_t forward;
  if (size % 2 != 0) {
    back = (size - 1) / 2;
    forward = back;
  } else {
    back = size / 2 - 1;
    forward = back + 1;
  }
  int32_t current = static_cast<int32_t>(self->current);
  if (!(current < loaded)) {
    current = 0;
  }
  if (current < back) {
    back += static_cast<int32_t>(self->photoTotal);
  }
  int32_t start = current - back;
  if (start < 0) {
    start += photos;
  }
  if (!(current < loaded - forward)) {
    forward += static_cast<int32_t>(self->photoTotal);
  }
  int32_t end = current + forward;
  if (end > photos - 1) {
    end -= photos;
  }
  *count = size;
  *first = start;
  *last = static_cast<uint32_t>(end);
}
DETIP_NATIVE(sub_82627DA8, PhotosSlideshow___MeGetWindow);

// PhotosSlideshow::_MeSetupWindows(this) (name proposed): the current photo taken from the scrolly list, the up to 7
// shown photos and the first and last of them, then the windows of the 3 decoded images and the 9 decoded pages; a
// fill position at the end of its window counts as having wrapped.
void PhotosSlideshow___MeSetupWindows(uiPhotosSlideshow_s* self) {
  const int32_t photos = self->photos.listSize;
  self->current = self->scrollyList->selection;
  self->thumbWindowCount = std::min(7, photos);
  int32_t back;
  int32_t forward;
  if (self->thumbWindowCount % 2 != 0) {
    back = (self->thumbWindowCount - 1) / 2;
    forward = back;
  } else {
    back = self->thumbWindowCount / 2 - 1;
    forward = back + 1;
  }
  const int32_t current = static_cast<int32_t>(self->current);
  int32_t first = current - back;
  self->thumbWindowFirst = first;
  if (first < 0) {
    first += photos;
    self->thumbWindowFirst = first;
  }
  int32_t last = current + forward;
  self->unknown_240 = static_cast<uint32_t>(last);
  if (last > photos - 1) {
    last -= photos;
    self->unknown_240 = static_cast<uint32_t>(last);
  }
  PhotosSlideshow___MeGetWindow(self, 3, &self->imageWindowCount, &self->imageWindowFirst, &self->unknown_24C);
  PhotosSlideshow___MeGetWindow(self, 9, &self->pageWindowCount, &self->pageWindowFirst, &self->unknown_89300);
  if (self->unknown_892F4 == 0 && static_cast<int32_t>(self->unknown_892F0) == self->imageWindowCount) {
    self->unknown_892F0 = 0;
    self->unknown_892F4 = 1;
  }
  if (self->unknown_D1428 == 0 && static_cast<int32_t>(self->unknown_D1424) == self->pageWindowCount) {
    self->unknown_D1424 = 0;
    self->unknown_D1428 = 1;
  }
}
DETIP_NATIVE(sub_82627C48, PhotosSlideshow___MeSetupWindows);

// PhotosSlideshow::_MeLoadPhotoPage(this, photo) (name proposed): the photo's decoded page copied into the page slot to
// fill next (after a page was freed and that slot is taken, the first free slot), the slot noted in the photo, and the
// fill position stepped on until it wraps once.
void PhotosSlideshow___MeLoadPhotoPage(uiPhotosSlideshow_s* self, uiPhoto_s* photo) {
  if (self->pages[self->unknown_D1424].size != 0) {
    for (int32_t slot = 0; slot < self->pageWindowCount; ++slot) {
      if (self->unknown_D2D24 == 0) {
        break;
      }
      if (self->pages[slot].size == 0) {
        self->unknown_D1424 = static_cast<uint32_t>(slot);
        self->unknown_D2D24 = 0;
      }
    }
  }
  const support::supportPinataPhotoThumbnailLayout_s* image = DecodedPhoto(photo);
  const uint8_t* page = reinterpret_cast<const uint8_t*>(image) + image->sizeA + kPhotoHeaderBytes;
  uiPhotoPageSlot_s* slot = &self->pages[self->unknown_D1424];
  slot->size = image->sizeB;
  const uint32_t bytes = image->sizeB;
  if (bytes != 0 && slot->data != page) {
    std::memcpy(slot->data, page, bytes);
  }
  photo->pageSlot = static_cast<int32_t>(self->unknown_D1424);
  if (self->unknown_D1428 == 0) {
    const int32_t next = static_cast<int32_t>(self->unknown_D1424) + 1;
    self->unknown_D1424 = static_cast<uint32_t>(next);
    if (next == self->pageWindowCount) {
      self->unknown_D1424 = 0;
      self->unknown_D1428 = 1;
    }
  }
}
DETIP_NATIVE(sub_82627EA0, PhotosSlideshow___MeLoadPhotoPage);

// PhotosSlideshow::_MeUpdateAbilities(this) (name proposed): the buttons the slideshow offers by its state: state 5
// back and close, 24 view and close, 23 (a photo shown) view and close with delete, and for a content photo upload
// (Live usable, not an online photo in the guest's garden), crate and online as the photo allows; any other state none.
void PhotosSlideshow___MeUpdateAbilities(uiPhotosSlideshow_s* self) {
  const int32_t state = self->state;
  if (state == kStateShowNew) {
    SetViewAbilities(self, kAbilityBack);
    return;
  }
  if (state == kStateNoPhotos) {
    SetViewAbilities(self, kAbilityView);
    return;
  }
  if (state != kStateBrowse) {
    for (const uint32_t off : {kAbilityView, kAbilityDelete, kAbilityUpload, kAbilityCrate, kAbilityOnline, kAbilityClose}) {
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, off, 0);
    }
    return;
  }
  const uiPhoto_s* photo = PhotoAt(self, self->current);
  uint32_t upload = 0;
  uint32_t crate = 0;
  uint32_t online = 0;
  uint32_t remove = 0;
  if (photo->isContent != 0) {
    const support::supportPinataPhotoThumbnailLayout_s& image = self->images[photo->imageSlot].header;
    const bool ofFolder = photos::IsFolderPicture(uiPhotoContentName(photo));  // native only
    if (CanUseLive() && !ofFolder) {
      upload = 1;
      if (JustForFun() && image.pictureSet != 0) {
        upload = 0;
      }
    }
    crate = PhotosSlideshow___MeCanSendToCrate(self);
    const bool hasPicture = photos::photoGalleryHasPicture(uiPhotoContentName(photo));  // native only: then only what the picture holds is released
    online = (self->sessionValue != 0 && !JustForFun() && image.pictureSet != 0 && !hasPicture) ? 1u : 0u;
    // Native only: what the photo's picture holds can be released too, once there is nothing to capture (one button does both).
    if (crate == 0 && !JustForFun() && photos::photoReleaseIsPossible() && photos::photoGalleryHolds(uiPhotoContentName(photo))) {
      online = 1;
    }
    auto* tabScene = reinterpret_cast<garden::gardenTabScene_s*>(&self->scene);
    if (crate != 0) {
      garden::meSetTabEntryValue(tabScene, kTabEntryButtons, kAbilityCrate);
    }
    if (online != 0) {
      garden::meSetTabEntryValue(tabScene, kTabEntryButtons, kAbilityOnline);
    }
    remove = (JustForFun() && image.pictureSet != 0) ? 0u : 1u;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityUpload, upload);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityCrate, crate);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityOnline, online);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityDelete, remove);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityView, 1);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityClose, 1);
}
DETIP_NATIVE(sub_826283F0, PhotosSlideshow___MeUpdateAbilities);

// PhotosSlideshow::_MeClearDetails(this) (name proposed): the three pinata icons and counts, the frame and its number
// and the padlock and its number emptied, the player icon hidden, and the units the icons, the frame and the padlock
// hold closed.
void PhotosSlideshow___MeClearDetails(uiPhotosSlideshow_s* self) {
  for (uint32_t i = 0; i < 3; ++i) {
    uiXuiImageElementSetImagePath(self->targetIcons[i], EmptyPath());
    XuiTextElementSetText(&self->targetValues[i], u"");  // 0x82119F44
  }
  uiXuiImageElementSetImagePath(self->gardenTypeIcon, EmptyPath());
  XuiTextElementSetText(&self->gardenValue, u"");
  uiXuiImageElementSetImagePath(self->nightDayIcon, EmptyPath());
  XuiTextElementSetText(&self->playerLevel, u"");
  XuiElementSetShow(self->playerIcon, 0);
  for (const void*& icon : g_slideshowUnits.icons) {
    CloseData(icon);
  }
  CloseData(g_slideshowUnits.frame);
  CloseData(g_slideshowUnits.padlock);
}
DETIP_NATIVE(sub_82628970, PhotosSlideshow___MeClearDetails);

// PhotosSlideshow::_MeOnDevicesChanged(this) (name proposed): content photos on a device gone lose their file unit and
// read; then by the state: 3 with a texture being read lets the texture go when it comes (and forgets where it goes),
// 6 ends the photo upload, 13 takes the done callback off the current photo's file unit; and the slideshow goes to
// state 26.
void PhotosSlideshow___MeOnDevicesChanged(uiPhotosSlideshow_s* self) {
  for (uint8_t* block = self->photos.base; block < self->photos.top.get(); block += sizeof(uiPhoto_s)) {
    auto* photo = reinterpret_cast<uiPhoto_s*>(block);
    if (photo->isContent != 0 && fs::fsGameDeviceIsValidDeviceId(&photo->file.deviceId) == 0) {
      photo->file.unit = nullptr;
      photo->file.open = nullptr;
    }
  }
  const int32_t state = self->state;
  if (state == kStateLoadPhotos) {
    support::supportPinataPhotoFile_s* content = self->pendingContent;
    if (content != nullptr && FileWord(content, kFileReading) != 0) {
      g_discardTexture = 1;
      *self->pendingTexture = nullptr;
    }
  } else if (state == kStateUpload) {
    support::supportPinataPhoto_meEndUpload();
  } else if (state == kStateWaitPending) {
    app::appMainFileUnit_s* unit = PhotoAt(self, self->current)->file.unit;
    if (unit != nullptr) {
      app::appMainFileUnitSetDoneCallback(unit, nullptr, nullptr);
    }
  }
  PhotosSlideshow___MeSetState(self, kStateClosed);
}
DETIP_NATIVE(sub_82629298, PhotosSlideshow___MeOnDevicesChanged);

// PhotosSlideshow::_MeDeleteCurrentPhoto(this) (name proposed): the scrolly list emptied, the photo and the vision
// card's photo emptied and the card drawn; the current photo let go with its image and page slots (which are filled
// next), taken off the photos, and the list filled again, now saving.
void PhotosSlideshow___MeDeleteCurrentPhoto(uiPhotosSlideshow_s* self) {
  XuiClassPinataScrollyList__ClearItems(self->scrollyList);
  uiXuiImageElementSetImagePath(self->photoImage, EmptyPath());
  BlankVisioncard();
  uiPhoto_s* photo = PhotoAt(self, self->current);
  ReleasePhoto(photo);
  self->unknown_892F0 = static_cast<uint32_t>(photo->imageSlot);
  self->unknown_D1424 = static_cast<uint32_t>(photo->pageSlot);
  PhotosSlideshow___MeFreePhotoImage(self, photo);
  PhotosSlideshow___MeFreePhotoPage(self, photo);
  ds::dsList2RemoveBlock(&self->photos, photo);
  self->loadedCount -= 1;
  self->saving = 1;
  PhotosSlideshow___MeFillScrollyList(self, 1);
}
DETIP_NATIVE(sub_826293B0, PhotosSlideshow___MeDeleteCurrentPhoto);

// PhotosSlideshow::_MeRemovePhoto(this) (name proposed): the scrolly list emptied, the photo that failed to load let go
// (its page freed, the next page then looking for a free slot), taken off the photos with the positions past it moved
// down, and the list filled again as it shows.
void PhotosSlideshow___MeRemovePhoto(uiPhotosSlideshow_s* self) {
  XuiClassPinataScrollyList__ClearItems(self->scrollyList);
  const int32_t index = self->removeIndex;
  uiPhoto_s* photo = PhotoAt(self, static_cast<uint32_t>(index));
  ReleasePhoto(photo);
  if (photo->pageSlot != -1) {
    PhotosSlideshow___MeFreePhotoPage(self, photo);
    self->unknown_D2D24 = 1;
  }
  ds::dsList2RemoveBlock(&self->photos, photo);
  self->loadedCount -= 1;
  if (self->stepFrom > index) {
    self->stepFrom -= 1;
  }
  if (static_cast<int32_t>(self->current) > index) {
    self->current -= 1;
  }
  uiXuiScrollyList_s* list = self->scrollyList;
  self->removeIndex = -1;
  PhotosSlideshow___MeFillScrollyList(self, static_cast<uint32_t>(uiXuiElementIsShown(list->base.scene.handle)));
}
DETIP_NATIVE(sub_826294C0, PhotosSlideshow___MeRemovePhoto);

// PhotosSlideshow::_MeSetDetails(this): the details cleared, then for a content photo each pinata it shows (up to three,
// none for tag 1, the last first) gets its icon (the unknown one for a pinata the player has not had) and its count
// (none for a classified tag), then the frame with the photo's level and the padlock with its score; the content
// details shown for content photos only.
void PhotosSlideshow___MeSetDetails(uiPhotosSlideshow_s* self) {
  PhotosSlideshow___MeClearDetails(self);
  const uiPhoto_s* photo = PhotoAt(self, self->current);
  char16_t* text = uiTextBuffer();
  const bool hasDetails = photo->isContent != 0 && !photos::IsFolderPicture(uiPhotoContentName(photo));  // native only: a folder picture has none
  if (hasDetails) {
    const support::supportPinataPhotoThumbnailLayout_s& image = self->images[photo->imageSlot].header;
    uint8_t aid[kAidBytes];
    uint32_t icon = 0;
    for (int32_t slot = 2; slot >= 0; --slot) {
      const int32_t tag = static_cast<int32_t>(image.statsA[slot]);
      const uint32_t count = image.statsB[slot];
      if (tag == kNoTag) {
        continue;
      }
      bool showCount;
      if (support::supportPinataTagClassify(tag) != 0) {
        showCount = false;
        uiGameGetImageFromTag(tag, aid);
      } else {
        const bool known = PinataKnown(tag);
        showCount = count != 0;
        if (known) {
          uiGameGetImageFromTag(tag, aid);
        } else if (aid != ResourceAid(self, kAidUnknownIcon)) {
          std::memcpy(aid, ResourceAid(self, kAidUnknownIcon), kAidBytes);
        }
      }
      if (showCount) {
        gl::glStringUnicodePrintf(text, kTextChars, u"%d", count);  // 0x82119BF4
      } else {
        text[0] = 0;
      }
      const uint32_t target = 2 - icon;
      XuiTextElementSetText(&self->targetValues[target], text);
      const void* texture = asset::assetManOpen_821D1CD0(aid);
      g_slideshowUnits.icons[target] = texture;
      uiXuiSystemImageElementSetTexture(self->targetIcons[target], texture);
      ++icon;
    }
    const void* frame = asset::assetManOpen_821D1CD0(ResourceAid(self, kAidFirstFrame + image.kind));
    g_slideshowUnits.frame = frame;
    uiXuiSystemImageElementSetTexture(self->gardenTypeIcon, frame);
    gl::glStringUnicodePrintf(text, kTextChars, u"%d", image.level);
    XuiTextElementSetText(&self->gardenValue, text);
    const void* padlock = asset::assetManOpen_821D1CD0(ResourceAid(self, image.daytime != 0 ? kAidLocked : kAidUnlocked));
    g_slideshowUnits.padlock = padlock;
    uiXuiSystemImageElementSetTexture(self->nightDayIcon, padlock);
    gl::glStringUnicodePrintf(text, kTextChars, u"%d", image.score);
    XuiTextElementSetText(&self->playerLevel, text);
    XuiElementSetShow(self->playerIcon, 1);
  }
  XuiElementSetShow(self->photoInfoGroup, hasDetails ? 1u : 0u);
}
DETIP_NATIVE(sub_82628660, PhotosSlideshow___MeSetDetails);

// PhotosSlideshow::_MeCreatePhotoPinata(this): the pinata of the current photo made in the active scene (an egg at half
// size, then left as an egg with its food source), the budget held off meanwhile; the pinata always synced, the
// photo's vision card used on it (with the ui user's session key when signed in), a class 6 pinata flagged, the
// scene's avatars inserted, and some classes told they came from a photo (message 370).
void PhotosSlideshow___MeCreatePhotoPinata(uiPhotosSlideshow_s* self) {
  const uiPhoto_s* photo = PhotoAt(self, self->current);
  uint32_t* budgetOff = garden::gardenBudgetGetIgnoreAccessories();
  *budgetOff = 1;
  support::supportPinataPhotoThumbnailLayout_s& image = self->images[photo->imageSlot].header;
  app::appScene_s* scene = app::appSceneGetSceneInState(1);
  const int32_t tag = static_cast<int32_t>(image.statsA[0]);
  const float scale = support::supportPinataTagClassify(tag) == kClassEgg ? 0.5f : 1.0f;
  avatar::avatarInst_s* pinata = spawn::spawn_supportPinataCreateGeneralEx(scene, &kSpawnPos, &kSpawnRot, tag, 0u, 0, scale, 1.0f);
  g_slideshowUnits.photoPinata = pinata;
  if (support::supportPinataTagClassify(static_cast<int32_t>(image.statsA[0])) == kClassEgg) {
    entity::entityAvatarPinataEggSetMode(pinata, 1, 0);
    entity::entityAvatarPinataEggCreateFoodSource(g_slideshowUnits.photoPinata, app::appSceneGetSceneInState(1));
  }
  *budgetOff = 0;
  avatar::avatarInst_s* made = g_slideshowUnits.photoPinata;
  made->objectInstance._netsync.properties |= obj::kNetSyncAlwaysSync;
  made->objectInstance._netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(&made->objectInstance);
  const uint32_t user = uiSystemInstGetUserIndex();
  const uint32_t key = live::liveUserGroupGetMember(user) != 0 ? live::liveUserGroupGetSessionKey(user, 0) : 0xFFFFFFFFu;
  meVisionUseCard(reinterpret_cast<uiVisionCard_s*>(&image.card), g_slideshowUnits.photoPinata, key, scene);
  if (support::supportPinataTagClassify(static_cast<int32_t>(image.statsA[0])) == kClassBifTree) {
    // A tree from a photo leaves the paths alone as it is put in.
    static_cast<pinatajuice::pinatajuiceInst_s*>(g_slideshowUnits.photoPinata->_teamData.get())->dontAffectAStarUponInsert = 1;
  }
  scene::sceneObjInsertAvatars(&scene->obj, scene);
  switch (support::supportPinataTagClassify(static_cast<int32_t>(image.statsA[0]))) {
    case 17:
    case 21:
    case 25:
    case 35:
    case 36: {
      obj::objInst_s* target = &g_slideshowUnits.photoPinata->objectInstance;
      obj::objMsg_s msg;
      obj::objMsgInit(&msg, kMsgPhotoPinata);
      target->func->message(target, &msg);
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_82628D08, PhotosSlideshow___MeCreatePhotoPinata);

// PhotosSlideshow::_MeSendPinataToCrate(this): a crate made in the active scene, the photo's pinata stored in it, sent
// from the ui user to himself, and let go (its instance destructed and freed); the photo's pinata removed from its
// scene unless it is in the delete list already, and forgotten.
void PhotosSlideshow___MeSendPinataToCrate(uiPhotosSlideshow_s* self) {
  avatar::avatarInst_s* crate = spawn::spawn_supportPinataCreateGeneralEx(app::appSceneGetSceneInState(1), &kSpawnPos, &kSpawnRot, kTagCrate, 0u, 0, 1.0f, 0.5f);
  entity::entityAvatarPinataCrateInst_s* part = entity::CrateOf(crate);
  const uint32_t properties = part->properties;
  part->tag = kTagCrate;
  part->sceneId = 1;
  part->properties = properties | kCrateSent;
  entity::entityAvatarPinataCrateStorageAdd(crate, g_slideshowUnits.photoPinata, nullptr, nullptr);
  const uint32_t user = uiSystemInstGetUserIndex();
  entity::entityAvatarPinataCrateInstSend(crate, live::liveUserGroupGetXuid(user), live::liveUserGroupGetName(user), 1);
  obj::objFactory_meCallDestructor(&crate->objectInstance, crate->objectInstance.defId, nullptr);
  gl::glMemFree(crate);
  obj::objFactoryGetStaticWorkspace()->objectCount -= 1;
  avatar::avatarInst_s* pinata = g_slideshowUnits.photoPinata;
  if (pinata->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(pinata->tickTreeNode.childPtr, pinata);
    scene::meRemoveInst(pinata);
  }
  g_slideshowUnits.photoPinata = nullptr;
}
DETIP_NATIVE(sub_82628F88, PhotosSlideshow___MeSendPinataToCrate);

// The photo's pinata packed for its picture instead of being sent, and removed from its scene (native only).
photos::PhotoCrate PhotosSlideshowPackPinata() {
  avatar::avatarInst_s* const pinata = g_slideshowUnits.photoPinata;
  photos::PhotoCrate packed = photos::PackAlone(app::appSceneGetSceneInState(1), pinata);
  if (pinata->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(pinata->tickTreeNode.childPtr, pinata);
    scene::meRemoveInst(pinata);
  }
  g_slideshowUnits.photoPinata = nullptr;
  return packed;
}

// PhotosSlideshow::_MeCanSendToCrate(this): the avatar the slideshow opened for can go in a crate: the photos may go
// online, the guest's garden is not played, the current photo is the first, the avatar can go in a crate for the host
// (meCanAvatarGoInCrate's answer is returned), and no species or state rule forbids it (class 0 of tag 29 or 32; a
// plant in modes 13 to 15, a tree in modes 4 to 6; a fruit or vegetable not ripe; a life sweet or sweet rotting).
uint32_t PhotosSlideshow___MeCanSendToCrate(uiPhotosSlideshow_s* self) {
  if (self->sessionValue == 0 || JustForFun() || self->current != 0) {
    return 0;
  }
  avatar::avatarInst_s* shown = self->params.avatar;
  if (shown == nullptr) {
    return 0;
  }
  const uint32_t can = static_cast<uint32_t>(support::meCanAvatarGoInCrate(shown, 0, player::playerMainGetHost()));
  if (can == 0) {
    return 0;
  }
  const avatar::avatarInst_s* avatar = self->params.avatar;
  switch (avatar->_pinata.tagClass) {
    case 0: {
      const int32_t tag = avatar->_pinata.tag;
      return (tag == 29 || tag == 32) ? 0u : can;
    }
    case 5: {
      const int32_t mode = entity::BifPlantOf(avatar)->mode;
      return (mode < 13 || mode > 15) ? can : 0u;
    }
    case 6: {
      const int32_t mode = entity::BifTreeOf(avatar)->mode;
      return (mode < 4 || mode > 6) ? can : 0u;
    }
    case 17:
      return entity::FruitOf(avatar)->maturity == kMatureRipe ? can : 0u;
    case 21:
      return entity::LifeSweetOf(avatar)->sweet.health != kSweetRotting ? can : 0u;
    case 35:
      return entity::SweetOf(avatar)->sweet.health != kSweetRotting ? can : 0u;
    case 36:
      return entity::VegetableOf(avatar)->maturity == kMatureRipe ? can : 0u;
    default:
      return can;
  }
}
DETIP_NATIVE(sub_826290D8, PhotosSlideshow___MeCanSendToCrate);

// The open slideshow and the word after it (native only), and the party map's names for writing them.
uiPhotosSlideshow_s* uiPhotosSlideshowGetOpen() {
  return g_openSlideshow;
}

uint32_t uiPhotosSlideshowGetDiscardTexture() {
  return g_discardTexture;
}

void uiStorageRequestSet(void* owner, uint32_t word) {
  g_openSlideshow = static_cast<uiPhotosSlideshow_s*>(owner);
  g_discardTexture = word;
}

void uiStorageRequestClear() {
  g_openSlideshow = nullptr;
}

uiXuiObject_s* uiGetOpenPhotosSlideshow() {
  return reinterpret_cast<uiXuiObject_s*>(g_openSlideshow);
}

void uiPhotosSlideshowOnDevicesChanged(uiXuiObject_s* slideshow) {
  PhotosSlideshow___MeOnDevicesChanged(reinterpret_cast<uiPhotosSlideshow_s*>(slideshow));
}

// ---------------------------------------------------------------------------------------------------------------------
// Pip
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kPipSceneId = 114;

// The pip's sub states.
constexpr int32_t kSubIdle = 0;
constexpr int32_t kSubLoading = 1;
constexpr int32_t kSubMovie = 2;
constexpr int32_t kSubText = 3;
constexpr int32_t kSubChoice = 4;
constexpr int32_t kSubCutscene = 5;
constexpr int32_t kSubMoney = 6;
constexpr int32_t kSubJournal = 7;
constexpr int32_t kSubBehindScene = 8;

// The pip's results.
constexpr uint32_t kResultAccepted = 1;
constexpr uint32_t kResultDeclined = 2;
constexpr uint32_t kResultBack = 3;
constexpr uint32_t kNoValue = 0xFFFFFFFFu;

// The abilities and buttons.
constexpr uint32_t kAbilityHowTo = 2;
constexpr uint32_t kAbilityChoose = 80;
constexpr uint32_t kAbilityClosePip = 81;
constexpr uint32_t kAbilityBackPip = 82;
constexpr uint32_t kAbilityJournalEntry = 117;
constexpr uint32_t kAbilitySeen = 194;
constexpr uint32_t kButtonAccept = 83;
constexpr uint32_t kButtonDecline = 84;
constexpr uint32_t kButtonNext = 85;
constexpr uint32_t kButtonJournalPage = 160;
constexpr uint32_t kActionsText = 11;
constexpr uint32_t kActionsMoney = 12;
constexpr uint32_t kActionsTextOnly = 14;
constexpr uint32_t kActionsChoiceOnly = 15;
constexpr uint32_t kActionsText2 = 16;
constexpr uint32_t kActionsChoice2 = 17;
constexpr uint32_t kActionsExtra = 18;
constexpr uint32_t kActionsNone = 19;

constexpr uint32_t kStatPipSeen = 9128;
constexpr int32_t kStatCarrotSeed = 9033;
constexpr int32_t kStatTurnipSeed = 9034;

constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgSceneShown = 672;
constexpr uint32_t kMsgPlayerLeft = 702;
constexpr uint32_t kMsgFinishMoney = 707;

constexpr int32_t kSceneUnitJournal = 18;
constexpr int32_t kSceneUnitFrontend = 1;
constexpr int32_t kSceneUnitNoSound = 29;
constexpr uint32_t kThreadFrontend = 1;
constexpr uint32_t kThreadJournal = 18;
constexpr uint32_t kJournalHowTo = 4;
constexpr uint32_t kJournalKindPage = 10;
constexpr uint32_t kButtonMenuCutscene = 125;
constexpr uint32_t kElementStateShown = 9;
constexpr uint32_t kTopScenesList = 33;  // the handle manager's list of top scenes

// The pad keys the money reels take: up and down of the d pad and the left stick.
constexpr uint32_t kKeyBase = 22544;  // 0x5810

// The repeat of a held money reel, a choice button's hold time, the music's scale while a pip shows, the bubble height
// of a speaker's text and a half turn.
constexpr float kRepeatDelay = 0.3f;     // 0x8210AA10
constexpr float kButtonRepeat = 0.05f;   // 0x820CC434
constexpr float kMusicScale = 0.75f;     // 0x8212BF74
constexpr float kBubbleHeight = 140.0f;  // 0x82161CC8
constexpr float kHalfTurn = 3.14159274f; // 0x8216123C

constexpr int32_t kTagLangston = 173;
constexpr int32_t kTagJardiniero = 400;
constexpr int32_t kMaxGuestMoney = 999999999;  // the guest's money in the host's garden

// The choice kinds: how many buttons and their visual (0x820D311C and 0x82BA100C).
constexpr uint32_t kChoiceCounts[] = {2, 3, 2, 3, 2};
constexpr const char16_t* kChoiceVisuals[] = {u"pip_choice_two_items", u"pip_choice_three_items", u"pip_choice_seeds", u"pip_choice_three_items_helper", u"pip_choice_packets"};
static_assert(std::size(kChoiceCounts) == kPipChoiceKinds && std::size(kChoiceVisuals) == kPipChoiceKinds);  // the pip loader refuses other kinds

// The other object a mating credits actor's pip waits for (object tag 70, pinata tag 798).
constexpr uint32_t kObjTagCredits = 70;
constexpr int32_t kTagCreditsActor = 798;

// The movie a movie item nests (the shared video's params): its name, then the stopped callback and its context.
using PipMovieParams_s = sharedVideoParams_s;

uiXuiScene_s* SceneOfPip(uiXuiPip_s* self) {
  return &self->scene.scene;
}

// The item the queue shows next (the asset's end item once it has shown them all).
const uiPipItem_s* NextItem(const uiXuiPip_s* self) {
  return &self->queue->data->items[self->queue->next];
}

// The pip element's state (the runtime scene object's +76).
void SetElementState(uiXuiPip_s* self, uint32_t state) {
  uiXuiSceneSetUnknown4C(self->scene.scene.handle, state);
}

// The scene shown when it is not.
void ShowScene(uiXuiPip_s* self) {
  if (uiXuiElementIsShown(self->scene.scene.handle) == 0) {
    XuiElementSetShow(self->scene.scene.handle, 1);
  }
}

// The item's speech cue played once the pip's transition is over.
void PlayItemCue(uiXuiPip_s* self) {
  if (self->hasItemCue == 0 || self->transToFinished == 0) {
    return;
  }
  Pip___MePrepareSpeechAudio(self, self->itemCue);
  self->hasItemCue = 0;
}

// A choice button's seed icon (the carrot or turnip of its visual) hidden.
void HideSeed(uiXuiHandle button, const char16_t* id) {
  uiXuiHandle visual = 0;
  uiXuiControlGetVisual(button, &visual);
  uiXuiHandle child = 0;
  uiXuiElementGetChildById(visual, id, &child);
  XuiElementSetShowHidden(child);
}

// A sound unit of the pip released in its scene and freed.
void ReleaseSoundUnit(app::appScene_s* scene, Ptr<scene::sceneSfxUnit_s>& unit) {
  scene::sceneSfxUnitRelease(&scene->sfx, unit);
  gl::glMemFree(unit.get());
  unit = nullptr;
}

// The music the ambient tune plays (the pushed tune over the base one), null without one.
scene::sceneStreamWorkspace_s* MusicStreams() {
  const entity::scenecontrol::entitySceneControlPinataAmbientTuneMusicPlayer_s& player = entity::scenecontrol::entitySceneControlPinataAmbientTuneGetMusicPlayer();
  entity::scenecontrol::entitySceneControlPinataAmbientTuneInst_s* tune = player.pushed != nullptr ? player.pushed.get() : player.base.get();
  return tune != nullptr ? tune->streams.get() : nullptr;
}

// The power of ten of a money reel.
uint32_t ReelPlace(uint32_t reel) {
  uint32_t place = 1;
  for (uint32_t i = 0; i < reel; ++i) {
    place = (place + place * 4) * 2;
  }
  return place;
}

// The garden's sounds and one shots paused or resumed (unless the happy meter is frozen).
void PauseGardenSounds(int32_t pause) {
  if (support::supportPinataGetHappyMeterEventsFrozen() != 0) {
    return;
  }
  app::appScene_s* top = PausableGarden();
  if (top == nullptr) {
    return;
  }
  scene::sceneSfxPause(&top->sfx, pause);
  scene::sceneSfxOneShotPause(&top->sfxOneShot, pause);
}

// A cue played once in a scene.
void PlayOneShot(app::appScene_s* scene, const char* name) {
  char cue[kPipCueSize] = {};
  CopyString(cue, kPipCueSize, name);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
}

// The pip's class table (vtbl_Pip 0x82157A30): the pinata scene's with the pip's message map and handlers.
const uiXuiSceneFuncs_s* PipFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.impl.dispatchMessageMap = Pip__DispatchMessageMap;
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return Pip__OnInit(SceneAs<uiXuiPip_s>(scene), static_cast<const uiGamePipInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { Pip__OnDestroy(SceneAs<uiXuiPip_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { Pip__OnTick(SceneAs<uiXuiPip_s>(scene), seconds); };
    table.onOpenStart = +[](uiXuiScene_s* scene) { Pip__OnOpenShow(SceneAs<uiXuiPip_s>(scene)); };
    table.onCloseStart = +[](uiXuiScene_s* scene, uint32_t back) { Pip__OnClosing(SceneAs<uiXuiPip_s>(scene), back); };
    table.onClosed = +[](uiXuiScene_s* scene) { Pip__OnCloseHide(SceneAs<uiXuiPip_s>(scene)); };
    table.onOpened = +[](uiXuiScene_s* scene) { Pip__OnTransToFinished(SceneAs<uiXuiPip_s>(scene)); };
    const uiXuiSceneButtonFunc holdStart = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t) { return Pip__OnHoldStart(SceneAs<uiXuiPip_s>(scene), object, key); };
    const uiXuiSceneButtonFunc holdEnd = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t) { return Pip__OnHoldEnd(SceneAs<uiXuiPip_s>(scene), object, key); };
    table.slot40 = reinterpret_cast<uiXuiSceneAnswerFunc>(reinterpret_cast<void (*)()>(holdStart));
    table.slot44 = reinterpret_cast<uiXuiSceneAnswerFunc>(reinterpret_cast<void (*)()>(holdEnd));
    table.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t) { return Pip__OnPressing(SceneAs<uiXuiPip_s>(scene), object, key); };
    table.onSetFocus = +[](uiXuiScene_s* scene, uint32_t) { return Pip__OnSetFocus(SceneAs<uiXuiPip_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { Pip__GameMessageHandler(SceneAs<uiXuiPip_s>(scene), msg); };
  });
}

}  // namespace

// Pip::CreateInstance(handle, out): a new pip (scene 114), idle, its worm prompt, choice and money elements not found
// yet. kXuiOk, or kXuiOutOfMemory.
int32_t Pip__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiXuiPip_s>(object, out, kPipSceneId, PipFuncs(), [](uiXuiPip_s* self) {
    self->wormPrompt = 0;
    self->choiceGroup = 0;
    for (uiXuiHandle& button : self->choiceButtons) {
      button = 0;
    }
    self->moneyGroup = 0;
    for (uiXuiHandle& reel : self->moneyReels) {
      reel = 0;
    }
    self->moneyAccept = 0;
    self->moneyTotalText = 0;
    self->substate = kSubIdle;
  });
}
DETIP_NATIVE(sub_8262B4C0, Pip__CreateInstance);

// Pip::_MeDoPostInputQueueLoadedStuff(this): a queue starting with a cutscene hides the pip; then idle, closing
// allowed.
void Pip___MeDoPostInputQueueLoadedStuff(uiXuiPip_s* self) {
  if (NextItem(self)->type == kPipItemCutscene) {
    XuiElementSetShow(self->scene.scene.handle, 0);
  }
  self->substate = kSubIdle;
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityClosePip, 1);
  cheats::cheatsPipQueueLoaded(self);  // native only: No Pip Popups and Ignore Alerts hide a popup that only tells (game/cheats)
}
DETIP_NATIVE(sub_8262BA20, Pip___MeDoPostInputQueueLoadedStuff);

// Pip::OnSetFocus(this): the focus goes to the selected choice button (choice) or the first money reel (money). Returns
// 1 then, else 0.
uint32_t Pip__OnSetFocus(uiXuiPip_s* self) {
  uiXuiHandle element;
  if (self->substate == kSubChoice) {
    element = self->choiceButtons[self->choiceSelected];
  } else if (self->substate == kSubMoney) {
    element = self->moneyReels[0];
  } else {
    return 0;
  }
  uiXuiElementSetFocus(element, self->scene.scene.user);
  return 1;
}
DETIP_NATIVE(sub_8262BC28, Pip__OnSetFocus);

// Pip::DispatchMessageMap(this, msg): a press on one of the choice buttons or money reels plays the menu sound; key
// messages 36 and 37 go on to the text bubble (text) or the choice bubble (choice); then the message unhandled to the
// scene's map, whose result it returns.
int32_t Pip__DispatchMessageMap(void* object, uiXuiMessage_s* msg) {
  auto* self = static_cast<uiXuiPip_s*>(object);
  constexpr uint32_t kNotifyPressing = 2;
  if (msg->id == kXmNotify) {
    const auto* notify = static_cast<const uiXuiNotify_s*>(msg->data.get());
    if (notify->action == kNotifyPressing) {
      const uiXuiHandle* first = nullptr;
      uint32_t count = 0;
      if (self->substate == kSubChoice) {
        first = self->choiceButtons;
        count = kPipChoiceButtons;
      } else if (self->substate == kSubMoney) {
        first = self->moneyReels;
        count = kPipMoneyReels;
      }
      for (uint32_t i = 0; i < count; ++i) {
        if (notify->source == first[i]) {
          uiSystemPinataPlayShortDownSfx(XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system));
          break;
        }
      }
    }
  } else if (msg->id > 35 && msg->id <= 37) {
    if (self->substate == kSubText) {
      uiXuiSendMessage(self->textBubble->impl.handle, msg);
    } else if (self->substate == kSubChoice) {
      uiXuiSendMessage(self->choiceBubble->impl.handle, msg);
    }
  }
  msg->handled = 0;
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_8262BC98, Pip__DispatchMessageMap);

// Pip::OnCloseHide(this): the finished callbacks when due, the speech released and the computer music stopped.
void Pip__OnCloseHide(uiXuiPip_s* self) {
  if (self->closeCallbacks != 0) {
    Pip___MeCallFinishedCallbacks(self);
  }
  scene::sceneSfxUnit_s* speech = self->speechUnit;
  if (speech != nullptr) {
    scene::sceneSfxUnitRelease(&self->sfxScene->sfx, speech);
  }
  if (self->menuMusicUnit != nullptr) {
    ReleaseSoundUnit(self->menuMusicScene, self->menuMusicUnit);
    self->menuMusicScene = nullptr;
  }
}
DETIP_NATIVE(sub_8262BDC0, Pip__OnCloseHide);

// Pip::OnOpenShow(this): the scene shown, counted once in the can do sets, the garden's sounds paused (unless the happy
// meter is frozen, or the top garden is the front end's or not drawn), and the alert sound played when shown.
void Pip__OnOpenShow(uiXuiPip_s* self) {
  if (!cheats::cheatsPipOpenShow(self)) {  // native only: a popup the cheats end never opens (game/cheats)
    return;
  }
  XuiClass_Scene__OnOpenShow(SceneOfPip(self));
  if (self->counted == 0) {
    CountCanDo(156);
    self->counted = 1;
  }
  PauseGardenSounds(1);
  if (uiXuiElementIsShown(self->scene.scene.handle) != 0) {
    PlayOneShot(self->sfxScene, "XACT_CUE_ALERTS_ALERT_OPEN");  // 0x821577F0
  }
}
DETIP_NATIVE(sub_8262BE40, Pip__OnOpenShow);

// Pip::OnPressing(this, object, key): while the money shows, the d pad and stick up and down are taken (1); everything
// else is not (0).
uint32_t Pip__OnPressing(uiXuiPip_s* self, uiXuiHandle object, uint32_t key) {
  if (self->substate != kSubMoney) {
    return 0;
  }
  const uint32_t index = key - kKeyBase;
  return (index == 0 || index == 1 || index == 16 || index == 17) ? 1u : 0u;
}
DETIP_NATIVE(sub_8262C148, Pip__OnPressing);

// Pip::_MeFinished(this): a cutscene item calls the callbacks back and closes at once, the others close; while loading
// nothing happens.
void Pip___MeFinished(uiXuiPip_s* self) {
  switch (self->substate) {
    case kSubIdle:
    case kSubMovie:
    case kSubText:
    case kSubChoice:
    case kSubMoney:
      XuiClass_Scene__Close(SceneOfPip(self));
      break;
    case kSubCutscene:
      Pip___MeCallFinishedCallbacks(self);
      self->scene.scene.vtable->closeImmediately(SceneOfPip(self), 0);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8262C968, Pip___MeFinished);

// Pip::_MeSetStandardActionList(this): the action list of the pip: 19 without actions, else by the next item's kind and
// whether the pip has a speaker (14 to 17), and 18 on top when there are extra actions.
void Pip___MeSetStandardActionList(uiXuiPip_s* self) {
  const bool speaker = self->speakerTag != 1;
  if (self->noActions != 0) {
    XuiClass_Scene_Pinata___MeSetActions(&self->scene, kActionsNone);
    return;
  }
  uint32_t list;
  if (NextItem(self)->type == kPipItemEnd) {
    list = speaker ? kActionsChoice2 : kActionsChoiceOnly;
  } else {
    list = speaker ? kActionsText2 : kActionsTextOnly;
  }
  XuiClass_Scene_Pinata___MeSetActions(&self->scene, list);
  if (self->extraActions > 0) {
    XuiClass_Scene_Pinata___MeSetActions(&self->scene, kActionsExtra);
  }
}
DETIP_NATIVE(sub_8262CC48, Pip___MeSetStandardActionList);

// Pip::OnTransToFinished(this): the garden player's stat 9128 asked for (when set, the pip has been seen and ability
// 194 goes), the pip element's state set, and the transition counted as finished for text, choice and money.
void Pip__OnTransToFinished(uiXuiPip_s* self) {
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPipSeen, player::playerInstGetCurrentPlayer()) != 0) {
    self->statSeen = 1;
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilitySeen, 0);
  }
  const uint32_t state = self->elementState;
  if (state != 0) {
    SetElementState(self, state);
  }
  const int32_t substate = self->substate;
  self->transToFinished = (substate >= kSubText && (substate <= kSubChoice || substate == kSubMoney)) ? 1u : 0u;
}
DETIP_NATIVE(sub_8262D0F8, Pip__OnTransToFinished);

// Pip::meMovieStoppedCallback(context): the pip of the id in the context's first word, when valid, plays its movie
// scene back from its transition (when that scene is idle), then shows its next item. (The movie is given the pip as
// its context, so the first word is the pip's table word, as on the guest.)
void meMovieStoppedCallback(void* context) {
  uint32_t id;
  std::memcpy(&id, context, sizeof(id));
  const uiXuiHandle object = UiSceneObject(id);
  if (uiXuiHandleIsValid(object) == 0) {
    return;
  }
  uiXuiPip_s* self = Pip__GetObjectFromHandle(object);
  const uiXuiScene_s* instance = XuiSystem_c__GetInstance(self->scene.scene.system->handleManager, self->movieScene);
  if (instance != nullptr && instance->state == 0) {
    const uiXuiHandle scene = SceneObject(SceneOfPip(self), self->movieScene);
    if (scene != 0) {
      PlayBack(scene);
    }
  }
  Pip___MeShowNextItem(self);
}
DETIP_NATIVE(sub_8262D1F0, meMovieStoppedCallback);

// Pip::meCutsceneFinishedCallback(this, reason): the cutscene is over, aborted for reason 3.
void meCutsceneFinishedCallback(uiXuiPip_s* self, uint32_t reason) {
  Pip__NotifyCutsceneFinished(self, reason == 3 ? 1u : 0u);
}
DETIP_NATIVE(sub_8262D2B0, meCutsceneFinishedCallback);

// Pip::NotifyCutsceneFinished(this, aborted): no cutscene camera any more; a cutscene that ran to its end with items
// after it shows the pip again (its element in state 9); the journal's thread runs again when the pip is the
// journal's; an aborted one ends the pip (result 3, -1), else the next item shows.
void Pip__NotifyCutsceneFinished(uiXuiPip_s* self, uint32_t aborted) {
  self->cutsceneMarker = kNoHandle;
  if (aborted == 0 && NextItem(self)->type != kPipItemEnd) {
    XuiElementSetShow(self->scene.scene.handle, 1);
    SetElementState(self, kElementStateShown);
    self->scene.scene.vtable->show(SceneOfPip(self));
  }
  if (self->switchToJournal != 0) {
    app::appSceneSwitchToThread(static_cast<int32_t>(kThreadJournal));
  }
  if (aborted != 0) {
    self->resultValue = kNoValue;
    self->result = kResultBack;
    Pip___MeCallFinishedCallbacks(self);
    XuiClass_Scene__Close(SceneOfPip(self));
    return;
  }
  Pip___MeShowNextItem(self);
}
DETIP_NATIVE(sub_8262D2C0, Pip__NotifyCutsceneFinished);

// Pip::_MeCallFinishedCallbacks(this): each finished callback called once with the result and its value (the second
// only when not held back).
void Pip___MeCallFinishedCallbacks(uiXuiPip_s* self) {
  const uiPipFinishedFunc3 first = self->finished;
  if (first != nullptr) {
    const uint32_t value = self->resultValue;
    const uint32_t result = self->result;
    void* context = self->finishedContext;
    self->finished = nullptr;
    first(context, result, value);
  }
  const uiPipFinishedFunc3 second = self->finished2;
  if (second != nullptr && self->finished2Held == 0) {
    const uint32_t value = self->resultValue;
    const uint32_t result = self->result;
    void* context = self->finished2Context;
    self->finished2 = nullptr;
    second(context, result, value);
  }
}
DETIP_NATIVE(sub_8262D3A0, Pip___MeCallFinishedCallbacks);

// Pip::_MeShowMoney(this, item): the money item: its bubble set up with the item's text (5 lines), its reels from the
// item, the accept button enabled, the repeat delay at 0.3 and its cue kept.
void Pip___MeShowMoney(uiXuiPip_s* self, const uiPipItemMoney_s* item) {
  self->substate = kSubMoney;
  uiXuiHandle edit = 0;
  XuiElementSetShow(self->moneyGroup, 1);
  uiXuiElementGetChildById(self->moneyGroup, u"money_edit", &edit);  // 0x8215776C
  self->moneyBubble = XuiClass_SpeechBubble__GetObjectFromHandle(edit);
  g_editParams.linesShown = 5;
  Pip___MeShowEdit(self, self->moneyBubble, item->loc);
  g_editParams.linesShown = 9;
  self->moneyAmount = item->amount;
  Pip___MeSetupMoneyVisual(self, item->labelLoc, item->showFunds, item->showTotal);
  uiXuiControlSetEnable(self->moneyAccept, 1);
  self->moneyRepeatDelay = kRepeatDelay;
  CopyString(self->itemCue, kPipCueSize, item->cue);
  self->hasItemCue = 1;
}
DETIP_NATIVE(sub_8262D880, Pip___MeShowMoney);

// Pip::OnHoldEnd(this, object, key): letting go of up or down on the money's accept button stops its repeat. Returns 1
// then, else 0.
uint32_t Pip__OnHoldEnd(uiXuiPip_s* self, uiXuiHandle object, uint32_t key) {
  if (self->substate != kSubMoney || object != self->moneyAccept) {
    return 0;
  }
  const uint32_t index = key - kKeyBase;
  if (index == 0 || index == 16) {
    self->holdDown = 0;
    return 1;
  }
  if (index == 1 || index == 17) {
    self->holdUp = 0;
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_8262E040, Pip__OnHoldEnd);

// Pip::_MeShowEdit(this, bubble, loc): the bubble set up with the pip's parsed text and shown.
void Pip___MeShowEdit(uiXuiPip_s* self, uiXuiSpeechBubble_s* bubble, const char* loc) {
  g_editParams.text = uiLocTextPinataGetParsedText(loc, "pip", "0", self->parseArgs);  // 0x8213031C, 0x82119BDC
  XuiClass_SpeechBubble__OnInit(bubble, &g_editParams, &g_pipParams);
  XuiElementSetShow(bubble->impl.handle, 1);
}
DETIP_NATIVE(sub_8262E600, Pip___MeShowEdit);

// Pip::_MeShowNextItem(this): unless the scene is in state 3 or 4, the next item of the queue shows (the queue steps past
// it), or the pip finishes at the end of the queue.
void Pip___MeShowNextItem(uiXuiPip_s* self) {
  const int32_t state = self->scene.scene.state;
  if (state == 4 || state == 3) {
    return;
  }
  const uiPipItem_s* item = NextItem(self);
  if (item->type == kPipItemEnd) {
    Pip___MeFinished(self);
    return;
  }
  ++self->queue->next;
  Pip___MeShowItem(self, item);
}
DETIP_NATIVE(sub_8262E678, Pip___MeShowNextItem);

// Pip::_MeSetComputerMusic(this, on) (name proposed): the computer menu music started (a sound unit of its own in the
// ui's scene, once) or stopped and freed.
void Pip___MeSetComputerMusic(uiXuiPip_s* self, uint32_t on) {
  if (on != 0) {
    if (self->menuMusicUnit != nullptr) {
      return;
    }
    char cue[kPipCueSize] = {};
    CopyString(cue, kPipCueSize, "XACT_CUE_MENU_COMPUTER_MENU");  // 0x82156E00
    self->menuMusicScene = XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system);
    self->menuMusicUnit = NewSfxUnit();
    scene::sceneSfxUnitRequestPlay(&self->menuMusicScene->sfx, self->menuMusicUnit, 0, nullptr, cue, 1, nullptr, 1.0f);
    return;
  }
  if (self->menuMusicUnit != nullptr) {
    ReleaseSoundUnit(self->menuMusicScene, self->menuMusicUnit);
    self->menuMusicScene = nullptr;
  }
}
DETIP_NATIVE(sub_8262E6E0, Pip___MeSetComputerMusic);

// Pip::_MePrepareSpeechAudio(this, cue): the speech released, then played again from the pip's own cue or the one
// given, when either is not empty.
void Pip___MePrepareSpeechAudio(uiXuiPip_s* self, const char* cue) {
  if (self->speechUnit != nullptr) {
    scene::sceneSfxUnitRelease(&self->sfxScene->sfx, self->speechUnit);
  }
  const char* name = nullptr;
  if (self->speechCue[0] != '\0') {
    name = self->speechCue;
  } else if (cue != nullptr && cue[0] != '\0') {
    name = cue;
  }
  if (name == nullptr) {
    return;
  }
  scene::sceneSfxUnitRequestPlay(&self->sfxScene->sfx, self->speechUnit, 0, nullptr, name, 0, nullptr, 1.0f);
}
DETIP_NATIVE(sub_8262E7D8, Pip___MePrepareSpeechAudio);

// uiXuiIngamePipRegisterClasses(): the pip registered over XuiScene, and its parameters copied from "pipParams".
void uiXuiIngamePipRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"Pip", u"XuiScene", Pip__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_pipClass},  // 0x821298C8
  };
  RegisterClasses(classes);
  uint8_t aid[8];
  game::gameAssetRefGetAid("pipParams", aid);  // 0x82156F48
  const auto* params = static_cast<const uiXuiSpeechBubbleParams_s*>(asset::assetManOpen_821D1CD0(aid));
  g_pipParams = *params;
  asset::assetManCloseData(params);
}
DETIP_NATIVE(sub_8262E8A8, uiXuiIngamePipRegisterClasses);

// Pip::_MePreProcessChoiceButton(this, button, stat): the stat choices 9025 and 9028 are disabled once the garden
// player's stat reached 6, 9027 once it reached 5.
void Pip___MePreProcessChoiceButton(uiXuiPip_s* self, const uiXuiHandle* button, int32_t stat) {
  uint32_t limit;
  switch (stat) {
    case 9025:
    case 9028:
      limit = 6;
      break;
    case 9027:
      limit = 5;
      break;
    default:
      return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(static_cast<uint32_t>(stat), player::playerInstGetCurrentPlayer()) < limit) {
    return;
  }
  uiXuiControlSetEnable(*button, 0);
}
DETIP_NATIVE(sub_8262E288, Pip___MePreProcessChoiceButton);

// Pip::_MeIncDecCurrentMoneyReel(this, up): while the scene is idle, the focused money reel steps its digit up or down
// (9 wraps to 0 and back), unless that takes the total below 0 or above the pip's amount; the reel's digit and the
// shown total are written again.
void Pip___MeIncDecCurrentMoneyReel(uiXuiPip_s* self, uint32_t up) {
  if (self->scene.scene.state != 0) {
    return;
  }
  uint32_t reel = 0;
  while (uiXuiElementHasFocus(self->moneyReels[reel]) == 0) {
    if (++reel >= kPipMoneyReels) {
      return;
    }
  }
  const uint32_t place = ReelPlace(reel);
  const int32_t digit = self->moneyDigits[reel];
  const int32_t limit = self->moneyAmount;
  int32_t& moneyTotal = support::supportPinataHelperGiveMoneyAmount();
  const uint32_t current = static_cast<uint32_t>(moneyTotal);
  int32_t total;
  int32_t next;
  if (up != 0) {
    if (digit < 9) {
      total = static_cast<int32_t>(current + place);
      if (limit < total) {
        return;
      }
      next = digit + 1;
    } else {
      total = static_cast<int32_t>(current - place * 9);
      if (total < 0) {
        return;
      }
      next = 0;
    }
  } else if (digit > 0) {
    total = static_cast<int32_t>(current - place);
    if (total < 0) {
      return;
    }
    next = digit - 1;
  } else {
    total = static_cast<int32_t>(place * 9 + current);
    if (limit < total) {
      return;
    }
    next = 9;
  }
  self->moneyDigits[reel] = next;
  moneyTotal = total;
  char16_t* text = uiTextBuffer();
  gl::glStringUnicodePrintf(text, kTextChars, u"%u", static_cast<uint32_t>(self->moneyDigits[reel]));  // 0x82134290
  uiSetText(self->moneyReels[reel], text);
  if (uiXuiElementIsShown(self->moneyTotalText) == 0) {
    return;
  }
  gl::glStringUnicodePrintf(text, kTextChars, u"%u", support::supportPinataHelperGiveMoneyPending() + static_cast<uint32_t>(moneyTotal));
  uiSetText(self->moneyTotalText, text);
}
DETIP_NATIVE(sub_8262E0F0, Pip___MeIncDecCurrentMoneyReel);

// Pip::_MeShowCutscene(this, item): the cutscene item: the pip hides, and the cutscene camera opens (in the journal,
// over the front end's scene and the ingame alls object, the app switched to thread 1) with the item's overlay text
// when it names an aid, the cutscene finished callback and the pip's timer; its id is kept.
void Pip___MeShowCutscene(uiXuiPip_s* self, const uiPipItemCutscene_s* item) {
  self->substate = kSubCutscene;
  self->scene.scene.vtable->hide(SceneOfPip(self));
  XuiElementSetShow(self->scene.scene.handle, 0);
  const char16_t* text = nullptr;
  if (std::memcmp(item->overlay, "aid_", 4) == 0) {
    text = uiLocTextGetText(item->overlay, "cutscene", "overlay");  // 0x82116428, 0x8213BCF4
  }
  app::appScene_s* scene;
  if (self->switchToJournal != 0) {
    scene = app::appSceneGetSceneById(kSceneUnitFrontend);
    app::appSceneSwitchToThread(static_cast<int32_t>(kThreadFrontend));
  } else {
    scene = self->scene.scene.system->scene;
  }
  void* owner = self->switchToJournal != 0 ? uiGameGetIngameAllsObj() : static_cast<void*>(self->scene.scene.owner.get());
  const auto done = reinterpret_cast<uiCutsceneDoneFunc>(reinterpret_cast<void (*)()>(meCutsceneFinishedCallback));
  self->cutsceneMarker = uiGameShowCutsceneRemoteCamera(scene, owner, item->cutscene, item->cue, item->volume, self->canLeave, done, self, item->binoculars, 1, text, 1, static_cast<int32_t>(self->cutsceneTimer), 1);
}
DETIP_NATIVE(sub_8262D5F8, Pip___MeShowCutscene);

// Pip::_MeSetChoiceButtons(this, visual, loc, count, focus): the choice buttons get the visual, their elements and their
// localised texts ("choice" texts 0 up to one under the count), the stat choices disabled as their stats ask. Unless
// the pip is the journal's, the focus goes to the button asked for (3: the button of the prompt player's permissions;
// at most 2), or the first enabled one, each button's navigation set on the way.
void Pip___MeSetChoiceButtons(uiXuiPip_s* self, const char16_t* visual, const char* loc, uint32_t count, uint32_t focus) {
  uiXuiHandle found = 0;
  uiXuiElementGetChildById(self->choiceGroup, u"choice_buttons", &found);  // 0x821578C0
  const uiXuiHandle buttons = found;
  XuiClass_Scene___MeSetProperty(SceneOfPip(self), buttons, u"Visual", visual);  // 0x8214B3B0
  uiXuiControlGetVisual(buttons, &found);
  if (count != 0) {
    const uiXuiHandle buttonsVisual = found;
    char16_t* text = uiTextBuffer();
    char* name = uiNameBuffer();
    for (uint32_t i = 0; i < count; ++i) {
      gl::glStringUnicodePrintf(text, kTextChars, u"button_choice%u", i + 1);  // 0x821578E0
      uiXuiElementGetChildById(buttonsVisual, text, &self->choiceButtons[i]);
      std::snprintf(name, kUiTextBufferSize, "%u", i);  // 0x82116614
      uiSetText(self->choiceButtons[i], uiLocTextGetText(loc, "choice", name));  // 0x8214BD30
      Pip___MePreProcessChoiceButton(self, &self->choiceButtons[i], self->choiceStats[i]);
    }
  }
  if (self->switchToJournal != 0) {
    return;
  }
  bool focused = false;
  uint32_t wanted;
  if (focus == 3) {
    const player::playerInst_s* player = player::playerInstGetFromKey(*player::playerGetPromptPlayerKey());
    wanted = player != nullptr ? player->permissions : 0u;
  } else {
    wanted = static_cast<int32_t>(focus) < 2 ? focus : 2u;
  }
  if (XuiControlIsEnabled_8262EAD0(self->choiceButtons[wanted]) != 0) {
    self->choiceSelected = wanted;
    uiXuiElementSetFocus(self->choiceButtons[wanted], self->scene.scene.user);
    focused = true;
  }
  for (uint32_t i = 0; i < count; ++i) {
    Pip___MeSetChoiceNav(self, i);
    if (!focused && XuiControlIsEnabled_8262EAD0(self->choiceButtons[i]) != 0) {
      self->choiceSelected = i;
      uiXuiElementSetFocus(self->choiceButtons[i], self->scene.scene.user);
      focused = true;
    }
  }
}
DETIP_NATIVE(sub_8262D950, Pip___MeSetChoiceButtons);

// Pip::_MeShowChoice(this, item): the choice item: its three button stats and its button count kept, the buttons set up
// for the item's kind, the choice bubble shown with the item's text (5 lines), its scroll arrows hidden, and its cue
// kept.
void Pip___MeShowChoice(uiXuiPip_s* self, const uiPipItemChoice_s* item) {
  self->substate = kSubChoice;
  for (uint32_t i = 0; i < kPipChoiceButtons; ++i) {
    self->choiceStats[i] = item->stats[i];
  }
  const uint32_t count = kChoiceCounts[item->kind];
  self->choiceCount = count;
  uiXuiHandle found = 0;
  Pip___MeSetChoiceButtons(self, kChoiceVisuals[item->kind], item->buttonLoc, count, item->focus);
  uiXuiElementGetChildById(self->choiceGroup, u"choice_edit", &found);  // 0x82157754
  const uiXuiHandle edit = found;
  self->choiceBubble = XuiClass_SpeechBubble__GetObjectFromHandle(edit);
  g_editParams.linesShown = 5;
  Pip___MeShowEdit(self, self->choiceBubble, item->loc);
  g_editParams.linesShown = 9;
  XuiElementSetShow(self->choiceGroup, 1);
  found = 0;
  uiXuiHandle visual = 0;
  uiXuiControlGetVisual(edit, &visual);
  uiXuiElementGetChildById(visual, u"ScrollUp", &found);  // 0x82157894
  XuiElementSetShow(found, 0);
  uiXuiElementGetChildById(visual, u"ScrollDown", &found);  // 0x821578A8
  XuiElementSetShow(found, 0);
  self->choiceShown = 1;
  CopyString(self->itemCue, kPipCueSize, item->cue);
  self->hasItemCue = 1;
}
DETIP_NATIVE(sub_8262D738, Pip___MeShowChoice);

// Pip::OnClosing(this, goingBack): the focus given back; going back, the alert close sound plays in the pip's scene
// (unless its app scene unit is of id 29) and the pip counts as viewed. Its can do count let go, and the garden's sounds
// playing again (unless the happy meter is frozen, or the top garden is the front end's or not drawn).
void Pip__OnClosing(uiXuiPip_s* self, uint32_t goingBack) {
  uiXuiScene_s* scene = SceneOfPip(self);
  if (scene->takesFocus != 0 && scene->focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
    scene->focusGiven = 0;
  }
  self->closeCallbacks = goingBack;
  if (goingBack != 0) {
    app::appScene_s* sfx = cheats::cheatsPipEnding(self) ? nullptr : self->sfxScene;  // native only: a popup the cheats end closes quietly (game/cheats)
    if (sfx != nullptr) {
      const int32_t id = AppSceneUnitId(sfx);
      if (id != -1 && id != kSceneUnitNoSound) {
        PlayOneShot(sfx, "XACT_CUE_ALERTS_ALERT_CLOSE");  // 0x8215780C
      }
    }
    self->viewed = 1;
  }
  if (self->counted != 0) {
    uiGameCanDoRelease9C();
    self->counted = 0;
  }
  PauseGardenSounds(0);
}
DETIP_NATIVE(sub_8262BFB0, Pip__OnClosing);

// Pip::OnDestroy(this): the remote camera value given back when the pip took it, the finished callbacks called, the
// music's scales back at 1, the movie scene played back (while a movie shows) and the cutscene camera destroyed; the
// player's activity 4 off; the item queue, the text arguments, the sounds and the portrait released; its can do count
// and its credits show let go.
void Pip__OnDestroy(uiXuiPip_s* self) {
  cheats::cheatsPipDestroy(self);  // native only: No Pip Popups and Ignore Alerts (game/cheats)
  uiXuiSystem_s* system = self->scene.scene.system;
  if (self->cutscenePip != 0) {
    system->unknown_60 = kNoHandle;
    meSetRemoteCameraCutsceneValue(system, 1);
  }
  Pip___MeCallFinishedCallbacks(self);
  scene::sceneStreamWorkspace_s* streams = MusicStreams();
  if (streams != nullptr) {
    streams->ambientScale = 1.0f;
    streams->tuneScale = 1.0f;
  }
  if (self->substate == kSubMovie) {
    const uiXuiHandle scene = SceneObject(SceneOfPip(self), self->movieScene);
    if (scene != 0) {
      PlayBack(scene);
    }
  }
  support::supportPinataMsg_Send_SetPlayerActivity(4, 0);
  uiXuiDsPipRelease(self->queue);
  uiLocTextArgList_s* args = self->parseArgs;
  self->queue = nullptr;
  if (args != nullptr) {
    uiLocTextArgListRelease(args);
    self->parseArgs = nullptr;
  }
  if (static_cast<int32_t>(self->cutsceneMarker) != -1) {
    const uiXuiHandle marker = SceneObject(SceneOfPip(self), self->cutsceneMarker);
    if (marker != 0) {
      uiXuiSceneInterruptTransitions(marker);
      uiXuiDestroyObject(marker);
    }
    self->cutsceneMarker = kNoHandle;
  }
  if (self->speechUnit != nullptr) {
    ReleaseSoundUnit(self->sfxScene, self->speechUnit);
  }
  if (self->menuMusicUnit != nullptr) {
    ReleaseSoundUnit(self->menuMusicScene, self->menuMusicUnit);
    self->menuMusicScene = nullptr;
  }
  self->sfxScene = nullptr;
  CloseData(self->portrait);
  if (self->counted != 0) {
    uiGameCanDoRelease9C();
    self->counted = 0;
  }
  if (self->holdsCredits != 0) {
    uiGameCloseCredits();
    self->holdsCredits = 0;
  }
}
DETIP_NATIVE(sub_8262BA80, Pip__OnDestroy);

// Pip::OnInit(this, init): the pip set up from its init block: a cutscene pip closes any other cutscene pip at once,
// takes over the remote camera and shows the button menu; then the callbacks, the item queue (shown now or once it
// loads), the text arguments, the elements (the border turned round for another user), the speaker's portrait, the
// text bubble, the money accept button (repeating every 0.05 s), the music turned down to 0.75 (its scales kept), the
// speech unit and cue, and the scene its sounds play in. Returns 1.
uint32_t Pip__OnInit(uiXuiPip_s* self, const uiGamePipInit_s* init) {
  cheats::cheatsPipInit(self);  // native only: No Pip Popups and Ignore Alerts keep the popups (game/cheats)
  uiXuiScene_s* scene = SceneOfPip(self);
  uiXuiSystem_s* system = scene->system;
  const uint32_t cutscene = init->cutscene;
  self->cutscenePip = cutscene;
  if (cutscene != 0) {
    const uint32_t other = system->unknown_60;
    if (static_cast<int32_t>(other) != -1) {
      const uiXuiHandle object = uiXuiHandleManagerGetObj(system->handleManager, other);
      if (uiXuiHandleIsValid(object) != 0) {
        uiXuiPip_s* pip = Pip__GetObjectFromHandle(object);
        pip->finished = nullptr;
        pip->finishedContext = nullptr;
        pip->finished2 = nullptr;
        pip->finished2Context = nullptr;
        pip->scene.scene.vtable->closeImmediately(&pip->scene.scene, 0);
      }
    }
    system->unknown_60 = scene->id;
    uiGameShowButtonMenu(kButtonMenuCutscene, 1);
    meSetRemoteCameraCutsceneValue(system, static_cast<int32_t>(system->unknown_60) == -1 ? 1u : 0u);
  }

  self->finished = reinterpret_cast<uiPipFinishedFunc3>(reinterpret_cast<void (*)()>(init->finished.get()));
  self->finishedContext = init->finishedContext;
  self->finished2 = reinterpret_cast<uiPipFinishedFunc3>(reinterpret_cast<void (*)()>(init->closed.get()));
  self->finished2Context = init->closedContext;
  self->finished2Held = 0;
  self->extraActions = static_cast<int32_t>(init->extraActions);
  self->owner = init->owner;
  self->cutsceneTimer = init->cutsceneTimer;
  const uint32_t user = scene->user;
  self->scene.localPlayer = user != uiSystemInstGetUserIndex() ? 1u : 0u;
  self->noActions = init->noActions;
  self->viewed = 0;
  self->switchToJournal = init->switchToJournal;
  self->statSeen = 0;
  self->counted = 0;
  self->holdsCredits = 0;
  self->savingAsked = 0;
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBackPip, init->keepActions == 0 ? 1u : 0u);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityHowTo, 0);
  self->closeCallbacks = 0;
  uiXuiDsPip_s* queue = uiXuiDsPipInit(init->pipAid);
  self->queue = queue;
  if (queue->pending != 0) {
    self->substate = kSubLoading;
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityClosePip, 0);
  } else {
    Pip___MeDoPostInputQueueLoadedStuff(self);
  }
  self->parseArgs = nullptr;
  if (init->args != nullptr) {
    uiLocTextArgList_s* args = uiLocTextArgListInit();
    self->parseArgs = args;
    uiLocTextArgListCopy(args, init->args);
  }

  uiXuiHandle group = 0;
  uiXuiHandle child = 0;
  uiXuiElementGetChildById(scene->handle, u"group_pip", &group);  // 0x82157740
  uiXuiElementGetChildById(group, u"choice_edit", &self->choiceGroup);
  uiXuiElementGetChildById(group, u"money_edit", &self->moneyGroup);
  uiXuiElementGetChildById(group, u"wormPrompt", &self->wormPrompt);  // 0x82157784
  uiXuiElementGetChildById(group, u"pip_border_scene", &child);  // 0x8215779C
  const uiXuiHandle border = child;
  if (init->secondPlayer != 0 || self->scene.localPlayer != 0) {
    ml::mlQuat rotation;
    d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, kHalfTurn, 0.0f, 0.0f);
    uiXuiElementSetRotation(border, &rotation);
  }
  self->portrait = nullptr;
  const int32_t speaker = static_cast<int32_t>(init->speaker);
  if (speaker > 1) {
    uint8_t portraitAid[8];
    int32_t found;
    if (speaker == kTagLangston) {
      found = game::gameAssetRefGetAid("langstonHead", portraitAid);  // 0x8214A1CC
    } else if (speaker == kTagJardiniero) {
      found = game::gameAssetRefGetAid("jardinieroHead", portraitAid);  // 0x8214A1DC
    } else {
      found = static_cast<int32_t>(uiGameGetImageFromTag(speaker, portraitAid));
    }
    if (found != 0) {
      const void* texture = asset::assetManOpen_821D1CD0(portraitAid);
      self->portrait = texture;
      uiXuiSystemControlSetTexture_Obj(border, texture);
    }
  }

  uiXuiElementGetChildById(group, u"edit", &child);  // 0x821577C0
  uiXuiSpeechBubble_s* bubble = XuiClass_SpeechBubble__GetObjectFromHandle(child);
  self->textBubble = bubble;
  self->result = 0;
  self->resultValue = kNoValue;
  XuiElementSetShow(bubble->impl.handle, 0);
  XuiElementSetShow(self->choiceGroup, 0);
  XuiElementSetShow(self->moneyGroup, 0);
  self->choiceBubble = nullptr;
  self->moneyBubble = nullptr;
  uiXuiElementGetChildById(scene->handle, u"money_reel_button", &self->moneyAccept);  // 0x821577CC
  uiXuiControlSetEnable(self->moneyAccept, 0);
  const uiXuiHandle accept = self->moneyAccept;
  XuiClass_Button_c___MeEnsureXuiClass_Button_c();
  void* buttonObject = nullptr;
  uiXuiObjectFromHandle(accept, &buttonObject);
  auto* button = static_cast<uiXuiButton_s*>(buttonObject);
  // Retail writes through the object without a check; natively a missing button object is skipped.
  if (button != nullptr) {
    button->holdTime = kButtonRepeat;
    button->holdable = 1;
  }
  self->holdUp = 0;
  self->choiceSelected = 0;
  self->choiceCount = 0;
  self->holdDown = 0;
  self->elementState = init->slot;
  self->cutsceneMarker = kNoHandle;
  scene->pauseSceneTimer = init->cancelOpen;
  self->canLeave = init->keepOpen;
  support::supportPinataMsg_Send_SetPlayerActivity(4, 1);
  scene::sceneStreamWorkspace_s* streams = MusicStreams();
  if (streams != nullptr) {
    self->musicScales[0] = streams->tuneScale;
    self->musicScales[1] = streams->ambientScale;
    streams->ambientScale = kMusicScale;
    streams->tuneScale = kMusicScale;
  }
  const int32_t tag = static_cast<int32_t>(init->unknown_B0);
  self->speakerTag = tag;
  self->journalEntry = init->unknown_CC;
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityJournalEntry, tag != 1 ? 1u : 0u);
  self->journalPage = 0;
  self->menuMusicUnit = nullptr;
  self->speechUnit = NewSfxUnit();
  CopyString(self->speechCue, kPipCueSize, init->cue);
  self->itemCue[0] = '\0';
  self->sfxScene = XuiSystem_c__meGetSceneWorkspace(system);
  self->hasItemCue = 0;
  self->transToFinished = 0;
  self->menuMusicScene = nullptr;
  self->speechKind = init->unknown_B4;
  return 1;
}
DETIP_NATIVE(sub_8262B578, Pip__OnInit);

// Pip::GameMessageHandler(this, msg): 660 is never answered; 672 (a scene shown) hides the pip behind a journal scene
// (its scene timer going on) and shows it again once a garden scene is back with no top scene in front (the timer
// paused); 160 closes the pip when the object it is for goes; 702 (a local player without permissions) and 707 finish
// a money pip. On a button message (295): 2 the journal's how to page, 80 the choice (the stat of the focused button
// set), 81 close, 82 back (the money reset), 83 accept the money, 84 decline it, 85 next, 117 the journal entry of the
// speaker, 160 the journal's page of kind 10; each answered. Then the pinata scene's own handler.
void Pip__GameMessageHandler(uiXuiPip_s* self, obj::objMsg_s* msg) {
  uiXuiScene_s* scene = SceneOfPip(self);
  const uint32_t id = msg->id;
  const auto word = [msg]() { return reinterpret_cast<const uiXuiScenePromotedMsg_s*>(msg)->scene.get(); };
  if (static_cast<int32_t>(id) > static_cast<int32_t>(kMsgSceneShown)) {
    if (id == kMsgPlayerLeft) {
      const auto* player = reinterpret_cast<const player::playerInst_s*>(word());
      if (player::playerInstIsLocal(player) != 0 && self->substate == kSubMoney && (player == nullptr || player->permissions == 0)) {
        Pip___MeFinished(self);
      }
    } else if (id == kMsgFinishMoney) {
      Pip___MeFinished(self);
    }
    XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
    return;
  }
  if (id == kMsgSceneShown) {
    app::appScene_s* shown = word();
    if (shown != nullptr) {
      for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
        if (unit.scene.get() != shown) {
          continue;
        }
        if (unit.id != kSceneUnitJournal) {
          break;
        }
        if (self->substate == kSubJournal) {
          XuiElementSetShow(scene->handle, 0);
          self->substate = kSubBehindScene;
          if (scene->pauseSceneTimer != 0) {
            XuiFocusManager___MeUnPauseSceneTimer(scene->system->focusManager);
          }
        }
        XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
        return;
      }
    }
    if (support::supportSceneIsThisAGardenScene(shown) != 0) {
      bool covered = false;
      const uiXuiHandleList_s* tops = scene->system->handleManager->lists[kTopScenesList];
      if (tops != nullptr) {
        const ds::dsList_s* list = tops->list;
        if (list != nullptr && list->listSize != 0 && static_cast<int32_t>(reinterpret_cast<const uiXuiHandleNode_s*>(list->base.get())->handle) != -1) {
          covered = true;
        }
      }
      if (!covered && self->substate == kSubBehindScene) {
        XuiElementSetShow(scene->handle, 1);
        self->substate = kSubText;
        if (scene->pauseSceneTimer != 0) {
          XuiFocusManager___MePauseSceneTimer(scene->system->focusManager);
        }
      }
    }
    XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
    return;
  }
  if (id == kMsgAvatarGone) {
    if (static_cast<const void*>(word()) == self->owner.get()) {
      self->owner = nullptr;
      XuiClass_Scene__Close(scene);
    }
    XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
    return;
  }
  if (id == kMsgCloseRequest) {
    // A close request is the alerts bar's switch proposal (660), its answer at +12.
    reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg)->accepted = 0;
    XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
    return;
  }
  if (id != kMsgButton) {
    XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
    return;
  }
  int32_t& moneyTotal = support::supportPinataHelperGiveMoneyAmount();
  uiSystemPinataState_s* journal = uiSystemPinataGetState();
  switch (ButtonOf(msg)) {
    case kAbilityHowTo:
      if (self->switchToJournal != 0) {
        support::supportPinataMsg_Send_JournalOpenHowTo(static_cast<uint32_t>(self->journalPage));
        XuiClass_Scene__Close(scene);
        break;
      }
      if (journal->journalState == 0) {
        journal->journalTarget.tag = self->journalPage;
        journal->journalState = kJournalHowTo;
        journal->journalPage = kNoHandle;
        meStartToJournalTransition(nullptr);
      }
      self->substate = kSubJournal;
      break;
    case kAbilityChoose:
      self->result = kResultAccepted;
      for (uint32_t i = 0; i < kPipChoiceButtons; ++i) {
        if (uiXuiElementHasFocus(self->choiceButtons[i]) == 0) {
          continue;
        }
        self->resultValue = i;
        const int32_t stat = self->choiceStats[i];
        if (stat > 0) {
          support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(static_cast<uint32_t>(stat));
        }
      }
      Pip___MeShowNextItem(self);
      break;
    case kAbilityClosePip:
      XuiClass_Scene__Close(scene);
      break;
    case kAbilityBackPip:
      uiGameFlashButtonStop(kAbilityClosePip);
      if (self->substate == kSubMoney) {
        moneyTotal = -1;
      }
      self->result = kResultBack;
      self->resultValue = kNoValue;
      XuiClass_Scene__Close(scene);
      break;
    case kButtonAccept:
      self->result = kResultAccepted;
      self->resultValue = static_cast<uint32_t>(moneyTotal);
      Pip___MeShowNextItem(self);
      break;
    case kButtonDecline:
      self->result = kResultDeclined;
      self->resultValue = kNoValue;
      moneyTotal = -1;
      Pip___MeShowNextItem(self);
      break;
    case kButtonNext:
      Pip___MeShowNextItem(self);
      break;
    case kAbilityJournalEntry:
      if (self->switchToJournal != 0) {
        support::supportPinataMsg_Send_JournalOpenForTag(self->speakerTag, self->journalEntry);
        XuiClass_Scene__Close(scene);
        break;
      }
      uiSystemPinataShowJournalEntryForTag(scene->system->scene, kNoHandle, self->speakerTag, self->journalEntry);
      self->substate = kSubJournal;
      break;
    case kButtonJournalPage:
      if (journal->journalState == 0) {
        journal->journalState = kJournalKindPage;
        journal->journalPage = kNoHandle;
        meStartToJournalTransition(nullptr);
      }
      self->substate = kSubJournal;
      break;
    default:
      XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
      return;
  }
  SetHandled(msg, 1);
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_8262C1D0, Pip__GameMessageHandler);

// Pip::_MeShowItem(this, item): what the last item showed is put away (the text bubble and worm, the choices, or the
// money with its accept button, its given amount and the credits it held), then the item shows by its kind: a movie (a
// nested scene that calls back when it stops), text, a choice, a cutscene, or money (with the credits shown).
void Pip___MeShowItem(uiXuiPip_s* self, const uiPipItem_s* item) {
  const int32_t previous = self->substate;
  if (previous == kSubText) {
    XuiElementSetShow(self->textBubble->impl.handle, 0);
    XuiElementSetShow(self->wormPrompt, 0);
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityHowTo, 0);
  } else if (previous == kSubChoice) {
    XuiElementSetShow(self->choiceGroup, 0);
  } else if (previous == kSubMoney) {
    XuiElementSetShow(self->moneyGroup, 0);
    uiXuiControlSetEnable(self->moneyAccept, 0);
    const uint32_t credits = self->holdsCredits;
    self->holdDown = 0;
    self->holdUp = 0;
    support::supportPinataHelperGiveMoneyPending() = 0;
    if (credits != 0) {
      uiGameCloseCredits();
      self->holdsCredits = 0;
    }
  }
  self->substate = kSubIdle;
  switch (item->type) {
    case kPipItemMovie: {
      Pip___MeSetStandardActionList(self);
      self->substate = kSubMovie;
      PipMovieParams_s movie;
      CopyString(movie.aid, kPipAidSize, item->movie.movie);
      movie.argument = self;
      movie.callback = meMovieStoppedCallback;
      XuiClass_Scene___MeNestScene(SceneOfPip(self), u"", 0, 1, &self->movieScene, uiSystemInstGetUserIndex(), self->scene.scene.owner, &movie);
      break;
    }
    case kPipItemText:
      Pip___MeSetStandardActionList(self);
      Pip___MeShowText(self, &item->text);
      break;
    case kPipItemChoice:
      if (self->switchToJournal != 0) {
        Pip___MeSetStandardActionList(self);
      } else {
        XuiClass_Scene_Pinata___MeSetActions(&self->scene, kActionsText);
      }
      Pip___MeShowChoice(self, &item->choice);
      break;
    case kPipItemCutscene:
      Pip___MeShowCutscene(self, &item->cutscene);
      break;
    case kPipItemMoney:
      if (self->switchToJournal != 0) {
        Pip___MeSetStandardActionList(self);
      } else {
        XuiClass_Scene_Pinata___MeSetActions(&self->scene, kActionsMoney);
      }
      Pip___MeShowMoney(self, &item->money);
      if (self->holdsCredits == 0) {
        uiGameShowCredits(self->scene.localPlayer);
        self->holdsCredits = 1;
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8262CA10, Pip___MeShowItem);

// Pip::OnTick(this, seconds): a pip for another user over the mating credits' actor closes once the garden has no second
// cursor; the pip seen stat cleared turns the how to button on; the computer music starts and the saving is asked for
// its auto save once the scene is idle. Then by the item shown: a loading queue shows its first item once loaded; text,
// choice and money show the scene and tick their bubble (the choice hides the seed icons of the seed stats once, the
// money repeats a held reel every 0.3 s), then play the item's cue once the transition is over; idle shows the next
// item.
void Pip__OnTick(uiXuiPip_s* self, float seconds) {
  if (cheats::cheatsPipEnding(self)) {  // native only: a popup the cheats end shows none of its items (game/cheats)
    return;
  }
  uiXuiScene_s* scene = SceneOfPip(self);
  if (self->scene.localPlayer != 0) {
    const auto* actor = reinterpret_cast<const avatar::avatarInst_s*>(scene->owner.get());
    if (actor != nullptr && actor->objectInstance.tag == kObjTagCredits && actor->_pinata.tag == kTagCreditsActor) {
      const app::appScene_s* workspace = scene->system->scene;
      // Retail tests the address of the pinata workspace's ui game block for null, not the workspace; natively a
      // missing workspace closes the pip as a missing cursor does.
      if (workspace == nullptr || workspace->game == nullptr || scene::scenePinataGetUiGameCursor(workspace->game, 1) == nullptr) {
        XuiClass_Scene__Close(scene);
      }
    }
  }
  if (self->statSeen != 0 && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPipSeen, player::playerInstGetCurrentPlayer()) == 0) {
    self->statSeen = 0;
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilitySeen, 1);
  }
  if (self->menuMusicUnit == nullptr && scene->state == 0) {
    Pip___MeSetComputerMusic(self, 1);
  }
  if (self->savingAsked == 0 && scene->state == 0) {
    scene::scenePinataSavingWorkspace_s* saving = scene::scenePinataSavingGetWorkspace();
    if (saving->autoSaveBDone != 0) {
      saving->forceAutoSaveA = 1;
    }
    self->savingAsked = 1;
  }

  switch (self->substate) {
    case kSubLoading: {
      uiXuiDsPip_s* queue = self->queue;
      if (asset::assetDbPackageManagerIsUnitLoaded(&queue->load) == 0) {
        return;
      }
      queue->pending = 0;
      queue->data = static_cast<const uiPipAsset_s*>(asset::assetManOpen_821D1CD0(queue->id));
      queue->next = 0;
      Pip___MeDoPostInputQueueLoadedStuff(self);
      return;
    }
    case kSubText:
      ShowScene(self);
      XuiClass_SpeechBubble__OnTick(self->textBubble, seconds);
      PlayItemCue(self);
      return;
    case kSubChoice:
      ShowScene(self);
      XuiClass_SpeechBubble__OnTick(self->choiceBubble, seconds);
      if (self->choiceShown != 0) {
        for (uint32_t i = 0; i < self->choiceCount; ++i) {
          const int32_t stat = self->choiceStats[i];
          if (stat == kStatCarrotSeed) {
            HideSeed(self->choiceButtons[i], u"carrotSeed");  // 0x821579C0
          } else if (stat == kStatTurnipSeed) {
            HideSeed(self->choiceButtons[i], u"turnipSeed");  // 0x821579D8
          }
        }
        self->choiceShown = 0;
      }
      PlayItemCue(self);
      return;
    case kSubMoney: {
      ShowScene(self);
      XuiClass_SpeechBubble__OnTick(self->moneyBubble, seconds);
      int32_t step = -1;  // the reel steps up (1) or down (0) when its repeat runs out
      if (self->holdDown != 0) {
        self->moneyRepeatDelay -= seconds;
        if (!(self->moneyRepeatDelay > 0.0f)) {
          step = 1;
        }
      } else if (self->holdUp != 0) {
        self->moneyRepeatDelay -= seconds;
        if (!(self->moneyRepeatDelay > 0.0f)) {
          step = 0;
        }
      }
      if (step >= 0) {
        Pip___MeIncDecCurrentMoneyReel(self, static_cast<uint32_t>(step));
        self->moneyRepeatDelay = kRepeatDelay;
      }
      PlayItemCue(self);
      return;
    }
    case kSubIdle:
      Pip___MeShowNextItem(self);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8262CD08, Pip__OnTick);

// Pip::_MeShowText(this, item): the text item: a speaker item shows the worm prompt and its bubble 140 high (the worm
// cursor visual for speakers 1 and 2), the bubble shown with the item's text (4 lines, else 9), the journal page kept
// (its button on for a page), and the item's speech cue made by the speech kind: the item's own, or the first sighting,
// character or produce cue of the pip's tag.
void Pip___MeShowText(uiXuiPip_s* self, const uiPipItemText_s* item) {
  self->substate = kSubText;
  if (item->speaker == 0) {
    g_editParams.linesShown = 9;
  } else {
    XuiElementSetShow(self->wormPrompt, 1);
    float width = 0.0f;
    float height = 0.0f;
    XuiElementGetBounds(self->textBubble->impl.handle, &width, &height);
    support::CXuiElement_SetBounds(reinterpret_cast<uiXuiObject_s*>(&self->textBubble->impl.handle), width, kBubbleHeight);
    g_editParams.linesShown = 4;
    if (item->speaker == 1 || item->speaker == 2) {
      XuiClass_Scene___MeSetProperty(SceneOfPip(self), self->wormPrompt, u"Visual", u"pip_worm_cursor");  // 0x82157828
    }
  }
  Pip___MeShowEdit(self, self->textBubble, item->loc);
  self->journalPage = item->journalPage;
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityHowTo, item->journalPage > 0 ? 1u : 0u);
  const char* format;
  switch (self->speechKind) {
    case 0:
      CopyString(self->itemCue, kPipCueSize, item->cue);
      self->hasItemCue = 1;
      return;
    case 1:
      format = "XACT_CUE_SPEECHDEDOS_FIRSTSIGHTING_%s";  // 0x82157848
      break;
    case 2:
      format = "XACT_CUE_SPEECHDEDOS_CHARACTER_%s";  // 0x82157870
      break;
    case 3:
      format = "XACT_CUE_SPEECHDEDOS_PRODUCE_%s";  // 0x8214CE3C
      break;
    default:
      self->hasItemCue = 0;
      return;
  }
  const char* name = support::supportPinataTagGetResourceName(self->speakerTag);
  audio::audioCueIdPrintf(self->itemCue, format, name);
  self->hasItemCue = 1;
}
DETIP_NATIVE(sub_8262D428, Pip___MeShowText);

// Pip::_MeSetupMoneyVisual(this, loc, showFunds, showTotal): the amount (at most the garden player's money, at least the
// last total; the guest in the host's garden has 999999999) and the money reels: the funds and total texts shown with
// their numbers when asked, each reel given its digit of the total, the ones the amount reaches enabled (the first
// focused) and chained by their navigation, the others disabled.
void Pip___MeSetupMoneyVisual(uiXuiPip_s* self, const char* loc, uint32_t showFunds, uint32_t showTotal) {
  uiXuiHandle readOnlyText = 0;
  uiXuiHandle found = 0;
  const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  int32_t money;
  if (player == nullptr) {
    money = 0;
  } else if (players->justForFunFlag != 0 && players->tutorialPlayer.get() == player) {
    money = kMaxGuestMoney;
  } else {
    money = static_cast<int32_t>(player->credits);
  }
  money = std::min(money, self->moneyAmount);
  self->moneyAmount = money;
  const int32_t total = support::supportPinataHelperGiveMoneyAmount();
  money = std::max(money, total);
  self->moneyAmount = money;

  char16_t* text = uiTextBuffer();
  const uint32_t base = support::supportPinataHelperGiveMoneyPending();
  uiXuiHandle visual = 0;
  uiXuiElementGetChildById(self->moneyGroup, u"money_reels", &found);  // 0x82157900
  uiXuiControlGetVisual(found, &visual);
  found = 0;
  uiXuiElementGetChildById(visual, u"read_only_text", &readOnlyText);  // 0x82157918
  uiXuiElementGetChildById(visual, u"read_only_num", &found);  // 0x82157938
  if (showFunds != 0) {
    uiSetText(readOnlyText, uiLocTextGetText(loc, "money", "funds"));  // 0x8214BD40, 0x8214BD38
    gl::glStringUnicodePrintf(text, kTextChars, u"%u", base);
    uiSetText(found, text);
  } else {
    XuiElementSetShow(readOnlyText, 0);
    XuiElementSetShow(found, 0);
  }
  found = 0;
  uiXuiElementGetChildById(visual, u"total_text", &found);  // 0x82157954
  uiXuiElementGetChildById(visual, u"total_num", &self->moneyTotalText);  // 0x8215796C
  uint32_t showTotalNumber;
  if (showTotal != 0) {
    const uiXuiHandle totalText = found;
    uiSetText(totalText, uiLocTextGetText(loc, "money", "total"));  // 0x8214BD48
    gl::glStringUnicodePrintf(text, kTextChars, u"%u", base + static_cast<uint32_t>(support::supportPinataHelperGiveMoneyAmount()));
    uiSetText(self->moneyTotalText, text);
    XuiElementSetShow(totalText, 1);
    showTotalNumber = 1;
  } else {
    XuiElementSetShow(found, 0);
    showTotalNumber = 0;
  }
  XuiElementSetShow(self->moneyTotalText, showTotalNumber);

  uint32_t rest = static_cast<uint32_t>(support::supportPinataHelperGiveMoneyAmount());
  for (uint32_t reel = 0; reel < kPipMoneyReels; ++reel) {
    const uint32_t value = rest;
    rest = value / 10;
    const uint32_t digit = value - rest * 10;
    gl::glStringUnicodePrintf(text, kTextChars, u"reel%u", reel);  // 0x82157980
    uiXuiElementGetChildById(visual, text, &self->moneyReels[reel]);
    char16_t digitText[2];
    gl::glStringUnicodePrintf(digitText, 2, u"%u", digit);
    uiSetText(self->moneyReels[reel], digitText);
    bool enabled = false;
    if (self->switchToJournal == 0) {
      if (reel == 0) {
        uiXuiElementSetFocus(self->moneyReels[0], self->scene.scene.user);
        enabled = true;
      } else {
        enabled = !(self->moneyAmount < static_cast<int32_t>(ReelPlace(reel)));
      }
    }
    if (enabled) {
      uiXuiControlSetEnable(self->moneyReels[reel], 1);
      self->moneyDigits[reel] = static_cast<int32_t>(digit);
      if (reel != 0) {
        XuiClass_Scene___MeSetProperty(SceneOfPip(self), self->moneyReels[reel - 1], u"NavLeft", text);  // 0x82157990
      }
      XuiClass_Scene___MeSetProperty(SceneOfPip(self), self->moneyReels[0], u"NavRight", text);  // 0x821579A0
    } else {
      uiXuiControlSetEnable(self->moneyReels[reel], 0);
      self->moneyDigits[reel] = -1;
      if (reel != 0) {
        XuiClass_Scene___MeSetProperty(SceneOfPip(self), self->moneyReels[reel - 1], u"NavLeft", u"reel0");  // 0x821579B4
      }
    }
  }
}
DETIP_NATIVE(sub_8262DB40, Pip___MeSetupMoneyVisual);

// Pip::OnHoldStart(this, object, key): holding up or down on the money's accept button (not in the journal) steps the
// focused reel up or down at once and starts its repeat (0.3 s). Returns 1 then, else 0.
uint32_t Pip__OnHoldStart(uiXuiPip_s* self, uiXuiHandle object, uint32_t key) {
  if (self->switchToJournal != 0 || self->substate != kSubMoney || object != self->moneyAccept) {
    return 0;
  }
  const uint32_t index = key - kKeyBase;
  uint32_t up;
  uint32_t* hold;
  if (index == 0 || index == 16) {
    up = 1;
    hold = &self->holdDown;
  } else if (index == 1 || index == 17) {
    up = 0;
    hold = &self->holdUp;
  } else {
    return 0;
  }
  self->moneyRepeatDelay = kRepeatDelay;
  Pip___MeIncDecCurrentMoneyReel(self, up);
  *hold = 1;
  return 1;
}
DETIP_NATIVE(sub_8262DF10, Pip__OnHoldStart);

// Pip::_MeSetChoiceNav(this, index): a choice button whose down (2) or left (3) neighbour is disabled gets that
// navigation (NavLeft, NavRight) pointed at nothing, or for the three button choice at the first or third button when
// that one is enabled. (The original inlines XuiControlGetNavigation for the left neighbour, its recursion guard
// included; natively the UI service answers it.)
void Pip___MeSetChoiceNav(uiXuiPip_s* self, uint32_t index) {
  constexpr uint32_t kNavDown = 2;
  constexpr uint32_t kNavLeft = 3;
  char16_t* text = uiTextBuffer();
  const uiXuiHandle down = self->choiceButtons[index];
  if (down != 0) {
    const uiXuiHandle target = uiXuiControlGetNavigation(down, kNavDown, 0, 1);
    if (target != 0 && XuiControlIsEnabled_8262EAD0(target) == 0) {
      text[0] = 0;
      if (self->choiceCount == 3 && index == 2 && XuiControlIsEnabled_8262EAD0(self->choiceButtons[0]) != 0) {
        gl::glStringUnicodePrintf(text, kTextChars, u"button_choice1");  // 0x821579F0
      }
      XuiClass_Scene___MeSetProperty(SceneOfPip(self), self->choiceButtons[index], u"NavLeft", text);
    }
  }
  const uiXuiHandle button = self->choiceButtons[index];
  if (button == 0) {
    return;
  }
  const uiXuiHandle left = uiXuiControlGetNavigation(button, kNavLeft, 0, 1);
  if (left == 0 || XuiControlIsEnabled_8262EAD0(left) != 0) {
    return;
  }
  text[0] = 0;
  if (self->choiceCount == 3 && index == 0 && XuiControlIsEnabled_8262EAD0(self->choiceButtons[2]) != 0) {
    gl::glStringUnicodePrintf(text, kTextChars, u"button_choice3");  // 0x82157A10
  }
  XuiClass_Scene___MeSetProperty(SceneOfPip(self), self->choiceButtons[index], u"NavRight", text);
}
DETIP_NATIVE(sub_8262E398, Pip___MeSetChoiceNav);

// The pip's owner (+1020) and whether it was viewed (+552). Native only.
const void* uiXuiPipGetOwner(const uiXuiPip_s* pip) {
  return pip->owner;
}

uint32_t uiXuiPipGetViewed(const uiXuiPip_s* pip) {
  return pip->viewed;
}

// ---------------------------------------------------------------------------------------------------------------------
// PhotosUploadVisionCardMenu
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kUploadSceneId = 113;
constexpr uint32_t kUploadPipKind = 388;
constexpr uint32_t kStatVisionCardSent = 9052;
constexpr uint32_t kFriendsOnline = 61;
constexpr uint32_t kAbilitySelect = 80;
constexpr uint32_t kButtonGamerCard = 206;
constexpr uint32_t kButtonPrice = 210;

// The upload menu's states.
constexpr int32_t kUploadFriendsLoading = 1;
constexpr int32_t kUploadChoosing = 2;
constexpr int32_t kUploadConfirm = 3;
constexpr int32_t kUploadAffordable = 4;
constexpr int32_t kUploadNotAffordable = 5;
constexpr int32_t kUploadDone = 6;

// The pip of the aid with the arguments: shown for the scene's owner, telling ClearSelection the scene's id when it
// closes. (The guest hands the id over as the callback's word; natively it rides in the context pointer.)
uint32_t ShowUploadPip(uiPhotosUploadVisionCardMenu_s* self, const uint8_t* aid, uiLocTextArgList_s* args) {
  void* context = reinterpret_cast<void*>(static_cast<uintptr_t>(self->scene.scene.id));
  return uiGameShowPipEx(self->scene.scene.owner, kUploadPipKind, 1, 0, aid, args, PhotosUploadVisionCardMenu__ClearSelection, context, 0, 1, 0, kNoHandle, 0);
}

// A text argument list holding the price as a number.
uiLocTextArgList_s* PriceArgs(const uiPhotosUploadVisionCardMenu_s* self) {
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  char16_t* text = uiTextBuffer();
  gl::glStringUnicodePrintf(text, kTextChars, u"%u", self->price);
  const int32_t length = libcmt::lstrlenW(text);
  uiLocTextArgListAddTextArg(args, text, static_cast<uint32_t>(length + 1));
  return args;
}

// The done callback told nothing was sent.
void TellNothing(uiPhotosUploadVisionCardMenu_s* self) {
  self->done(self->doneContext, nullptr, 0, 0);
}

// The upload menu's class table (0x821572B0): the pinata scene's with the menu's init, destroy, tick and message
// handler.
const uiXuiSceneFuncs_s* UploadFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return PhotosUploadVisionCardMenu__OnInit(SceneAs<uiPhotosUploadVisionCardMenu_s>(scene), static_cast<const uiPhotosUploadVisionCardMenuInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { PhotosUploadVisionCardMenu__OnDestroy(SceneAs<uiPhotosUploadVisionCardMenu_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float) { PhotosUploadVisionCardMenu__OnTick(SceneAs<uiPhotosUploadVisionCardMenu_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { PhotosUploadVisionCardMenu__GameMessageHandler(SceneAs<uiPhotosUploadVisionCardMenu_s>(scene), msg); };
  });
}

}  // namespace

// PhotosUploadVisionCardMenu::CreateInstance(handle, out): a new upload menu (scene 113), no pip asked. kXuiOk, or
// kXuiOutOfMemory.
int32_t PhotosUploadVisionCardMenu__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiPhotosUploadVisionCardMenu_s>(object, out, kUploadSceneId, UploadFuncs(), [](uiPhotosUploadVisionCardMenu_s* self) {
    self->state = 0;
    self->friends = nullptr;
    self->gamertagList = nullptr;
    self->gamertag = nullptr;
    self->pip = kNoHandle;
    self->done = nullptr;
    self->doneContext = nullptr;
    self->noFriends = 0;
    self->params = nullptr;
    self->price = 0;
    self->sent = 0;
  });
}
DETIP_NATIVE(sub_826298F0, PhotosUploadVisionCardMenu__CreateInstance);

// PhotosUploadVisionCardMenu::ClearSelection(context) (name proposed; the menu's pips' closed callback, the scene id in
// the context): the menu of a valid handle forgets its pip.
void PhotosUploadVisionCardMenu__ClearSelection(void* context) {
  const uiXuiHandle object = UiSceneObject(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context)));
  if (uiXuiHandleIsValid(object) == 0) {
    return;
  }
  auto* menu = static_cast<uiPhotosUploadVisionCardMenu_s*>(ObjectOfClass(object, g_uploadClass, u"PhotosUploadVisionCardMenu", u"XuiScene"));  // 0x82157274
  menu->pip = kNoHandle;
}
DETIP_NATIVE(sub_8262A378, PhotosUploadVisionCardMenu__ClearSelection);

// PhotosUploadVisionCardMenu::OnDestroy(this): the friends list released, and the scene of its pip played back from its
// transition and forgotten.
void PhotosUploadVisionCardMenu__OnDestroy(uiPhotosUploadVisionCardMenu_s* self) {
  live::liveFriendsList_s* friends = self->friends;
  if (friends != nullptr) {
    live::liveFriendsListRelease(friends);
    self->friends = nullptr;
  }
  if (static_cast<int32_t>(self->pip) == -1) {
    return;
  }
  const uiXuiHandle scene = SceneObject(&self->scene.scene, self->pip);
  if (scene != 0) {
    PlayBack(scene);
  }
  self->pip = kNoHandle;
}
DETIP_NATIVE(sub_82629A80, PhotosUploadVisionCardMenu__OnDestroy);

// PhotosUploadVisionCardMenu::OnInit(this, init): the gamer tag list found, the done callback, its context and the price
// taken from the init block, the pips' aids of the ui params, the friends loading, select off, and the no friends label
// given its text and hidden. Returns 1.
uint32_t PhotosUploadVisionCardMenu__OnInit(uiPhotosUploadVisionCardMenu_s* self, const uiPhotosUploadVisionCardMenuInit_s* init) {
  uiXuiHandle child = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"gamertagList", &child);  // 0x82152948
  self->gamertagList = XuiClassPinataGamertagList___MeEnsureXuiClassPinataGamertagList(child);
  self->done = init->done;
  self->doneContext = init->context;
  self->price = init->price;
  self->params = static_cast<const uiPhotosUploadVisionCardMenuParams_s*>(XuiClass_Scene_Pinata__MeGetDefaultResource(&self->scene, self->scene.scene.sceneId, "aid_misc_pinata_ui_params_cached_"));  // 0x8214BC90
  PhotosUploadVisionCardMenu___MeSetState(self, kUploadFriendsLoading);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilitySelect, 0);
  uiXuiElementGetChildById(self->scene.scene.handle, u"noFriendsLabel", &self->noFriends);  // 0x82152964
  XuiClass_Scene_Pinata__GetTextForElement(&self->scene, uiTextBuffer(), kTextChars, &self->noFriends, nullptr);
  uiSetText(self->noFriends, uiTextBuffer());
  XuiElementSetShow(self->noFriends, 0);
  return 1;
}
DETIP_NATIVE(sub_82629998, PhotosUploadVisionCardMenu__OnInit);

// PhotosUploadVisionCardMenu::OnTick(this): the friends list loaded goes to the choice; once the confirm pip closed, a
// card sent (player stat 9052) finishes and closes, else back to the choice; the affordable pip likewise (sent only
// then), the not affordable one back to the choice.
void PhotosUploadVisionCardMenu__OnTick(uiPhotosUploadVisionCardMenu_s* self) {
  switch (self->state) {
    case kUploadFriendsLoading:
      if (live::liveFriendsListTick(self->friends) != 0) {
        PhotosUploadVisionCardMenu___MeSetState(self, kUploadChoosing);
      }
      break;
    case kUploadConfirm:
      if (static_cast<int32_t>(self->pip) != -1) {
        break;
      }
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatVisionCardSent, player::playerInstGetCurrentPlayer()) != 0) {
        PhotosUploadVisionCardMenu___MeSetState(self, kUploadDone);
        XuiClass_Scene__Close(&self->scene.scene);
      } else {
        PhotosUploadVisionCardMenu___MeSetState(self, kUploadChoosing);
      }
      self->gamertag = nullptr;
      break;
    case kUploadAffordable:
      if (static_cast<int32_t>(self->pip) != -1) {
        break;
      }
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatVisionCardSent, player::playerInstGetCurrentPlayer()) != 0) {
        self->sent = 1;
        PhotosUploadVisionCardMenu___MeSetState(self, kUploadDone);
        XuiClass_Scene__Close(&self->scene.scene);
      } else {
        PhotosUploadVisionCardMenu___MeSetState(self, kUploadChoosing);
      }
      self->sent = 0;
      break;
    case kUploadNotAffordable:
      if (static_cast<int32_t>(self->pip) == -1) {
        PhotosUploadVisionCardMenu___MeSetState(self, kUploadChoosing);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82629B00, PhotosUploadVisionCardMenu__OnTick);

// PhotosUploadVisionCardMenu::GameMessageHandler(this, msg): on a button message (295) select (80) asks to confirm, back
// (81, 82) tells the done callback nothing and closes, 206 shows the chosen friend's gamer card and 210 tells the price
// (affordable or not), each but the gamer card answered; then the pinata scene's own handler.
void PhotosUploadVisionCardMenu__GameMessageHandler(uiPhotosUploadVisionCardMenu_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgButton) {
    switch (ButtonOf(msg)) {
      case kAbilitySelect:
        PhotosUploadVisionCardMenu___MeSetState(self, kUploadConfirm);
        SetHandled(msg, 1);
        break;
      case kAbilityClosePip:
      case kAbilityBackPip:
        TellNothing(self);
        XuiClass_Scene__Close(&self->scene.scene);
        SetHandled(msg, 1);
        break;
      case kButtonGamerCard: {
        const uiXuiGamertagListEntry_s* gamertag = XuiClassPinataGamertagList__GetSelectedGamertag(self->gamertagList);
        platform::online::ShowGamerCardUI(uiSystemInstGetUserIndex(), gamertag->xuid);
        break;
      }
      case kButtonPrice: {
        const bool afford = player::playerCreditsGetCanAfford(player::playerInstGetCurrentPlayer(), self->price) != 0;
        PhotosUploadVisionCardMenu___MeSetState(self, afford ? kUploadAffordable : kUploadNotAffordable);
        SetHandled(msg, 1);
        break;
      }
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_82629CE0, PhotosUploadVisionCardMenu__GameMessageHandler);

// PhotosUploadVisionCardMenu::_MeSetState(this, state): leaving the choice hides the no friends label and turns select
// off. State 1 loads the friends online; 2 fills the list (select and the focus only with friends, the label without);
// 3 takes the chosen friend and asks to confirm with his name; 4 and 5 tell the price (affordable, not affordable); 6
// tells the done callback the friend's name and xuid (none without a friend) and whether the card was sent.
void PhotosUploadVisionCardMenu___MeSetState(uiPhotosUploadVisionCardMenu_s* self, int32_t state) {
  const int32_t old = self->state;
  if (old == state) {
    return;
  }
  if (old == kUploadChoosing) {
    XuiElementSetShow(self->noFriends, 0);
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilitySelect, 0);
  }
  self->state = state;
  switch (state) {
    case kUploadFriendsLoading: {
      live::liveFriendsList_s* friends = nullptr;
      live::liveFriendsListInit(&friends, uiSystemInstGetUserIndex(), kFriendsOnline);
      self->friends = friends;
      break;
    }
    case kUploadChoosing: {
      const uint32_t hasFriends = live::liveFriendsListGetCount(self->friends) != 0 ? 1u : 0u;
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilitySelect, hasFriends);
      XuiClassPinataGamertagList__PopulateList(self->gamertagList, self->friends);
      if (hasFriends != 0) {
        uiXuiElementSetFocus(self->gamertagList->list.handle, self->scene.scene.user);
        XuiContainerSetCurSel(self->gamertagList->list.handle, 0);
      }
      XuiElementSetShow(self->noFriends, hasFriends == 0 ? 1u : 0u);
      break;
    }
    case kUploadConfirm: {
      self->gamertag = XuiClassPinataGamertagList__GetSelectedGamertag(self->gamertagList);
      uiLocTextArgList_s* args = uiLocTextArgListInit();
      const int32_t length = libcmt::lstrlenW(self->gamertag->gamertag);
      uiLocTextArgListAddTextArg(args, self->gamertag->gamertag, static_cast<uint32_t>(length + 1));
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatVisionCardSent, 0);
      self->pip = ShowUploadPip(self, self->params->giftConfirm, args);
      self->sent = 0;
      break;
    }
    case kUploadAffordable: {
      uiLocTextArgList_s* args = PriceArgs(self);
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatVisionCardSent, 0);
      self->pip = ShowUploadPip(self, self->params->shareConfirm, args);
      break;
    }
    case kUploadNotAffordable: {
      uiLocTextArgList_s* args = PriceArgs(self);
      self->pip = ShowUploadPip(self, self->params->notEnoughMoney, args);
      self->sent = 0;
      break;
    }
    case kUploadDone: {
      const uiXuiGamertagListEntry_s* gamertag = self->gamertag;
      if (gamertag != nullptr) {
        self->done(self->doneContext, gamertag->gamertag, gamertag->xuid, self->sent);
      } else {
        self->done(self->doneContext, nullptr, 0, self->sent);
      }
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_8262A038, PhotosUploadVisionCardMenu___MeSetState);

// ---------------------------------------------------------------------------------------------------------------------
// PhotosViewPhoto
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kViewSceneId = 97;

// The viewer's states and the results it tells.
constexpr int32_t kViewOpening = 0;
constexpr int32_t kViewShowing = 1;
constexpr int32_t kViewUploading = 2;
constexpr int32_t kViewClosing = 3;
constexpr uint32_t kViewBack = 0;
constexpr uint32_t kViewAccepted = 1;
constexpr uint32_t kViewClosed = 2;

constexpr uint32_t kAbilityViewClose = 82;
constexpr uint32_t kAbilityViewBack = 196;
constexpr uint32_t kAbilityViewHidden = 197;  // always off here
constexpr uint32_t kAbilityViewUpload = 198;
constexpr uint32_t kAbilityViewAccept = 199;

constexpr const char16_t* kPhotoCornerIds[kPhotosViewCornerRows] = {u"photoTL", u"photoBL", u"photoTR", u"photoBR"};                   // 0x8215736C
constexpr const char16_t* kMainCornerIds[kPhotosViewCornerRows] = {u"cardMainTL", u"cardMainBL", u"cardMainTR", u"cardMainBR"};        // 0x821573AC
constexpr const char16_t* kThumbCornerIds[kPhotosViewCornerRows] = {u"cardThumbTL", u"cardThumbBL", u"cardThumbTR", u"cardThumbBR"};  // 0x8215740C

// The viewer closes with a result: kept, the state 3, and the scene closed.
void CloseWith(uiPhotosViewPhoto_s* self, uint32_t result) {
  self->result = result;
  if (self->state != kViewClosing) {
    self->state = kViewClosing;
  }
  XuiClass_Scene__Close(&self->scene.scene);
}

// The viewer's class table (0x82157470): the pinata scene's with the viewer's init, destroy, tick and message handler.
const uiXuiSceneFuncs_s* ViewFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return PhotosViewPhoto__OnInit(SceneAs<uiPhotosViewPhoto_s>(scene), static_cast<const uiPhotosViewPhotoInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { PhotosViewPhoto__OnDestroy(SceneAs<uiPhotosViewPhoto_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { PhotosViewPhoto__OnTick(SceneAs<uiPhotosViewPhoto_s>(scene), seconds); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { PhotosViewPhoto__GameMessageHandler(SceneAs<uiPhotosViewPhoto_s>(scene), msg); };
  });
}

}  // namespace

// PhotosViewPhoto::CreateInstance(handle, out): a new photo viewer (scene 97), its fields and its init block cleared.
// kXuiOk, or kXuiOutOfMemory.
int32_t PhotosViewPhoto__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiPhotosViewPhoto_s>(object, out, kViewSceneId, ViewFuncs(), [](uiPhotosViewPhoto_s* self) {
    self->state = kViewOpening;
    for (uint32_t row = 0; row < kPhotosViewCornerRows; ++row) {
      self->photoCorners[row] = 0;
      self->mainCorners[row] = 0;
      self->thumbCorners[row] = 0;
    }
    self->hideBarcode = 0;
    self->result = 0;
    gl::glMemClear1(&self->init, 0, sizeof(self->init));
  });
}
DETIP_NATIVE(sub_8262A418, PhotosViewPhoto__CreateInstance);

// PhotosViewPhoto::_MeSetState(this, state) (name proposed): a new state kept; uploading shows the barcode cover (for a
// photo from online) and hands the photo and its data to the photo upload.
void PhotosViewPhoto___MeSetState(uiPhotosViewPhoto_s* self, int32_t state) {
  if (self->state == state) {
    return;
  }
  self->state = state;
  if (state != kViewUploading) {
    return;
  }
  support::supportPinataPhotoThumbnailLayout_s* photo = self->init.photo;
  if (photo->pictureSet != 0) {
    XuiElementSetShow(self->hideBarcode, 1);
  }
  support::supportPinataPhoto_meBeginUpload(self->init.file, photo, self->init.data, self->init.dataSize, self->init.dataB, self->init.dataSizeB, nullptr, nullptr);
}
DETIP_NATIVE(sub_8262AAC0, PhotosViewPhoto___MeSetState);

// PhotosViewPhoto::OnDestroy(this): the four rows of corner images emptied, the closed callback called with its context
// and the result, and no viewer open any more.
void PhotosViewPhoto__OnDestroy(uiPhotosViewPhoto_s* self) {
  for (uint32_t row = 0; row < kPhotosViewCornerRows; ++row) {
    uiXuiImageElementSetImagePath(self->photoCorners[row], EmptyPath());
    uiXuiImageElementSetImagePath(self->mainCorners[row], EmptyPath());
    uiXuiImageElementSetImagePath(self->thumbCorners[row], EmptyPath());
  }
  const uiPhotosViewPhotoClosedFunc closed = self->init.closed;
  if (closed != nullptr) {
    closed(self->init.closedContext, self->result);
  }
  g_viewPhoto = nullptr;
}
DETIP_NATIVE(sub_8262A6C8, PhotosViewPhoto__OnDestroy);

// PhotosViewPhoto::OnTick(this, seconds): an opening viewer shows once its scene is idle; an uploading one tells its
// uploaded callback and hides the barcode cover once the upload is over, and shows again; then the abilities.
void PhotosViewPhoto__OnTick(uiPhotosViewPhoto_s* self, float seconds) {
  const int32_t state = self->state;
  if (state == kViewOpening) {
    if (self->scene.scene.state == 0) {
      self->state = kViewShowing;
    }
  } else if (state == kViewUploading) {
    if (support::supportPinataPhoto_meTickUpload(seconds) != 0) {
      self->init.uploaded(self->init.uploadedContext);
      XuiElementSetShow(self->hideBarcode, 0);
      if (self->state != kViewShowing) {
        self->state = kViewShowing;
      }
    }
  }
  PhotosViewPhoto___MeUpdateAbilities(self);
}
DETIP_NATIVE(sub_8262A760, PhotosViewPhoto__OnTick);

// PhotosViewPhoto::SetPhotoTextures(photo, frame) (name proposed): the open viewer's current row shows the two textures
// (its main and thumbnail card corners), both shown only when both are there.
void PhotosViewPhoto__SetPhotoTextures(const void* photo, const void* frame) {
  uiPhotosViewPhoto_s* view = g_viewPhoto;
  const int32_t row = view->init.row;
  uiXuiSystemImageElementSetTexture(view->mainCorners[row], photo);
  uiXuiSystemImageElementSetTexture(view->thumbCorners[row], frame);
  const uint32_t show = (photo != nullptr && frame != nullptr) ? 1u : 0u;
  XuiElementSetShow(view->mainCorners[row], show);
  XuiElementSetShow(view->thumbCorners[row], show);
}
DETIP_NATIVE(sub_8262AC78, PhotosViewPhoto__SetPhotoTextures);

// PhotosViewPhoto::OnInit(this, init): the init block kept, the twelve corner images found, each hidden and emptied row
// by row, the barcode cover found and hidden, and the viewer the open one. Returns 1.
uint32_t PhotosViewPhoto__OnInit(uiPhotosViewPhoto_s* self, const uiPhotosViewPhotoInit_s* init) {
  if (&self->init != init) {
    std::memcpy(&self->init, init, sizeof(self->init));
  }
  const uiXuiHandle handle = self->scene.scene.handle;
  for (uint32_t row = 0; row < kPhotosViewCornerRows; ++row) {
    uiXuiElementGetChildById(handle, kPhotoCornerIds[row], &self->photoCorners[row]);
  }
  for (uint32_t row = 0; row < kPhotosViewCornerRows; ++row) {
    uiXuiElementGetChildById(handle, kMainCornerIds[row], &self->mainCorners[row]);
  }
  for (uint32_t row = 0; row < kPhotosViewCornerRows; ++row) {
    uiXuiElementGetChildById(handle, kThumbCornerIds[row], &self->thumbCorners[row]);
  }
  for (uint32_t row = 0; row < kPhotosViewCornerRows; ++row) {
    for (const uiXuiHandle element : {self->photoCorners[row], self->mainCorners[row], self->thumbCorners[row]}) {
      XuiElementSetShow(element, 0);
      uiXuiImageElementSetImagePath(element, EmptyPath());
    }
  }
  uiXuiElementGetChildById(handle, u"hideBarcode", &self->hideBarcode);  // 0x82157180
  XuiElementSetShow(self->hideBarcode, 0);
  g_viewPhoto = self;
  return 1;
}
DETIP_NATIVE(sub_8262A4E8, PhotosViewPhoto__OnInit);

// PhotosViewPhoto::GameMessageHandler(this, msg): on a button message (295) close (82), back (196) and accept (199)
// close the viewer with results 2, 0 and 1, and upload (198) starts the upload; each answered. Then the pinata scene's
// own handler.
void PhotosViewPhoto__GameMessageHandler(uiPhotosViewPhoto_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgButton) {
    switch (ButtonOf(msg)) {
      case kAbilityViewClose:
        CloseWith(self, kViewClosed);
        SetHandled(msg, 1);
        break;
      case kAbilityViewBack:
        CloseWith(self, kViewBack);
        SetHandled(msg, 1);
        break;
      case kAbilityViewUpload:
        PhotosViewPhoto___MeSetState(self, kViewUploading);
        SetHandled(msg, 1);
        break;
      case kAbilityViewAccept:
        CloseWith(self, kViewAccepted);
        SetHandled(msg, 1);
        break;
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_8262A7F8, PhotosViewPhoto__GameMessageHandler);

// PhotosViewPhoto::_MeUpdateAbilities(this): only while showing: upload when the photo may be uploaded (Live usable,
// and not an online photo in the guest's garden), accept when the couch cursor may be used, back and close; otherwise
// none of them.
void PhotosViewPhoto___MeUpdateAbilities(uiPhotosViewPhoto_s* self) {
  if (self->state != kViewShowing) {
    for (const uint32_t ability : {kAbilityViewUpload, kAbilityViewHidden, kAbilityViewAccept, kAbilityViewBack, kAbilityViewClose}) {
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, ability, 0);
    }
    return;
  }
  uint32_t upload = 0;
  if (self->init.uploadAllowed != 0 && CanUseLive()) {
    upload = (!JustForFun() || self->init.photo->pictureSet == 0) ? 1u : 0u;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityViewUpload, upload);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityViewHidden, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityViewAccept, support::supportPinataPermissions_meCanUseCouchCursor());
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityViewBack, 1);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityViewClose, 1);
}
DETIP_NATIVE(sub_8262AB48, PhotosViewPhoto___MeUpdateAbilities);

// The open viewer and the fields the journal reads (native only).
uiXuiScene_s* uiJournalPhotosGetViewPhoto() {
  return g_viewPhoto != nullptr ? &g_viewPhoto->scene.scene : nullptr;
}

int32_t* PhotosViewPhotoGetShown(uiXuiScene_s* view) {
  return &SceneAs<uiPhotosViewPhoto_s>(view)->init.row;
}

int32_t PhotosViewPhotoGetSave(const uiXuiScene_s* view) {
  return reinterpret_cast<const uiPhotosViewPhoto_s*>(view)->state;
}

void PhotosViewPhotoClearCallback(uiXuiScene_s* view) {
  SceneAs<uiPhotosViewPhoto_s>(view)->init.closed = nullptr;
}

// A corner element by its word from +476 (0 to 3 the photo's, 4 to 7 the main card's, 8 to 11 the thumbnail card's).
uiXuiHandle PhotosViewPhotoGetImage(const uiXuiScene_s* view, uint32_t word) {
  const auto* self = reinterpret_cast<const uiPhotosViewPhoto_s*>(view);
  const uint32_t row = word % kPhotosViewCornerRows;
  switch (word / kPhotosViewCornerRows) {
    case 0:
      return self->photoCorners[row];
    case 1:
      return self->mainCorners[row];
    default:
      return self->thumbCorners[row];
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// PhotosVisioncard
// ---------------------------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kVisioncardSceneId = 95;
constexpr uint32_t kLogoEnglish = 0;
constexpr uint32_t kLogoJapanese = 1;
constexpr uint32_t kLogoKorean = 2;
constexpr uint32_t kLogoChinese = 3;
constexpr uint32_t kLanguageKorean = 8;
constexpr uint32_t kLanguageChinese = 9;
constexpr uint32_t kLanguageJapanese = 11;
constexpr uint32_t kCodeBuildSize = 257;   // the code joined from the columns, 256 characters at most
constexpr uint32_t kColumnSize = 256;

// strncat_s(dst, size, src, count) as the Microsoft runtime does it: the string appended when the result fits, else the
// destination emptied.
void AppendString(char* dst, uint32_t size, const char* src, uint32_t count) {
  const size_t length = std::strlen(dst);
  const size_t add = strnlen(src, count);
  if (length + add >= size) {
    dst[0] = '\0';
    return;
  }
  std::memcpy(dst + length, src, add);
  dst[length + add] = '\0';
}

// The vision card's class table (0x821575C0): the pinata scene's with the card's message map, init, destroy, open show
// and message handler.
const uiXuiSceneFuncs_s* VisioncardFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.impl.dispatchMessageMap = PhotosVisioncard__DispatchMessageMap;
    table.onInit = +[](uiXuiScene_s* scene, void*) { return PhotosVisioncard__OnInit(SceneAs<uiPhotosVisioncard_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { PhotosVisioncard__OnDestroy(SceneAs<uiPhotosVisioncard_s>(scene)); };
    table.onOpenStart = +[](uiXuiScene_s* scene) { j_XuiClass_Scene__OnOpenShow(SceneAs<uiPhotosVisioncard_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { j_XuiClass_Scene_Pinata__GameMessageHandler(SceneAs<uiPhotosVisioncard_s>(scene), msg); };
  });
}

}  // namespace

// PhotosVisioncard::CreateInstance(handle, out): a new vision card (scene 95), drawn by hand, the open one from now on.
// kXuiOk, or kXuiOutOfMemory.
int32_t PhotosVisioncard__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiPhotosVisioncard_s>(object, out, kVisioncardSceneId, VisioncardFuncs(), [](uiPhotosVisioncard_s* self) {
    self->border = 0;
    self->photo = 0;
    self->barcode = 0;
    for (uiXuiHandle& logo : self->logos) {
      logo = 0;
    }
    self->padlock = 0;
    self->gamertag = 0;
    self->barcodeBrush = 0;
    self->barcodeTexture = {};
    self->borderWidth = 0.0f;
    self->barcodeWidth = 0.0f;
    self->barcodeHeight = 0.0f;
    for (int32_t& side : self->barcodeSides) {
      side = 0;
    }
    for (int32_t& side : self->textureSides) {
      side = 0;
    }
    self->code[0] = '\0';
    self->scene.scene.unknown_160 = 1;  // drawn by hand (the beta's manualRender)
    g_visioncard = self;
  });
}
DETIP_NATIVE(sub_8262AD28, PhotosVisioncard__CreateInstance);

// PhotosVisioncard::DispatchMessageMap(this, msg): a source image request is answered with the barcode's brush and
// handled; the others go to the scene's map.
int32_t PhotosVisioncard__DispatchMessageMap(void* object, uiXuiMessage_s* msg) {
  if (msg->id != kXmGetSourceImage) {
    return XuiClass_Scene__DispatchMessageMap(object, msg);
  }
  static_cast<uiXuiSourceData_s*>(msg->data.get())->brush = static_cast<uiPhotosVisioncard_s*>(object)->barcodeBrush;
  msg->handled = 1;
  return 0;
}
DETIP_NATIVE(sub_8262AE00, PhotosVisioncard__DispatchMessageMap);

// PhotosVisioncard::SetCaption(text) (name proposed): the open card's gamer tag gets the text, shown with the padlock
// when not empty, else both hidden.
void PhotosVisioncard__SetCaption(const char16_t* caption) {
  uiPhotosVisioncard_s* card = g_visioncard;
  XuiTextElementSetText(&card->gamertag, caption);
  const uint32_t show = caption[0] != 0 ? 1u : 0u;
  XuiElementSetShow(card->gamertag, show);
  XuiElementSetShow(card->padlock, show);
}
DETIP_NATIVE(sub_8262B450, PhotosVisioncard__SetCaption);

// PhotosVisioncard::OnDestroy(this): its photo emptied, the barcode's brush destroyed, its texture released, and no card
// open any more.
void PhotosVisioncard__OnDestroy(uiPhotosVisioncard_s* self) {
  uiXuiImageElementSetImagePath(self->photo, EmptyPath());
  const uiXuiHandle brush = self->barcodeBrush;
  if (brush != 0) {
    uiXuiDestroyBrush(brush);
  }
  // Retail releases the texture without a check; natively a missing texture is skipped.
  if (self->barcodeTexture) {
    render::Release(self->barcodeTexture);
  }
  self->barcodeTexture = {};
  g_visioncard = nullptr;
}
DETIP_NATIVE(sub_8262B048, PhotosVisioncard__OnDestroy);

// The card's table's open show: the scene's own.
void j_XuiClass_Scene__OnOpenShow(uiPhotosVisioncard_s* self) {
  XuiClass_Scene__OnOpenShow(&self->scene.scene);
}
DETIP_NATIVE(sub_8262B040, j_XuiClass_Scene__OnOpenShow);

// The card's table's message handler: the pinata scene's own.
void j_XuiClass_Scene_Pinata__GameMessageHandler(uiPhotosVisioncard_s* self, obj::objMsg_s* msg) {
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_8262B0C8, j_XuiClass_Scene_Pinata__GameMessageHandler);

// PhotosVisioncard::OnInit(this): the card's elements found, the logo of the game's language shown (English but for
// Korean, traditional Chinese and Japanese) and the others hidden, the photo emptied, the barcode texture made, the
// border's width taken, the barcode, padlock and gamer tag hidden and the gamer tag emptied. Returns 1.
uint32_t PhotosVisioncard__OnInit(uiPhotosVisioncard_s* self) {
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementGetChildById(handle, u"border", &self->border);  // 0x82157530
  uiXuiElementGetChildById(handle, u"photo", &self->photo);  // 0x82157098
  uiXuiElementGetChildById(handle, u"barcode", &self->barcode);  // 0x82157540
  uiXuiElementGetChildById(handle, u"LOGO_ENG", &self->logos[kLogoEnglish]);  // 0x82157550
  uiXuiElementGetChildById(handle, u"LOGO_JP", &self->logos[kLogoJapanese]);  // 0x82157564
  uiXuiElementGetChildById(handle, u"LOGO_KOR", &self->logos[kLogoKorean]);  // 0x82157574
  uiXuiElementGetChildById(handle, u"LOGO_TC", &self->logos[kLogoChinese]);  // 0x82157588
  uiXuiElementGetChildById(handle, u"padlock", &self->padlock);  // 0x82157598
  uiXuiElementGetChildById(handle, u"gamertag", &self->gamertag);  // 0x821575A8

  const uint32_t language = loc::locMainGetWorkspace().language;
  uint32_t shown;
  if (language == kLanguageKorean) {
    shown = kLogoKorean;
  } else if (language == kLanguageChinese) {
    shown = kLogoChinese;
  } else if (language == kLanguageJapanese) {
    shown = kLogoJapanese;
  } else {
    shown = kLogoEnglish;
  }
  // The shown logo first, then the others in the order the original hides them.
  XuiElementSetShow(self->logos[shown], 1);
  for (const uint32_t logo : {kLogoEnglish, kLogoJapanese, kLogoKorean, kLogoChinese}) {
    if (logo != shown) {
      XuiElementSetShow(self->logos[logo], 0);
    }
  }

  uiXuiImageElementSetImagePath(self->photo, EmptyPath());
  PhotosVisioncard___MeCreateTexture(self);
  float height = 0.0f;
  XuiElementGetBounds(self->border, &self->borderWidth, &height);
  XuiElementSetShow(self->barcode, 0);
  XuiElementSetShow(self->padlock, 0);
  XuiElementSetShow(self->gamertag, 0);
  XuiTextElementSetText(&self->gamertag, u"");  // 0x82119F44
  return 1;
}
DETIP_NATIVE(sub_8262AE30, PhotosVisioncard__OnInit);

// PhotosVisioncard::_MeCreateTexture(this): the barcode element's bounds taken, the offscreen rectangle its sides rounded
// up to 8 pixels and the texture's to 32, the texture made, its brush attached and made the card's image. The original
// also cleared the new texture through a lock; a render texture starts cleared.
void PhotosVisioncard___MeCreateTexture(uiPhotosVisioncard_s* self) {
  XuiElementGetBounds(self->barcode, &self->barcodeWidth, &self->barcodeHeight);
  const auto width = static_cast<int32_t>(self->barcodeWidth);
  const auto height = static_cast<int32_t>(self->barcodeHeight);
  self->barcodeSides[0] = RoundUp(width, kBarcodeAlign);
  self->barcodeSides[1] = RoundUp(height, kBarcodeAlign);
  self->barcodeRect[0] = 0;
  self->barcodeRect[1] = 0;
  self->barcodeRect[2] = self->barcodeSides[0];
  self->barcodeRect[3] = self->barcodeSides[1];
  self->textureSides[0] = RoundUp(width, kBarcodeTextureAlign);
  self->textureSides[1] = RoundUp(height, kBarcodeTextureAlign);
  self->barcodeTexture = render::CreateGameTexture(static_cast<uint32_t>(self->textureSides[0]), static_cast<uint32_t>(self->textureSides[1]), 1, 1, 0, kBarcodeFormat, 0, kBarcodeType);
  uiXuiAttachTextureBrush(self->barcodeTexture, &self->barcodeBrush);
  XuiControlSetImageBrush(self->scene.scene.handle, self->barcodeBrush);
}
DETIP_NATIVE(sub_8262B0D0, PhotosVisioncard___MeCreateTexture);

// PhotosVisioncard::SetCard(card): the open card's code made from a copy of the card: the copy and a blank card after it
// (read once, kind 0) handed to the encoder, its columns joined into one string and kept (128 characters at most); the
// encoder's list cleared and freed, and the code drawn.
void PhotosVisioncard__SetCard(const support::supportPinataPhotoCard_s* card) {
  uiPhotosVisioncard_s* visioncard = g_visioncard;
  uiVisionCard_s copy;
  uiVisionCard_s blank;
  if (static_cast<const void*>(&copy) != static_cast<const void*>(card)) {
    std::memcpy(static_cast<uiVisionCardData_s*>(&copy), card, sizeof(uiVisionCardData_s));
  }
  gl::glMemClear1(&blank, 0, sizeof(blank));
  copy.next = &blank;
  ++blank.headerCount;
  blank.kind = 0;
  uiVisionCardsWorkspace_s* cards = uiVisionGetCardsWorkspace();
  cards->first = &copy;
  support::meVisionEncodeCardBits();
  char code[kCodeBuildSize];
  code[0] = '\0';
  char* column = cards->bits;
  char* name = uiNameBuffer();
  do {
    support::meVisionEncodeColumn(&column, name);
    AppendString(code, kCodeBuildSize, name, kColumnSize);
  } while (column != nullptr);
  CopyString(visioncard->code, kVisioncardCodeSize, code);
  copy.next = nullptr;
  cards->first = nullptr;
  meVisionFreeCards();
  PhotosVisioncard___MeRenderCode(visioncard);
}
DETIP_NATIVE(sub_8262B348, PhotosVisioncard__SetCard);

// The open card and the fields others read (native only).
uiXuiScene_s* uiGetPhotosVisionCard() {
  return g_visioncard != nullptr ? &g_visioncard->scene.scene : nullptr;
}

uiXuiHandle PhotosVisioncardGetImage(const uiXuiScene_s* card) {
  return reinterpret_cast<const uiPhotosVisioncard_s*>(card)->photo;
}

uint32_t PhotosVisioncardGetRenderElement(const uiXuiScene_s* card) {
  return reinterpret_cast<const uiPhotosVisioncard_s*>(card)->barcode;
}

db::dbTexture_s* PhotosVisioncardGetTexture(const uiXuiScene_s* card) {
  return card->dbTexture;
}

}  // namespace detip::native::ui
