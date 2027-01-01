#pragma once

// support_pinata_shop, native: the structures of the shop and service files (support_pinata_shop,
// support_pinata_service and their net sync files) and of the photo upload in support_pinata_permissions.
//
// The services: 0 to 8 the shops of Pinata Central (docs/re/shop.md 1), 10 and 11 the two trap gardens, 12 none. Each
// service has the session key of the player using it (-2 for nobody, 4 for the AI), and each shop a list of the items
// its player bought or marked. The guest keeps these in statics of its own (0x83DC1F70 on); natively they are one
// workspace made on first use (supportPinataServiceGetWorkspace).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"

namespace detip::native::app {

struct appMainFileUnit_s;     // a save content package being worked on (stage 1 game/app/app_main)
struct appMainFileSubUnit_s;  // a file of such a package

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ui {

struct uiXuiObject_s;    // any XUI object
struct uiXuiHtmlText_s;  // the html a text element shows (game/ui)

}  // namespace detip::native::ui

namespace detip::native::render {

struct renderBuffer_s;  // a block of bytes a render call made (the guest's ID3DXBuffer)

}  // namespace detip::native::render

namespace detip::native::support {

// The services.
inline constexpr uint32_t kShopCount = 9;            // the services that are shops
inline constexpr uint32_t kServiceCount = 12;        // also "no service"
inline constexpr uint32_t kServiceDoctor = 2;
inline constexpr uint32_t kServiceInn = 3;
inline constexpr uint32_t kServiceTinker = 6;
inline constexpr uint32_t kServiceHunter = 7;
inline constexpr uint32_t kServicePostOffice = 8;
inline constexpr uint32_t kServiceTrapFirst = 10;
inline constexpr uint32_t kServiceTrapLast = 11;

// The session keys a service holds besides a player's.
inline constexpr int32_t kServiceKeyNobody = -2;
inline constexpr int32_t kServiceKeyAi = 4;

// The players' session keys a request waits for: what to roll back should the player leave.
inline constexpr uint32_t kServiceSessionKeys = 8;

// supportPinataShopItem_s: an item of a shop's list (8 bytes on the guest): the avatar and its data (a price).
struct supportPinataShopItem_s {
  Ptr<avatar::avatarInst_s> avatar;
  int32_t data;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataShopItem_s) == 8);
#endif

// supportPinataServiceWorkspace_s: the services' state, native only (the guest's statics, each named by its address).
struct supportPinataServiceWorkspace_s {
  uint8_t slotKeys[kServiceCount + 1];             // 0x83DC1F70 g_pinataGiftSlotKeys: a signed key per service, then the mail crate's user
  uint8_t keyWaiting[kServiceSessionKeys];         // 0x83DC1FA0 per session key: 0 a purchase, 1 a sale is out
  ds::dsList2_s lists[kShopCount];                 // 0x83DC1FA8 each shop's list of supportPinataShopItem_s
  int32_t listsBuilt;                              // 0x83DC2064 set once the lists are constructed
  int32_t givingToGarden;                          // 0x83DBEC04 set while a list's items are given to the garden
  uint32_t quotePrices[kServiceCount];             // 0x83D1DCC0 the price of each service's open quote
};

// The guest's index of the mail crate's user among the slot keys.
inline constexpr uint32_t kServiceCrateUser = kServiceCount;

// supportPinataPhotoFile_s: the content a photo is written to, as the upload reaches it: the content data
// (XCONTENT_DATA, 308 bytes, its device id first), the file unit and file opened on it, and the submit's flags.
struct supportPinataPhotoFile_s {
  uint32_t deviceId;                         // +0x000 the content data's device
  uint8_t contentRest[304];                  // +0x004 the rest of the content data
  Ptr<app::appMainFileUnit_s> unit;          // +0x134
  Ptr<app::appMainFileSubUnit_s> open;       // +0x138
  int32_t active;                            // +0x13C
  int32_t done;                              // +0x140
  uint8_t unknown_144[8];                    // +0x144
  int32_t submitting;                        // +0x14C set while the photo is submitted
  int32_t targetSet;                         // +0x150 set once the submit chose a target
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(supportPinataPhotoFile_s, unit) == 0x134 && offsetof(supportPinataPhotoFile_s, targetSet) == 0x150);
#endif

// supportPinataPhotoCard_s: a photo's vision card (2684 bytes), as far as the upload reaches it: the score the photo
// earns and its power of ten, the uploads made of it and the last upload's name hash.
inline constexpr uint32_t kPhotoCardSize = 2684;

struct supportPinataPhotoCard_s {
  uint8_t unknown_000[268];  // +0x000
  uint32_t unknown_10C;      // +0x10C cleared when an upload counts
  uint32_t score;            // +0x110
  int32_t scorePower;        // +0x114
  uint8_t unknown_118[232];  // +0x118
  uint32_t uploads;          // +0x200
  uint32_t uploadHash;       // +0x204
  uint32_t uploadWords[2];   // +0x208 cleared with the hash
  uint8_t unknown_210[2156];  // +0x210
};

static_assert(sizeof(supportPinataPhotoCard_s) == kPhotoCardSize);

// supportPinataPhotoThumbnailLayout_s: the block a photo content starts with (2752 bytes): the player's id, whether an
// upload is asked for, whether a card follows and the card, whether the host made it, the two data sizes after it, the
// capture's stats and place, the player's level and score, the garden's kind and whether it was day there. The upload's
// entry is one too. Saved as it is in the content. The full layout of what support_pinata_savegame lays out in part as
// supportPinataPhotoThumbnail_s and supportPinataPhotoSource_s.
inline constexpr uint32_t kPhotoThumbnailSize = 2752;

struct supportPinataPhotoThumbnailLayout_s {
  uint8_t playerId[8];             // +0x000
  int32_t needed;                  // +0x008 an upload is asked for
  int32_t pictureSet;              // +0x00C a card is held (the upload's "saved")
  supportPinataPhotoCard_s card;   // +0x010
  uint32_t host;                   // +0xA8C
  uint32_t sizeA;                  // +0xA90
  uint32_t sizeB;                  // +0xA94
  uint32_t statsA[3];              // +0xA98
  uint32_t statsB[3];              // +0xAA4
  uint32_t place;                  // +0xAB0
  uint32_t level;                  // +0xAB4
  uint32_t score;                  // +0xAB8
  uint8_t kind;                    // +0xABC
  uint8_t daytime;                 // +0xABD
  uint8_t unknown_ABE[2];          // +0xABE
};

static_assert(sizeof(supportPinataPhotoThumbnailLayout_s) == kPhotoThumbnailSize && offsetof(supportPinataPhotoThumbnailLayout_s, sizeA) == 0xA90 && offsetof(supportPinataPhotoThumbnailLayout_s, daytime) == 0xABD);

// supportPinataPhotoUpload_s (0x82BF70F8, 116 bytes on the guest): the photo upload: its mode, the content file, the
// competition entry it shows, the photo's data, the done callback, the buffers of the written card, the submit's
// target and result, the uploaded name and id, and the ui handles it holds open (-1 for none).
using supportPinataPhotoDoneFunc = void (*)(void* argument, uint32_t opened);

struct supportPinataPhotoUpload_s {
  int32_t mode;                                  // +0x00 1 to 8 (supportPinataPhoto_meSetUploadMode)
  Ptr<supportPinataPhotoFile_s> file;            // +0x04
  Ptr<supportPinataPhotoThumbnailLayout_s> entry;      // +0x08 the photo's header: its card and score
  Ptr<const void> data;                          // +0x0C the photo when no card is saved
  uint32_t dataSize;                             // +0x10
  Ptr<const void> dataB;                         // +0x14
  uint32_t dataSizeB;                            // +0x18
  Fn<supportPinataPhotoDoneFunc> doneCallback;   // +0x1C
  Ptr<void> doneArgument;                        // +0x20
  Ptr<render::renderBuffer_s> pending;           // +0x24 the written card's buffer
  Ptr<render::renderBuffer_s> target;            // +0x28
  uint32_t unknown_2C;                           // +0x2C
  int32_t queued;                                // +0x30
  Ptr<supportPinataPhotoFile_s> submitting;      // +0x34 the file the submit works on
  int32_t submitResult;                          // +0x38 the submit's answer, then the result pip's kind
  int32_t submitDetail;                          // +0x3C
  char16_t name[16];                             // +0x40 the uploaded name
  uint32_t id[2];                                // +0x60 the uploaded id (a 64 bit word the guest keeps 4 byte aligned: two words here)
  uint32_t state;                                // +0x68 the pip shown
  uint32_t savingUi;                             // +0x6C
  uint32_t pipsScene;                            // +0x70
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataPhotoUpload_s) == 116 && offsetof(supportPinataPhotoUpload_s, name) == 0x40 && offsetof(supportPinataPhotoUpload_s, pipsScene) == 0x70);
#endif

