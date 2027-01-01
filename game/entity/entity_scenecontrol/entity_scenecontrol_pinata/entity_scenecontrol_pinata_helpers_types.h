#pragma once

// entity_scenecontrol_pinata_helpers, native: the pinata helpers scene controller's structures. The controller keeps a
// list of helper types (one per usable hired help tag), each with its counts and two linked lists of the helpers it
// holds back in the village; names from the serialisers.

#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/generator2/generator2_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataHelpersIndividualData_s: a helper held in a type's list (12 bytes on the guest).
struct entitySceneControlPinataHelpersIndividualData_s {
  ds::dsLinkedListNode_s listNode;
  Ptr<avatar::avatarInst_s> helper;
};

// entitySceneControlPinataHelpersHelperTypeData_s: one helper type (48 bytes on the guest). Its two lists are headed
// by sentinel nodes whose next link is the first helper.
struct entitySceneControlPinataHelpersHelperTypeData_s {
  int32_t tag;                                       // +0x00 the hired help tag
  int32_t maxAllowed;                                // +0x04 from the params
  int32_t numberInGardenHired;                       // +0x08 out of the village
  int32_t numberInGardenForHire;                     // +0x0C
  int32_t numberHired;                               // +0x10
  int32_t numberOfContracts;                         // +0x14
  int32_t numberSentHomeEarly;                       // +0x18
  int32_t retryCount;                                // +0x1C the ticks until the type may send a helper again
  ds::dsLinkedListNode_s helpersInVillage_sentinel;  // +0x20 entitySceneControlPinataHelpersIndividualData_s
  ds::dsLinkedListNode_s helpersSentHomeEarly_sentinel;  // +0x28 entitySceneControlPinataHelpersIndividualData_s
};

// entitySceneControlPinataHelpersHelperTypeList_s: the helper types (12 bytes on the guest): their count, each type's
// time control (made one by one), and the types.
struct entitySceneControlPinataHelpersHelperTypeList_s {
  int32_t numberOfTypes;
  Ptr<Ptr<support::supportPinataTimeCtrl_s>> timeCtrl;
  Ptr<entitySceneControlPinataHelpersHelperTypeData_s> type;
};

// entitySceneControlPinataHelpersInst_s: the controller (176 bytes on the guest).
struct entitySceneControlPinataHelpersInst_s {
  scene::sceneControlObjInst_s base;
  int32_t maxAllowed;                                             // +0xA0 from the params
  Ptr<entitySceneControlPinataHelpersHelperTypeList_s> helperTypeList;  // +0xA4
  int32_t retryCount;                                             // +0xA8 the ticks until any type may send a helper
  float blowContractTimer;                                        // +0xAC seconds until the next contract check
};

// A helper type's line of the params: the most of it allowed out, and a word the controller does not read.
struct entitySceneControlPinataHelpersParamsType_s {
  int32_t maxAllowed;
  uint8_t unknown_04[4];
};

// The params' type lines (six fit in the guest's 264 bytes).
inline constexpr uint32_t kHelpersParamsTypes = 6;

// entitySceneControlPinataHelpersParams_s: what the controller is made from (264 bytes on the guest).
struct entitySceneControlPinataHelpersParams_s {
  scene::sceneControlObjParams_s base;
  int32_t maxAllowed;                                                       // +0xD0
  uint8_t unknown_D4[4];                                                    // +0xD4
  entitySceneControlPinataHelpersParamsType_s types[kHelpersParamsTypes];   // +0xD8 one per helper type, in tag order
};

// entitySceneControlPinataHelpersWorkspace_s: the helpers' workspace (4 bytes on the guest), the controller.
struct entitySceneControlPinataHelpersWorkspace_s {
  Ptr<entitySceneControlPinataHelpersInst_s> helpersControllerInst;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataHelpersIndividualData_s) == 12 && sizeof(entitySceneControlPinataHelpersHelperTypeList_s) == 12);
static_assert(sizeof(entitySceneControlPinataHelpersHelperTypeData_s) == 48 && offsetof(entitySceneControlPinataHelpersHelperTypeData_s, helpersInVillage_sentinel) == 32);
static_assert(sizeof(entitySceneControlPinataHelpersInst_s) == 176 && offsetof(entitySceneControlPinataHelpersInst_s, helperTypeList) == 0xA4);
static_assert(sizeof(entitySceneControlPinataHelpersParams_s) == 264 && offsetof(entitySceneControlPinataHelpersParams_s, types) == 0xD8);
#endif

}  // namespace detip::native::entity::scenecontrol
