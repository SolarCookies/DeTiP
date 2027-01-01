#pragma once

// support core, native (stage 2): the structures of the support files outside support_pinata (stage 1 game/support:
// the actor, anim, A*, avatar, camera, frustum, effect, hit, marker list, motion and message helpers) and of the save
// game helpers (support_pinata/support_pinata_savegame.cpp), with the guest's field order and, in 32 bit pointer mode,
// its sizes and offsets (checked at the end). Fields nobody has pinned are unknown_NN, NN the guest offset.
//
// Two support structures already have a native layout elsewhere: supportAvatarTrail_s (pinataactor_body_types.h, the
// pinata body holds one) as far as the body reaches it, and supportPinataSaveGameSlot_s (scene_pinata_saving_pending.h).
// The trail's full layout is supportAvatarTrailLayout_s below, reached through AsAvatarTrailLayout; the save slot is laid
// out here in full under its own name, so the save game files never include the scene's pending header.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/avatar/avatar_types.h"  // support::supportBlendShapeBaseLODMapping_s
#include "game/fs/fs.h"  // platform::ContentData_s
#include "game/pinataactor/pinataactor_body_types.h"  // support::supportAvatarTrail_s
#include "ml/ml_types.h"
#include "platform/platform_win32.h"  // platform::SystemTime_s

namespace detip::native::astar {

struct aStarData_s;

}  // namespace detip::native::astar

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::render {

struct renderBuffer_s;  // a photo's JPEG or the texture read from one (game/render/render_photo.h)

}  // namespace detip::native::render

