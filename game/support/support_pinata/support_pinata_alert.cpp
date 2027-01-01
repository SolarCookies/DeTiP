// support_pinata_alert, native: the game event alerts that name a pinata (its own name, or its species' name).

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr uint32_t kNameBufferSize = 2048;  // the wide characters of the alert's name buffer (0x83E9F4B0)

}  // namespace

// supportPinataAlertCreateAlertWithAvatarNameAsArg(alert, event, avatar): the alert of the event sent with the avatar's
// name (the one the player gave it, else its species' localised name) as its one text argument.
void supportPinataAlertCreateAlertWithAvatarNameAsArg(uint32_t alert, uint32_t event, avatar::avatarInst_s* avatar) {
  auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(ds::dsList2_s))));
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(Ptr<void>)), 3, 0);  // blocks of argument Ptrs (4 bytes on the guest)
  auto* args = reinterpret_cast<ui::uiLocTextArgList_s*>(list);
  const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(Juice(avatar));
  if (name == nullptr) {
    name = pinataobj::pinataobjGetLocName(avatar->_pinata.tag);
  }
  char16_t* buffer = ui::uiGetAlertNameBuffer();
  libcmt::wcsncpy_s(buffer, kNameBufferSize, name, kNameBufferSize - 1);
  ui::uiLocTextArgListAddTextArg(args, buffer, kNameBufferSize);
  game::gameEventSendCharacterFromTableEx(event, alert, 0xFFFFFFFFu, avatar, 0, 0, 0, 0, args, 0, 0, 0, 1, 0xFFFFFFFFu, 0, 0xFFFFFFFFu);
  ui::uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_82558EB0, supportPinataAlertCreateAlertWithAvatarNameAsArg);

}  // namespace detip::native::support
