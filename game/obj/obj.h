#pragma once

// obj, native: the functions of the object system that have native versions, by the source file they mirror. Each is
// marked with its guest symbol where it is defined.
//
// The class table (objDef_Me) is an arena object built on first use: every class's name and parent as the guest's
// constant table has them, and the obj class's own function table getter. A class module that goes native installs
// its ClassFuncGet with objDefSetClassFuncGet (the guest's table holds every getter from the start; natively a getter
// exists only once its module is native). The tag names and the message table are constant host data.
//
// The obj serialisers are native: an instance's obj part, its net sync part, the save section and the save writer.
// objSerialiseFunctionsInstall hands the node types the guest's constant table gives them to the serialise module.
//
// Not native, and why:
// - objFactoryLoadFromStream makes the object a save holds: a pinata through meCreatePinataAvatar with its stats
//   bundles loaded, and it links new objects into the scene's lists, all of which wait for the avatar, stats and scene
//   modules. The read stream branch of meCallConstructor is native.
// - objIdIsLocal and the session functions stage 1 keeps in obj_id.cpp (liveSessionInst*) read and drive the Xbox Live
//   sessions; objIdIsLocal is pending.
// - The net sync message packers and unpackers (obj_netsync/: the create, destroy and update messages) read and write
//   guest bit streams through netPack. Only the class chain walks and the execute calls are native.

#include <cstdint>

#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream an object is saved to or loaded from

}  // namespace detip::native::serialise

namespace detip::native::obj {

// obj_class.cpp
void objNullDestructor(objInst_s* inst);
uint32_t objNullMessage(objInst_s* inst, objMsg_s* msg);
void meGetSize(objSizeInfo_s* sizeInfo);
objFunc_s* objClassFuncGet();
void objClassFuncInit(objFunc_s* funcs);

// obj_def.cpp
objDefWorkspace_s* objDefGetWorkspace();
void objDefSetClassFuncGet(int32_t defId, objClassFuncGetFunc getFuncFn);
int32_t objDefAddClass(const char* className, int32_t parentId, objClassFuncGetFunc getFuncFn);
objDefTableUnit_s* objDefGetUnit(int32_t defId);
objFunc_s* objDefGetFuncPtr(int32_t defId);
const char* objDefGetClassName(int32_t defId);
void objDefInitGameExtensions();
uint32_t objDefGetIdFromClassName(const char* className);
int32_t meReverseLookupUnitCompare(const void* a, const void* b);
objInst_s* objFactoryNewInstX(objParams_s* params);

// obj_factory.cpp
objFactoryStaticWorkspace_s* objFactoryGetStaticWorkspace();
uint32_t& objFactoryInstanceCount();
void objFactoryDeleteInst(objInst_s* objInst);
void objFactoryCreate(uint32_t defId, const objParams_s* params, objInst_s** objInstPtr, serialise::serialiseStream_s* stream);
int32_t meCallConstructor(objInst_s* inst, uint32_t defId, const objParams_s* params, serialise::serialiseStream_s* stream);
void objFactory_meCallDestructor(objInst_s* inst, uint32_t defId, objDestructorFunc skip);
void objFactorySerialiseWrite(serialise::serialiseStream_s* stream, objInst_s* objInst, const char* name);
int32_t objFactorySerialiseSectionUnion_Serialise(serialise::serialiseStream_s* stream, objFactorySerialiseSectionUnion_u* section);
void meSerialiseWrite(objInst_s* inst, uint32_t defId, serialise::serialiseStream_s* stream);

// The obj module's node types and their serialisers (objInst_s's class 10001, the section 6005, the net sync part 6006),
// installed with serialiseTreeNodeTypeSetSerialiseFunction (native only: the guest's table is constant data).
void objSerialiseFunctionsInstall();

// obj_id.cpp
void objIdCopyComplete(const objInst_s* inst, gameIdComplete_s* complete);

// obj_inst.cpp
int32_t _objInstConstruct(objInst_s* inst, const objParams_s* params, int32_t fromStream);
void _objInstDestruct(objInst_s* inst);
int32_t objInstIsDerivedFrom(const objInst_s* inst, int32_t defId);
void objMsgInit(objMsg_s* msg, uint32_t id);
int32_t objInst_Serialise(serialise::serialiseStream_s* stream, objInst_s* inst);
uint32_t objInstSendMsg(objInst_s* inst, objMsg_s* msg);

// obj_msg_table.cpp: the message table (0x820EA0F8), a message's name and its size with its id.
uint32_t objMsgGetCount();
const char* objMsgGetName(uint32_t id);
uint32_t objMsgGetSize(uint32_t id);

// obj_netsync.cpp
uint32_t objNetSyncCanSync(uint32_t hr);
void objNetSyncTick(objInst_s* inst, app::appScene_s* scene);
uint32_t objNetSyncShouldSync(const objInst_s* inst);
void objNetSyncUpdateLifeTimer(objInst_s* inst, int32_t randomise);
void objNetSyncCallGenericUnpack(uint32_t set, objInst_s* inst, uint32_t defId, objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* pos);
void objNetSyncCallGenericPack(uint32_t set, objInst_s* inst, uint32_t defId, uint8_t* buffer, uint32_t* pos);
objNetSyncWorkspace_s* objNetSyncGetWorkspace();
uint8_t* objNetSyncGetBuffer();
void objNetSyncFreeBuffer(const uint8_t* buffer);
uint32_t meObjNetSyncCanSyncAtAll(const objInst_s* inst);
int32_t objNetSyncInst_Serialise(serialise::serialiseStream_s* stream, objNetSyncInst_s* netsync);

// obj_netsync/obj_netsync_docreate.cpp
objInst_s* objNetSyncExecuteDOV1CreateSLAVEParams(objNetSyncCreateParams_s* params);

// obj_netsync/obj_netsync_dov2create.cpp
objInst_s* objNetSyncExecuteDOV2CreateParams(objNetSyncCreateParams_s* params);

// obj_netsync/obj_netsync_update.cpp
uint32_t objNetSyncUnpackUpdateCommon(objInst_s* inst, const uint8_t* data, uint32_t* pos, int32_t received, uint32_t unused, objNetSyncCreateParams_s* params);
void objNetSyncGetUpdateSize(uint32_t set, objInst_s* inst, uint32_t defId, uint32_t* size);

// obj_params.cpp
objParams_s* objParamsAssetOpenDuplicate(const uint8_t* aid);
void objParamsInit(objParams_s* params);
void objParamsDisableIdParams(objParams_s* params);

// obj_tag.cpp
const char* objTagGetName(uint32_t tag);
const char* objTagGetShortestName(uint32_t tag);
uint32_t objTagGetFromName(const char* name);

}  // namespace detip::native::obj
