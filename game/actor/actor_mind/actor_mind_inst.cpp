// actor_mind_inst, native: a mind instance: its construction from its parameters (its reaction time, its goal list and
// its script table), its destruction and its serialiser.

#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_pending.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The mood a new mind starts in.
constexpr int32_t kMoodStart = 64;

// The node types of the mind's members and of its goals (a goal's type plus 14001).
constexpr uint32_t kNodeListNode = 1003;  // dsLinkedListNode_s
constexpr uint32_t kNodeVec = 1014;       // mlVec
constexpr uint32_t kNodeLookAt = 14101;
constexpr uint32_t kNodeMood = 14102;
constexpr uint32_t kNodeMemory = 14309;   // actorMindPinataMemory_s
constexpr uint32_t kNodeSubStructure = 19;
constexpr uint32_t kGoalNodeBase = 14001;

// The class node type of the mind and of the strategy (10000 plus the class id).
constexpr uint32_t kClassNodeTypeBase = 10000;

// The memories freed: each taken out of the list and its block freed.
void FreeMemories(actorMindInst_s* mind) {
  ds::dsLinkedListNode_s* memory = mind->memoryListSentinel.nextPtr;
  while (memory != nullptr) {
    ds::dsLinkedListNode_s* next = memory->nextPtr;
    ds::dsLinkedListNode_s* prev = memory->prevPtr;
    if (prev != nullptr) {
      prev->nextPtr = next;
    }
    ds::dsLinkedListNode_s* following = memory->nextPtr;
    if (following != nullptr) {
      following->prevPtr = memory->prevPtr;
    }
    memory->prevPtr = nullptr;
    memory->nextPtr = nullptr;
    gl::glMemFree(memory);
    memory = next;
  }
}

bool IsWriting(const serialise::serialiseStream_s* stream) {
  const uint32_t type = stream->streamType;
  return type == serialise::kStreamWrite || type == serialise::kStreamWriteStub;
}

// The loop's end: the stream out of its loop and the list's structure ended.
void EndLoop(serialise::serialiseStream_s* stream) {
  stream->isSerialisingLoop = 0;
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// One memory written, between its begin and its end.
void SerialiseMemory(serialise::serialiseStream_s* stream, actorMindPinataMemory_s* memory) {
  actorMindMemory_PinataMemory_Serialise(stream, memory);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// The memory list (the inlined list serialise): a writing stream walks the mind's memories, a reading one reads
// memories into new cleared blocks while the next node is one. Retail quirk: what it reads is not linked into the
// list, and a memory node it cannot find (or a stub read stream) leaves it looking at the same node.
void SerialiseMemories(serialise::serialiseStream_s* stream, actorMindInst_s* mind) {
  using namespace serialise;
  constexpr const char* kNameMemory = "memoryListSentinel";
  if (IsWriting(stream)) {
    ds::dsLinkedListNode_s* memory = mind->memoryListSentinel.nextPtr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    for (; memory != nullptr; memory = memory->nextPtr) {
      actorMindPinataMemory_s* block = nullptr;
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        serialiseTreeNode_s* node = serialiseStreamReadFindStructureNodeX(stream, kNodeMemory, kNameMemory, 1);
        if (node != nullptr) {
          block = static_cast<actorMindPinataMemory_s*>(gl::glMemAllocCleared(sizeof(actorMindPinataMemory_s)));
          serialiseStreamReadBeginStructureX2(stream, node, block, kNameMemory, kNodeMemory);
        }
      } else {
        block = reinterpret_cast<actorMindPinataMemory_s*>(memory);
        serialiseStreamWriteBeginStructureX(stream, block, kNameMemory, kNodeMemory, 1);
      }
      if (block != nullptr) {
        SerialiseMemory(stream, block);
      }
    }
    EndLoop(stream);
    return;
  }
  actorMindPinataMemory_s* block = nullptr;
  if (serialiseStreamRW_Push(stream) == 0) {
    return;
  }
  stream->isSerialisingLoop = 1;
  while (serialiseStreamReadGetNodeType(stream) == kNodeMemory) {
    if (serialiseStreamRW_IsReadStream(stream) != 0) {
      serialiseTreeNode_s* node = serialiseStreamReadFindStructureNodeX(stream, kNodeMemory, kNameMemory, 1);
      if (node == nullptr) {
        continue;
      }
      block = static_cast<actorMindPinataMemory_s*>(gl::glMemAllocCleared(sizeof(actorMindPinataMemory_s)));
      serialiseStreamReadBeginStructureX2(stream, node, block, kNameMemory, kNodeMemory);
    } else {
      if (block == nullptr) {
        continue;
      }
      serialiseStreamWriteBeginStructureX(stream, block, kNameMemory, kNodeMemory, 1);
    }
    SerialiseMemory(stream, block);
  }
  EndLoop(stream);
}

// One goal between a begin of its node type and an end, through its type's serialiser; a failed one is cleared (on a
// read, when there is one) and fails the stream.
void SerialiseGoal(serialise::serialiseStream_s* stream, actorMindGoal_s* goal, uint32_t nodeType, serialise::serialiseFunc serialise) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, goal, "goal", nodeType, 1) != 0) {
    serialise(stream, goal);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialise::serialiseStreamRW_Failed(stream, goal, static_cast<uint32_t>(sizeof(actorMindGoal_s)));
}

