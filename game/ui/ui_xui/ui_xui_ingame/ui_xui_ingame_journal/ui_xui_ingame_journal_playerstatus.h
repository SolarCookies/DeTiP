#pragma once

// ui_xui_ingame_journal_playerstatus, native: the journal's player status page (JournalPlayerStatus, scene 52) and, by
// the original's link order, most of the player photos page's own functions (JournalPlayerPhotos, scene 68: two lists
// of two photos, the photo shown large and the photo copies kept per slot) with the photos page's structure (stage 1
// ui_xui_ingame_journal_playerstatus.cpp). The photos page's init, tick, press and destroy are the frontend search list
// file's (stage 1 ui_xui_frontend_searchlist.cpp); its CreateInstance and getter the player log file's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_awards.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_contents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_residents.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"

namespace detip::native::fs {
struct fsGameEnumInst_s;
}  // namespace detip::native::fs

namespace detip::native::render {
struct renderBuffer_s;
}  // namespace detip::native::render

namespace detip::native::ui {

// JournalPlayerPhotos (scene 68, 628 bytes).
inline constexpr uint32_t kJournalPhotosLists = 2;
inline constexpr uint32_t kJournalPhotosPerList = 2;
inline constexpr uint32_t kJournalPhotosDbTextureBytes = 28;
struct JournalPlayerPhotos_s {
  uiXuiScenePinata_s base;                                 // +0x000
  uiXuiHandle lists[kJournalPhotosLists];                  // +0x1D8 list_Entries1, list_Entries2
  uiXuiHandle cursorButton;                                // +0x1E0
  uiXuiHandle backButton;                                  // +0x1E4 backButton
  uiXuiHandle forwardButton;                               // +0x1E8 forwardButton
  Ptr<JournalPage_s> page;                                 // +0x1EC
  int32_t focused;                                         // +0x1F0 the page's focus as last seen
  Ptr<JournalCursor_s> cursor;                             // +0x1F4
  uint32_t currentList;                                    // +0x1F8 the list with the focus
  int32_t selection;                                       // +0x1FC the current list's selection
  int32_t leaving;                                         // +0x200 an action leaves the page, both lists disabled
  int32_t state;                                           // +0x204 _MeSetState's
  Ptr<fs::fsGameEnumInst_s> enumeration;                   // +0x208 the photo content enumeration
  Ptr<uiJournalPhoto_s> savePhoto;                         // +0x20C the photo whose texture is read
  Ptr<Ptr<render::renderBuffer_s>> saveResult;             // +0x210 where the read's texture goes
  int32_t pending;                                         // +0x214 the photo being copied, -1 for none
  uint32_t pendingSlot;                                    // +0x218 the slot it copies to
  uiXuiHandle noPhotosText;                                // +0x21C shown when there are no photos
  int32_t shown;                                           // +0x220 the pip shown, -1 for none
  uint32_t failedPhoto;                                    // +0x224 the photo that failed to load
  Ptr<render::renderBuffer_s> saveTexture;                 // +0x228
  Ptr<render::renderBuffer_s> slotTextures[kPhotoSlots];   // +0x22C a slot's photo texture, null without one
  uint8_t saveDbTexture[kJournalPhotosDbTextureBytes];     // +0x23C the save texture's db texture
  uint8_t slotDbTexture[kJournalPhotosDbTextureBytes];     // +0x258 the slot texture's db texture
};

// JournalPlayerPhotosList (112 bytes): the journal page list over the photos.
struct JournalPlayerPhotosList_s {
  JournalContentsList_s list;   // +0x00
};

// JournalPlayerStatus (scene 52, 508 bytes): the player's gamertag, rank, cash, garden value and play time.
struct JournalPlayerStatus_s {
  uiXuiScenePinata_s base;       // +0x000
  uiXuiHandle gamertagText;      // +0x1D8 text_Gamertag
  uiXuiHandle rankText;          // +0x1DC text_RankData
  uiXuiHandle cashText;          // +0x1E0 text_CashData
  uiXuiHandle valueText;         // +0x1E4 text_ValueData
  uiXuiHandle daysText;          // +0x1E8 text_DaysData
  uiXuiHandle hoursText;         // +0x1EC text_HoursData
  uiXuiHandle minutesText;       // +0x1F0 text_MinutesData
  uiXuiHandle gamerPicture;      // +0x1F4 image_Gamerpiccy
  Ptr<JournalPage_s> page;       // +0x1F8 the first word of the init data
};

// JournalPlayerPhotos::OnNotifySelChanged serves the residents page too, and the photos page's navigate slot is the
// residents page's: their focused list, selection and leaving flag sit where the residents page's do.
static_assert(offsetof(JournalPlayerPhotos_s, currentList) == offsetof(JournalResidents_s, currentList) && offsetof(JournalPlayerPhotos_s, selection) == offsetof(JournalResidents_s, wantedSelection));
static_assert(offsetof(JournalPlayerPhotos_s, page) == offsetof(JournalResidents_s, page) && offsetof(JournalPlayerPhotos_s, leaving) == offsetof(JournalResidents_s, picking));

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(JournalPlayerPhotos_s) == 628 && offsetof(JournalPlayerPhotos_s, slotTextures) == 556 && offsetof(JournalPlayerPhotos_s, saveDbTexture) == 572);
static_assert(sizeof(JournalPlayerPhotosList_s) == 112 && sizeof(JournalPlayerStatus_s) == 508);
#endif

