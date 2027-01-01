// desc_execute_playerconversation, native: executing the player conversation component.

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/desc/desc_support.h"

namespace detip::native::desc {

namespace {

constexpr uint32_t kTalkerTag = 196;
constexpr uint32_t kFromPip = 200;

}  // namespace

// descExecutePlayerConversation(garden, desc): the component's line (its loctext, talker and pip flag) added to the
// player's conversations.
uint32_t descExecutePlayerConversation([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  player::profileInst_s* profile = DescPlayer()->profile;
  player::playerConversationsAddItem(profile->conversations, reinterpret_cast<const char*>(desc + kDescData), At<int32_t>(desc, kTalkerTag), At<uint32_t>(desc, kFromPip));
  return 0;
}
DETIP_NATIVE(sub_822EF610, descExecutePlayerConversation);

}  // namespace detip::native::desc
