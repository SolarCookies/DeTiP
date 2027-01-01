#pragma once

// cursor_tool_bag, native (stage 2): the structures of the bag tool and of the camera tool (stage 1
// game/cursor/cursor_tool/cursor_tool_bag.cpp and the camera functions of cursor_tool_cursor.cpp). The bag tool has no
// fields past the tool every cursor tool starts with (cursorTool_s, 92 bytes): its level says what it holds. The camera
// tool (816 bytes on the guest) takes photos: its reticule and result scenes, the capture texture and the photo's
// buffers, its state, the save requests, the frustum it looks through, the avatars it sees, its zoom effects, the photo
// stats a saved photo unlocks and the pips it shows.
//
// Stage 1 reaches these by offset only; the names are proposed from what the code does with each field. Every guest
// address is a Ptr, so in 32 bit pointer mode the layout is the retail one (checked at the end).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor_types.h"
#include "game/ds/ds_types.h"
#include "game/fx/fx_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_shop_types.h"
#include "ml/ml_isect.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appMainFileUnit_s;     // a content file being written (stage 1 game/app)
struct appMainFileSubUnit_s;  // a file opened on it

}  // namespace detip::native::app

namespace detip::native::render {

struct renderTexture_s;  // a texture made at run time (the guest's D3DTexture)

}  // namespace detip::native::render

