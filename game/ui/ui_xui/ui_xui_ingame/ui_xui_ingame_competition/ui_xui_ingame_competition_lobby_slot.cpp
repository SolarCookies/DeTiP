// ui_xui_ingame_competition_lobby_slot, native: XuiCompetitionLobbySlot, one player's slot in the competition lobby:
// its figures, its label image (the label made from the player's tag), its html texts, the textures it opened, its two
// lists of entries and its verified strings. Also the XuiElementSetShow copies three stage 1 files inline. The slot's
// states are set by the SetSlotTo* functions, each ending in the ready check every one of them inlines; its avatar data
// is made at random for its tag and put on a racing avatar.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/modding/variants/variant_standins.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_pending.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kTextChars = 2048;
constexpr uint32_t kSessionCompetition = 1;
constexpr uint32_t kNoKey = 0xFF;
constexpr int32_t kTagNone = 1;
constexpr int32_t kNoAccessory = 1904;

// The tags with their own looks.
constexpr int32_t kTagDinosaur = 29;
constexpr int32_t kTagDragon = 32;
constexpr int32_t kTagVariantBlend = 69;

// The slot's html texts by their use.
constexpr uint32_t kHtmlName = 0;
constexpr uint32_t kHtmlDescription = 1;
constexpr uint32_t kHtmlPinataName = 2;
constexpr uint32_t kHtmlSpeciesName = 3;
constexpr uint32_t kHtmlConfirm = 4;
constexpr uint32_t kHtmlListName = 5;
constexpr uint32_t kHtmlListDescription = 6;

// The bit positions of the dragon's nine parts in its model's switch states (0x820D5F74, 8 bytes apart; constant
// data), the rank of each dragon colour (0x820D5FB8), the dragon's texture of each colour (0x82BA65C4) and the colour
// of each dinosaur colour (0x820D6008, 16 bytes apart).
constexpr uint8_t kDragonPartBits[kCompetitionDragonParts] = {10, 11, 12, 13, 14, 15, 16, 17, 18};
constexpr uint32_t kDragonRanks[] = {4, 4, 1, 1, 1, 0};
constexpr const char* kDragonTextures[] = {
    "aid_texture_pinata_actor_animal_dragon_dirt",  "aid_texture_pinata_actor_animal_dragon_gold",  "aid_texture_pinata_actor_animal_dragon_grass",
    "aid_texture_pinata_actor_animal_dragon_grass", "aid_texture_pinata_actor_animal_dragon_grass", "aid_texture_pinata_actor_animal_dragon_water",
};
constexpr uint32_t kDinosaurColours[] = {1, 2, 3, 4};

// The accessory kind (an accessory's stats position) of each of the six accessory slots (0x82151654).
constexpr int32_t kAccessoryKinds[kCompetitionAccessorySlots] = {0, 1, 11, 6, 3, 10};
constexpr int32_t kFirstAccessory = 1904;
constexpr int32_t kAccessoryEnd = 2148;

// The slot's label freed: its database texture and its renderer texture let go.
void FreeLabel(uiCompetitionLobbySlot_s* slot) {
  support::supportPinataLabel_s* label = slot->label;
  if (label == nullptr) {
    return;
  }
  db::dbTextureReleaseDbTexture(&label->texture);
  render::Release(label->d3dTexture);
  label->d3dTexture = {};
  gl::glMemFree(label);
  slot->label = nullptr;
}

// A new html text over the element `id` of `parent`, in the slot's text `index`. Returns the element.
uiXuiHandle NewHtmlText(uiCompetitionLobbySlot_s* slot, uiXuiHandle parent, const char16_t* id, uint32_t index) {
  uiXuiHandle child = 0;
  uiXuiElementGetChildById(parent, id, &child);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  slot->html[index] = html;
  uiXuiHtmlTextSetControl(html, child);
  return child;
}

// The lobby's slot record of the slot's index.
uiCompetitionLobbySlot_s* LobbySlotOf(const uiCompetitionLobbySlot_s* slot) {
  return slot->lobby->slots[slot->index];
}

// The ready check of the slot at the slot's index of its lobby, inlined at the end of every SetSlotTo*: its check
// image shown with the tick or the cross. When that changes the lobby's all ready flag is worked out again over its
// four slots; once all are ready the countdown starts (with more than one session member playing) and online the
// shared numbers, competitor data, tweak number and every slot's avatar data are sent, while a slot no longer ready
// stops the wheel.
void SetReady(uiCompetitionLobbySlot_s* self, int32_t ready) {
  uiCompetitionLobby_s* lobby = self->lobby;
  uiCompetitionLobbySlot_s* slot = LobbySlotOf(self);
  XuiElementSetShow(slot->checkImage, 1);
  if (slot->ready == ready) {
    return;
  }
  slot->ready = ready;
  uiXuiSystemImageElementSetTexture(slot->checkImage, ready != 0 ? slot->tickIcon.get() : slot->crossIcon.get());
  int32_t allReady = 1;
  for (uint32_t i = 0; i < kCompetitionSlots; ++i) {
    if (lobby->slots[i]->ready != 1) {
      allReady = 0;
    }
  }
  if (lobby->allReady == allReady) {
    return;
  }
  lobby->allReady = allReady;
  if (allReady == 0) {
    CompetitionLobby_meSpinWheel(lobby->wheel, 0.0f);
    return;
  }
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
  live::liveSessionGroup_s* members = session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr;
  const float countdown = live::liveSessionGroupGetPlaying(members) > 1 ? uiCompetitionLobbyDataGetWheelSeconds(lobby->data) : 0.0f;
  const int32_t live = lobby->live;
  lobby->countdown = countdown;
  if (live == 0) {
    return;
  }
  CompetitionLobby_meSendSharedNumbers();
  CompetitionLobby__SendCompetitorData(lobby);
  const uint8_t user = lobby->user;
  uint32_t mine = 0;
  while (user != lobby->slots[mine]->pad) {
    if (++mine >= kCompetitionSlots) {
      return;
    }
  }
  if (lobby->slots[mine] == nullptr || lobby->live == 0) {
    return;
  }
  CompetitionLobby___MeSyncTweakNumber(lobby, 0xFFFFFFFFu);
  for (uint32_t i = 0; i < kCompetitionSlots; ++i) {
    CompetitionLobby___MeSyncAvatarData(lobby, lobby->slots[i], 0xFFFFFFFFu);
  }
}

// The lobby's speaker picture of the slot's index hidden.
void HideSpeaker(uiCompetitionLobbySlot_s* self) {
  XuiElementSetShow(LobbySlotOf(self)->speakerPic, 0);
}

// An html text's element emptied, when it has one.
void ClearHtml(const uiXuiHtmlText_s* html) {
  const uiXuiHandle element = html->element;
  if (element != 0) {
    XuiHTMLText__ClearXuiElementText(element, u"");
  }
}

