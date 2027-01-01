// imap_system, native: the influence map system: its workspace and the imap thread's start and stop, the table of
// maps, and the output blocks of maps the thread refreshes (swapped with the main thread's copies once refreshed).
//
// The guest's critical section is a host recursive mutex in the workspace (an arena object, so the imap thread can be
// handed it in a message); RtlInitializeCriticalSection becomes the mutex's construction with the workspace.

#include <algorithm>
#include <cstdint>
#include <mutex>

#include "game/astar/astar.h"
#include "game/debug/debug.h"
#include "game/ds/ds_dynamiclist.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/garden/garden_types.h"
#include "game/imap/imap.h"
#include "game/imap/imap_pending.h"
#include "game/imap/imap_support.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::imap {

namespace {

namespace fpu = ml::fpu;

// threadMsgId_e: the map list handed to the imap thread, and the stop.
constexpr uint32_t kMsgImapList = 6;
constexpr uint32_t kMsgImapStop = 7;
constexpr uint32_t kImapThread = 5;
constexpr uint32_t kHookGamePostbox = 20;  // the debug hook slot (guest +0x50) the stop wait calls

constexpr uint16_t kUpdateRate = 60;
constexpr float kTimerStart = 0.0f;            // 0x8215C724
constexpr double kJustUnderHalf = 0.49999999;  // 0x821611A0, the bits 0x3FDFFFFFF543388F

// The garden region a scene's maps are bounded by.
constexpr uint32_t kGardenRegionId = 3;

// A table of two dsList_s: the entries (entrySize bytes each) and the byte offsets of free entries (4 bytes, 16 at a
// time).
ds::dsDynamicList_s* NewTable(int32_t entrySize) {
  ds::dsDynamicList_s* const table = static_cast<ds::dsDynamicList_s*>(gl::glMemAlloc(sizeof(ds::dsDynamicList_s)));
  table->dataList = ds::dsListAllocX(entrySize, 0);
  table->freeList = ds::dsListAllocX(sizeof(uint32_t), 16);
  return table;
}

void FreeTable(Ptr<ds::dsDynamicList_s>& slot) {
  ds::dsDynamicList_s* const table = slot;
  if (table == nullptr) {
    return;
  }
  gl::glMemFree(table->dataList);
  gl::glMemFree(table->freeList);
  gl::glMemFree(table);
  slot = nullptr;
}

// A message to the imap thread made, its payload filled when it has one, and sent.
void SendToImapThread(uint32_t msgId, const imapThreadListMsg_s* payload) {
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(msgId, kImapThread, &msg);
  if (payload != nullptr) {
    *static_cast<imapThreadListMsg_s*>(thread::threadMsgGetPayload(msg)) = *payload;
  }
  thread::threadMsgSend(msg);
}

imapThreadOutput_s* OutputBlock(const imapSystem_s* system, int32_t index) {
  return Block<imapThreadOutput_s>(system->outputs, static_cast<uint32_t>(index));
}

imapThreadOutput_s* OutputsBegin(const imapSystem_s* system) {
  return reinterpret_cast<imapThreadOutput_s*>(system->outputs.base.get());
}

imapThreadOutput_s* OutputsEnd(const imapSystem_s* system) {
  return reinterpret_cast<imapThreadOutput_s*>(system->outputs.top.get());
}

// The output block for the cell format params: the one made for its class, else a new one with its own cell format
// and six maps of it, each ready for the imap thread. Its index in the output list.
int32_t FindOrMakeOutputBlock(imapSystem_s* system, app::appScene_s* scene, const imapCellFormatParams_s* cellFormatParams, const mlVec* centre, uint32_t width, uint32_t depth, const imapUpdatePolicyInst_s* policy, imapCellFormatInst_s** cellFormat) {
  const char* name = cellFormatParams->__objParameters.classId + obj::kClassIdPrefixLength;
  if (OutputsBegin(system) < OutputsEnd(system)) {
    const int32_t classId = static_cast<int32_t>(obj::objDefGetIdFromClassName(name));
    int32_t index = 0;
    for (imapThreadOutput_s* block = OutputsBegin(system); block < OutputsEnd(system); ++block, ++index) {
      if (classId == block->classId) {
        *cellFormat = block->cellFormat;
        return index;
      }
    }
  }
  imapThreadOutput_s* const fresh = static_cast<imapThreadOutput_s*>(ds::dsList2Insert(&system->outputs));
  obj::objInst_s* made = nullptr;
  const uint32_t classId = obj::objDefGetIdFromClassName(name);
  if (classId != 0) {
    obj::objFactoryCreate(classId, &cellFormatParams->__objParameters, &made, nullptr);
  }
  imapCellFormatInst_s* const madeCellFormat = reinterpret_cast<imapCellFormatInst_s*>(made);
  fresh->cellFormat = madeCellFormat;
  *cellFormat = madeCellFormat;
  fresh->classId = static_cast<int32_t>(obj::objDefGetIdFromClassName(name));
  const uint32_t withItems = policy != nullptr ? 1u : 0u;
  for (imapThreadOutputMap_s& map : fresh->maps) {
    imapData_s* const data = imapDataCreate(scene, madeCellFormat, centre, width & 0xFFFF, depth & 0xFFFF, 0, withItems);
    map.data = data;
    AtomicSwap(data->processingState, kDataReady);
    map.inst = nullptr;
    map.cloneIndex = -1;
  }
  return DivideWord(static_cast<int32_t>(reinterpret_cast<uint8_t*>(fresh) - system->outputs.base.get()), system->outputs.blockSize);
}

// Holds the system's lock for a scope (RtlEnterCriticalSection to RtlLeaveCriticalSection).
using SystemLock = std::lock_guard<std::recursive_mutex>;

}  // namespace

