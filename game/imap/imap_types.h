#pragma once

// imap, the influence maps, native (stage 2): the structures of stage 1 game/imap/imap_types.h on host data, with
// the ones stage 1 kept private to its files (the flood fill's scratch and contexts, the preserved A* node state, the
// system's tables and output blocks, the inhibitor item) named here.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr and every guest
// function pointer an Fn (native_ptr.h), so in 32 bit pointer mode the sizes and offsets are the guest's (checked
// below). The classes start with the obj module's headers (obj::objInst_s, objParams_s and objFunc_s).
//
// The system's workspace holds a host mutex where the guest has a critical section, so it is not a guest layout; it is
// an arena object all the same, so the imap thread can point at its mutex and output list.

#include <cstdint>
#include <mutex>

#include "game/astar/astar_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_core_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::app {

struct appScene_s;  // the scene a map belongs to (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;  // an avatar; a policy's subject is an actor, whose instance starts with its avatar's

}  // namespace detip::native::avatar

namespace detip::native::imap {

using ml::mlVec;

struct imapData_s;
struct imapInfluenceCommon_s;
struct imapCellItem_Source_s;
struct imapCoord_s;
struct imapUpdatePolicyInst_s;

// What an influence's functions are: its falloff (value, depth, constant), whether an actor perceives a source avatar,
// and the value the actor gives the source (nonzero when it gives one).
using imapInfluenceFalloffFunc = float (*)(float value, float depth, float constant);
using imapInfluencePerceptionFunc = int32_t (*)(avatar::avatarInst_s* actor, avatar::avatarInst_s* source);
using imapInfluenceEvaluateFunc = int32_t (*)(avatar::avatarInst_s* actor, avatar::avatarInst_s* source, float* value);

// imapInfluenceCommon_s: what every influence starts with.
struct imapInfluenceCommon_s {
  uint32_t size;         // bytes of the influence's value in a cell (its storage type's size)
  uint32_t type;         // imapInfluenceType_e
  uint32_t storageType;  // imapInfluenceStorageType_e
  Fn<imapInfluenceFalloffFunc> falloffFn;
  Fn<imapInfluencePerceptionFunc> perceptionFn;
  Fn<imapInfluenceEvaluateFunc> evaluateFn;
  float falloffConstant;
  uint32_t candidateSourceSceneList;  // kSourcesFrom... bits
};

// imapInfluenceCommon_s.candidateSourceSceneList: sources from the avatars the subject perceives, and from the scene's
// placed objects.
inline constexpr uint32_t kSourcesFromVisibleAvatars = 1;
inline constexpr uint32_t kSourcesFromObjects = 2;

// imapInfluenceType_e: the bytes an influence of the type is allocated and its storage type (guest constant data at
// 0x820E64E4, 8 bytes a type).
struct imapInfluenceType_s {
  uint32_t allocSize;
  uint32_t storageType;
};

// imapInfluenceStorageType_e: how an influence's value is kept in a cell: its bytes, its getter and its setter (guest
// constant data at 0x820E64F4, 12 bytes a storage type). Constant data, never in the arena, so plain pointers.
struct imapInfluenceStorageType_s {
  uint32_t size;
  float (*get)(const void* storage, const imapInfluenceCommon_s* influence);
  void (*set)(void* storage, const imapInfluenceCommon_s* influence, float value);
};

// imapCellFormatInst_s: how a map's cells are laid out and the influences each holds.
struct imapCellFormatInst_s {
  obj::objInst_s __objInst;
  float sideLength;
  float diagonalRadiusSqr;
  uint32_t totalSize;  // bytes of a cell's influences, the sum of their sizes
  uint32_t useFloodFillDepths;
  Ptr<ds::dsList_s> influenceList;     // of Ptr<imapInfluenceCommon_s>
  Ptr<ds::dsList_s> influenceOffsets;  // of uint32_t, each influence's offset in a cell
};

// imapCellFormatParams_s.
struct imapCellFormatParams_s {
  obj::objParams_s __objParameters;
  float sideLength;
  uint32_t useFloodFillDepths;
};

// imapCellFormatFunc_s: the cell format classes' function table.
using imapCellFormatCopyConstructFunc = imapCellFormatInst_s* (*)(const imapCellFormatInst_s* source);

struct imapCellFormatFunc_s {
  obj::objFunc_s __objFunc;
  Fn<imapCellFormatCopyConstructFunc> copyConstruct;
};

// What an update policy tests an avatar's sight with: nonzero when avatar sees pos (range is passed on).
using imapVisibilityFunc = int32_t (*)(avatar::avatarInst_s* avatar, const mlVec* pos, float range);

// imapUpdatePolicyInst_s: how a map is refreshed.
struct imapUpdatePolicyInst_s {
  obj::objInst_s __objInst;
  uint32_t processingState;  // kPolicy... values
  float propagationCutoffValue;
  Ptr<avatar::avatarInst_s> subject;  // the actor the map is for
  Fn<imapVisibilityFunc> visibilityFn;
};

// imapUpdatePolicyInst_s.processingState: idle, being let go of by its destructor (or busy on the imap thread's
// side), released.
inline constexpr uint32_t kPolicyIdle = 0;
inline constexpr uint32_t kPolicyBusy = 1;
inline constexpr uint32_t kPolicyReleased = 2;
inline constexpr uint32_t kPolicyRefreshing = 3;  // the imap thread refreshing its map's influences

// imapUpdatePolicyParams_s.
struct imapUpdatePolicyParams_s {
  obj::objParams_s __objParameters;
  float propagationCutoffValue;
  Ptr<avatar::avatarInst_s> subject;
  Fn<imapVisibilityFunc> visibilityFn;
  uint8_t unknown_C4[4];
};

// imapUpdatePolicyFunc_s: the update policy classes' function table.
using imapUpdateMapItemsFunc = void (*)(imapUpdatePolicyInst_s* policy, const imapData_s* source, imapData_s* target, app::appScene_s* scene);
using imapUpdateMapInfluencesFunc = void (*)(imapUpdatePolicyInst_s* policy, imapData_s* data);
using imapUpdatePolicyCopyConstructFunc = imapUpdatePolicyInst_s* (*)(const imapUpdatePolicyInst_s* source);

struct imapUpdatePolicyFunc_s {
  obj::objFunc_s __objFunc;
  Fn<imapUpdateMapItemsFunc> updateMapItems;
  Fn<imapUpdateMapInfluencesFunc> updateMapInfluences;
  Fn<imapUpdatePolicyCopyConstructFunc> copyConstruct;
};

// The scratch policy's propagation: a source's influence spread over the map.
using imapScratchPropagationFunc = void (*)(imapData_s* data, imapCellItem_Source_s* source, imapCoord_s* coord, float cutoff);

// imapUpdatePolicyScratchInst_s.
struct imapUpdatePolicyScratchInst_s {
  imapUpdatePolicyInst_s __policyInst;
  Fn<imapScratchPropagationFunc> propagationFn;
  uint32_t useSceneIMapForPassability;
};

// imapUpdatePolicyScratchParams_s.
struct imapUpdatePolicyScratchParams_s {
  imapUpdatePolicyParams_s __policyParameters;
  Fn<imapScratchPropagationFunc> propagationFn;
  uint32_t useSceneIMapForPassability;
};

// The scratch A* policy's propagation: scratch memory set up for a map, a source spread with it, the memory released.
// The scratch is a word of the refresh's frame the functions keep their memory in.
using imapScratchAStarInitFunc = void (*)(const imapData_s* data, void** scratch);
using imapScratchAStarPropagationFunc = void (*)(imapData_s* data, void** scratch, const imapCellItem_Source_s* source, const imapCoord_s* coord, float cutoff);
using imapScratchAStarReleaseFunc = void (*)(void** scratch);

// imapUpdatePolicyScratchAStarInst_s.
struct imapUpdatePolicyScratchAStarInst_s {
  imapUpdatePolicyInst_s __policyInst;
  Fn<imapScratchAStarInitFunc> propagationInitFn;
  Fn<imapScratchAStarPropagationFunc> propagationFn;
  Fn<imapScratchAStarReleaseFunc> propagationReleaseFn;
  uint8_t unknown_84[4];
};

// imapUpdatePolicyScratchAStarParams_s.
struct imapUpdatePolicyScratchAStarParams_s {
  imapUpdatePolicyParams_s __policyParameters;
  Fn<imapScratchAStarInitFunc> propagationInitFn;
  Fn<imapScratchAStarPropagationFunc> propagationFn;
  Fn<imapScratchAStarReleaseFunc> propagationReleaseFn;
  uint8_t unknown_D4[4];
};

// imapInst_s: an influence map, its data and the policy that refreshes it.
struct imapInst_s {
  Ptr<imapData_s> data;
  Ptr<imapUpdatePolicyInst_s> policy;
  int32_t unknown_08;  // its output block's index in the system's output list, -1 for none
  Ptr<app::appScene_s> scene;
};

// imapCombineInfluenceWeight_s: one term of a weighted sum of maps.
struct imapCombineInfluenceWeight_s {
  int32_t sourceMapIndex;
  uint32_t influenceIndex;
  float weight;
};

// imapCoord_s: a cell's column and row.
struct imapCoord_s {
  uint32_t x;
  uint32_t z;
};

// MeCallbackContext (the guest's at 0x83A61698): what the cell comparers of a sort read: the map and the influence.
struct imapCoordListCallbackContext_s {
  Ptr<const imapInst_s> map;
  uint32_t influenceIndex;
};

// imapCellItemType_e.
inline constexpr uint32_t kItemSource = 0;
inline constexpr uint32_t kItemInhibitor = 1;
inline constexpr uint32_t kItemTypes = 2;

// imapCellItem_s: what every item of a cell starts with; a cell's items of one type are linked by index into that
// type's item list.
struct imapCellItem_s {
  int16_t prevItem;  // -1 for none
  int16_t nextItem;  // -1 for none
  uint32_t type;     // imapCellItemType_e
  mlVec wp;
};

// imapCellItemIndex_s: a cell's first item of each type and its freshness (blocks of imapData_s.itemIndex).
struct imapCellItemIndex_s {
  int16_t index[kItemTypes];  // the first item of each imapCellItemType_e, -1 for none
  float freshness;
};

// imapCellItem_Source_s: an item that gives off influence.
struct imapCellItem_Source_s {
  imapCellItem_s __item;
  uint8_t flags;  // kSourceIsNew, and the influence index in kSourceInfluenceIndexMask
  uint8_t unknown_15[3];
  float value;
  Ptr<void> instanceId;  // the avatar or placed object the source stands for
};

inline constexpr uint8_t kSourceIsNew = 0x01;
inline constexpr uint8_t kSourceInfluenceIndexMask = 0x7E;

// imapCellItem_Inhibitor_s (name proposed): an item that holds influence back at a side of its cell
// (meGenerateInhibitorsFromCellPassability).
struct imapCellItem_Inhibitor_s {
  imapCellItem_s __item;
  uint32_t sides;  // the side's bit (1, 2, 4 or 8), plus kInhibitorSecondPass for the whole cell's passability
  float strength;  // 1 less the passability
};

inline constexpr uint32_t kInhibitorSecondPass = 16;

// imapData_s: one influence map, its cells and their items.
struct imapData_s {
  mlVec centreWp;
  mlVec minWp;
  mlVec maxWp;
  uint32_t width;     // dimensions: cells along x
  uint32_t depth;     // cells along z, and the stride of a row of cells
  uint32_t numCells;  // the cells the combines walk
  Ptr<imapCellFormatInst_s> cellFormat;
  uint32_t ownsCellFormat;
  Ptr<ds::dsDynamicList_s> itemData[kItemTypes];  // by imapCellItemType_e
  ds::dsList2_s itemIndex;         // imapCellItemIndex_s by cell
  ds::dsList2_s newSourceIndices;  // uint32_t: the source list indices of the sources added since the last update
  ds::dsList2_s influenceData;     // each cell's influence values, imapCellFormatInst_s.totalSize bytes a cell
  ds::dsList2_s depthData;         // uint8_t fill depth by cell
  float leastFresh;
  float mostFresh;
  uint32_t processingState;  // kData... values
  Ptr<astar::aStarData_s> onAStarData;
  mlVec gardenMinWp;
  mlVec gardenMaxWp;
  // The trapped test (imapDataUpdateTrapped).
  uint32_t trappedEnabled;
  astar::aStarSurfaceTable_s trappedSurfaceTable;
  uint32_t trappedLayer;
  mlVec trappedPos;
  float trappedRadius;
  Ptr<astar::aStarNodeList_s> trappedNodeList;
  uint32_t isTrapped;
};

// imapData_s.processingState: idle, handed to the imap thread for its items, ready for reuse, its items arriving, its
// items updated, its influences updated.
inline constexpr uint32_t kDataIdle = 0;
inline constexpr uint32_t kDataBeingUpdated = 1;
inline constexpr uint32_t kDataReady = 2;
inline constexpr uint32_t kDataItemsUpdating = 3;  // also set once imapDataCopyItems has copied items in
inline constexpr uint32_t kDataItemsUpdated = 4;
inline constexpr uint32_t kDataInfluencesUpdated = 5;

// The flood fill's callbacks (supportAStarFillPPSeedFill): whether the fill goes on into node from `from` at depth, and
// what it does there. The context is the imapPropagate...Context_s the fill was given.
using imapPropagateFillCallback = int32_t (*)(int32_t node, int32_t from, uint32_t depth, void* context);

// The flood fill's scratch (imapPropagateAStarFloodFillNoInhibitInit, 76 bytes): the seed fill's workspace
// (supportAStarFillPPSeedFill; its box the garden's bounds, pulled in by 0.1 on x and z, their heights cleared, and no
// depth limit), then bytes nothing reads.
struct imapPropagateFillScratch_s {
  support::supportAStarFillWorkspace_s fill;
  uint8_t unknown_34[24];
};

// What the flood fill's inclusion test is given: the falloff, its parameters, the cutoff and the graph to test on.
struct imapPropagateIncludeContext_s {
  Fn<imapInfluenceFalloffFunc> falloffFn;
  float value;
  float falloffConstant;
  float cutoff;
  uint32_t useCutoff;  // 0: the value must be at most minus the cutoff
  Ptr<astar::aStarData_s> aStarData;
  Ptr<astar::aStarSurfaceTable_s> surfaces;  // none: only solid nodes block
  float height;
};

// What imapPropagateAStarFloodFillNoInhibit keeps after the inclusion context (never read by the fill).
struct imapPropagateIncludeExtra_s {
  float divisor;
  Ptr<imapData_s> data;
  uint32_t influenceIndex;
};

// What the flood fill's action is given: the falloff, its parameters, the graph, and the map and influence it adds to.
struct imapPropagateActionContext_s {
  Fn<imapInfluenceFalloffFunc> falloffFn;
  float value;
  float falloffConstant;
  Ptr<astar::aStarData_s> aStarData;
  float divisor;
  Ptr<imapData_s> data;
  uint32_t influenceIndex;
};

// preservedNodeInstData_s: an A* node's state kept around a passability trial: its occupancy count, its solid count,
// its connection mask and its extra cost scale.
struct preservedNodeInstData_s {
  int32_t node;
  uint32_t occupancyCount;
  uint32_t solidCount;
  uint8_t connectionMask;
  uint8_t unknown_0D[3];
  float extraCostScale;
};

// One map of a system output block: the data the imap thread refreshes, the instance it is refreshed for (null while
// free) and its A* clone's index in the clone table (-1 for none).
struct imapThreadOutputMap_s {
  Ptr<imapData_s> data;
  Ptr<imapInst_s> inst;
  int32_t cloneIndex;
};

inline constexpr int kOutputMapCount = 6;

// imapThreadOutput_s (name proposed): one block of the system's output list: the cell format its maps share, the class
// id it was made for, and six maps.
struct imapThreadOutput_s {
  Ptr<imapCellFormatInst_s> cellFormat;
  int32_t classId;
  imapThreadOutputMap_s maps[kOutputMapCount];
};

// An entry of the system's map table (mapRef_Serialise saves it as a mapRef: "isActive", "userCount", "imap"): in use,
// its user count and the map.
struct imapSystemMapEntry_s {
  uint32_t inUse;
  uint32_t userCount;
  Ptr<imapInst_s> inst;
};

// An entry of the system's A* clone table: the output maps using the clone, and the clone.
struct imapSystemCloneEntry_s {
  uint32_t users;
  Ptr<astar::aStarData_s> aStar;
};

// imapSystem_Me (name proposed; the guest's at 0x82BC0CE0): the imap system's workspace. The guest's critical section
// at +56 is a host recursive mutex.
struct imapSystem_s {
  uint32_t ready;
  uint32_t sectionMade;
  uint32_t threadStopped;  // set once the imap thread has stopped
  Ptr<ds::dsDynamicList_s> maps;  // of imapSystemMapEntry_s
  uint16_t updateRate;            // the frames over which every map's items are updated once
  uint8_t unknown_12[2];
  int32_t lastUpdated;  // the map table index updated last, -1 for none
  float updateBudget;   // the map updates owed
  uint8_t unknown_1C[4];
  ds::dsList2_s outputs;  // of imapThreadOutput_s
  Ptr<ds::dsDynamicList_s> clones;  // of imapSystemCloneEntry_s
  std::recursive_mutex section;
};

// imapThread_Me (the guest's at 0x82BC0C34): what the imap thread works from.
struct imapThread_s {
  uint32_t stopStatus;  // nonzero once the thread is told to stop
  Ptr<ds::dsList2_s> outputImaps;  // the system's output list
  Ptr<std::recursive_mutex> criticalSection;  // guards outputImaps
};

// The payload of the message that hands the imap thread the system's lock and output list.
struct imapThreadListMsg_s {
  Ptr<std::recursive_mutex> criticalSection;
  Ptr<ds::dsList2_s> outputImaps;
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/imap/imap_types.h and the stage 1 files that keep their own).
static_assert(sizeof(imapInfluenceCommon_s) == 0x20 && sizeof(imapCellFormatInst_s) == 0x80 && sizeof(imapCellFormatParams_s) == 0xC0);
static_assert(sizeof(imapCellFormatFunc_s) == 0xA8 && sizeof(imapUpdatePolicyInst_s) == 0x78 && sizeof(imapUpdatePolicyParams_s) == 0xC8);
static_assert(sizeof(imapUpdatePolicyFunc_s) == 0xB0 && sizeof(imapUpdatePolicyScratchInst_s) == 0x80 && sizeof(imapUpdatePolicyScratchParams_s) == 0xD0);
static_assert(sizeof(imapUpdatePolicyScratchAStarInst_s) == 0x88 && sizeof(imapUpdatePolicyScratchAStarParams_s) == 0xD8 && sizeof(imapInst_s) == 0x10);
static_assert(sizeof(imapCellItem_Source_s) == 0x20 && sizeof(imapData_s) == 0x14C && sizeof(imapPropagateFillScratch_s) == 76);
static_assert(sizeof(imapPropagateIncludeContext_s) == 0x20 && sizeof(imapPropagateActionContext_s) == 0x1C && sizeof(imapThreadOutputMap_s) == 0xC);
static_assert(sizeof(imapThreadOutput_s) == 80 && sizeof(imapSystemMapEntry_s) == 12 && sizeof(imapSystemCloneEntry_s) == 8);
#endif
static_assert(sizeof(imapCombineInfluenceWeight_s) == 0xC && sizeof(imapCoord_s) == 0x8 && sizeof(imapCellItem_s) == 0x14);
static_assert(sizeof(imapCellItemIndex_s) == 0x8 && sizeof(imapCellItem_Inhibitor_s) == 0x1C && sizeof(preservedNodeInstData_s) == 20);

}  // namespace detip::native::imap