// A loc text of the lobby's set on one of the slot's html texts.
void SetLocText(uiCompetitionLobbySlot_s* self, uint32_t html, const char* key, uint32_t style) {
  XuiClass_Scene_Pinata__SetElementLocTextHtml(&self->lobby->scene, self->html[html], key, style);
}

// A text set on one of the slot's html texts with its icon tokens expanded.
void SetIconText(uiCompetitionLobbySlot_s* self, uint32_t html, const char16_t* text, uint32_t style) {
  uiTextExpandIconTokens(self->html[html], text, 0, 1, style, 1);
}

// A picture of the slot set from one of the lobby's pictures.
void SetPicture(uiCompetitionLobbySlot_s* self, const uiXuiHandle* image, Ptr<const void>* texture, uiCompetitionLobbyImage_e picture) {
  uiCompetitionLobby_s* lobby = self->lobby;
  CompetitionLobby___MeSetTextureFromAid(lobby, image, texture, uiCompetitionLobbyDataGetImage(lobby->data, picture));
}

// The gamertag of the competition session member the slot's user key names, set on the name text.
void SetMemberName(uiCompetitionLobbySlot_s* self) {
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
  live::liveSessionGroup_s* members = session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr;
  const int32_t member = static_cast<int8_t>(self->user);
  SetIconText(self, kHtmlName, live::liveSessionUserGetName(live::liveSessionGroupGetUser(members, member)), 4);
}

// The player's own label of the garden on the slot.
void SetGardenLabel(uiCompetitionLobbySlot_s* self) {
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  XuiCompetitionLobbySlot__SetLabel(self, &garden::gardenMainGetLabelWorkspace(garden)->own.rawData);
}

// fctiwz of a float.
int32_t Truncate(float value) {
  return ml::fpu::ConvertToInt32TowardZero(static_cast<double>(value));
}

// A random int from a range of the random avatar config (low, high): low to high inclusive.
int32_t RandomInRange(const int32_t (&range)[2]) {
  const float unit = ml::RandomUnit();
  const int32_t low = range[0];
  const int32_t span = static_cast<int32_t>(static_cast<uint32_t>(range[1]) + 1u - static_cast<uint32_t>(low));
  return Truncate(static_cast<float>(span) * unit + static_cast<float>(low));
}

// A stats unit's stats, null for none.
const stats::statsCommon_s* UnitStats(const stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

// A stats unit let go: its use count lowered. Retail quirk: done through a null unit too (a store at address 8);
// natively a missing unit is left alone.
void ReleaseStats(stats::statsManagerUnit_s* unit) {
  if (unit != nullptr) {
    --unit->refCount;
  }
}

// A colour field of the model's switch states: the byte keeps the bits of `keep`, and the value is or'ed in at
// `shift` (only its low byte is stored).
void SetModelBits(model::modelInst_s* model, uint32_t index, uint32_t keep, uint32_t value, uint32_t shift) {
  uint8_t* states = gl::glModelGetSwitchStates(model);
  states[index] = static_cast<uint8_t>((states[index] & keep) | ((value & 0xFFu) << shift));
}

}  // namespace

// XuiElementSetShow(handle, show), the pinata scene's copy: an XM_SET_SHOWSTATE message sent.
void XuiElementSetShow(uiXuiHandle element, uint32_t show) {
  uiXuiMessage_s msg;
  uint32_t data = 0;
  XuiMessageSetShowstate(&msg, &data, show);
  uiXuiSendMessage(element, &msg);
}
DETIP_NATIVE(sub_825C4018, XuiElementSetShow);

// XuiElementSetShow(handle) shown, the journal's copy. Returns XuiSendMessage's answer.
int32_t XuiElementSetShowShown(uiXuiHandle element) {
  uiXuiMessage_s msg;
  uint32_t data = 0;
  XuiMessageSetShowstateShown(&msg, &data);
  return uiXuiSendMessage(element, &msg);
}
DETIP_NATIVE(sub_8260CAC8, XuiElementSetShowShown);

// XuiElementSetShow(handle) hidden, the photos' copy. Returns XuiSendMessage's answer.
int32_t XuiElementSetShowHidden(uiXuiHandle element) {
  uiXuiMessage_s msg;
  uint32_t data = 0;
  XuiMessageSetShowstateHidden(&msg, &data);
  return uiXuiSendMessage(element, &msg);
}
DETIP_NATIVE(sub_8262EB10, XuiElementSetShowHidden);

// XuiCompetitionLobbySlot::SetTexture(this, holder): the slot's background picture swapped for the holder's (its
// texture path into the slot's background figure), and the holder's stroke width and colour (RGBA turned to ARGB) on
// the four figures.
void XuiCompetitionLobbySlot__SetTexture(uiCompetitionLobbySlot_s* self, const uiCompetitionHolder_s* holder) {
  if (self->backgroundTexture != nullptr) {
    asset::assetManCloseData(self->backgroundTexture);
    self->backgroundTexture = nullptr;
  }
  const void* unit = asset::assetManOpen_821D1CD0(holder->image);
  self->backgroundTexture = unit;
  char16_t* text = uiTextBuffer();
  if (unit != nullptr) {
    uiXuiTextureUrlWrite(text, kTextChars, unit);
  } else {
    text[0] = 0;
  }
  void* figure = ElementObjectOfClass(self->figures[3], uiXuiFigureClass());
  if (figure != nullptr) {
    uiXuiFigureSetPath(figure, text);
  }
  const uint32_t rgba = holder->rgba;
  const uint32_t argb = (rgba >> 8) | (rgba << 24);
  // The original sets the colour register once: XuiFigureSetStroke leaves it alone, so every figure gets it.
  for (const uint32_t figureIndex : {3u, 2u, 1u, 0u}) {
    uiXuiFigureSetStroke(self->figures[figureIndex], holder->strokeWidth, argb);
  }
}
DETIP_NATIVE(sub_825EE130, XuiCompetitionLobbySlot__SetTexture);

// XuiCompetitionLobbySlot label (name proposed)(this, rawData): the old label freed; a player's label made and ticked
// once for the garden, shown on the label image (the player's own label when none could be made). Retail quirk: the
// tick test reads a label that could not be made; natively a missing label is not ticked.
void XuiCompetitionLobbySlot__SetLabel(uiCompetitionLobbySlot_s* self, const support::supportPinataLabelRawData_s* rawData) {
  FreeLabel(self);
  if (rawData == nullptr) {
    return;
  }
  support::supportPinataLabelWorkspace_s* labels = garden::gardenMainGetLabelWorkspace(garden::gardenMainGetGarden());
  support::supportPinataLabel_s* label = support::supportPinataLabelCreate(rawData);
  self->label = label;
  if (label != nullptr && label->dirty != 0) {
    support::supportPinataLabelTick(label, labels);
  }
  support::supportPinataLabel_s* made = self->label;
  if (made != nullptr) {
    uiXuiSystemImageElementSetTexture(self->itemPic, &made->texture);
    return;
  }
  support::supportPinataLabel_s* own = support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu);
  uiXuiSystemImageElementSetTexture(self->itemPic, &own->texture);
}
DETIP_NATIVE(sub_825EE830, XuiCompetitionLobbySlot__SetLabel);