// The five imap classes' function table getters handed to the class table, where the guest's constant table has them
// from the start. Native only: called once, before the first imap object is made.
void imapClassFuncGetInstall() {
  obj::objDefSetClassFuncGet(kDefCellFormat, imapCellFormatClassFuncGet);
  obj::objDefSetClassFuncGet(kDefCombineCellFormat, imapCombineCellFormatClassFuncGet);
  obj::objDefSetClassFuncGet(kDefUpdatePolicy, imapUpdatePolicyClassFuncGet);
  obj::objDefSetClassFuncGet(kDefUpdatePolicyScratch, imapUpdatePolicyScratchClassFuncGet);
  obj::objDefSetClassFuncGet(kDefUpdatePolicyScratchAStar, imapUpdatePolicyScratchAStarClassFuncGet);
}

// The imap system's workspace (the guest's imapSystem_Me at 0x82BC0CE0), made cleared on first use.
imapSystem_s* imapSystemGetWorkspace() {
  static imapSystem_s* const workspace = New<imapSystem_s>();
  return workspace;
}

// imapSystemCreateIMap(scene, cellFormatParams, policy, centre, width, depth): a new map in the table: its instance
// (data of the cell format of the output block for the params' class, the policy, the block's index, the scene),
// entered as in use. The entry's index.
int32_t imapSystemCreateIMap(app::appScene_s* scene, const imapCellFormatParams_s* cellFormatParams, imapUpdatePolicyInst_s* policy, const mlVec* centre, uint32_t width, uint32_t depth) {
  imapSystem_s* const system = imapSystemGetWorkspace();
  const SystemLock lock(system->section);
  imapCellFormatInst_s* cellFormat = nullptr;
  const int32_t block = FindOrMakeOutputBlock(system, scene, cellFormatParams, centre, width, depth, policy, &cellFormat);
  imapInst_s* const inst = static_cast<imapInst_s*>(gl::glMemAlloc(sizeof(imapInst_s)));
  inst->scene = scene;
  inst->policy = policy;
  const uint32_t withItems = policy != nullptr ? 1u : 0u;
  inst->data = imapDataCreate(scene, cellFormat, centre, width & 0xFFFF, depth & 0xFFFF, 0, withItems);
  inst->unknown_08 = block;
  imapSystemMapEntry_s* const entry = static_cast<imapSystemMapEntry_s*>(ds::dsDynamicListInsert(system->maps));
  entry->inst = inst;
  entry->userCount = 0;
  entry->inUse = 1;
  return BlockIndex(system->maps->dataList, entry);
}
DETIP_NATIVE(sub_824F6188, imapSystemCreateIMap);

