// support_pinata_xui, native: the pinata code's thin wrappers on XUI elements: an image element made for a texture,
// moved, and resized. They go through the ui interface (ui), which draws the installed XUI scenes.

#include <cstdint>

#include "core/native.h"
#include "game/db/db_types.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/support/support_pinata_service_pending.h"
#include "game/support/support_pinata_shop.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

namespace {

// The HRESULT every failure of CXuiElement::SetBounds returns.
constexpr uint32_t kXuiFail = 0x80300016;

// What NotifySizeChanging is told about the change.
constexpr uint32_t kSizeChangeBoth = 3;

constexpr char16_t kImageClassName[] = u"XuiImage";        // 0x82149B94
constexpr char16_t kTexturePathFormat[] = u"dbtexture://%s";  // 0x82149BA8
constexpr uint32_t kTexturePathSize = 2048;                 // the shared text buffer's characters

}  // namespace

// supportPinataXui_CXuiImageElement_SetPosX(element, pos): the element moved to pos (passed by value) less its current
// position. Returns XuiElementSetPosition's result, which is always S_OK (0).
int32_t supportPinataXui_CXuiImageElement_SetPosX(ui::uiXuiObject_s* element, ml::mlVec pos) {
  ml::mlVec current{};
  ui::uiXuiElementGetPosition(ui::uiXuiObjectGetHandle(element), &current);
  pos -= current;
  ui::uiXuiElementSetPosition(ui::uiXuiObjectGetHandle(element), &pos);
  return 0;
}
DETIP_NATIVE(sub_825A6DB0, supportPinataXui_CXuiImageElement_SetPosX);

// CXuiElement::SetBounds(element, width, height): resizes the element once its handle casts to an element and resolves
// to its object. Returns 0, or kXuiFail.
uint32_t CXuiElement_SetBounds(ui::uiXuiObject_s* element, float width, float height) {
  const uint32_t handle = ui::uiXuiObjectGetHandle(element);
  const ui::uiXuiClass_s* const elementClass = ui::uiXuiGetElementClass();
  if (handle == 0 || elementClass == nullptr) {
    return kXuiFail;
  }
  const uint32_t cast = ui::uiXuiDynamicCast(handle, elementClass);
  if (cast == 0) {
    return kXuiFail;
  }
  void* object = nullptr;
  if (ui::uiXuiObjectFromHandle(cast, &object) < 0 || object == nullptr) {
    return kXuiFail;
  }
  ui::uiXuiElementNotifySizeChanging(cast, width, height, kSizeChangeBoth);
  return 0;
}
DETIP_NATIVE(sub_825A6FC0, CXuiElement_SetBounds);

// supportPinataXui_CXuiImageElement_Create(texture, pos, centred, scale, rotation, parent): a new XUI image element
// showing the texture, sized to the texture, pivoting on its middle when centred, placed at pos, turned by rotation (a
// roll), scaled evenly and added to parent when there is one. Returns the element's object.
ui::uiXuiObject_s* supportPinataXui_CXuiImageElement_Create(db::dbTexture_s* texture, ml::mlVec pos, uint32_t centred, float scale, float rotation, ui::uiXuiObject_s* parent) {
  uint32_t handle = 0;
  ui::uiXuiCreateObject(kImageClassName, &handle);
  void* found = nullptr;
  ui::uiXuiObjectFromHandle(handle, &found);
  ui::uiXuiObject_s* object = static_cast<ui::uiXuiObject_s*>(found);
  // Retail quirk: the path is printed with the texture itself as the wide string, so it names the texture by its own
  // first bytes; the ui's dbtexture scheme resolves that name.
  char16_t* const path = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(path, kTexturePathSize, kTexturePathFormat, reinterpret_cast<const char16_t*>(texture));
  ui::uiXuiImageElementSetImagePath(ui::uiXuiObjectGetHandle(object), path);
  const int32_t height = static_cast<int32_t>(texture->height);
  const int32_t width = static_cast<int32_t>(texture->width);
  CXuiElement_SetBounds(object, static_cast<float>(width), static_cast<float>(height));
  ml::mlVec vector{};
  if ((centred & 0xFFu) != 0) {
    vector = {static_cast<float>(width >> 1), static_cast<float>(height >> 1), 0.0f};
    ui::uiXuiElementSetPivot(ui::uiXuiObjectGetHandle(object), &vector);
  }
  supportPinataXui_CXuiImageElement_SetPosX(object, pos);
  ml::mlQuat quaternion{};
  d3dx::D3DXQuaternionRotationYawPitchRoll(&quaternion, 0.0f, 0.0f, rotation);
  ui::uiXuiElementSetRotation(ui::uiXuiObjectGetHandle(object), &quaternion);
  vector = {scale, scale, scale};
  ui::uiXuiElementSetScale(ui::uiXuiObjectGetHandle(object), &vector);
  if (parent != nullptr) {
    ui::uiXuiElementAddChild(ui::uiXuiObjectGetHandle(parent), handle);
  }
  return object;
}
DETIP_NATIVE(sub_825A6E28, supportPinataXui_CXuiImageElement_Create);

}  // namespace detip::native::support