namespace detip::native::support {

// ---------------------------------------------------------------------------------------------------------------------
// A* seed fill (support_astar_fill.cpp, support_astar_fill_pp.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// What a seed fill asks of each node it reaches: whether it walks on from it, and what it does there (0 ends the fill).
// (node, the node it came from or -1, its depth, the context the fill was given.) The influence maps' flood fill
// (imapPropagateFillCallback) has the same shape.
using supportAStarFillNodeFunc = int32_t (*)(int32_t node, int32_t parent, uint32_t depth, void* context);

// supportAStarFillVisitedNode_s (supportAStarFillVisitedNode_Serialise, 822876C8; 4 bytes).
struct supportAStarFillVisitedNode_s {
  uint32_t isVisited;
};

// supportAStarFillWorkspace_s (supportAStarFillWorkspace_Serialise, 822873D0; 52 bytes): the graph the fill walks, its
// two callbacks, the box it keeps to (x and z at a height of 0), its depth limit, the free space radius successors are
// asked with, whether it keeps its visited marks for the next fill, and a list of visited nodes. The influence maps'
// flood fill scratch (imapPropagateFillScratch_s) starts with the same fields.
struct supportAStarFillWorkspace_s {
  Ptr<astar::aStarData_s> data;               // +0x00
  Fn<supportAStarFillNodeFunc> isIncludedFn;  // +0x04 not asked of the start node
  Fn<supportAStarFillNodeFunc> actionFn;      // +0x08
  ml::mlVec boxXZMin;                         // +0x0C
  ml::mlVec boxXZMax;                         // +0x18
  uint32_t maxDepth;                          // +0x24 nodes at this depth or deeper are dropped
  float freeSpaceRadius;                      // +0x28
  uint32_t isUsingConsecutiveFills;           // +0x2C
  Ptr<ds::dsList_s> visitedNodes;             // +0x30 supportAStarFillVisitedNode_s blocks
};

// An entry of a seed fill's open queue (meOpenQueuePush, 822871C8; 16 bytes, glMemAlloc'd): the next entry, the node,
// the node it came from and its depth.
struct supportAStarFillOpenQueueEntry_s {
  Ptr<supportAStarFillOpenQueueEntry_s> next;
  int32_t node;
  int32_t parent;
  uint32_t depth;
};

// A seed fill's open queue, kept in the fill's frame: its head and tail.
struct supportAStarFillOpenQueue_s {
  Ptr<supportAStarFillOpenQueueEntry_s> head;
  Ptr<supportAStarFillOpenQueueEntry_s> tail;
};

// The words a sector search (supportAStarSearchForUnoccupiedWithSectorExpandEx) hands its spot test and the spot test
// (meIsSpotUnoccupied) hands the A* searches as they are: the original passes them in r9, r10 and its stack slots 8 to
// 11, 13 and 14, and its two searches take them in different places. Kept as words wide enough for a pointer.
struct supportAStarSpotWords_s {
  uintptr_t a;  // r9
  uintptr_t b;  // r10
  uintptr_t c;  // slot 8: zero for no search at all
  uintptr_t d;  // slot 9
  uintptr_t e;  // slot 10
  uintptr_t f;  // slot 11
  uintptr_t g;  // slot 13
  uintptr_t h;  // slot 14
};

// ---------------------------------------------------------------------------------------------------------------------
// The path object's walk (support_avatar_pathobject_input.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// What a walk's node query is asked: (query, from node, graph, to node, kind). Kind 1 asks whether the step is
// allowed, 2 and 4 return the query's answers.
struct supportAvatarPathObjectNodeQuery_s;
using supportAvatarPathObjectTraverseFunc = uint32_t (*)(const supportAvatarPathObjectNodeQuery_s* query, int32_t from, const astar::aStarData_s* graph, int32_t to, int32_t kind);

// The node query a walk hands the A* search (meCalculateMovementDirection, 82289D80, builds one in its frame; 20 bytes):
// the avatar walking, the traverse test, the highest step up allowed (0 for none) and the answers to queries 4 and 2.
struct supportAvatarPathObjectNodeQuery_s {
  Ptr<avatar::avatarInst_s> avatar;                  // +0x00
  Fn<supportAvatarPathObjectTraverseFunc> traverse;  // +0x04
  float maxStep;                                     // +0x08
  uint32_t answer4;                                  // +0x0C
  uint32_t answer2;                                  // +0x10
};

// The node query initialiser a walk is handed (supportAvatarPathObjectInputInitNodeQueryDefault is the one retail uses).
using supportAvatarPathObjectInitQueryFunc = void (*)(avatar::avatarInst_s* avatar, supportAvatarPathObjectNodeQuery_s* query);

// ---------------------------------------------------------------------------------------------------------------------
// Avatars (support_avatar_explode.cpp, support_avatar_trail.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// supportAvatarExplode_BitInfo_s (supportAvatarExplode_BitInfo_Serialise, 82288F28; 8 bytes): one bit of an explode.
struct supportAvatarExplode_BitInfo_s {
  uint32_t inWater;
  float radius;
};

// The modes of an explode: the bits fly, they have settled, the owner fades out.
inline constexpr int32_t kExplodeBursting = 0;
inline constexpr int32_t kExplodeSettled = 1;
inline constexpr int32_t kExplodeFading = 2;

// supportAvatarExplode_s (supportAvatarExplode_Serialise, 82289018; 56 bytes): an avatar broken into its scene graph
// bits: the water splash, the owner, its bits' state, the mode and the timings.
struct supportAvatarExplode_s {
  uint8_t splashAid[8];                         // +0x00 assetId_s
  Ptr<avatar::avatarInst_s> ownerAvatar;        // +0x08
  int32_t numBits;                              // +0x0C
  Ptr<supportAvatarExplode_BitInfo_s> bitInfo;  // +0x10 numBits of them, glMemAlloc'd
  int32_t mode;                                 // +0x14 kExplode*
  float initialGrayscaleRemappingValue;         // +0x18
  float particleEffectScale;                    // +0x1C
  float lifetime;                               // +0x20
  float fadetime;                               // +0x24
  float fullfadetime;                           // +0x28
  uint32_t pauseLifetime;                       // +0x2C
  int32_t splashesCreated;                      // +0x30
  uint8_t unknown_34[4];                        // +0x34
};

// The most emitters a trail keeps.
inline constexpr uint32_t kAvatarTrailEmitters = 8;

// supportAvatarTrail_s in full (36 bytes): the count of the emitter references the trail's callouts made, then the
// references (avatarEmitter ids; a sound handle for a sound callout). pinataactor_body_types.h lays the trail out only
// as far as the pinata body reaches it; the consolidation moves this layout over that one.
struct supportAvatarTrailLayout_s {
  int32_t count;
  uint32_t refs[kAvatarTrailEmitters];
};

static_assert(sizeof(supportAvatarTrailLayout_s) == 36);

inline supportAvatarTrailLayout_s* AsAvatarTrailLayout(supportAvatarTrail_s* trail) {
  return reinterpret_cast<supportAvatarTrailLayout_s*>(trail);
}

// The most LOD versions a base blend shape is mapped to.
inline constexpr uint32_t kBlendShapeMappingLods = 8;

// supportBlendShapeIndividualMapping_s in full (40 bytes on the guest): a base blend shape's name (the model's own
// string), its index among all the model's blend shape names and the indices of its LOD versions (-1 for none).
// avatar_pending.h lays the same record out for the avatar module, which cannot include this header.
struct supportBlendShapeIndividualMappingLayout_s {
  Ptr<const char> name;
  int32_t baseWeightIndex;
  int32_t lodWeightIndex[kBlendShapeMappingLods];
};

inline supportBlendShapeIndividualMappingLayout_s* AsBlendShapeMappingLayout(supportBlendShapeIndividualMapping_s* mapping) {
  return reinterpret_cast<supportBlendShapeIndividualMappingLayout_s*>(mapping);
}

// ---------------------------------------------------------------------------------------------------------------------
// Motion (support_motion.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// What supportMotionUpdateVelocity hands the Euler integration (20 bytes in its frame): the target velocity, the gain
// and the limit of the acceleration toward it.
struct supportMotionEulerData_s {
  ml::mlVec target;
  float gain;
  float limit;
};

// ---------------------------------------------------------------------------------------------------------------------
// The save game (support_pinata_savegame.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// The builders of a slot's data: the data a save writes (glMemAlloc'd) and its size in bytes.
using supportPinataSaveGameBuildDataFunc = void* (*)();
using supportPinataSaveGameDataSizeFunc = uint32_t (*)(const void* data);

// supportPinataSaveGameSlot_s (60 bytes): a save slot of the table at 0x82BA4838 (0 the garden, 1 the profile, 2 the just
// for fun garden), and the content record at 0x82BA4C30, which has the same layout. Its names and builders are the
// guest's constant data; the thumbnail fields are filled when the thumbnail is loaded (supportPinataSaveGameLoadThumbnail
// is given the slot) and handed to the save content when it is made.
struct supportPinataSaveGameSlot_s {
  Fn<supportPinataSaveGameBuildDataFunc> buildData;     // +0x00 the slot's data, as the scene's saving writes it
  Fn<supportPinataSaveGameBuildDataFunc> buildNewData;  // +0x04 the builder of a new content's data
  Fn<supportPinataSaveGameDataSizeFunc> dataSize;       // +0x08 the bytes of the data built
  Ptr<const char> device;                               // +0x0C the drive name of the content's package
  Ptr<const char> fileName;                             // +0x10 the file the saves are written to
  Ptr<const char> prefix;                               // +0x14 the save name's prefix
  Ptr<const char> displayName;                          // +0x18 the fallback display name
  int32_t tiedToPlayer;                                 // +0x1C the save names carry the player's id
  uint32_t maxFileSize;                                 // +0x20
  Ptr<const char> thumbnailAsset;                       // +0x24 the thumbnail's asset (aid_xenontv_pinata_*), loaded when the saving starts
  Ptr<void> thumbnailData;                              // +0x28
  uint32_t thumbnailSize;                               // +0x2C
  int32_t thumbnailRead;                                // +0x30 set once the thumbnail was read
  int32_t thumbnailError;                               // +0x34 the open's or read's error
  uint32_t fileFlags;                                   // +0x38
};

// supportPinataSaveGameThumbnail_s: a save thumbnail (aid_xenontv_pinata_<name>), the image the dashboard showed beside
// a save, as the xenontv loader (assets/loaders/xenontv.cpp) gives it from content/xenontv/<name>.json and its
// PNG file (docs/native_install.md 10.4, Xenontv). On the console the save code read the PNG file by path
// (GAME:\gardensave.png). The PNG is the form a save content takes its thumbnail in, so it is kept as its file's bytes.
struct supportPinataSaveGameThumbnail_s {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> png;
};

inline constexpr uint32_t kSaveGameSlots = 3;
inline constexpr uint32_t kSaveGameSlotGarden = 0;
inline constexpr uint32_t kSaveGameSlotProfile = 1;
inline constexpr uint32_t kSaveGameSlotJustForFun = 2;

// The save game header (supportPinataSaveGameSetupHeader, 82591A50; 48 bytes): the time it was made, a version, the
// garden's id, whether the player's tool may be used, whether the garden is empty, the player's id and the player's
// garden count. A save file holds it big endian; the scene's saving writes it out.
struct supportPinataSaveGameHeader_s {
  platform::SystemTime_s time;  // +0x00
  uint32_t version;             // +0x10 1
  uint32_t gardenId;            // +0x14
  uint32_t toolUseable;         // +0x18
  uint32_t playerId[2];         // +0x1C the player's 64 bit id, high word first
  uint32_t empty;               // +0x24
  uint32_t gardenCount;         // +0x28 the player's stat 9203
  uint32_t unknown_2C;          // +0x2C 0
};

static_assert(sizeof(supportPinataSaveGameHeader_s) == 48);

// The content data a copy of a save header fills (supportPinataSaveGameCopyHeader, 8258FA40): the console's content
// data, then eight words the copy clears.
struct supportPinataSaveGameContentHeader_s {
  platform::ContentData_s content;
  uint32_t extra[8];
};

// One image of the unlocked image list (24 bytes): its main and thumbnail aids, whether the main one exists and its
// index among the images shown.
struct supportPinataSaveGameImage_s {
  uint8_t mainAid[8];   // +0x00 assetId_s
  uint8_t thumbAid[8];  // +0x08 assetId_s
  uint32_t exists;      // +0x10
  uint32_t index;       // +0x14
};

inline constexpr uint32_t kSaveGameImages = 256;

// The unlocked image list the journal and the photo slideshow show (supportPinataSaveGame_meBuildUnlockedImageList,
// 8258FB70): the images, then the count of misc ones.
struct supportPinataSaveGameImageList_s {
  supportPinataSaveGameImage_s images[kSaveGameImages];  // +0x0000
  uint32_t miscCount;                                    // +0x1800
};

// The thumbnail block a save is shown with (supportPinataSaveGame_meAllocThumbnail, 82590AD0; 2752 bytes before its
// data): two sizes of the data that follows it.
struct supportPinataPhotoThumbnail_s {
  uint8_t unknown_000[2704];
  uint32_t dataSizeA;  // +0xA90
  uint32_t dataSizeB;  // +0xA94
  uint8_t unknown_A98[40];
};

static_assert(sizeof(supportPinataPhotoThumbnail_s) == 2752);

// What a photo's stats are taken from (the photo module's source, read by supportPinataSaveGamePhotoStatsFromGarden
// and ...FromEntry): laid out as far as those two reach it.
struct supportPinataPhotoSource_s {
  uint8_t unknown_000[12];
  int32_t isCompetitionEntry;  // +0x00C
  uint8_t unknown_010[272];
  uint32_t score;              // +0x120
  int32_t scorePower;          // +0x124 the score is score times ten to this
  uint8_t unknown_128[260];
  uint32_t entryValue;         // +0x22C
  uint8_t unknown_230[2152];
  int32_t tags[3];             // +0xA98
  uint32_t counts[6];          // +0xAA4 the fourth (+0xAB0) is the entry's rank, one based
  uint8_t level;               // +0xABC
  uint8_t levelIsFinal;        // +0xABD three more levels when clear
  uint8_t unknown_ABE[2];
};

static_assert(offsetof(supportPinataPhotoSource_s, tags) == 2712 && offsetof(supportPinataPhotoSource_s, level) == 2748 && offsetof(supportPinataPhotoSource_s, entryValue) == 556);

// The stats a submitted photo carries (68 bytes): when it was submitted and taken, then nine values.
struct supportPinataPhotoStats_s {
  platform::SystemTime_s submitted;  // +0x00
  platform::SystemTime_s taken;      // +0x10
  float values[9];                   // +0x20
};

static_assert(sizeof(supportPinataPhotoStats_s) == 68);

// The states of a photo submit.
inline constexpr int32_t kPhotoSubmitIdle = 0;
inline constexpr int32_t kPhotoSubmitWaiting = 1;
inline constexpr int32_t kPhotoSubmitRunning = 2;
inline constexpr int32_t kPhotoSubmitDone = 3;

// What a finished photo submit tells: its result code and value.
using supportPinataPhotoSubmitDoneFunc = void (*)(uint32_t result, uint32_t value);

// The photo submit (0x82BF7170; names proposed): its state, the stats sent, the submit's arguments, its source, its
// task, the result, the done callback and how long it has run.
struct supportPinataPhotoSubmit_s {
  int32_t state;                                  // +0x00 kPhotoSubmit*
  supportPinataPhotoStats_s stats;                // +0x04
  Ptr<const void> data;                           // +0x48 the photo's data
  uint32_t size;                                  // +0x4C its bytes
  Ptr<const supportPinataPhotoSource_s> source;   // +0x50
  uint32_t unknown_54;                            // +0x54
  uint64_t packed;                                // +0x58 four 16 bit values a competition entry's stats take
  uint32_t task;                                  // +0x60 the online task, 0 for none
  uint32_t user;                                  // +0x64 the user who submits it
  uint32_t result;                                // +0x68
  uint32_t resultValue;                           // +0x6C
  Fn<supportPinataPhotoSubmitDoneFunc> doneCallback;  // +0x70
  float elapsed;                                  // +0x74
};

// The photo request the vision card reader's thread services (0x83E9C590; names proposed): 1 writes a photo, 2 reads
// one. The vision thread's mail fills it (messages 23 and 25, game/vision/vision_thread.cpp), each from the five words
// of the request (supportPinataPhotoRequestMsg_s), and posts the result to the game thread with the callback.
inline constexpr int32_t kPhotoRequestWrite = 1;
inline constexpr int32_t kPhotoRequestRead = 2;

// A photo request's callback (as support_pinata_shop_types.h declares it): a write's photo and thumbnail, or a read's
// texture and null.
using supportPinataPhotoWrittenFunc = void (*)(render::renderBuffer_s* pending, render::renderBuffer_s* target);

// Where a photo write's buffers go (the camera's photoPending, photoTarget and the word after them, the upload's pending,
// target and unknown_2C): the third word says whether a thumbnail is made as well.
struct supportPinataPhotoWriteSlots_s {
  Ptr<render::renderBuffer_s> photo;
  Ptr<render::renderBuffer_s> thumbnail;
  uint32_t withThumbnail;
};

struct supportPinataPhotoRequest_s {
  int32_t request;                                // +0x00
  Ptr<supportPinataPhotoWriteSlots_s> writeSlots;  // +0x04 the write's
  Ptr<const void> writeTexture;                   // +0x08 the texture written (the camera's capture)
  uint32_t thumbnailWidth;                        // +0x0C
  uint32_t thumbnailHeight;                       // +0x10
  Fn<supportPinataPhotoWrittenFunc> writeDone;    // +0x14
  Ptr<render::renderBuffer_s> writtenPhoto;       // +0x18 the JPEGs written
  Ptr<render::renderBuffer_s> writtenThumbnail;   // +0x1C
  Ptr<const void> readData;                       // +0x20 the JPEG read
  uint32_t readSize;                              // +0x24
  Ptr<render::renderBuffer_s> readTexture;        // +0x28 the texture made from it, null for none
  uint32_t readWidth;                             // +0x2C
  uint32_t readHeight;                            // +0x30
  Fn<supportPinataPhotoWrittenFunc> readDone;     // +0x34
};

// What the vision thread posts the game thread when it has serviced a photo request (messages 24 and 26, taken by
// gameThreadMsgPinataCheckPostbox): a write's photo and thumbnail, or a read's texture, and the request's callback.
struct supportPinataPhotoWrittenMsg_s {
  Ptr<render::renderBuffer_s> photo;
  Ptr<render::renderBuffer_s> thumbnail;
  Fn<supportPinataPhotoWrittenFunc> done;
};

struct supportPinataPhotoReadMsg_s {
  Ptr<render::renderBuffer_s> texture;
  Fn<supportPinataPhotoWrittenFunc> done;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportAStarFillWorkspace_s) == 52 && offsetof(supportAStarFillWorkspace_s, maxDepth) == 36 && offsetof(supportAStarFillWorkspace_s, visitedNodes) == 48);
