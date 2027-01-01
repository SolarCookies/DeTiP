// player_conversations, native: the character lines a player has heard (stage 1 game/player/player_conversations.cpp),
// as speech bubbles and as pips (50 of each at most, the oldest dropped first), so a line is only said once.

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/serialise/serialise.h"

namespace detip::native::player {

using serialise::serialiseStream_s;

namespace {

constexpr int32_t kOnlyTalker = 383;  // the one character whose lines are remembered
constexpr uint32_t kMaxItems = 50;
constexpr uint32_t kLoctextSize = 128;

// The description component a pip line is saved into (type 10, version 2): its loctext, its talker and the pip flag.
constexpr uint32_t kPipComponentType = 10;
constexpr uint32_t kPipComponentVersion = 2;
struct descComConversation_s {
  char loctextId[kLoctextSize];
  int32_t talkerTag;
  uint32_t fromPip;
};

ds::dsList2_s& ListOf(playerConversations_s* conversations, uint32_t fromPip) {
  return fromPip != 0 ? conversations->pipItems : conversations->speechbubbleItems;
}

const ds::dsList2_s& ListOf(const playerConversations_s* conversations, uint32_t fromPip) {
  return fromPip != 0 ? conversations->pipItems : conversations->speechbubbleItems;
}

playerConversationsItem_s* ItemAt(const ds::dsList2_s& list, uint32_t index) {
  return reinterpret_cast<playerConversationsItem_s*>(list.base + list.blockSize * index);
}

}  // namespace

// playerConversationsSave(conversations, desc): the speech bubble lines as labels and the pip lines as components
// (their loctext, talker and pip flag) of the save's description.
void playerConversationsSave(playerConversations_s* conversations, desc::descList_s* desc) {
  const uint32_t bubbles = conversations->speechbubbleItems.listSize;
  for (uint32_t index = 0; index < bubbles; ++index) {
    desc::descSaveUnit_s unit{};
    unit.unknown_04 = 0;
    unit.data = ItemAt(conversations->speechbubbleItems, index);
    desc::descAddLabel(&unit, 0u, desc);
  }
  const uint32_t pips = conversations->pipItems.listSize;
  for (uint32_t index = 0; index < pips; ++index) {
    const playerConversationsItem_s* item = ItemAt(conversations->pipItems, index);
    uint8_t* component = desc::descComAdd(desc, kPipComponentType, kPipComponentVersion);
    if (component == nullptr) {
      continue;
    }
    descComConversation_s* data = reinterpret_cast<descComConversation_s*>(component + desc::kDescComData);
    libcmt::strncpy_s(data->loctextId, kLoctextSize, item->loctextId, kLoctextSize - 1);
    data->fromPip = 1;
    data->talkerTag = item->talkerTag;
  }
}
DETIP_NATIVE(sub_8252B6B0, playerConversationsSave);

// playerConversationsAddItem(conversations, loctextId, talkerTag, fromPip): a line of the remembered character not
// heard yet joins its list, dropping the oldest when the list is full.
void playerConversationsAddItem(playerConversations_s* conversations, const char* loctextId, int32_t talkerTag, uint32_t fromPip) {
  if (talkerTag != kOnlyTalker) {
    return;
  }
  if (playerConversationsGetAlreadyHeard(conversations, loctextId, talkerTag, fromPip) != 0) {
    return;
  }
  ds::dsList2_s& list = ListOf(conversations, fromPip);
  if (list.listSize == kMaxItems) {
    ds::dsList2RemoveBlock(&list, list.base);
  }
  playerConversationsItem_s* item = static_cast<playerConversationsItem_s*>(ds::dsList2Insert(&list));
  libcmt::strncpy_s(item->loctextId, kLoctextSize, loctextId, kLoctextSize - 1);
  item->talkerTag = kOnlyTalker;
}
DETIP_NATIVE(sub_8252B788, playerConversationsAddItem);

// playerConversationsGetAlreadyHeard(conversations, loctextId, talkerTag, fromPip): whether the list holds the line.
int32_t playerConversationsGetAlreadyHeard(const playerConversations_s* conversations, const char* loctextId, int32_t talkerTag, uint32_t fromPip) {
  const ds::dsList2_s& list = ListOf(conversations, fromPip);
  uint8_t* const top = list.top;
  for (uint8_t* block = list.base; block < top; block += sizeof(playerConversationsItem_s)) {
    const playerConversationsItem_s* item = reinterpret_cast<const playerConversationsItem_s*>(block);
    if (talkerTag == item->talkerTag && asset::assetIdIsEqual(loctextId, item->loctextId) != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8252B808, playerConversationsGetAlreadyHeard);

// playerConversations_Serialise(stream, conversations): both lists, item by item. Returns 1.
int32_t playerConversations_Serialise(serialiseStream_s* stream, playerConversations_s* conversations) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerConversations_s));
  for (ds::dsList2_s* list : {&conversations->speechbubbleItems, &conversations->pipItems}) {
    const char* name = list == &conversations->pipItems ? "pipItems" : "speechbubbleItems";
    uint8_t* item = ds::dsList2SerialiseInitX(stream, list, sizeof(playerConversationsItem_s), name);
    while (item != nullptr) {
      ui::PlayerConversationsItem_Serialise(stream, reinterpret_cast<playerConversationsItem_s*>(item));
      item = ds::dsList2SerialiseLoopX(stream, list, item);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8252B880, playerConversations_Serialise);

}  // namespace detip::native::player
