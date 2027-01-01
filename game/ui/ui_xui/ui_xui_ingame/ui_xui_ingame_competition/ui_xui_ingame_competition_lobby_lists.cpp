// ui_xui_ingame_competition_lobby_lists, native: the competition lobby's pinata and player picks: the garden's joinable
// pinatas and the one closest to a slot's cursor, the scrolly lists a slot opens and their callbacks, and the pinata a
// slot races with (its avatar data taken from a garden pinata, or made at random).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/modding/variants/variant_standins.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

using namespace lobby;

namespace {

constexpr int32_t kTagNone = 1;
constexpr int32_t kTagDragon = 32;
constexpr int32_t kTagDinosaur = 29;
constexpr int32_t kTagSkipped = 29;
constexpr int32_t kTagGroupFallback = 135;  // the tag of a slot whose tag group is empty
constexpr uint32_t kListPicked = 1;         // a list closed on a pick
constexpr uint32_t kListQuit = 3;           // a list closed on a quit
constexpr uint32_t kSceneScrollyList = 93;
constexpr uint32_t kAbilityList = 82;
constexpr int32_t kFriendsReady = 2;
constexpr uint32_t kSearchFlagsClose = 0x00600000;
constexpr uint32_t kMsgAvatarReply = 497;
constexpr float kMilliseconds = 1000.0f;
constexpr float kRandomRange = 166.0f;
constexpr float kRandomFirst = 3.0f;
constexpr float kJoinHealth = 0.5f;

// The dragon's parts' bit positions in its model's switch states (the bytes at +4 of 0x820D5F70's 8 byte entries).
constexpr uint8_t kDragonPartBits[kCompetitionDragonParts] = {10, 11, 12, 13, 14, 15, 16, 17, 18};

// The player list's entry kinds.
constexpr uint32_t kEntryEmpty = 1;
constexpr uint32_t kEntryAi = 3;
constexpr uint32_t kEntryFriend = 4;
constexpr uint32_t kEntryOpen = 5;

// What meCanJoin is given: the slot record and the lobby.
struct CanJoinContext {
  uiCompetitionLobbySlot_s* gamer;
  uiCompetitionLobby_s* lobby;
};

// The message 497 the lobby asks a pinata (a word answered after the id).
struct ReplyMsg {
  obj::objMsg_s head;
  uint32_t reply;
};

// The entry `index` of a slot's entry list.
uiCompetitionLobbyListEntry_s* EntryAt(ds::dsList2_s* entries, uint32_t index) {
  return reinterpret_cast<uiCompetitionLobbyListEntry_s*>(entries->base.get() + entries->blockSize * index);
}

// The inlined append to a dsList2_s: grown by its growth count of blocks when full (glMemRealloc, or glMemAlloc for an
// empty list), counted, and the new block returned.
uiCompetitionLobbyListEntry_s* Append(ds::dsList2_s* list) {
  uint8_t* end = list->top;
  if (end == list->max.get()) {
    uint8_t* base = list->base;
    const uint32_t used = static_cast<uint32_t>(end - base);
    const uint32_t size = static_cast<uint32_t>(list->allocSize) * list->blockSize + used;
    auto* grown = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
    list->base = grown;
    list->top = grown + used;
    list->max = grown + size;
  }
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  uint8_t* block = list->top;
  list->top = block + list->blockSize;
  return reinterpret_cast<uiCompetitionLobbyListEntry_s*>(block);
}

// A slot's entry list freed: its textures let go, the list destroyed and freed.
void FreeSlotList(Ptr<ds::dsList2_s>* field) {
  XuiCompetitionLobbySlot__ReleaseListTextures(*field);
  ds::dsList2_s* list = *field;
  ds::dsList2Destruct(list);
  gl::glMemFree(list);
  *field = nullptr;
}

// A slot's html text's element shown or hidden.
void ShowHtml(const uiXuiHtmlText_s* html, uint32_t show) {
  XuiElementSetShow_825F0F90(html->element, show);
}

// A pinata entry's three images copied to its scrolly list item and the list's appearance refreshed.
void RefreshPinataItem(uiXuiScrollyList_s* list, uint32_t index, const uiCompetitionLobbyListEntry_s* entry) {
  if (static_cast<int32_t>(index) >= XuiClassPinataScrollyListGetItemCount(list) || static_cast<int32_t>(index) < 0) {
    return;
  }
  uiXuiScrollyListItem_s* item = XuiClassPinataScrollyListGetItemAt(list, static_cast<int32_t>(index));
  for (uint32_t image = 0; image < kScrollyListImages; ++image) {
    item->images[image] = entry->images[image];
  }
  XuiClassPinataScrollyList___MeRefreshListAppearance(list, 0);
}

// The repeat word of a scrolly list's item set, when the item exists.
void SetItemWord(uiXuiScrollyList_s* list, uint32_t index, uint32_t value) {
  if (static_cast<int32_t>(index) < XuiClassPinataScrollyListGetItemCount(list) && static_cast<int32_t>(index) >= 0) {
    XuiClassPinataScrollyListGetItemAt(list, static_cast<int32_t>(index))->repeat = value;
  }
}

// A scrolly list's callbacks block, as _MeOpenScrollyList takes it: the selection changed and finished callbacks, a
// third callback (or none), whether the list belongs to this box's user, three cleared words and the selected slot's
// holder of the lobby's data.
void FillListCallbacks(const uiCompetitionLobby_s* self, uiCompetitionListCallbacks_s* block, uiCompetitionListSelChangedFunc selChanged, uiCompetitionListFinishedFunc finished, uiCompetitionListThirdFunc third, uint32_t user) {
  const uiCompetitionHolder_s* texture = uiCompetitionLobbyDataGetHolder(self->data, static_cast<uint32_t>(self->selectedSlot));
  block->third = third;
  block->unknown_10[0] = 0;
  block->unknown_10[1] = 0;
  block->unknown_10[2] = 0;
  block->texture = texture;
  block->selChanged = selChanged;
  block->mine = self->user == (user & 0xFFu) ? 1u : 0u;
  block->finished = finished;
}

// The two bits of a pinata's colour block at a byte and shift, 0 without the block.
uint32_t ColourBits(model::modelInst_s* model, uint32_t index, uint32_t shift) {
  return model != nullptr ? static_cast<uint32_t>((gl::glModelGetSwitchStates(model)[index] >> shift) & 3u) : 0u;
}

// The count meGetEventCount sums for event `id` over the pinata's memories.
uint32_t EventCount(const requirements::requirementsMemoryUnit_s* events, int32_t id) {
  int32_t count[2] = {id, 0};
  ds::dsListIterateAll(events->memory, +[](void* block, void* data) { requirements::meGetEventCount(static_cast<const requirements::requirementsMemory_s*>(block), static_cast<int32_t*>(data)); }, count);
  return static_cast<uint32_t>(count[1]);
}

}  // namespace