// ui_xui_ingame_journal_playerstatus.cpp: the photos page's functions.
uint32_t JournalPlayerPhotos__OnNotifySelChanged(uiXuiScene_s* self, uiXuiHandle source, uint32_t a, uint32_t* handled);
int32_t JournalPlayerPhotos___MeComparePhotos(const void* a, const void* b);
void JournalPlayerPhotos___MeInitPageLists(JournalPlayerPhotos_s* self);
void JournalPlayerPhotos___MeUpdateAbilities(JournalPlayerPhotos_s* self);
void JournalPlayerPhotos___MeOnPhotosChecked(JournalPlayerPhotos_s* self);
void JournalPlayerPhotos_meOnSaveTexture(render::renderBuffer_s* texture);
void JournalPlayerPhotos___MeSetPending(JournalPlayerPhotos_s* self, uint32_t slot);
void JournalPlayerPhotos___MeShowSelectedPhoto(JournalPlayerPhotos_s* self);
void JournalPlayerPhotos___MeCopyPhoto(uiJournalPhoto_s* entry, uint32_t slot);
void JournalPlayerPhotos___MeClearShown(uint32_t handle);
void uiXuiIngameJournalPlayerPhotosRegisterClasses();
void JournalPlayerPhotos__GameMessageHandler(JournalPlayerPhotos_s* self, obj::objMsg_s* msg);
void JournalPlayerPhotos___MeSetState(JournalPlayerPhotos_s* self, int32_t state);
uint32_t JournalPlayerPhotosList___MeInitHyperListUnit(JournalPlayerPhotosList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);

// ui_xui_ingame_journal_playerstatus.cpp: the player status page.
const uiXuiSceneFuncs_s* JournalPlayerStatusGetFuncs();  // native only
int32_t JournalPlayerStatus__CreateInstance(uiXuiHandle object, void** out);
void JournalPlayerStatus__GameMessageHandler(JournalPlayerStatus_s* self, obj::objMsg_s* msg);
void j_uiGameSetDefaultInMenuCanDos();
void JournalPlayerStatus__OnTick(JournalPlayerStatus_s* self, float seconds);
uint32_t JournalPlayerStatus__OnInit(JournalPlayerStatus_s* self, const JournalPageInit_s* init);
void JournalPlayerStatus___MeUpdateTime(JournalPlayerStatus_s* self);

}  // namespace detip::native::ui
