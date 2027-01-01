#pragma once

// obj, native (stage 2): the structures of the object system (stage 1 game/obj/obj_types.h) on host data: a class's
// function table, the part every instance and every parameter block starts with, the class table, the net sync
// buffers and the parameters every net sync message unpacks into.
//
// Same names, fields and order as the guest structures (beta PDB names), little endian, with every guest address a Ptr
// and every guest function pointer a Fn (native_ptr.h), so in 32 bit pointer mode the sizes and offsets are the
// guest's (checked below). Another module's class embeds objInst_s at the start of its instance and objParams_s at the
// start of its parameters, and fills an objFunc_s for its class.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "core/native_ptr.h"

namespace detip::native::app {

struct appScene_s;  // the scene an object belongs to (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::obj {

struct objFunc_s;
struct objInst_s;
struct objParams_s;
struct objNetSyncCreateParams_s;

// objSizeInfo_s: what a class's getSize fills in (meGetSize, 8224ED28).
struct objSizeInfo_s {
  uint32_t instance;    // bytes of an instance
  uint32_t parameters;  // bytes of its objParams_s
};

// objMsg_s: what every message starts with; the payload of its id follows (objMsgInit, 82250578).
struct objMsg_s {
  uint32_t id;  // objMsg_e
};

// The functions of a class's table, as the factory and the net sync code call them. A message, a net sync pack and an
// unpack work on a guest bit stream: buffer is the message's data and pos the bit position, which moves past what is
// read or written.
using objGetSizeFunc = void (*)(objSizeInfo_s* sizeInfo);
using objConstructorFunc = int32_t (*)(objInst_s* inst, const objParams_s* params, int32_t fromStream);  // nonzero on success
using objDestructorFunc = void (*)(objInst_s* inst);
using objMessageFunc = uint32_t (*)(objInst_s* inst, objMsg_s* msg);
using objNetSyncPackFunc = void (*)(objInst_s* inst, uint8_t* buffer, uint32_t* pos);
using objNetSyncUnpackFunc = void (*)(objInst_s* inst, objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* pos);
using objNetSyncGetSizeFunc = uint32_t (*)(const objInst_s* inst);
using objNetSyncGetParamsSizeFunc = uint32_t (*)(const objNetSyncCreateParams_s* params);
using objNetSyncExecuteFunc = objInst_s* (*)(objInst_s* inst, objNetSyncCreateParams_s* params);
using objNetSyncShouldSyncFunc = uint32_t (*)(const objInst_s* inst);  // an HRESULT, 0 when it should be sent
using objNetSyncRemoveFunc = void (*)(objInst_s* inst);
using objClassFuncGetFunc = objFunc_s* (*)();

// objNetSyncFunctionSet_s: what a class does with one kind of net sync message.
struct objNetSyncFunctionSet_s {
  Fn<objNetSyncPackFunc> netSyncPackGeneric;
  Fn<objNetSyncUnpackFunc> netSyncUnpackGeneric;
  Fn<objNetSyncGetSizeFunc> netSyncGetGenericSize;
  Fn<objNetSyncGetParamsSizeFunc> netSyncGetGenericParamsSize;
  Fn<objNetSyncExecuteFunc> netSyncGenericExecute;
};

inline constexpr uint32_t kNetSyncFunctionSets = 7;

// The function sets of objFunc_s.netsync, one per kind of message.
enum objNetSyncSet : uint32_t {
  kSetCreate = 0,
  kSetUpdate = 1,
  kSetDestroy = 2,
  kSetDOV1CreateMaster = 3,
  kSetDOV1CreateSlave = 4,
  kSetDOV2Create = 5,
};

// objFunc_s: a class's function table (objClassFuncInit, 8224EDA0).
struct objFunc_s {
  Fn<objGetSizeFunc> getSize;
  Fn<objConstructorFunc> constructor;
  Fn<objDestructorFunc> destructor;
  Fn<objMessageFunc> message;
  objNetSyncFunctionSet_s netsync[kNetSyncFunctionSets];
  Fn<objNetSyncShouldSyncFunc> netSyncShouldSync;
  Fn<objNetSyncRemoveFunc> netSyncRemove;
};

// gameIdComplete_s: an object's id across boxes (objIdCopyComplete copies its 6 bytes).
struct gameIdComplete_s {
  uint16_t id;
  uint8_t key;  // the box that made it, 0xFF (-1) for this one
  uint8_t unknown_03;
  uint8_t save;  // its save slot
  uint8_t unknown_05;
};

// gameIdInst_s: an object's id and its link in the gameId storage.
struct gameIdInst_s {
  ds::dsLinkedListNode_s node;
  gameIdComplete_s complete;
  uint8_t unknown_0E[2];
  Ptr<objInst_s> owner;
};

// gameIdParams_s: how gameIdSetup gives an object its id. The retail block is 16 bytes (objParamsDisableIdParams
// copies 16), the beta's 12 padded.
struct gameIdParams_s {
  int32_t useParams;
  int32_t createdLocally;
  gameIdComplete_s id;
  uint8_t unknown_0E[2];
};

// objNetSyncInst_s: an object's net sync state (objNetSyncInst_Serialise gives it 60 bytes).
struct objNetSyncInst_s {
  float lifeTimer;  // seconds until it is sent again, or removed
  float updateDelayTimer;
  float updateForcedTimer;
  float timeSinceLastSentUpdate;
  float timeSinceLastSentUpdatePrev;
  float timeSinceLastReceivedUpdate;
  float timeSinceLastReceivedUpdatePrev;
  float updateDelayTimerDefault;
  float updateForcedTimerDefault;
  uint32_t canUpdate;  // an HRESULT, 0 when it may sync
  uint32_t requiresForcedUpdate;
  uint32_t properties;  // objNetSyncProperties_e
  uint32_t doProperties;
  uint32_t updateOnDirtyFlags;
  uint32_t actualDirtyFlags;
};

// objNetSyncProperties_e, the bits the obj code tests.
enum objNetSyncProperties : uint32_t {
  kNetSyncAlwaysSync = 1,  // set in the gardens; never synced by the timers
  kNetSyncNoForcedUpdate = 2,
  kNetSyncNew = 32,
  kNetSyncKeepAlive = 128,  // the life timer never runs out
};

// The bytes of an assetId_s.
inline constexpr uint32_t kAidSize = 8;

// objInst_s: what every instance starts with (_objInstConstruct, 82250170; meGetSize reports 104 bytes).
struct objInst_s {
  Ptr<objFunc_s> func;
  uint32_t defId;  // objDefId_e
  uint32_t tag;    // objTag_e
  gameIdInst_s _id;
  objNetSyncInst_s _netsync;
  uint32_t unknown_5C;
  uint8_t objParamsAid[kAidSize];  // assetId_s
};

// objNetSyncParams_s: an object's net sync settings in its parameters (objParamsInit, 822521E0).
struct objNetSyncParams_s {
  uint32_t properties;
  uint32_t dirtyFlags;
  uint32_t doProperties;
  float updateDelayTimerDefault;
  float updateForcedTimerDefault;
};

// The bytes of objParams_s's text fields.
inline constexpr uint32_t kObjParamsTextSize = 64;

// The prefix of objParams_s.classId, "objDefId_", and its length.
inline constexpr char kClassIdPrefix[] = "objDefId_";
inline constexpr uint32_t kClassIdPrefixLength = 9;

// objParams_s: what an object is built from, an aid_objparams asset (objParamsInit, 822521E0; 184 bytes).
struct objParams_s {
  uint8_t objParamsAid[kAidSize];  // assetId_s
  uint16_t size;                   // the parameters' size
  char tag[kObjParamsTextSize];      // objTagDb_s, the objTag_e name
  char classId[kObjParamsTextSize];  // "objDefId_" and the class name
  uint8_t unknown_8A[2];
  Ptr<app::appScene_s> scene;  // sceneMainWorkspace_s
  gameIdParams_s idParams;
  objNetSyncParams_s netSyncParams;
  uint8_t unknown_B4[4];
};

// objDefTableUnit_s: a class in the class table.
struct objDefTableUnit_s {
  Ptr<const char> className;
  int32_t parentId;  // objDefId_e, 0 at the root
  Fn<objClassFuncGetFunc> getFuncFn;
};

// objDefReverseLookupTableUnit_s: a class by name, for the binary search (objDefInitGameExtensions, 8224EE20).
struct objDefReverseLookupTableUnit_s {
  Ptr<const char> className;
  uint32_t classId;
  uint8_t unknown_08[4];
};

// objDefWorkspace_s: the class table and its names sorted, the file static objDef_Me (0x82BF0B88).
struct objDefWorkspace_s {
  Ptr<objDefTableUnit_s> data;  // baseTable.data: the units by id from idMin
  int32_t numEntries;
  int32_t idMin;
  int32_t idMax;
  Ptr<objDefReverseLookupTableUnit_s> reverseEntries;  // reverseLookupTable.entries
  int32_t reverseCount;
};

// The classes of the class table (objDefId_e) and the ids the obj code names.
inline constexpr int32_t kDefCount = 184;
inline constexpr int32_t kDefIdObj = 1;
inline constexpr int32_t kDefIdAvatar = 2;
inline constexpr int32_t kDefIdSceneControlObj = 3;
inline constexpr int32_t kDefIdActorBody = 6;

// objFactoryStaticWorkspace_s (0x82C4ABEC): the live instances.
struct objFactoryStaticWorkspace_s {
  uint32_t objectCount;
};

// objNetSyncWorkspaceBuffer_s: one shared message buffer behind its in use word.
inline constexpr uint32_t kNetSyncBufferSize = 0x20000;

struct objNetSyncWorkspaceBuffer_s {
  uint32_t inUse;
  uint8_t buffer[kNetSyncBufferSize];
};

inline constexpr uint32_t kNetSyncBufferCount = 4;

// objNetSyncWorkspace_s (0x83D3CC68): the shared message buffers.
struct objNetSyncWorkspace_s {
  objNetSyncWorkspaceBuffer_s buffers[kNetSyncBufferCount];
};

// objNetSyncCreateParams_s: the generic part every message's parameters start with, and the create fields
// (objNetSyncUnpackCreateParams, 822506D0). A class's own parameters follow; getParamsSize gives the whole size.
struct objNetSyncCreateParams_s {
  gameIdComplete_s gameId;  // genericParams.gameId
  uint8_t unknown_06[2];
  uint32_t versionNumber;  // genericParams.versionNumber, objNetSyncVersion_e
  uint32_t size;           // the parameters' full size
  uint32_t defId;
  uint32_t objParamsAidHash;
  uint32_t properties;
};

inline constexpr uint32_t kNetSyncVersion2 = 2;  // objNetSyncVersion_2

// objSectionType_e: what kind of object a save section holds.
enum objSectionType : uint32_t {
  kSectionNull = 0,
  kSectionObject = 1,
  kSectionPinataAvatar = 2,
  kSectionSceneControl = 3,
  kSectionActorBody = 4,
};

// objFactorySerialiseSectionUnion_u: what a save keeps of an object besides its classes' parts (the union of the
// sections, 48 bytes as objFactorySerialiseSectionUnion_Serialise gives it). A pinata keeps its model aid where an
// actor body keeps its actor.
struct objFactorySerialiseSectionUnion_u {
  uint32_t type;  // objSectionType_e
  uint32_t objDefinitionId;
  uint8_t objParamsAid[kAidSize];  // assetId_s
  union {
    uint8_t modelAid[kAidSize];  // assetId_s, pinataObject
    Ptr<void> actor;             // actorBody
  };
  float modelScale;
  uint32_t tag;
  float age;
  uint32_t owner;
  uint32_t isResident;
  uint32_t isMature;
};

// The objTag_e names past objTag_Null (Me_tag2String, 0x82BF00A0, has objTag_Null first and these 132 after it).
inline constexpr int32_t kTagCount = 132;

static_assert(sizeof(objSizeInfo_s) == 0x8 && sizeof(gameIdComplete_s) == 0x6 && sizeof(objNetSyncInst_s) == 0x3C);
static_assert(sizeof(objNetSyncParams_s) == 0x14 && sizeof(objFactoryStaticWorkspace_s) == 0x4);
static_assert(sizeof(objNetSyncWorkspaceBuffer_s) == 0x20004 && sizeof(objNetSyncWorkspace_s) == 0x80010);
static_assert(sizeof(objNetSyncCreateParams_s) == 0x1C && offsetof(objNetSyncCreateParams_s, defId) == 0x10);
static_assert(sizeof(objFactorySerialiseSectionUnion_u) == 0x30 && offsetof(objFactorySerialiseSectionUnion_u, modelScale) == 0x18);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(objNetSyncFunctionSet_s) == 0x14 && sizeof(objFunc_s) == 0xA4 && offsetof(objFunc_s, netSyncShouldSync) == 0x9C);
static_assert(sizeof(gameIdInst_s) == 0x14 && sizeof(gameIdParams_s) == 0x10);
static_assert(sizeof(objInst_s) == 0x68 && offsetof(objInst_s, _netsync) == 0x20 && offsetof(objInst_s, objParamsAid) == 0x60);
static_assert(sizeof(objParams_s) == 0xB8 && offsetof(objParams_s, classId) == 0x4A && offsetof(objParams_s, scene) == 0x8C && offsetof(objParams_s, netSyncParams) == 0xA0);
static_assert(sizeof(objDefTableUnit_s) == 0xC && sizeof(objDefReverseLookupTableUnit_s) == 0xC && sizeof(objDefWorkspace_s) == 0x18);
#endif

}  // namespace detip::native::obj