static_assert(sizeof(supportBlendShapeIndividualMappingLayout_s) == 40);
static_assert(sizeof(supportAStarFillOpenQueueEntry_s) == 16 && sizeof(supportAvatarPathObjectNodeQuery_s) == 20);
static_assert(sizeof(supportAvatarExplode_s) == 56 && offsetof(supportAvatarExplode_s, bitInfo) == 16 && offsetof(supportAvatarExplode_s, splashesCreated) == 48);
static_assert(sizeof(supportAvatarTrail_s) == sizeof(supportAvatarTrailLayout_s));
static_assert(sizeof(supportPinataSaveGameSlot_s) == 60 && offsetof(supportPinataSaveGameSlot_s, thumbnailAsset) == 36 && offsetof(supportPinataSaveGameSlot_s, fileFlags) == 56);
static_assert(sizeof(supportPinataSaveGameContentHeader_s) == 340 && sizeof(supportPinataSaveGameImageList_s) == 6148);
static_assert(sizeof(supportPinataPhotoSubmit_s) == 120 && offsetof(supportPinataPhotoSubmit_s, packed) == 88 && offsetof(supportPinataPhotoSubmit_s, doneCallback) == 112);
static_assert(sizeof(supportPinataPhotoRequest_s) == 56 && offsetof(supportPinataPhotoRequest_s, writeDone) == 20 && offsetof(supportPinataPhotoRequest_s, readTexture) == 40);
static_assert(sizeof(supportPinataPhotoWriteSlots_s) == 12);
#endif

}  // namespace detip::native::support