// The goal list: a writing stream walks the mind's goals by their types, a reading one adds a goal of each goal node's
// type while there is one.
void SerialiseGoals(serialise::serialiseStream_s* stream, actorMindInst_s* mind) {
  using namespace serialise;
  if (IsWriting(stream)) {
    ds::dsLinkedListNode_s* link = mind->_goal.sentinel.nextPtr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    for (; link != nullptr; link = link->nextPtr) {
      actorMindGoal_s* goal = reinterpret_cast<actorMindGoal_s*>(link);
      const uint32_t nodeType = (goal->id + kGoalNodeBase) & 0xFFFF;
      SerialiseGoal(stream, goal, nodeType, serialiseTreeNodeTypeGetSerialiseFunction(nodeType));
    }
    EndLoop(stream);
    return;
  }
  if (serialiseStreamRW_Push(stream) == 0) {
    return;
  }
  stream->isSerialisingLoop = 1;
  for (;;) {
    const uint32_t nodeType = serialiseStreamReadGetNodeType(stream);
    if (nodeType == 0) {
      break;
    }
    const serialiseFunc serialise = serialiseTreeNodeTypeGetSerialiseFunction(nodeType);
    actorMindGoal_s* goal = actorMindGoalAdd(mind, nodeType - kGoalNodeBase);
    SerialiseGoal(stream, goal, nodeType, serialise);
  }
  EndLoop(stream);
}

// A member structure through its own serialiser (whose result is not kept); a failed begin or end clears it on a read
// and fails the stream.
template <typename T>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  serialise::RWStructure(stream, member, name, nodeType, 1, serialise);
}

}  // namespace

// _actorMindInstConstruct(mind, params, fromStream): the mind's actor (unless it is read from a stream), a reaction
// time at random between the parameters' two, an empty goal list, and its script table opened (when the parameters
// name one). Always succeeds.
int32_t _actorMindInstConstruct(actorMindInst_s* mind, const actorMindParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    mind->actor = params->actor;
  }
  const float random = RandomUnit();
  const float low = params->reactionTimeMin;
  const float range = params->reactionTimeMax - low;
  mind->reactionTime = low + range * random;
  mind->_goal.sentinel.prevPtr = nullptr;
  mind->_goal.sentinel.nextPtr = nullptr;
  mind->_goal.lastExitStatus = 0;
  mind->_goal.current = &mind->_goal.sentinel;
  mind->_lookat.useForcedPosition = 0;
  mind->_mood.id = kMoodStart;
  if (IsAid(params->scriptTableAid)) {
    void* table = asset::assetManOpen(params->scriptTableAid);
    mind->_script.entries = static_cast<actorMindScriptTableEntry_s*>(table);
    if (table != nullptr) {
      mind->_script.numEntries = actorMindScriptTableCountEntries(mind->_script.entries);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_821BB3F0, _actorMindInstConstruct);

// _actorMindInstDestruct(mind): its goals cleared, its memories freed, and its script table closed.
void _actorMindInstDestruct(actorMindInst_s* mind) {
  actorMindGoalListClear(mind);
  FreeMemories(mind);
  actorMindScriptTableEntry_s* table = mind->_script.entries;
  if (table != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(table));
    mind->_script.entries = nullptr;
    mind->_script.numEntries = 0;
  }
}
DETIP_NATIVE(sub_821BB4F8, _actorMindInstDestruct);

// actorMindInst_Serialise(stream, mind): a mind (264 bytes on the guest): its actor and focal actor, input mode,
// memory list sentinel and memories, reaction time, look at, mood, its goal structure (the goals and the last exit
// status, the end not checked), its destination index and its stack of six destinations. Returns 1.
int32_t actorMindInst_Serialise(serialise::serialiseStream_s* stream, actorMindInst_s* mind) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(actorMindInst_s)));
  RWPointer(stream, &mind->actor, "actor");
  RWPointer(stream, &mind->focalActor, "focalActor");
  RWByte(stream, &mind->inputTranslationMode, "inputTranslationMode");
  SerialiseMember(stream, &mind->memoryListSentinel, "memoryListSentinel_sentinel", kNodeListNode, ds::dsLinkedListNode_Serialise);
  SerialiseMemories(stream, mind);
  RWFloat(stream, &mind->reactionTime, "reactionTime");
  SerialiseMember(stream, &mind->_lookat, "_lookat", kNodeLookAt, actorMindLookAt_Serialise);
  SerialiseMember(stream, &mind->_mood, "_mood", kNodeMood, actorMindMood_Serialise);
  actorMindGoalList_s* goalBlock = &mind->_goal;
  if (serialiseStreamRW_BeginStructureX(stream, goalBlock, "_goal", kNodeSubStructure, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(actorMindGoalList_s)));
    SerialiseGoals(stream, mind);
    RWIntLeaveSuccess(stream, &mind->_goal.lastExitStatus, "lastExitStatus");
    serialiseStreamRW_EndStructureX2(stream);
  } else {
    serialiseStreamRW_Failed(stream, goalBlock, static_cast<uint32_t>(sizeof(actorMindGoalList_s)));
  }
  RWInt(stream, &mind->destinationPositionIndex, "destinationPositionIndex");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kMindDestinations; ++i) {
    SerialiseMember(stream, &mind->destinationPositionStack[i], "destinationPositionStack", kNodeVec, ml::mlVec_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_821BB588, actorMindInst_Serialise);

// The mind's and the strategy's instance serialisers handed to the serialise module by their class node types (native
// only, unmarked: the guest's table of them is constant data). Runs once before a native load.
void actorMindSerialiseInstall() {
  using namespace serialise;
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + kDefIdActorMind), SerialiseFuncOf<actorMindInst_s, actorMindInst_Serialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + kDefIdActorStrategy), SerialiseFuncOf<actorStrategyInst_s, actorStrategyInst_Serialise>);
}

}  // namespace detip::native::actor
