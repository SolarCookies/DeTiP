// ui_xui_class_dynamictexture, native: XuiClass_DynamicTexture_c, an image element showing a texture the game draws a
// model into, and the XDK message helpers the link placed beside it, which build their messages and send them through
// the UI service.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_pending.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kXmSetShowstate = 18;      // XM_SET_SHOWSTATE
constexpr uint32_t kSessionKeyOwn = 1;        // the session meSessionUsersReady checks (g_liveSessions +24)
constexpr uint32_t kSessionKeyOther = 0;      // the session its count must catch up with (g_liveSessions +20)
constexpr uint32_t kSessionMemberCount = 4;
constexpr uint32_t kKeyCurrentGroup = 101;    // a session key naming the current group's session
constexpr uint32_t kKeyNoCurrentGroup = 100;  // the key used for it when there is no current group
constexpr uint32_t kUserConnected = 1;        // a session user's flag bit

}  // namespace

// XuiClass_DynamicTexture_c::DispatchMessageMap(this, msg): XM_INIT, the source image query (the texture's brush) and
// the game's tick. S_OK for the rest.
int32_t XuiClass_DynamicTexture_c__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  uiXuiDynamicTexture_s* self = static_cast<uiXuiDynamicTexture_s*>(instance);
  const uint32_t id = msg->id;
  if (id == kXmInit) {
    return XuiClass_DynamicTexture_c___MeOnInit(self, static_cast<const uiXuiInit_s*>(msg->data.get()), &msg->handled);
  }
  if (id == kXmGetSourceImage) {
    static_cast<uiXuiSourceData_s*>(msg->data.get())->brush = self->brush;
    msg->handled = 1;
    return kXuiOk;
  }
  if (id == kXuiGameTick) {
    return XuiClass_DynamicTexture_c___MeOnGhouliesTick(self, reinterpret_cast<uiXuiGameMessage_s*>(msg), &msg->handled);
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_82290930, XuiClass_DynamicTexture_c__DispatchMessageMap);

// XuiClass_DynamicTexture_c::vector_deleting_dtor(this, flags): the texture destroyed, and freed when bit 0 of flags
// is set. Returns this.
void* XuiClass_DynamicTexture_c__vector_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiDynamicTexture_s* self = static_cast<uiXuiDynamicTexture_s*>(instance);
  XuiClass_DynamicTexture_c__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_82290988, XuiClass_DynamicTexture_c__vector_deleting_dtor);

// XuiClass_DynamicTexture_c::dtor(this): its model killed, its texture released (whether it has one or not, as the
// original does) and its brush let go.
void XuiClass_DynamicTexture_c__dtor(uiXuiDynamicTexture_s* self) {
  model::modelInst_s* model = self->model;
  self->impl.vtable = &XuiClass_DynamicTexture_cGetFuncs()->impl;
  if (model != nullptr) {
    gl::glModelKill(model);
    self->model = nullptr;
  }
  render::Release(self->texture);
  const uiXuiHandle brush = self->brush;
  self->texture = render::TextureId{};
  if (brush != 0) {
    uiXuiDestroyBrush(brush);
  }
}
DETIP_NATIVE(sub_822909E0, XuiClass_DynamicTexture_c__dtor);

// XuiControlSetImageBrush(hObj, hBrush): an XM_SET_SOURCE_IMAGE with only the brush sent to the control's outer
// object. The send's result.
int32_t XuiControlSetImageBrush(uiXuiHandle object, uiXuiHandle brush) {
  uiXuiMessage_s msg;
  uiXuiSourceImage_s data;
  XuiMessageSetSourceImage(&msg, &data, 0, 0, 0, nullptr, brush);
  return uiXuiSendMessage(uiXuiGetOuter(object), &msg);
}
DETIP_NATIVE(sub_82290FE0, XuiControlSetImageBrush);

// XuiMessageSetSourceImage(msg, data, iItem, iData, bItemData, szPath, hBrush): an XM_SET_SOURCE_IMAGE message with its
// data; only the brush is kept, the item, its index, the item data flag, the path and the last word are cleared.
void XuiMessageSetSourceImage(uiXuiMessage_s* msg, uiXuiSourceImage_s* data, [[maybe_unused]] int32_t item, [[maybe_unused]] int32_t index, [[maybe_unused]] uint32_t isItemData, [[maybe_unused]] const char16_t* path, uiXuiHandle brush) {
  uiXuiMessageInit(msg, kXmSetSourceImage);
  XuiMessageExtra(msg, data, sizeof(uiXuiSourceImage_s));
  data->brush = brush;
  data->unknown_00 = 0;
  data->index = 0;
  data->unknown_08 = 0;
  data->path = nullptr;
  data->unknown_18 = 0;
}
DETIP_NATIVE(sub_82291040, XuiMessageSetSourceImage);