// meUpdateImapItems(scene): the item updates owed this frame (every map in the table once over the system's update
// rate of frames, at most one owed, the count rounded to nearest) handed out to the maps in the table after the last
// one updated: each idle map whose output block has a free map gets it, with an A* clone of the scene (made once per
// call and shared) and the garden's bounds, both marked busy, and its items updated into it.
void meUpdateImapItems(app::appScene_s* scene) {
  imapSystem_s* const system = imapSystemGetWorkspace();
  if (system->ready == 0) {
    return;
  }
  garden::gardenMain_s* const garden = app::appSceneGetGarden(scene);
  if (garden == nullptr) {
    return;
  }
  if (!(static_cast<float>(garden->gardenWidth) > 0.0f)) {
    return;
  }
  mlVec boundsMin;
  mlVec boundsMax;
  scene::sceneRegionGetBoundingBoxXZ(GardenRegions(garden), kGardenRegionId, &boundsMin, &boundsMax);
  const auto inUse = [](const ds::dsDynamicList_s* maps) { return maps->dataList->listSize - maps->freeList->listSize; };
  if (inUse(system->maps) == 0) {
    return;
  }

  // The updates owed: the maps in use over the rate added, then held to 0..min(entries, 1).
  const float rate = static_cast<float>(system->updateRate);
  const float maps = static_cast<float>(inUse(system->maps));
  system->updateBudget += maps / rate;
  const float entryCount = static_cast<float>(system->maps->dataList->listSize);
  system->updateBudget = std::min(std::max(0.0f, std::min(std::max(0.0f, system->updateBudget), entryCount)), 1.0f);
  const double rounded = static_cast<double>(fpu::ConvertToInt64(static_cast<double>(system->updateBudget) - kJustUnderHalf));
  const uint32_t updates = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(static_cast<float>(rounded)));
  if (updates == 0) {
    return;
  }

  int32_t current = system->lastUpdated;
  int32_t firstUpdated = -1;
  imapSystemCloneEntry_s* clone = nullptr;
  for (uint32_t done = 0; done < updates; ++done) {
    const ds::dsList_s* entries = system->maps->dataList;
    const uint32_t count = entries->listSize;
    if (count - system->maps->freeList->listSize == 0) {
      return;
    }
    const int32_t last = static_cast<int32_t>(count) - 1;
    if (current == -1 || current + 1 > last) {
      current = 0;
    } else {
      ++current;
    }

    // The next idle map in use, from here around the table once.
    const int32_t start = current;
    for (;;) {
      const imapSystemMapEntry_s* entry = Block<imapSystemMapEntry_s>(entries, static_cast<uint32_t>(current));
      if (entry->inUse != 0 && SharedLoad(entry->inst->data->processingState) == 0) {
        break;
      }
      current = current + 1 > last ? 0 : current + 1;
      if (start == current) {
        return;
      }
    }
    if (current == -1 || current == firstUpdated) {
      return;
    }

    // A free map of the instance's output block.
    imapInst_s* const inst = Block<imapSystemMapEntry_s>(entries, static_cast<uint32_t>(current))->inst;
    imapThreadOutput_s* const block = OutputBlock(system, inst->unknown_08);
    imapThreadOutputMap_s* output = nullptr;
    for (imapThreadOutputMap_s& map : block->maps) {
      if (!map.inst) {
        output = &map;
        break;
      }
    }
    if (output == nullptr) {
      return;
    }

    if (firstUpdated == -1) {
      firstUpdated = current;
      clone = static_cast<imapSystemCloneEntry_s*>(ds::dsDynamicListInsert(system->clones));
      if (clone == nullptr) {
        return;
      }
      clone->users = 0;
      clone->aStar = astar::aStarDataClone(app::appSceneGetAStarData(scene));
      if (!clone->aStar) {
        // No clone: the clone table's entry given back to its free list.
        ds::dsDynamicList_s* const clones = system->clones;
        const uint8_t* const first = clones->dataList->base;
        const uint32_t offset = static_cast<uint32_t>(reinterpret_cast<uint8_t*>(clone) - first);
        *static_cast<uint32_t*>(ds::dsListInsert(&clones->freeList)) = offset;
        return;
      }
    }
    ++clone->users;
    imapData_s* const target = output->data;
    target->onAStarData = clone->aStar;
    target->gardenMinWp = boundsMin;
    target->gardenMaxWp = boundsMax;
    output->cloneIndex = BlockIndex(system->clones->dataList, clone);
    AtomicSwap(inst->data->processingState, kDataBeingUpdated);
    output->inst = inst;
    AtomicSwap(output->data->processingState, kDataItemsUpdating);
    imapInstUpdateMapItems(inst, output->data, scene);
    system->updateBudget -= 1.0f;
    system->lastUpdated = current;
  }
}
DETIP_NATIVE(sub_824F6610, meUpdateImapItems);