// CompetitionLobby::SetPinataForSlot(slot, random) (the slot record's): online, the slot takes a random tag of its tag
// group (never tag 29; tag 135 for an empty group) and the lobby puts that pinata in it; offline a random pinata is
// asked for when `random` is set.
void CompetitionLobby__SetPinataForSlot(uiCompetitionLobbySlot_s* slot, uint32_t random) {
  if (slot->lobby->live == 0) {
    if (random != 0) {
      XuiCompetitionLobbySlot__SetRandomPinata(slot);
    }
    return;
  }
  const support::supportPinataTagGroup_Unit_s* group = slot->tagGroup;
  int32_t tag = kTagGroupFallback;
  if (group->tagGroup.listSize != 0) {
    do {
      tag = support::supportPinataTagGroupGetRandomTag(group);
    } while (tag == kTagSkipped);
  }
  slot->record.tag = tag;
  uiCompetitionAvatarData_s avatarData;
  XuiCompetitionLobbySlot__MakeRandomAvatarData(slot, &avatarData);
  uiCompetitionLobby_s* lobby = slot->lobby;
  CompetitionLobby__SetPinataForSlotWithoutIndex(lobby, lobby->slots[slot->index], slot->record.tag, nullptr, &avatarData);
}
DETIP_NATIVE(sub_825EE658, CompetitionLobby__SetPinataForSlot);

// The joinable pinatas of the garden found (name proposed: CompetitionLobby_meFindJoinablePinatas)(this, list): every
// pinata of the garden scene with the joinable status flags, into `list`.
uint32_t CompetitionLobby_meFindJoinablePinatas(uiCompetitionLobby_s*, ds::dsList2_s* list) {
  const scene::scenePinataSearchFlags_s flags{0, 0, 0};
  const ml::mlVec origin{0.0f, 0.0f, 0.0f};
  return static_cast<uint32_t>(scene::_scenePinataSearchFindAllInClassWithPinataStatusFlags(app::appSceneGetSceneInState(1), nullptr, &origin, 1, 0, 0, 0, &flags, 0.0f, 1, 1, 1, list));
}
DETIP_NATIVE(sub_825F5AA8, CompetitionLobby_meFindJoinablePinatas);

// Whether a gamer may take a pinata (name proposed: CompetitionLobby_meGamerCanTakePinata)(this, gamer): not without a
// user or a pinata near the cursor; a box that is not hosting may; the host only while the garden has more than one
// joinable pinata beyond the gamer's pad number.
uint32_t CompetitionLobby_meGamerCanTakePinata(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer) {
  if (gamer->user == kNoKey) {
    return 0;
  }
  if (CompetitionLobby___MeGetClosestPinataToCursor(self, gamer) == nullptr) {
    return 0;
  }
  if (live::liveSessionInstIsActive(kSessionGroup) == 0 || CompetitionLobby_meHostIsLocal() == 0) {
    return 1;
  }
  ds::dsList2_s list;
  gl::glMemClear1(&list, 0, sizeof(list));
  CompetitionLobby_meFindJoinablePinatas(self, &list);
  const uint32_t count = list.listSize;
  ds::dsList2Destruct(&list);
  return static_cast<int32_t>(count - gamer->pad) > 1 ? 1u : 0u;
}
DETIP_NATIVE(sub_825F58E0, CompetitionLobby_meGamerCanTakePinata);

// CompetitionLobby::_MeCleanUpSlot(this, gamer): the slot's textures freed; an offline slot of a local user gives back
// its cursor (the lobby's cursor of the pad forgotten, the cursor hidden and marked hidden); the player's label is let
// go; the slot is left empty with no pad. (The original's callers pass a third word it never reads.)
void CompetitionLobby___MeCleanUpSlot(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer) {
  CompetitionLobby___MeFreeSlotTextures(self, gamer);
  if (gamer->state == kCompetitionSlotOffline) {
    const uint32_t user = gamer->user;
    if (live::liveSessionGroupUserIsSet(kSessionCompetition, user) != 0 && live::liveSessionGroupUserIsLocal(kSessionCompetition, user) != 0) {
      // Retail quirk: the lobby's word is cleared by the pad's number even for pad 255 (past the lobby's words);
      // natively only a pad's own cursor is.
      if (gamer->pad < kCompetitionSlots) {
        self->padCursors[gamer->pad] = nullptr;
      }
      XuiElementSetShow(gamer->cursor->element, 0);
      gamer->cursor->hidden = 1;
      gamer->cursor->on = 0;
      gamer->cursor = nullptr;
    }
  }
  support::supportPinataLabel_s* label = gamer->label;
  if (label != nullptr) {
    db::dbTextureReleaseDbTexture(&label->texture);
    render::Release(label->d3dTexture);
    label->d3dTexture = {};
    gl::glMemFree(label);
    gamer->label = nullptr;
  }
  gamer->state = kCompetitionSlotEmpty;
  gamer->value = 0;
  gamer->pad = kNoKey;
}
DETIP_NATIVE(sub_825F5CE0, CompetitionLobby___MeCleanUpSlot);