// The five words a photo request to the save thread carries (after the thread message's header): where the written
// buffers go, the frame header written, two words, and the callback told when it is done.
using supportPinataPhotoWrittenFunc = void (*)(render::renderBuffer_s* pending, render::renderBuffer_s* target);

struct supportPinataPhotoRequestMsg_s {
  Ptr<Ptr<render::renderBuffer_s>> out;
  Ptr<const void> header;
  uint32_t a;
  uint32_t b;
  Fn<supportPinataPhotoWrittenFunc> done;
};

// A list item of the Live front end's search list: four columns, an html text each (8 bytes a column on the guest).
inline constexpr uint32_t kSearchListColumns = 4;

struct supportPinataSearchListColumn_s {
  Ptr<ui::uiXuiHtmlText_s> text;
  uint32_t unknown_04;
};

struct supportPinataSearchListItem_s {
  supportPinataSearchListColumn_s columns[kSearchListColumns];
};

// One of the content open slots (0x82BF614C, eight of 8 bytes): a content value and whether the slot is in use.
inline constexpr uint32_t kContentOpenSlots = 8;

struct supportPinataContentOpenSlot_s {
  uint32_t value;
  int32_t inUse;
};

// What the content's capture callback fills (the photo's two buffers, its stats and place, its picture).
struct supportPinataPhotoCapture_s {
  Ptr<render::renderBuffer_s> bufferA;  // +0x00
  Ptr<render::renderBuffer_s> bufferB;  // +0x04
  uint32_t statsA[3];                   // +0x08
  uint32_t statsB[3];                   // +0x14
  uint32_t place;                       // +0x20
  Ptr<const supportPinataPhotoCard_s> picture;  // +0x24 null for none
};

}  // namespace detip::native::support