namespace detip::native::cursor {

// ---------------------------------------------------------------------------------------------------------------------
// The bag tool (cursorTool_s.level says what it holds)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr int32_t kBagToolSweets = 39;
inline constexpr int32_t kBagToolPacket = 40;
inline constexpr int32_t kBagToolCrate = 41;

// ---------------------------------------------------------------------------------------------------------------------
// The camera tool
// ---------------------------------------------------------------------------------------------------------------------

// The camera's states (cursorToolCamera_s.state).
inline constexpr int32_t kCameraStarting = 0;
inline constexpr int32_t kCameraOpening = 1;
inline constexpr int32_t kCameraIdle = 2;
inline constexpr int32_t kCameraShutter = 3;        // the capture texture made, the shutter heard, the garden held
inline constexpr int32_t kCameraShot = 4;           // the subjects found and the vision card built (tick)
inline constexpr int32_t kCameraWrite = 5;          // the photo's write asked for, the thumbnail opened
inline constexpr int32_t kCameraSave = 6;           // the capture saved as content under the next photo's name
inline constexpr int32_t kCameraSaved = 7;          // the photo stats updated and an autosave
inline constexpr int32_t kCameraSaveFailed = 8;     // the "photofailedtosave" pip, naming the device
inline constexpr int32_t kCameraStorageFull = 9;    // a pip, then a device chosen
inline constexpr int32_t kCameraChooseDevice = 10;  // the device selector open
inline constexpr int32_t kCameraNoDevice = 11;      // a pip; the storage stat cleared
inline constexpr int32_t kCameraShowResult = 12;    // the result scene (the PhotosSlideshow)
inline constexpr int32_t kCameraPutAway = 13;

// A subject of a shot (32 bytes on the guest, a block of the candidates and subjects lists): the avatar, how close
// its nearest point is against the range (0 at the camera), how central it is in the view, whether it can be seen, its
// tag and kind (its tag class), its value, and whether a pinata of kind 0 or 2 is resident (its body flag 80).
struct cursorToolCameraSubject_s {
  Ptr<avatar::avatarInst_s> avatar;  // +0x00
  float closeness;                   // +0x04
  float centrality;                  // +0x08
  int32_t seen;                      // +0x0C
  int32_t tag;                       // +0x10
  int32_t kind;                      // +0x14
  int32_t value;                     // +0x18
  uint32_t resident;                 // +0x1C
};

inline constexpr uint32_t kCameraCueSize = 128;
inline constexpr uint32_t kCameraPhotoSlots = 3;

// cursorToolCamera_s: the tool, then the reticule's and the result scene's handles (-1 for none), the capture texture
// and its size, the photo's size, the state, the saving box (-1 for none), the content file and the file opened on it,
// the photo's two buffers once written and whether they were, the frustum, its field of view and clip distances, the
// candidates and subjects of a shot, the shutter's and the zoom's cue names, the photo's three tag slots (1 once
// counted, else the tag unlocked), the slot unlocked by the photo's kind (-1 for none) and whether every tag is
// unlocked, the shots a stat needs, the extra shots a chance runs over and the chance's range, the vision card and its
// avatar, the zoom effects (running, the zoom last seen, the blur and the sound), the photo's variant type, whether the
// reticule shows, the pip (-1 for none) and whether the request was answered, the device kept while one is chosen, the
// pips' texts and whether the camera holds the garden.
struct cursorToolCamera_s {
  cursorTool_s tool;                                  // +0x000 (its held word hides the reticule)
  uint32_t reticule;                                  // +0x05C
  uint32_t resultScene;                               // +0x060
  Ptr<render::renderTexture_s> captureTexture;        // +0x064
  uint32_t captureWidth;                              // +0x068
  uint32_t captureHeight;                             // +0x06C
  uint32_t photoWidth;                                // +0x070
  uint32_t photoHeight;                               // +0x074
  int32_t state;                                      // +0x078
  uint32_t saving;                                    // +0x07C
  Ptr<app::appMainFileUnit_s> contentUnit;            // +0x080
  Ptr<app::appMainFileSubUnit_s> contentFile;         // +0x084
  uint8_t unknown_088[4];                             // +0x088
  Ptr<render::renderBuffer_s> photoPending;           // +0x08C
  Ptr<render::renderBuffer_s> photoTarget;            // +0x090
  uint8_t unknown_094[4];                             // +0x094
  int32_t photoWritten;                               // +0x098
  ml::mlFrustum_s frustum;                            // +0x09C
  float fov;                                          // +0x144 degrees
  float nearDist;                                     // +0x148
  float farDist;                                      // +0x14C also the range subjects are rated against
  ds::dsList2_s candidates;                           // +0x150 cursorToolCameraSubject_s
  ds::dsList2_s subjects;                             // +0x164 cursorToolCameraSubject_s, the seen ones sorted
  char shutterCue[kCameraCueSize];                    // +0x178
  char zoomCue[kCameraCueSize];                       // +0x1F8
  int32_t newTags[kCameraPhotoSlots];                 // +0x278
  int32_t newSlot;                                    // +0x284
  int32_t allUnlocked;                                // +0x288
  uint32_t statNeeded;                                // +0x28C
  uint32_t statExtra;                                 // +0x290
  uint32_t statChance;                                // +0x294
  Ptr<support::supportPinataPhotoCard_s> card;        // +0x298
  Ptr<avatar::avatarInst_s> cardAvatar;               // +0x29C
  int32_t zoomEffects;                                // +0x2A0
  float lastZoom;                                     // +0x2A4
  Ptr<fx::effectScreenBlur> blur;                     // +0x2A8
  scene::sceneSfxUnit_s zoomSfx;                      // +0x2AC (avatar_types.h's layout of the unit)
  int32_t shotVariant;                                // +0x300
  int32_t reticuleShown;                              // +0x304
  uint32_t pip;                                       // +0x308
  int32_t pipAnswered;                                // +0x30C
  uint32_t keptDevice;                                // +0x310
  uint8_t unknown_314[4];                             // +0x314
  uint8_t pipTextFull[avatar::kAidSize];              // +0x318 the storage full pip's text
  uint8_t pipTextNoDevice[avatar::kAidSize];          // +0x320 the no device pip's text
  int32_t holdsGarden;                                // +0x328
  uint8_t unknown_32C[4];                             // +0x32C
};

// The camera tool of a cursor tool (a tool whose functions are the camera's).
inline cursorToolCamera_s* CameraOf(cursorTool_s* tool) {
  return reinterpret_cast<cursorToolCamera_s*>(tool);
}

// ---------------------------------------------------------------------------------------------------------------------
// The vision card a photo makes (support::supportPinataPhotoCard_s, 2684 bytes, which names only the score so far)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kCardTags = 44;
inline constexpr uint32_t kCardAccessories = 6;
inline constexpr uint32_t kCardFresh = 3;
inline constexpr uint32_t kCardBadges = 16;

// cursorToolCameraCard_s: the fields of a vision card the camera fills: its tags, the coloured accessories of its
// pinata (their tags and colours) and the plain ones, its value cut to three digits and the digits dropped, a fresh
// record, its variant, a wildcard's shots and kind, a photo entry and its badges. Lays the card out from its start, so
// it holds no pointers and is the same in both pointer modes. Belongs in the vision card's own type at consolidation.
struct cursorToolCameraCard_s {
  uint8_t unknown_000[8];                       // +0x000
  uint32_t tagCount;                            // +0x008
  int32_t tags[kCardTags];                      // +0x00C
  uint32_t colouredCount;                       // +0x0BC
  int32_t colouredTags[kCardAccessories];       // +0x0C0
  int32_t colours[kCardAccessories];            // +0x0D8
  uint32_t plainCount;                          // +0x0F0
  int32_t plainTags[kCardAccessories];          // +0x0F4
  uint32_t valueCount;                          // +0x10C
  uint32_t valueDigits;                         // +0x110 the score
  uint32_t valueScale;                          // +0x114 its power of ten
  uint8_t unknown_118[8];                       // +0x118
  uint32_t freshCount;                          // +0x120
  uint32_t fresh[kCardFresh];                   // +0x124
  uint8_t unknown_130[224];                     // +0x130
  uint32_t variantCount;                        // +0x210
  int32_t variant;                              // +0x214
  uint32_t wildcardShots;                       // +0x218
  uint32_t wildcardKind;                        // +0x21C 1, 2 or 3
  uint8_t unknown_220[24];                      // +0x220
  uint32_t entryCount;                          // +0x238
  uint32_t entry;                               // +0x23C
  uint8_t unknown_240[12];                      // +0x240
  uint32_t badgeCount;                          // +0x24C
  uint16_t badges[kCardBadges];                 // +0x250
  uint8_t unknown_270[support::kPhotoCardSize - 0x270];  // +0x270
};

static_assert(sizeof(cursorToolCameraCard_s) == support::kPhotoCardSize);
static_assert(offsetof(cursorToolCameraCard_s, colouredCount) == 188 && offsetof(cursorToolCameraCard_s, plainTags) == 244 && offsetof(cursorToolCameraCard_s, valueCount) == 268);
static_assert(offsetof(cursorToolCameraCard_s, freshCount) == 288 && offsetof(cursorToolCameraCard_s, variantCount) == 528 && offsetof(cursorToolCameraCard_s, wildcardShots) == 536);
static_assert(offsetof(cursorToolCameraCard_s, entryCount) == 568 && offsetof(cursorToolCameraCard_s, badgeCount) == 588 && offsetof(cursorToolCameraCard_s, badges) == 592);

inline cursorToolCameraCard_s* CardOf(support::supportPinataPhotoCard_s* card) {
  return reinterpret_cast<cursorToolCameraCard_s*>(card);
}


// ---------------------------------------------------------------------------------------------------------------------
// The messages the camera builds and reads
// ---------------------------------------------------------------------------------------------------------------------

// 645: a player stat set (+4 the stat, +8 set).
struct cursorToolCameraMsgStat_s {
  obj::objMsg_s header;
  uint32_t stat;
  uint32_t set;
};

// 652: a stat of a tag set (+4 the stat, +8 the tag, +12 set).
struct cursorToolCameraMsgTagStat_s {
  obj::objMsg_s header;
  uint32_t stat;
  int32_t tag;
  uint32_t set;
};

// 160 and 316: an avatar going (+4).
struct cursorToolCameraMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorToolCameraSubject_s) == 32 && sizeof(cursorToolCamera_s) == 816);
static_assert(offsetof(cursorToolCamera_s, state) == 120 && offsetof(cursorToolCamera_s, contentUnit) == 128 && offsetof(cursorToolCamera_s, photoPending) == 140);
static_assert(offsetof(cursorToolCamera_s, photoWritten) == 152 && offsetof(cursorToolCamera_s, frustum) == 156 && offsetof(cursorToolCamera_s, fov) == 324);
static_assert(offsetof(cursorToolCamera_s, candidates) == 336 && offsetof(cursorToolCamera_s, subjects) == 356 && offsetof(cursorToolCamera_s, shutterCue) == 376);
static_assert(offsetof(cursorToolCamera_s, zoomCue) == 504 && offsetof(cursorToolCamera_s, newTags) == 632 && offsetof(cursorToolCamera_s, statNeeded) == 652);
static_assert(offsetof(cursorToolCamera_s, card) == 664 && offsetof(cursorToolCamera_s, zoomEffects) == 672 && offsetof(cursorToolCamera_s, blur) == 680);
static_assert(offsetof(cursorToolCamera_s, zoomSfx) == 684 && offsetof(cursorToolCamera_s, shotVariant) == 768 && offsetof(cursorToolCamera_s, pip) == 776);
static_assert(offsetof(cursorToolCamera_s, keptDevice) == 784 && offsetof(cursorToolCamera_s, pipTextFull) == 792 && offsetof(cursorToolCamera_s, holdsGarden) == 808);
static_assert(sizeof(cursorToolCameraMsgStat_s) == 12 && sizeof(cursorToolCameraMsgTagStat_s) == 16 && sizeof(cursorToolCameraMsgAvatar_s) == 8);
#endif

}  // namespace detip::native::cursor
