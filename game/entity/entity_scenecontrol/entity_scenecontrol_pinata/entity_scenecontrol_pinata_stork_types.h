#pragma once

// entity_scenecontrol_pinata_stork, native: the pinata stork scene controller's instance (696 bytes on the guest, as
// its serialiser gives it), its deliveries (56 bytes each) and its workspace (4 bytes). Its parameters are the scene
// controller's own.

#include <cstddef>
#include <cstdint>

#include "game/asset/asset_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "core/native_ptr.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {

// The stork controller's sub states.
inline constexpr int32_t kStorkLoading = 0;
inline constexpr int32_t kStorkWaiting = 1;
inline constexpr int32_t kStorkSpawned = 2;
inline constexpr int32_t kStorkDelivering = 3;

// entitySceneControlPinataStorkDelivery_s: an egg delivery (56 bytes on the guest, a glMemAlloc'd block linked through
// its node; names from its serialiser).
struct entitySceneControlPinataStorkDelivery_s {
  ds::dsLinkedListNode_s node;               // +0x00
  int32_t deliveryRef;                       // +0x08 its id
  obj::gameIdComplete_s eggParents[2];       // +0x0C the parents' game ids
  int32_t eggTag;                            // +0x18
  Ptr<avatar::avatarInst_s> eggAvatar;       // +0x1C the egg, once made
  uint32_t eggIsWildcardOpportunity;         // +0x20
  int32_t eggWildcardSwitchId;               // +0x24
  int32_t homeTag;                           // +0x28 the parent's tag
  Ptr<avatar::avatarInst_s> homeAvatar;      // +0x2C the parent found
  uint16_t homeUniqueId;                     // +0x30 the parent's game id number
  uint16_t eggUniqueId;                      // +0x32 the egg's game id number
  uint32_t isTwin;                           // +0x34 passed on to the egg
  int32_t babyTag;                           // native only: the mod species the egg hatches when its egg is a base one, kNullTag for none
};

// entitySceneControlPinataStorkInst_s: Storkos's controller (names from its serialiser).
struct entitySceneControlPinataStorkInst_s {
  scene::sceneControlObjInst_s base;
  uint32_t hasDeliveredOne;                               // +0xA0 a delivery's start sets it
  uint8_t unknown_A4[4];
  entityScenePinataHelperLoadUnit_u bundles;                   // +0xA8 the load unit of his bundles
  ds::dsLinkedListNode_s deliverySentinel;                // +0x280 the waiting deliveries (its next is the first)
  ds::dsLinkedListNode_s successfulDeliveries;            // +0x288 the eggs delivered, waiting to hatch
  Ptr<entitySceneControlPinataStorkDelivery_s> currentlyDelivering;  // +0x290 the delivery under way
  int32_t deliveryRef;                                    // +0x294 the deliveries requested so far, the id of the last
  uint32_t hasShownHomeRemovedPip;                        // +0x298
  uint32_t hasShownDeliveryCancelledPip;                  // +0x29C
  Ptr<avatar::avatarInst_s> storkActor;                   // +0x2A0 Storkos
  Ptr<avatar::avatarInst_s> storkHouse;                   // +0x2A4 the avatar the parent search starts from
  uint32_t alertHandle;                                   // +0x2A8 the game alert he waits to show, -1 for none
  int32_t subState;                                       // +0x2AC kStork*
  float goHomeTimer;                                      // +0x2B0 seconds he stays after delivering
  uint8_t unknown_2B4[4];
};

// entitySceneControlPinataStorkWorkspace_s: the stork's controller.
struct entitySceneControlPinataStorkWorkspace_s {
  Ptr<entitySceneControlPinataStorkInst_s> storkControllerInst;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(entitySceneControlPinataStorkDelivery_s, eggParents) == 12 && offsetof(entitySceneControlPinataStorkDelivery_s, eggTag) == 24);
static_assert(offsetof(entitySceneControlPinataStorkDelivery_s, homeUniqueId) == 48 && offsetof(entitySceneControlPinataStorkDelivery_s, isTwin) == 52);
static_assert(sizeof(entitySceneControlPinataStorkInst_s) == 696 && offsetof(entitySceneControlPinataStorkInst_s, bundles) == 168 && offsetof(entitySceneControlPinataStorkInst_s, deliverySentinel) == 640);
static_assert(offsetof(entitySceneControlPinataStorkInst_s, storkActor) == 672 && offsetof(entitySceneControlPinataStorkInst_s, goHomeTimer) == 688 && sizeof(entitySceneControlPinataStorkWorkspace_s) == 4);
#endif

}  // namespace detip::native::entity::scenecontrol
