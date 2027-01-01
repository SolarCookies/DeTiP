#pragma once

// support_pinata_label, native: the structures of the pinata label files (stage 1 game/support/support_pinata
// support_pinata_label.cpp, support_pinata_label_netsync.cpp and support_pinata_leaderboards.cpp): a label's raw data,
// a label and the label workspace; the journal's leaderboard reads and the leaderboard writes; and the Xbox Live
// Vision card reader the label printing pairs with (its camera, frame buffers and the card reader's edge search).
//
// Stage 1 reads all of these by offset; the names here follow its comments. Every guest address is a Ptr, so in 32 bit
// pointer mode the sizes and offsets are the guest's (checked below).

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/thread/thread_types.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"  // platform::overlapped_s
#include "render/render_types.h"

namespace detip::native::platform {

// The status of an asynchronous operation (platform_win32.h's overlapped_s, which the camera reads and the leaderboard
// reads and writes hold in place) while it runs.
inline constexpr uint32_t kIoPending = 997;  // ERROR_IO_PENDING

}  // namespace detip::native::platform

namespace detip::native::support {

// supportPinataLabelElementData_s (3 bytes, supportPinataLabelElementData_Serialise 82580B30): an element's texture
// index and its two colour indices into the workspace's colour table.
struct supportPinataLabelElementData_s {
  uint8_t texture;
  uint8_t primaryColour;
  uint8_t secondaryColour;
};

// The elements of a label, in raw data order and the order they are named in a save.
inline constexpr uint32_t kLabelElementBackground = 0;
inline constexpr uint32_t kLabelElementBorder = 1;
inline constexpr uint32_t kLabelElementCentre = 2;
inline constexpr uint32_t kLabelElements = 3;

// supportPinataLabelRawData_s (10 bytes, supportPinataLabelRawData_Serialise 82580C70): the three elements and the
// flags.
struct supportPinataLabelRawData_s {
  supportPinataLabelElementData_s elements[kLabelElements];
  uint8_t flags;
};

static_assert(sizeof(supportPinataLabelRawData_s) == 10);

inline constexpr uint8_t kLabelFlagDefault = 0x01;          // the default label's texture
inline constexpr uint8_t kLabelFlagAlternateCentre = 0x02;  // a pattern centre (tinted, over the whole label)
inline constexpr uint8_t kLabelFlagPlain = 0x04;            // the plain texture, tinted

// A label as the net sync unpacks it (supportPinataLabelNetSyncUnpack): whether there is one, then the raw data's
// elements and flags.
struct supportPinataLabelReceived_s {
  int32_t valid;
  supportPinataLabelElementData_s elements[kLabelElements];
  uint8_t flags;
  uint8_t unknown_0E[2];
};

static_assert(sizeof(supportPinataLabelReceived_s) == 16 && offsetof(supportPinataLabelReceived_s, flags) == 13);

// supportPinataLabel_s (48 bytes, supportPinataLabelCreate 825802A0): the raw data, the texture it is drawn into, the
// renderer's texture behind it and whether it must be drawn again.
struct supportPinataLabel_s {
  supportPinataLabelRawData_s rawData;
  uint8_t unknown_0A[2];
  db::dbTexture_s texture;      // its flags get 0x80 once its renderer texture exists
  render::TextureId d3dTexture;  // what D3DDevice_CreateTexture made on the guest
  int32_t dirty;
};

inline constexpr uint8_t kLabelTextureMade = 0x80;  // dbTexture_s.flags once the label's texture is made

// supportPinataLabelGlobals_s: the label globals asset (aid_misc_pinata_tags_globals, tags_globals), the data
// assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): sixteen texts (128 bytes each on the
// console), the json's names[i].name. The label editor's texture lists come from the first four, the element textures
// from the four formats, the units the workspace opens from the next seven, and the last is the cue the editor's bars
// play as they scroll.
inline constexpr uint32_t kLabelGlobalsNameSize = 128;
inline constexpr uint32_t kLabelGlobalsNames = 16;

struct supportPinataLabelGlobals_s {
  std::string names[kLabelGlobalsNames];
};

inline constexpr uint32_t kLabelGlobalsBackgroundList = 0;   // +0
inline constexpr uint32_t kLabelGlobalsBorderList = 1;       // +128
inline constexpr uint32_t kLabelGlobalsCentreListB = 2;      // +256
inline constexpr uint32_t kLabelGlobalsCentreListA = 3;      // +384
inline constexpr uint32_t kLabelGlobalsBackgroundFormat = 4;  // +512
inline constexpr uint32_t kLabelGlobalsBorderFormat = 5;     // +640
inline constexpr uint32_t kLabelGlobalsCentreFormat = 6;     // +768
inline constexpr uint32_t kLabelGlobalsPatternFormat = 7;    // +896
inline constexpr uint32_t kLabelGlobalsTagColours = 8;       // +1024 aid_misc_pinata_tags_colours
inline constexpr uint32_t kLabelGlobalsPlain = 9;            // +1152
inline constexpr uint32_t kLabelGlobalsDefault = 10;         // +1280
inline constexpr uint32_t kLabelGlobalsSpare = 11;           // +1408
inline constexpr uint32_t kLabelGlobalsListUnitB = 12;       // +1536
inline constexpr uint32_t kLabelGlobalsListUnitA = 13;       // +1664
inline constexpr uint32_t kLabelGlobalsListUnitC = 14;       // +1792
inline constexpr uint32_t kLabelGlobalsScrollCue = 15;       // +1920 the bars' scroll cue (XACT_CUE_MENUTOOLS_SHORTDOWN)


// supportPinataLabelColourTable_s: the tag colour table (aid_misc_pinata_tags_colours), the data assetManOpen gives for
// it: the count of colours the tags use, the eleven colours a player's profile colour settings name (indexes into the
// colours, read one based by the tag editor from +4 on the console), then the colours as 0xRRGGBB00 words from +48.
inline constexpr uint32_t kLabelSavedColours = 11;

struct supportPinataLabelColourTable_s {
  int32_t count;
  uint32_t savedColours[kLabelSavedColours];  // a profile colour setting's colour index
  std::vector<uint32_t> colours;              // at least count of them
};

// supportPinataLabelWorkspace_s (444 bytes, supportPinataLabelWorkspaceConstruct 8257F5D0).
inline constexpr uint32_t kLabelWorkspacePlayers = 4;
inline constexpr uint32_t kLabelListUnits = 3;

struct supportPinataLabelWorkspace_s {
  Ptr<supportPinataLabelGlobals_s> globals;
  Ptr<supportPinataLabelColourTable_s> tagColours;
  Ptr<db::dbTexture_s> defaultTexture;  // a default label's texture
  Ptr<db::dbTexture_s> plainTexture;    // a plain label's texture
  Ptr<void> spare;
  Ptr<void> listUnits[kLabelListUnits];  // what the texture lists open (globals 13, 12 and 14)
  supportPinataLabel_s current;          // the label shown on a pinata being labelled
  supportPinataLabel_s own;              // the local player's label
  supportPinataLabel_s players[kLabelWorkspacePlayers];  // the session's players' labels
  int32_t listsLoaded;
  ds::dsList2_s pointerLists[2];   // objects deleted on release
  ds::dsList2_s textureLists[kLabelElements];  // the texture lists: background, border, centre
  ds::dsList2_s tagList;           // the tag texture objects
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataLabel_s) == 48 && offsetof(supportPinataLabel_s, texture) == 12 && offsetof(supportPinataLabel_s, d3dTexture) == 40);
static_assert(sizeof(supportPinataLabelWorkspace_s) == 444 && offsetof(supportPinataLabelWorkspace_s, current) == 32 && offsetof(supportPinataLabelWorkspace_s, listsLoaded) == 320 && offsetof(supportPinataLabelWorkspace_s, tagList) == 424);
#endif

