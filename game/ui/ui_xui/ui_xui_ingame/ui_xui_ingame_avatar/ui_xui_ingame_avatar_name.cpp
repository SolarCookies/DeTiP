// ui_xui_ingame_avatar_name, native: AvatarName, the name shown over an avatar, and the XDK slider helpers its stage 1
// file inlined.

#include <cstdint>

#include "core/native.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"

namespace detip::native::ui {

namespace {

constexpr float kNameOffset = -10.0f;      // the float at 0x82BF7BFC
constexpr int32_t kTagClassFollowed = 40;  // the tag class whose names follow the avatar
constexpr uint32_t kSessionKey = 101;
constexpr uint32_t kNameChars = 40;        // the name's buffer (80 bytes of the original's frame)
constexpr uint32_t kColouredChars = 65;

// vtbl_AvatarName: the avatar display's table with the name's init, destroy and y offset.
const uiAvatarDisplayVtable_s* AvatarNameVtable() {
  return ClassTable<uiAvatarDisplayVtable_s>([](uiAvatarDisplayVtable_s& table) {
    table = *AvatarDisplay_GetVtable();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* params) { return AvatarName__OnInit(SceneAs<uiAvatarName_s>(scene), static_cast<uiAvatarNameInit_s*>(params)); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { AvatarName__OnDestroy(SceneAs<uiAvatarName_s>(scene)); };
    table.getYOffset = +[](uiAvatarDisplay_s* display) { return AvatarName___MeGetYOffset(reinterpret_cast<uiAvatarName_s*>(display)); };
  });
}

}  // namespace

// CXuiSlider::SetValue(slider, value): the slider's value set. kXuiOk, or kXuiNoElement without a slider.
int32_t CXuiSlider__SetValue(const uiXuiHandle* slider, int32_t value) {
  void* object = ElementObjectOfClass(*slider, uiXuiSliderClass());
  if (object == nullptr) {
    return kXuiNoElement;
  }
  uiXuiSliderElementSetValue(object, value);
  return kXuiOk;
}
DETIP_NATIVE(sub_825E0BC8, CXuiSlider__SetValue);

// CXuiSlider::SetRange(slider, min, max): the slider's range set and its value set again to clamp it. kXuiOk,
// kXuiInvalidArg when min is not below max, or kXuiNoElement without a slider.
int32_t CXuiSlider__SetRange(const uiXuiHandle* slider, int32_t min, int32_t max) {
  void* object = ElementObjectOfClass(*slider, uiXuiSliderClass());
  if (object == nullptr) {
    return kXuiNoElement;
  }
  if (!(min < max)) {
    return kXuiInvalidArg;
  }
  uiXuiSliderElementSetRangeFields(object, min, max);
  uiXuiSliderElementSetValue(object, uiXuiSliderElementGetValue(object));
  return kXuiOk;
}
DETIP_NATIVE(sub_825E0C58, CXuiSlider__SetRange);

// AvatarName::CreateInstance(hObj, out): a new avatar name (scene 3). kXuiOk, or kXuiOutOfMemory.
int32_t AvatarName__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiAvatarName_s>(object, out, 3, AvatarNameVtable(), [](uiAvatarName_s* scene) {
    scene->htmlChild = 0;
    scene->html = nullptr;
  });
}
DETIP_NATIVE(sub_825E0D10, AvatarName__CreateInstance);

// AvatarName::_MeGetYOffset(this): the name's offset (-10).
float AvatarName___MeGetYOffset(uiAvatarName_s*) {
  return kNameOffset;
}
DETIP_NATIVE(sub_825E0D90, AvatarName___MeGetYOffset);

// AvatarName::OnDestroy(this): its html text cleared and deleted.
void AvatarName__OnDestroy(uiAvatarName_s* self) {
  uiXuiHtmlText_s* html = self->html;
  if (html == nullptr) {
    return;
  }
  XuiHTMLText___MeClearTextureCache(html);
  if (self->html != nullptr) {
    uiXuiHtmlTextDestroy(self->html);
  }
  self->html = nullptr;
}
DETIP_NATIVE(sub_825E0F40, AvatarName__OnDestroy);

// AvatarName::OnInit(this, initData): the html name element found and its html text made, the avatar display's init,
// then the name: the owning player's gamertag when the init data asks for one and the player is in the session, else
// the avatar's own name (the player's name for it, or its species' name), in the juice's colour when it has one.
// Returns 1.
uint32_t AvatarName__OnInit(uiAvatarName_s* self, uiAvatarNameInit_s* initData) {
  char16_t name[kNameChars];
  char16_t coloured[kColouredChars];
  uiXuiElementGetChildById(self->display.scene.scene.handle, u"htmlName", &self->htmlChild);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  const uiXuiHandle child = self->htmlChild;
  self->html = html;
  XuiHTMLTextSetElement(html, child);
  AvatarDisplay__OnInit(&self->display, &initData->display);
  avatar::avatarInst_s* avatar = self->display.avatar;
  if (static_cast<int32_t>(avatar->_pinata.tagClass) == kTagClassFollowed) {
    self->display.followAvatar = 1;
  }
  self->display.heightMode = 1;
  self->display.scene.scene.takesFocus = 0;
  if (initData->playerName != 0) {
    const uint8_t owner = avatar->objectInstance._id.complete.key;
    uint32_t key = owner;
    if (static_cast<int8_t>(owner) <= -1) {
      const int32_t group = live::liveUserGroupGetDefault();
      key = group == -1 ? 0xFFFFFFFFu : live::liveUserGroupGetSessionKey(static_cast<uint32_t>(group), kSessionKey);
    }
    if (live::liveSessionGroupUserIsActive(0, key) != 0) {
      libcmt::wcsncpy_s(name, 24, live::liveSessionGroupUserGetTag(0, key), 23);
    } else {
      initData->playerName = 0;
    }
  }
  if (initData->playerName == 0) {
    const avatar::avatarInst_s* shown = self->display.avatar;
    const char16_t* text = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(static_cast<const pinatajuice::pinatajuiceInst_s*>(shown->_teamData.get()));
    if (text == nullptr) {
      text = pinataobj::pinataobjGetLocName(shown->_pinata.tag);
    }
    libcmt::wcsncpy_s(name, 36, text, 35);
  }
  const char16_t* shownText = name;
  const uint32_t colour = static_cast<const pinatajuice::pinatajuiceInst_s*>(self->display.avatar->_teamData.get())->nameColour;
  if (colour != 0 && static_cast<int32_t>(colour) != -1) {
    gl::glStringUnicodePrintf(coloured, kColouredChars, u"<font color=\"#%0x\">%s</font>", colour, name);
    shownText = coloured;
  }
  uiTextExpandIconTokens(self->html, shownText, 0, 1, 6, 1);
  return 1;
}
DETIP_NATIVE(sub_825E0DA0, AvatarName__OnInit);

}  // namespace detip::native::ui
