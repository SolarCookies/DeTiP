// ui_xui_frontend_photos_state, native only: the journal photos' shared state. On the guest these are globals the
// photos page (the search list), the player status page, the photo view and the garden read and write in place; their
// pending headers reach them through these accessors. Each keeps the guest's start value.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/ui/ui_xui/ui_xui_frontend_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_pages_pending.h"

namespace detip::native::ui {

namespace {

// The id of a scene that is not open.
constexpr uint32_t kNoScene = 0xFFFFFFFFu;

struct JournalPhotosState {
  ds::dsList2_s list{};                                                   // 0x83D214A4 the photos
  uiJournalPhotoCopy_s copies[kPhotoSlots]{};                             // 0x83DC3658 the photos' copies
  int32_t open = 0;                                                       // 0x83DC3648 the photos page is open
  uint32_t firstShown = 0;                                                // 0x83DC364C the page's first photo, kept while the journal moves on
  uint8_t emptyImage[8]{};                                                // 0x83DC3650 the aid of an empty slot's image
  Ptr<uiJournalDeviceReservation_s> devices[kPhotoDeviceReservations]{};  // 0x83E9A178 the devices the photos are on
  JournalPlayerPhotos_s* openPage = nullptr;                              // 0x83E9A184 the open photos page, null for none
  int32_t saveDone = 0;                                                   // 0x83E9A188 a save's texture is no longer wanted
  uint32_t optionsScene = kNoScene;                                       // 0x82BA124C the options scene the first page opens
  Ptr<void> buffer{};                                                     // 0x82BA4C58 the photos' buffer (glMemAlloc'd), null for none
  uint32_t bufferWord = 0;                                                // 0x82BA4C60
};

JournalPhotosState& State() {
  static JournalPhotosState state;
  return state;
}

}  // namespace

ds::dsList2_s* uiJournalPhotosGetList() {
  return &State().list;
}

uiJournalPhotoCopy_s* uiJournalPhotosGetCopy(uint32_t slot) {
  return &State().copies[slot];
}

int32_t* uiJournalPhotosGetOpen() {
  return &State().open;
}

uint32_t* uiJournalPhotosGetFirstShown() {
  return &State().firstShown;
}

const uint8_t* uiJournalPhotosGetEmptyImage() {
  return State().emptyImage;
}

uint8_t* uiJournalPhotosGetEmptyImageForWrite() {
  return State().emptyImage;
}

Ptr<uiJournalDeviceReservation_s>* uiJournalPhotosGetDevices() {
  return State().devices;
}

JournalPlayerPhotos_s** uiJournalPhotosGetOpenPage() {
  return &State().openPage;
}

int32_t* uiJournalPhotosGetSaveDone() {
  return &State().saveDone;
}

uint32_t* uiJournalPhotosGetOptionsScene() {
  return &State().optionsScene;
}

Ptr<void>* uiJournalPhotosGetBuffer() {
  return &State().buffer;
}

uint32_t* uiJournalPhotosGetBufferWord() {
  return &State().bufferWord;
}

}  // namespace detip::native::ui