// Whether an avatar may join (name proposed: CompetitionLobby_meCanJoin)(context, avatar): not when its juice's health
// is below one half; a slot's own pinata only for its own slot.
int32_t CompetitionLobby_meCanJoin(void* context, avatar::avatarInst_s* avatar) {
  const auto* join = static_cast<const CanJoinContext*>(context);
  int32_t slot = -1;
  for (uint32_t i = 0; i < kCompetitionSlots; ++i) {
    if (avatar == join->lobby->slots[i]->pinata.get()) {
      slot = static_cast<int32_t>(i);
      break;
    }
  }
  if (pinatajuice::JuiceOf(avatar)->health < kJoinHealth) {
    return 0;
  }
  if (slot == -1) {
    return 1;
  }
  return static_cast<uint32_t>(slot) == join->gamer->index ? 1 : 0;
}
DETIP_NATIVE(sub_825FA798, CompetitionLobby_meCanJoin);

// CompetitionLobby::_MeGetClosestPinataToCursor(this, gamer): the pinata of the garden scene closest to its first
// cursor that the lobby lets join (meCanJoin with this gamer and lobby as its context). Returns meFindClose's result.
avatar::avatarInst_s* CompetitionLobby___MeGetClosestPinataToCursor(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer) {
  const scene::scenePinataSearchFlags_s flags{kSearchFlagsClose, 0, 0};
  app::appScene_s* scene = app::appSceneGetSceneInState(1);
  cursor::cursorInst_s* cursor = nullptr;
  if (scene != nullptr) {
    cursor = cursor::cursorMainGetFirstCursor(cursor::appSceneGetCursorMain(scene));
  }
  CanJoinContext context{gamer, self};
  const int32_t anyTag = kTagNone;
  const int32_t classification = support::supportPinataTagClassify(kTagNone);
  const uint32_t kind = classification != 46 ? scene::scenePinataClassType(classification) : 0u;
  return scene::meFindClose(scene, nullptr, cursor::cursorInstGetPosition(cursor), kind == 1 ? 1u : 0u, scene::meMatchPinataTag, &anyTag, &flags, 0, 0.0f, nullptr, 1, CompetitionLobby_meCanJoin, &context, nullptr);
}
DETIP_NATIVE(sub_825F5998, CompetitionLobby___MeGetClosestPinataToCursor);

// meScrollyListSelChangedPlayer(a, b, c, d, data, out): the lobby's ScrollyListSelChangedPlayer with the entry's
// lobby, slot, kind and index.
uint32_t meScrollyListSelChangedPlayer(uint32_t, uint32_t, uint32_t, uint32_t, uiCompetitionLobbyListEntry_s* data, uint32_t* out) {
  return CompetitionLobby__ScrollyListSelChangedPlayer(data->lobby, data->slot, data->kind, data->index, out);
}
DETIP_NATIVE(sub_825FA810, meScrollyListSelChangedPlayer);

// CompetitionLobby::ScrollyListSelChangedPinata(a, b, c, d, data, out): the slot's two list texts show the picked
// pinata's name and status and its kind's name; the out flag is cleared.
uint32_t CompetitionLobby__ScrollyListSelChangedPinata(uint32_t, uint32_t, uint32_t, uint32_t, uiCompetitionLobbyListEntry_s* data, uint32_t* out) {
  avatar::avatarInst_s* pinata = data->pinata;
  uiCompetitionLobbySlot_s* slot = data->slot;
  const char16_t* status = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(pinatajuice::JuiceOf(pinata));
  uiTextExpandIconTokens(slot->html[5], status, 0, 1, 2, 1);
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(pinata);
  const stats::statsCommon_s* kind = juice != nullptr && juice->statsUnit != nullptr ? juice->statsUnit->common.get() : nullptr;
  uiTextExpandIconTokens(slot->html[6], pinataobj::pinataobjGetLocNameOfStats(kind), 0, 1, 3, 1);
  *out = 0;
  return 0;
}
DETIP_NATIVE(sub_825FB030, CompetitionLobby__ScrollyListSelChangedPinata);

// CompetitionLobby::ScrollyListFinishedPlayer(reason, a, data): the slot's player list freed and the scrolly list
// closed; a pick sets the slot's type from the picked entry, a quit asks the quit question. Returns 0.
uint32_t CompetitionLobby__ScrollyListFinishedPlayer(uint32_t reason, uint32_t, uiCompetitionLobbyListEntry_s* data) {
  uiCompetitionLobbySlot_s* slot = data->slot;
  const uint32_t index = data->index;
  const uint32_t kind = data->kind;
  const uint32_t user = data->user;
  uiCompetitionLobby_s* lobby = data->lobby;
  FreeSlotList(&slot->playerList);
  CompetitionLobby___MeCloseScrollyList(lobby, slot, user, 0, 0);
  if (reason == kListPicked) {
    CompetitionLobby___MeSetSlotTypeFromScrollyList(lobby, slot, kind, index);
  } else if (reason == kListQuit) {
    ConfirmQuit(lobby, slot);
  }
  return 0;
}
DETIP_NATIVE(sub_825FB0C0, CompetitionLobby__ScrollyListFinishedPlayer);

// CompetitionLobby::ScrollyListFinishedPinata(reason, a, data): the slot's pinata list freed and the scrolly list
// closed; a pick makes the picked pinata the slot's (the local one updated, then set for the slot), a quit asks the
// quit question. Returns 0.
uint32_t CompetitionLobby__ScrollyListFinishedPinata(uint32_t reason, uint32_t, uiCompetitionLobbyListEntry_s* data) {
  uiCompetitionLobbySlot_s* slot = data->slot;
  const uint32_t user = data->user;
  avatar::avatarInst_s* pinata = data->pinata;
  uiCompetitionLobby_s* lobby = data->lobby;
  FreeSlotList(&slot->pinataList);
  CompetitionLobby___MeCloseScrollyList(lobby, slot, user, 1, -1);
  if (reason == kListPicked) {
    CompetitionLobby___MeUpdateLocalPinata(lobby, slot, pinata);
    CompetitionLobby__SetPinataForSlot_825F7530(lobby, slot->index, pinata);
  } else if (reason == kListQuit) {
    ConfirmQuit(lobby, slot);
  }
  return 0;
}
DETIP_NATIVE(sub_825FB180, CompetitionLobby__ScrollyListFinishedPinata);

