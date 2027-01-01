// obj_factory, native: building, destroying and saving objects. A class's constructors run from the root class down,
// its destructors from the class up, and a save writes each class's part as a structure inside its parent's; the save
// reader (objFactoryLoadFromStream, obj_factory_load.h) makes pinatas through the support module and links objects into
// the scene's lists.

#include <cstring>

#include "game/audio/audio.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/variants/variant_traits.h"
#include "game/obj/obj.h"
#include "game/obj/obj_pending.h"
#include "game/obj/obj_factory_load.h"
#include "game/actor/actor_body_types.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/garden/garden_types.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_garden.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_pending.h"
#include "game/tags/tags_save.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::obj {

namespace {

constexpr uint32_t kSceneShuttingDown = 9;          // sceneMainWorkspace_s's type while it shuts down
constexpr uint32_t kMsgConstructedFromStream = 7;   // objMsgId_General_PostSerialise
constexpr uint32_t kStructurePush = 20;             // serialiseTreeNodeType_StructurePush
constexpr uint32_t kClassNodeTypeBase = 10000;      // a class's node type is its id plus this
constexpr uint32_t kSectionStructure = 6005;        // objFactorySerialiseSectionUnion_u
constexpr uint32_t kStatsNameBytes = 128;           // the stats name a pinata section is loaded by
constexpr uint32_t kNetSyncInstStructure = 6006;    // objNetSyncInst_s
constexpr uint32_t kAssetIdStructure = 1002;        // serialiseTreeNodeType_assetId

// The owner a pinata section without juice gets (never reached: the juice is tested first).
constexpr uint32_t kOwnerWithoutJuice = 7;

// A class's serialise node type.
uint32_t ClassNodeType(uint32_t defId) {
  return (defId + kClassNodeTypeBase) & 0xFFFF;
}

// The sizes a class's getSize reports, from cleared ones.
objSizeInfo_s ClassSizes(const objFunc_s* funcs) {
  objSizeInfo_s sizeInfo{};
  sizeInfo.parameters = 0;
  sizeInfo.instance = 0;
  funcs->getSize(&sizeInfo);
  return sizeInfo;
}

// An 8 byte assetId_s as a registered sub structure; on failure a read clears it and the stream fails.
void SerialiseAssetId(serialise::serialiseStream_s* stream, uint8_t* aid, const char* name) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, aid, name, kAssetIdStructure, 1) != 0) {
    audio::assetId_Serialise(stream, aid);
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialiseStreamRW_Failed(stream, aid, kAidSize);
}

}  // namespace

// The factory's static workspace (objFactoryStaticWorkspace_s at 0x82C4ABEC).
objFactoryStaticWorkspace_s* objFactoryGetStaticWorkspace() {
  static objFactoryStaticWorkspace_s* const workspace = New<objFactoryStaticWorkspace_s>();
  return workspace;
}

// The count of live instances, which an inlined delete takes one off.
uint32_t& objFactoryInstanceCount() {
  return objFactoryGetStaticWorkspace()->objectCount;
}

// objFactoryDeleteInst(objInst): runs the destructors and frees the instance.
void objFactoryDeleteInst(objInst_s* objInst) {
  objFactory_meCallDestructor(objInst, objInst->defId, nullptr);
  gl::glMemFree(objInst);
  objFactoryInstanceCount() -= 1;
}
DETIP_NATIVE(sub_8224F3D0, objFactoryDeleteInst);

// objFactoryCreate(defId, params, objInstPtr, stream): *objInstPtr becomes a new instance of class defId built from
// params (null if its scene is shutting down or a constructor fails). Read from a stream it gets the "constructed from
// stream" message; a new one stops being new to net sync once it may sync.
void objFactoryCreate(uint32_t defId, const objParams_s* params, objInst_s** objInstPtr, serialise::serialiseStream_s* stream) {
  const app::appScene_s* scene = params->scene;
  if (scene != nullptr && app::appSceneGetType(scene) == kSceneShuttingDown) {
    *objInstPtr = nullptr;
    return;
  }
  objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(defId));
  const objSizeInfo_s sizeInfo = ClassSizes(funcs);
  auto* inst = static_cast<objInst_s*>(gl::glMemAllocCleared(sizeInfo.instance));
  *objInstPtr = inst;
  if (inst == nullptr) {
    *objInstPtr = nullptr;
    return;
  }
  *objInstPtr = inst;
  inst->func = funcs;
  inst->defId = defId;
  if (meCallConstructor(inst, defId, params, stream) == 0) {
    gl::glMemFree(inst);
    *objInstPtr = nullptr;
    return;
  }
  objFactoryInstanceCount() += 1;
  if (stream != nullptr) {
    objMsg_s msg;
    objMsgInit(&msg, kMsgConstructedFromStream);
    inst->func->message(inst, &msg);
    return;
  }
  if (static_cast<int32_t>(objNetSyncCanSync(inst->_netsync.canUpdate)) >= 0) {
    inst->_netsync.properties &= ~kNetSyncNew;
  }
}
DETIP_NATIVE(sub_8224FAF8, objFactoryCreate);

