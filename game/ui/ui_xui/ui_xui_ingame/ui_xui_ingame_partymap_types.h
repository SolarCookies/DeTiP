#pragma once

// ui_xui_ingame_partymap, native: the party map scene (PartyMap) and its country list (CountryList), the photo
// slideshow (PhotosSlideshow) and its scrolly list (PhotoScrollyList), and the search list (FrontendSearchListItems)
// whose functions link beside them. Each struct keeps the guest's fields in the guest's order after its base; the sizes
// are asserted in 32 bit mode. The game's base classes are the UI classes conversion's (ui_xui_types.h).

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/challenge/challenge_requirement_inst.h"
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges_types.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_xui_pending.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"

namespace detip::native::requirements {
struct reqAnimal_Structure_s;  // an animal's requirements (game/requirements)
}  // namespace detip::native::requirements

namespace detip::native::fs {
struct fsGameEnumInst_s;  // a content enumerator (game/fs)
}  // namespace detip::native::fs

namespace detip::native::ui {

struct JournalCursor_s;  // the journal's cursor (ui_xui_ingame_journal_types.h)
struct uiXuiReqsList_s;  // XuiClassPinataReqsList_c (ui_xui_class_pinata_lists_types.h)

// ---------------------------------------------------------------------------------------------------------------------
// FrontendSearchListItems: the live search's result list
// ---------------------------------------------------------------------------------------------------------------------

// One result shown (8 bytes): its kind and its data.
struct uiFrontendSearchListEntry_s {
  int32_t kind;
  uint32_t data;
};

struct uiFrontendSearchListItems_s {
  uiXuiHyperList_s hyper;
  ds::dsList2_s entries;  // +100 of uiFrontendSearchListEntry_s
  int32_t count;          // +120
};

// ---------------------------------------------------------------------------------------------------------------------
// The party map's data: the player's challenge requirements (game/challenge). The original reads them in place, as 80
// byte records from the requirements' start, so that a record's first two words are the chain words of the country
// before it (its value, the next country to try, and whether every entry of it was passed); natively the party map
// reads the countries' fields by name (ui_xui_ingame_partymap.cpp).
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kPartyMapCountries = 23;  // index 0 is none, 1 to 22 the countries
static_assert(kPartyMapCountries == challenge::kChallengeCountries);

using uiPartyMapData_s = challenge::challengeRequirementInst_s;
using uiPartyMapCountry_s = challenge::challengeRequirementCountry_s;
using uiPartyMapSpecial_s = challenge::challengeRequirementTutorial_s;

// ---------------------------------------------------------------------------------------------------------------------
// CountryList and PartyMap
// ---------------------------------------------------------------------------------------------------------------------

// A country list entry (276 bytes): its text, its kind (2 a country, 3 the special destination), whether it links on,
// the country, its tag and its key.
struct uiCountryListEntry_s {
  char16_t text[128];  // +0
  int32_t kind;        // +256
  int32_t linked;      // +260
  int32_t index;       // +264
  int32_t tag;         // +268
  uint32_t key;        // +272 5172 + the country
};

// CountryList (148 bytes): the party map's list of countries.
struct uiCountryList_s {
  uiXuiHyperList_s hyper;
  ds::dsList2_s countries;            // +100 of uiCountryListEntry_s, room for 43
  int32_t count;                      // +120
  uint32_t unknown_7C;                // +124
  uint32_t goal;                      // +128 the world challenge's goal (the party map's init data's)
  int32_t followFocus;                // +132 the selection follows the focus
  Ptr<uiPartyMapData_s> mapData;      // +136
  int32_t selection;                  // +140 the selection to keep, -1 for none
  int32_t settingSelection;           // +144 set while the code sets the selection
};

// The party map's init data (the challenges' map data): its owner, its callbacks (the answer to a choice, the
// countries ready, the abilities), the map data, the goal and the destination it starts on.
using uiPartyMapInit_s = entity::scenecontrol::entitySceneControlPinataChallengesMapData_s;
using uiPartyMapDestination_s = entity::scenecontrol::challengeDestination_s;

inline constexpr uint32_t kPartyMapCountryCount = 22;

// PartyMap (764 bytes, scene 31).
struct uiPartyMap_s {
  uiXuiScenePinata_s scene;                                                // its owner (+12) the controller
  Ptr<uiCountryList_s> countryList;                                        // +472
  Ptr<uiXuiReqsList_s> requirementsList;                                   // +476
  Ptr<entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s> owner;  // +480 what the callbacks are called with
  Fn<entity::scenecontrol::entitySceneControlPinataChallengesFinishedFunc> answer;  // +484 told the owner's answer to a choice
  Fn<entity::scenecontrol::entitySceneControlPinataChallengesSkipFunc> countriesReady;  // +488
  uint32_t unknown_1EC;                                                    // +492
  Fn<entity::scenecontrol::entitySceneControlPinataChallengesAbilitiesFunc> abilities;  // +496
  Ptr<JournalCursor_s> cursor;                                             // +500
  uiXuiHandle cursorButton;                                                // +504
  int32_t cursorLit;                                                       // +508 the cursor lights up on its next move
  uiPartyMapDestination_s destination;                                     // +512 kind 2 a country, 3 the special one, 4 none
  uiXuiHandle statusText;                                                  // +520
  uiXuiHandle acceptedBackground;                                          // +524
  int32_t countriesChanged;                                                // +528
  uiXuiHandle map;                                                         // +532 the country labels' group
  uiXuiHandle flags[kPartyMapCountryCount];                                // +536
  uiXuiHandle speechBubble;                                                // +624
  Ptr<void> speechBubbleObject;                                            // +628 its XuiClass_SpeechBubble
  uiXuiHandle tutorialImage;                                               // +632
  Ptr<uiPartyMapData_s> mapData;                                           // +636
  int32_t live;                                                            // +640 the selected entry is live
  int32_t partyStarted;                                                    // +644
  Ptr<uiXuiHyperListUnit_s> selectedUnit;                                  // +648 on the requirements list, else null
  uint32_t destinationPip;                                                 // +652 the pip asking for the countries, -1 for none
  scene::sceneSfxUnit_s sfxUnit;                                           // +656 the menu's sound (avatar_types.h's copy)
  uiXuiHandle noCountriesPanel;                                            // +740
  uiXuiHandle monitor;                                                     // +744
  uiXuiHandle screenBack;                                                  // +748
  uiXuiHandle backgroundBits;                                              // +752
  uiXuiHandle background;                                                  // +756
  uiXuiHandle headGroup;                                                   // +760
};

// The message a player is asked about a country with (646): its key, answered with its state.
struct uiObjMsgCountryState_s {
  obj::objMsg_s head;
  uint32_t key;    // +4 5173 + the country
  uint32_t state;  // +8
};

// The player activity message (650): the activity and whether it is on.
struct uiObjMsgPlayerActivity_s {
  obj::objMsg_s head;
  uint32_t activity;  // +4
  uint32_t on;        // +8
};

// A ui action message (295): the action (its id first), and whether it was handled.
struct uiObjMsgUiAction_s {
  obj::objMsg_s head;
  Ptr<const int32_t> action;  // +4 null for none
  Ptr<const void> trigger;    // +8 the action's trigger (supportPinataMsgAction_s): the handled word comes after it
  uint32_t handled;           // +12
};

// ---------------------------------------------------------------------------------------------------------------------
// PhotosSlideshow
// ---------------------------------------------------------------------------------------------------------------------

// A photo (372 bytes): its units (the default image, its thumbnail, its image), whether it is the player's own content
// (else an unlocked image of a slot), its content, the textures read for it, and its image and page slots (-1 for
// none). The content's file record's words after its open file are the slideshow's: opening (+332), opened (+336),
// reading (+340) and read (+344, also the bytes of its page).
struct uiPhoto_s {
  Ptr<const void> unit;                          // +0 the default image's data
  Ptr<const void> thumb;                         // +4 its thumbnail (a db texture or an asset's data)
  Ptr<const void> image;                         // +8
  int32_t isContent;                             // +12
  support::supportPinataPhotoFile_s file;        // +16
  Ptr<render::renderBuffer_s> thumbResource;     // +356 the thumbnail texture read
  Ptr<render::renderBuffer_s> imageResource;     // +360 the image texture read
  int32_t imageSlot;                             // +364
  int32_t pageSlot;                              // +368
};

// The name of a content photo's file (native only: a picture of the pictures folder has one the gallery made up).
inline std::string_view uiPhotoContentName(const uiPhoto_s* photo) {
  return reinterpret_cast<const platform::ContentData_s*>(&photo->file)->fileName;
}

// An image slot (0x2DAE0 bytes): the photo's header (its card, whether it came from online, its tag), its pixels, their
// size and the db texture made around them.
inline constexpr uint32_t kPhotoImageBytes = 0x2D000;

struct uiPhotoImageSlot_s {
  support::supportPinataPhotoThumbnailLayout_s header;  // +0 pictureSet: from online; statsA[0]: the tag
  uint8_t pixels[kPhotoImageBytes];                     // +2752
  uint32_t size;                                        // +0x2DAC0
  db::dbTexture_s texture;                              // +0x2DAC4
};

// A page slot (0x8020 bytes): the photo's page, its size and the db texture made around it.
inline constexpr uint32_t kPhotoPageBytes = 0x8000;

struct uiPhotoPageSlot_s {
  uint8_t data[kPhotoPageBytes];
  uint32_t size;            // +0x8000
  db::dbTexture_s texture;  // +0x8004
};

// uiPhotosSlideshowResource_s: the slideshow's resource ("aid_misc_pinata_ui_params_cached_" of its scene,
// aid_misc_pinata_ui_params_cached_ingamephotosslideshow), the data assetManOpen gives for it (docs/native_install.md
// 10.4, Misc as native records), the json's fields of the same names: the default image's aid, an aid the slideshow
// does not take, six more aids, the four pips' aids and the seconds between two steps through the list. The unlocked
// image patterns after them are read by no native reader yet and stay in the json.
struct uiPhotosSlideshowResource_s {
  uint8_t defaultAid[8];   // +0
  uint8_t unusedAid[8];    // +8
  uint8_t aids[6][8];      // +16
  uint8_t pipAids[4][8];   // +64 ask species, ask other, done, sent
  float stepInterval;      // +96
};

// The params the slideshow opens with (28 bytes, kept at its +472): three tags whose photo opens first (1 once looked
// at), a slot (less 213, -1 for none), whether to open the newest, vision cards received and the pinata of the photo.
struct uiPhotosSlideshowParams_s {
  int32_t newTags[3];                    // +0
  int32_t newSlot;                       // +12
  int32_t openNewest;                    // +16
  Ptr<support::supportPinataPhotoCard_s> receivedCards;  // +20
  Ptr<avatar::avatarInst_s> avatar;      // +24
};

inline constexpr uint32_t kPhotoImageSlots = 3;
inline constexpr uint32_t kPhotoPageSlots = 9;
inline constexpr uint32_t kPhotoResourceAids = 11;
inline constexpr uint32_t kPhotoDeviceSlots = 3;

// A viewer the slideshow lends its photo to (its user at +76).
struct uiPhotoViewer_s;

// PhotosSlideshow (863536 bytes, scene 94).
struct uiPhotosSlideshow_s {
  uiXuiScenePinata_s scene;                         // its owner (+12) the actor its pips are for
  uiPhotosSlideshowParams_s params;                 // +472
  Ptr<uiXuiScrollyList_s> scrollyList;              // +500 the PhotoScrollyList
  ds::dsList2_s photos;                             // +504 of uiPhoto_s
  int32_t loadedCount;                              // +524 the photos of the player's own content
  uint32_t photoTotal;                              // +528
  int32_t state;                                    // +532 1 to 26
  Ptr<fs::fsGameEnumInst_s> enumeration;            // +536
  uint32_t unknown_21C;                             // +540
  uint8_t defaultAid[8];                            // +544 the image of a photo without its own
  uiXuiHandle photoImage;                           // +552
  uint32_t current;                                 // +556
  int32_t previous;                                 // +560
  int32_t stepFrom;                                 // +564 the photo a step left, -1 for none
  int32_t thumbWindowCount;                         // +568
  int32_t thumbWindowFirst;                         // +572
  uint32_t unknown_240;                             // +576
  int32_t imageWindowCount;                         // +580
  int32_t imageWindowFirst;                         // +584
  uint32_t unknown_24C;                             // +588
  uiPhotoImageSlot_s images[kPhotoImageSlots];      // +592
  uint32_t unknown_892F0;                           // +0x892F0
  uint32_t unknown_892F4;                           // +0x892F4
  int32_t pageWindowCount;                          // +0x892F8
  int32_t pageWindowFirst;                          // +0x892FC
  uint32_t unknown_89300;                           // +0x89300
  uiPhotoPageSlot_s pages[kPhotoPageSlots];         // +0x89304
  uint32_t unknown_D1424;                           // +0xD1424
  uint32_t unknown_D1428;                           // +0xD1428
  Ptr<support::supportPinataPhotoFile_s> pendingContent;      // +0xD142C the content of the read in flight
  Ptr<Ptr<render::renderBuffer_s>> pendingTexture;            // +0xD1430 where its texture goes
  uint32_t savingIndicator;                         // +0xD1434 -1 for none
  int32_t pip;                                      // +0xD1438 -1 once it closed
  Ptr<uiPhotoViewer_s> viewer;                      // +0xD143C
  uiXuiHandle photoInfoGroup;                       // +0xD1440
  uiXuiHandle targetIcons[3];                       // +0xD1444
  uiXuiHandle targetValues[3];                      // +0xD1450
  uiXuiHandle gardenTypeIcon;                       // +0xD145C
  uiXuiHandle gardenValue;                          // +0xD1460
  uiXuiHandle nightDayIcon;                         // +0xD1464
  uiXuiHandle playerLevel;                          // +0xD1468
  uiXuiHandle playerIcon;                           // +0xD146C
  uint32_t unknown_D1470[3];                        // +0xD1470
  uint32_t unknown_D147C;                           // +0xD147C
  uint32_t unknown_D1480;                           // +0xD1480
  uint32_t unknown_D1484;                           // +0xD1484
  uint8_t resourceAids[6][8];                       // +0xD1488 the resource's aids after the default one
  uint8_t aidAskSpecies[8];                         // +0xD14B8 the pips of state 7: a species tag, any other tag
  uint8_t aidAskOther[8];                           // +0xD14C0
  uint8_t aidDone[8];                               // +0xD14C8 the pip of state 12
  uint8_t aidSent[8];                               // +0xD14D0 the pip of states 19 and 22
  float stepInterval;                               // +0xD14D8 the seconds between two steps through the list
  float stepTimer;                                  // +0xD14DC
  // +0xD14E0 the unlocked images: a slot's exists and its photo, and the misc photos counted before the player's stat.
  support::supportPinataSaveGameImageList_s imageList;
  uint32_t unknown_D2CE4;                           // +0xD2CE4
  uint32_t newPhotos;                               // +0xD2CE8 the new photos still to show first
  uint32_t unknown_D2CEC;                           // +0xD2CEC
  uint32_t sessionValue;                            // +0xD2CF0
  uint32_t infoScene;                               // +0xD2CF4 the scene of id 95 opened beside it, -1 for none
  uiXuiHandle uploadIcon;                           // +0xD2CF8
  float fadeTimer;                                  // +0xD2CFC
  float fadeLength;                                 // +0xD2D00
  int32_t fadingOut;                                // +0xD2D04
  uiXuiHandle noPhotosNotice;                       // +0xD2D08
  int32_t photosPending;                            // +0xD2D0C
  Ptr<uint32_t> devices[kPhotoDeviceSlots];         // +0xD2D10 entries of the file workspace's device table
  int32_t saving;                                   // +0xD2D1C
  int32_t removeIndex;                              // +0xD2D20 the photo that failed to load, -1 for none
  uint32_t unknown_D2D24;                           // +0xD2D24
  int32_t quit;                                     // +0xD2D28
  uint32_t unknown_D2D2C;                           // +0xD2D2C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(uiFrontendSearchListItems_s, entries) == 100 && offsetof(uiFrontendSearchListItems_s, count) == 120);
static_assert(offsetof(uiFrontendSearchResult_s, data) == 52);
static_assert(sizeof(uiCountryListEntry_s) == 276 && offsetof(uiCountryListEntry_s, key) == 272);
static_assert(sizeof(uiCountryList_s) == 148 && offsetof(uiCountryList_s, mapData) == 136);
static_assert(sizeof(uiPartyMap_s) == 764 && offsetof(uiPartyMap_s, destination) == 512 && offsetof(uiPartyMap_s, flags) == 536);
static_assert(offsetof(uiPartyMap_s, mapData) == 636 && offsetof(uiPartyMap_s, sfxUnit) == 656 && offsetof(uiPartyMap_s, headGroup) == 760);
static_assert(sizeof(uiPhoto_s) == 372 && offsetof(uiPhoto_s, thumbResource) == 356 && offsetof(uiPhoto_s, pageSlot) == 368);
static_assert(sizeof(uiPhotoImageSlot_s) == 0x2DAE0 && offsetof(uiPhotoImageSlot_s, size) == 0x2DAC0);
static_assert(sizeof(uiPhotoPageSlot_s) == 0x8020);
static_assert(sizeof(uiPhotosSlideshowParams_s) == 28 && sizeof(db::dbTexture_s) == 28);
static_assert(offsetof(uiPhotosSlideshow_s, photos) == 504 && offsetof(uiPhotosSlideshow_s, state) == 532 && offsetof(uiPhotosSlideshow_s, images) == 592);
static_assert(offsetof(uiPhotosSlideshow_s, pageWindowCount) == 0x892F8 && offsetof(uiPhotosSlideshow_s, pages) == 0x89304);
static_assert(offsetof(uiPhotosSlideshow_s, pendingContent) == 0xD142C && offsetof(uiPhotosSlideshow_s, viewer) == 0xD143C);
static_assert(offsetof(uiPhotosSlideshowResource_s, stepInterval) == 96);
static_assert(offsetof(uiPhotosSlideshow_s, resourceAids) == 0xD1488 && offsetof(uiPhotosSlideshow_s, stepInterval) == 0xD14D8);
static_assert(offsetof(uiPhotosSlideshow_s, newPhotos) == 0xD2CE8 && offsetof(uiPhotosSlideshow_s, devices) == 0xD2D10);
static_assert(sizeof(uiPhotosSlideshow_s) == 0xD2D30);
#endif

}  // namespace detip::native::ui