// The slot's label (+492), null for none: what the competition hud shows on its gamer tag. Read inline by the original.
support::supportPinataLabel_s* CompetitionLobbySlotGetGamerTagData(const uiCompetitionLobbySlot_s* slot) {
  return slot->label;
}

// The lobby's slot `index` (of its four, +508), its local user (+488) and the slot fields the race, the show, the credits, the hud and the
// competition support read inline on the guest.
uiCompetitionLobbySlot_s* CompetitionLobbyGetSlot(uiCompetitionLobby_s* lobby, uint32_t index) {
  return lobby->slots[index];
}

uint8_t CompetitionLobbyGetLocalUser(const uiCompetitionLobby_s* lobby) {
  return lobby->user;
}

int8_t CompetitionLobbySlotGetPlayer(const uiCompetitionLobbySlot_s* slot) {
  return static_cast<int8_t>(slot->user);
}

uint8_t CompetitionLobbySlotGetUser(const uiCompetitionLobbySlot_s* slot) {
  return slot->pad;
}

avatar::avatarInst_s* CompetitionLobbySlotGetAvatar(const uiCompetitionLobbySlot_s* slot) {
  return slot->pinata;
}

const void* CompetitionLobbySlotGetTexture(const uiCompetitionLobbySlot_s* slot) {
  return slot->itemPicTexture;
}

const void* CompetitionLobbySlotGetLabelTexture(const uiCompetitionLobbySlot_s* slot) {
  support::supportPinataLabel_s* const label = slot->label;
  return label != nullptr ? &label->texture : nullptr;
}

const char16_t* CompetitionLobbySlotGetPlayerName(const uiCompetitionLobbySlot_s* slot) {
  return slot->html[kHtmlName]->source;
}

const uint32_t* CompetitionLobbySlotGetRecord(const uiCompetitionLobbySlot_s* slot) {
  return reinterpret_cast<const uint32_t*>(&slot->record.tag);
}

int32_t CompetitionLobbySlotGetTag(const uiCompetitionLobbySlot_s* slot) {
  return slot->record.tag;
}

uint32_t CompetitionLobbySlotGetValue(const uiCompetitionLobbySlot_s* slot) {
  return slot->value;
}

uint64_t CompetitionLobbySlotGetXuid(const uiCompetitionLobbySlot_s* slot) {
  return slot->xuid;
}

// XuiCompetitionLobbySlot::_MeSetupHtmlText(this, parent): the slot's seven html texts made over its elements; the
// confirm text hidden with its loc text set, the two list texts hidden and emptied.
void XuiCompetitionLobbySlot___MeSetupHtmlText(uiCompetitionLobbySlot_s* self, uiXuiHandle parent) {
  NewHtmlText(self, parent, u"playerName", kHtmlName);
  NewHtmlText(self, parent, u"playerMotto", kHtmlDescription);
  NewHtmlText(self, parent, u"pinataName", kHtmlPinataName);
  NewHtmlText(self, parent, u"speciesName", kHtmlSpeciesName);
  const uiXuiHandle confirm = NewHtmlText(self, parent, u"confirmQuit", kHtmlConfirm);
  XuiElementSetShow_825F0F90(confirm, 0);
  XuiClass_Scene_Pinata__SetElementLocTextHtml(&self->lobby->scene, self->html[kHtmlConfirm], "confirmQuit", 4);
  const uiXuiHandle listName = NewHtmlText(self, parent, u"scrollyListName", kHtmlListName);
  XuiElementSetShow_825F0F90(listName, 0);
  XuiHtmlSetText(listName);
  const uiXuiHandle listDescription = NewHtmlText(self, parent, u"scrollyListDescription", kHtmlListDescription);
  XuiElementSetShow_825F0F90(listDescription, 0);
  XuiHtmlSetText(listDescription);
}
DETIP_NATIVE(sub_825EE8E8, XuiCompetitionLobbySlot___MeSetupHtmlText);

// XuiCompetitionLobbySlot::~XuiCompetitionLobbySlot(this): the html texts, both lists (their textures first), the tag
// group's use, the label, the four textures and the verified strings let go.
void XuiCompetitionLobbySlot__Destruct(uiCompetitionLobbySlot_s* self) {
  XuiCompetitionLobbySlot___MeCleanupHtmlText(self);
  for (Ptr<ds::dsList2_s>* field : {&self->pinataList, &self->playerList}) {
    if (*field == nullptr) {
      continue;
    }
    XuiCompetitionLobbySlot__ReleaseListTextures(*field);
    ds::dsList2_s* list = *field;
    ds::dsList2Destruct(list);
    gl::glMemFree(list);
    *field = nullptr;
  }
  support::supportPinataTagGroup_Unit_s* group = self->tagGroup;
  if (group != nullptr) {
    --group->referenceCount;
    self->tagGroup = nullptr;
  }
  FreeLabel(self);
  for (Ptr<const void>* texture : {&self->backgroundTexture, &self->tickIcon, &self->crossIcon, &self->inCompetitionIcon}) {
    asset::assetManCloseData(*texture);
    *texture = nullptr;
  }
  live::liveSupportStringVerifyReleaseData(&self->verify);
  ds::dsList2Destruct(&self->verify.strings);
}
DETIP_NATIVE(sub_825EEB18, XuiCompetitionLobbySlot__Destruct);

// XuiCompetitionLobbySlot::_MeCleanupHtmlText(this): the seven html texts' caches cleared and the texts destroyed.
void XuiCompetitionLobbySlot___MeCleanupHtmlText(uiCompetitionLobbySlot_s* self) {
  for (Ptr<uiXuiHtmlText_s>& html : self->html) {
    XuiHTMLText___MeClearTextureCache(html);
    if (html != nullptr) {
      uiXuiHtmlTextDestroy(html);
    }
    html = nullptr;
  }
}
DETIP_NATIVE(sub_825EEC30, XuiCompetitionLobbySlot___MeCleanupHtmlText);

