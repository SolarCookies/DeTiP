// ds_list_rest, native: XuiHandleManager_c::GetObj (stage 1 game/ds/ds_list.cpp keeps it, as it sits among the list
// functions in the retail build; it is the UI's).

#include "game/ds/ds_list_rest.h"

#include "core/native.h"
#include "game/ui/ui_xui/ui_xui.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

}  // namespace

// XuiHandleManager_c::GetObj(manager, handle): the object of handle, from the list its top 16 bits select, or 0 (for
// the -1 handle, a missing list or node).
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle) {
  if (handle == kNoHandle) {
    return 0;
  }
  uiXuiHandleList_s* const list = manager->lists[handle >> 16];
  if (list == nullptr) {
    return 0;
  }
  const uiXuiHandleNode_s* const node = uiXuiSystemHandleList_c__meGetNode(list, handle);
  return node != nullptr ? node->object : 0;
}
DETIP_NATIVE(sub_82297CC8, uiXuiHandleManagerGetObj);

}  // namespace detip::native::ui