// The gamer card of a scrolly list player (name proposed: CompetitionLobby_meShowGamerCard)(a, entry): the gamer card
// of the entry's friend shown for the entry's user.
uint32_t CompetitionLobby_meShowGamerCard(uint32_t, uiCompetitionLobbyListEntry_s* entry) {
  return platform::online::ShowGamerCardUI(entry->user, live::liveFriendsListGetXuid(entry->lobby->friends, entry->index));
}
DETIP_NATIVE(sub_825FB248, CompetitionLobby_meShowGamerCard);

// CompetitionLobby::_MeAddNewFriendsToAnyScrollyLists(this): every open player list of a slot gets an entry for each
// of the lobby's friends: the lobby, the slot, the user (the scene's), the friends' icon, kind 4 and the friend's
// index, added to the slot's scrolly list.
void CompetitionLobby___MeAddNewFriendsToAnyScrollyLists(uiCompetitionLobby_s* self) {
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    uiCompetitionLobbySlot_s* gamer = self->slots[slot];
    if (gamer->playerList == nullptr) {
      continue;
    }
    const uint32_t friends = live::liveFriendsListGetCount(self->friends);
    for (uint32_t index = 0; index < friends; ++index) {
      uiCompetitionLobbyListEntry_s* entry = Append(gamer->playerList);
      const uint8_t* icon = uiCompetitionLobbyDataGetImage(self->data, kLobbyImageFriend);
      entry->lobby = self;
      entry->slot = gamer;
      entry->later = 0;
      entry->user = self->scene.scene.user;
      entry->images[2] = nullptr;
      entry->images[1] = asset::assetManOpen_821D1CD0(icon);
      entry->images[0] = nullptr;
      entry->kind = kEntryFriend;
      entry->index = index;
      const void* const images[3] = {entry->images[0], entry->images[1], entry->images[2]};
      XuiClassPinataScrollyList__AddItem(gamer->list, images, 3, u"", entry, -1);
    }
  }
}
DETIP_NATIVE(sub_825F5018, CompetitionLobby___MeAddNewFriendsToAnyScrollyLists);

// CompetitionLobby::_MeCloseScrollyList(this, gamer, user, pinata, selection): the slot's scrolly list closed and the
// slot's own texts and elements shown again (its ready image only for a slot that is not empty), the cursor of the
// selection (or the slot's own cursor for -1) shown, the two list texts hidden; the focus goes back to the slot's
// pinata or player button when the user is this box's, and the slot is reported changed.
void CompetitionLobby___MeCloseScrollyList(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t user, uint32_t pinata, int32_t selection) {
  XuiClass_Scene__Close(&gamer->list->base.scene);
  for (uint32_t text = 0; text < 4; ++text) {
    ShowHtml(gamer->html[text], 1);
  }
  XuiElementSetShow(gamer->pinataPic, 1);
  XuiElementSetShow(gamer->figures[1], 1);
  if (gamer->state != kCompetitionSlotEmpty) {
    XuiElementSetShow(gamer->checkImage, 1);
  }
  for (const uiXuiHandle element : {gamer->figures[2], gamer->itemPic, gamer->figures[0], gamer->typePic}) {
    XuiElementSetShow(element, 1);
  }
  const uiXuiHandle cursor = selection != -1 ? self->cursors[selection].element : self->padCursors[gamer->index]->element;
  XuiElementSetShow(cursor, 1);
  ShowHtml(gamer->html[5], 0);
  ShowHtml(gamer->html[6], 0);
  gamer->list = nullptr;
  const uint8_t mine = self->user;
  if ((user & 0xFFu) == mine) {
    uiXuiElementSetFocus(pinata != 0 ? gamer->playerPinata : gamer->playerItem, mine);
  }
  CompetitionLobby___MeSlotChanged(self, gamer->index, 0);
}
DETIP_NATIVE(sub_825FA528, CompetitionLobby___MeCloseScrollyList);

