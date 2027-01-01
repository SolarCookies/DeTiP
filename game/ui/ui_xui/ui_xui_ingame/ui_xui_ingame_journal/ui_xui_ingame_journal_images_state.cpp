// ui_xui_ingame_journal_images_state, native only: the journal's unlocked images state. On the guest these are globals
// the images page (JournalUnlockedImages) and the village gossip page read and write in place; their pending header
// reaches them through these accessors. All start cleared, as the guest's do.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_pages_pending.h"

namespace detip::native::ui {

namespace {

// The photo view's corner elements by word from its +476: the photo's (0 to 3) and the main card's (4 to 7), each
// picked by the row it shows.
constexpr uint32_t kViewPhoto = 0;
constexpr uint32_t kViewMain = 4;

struct JournalImagesState {
  ds::dsList2_s images{};                                  // 0x83D214F0 the unlocked images, {seen, index} pairs
  uint32_t pagesOpen = 0;                                  // 0x83E9A1A4 the images pages open
  uint8_t defaultImage[8]{};                               // 0x83E9A1A8 the aid of an image not there
  int32_t lastSeenFirstImage = 0;                          // 0x83E9A1B0 the first image of the page last looked at
  support::supportPinataSaveGameImageList_s* book = nullptr;  // 0x83E9A1B4 the image book, glMemAlloc'd
  JournalUnlockedImages_s* page = nullptr;                 // 0x83E9A1B8 the open images page
};

JournalImagesState& State() {
  static JournalImagesState state;
  return state;
}

}  // namespace

ds::dsList2_s* uiJournalGetImages() {
  return &State().images;
}

uint32_t* uiJournalGetImagesPagesOpen() {
  return &State().pagesOpen;
}

uint8_t* uiJournalGetDefaultImage() {
  return State().defaultImage;
}

int32_t* uiJournalGetLastSeenFirstImage() {
  return &State().lastSeenFirstImage;
}

support::supportPinataSaveGameImageList_s** uiJournalGetImageBook() {
  return &State().book;
}

// The words beside the image book cleared as the last images page goes: the first image last looked at and the open
// page.
void uiJournalClearImageBookWords() {
  State().lastSeenFirstImage = 0;
  State().page = nullptr;
}

JournalUnlockedImages_s** uiJournalGetImagesPage() {
  return &State().page;
}

// The photo view's image (large) or thumbnail element of the row it shows (the view at 0x83E9A1E0, its row at +544).
uiXuiHandle uiJournalLargePhotoGetElement(uint32_t large) {
  uiXuiScene_s* view = uiJournalPhotosGetViewPhoto();
  const uint32_t shown = static_cast<uint32_t>(*PhotosViewPhotoGetShown(view));
  return PhotosViewPhotoGetImage(view, (large != 0 ? kViewMain : kViewPhoto) + shown);
}

}  // namespace detip::native::ui
