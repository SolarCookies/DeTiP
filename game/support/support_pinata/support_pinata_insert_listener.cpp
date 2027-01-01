// support_pinata_insert_listener, native: the scene controllers told when a pinata of theirs is inserted (message 253,
// pinataactorNetSyncNotifyInserted). The original keeps them in words of its own that the controllers write inline:
// the totem's (Dastardos, 0x83DBDBF4), the pets' (the helpers controller, 0x83DBDC08) and the helpers' (the ruffians
// controller, 0x83DBDC30, entitySceneControlPinataRuffiansController), and a word before the totem's (0x83DBDBF0) that
// only Dastardos' destructor clears and nothing reads. Native only: none of these is a function on the console.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::support {

namespace {

// The listeners the controllers set (kInsertListenerSetTotem and kInsertListenerSetPet), and the word before them.
struct InsertListeners {
  scene::sceneControlObjInst_s* totem = nullptr;
  scene::sceneControlObjInst_s* pet = nullptr;
  uint32_t head = 0;
};

InsertListeners& Listeners() {
  static InsertListeners listeners;
  return listeners;
}

obj::objInst_s* ObjectOf(scene::sceneControlObjInst_s* controller) {
  return controller != nullptr ? &controller->objInstance : nullptr;
}

}  // namespace

// supportPinataSetInsertListener(listener, controller): the totem's (0) or the pets' (1) listener set, null to forget it.
void supportPinataSetInsertListener(uint32_t listener, scene::sceneControlObjInst_s* controller) {
  InsertListeners& listeners = Listeners();
  if (listener == 0) {
    listeners.totem = controller;
  } else if (listener == 1) {
    listeners.pet = controller;
  }
}

// supportPinataClearInsertListenerHead(): the word before the totem's listener cleared.
void supportPinataClearInsertListenerHead() {
  Listeners().head = 0;
}

// supportPinataGetInsertListener(listener): the totem's (0), the pets' (1) or the helpers' (2, the ruffians controller)
// listener as the object the message goes to, null when there is none.
obj::objInst_s* supportPinataGetInsertListener(uint32_t listener) {
  switch (listener) {
    case 0:
      return ObjectOf(Listeners().totem);
    case 1:
      return ObjectOf(Listeners().pet);
    case 2: {
      entity::entitySceneControlPinataRuffiansInst_s* ruffians = entity::scenecontrol::entitySceneControlPinataRuffiansController();
      return ruffians != nullptr ? &ruffians->base.objInstance : nullptr;
    }
    default:
      return nullptr;
  }
}

}  // namespace detip::native::support