// CompetitionLobby::ScrollyListSelChangedPlayer(this, gamer, kind, index, out): the player list's selection shown in
// the slot's two list texts: kind 1 "noPlayer" and "emptySlotDescription", kind 3 "aiSlot" and its description, kind 5
// "openSlot" and its description, kind 4 the friend's name and "showGamercard", which sets the out flag; any other
// kind only clears it.
uint32_t CompetitionLobby__ScrollyListSelChangedPlayer(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t kind, uint32_t index, uint32_t* out) {
  const auto texts = [self, gamer](const char* title, const char* description) {
    XuiClass_Scene_Pinata__SetElementLocTextHtml(&self->scene, gamer->html[5], title, 2);
    return XuiClass_Scene_Pinata__SetElementLocTextHtml(&self->scene, gamer->html[6], description, 3);
  };
  *out = 0;
  switch (kind) {
    case kEntryEmpty:
      return texts("noPlayer", "emptySlotDescription");
    case kEntryAi:
      return texts("aiSlot", "aiSlotDescription");
    case kEntryOpen:
      return texts("openSlot", "openSlotDescription");
    case kEntryFriend: {
      char16_t* text = uiTextBuffer();
      gl::glStringUnicodeConvertAnsi2Unicode(text, live::liveFriendsListGetName(self->friends, index), kTextChars);
      uiTextExpandIconTokens(gamer->html[5], text, 0, 1, 2, 1);
      const uint32_t result = XuiClass_Scene_Pinata__SetElementLocTextHtml(&self->scene, gamer->html[6], "showGamercard", 3);
      *out = 1;
      return result;
    }
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825FB408, CompetitionLobby__ScrollyListSelChangedPlayer);

// XuiCompetitionLobbySlot::SetRandomPinata(slot): a random pinata tag from 3 to 168 by the thread's random seed, then
// the first usable one at or below it (wrapping from 2 to 168) that is not tag 29 and is either classified or has no
// "pest" in its shortest name; the slot keeps it and the lobby sets that pinata for the slot with random avatar data.
void XuiCompetitionLobbySlot__SetRandomPinata(uiCompetitionLobbySlot_s* slot) {
  const float unit = ml::RandomUnit();
  int32_t tag = static_cast<int32_t>(unit * kRandomRange + kRandomFirst);
  for (;;) {
    if (support::supportPinataTagIsUsable(tag) != 0 && tag != kTagSkipped) {
      if (support::supportPinataTagClassify(tag) != 0) {
        break;
      }
      if (!tags::IsSour(tag)) {
        break;
      }
    }
    --tag;
    if (tag == 2) {
      tag = 168;
    }
  }
  slot->record.tag = tag;
  uiCompetitionAvatarData_s avatarData;
  XuiCompetitionLobbySlot__MakeRandomAvatarData(slot, &avatarData);
  uiCompetitionLobby_s* lobby = slot->lobby;
  CompetitionLobby__SetPinataForSlotWithoutIndex(lobby, lobby->slots[slot->index], slot->record.tag, nullptr, &avatarData);
}
DETIP_NATIVE(sub_825EE718, XuiCompetitionLobbySlot__SetRandomPinata);

// CompetitionLobby::_MeOpenScrollyList(this, gamer, callbacks, entries, user, selection): the slot's texts and elements
// and the cursor of the selection (the slot's own cursor for -1) hidden and its two list texts shown; a scrolly list
// scene (93) made with the lobby's child scene, the user, the lobby's owner and the callbacks, added under the slot's
// list holder, kept as the slot's list without its ability 82, and navigated to for the user; then each entry added
// to it with its later word on its item.
void CompetitionLobby___MeOpenScrollyList(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, const uiCompetitionListCallbacks_s* callbacks, ds::dsList2_s* entries, uint32_t user, int32_t selection) {
  for (uint32_t text = 0; text < 4; ++text) {
    ShowHtml(gamer->html[text], 0);
  }
  for (const uiXuiHandle element : {gamer->pinataPic, gamer->figures[1], gamer->checkImage, gamer->figures[2], gamer->itemPic, gamer->figures[0], gamer->typePic}) {
    XuiElementSetShow(element, 0);
  }
  const uiXuiHandle cursor = selection != -1 ? self->cursors[selection].element : self->padCursors[gamer->index]->element;
  XuiElementSetShow(cursor, 0);
  ShowHtml(gamer->html[5], 1);
  ShowHtml(gamer->html[6], 1);
  uint32_t created = 0;
  uiXuiSceneCreateInit_s init;
  init.data = const_cast<uiCompetitionListCallbacks_s*>(callbacks);
  init.user = static_cast<uint8_t>(user);
  init.rendersToTexture = 0;
  init.parent = self->scene.scene.childScene;
  init.owner = self->scene.scene.owner;
  const uint32_t scene = XuiSystem_c__CreateScene(self->scene.scene.system, kSceneScrollyList, &created, &init, 0, 0);
  if (static_cast<int32_t>(scene) != -1) {
    CXuiElement__AddChild(&gamer->scrollyList, created);
  }
  const uiXuiHandle object = uiXuiHandleManagerGetObj(self->scene.scene.system->handleManager, scene);
  uiXuiScrollyList_s* list = ScrollyListGetObjectFromHandle(object);
  gamer->list = list;
  XuiClass_Scene_Pinata__ModifyAbility(&list->base, kAbilityList, 0);
  CompetitionLobby___MeSlotChanged(self, gamer->index, 0);
  uiXuiSceneNavigateFirst(self->scene.scene.system->root, gamer->list->base.scene.handle, user);
  const uint32_t count = entries->listSize;
  for (uint32_t index = 0; index < count; ++index) {
    uiCompetitionLobbyListEntry_s* entry = EntryAt(entries, index);
    const void* const images[3] = {entry->images[0], entry->images[1], entry->images[2]};
    XuiClassPinataScrollyList__AddItem(gamer->list, images, 3, u"", entry, -1);
    SetItemWord(gamer->list, index, entry->later);
  }
}
DETIP_NATIVE(sub_825FA2E0, CompetitionLobby___MeOpenScrollyList);

// CompetitionLobby::_MeOpenScrollyListPlayer(this, gamer, user): the player list of a slot opened: an empty entry
// (kind 3, the empty icon) then one entry per friend of a ready friends list (kind 4, the friends' icon), each holding
// the lobby, the slot and the user.
void CompetitionLobby___MeOpenScrollyListPlayer(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t user) {
  live::liveFriendsList_s* friendsList = self->friends;
  const uint32_t friends = friendsList != nullptr && live::liveFriendsListGetState(friendsList) == kFriendsReady ? live::liveFriendsListGetCount(friendsList) : 0u;
  uiCompetitionListCallbacks_s callbacks;
  FillListCallbacks(self, &callbacks, meScrollyListSelChangedPlayer, CompetitionLobby__ScrollyListFinishedPlayer, CompetitionLobby_meShowGamerCard, user);
  auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(uiCompetitionLobbyListEntry_s)), static_cast<int32_t>(friends + 1), 0);
  gamer->playerList = list;
  auto* empty = static_cast<uiCompetitionLobbyListEntry_s*>(ds::dsList2Insert(list));
  empty->lobby = self;
  empty->slot = gamer;
  empty->later = 0;
  empty->user = static_cast<uint8_t>(user);
  empty->images[2] = nullptr;
  empty->images[1] = asset::assetManOpen_821D1CD0(uiCompetitionLobbyDataGetImage(self->data, kLobbyImageAi));
  empty->images[0] = nullptr;
  empty->kind = kEntryAi;
  empty->index = 0xFFFFFFFFu;
  for (uint32_t index = 0; index < friends; ++index) {
    uiCompetitionLobbyListEntry_s* entry = Append(gamer->playerList);
    const uint8_t* icon = uiCompetitionLobbyDataGetImage(self->data, kLobbyImageFriend);
    entry->lobby = self;
    entry->slot = gamer;
    entry->later = 0;
    entry->user = static_cast<uint8_t>(user);
    entry->images[2] = nullptr;
    const void* asset = asset::assetManOpen_821D1CD0(icon);
    entry->index = index;
    entry->images[1] = asset;
    entry->images[0] = nullptr;
    entry->kind = kEntryFriend;
  }
  CompetitionLobby___MeOpenScrollyList(self, gamer, &callbacks, gamer->playerList, user, 0);
}
DETIP_NATIVE(sub_825FA0E0, CompetitionLobby___MeOpenScrollyListPlayer);