// XuiCompetitionLobbySlot::ReleaseListTextures(list): every entry's three images (the owner's picture, the picture,
// the taken marker) closed.
void XuiCompetitionLobbySlot__ReleaseListTextures(ds::dsList2_s* list) {
  const uint32_t count = list->listSize;
  for (uint32_t i = 0; i < count; ++i) {
    auto* entry = reinterpret_cast<uiCompetitionLobbyListEntry_s*>(list->base.get() + list->blockSize * i);
    for (const uint32_t image : {2u, 1u, 0u}) {
      if (entry->images[image] != nullptr) {
        asset::assetManCloseData(entry->images[image]);
        entry->images[image] = nullptr;
      }
    }
  }
}
DETIP_NATIVE(sub_825EF638, XuiCompetitionLobbySlot__ReleaseListTextures);

// XuiCompetitionLobbySlot::XuiCompetitionLobbySlot(this, lobby, index): the slot's fields cleared (state 10, tag 1),
// its controls found in the lobby scene by the slot's number ("playerSlot%u" and the rest) and in its visual, its
// background set from the lobby's holder for the slot, the html texts set up, the tick, cross and in competition
// icons opened and the verified strings list made. Returns the slot.
uiCompetitionLobbySlot_s* XuiCompetitionLobbySlot__XuiCompetitionLobbySlot(uiCompetitionLobbySlot_s* self, uiCompetitionLobby_s* lobby, uint32_t index) {
  const uint32_t number = index + 1;
  for (uiXuiHandle* handle : {&self->control, &self->speakerPic, &self->itemPic, &self->typePic, &self->pinataPic, &self->checkImage, &self->figures[0], &self->figures[1], &self->figures[2], &self->figures[3], &self->playerItem, &self->playerPinata, &self->playerCheck, &self->scrollyList, &self->numPlayersText}) {
    *handle = 0;
  }
  self->index = index;
  self->lobby = lobby;
  self->itemPicTexture = nullptr;
  self->typePicTexture = nullptr;
  self->pinataPicTexture = nullptr;
  self->record.tag = kTagNone;
  self->record.judge = kTagNone;
  self->ready = 0;
  self->quitAsked = 0;
  self->bootAsked = 0;
  self->list = nullptr;
  self->pinataList = nullptr;
  self->playerList = nullptr;
  self->xuid = 0;
  self->pinata = nullptr;
  self->pad = kNoKey;
  self->cursor = nullptr;
  self->state = kCompetitionSlotNew;
  self->user = kNoKey;
  self->value = 0;
  self->memberLeft = 0;
  self->label = nullptr;
  self->record.name[0] = 0;
  self->inviteSlot = 0;
  char16_t* text = uiTextBuffer();
  const auto lobbyChild = [lobby, text, number](const char16_t* format, uiXuiHandle* out) {
    gl::glStringUnicodePrintf(text, kTextChars, format, number);
    uiXuiElementGetChildById(lobby->scene.scene.handle, text, out);
  };
  lobbyChild(u"playerSlot%u", &self->control);
  CXuiControl__AttachVisual(&self->control);
  uiXuiHandle visual = 0;
  uiXuiControlGetVisual(self->control, &visual);
  self->backgroundTexture = nullptr;
  uiXuiHandle group = 0;
  uiXuiElementGetChildById(visual, u"backgroundGroup", &group);
  uiXuiElementGetChildById(group, u"background", &self->figures[3]);
  uiXuiElementGetChildById(visual, u"checkBackground", &self->figures[2]);
  uiXuiElementGetChildById(visual, u"pinataPicBackground", &self->figures[1]);
  uiXuiElementGetChildById(visual, u"itemPicBackground", &self->figures[0]);
  XuiCompetitionLobbySlot__SetTexture(self, uiCompetitionLobbyDataGetHolder(self->lobby->data, self->index));
  uiXuiElementGetChildById(visual, u"checkImage", &self->checkImage);
  uiXuiElementGetChildById(visual, u"speakerPic", &self->speakerPic);
  uiXuiElementGetChildById(visual, u"itemPic", &self->itemPic);
  uiXuiElementGetChildById(visual, u"typePic", &self->typePic);
  uiXuiElementGetChildById(visual, u"pinataPic", &self->pinataPic);
  lobbyChild(u"playerItem%u", &self->playerItem);
  lobbyChild(u"playerPinata%u", &self->playerPinata);
  lobbyChild(u"playerCheck%u", &self->playerCheck);
  lobbyChild(u"scrollyList%u", &self->scrollyList);
  uiXuiElementGetChildById(visual, u"numPlayersText", &self->numPlayersText);
  XuiElementSetShow(lobby->holdMode != 0 ? self->checkImage : self->numPlayersText, 0);
  XuiCompetitionLobbySlot___MeSetupHtmlText(self, visual);
  const auto openIcon = [](const char* name) {
    uint8_t aid[8];
    game::gameAssetRefGetAid(name, aid);
    return asset::assetManOpen_821D1CD0(aid);
  };
  self->tickIcon = openIcon("tickIcon");
  self->crossIcon = openIcon("crossIcon");
  self->inCompetitionIcon = openIcon("inCompetitionIcon");
  self->tagGroup = nullptr;
  self->verify.reply = nullptr;
  self->verify.lastError = 0;
  self->verify.flags = 0;
  ds::dsList2ConstructX(&self->verify.strings, static_cast<int32_t>(sizeof(live::liveSupportString_s)), 1, 0);
  gl::glMemClear1(&self->verify.overlapped, 0, sizeof(self->verify.overlapped));
  return self;
}
DETIP_NATIVE(sub_825EDD80, XuiCompetitionLobbySlot__XuiCompetitionLobbySlot);

