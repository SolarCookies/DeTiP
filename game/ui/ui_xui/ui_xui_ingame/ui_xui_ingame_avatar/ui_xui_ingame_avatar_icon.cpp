// ui_xui_ingame_avatar_icon, native: AvatarIcon, an icon shown over an avatar.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"

namespace detip::native::ui {

namespace {

// vtbl_AvatarIcon: the avatar display's table with the icon's init and destroy.
const uiAvatarDisplayVtable_s* AvatarIconVtable() {
  return ClassTable<uiAvatarDisplayVtable_s>([](uiAvatarDisplayVtable_s& table) {
    table = *AvatarDisplay_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* params) { return AvatarIcon__OnInit(SceneAs<uiAvatarIcon_s>(scene), static_cast<const uiAvatarIconInit_s*>(params)); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { AvatarIcon__OnDestroy(SceneAs<uiAvatarIcon_s>(scene)); };
  });
}

}  // namespace

// AvatarIcon::CreateInstance(hObj, out): a new avatar icon (scene 5). kXuiOk, or kXuiOutOfMemory.
int32_t AvatarIcon__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiAvatarIcon_s>(object, out, 5, AvatarIconVtable());
}
DETIP_NATIVE(sub_825DA0C0, AvatarIcon__CreateInstance);

// AvatarIcon::OnInit(this, params): the display's init, then the icon's texture (the params' aid) opened and shown in
// its icon child. Returns 1.
uint32_t AvatarIcon__OnInit(uiAvatarIcon_s* self, const uiAvatarIconInit_s* params) {
  uiXuiHandle icon = 0;
  uiXuiElementGetChildById(self->display.scene.scene.handle, u"icon", &icon);
  AvatarDisplay__OnInit(&self->display, &params->display);
  self->display.heightMode = 1;
  self->display.scene.scene.takesFocus = 0;
  const void* texture = asset::assetManOpen_821D1CD0(params->textureAid);
  self->texture = texture;
  uiXuiSystemImageElementSetTexture(icon, texture);
  return 1;
}
DETIP_NATIVE(sub_825DA138, AvatarIcon__OnInit);

// AvatarIcon::OnDestroy(this): its texture closed.
void AvatarIcon__OnDestroy(uiAvatarIcon_s* self) {
  const void* texture = self->texture;
  if (texture == nullptr) {
    return;
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(texture));
  self->texture = nullptr;
}
DETIP_NATIVE(sub_825DA1B8, AvatarIcon__OnDestroy);

}  // namespace detip::native::ui
