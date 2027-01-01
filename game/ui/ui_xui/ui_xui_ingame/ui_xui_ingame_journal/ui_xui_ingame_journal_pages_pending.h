#pragma once

// ui_xui_ingame journal pages, native: what the journal's list pages (awards, computer records, contents, residents,
// player log, player status and photos, most valuable pinatas) call that has no native version yet, beside what the
// group's shared pending header and the journal core's pending header already declare. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native.
//
// A few declarations are not guest functions but structures or fields the original reads inline from classes with no
// native layout yet (the photo scenes and the photos' globals, a saved alert). They are stand ins and accessors, with
// the offsets the original reads.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::render {
struct renderBuffer_s;
}  // namespace detip::native::render

namespace detip::native::ui {

struct JournalPage_s;            // the journal's page record (ui_xui_ingame_journal_types.h)
struct JournalPlayerPhotos_s;    // the player photos page (ui_xui_ingame_journal_playerstatus.h)
struct JournalPlayerPhotosList_s;

// ---------------------------------------------------------------------------------------------------------------------
// The hyper list (ui_xui_class_pinata_lists_types.h): the kinds of link the pages give their units.
// ---------------------------------------------------------------------------------------------------------------------

// The kinds of a unit's link: what following it opens.
inline constexpr int32_t kHyperLinkNone = 0;
inline constexpr int32_t kHyperLinkTag = 1;             // the tag's journal page
inline constexpr int32_t kHyperLinkSavedView = 2;       // a saved alert's view
inline constexpr int32_t kHyperLinkFirstSighting = 10;  // the tag's first sighting cutscene
inline constexpr int32_t kHyperLinkAnimal = 13;         // an animal's page
inline constexpr int32_t kHyperLinkPhoto = 15;          // a photo


// ---------------------------------------------------------------------------------------------------------------------
// Converted by the group, header to come: the photos page's functions these pages call or put in their vtables (stage 1
// ui_xui_frontend_searchlist.cpp, converted elsewhere).
// ---------------------------------------------------------------------------------------------------------------------

// JournalPlayerPhotos (stage 1 ui_xui_frontend_searchlist.cpp): OnInit(this, init) (sub_82612C48), OnDestroy(this)
// (sub_82612F10), OnTick(this, seconds) (sub_82613320), OnPressing(this, control, key) (sub_82613DC0), and
// JournalPlayerPhotosList::GetObjectFromHandle(handle) (sub_82612AF0).
uint32_t JournalPlayerPhotos__OnInit(JournalPlayerPhotos_s* self, void* init);
void JournalPlayerPhotos__OnDestroy(JournalPlayerPhotos_s* self);
void JournalPlayerPhotos__OnTick(JournalPlayerPhotos_s* self, float seconds);
uint32_t JournalPlayerPhotos__OnPressing(JournalPlayerPhotos_s* self, uiXuiHandle control, uint32_t key);
JournalPlayerPhotosList_s* JournalPlayerPhotosList__GetObjectFromHandle(uiXuiHandle handle);
// JournalPlayerPhotosList::CreateInstance(hObj, out) (sub_82612B68) and JournalPlayerPhotos_meSelectionChangeCallback
// (list, item, unit, position, width, height, rotation) (sub_82613F20), the same file's.
int32_t JournalPlayerPhotosList__CreateInstance(uiXuiHandle object, void** out);
void JournalPlayerPhotos_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation);

// ---------------------------------------------------------------------------------------------------------------------
// The photos (stage 1 ui_xui_frontend_searchlist.cpp and ui_xui_ingame_pip.cpp keep them): the globals the photos page
// shares with the photo scenes. Read and written inline.
// ---------------------------------------------------------------------------------------------------------------------

// The read request of a photo: an app file sub unit (app::appMainFileSubUnit_s), whose data (+24) is the photo read.
struct uiJournalPhotoRequest_s;
// A photo of the photos list (340 bytes): the enumerated content (308 bytes: its device at +0, its name at +8, its
// file name at +264), its content and read request, then six words: being read (+324) and read (+328) among them.
inline constexpr uint32_t kPhotoContentBytes = 308;
struct uiJournalPhoto_s {
  uint32_t device;                        // +0x000
  uint8_t unknown_004[4];
  char16_t name[128];                     // +0x008
  char fileName[44];                      // +0x108
  Ptr<void> content;                      // +0x134
  Ptr<uiJournalPhotoRequest_s> request;   // +0x138
  uint32_t unknown_13C;
  uint32_t unknown_140;
  int32_t reading;                        // +0x144
  int32_t read;                           // +0x148
  uint32_t unknown_14C;
  uint32_t unknown_150;
};