// A rectangle of the offscreen label drawing, in pixels.
struct supportPinataLabelRect_s {
  int32_t left;
  int32_t top;
  int32_t right;
  int32_t bottom;
};

// The leaderboard boards (constant data of the original at 0x820D3940, 197 entries of 24 bytes): the Live view id, the
// pinata species tag, a text id (a named board's own name), and whether the board is an int board (which also says a
// species board needs the species met before the journal shows it).
struct supportPinataLeaderboardBoard_s {
  uint32_t viewId;
  uint32_t unknown_04;
  int32_t tag;
  Ptr<const char> name;
  int32_t isInt;
  uint32_t unknown_14;
};

// The columns of a board (the table after the boards, 0x820D4BB8, 24 bytes a board): the board's own index, the column
// count and each column's type (2 to 8 are written as properties).
inline constexpr uint32_t kLeaderboardBoardColumns = 4;

struct supportPinataLeaderboardColumns_s {
  uint32_t board;
  uint32_t count;
  int32_t types[kLeaderboardBoardColumns];
};

// A column type's text (0x82BA4D60, nine of them).
struct supportPinataLeaderboardColumnName_s {
  int32_t type;
  Ptr<const char> text;
};

inline constexpr uint32_t kLeaderboardBoards = 197;
inline constexpr uint32_t kLeaderboardPlayerBoards = 5;  // boards 0 to 4

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataLeaderboardBoard_s) == 24 && sizeof(supportPinataLeaderboardColumns_s) == 24 && sizeof(supportPinataLeaderboardColumnName_s) == 8);
#endif

