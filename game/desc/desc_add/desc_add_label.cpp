// desc_add_label, native: a conversation line's component (type 10, version 2): its loctext, its talker and its pip
// flag. (The beta names it a label.)

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/desc/desc_pending.h"
#include "game/desc/desc_support.h"
#include "game/player/player_types.h"

namespace detip::native::desc {

namespace {

constexpr uint32_t kVersion = 2;
constexpr uint32_t kTextSize = 128;

// The component's data (player_conversations.cpp lays out the same).
struct descComConversation_s {
  char loctextId[kTextSize];
  int32_t talkerTag;
  uint32_t fromPip;
};

}  // namespace

// descAddLabel(unit, a, list): a conversation component added to the list, with the item's loctext (at most 127
// characters), its talker and the unit's second word. The original answers the component (or 0); the callers ignore
// it.
void descAddLabel(const descSaveUnit_s* unit, [[maybe_unused]] uint32_t unused, descList_s* desc) {
  uint8_t* entry = descComAdd(desc, kDescConversation, kVersion);
  if (entry == nullptr) {
    return;
  }
  const auto* item = static_cast<const player::playerConversationsItem_s*>(unit->data.get());
  auto* data = reinterpret_cast<descComConversation_s*>(entry + kDescData);
  libcmt::strncpy_s(data->loctextId, kTextSize, item->loctextId, kTextSize - 1);
  data->fromPip = unit->unknown_04;
  data->talkerTag = item->talkerTag;
}
DETIP_NATIVE(sub_822EED48, descAddLabel);

}  // namespace detip::native::desc