// meCallConstructor(inst, defId, params, stream): runs the constructors of defId's class chain from the root down,
// each class's own only (one sharing its parent's is skipped), and reads each class's part from the stream when one
// is given. A failed constructor runs the destructors again. 1 on success.
int32_t meCallConstructor(objInst_s* inst, uint32_t defId, const objParams_s* params, serialise::serialiseStream_s* stream) {
  int32_t result = 1;
  const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(defId));
  if (stream != nullptr) {
    const uint32_t type = ClassNodeType(defId);
    const char* className = objDefGetClassName(static_cast<int32_t>(defId));
    serialise::serialiseTreeNode_s* node = nullptr;
    if (inst != nullptr || type == kStructurePush) {
      node = serialise::serialiseStreamReadFindStructureNodeX(stream, type, className, serialise::serialiseStreamGetIsSerialisingLoop(stream));
    }
    if (node == nullptr) {
      stream = nullptr;
    } else {
      serialise::serialiseStreamSetCurrentNode(stream, node);
      serialise::serialiseStreamPushStructure(stream, inst, className);
      const uint32_t* data = serialise::serialiseTreeNodeGetData(node);
      if (data != nullptr) {
        const uint32_t pointerRef = data[0];
        if (pointerRef != 0) {
          serialise::serialiseStreamReadPointerRefRegisterAddressX(stream, inst, pointerRef, serialise::serialiseTreeNodeGetType(node));
        }
      }
      funcs = objDefGetFuncPtr(static_cast<int32_t>(defId));
      serialise::serialiseStreamSetStructureSizeIfUnset(stream, ClassSizes(funcs).instance);
    }
  }
  const int32_t parent = objDefGetUnit(static_cast<int32_t>(defId))->parentId;
  objConstructorFunc parentConstructor = nullptr;
  if (parent != 0) {
    result = meCallConstructor(inst, static_cast<uint32_t>(parent), params, stream);
    parentConstructor = objDefGetFuncPtr(parent)->constructor;
  }
  if (result != 0) {
    const objConstructorFunc constructor = funcs->constructor;
    if (constructor != nullptr && parentConstructor != constructor) {
      if (constructor(inst, params, stream != nullptr ? 1 : 0) == 0) {
        objFactory_meCallDestructor(inst, defId, nullptr);
        result = 0;
      }
      if (stream == nullptr) {
        return result;
      }
      const serialise::serialiseFunc serialise = serialise::serialiseTreeNodeTypeGetSerialiseFunction(ClassNodeType(defId));
      if (serialise != nullptr) {
        serialise(stream, inst);
      }
    }
  }
  if (stream != nullptr) {
    serialise::serialiseStreamReadEndStructureX(stream, inst);
  }
  return result;
}
DETIP_NATIVE(sub_8224FC50, meCallConstructor);

// objFactory_meCallDestructor(inst, defId, skip): runs the destructors of defId's class chain from the class up, each
// class's own only (one sharing the destructor just run, or skip, is skipped).
void objFactory_meCallDestructor(objInst_s* inst, uint32_t defId, objDestructorFunc skip) {
  for (;;) {
    const objFunc_s* funcs = objDefGetFuncPtr(static_cast<int32_t>(defId));
    const objDestructorFunc destructor = funcs->destructor;
    if (destructor != nullptr && skip != destructor) {
      destructor(inst);
    }
    const int32_t parent = objDefGetUnit(static_cast<int32_t>(defId))->parentId;
    if (parent == 0) {
      return;
    }
    skip = funcs->destructor;
    defId = static_cast<uint32_t>(parent);
  }
}
DETIP_NATIVE(sub_8224FEC0, objFactory_meCallDestructor);