// CompetitionLobby::_MeOpenScrollyListPinata(this, gamer, user): the pinata list of a slot opened with every joinable
// pinata of the garden: its picture, and while a live session runs whose own member is connected and ready the
// picture of the slot that has picked it already, the taken marker unless that is this slot, and whether that slot
// comes before this one.
void CompetitionLobby___MeOpenScrollyListPinata(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t user) {
  uiCompetitionListCallbacks_s callbacks;
  FillListCallbacks(self, &callbacks, CompetitionLobby__ScrollyListSelChangedPinata, CompetitionLobby__ScrollyListFinishedPinata, nullptr, user);
  ds::dsList2_s found{};
  CompetitionLobby_meFindJoinablePinatas(self, &found);
  const uint32_t count = found.listSize;
  auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(uiCompetitionLobbyListEntry_s)), static_cast<int32_t>(count), 0);
  auto* const end = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(found.top.get());
  gamer->pinataList = list;
  for (auto* at = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(found.base.get()); at < end; ++at) {
    uiCompetitionLobbyListEntry_s* entry = Append(gamer->pinataList);
    entry->lobby = self;
    entry->slot = gamer;
    entry->user = static_cast<uint8_t>(user);
    entry->pinata = *at;
    uint8_t image[16];
    uiGameGetImageFromTag((*at)->_pinata.tag, image);
    entry->images[1] = asset::assetManOpen_821D1CD0(image);
    uiCompetitionLobbySlot_s* owner = nullptr;
    for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
      if (at->get() == self->slots[slot]->pinata.get()) {
        owner = self->slots[slot];
        break;
      }
    }
    live::liveSessionInst_s* holder = live::liveSessionsGetByKey(kSessionGroup);
    bool shared = false;
    if (holder != nullptr) {
      const int32_t state = live::liveSessionInstGetState(holder);
      if (state == 4 || state == 3) {
        live::liveSessionUser_s* own = live::liveSessionGroupGetUser(live::liveSessionInstGetMembers(holder), static_cast<int8_t>(live::liveSessionInstGetOwnMember(holder)));
        shared = own != nullptr && (*live::liveSessionUserGetFlags(own) & 1u) != 0 && (*live::liveSessionUserGetFlags(own) & 2u) != 0 && owner != nullptr;
      }
    }
    if (shared) {
      entry->images[2] = asset::assetManOpen_821D1CD0(uiCompetitionLobbyDataGetHolder(self->data, owner->index)->image);
      entry->images[0] = owner != gamer ? asset::assetManOpen_821D1CD0(uiCompetitionLobbyDataGetImage(self->data, kLobbyImageHost)) : nullptr;
      entry->later = static_cast<int8_t>(owner->user) < static_cast<int8_t>(gamer->user) ? 1u : 0u;
    } else {
      entry->images[2] = nullptr;
      entry->images[0] = nullptr;
      entry->later = 0;
    }
  }
  // The found list destroyed as the original inlines it: its blocks freed unless kept as a spare, its fields cleared.
  uint8_t* blocks = found.base;
  if (blocks != nullptr && ds::meKeepSpareList(&found) == 0) {
    gl::glMemFree(found.base);
  }
  found.base = nullptr;
  found.top = nullptr;
  found.max = nullptr;
  found.listSize = 0;
  found.blockSize = 0;
  found.allocSize = 0;
  CompetitionLobby___MeOpenScrollyList(self, gamer, &callbacks, gamer->pinataList, user, -1);
}
DETIP_NATIVE(sub_825F9DC8, CompetitionLobby___MeOpenScrollyListPinata);