// A pending leaderboard row (12 bytes): the board, its value (an int board's value, or a time board's seconds times
// -1000) and its tag.
struct supportPinataLeaderboardPendingRow_s {
  int32_t board;
  union {
    uint32_t value;
    float time;
  };
  int32_t tag;
};

static_assert(sizeof(supportPinataLeaderboardPendingRow_s) == 12);

// The journal's leaderboard reads (0x83D1BFE8) and the leaderboard writes (0x83D1D1A8) hold the leaderboard module's
// read and write in place, so they are laid out in support_pinata_label_pending.h after those.
struct supportPinataLeaderboardRequest_s;
struct supportPinataLeaderboardReads_s;
struct supportPinataLeaderboardWrites_s;

// The Vision card reader.

// A camera image (the frame buffer's +16): its YUY2 pixels, 640 by 480 at 2 bytes a pixel.
struct visionImage_s {
  uint32_t unknown_00;
  Ptr<uint8_t> pixels;
};

// A camera frame buffer (40 bytes): when its frame was taken, its state, its texture, its image, its lock and whether a
// read is filling it.
struct visionFrameBuffer_s {
  uint64_t frameTime;
  int32_t state;
  Ptr<db::dbTexture_s> texture;
  visionImage_s image;
  thread::threadSpinLock_s lock;  // -1 when free
  int32_t busy;
  uint32_t unknown_20;
  uint32_t unknown_24;
};

inline constexpr int32_t kFrameBufferFree = 0;
inline constexpr int32_t kFrameBufferReading = 1;
inline constexpr int32_t kFrameBufferRead = 2;
inline constexpr int32_t kFrameBufferDone = 4;
inline constexpr uint32_t kFrameBuffers = 5;

// The five frame buffers and the lock over them (the vision workspace's +288).
struct visionFrameBuffers_s {
  visionFrameBuffer_s buffers[kFrameBuffers];
  thread::threadSpinLock_s lock;
  uint32_t unknown_CC;
};

// An edge ray (visionEdgeRayInit): its image, state, hits, misses, two histograms of chroma steps, the steps binned, the
// misses in a row, the distance along it, its direction, its side vector and its start.
inline constexpr uint32_t kEdgeRayBins = 10;
inline constexpr int32_t kEdgeRayDone = 7;

struct visionEdgeRay_s {
  Ptr<visionImage_s> image;
  uint32_t state;
  uint32_t hits;
  uint32_t misses;
  uint32_t firstBins[kEdgeRayBins];
  uint32_t secondBins[kEdgeRayBins];
  int32_t binned;
  int32_t missRun;
  float distance;
  ml::mlVec2 direction;
  ml::mlVec2 side;
  ml::mlVec2 start;
};

// An edge probe: a ray cast forward then back from its point, adding up the hits, misses and histograms.
struct visionEdgeProbe_s {
  Ptr<visionImage_s> image;
  uint32_t state;
  ml::mlVec2 point;
  float angle;
  uint32_t hits;
  uint32_t misses;
  uint32_t unknown_1C;
  uint32_t firstSum;
  uint32_t secondSum;
  visionEdgeRay_s ray;
};

// An angle sweep of probes about a point, narrowing around the best angle.
struct visionAngleSweep_s {
  Ptr<visionImage_s> image;
  uint32_t state;
  ml::mlVec2 point;
  ml::mlVec2 lineStart;
  float angle;
  float step;
  float start;
  float end;
  uint32_t side;
  int32_t found;
  float bestAngle;
  int32_t bestHits;
  uint32_t bestMisses;
  visionEdgeProbe_s probe;
};

// The border tracer: it walks from its start along its direction and sweeps where it crosses the card's border.
struct visionBorderTracer_s {
  Ptr<visionImage_s> image;
  uint32_t state;
  int32_t stop;  // set to 1, the walk stops after one step
  ml::mlVec2 position;
  ml::mlVec2 start;
  ml::mlVec2 direction;
  float angle;
  uint32_t side;
  visionAngleSweep_s sweep;
};

// The side finder (the card reader's +4): the four border traces from the card's centre.
struct visionSideFinder_s {
  Ptr<visionImage_s> image;
  uint32_t state;
  ml::mlVec2 start;
  ml::mlVec2 probe;
  ml::mlVec2 centre;
  float angle;
  float lastAngle;
  uint32_t side;
  visionBorderTracer_s tracer;
};