// The photo copy of a slot (219848 bytes each, four from 0x83DC3658): its header (2752 bytes, +12 set when it holds a
// photo), then its first data block, its size (+0x2DAC0), its second block and its size (+0x35AC4).
inline constexpr uint32_t kPhotoHeaderBytes = 2752;
inline constexpr uint32_t kPhotoFirstBytes = 0x2DAC0 - kPhotoHeaderBytes;
inline constexpr uint32_t kPhotoSecondBytes = 0x35AC4 - 0x2DAC4;
struct uiJournalPhotoCopy_s {
  uint8_t header[kPhotoHeaderBytes];   // +0x00000
  uint8_t first[kPhotoFirstBytes];     // +0x00AC0
  uint32_t firstSize;                  // +0x2DAC0
  uint8_t second[kPhotoSecondBytes];   // +0x2DAC4
  uint32_t secondSize;                 // +0x35AC4
};
inline constexpr uint32_t kPhotoSlots = 4;

// The photo a read request holds (its +24): its header (2752 bytes, the two block sizes at +2704 and +2708), then its
// two blocks.
struct uiJournalSavePhoto_s {
  uint8_t unknown_000[2704];
  uint32_t firstSize;          // +0xA90
  uint32_t secondSize;         // +0xA94
  uint8_t unknown_A98[kPhotoHeaderBytes - 2712];
};

// The photos (the dsList2_s at 0x83D214A4), the photo copies (0x83DC3658), whether the photos page is open
// (0x83DC3648), the first photo of the page kept while the journal moves on (0x83DC364C), the image of an empty slot
// (0x83DC3650, an aid), the open photos page (0x83E9A184), the flag that tells a save's texture is no longer wanted
// (0x83E9A188), the photo view scene (PhotosViewPhoto, 0x83E9A1E0) and the photo visioncard scene (PhotosVisioncard,
// 0x83E9A1E4).
ds::dsList2_s* uiJournalPhotosGetList();
uiJournalPhotoCopy_s* uiJournalPhotosGetCopy(uint32_t slot);
int32_t* uiJournalPhotosGetOpen();
uint32_t* uiJournalPhotosGetFirstShown();
const uint8_t* uiJournalPhotosGetEmptyImage();
JournalPlayerPhotos_s** uiJournalPhotosGetOpenPage();
int32_t* uiJournalPhotosGetSaveDone();
uiXuiScene_s* uiJournalPhotosGetViewPhoto();
uiXuiScene_s* uiGetPhotosVisionCard();
// The photo view scene's shown slot (+544, -1 for none), its save state (+472) and closed callback word (+528), and
// its image elements (three columns of four from +476). Read and written inline.
int32_t* PhotosViewPhotoGetShown(uiXuiScene_s* view);
int32_t PhotosViewPhotoGetSave(const uiXuiScene_s* view);
void PhotosViewPhotoClearCallback(uiXuiScene_s* view);
uiXuiHandle PhotosViewPhotoGetImage(const uiXuiScene_s* view, uint32_t word);
// The visioncard scene's image element (+476). Read inline. (This and uiGetPhotosVisionCard as in
// ui_xui_ingame_partymap_pending.h.)
uiXuiHandle PhotosVisioncardGetImage(const uiXuiScene_s* card);
// The three device reservations the photos are on (0x83E9A178) and the file workspace's eight reservations
// (appMainFileWorkspace +28 at 0x82BF614C: the device, in use). Read and written inline.
struct uiJournalDeviceReservation_s {
  uint32_t device;
  uint32_t inUse;
};
inline constexpr uint32_t kPhotoDeviceReservations = 3;
inline constexpr uint32_t kFileReservations = 8;
Ptr<uiJournalDeviceReservation_s>* uiJournalPhotosGetDevices();
uiJournalDeviceReservation_s* appMainFileGetReservations();

// ---------------------------------------------------------------------------------------------------------------------
// The ui game and system (stage 1 game/ui).
// ---------------------------------------------------------------------------------------------------------------------