// XuiMessageExtra(msg, data): 8 bytes of message data, cleared byte by byte, attached to the message. Returns msg.
uiXuiMessage_s* XuiMessageExtra8(uiXuiMessage_s* msg, void* data) {
  msg->data = data;
  uint8_t* bytes = static_cast<uint8_t*>(data);
  for (uint32_t offset = 0; offset < 8; ++offset) {
    bytes[offset] = 0;
  }
  msg->dataSize = 8;
  return msg;
}
DETIP_NATIVE(sub_823F1A48, XuiMessageExtra8);

// XuiMessageExtra(msg, data): 4 bytes of message data, cleared byte by byte, attached to the message. Returns msg.
uiXuiMessage_s* XuiMessageExtra4(uiXuiMessage_s* msg, void* data) {
  msg->data = data;
  uint8_t* bytes = static_cast<uint8_t*>(data);
  bytes[0] = 0;
  bytes[1] = 0;
  bytes[2] = 0;
  bytes[3] = 0;
  msg->dataSize = 4;
  return msg;
}
DETIP_NATIVE(sub_825C7748, XuiMessageExtra4);

// Whether the session's users are ready (name proposed: meSessionUsersReady)(): every one of key 1's session's four
// members that is connected (its user's flag bit 0) is in the session of the member table's key (the current group's
// key for 101, 100 without a current group), and the session's members in play have caught up with key 0's session's.
// 0 without either session.
uint32_t meSessionUsersReady() {
  using namespace platform::online;
  liveSessionInst_s* session = liveSessionsGetByKey(kSessionKeyOwn);
  if (session == nullptr) {
    return 0;
  }
  liveSessionMember_s* members = liveSessionInstGetMembers(session);
  if (members == nullptr) {
    return 0;
  }
  const liveSessionInst_s* current = liveSessionsGetCurrentGroup();
  for (uint32_t member = 0; member < kSessionMemberCount; ++member) {
    liveSessionUser_s* user = liveSessionMemberGetUser(members, static_cast<int32_t>(member));
    if (user == nullptr || (*liveSessionUserGetFlags(user) & kUserConnected) == 0) {
      continue;
    }
    uint32_t key = liveSessionInstGetKey(liveSessionMembersGetSession(members)) & 0xFF;
    if (key == kKeyCurrentGroup) {
      key = current == nullptr ? kKeyNoCurrentGroup : (liveSessionInstGetKey(current) & 0xFF);
    }
    if (*liveSessionUserGetInSession(liveSessionMemberGetUser(members, static_cast<int32_t>(member)), key & 0xFF) == 0) {
      return 0;
    }
  }
  liveSessionInst_s* other = liveSessionsGetByKey(kSessionKeyOther);
  if (other == nullptr) {
    return 0;
  }
  const liveSessionMember_s* otherMembers = liveSessionInstGetMembers(other);
  if (otherMembers == nullptr) {
    return 0;
  }
  return static_cast<uint32_t>(liveSessionMembersGetPlaying(members)) >= static_cast<uint32_t>(liveSessionMembersGetPlaying(otherMembers)) ? 1u : 0u;
}
DETIP_NATIVE(sub_825FC090, meSessionUsersReady);

// XuiMessageSetShowstate(msg, data, bShow): an XM_SET_SHOWSTATE message with its 4 bytes of data. Returns what
// XuiMessageExtra returns (the data).
void* XuiMessageSetShowstate_825FC180(uiXuiMessage_s* msg, uint32_t* data, uint32_t show) {
  uiXuiMessageInit(msg, kXmSetShowstate);
  void* result = XuiMessageExtra(msg, data, sizeof(*data));
  *data = show;
  return result;
}
DETIP_NATIVE(sub_825FC180, XuiMessageSetShowstate_825FC180);

// XuiMessageExtra(msg, data, size): `size` bytes of message data, cleared, attached to the message. Returns the data
// (memset's result).
void* XuiMessageExtra(uiXuiMessage_s* msg, void* data, uint32_t size) {
  msg->data = data;
  void* result = std::memset(data, 0, size);
  msg->dataSize = size;
  return result;
}
DETIP_NATIVE(sub_825FC1D0, XuiMessageExtra);

const uiXuiElementFuncs_s* XuiClass_DynamicTexture_cGetFuncs() {
  static const uiXuiElementFuncs_s* const table = [] {
    uiXuiElementFuncs_s* funcs = New<uiXuiElementFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = XuiClass_DynamicTexture_c__DispatchMessageMap;
    funcs->deletingDestructor = XuiClass_DynamicTexture_c__vector_deleting_dtor;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
