// ui_xui_ingame_shop_accessoriser, native: the accessory shop (scene 36): an avatar viewer showing the animal with its
// accessories (drawn by hand), the counter of accessories worn, and buying or selling one.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_body_types.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_accessoriser.h"
#include "lib/crt/crt.h"
#include "ml/ml_verlet.h"

namespace detip::native::ui {

// XuiClassPinataAvatarViewer_c::DestroyInstance(instance) (sub_825C4298). (As in ui_xui_module_pending.h.)
int32_t XuiClassPinataAvatarViewer_c__DestroyInstance(void* object);

namespace {

constexpr uint32_t kSceneId = 36;
constexpr uint32_t kMaxAccessories = 5;
constexpr int32_t kAccessoryPosHidden = 12;  // an accessory at this place counts only with a tag
constexpr int32_t kNoTag = 1;
constexpr int32_t kNoPos = 14;

// The class statics (ShopAccessoriser 0x83D21610 and its base 0x83D2160C; AccessoryAvatarViewer 0x83D21618 and its base
// 0x83D21614).
uiXuiClassStatics_s gShopAccessoriserClass;
uiXuiClassStatics_s gAccessoryAvatarViewerClass;

// The accessory workspace of the avatar a viewer shows.
pinataactor::pinataactorAccessories_s* AccessoriesOf(avatar::avatarInst_s* avatar) {
  return &pinataactor::PinataActorOf(avatar)->accessoryWorkspace;
}

// The avatar's accessories sorted by position (when the list has any).
void SortAccessories(avatar::avatarInst_s* avatar) {
  ds::dsList_s* list = AccessoriesOf(avatar)->list;
  if (list == nullptr || !(list->top.get() > list->base.get())) {
    return;
  }
  crt::qsort(list->base, list->listSize, list->blockSize, +[](const void* a, const void* b) { return pinataactor::meAccessoryComparePos(static_cast<const pinataactor::pinataactorAccessory_s*>(a), static_cast<const pinataactor::pinataactorAccessory_s*>(b)); });
}

// AccessoryAvatarViewer's table (vtbl_AccessoryAvatarViewer 0x82158120): the avatar viewer's message map, nothing on
// the avatar made or the focus, the accessories' own draw, no random animations and its deleting destructor.
const uiXuiAvatarViewerFuncs_s* AccessoryAvatarViewerFuncs() {
  return ClassTable<uiXuiAvatarViewerFuncs_s>([](uiXuiAvatarViewerFuncs_s& table) {
    table = *XuiClassPinataAvatarViewer_cGetFuncs();
    table.onAvatarCreated = +[](uiXuiAvatarViewer_s*) {};
    table.onSetFocus = +[](uiXuiAvatarViewer_s*, uint32_t) {};
    table.customDraw = +[](uiXuiAvatarViewer_s* viewer, const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view) { AccessoryAvatarViewer___MeCustomDraw(reinterpret_cast<uiAccessoryAvatarViewer_s*>(viewer), invBasis, pass, view); };
    table.playsRandomAnims = +[](uiXuiAvatarViewer_s*) { return 0; };
    table.deletingDestructor = AccessoryAvatarViewer__vector_deleting_dtor;
  });
}

// ShopAccessoriser's table (vtbl_ShopAccessoriser 0x82158140): the pinata scene's with the shop's init, its transition's
// end and a game message handler that does nothing.
const uiXuiSceneFuncs_s* ShopAccessoriserFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return ShopAccessoriser__OnInit(SceneAs<uiShopAccessoriser_s>(scene), static_cast<const uiShopAccessoriserInit_s*>(init)); };
    table.onOpened = +[](uiXuiScene_s* scene) { ShopAccessoriser__OnTransToFinished(SceneAs<uiShopAccessoriser_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s*, obj::objMsg_s*) {};
  });
}

}  // namespace

// AccessoryAvatarViewer::GetObjectFromHandle(handle): the viewer of a handle, the class looked up on the first call.
uiAccessoryAvatarViewer_s* AccessoryAvatarViewer__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<uiAccessoryAvatarViewer_s*>(ObjectOfClass(handle, gAccessoryAvatarViewerClass, u"AccessoryAvatarViewer", u"XuiControl"));
}
DETIP_NATIVE(sub_82631240, AccessoryAvatarViewer__GetObjectFromHandle);