// objFactorySerialiseWrite(stream, objInst, name): writes objInst under name: its section (what kind of object, its
// class and parameters, and for an avatar its model and pinata state), then every class's part. Without an object it
// writes a null section. The section is a local, as on the guest; natively it starts cleared.
void objFactorySerialiseWrite(serialise::serialiseStream_s* stream, objInst_s* objInst, const char* name) {
  objFactorySerialiseSectionUnion_u section{};
  if (objInst == nullptr) {
    section.type = kSectionNull;
    section.objDefinitionId = 0;
    std::memset(section.objParamsAid, 0, kAidSize);
    serialise::RWStructure(stream, &section, name, kSectionStructure, 0, objFactorySerialiseSectionUnion_Serialise);
    return;
  }
  const uint32_t defId = objInst->defId;
  if (objInstIsDerivedFrom(objInst, kDefIdAvatar) != 0) {
    const avatar::avatarInst_s* avatar = reinterpret_cast<const avatar::avatarInst_s*>(objInst);
    const uint8_t* modelAid = avatar::avatarInstGetModelAid(avatar);
    const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(avatar);
    section.type = kSectionPinataAvatar;
    if (modelAid == nullptr) {
      std::memset(section.modelAid, 0, kAidSize);  // the default model aid (0x8210A230), all zero
    } else {
      std::memcpy(section.modelAid, modelAid, kAidSize);
    }
    section.modelScale = modding::variants::VariantSavedScale(avatar).z;  // the model's own, but a mod's variant is saved in its species' size
    const uint32_t residency = avatar::avatarInstGetType(avatar);
    uint32_t isResident = 1;
    if (residency == 0 || residency == 2) {
      const uint8_t* residentFlag = avatar::avatarInstGetResidentFlag(avatar);
      if (residentFlag != nullptr) {
        isResident = *residentFlag;
      }
    }
    section.isResident = isResident;
    section.isMature = avatar::avatarInstGetIsMature(avatar);
    if (juice != nullptr) {
      section.tag = static_cast<uint32_t>(avatar::avatarInstGetTag(avatar));
      section.age = juice->age;
      section.owner = juice != nullptr ? static_cast<uint32_t>(juice->owner) : kOwnerWithoutJuice;
    } else {
      section.tag = 0;
      section.owner = 0;
      section.age = 0.0f;
    }
  } else if (objInstIsDerivedFrom(objInst, kDefIdSceneControlObj) != 0) {
    section.type = kSectionSceneControl;
  } else if (objInstIsDerivedFrom(objInst, kDefIdActorBody) != 0) {
    section.type = kSectionActorBody;
    section.actor = reinterpret_cast<const actor::actorBodyInst_s*>(objInst)->actor.get();
  } else {
    section.type = kSectionObject;
  }
  section.objDefinitionId = defId;
  std::memcpy(section.objParamsAid, objInst->objParamsAid, kAidSize);
  ClassSizes(objDefGetFuncPtr(static_cast<int32_t>(defId)));  // the original asks the class's sizes and does not use them
  serialise::RWStructure(stream, &section, name, kSectionStructure, 0, objFactorySerialiseSectionUnion_Serialise);
  meSerialiseWrite(objInst, defId, stream);
}
DETIP_NATIVE(sub_8224F420, objFactorySerialiseWrite);

// objFactorySerialiseSectionUnion_Serialise(stream, section): a save section: its type, class and parameters aid, then
// an actor body's actor or a pinata's model and state. The class, tag and owner do not keep their results. 0 for a null
// section, else 1.
int32_t objFactorySerialiseSectionUnion_Serialise(serialise::serialiseStream_s* stream, objFactorySerialiseSectionUnion_u* section) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(objFactorySerialiseSectionUnion_u));
  RWInt(stream, &section->type, "type");
  RWIntLeaveSuccess(stream, &section->objDefinitionId, "objDefinitionId");
  SerialiseAssetId(stream, section->objParamsAid, "objParamsAid");
  const uint32_t type = section->type;
  if (type == kSectionNull) {
    return 0;
  }
  if (type == kSectionActorBody) {
    RWPointer(stream, &section->actor, "actor");
    return 1;
  }
  if (type != kSectionPinataAvatar) {
    return 1;
  }
  SerialiseAssetId(stream, section->modelAid, "modelAid");
  RWFloat(stream, &section->modelScale, "modelScale");
  RWTagLeaveSuccess(stream, &section->tag, "tag", tags::TagRole::kIdentity);
  RWFloat(stream, &section->age, "age");
  RWBool(stream, &section->isResident, "isResident");
  RWBool(stream, &section->isMature, "isMature");
  RWIntLeaveSuccess(stream, &section->owner, "owner");
  return 1;
}
DETIP_NATIVE(sub_8224F740, objFactorySerialiseSectionUnion_Serialise);