// uiGameAlertSavedView(saved, owner) (sub_825AD660): a saved alert shown again. (As in ui_game.h.)
void uiGameAlertSavedView(const uiGameAlertSaved_s* saved, void* owner);
// uiGameShowPipEx(allsObj, scene, a, b, aid, args, closeCallback, context, c, d, e, f, g) (sub_825B4268): a picture in
// picture shown; its handle. (As in support_pinata_shop_pending.h.)
using uiGamePipClosedFunc = void (*)(void* context);
uint32_t uiGameShowPipEx(void* allsObj, uint32_t scene, uint32_t a, uint32_t b, const uint8_t* aid, uiLocTextArgList_s* args, uiGamePipClosedFunc closeCallback, void* context, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g);
// uiLocTextPinataGetParsedTextFromOpenAsset(data, tag, name, args) (sub_825B5448): a text of an open loc text asset
// filled with the arguments.
const char16_t* uiLocTextPinataGetParsedTextFromOpenAsset(const void* data, const char* tag, const char* name, uiLocTextArgList_s* args);
// uiSceneRenderToTexture(scene) (sub_82293698). (As in support_pinata_shop_pending.h.)
void uiSceneRenderToTexture(uiXuiScene_s* scene);

// A saved alert as the player log reads it (uiGameAlertSaved_s, 584 bytes): its kind (1 an award, 2 a request of
// Langston's, 3 a fight, 4 a first sighting, 5 a mail), the time of day in seconds, the day, its number (-1 for none),
// then by its kind its pinatas, a fight's outcome, an award's aid and whether Langston's request was met (inside the
// aid's second word, where the original reads it), or the mail's text, and whether the mail was received. A stand in
// until ui_game is native.
struct uiJournalSavedAlertPinata_s {
  int32_t tag;                  // +0x014
  int32_t secondTag;            // +0x018
  uint32_t fightOutcome;        // +0x01C
  union {
    uint8_t awardAid[8];        // +0x020
    struct {
      uint32_t unknown_20;
      int32_t met;              // +0x024
    } request;
  };
};
inline constexpr uint32_t kSavedAlertMailChars = 280;
struct uiJournalSavedAlert_s {
  uint32_t kind;                                // +0x000
  uint32_t unknown_004;
  float time;                                   // +0x008
  uint32_t day;                                 // +0x00C
  uint32_t number;                              // +0x010
  union {
    uiJournalSavedAlertPinata_s pinata;         // +0x014
    char16_t mailText[kSavedAlertMailChars];    // +0x014
  };
  int32_t mailReceived;                         // +0x244
};

inline const uiJournalSavedAlert_s* SavedAlertOf(const uiGameAlertSaved_s* alert) {
  return reinterpret_cast<const uiJournalSavedAlert_s*>(alert);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiJournalPhoto_s) == 340 && offsetof(uiJournalPhoto_s, reading) == 324);
static_assert(sizeof(uiJournalPhotoCopy_s) == 219848 && sizeof(uiJournalSavePhoto_s) == kPhotoHeaderBytes);
static_assert(sizeof(uiJournalSavedAlert_s) == 584 && offsetof(uiJournalSavedAlert_s, mailReceived) == 580);
#endif

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// XuiClass_Scene_Pinata::GetObjectFromHandle(handle) (sub_823D0940): native in entity_scenecontrol_pinata_frontend.cpp
// with this signature; its header can not be included beside the journal's (kGuestLoadUnitSize is defined twice).
void* XuiClass_Scene_Pinata__GetObjectFromHandle(uint32_t handle);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38). (As in entity_avatar_pinata_bag_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::loc {

// The loc settings' language (0x82BF18D8 +256). Read inline. (As in ui_xui_ingame_competition_pending.h.)
int32_t locGetLanguage();

}  // namespace detip::native::loc

namespace detip::native::platform::online {

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its gamertag (+28, a wide string).
// Read inline. (As in ui_xui_pinata_pending.h.)
const char16_t* liveUserGroupGetGamertag(uint32_t user);

}  // namespace detip::native::platform::online

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0). (As in actor_body_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// The guest CRT's: operator new(size) (sub_82ADE0B0) and operator delete(block) (sub_82ADF290), wcscoll(a, b)
// (sub_82AE0770, as in pinatajuice_pending.h), wcsncat_s(dst, size, src, count) (sub_82AE05D8), sscanf_s(text,
// format, ...) (sub_82ADEB78, as in support_pinata_shop_pending.h) and lstrlenW(text) (sub_82B0A598, as in
// garden_pending.h).
void* operator_new(uint32_t size);
void operator_delete(void* block);
int32_t wcscoll(const char16_t* a, const char16_t* b);
int32_t wcsncat_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
int32_t sscanf_s(const char* text, const char* format, ...);
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::libcmt