// AccessoryAvatarViewer::CreateInstance(handle, out): a new avatar viewer with the accessory viewer's table.
int32_t AccessoryAvatarViewer__CreateInstance(uiXuiHandle object, void** out) {
  uiAccessoryAvatarViewer_s* viewer = AllocInstance<uiAccessoryAvatarViewer_s>(out);
  if (viewer == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassPinataAvatarViewer_c__XuiClassPinataAvatarViewer_c(&viewer->viewer);
  viewer->viewer.vtable = AccessoryAvatarViewerFuncs();
  viewer->viewer.handle = object;
  *out = viewer;
  return kXuiOk;
}
DETIP_NATIVE(sub_826312B8, AccessoryAvatarViewer__CreateInstance);

// ShopAccessoriser::CreateInstance(handle, out): a new accessory shop, its counter not found yet.
int32_t ShopAccessoriser__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiShopAccessoriser_s>(object, out, kSceneId, ShopAccessoriserFuncs(), [](uiShopAccessoriser_s* shop) {
    shop->counter = 0;
  });
}
DETIP_NATIVE(sub_82631328, ShopAccessoriser__CreateInstance);

// ShopAccessoriser::OnInit(this, initData): the avatar viewer found and shown the shop's object's tag, nothing sold
// yet, the counter found; never focused. Returns 1.
uint32_t ShopAccessoriser__OnInit(uiShopAccessoriser_s* self, const uiShopAccessoriserInit_s* init) {
  uiXuiHandle child = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"avatarViewer", &child);
  uiAccessoryAvatarViewer_s* viewer = AccessoryAvatarViewer__GetObjectFromHandle(child);
  self->viewer = viewer;
  avatar::avatarInst_s* object = init->object;
  XuiClassPinataAvatarViewer_c__ViewPinataObject(&viewer->viewer, object->_pinata.tag, 1, AccessoryAvatarViewer__OnAvatarCreated, object);
  self->unknown_1DC = -1;
  self->soldTag = kNoTag;
  self->soldPos = kNoPos;
  uiXuiElementGetChildById(self->scene.scene.handle, u"counter", &self->counter);
  self->scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_826313A0, ShopAccessoriser__OnInit);

// ShopAccessoriser::_MeUpdateCounter(this, avatar) (name proposed): the counter shows the accessories worn out of 5; one
// at place 12 without a tag is not counted.
void ShopAccessoriser__MeUpdateCounter(uiShopAccessoriser_s* self, avatar::avatarInst_s* avatar) {
  const ds::dsList_s* list = AccessoriesOf(avatar)->list;
  const uint32_t count = list != nullptr ? list->listSize : 0u;
  uint32_t worn = count;
  if (list != nullptr) {
    const uint8_t* end = list->top;
    for (const uint8_t* entry = list->base; entry < end; entry += list->blockSize) {
      const auto* accessory = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(entry);
      if (accessory->accessoryPos == kAccessoryPosHidden) {
        if (accessory->tag != kNoTag) {
          worn = count - 1;
        }
        break;
      }
    }
  }
  gl::glStringUnicodePrintf(uiTextBuffer(), kUiTextBufferSize, u"%u/%u", worn, kMaxAccessories);
  uiSetText(self->counter, uiTextBuffer());
}
DETIP_NATIVE(sub_82631430, ShopAccessoriser__MeUpdateCounter);

// ShopAccessoriser::OnTransToFinished(this): both transitions of the scene set to "trans_to_display".
void ShopAccessoriser__OnTransToFinished(uiShopAccessoriser_s* self) {
  XuiClass_Scene___MeSetProperty(&self->scene.scene, self->scene.scene.handle, u"TransTo", u"trans_to_display");
  XuiClass_Scene___MeSetProperty(&self->scene.scene, self->scene.scene.handle, u"TransBackTo", u"trans_to_display");
}
DETIP_NATIVE(sub_826314F8, ShopAccessoriser__OnTransToFinished);