// The pose fit (the card reader's +324): the trial rotation, the best rotation, the image offset, its state, the best
// zoom and summed corner error with each corner's error, the search step, how many steps either side of the best the
// next pass searches, the step the search stops at, the factor the step shrinks by and the rotation's search range.
struct visionPoseFit_s {
  ml::mlRot_s trial;
  ml::mlRot_s best;
  ml::mlVec2 offset;
  uint32_t state;
  float bestZoom;
  float bestError;
  float cornerErrors[4];
  float step;
  float narrow;
  float minStep;
  float stepShrink;
  ml::mlVec low;
  ml::mlVec high;
};

// A side of the card (32 bytes): a point on it, its two ends (where corners were placed), its angle and its score.
struct visionCardSide_s {
  ml::mlVec2 point;
  ml::mlVec2 ends[2];
  float angle;
  int32_t score;
};

// A column reader (52 bytes): its rectangle, the callback that reads its column, and the text it read.
struct visionCardReader_s;
struct visionColumnReader_s;
using visionColumnReadFunc = uint32_t (*)(void* reader, visionCardReader_s* cardReader, visionColumnReader_s* column);
inline constexpr uint32_t kColumnTextSize = 24;
inline constexpr uint32_t kColumnReaders = 8;

struct visionColumnReader_s {
  float rect[4];
  Fn<visionColumnReadFunc> callback;
  uint32_t unknown_14;
  uint32_t unknown_18;
  char text[kColumnTextSize];
};

// What the card read callback is given: the column texts, each led by a word that is nonzero when it was read.
using visionCardReadFunc = uint32_t (*)(const void* records);

// The card reader (the vision workspace's +496).
inline constexpr uint32_t kProfileSamples = 595;
inline constexpr uint32_t kProfileRunWidths = 65;
inline constexpr uint32_t kColumnDigits = 16;

struct visionCardReader_s {
  uint32_t unknown_000;
  visionSideFinder_s finder;
  visionPoseFit_s fit;
  ml::mlVec2 corners[4];        // where neighbouring sides meet
  ml::mlVec2 markerPixels[4];   // the card's markers projected into the image
  visionCardSide_s sides[4];
  int32_t sideCount;
  int32_t bestScore;
  uint8_t unknown_270[12];
  Ptr<visionFrameBuffer_s> frame;  // the frame buffer read
  uint8_t colours[9];              // white, black and red as YUV bytes
  uint8_t unknown_289[3];
  float profile[kProfileSamples];
  uint32_t runWidths[kProfileRunWidths];
  uint8_t unknown_CDC[12];
  uint32_t digits[kColumnDigits];
  int32_t viewport[4];
  ml::mlMtx44 view;
  ml::mlMtx44 projection;
  int32_t unknown_DB8;
  uint8_t unknown_DBC[256];
  int32_t lostSide;  // which side was lost, 1 to 4
  uint8_t unknown_EC0[8];
  visionColumnReader_s columns[kColumnReaders];
  uint8_t unknown_1068[20];
  Fn<visionCardReadFunc> onCardRead;
  Ptr<void> onCardReadContext;
};

// A frame read of the camera (36 bytes): its overlapped status, its state (1 reading, 2 free) and the frame buffer it
// reads into.
struct visionCameraRead_s {
  platform::overlapped_s overlapped;
  int32_t state;
  Ptr<visionFrameBuffer_s> buffer;
};

inline constexpr uint32_t kCameraReads = 2;

// The vision camera (the vision workspace's +24): whether its video waits to be configured, whether it is active, its
// state (0 starting, 2 running), its two frame reads, the reads out, its video, the highlight timers, the scene fade
// and the vision scene's handle (-1 while closed).
struct visionCamera_s {
  int32_t configure;
  int32_t active;
  int32_t state;
  visionCameraRead_s reads[kCameraReads];
  int32_t readsPending;
  Ptr<void> video;
  uint8_t unknown_5C[32];
  float highlightTimers[28];  // four timers, 36 bytes apart: [0], [9], [18], [27]
  float timer236;
  float showTimer;  // how long the scene stays up after the camera last saw a card
  float fade;
  int32_t sceneHandle;
  uint32_t unknown_FC;
  float lightTimer;
};

inline constexpr uint32_t kHighlightTimers = 4;
inline constexpr uint32_t kHighlightTimerStride = 9;

// One of the vision workspace's eight slots (96 bytes).
struct visionSlot_s {
  uint64_t unknown_00;
  uint32_t unknown_08;
  uint32_t unknown_0C;
  uint64_t unknown_10;  // set to all ones
  uint64_t unknown_18;
  uint64_t unknown_20;
  uint64_t unknown_28;
  uint8_t unknown_30[44];
  uint32_t unknown_5C;
};