// CompetitionLobby::_MeSetSlotTypeFromScrollyList(this, gamer, kind, index): the player list's pick applied to the
// slot: kind 1 empties it, kind 5 opens it, kind 3 makes it an ai slot, kind 4 invites the friend `index` (an ai slot
// instead when the friend is already in the session's sync entries or invited into another slot).
void CompetitionLobby___MeSetSlotTypeFromScrollyList(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t kind, uint32_t index) {
  const auto reset = [self, gamer](void (*set)(uiCompetitionLobbySlot_s*)) {
    const uint32_t slot = gamer->index;
    uiCompetitionLobbySlot_s* record = self->slots[slot];
    CompetitionLobby___MeCleanUpSlot(self, record);
    set(record);
    CompetitionLobby___MeSlotChanged(self, slot, 1);
  };
  switch (kind) {
    case kEntryEmpty:
      reset(XuiCompetitionLobbySlot__SetSlotToEmpty);
      return;
    case kEntryOpen:
      reset(XuiCompetitionLobbySlot__SetSlotToOpen);
      return;
    case kEntryAi:
      CompetitionLobby__SetSlotToAi(self, gamer->index);
      return;
    case kEntryFriend: {
      const uint64_t friendXuid = live::liveFriendsListGetXuid(self->friends, index);
      bool invited = false;
      for (uint32_t slot = 0; slot < kCompetitionSlots && !invited; ++slot) {
        const uiCompetitionLobbySlot_s* other = self->slots[slot];
        invited = other != nullptr && other->state == kCompetitionSlotSendingInvite && other->xuid == friendXuid;
      }
      if (live::liveSessionObjSyncFindEntry(&friendXuid) != nullptr || invited) {
        CompetitionLobby__SetSlotToAi(self, gamer->index);
        return;
      }
      CompetitionLobby__SetSlotToSendingInvite(self, gamer->index, friendXuid, live::liveFriendsListGetName(self->friends, index));
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_825FB570, CompetitionLobby___MeSetSlotTypeFromScrollyList);

// CompetitionLobby::_MeUpdateLocalPinata(this, gamer, pinata): the slot picks `pinata`. While this box hosts a running
// session, another slot that had the same pinata gets the one nearest its cursor instead; and in every slot's open
// pinata list the entry of the new pinata is marked taken (with this slot's picture, and whether this slot comes
// before that one, moving the selection on when it sits there), while the entry of the slot's old pinata is freed.
void CompetitionLobby___MeUpdateLocalPinata(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, avatar::avatarInst_s* pinata) {
  avatar::avatarInst_s* old = gamer->pinata;
  gamer->pinata = pinata;
  if (live::liveSessionInstIsActive(kSessionGroup) == 0 || CompetitionLobby_meHostIsLocal() == 0) {
    return;
  }
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    uiCompetitionLobbySlot_s* other = self->slots[slot];
    if (other != gamer && other->pinata != nullptr && other->pinata.get() == pinata) {
      other->pinata = nullptr;
      avatar::avatarInst_s* nearest = CompetitionLobby___MeGetClosestPinataToCursor(self, other);
      CompetitionLobby__SetPinataForSlot_825F7530(self, slot, nearest);
      CompetitionLobby___MeUpdateLocalPinata(self, other, nearest);
      CompetitionLobby___MeSlotChanged(self, slot, 0);
    }
    if (other->pinataList == nullptr) {
      continue;
    }
    const uint32_t count = other->pinataList->listSize;
    for (uint32_t index = 0; index < count; ++index) {
      uiCompetitionLobbyListEntry_s* entry = EntryAt(other->pinataList, index);
      if (entry->pinata.get() == pinata) {
        entry->images[2] = asset::assetManOpen_821D1CD0(uiCompetitionLobbyDataGetHolder(self->data, gamer->index)->image);
        entry->images[0] = asset::assetManOpen_821D1CD0(uiCompetitionLobbyDataGetImage(self->data, kLobbyImageHost));
        const uint32_t later = static_cast<int8_t>(other->user) > static_cast<int8_t>(gamer->user) ? 1u : 0u;
        entry->later = later;
        SetItemWord(other->list, index, later);
        RefreshPinataItem(other->list, index, entry);
        uiXuiScrollyList_s* list = other->list;
        if (list->selection == index && entry->later != 0 && list->state == 0) {
          XuiClassPinataScrollyList___MeNavigateForward(list, 0, 1);
        }
      } else if (entry->pinata.get() == old) {
        entry->images[2] = nullptr;
        entry->images[0] = nullptr;
        entry->later = 0;
        SetItemWord(other->list, index, 0);
        RefreshPinataItem(other->list, index, entry);
      }
    }
  }
}
DETIP_NATIVE(sub_825F72A0, CompetitionLobby___MeUpdateLocalPinata);

// CompetitionLobby::SetPinataForSlotWithoutIndex(this, gamer, tag, name, avatarData): the slot shows pinata `tag`
// (nothing for tag 1): its picture and kind name, and its own name; a name from another box's slot goes through the
// live string verify first (shown blank meanwhile). The slot keeps the tag, its index and the 200 bytes of avatar data
// (cleared without any), and a slot of this box sends its avatar data to every member.
void CompetitionLobby__SetPinataForSlotWithoutIndex(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, int32_t tag, const char16_t* name, const uiCompetitionAvatarData_s* avatarData) {
  if (tag == kTagNone) {
    return;
  }
  Ptr<const void>* holder = &gamer->pinataPicTexture;
  gamer->record.tag = tag;
  if (*holder != nullptr) {
    assetManCloseData(*holder);
    *holder = nullptr;
  }
  uint8_t image[16];
  uiGameGetImageFromTag(tag, image);
  CompetitionLobby___MeSetTextureFromAid(self, &gamer->pinataPic, holder, image);
  const char16_t* kindName = pinataobj::pinataobjGetLocName(tag);
  uiTextExpandIconTokens(gamer->html[3], kindName, 0, 1, 3, 1);
  const auto isThisBoxsSlot = [self, gamer] { return gamer->pad == self->user || (gamer->user != kNoKey && CompetitionLobby___MeIsMySlot(gamer) != 0); };
  if (name != nullptr && libcmt::lstrlenW(name) > 0) {
    if (!isThisBoxsSlot()) {
      live::liveSupportStringVerify_s* verify = &gamer->verify;
      live::liveSupportStringVerifyReleaseData(verify);
      live::liveSupportStringVerifyAddString(verify, name);
      const uint32_t flags = gamer->verify.flags | 10u;
      gamer->verify.flags = flags;
      if (live::liveNetGetStringVerifyMode() == 2) {
        live::meExecuteStringVerify(verify);
      } else {
        verify->flags = flags | 4u;
      }
      uiTextExpandIconTokens(gamer->html[2], u"", 0, 1, 2, 1);
      gamer->record.name[0] = 0;
    } else {
      uiTextExpandIconTokens(gamer->html[2], name, 0, 1, 2, 1);
      libcmt::wcsncpy_s(gamer->record.name, kCompetitionNameChars, name, kCompetitionNameChars - 1);
    }
    gamer->record.hasName = 1;
  } else {
    uiTextExpandIconTokens(gamer->html[2], kindName, 0, 1, 2, 1);
    gamer->record.hasName = 0;
  }
  const uint32_t index = gamer->index;
  gamer->record.tag = tag;
  gamer->record.avatarIndex = index;
  if (avatarData == nullptr) {
    gl::glMemClear1(&gamer->record.avatarData, 0, sizeof(gamer->record.avatarData));
  } else {
    gamer->record.avatarData = *avatarData;
  }
  if (gamer->pad != self->user) {
    if (gamer->user == kNoKey) {
      return;
    }
    if (CompetitionLobby___MeIsMySlot(gamer) == 0) {
      return;
    }
  }
  CompetitionLobby___MeSyncAvatarData(self, gamer, kAllMembers);
}
DETIP_NATIVE(sub_825F7998, CompetitionLobby__SetPinataForSlotWithoutIndex);

// CompetitionLobby::SetPinataForSlot(this, slot, pinata): the slot takes a pinata of the garden. Its avatar data is
// taken from the pinata: its value, its worn accessories (one per kind, at most six), colours and variant, scale, its
// answer to message 497, its tricks learnt, two event counts, its distance travelled and time in the garden in
// milliseconds, its happiness, its stats' flags, whether it flies and swims fast, and the dragon's parts or the
// dinosaur's colours. Then the slot shows the pinata with its name.
void CompetitionLobby__SetPinataForSlot_825F7530(uiCompetitionLobby_s* self, uint32_t slot, avatar::avatarInst_s* pinata) {
  entity::entityBodyPinataAnimalInst_s* body = entity::EntityAnimalBodyOf(actor::ActorOf(pinata)->body);
  uiCompetitionAvatarData_s data;
  gl::glMemClear1(&data, 0, sizeof(data));
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(pinata);
  stats::statsManagerUnit_s* statsUnit = juice->statsUnit;
  const requirements::requirementsMemoryUnit_s* events = juice->memoryRequirements;
  const stats::statsCommon_s* stats = statsUnit != nullptr ? statsUnit->common.get() : nullptr;
  data.value = pinatajuice::pinatajuiceGetValue(juice);
  for (uint32_t i = 0; i < kCompetitionAccessorySlots; ++i) {
    data.accessories[i] = 0;
    data.accessoryColours[i] = 0;
  }
  // Retail quirk: the accessories are counted, but the count is left at 0.
  const ds::dsList_s* worn = reinterpret_cast<const pinataactor::pinataactorInst_s*>(juice)->accessoryWorkspace.list;
  uint32_t count = 0;
  constexpr int32_t kAccessoryKinds = 13;
  for (int32_t kind = 0; kind < kAccessoryKinds; ++kind) {
    if (worn == nullptr) {
      continue;
    }
    const uint8_t* end = worn->top;
    for (const uint8_t* block = worn->base; block < end; block += worn->blockSize) {
      const auto* accessory = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(block);
      if (kind != accessory->accessoryPos) {
        continue;
      }
      const int32_t tag = accessory->tag;
      if (tag != 1 && static_cast<int32_t>(count) < static_cast<int32_t>(kCompetitionAccessorySlots)) {
        data.accessories[count] = tag;
        data.accessoryColours[count] = static_cast<uint32_t>(accessory->colour);
        ++count;
      }
      break;
    }
  }
  model::modelInst_s* colours = pinata->_model.draw;
  data.colourA = ColourBits(colours, 2, 4);
  data.colourB = ColourBits(colours, 5, 0);
  data.colourC = ColourBits(colours, 5, 2);
  data.variant = modding::variants::EntryNumberOf(pinata, body->variantColour);  // native only: a mod's variant too
  data.scale[0] = pinata->scale.x;
  data.scale[1] = pinata->scale.y;
  data.scale[2] = pinata->scale.z;
  data.scale[3] = pinata->_model.scale.z;
  ReplyMsg msg;
  obj::objMsgInit(&msg.head, kMsgAvatarReply);
  msg.reply = 1;
  pinata->objectInstance.func->message(&pinata->objectInstance, &msg.head);
  data.reply497 = msg.reply;
  data.homeFlags = (body->_tricks.secondaryTrickLearnt == 1 ? 1u : 0u) + (body->_tricks.primaryTrickLearnt == 1 ? 1u : 0u);
  data.eventCount4 = EventCount(events, 4);
  app::appScene_s* scene = pinata->scene;
  const float age = body->pinataBody.pinataBody.distanceTravelled * kMilliseconds;
  data.ageMs = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(static_cast<double>(age)));
  const float time = garden::gardenMainGetPlayedSeconds(app::appSceneGetGarden(scene)) - juice->creationPlayedTime;
  data.timeMs = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(static_cast<double>(time * kMilliseconds)));
  data.happiness = static_cast<uint32_t>(entity::entityBodyPinataHappyMeterGetValue(&body->pinataBody));
  data.eventCount23 = EventCount(events, 23);
  const int32_t tag = pinata->_pinata.tag;
  data.statsWord = stats::statsAnimalGetWord668(stats) & 0xFFFFu;
  data.statsFlag2300 = stats::statsAnimalGetKeepsVisitors(stats) != 0 ? 1u : 0u;
  data.canFly = (juice->runtime.hasFlagsTo >> 1) & 1u;
  data.canSwimFast = (juice->runtime.hasFlagsTo >> 9) & 1u;
  data.statsFlag2296 = stats::statsAnimalGetAbilityFlag(stats, 0) != 0 ? 1u : 0u;
  data.statsFlag2304 = stats::statsAnimalGetAbilityFlag(stats, 1) != 0 ? 1u : 0u;
  data.statsFlag2308 = stats::statsAnimalGetAbilityFlag(stats, 2) != 0 ? 1u : 0u;
  data.statsFlag2312 = stats::statsAnimalGetAbilityFlag(stats, 3) != 0 ? 1u : 0u;
  if (tag == kTagDragon) {
    for (uint32_t part = 0; part < kCompetitionDragonParts; ++part) {
      uint32_t bits = 0;
      if (colours != nullptr) {
        const uint32_t position = (static_cast<uint32_t>(kDragonPartBits[part]) << 1) & 0x1FEu;
        bits = (gl::glModelGetSwitchStates(colours)[position / 8] >> (position % 8)) & 3u;
      }
      data.dragonParts[part] = bits;
    }
    data.colourIndex = entity::entityBodyPinataAnimalDragonGetTextureIndex(pinata);
  } else if (tag == kTagDinosaur) {
    data.dinosaurColours[0] = ColourBits(colours, 2, 4);
    data.dinosaurColours[1] = ColourBits(colours, 2, 6);
    data.dinosaurColours[2] = ColourBits(colours, 3, 0);
    data.colourIndex = support::supportPinataAnimalDinosaurGetColourIndex(pinata);
  }
  const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(juice);
  CompetitionLobby__SetPinataForSlotWithoutIndex(self, self->slots[slot], tag, name, &data);
}
DETIP_NATIVE(sub_825F7530, CompetitionLobby__SetPinataForSlot_825F7530);

}  // namespace detip::native::ui