// ShopAccessoriser::BuyAccessory(this, value): every accessory of the avatar shown gets `value` as its transparent word
// (+60). Retail quirk: an index past the list's end would write at guest address 60; it can not happen.
void ShopAccessoriser__BuyAccessory(uiShopAccessoriser_s* self, uint32_t value) {
  uiAccessoryAvatarViewer_s* viewer = self->viewer;
  const ds::dsList_s* first = AccessoriesOf(viewer->viewer.avatar)->list;
  const uint32_t count = first != nullptr ? first->listSize : 0u;
  for (uint32_t index = 0; index < count; ++index) {
    const ds::dsList_s* list = AccessoriesOf(viewer->viewer.avatar)->list;
    if (list == nullptr || list->listSize <= index) {
      continue;
    }
    auto* accessory = reinterpret_cast<pinataactor::pinataactorAccessory_s*>(list->base.get() + static_cast<uint32_t>(list->blockSize) * index);
    accessory->transparent = static_cast<int32_t>(value);
  }
}
DETIP_NATIVE(sub_82631560, ShopAccessoriser__BuyAccessory);

// ShopAccessoriser::SellAccessory(this, tag, colour): when the accessory sold takes the same place (the stats' +748) as
// the last one, the shop goes back to nothing sold; then the accessory is added to the avatar shown. Retail quirk: the
// stats are read and released through null when a tag has none; natively such a tag's place reads as 0.
void ShopAccessoriser__SellAccessory(uiShopAccessoriser_s* self, int32_t tag, uint32_t colour) {
  const int32_t lastTag = self->soldTag;
  if (lastTag != kNoTag) {
    const auto placeOf = [](int32_t of) {
      stats::statsManagerUnit_s* unit = stats::meLoadStats(of);
      int32_t place = 0;
      if (unit != nullptr) {
        if (unit->common != nullptr) {
          // The accessory's place.
          place = static_cast<int32_t>(stats::StatsAs<stats::statsAvatarAccessory_s>(unit->common.get())->accessoryPos);
        }
        unit->refCount -= 1;
      }
      return place;
    };
    const int32_t lastPlace = placeOf(lastTag);
    const int32_t soldPlace = placeOf(tag);
    if (lastPlace == soldPlace) {
      self->soldTag = kNoTag;
      self->soldPos = kNoPos;
    }
  }
  AccessoryAvatarViewer__AddAccessory(self->viewer, tag, colour);
}
DETIP_NATIVE(sub_826315D8, ShopAccessoriser__SellAccessory);

// AccessoryAvatarViewer::`vector deleting destructor'(this, flags): the avatar viewer torn down, the block freed when
// asked. Returns this.
void* AccessoryAvatarViewer__vector_deleting_dtor(void* self, uint32_t flags) {
  auto* viewer = static_cast<uiAccessoryAvatarViewer_s*>(self);
  viewer->viewer.vtable = AccessoryAvatarViewerFuncs();
  XuiClassPinataAvatarViewer_c__dtor(&viewer->viewer);
  if ((flags & 1) != 0) {
    FreeInstance(self);
  }
  return self;
}
DETIP_NATIVE(sub_82631688, AccessoryAvatarViewer__vector_deleting_dtor);

// AccessoryAvatarViewer::AddAccessory(this, tag, colour) (name proposed): the accessory added to the avatar shown (a
// message), the accessories sorted, and the new one's verlets moved to the avatar's matrix.
void AccessoryAvatarViewer__AddAccessory(uiAccessoryAvatarViewer_s* viewer, int32_t tag, uint32_t colour) {
  if (viewer->viewer.avatar == nullptr) {
    return;
  }
  support::supportPinataMsg_Send_AddColouredAccessory(viewer->viewer.avatar, tag, colour);
  SortAccessories(viewer->viewer.avatar);
  avatar::avatarInst_s* avatar = viewer->viewer.avatar;
  const ds::dsList_s* list = AccessoriesOf(avatar)->list;
  if (list == nullptr) {
    return;
  }
  const uint8_t* end = list->top;
  const uint8_t* entry = list->base;
  while (true) {
    if (!(entry < end)) {
      return;
    }
    if (reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(entry)->tag == tag) {
      break;
    }
    entry += list->blockSize;
  }
  const ml::mlMtx44 matrix = avatar->_mtx.basis;
  const ds::dsList_s* verlets = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(entry)->membranes.unitList;
  if (verlets == nullptr) {
    return;
  }
  const auto* const last = reinterpret_cast<const avatar::avatarModelMembraneUnit_s*>(verlets->top.get());
  for (auto* unit = reinterpret_cast<avatar::avatarModelMembraneUnit_s*>(verlets->base.get()); unit < last; ++unit) {
    ml::mlVerletTransform(&unit->system, &matrix);
  }
}
DETIP_NATIVE(sub_826316E8, AccessoryAvatarViewer__AddAccessory);