// imapSystemInitialise(): the critical section marked made; on the first call the map table, the output list and the
// clone table made; then the imap thread handed the critical section and the output list.
void imapSystemInitialise() {
  imapSystem_s* const system = imapSystemGetWorkspace();
  if (system->sectionMade == 0) {
    system->sectionMade = 1;
  }
  if (system->ready == 0) {
    const SystemLock lock(system->section);
    system->maps = NewTable(sizeof(imapSystemMapEntry_s));
    system->updateRate = kUpdateRate;
    system->lastUpdated = -1;
    system->updateBudget = kTimerStart;
    ds::dsList2ConstructX(&system->outputs, sizeof(imapThreadOutput_s), 1, 0);
    system->ready = 1;
    system->clones = NewTable(sizeof(imapSystemCloneEntry_s));
  }
  std::atomic_ref<uint32_t>(system->threadStopped).store(0, std::memory_order_relaxed);
  const imapThreadListMsg_s payload = {&system->section, &system->outputs};
  SendToImapThread(kMsgImapList, &payload);
}
DETIP_NATIVE(sub_824F5E48, imapSystemInitialise);

// imapSystemRelease(): the imap thread told to stop and waited for (calling the debug hook in slot 20 meanwhile, the
// game thread's postbox check debugHookProjectInit puts there; without one the wait spins on the flag it read once, as
// the original does), then the map table, every output
// block's maps and its cell format (its delete inlined), the output list and the clone table freed.
void imapSystemRelease() {
  imapSystem_s* const system = imapSystemGetWorkspace();
  if (system->ready == 0) {
    return;
  }
  SendToImapThread(kMsgImapStop, nullptr);
  uint32_t stopped = SharedLoad(system->threadStopped);
  while (stopped == 0) {
    const debug::debugHookFunc callback = debug::debugHookGetHooks()[kHookGamePostbox];
    if (callback != nullptr) {
      callback(nullptr);
      stopped = SharedLoad(system->threadStopped);
    } else {
      // Keeps the retail spin: C++ may assume a loop with no side effects ends and drop it. The barrier is a side
      // effect, and makes the callback slot be read again each time round as the original does.
      __asm__ volatile("" ::: "memory");
    }
  }
  const SystemLock lock(system->section);
  FreeTable(system->maps);
  imapThreadOutput_s* const end = OutputsEnd(system);
  for (imapThreadOutput_s* block = OutputsBegin(system); block < end; ++block) {
    for (imapThreadOutputMap_s& map : block->maps) {
      imapDataDestroy(map.data);
    }
    imapCellFormatInst_s* const cellFormat = block->cellFormat;
    obj::objFactory_meCallDestructor(&cellFormat->__objInst, cellFormat->__objInst.defId, nullptr);
    gl::glMemFree(cellFormat);
    obj::objFactoryInstanceCount() -= 1;
  }
  ds::dsList2Destruct(&system->outputs);
  FreeTable(system->clones);
  system->ready = 0;
}
DETIP_NATIVE(sub_824F5FC8, imapSystemRelease);