// meSerialiseWrite(inst, defId, stream): writes defId's part of inst as a registered structure of the class's node
// type, with its parent classes' parts inside it, then ends the structure. The guest inlines the end
// (serialiseStreamWriteEndStructure); it is serialiseStreamRW_EndStructureX2's write branch.
void meSerialiseWrite(objInst_s* inst, uint32_t defId, serialise::serialiseStream_s* stream) {
  objDefGetFuncPtr(static_cast<int32_t>(defId));
  const uint32_t type = ClassNodeType(defId);
  serialise::serialiseStreamWriteBeginStructureX(stream, inst, objDefGetClassName(static_cast<int32_t>(defId)), type, 1);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, ClassSizes(objDefGetFuncPtr(static_cast<int32_t>(defId))).instance);
  const int32_t parent = objDefGetUnit(static_cast<int32_t>(defId))->parentId;
  if (parent != 0) {
    meSerialiseWrite(inst, static_cast<uint32_t>(parent), stream);
  }
  const serialise::serialiseFunc serialise = serialise::serialiseTreeNodeTypeGetSerialiseFunction(type);
  if (serialise != nullptr) {
    serialise(stream, inst);
  }
  serialise::serialiseStreamRW_EndStructureX2(stream);
}
DETIP_NATIVE(sub_8224FF68, meSerialiseWrite);

void objSerialiseFunctionsInstall() {
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(ClassNodeType(kDefIdObj)), serialise::SerialiseFuncOf<objInst_s, objInst_Serialise>);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(kSectionStructure, serialise::SerialiseFuncOf<objFactorySerialiseSectionUnion_u, objFactorySerialiseSectionUnion_Serialise>);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(kNetSyncInstStructure, serialise::SerialiseFuncOf<objNetSyncInst_s, objNetSyncInst_Serialise>);
}

// The objects loaded from streams so far (the guest's word at 0x83E9CD14). Nothing else reads it.
uint32_t* objFactoryGetLoadCount() {
  static uint32_t count = 0;
  return &count;
}