inline constexpr uint32_t kVisionSlots = 8;

// The vision workspace (VisionGlobal 82654178, at 0x83E9ABE8): whether the camera thread was told to stop and whether
// it has, whether the workspace is set up (once the camera's start mail ran VisionGlobal, with or without a camera), the
// time of the camera's last frame, the camera, the frame buffers, the card reader, its name and its eight slots.
struct visionWorkspace_s {
  std::atomic<int32_t> stopRequested;  // set by the stop mail (0x13); the camera thread's loop ends on it
  std::atomic<int32_t> stopped;        // set by the game thread when the camera thread says it stopped (mail 20)
  std::atomic<int32_t> setUp;          // set once VisionGlobal ran, cleared by the stop mail
  uint32_t unknown_0C;
  uint64_t frameTime;
  visionCamera_s camera;
  visionFrameBuffers_s frameBuffers;
  visionCardReader_s reader;
  uint8_t unknown_1274[28];
  Ptr<const char> name;  // "VisionGlobal"
  uint32_t unknown_1294;
  visionSlot_s slots[kVisionSlots];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(visionEdgeRay_s) == 132 && sizeof(visionEdgeProbe_s) == 172 && sizeof(visionAngleSweep_s) == 232 && sizeof(visionBorderTracer_s) == 276 && sizeof(visionSideFinder_s) == 320);
static_assert(sizeof(visionPoseFit_s) == 100 && sizeof(visionCardSide_s) == 32 && sizeof(visionColumnReader_s) == 52 && sizeof(visionFrameBuffer_s) == 40 && sizeof(visionCameraRead_s) == 36);
static_assert(offsetof(visionCardReader_s, fit) == 324 && offsetof(visionCardReader_s, corners) == 424 && offsetof(visionCardReader_s, sides) == 488 && offsetof(visionCardReader_s, sideCount) == 616);
static_assert(offsetof(visionCardReader_s, frame) == 636 && offsetof(visionCardReader_s, colours) == 640 && offsetof(visionCardReader_s, profile) == 652 && offsetof(visionCardReader_s, runWidths) == 3032);
static_assert(offsetof(visionCardReader_s, digits) == 3304 && offsetof(visionCardReader_s, viewport) == 3368 && offsetof(visionCardReader_s, view) == 3384 && offsetof(visionCardReader_s, projection) == 3448);
static_assert(offsetof(visionCardReader_s, lostSide) == 3772 && offsetof(visionCardReader_s, columns) == 3784 && offsetof(visionCardReader_s, onCardRead) == 4220);
static_assert(offsetof(visionCamera_s, readsPending) == 84 && offsetof(visionCamera_s, highlightTimers) == 124 && offsetof(visionCamera_s, timer236) == 236 && offsetof(visionCamera_s, sceneHandle) == 248 && offsetof(visionCamera_s, lightTimer) == 256);
static_assert(offsetof(visionWorkspace_s, camera) == 24 && offsetof(visionWorkspace_s, frameBuffers) == 288 && offsetof(visionFrameBuffers_s, lock) == 200 && offsetof(visionWorkspace_s, reader) == 496);
static_assert(offsetof(visionWorkspace_s, name) == 4752 && offsetof(visionWorkspace_s, slots) == 4760 && sizeof(visionSlot_s) == 96);
#endif

// A card outline side (36 bytes): its point, its two ends, its angle and whether it is shown (above zero).
struct visionCardOutlineSide_s {
  ml::mlVec2 point;
  ml::mlVec2 ends[2];
  float unknown_18;
  float angle;
  float shown;
};

// The card outline the camera view draws: four sides from +92.
struct visionCardOutline_s {
  uint8_t unknown_00[92];
  visionCardOutlineSide_s sides[4];
};

static_assert(sizeof(visionCardOutlineSide_s) == 36 && offsetof(visionCardOutline_s, sides) == 92);

// Thread message 21 (the card reader's columns read): the texts, the card's position, and its centre in the image.
struct visionCardColumnsMsg_s {
  char texts[kColumnReaders][kColumnTextSize];
  ml::mlVec cardPosition;
  float centreX;
  float zero;
  float centreY;
};

// Thread message 22 (a side found): the side, its point, angle and score.
struct visionCardSideMsg_s {
  uint32_t side;
  ml::mlVec2 point;
  float angle;
  int32_t score;
};

static_assert(sizeof(visionCardColumnsMsg_s) == 216 && sizeof(visionCardSideMsg_s) == 20);

}  // namespace detip::native::support