// XuiCompetitionLobbySlot::GetAvatarType(this): the kind of avatar the slot races with: for the host and an offline
// player 1 when hosting the competition session, else 2; for the ai 3 when hosting, else 2; for a friend (and an
// invited friend) 2 without a pad, else 1; 0 for every other state.
int32_t XuiCompetitionLobbySlot__GetAvatarType(const uiCompetitionLobbySlot_s* self) {
  const auto hosting = [] { return live::liveSessionInstIsHosting(kSessionCompetition) != 0; };
  switch (self->state) {
    case kCompetitionSlotHost:
    case kCompetitionSlotOffline:
      return hosting() ? 1 : 2;
    case kCompetitionSlotAi:
      return hosting() ? 3 : 2;
    case kCompetitionSlotFriend:
    case kCompetitionSlotInvitedFriend:
      return self->pad == kNoKey ? 2 : 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825EE280, XuiCompetitionLobbySlot__GetAvatarType);

// XuiCompetitionLobbySlot::ApplyAvatarData(this, avatar): the slot's avatar data put on a racing avatar: its six
// accessories (1904 is none), the model's colour bits, the variant and, by the slot's tag, the variant's colour
// displacement (tag 69), the dragon's nine bit parts, override textures and rank (tag 32) or the dinosaur's colours and
// textures (tag 29).
void XuiCompetitionLobbySlot__ApplyAvatarData(uiCompetitionLobbySlot_s* self, avatar::avatarInst_s* avatar) {
  const uiCompetitionAvatarData_s& data = self->record.avatarData;
  for (uint32_t i = 0; i < kCompetitionAccessorySlots; ++i) {
    const int32_t accessory = data.accessories[i];
    if (accessory != 0 && accessory != kNoAccessory) {
      pinataactor::meAddAccessory(entity::entityAvatarPinataCompetitorGetAccessories(avatar), accessory, 0.0f, 1.0f, 0, 0, static_cast<int32_t>(data.accessoryColours[i]));
    }
  }
  const auto model = [avatar] { return avatar->_model.draw.get(); };
  if (model() != nullptr) {
    SetModelBits(model(), 2, 0xCF, data.colourA, 4);
  }
  if (model() != nullptr) {
    SetModelBits(model(), 5, 0xFC, data.colourB, 0);
  }
  if (model() != nullptr) {
    SetModelBits(model(), 5, 0xF3, data.colourC, 2);
  }
  const int32_t variant = modding::variants::GameColourOf(data.variant);  // native only: a mod's variant is none of the game's
  modding::variants::StandInForEntry(avatar, self->record.tag, data.variant);
  *entity::entityAvatarPinataCompetitorGetVariant(avatar) = variant;
  if (self->record.tag == kTagVariantBlend) {
    if (model() != nullptr) {
      gl::glModelSetColourDisplacementBlendByName(model(), "default", 0.0f);
    }
    if (variant > -1) {
      avatar::avatarModelSetColourDisplacementForVariant(avatar, *entity::entityAvatarPinataCompetitorGetVariant(avatar), 1.0f);
    } else if (model() != nullptr) {
      gl::glModelSetColourDisplacementBlendByName(model(), "mane_01", 1.0f);
    }
  }
  const int32_t tag = self->record.tag;
  if (tag == kTagDragon) {
    for (uint32_t part = 0; part < kCompetitionDragonParts; ++part) {
      const uint32_t bits = data.dragonParts[part] & 0xFFu;
      model::modelInst_s* m = model();
      if (m == nullptr) {
        continue;
      }
      const uint32_t position = (static_cast<uint32_t>(kDragonPartBits[part]) << 1) & 0x1FEu;
      const uint32_t shift = position & 7u;
      uint8_t& byte = gl::glModelGetSwitchStates(m)[position >> 3];
      byte = static_cast<uint8_t>((byte & ~(3u << shift)) | (bits << shift));
    }
    const uint32_t colour = data.colourIndex;
    entity::entityBodyPinataAnimalDragonTexture_s* textures = entity::entityAvatarPinataCompetitorGetTextures(avatar);
    libcmt::strncpy_s(textures[0].textureAid, sizeof(textures[0].textureAid), kDragonTextures[colour], sizeof(textures[0].textureAid) - 1);
    entity::entityBodyPinataAnimalDragonApplyOverrideTextures(avatar, &textures[0]);
    entity::entityAvatarPinataCompetitor_meSetRank(avatar, kDragonRanks[data.colourIndex]);
  } else if (tag == kTagDinosaur) {
    if (model() != nullptr) {
      SetModelBits(model(), 2, 0xCF, data.dinosaurColours[0], 4);
    }
    if (model() != nullptr) {
      SetModelBits(model(), 2, 0x3F, data.dinosaurColours[1], 6);
    }
    if (model() != nullptr) {
      SetModelBits(model(), 3, 0xFC, data.dinosaurColours[2], 0);
    }
    entity::entityBodyPinataAnimalDragonTexture_s* textures = entity::entityAvatarPinataCompetitorGetTextures(avatar);
    support::meDinosaurSetTextures(avatar, &textures[0], &textures[1], &textures[2], &textures[3], &textures[4], &textures[5], kDinosaurColours[data.colourIndex]);
  }
}
DETIP_NATIVE(sub_825EE340, XuiCompetitionLobbySlot__ApplyAvatarData);

// XuiCompetitionLobbySlot::MakeRandomAvatarData(this, data): random avatar data for the slot's tag: its scale from the
// stats, a value (the lobby config's random factor times the stats' value, plus each accessory's), for each of six
// accessory kinds by its chance a random usable accessory of that kind, a variant by chance, random colour numbers
// from the config's ranges, whether it flies and swims fast, and the dragon's or dinosaur's colours.
void XuiCompetitionLobbySlot__MakeRandomAvatarData(uiCompetitionLobbySlot_s* self, uiCompetitionAvatarData_s* data) {
  // Retail quirk: the tag's class number is printed as the anim name's first %s (a string at a low guest address,
  // which reads as empty); natively it is the empty string.
  support::supportPinataTagClassify(self->record.tag);
  const char* classification = "";
  gl::glMemClear1(data, 0, sizeof(*data));
  stats::statsManagerUnit_s* unit = stats::meLoadStats(self->record.tag);
  const stats::statsCommon_s* stats = UnitStats(unit);
  const float scale = stats::statsAnimalGetScale(stats);
  data->scale[0] = scale;
  data->scale[1] = scale;
  data->scale[2] = scale;
  const uiCompetitionRandomConfig_s* config = uiCompetitionLobbyDataGetRandomConfig(self->lobby->data);
  data->scale[3] = 1.0f;
  const int32_t value = stats::statsAnimalGetBasicCost(stats);
  {
    const float unitValue = ml::RandomUnit();
    const float low = config->valueLow;
    const float span = config->valueHigh - low;
    data->accessoryCount = 0;
    data->value = Truncate((low + span * unitValue) * static_cast<float>(value));
  }
  ds::dsList2_s accessories;
  for (uint32_t i = 0; i < kCompetitionAccessorySlots; ++i) {
    if (ml::RandomUnit() < config->accessoryNoneChance[i]) {
      data->accessories[i] = 0;
      continue;
    }
    ds::dsList2ConstructX(&accessories, static_cast<int32_t>(sizeof(int32_t)), 100, 0);
    for (int32_t tag = kFirstAccessory; tag < kAccessoryEnd; ++tag) {
      if (support::supportPinataTagIsUsable(tag) == 0) {
        continue;
      }
      stats::statsManagerUnit_s* accessory = stats::meLoadStats(tag);
      if (stats::statsCommonGetAccessoryPos(UnitStats(accessory)) == kAccessoryKinds[i]) {
        if (accessories.top.get() == accessories.max.get()) {
          ds::meRealloc(&accessories, accessories.allocSize);
        }
        uint8_t* block = accessories.top;
        accessories.listSize = static_cast<uint16_t>(accessories.listSize + 1);
        *reinterpret_cast<int32_t*>(block) = tag;
        accessories.top = block + accessories.blockSize;
      }
      ReleaseStats(accessory);
    }
    const uint32_t count = accessories.listSize;
    uint8_t* const first = accessories.base;
    if (static_cast<int32_t>(count) > 0) {
      const float pick = ml::RandomUnit() * static_cast<float>(static_cast<int32_t>(count));
      data->accessories[i] = *reinterpret_cast<const int32_t*>(first + static_cast<uint32_t>(Truncate(pick)) * accessories.blockSize);
      ++data->accessoryCount;
      data->accessoryColours[i] = 0;
      stats::statsManagerUnit_s* picked = stats::meLoadStats(data->accessories[i]);
      data->value += stats::statsAnimalGetBasicCost(UnitStats(picked));
      ReleaseStats(picked);
    }
    if (first != nullptr && ds::meKeepSpareList(&accessories) == 0) {
      gl::glMemFree(first);
    }
    accessories.base = nullptr;
    accessories.top = nullptr;
    accessories.max = nullptr;
    accessories.listSize = 0;
    accessories.blockSize = 0;
    accessories.allocSize = 0;
  }
  bool variant = false;
  if (!(ml::RandomUnit() < config->variantNoneChance)) {
    const uint32_t pick = static_cast<uint32_t>(Truncate(ml::RandomUnit() * 3.0f));
    int32_t chosen = 0;
    if (pick < 3) {
      chosen = static_cast<int32_t>(stats::statsActorAnimalGetVariantColour(stats, pick));
    }
    data->variant = chosen;
    variant = chosen != 0;
  }
  if (!variant) {
    data->variant = -1;
  }
  data->reply497 = stats::statsAnimalGetByte1312(stats);
  data->homeFlags = static_cast<uint32_t>(RandomInRange(config->ranges[0]));
  data->eventCount4 = static_cast<uint32_t>(RandomInRange(config->ranges[1]));
  data->ageMs = static_cast<uint32_t>(RandomInRange(config->ranges[2]));
  data->timeMs = static_cast<uint32_t>(RandomInRange(config->ranges[3]));
  data->happiness = static_cast<uint32_t>(RandomInRange(config->ranges[0]));
  data->eventCount23 = static_cast<uint32_t>(RandomInRange(config->ranges[0]));
  data->statsWord = stats::statsAnimalGetWord668(stats) & 0xFFFFu;
  data->statsFlag2300 = stats::statsAnimalGetKeepsVisitors(stats);
  const auto hasAnim = [stats, classification](const char* anim) {
    char aidName[128];
    char aid[128];
    libcmt::sprintf_s(aidName, sizeof(aidName), "aid_anim_pinata_actor_%s_%s_%s", classification, "%s", anim);
    return stats::statsCommonGetAid(stats, aid, aidName) != 0;
  };
  if (hasAnim("fly")) {
    data->canFly = 1;
  }
  if (hasAnim("swimfast")) {
    data->canSwimFast = 1;
  }
  data->statsFlag2296 = stats::statsAnimalGetAbilityFlag(stats, 0);
  data->statsFlag2304 = stats::statsAnimalGetAbilityFlag(stats, 1);
  data->statsFlag2308 = stats::statsAnimalGetAbilityFlag(stats, 2);
  data->statsFlag2312 = stats::statsAnimalGetAbilityFlag(stats, 3);
  const int32_t tag = self->record.tag;
  if (tag == kTagDragon) {
    data->colourIndex = 0;
  } else if (tag == kTagDinosaur) {
    for (uint32_t i = 0; i < kCompetitionDinosaurColours; ++i) {
      data->dinosaurColours[i] = static_cast<uint32_t>(Truncate(ml::RandomUnit() * 2.0f + 1.0f));
    }
    data->colourIndex = static_cast<uint32_t>(Truncate(ml::RandomUnit() * 4.0f));
  }
  ReleaseStats(unit);
}
DETIP_NATIVE(sub_825EED68, XuiCompetitionLobbySlot__MakeRandomAvatarData);

// XuiCompetitionLobbySlot::SetSlotToEmpty(this): the slot emptied: its verified strings let go; in the hold mode its
// texts cleared, else "noPlayer" and "noPinata" shown with the empty pictures; then state 1, tag 1, no user or pad,
// the lobby's local pinata updated, the slot not ready, and the check image hidden.
void XuiCompetitionLobbySlot__SetSlotToEmpty(uiCompetitionLobbySlot_s* self) {
  live::liveSupportStringVerifyReleaseData(&self->verify);
  if (self->lobby->holdMode != 0) {
    for (uint32_t i = 0; i < 4; ++i) {
      ClearHtml(self->html[i]);
    }
    uiXuiTextElementSetText(self->numPlayersText, u"");
  } else {
    SetLocText(self, kHtmlName, "noPlayer", 4);
    uiTextExpandIconTokens(self->html[kHtmlDescription], u"", 0, 1, 5, 1);
    SetLocText(self, kHtmlPinataName, "noPinata", 2);
    ClearHtml(self->html[kHtmlSpeciesName]);
    SetPicture(self, &self->itemPic, &self->itemPicTexture, kLobbyImageEmptyItem);
    SetPicture(self, &self->pinataPic, &self->pinataPicTexture, kLobbyImageNoPinata);
  }
  HideSpeaker(self);
  self->record.tag = kTagNone;
  self->memberLeft = 0;
  self->record.judge = kTagNone;
  self->state = kCompetitionSlotEmpty;
  self->xuid = 0;
  CompetitionLobby___MeUpdateLocalPinata(self->lobby, self, nullptr);
  self->searchIndex = -1;
  self->user = kNoKey;
  self->pad = kNoKey;
  SetReady(self, 0);
  XuiElementSetShow(self->checkImage, 0);
}
DETIP_NATIVE(sub_825EF6C8, XuiCompetitionLobbySlot__SetSlotToEmpty);

// XuiCompetitionLobbySlot::SetSlotToAi(this): an ai player in the slot: online a random ai judge is drawn and its tag
// group opened; its picture, judge name and description shown; state 3 with no user or pad, a pinata set for the
// slot, the lobby's local pinata updated and the slot ready.
void XuiCompetitionLobbySlot__SetSlotToAi(uiCompetitionLobbySlot_s* self) {
  live::liveSupportStringVerifyReleaseData(&self->verify);
  if (self->lobby->live != 0) {
    const uint32_t judge = CompetitionLobby___MeGenerateRandomAiCharacter(self->lobby, self->index);
    self->record.judge = static_cast<int32_t>(judge);
    self->tagGroup = support::supportPinataTagGroupOpenAssetEx(uiCompetitionLobbyDataGetJudgeTagGroupAid(self->lobby->data, judge), 1);
  }
  uint8_t image[16];
  uiGameGetImageFromTag(self->record.judge, image);
  CompetitionLobby___MeSetTextureFromAid(self->lobby, &self->itemPic, &self->itemPicTexture, image);
  HideSpeaker(self);
  SetPicture(self, &self->typePic, &self->typePicTexture, kLobbyImageAi);
  SetIconText(self, kHtmlName, CompetitionLobby__GetJudgeNameText(self->lobby, static_cast<uint32_t>(self->record.judge)), 4);
  SetIconText(self, kHtmlDescription, CompetitionLobby__GetJudgeDescriptionText(self->lobby, static_cast<uint32_t>(self->record.judge)), 5);
  self->searchIndex = -1;
  self->xuid = 0;
  self->state = kCompetitionSlotAi;
  self->pad = kNoKey;
  self->user = kNoKey;
  self->memberLeft = 0;
  CompetitionLobby__SetPinataForSlot(self, 0);
  CompetitionLobby___MeUpdateLocalPinata(self->lobby, self, nullptr);
  SetReady(self, 1);
}
DETIP_NATIVE(sub_825EFA10, XuiCompetitionLobbySlot__SetSlotToAi);

// XuiCompetitionLobbySlot::SetSlotToHost(this): the competition session's host in the slot: its user key and gamer id
// from the session (its own member), online the lobby's user as the pad and the garden's label shown; its type
// picture, name and gamer card text set; online the pinata closest to the cursor (else a random one) put in the slot;
// then state 2 and the slot not ready.
void XuiCompetitionLobbySlot__SetSlotToHost(uiCompetitionLobbySlot_s* self) {
  self->record.judge = kTagNone;
  self->user = live::liveSessionInstGetOwnMember(live::liveSessionsGetByKey(kSessionCompetition));
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
  live::liveSessionGroup_s* members = session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr;
  const int32_t member = static_cast<int8_t>(self->user);
  uiCompetitionLobby_s* lobby = self->lobby;
  self->xuid = live::liveSessionUserGetXuid(live::liveSessionGroupGetUser(members, member));
  if (lobby->live != 0) {
    self->pad = lobby->user;
    SetGardenLabel(self);
  } else {
    self->pad = kNoKey;
  }
  SetPicture(self, &self->typePic, &self->typePicTexture, kLobbyImageHost);
  SetMemberName(self);
  CompetitionLobby___MeSetShowGamercardText(self->lobby, self->html[kHtmlDescription], self->xuid);
  if (self->lobby->live != 0) {
    avatar::avatarInst_s* closest = CompetitionLobby___MeGetClosestPinataToCursor(self->lobby, self);
    CompetitionLobby___MeUpdateLocalPinata(self->lobby, self, nullptr);
    if (closest != nullptr) {
      CompetitionLobby___MeUpdateLocalPinata(self->lobby, self, closest);
      CompetitionLobby__SetPinataForSlot_825F7530(self->lobby, self->index, self->pinata);
    } else {
      XuiCompetitionLobbySlot__SetRandomPinata(self);
    }
  }
  HideSpeaker(self);
  self->memberLeft = 0;
  self->state = kCompetitionSlotHost;
  self->searchIndex = -1;
  SetReady(self, 0);
}
DETIP_NATIVE(sub_825EFCE0, XuiCompetitionLobbySlot__SetSlotToHost);

// XuiCompetitionLobbySlot::SetSlotToFriend(this, xuid, inviteSlot): a friend in the slot: their user key from the
// session (none without a xuid), and for a local user the pad of their member and the garden's label; the type
// picture, name and gamer card text set; the lobby's slot reset to tag 65 (its picture and names) with its avatar
// data cleared and synced when it is this box's slot; then state 4 and the slot not ready.
void XuiCompetitionLobbySlot__SetSlotToFriend(uiCompetitionLobbySlot_s* self, uint64_t xuid, uint32_t inviteSlot) {
  constexpr int32_t kFriendTag = 65;
  self->inviteSlot = inviteSlot;
  self->xuid = xuid;
  self->record.judge = kTagNone;
  if (xuid == 0) {
    self->user = kNoKey;
  } else {
    live::liveSessionInst_s* competition = live::liveSessionsGetByKey(kSessionCompetition);
    self->user = static_cast<uint8_t>(live::liveSessionGroupGetSessionKeyFromIdAndSlot(live::liveSessionInstGetMembers(competition), xuid, inviteSlot));
  }
  const uint32_t key = self->user;
  const int32_t member = static_cast<int8_t>(key);
  bool local = false;
  if (member > -1 && live::liveSessionGroupUserIsSet(kSessionCompetition, key) != 0) {
    local = live::liveSessionGroupUserIsLocal(kSessionCompetition, key) != 0;
  }
  if (local) {
    live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
    live::liveSessionGroup_s* members = session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr;
    self->pad = static_cast<uint8_t>(live::liveSessionUserGetPad(live::liveSessionGroupGetUser(members, member)));
    SetGardenLabel(self);
  } else {
    self->pad = kNoKey;
  }
  SetPicture(self, &self->typePic, &self->typePicTexture, kLobbyImageFriend);
  SetMemberName(self);
  CompetitionLobby___MeSetShowGamercardText(self->lobby, self->html[kHtmlDescription], self->xuid);
  CompetitionLobby___MeUpdateLocalPinata(self->lobby, self, nullptr);
  uiCompetitionLobby_s* lobby = self->lobby;
  uiCompetitionLobbySlot_s* slot = LobbySlotOf(self);
  slot->record.tag = kFriendTag;
  if (slot->pinataPicTexture != nullptr) {
    asset::assetManCloseData(slot->pinataPicTexture);
    slot->pinataPicTexture = nullptr;
  }
  uint8_t image[16];
  uiGameGetImageFromTag(kFriendTag, image);
  CompetitionLobby___MeSetTextureFromAid(lobby, &slot->pinataPic, &slot->pinataPicTexture, image);
  const char16_t* name = pinataobj::pinataobjGetLocName(kFriendTag);
  uiTextExpandIconTokens(slot->html[kHtmlSpeciesName], name, 0, 1, 3, 1);
  uiTextExpandIconTokens(slot->html[kHtmlPinataName], name, 0, 1, 2, 1);
  const uint32_t index = slot->index;
  slot->record.hasName = 0;
  slot->record.tag = kFriendTag;
  slot->record.avatarIndex = index;
  gl::glMemClear1(&slot->record.avatarData, 0, sizeof(slot->record.avatarData));
  if (slot->pad == lobby->user || (slot->user != kNoKey && CompetitionLobby___MeIsMySlot(slot) != 0)) {
    CompetitionLobby___MeSyncAvatarData(lobby, slot, 0xFFFFFFFFu);
  }
  HideSpeaker(self);
  self->searchIndex = -1;
  self->memberLeft = 0;
  self->state = kCompetitionSlotFriend;
  SetReady(self, 0);
}
DETIP_NATIVE(sub_825EFFF8, XuiCompetitionLobbySlot__SetSlotToFriend);

// XuiCompetitionLobbySlot::SetSlotToOffline(this, xuid, pad, inviteSlot, key): an offline player in the slot (an ai
// first, unless it is one): state 6 with the gamer id, pad and type picture, the slot not ready, the description
// cleared, the garden's label shown and the user key from the session (asked for by gamer id when the key is -1),
// whose member's name is shown.
void XuiCompetitionLobbySlot__SetSlotToOffline(uiCompetitionLobbySlot_s* self, uint64_t xuid, uint32_t pad, uint32_t inviteSlot, uint32_t key) {
  if (self->state != kCompetitionSlotAi) {
    XuiCompetitionLobbySlot__SetSlotToAi(self);
  }
  self->xuid = xuid;
  self->inviteSlot = inviteSlot;
  self->state = kCompetitionSlotOffline;
  self->pad = static_cast<uint8_t>(pad);
  SetPicture(self, &self->typePic, &self->typePicTexture, kLobbyImageFriend);
  SetReady(self, 0);
  ClearHtml(self->html[kHtmlDescription]);
  self->memberLeft = 0;
  SetGardenLabel(self);
  SetPicture(self, &self->typePic, &self->typePicTexture, kLobbyImageFriend);
  live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(live::liveSessionsGetByKey(kSessionCompetition));
  if (static_cast<int8_t>(key) == -1) {
    self->user = static_cast<uint8_t>(live::liveSessionGroupGetSessionKeyFromIdAndSlot(members, xuid, inviteSlot));
  } else {
    self->user = static_cast<uint8_t>(key);
  }
  SetMemberName(self);
}
DETIP_NATIVE(sub_825F03E8, XuiCompetitionLobbySlot__SetSlotToOffline);

// XuiCompetitionLobbySlot::SetSlotToOpen(this): an open slot: "openSlot" and its description and "noPinata" shown,
// the open picture set, state 5 with tag 1 and no pad, the lobby's local pinata updated and the slot not ready.
void XuiCompetitionLobbySlot__SetSlotToOpen(uiCompetitionLobbySlot_s* self) {
  SetLocText(self, kHtmlName, "openSlot", 4);
  SetLocText(self, kHtmlDescription, "openSlotDescription", 5);
  SetLocText(self, kHtmlPinataName, "noPinata", 2);
  ClearHtml(self->html[kHtmlSpeciesName]);
  self->memberLeft = 0;
  HideSpeaker(self);
  SetPicture(self, &self->itemPic, &self->itemPicTexture, kLobbyImageOpen);
  self->xuid = 0;
  self->record.tag = kTagNone;
  self->record.judge = kTagNone;
  self->state = kCompetitionSlotOpen;
  CompetitionLobby___MeUpdateLocalPinata(self->lobby, self, nullptr);
  self->pad = kNoKey;
  self->searchIndex = -1;
  SetReady(self, 0);
}
DETIP_NATIVE(sub_825F0690, XuiCompetitionLobbySlot__SetSlotToOpen);

// XuiCompetitionLobbySlot::SetSlotToSendingInvite(this, xuid, name): an invite being sent: "sendingInvite" and its
// description shown with the invitee's name (an ANSI string turned wide in the shared text) or "noPinata", the
// sending picture, state 7 with the gamer id and its user key, the lobby's local pinata updated and the slot not
// ready.
void XuiCompetitionLobbySlot__SetSlotToSendingInvite(uiCompetitionLobbySlot_s* self, uint64_t xuid, const char* name) {
  SetLocText(self, kHtmlName, "sendingInvite", 4);
  SetLocText(self, kHtmlDescription, "sendingInviteDescription", 5);
  if (name != nullptr) {
    char16_t* text = uiTextBuffer();
    gl::glStringUnicodeConvertAnsi2Unicode(text, name, kTextChars);
    SetIconText(self, kHtmlPinataName, text, 2);
    SetLocText(self, kHtmlSpeciesName, "noPinata", 3);
  } else {
    SetLocText(self, kHtmlPinataName, "noPinata", 2);
    ClearHtml(self->html[kHtmlSpeciesName]);
  }
  HideSpeaker(self);
  SetPicture(self, &self->itemPic, &self->itemPicTexture, kLobbyImageInvite);
  self->xuid = xuid;
  self->record.tag = kTagNone;
  self->record.judge = kTagNone;
  self->state = kCompetitionSlotSendingInvite;
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
  live::liveSessionGroup_s* members = session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr;
  self->user = static_cast<uint8_t>(live::liveSessionGroupGetSessionKeyFromId(members, xuid));
  CompetitionLobby___MeUpdateLocalPinata(self->lobby, self, nullptr);
  self->pad = kNoKey;
  self->searchIndex = -1;
  SetReady(self, 0);
}
DETIP_NATIVE(sub_825F0900, XuiCompetitionLobbySlot__SetSlotToSendingInvite);

// XuiCompetitionLobbySlot::SetSlotToSearchResult(this, name, kind): a search result: its host's name and gamer card
// text, the race (kind 1) or show (kind 2) title, description and picture, the search picture, state 8 with tag 1,
// the lobby's local pinata updated, the slot not ready and the check image hidden.
void XuiCompetitionLobbySlot__SetSlotToSearchResult(uiCompetitionLobbySlot_s* self, const char16_t* name, uint32_t kind) {
  self->sessionValue = kind;
  SetIconText(self, kHtmlName, name, 4);
  CompetitionLobby___MeSetShowGamercardText(self->lobby, self->html[kHtmlDescription], self->xuid);
  const int32_t searchKind = static_cast<int32_t>(self->sessionValue);
  if (searchKind == 1) {
    SetLocText(self, kHtmlPinataName, "raceTitle", 2);
    SetLocText(self, kHtmlSpeciesName, "raceBriefDescription", 3);
    SetPicture(self, &self->pinataPic, &self->pinataPicTexture, kLobbyImageRace);
  } else if (searchKind == 2) {
    SetLocText(self, kHtmlPinataName, "showTitle", 2);
    SetLocText(self, kHtmlSpeciesName, "showBriefDescription", 3);
    SetPicture(self, &self->pinataPic, &self->pinataPicTexture, kLobbyImageShow);
  }
  SetPicture(self, &self->itemPic, &self->itemPicTexture, kLobbyImageFriend);
  HideSpeaker(self);
  self->record.tag = kTagNone;
  self->record.judge = kTagNone;
  self->state = kCompetitionSlotSearchResult;
  CompetitionLobby___MeUpdateLocalPinata(self->lobby, self, nullptr);
  self->pad = kNoKey;
  SetReady(self, 0);
  XuiElementSetShow(self->checkImage, 0);
}
DETIP_NATIVE(sub_825F0BF0, XuiCompetitionLobbySlot__SetSlotToSearchResult);

}  // namespace detip::native::ui