// AccessoryAvatarViewer::_MeCustomDraw(this, invBasis, pass, view): an avatar with accessories has them drawn, with the
// device and the pass in the draw parameters.
void AccessoryAvatarViewer___MeCustomDraw(uiAccessoryAvatarViewer_s* self, [[maybe_unused]] const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view) {
  avatar::avatarInst_s* avatar = self->viewer.avatar;
  pinataactor::pinataactorAccessories_s* accessories = AccessoriesOf(avatar);
  const ds::dsList_s* list = accessories->list;
  if (list == nullptr || list->listSize == 0) {
    return;
  }
  // The draw parameters built in the original's frame: the pass and the render device, no mode or light. The original
  // gives no render state either; natively the accessories need the viewer's.
  scene::sceneObjDrawParams_s params{};
  params.pass = pass;
  params.device = render::renderGetDevice();
  params.state = view;
  pinataactor::pinataactorAccessoryDraw(accessories, &params, 1, 1);
}
DETIP_NATIVE(sub_826317F8, AccessoryAvatarViewer___MeCustomDraw);

// AccessoryAvatarViewer::OnAvatarCreated(handle, user) (name proposed): the viewer's callback once its avatar exists: the
// shop's object's appearance copied onto it, its colour displacement set when it has one, its accessories sorted.
void AccessoryAvatarViewer__OnAvatarCreated(uiXuiHandle handle, void* user) {
  uiAccessoryAvatarViewer_s* viewer = AccessoryAvatarViewer__GetObjectFromHandle(handle);
  auto* object = static_cast<avatar::avatarInst_s*>(user);
  avatar::avatarInst_s* shown = viewer->viewer.avatar;
  if (shown != nullptr) {
    // The original also passes 0, which the native supportPinataAnimalCopyAppearance does not take.
    support::supportPinataAnimalCopyAppearance(object, shown);
  }
  const int32_t displacement = entity::EntityAnimalBodyOf(actor::ActorOf(object)->body.get())->variantColour;  // its body's +2948
  if (displacement >= 0) {
    XuiClassPinataAvatarViewer_c__SetColourDisplacement(&viewer->viewer, static_cast<uint32_t>(displacement));
  }
  SortAccessories(viewer->viewer.avatar);
}
DETIP_NATIVE(sub_82631868, AccessoryAvatarViewer__OnAvatarCreated);

// uiXuiIngameShopAccessoriserRegisterClasses(): the shop registered over XuiScene (the shared DestroyInstance) and its
// avatar viewer over XuiControl (the viewer's DestroyInstance).
void uiXuiIngameShopAccessoriserRegisterClasses() {
  static const uiXuiClassRegistration_s kClasses[] = {
      {u"ShopAccessoriser", u"XuiScene", ShopAccessoriser__CreateInstance, XuiShared_XuiClassDestroyInstance, &gShopAccessoriserClass},
      {u"AccessoryAvatarViewer", u"XuiControl", AccessoryAvatarViewer__CreateInstance, XuiClassPinataAvatarViewer_c__DestroyInstance, &gAccessoryAvatarViewerClass},
  };
  RegisterClasses(kClasses);
}
DETIP_NATIVE(sub_82631908, uiXuiIngameShopAccessoriserRegisterClasses);

avatar::avatarInst_s* uiAccessoryAvatarViewerGetAvatar(const uiAccessoryAvatarViewer_s* viewer) {
  return viewer->viewer.avatar;
}

}  // namespace detip::native::ui