// imapSystemDestroyIMap(index): the map of the table entry destroyed: its instance destroyed, every output map of its
// block that uses it let go of its clone, unlinked and its data marked ready, and the entry cleared.
void imapSystemDestroyIMap(uint32_t index) {
  imapSystem_s* const system = imapSystemGetWorkspace();
  const SystemLock lock(system->section);
  imapSystemMapEntry_s* const entry = Block<imapSystemMapEntry_s>(system->maps->dataList, index);
  imapInst_s* const inst = entry->inst;
  imapThreadOutput_s* const block = Block<imapThreadOutput_s>(system->outputs, static_cast<uint32_t>(inst->unknown_08));
  imapInstDestroy(inst);
  for (imapThreadOutputMap_s& map : block->maps) {
    if (map.inst != inst) {
      continue;
    }
    meOutputImapFinishedWithAStarClone(&map);
    imapData_s* const data = map.data;
    map.inst = nullptr;
    AtomicSwap(data->processingState, kDataReady);
  }
  entry->inst = nullptr;
  entry->inUse = 0;
  entry->userCount = 0;
}
DETIP_NATIVE(sub_824F6480, imapSystemDestroyIMap);

// meSwapCompletedImaps(): every output map the imap thread refreshed (state 5) swapped with the main thread's copy (the
// instance's data), its clone let go and unlinked; the main copy goes idle and the thread's copy ready again.
void meSwapCompletedImaps() {
  imapSystem_s* const system = imapSystemGetWorkspace();
  imapThreadOutput_s* const end = OutputsEnd(system);
  for (imapThreadOutput_s* block = OutputsBegin(system); block < end; ++block) {
    for (imapThreadOutputMap_s& output : block->maps) {
      imapData_s* const refreshed = output.data;
      if (static_cast<int32_t>(SharedLoad(refreshed->processingState)) != static_cast<int32_t>(kDataInfluencesUpdated)) {
        continue;
      }
      imapInst_s* const inst = output.inst;
      imapData_s* const previous = inst->data;
      inst->data = refreshed;
      output.data = previous;
      meOutputImapFinishedWithAStarClone(&output);
      AtomicSwap(inst->data->processingState, kDataIdle);
      output.inst = nullptr;
      AtomicSwap(output.data->processingState, kDataReady);
    }
  }
}
DETIP_NATIVE(sub_824F6548, meSwapCompletedImaps);

// meOutputImapFinishedWithAStarClone(map): the output map's clone loses a user; the last one frees it (its free
// function, then its block) and its entry of the clone table. The map has no clone after.
void meOutputImapFinishedWithAStarClone(imapThreadOutputMap_s* map) {
  imapSystem_s* const system = imapSystemGetWorkspace();
  imapSystemCloneEntry_s* const entry = Block<imapSystemCloneEntry_s>(system->clones->dataList, static_cast<uint32_t>(map->cloneIndex));
  const uint32_t users = entry->users - 1;
  entry->users = users;
  if (users == 0) {
    astar::aStarData_s* const clone = entry->aStar;
    if (clone != nullptr) {
      if (clone->virtualFns.freeFn) {
        clone->virtualFns.freeFn(clone);
      }
      gl::glMemFree(clone);
    }
    ds::dsDynamicList_s* const clones = system->clones;
    const uint32_t index = static_cast<uint32_t>(map->cloneIndex);
    uint32_t* const freed = static_cast<uint32_t*>(ds::dsListInsert(&clones->freeList));
    *freed = static_cast<uint32_t>(clones->dataList->blockSize) * index;
  }
  map->cloneIndex = -1;
}
DETIP_NATIVE(sub_824F69F0, meOutputImapFinishedWithAStarClone);

// mapRef_Serialise(stream, ref): a map reference (an entry of the map table): whether it is active, its user count and
// the map (a pointer). Always 1.
int32_t mapRef_Serialise(serialise::serialiseStream_s* stream, imapSystemMapEntry_s* ref) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(imapSystemMapEntry_s));
  RWBool(stream, &ref->inUse, "isActive");
  RWInt(stream, &ref->userCount, "userCount");
  RWPointer(stream, &ref->inst, "imap");
  return 1;
}
DETIP_NATIVE(sub_824F6AA8, mapRef_Serialise);

}  // namespace detip::native::imap
