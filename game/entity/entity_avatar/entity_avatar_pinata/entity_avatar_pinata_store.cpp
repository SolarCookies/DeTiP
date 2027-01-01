// entity_avatar_pinata_store, native: the garden's store front: its class and its messages (its shop scene opened when
// a player uses it, its place as the garden's store).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_types.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_store.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_store_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr uint32_t kMsgInserted = 163;
constexpr uint32_t kMsgRemoved = 260;  // a removal of no one (its avatar null) is the garden's
constexpr uint32_t kMsgUse = 295;
constexpr uint32_t kUseShop = 184;
constexpr uint32_t kXuiShopScene = 72;
constexpr uint32_t kAbilityShop = 64;

constexpr const char* kAnimCloseOut = "closeout";  // 0x8212D89C

// The garden's store controller made to point at `store`, when there is a garden with one.
void SetGardenStore(avatarInst_s* store) {
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return;
  }
  scenecontrol::entitySceneControlPinataStoreInst_s* controller = garden::gardenMainGetStore(garden);
  if (controller != nullptr) {
    controller->storeAvatar = store;
  }
}

void Tick(avatarInst_s* store) {
  pinataavatar::pinataavatarInstTick(store);  // j_pinataavatarInstTick (8236EBF0) on the guest
}

}  // namespace

// entityAvatarPinataStore_meGetSize(sizeInfo) (sub_8236E7F0, shared on the guest with the signpost): a store's instance
// (3800 bytes on the guest) and its parameters (616, the pinata avatar's). The signpost has its own size natively.
void entityAvatarPinataStore_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataStoreInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_8236E7F0, entityAvatarPinataStore_meGetSize);

// entityAvatarPinataStoreClassFuncGet(): the store's function table, the pinata avatar's with the store's own message
// handler over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataStoreClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataStoreInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarClassFuncInit(table.funcs);
    obj::objFunc_s& objFuncs = table.funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataStore_meGetSize;
    objFuncs.constructor = store::ConstructNothing;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataStore_meInstMessage>;
    table.funcs->avatar.tickX = Tick;
    table.funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_8236E808, entityAvatarPinataStoreClassFuncGet);

// entityAvatarPinataStore_meInstMessage(store, msg): put in a scene (163), it closes and, in the active scene on a
// floor, becomes the garden's store and can be shopped at; removed (260, a removal of no one), the garden's store
// controller is pointed at it again; used for shopping (295, action 184), its shop scene opens once. Then the pinata
// avatar's handler, whose result it returns.
uint32_t entityAvatarPinataStore_meInstMessage(avatarInst_s* store, obj::objMsg_s* msg) {
  entityAvatarPinataStoreInst_s* part = StoreOf(store);
  switch (msg->id) {
    case kMsgInserted: {
      store::PlayAnim(store, kAnimCloseOut);
      part->openOut = 0;
      part->open = 1;
      app::appScene_s* scene = store->scene;
      if (scene != app::appSceneGetSceneInState(1)) {
        break;
      }
      pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(store);
      if (juice == nullptr || juice->owner != 0) {
        break;
      }
      SetGardenStore(store);
      support::supportPinataMsg_Send_AbilityModify(store, kAbilityShop, 1u);
      break;
    }
    case kMsgRemoved:
      if (reinterpret_cast<support::supportPinataMsgWord_s*>(msg)->value == 0) {
        garden::gardenMain_s* garden = garden::gardenMainGetGarden();
        if (garden != nullptr && garden::gardenMainGetStore(garden) != nullptr) {
          garden::gardenMainGetStore(garden)->storeAvatar = store;
          // The original tests the store it has just stored, so the shop scene is never closed here.
          if (store == nullptr && ui::StoreOpen() != nullptr) {
            ui::uiXuiSceneClose(&ui::StoreOpen()->scene.scene);
          }
        }
      }
      break;
    case kMsgUse: {
      auto* use = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
      const support::supportPinataActionExec_s* action = use->action;
      if (action == nullptr || action->action != kUseShop || part->shopScene != 0) {
        break;
      }
      avatarInst_s* data = store;  // the scene's data: the store
      part->shopScene = ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), kXuiShopScene, &data, use->flag, store, 0u, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
      break;
    }
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(store, msg);
}
DETIP_NATIVE(sub_8236E8A0, entityAvatarPinataStore_meInstMessage);

}  // namespace detip::native::entity