// objFactoryLoadFromStream(stream, objInstPtr, scene, name, objParameters): the object a save section holds made into
// *objInstPtr (null when the section cannot be read or holds none). A pinata is made through meCreatePinataAvatar with
// its stats' bundles loaded for the time (and its game time from the garden's played seconds); any other object
// through its class with the given parameters, or a copy of its parameters asset, or fresh ones of its class (its
// model and scale set for a pinata the support module did not make). A scene controller is appended to the scene's
// controllers, a pinata not left off the scene's tick tree put in it after the tree's first node.
void objFactoryLoadFromStream(serialise::serialiseStream_s* stream, objInst_s** objInstPtr, void* sceneArg, const char* name, const objParams_s* objParameters) {
  app::appScene_s* scene = static_cast<app::appScene_s*>(sceneArg);
  objFactorySerialiseSectionUnion_u section{};
  *objFactoryGetLoadCount() += 1;
  if (!serialise::RWStructure(stream, &section, name, kSectionStructure, 0, objFactorySerialiseSectionUnion_Serialise)) {
    *objInstPtr = nullptr;
    return;
  }
  if (scene == nullptr) {
    scene = app::appSceneGetActiveScene();
  }
  if (section.type == kSectionNull) {
    *objInstPtr = nullptr;
    return;
  }

  objInst_s* created = nullptr;
  const uint8_t* modelAid = nullptr;
  float modelScale = 1.0f;
  bool linkOnly = false;
  if (section.type == kSectionPinataAvatar) {
    if (section.tag != 0) {
      char statsName[kStatsNameBytes];
      uint8_t bundleAid[kAidSize];
      asset::assetDbPackageManagerLoadUnit_s unit;
      stats::statsCommonGetStatsAidFromTag(static_cast<int32_t>(section.tag), statsName);
      asset::statsCommonGetStatsAidFromTag(statsName, bundleAid);
      asset::assetDbPackageManagerLoadBundlesX(bundleAid, &unit, 1, 0);
      const garden::gardenMain_s* garden = scene->game->garden;
      const float playedSecs = garden != nullptr ? garden->playedSecs : 0.0f;
      auto** out = reinterpret_cast<avatar::avatarInst_s**>(objInstPtr);
      support::meCreatePinataAvatar(out, scene, nullptr, nullptr, 1.0f, static_cast<int32_t>(section.tag), playedSecs, section.age, section.modelScale, nullptr, static_cast<int32_t>(section.owner), 0, nullptr, section.modelAid, stream);
      asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&unit);
      created = *objInstPtr;
    }
    modelScale = section.modelScale;
    modelAid = section.modelAid;
    linkOnly = created != nullptr;
  }

  if (!linkOnly) {
    objParams_s* params = const_cast<objParams_s*>(objParameters);
    objParams_s* duplicate = nullptr;
    objParams_s* allocated = nullptr;
    if (objParameters == nullptr) {
      static constexpr uint8_t kNoAid[kAidSize] = {};
      if (std::memcmp(section.objParamsAid, kNoAid, kAidSize) != 0) {
        duplicate = objParamsAssetOpenDuplicate(section.objParamsAid);
        params = duplicate;
      } else if (section.objDefinitionId != 0) {
        objSizeInfo_s sizeInfo{};
        static_cast<objGetSizeFunc>(objDefGetFuncPtr(static_cast<int32_t>(section.objDefinitionId))->getSize)(&sizeInfo);
        allocated = static_cast<objParams_s*>(gl::glMemAllocCleared(sizeInfo.parameters));
        objParamsInit(allocated);
        params = allocated;
      }
      params->scene = scene;
      if (modelAid != nullptr) {
        auto* avatarParams = reinterpret_cast<avatar::avatarParams_s*>(params);
        avatar::avatarParamsSetModelAid(avatarParams, modelAid);
        avatarParams->scale = 1.0f;
        avatarParams->modelScale = modelScale;
      }
    }
    if (section.type == kSectionActorBody) {
      reinterpret_cast<actor::actorBodyParams_s*>(params)->actor = static_cast<avatar::avatarInst_s*>(section.actor.get());
    }
    if (section.objDefinitionId != 0) {
      objFactoryCreate(section.objDefinitionId, params, objInstPtr, stream);
    } else {
      *objInstPtr = nullptr;
    }
    created = *objInstPtr;
    if (duplicate != nullptr) {
      gl::glMemFree(duplicate);
    }
    if (allocated != nullptr) {
      gl::glMemFree(allocated);
    }
    if (created == nullptr) {
      return;
    }
  }

  if (section.type == kSectionSceneControl) {
    // Appended after the node the walk back from the controllers' sentinel ends at.
    ds::dsLinkedListNode_s* last = &scene->control.sentinel;
    while (last->prevPtr != nullptr) {
      last = last->prevPtr;
    }
    ds::dsLinkedListNode_s* node = &reinterpret_cast<scene::sceneControlObjInst_s*>(created)->listNode;
    ds::dsLinkedListNode_s* next = last->nextPtr;
    last->nextPtr = node;
    node->prevPtr = last;
    node->nextPtr = next;
    if (next != nullptr) {
      next->prevPtr = node;
    }
  } else if (section.type == kSectionPinataAvatar) {
    auto* avatar = reinterpret_cast<avatar::avatarInst_s*>(created);
    ds::dsTreeNode_s* link = &avatar->tickTreeNode;
    if (avatar->notAddedToTickTree == 0 && link->parentPtr == nullptr) {
      ds::dsTreeNode_s* sentinel = &scene->obj.tickTreeSentinel;
      ds::dsTreeNode_s* first = sentinel->childPtr;
      if (first != nullptr) {
        link->parentPtr = first->parentPtr;
        link->nextSiblingPtr = first->nextSiblingPtr;
        link->prevSiblingPtr = first;
        if (first->nextSiblingPtr != nullptr) {
          first->nextSiblingPtr->prevSiblingPtr = link;
        }
        first->nextSiblingPtr = link;
      } else {
        sentinel->childPtr = link;
        link->parentPtr = sentinel;
        link->nextSiblingPtr = nullptr;
        link->prevSiblingPtr = nullptr;
      }
    }
  }
}
DETIP_NATIVE(sub_8224EFF8, objFactoryLoadFromStream);

}  // namespace detip::native::obj
